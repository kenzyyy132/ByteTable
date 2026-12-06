# Demo datasets

Prepared files for trying ByteTable and for the presentation. In the GUI,
open them with **Demo** in the title bar (or *Load demo dataset* on the empty
Import page). CSV demos load with their schema already set, as listed below.

| File | What it shows | Size |
|---|---|---|
| `students.csv` | Valid CSV: 12 students, 7 columns. Contains an Arabic name, a quoted comma (`"New Cairo, Cairo"`) and escaped quotes (`"Hana ""Hanoon"" Ibrahim"`) | 672 B |
| `sales_large.csv` | Larger CSV: 10,000 sales orders, 8 columns. Here the BTBL file is **smaller** than the CSV | 520,962 B |
| `students_invalid.csv` | Invalid CSV: 8 students with 7 deliberate errors | 442 B |
| `students.btbl` | `students.csv` converted by ByteTable. Here the BTBL file is **larger** than the CSV | 717 B |
| `students_corrupted.btbl` | `students.btbl` with its last 9 bytes cut off, as if a copy was interrupted | 708 B |

## Schemas

`students.csv` and `students_invalid.csv`:

```
student_id:int32,name:string,faculty:string,city:string,level:int32,credits:int32,score:int32
```

`sales_large.csv` (prices are in piastres, so every number is an integer):

```
order_id:int32,customer_id:int32,product_code:int32,quantity:int32,unit_price_piastres:int32,total_piastres:int32,city:string,channel:string
```

## Expected results

**students.csv to BTBL: 672 B becomes 717 B (+45 B).** The file is header 12 + schema 56 + records 649 bytes.
The binary is larger because the schema is stored in the file, and short
numbers such as `3` take 1 byte in CSV but always 4 bytes as int32.

**sales_large.csv to BTBL: 520,962 B becomes 395,508 B (75.9%, -125,454 B).** The file is header 12 + schema 99 + records 395,397 bytes.
The binary is smaller because numbers like `100000001` take 9 bytes in CSV but
4 bytes as int32, and commas and line breaks are not stored.

**students_invalid.csv: validation fails with 7 problems.**

| Line | Problem |
|---|---|
| 3 | `level` is `two`, which is not an int32 |
| 4 | `score` is `A+`, which is not an int32 |
| 5 | `credits` is `3000000000`, which is outside the int32 range |
| 6 | 6 fields instead of 7 |
| 7 | 8 fields instead of 7 |
| 8 | `level` is empty |
| 9 | `score` is `12.5`, which is not an int32 (int32 has no decimals) |

Line numbers count the header as line 1.

**students_corrupted.btbl: reading fails.** The header still promises 12 rows, so
the reader reports `truncated file: row 12, column 'level' is incomplete`.
The hex inspector still shows its raw bytes.

## Testing the full workflow in the GUI

Build and start the GUI: `make && ./build/bytetable-gui`

1. **Import.** Choose **Demo** (title bar) then *Students*. The preview shows 12 records and 7 columns. Check the row of `سلمى مصطفى` and the quoted city `New Cairo, Cairo`.
2. **Schema & validation.** The types above are already selected. Press **Validate** (F5): *12 records valid*.
3. **Convert.** Press **Convert** (Ctrl+Enter). *Size on disk* shows CSV 672 B and BTBL 717 B, so the binary is larger here.
4. **Binary reader.** Press *Open in Binary reader*. It shows the same 12 records, decoded only from the schema stored in the file.
5. **Hex inspector.** The bytes are colored by region (header, schema, records). Click a byte to see which field it belongs to, or change the record number to jump to it.
6. **Size comparison.** Choose *Sales orders* from the demo menu, validate, then convert. BTBL is 395,508 B against 520,962 B for the CSV, so the binary is smaller here.
7. **Validation errors.** Choose *Students with errors*, then press **Validate**. The 7 problems in the table above are listed. Click a problem to jump to its column. Convert is refused until the CSV is fixed.
8. **Corrupted binary.** Choose `students_corrupted.btbl`. The reader shows the truncation error. The hex inspector still shows the 708 raw bytes.

You can also open `students.btbl` directly from the menu, without converting first.

## The same checks with the CLI

```
S="student_id:int32,name:string,faculty:string,city:string,level:int32,credits:int32,score:int32"
./build/bytetable validate demo/students.csv --schema "$S"
./build/bytetable convert  demo/students.csv /tmp/students.btbl --schema "$S"
./build/bytetable info     demo/students.btbl
./build/bytetable validate demo/students_invalid.csv --schema "$S"   # 7 errors, exit 1
./build/bytetable read     demo/students_corrupted.btbl              # truncated, exit 1
```

## Regenerating

`students.csv` and `students_invalid.csv` were written by hand. Everything
else is generated from them with the real converter:

```
make core && bash demo/make_demo.sh
```

`sales_large.csv` uses a fixed pseudo-random sequence (Park-Miller LCG, seed
20261216), so the script always produces exactly the same file. Binary files
that you convert yourself into `demo/` are ignored by git.
