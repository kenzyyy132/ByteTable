#include "btbl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csv.h"     /* BT_MAX_CELLS */
#include "io_util.h"

/* A cursor over a byte array. Every read checks that enough bytes remain,
 * so a truncated or corrupted file can never make us read out of bounds. */
typedef struct {
    const uint8_t *data;
    size_t len;
    size_t pos;
} ByteReader;

static size_t remaining(const ByteReader *br)
{
    return br->len - br->pos;
}

static int rd_u8(ByteReader *br, uint8_t *out)
{
    if (remaining(br) < 1)
        return -1;
    *out = br->data[br->pos];
    br->pos += 1;
    return 0;
}

static int rd_u16(ByteReader *br, uint16_t *out)
{
    if (remaining(br) < 2)
        return -1;
    const uint8_t *p = br->data + br->pos;
    *out = (uint16_t)(p[0] | (p[1] << 8)); /* little-endian: first byte is lowest */
    br->pos += 2;
    return 0;
}

static int rd_u32(ByteReader *br, uint32_t *out)
{
    if (remaining(br) < 4)
        return -1;
    const uint8_t *p = br->data + br->pos;
    *out = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    br->pos += 4;
    return 0;
}

/* uint32 bits -> int32 without implementation-defined conversion:
 * values above INT32_MAX are negative numbers in two's complement.
 * Examples: 0x00000065 -> 101, 0xFFFFFFFF -> -1, 0x80000000 -> INT32_MIN. */
static int32_t u32_to_i32(uint32_t u)
{
    if (u <= 0x7FFFFFFFu)
        return (int32_t)u;
    return -(int32_t)(0xFFFFFFFFu - u) - 1;
}

int btbl_decode(const uint8_t *data, size_t len, BtTable *out,
                BtFileLayout *layout, BtError *err)
{
    ByteReader br = {data, len, 0};
    out->values = NULL;
    out->row_count = 0;

    /* ---- header ---- */
    if (len < BTBL_HEADER_SIZE) {
        bt_error_set(err, BT_ERR_FORMAT, 0, -1,
                     "file too short for a BTBL header (%zu of %d bytes)", len, BTBL_HEADER_SIZE);
        return -1;
    }
    if (memcmp(data, BTBL_MAGIC, 4) != 0) {
        bt_error_set(err, BT_ERR_FORMAT, 0, -1, "not a ByteTable file (bad magic bytes)");
        return -1;
    }
    br.pos = 4;
    uint16_t version, column_count;
    uint32_t row_count;
    rd_u16(&br, &version); /* cannot fail: len >= 12 was checked */
    rd_u16(&br, &column_count);
    rd_u32(&br, &row_count);

    if (version != BTBL_VERSION) {
        bt_error_set(err, BT_ERR_FORMAT, 0, -1, "unsupported BTBL version %u (expected %d)",
                     (unsigned)version, BTBL_VERSION);
        return -1;
    }
    if (column_count == 0 || column_count > BT_MAX_COLUMNS) {
        bt_error_set(err, BT_ERR_FORMAT, 0, -1, "invalid column count %u", (unsigned)column_count);
        return -1;
    }

    /* ---- schema ---- */
    BtSchema schema;
    bt_schema_init(&schema);
    size_t min_row_size = 0; /* smallest possible row: INT32 = 4, empty STRING = 2 */
    for (uint16_t c = 0; c < column_count; c++) {
        uint8_t type, name_len;
        if (rd_u8(&br, &type) < 0 || rd_u8(&br, &name_len) < 0 || remaining(&br) < name_len) {
            bt_error_set(err, BT_ERR_FORMAT, 0, c, "truncated file: schema of column %u is incomplete",
                         (unsigned)c + 1);
            return -1;
        }
        if (!bt_type_is_valid(type)) {
            bt_error_set(err, BT_ERR_FORMAT, 0, c, "column %u has unknown type code %u",
                         (unsigned)c + 1, (unsigned)type);
            return -1;
        }
        BtError schema_err;
        if (bt_schema_add_column(&schema, (const char *)data + br.pos, name_len,
                                 (BtType)type, &schema_err) < 0) {
            bt_error_set(err, BT_ERR_FORMAT, 0, c, "invalid schema in file: %s", schema_err.message);
            return -1;
        }
        br.pos += name_len;
        min_row_size += (type == BT_TYPE_INT32) ? 4 : 2;
    }
    size_t schema_end = br.pos;

    /* ---- sanity check BEFORE allocating: a corrupted row_count such as
     *      4 billion must not make us allocate gigabytes. Every row needs at
     *      least min_row_size bytes (>= 2, so no division by zero); dividing
     *      instead of computing row_count * min_row_size cannot overflow. ---- */
    if (row_count > remaining(&br) / min_row_size) {
        bt_error_set(err, BT_ERR_FORMAT, 0, -1,
                     "header says %lu rows, but only %zu bytes of data remain (truncated or corrupted)",
                     (unsigned long)row_count, remaining(&br));
        return -1;
    }
    if (bt_table_create(out, &schema, row_count, err) < 0)
        return -1;

    /* ---- records ---- */
    for (size_t r = 0; r < row_count; r++) {
        for (size_t c = 0; c < column_count; c++) {
            BtValue *v = bt_table_cell(out, r, c);
            const BtColumn *col = &out->schema.columns[c];
            int ok = 1;

            if (col->type == BT_TYPE_INT32) {
                uint32_t u;
                if (rd_u32(&br, &u) < 0)
                    ok = 0;
                else
                    v->i32 = u32_to_i32(u);
            } else {
                uint16_t slen;
                if (rd_u16(&br, &slen) < 0 || remaining(&br) < slen) {
                    ok = 0;
                } else if (slen > 0 && memchr(data + br.pos, '\0', slen) != NULL) {
                    /* CSV text cannot contain NUL, so the writer never stores one.
                     * Rejecting it keeps every decoded string a normal C string
                     * (strlen == str_len), so nothing can be cut short when printed. */
                    bt_error_set(err, BT_ERR_FORMAT, r + 1, (long)c,
                                 "row %zu, column '%s': string contains a NUL byte", r + 1, col->name);
                    bt_table_free(out);
                    return -1;
                } else {
                    v->str = malloc((size_t)slen + 1);
                    if (v->str == NULL) {
                        bt_error_set(err, BT_ERR_NOMEM, 0, -1, "out of memory");
                        bt_table_free(out);
                        return -1;
                    }
                    memcpy(v->str, data + br.pos, slen);
                    v->str[slen] = '\0';
                    v->str_len = slen;
                    br.pos += slen;
                }
            }

            if (!ok) {
                bt_error_set(err, BT_ERR_FORMAT, r + 1, (long)c,
                             "truncated file: row %zu, column '%s' is incomplete", r + 1, col->name);
                bt_table_free(out);
                return -1;
            }
        }
    }

    if (remaining(&br) != 0) {
        bt_error_set(err, BT_ERR_FORMAT, 0, -1, "%zu unexpected extra bytes after the last row",
                     remaining(&br));
        bt_table_free(out);
        return -1;
    }

    if (layout != NULL) {
        layout->file_size = len;
        layout->header_size = BTBL_HEADER_SIZE;
        layout->schema_size = schema_end - BTBL_HEADER_SIZE;
        layout->records_size = len - schema_end;
    }
    return 0;
}

int btbl_load(const char *path, BtTable *out, BtFileLayout *layout, BtError *err)
{
    uint8_t *data;
    size_t len;
    out->values = NULL;
    out->row_count = 0;
    if (bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, err) < 0)
        return -1;
    int rc = btbl_decode(data, len, out, layout, err);
    free(data);
    return rc;
}

void bt_hex_line(const uint8_t *data, size_t len, size_t offset, char *out, size_t cap)
{
    /* offset >= len gives a line with no bytes (no unsigned wrap-around) */
    size_t n = offset >= len ? 0 : (len - offset < 16 ? len - offset : 16);
    size_t used = 0;
    int w;

    w = snprintf(out, cap, "%08zx  ", offset);
    used = (w > 0) ? (size_t)w : 0;
    for (size_t i = 0; i < 16 && used < cap; i++) {
        if (i < n)
            w = snprintf(out + used, cap - used, "%02x ", data[offset + i]);
        else
            w = snprintf(out + used, cap - used, "   ");
        used += (w > 0) ? (size_t)w : 0;
        if (i == 7 && used < cap) {
            w = snprintf(out + used, cap - used, " ");
            used += (w > 0) ? (size_t)w : 0;
        }
    }
    if (used < cap) {
        w = snprintf(out + used, cap - used, " |");
        used += (w > 0) ? (size_t)w : 0;
    }
    for (size_t i = 0; i < n && used + 1 < cap; i++) {
        uint8_t b = data[offset + i];
        out[used++] = (b >= 0x20 && b < 0x7F) ? (char)b : '.';
    }
    if (used + 1 < cap)
        out[used++] = '|';
    out[used < cap ? used : cap - 1] = '\0';
}
