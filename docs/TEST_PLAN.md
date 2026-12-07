# Test Plan

All cases below are implemented: unit checks in `tests/test_*.c`, CLI tests in
`tests/integration.sh` (IT-01..IT-19), GUI walkthrough in `gui/tour.c` (`tests/gui_tour.sh`).
Actual results are recorded in TEST_RESULTS.md. Tests run with `make test` and again
under `make sanitize` (ASan + UBSan). Sanitizers only check code paths that actually ran.

| ID | Area | Case | Expected |
|---|---|---|---|
| T-SCH-01..05 | schema | valid string; unknown type; duplicate name; empty name; >256 cols | ok / specific error |
| T-CSV-01 | csv | simple 3×3 LF | correct fields |
| T-CSV-02 | csv | CRLF line endings | same as LF |
| T-CSV-03 | csv | no final newline | last row kept |
| T-CSV-04 | csv | quoted comma `"Cairo, EG"` | one field |
| T-CSV-05 | csv | escaped quote `"say ""hi"""` | `say "hi"` |
| T-CSV-06 | csv | newline inside quotes | one field, line count still correct |
| T-CSV-07 | csv | unterminated quote | error with line |
| T-CSV-08 | csv | text after closing quote `"ab"c` | error |
| T-CSV-09 | csv | empty file / header only | error / 0 rows ok |
| T-CSV-10 | csv | empty fields `a,,c` | 3 fields, middle empty |
| T-VAL-01..03 | validate | missing column / extra column / header mismatch | error line N |
| T-VAL-04 | validate | `12x`, ` 12`, empty int | error |
| T-VAL-05 | validate | 2147483647, −2147483648 ok; 2147483648 overflow | ok / error |
| T-VAL-06 | validate | string 65535 ok, 65536 bytes | ok / error, no truncation |
| T-BIN-01 | writer | known-byte fixture (BINARY_FORMAT.md example) | exactly 58 expected bytes |
| T-BIN-02 | reader | bad magic / version 2 | error |
| T-BIN-03 | reader | file truncated at every length 0..57 | error every time, no crash |
| T-BIN-04 | reader | trailing extra byte | error |
| T-BIN-05 | reader | huge row_count with tiny file | error before allocation |
| T-RT-01 | round trip | CSV → btbl → decode equals original values (incl. negatives, empty strings, UTF-8) | equal |
| T-IO-01 | io | missing input file | ENOENT message |
| T-IO-02 | io | permission-denied input (chmod 000 in /tmp, non-root) | EACCES message |
| T-IO-03 | io | failed conversion keeps existing output file unchanged | unchanged |
| T-IO-04 | io | output path is the input CSV (`a.csv`, `./a.csv`): `bt_same_file`, IT-19 | refused (exit 2), CSV unchanged |
| T-BIG-01 | perf | generated 100k-row CSV | converts, round-trips |
| T-CLI-01 | cli | usage errors and exit codes | correct codes |
| T-GUI-01 | gui | manual checklist `docs/MANUAL_GUI_CHECKLIST.md` (dialogs, drag and drop, shortcuts, resizing, workflow, errors) | recorded honestly |
| T-GUI-02 | gui | automated walkthrough, 30 steps + 29 `[check]` assertions (same-file refusal, missing folder, shortcuts from any page, problem click, non-UTF-8 input, column checks, stale conversion results, reader reload, long UTF-8 names, drops reaching the window, a record past the 16 KiB hex view, 256 / 257 columns), 4 window sizes (`bash tests/gui_tour.sh OUT WxH`) | all steps, 0 GTK warnings |
