# Requirements

Legend: **OFF** = official (catalog / instructor), **CORE** = our proposed must-have,
**OPT** = optional, done only if on schedule.

## Official (catalog Project 63 + instructor announcement)
| ID | Requirement | Source |
|---|---|---|
| OFF-1 | Convert CSV to a compact binary table using a schema | Catalog p.29 |
| OFF-2 | Validate fields | Catalog p.29 |
| OFF-3 | Read the binary table back | Catalog p.29 |
| OFF-4 | Organized source, README (prereqs, build, run, usage, tests), sample data | Catalog pp.2–5 |
| OFF-5 | Meaningful validation and error handling | Catalog |
| OFF-6 | Tests and fixtures: normal, edge, error cases; reproducible results | Catalog |
| OFF-7 | Functional GUI using the real implementation (no static mockup), documented | Catalog |
| OFF-8 | Honest limitations; clean-environment reproducibility | Catalog |
| OFF-9 | GitHub repo with meaningful incremental commit history | Instructor |
| OFF-10 | One-page summary (format pending) + team information form (pending) | Instructor |
| OFF-11 | Oral exam: System, Fekra, Coding, Logic. No presentation | Instructor |
| OFF-12 | Team size 8–10 in catalog. We are 3 → **instructor approval needs confirmation** | Catalog |
| OFF-13 | Original report items (roles, architecture, tests...). Whether the one-page summary replaces it is **unconfirmed** | Catalog |

## Core (proposed)
| ID | Requirement |
|---|---|
| CORE-1 | Schema: 1–256 columns, names 1–64 bytes, unique, no control chars, no `,` or `:` (spaces/UTF-8 allowed so real headers work); types INT32, STRING. Total cells ≤ 2,000,000 (memory guard, D5) |
| CORE-2 | CSV dialect (RFC-4180 style): mandatory header row; comma separator; quoted fields; `""` escape; commas and newlines inside quotes; LF or CRLF; last line may lack newline |
| CORE-3 | Header names must match schema names in order (D3) |
| CORE-4 | Every row must have exactly column_count fields |
| CORE-5 | INT32: optional sign + digits only, no spaces, range −2147483648..2147483647; empty is an error |
| CORE-6 | STRING: 0..65535 bytes; longer is an error (never truncated) |
| CORE-7 | Malformed CSV (unterminated quote, text after closing quote) → error with line number |
| CORE-8 | Binary format v1 exactly as in BINARY_FORMAT.md; reader rejects bad magic, version, truncated, trailing data |
| CORE-9 | Output written safely (temp + fsync + rename); failed conversion leaves old output intact |
| CORE-10 | CLI: convert, validate, read, info |
| CORE-11 | GUI: open CSV + preview, schema editor with type dropdowns, validate, convert, open .btbl + decoded table, real sizes and counts, status and errors |
| CORE-12 | `make test` (unit + round-trip + known-byte), `make sanitize` (ASan + UBSan), `-Wall -Wextra -Wpedantic` clean |

## Optional (cut first if late, in this order: last item is cut first)
- OPT-1 **Priority enhancement:** hex viewer in GUI (reads real file bytes; shows endianness for the viva). Starts only after mandatory convert/validate/read/GUI work is done
- OPT-2 Schema type suggestion (int32 if every value parses)
- OPT-3 Valgrind run documented
- OPT-4 FLOAT64 type (needs NaN/precision policy)
- OPT-5 BOOL type

## Status (2026-12-06, checked against the code and tests)
| Requirement | Status |
|---|---|
| OFF-1..3, CORE-1..10 | Met. Engine + CLI; tests in TEST_PLAN.md, results in TEST_RESULTS.md |
| OFF-4 | Met: README, `demo/` sample data, `tests/fixtures/` |
| OFF-5 | Met: every error has a code, line and column; CLI exit codes 0/1/2/3 |
| OFF-6, CORE-12 | Met: 177 unit checks, 24 integration tests, sanitizers, Valgrind |
| OFF-7, CORE-11 | Met: GTK 3 GUI on the real engine; automated walkthrough; manual checklist pending (T-GUI-01) |
| OFF-8 | Met: limitations in README; clean-clone build verified |
| OPT-1..3 | Done: hex inspector, type suggestion, Valgrind. OPT-4/5 not done (out of scope) |
| OFF-9 | Pending: local history only; push to GitHub needs the owner's approval |
| OFF-10, OFF-12, OFF-13 | Pending instructor decisions (D13, D14) |
| AI disclosure | Pending team/instructor decision (D15) |

## Limits and non-goals
CSV input max 64 MiB (D5); max 2^32−1 rows; no NULL values (empty INT32 = error); no custom
delimiters; no compression, encryption, indexing or querying; not a database engine; no networking or threads.
