# Acceptance and traceability matrix

Every row was checked against the code on `main`, not only against the docs: each function
named here exists in the file named. Evidence names are unit-test files (`tests/test_*.c`,
run by `make test`), integration tests (`IT-nn` in `tests/integration.sh`) and GUI walkthrough
steps and checks (`gui/tour.c`, run by `tests/gui_tour.sh`). The numbers from the latest runs
are in [TEST_RESULTS.md](TEST_RESULTS.md).

Status: **Pass** = implemented and covered by an automated test that passes.
**Manual** = needs a person (see [MANUAL_GUI_CHECKLIST.md](MANUAL_GUI_CHECKLIST.md)).
**Pending** = depends on a decision or action outside the code. **Not done** = out of scope.

## Official requirements (catalog Project 63 + instructor)

| ID | Requirement | File | Function | Evidence | Status | Limitations |
|----|-------------|------|----------|----------|--------|-------------|
| OFF-1 | Convert CSV to a binary table using a schema | `src/btbl_writer.c`, `cli/main.c`, `gui/page_csv.c` | `btbl_encode`, `btbl_save`, `cmd_convert`, `on_convert` | test_btbl.c (T-BIN-01 known bytes); IT-01, IT-04, IT-17; tour 07, 13 | Pass | Binary is not always smaller; see BENCHMARKS.md |
| OFF-2 | Validate fields | `src/validate.c`, `gui/page_csv.c` | `bt_validate_csv`, `bt_parse_int32`, `app_validate` | test_validate.c; IT-07; tour 05, 14 (7 errors) | Pass | Only int32 and string types |
| OFF-3 | Read the binary table back | `src/btbl_reader.c`, `cli/main.c`, `gui/page_binary.c` | `btbl_decode`, `btbl_load`, `cmd_read`, `app_open_binary` | test_btbl.c; IT-02, IT-12..16, IT-24; tour 08, 10, 15 | Pass | Whole file is loaded into memory (64 MiB limit) |
| OFF-4 | Organized source, README, sample data | `README.md`, `demo/`, `tests/fixtures/` | — | fresh clone builds and passes tests | Pass | Supported platform: Ubuntu 24.04 / WSL2 with GTK 3 |
| OFF-5 | Meaningful validation and errors | `src/bt_error.c`, `cli/main.c` | `bt_error_set`, `bt_error_list_add`, `exit_code_for`, `parse_args` | IT-07..16, IT-19..30 | Pass | First 50 validation errors are listed, all are counted |
| OFF-6 | Tests and fixtures | `tests/` | `CHECK` macro, `integration.sh`, `gui_tour.sh` | unit checks, integration tests, GUI walkthrough (counts in TEST_RESULTS.md) | Pass | — |
| OFF-7 | Functional GUI on the real engine | `gui/*.c` | same `src/` calls as the CLI | tour: 30 steps, 29 checks, 0 GTK warnings | Pass (automated) + Manual | Hand checks (file dialogs, drag and drop, mouse) pending |
| OFF-8 | Honest limitations, clean environment | `README.md` "Rules and limits", `docs/BENCHMARKS.md` | — | clean clone: 0 warnings, all tests pass | Pass | — |
| OFF-9 | GitHub repo with incremental history | private repo `kenzyyy132/ByteTable` | — | `git log` (history kept, never rewritten) | Pass | Teammates' own commits still to come (TEAM_TASKS.md) |
| OFF-10 | One-page summary + team form | — | — | format not given yet | Pending | D14 |
| OFF-11 | Oral exam | `docs/VIVA_PREPARATION.md`, `docs/LIVE_DEMO.md` | — | not a code item | Pending | — |
| OFF-12 | Team size approval (3 members) | — | — | instructor | Pending | D13 |
| OFF-13 | Report items vs one-page summary | — | — | instructor | Pending | D14 |

## Core requirements

| ID | Requirement | File | Function | Evidence | Status | Limitations |
|----|-------------|------|----------|----------|--------|-------------|
| CORE-1 | Schema rules: 1–256 columns, names 1–64 bytes, unique, no control chars, no `,` `:`, no space at an end, no leading BOM; ≤ 2,000,000 data cells | `src/schema.c`, `src/table.c`, `src/csv.c` | `bt_schema_add_column`, `bt_schema_parse`, `bt_trim_span`, `bt_table_create`, `csv_parse` | test_schema.c; IT-10b, IT-23, IT-28 | Pass | Header fields are trimmed of surrounding spaces to become names |
| CORE-2 | CSV dialect: header, commas, quotes, `""`, line breaks in quotes, LF/CRLF/CR, BOM, last line without newline | `src/csv.c` | `csv_parse` (state machine), `END_FIELD`/`END_ROW` | test_csv.c; IT-03 | Pass | Comma only; a line break inside quotes is stored as `\n`; blank lines are skipped (a note is printed for one-column files) |
| CORE-3 | Header must match the schema | `src/validate.c` | `check_header`, `same_name` | test_validate.c (T-VAL-03, spaced header); IT-23 | Pass | Spaces around a header name are ignored |
| CORE-4 | Exact field count per row | `src/validate.c` | `bt_validate_csv` | test_validate.c; tour 14 (lines 6, 7) | Pass | — |
| CORE-5 | INT32: sign + digits, range checked, empty = error | `src/validate.c` | `bt_parse_int32` | test_validate.c (T-VAL-04/05); tour 14 (lines 3, 4, 5, 8, 9) | Pass | `007` and `+5` are accepted and stored as 7 and 5 (use string for codes) |
| CORE-6 | STRING up to 65535 bytes, never truncated | `src/validate.c`, `src/btbl_writer.c` | `bt_validate_csv`, `put_u16` in `btbl_encode` | test_validate.c (T-VAL-06), test_btbl.c | Pass | No NUL byte inside a string |
| CORE-7 | Malformed CSV reported with a line number | `src/csv.c` | `csv_parse` | test_csv.c; IT-08 | Pass | Parsing stops at the first syntax error |
| CORE-8 | Format v1; the reader rejects bad files without crashing | `src/btbl_reader.c` | `btbl_decode` (bounds-checked `ByteReader`, row_count check before allocating, NUL check) | test_btbl.c (T-BIN-02..06, truncation at every length); IT-12..16, IT-24; tour 10, 11, 15 | Pass | Rules listed in BINARY_FORMAT.md |
| CORE-9 | Safe output: temp file, fsync, rename; old output kept on failure | `src/io_util.c`, `cli/main.c`, `gui/page_csv.c` | `bt_write_file_atomic` (`O_EXCL`, mode kept), `bt_same_file` | test_io.c; IT-11, IT-19, IT-22, IT-25, IT-30; tour checks 16–17 | Pass | A replaced file is a new inode (hard links keep old content) |
| CORE-10 | CLI: convert, validate, read, info (+ suggest, hex) | `cli/main.c` | `cmd_convert`, `cmd_validate`, `cmd_read`, `cmd_info`, `cmd_suggest`, `cmd_hex`, `parse_args`, `finish` | IT-01..IT-30 | Pass | Options come after the file names |
| CORE-11 | GUI: open + preview, schema editor, validate, convert, reader, sizes, errors | `gui/page_csv.c`, `gui/page_binary.c`, `gui/main.c`, `gui/demo.c` | `app_load_csv`, `rebuild_schema`, `schema_from_ui`, `on_suggest`, `app_validate`, `on_convert`, `on_chart_draw`, `app_open_binary`, `refresh_reader`, `on_drop`, `demo_load` | tour steps 01–30, 29 checks | Pass (automated) + Manual | Drag and drop and file dialogs are hand checks |
| CORE-12 | `make test`, `make sanitize`, warning-free build | `Makefile` | — | 0 warnings (`-Wall -Wextra -Wpedantic`); ASan + UBSan 0 reports; Valgrind 0 errors; `gcc -fanalyzer` 0 warnings | Pass | Clang is not installed, only GCC was used |

## Optional features

| ID | Feature | File | Function | Evidence | Status | Limitations |
|----|---------|------|----------|----------|--------|-------------|
| OPT-1 | Hex inspector | `gui/page_binary.c`, `src/btbl_reader.c`, `cli/main.c` | `hex_build`, `hex_highlight`, `on_hex_click`, `hex_select_byte`, `bt_hex_line`, `cmd_hex` | IT-18; tour 09, 11 | Pass | — |
| OPT-2 | Type suggestion | `src/validate.c`, `gui/page_csv.c` | `bt_suggest_schema`, `on_suggest` | test_validate.c; IT-06, IT-23 | Pass | int32 only if every value parses |
| OPT-3 | Valgrind run | verify script | — | engine runs: 0 errors, all heap blocks freed | Pass | GUI not run under Valgrind (GTK) |
| OPT-4 | FLOAT64 type | — | — | — | Not done | see below |
| OPT-5 | BOOL type | — | — | — | Not done | see below |

### Why OPT-4 (FLOAT64) and OPT-5 (BOOL) are out of scope

- **FLOAT64** needs decisions the project brief does not give: how to parse (`strtod` is
  locale-dependent: `1,5` vs `1.5`), whether `NaN`, `inf`, `1e308` and `-0.0` are allowed, and
  how to print a value so that `read` gives back the same text (shortest round-trip printing is
  not in C17's `printf`). Without that policy the byte-identical round trip, which the tests
  rely on, would be lost. Type code 3 stays reserved in the format.
- **BOOL** is cheap to store (1 byte), but the text rules are open (`true/false`, `1/0`,
  `yes/no`, case?) and an int32 column already stores 0/1 exactly.
- Both are listed as optional in REQUIREMENTS.md and come last in the cut order. Adding
  either one touches the format, the reader's validation, the CLI, the GUI type list and the
  tests; the time went into robustness instead (section below).

## Robustness fixes from the QA review (2026-12-06, GUI rows 2026-12-07)

Found by an independent review and by edge-case probes, confirmed by reproducing them, fixed,
and covered by tests that fail on the previous code.

| Problem (before) | Fix | Test |
|------|-----|------|
| An existing `out.btbl.tmp` (symlink or file, even the input CSV) was overwritten | `O_EXCL` in `bt_write_file_atomic` | test_io.c; IT-22, IT-25 |
| A private (0600) output became 0644 when replaced | mode copied with `fchmod` | test_io.c; IT-30 |
| A FIFO as input blocked forever | `O_NONBLOCK` open, then `S_ISREG` check | test_io.c; IT-27 |
| A NUL byte inside a .btbl string was printed cut short | reader and writer reject it | test_btbl.c (T-BIN-06); IT-24 |
| The writer could produce a file above the 64 MiB the reader accepts | size check in `btbl_encode` | test_btbl.c (T-BIN-07) |
| `--schmea`, a missing option value or an extra argument were silently ignored | `parse_args` | IT-20, IT-21 |
| Writing to a full disk (`> /dev/full`) returned success | `finish` checks `fflush`/`ferror` | IT-26 |
| Out of memory during validation gave exit 1 | exit 3 for `BT_ERR_NOMEM` | fault-injection run (audit) |
| `suggest` output for a header like `id, name` failed `validate --schema` | trimmed names, `same_name` | test_validate.c; IT-23 |
| Header cells and blank lines counted toward the 2,000,000-cell limit | data cells only, as in `bt_table_create` | IT-28 |
| Blank lines in a one-column CSV were dropped without notice | counted, CLI prints a note | test_csv.c; IT-29 |
| Error messages could cut an Arabic letter in half (invalid UTF-8) | `quote_len` cuts at a character boundary | test_validate.c |
| GUI: non-UTF-8 CSV text or file names caused Pango warnings | `g_utf8_make_valid`, `g_filename_display_name` | tour step 20 |
| `gui_tour.sh` tested an old binary when the build failed | stops on build failure and on GTK warnings | tour script |
| GUI: a column showed "Valid" when its values were never checked (schema not buildable, or a row with the wrong field count) | "Valid" only after the values were checked, otherwise "—" | tour steps 21–22 |
| GUI: after a schema change or a failed write the Convert page still showed the old result, and "Open in Binary reader" opened the old file | `clear_convert_result` on schema change and at every convert attempt | tour steps 23–24 |
| GUI: Reader and Hex kept the old bytes after Convert overwrote the file they showed | reopen it after a successful save | tour step 25 |
| GUI: a long UTF-8 column name was cut in half in the hex byte info (Pango warnings) | `name_cut` at a character boundary + `g_utf8_make_valid` | tour step 26 |
| GUI: F5 and Ctrl+Enter worked only on their own page | window shortcuts that show the page, then press the button | tour step 26 |
| `gui_tour.sh` deleted any OUTDIR it was given (a mistyped `$HOME` too) | empties only an empty folder or one it made (marker file); refuses before building | IT-31 |
| GUI: a file dropped on the destination box, the record number box or the hex dump never reached the window (each is a text drop target of its own) | `gtk_drag_dest_unset` on those three widgets | tour step 27 (+ manual rows 5–6) |
| GUI: for a record past the 16 KiB the hex dump shows, the dump scrolled back to the previous record and nothing said why it was not highlighted | scroll to the end of the dump; the inspector says the record is not shown | tour step 28 |
| GUI: the Hex page's "Open file…" (any file) dialog started with the `*.btbl` filter selected | no filter on that dialog | probe of GTK's filter choice (audit); manual row 23 |
| (Not a bug, hardening) the schema editor's per-column arrays hold 256 columns and relied only on `csv_parse`'s 256-field limit | explicit check in `app_load_csv` + comments at the arrays | tour steps 29–30 (256 load, 257 refused) |

## Open decisions

D13 (team size), D14 (summary vs report) and D15 (AI assistance disclosure) stay open until
the instructor or the team decides. Nothing here claims an approval that has not been given.

## Not automated

- The hand checks in [MANUAL_GUI_CHECKLIST.md](MANUAL_GUI_CHECKLIST.md) that need a mouse,
  file dialogs or drag and drop have not been performed by a person yet.
- GUI leak detection: see TEST_RESULTS.md (GTK keeps global allocations, so only leaks with
  ByteTable frames count).
