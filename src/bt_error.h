#ifndef BT_ERROR_H
#define BT_ERROR_H

#include <stddef.h>

/* Error categories. The CLI maps them to exit codes. */
typedef enum {
    BT_OK = 0,
    BT_ERR_IO,          /* open/read/write/rename failed (errno text in message) */
    BT_ERR_NOMEM,       /* malloc/realloc returned NULL */
    BT_ERR_LIMIT,       /* a size limit was exceeded (file, cells, columns) */
    BT_ERR_SCHEMA,      /* invalid schema definition */
    BT_ERR_CSV,         /* malformed CSV syntax */
    BT_ERR_VALIDATION,  /* CSV value does not match the schema */
    BT_ERR_FORMAT       /* invalid or corrupted .btbl file */
} BtErrorCode;

#define BT_ERROR_MSG_SIZE 256

/* One error. line = 0 when there is no line, column = -1 when there is no column. */
typedef struct {
    BtErrorCode code;
    size_t line;
    long column;
    char message[BT_ERROR_MSG_SIZE];
} BtError;

/* Validation keeps up to this many errors; "total" counts all of them. */
#define BT_MAX_REPORTED_ERRORS 50

typedef struct {
    BtError items[BT_MAX_REPORTED_ERRORS];
    size_t count;   /* stored errors (<= BT_MAX_REPORTED_ERRORS) */
    size_t total;   /* all errors found */
} BtErrorList;

/* Reset err to "no error". err may be NULL. */
void bt_error_clear(BtError *err);

/* Fill err (if not NULL) with a printf-style message. Long messages are cut
 * at BT_ERROR_MSG_SIZE - 1 characters, but always NUL-terminated. */
void bt_error_set(BtError *err, BtErrorCode code, size_t line, long column,
                  const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 5, 6)))
#endif
    ;

void bt_error_list_clear(BtErrorList *list);
void bt_error_list_add(BtErrorList *list, const BtError *err);

/* Short name of a code, for example "VALIDATION". */
const char *bt_error_code_name(BtErrorCode code);

#endif /* BT_ERROR_H */
