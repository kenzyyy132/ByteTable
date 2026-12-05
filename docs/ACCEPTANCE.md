# Acceptance audit

Checked against the code on `main` (approved premium design), not only against the docs.
Evidence names are unit test files (`tests/test_*.c`), integration tests
(`IT-nn` in `tests/integration.sh`) and GUI tour steps (`tests/gui_tour.sh`).
Results of the runs are in [TEST_RESULTS.md](TEST_RESULTS.md).

Status: **Pass** = implemented and covered by an automated test that passes.
**Pending** = depends on a decision or action outside the code.

## Official requirements

| ID | Implemented in | Evidence | Status |
|----|----------------|----------|--------|
| OFF-1 Convert CSV to binary with a schema | `src/btbl_writer.c` `btbl_encode`, `btbl_save`; `cli/main.c` `cmd_convert`; `gui/page_csv.c` `on_convert` | test_btbl.c; IT-01, IT-04, IT-17; tour 07, 13 | Pass |
| OFF-2 Validate fields | `src/validate.c` `bt_validate_csv`; `gui/page_csv.c` `on_validate` | test_validate.c; IT-07; tour 05, 14 (7 errors) | Pass |
| OFF-3 Read the binary table back | `src/btbl_reader.c` `btbl_decode`, `btbl_load`; `cmd_read`; `gui/page_binary.c` `on_open_binary` | test_btbl.c; IT-02, IT-12..16; tour 08, 10, 15 | Pass |
| OFF-4 Organized source, README, sample data | `README.md`, `demo/`, `tests/fixtures/`, `src/ cli/ gui/` | clean clone builds and tests | Pass |
| OFF-5 Meaningful validation and errors | `src/bt_error.c` `bt_error_set`, `bt_error_list_add`; exit codes in `cli/main.c` | IT-07..IT-16, IT-19 | Pass |
| OFF-6 Tests and fixtures | `tests/` (6 unit files, integration.sh, gui_tour.sh) | 177 unit checks, 24 integration tests | Pass |
| OFF-7 Functional GUI on the real engine | `gui/*.c` call the same `src/` functions as the CLI | tour 19/19 steps and 13/13 checks at 4 sizes; manual checklist partly AUTO, hand checks pending | Pass (automated); manual pending |
| OFF-8 Honest limitations, clean environment | README "Rules and limits"; clean clone in verify run | clean clone: 0 warnings, 177/177, 24/24 | Pass |
| OFF-9 GitHub repo with incremental history | local git history only | needs the owner's approval to push | Pending |
| OFF-10 One-page summary + team form | not written; format not given | D14 | Pending |
| OFF-11 Oral exam | team preparation | not a code item | Pending |
| OFF-12 Team size approval (3 members) | instructor | D13 | Pending |
| OFF-13 Report items vs one-page summary | instructor | D14 | Pending |

## Core requirements

| ID | Implemented in | Evidence | Status |
|----|----------------|----------|--------|
| CORE-1 Schema rules and limits | `src/schema.c` `bt_schema_parse`, `bt_schema_add_column`; cell limit in `src/table.c` and `src/csv.c` | test_schema.c; IT-10b | Pass |
| CORE-2 CSV dialect | `src/csv.c` `csv_parse` (state machine) | test_csv.c; IT-03 | Pass |
| CORE-3 Header must match schema | `src/validate.c` `bt_validate_csv` | test_validate.c | Pass |
| CORE-4 Exact field count per row | `bt_validate_csv` | test_validate.c; tour 14 (lines 6 and 7) | Pass |
| CORE-5 INT32 rules and range | `bt_validate_csv` integer parsing | test_validate.c; tour 14 (lines 3, 4, 5, 8, 9) | Pass |
| CORE-6 STRING up to 65535 bytes, never truncated | `bt_validate_csv`; `btbl_encode` u16 length | test_validate.c, test_btbl.c | Pass |
| CORE-7 Malformed CSV with line number | `csv_parse` | test_csv.c; IT-08 | Pass |
| CORE-8 Format v1; reader rejects bad files | `btbl_decode` (bounds-checked reader, row_count check before allocation) | test_btbl.c; IT-12..IT-16; tour 10, 11, 15 | Pass |
| CORE-9 Safe output (temp, fsync, rename) | `src/io_util.c` `bt_write_file_atomic`; same-file refusal `bt_same_file` | test_io.c; IT-11, IT-19; tour checks 16–17 | Pass |
| CORE-10 CLI convert, validate, read, info | `cli/main.c` `cmd_convert`, `cmd_validate`, `cmd_read`, `cmd_info` (plus `cmd_suggest`, `cmd_hex`) | IT-01..IT-18 | Pass |
| CORE-11 GUI features | `gui/page_csv.c` (`load_csv`, `on_drop`, `on_suggest`, `on_validate`, `on_convert`), `gui/page_binary.c` (`on_open_binary`, `hex_build`, `on_hex_click`), `gui/demo.c` | tour steps 01–19, 13 checks | Pass (automated) |
| CORE-12 make test, make sanitize, warning-free | `Makefile` | 0 warnings; ASan + UBSan 0 reports; Valgrind 0 errors | Pass |

## Optional features

| ID | Implemented in | Evidence | Status |
|----|----------------|----------|--------|
| OPT-1 Hex inspector | `gui/page_binary.c` `hex_build`, `hex_highlight`, `on_hex_click`; `src/io_util.c` `bt_hex_line`; `cmd_hex` | IT-18; tour 09, 11 | Pass |
| OPT-2 Type suggestion | `src/validate.c` `bt_suggest_schema`; `cmd_suggest`; `on_suggest` | test_validate.c; IT-06 | Pass |
| OPT-3 Valgrind run | verify script, core engine runs | 6 runs, 0 errors, all heap freed | Pass |
| OPT-4, OPT-5 | not implemented (out of scope) | — | Not done |

## Open decisions

D13 (team size), D14 (summary vs report) and D15 (AI assistance disclosure)
stay open until the instructor or team decides.

## Not automated

- The 22 checks in [MANUAL_GUI_CHECKLIST.md](MANUAL_GUI_CHECKLIST.md) have not
  been performed by a person yet.
- GUI leak detection is off under ASan because GTK keeps global allocations;
  the GUI is checked for memory errors, not leaks.
