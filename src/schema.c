#include "schema.h"

#include <stdio.h>
#include <string.h>

void bt_schema_init(BtSchema *schema)
{
    schema->column_count = 0;
}

const char *bt_type_name(BtType type)
{
    switch (type) {
    case BT_TYPE_INT32:  return "int32";
    case BT_TYPE_STRING: return "string";
    }
    return "unknown";
}

int bt_type_is_valid(int code)
{
    return code == BT_TYPE_INT32 || code == BT_TYPE_STRING;
}

int bt_schema_add_column(BtSchema *schema, const char *name, size_t name_len,
                         BtType type, BtError *err)
{
    if (schema->column_count >= BT_MAX_COLUMNS) {
        bt_error_set(err, BT_ERR_SCHEMA, 0, -1, "too many columns (limit %d)", BT_MAX_COLUMNS);
        return -1;
    }
    if (name_len == 0) {
        bt_error_set(err, BT_ERR_SCHEMA, 0, (long)schema->column_count,
                     "column %zu has an empty name", schema->column_count + 1);
        return -1;
    }
    if (name_len > BT_MAX_NAME_LEN) {
        bt_error_set(err, BT_ERR_SCHEMA, 0, (long)schema->column_count,
                     "column %zu name is %zu bytes (limit %d)",
                     schema->column_count + 1, name_len, BT_MAX_NAME_LEN);
        return -1;
    }
    if (name[0] == ' ' || name[name_len - 1] == ' ') {
        bt_error_set(err, BT_ERR_SCHEMA, 0, (long)schema->column_count,
                     "column %zu name starts or ends with a space", schema->column_count + 1);
        return -1;
    }
    if (name_len >= 3 && (unsigned char)name[0] == 0xEF && (unsigned char)name[1] == 0xBB &&
        (unsigned char)name[2] == 0xBF) {
        bt_error_set(err, BT_ERR_SCHEMA, 0, (long)schema->column_count,
                     "column %zu name starts with a byte order mark (EF BB BF)",
                     schema->column_count + 1);
        return -1;
    }
    for (size_t i = 0; i < name_len; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7F || c == ',' || c == ':') {
            bt_error_set(err, BT_ERR_SCHEMA, 0, (long)schema->column_count,
                         "column %zu name contains an invalid character (code %u)",
                         schema->column_count + 1, (unsigned)c);
            return -1;
        }
    }
    if (!bt_type_is_valid((int)type)) {
        bt_error_set(err, BT_ERR_SCHEMA, 0, (long)schema->column_count,
                     "column %zu has an unknown type", schema->column_count + 1);
        return -1;
    }
    for (size_t i = 0; i < schema->column_count; i++) {
        const char *other = schema->columns[i].name;
        if (strlen(other) == name_len && memcmp(other, name, name_len) == 0) {
            bt_error_set(err, BT_ERR_SCHEMA, 0, (long)schema->column_count,
                         "duplicate column name '%s'", other);
            return -1;
        }
    }

    BtColumn *col = &schema->columns[schema->column_count];
    memcpy(col->name, name, name_len);
    col->name[name_len] = '\0'; /* always terminate: name_len <= 64 < sizeof name */
    col->type = type;
    schema->column_count++;
    return 0;
}

const char *bt_trim_span(const char *s, size_t *len)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t'))
        n--;
    while (n > 0 && (*s == ' ' || *s == '\t')) {
        s++;
        n--;
    }
    *len = n;
    return s;
}

/* Move [*start, *end) inward past spaces and tabs. */
static void trim(const char **start, const char **end)
{
    while (*start < *end && (**start == ' ' || **start == '\t'))
        (*start)++;
    while (*end > *start && ((*end)[-1] == ' ' || (*end)[-1] == '\t'))
        (*end)--;
}

int bt_schema_parse(const char *text, BtSchema *out, BtError *err)
{
    bt_schema_init(out);
    const char *p = text;

    for (;;) {
        /* One item is everything up to the next ',' or the end of the text. */
        const char *item_end = strchr(p, ',');
        if (item_end == NULL)
            item_end = p + strlen(p);

        const char *colon = memchr(p, ':', (size_t)(item_end - p));
        if (colon == NULL) {
            bt_error_set(err, BT_ERR_SCHEMA, 0, (long)out->column_count,
                         "column %zu: expected 'name:type'", out->column_count + 1);
            return -1;
        }

        const char *name_start = p, *name_end = colon;
        const char *type_start = colon + 1, *type_end = item_end;
        trim(&name_start, &name_end);
        trim(&type_start, &type_end);

        size_t type_len = (size_t)(type_end - type_start);
        BtType type;
        if (type_len == 5 && memcmp(type_start, "int32", 5) == 0) {
            type = BT_TYPE_INT32;
        } else if (type_len == 6 && memcmp(type_start, "string", 6) == 0) {
            type = BT_TYPE_STRING;
        } else {
            bt_error_set(err, BT_ERR_SCHEMA, 0, (long)out->column_count,
                         "column %zu: unknown type '%.*s' (use int32 or string)",
                         out->column_count + 1, (int)type_len, type_start);
            return -1;
        }

        if (bt_schema_add_column(out, name_start, (size_t)(name_end - name_start), type, err) < 0)
            return -1;

        if (*item_end == '\0')
            break;
        p = item_end + 1; /* skip the ',' */
    }
    return 0;
}

int bt_schema_format(const BtSchema *schema, char *buf, size_t cap)
{
    size_t used = 0;
    if (cap == 0)
        return -1;
    buf[0] = '\0';
    for (size_t i = 0; i < schema->column_count; i++) {
        int n = snprintf(buf + used, cap - used, "%s%s:%s", i > 0 ? "," : "",
                         schema->columns[i].name, bt_type_name(schema->columns[i].type));
        if (n < 0 || (size_t)n >= cap - used)
            return -1; /* truncated */
        used += (size_t)n;
    }
    return 0;
}
