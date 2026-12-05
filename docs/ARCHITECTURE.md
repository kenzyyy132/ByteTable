# ByteTable Architecture (PROPOSED, pending approval)

## Data flow
```
input.csv ──read_all()──> byte buffer ──csv_parse()──> CsvTable (raw text fields)
                                                         │
             BtSchema (from --schema string / GUI editor)│
                                                         ▼
                                           validate_table() ──errors──> BtError list
                                                         │ ok
                                                         ▼
                                       BtTable (typed: int32 / string values)
                                                         │
                                 btbl_encode() ──> byte buffer ──safe_write_file()──> output.btbl
output.btbl ──read_all()──> bytes ──btbl_decode()──> BtTable ──> CLI print / GUI table / hex view
```
One C engine (`libbytetable.a`). CLI, GUI and tests all link the same library.
The GUI calls engine functions directly. No IPC, threads, sockets or processes (D9).

## Proposed source layout
```
Makefile            builds lib, cli, gui, tests; targets: all, test, sanitize, clean
src/
  bt_error.h/.c     BtError {code, line, column, message[256]} + helper
  io_util.h/.c      read_all(path), write_all(fd), safe_write_file(): POSIX open/read/write/fsync/rename
  schema.h/.c       BtType, BtColumn, BtSchema; parse "id:int32,name:string"; validation of names/types
  csv.h/.c          state-machine CSV parser → CsvTable (dynamic arrays of rows/fields)
  validate.h/.c     check header vs schema, field count, int32 parse/overflow, string length
  table.h/.c        BtTable typed values + create/free (ownership rules)
  btbl.h            BTBL v1 API (encode/save, decode/load, layout, hex line)
  btbl_writer.c     encode BtTable + schema → bytes (explicit little-endian), btbl_save
  btbl_reader.c     bounds-checked ByteReader decode → BtTable, btbl_load, bt_hex_line
cli/main.c          `bytetable convert|validate|suggest|read|info|hex`
gui/                GTK 3 app: main.c (shell, theme, helpers), page_csv.c, page_binary.c
tests/              test_*.c + tiny CHECK macro runner, fixtures/*.csv, fixtures/*.btbl
docs/
```

## Key design rules
- **Ownership:** every `*_create/_parse/_load` has a matching `*_free`. `*_free(NULL)` is safe.
  The table owns its rows, rows own their field strings. Documented in each header.
- **Errors:** functions return `0` success / `-1` failure and fill a caller-provided `BtError *`.
  Messages include line and column (for example: `line 4, column "grade": "9x" is not an int32`).
  No `exit()` inside the library. No silent truncation.
- **Memory growth:** dynamic arrays double capacity with the safe `tmp = realloc(...)` pattern and
  an overflow guard `n <= SIZE_MAX / sizeof *p` (Tutorial 3).
- **I/O:** raw POSIX `open/read/write/close/fsync/rename` in `io_util.c` only, with full read and write
  loops (short counts, EINTR). The rest of the engine works on memory buffers, so it is easy to test.
- **In-memory approach:** the whole CSV is loaded (size limit, D5). This is simpler to explain and lets
  us report all errors at once. Very large files are out of scope (documented limitation).

## CLI (proposed)
```
bytetable convert <in.csv> <out.btbl> --schema "id:int32,name:string,grade:int32"
bytetable validate <in.csv> --schema "..."
bytetable read <file.btbl>        # print decoded table
bytetable info <file.btbl>        # header, schema, sizes
```
Exit codes: 0 ok, 1 validation or data error, 2 usage error, 3 I/O error.
