#include <string.h>

#include "csv.h"
#include "test_util.h"

/* Parse a C string literal (length taken with sizeof - 1, so '\0' bytes count). */
#define PARSE(lit, table, err) csv_parse((lit), sizeof(lit) - 1, (table), (err))

static int field_is(const CsvTable *t, size_t r, size_t c, const char *expected)
{
    return r < t->row_count && c < t->rows[r].count && strcmp(t->rows[r].fields[c], expected) == 0;
}

void test_csv(void)
{
    const char input[] = "\xEF\xBB\xBFh\r\n\n\"a,\r\nb\"\"c\"\r\nx,";
    CsvTable spans;
    BtError problem;
    CHECK(csv_parse(input, sizeof input - 1, &spans, &problem) == 0);
    CHECK(spans.row_count == 3 && spans.rows[0].start == 3 && spans.rows[0].end == 4);
    CHECK(spans.row_count == 3 && spans.rows[1].start == 7 && spans.rows[1].end == 17);
    CHECK(spans.row_count == 3 && spans.rows[2].end == sizeof input - 1);
    csv_free(&spans);

    CsvTable t;
    BtError err;

    /* T-CSV-01 simple LF */
    CHECK(PARSE("id,name\n1,Ahmed\n2,Mona\n", &t, &err) == 0);
    CHECK(t.row_count == 3);
    CHECK(field_is(&t, 0, 1, "name"));
    CHECK(field_is(&t, 2, 1, "Mona"));
    CHECK(t.rows[2].line == 3);
    csv_free(&t);

    /* T-CSV-02 CRLF and T-CSV-03 no final newline */
    CHECK(PARSE("id,name\r\n1,Ahmed\r\n2,Mona", &t, &err) == 0);
    CHECK(t.row_count == 3);
    CHECK(field_is(&t, 1, 1, "Ahmed")); /* no '\r' left in the value */
    CHECK(field_is(&t, 2, 1, "Mona"));
    csv_free(&t);

    /* T-CSV-04 quoted comma, T-CSV-05 escaped quote */
    CHECK(PARSE("a,b\n\"Cairo, EG\",\"say \"\"hi\"\"\"\n", &t, &err) == 0);
    CHECK(field_is(&t, 1, 0, "Cairo, EG"));
    CHECK(field_is(&t, 1, 1, "say \"hi\""));
    csv_free(&t);

    /* T-CSV-06 newline inside quotes; line numbers keep counting */
    CHECK(PARSE("a,b\n\"line1\r\nline2\",x\ny,z\n", &t, &err) == 0);
    CHECK(t.row_count == 3);
    CHECK(field_is(&t, 1, 0, "line1\nline2"));
    CHECK(t.rows[2].line == 4);
    csv_free(&t);

    /* T-CSV-07 unterminated quote → error with the line where it opened */
    CHECK(PARSE("a\n\"open\nmore\n", &t, &err) == -1);
    CHECK(err.code == BT_ERR_CSV);
    CHECK(err.line == 2);
    CHECK(t.row_count == 0 && t.rows == NULL); /* nothing leaked to caller */

    /* T-CSV-08 text after closing quote; quote inside unquoted field */
    CHECK(PARSE("a\n\"ab\"c\n", &t, &err) == -1);
    CHECK(err.code == BT_ERR_CSV);
    CHECK(PARSE("a\nab\"c\n", &t, &err) == -1);

    /* T-CSV-09 empty input and header only */
    CHECK(PARSE("", &t, &err) == 0);
    CHECK(t.row_count == 0);
    csv_free(&t);
    CHECK(PARSE("id,name\n", &t, &err) == 0);
    CHECK(t.row_count == 1);
    csv_free(&t);

    /* T-CSV-10 empty fields, trailing comma, blank lines skipped */
    CHECK(PARSE("a,,c\n\n1,2,\n", &t, &err) == 0);
    CHECK(t.row_count == 2);
    CHECK(t.rows[0].count == 3 && field_is(&t, 0, 1, ""));
    CHECK(t.rows[1].count == 3 && field_is(&t, 1, 2, ""));
    CHECK(t.rows[1].line == 3);
    csv_free(&t);

    /* quoted empty field is a real value, not a blank line */
    CHECK(PARSE("a\n\"\"\n", &t, &err) == 0);
    CHECK(t.row_count == 2 && field_is(&t, 1, 0, ""));
    csv_free(&t);

    /* blank lines are skipped but counted (the CLI warns about them in a
     * one-column file, where they could have meant empty values) */
    {
        CsvTable t;
        BtError err;
        const char *text = "\nn\n1\n\n2\n\r\n";
        CHECK(csv_parse(text, strlen(text), &t, &err) == 0);
        CHECK(t.row_count == 3 && t.blank_lines == 3);
        csv_free(&t);
        CHECK(t.blank_lines == 0);
    }

    /* UTF-8 BOM skipped, UTF-8 text kept as bytes */
    CHECK(PARSE("\xEF\xBB\xBFname\n\xd9\x85\xd9\x86\xd9\x89\n", &t, &err) == 0);
    CHECK(field_is(&t, 0, 0, "name"));
    CHECK(field_is(&t, 1, 0, "\xd9\x85\xd9\x86\xd9\x89"));
    csv_free(&t);

    /* NUL byte rejected */
    CHECK(PARSE("a\nx\0y\n", &t, &err) == -1);
    CHECK(err.code == BT_ERR_CSV);

    /* lone CR as line ending (old Mac files) */
    CHECK(PARSE("a\r1\r", &t, &err) == 0);
    CHECK(t.row_count == 2);
    csv_free(&t);

    /* csv_free twice is safe */
    csv_free(&t);
}
