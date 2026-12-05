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
