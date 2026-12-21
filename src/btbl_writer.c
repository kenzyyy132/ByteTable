#include "btbl.h"

#include <stdlib.h>
#include <string.h>

#include "io_util.h"

/* ---- little-endian byte writers: the byte order is chosen by the shifts,
 *      not by the CPU, so the file is the same on every machine. ---- */

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFF);         /* least significant byte first */
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

/* total += n, failing instead of wrapping around. */
static int add_size(size_t *total, size_t n)
{
    if (n > SIZE_MAX - *total)
        return -1;
    *total += n;
    return 0;
}

/* A length prefix lets the reader skip a string without scanning for a delimiter. */
size_t btbl_field_size(const BtTable *t, size_t row, size_t col)
{
    if (t->schema.columns[col].type == BT_TYPE_INT32)
        return 4;
    return 2 + bt_table_cell_const(t, row, col)->str_len;
}

size_t btbl_row_size(const BtTable *t, size_t row)
{
    size_t size = 0;
    for (size_t c = 0; c < t->schema.column_count; c++)
        size += btbl_field_size(t, row, c);
    return size;
}

int btbl_encode(const BtTable *t, uint8_t **out_data, size_t *out_len, BtError *err)
{
    const BtSchema *s = &t->schema;
    *out_data = NULL;
    *out_len = 0;

    if (s->column_count == 0 || s->column_count > BT_MAX_COLUMNS) {
        bt_error_set(err, BT_ERR_SCHEMA, 0, -1, "invalid column count %zu", s->column_count);
        return -1;
    }
    if (t->row_count > UINT32_MAX) {
        bt_error_set(err, BT_ERR_LIMIT, 0, -1, "too many rows for BTBL v1 (%zu)", t->row_count);
        return -1;
    }

    /* Pass 1: compute the exact file size, and refuse a string with a NUL byte
     * inside: the reader rejects those, and a file we write must always be readable. */
    size_t total = BTBL_HEADER_SIZE;
    for (size_t c = 0; c < s->column_count; c++)
        if (add_size(&total, 2 + strlen(s->columns[c].name)) < 0)
            goto too_big;
    for (size_t r = 0; r < t->row_count; r++) {
        for (size_t c = 0; c < s->column_count; c++) {
            const BtValue *v = bt_table_cell_const(t, r, c);
            if (s->columns[c].type == BT_TYPE_STRING && v->str_len > 0 &&
                memchr(v->str, '\0', v->str_len) != NULL) {
                bt_error_set(err, BT_ERR_VALIDATION, r + 1, (long)c,
                             "row %zu, column '%s': string contains a NUL byte", r + 1,
                             s->columns[c].name);
                return -1;
            }
        }
        if (add_size(&total, btbl_row_size(t, r)) < 0)
            goto too_big;
    }
    if (total > BT_MAX_FILE_SIZE) { /* readers refuse larger files (bt_read_file limit) */
        bt_error_set(err, BT_ERR_LIMIT, 0, -1, "the .btbl file would be %zu bytes; the limit is %zu",
                     total, BT_MAX_FILE_SIZE);
        return -1;
    }

    uint8_t *buf = malloc(total);
    if (buf == NULL) {
        bt_error_set(err, BT_ERR_NOMEM, 0, -1, "out of memory (%zu bytes)", total);
        return -1;
    }

    /* Structs contain padding and process-local pointers. Store only the v1 fields. */
    /* Pass 2: fill the buffer. p always points at the next free byte. */
    uint8_t *p = buf;

    memcpy(p, BTBL_MAGIC, 4);                     p += 4;
    put_u16(p, BTBL_VERSION);                     p += 2;
    put_u16(p, (uint16_t)s->column_count);        p += 2;
    put_u32(p, (uint32_t)t->row_count);           p += 4;

    for (size_t c = 0; c < s->column_count; c++) {
        size_t name_len = strlen(s->columns[c].name);
        *p++ = (uint8_t)s->columns[c].type;
        *p++ = (uint8_t)name_len;
        memcpy(p, s->columns[c].name, name_len);  p += name_len;
    }

    for (size_t r = 0; r < t->row_count; r++) {
        for (size_t c = 0; c < s->column_count; c++) {
            const BtValue *v = bt_table_cell_const(t, r, c);
            if (s->columns[c].type == BT_TYPE_INT32) {
                /* int32 -> uint32 conversion is well defined (two's complement bits). */
                put_u32(p, (uint32_t)v->i32);     p += 4;
            } else {
                put_u16(p, v->str_len);           p += 2;
                if (v->str_len > 0)
                    memcpy(p, v->str, v->str_len);
                p += v->str_len;
            }
        }
    }

    *out_data = buf;
    *out_len = (size_t)(p - buf); /* equals total */
    return 0;

too_big:
    bt_error_set(err, BT_ERR_LIMIT, 0, -1, "encoded table is too large");
    return -1;
}

int btbl_save(const BtTable *t, const char *path, size_t *out_size, BtError *err)
{
    uint8_t *data;
    size_t len;
    if (btbl_encode(t, &data, &len, err) < 0)
        return -1;
    int rc = bt_write_file_atomic(path, data, len, err);
    free(data);
    if (rc == 0 && out_size != NULL)
        *out_size = len;
    return rc;
}
