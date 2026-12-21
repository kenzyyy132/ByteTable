#include <stdlib.h>
#include <string.h>

#include "btbl.h"
#include "test_util.h"
#include "validate.h"

static BtErrorList g_errors;

static int make_table(const char *csv_text, const char *schema_text, BtTable *out)
{
    CsvTable csv;
    BtSchema schema;
    BtError err;
    if (csv_parse(csv_text, strlen(csv_text), &csv, &err) < 0)
        return -1;
    if (bt_schema_parse(schema_text, &schema, &err) < 0) {
        csv_free(&csv);
        return -1;
    }
    int rc = bt_validate_csv(&csv, &schema, out, &g_errors);
    csv_free(&csv);
    return rc;
}

/* The exact bytes from docs/BINARY_FORMAT.md (written by hand, NOT by our writer). */
static const uint8_t expected_bytes[] = {
    0x42, 0x54, 0x42, 0x4C, 0x01, 0x00, 0x03, 0x00, 0x02, 0x00, 0x00, 0x00,
    0x01, 0x02, 0x69, 0x64,
    0x02, 0x04, 0x6E, 0x61, 0x6D, 0x65,
    0x01, 0x05, 0x67, 0x72, 0x61, 0x64, 0x65,
    0x65, 0x00, 0x00, 0x00, 0x05, 0x00, 0x41, 0x68, 0x6D, 0x65, 0x64, 0x5A, 0x00, 0x00, 0x00,
    0x66, 0x00, 0x00, 0x00, 0x04, 0x00, 0x4D, 0x6F, 0x6E, 0x61, 0x55, 0x00, 0x00, 0x00,
};

void test_btbl(void)
{
    BtTable t, back;
    BtError err;
    uint8_t *data;
    size_t len;

    /* The same dimensions can hide a wrong value or a different schema. */
    CHECK(make_table("n,s\n-2147483648,ك\n2147483647,\n-1,x\n0,y\n",
                     "n:int32,s:string", &t) == 0);
    CHECK(btbl_encode(&t, &data, &len, &err) == 0);
    const uint8_t records[] = {
        0,0,0,128, 2,0,0xd9,0x83, 255,255,255,127, 0,0,
        255,255,255,255, 1,0,'x', 0,0,0,0, 1,0,'y'
    };
    CHECK(len == 18 + sizeof records && !memcmp(data + 18, records, sizeof records));
    CHECK(btbl_field_size(&t, 0, 1) == 4 && btbl_field_size(&t, 1, 1) == 2);
    CHECK(btbl_decode(data, len, &back, NULL, &err) == 0);
    CHECK(bt_table_equal(&t, &back));
    bt_table_cell(&back, 2, 0)->i32 = 1;
    CHECK(!bt_table_equal(&t, &back));
    bt_table_cell(&back, 2, 0)->i32 = -1;
    bt_table_cell(&back, 2, 1)->str[0] = 'z';
    CHECK(!bt_table_equal(&t, &back));
    bt_table_cell(&back, 2, 1)->str[0] = 'x';
    back.schema.columns[0].name[0] = 'm';
    CHECK(!bt_table_equal(&t, &back));
    free(data);
    bt_table_free(&back);
    bt_table_free(&t);

    /* T-BIN-01 known-byte fixture */
    CHECK(make_table("id,name,grade\n101,Ahmed,90\n102,Mona,85\n",
                     "id:int32,name:string,grade:int32", &t) == 0);
    CHECK(btbl_encode(&t, &data, &len, &err) == 0);
    CHECK(len == sizeof expected_bytes);
    CHECK(len == sizeof expected_bytes && memcmp(data, expected_bytes, len) == 0);
    free(data);
    bt_table_free(&t);

    /* decode the hand-written bytes */
    BtFileLayout layout;
    CHECK(btbl_decode(expected_bytes, sizeof expected_bytes, &back, &layout, &err) == 0);
    CHECK(back.row_count == 2 && back.schema.column_count == 3);
    CHECK(strcmp(back.schema.columns[2].name, "grade") == 0);
    CHECK(bt_table_cell(&back, 0, 0)->i32 == 101);
    CHECK(strcmp(bt_table_cell(&back, 0, 1)->str, "Ahmed") == 0);
    CHECK(bt_table_cell(&back, 1, 2)->i32 == 85);
    CHECK(layout.header_size == 12 && layout.schema_size == 17 && layout.records_size == 29);
    bt_table_free(&back);

    /* T-BIN-03 truncated at EVERY length 0..57: always an error, never a crash.
     * A fresh heap copy of exactly n bytes lets ASan catch any read past the end. */
    int all_rejected = 1;
    for (size_t n = 0; n < sizeof expected_bytes; n++) {
        uint8_t *copy = malloc(n > 0 ? n : 1);
        if (copy == NULL) {
            all_rejected = 0; /* cannot run this case: count it as a failure */
            break;
        }
        memcpy(copy, expected_bytes, n);
        if (btbl_decode(copy, n, &back, NULL, &err) != -1 || err.code != BT_ERR_FORMAT)
            all_rejected = 0;
        free(copy);
    }
    CHECK(all_rejected);

    /* T-BIN-04 trailing byte */
    {
        uint8_t extra[sizeof expected_bytes + 1];
        memcpy(extra, expected_bytes, sizeof expected_bytes);
        extra[sizeof expected_bytes] = 0xAA;
        CHECK(btbl_decode(extra, sizeof extra, &back, NULL, &err) == -1);
    }

    /* T-BIN-02 bad magic, bad version, unknown type, zero columns */
    {
        uint8_t bad[sizeof expected_bytes];
        memcpy(bad, expected_bytes, sizeof bad);
        bad[0] = 'X';
        CHECK(btbl_decode(bad, sizeof bad, &back, NULL, &err) == -1);
        memcpy(bad, expected_bytes, sizeof bad);
        bad[4] = 2; /* version 2 */
        CHECK(btbl_decode(bad, sizeof bad, &back, NULL, &err) == -1);
        memcpy(bad, expected_bytes, sizeof bad);
        bad[12] = 9; /* type code 9 */
        CHECK(btbl_decode(bad, sizeof bad, &back, NULL, &err) == -1);
        memcpy(bad, expected_bytes, sizeof bad);
        bad[6] = 0; /* 0 columns */
        CHECK(btbl_decode(bad, sizeof bad, &back, NULL, &err) == -1);
    }

    /* T-BIN-05 huge row_count with a tiny file: rejected before allocating */
    {
        uint8_t bad[sizeof expected_bytes];
        memcpy(bad, expected_bytes, sizeof bad);
        bad[8] = bad[9] = bad[10] = bad[11] = 0xFF; /* 4294967295 rows */
        CHECK(btbl_decode(bad, sizeof bad, &back, NULL, &err) == -1);
        CHECK(err.code == BT_ERR_FORMAT);
    }

    /* T-BIN-06 a NUL byte inside a string is rejected by the reader and the writer:
     * CSV text cannot contain one, and a decoded string must print in full */
    {
        static const uint8_t nul_str[] = {
            0x42, 0x54, 0x42, 0x4C, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, /* 1 col, 1 row */
            0x02, 0x01, 0x73,                                                       /* STRING "s" */
            0x03, 0x00, 0x61, 0x00, 0x62,                                           /* "a\0b" */
        };
        CHECK(btbl_decode(nul_str, sizeof nul_str, &back, NULL, &err) == -1);
        CHECK(err.code == BT_ERR_FORMAT && err.line == 1);
        CHECK(make_table("s\nab\n", "s:string", &t) == 0);
        bt_table_cell(&t, 0, 0)->str[1] = '\0'; /* now "a\0" with str_len 2 */
        CHECK(btbl_encode(&t, &data, &len, &err) == -1 && data == NULL);
        bt_table_free(&t);
    }

    /* T-BIN-07 the writer refuses a file larger than BT_MAX_FILE_SIZE (64 MiB),
     * because no reader would accept it: 1025 strings of 65535 bytes = 67 MB.
     * All cells point at ONE buffer to keep the test small; the pointers are
     * reset before bt_table_free so the buffer is freed only once. */
    {
        BtSchema s;
        size_t rows = 1025;
        CHECK(bt_schema_parse("s:string", &s, &err) == 0);
        CHECK(bt_table_create(&t, &s, rows, &err) == 0);
        char *big = malloc(65535);
        CHECK(big != NULL);
        if (big != NULL) {
            memset(big, 'x', 65535);
            for (size_t r = 0; r < rows; r++) {
                bt_table_cell(&t, r, 0)->str = big;
                bt_table_cell(&t, r, 0)->str_len = 65535;
            }
            CHECK(btbl_encode(&t, &data, &len, &err) == -1 && err.code == BT_ERR_LIMIT && data == NULL);
            for (size_t r = 0; r < rows; r++)
                bt_table_cell(&t, r, 0)->str = NULL;
            free(big);
        }
        bt_table_free(&t);
    }

    /* bt_hex_line with offset past the end prints no bytes (no wrap-around read) */
    {
        char hl[96];
        bt_hex_line(expected_bytes, 4, 16, hl, sizeof hl);
        CHECK(strncmp(hl, "00000010", 8) == 0 && strstr(hl, "||") != NULL);
    }

    /* T-RT-01 round trip: negatives, limits, empty strings, quotes, UTF-8, multiline */
    {
        const char *csv = "n,s\n"
                          "-1,\"\"\n"
                          "2147483647,\"a,b \"\"q\"\"\"\n"
                          "-2147483648,\xd8\xb3\xd9\x84\xd8\xa7\xd9\x85\n"
                          "0,\"two\nlines\"\n";
        CHECK(make_table(csv, "n:int32,s:string", &t) == 0);
        CHECK(btbl_encode(&t, &data, &len, &err) == 0);
        CHECK(btbl_decode(data, len, &back, NULL, &err) == 0);
        int equal = back.row_count == t.row_count;
        for (size_t r = 0; equal && r < t.row_count; r++) {
            const BtValue *a0 = bt_table_cell(&t, r, 0), *b0 = bt_table_cell(&back, r, 0);
            const BtValue *a1 = bt_table_cell(&t, r, 1), *b1 = bt_table_cell(&back, r, 1);
            equal = a0->i32 == b0->i32 && a1->str_len == b1->str_len &&
                    memcmp(a1->str, b1->str, a1->str_len) == 0;
        }
        CHECK(equal);
        CHECK(bt_table_cell(&back, 0, 0)->i32 == -1);
        CHECK(bt_table_cell(&back, 2, 0)->i32 == INT32_MIN);
        CHECK(strcmp(bt_table_cell(&back, 1, 1)->str, "a,b \"q\"") == 0);
        /* -1 is stored as FF FF FF FF right after the 12-byte header + schema (2+1 + 2+1) */
        CHECK(data[18] == 0xFF && data[19] == 0xFF && data[20] == 0xFF && data[21] == 0xFF);
        free(data);
        bt_table_free(&t);
        bt_table_free(&back);
    }

    /* zero-row table round trip */
    CHECK(make_table("id\n", "id:int32", &t) == 0);
    CHECK(btbl_encode(&t, &data, &len, &err) == 0);
    CHECK(len == 12 + 2 + 2);
    CHECK(btbl_decode(data, len, &back, NULL, &err) == 0 && back.row_count == 0);
    free(data);
    bt_table_free(&t);
    bt_table_free(&back);

    /* hex line format */
    char line[96];
    bt_hex_line(expected_bytes, sizeof expected_bytes, 0, line, sizeof line);
    CHECK(strncmp(line, "00000000  42 54 42 4c 01 00 03 00  02 00 00 00 01 02 69 64  |BTBL..........id|", 80) == 0);
}
