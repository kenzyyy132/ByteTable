#include <stdlib.h>
#include <string.h>

#include "test_util.h"
#include "validate.h"

static BtErrorList g_errors; /* large struct: keep it off the stack */

/* Parse csv text + schema text and validate. Returns validate result. */
static int run_validate(const char *csv_text, const char *schema_text, BtTable *out)
{
    CsvTable csv;
    BtSchema schema;
    BtError err;
    if (csv_parse(csv_text, strlen(csv_text), &csv, &err) < 0)
        return -2;
    if (bt_schema_parse(schema_text, &schema, &err) < 0) {
        csv_free(&csv);
        return -3;
    }
    int rc = bt_validate_csv(&csv, &schema, out, &g_errors);
    csv_free(&csv);
    return rc;
}

void test_validate(void)
{
    int32_t v = 0;
    BtTable t;

    /* bt_parse_int32 */
    CHECK(bt_parse_int32("0", &v) == BT_INT_OK && v == 0);
    CHECK(bt_parse_int32("-17", &v) == BT_INT_OK && v == -17);
    CHECK(bt_parse_int32("+42", &v) == BT_INT_OK && v == 42);
    CHECK(bt_parse_int32("007", &v) == BT_INT_OK && v == 7);
    /* T-VAL-05 boundaries */
    CHECK(bt_parse_int32("2147483647", &v) == BT_INT_OK && v == INT32_MAX);
    CHECK(bt_parse_int32("-2147483648", &v) == BT_INT_OK && v == INT32_MIN);
    CHECK(bt_parse_int32("2147483648", &v) == BT_INT_OVERFLOW);
    CHECK(bt_parse_int32("-2147483649", &v) == BT_INT_OVERFLOW);
    CHECK(bt_parse_int32("99999999999999999999999", &v) == BT_INT_OVERFLOW);
    /* T-VAL-04 invalid / empty */
    CHECK(bt_parse_int32("", &v) == BT_INT_EMPTY);
    CHECK(bt_parse_int32("-", &v) == BT_INT_EMPTY);
    CHECK(bt_parse_int32("12x", &v) == BT_INT_INVALID);
    CHECK(bt_parse_int32(" 12", &v) == BT_INT_INVALID);
    CHECK(bt_parse_int32("12 ", &v) == BT_INT_INVALID);
    CHECK(bt_parse_int32("1.5", &v) == BT_INT_INVALID);
    CHECK(bt_parse_int32("--1", &v) == BT_INT_INVALID);

    /* valid table */
    CHECK(run_validate("id,name,grade\n101,Ahmed,90\n102,Mona,-5\n",
                       "id:int32,name:string,grade:int32", &t) == 0);
    CHECK(t.row_count == 2);
    CHECK(bt_table_cell(&t, 0, 0)->i32 == 101);
    CHECK(strcmp(bt_table_cell(&t, 1, 1)->str, "Mona") == 0);
    CHECK(bt_table_cell(&t, 1, 1)->str_len == 4);
    CHECK(bt_table_cell(&t, 1, 2)->i32 == -5);
    bt_table_free(&t);
    bt_table_free(&t); /* second free is safe */

    /* header only → 0 rows, valid */
    CHECK(run_validate("id\n", "id:int32", &t) == 0);
    CHECK(t.row_count == 0);
    bt_table_free(&t);

    /* empty CSV */
    CHECK(run_validate("", "id:int32", &t) == -1);
    CHECK(g_errors.total == 1);

    /* T-VAL-03 header mismatch (name and count) */
    CHECK(run_validate("id,nam\n1,a\n", "id:int32,name:string", &t) == -1);
    CHECK(g_errors.items[0].line == 1);
    CHECK(run_validate("id\n1\n", "id:int32,name:string", &t) == -1);

    /* T-VAL-01/02 missing and extra columns, reported with line numbers; all errors collected */
    CHECK(run_validate("a,b\n1,2\n3\n4,5,6\nx,7\n", "a:int32,b:int32", &t) == -1);
    CHECK(g_errors.total == 3);
    CHECK(g_errors.items[0].line == 3);
    CHECK(g_errors.items[1].line == 4);
    CHECK(g_errors.items[2].line == 5 && g_errors.items[2].column == 0);
    CHECK(t.values == NULL); /* table freed on failure */

    /* error list keeps 50, counts all */
    {
        size_t rows = 120;
        char *csv = malloc(8 + rows * 3);
        strcpy(csv, "a\n");
        for (size_t i = 0; i < rows; i++)
            strcat(csv, "x\n");
        CHECK(run_validate(csv, "a:int32", &t) == -1);
        CHECK(g_errors.total == rows);
        CHECK(g_errors.count == BT_MAX_REPORTED_ERRORS);
        free(csv);
    }

    /* T-VAL-06 string length limit: 65535 ok, 65536 rejected (never truncated) */
    {
        size_t n = 65536;
        char *csv = malloc(n + 16);
        strcpy(csv, "s\n");
        memset(csv + 2, 'a', n);
        strcpy(csv + 2 + n, "\n");
        CHECK(run_validate(csv, "s:string", &t) == -1);
        CHECK(g_errors.total == 1);
        csv[2 + n - 1] = '\n';
        csv[2 + n] = '\0'; /* now 65535 bytes */
        CHECK(run_validate(csv, "s:string", &t) == 0);
        CHECK(t.row_count == 1 && bt_table_cell(&t, 0, 0)->str_len == 65535);
        bt_table_free(&t);
        free(csv);
    }

    /* suggest schema */
    {
        CsvTable csv;
        BtSchema s;
        BtError err;
        const char *text = "id,name,score\n1,Ali,10\n2,Sara,x\n";
        CHECK(csv_parse(text, strlen(text), &csv, &err) == 0);
        CHECK(bt_suggest_schema(&csv, &s, &err) == 0);
        CHECK(s.column_count == 3);
        CHECK(s.columns[0].type == BT_TYPE_INT32);
        CHECK(s.columns[1].type == BT_TYPE_STRING);
        CHECK(s.columns[2].type == BT_TYPE_STRING);
        csv_free(&csv);
    }
}
