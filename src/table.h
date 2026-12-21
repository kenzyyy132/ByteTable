#ifndef TABLE_H
#define TABLE_H

#include <stddef.h>
#include <stdint.h>

#include "bt_error.h"
#include "schema.h"

/* One typed cell. For INT32 only i32 is used; for STRING only str/str_len.
 * str is a heap copy owned by the table, NUL-terminated, str_len <= 65535,
 * with no NUL byte inside (CSV cannot contain one, the reader rejects one),
 * so strlen(str) == str_len. */
typedef struct {
    int32_t i32;
    uint16_t str_len;
    char *str;
} BtValue;

#define BT_MAX_STRING_LEN 65535u

/* A typed table: schema + row_count * column_count values in row-major order
 * (all values of row 0, then row 1, ...). The table owns values and strings. */
typedef struct {
    BtSchema schema;
    size_t row_count;
    BtValue *values;
} BtTable;

/* Copy the schema and allocate zeroed values (str = NULL) for row_count rows.
 * Checks rows * columns against BT_MAX_CELLS and size_t overflow. */
int bt_table_create(BtTable *t, const BtSchema *schema, size_t row_count, BtError *err);

/* Pointer to the cell at (row, col). Caller guarantees the indexes are valid. */
BtValue *bt_table_cell(BtTable *t, size_t row, size_t col);
const BtValue *bt_table_cell_const(const BtTable *t, size_t row, size_t col);

/* Free all strings and the value array. Safe to call twice / on a zeroed table. */
void bt_table_free(BtTable *t);

/* Compare complete, valid tables, including names, types and every value. */
int bt_table_equal(const BtTable *a, const BtTable *b);

#endif /* TABLE_H */
