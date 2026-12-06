#include <string.h>

#include "schema.h"
#include "test_util.h"

void test_schema(void)
{
    BtSchema s;
    BtError err;

    /* T-SCH-01 valid schema with spaces around tokens */
    CHECK(bt_schema_parse("id:int32, name : string ,grade:int32", &s, &err) == 0);
    CHECK(s.column_count == 3);
    CHECK(strcmp(s.columns[1].name, "name") == 0);
    CHECK(s.columns[1].type == BT_TYPE_STRING);
    CHECK(s.columns[2].type == BT_TYPE_INT32);

    /* format gives back the canonical text */
    char buf[128];
    CHECK(bt_schema_format(&s, buf, sizeof buf) == 0);
    CHECK(strcmp(buf, "id:int32,name:string,grade:int32") == 0);
    CHECK(bt_schema_format(&s, buf, 5) == -1); /* too small: reported, not overflowed */

    /* T-SCH-02 unknown type */
    CHECK(bt_schema_parse("id:float", &s, &err) == -1);
    CHECK(err.code == BT_ERR_SCHEMA);

    /* T-SCH-03 duplicate name */
    CHECK(bt_schema_parse("a:int32,a:string", &s, &err) == -1);

    /* T-SCH-04 empty name, missing colon, empty text, trailing comma */
    CHECK(bt_schema_parse(":int32", &s, &err) == -1);
    CHECK(bt_schema_parse("id", &s, &err) == -1);
    CHECK(bt_schema_parse("", &s, &err) == -1);
    CHECK(bt_schema_parse("id:int32,", &s, &err) == -1);

    /* T-SCH-05 limits: 64-byte name ok, 65 bytes rejected; 256 columns ok, 257 rejected */
    char name[70];
    memset(name, 'x', 65);
    bt_schema_init(&s);
    CHECK(bt_schema_add_column(&s, name, 64, BT_TYPE_INT32, &err) == 0);
    CHECK(bt_schema_add_column(&s, name, 65, BT_TYPE_INT32, &err) == -1);

    bt_schema_init(&s);
    int all_ok = 1;
    for (int i = 0; i < BT_MAX_COLUMNS; i++) {
        char n[16];
        snprintf(n, sizeof n, "c%d", i);
        if (bt_schema_add_column(&s, n, strlen(n), BT_TYPE_STRING, &err) != 0)
            all_ok = 0;
    }
    CHECK(all_ok);
    CHECK(bt_schema_add_column(&s, "extra", 5, BT_TYPE_STRING, &err) == -1);
    CHECK(err.code == BT_ERR_SCHEMA);

    /* a name never starts or ends with a space, nor starts with a BOM: header fields
     * are trimmed first, so the schema text always gives back the same names */
    {
        BtSchema s;
        BtError err;
        size_t n;
        bt_schema_init(&s);
        CHECK(bt_schema_add_column(&s, " id", 3, BT_TYPE_INT32, &err) == -1);
        CHECK(bt_schema_add_column(&s, "id ", 3, BT_TYPE_INT32, &err) == -1);
        CHECK(bt_schema_add_column(&s, " ", 1, BT_TYPE_INT32, &err) == -1);
        CHECK(bt_schema_add_column(&s, "\xef\xbb\xbfid", 5, BT_TYPE_INT32, &err) == -1);
        CHECK(bt_schema_add_column(&s, "first name", 10, BT_TYPE_STRING, &err) == 0);
        const char *p = bt_trim_span(" \t name \t", &n);
        CHECK(n == 4 && memcmp(p, "name", 4) == 0);
        p = bt_trim_span("   ", &n);
        CHECK(n == 0);
    }

    /* control character in name rejected; UTF-8 and spaces allowed */
    bt_schema_init(&s);
    CHECK(bt_schema_add_column(&s, "a\tb", 3, BT_TYPE_INT32, &err) == -1);
    CHECK(bt_schema_add_column(&s, "First Name", 10, BT_TYPE_STRING, &err) == 0);
    CHECK(bt_schema_add_column(&s, "\xd8\xa7\xd8\xb3\xd9\x85", 6, BT_TYPE_STRING, &err) == 0);
}
