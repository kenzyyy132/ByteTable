#include "csv.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "schema.h" /* BT_MAX_COLUMNS */

/* ---------- growable text buffer for the field being parsed ---------- */

typedef struct {
    char *data;
    size_t len;
    size_t capacity;
} FieldBuf;

static int field_append(FieldBuf *fb, char c)
{
    if (fb->len + 1 >= fb->capacity) { /* keep room for the final '\0' */
        size_t new_cap = fb->capacity == 0 ? 64 : fb->capacity * 2;
        char *tmp = realloc(fb->data, new_cap);
        if (tmp == NULL)
            return -1; /* fb->data is still valid and will be freed by the caller */
        fb->data = tmp;
        fb->capacity = new_cap;
    }
    fb->data[fb->len++] = c;
    return 0;
}

/* ---------- rows and table ---------- */

static void row_free(CsvRow *row)
{
    for (size_t i = 0; i < row->count; i++)
        free(row->fields[i]);
    free(row->fields);
    row->fields = NULL;
    row->count = 0;
    row->capacity = 0;
}

/* Copy the current field text into a new string and append it to the row. */
static int row_push_field(CsvRow *row, const FieldBuf *fb)
{
    if (row->count == row->capacity) {
        size_t new_cap = row->capacity == 0 ? 8 : row->capacity * 2;
        char **tmp = realloc(row->fields, new_cap * sizeof *tmp);
        if (tmp == NULL)
            return -1;
        row->fields = tmp;
        row->capacity = new_cap;
    }
    char *copy = malloc(fb->len + 1);
    if (copy == NULL)
        return -1;
    if (fb->len > 0)
        memcpy(copy, fb->data, fb->len);
    copy[fb->len] = '\0';
    row->fields[row->count++] = copy;
    return 0;
}

/* Move row into the table (the table becomes the owner). */
static int table_push_row(CsvTable *t, CsvRow *row)
{
    if (t->row_count == t->capacity) {
        size_t new_cap = t->capacity == 0 ? 64 : t->capacity * 2;
        if (new_cap > SIZE_MAX / sizeof *t->rows)
            return -1; /* new_cap * sizeof would overflow */
        CsvRow *tmp = realloc(t->rows, new_cap * sizeof *tmp);
        if (tmp == NULL)
            return -1;
        t->rows = tmp;
        t->capacity = new_cap;
    }
    t->rows[t->row_count++] = *row; /* copy the struct: pointers move to the table */
    row->fields = NULL;              /* the local row no longer owns them */
    row->count = 0;
    row->capacity = 0;
    return 0;
}

void csv_free(CsvTable *table)
{
    for (size_t i = 0; i < table->row_count; i++)
        row_free(&table->rows[i]);
    free(table->rows);
    table->rows = NULL;
    table->row_count = 0;
    table->capacity = 0;
    table->blank_lines = 0;
}

/* ---------- the parser: a state machine over the bytes ---------- */

typedef enum {
    ST_FIELD_START,  /* at the beginning of a field */
    ST_UNQUOTED,     /* inside a field without quotes */
    ST_QUOTED,       /* inside "..." */
    ST_QUOTE_IN_QUOTED /* just saw '"' inside a quoted field: end or escaped quote? */
} CsvState;

int csv_parse(const char *data, size_t len, CsvTable *out, BtError *err)
{
    out->rows = NULL;
    out->row_count = 0;
    out->capacity = 0;
    out->blank_lines = 0;

    FieldBuf fb = {NULL, 0, 0};
    CsvRow row = {NULL, 0, 0, 1};
    CsvState state = ST_FIELD_START;
    size_t line = 1;          /* current line number */
    size_t quote_line = 0;    /* line where the current quoted field started */
    size_t total_cells = 0;
    size_t i = 0;

    /* Skip a UTF-8 byte order mark (Excel often writes one). */
    if (len >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF)
        i = 3;

    /* The two actions used by several states. They are macros (not functions)
     * because they jump to the shared clean-up code at "fail" / "nomem" at the
     * end, so every error path frees fb, row and out in one place. They use the
     * locals row, fb, out, err, total_cells and row_was_quoted. */
#define END_FIELD()                                                                   \
    do {                                                                              \
        if (row.count >= BT_MAX_COLUMNS) {                                            \
            bt_error_set(err, BT_ERR_LIMIT, row.line, -1,                             \
                         "line %zu: more than %d fields", row.line, BT_MAX_COLUMNS);   \
            goto fail;                                                                \
        }                                                                             \
        if (row_push_field(&row, &fb) < 0)                                            \
            goto nomem;                                                               \
        fb.len = 0;                                                                   \
    } while (0)

#define END_ROW()                                                                     \
    do {                                                                              \
        /* A line with one empty unquoted field is a blank line: skip it. */          \
        if (row.count == 1 && row.fields[0][0] == '\0' && !row_was_quoted) {          \
            row_free(&row);                                                           \
            out->blank_lines++;                                                       \
        } else {                                                                      \
            /* data rows count toward the cell limit, the header row does not */      \
            if (out->row_count > 0 && (total_cells += row.count) > BT_MAX_CELLS) {    \
                bt_error_set(err, BT_ERR_LIMIT, row.line, -1,                         \
                             "line %zu: more than %zu data fields in total",          \
                             row.line, BT_MAX_CELLS);                                 \
                goto fail;                                                            \
            }                                                                         \
            if (table_push_row(out, &row) < 0)                                        \
                goto nomem;                                                           \
        }                                                                             \
        row_was_quoted = 0;                                                           \
    } while (0)

    int row_was_quoted = 0; /* did this row contain any quoted field? */

    for (; i < len; i++) {
        char c = data[i];

        if (c == '\0') {
            bt_error_set(err, BT_ERR_CSV, line, -1, "line %zu: NUL byte in CSV (binary file?)", line);
            goto fail;
        }

        /* A record break is "\r\n", "\n" or a lone "\r". For CRLF, i++ skips
         * the '\n' now while c is still '\r': the pair is one line break,
         * counted once at the end of the loop body. */
        int is_newline = (c == '\n' || c == '\r');
        if (c == '\r' && i + 1 < len && data[i + 1] == '\n')
            i++;

        switch (state) {
        case ST_FIELD_START:
            if (c == '"') {
                state = ST_QUOTED;
                quote_line = line;
                row_was_quoted = 1;
            } else if (c == ',') {
                END_FIELD(); /* empty field */
            } else if (is_newline) {
                END_FIELD();
                END_ROW();
            } else {
                if (field_append(&fb, c) < 0)
                    goto nomem;
                state = ST_UNQUOTED;
            }
            break;

        case ST_UNQUOTED:
            if (c == ',') {
                END_FIELD();
                state = ST_FIELD_START;
            } else if (is_newline) {
                END_FIELD();
                END_ROW();
                state = ST_FIELD_START;
            } else if (c == '"') {
                bt_error_set(err, BT_ERR_CSV, line, (long)row.count,
                             "line %zu, field %zu: quote inside an unquoted field",
                             line, row.count + 1);
                goto fail;
            } else if (field_append(&fb, c) < 0) {
                goto nomem;
            }
            break;

        case ST_QUOTED:
            if (c == '"') {
                state = ST_QUOTE_IN_QUOTED;
            } else if (is_newline) {
                /* Line break inside quotes is part of the value. Keep "\r\n" as "\n". */
                if (field_append(&fb, '\n') < 0)
                    goto nomem;
            } else if (field_append(&fb, c) < 0) {
                goto nomem;
            }
            break;

        case ST_QUOTE_IN_QUOTED:
            if (c == '"') { /* "" means one literal quote */
                if (field_append(&fb, '"') < 0)
                    goto nomem;
                state = ST_QUOTED;
            } else if (c == ',') {
                END_FIELD();
                state = ST_FIELD_START;
            } else if (is_newline) {
                END_FIELD();
                END_ROW();
                state = ST_FIELD_START;
            } else {
                bt_error_set(err, BT_ERR_CSV, line, (long)row.count,
                             "line %zu, field %zu: unexpected character after closing quote",
                             line, row.count + 1);
                goto fail;
            }
            break;
        }

        if (is_newline) {
            line++;
            if (state == ST_FIELD_START)
                row.line = line; /* the next record starts on the new line */
        }
    }

    /* End of input. */
    if (state == ST_QUOTED) {
        bt_error_set(err, BT_ERR_CSV, quote_line, (long)row.count,
                     "line %zu: quoted field is never closed", quote_line);
        goto fail;
    }
    if (state != ST_FIELD_START || row.count > 0) {
        /* last record without a final newline (or ending with ',') */
        END_FIELD();
        END_ROW();
    }

#undef END_FIELD
#undef END_ROW

    free(fb.data);
    return 0;

nomem:
    bt_error_set(err, BT_ERR_NOMEM, line, -1, "out of memory while parsing CSV (line %zu)", line);
fail:
    free(fb.data);
    row_free(&row);
    csv_free(out);
    return -1;
}
