# Progress Log

## 2026-12-05 — Phase 0: Requirements, environment, design
- **Status:** DONE (docs only), waiting for team approval of decisions D1–D12.
- **Completed:** read course context; inspected workspace and environment; wrote planning docs.
- **Environment check (actual results on the main Windows 11 laptop):**
  - Workspace `D:\system prog project` was empty (no git repo). `PROJECT_63_COURSE_CONTEXT.md` is **not** in the workspace yet. Copy it to the repo root.
  - Git for Windows 2.55.0 present. **gcc, make, gdb, valgrind, pkg-config: not found.**
  - **WSL: not installed** (`wsl --status` → "not installed"). Hypervisor present → WSL2 should be installable.
  - winget available.
- **Files created:** README.md, docs/{PROJECT_PLAN, PROGRESS, REQUIREMENTS, ARCHITECTURE, BINARY_FORMAT, COURSE_CONCEPTS, TEST_PLAN, TEST_RESULTS, DECISIONS, VIVA_PREPARATION}.md
- **Functions:** none (design only).
- **Concepts:** T1–T4 mapping in COURSE_CONCEPTS.md; endianness, serialization, safe file replacement.
- **Build/tests:** none run (no code, no compiler).
- **Blockers:** WSL/toolchain missing on this laptop (other two laptops unchecked); instructor confirmation of 3-member team (D13) and summary format (D14).
- **Suggested commit (after Phase 1 creates the repo):** `docs: add Phase 0 requirements, architecture and binary format design`
- **Approved by team 2026-12-05:** D1–D12 (D5, D7, D9 with conditions), see DECISIONS.md. D13–D15 open.
- **Doc fixes after review:** removed the "binary gets smaller with more rows" claim (BINARY_FORMAT, VIVA); hex viewer marked as priority enhancement (REQUIREMENTS, PROJECT_PLAN). Verified all 11 Phase 0 docs exist.
- **(Old) next task:** Phase 1a: install WSL2 + Ubuntu 24.04 and toolchain (admin terminal: `wsl --install -d Ubuntu-24.04`, reboot, then `sudo apt update && sudo apt install -y build-essential gdb valgrind pkg-config libgtk-3-dev git`), verify `gcc --version`, `make --version`, `pkg-config --modversion gtk+-3.0`.

## 2026-12-05 — Phase 1a: WSL2 + toolchain + GTK smoke test
- **Status:** IN PROGRESS. The user is running the install steps (they need admin + reboot).
- **Windows check (actual):** Windows 11 Pro build 26300, 64-bit, 15.8 GB RAM, C: 34.3 GB free, hypervisor present, VS Code installed with C/C++ + Claude Code extensions, **WSL extension missing**, current Windows user is not admin (UAC needed).
- **Added:** docs/SETUP.md (step list for all 3 members). DECISIONS.md updated.
- **D2 APPROVED 2026-12-05:** project lives in `~/bytetable` (Linux filesystem). In Phase 1b, copy all docs from `D:\system prog project` (`/mnt/d/system prog project`), verify the copies (file list + checksums), and only then consider removing the old copy (with approval).
- **Waiting on user:** running SETUP steps 1–8 (admin + reboot). Phase 1b blocked until Claude verifies the environment.
- **Checklist:** [ ] wsl --install + reboot  [ ] Ubuntu user created  [ ] `wsl -l -v` VERSION 2  [ ] apt packages  [ ] tool versions verified  [ ] C17+ASan smoke  [ ] GTK window smoke (D9 condition)  [ ] VS Code WSL extension
- **Next task:** finish the checklist above, then Claude verifies with `wsl -e` and records the versions here.

## 2026-12-05 — Phase 1b (Windows-side part, while WSL downloads)
- **Status:** IN PROGRESS. Nothing compiled (no gcc on Windows); nothing committed.
- [x] `git init -b main` in `D:\system prog project` (no commits). Windows git wrote local config `core.filemode=false`, `core.symlinks=false`, `core.ignorecase=true` → **must fix after migration to ~/bytetable** (`git config core.filemode true; git config core.ignorecase false; git config --unset core.symlinks`).
- [x] Folders created: src/ cli/ gui/ tests/fixtures/
- Note: `PROJECT_63_COURSE_CONTEXT.md` not yet in repo root (user will copy it).
- [x] `.gitignore` (build/, build-san/, *.o *.d *.a *.tmp, editor files, .claude/settings.local.json) and `.gitattributes` (LF everywhere, `tests/fixtures/** -text`, `*.btbl binary`). Verified with `git check-attr` / `git check-ignore`: Makefile eol=lf, fixtures text unset, build/ ignored.
- [x] Makefile (all, test, sanitize, clean; build/ vs build-san/; -std=c17 -Wall -Wextra -Wpedantic -g; auto-deps -MMD -MP). Verified recipe lines use TABs and no CRLF files exist. **Not run** (no make on Windows).
- [x] Skeleton sources (no converter logic): `src/bt_version.{h,c}` (`bt_version()`), `cli/main.c` (`--version`, usage, exit 2), `tests/test_util.h` (`CHECK` macro), `tests/test_main.c` (runner + summary, exit 1 on failure), `tests/test_version.c` (2 checks). **Not compiled yet.**
- [x] docs/GIT_WORKFLOW.md (account setup, SSH, branch → PR → review → merge commit). README updated (structure, build commands marked unverified).
- **Build/tests:** NONE executed. Expected once WSL is ready: `make` builds, `make test` prints `2 checks run, 0 failed`, `make sanitize` same with ASan/UBSan.
- **Next task (needs WSL):** finish Phase 1a verification → copy this folder to `~/bytetable` (`cp -a "/mnt/d/system prog project/." ~/bytetable/`), compare `sha256sum`, fix git config (see above), run `make`, `make test`, `make sanitize`, `./build/bytetable --version` → record actual output → suggest first commit.
- **Suggested first commit (after verification and approval):** `chore: project skeleton, Makefile, test runner and Phase 0 design docs`

## 2026-12-05 — Accelerated mode (user authorized autonomous completion; no per-checkpoint stops)
- WSL still not installed at start → writing code first, compile/test later in WSL. Attempt to download a portable Windows GCC into scratchpad was blocked by the permission system → **all code below is UNVERIFIED until WSL build**.
- [x] Engine part 1 written: `src/bt_error.{h,c}` (BtError, BtErrorList, bt_error_set via vsnprintf), `src/io_util.{h,c}` (bt_read_file read loop + EINTR + size limit, bt_write_all, bt_write_file_atomic tmp+fsync+close+rename+dir fsync, bt_file_size), `src/schema.{h,c}` (fixed array schema, add_column checks, parse "a:int32,b:string", format), `src/csv.{h,c}` (4-state machine, CRLF/CR/LF, quotes, "" escape, multiline, BOM skip, blank lines skipped, NUL rejected, limits 256 cols / 2,000,000 cells), `src/table.{h,c}` (BtTable typed values, calloc, overflow-guarded cell count), `src/validate.{h,c}` (bt_parse_int32 strict, bt_validate_csv collects up to 50 errors, bt_suggest_schema).
- Schema name rule changed from [A-Za-z0-9_] to: 1–64 bytes, no control chars, no ',' or ':' (so real CSV headers with spaces work).
- [x] Engine part 2 written: `src/btbl.h`, `src/btbl_writer.c` (two-pass exact-size encode, put_u16/put_u32 LE shifts, btbl_save), `src/btbl_reader.c` (ByteReader bounds-checked cursor, u32_to_i32 without impl-defined cast, row_count sanity check before malloc, trailing-bytes check, BtFileLayout, bt_hex_line).
- [x] CLI written: `cli/main.c` commands convert / validate / suggest / read / info / hex, exit codes 0/1/2/3.
- [x] Unit tests written: tests/test_{schema,csv,validate,btbl,io}.c (known-byte fixture T-BIN-01, truncation at every length, bad magic/version/type, huge row_count, round trip, IO errors incl. EACCES). **UNVERIFIED — not compiled yet.**
- Next: integration script + fixtures, then GUI, then WSL build/test.
- [x] Integration: `tests/integration.sh` (18 end-to-end CLI checks: convert, byte-identical round trip, CRLF equivalence, known 58 bytes, info/suggest, validation errors with line numbers, malformed CSV, exit codes, old output preserved, truncated/bad magic/bad version/trailing garbage, 100000-row round trip, hex) + fixtures `tests/fixtures/{students,students_crlf,known,bad_types,bad_quote}.csv` (created with printf, byte-exact).
- [x] GUI written (GTK 3): `gui/app.h`, `gui/main.c` (theme CSS, sidebar, status bar, helpers), `gui/page_csv.c` (Import + preview, Schema editor with type combos + Suggest + Validate with error list, Convert with real on-disk sizes, read-back verification, cairo size chart), `gui/page_binary.c` (Binary Reader with schema chips + decoded table, Hex Viewer with layout colors + record inspector showing LE bytes → value).
- [x] Makefile: targets all/core/gui/test/sanitize/run-gui/clean; GTK flags via pkg-config only for gui objects.
- **Status:** ALL CODE UNVERIFIED (no compiler yet). WSL installed but Ubuntu distro not yet installed (2026-12-05 check).
- **Next action:** when `wsl -l -v` shows Ubuntu-24.04 + toolchain → `cp -a "/mnt/d/system prog project/." ~/bytetable/` → fix git config → `make` → fix compile errors → `make test` → `make sanitize` → launch GUI → commit.
- Code review pass (by reading, no compiler): fixed read-buffer sizing (+2), removed goto-in-loop in reader, removed meaningless checks in tests, fixed leaked buffer in test_btbl.
- **BLOCKER (2026-12-05):** `wsl -l -v` → "no installed distributions". Ubuntu install needs the user (username/password, sudo apt). No commits made: nothing is verified yet.
- **RESUME HERE (exact steps):**
  1. User: finish `wsl --install -d Ubuntu-24.04`, create user, `sudo apt update && sudo apt install -y build-essential gdb valgrind pkg-config libgtk-3-dev`.
  2. `mkdir -p ~/bytetable && cp -a "/mnt/d/system prog project/." ~/bytetable/ && cd ~/bytetable`; verify `diff -r` vs source; `git config core.filemode true; git config core.ignorecase false; git config --unset core.symlinks`.
  3. `make core` → fix errors/warnings → `make test` → `make sanitize` → `make` (GUI) → `make run-gui` and click through all 5 pages with tests/fixtures/students.csv.
  4. Record real outputs in docs/TEST_RESULTS.md, then commit in milestones (engine+tests, CLI+integration, GUI, docs) after user approval of messages.

## 2026-12-05 — Git history organized (local only, NOT pushed)
Commits created with real current timestamps, author = local git identity, AI co-author trailer included.
Every code commit body states that the code was not compiled yet.
| Commit | Content |
|---|---|
| cab2c37 | docs: Phase 0 requirements, architecture, BTBL v1 design |
| 230ed45 | build: Makefile, .gitignore/.gitattributes, version module, SETUP + GIT_WORKFLOW docs |
| 8f1040a | engine: bt_error + io_util (POSIX I/O) |
| 7d45c03 | engine: schema |
| 3271277 | engine: CSV parser |
| e3a10ed | engine: table + validation |
| b8017c1 | engine: BTBL writer + reader |
| 9774b51 | tests: unit tests |
| 8eb53ce | cli: commands |
| 791fe98 | tests: fixtures + integration.sh |
| 6a0ce40 | gui: shell, theme, helpers |
| 3dc036a | gui: Import / Schema / Convert pages |
| a702dd6 | gui: Reader / Hex pages |
| (next) | docs: README + this progress log |
Note: intermediate commits are module snapshots; only the final state is expected to build.

## Remaining tasks (2026-12-05)
**Owner/Claude (blocked on Ubuntu install):** build in WSL, fix compile errors (each fix = its own `fix:` commit), run `make test` / `make sanitize`, launch GUI, record real results in TEST_RESULTS.md.

**Reserved for teammates (genuine contributions, own accounts, own commits):**
- M1: run `make test` on own laptop and record results; add CSV edge-case tests (e.g. 256/257 columns via CLI, very long lines, only-quotes fields); review `src/csv.c` + `src/validate.c` via PR.
- M2: Valgrind run (`valgrind --leak-check=full ./build/run_tests`) and record it; add reader fuzz-style test (flip each byte of a valid file → never crash); review `src/btbl_*.c` + `src/io_util.c` via PR.
- M3: manual GUI test checklist (T-GUI-01) with screenshots in docs; README screenshots; clean-clone build check; review `gui/` via PR.
- Everyone: fix bugs they find (with a regression test), update VIVA_PREPARATION after studying each module.

**Pending decisions:** push to a private GitHub repo (needs user approval), D13–D15 (instructor).

## 2026-12-05 — Environment verified, project migrated, first real build
- WSL2 Ubuntu-24.04 VERSION 2, normal (non-root) user, DISPLAY=:0 WAYLAND=wayland-0 (WSLg OK).
- Migrated with `cp -a` to `~/bytetable`; `diff -r` identical; 14 commits preserved; git config fixed (filemode true, ignorecase false); file modes normalized to 644/755 (tree clean afterwards). Repo-local git identity copied from the Windows identity (same person).
- **Build/test results (real):** see docs/TEST_RESULTS.md — 0 warnings core; GUI 2 warnings fixed (commit 6981142); 173/173 unit, 22/22 integration, ASan/UBSan clean, Valgrind 0 errors 0 leaks.
- **Work location from now on: `~/bytetable` only** (the D: copy is the old snapshot; do not edit it).
- Next: GUI run + automated GUI walkthrough with screenshots, design polish.

## 2026-12-05 — GUI verified and polished
- Automated walkthrough `gui/tour.c` (env `BYTETABLE_TOUR`): 9/9 steps pass, also under ASan/UBSan — details in TEST_RESULTS.md.
- Polish from screenshots: table values no longer cut, chips natural width, hex page vertical layout without sideways scroll, inspected record auto-scrolled into view, inspector messages not truncated.
- After the changes: `make test` 173/173 + 22/22, `make sanitize` clean, GUI build 0 warnings.
- Commit: 9731f80 `gui: automated walkthrough (BYTETABLE_TOUR) and layout fixes`.
- Still manual: file chooser dialogs (M3 checklist).

## 2026-12-05 — Project functionally complete (local)
- Clean-clone check: `git clone ~/bytetable /tmp/clonetest && make && make test` → 0 warnings, 173/173 unit, 22/22 integration. README instructions verified.
- VS Code: extension `ms-vscode-remote.remote-wsl` v1.104.7 installed on Windows (open the project with `code ~/bytetable` from Ubuntu).
- Commits after migration: 6981142 (GUI warnings), de6719c (test results), 9731f80 (GUI walkthrough + polish), 4faf5d1 (GUI results docs), plus this log update.
- **Not done / waiting on approval:** push to a private GitHub repo; D13–D15 (instructor).
- **Teammate tasks:** unchanged (see "Remaining tasks" above); the M3 manual GUI checklist now only needs the file dialogs + resizing, M2 Valgrind task can re-run and confirm.

## 2026-12-05 — Premium GUI redesign (local commits, not pushed)
- Design references read: Anthropic frontend-design skill; UI UX Pro Max and Impeccable READMEs/SKILL.md
  (principles only, nothing installed: both target web stacks, Impeccable's installer adds a hook).
- New identity: dark token palette, BTBL region colors (header teal, schema amber, records blue) used
  consistently in logo, layout bars, size chart, reader and hex dump; original SVG logo + 13 icons.
- All five screens rebuilt; engine/CLI/tests untouched. Details and results in TEST_RESULTS.md.
- Commits: f07fac3 design system, 386e4a3 shell, 76021fc CSV pages, 169108b reader + hex,
  4e62b90 walkthrough, + docs commit with screenshots (docs/screenshots/).
- Next: manual check of dialogs / drag and drop / shortcuts (M3), push only after approval, D13–D15 pending.

## 2026-12-05 — Demo datasets + "Load demo dataset" button (local commits, not pushed)
- `demo/`: students.csv (valid, 12 rows), sales_large.csv (10,000 rows, the binary is smaller),
  students_invalid.csv (7 deliberate errors), students.btbl (real conversion), students_corrupted.btbl
  (last 9 bytes cut). `demo/make_demo.sh` regenerates the generated files with the real CLI.
- `demo/README.md`: exact schemas, expected results, step-by-step GUI and CLI workflow test.
- GUI: `gui/demo.c`, a "Load demo dataset" menu in the sidebar and on the empty Import page. CSV demos
  load with their documented schema already applied.
- `tests/gui_tour.sh`: one command for the GUI smoke test (now 15 steps). Results in TEST_RESULTS.md.
- Next: user checks the demo flow by hand. Push only after approval. D13–D15 are still pending.

## 2026-12-06 — Final session, step 1: baseline verified, demo work committed
- Baseline matches the handoff exactly (see TEST_RESULTS.md, 2026-12-06).
- Approved demo commits made: 1e75152 demo data, 1b2ac8a GUI demo menu, 9952c84 docs. Not pushed.
- Next: step 2, full technical audit.

## 2026-12-06 — Final session, step 2: technical audit
- Read every engine module (bt_error, io_util, schema, csv, table, validate, btbl_writer, btbl_reader),
  the CLI and the GUI engine calls; compared with REQUIREMENTS.md (OFF-1..8, CORE-1..12, OPT-1..3 met).
- Probed 50 CLI edge cases (int32 bounds, 65535/65536-byte strings, 256/257 columns, CR-only and
  CRLF files, quotes, header-only, empty and BOM-only files, 11 corrupted .btbl variants, I/O errors,
  exit codes, byte-identical round trip of demo/students.csv): all as documented, except:
- **Bug fixed:** `bytetable convert a.csv a.csv` (or `./a.csv`) replaced the input CSV with the binary
  file (the GUI only compared path text). New `bt_same_file()` in io_util.c (device + inode), used by
  the CLI (exit 2) and the GUI. Regression tests: 4 unit checks in test_io.c, IT-19 in integration.sh
  (fails on the old code: exit 0 and the CSV overwritten; passes now).
- **Documented:** an empty line in a one-column CSV is a skipped blank line (write `""` instead).
- **Docs corrected:** ARCHITECTURE.md and COURSE_CONCEPTS.md used planned function names
  (read_all, safe_write_file, validate_table); now the real ones. BINARY_FORMAT.md marked approved (D4).
- Not changed on purpose: architecture, BTBL format, CLI options (no new features).

## 2026-12-06 — Final session, step 3: final verification + step 4 checklist
- Full automated verification passed; numbers in TEST_RESULTS.md (2026-12-06, step 3).
- GUI leak detection was disabled under ASan (GTK), so it is not claimed.
- `docs/MANUAL_GUI_CHECKLIST.md`: 22 exact manual checks (dialogs, drag and drop, shortcuts, resizing,
  demo menu, full workflow, reader, hex, errors) with an empty Result column. Doing and recording it is
  the M3 task.
- Audit changes are uncommitted: waiting for approval to commit.

## 2026-12-06 — Final session: steps 4–5 complete (submission readiness)
- Commits: 69606f4 fix (bt_same_file), 0c449c5 docs, 617decd screenshots/test plan/requirement status,
  1751789 GUI Encode-step text fix. History before them untouched; nothing pushed, no remote.
- Repo review: no credentials, e-mail or personal paths in tracked files; build outputs ignored;
  screenshots retaken with a generic /tmp output path.
- Final verification on committed HEAD from a fresh clone: all green (TEST_RESULTS.md).
- Source export for the study guide: `BYTETABLE_FINAL_SOURCE.zip` in the Windows Downloads folder
  (D:\), built from `git ls-files` + SOURCE_MAP.md + context file + final test log (not in the repo).
- **Remaining (needs people, not code):** manual GUI checklist (M3); UI feedback from the owner;
  push to a private GitHub repo (owner approval); D13–D15 (instructor/team); one-page summary format
  (D14); the teammates' own tests, reviews and VIVA_PREPARATION growth.

## 2026-12-06 — Light redesign on branch `redesign-light` (not merged)
- New light "instrument" look: neutral surfaces, ink buttons, one cobalt accent; header / schema /
  records keep fixed colours (violet / amber / teal) in the hex view, layout bars and the new logo.
  Only `theme.css`, `bytetable.svg`, the light-theme preference and the hex legend layout changed;
  engine, CLI and BTBL format untouched.
- One review pass on real screenshots (1024 and 1280): hex legend moved from a column to a row.
- `docs/ACCEPTANCE.md`: every requirement with file/function, test evidence and status.
- Screenshots retaken (10) from a /tmp clone, so no personal paths appear.
- Verification of the committed branch from a fresh clone: all green (TEST_RESULTS.md).
- **Waiting:** owner approval of the look before merging into main; manual GUI checklist; push
  approval; D13–D15.

## 2026-12-06 — Premium redesign on branch `redesign-premium` (not merged)
- Owner rejected both earlier looks and supplied two reference images (dark bento dashboards).
- New shell: sidebar removed; the title bar holds the wordmark, the five pages in one pill and the
  Demo / Open buttons. Every page rebuilt as tile grids (Import hero + counts + preview; Schema
  editor + valid/issue count tiles + verdict tile + problem inspector; Conversion studio with
  source / size change / output tiles, pipeline and a region-split size chart; Reader tiles;
  Hex anatomy strip above the dump, lime selected-byte card).
- Theme: obsidian / graphite, electric lime accent, gradient hero tiles; regions lavender / peach /
  mint. New logo. Size change now shows the real percentage (larger or smaller).
- One review pass on real screenshots fixed: empty type dropdown text, hex ASCII column clipped at
  1024 px, header too wide for 1024 px (shorter Demo label), uneven top-bar control heights.
- GTK 3 limits: no backdrop blur (translucent gradients instead).
- Verification of the committed branch from a fresh clone: all green (TEST_RESULTS.md).
- **Waiting:** owner picks a design to merge; manual GUI checklist; push approval; D13–D15.

## 2026-12-06 — Release: premium design approved and merged
- Owner approved `redesign-premium` (1baa0fd); design frozen. Four GUI walkthrough steps with 13
  `[check]` assertions added (b82cbb0); `main` fast-forwarded to it, backup branches kept.
- Final verification of `main` from a fresh clone: all green (TEST_RESULTS.md).
- Private GitHub repository: https://github.com/kenzyyy132/ByteTable (only `main` pushed).
- `docs/TEAM_TASKS.md`: M1 / M2 / M3 instructions; their work is done by them, in their own PRs.
- **Still open (people, not code):** hand checks in MANUAL_GUI_CHECKLIST.md; teammate tests,
  reviews and pull requests; D13 (team size), D14 (one-page summary vs report), D15 (AI
  disclosure) with the instructor; one-page summary and team form once their format is known.

## 2026-12-06 — QA session, part 1: code review fixes (commits 2d5df60, e7e7c21, 2c52f48, 7423f1e)
- An engine/CLI review found 13 issues; each was reproduced first and fixed with a test that fails
  on the old code: temp file opened with `O_EXCL`, replaced output keeps its file mode, FIFO input
  refused, NUL inside strings rejected, writer refuses files over 64 MiB, column names without
  edge spaces / BOM (headers trimmed), the cell limit counts data cells only, UTF-8-safe message
  cuts, `bt_hex_line` guard; CLI: strict arguments (exit 2), stdout errors and out-of-memory exit 3.
- GUI: every label and file name shown as valid UTF-8, singular/plural counts, walkthrough step 20
  (Latin-1 CSV with a non-UTF-8 file name), `tests/gui_tour.sh` fails on a build failure or any
  GTK warning.
- Docs: `ACCEPTANCE.md` traceability matrix, `LIVE_DEMO.md` (15-step demo), `BINARY_FORMAT.md`
  limits and checks; `bench/bench.sh` + `make bench`.
- Note: the message of commit 2c52f48 mentions the test fixes found by `gcc -fanalyzer`, but they
  are in 2d5df60. History is not rewritten.
- Results: TEST_RESULTS.md ("QA session").

## 2026-12-07 — QA session, part 2: benchmarks
- `bench/bench.sh` run twice on a quiet machine (RUNS=7 and RUNS=11); both reports saved unedited
  in `bench/results/`; `docs/BENCHMARKS.md` explains environment, method, sizes, times, memory and
  repeatability. Findings: BTBL 75.9% of the CSV for long numbers and 160.7% for small numbers (not
  compression); loading BTBL about 4–7x faster than validating CSV at 100,000+ rows; start-up
  (~1.5 ms) and the safe write (~3 ms) dominate small files; peak memory 108 MiB for a 10 MB CSV.
- `LIVE_DEMO.md` step 9: exact range (60.7–67.2% larger) instead of "about 61%".

## 2026-12-07 — QA session, part 3: GUI review findings C1–C5
- A GUI review reported five problems. Each one was first reproduced with a new walkthrough
  `[check]`: on the old code the 15 existing checks passed and all 9 new ones failed (plus 4 Pango
  warnings for C4). Then one commit per fix, each with only its own checks:
  - C1 `c413854`: a column showed "Valid" although its values were never checked (schema could not
    be built, or a row with the wrong field count was skipped). Now "—" in those cases; column
    states are an enum. Steps 21–22.
  - C2 `b60d6ca`: after a type change or a failed write the Convert page kept the old result and
    "Open in Binary reader" opened the old file. `clear_convert_result()`; `on_convert` split into
    the checks/save and `show_convert_result()`. Steps 23–24.
  - C3 `5b8c795`: Reader / Hex kept the old bytes after Convert overwrote the file they showed;
    now reopened after a successful save. Step 25.
  - C4 `01bd551`: `%.40s` cut a UTF-8 column name in half in the hex byte info; `name_cut()` at a
    character boundary + `g_utf8_make_valid`. Step 26.
  - C5: F5 / Ctrl+Enter only worked on their own page (widget accelerators); now window shortcuts
    that show the page and press its button. Step 26.
- Walkthrough now 27 steps, 24 checks; ACCEPTANCE, TEST_PLAN, LIVE_DEMO and the manual checklist
  updated.
- **Next:** the "plausible" list of the GUI review (confirm before fixing), then GUI memory check
  under LeakSanitizer.

## 2026-12-07 — QA session, part 4: the "plausible" list of the GUI review
- Each item was checked on the old code first (log: audit folder, outside the repo):
  - `tests/gui_tour.sh` deleted any OUTDIR given to it: a folder holding `important.txt` lost it.
    `cf61e5d`: only an empty folder or one with the script's marker file is emptied; anything else
    is refused (exit 2) before the build. New IT-31 (integration now 43 tests).
  - Drops on the Convert destination box, the record number box and the hex dump never reached the
    window (each is a text drop target of its own). `59c0a93`: `gtk_drag_dest_unset` on the three.
    Step 27 (manual rows 5–6 still need a real mouse drop).
  - A record past the 16 KiB of the hex dump: the dump jumped back to the previous record, with no
    explanation (`scroll 0 of 20001`). `6f9d978`: scroll to the end, the inspector says the record
    is not shown. Step 28. `849f3fc`: the step waits until GTK has laid out the dump (the check
    had run too early at 1536×1024 and 1920×1080; the GUI code was fine).
  - The hex page's "Open file…" (any file) dialog started with the `*.btbl` filter (a small GTK
    probe printed the selected filter). `f0920c2`: no filter there. Manual row 23 (new).
  - `BT_MAX_COLUMNS` arrays in the GUI: not a bug (`csv_parse` refuses a 257th field). `0090260`:
    explicit check in `app_load_csv`, comments at the arrays; steps 29–30 (256 load, 257 refused).
- Walkthrough now 30 steps, 29 checks. Seen for Phase 5: the inspector's string text uses
  `%.80s` (can end in "�" for a cut UTF-8 letter), "All 1 records are valid".
- **Next:** GUI memory check under LeakSanitizer (Phase 4).
