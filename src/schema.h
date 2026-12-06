#ifndef SCHEMA_H
#define SCHEMA_H

#include <stddef.h>

#include "bt_error.h"

#define BT_MAX_COLUMNS 256
#define BT_MAX_NAME_LEN 64

/* Type codes are written to the .btbl file, so their values must never change. */
typedef enum {
    BT_TYPE_INT32 = 1,
    BT_TYPE_STRING = 2
} BtType;

typedef struct {
    char name[BT_MAX_NAME_LEN + 1]; /* NUL-terminated, 1..64 bytes */
    BtType type;
} BtColumn;

/* Fixed-size array: a schema needs no heap memory and no free function. */
typedef struct {
    BtColumn columns[BT_MAX_COLUMNS];
    size_t column_count;
} BtSchema;

void bt_schema_init(BtSchema *schema);

/* Append one column after checking: name length 1..64, no control characters,
 * no ',' or ':' (they separate the schema text), no space at the start or end,
 * no UTF-8 byte order mark at the start, unique name, column limit.
 * name does not need to be NUL-terminated: name_len bytes are used. */
int bt_schema_add_column(BtSchema *schema, const char *name, size_t name_len,
                         BtType type, BtError *err);

/* Parse text such as "id:int32, name:string". Spaces around names and types
 * are ignored. Returns 0 or -1 (err filled). */
int bt_schema_parse(const char *text, BtSchema *out, BtError *err);

/* s without the spaces and tabs around it: returns the start, *len the length.
 * CSV header fields are trimmed this way before they become column names. */
const char *bt_trim_span(const char *s, size_t *len);

/* Write the schema back as "id:int32,name:string" into buf (capacity cap).
 * Returns 0, or -1 if buf is too small. */
int bt_schema_format(const BtSchema *schema, char *buf, size_t cap);

/* "int32" / "string". Returns "unknown" for invalid values. */
const char *bt_type_name(BtType type);

/* Is code a known type code (as read from a file)? */
int bt_type_is_valid(int code);

#endif /* SCHEMA_H */
