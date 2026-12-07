# Test Results

Only actually executed results are recorded here.

## 2026-12-05 — first real build and test run
Environment: WSL2, Ubuntu 24.04, GCC 13.3.0, GNU Make 4.3, Valgrind 3.22.0, GTK 3.24.41.
Normal user, not root (so the permission-denied test T-IO-02 really ran).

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

## 2026-12-05 — GUI redesign verification
Build: `make` 0 warnings (engine, CLI, tests, GUI). `make test`: 173/173 unit, 22/22 integration.
`make sanitize`: 173/173, 22/22, no ASan/UBSan reports.

Walkthrough (`gui/tour.c`, 11 steps, real buttons, X11 backend) at four window sizes:

| Requested size | Steps | GTK warnings | Window stayed at requested width |
|---|---|---|---|
| 1024 × 768 | 11/11 | 0 | yes (hex inspector switches to stacked layout) |
| 1280 × 800 | 11/11 | 0 | yes |
| 1536 × 1024 | 11/11 | 0 | yes |
| 1920 × 1080 | 11/11 | 0 | yes |

Same walkthrough built with ASan + UBSan (leak check off because of GTK internals): 11/11 steps,
0 sanitizer reports.

Real values seen in the screenshots: students.csv 130 B, 4 records × 4 columns; BTBL 144 B
(header 12, schema 23, records 109), so the binary is 14 B larger; record 2 starts at 0x3d,
`66 00 00 00` = 0x00000066 = 102, "Mona", "Giza", `55 00 00 00` = 85; selected byte 0x44 = 0x6f 'o'
is "Record 2, name (string): text byte 2 of 4"; the CSV opened as a binary shows
"not a ByteTable file (bad magic bytes)".

Notes:
- Run the walkthrough with `GDK_BACKEND=x11`. On Wayland, a window covered by other windows gets
  no frame callbacks, so page switches are not repainted and snapshots go stale.
- Still manual: file chooser dialogs, drag and drop, keyboard shortcuts (not driven by the tour).

## 2026-12-05 — Demo datasets and "Load demo dataset"
Build: `make clean && make` 0 warnings. `make test`: 173/173 unit, 22/22 integration.
`make sanitize`: 173/173, 22/22, no reports.

Walkthrough now has 15 steps. Steps 12–15 press the demo menu items: sales orders, convert,
students with errors + Validate, and the corrupted binary. Run with `bash tests/gui_tour.sh OUT WxH`:

| Requested size | Steps | GTK warnings |
|---|---|---|
| 1024 × 768 | 15/15 | 0 |
| 1280 × 800 | 15/15 | 0 |
| 1536 × 1024 | 15/15 | 0 |
| 1920 × 1080 | 15/15 | 0 |

ASan + UBSan build of the GUI (leak check off): 15/15 steps, 0 sanitizer reports.

Real values (GUI screenshots and CLI `info`):
- `demo/students.csv` 672 B → `students.btbl` 717 B (header 12 + schema 56 + records 649), +45 B.
- `demo/sales_large.csv` 520,962 B, 10,000 × 8 → BTBL 395,508 B (header 12 + schema 99 +
  records 395,397), 75.9% of the CSV, −125,454 B.
- `demo/students_invalid.csv`: "Validation failed: 7 problem(s)". The problems are on lines 3, 4, 5, 6, 7, 8 and 9,
  the same 7 the CLI reports.
- `demo/students_corrupted.btbl` (708 B): "truncated file: row 12, column 'level' is incomplete",
  CLI exit code 1.

## 2026-12-06 — Baseline re-check (start of final session)
Automated, on HEAD d5d75e2 + the uncommitted demo work (committed right after as 1e75152, 1b2ac8a, 9952c84):
- `make clean && make`: 0 warnings.
- `make test`: 173/173 unit, 22/22 integration.
- `make sanitize` (ASan + UBSan): 173/173, 22/22, no reports.
- `valgrind --leak-check=full ./build/run_tests`: 0 errors, "All heap blocks were freed".
- `bash tests/gui_tour.sh /tmp/t1280 1280x800`: exit 0, 15/15 steps, 0 GTK warnings.

## 2026-12-06 — Final verification after the audit (step 3)
Working tree = HEAD 9952c84 + audit changes (bt_same_file fix, regression tests, doc corrections).

**Automated (all measured on this run):**

| Check | Result |
|---|---|
| `make clean && make` | exit 0, 0 warnings, 0 errors |
| `make test` | 177/177 unit checks (+4 for `bt_same_file`), 24/24 integration (+2: IT-19) |
| `make sanitize` (ASan + UBSan, leak check on) | 177/177, 24/24, 0 sanitizer reports |
| Valgrind `--leak-check=full`: `run_tests`; CLI convert students, read, validate invalid, read corrupted, convert sales_large | 0 errors and "All heap blocks were freed" in all 6 runs |
| Demo: students.csv / sales_large.csv validate | 12 × 7 valid / 10000 × 8 valid |
| Demo: students_invalid.csv | exit 1, 7 errors |
| Demo: students_corrupted.btbl | exit 1, `truncated file: row 12, column level is incomplete` |
| Demo: `demo/students.btbl` vs fresh conversion; `make_demo.sh` rerun | byte-identical; 0 files changed |
| Round trip CSV → BTBL → CSV → BTBL | students: CSV and BTBL identical (672 → 717 B); sales_large: identical (520962 → 395508 B) |
| GUI walkthrough (X11) at 1024×768, 1280×800, 1536×1024, 1920×1080 | 15/15 steps, 0 GTK warnings at each size |
| GUI walkthrough built with ASan + UBSan | 15/15 steps, 0 reports. **Leak detection was OFF** (`detect_leaks=0`, GTK keeps global allocations), so GUI leaks are NOT verified |
| Clean clone (`git clone` + the uncommitted audit patch) | `make` 0 warnings, 177/177, 24/24, 5 demo files present |

Audit edge-case probe (50 CLI cases, see PROGRESS.md 2026-12-06): all as documented after the
`convert a.csv a.csv` fix. Before the fix IT-19 failed on the old code (exit 0, CSV overwritten).

**Manual (not done yet):** file dialogs, drag and drop, keyboard shortcuts, window resizing →
`docs/MANUAL_GUI_CHECKLIST.md`.

## 2026-12-06 — Final verification on committed HEAD 1751789 (no patches)
Same script as above, run on a clean working tree (0 uncommitted files):
- `make clean && make`: 0 warnings, 0 errors. `make test`: 177/177, 24/24.
- `make sanitize`: 177/177, 24/24, 0 sanitizer reports.
- Valgrind (6 runs: run_tests + CLI convert/read/validate-invalid/read-corrupted/convert-sales): 0 errors,
  all heap blocks freed in every run.
- Demo datasets: valid 12 × 7 and 10000 × 8; invalid → exit 1, 7 errors; corrupted → exit 1, truncation
  message; demo/students.btbl identical to a fresh conversion; make_demo.sh changes nothing.
- Round trips byte-identical: students 672 → 717 B, sales_large 520962 → 395508 B.
- GUI walkthrough 15/15, 0 GTK warnings at 1024×768, 1280×800, 1536×1024, 1920×1080.
- GUI walkthrough under ASan + UBSan: 15/15, 0 reports (**leak detection off**, GUI leaks not verified).
- Fresh `git clone` of HEAD: `make` 0 warnings, 177/177, 24/24, all 5 demo files present.
- Still manual: `docs/MANUAL_GUI_CHECKLIST.md` (22 checks, not yet run).

## 2026-12-06 — Redesign branch `redesign-light`, committed HEAD 959c828 (no patches)
Same verification script; the clean clone checks out `redesign-light`:
- `make clean && make`: 0 warnings, 0 errors. `make test`: 177/177, 24/24.
- `make sanitize`: 177/177, 24/24, 0 sanitizer reports.
- Valgrind (same 6 runs): 0 errors, all heap blocks freed in every run.
- Demo datasets: valid 12 × 7 and 10000 × 8; invalid → exit 1, 7 errors; corrupted → exit 1;
  demo/students.btbl identical to a fresh conversion; make_demo.sh changes nothing.
- Round trips byte-identical: students 672 → 717 B, sales_large 520962 → 395508 B.
- GUI walkthrough 15/15, 0 GTK warnings at 1024×768, 1280×800, 1536×1024, 1920×1080.
- GUI walkthrough under ASan + UBSan: 15/15, 0 reports (**leak detection off**, GUI leaks not verified).
- Fresh `git clone -b redesign-light`: `make` 0 warnings, 177/177, 24/24, all 5 demo files present.
- Still manual: `docs/MANUAL_GUI_CHECKLIST.md` (22 checks, not yet run).

## 2026-12-06 — Premium redesign branch `redesign-premium`, committed HEAD 608558b (no patches)
Same verification script; the clean clone checks out `redesign-premium`:
- `make clean && make`: 0 warnings, 0 errors. `make test`: 177/177, 24/24.
- `make sanitize`: 177/177, 24/24, 0 sanitizer reports.
- Valgrind (same 6 runs): 0 errors, all heap blocks freed in every run.
- Demo datasets: valid 12 × 7 and 10000 × 8; invalid → exit 1, 7 errors; corrupted → exit 1;
  demo/students.btbl identical to a fresh conversion; make_demo.sh changes nothing.
- Round trips byte-identical: students 672 → 717 B, sales_large 520962 → 395508 B.
- GUI walkthrough 15/15, 0 GTK warnings at 1024×768, 1280×800, 1536×1024, 1920×1080.
- GUI walkthrough under ASan + UBSan: 15/15, 0 reports (**leak detection off**, GUI leaks not verified).
- Fresh `git clone -b redesign-premium`: `make` 0 warnings, 177/177, 24/24, all 5 demo files present.
- Same-file protection: covered by IT-19 (CLI) and test_io.c; the GUI check in `on_convert` is
  unchanged code but is not exercised by the automated walkthrough (manual checklist item).
- Still manual: `docs/MANUAL_GUI_CHECKLIST.md` (22 checks, not yet run).

## 2026-12-06 — Final release: `main` at b82cbb0 (approved premium design, no patches)
`redesign-premium` was approved and fast-forwarded into `main` (history unchanged).
- `make clean && make`: 0 warnings, 0 errors. `make test`: 177/177, 24/24.
- `make sanitize`: 177/177, 24/24, 0 sanitizer reports.
- Valgrind (6 runs): 0 errors, all heap blocks freed in every run.
- Demo datasets and round trips: as before (672 → 717 B, 520962 → 395508 B, byte-identical).
- GUI walkthrough: 19/19 steps, **13/13 `[check]` assertions**, 0 GTK warnings at 1024×768,
  1280×800, 1536×1024, 1920×1080. The checks cover same-file refusal (input CSV byte-identical
  afterwards), a missing destination folder, Ctrl+1…5, F5, Ctrl+Enter and the problem-click jump.
- Same walkthrough under ASan + UBSan: 19/19 steps, 13/13 checks, 0 reports
  (**leak detection off**: GTK keeps global allocations, so GUI leaks are not verified).
- Fresh `git clone` of `main`: `make` 0 warnings, 177/177, 24/24, all 5 demo files present.
- Hand checks still open in `docs/MANUAL_GUI_CHECKLIST.md`: file dialogs, drag and drop, mouse
  resizing, maximize/restore, Tab focus (rows marked AUTO were verified only by the walkthrough).

## 2026-12-06 — QA session: after the review fixes (commits 2d5df60 … 7423f1e)
- `make`: 0 warnings. `make test`: **223/223** unit checks, **41/41** integration tests.
- `make sanitize` (ASan + UBSan): 223/223, 41/41, 0 reports.
- `gcc -fanalyzer` on src/, cli/, gui/, tests/: 0 warnings.
- Valgrind on CLI `convert`: 0 errors, all heap blocks freed.
- Out-of-memory during validation (LD_PRELOAD shim that fails `malloc`): exit 3.
- GUI walkthrough: 20 steps, 15/15 checks, 0 GTK warnings at 1280×800 and 1024×768.

## 2026-12-07 — QA session: start-of-day check and benchmarks (HEAD 7423f1e)
- `make clean && make`: 0 warnings. `make test`: 223/223, 41/41. `make sanitize`: 223/223, 41/41,
  0 sanitizer reports.
- `bash bench/bench.sh` (RUNS=7) and `RUNS=11 bash bench/bench.sh` on a quiet machine: exit 0,
  all 10 round trips byte-identical in both runs. Reports: `bench/results/`, explained in
  `docs/BENCHMARKS.md`.

## 2026-12-07 — GUI review fixes C1–C5
- Before the fixes (new checks, old code, 1280×800): 27 steps, 24 checks, **9 failed** (all new
  ones: column checks ×2, stale result ×2, reader reload, byte info UTF-8 ×2, F5 / Ctrl+Enter from
  Import), 4 Pango "Invalid UTF-8" warnings. The 15 older checks passed.
- After each fix its own checks passed (C1: 22 steps / 17 checks; C2: 24 / 19; C3: 25 / 20;
  C4: 26 / 22; all with 0 failed and 0 GTK warnings).
- After all five: `make clean && make` 0 warnings; `make test` 223/223, 41/41; walkthrough
  **27 steps, 24/24 checks, 0 GTK warnings** at 1024×768, 1280×800, 1536×1024 and 1920×1080.

## 2026-12-07 — GUI review, "plausible" list
- Old `gui_tour.sh` with a folder holding `important.txt` as OUTDIR: the file was deleted. New
  script: a folder with a foreign file, a plain file and a symlink are refused (exit 2, file kept);
  an empty, a new and an earlier tour folder run normally. IT-31 checks the refusal.
- GTK probe (filters added as in `ui_choose_file`): "selected filter: ByteTable files (*.btbl)".
- New checks on the old code (1280×800): 30 steps, 29 checks, **3 failed** (drops reach the window,
  record past 16 KiB explained, hex scrolled to the end: "scroll 0 of 8021"); the 256 / 257 column
  checks passed (not a bug).
- The first version of "hex scrolled to the end" failed at 1536×1024 and 1920×1080 ("scroll 0 of
  17") but passed at the smaller sizes: printing the scroll on later ticks showed GTK still laying
  out the 1024 dump lines after 900 ms, then ending at 19777 of 19777. The step now waits until the
  scroll height stops changing (≤ 5 ticks). With the wait: committed GUI code passes at all 4 sizes
  (3 runs); the code before the 16 KiB fix still fails after the layout settles ("scroll 0 of
  20001").
- Final: `make clean && make` 0 warnings; `make test` **223/223, 43/43**; `make sanitize` 223/223,
  43/43, 0 reports; walkthrough **30 steps, 29/29 checks, 0 GTK warnings** at 1024×768, 1280×800,
  1536×1024 and 1920×1080.
