# Test Results

Only actually executed results are recorded here.

## 2026-12-05 — first real build and test run
Environment: WSL2, Ubuntu 24.04, GCC 13.3.0, GNU Make 4.3, Valgrind 3.22.0, GTK 3.24.41.
User `kenzy` (not root, so the permission-denied test T-IO-02 really ran).

| Command | Result |
|---|---|
| `make core` (`-std=c17 -Wall -Wextra -Wpedantic`) | 0 warnings, 0 errors |
| `make gui` | 2 warnings (overlength string, format truncation) → fixed in 6981142 → 0 warnings |
| `./build/run_tests` | **173 checks run, 0 failed** (version 2, schema 23, csv 41, validate 48, btbl 32, io 27) |
| `bash tests/integration.sh` | **22 passed, 0 failed** (IT-01 … IT-18) |
| `make sanitize` (ASan + UBSan, same tests) | 173/173 unit checks, 22/22 integration; no sanitizer reports |
| `valgrind --leak-check=full ./build/run_tests` | 0 errors, "All heap blocks were freed" |
| valgrind on CLI `convert`, `read`, `validate` (invalid file) | 0 errors, no leaks in each |

### Measured sizes (real files)
| Data | CSV bytes | BTBL bytes | BTBL / CSV |
|---|---|---|---|
| known.csv (2 rows, docs example) | 39 | 58 | 149% (larger: header + schema overhead, small numbers) |
| IT-17 generated: 100000 rows `id,name,score`, ids up to 9 digits | 2,702,665 | 1,988,924 | 73.6% (smaller: long numbers become 4 bytes) |

The binary file is not always smaller; it depends on the data (see BINARY_FORMAT.md).

## 2026-12-05 — GUI walkthrough (T-GUI-01, automated part)
Command: `BYTETABLE_TOUR=/tmp/tour ./build/bytetable-gui tests/fixtures/students.csv`
(real buttons pressed via `gtk_button_clicked`; status text printed per step; PNGs inspected by eye).

| Step | Action | Status bar (real output) | Result |
|---|---|---|---|
| 1 | Import page | Loaded tests/fixtures/students.csv: 4 records × 4 columns. | PASS |
| 2 | Validate (suggested types) | Validation passed: 4 records. | PASS |
| 3 | Set column 2 to int32, Validate | Validation failed: 4 problem(s). | PASS (expected failure, errors listed) |
| 4 | Convert while invalid | still "Validation failed" — no file written | PASS (refused) |
| 5 | Suggest types, Convert | Converted 4 records → /tmp/tour/tour-output.btbl | PASS (144 bytes) |
| 6 | Open in Binary Reader | Opened …: 4 records decoded. | PASS |
| 7 | Hex Viewer, inspect record 2 | offset 0x3d: 66 00 00 00 = 102, "Mona", "Giza", 55 00 00 00 = 85 | PASS |
| 8 | Open the CSV as a binary | not a valid BTBL file: not a ByteTable file (bad magic bytes) | PASS (error banner, stats "—") |
| 9 | Hex Viewer on invalid file | raw bytes shown, no layout colors, inspector disabled | PASS |

Same walkthrough under ASan+UBSan (`build-san/bytetable-gui`, leak detection off because of GTK internals):
9/9 steps, **no AddressSanitizer or UBSan reports**.
Not covered by automation (manual test still needed): the file chooser dialogs (Open / Save as), window resizing.
