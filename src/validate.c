#include "validate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

BtIntResult bt_parse_int32(const char *text, int32_t *out)
{
    const char *p = text;
    int negative = 0;

    if (*p == '+' || *p == '-') {
        negative = (*p == '-');
        p++;
    }
    if (*p == '\0')
        return BT_INT_EMPTY;

    /* First pass: only digits allowed (so "99999999999x" is INVALID, not OVERFLOW). */
    for (const char *q = p; *q != '\0'; q++) {
        if (*q < '0' || *q > '9')
            return BT_INT_INVALID;
    }

    /* Second pass: build the value in 64 bits and stop as soon as it is too big,
     * so the 64-bit value itself can never overflow. */
    int64_t value = 0;
    for (; *p != '\0'; p++) {
        /* Digits are consecutive. Shift one decimal place and add the
         * digit. The wider accumulator holds the extra digit until the check. */
        value = value * 10 + (*p - '0');
        if (value > 2147483648LL) /* |INT32_MIN| */
            return BT_INT_OVERFLOW;
    }
    if (!negative && value > INT32_MAX)
        return BT_INT_OVERFLOW;

    *out = (int32_t)(negative ? -value : value);
    return BT_INT_OK;
}

/* How many bytes of text to quote in a message: at most max, and never half of
 * a UTF-8 character (Arabic letters are 2 bytes, emoji 4). Bytes 10xxxxxx,
 * i.e. (b & 0xC0) == 0x80, continue the character before them, so while
 * text[n] is one of them we cut earlier. */
static int quote_len(const char *text, size_t max)
{
    size_t n = strlen(text);
    if (n <= max)
        return (int)n;
    n = max;
    while (n > 0 && ((unsigned char)text[n] & 0xC0) == 0x80)
        n--;
    return (int)n;
}

/* "..." after a quoted value that was shortened, "" otherwise. */
static const char *more(const char *text, size_t max)
{
    return strlen(text) > max ? "..." : "";
}

static void add_error(BtErrorList *errors, BtErrorCode code, size_t line, long column,
                      const char *fmt_msg)
{
    BtError e;
    bt_error_set(&e, code, line, column, "%s", fmt_msg);
    bt_error_list_add(errors, &e);
}

/* A header field and a column name match if they are equal without the spaces
 * and tabs around them. bt_schema_parse trims names the same way, so the schema
 * that "suggest" prints for a header such as "id, name" validates that header. */
static int same_name(const char *a, const char *b)
{
    size_t na, nb;
    const char *pa = bt_trim_span(a, &na);
    const char *pb = bt_trim_span(b, &nb);
    return na == nb && memcmp(pa, pb, na) == 0;
}

/* Check one header row against the schema. Returns number of problems found. */
static size_t check_header(const CsvRow *header, const BtSchema *schema, BtErrorList *errors)
{
    char msg[BT_ERROR_MSG_SIZE];
    size_t problems = 0;

    if (header->count != schema->column_count) {
        snprintf(msg, sizeof msg, "line %zu (header): schema has %zu columns but header has %zu",
                 header->line, schema->column_count, header->count);
        add_error(errors, BT_ERR_VALIDATION, header->line, -1, msg);
        return 1;
    }
    for (size_t c = 0; c < header->count; c++) {
        if (!same_name(header->fields[c], schema->columns[c].name)) {
            const char *found = header->fields[c];
            snprintf(msg, sizeof msg, "line %zu (header), column %zu: expected name '%s' but found '%.*s%s'",
                     header->line, c + 1, schema->columns[c].name, quote_len(found, 64), found,
                     more(found, 64));
            add_error(errors, BT_ERR_VALIDATION, header->line, (long)c, msg);
            problems++;
        }
    }
    return problems;
}

int bt_validate_csv(const CsvTable *csv, const BtSchema *schema,
                    BtTable *out, BtErrorList *errors)
{
    char msg[BT_ERROR_MSG_SIZE];
    BtError e;
    bt_error_list_clear(errors);
    out->values = NULL;
    out->row_count = 0;

    if (csv->row_count == 0) {
        add_error(errors, BT_ERR_VALIDATION, 0, -1, "CSV is empty: header row is missing");
        return -1;
    }
    if (check_header(&csv->rows[0], schema, errors) > 0)
        return -1; /* without a matching header the columns cannot be trusted */

    size_t data_rows = csv->row_count - 1;
    if (bt_table_create(out, schema, data_rows, &e) < 0) {
        bt_error_list_add(errors, &e);
        return -1;
    }

    for (size_t r = 0; r < data_rows; r++) {
        const CsvRow *row = &csv->rows[r + 1];

        if (row->count != schema->column_count) {
            snprintf(msg, sizeof msg, "line %zu: expected %zu fields but found %zu",
                     row->line, schema->column_count, row->count);
            add_error(errors, BT_ERR_VALIDATION, row->line, -1, msg);
            continue;
        }

        for (size_t c = 0; c < row->count; c++) {
            const char *text = row->fields[c];
            const BtColumn *col = &schema->columns[c];
            BtValue *v = bt_table_cell(out, r, c);

            if (col->type == BT_TYPE_INT32) {
                BtIntResult res = bt_parse_int32(text, &v->i32);
                if (res != BT_INT_OK) {
                    const char *why = "is not a valid int32";
                    if (res == BT_INT_EMPTY)
                        why = "is empty (int32 required)";
                    else if (res == BT_INT_OVERFLOW)
                        why = "is outside the int32 range";
                    snprintf(msg, sizeof msg, "line %zu, column '%s': value \"%.*s%s\" %s",
                             row->line, col->name, quote_len(text, 40), text, more(text, 40), why);
                    add_error(errors, BT_ERR_VALIDATION, row->line, (long)c, msg);
                }
            } else { /* BT_TYPE_STRING */
                size_t len = strlen(text);
                if (len > BT_MAX_STRING_LEN) {
                    snprintf(msg, sizeof msg, "line %zu, column '%s': string is %zu bytes (limit %u)",
                             row->line, col->name, len, BT_MAX_STRING_LEN);
                    add_error(errors, BT_ERR_VALIDATION, row->line, (long)c, msg);
                    continue;
                }
                v->str = malloc(len + 1);
                if (v->str == NULL) {
                    add_error(errors, BT_ERR_NOMEM, row->line, (long)c, "out of memory");
                    bt_table_free(out);
                    return -1;
                }
                memcpy(v->str, text, len + 1); /* includes the '\0' */
                v->str_len = (uint16_t)len;
            }
        }
    }

    if (errors->total > 0) {
        bt_table_free(out);
        return -1;
    }
    return 0;
}

int bt_suggest_schema(const CsvTable *csv, BtSchema *out, BtError *err)
{
    bt_schema_init(out);
    if (csv->row_count == 0) {
        bt_error_set(err, BT_ERR_VALIDATION, 0, -1, "CSV is empty: header row is missing");
        return -1;
    }
    const CsvRow *header = &csv->rows[0];
    for (size_t c = 0; c < header->count; c++) {
        int all_int = csv->row_count > 1;
        for (size_t r = 1; r < csv->row_count && all_int; r++) {
            int32_t dummy;
            const CsvRow *row = &csv->rows[r];
            if (c >= row->count || bt_parse_int32(row->fields[c], &dummy) != BT_INT_OK)
                all_int = 0;
        }
        size_t name_len;
        const char *name = bt_trim_span(header->fields[c], &name_len); /* "id, name" -> "name" */
        if (bt_schema_add_column(out, name, name_len,
                                 all_int ? BT_TYPE_INT32 : BT_TYPE_STRING, err) < 0)
            return -1;
    }
    return 0;
}
