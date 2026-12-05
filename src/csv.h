#ifndef CSV_H
#define CSV_H

#include <stddef.h>

#include "bt_error.h"

/* Total fields allowed in one CSV (protects memory, decision D5). */
#define BT_MAX_CELLS ((size_t)2000000)

/* One parsed record. fields[i] is a heap string owned by the row. */
typedef struct {
    char **fields;
    size_t count;
    size_t capacity;
    size_t line;      /* line number where the record starts (1-based) */
} CsvRow;

/* All records. rows[0] is the header row. The table owns its rows. */
typedef struct {
    CsvRow *rows;
    size_t row_count;
    size_t capacity;
} CsvTable;

/* Parse len bytes of CSV text (RFC 4180 style):
 *  - fields separated by ',' ; records end with LF, CRLF or CR
 *  - quoted fields may contain ',', '""' (one quote) and line breaks
 *  - the last record may end without a newline
 *  - completely empty lines are skipped; a UTF-8 BOM at the start is skipped
 * On success *out owns everything (free with csv_free). On error *out is empty. */
int csv_parse(const char *data, size_t len, CsvTable *out, BtError *err);

/* Free all memory owned by table and reset it to empty. Safe on an empty table. */
void csv_free(CsvTable *table);

#endif /* CSV_H */
