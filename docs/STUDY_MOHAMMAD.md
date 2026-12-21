# Mohammad Mostafa · 692400135

Study assignment only. Everyone should explain CSV bytes → parsed fields → schema and validation → typed table → BTBL bytes → safe save → decode and compare. Use the [same dry run](CONVERSION_DRY_RUN.md) for handoffs.

## BTBL layout and recovery · Sections 2 and 3

Open `src/btbl.h` and `docs/BINARY_FORMAT.md`. Trace `btbl_field_size`, `btbl_row_size`, `put_u32`, `btbl_encode` and `btbl_save` in `src/btbl_writer.c`. In `src/btbl_reader.c` explain `remaining`, `rd_u32`, `u32_to_i32`, `btbl_decode`, `btbl_load` and `bt_hex_line`. Compare with `bt_table_equal` in `src/table.c`.

```sh
make test
./build/bytetable info demo/students.btbl
./build/bytetable hex demo/students.btbl --limit 80
./build/bytetable read demo/students.btbl --limit 2
./build/bytetable read demo/students_corrupted.btbl
```

The last command should fail. Point out the minimum-size check and where the reader detects a missing payload. In `tests/test_btbl.c` show the known byte array, negative values, empty strings and the two UTF-8 bytes for ك.

```c
p[0] = (uint8_t)(v & 0xFF);
p[1] = (uint8_t)((v >> 8) & 0xFF);
```

Draw `0x1234` as `34 12`. Use the class example to identify id at 29, name prefix at 33, text at 35 and grade at 40. Five name bytes need seven stored bytes. The last integer ends at offset 43.

**Common mistakes** include confusing decimal and hexadecimal offsets, writing pointers, counting characters instead of bytes, or trusting file counts before checking available bytes.

**How does the reader know where the next field starts?** Add four bytes for int32 or two plus the payload length. **Why can equal-sized files differ?** Changing one numeric byte can preserve structure and change a value.

كنزي بتحدد نوع كل قيمة. إنت بتشرح ترتيب البايتات وفكّها. تسبيح بتشرح إزاي البافر بيتكتب بأمان ومين بيحرره بعد الحفظ.
