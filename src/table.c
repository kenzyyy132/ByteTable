#include "table.h"

#include <stdlib.h>
#include <string.h>

#include "csv.h" /* BT_MAX_CELLS */

int bt_table_create(BtTable *t, const BtSchema *schema, size_t row_count, BtError *err)
{
    t->schema = *schema; /* struct copy: the table has its own schema */
    t->row_count = 0;
    t->values = NULL;

    size_t cols = schema->column_count;
    if (cols == 0) {
        bt_error_set(err, BT_ERR_SCHEMA, 0, -1, "schema has no columns");
        return -1;
    }
    /* Guard the multiplication before doing it (Tutorial 3). */
    if (row_count > BT_MAX_CELLS / cols) {
        bt_error_set(err, BT_ERR_LIMIT, 0, -1, "%zu rows x %zu columns exceeds the %zu cell limit",
                     row_count, cols, BT_MAX_CELLS);
        return -1;
    }
    size_t cells = row_count * cols;
    if (cells > 0) {
        /* calloc zeroes the memory: every str starts as NULL, so free is always safe. */
        t->values = calloc(cells, sizeof *t->values);
        if (t->values == NULL) {
            bt_error_set(err, BT_ERR_NOMEM, 0, -1, "out of memory for %zu cells", cells);
            return -1;
        }
    }
    t->row_count = row_count;
    return 0;
}

BtValue *bt_table_cell(BtTable *t, size_t row, size_t col)
{
    return &t->values[row * t->schema.column_count + col];
}

const BtValue *bt_table_cell_const(const BtTable *t, size_t row, size_t col)
{
    return &t->values[row * t->schema.column_count + col];
}

void bt_table_free(BtTable *t)
{
    if (t->values != NULL) {
        size_t cells = t->row_count * t->schema.column_count;
        for (size_t i = 0; i < cells; i++)
            free(t->values[i].str); /* free(NULL) is allowed */
        free(t->values);
    }
    t->values = NULL;
    t->row_count = 0;
}

int bt_table_equal(const BtTable *a, const BtTable *b)
{
    size_t cols = a->schema.column_count;
    if (a->row_count != b->row_count || cols != b->schema.column_count)
        return 0;
    for (size_t c = 0; c < cols; c++) {
        const BtColumn *left = &a->schema.columns[c];
        const BtColumn *right = &b->schema.columns[c];
        if (left->type != right->type || strcmp(left->name, right->name) != 0)
            return 0;
    }
    for (size_t r = 0; r < a->row_count; r++) {
        for (size_t c = 0; c < cols; c++) {
            const BtValue *x = bt_table_cell_const(a, r, c);
            const BtValue *y = bt_table_cell_const(b, r, c);
            if (a->schema.columns[c].type == BT_TYPE_INT32) {
                if (x->i32 != y->i32)
                    return 0;
            } else if (x->str_len != y->str_len ||
                       (x->str_len && memcmp(x->str, y->str, x->str_len) != 0)) {
                return 0;
            }
        }
    }
    return 1;
}
