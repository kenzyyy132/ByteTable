# Live demo script (viva, about 12 minutes)

Fifteen steps, in order. Each one says what to do, what you should see, what it proves, and
what to do if it goes wrong. Every expected output below was copied from a real run.

## Before the viva (5 minutes, at home)

```bash
cd ~/bytetable
git pull                      # the version you will show
make clean && make            # expect no warnings
make test                     # expect "0 failed" and "integration: ... 0 failed"
bash demo/make_demo.sh        # regenerates the .btbl demo files (same bytes every time)
./build/bytetable-gui &       # check that the window opens, then close it
```

Keep two windows ready: the GUI (`./build/bytetable-gui`) and a terminal in `~/bytetable` with
this variable set:

```bash
S="student_id:int32,name:string,faculty:string,city:string,level:int32,credits:int32,score:int32"
```

**General recovery.** If the GUI does not open (no display), do every step with the CLI line
given in it. If a demo file is missing, run `make core && bash demo/make_demo.sh`. If anything
looks stale, run `make clean && make`.

---

### 1. Import a valid CSV
- **Do:** GUI → **Demo** (title bar) → *Students*.
- **See:** Import page: `students.csv`, 672 B, 12 records × 7 columns; the preview shows the Arabic
  name `سلمى مصطفى`, the quoted city `New Cairo, Cairo` and `Hana "Hanoon" Ibrahim`.
- **Shows:** the CSV parser handles UTF-8, commas inside quotes and `""` escapes (`src/csv.c`, a
  state machine over the bytes).
- **If it fails:** *Open* (Ctrl+O) → `demo/students.csv`.

### 2. Explain the schema
- **Do:** click **Schema** (Ctrl+2).
- **See:** 7 columns named from the header; `student_id`, `level`, `credits`, `score` are `int32`,
  the rest `string`.
- **Shows:** a schema is a list of (name, type). `int32` = 4 bytes, range −2,147,483,648 to
  2,147,483,647; `string` = 2-byte length + the bytes. *Suggest types* picks int32 only when every
  value parses.
- **CLI:** `./build/bytetable suggest demo/students.csv`

### 3. Validate successfully
- **Do:** **Validate** (F5).
- **See:** "All 12 records are valid".
- **CLI:** `./build/bytetable validate demo/students.csv --schema "$S"` →
  `OK: 12 rows x 7 columns are valid`

### 4. Show the 7 deliberate errors
- **Do:** **Demo** → *Students with errors* → **Validate**.
- **See:** 7 problems; click one: focus jumps to that column's type box.
- **CLI:** `./build/bytetable validate demo/students_invalid.csv --schema "$S"` prints:
  ```
  line 3, column 'level': value "two" is not a valid int32
  line 4, column 'score': value "A+" is not a valid int32
  line 5, column 'credits': value "3000000000" is outside the int32 range
  line 6: expected 7 fields but found 6
  line 7: expected 7 fields but found 8
  line 8, column 'level': value "" is empty (int32 required)
  line 9, column 'score': value "12.5" is not a valid int32
  validation failed: 7 error(s)
  ```
  exit code 1.
- **Shows:** all errors are collected in one pass, with line numbers (the header is line 1);
  overflow is detected without ever overflowing (64-bit accumulator, `bt_parse_int32`).

### 5. Refuse an invalid conversion
- **Do:** **Convert** (Ctrl+3) → Convert.
- **See:** refused, "Blocked by problems"; no file is written.
- **CLI:** `./build/bytetable convert demo/students_invalid.csv /tmp/x.btbl --schema "$S"; echo $?`
  → the same 7 errors, `1`, and `/tmp/x.btbl` does not exist.
- **Shows:** validation happens before encoding; an existing output file would stay untouched.

### 6. Convert a small dataset
- **Do:** **Demo** → *Students* → Validate → Convert (Ctrl+Enter).
- **CLI:** `./build/bytetable convert demo/students.csv /tmp/students.btbl --schema "$S"`
  ```
  Converted 12 rows x 7 columns
  CSV size:  672 bytes
  BTBL size: 717 bytes (106.7% of CSV, +45 bytes)
  ```
- **Shows:** the write is safe: temp file opened with `O_EXCL`, full write loop, `fsync`, `close`,
  `rename` (`bt_write_file_atomic`).

### 7. Why the small BTBL is larger
- **Say:** 717 = header 12 + schema 56 + records 649. The file stores its own schema (names
  included), and a small number such as `3` is 1 byte in CSV but always 4 bytes as int32. A
  short string costs 2 length bytes instead of 1 comma. Binary encoding is **not** compression.

### 8. Convert the 10,000-row dataset
- **Do:** **Demo** → *Sales orders* → Validate → Convert.
- **CLI:**
  ```bash
  SS="order_id:int32,customer_id:int32,product_code:int32,quantity:int32,unit_price_piastres:int32,total_piastres:int32,city:string,channel:string"
  ./build/bytetable convert demo/sales_large.csv /tmp/sales.btbl --schema "$SS"
  ```

### 9. The measured size reduction
- **See:** `BTBL size: 395508 bytes (75.9% of CSV, -125454 bytes)`; *Size on disk* chart in the GUI.
- **Say:** here numbers like `100000001` take 9 bytes as text but 4 as int32. Size depends on
  the data, not on the row count: [BENCHMARKS.md](BENCHMARKS.md) has a 6-column table of small
  numbers where BTBL is 60.7–67.2% **larger** at every size tested (100 to 200,000 rows).

### 10. Read the BTBL independently
- **Do:** **Open in Binary reader** (or Ctrl+4, open `demo/students.btbl`).
- **CLI:** `./build/bytetable read demo/students.btbl --limit 3`
  ```
  student_id,name,faculty,city,level,credits,score
  2023001,Ahmed Hassan,Engineering,Cairo,3,98,87
  2023002,Mona Abdelrahman,Computer Science,Giza,2,64,92
  ```
  (one more row follows). `./build/bytetable info /tmp/sales.btbl` shows
  `Size: 395508 bytes = header 12 + schema 99 + records 395397`.
- **Shows:** the reader needs only the .btbl file; the schema comes from the file itself.

### 11. Inspect the binary bytes
- **Do:** **Hex** (Ctrl+5). Regions are colored header / schema / records; click a byte.
- **CLI:** `./build/bytetable hex demo/students.btbl --limit 48`
  ```
  00000000  42 54 42 4c 01 00 07 00  0c 00 00 00 01 0a 73 74  |BTBL..........st|
  ```
- **Say:** `42 54 42 4c` = "BTBL", `01 00` = version 1, `07 00` = 7 columns, `0c 00 00 00` = 12 rows,
  then `01` (int32) `0a` (10-byte name) `student_id`.

### 12. Little-endian encoding
- **Show:** the first record starts at offset 68 (0x44):
  `00000040  63 6f 72 65 59 de 1e 00  0c 00 41 68 6d 65 64 20`.
- **Say:** `student_id` 2023001 = 0x001EDE59, stored lowest byte first: `59 de 1e 00`. Then `0c 00`
  = 12, the length of `Ahmed Hassan`. The writer builds each byte with shifts and masks
  (`p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; ...`), so the file is identical on every CPU; the reader
  rebuilds the value with `p[0] | p[1] << 8 | ...`.

### 13. Open the corrupted BTBL
- **Do:** **Demo** → `students_corrupted.btbl`.
- **See:** reader error `truncated file: row 12, column 'level' is incomplete`; the hex view still
  shows all 708 raw bytes.
- **CLI:** `./build/bytetable read demo/students_corrupted.btbl` → that message, exit code 1.
- **Shows:** every read is bounds-checked; a corrupted row count is rejected before any memory is
  allocated.

### 14. Same-file protection
- **Do:** Convert page: type the input CSV's own path as the destination → Convert.
- **See:** "The output file must not be the input CSV." and the CSV is unchanged.
- **CLI:** `cp demo/students.csv /tmp/s.csv && ./build/bytetable convert /tmp/s.csv /tmp/./s.csv --schema "$S"; echo $?`
  → `error: the output file must not be the input CSV`, `2`.
- **Shows:** files are compared by device + inode (`stat`), so `./s.csv`, symlinks and hard links
  are all caught.

### 15. Tests and memory-safety evidence
```bash
make test        # unit checks + integration tests, "0 failed"
make sanitize    # the same tests under AddressSanitizer + UndefinedBehaviorSanitizer
valgrind --leak-check=full --error-exitcode=1 ./build/bytetable convert demo/students.csv /tmp/v.btbl --schema "$S"
bash tests/gui_tour.sh /tmp/tour 1280x800   # 27 GUI steps, 25 checks, presses the real buttons
```
- **Say:** current counts are in [TEST_RESULTS.md](TEST_RESULTS.md); requirement-by-requirement
  evidence is in [ACCEPTANCE.md](ACCEPTANCE.md). Valgrind should report
  `All heap blocks were freed -- no leaks are possible` and `ERROR SUMMARY: 0 errors`.
- **If time is short:** show the last lines of `make test` only.
