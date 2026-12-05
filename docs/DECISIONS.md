# Decisions

Status: PENDING = waiting for team approval, APPROVED, REJECTED, OPEN = waiting for instructor.

| ID | Decision | Status |
|---|---|---|
| D1 | WSL2 + Ubuntu 24.04 on each laptop; packages: `build-essential gdb valgrind pkg-config libgtk-3-dev` (+ `git` only if missing) | APPROVED 2026-12-05 |
| D2 | Project folder `~/bytetable` in the Linux filesystem (not `D:\bytetable`), opened with VS Code WSL. All existing docs migrated safely in Phase 1b. Reasons in docs/SETUP.md | APPROVED 2026-12-05 |
| D3 | `--schema "name:type,..."` (CLI) + GUI editor; CSV header must match schema names in order | APPROVED |
| D4 | `.btbl` v1 as in BINARY_FORMAT.md | APPROVED |
| D5 | In-memory, 64 MiB input limit **plus** checks on decoded memory, every allocation size and size arithmetic overflow | APPROVED (with conditions) |
| D6 | INT32 + STRING only in v1 | APPROVED |
| D7 | Multiline quoted fields, only if the parser stays understandable and on schedule; otherwise reject them with a clear error | APPROVED (conditional) |
| D8 | temp file + fsync + rename; old output untouched on failure | APPROVED |
| D9 | GTK 3 via WSLg, subject to a passing GUI smoke test (Phase 1a) | APPROVED (conditional) |
| D10 | Own minimal `CHECK()` macro tests | APPROVED |
| D11 | No NULL support; empty INT32 is an error | APPROVED |
| D12 | `.gitattributes`: `* text=auto eol=lf`, `tests/fixtures/** -text` | APPROVED |
| D13 | 3-member team accepted? | OPEN (instructor) |
| D14 | One-page summary vs full report | OPEN (instructor) |
| D15 | AI assistance disclosure | OPEN (team/instructor) |
| — | Size claims: never claim the binary is always smaller or gets smaller with more rows; measure real sizes | APPROVED rule |
| — | Hex viewer = priority enhancement after mandatory features | APPROVED rule |
