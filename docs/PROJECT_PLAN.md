# Project Plan — ByteTable (CSC4041 Project 63)

## Team responsibilities (all three must understand everything)
| Member | Owns | Also |
|---|---|---|
| M1 | schema.c, csv.c, validate.c + their tests | reviews M2's reader bounds checks |
| M2 | io_util.c, btbl_writer.c, btbl_reader.c, table.c + binary/round-trip tests | reviews M1's parser |
| M3 | Makefile, cli/main.c, GUI, README, integration tests, release build | reviews error messages and docs |
Each member commits their own work from their own GitHub account. Pair-review before merging.

## Roadmap (checkpoints = one approval and one commit each)
| Date | Phase | Checkpoints | Evidence |
|---|---|---|---|
| Dec 5 | 0–1 | 0 design docs (this) → 1a WSL + toolchain on 3 laptops → 1b git repo, .gitignore/.gitattributes, Makefile, hello-build, test runner skeleton | clean `make`, `make test` runs 0 tests |
| Dec 6 | 2–3 | 2 bt_error + schema + tests → 3a io_util read_all → 3b CSV state machine + tests | T-SCH, T-CSV pass |
| Dec 7 | 4 | 4a int32 parsing/overflow → 4b validate_table + BtTable ownership → 4c `make sanitize` | T-VAL pass, ASan clean |
| Dec 8 | 5 | 5a byte encoders + known-byte test → 5b btbl_writer + safe_write_file | T-BIN-01, T-IO-03 |
| Dec 9 | 6–7 | 6 bounds-checked reader + malformed tests → 7 CLI + round trip | T-BIN-02..05, T-RT-01, working core |
| Dec 10 | 8a | GTK shell, sidebar, theme, CSV open + preview, schema editor | real files shown |
| Dec 11 | 8b | validate/convert/read views, sizes and counts, error dialogs; OPT hex viewer | GUI demo, feature complete |
| Dec 12 | 9–10a | full tests + sanitizers, clean clone build, README, limitations. **FEATURE FREEZE** | release candidate |
| Dec 13 | Study | System + Fekra, T1–T4 tied to our code | — |
| Dec 14 | Study | Coding + Logic: trace functions, memory, syscalls, live edits | — |
| Dec 15 | Mock viva | each member answers alone, demo rehearsal, paperwork | — |
| Dec 16 | Viva | — | — |

## Risks
| Risk | Impact | Mitigation |
|---|---|---|
| WSL not installed (verified 2026-12-05); needs admin + reboot | Blocks everything | Install first today. Fallback: one working laptop + pair programming, or Ubuntu VM/live USB |
| GTK learning curve | GUI late | Core frozen by Dec 9; GTK 3 TreeView; keep GUI small; hex viewer is first cut |
| Parser edge cases (quotes, CRLF) | Bugs | State machine + fixture tests written with the parser |
| Running out of Claude usage | Slower help | Docs keep context; members can continue from PROGRESS.md |
| 3-member team not approved | Admin | Ask instructor this week (D13) |
| Windows line endings corrupt fixtures | Wrong test results | .gitattributes (D12) |

## Cut order if late
GUI polish extras → type suggestion → Valgrind write-up → hex viewer (priority enhancement, cut last; it supports the endianness demo). Never cut: validation, read-back, tests, functional GUI. Deadlines are fixed: complete Dec 11, freeze Dec 12, study Dec 13–15.
