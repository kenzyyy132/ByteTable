# Kenzy Amir · 692400300

Study assignment only. Everyone should explain CSV bytes → parsed fields → schema and validation → typed table → BTBL bytes → safe save → decode and compare. Use the [same dry run](CONVERSION_DRY_RUN.md) for handoffs.

## CSV, schema and validation · Sections 1, 2 and 3

Start with `src/csv.h` and `src/csv.c`. Trace `csv_parse`, `field_append`, `row_push_field` and `table_push_row`. Follow `bt_schema_add_column` and `bt_schema_parse` in `src/schema.c`, then `bt_suggest_schema`, `bt_parse_int32` and `bt_validate_csv` in `src/validate.c`.

```sh
make test
./build/bytetable suggest demo/students.csv
./build/bytetable validate demo/students_invalid.csv --schema 'student_id:int32,name:string,faculty:string,city:string,level:int32,credits:int32,score:int32'
```

Expect seven reported problems and exit 1 for the last command. Show `tests/test_csv.c` for quoted records and spans, `test_schema.c` for names and `test_validate.c` for bounds. An inferred schema could turn the bad numeric column into a string, so demonstrate the explicit schema.

```c
value = value * 10 + (*p - '0');
if (value > 2147483648LL)
    return BT_INT_OVERFLOW;
```

For `101,"Kenzy, Amir",95`, ordinary text runs until the first comma. The next quote opens a field. The inside comma is data. The closing quote enters the fourth state and the following comma commits the name. Explain why `""` inside quoted text represents one quote. Then trace 0 → 1 → 10 → 101 and the separate positive bound.

**What can go wrong?** A blank line differs from a quoted empty value. A short row skips value validation. A pointer to the old field buffer can become invalid after growth.

**Why is −2147483648 legal?** Magnitude uses a wider type until applying the sign. **Why keep line and byte offsets?** Error messages need physical lines. Replay needs the original bytes, including quotes.

تسبيح بتوضّح إزاي البايتات وصلت للذاكرة. إنتِ بتشرحي تحويلها لجدول له أنواع. سلّمي لمحمد جدول القيم، ووضّحي إن اسم العمود بيتنسخ وإن النص له مالك.
