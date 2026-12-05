/* ByteTable command-line tool. Uses only the engine library (src/).
 *
 * Exit codes: 0 ok, 1 data error (CSV/validation/format), 2 usage error, 3 I/O error. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bt_version.h"
#include "btbl.h"
#include "csv.h"
#include "io_util.h"
#include "schema.h"
#include "validate.h"

#define EXIT_DATA 1
#define EXIT_USAGE 2
#define EXIT_IO 3

static void print_usage(const char *prog)
{
    fprintf(stderr,
            "ByteTable %s - CSV to binary table converter\n\n"
            "Usage:\n"
            "  %s convert  <in.csv> <out.btbl> [--schema \"name:type,...\"]\n"
            "  %s validate <in.csv> [--schema \"name:type,...\"]\n"
            "  %s suggest  <in.csv>            print a suggested schema\n"
            "  %s read     <file.btbl> [--limit N]   print rows as CSV\n"
            "  %s info     <file.btbl>         header, schema and sizes\n"
            "  %s hex      <file> [--limit N]  hex dump (default 256 bytes)\n"
            "  %s --version\n\n"
            "Types: int32, string. Without --schema the suggested schema is used.\n",
            bt_version(), prog, prog, prog, prog, prog, prog, prog);
}

static int exit_code_for(const BtError *err)
{
    switch (err->code) {
    case BT_ERR_IO:
    case BT_ERR_NOMEM:
        return EXIT_IO;
    default:
        return EXIT_DATA;
    }
}

static int fail(const BtError *err)
{
    fprintf(stderr, "error [%s]: %s\n", bt_error_code_name(err->code), err->message);
    return exit_code_for(err);
}

/* Find "--name value" in argv; returns value or NULL. */
static const char *find_option(int argc, char *argv[], const char *name)
{
    for (int i = 0; i + 1 < argc; i++)
        if (strcmp(argv[i], name) == 0)
            return argv[i + 1];
    return NULL;
}

/* Parse --limit (non-negative number). Returns 0 or -1. */
static int parse_limit(int argc, char *argv[], long default_value, long *out)
{
    const char *text = find_option(argc, argv, "--limit");
    if (text == NULL) {
        *out = default_value;
        return 0;
    }
    char *end;
    long v = strtol(text, &end, 10);
    if (*text == '\0' || *end != '\0' || v < 0) {
        fprintf(stderr, "error: --limit needs a non-negative number\n");
        return -1;
    }
    *out = v;
    return 0;
}

/* Read and parse a CSV file. On success the caller must csv_free(csv). */
static int load_csv(const char *path, CsvTable *csv, size_t *file_size, BtError *err)
{
    uint8_t *data;
    size_t len;
    if (bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, err) < 0)
        return -1;
    int rc = csv_parse((const char *)data, len, csv, err);
    free(data); /* parser copied every field */
    if (file_size != NULL)
        *file_size = len;
    return rc;
}

/* Schema from --schema or suggested from the CSV. */
static int get_schema(int argc, char *argv[], const CsvTable *csv, BtSchema *schema,
                      BtError *err)
{
    const char *text = find_option(argc, argv, "--schema");
    if (text != NULL)
        return bt_schema_parse(text, schema, err);
    if (bt_suggest_schema(csv, schema, err) < 0)
        return -1;
    char buf[BT_MAX_COLUMNS * (BT_MAX_NAME_LEN + 9)];
    if (bt_schema_format(schema, buf, sizeof buf) == 0)
        fprintf(stderr, "note: no --schema given, using suggested schema: %s\n", buf);
    return 0;
}

static void print_errors(const BtErrorList *errors)
{
    for (size_t i = 0; i < errors->count; i++)
        fprintf(stderr, "  %s\n", errors->items[i].message);
    if (errors->total > errors->count)
        fprintf(stderr, "  ... and %zu more errors\n", errors->total - errors->count);
    fprintf(stderr, "validation failed: %zu error(s)\n", errors->total);
}

/* Validate (and build the typed table). Used by both "validate" and "convert". */
static int csv_to_table(int argc, char *argv[], const char *csv_path, BtTable *table,
                        size_t *csv_size)
{
    BtError err;
    CsvTable csv;
    BtSchema schema;
    static BtErrorList errors; /* ~14 KB: static keeps it off the stack */

    if (load_csv(csv_path, &csv, csv_size, &err) < 0)
        return fail(&err);
    if (get_schema(argc, argv, &csv, &schema, &err) < 0) {
        csv_free(&csv);
        return fail(&err);
    }
    int rc = bt_validate_csv(&csv, &schema, table, &errors);
    csv_free(&csv);
    if (rc < 0) {
        print_errors(&errors);
        return EXIT_DATA;
    }
    return 0;
}

static int cmd_validate(int argc, char *argv[])
{
    BtTable table;
    size_t csv_size;
    int rc = csv_to_table(argc, argv, argv[2], &table, &csv_size);
    if (rc != 0)
        return rc;
    printf("OK: %zu rows x %zu columns are valid\n", table.row_count, table.schema.column_count);
    bt_table_free(&table);
    return 0;
}

static int cmd_convert(int argc, char *argv[])
{
    BtTable table;
    BtError err;
    size_t csv_size, out_size;
    if (bt_same_file(argv[2], argv[3])) {
        /* writing would replace the CSV with the binary file: refuse */
        fprintf(stderr, "error: the output file must not be the input CSV\n");
        return EXIT_USAGE;
    }
    int rc = csv_to_table(argc, argv, argv[2], &table, &csv_size);
    if (rc != 0)
        return rc; /* nothing was written: an existing output file is untouched */

    if (btbl_save(&table, argv[3], &out_size, &err) < 0) {
        bt_table_free(&table);
        return fail(&err);
    }
    printf("Converted %zu rows x %zu columns\n", table.row_count, table.schema.column_count);
    printf("CSV size:  %zu bytes\n", csv_size);
    printf("BTBL size: %zu bytes (%.1f%% of CSV, %+lld bytes)\n", out_size,
           csv_size > 0 ? 100.0 * (double)out_size / (double)csv_size : 0.0,
           (long long)out_size - (long long)csv_size);
    bt_table_free(&table);
    return 0;
}

static int cmd_suggest(char *argv[])
{
    BtError err;
    CsvTable csv;
    BtSchema schema;
    if (load_csv(argv[2], &csv, NULL, &err) < 0)
        return fail(&err);
    int rc = bt_suggest_schema(&csv, &schema, &err);
    csv_free(&csv);
    if (rc < 0)
        return fail(&err);
    char buf[BT_MAX_COLUMNS * (BT_MAX_NAME_LEN + 9)];
    bt_schema_format(&schema, buf, sizeof buf);
    printf("%s\n", buf);
    return 0;
}

/* Print one string as a CSV field, quoting only when needed. */
static void print_csv_field(const char *s)
{
    if (strpbrk(s, ",\"\r\n") == NULL) {
        fputs(s, stdout);
        return;
    }
    putchar('"');
    for (; *s != '\0'; s++) {
        if (*s == '"')
            putchar('"'); /* escape " as "" */
        putchar(*s);
    }
    putchar('"');
}

static int cmd_read(int argc, char *argv[])
{
    BtTable table;
    BtError err;
    long limit;
    if (parse_limit(argc, argv, -1, &limit) < 0)
        return EXIT_USAGE;
    if (btbl_load(argv[2], &table, NULL, &err) < 0)
        return fail(&err);

    const BtSchema *s = &table.schema;
    for (size_t c = 0; c < s->column_count; c++) {
        if (c > 0)
            putchar(',');
        print_csv_field(s->columns[c].name);
    }
    putchar('\n');

    size_t rows = table.row_count;
    if (limit >= 0 && (size_t)limit < rows)
        rows = (size_t)limit;
    for (size_t r = 0; r < rows; r++) {
        for (size_t c = 0; c < s->column_count; c++) {
            const BtValue *v = bt_table_cell_const(&table, r, c);
            if (c > 0)
                putchar(',');
            if (s->columns[c].type == BT_TYPE_INT32)
                printf("%ld", (long)v->i32);
            else if (s->column_count == 1 && v->str_len == 0)
                fputs("\"\"", stdout); /* a bare empty line would be skipped as blank */
            else
                print_csv_field(v->str);
        }
        putchar('\n');
    }
    bt_table_free(&table);
    return 0;
}

static int cmd_info(char *argv[])
{
    BtTable table;
    BtError err;
    BtFileLayout layout;
    if (btbl_load(argv[2], &table, &layout, &err) < 0)
        return fail(&err);

    printf("File:     %s\n", argv[2]);
    printf("Format:   BTBL version %d\n", BTBL_VERSION);
    printf("Rows:     %zu\n", table.row_count);
    printf("Columns:  %zu\n", table.schema.column_count);
    for (size_t c = 0; c < table.schema.column_count; c++)
        printf("  %3zu  %-6s  %s\n", c + 1, bt_type_name(table.schema.columns[c].type),
               table.schema.columns[c].name);
    printf("Size:     %zu bytes = header %zu + schema %zu + records %zu\n", layout.file_size,
           layout.header_size, layout.schema_size, layout.records_size);
    bt_table_free(&table);
    return 0;
}

static int cmd_hex(int argc, char *argv[])
{
    uint8_t *data;
    size_t len;
    long limit;
    BtError err;
    if (parse_limit(argc, argv, 256, &limit) < 0)
        return EXIT_USAGE;
    if (bt_read_file(argv[2], BT_MAX_FILE_SIZE, &data, &len, &err) < 0)
        return fail(&err);

    size_t shown = (size_t)limit < len ? (size_t)limit : len;
    char line[96];
    for (size_t off = 0; off < shown; off += 16) {
        size_t end = off + 16 < shown ? off + 16 : shown;
        bt_hex_line(data, end, off, line, sizeof line);
        printf("%s\n", line);
    }
    if (shown < len)
        printf("... (%zu of %zu bytes shown)\n", shown, len);
    free(data);
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("bytetable %s\n", bt_version());
        return 0;
    }
    if (argc < 3) {
        print_usage(argv[0]);
        return EXIT_USAGE;
    }

    const char *cmd = argv[1];
    if (strcmp(cmd, "convert") == 0 && argc >= 4)
        return cmd_convert(argc, argv);
    if (strcmp(cmd, "validate") == 0)
        return cmd_validate(argc, argv);
    if (strcmp(cmd, "suggest") == 0)
        return cmd_suggest(argv);
    if (strcmp(cmd, "read") == 0)
        return cmd_read(argc, argv);
    if (strcmp(cmd, "info") == 0)
        return cmd_info(argv);
    if (strcmp(cmd, "hex") == 0)
        return cmd_hex(argc, argv);

    print_usage(argv[0]);
    return EXIT_USAGE;
}
