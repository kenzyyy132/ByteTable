#include "bt_error.h"

#include <stdarg.h>
#include <stdio.h>

void bt_error_clear(BtError *err)
{
    if (err == NULL)
        return;
    err->code = BT_OK;
    err->line = 0;
    err->column = -1;
    err->message[0] = '\0';
}

void bt_error_set(BtError *err, BtErrorCode code, size_t line, long column,
                  const char *fmt, ...)
{
    if (err == NULL)
        return;
    err->code = code;
    err->line = line;
    err->column = column;

    va_list args;
    va_start(args, fmt);
    /* vsnprintf never writes more than the buffer size and always adds '\0'. */
    vsnprintf(err->message, sizeof err->message, fmt, args);
    va_end(args);
}

void bt_error_list_clear(BtErrorList *list)
{
    list->count = 0;
    list->total = 0;
}

void bt_error_list_add(BtErrorList *list, const BtError *err)
{
    if (list->count < BT_MAX_REPORTED_ERRORS) {
        list->items[list->count] = *err; /* struct copy */
        list->count++;
    }
    list->total++;
}

const char *bt_error_code_name(BtErrorCode code)
{
    switch (code) {
    case BT_OK:             return "OK";
    case BT_ERR_IO:         return "IO";
    case BT_ERR_NOMEM:      return "NOMEM";
    case BT_ERR_LIMIT:      return "LIMIT";
    case BT_ERR_SCHEMA:     return "SCHEMA";
    case BT_ERR_CSV:        return "CSV";
    case BT_ERR_VALIDATION: return "VALIDATION";
    case BT_ERR_FORMAT:     return "FORMAT";
    }
    return "UNKNOWN";
}
