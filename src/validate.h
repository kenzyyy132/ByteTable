#ifndef VALIDATE_H
#define VALIDATE_H

#include <stdint.h>

#include "bt_error.h"
#include "csv.h"
#include "schema.h"
#include "table.h"

typedef enum {
    BT_INT_OK = 0,
    BT_INT_EMPTY,     /* "" or only a sign */
    BT_INT_INVALID,   /* a character that is not a digit */
    BT_INT_OVERFLOW   /* outside -2147483648 .. 2147483647 */
} BtIntResult;

/* Strict int32 parsing: optional '+' or '-', then digits only. No spaces. */
BtIntResult bt_parse_int32(const char *text, int32_t *out);

/* Check the CSV against the schema and build the typed table.
 *  - header (csv->rows[0]) must equal the schema names, in order
 *    (spaces and tabs around a name are ignored, as in bt_schema_parse)
 *  - each data row must have exactly column_count fields
 *  - INT32 fields must parse; STRING fields must be <= 65535 bytes
 * All errors are collected in *errors (up to BT_MAX_REPORTED_ERRORS kept).
 * Returns 0 and fills *out on success; -1 on any error (*out left empty). */
int bt_validate_csv(const CsvTable *csv, const BtSchema *schema,
                    BtTable *out, BtErrorList *errors);

/* Build a schema from the CSV header (names without surrounding spaces and
 * tabs). A column becomes INT32 if every
 * data value in it parses as int32 (and there is at least one row), else STRING. */
int bt_suggest_schema(const CsvTable *csv, BtSchema *out, BtError *err);

#endif /* VALIDATE_H */
