# Follow one record from CSV to disk and back

Run from the repository root after `make`. Use a fresh output directory.

```sh
d=$(mktemp -d)
printf 'id,name,grade\n101,Kenzy,95\n' > "$d/class.csv"
./build/bytetable suggest "$d/class.csv"
./build/bytetable convert "$d/class.csv" "$d/class.btbl"
./build/bytetable info "$d/class.btbl"
./build/bytetable hex "$d/class.btbl"
./build/bytetable read "$d/class.btbl" > "$d/back.csv"
cmp "$d/class.csv" "$d/back.csv"
```

1. `bt_read_file` opens a regular file, reads until EOF and closes it. The buffer holds 27 file bytes and a trailing C terminator outside the count.
2. `csv_parse` starts in `ST_FIELD_START`. The first `i` enters `ST_UNQUOTED`. A comma commits `id`. LF commits the last field and the row. Header bytes occupy [0,13), data [14,26). Both LF separators are outside the spans. For `"Kenzy, Amir"` the opening quote enters `ST_QUOTED`. The comma stays in the value. A quote enters `ST_QUOTE_IN_QUOTED`, where another quote means one literal quote.
3. `bt_suggest_schema` gets `id:int32,name:string,grade:int32`. All data entries in each numeric column parse. `Kenzy` fails the digit test. `bt_validate_csv` checks the header and three fields. `bt_table_create` allocates three zeroed cells. Integer accumulation for 101 goes 0 → 1 → 10 → 101. Grade goes 0 → 9 → 95. The table owns a six-byte copy of Kenzy including its C terminator.
4. `btbl_encode` sizes the output, then fills it. This is the actual CLI dump, with hexadecimal offsets on the left.

```text
00000000  42 54 42 4c 01 00 03 00  01 00 00 00 01 02 69 64
00000010  02 04 6e 61 6d 65 01 05  67 72 61 64 65 65 00 00
00000020  00 05 00 4b 65 6e 7a 79  5f 00 00 00
```

| Decimal offsets inclusive | Bytes | Meaning |
|---|---|---|
| 0–3 | 42 54 42 4C | BTBL |
| 4–5, 6–7, 8–11 | 01 00 · 03 00 · 01 00 00 00 | v1, three columns, one record |
| 12–15 | 01 02 69 64 | int32, two name bytes, id |
| 16–21 | 02 04 6E 61 6D 65 | string, four name bytes, name |
| 22–28 | 01 05 67 72 61 64 65 | int32, five name bytes, grade |
| 29–32 | 65 00 00 00 | 101, low byte first |
| 33–39 | 05 00 4B 65 6E 7A 79 | length 5 and five text bytes |
| 40–43 | 5F 00 00 00 | 95 |

5. `btbl_save` calls `bt_write_file_atomic`. The writer checks the temporary path, creates it exclusively, writes all bytes, syncs, closes and renames. Parent-directory sync is best effort. It releases the encoded buffer. Total 12 + 17 + 15 = **44 bytes**, 17 more than the CSV.
6. `btbl_decode` checks magic, version, schema, minimum record size, each field and exact end. The GUI compares the decoded table with `bt_table_equal` and frees the decoded copy. It keeps read-back bytes for the replay. `csv_state_free` releases both snapshots, paths and tables on replacement or exit. The CLI independently reproduced this example byte for byte with `cmp`. Other CSV spellings such as `+001` may round-trip as `1`.

بالمصري، ركّز على الفرق بين ٣ حروف في الملف الأصلي، وقيمة عددية واحدة في الذاكرة، وأربع بايتات على القرص. عند البايت ٣٣ هتلاقي طول الاسم، وأول حرف نفسه عند ٣٥.
