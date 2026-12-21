#ifndef CSV_H
#define CSV_H

#include <stddef.h>

#include "bt_error.h"

/* Data cells allowed in one table (protects memory, decision D5). Used by
 * csv.c, table.c and btbl_reader.c, so CSV and .btbl obey the same limit. */
#define BT_MAX_CELLS ((size_t)2000000)

/* One parsed record. fields[i] is a heap string owned by the row. */
typedef struct {
    char **fields;
    size_t count;
    size_t capacity;
    size_t start, end; /* original byte range [start,end), excluding record separator */
    size_t line;      /* line number where the record starts (1-based) */
} CsvRow;

/* All records. rows[0] is the header row. The table owns its rows. */
typedef struct {
    CsvRow *rows;
    size_t row_count;
    size_t capacity;
    size_t blank_lines; /* completely empty lines that were skipped */
} CsvTable;

/* Parse len bytes of CSV text (RFC 4180 style):
 *  - fields separated by ',' ; records end with LF, CRLF or CR
 *  - quoted fields may contain ',', '""' (one quote) and line breaks
 *  - the last record may end without a newline
 *  - completely empty lines are skipped (and counted in blank_lines), so in a
 *    one-column file an empty value must be written as ""
 *  - a line break inside a quoted field is stored as "\n" (also CRLF or CR),
 *    so LF and CRLF files give the same table
 *  - a UTF-8 BOM at the very start is skipped
 *  - at most BT_MAX_CELLS fields in the data rows (the header row is not
 *    counted: the same rule as bt_table_create)
 * On success *out owns everything (free with csv_free). On error *out is empty. */
int csv_parse(const char *data, size_t len, CsvTable *out, BtError *err);

/* Free all memory owned by table and reset it to empty. Safe on an empty table. */
void csv_free(CsvTable *table);

#endif /* CSV_H */
