# ByteTable Architecture (as implemented)

## Data flow
```
input.csv ──bt_read_file()──> byte buffer ──csv_parse()──> CsvTable (raw text fields)
                                                             │
                 BtSchema (from --schema string / GUI editor)│  (or bt_suggest_schema())
                                                             ▼
                                             bt_validate_csv() ──errors──> BtErrorList
                                                             │ ok
                                                             ▼
                                           BtTable (typed: int32 / string values)
                                                             │
                     btbl_encode() ──> byte buffer ──bt_write_file_atomic()──> output.btbl
                                       (btbl_save() does both)
output.btbl ──bt_read_file()──> bytes ──btbl_decode()──> BtTable ──> CLI print / GUI table / hex view
                                       (btbl_load() does both)
```
One C engine (`build/libbytetable.a`). CLI, GUI and tests all link the same library.
The GUI calls engine functions directly. No IPC, threads, sockets or processes (D9).

## Source layout
```
Makefile            builds lib, CLI, GUI, tests; targets: all, core, gui, test, sanitize, run-gui, clean
src/
  bt_error.h/.c     BtError {code, line, column, message[256]}, BtErrorList (first 50 kept + total)
  io_util.h/.c      bt_read_file(), bt_write_all(), bt_write_file_atomic(), bt_same_file(), bt_file_size():
                    the only module that calls open/read/write/fsync/rename/stat
  schema.h/.c       BtType, BtColumn, BtSchema; bt_schema_parse("id:int32,name:string"); name/type checks
  csv.h/.c          state-machine CSV parser csv_parse() → CsvTable (dynamic arrays of rows/fields)
  validate.h/.c     bt_parse_int32(), bt_validate_csv() (header, field count, int32, string length),
                    bt_suggest_schema()
  table.h/.c        BtTable typed values: bt_table_create() / bt_table_free() (ownership rules)
  btbl.h            BTBL v1 API (encode/save, decode/load, layout, hex line)
  btbl_writer.c     btbl_encode() BtTable → bytes (explicit little-endian), btbl_save()
  btbl_reader.c     bounds-checked ByteReader: btbl_decode(), btbl_load(), bt_hex_line()
  bt_version.h/.c   version string
cli/main.c          bytetable convert|validate|suggest|read|info|hex
gui/                GTK 3 app: main.c (shell), ui.c (widgets), visuals.c (charts), page_csv.c, page_binary.c,
                    demo.c (demo menu), tour.c (automated walkthrough), resources/ (theme, icons)
tests/              test_*.c with a tiny CHECK() macro, integration.sh, gui_tour.sh, fixtures/*.csv
demo/               demo datasets for the presentation (see demo/README.md)
docs/
```

## Key design rules
- **Ownership:** every object that allocates has a matching free function (`csv_free`,
  `bt_table_free`). Free functions are safe on an empty / zeroed object and safe to call twice.
  The table owns its rows, rows own their field strings. Documented in each header.
- **Errors:** functions return `0` success / `-1` failure and fill a caller-provided `BtError *`.
  Messages include the line and column, for example
  `line 3, column 'level': value "two" is not a valid int32`.
  Validation collects every error (the first 50 are kept, all are counted).
  No `exit()` inside the library. No silent truncation.
- **Memory growth:** dynamic arrays double their capacity with the safe `tmp = realloc(...)` pattern;
  size multiplications are checked before they are done (Tutorial 3).
- **I/O:** raw POSIX `open/read/write/close/fsync/rename` in `io_util.c` only, with full read and write
  loops (short counts, EINTR). The rest of the engine works on memory buffers, so it is easy to test.
- **In-memory approach:** the whole CSV is loaded (64 MiB limit, D5). This is simpler to explain and lets
  us report all errors at once. Very large files are out of scope (documented limitation).

## CLI
```
bytetable convert  <in.csv> <out.btbl> [--schema "id:int32,name:string,grade:int32"]
bytetable validate <in.csv> [--schema "..."]
bytetable suggest  <in.csv>                 # print a suggested schema
bytetable read     <file.btbl> [--limit N]  # print decoded table as CSV
bytetable info     <file.btbl>              # header, schema, sizes
bytetable hex      <file> [--limit N]       # hex dump
```
Exit codes: 0 ok, 1 data error (CSV / schema / validation / corrupted file), 2 usage error, 3 I/O error.
