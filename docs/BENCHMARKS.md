# Benchmarks

Real measurements of the `bytetable` CLI on generated data. Every number below comes from
`bench/bench.sh`; the full, unedited output of both runs is in
[`bench/results/`](../bench/results/). Nothing here is estimated.

**Short version**

- BTBL is **not compression**. It is a typed binary layout. It was **smaller** for a table of long
  numbers (75.9% of the CSV) and **larger** for a table of small numbers (160.7% of the CSV).
- Loading a `.btbl` into a typed table (`info`) was about **5x faster** than parsing and checking
  the same data as CSV (`validate`) at 100,000+ rows. Below about 1,000 rows both take about the
  same time, because starting the process costs more than the work.
- Peak memory grows with the data: about **108 MiB** to validate a 10 MB CSV, about **45 MiB** to
  load the equivalent 7.9 MB `.btbl`.
- Timings on this WSL2 laptop varied by up to about 50% between two runs; memory and file sizes do not
  vary at all.

## 1. How to reproduce

```bash
make bench                              # = bash bench/bench.sh, 7 timed runs per measurement
RUNS=11 bash bench/bench.sh             # what run 2 below used
RUNS=3 SIZES="1000 10000" bash bench/bench.sh   # quick check
```

The script needs GNU time (`/usr/bin/time`, package `time`) for peak memory. It writes only
`build/`, `build-bench/` and a fresh `/tmp/bytetable-bench.XXXXXX/` folder (generated files are
deleted at the end; `raw.tsv` and `report.md` stay there).

## 2. Environment

| | |
|---|---|
| Date | 2026-12-07 about 01:35 local time (EET), one run after the other. The reports print the UTC date, 2026-12-06. |
| Machine | laptop, 11th Gen Intel Core i7-11370H @ 3.30 GHz, 8 logical CPUs |
| OS | Windows 11 + WSL2, kernel 6.18.58.1-microsoft-standard-WSL2, Ubuntu 24.04 |
| Compiler | gcc 13.3.0 |
| Load | no other build, test or agent running (load average 0.1–0.8 during the runs) |
| Files | `/tmp` inside WSL2 (ext4 virtual disk) |

## 3. Method

- **Data.** Two deterministic CSV profiles made by a fixed-seed generator in awk (no randomness,
  so every run uses identical bytes), at 100, 1,000, 10,000, 100,000 and 200,000 rows. All files
  stay inside the documented limits (64 MiB, 2,000,000 data cells).
  - `sales`: 8 columns: six int32 columns with large values (ids around 100,000,000, prices,
    totals) and two short strings (city, channel). Same generator as `demo/sales_large.csv`.
  - `readings`: 6 columns: five int32 columns with small values (0–99, 0/1) and one 1-letter
    string.
- **Builds.** The same sources are built twice: `build/` (the normal `make` flags, `-O0 -g`) and
  `build-bench/` (the same flags plus `-O2`).
- **Commands timed** (whole process, start-up included):

  | Name | Command | What it does |
  |---|---|---|
  | validate | `bytetable validate f.csv --schema S` | read the file, parse CSV, check every value, build the typed table |
  | convert | `bytetable convert f.csv f.btbl --schema S` | validate, encode, write a temp file, `fsync`, `rename` |
  | info | `bytetable info f.btbl` | read the file, check and decode every record into the typed table |
  | read | `bytetable read f.btbl` | decode, then print the whole table as CSV text (to `/dev/null`) |

- **Timing.** One warm-up run (also checks the exit code), then `RUNS` timed runs with
  `date +%s%N` around the command. Reported: median (and minimum) in milliseconds.
  `bytetable --version` is timed as the fixed cost of starting a process.
- **Memory.** Peak resident set size (`/usr/bin/time -f %M`), median of 3 runs.
- **Correctness.** For every file, `bytetable read f.btbl` must give back the original CSV byte for
  byte (`cmp`), otherwise the script stops. All 10 round trips were identical in both runs.

## 4. File sizes

Sizes do not depend on timing, so both runs gave identical numbers.

| Profile | Rows | Columns | CSV bytes | BTBL bytes | BTBL / CSV |
|---|---:|---:|---:|---:|---:|
| sales | 100 | 8 | 5309 | 4082 | 76.9% |
| sales | 1000 | 8 | 52113 | 39625 | 76.0% |
| sales | 10000 | 8 | 520962 | 395508 | 75.9% |
| sales | 100000 | 8 | 5208882 | 3953602 | 75.9% |
| sales | 200000 | 8 | 10418162 | 7907561 | 75.9% |
| readings | 100 | 6 | 1407 | 2353 | 167.2% |
| readings | 1000 | 6 | 14167 | 23053 | 162.7% |
| readings | 10000 | 6 | 143175 | 230053 | 160.7% |
| readings | 100000 | 6 | 1431206 | 2300053 | 160.7% |
| readings | 200000 | 6 | 2863011 | 4600053 | 160.7% |

**Why.** BTBL stores every int32 in exactly 4 bytes and every string as a 2-byte length plus its
bytes; the CSV stores digits, commas and line breaks.

- `readings`: a typical row such as `3,14,27,58,1,C` is about 14.3 bytes of text on average, but in BTBL it is
  always 5 × 4 + (2 + 1) = **23 bytes**. Values of one or two digits are shorter as text than as
  int32, so BTBL is larger. The file is exactly 53 + 23 × rows bytes (12-byte header + 41-byte
  schema), e.g. 53 + 23 × 100000 = 2,300,053.
- `sales`: a 9-digit id plus its comma is 10 bytes of text but 4 bytes of int32, so BTBL is
  smaller. Its fixed part is 111 bytes (12-byte header + 99-byte schema).
- The ratio settles once the fixed header and schema are small next to the records; it does not
  keep improving with more rows. It depends on the **values**, not on the row count.

## 5. Time (run 2, 11 runs per cell)

Median (minimum) wall time in ms of the whole process. `rows/s` = rows / median time.

### `build/` (`-O0 -g`, the default `make`)

Process start-up (`bytetable --version`): 1.4 ms

| Profile | Rows | validate (CSV -> table) | convert (CSV -> .btbl) | info (.btbl -> table) | read (.btbl -> CSV text) | rows/s convert | rows/s info |
|---|---:|---:|---:|---:|---:|---:|---:|
| sales | 100 | 1.6 (1.3) | 4.6 (4.3) | 1.5 (1.3) | 1.8 (1.3) | 21896 | 66934 |
| sales | 1000 | 2.4 (2.2) | 7.9 (6.4) | 1.7 (1.5) | 2.1 (1.9) | 126183 | 577034 |
| sales | 10000 | 12.9 (10.5) | 22.7 (18.5) | 3.7 (3.3) | 8.4 (6.1) | 441131 | 2693966 |
| sales | 100000 | 125.3 (105.3) | 142.1 (129.7) | 22.9 (20.5) | 56.0 (52.1) | 703933 | 4375027 |
| sales | 200000 | 278.8 (245.7) | 408.6 (330.4) | 52.2 (46.9) | 128.7 (111.6) | 489425 | 3827824 |
| readings | 100 | 1.5 (1.4) | 4.2 (4.0) | 1.4 (1.3) | 1.8 (1.5) | 23657 | 72727 |
| readings | 1000 | 2.0 (1.8) | 5.2 (4.3) | 1.5 (1.4) | 1.9 (1.8) | 192901 | 647668 |
| readings | 10000 | 12.2 (6.3) | 14.7 (12.8) | 4.6 (3.3) | 5.5 (4.8) | 678012 | 2176279 |
| readings | 100000 | 91.4 (62.5) | 98.1 (78.0) | 17.9 (15.6) | 46.2 (42.2) | 1018869 | 5591278 |
| readings | 200000 | 162.4 (126.5) | 178.4 (147.4) | 31.6 (27.3) | 87.9 (78.2) | 1121001 | 6328914 |

### `build-bench/` (`-O2 -g`)

Process start-up (`bytetable --version`): 1.7 ms

| Profile | Rows | validate (CSV -> table) | convert (CSV -> .btbl) | info (.btbl -> table) | read (.btbl -> CSV text) | rows/s convert | rows/s info |
|---|---:|---:|---:|---:|---:|---:|---:|
| sales | 100 | 1.7 (1.5) | 5.0 (4.8) | 1.4 (1.3) | 1.3 (1.2) | 20113 | 72886 |
| sales | 1000 | 2.1 (1.9) | 5.2 (4.8) | 1.6 (1.4) | 2.5 (1.7) | 191975 | 612370 |
| sales | 10000 | 12.5 (9.0) | 17.7 (15.0) | 3.8 (2.9) | 7.0 (5.8) | 564111 | 2644803 |
| sales | 100000 | 111.2 (92.7) | 145.4 (122.0) | 26.0 (19.9) | 57.5 (50.4) | 687767 | 3844971 |
| sales | 200000 | 194.2 (173.5) | 215.7 (201.4) | 36.1 (33.7) | 104.9 (94.5) | 927368 | 5543237 |
| readings | 100 | 1.8 (1.5) | 6.0 (4.7) | 1.6 (1.4) | 1.9 (1.6) | 16807 | 62696 |
| readings | 1000 | 2.1 (1.7) | 6.2 (4.8) | 1.5 (1.4) | 2.3 (1.9) | 160385 | 667557 |
| readings | 10000 | 7.2 (6.7) | 13.3 (12.5) | 2.9 (2.2) | 6.1 (5.5) | 751654 | 3424658 |
| readings | 100000 | 100.2 (62.7) | 82.7 (65.3) | 15.8 (12.2) | 45.3 (36.4) | 1209219 | 6346789 |
| readings | 200000 | 118.1 (108.0) | 146.8 (122.0) | 23.5 (20.0) | 67.3 (61.0) | 1362843 | 8521517 |

## 6. Peak memory (max RSS, MiB)

`build/` (`-O0`). The `-O2` build measured the same values within 0.1 MiB (see the result files).

| Profile | Rows | validate | convert | info | read |
|---|---:|---:|---:|---:|---:|
| sales | 100 | 1.7 | 1.7 | 1.7 | 1.8 |
| sales | 1000 | 2.1 | 2.1 | 1.8 | 1.9 |
| sales | 10000 | 6.6 | 6.6 | 3.5 | 3.5 |
| sales | 100000 | 54.6 | 54.7 | 23.3 | 23.3 |
| sales | 200000 | 108.1 | 108.1 | 45.4 | 45.4 |
| readings | 100 | 1.8 | 1.7 | 1.8 | 1.8 |
| readings | 1000 | 1.9 | 1.9 | 1.8 | 1.9 |
| readings | 10000 | 5.4 | 5.4 | 2.8 | 2.8 |
| readings | 100000 | 42.4 | 42.4 | 15.7 | 15.7 |
| readings | 200000 | 83.7 | 83.7 | 30.1 | 30.1 |

## 7. What the numbers show

1. **Small files measure the process, not the format.** Starting `bytetable` takes about 1.4–1.7 ms.
   At 100 rows every command except `convert` takes 1.3–1.9 ms, so the differences there are noise.
2. **`convert` pays for a safe write.** At 100–1,000 rows `convert` is about 3 ms slower than
   `validate` (median difference 2.7–5.6 ms in both runs): it creates a temporary file, calls
   `fsync()` and renames it over the target. That is the price of never leaving a half-written
   file. For large files the extra time grows with the bytes written and varied the most between
   runs (9–130 ms at 200,000 rows), because it depends on the virtual disk.
3. **Loading BTBL is faster than parsing CSV.** `validate` / `info` (median ratio):

   | Rows | run 1, -O0 | run 1, -O2 | run 2, -O0 | run 2, -O2 |
   |---|---:|---:|---:|---:|
   | sales 10,000 | 3.6x | 3.6x | 3.5x | 3.3x |
   | sales 100,000 | 2.7x | 5.6x | 5.5x | 4.3x |
   | sales 200,000 | 6.7x | 5.5x | 5.3x | 5.4x |
   | readings 10,000 | 2.4x | 2.3x | 2.7x | 2.5x |
   | readings 100,000 | 4.1x | 5.7x | 5.1x | 6.4x |
   | readings 200,000 | 3.6x | 4.9x | 5.1x | 5.0x |

   At 100,000+ rows most cells are 4–7x; the two lowest (2.7x and 3.6x) are run 1 medians at
   `-O0`. At 10,000 rows the gap is 2.3–3.6x, at 1,000 rows and below it is lost in the start-up time.
   Reason: the CSV path looks at every character (quotes, commas, line ends), copies every field
   into its own string and then converts text to numbers with range checks. The BTBL path knows
   every field's size from the schema: it reads 4 bytes per int32 and a 2-byte length per string.
   The comparison is `info` against `validate` because both end with the same typed table in
   memory; `read` also turns the table back into CSV text, so it is slower than `info`.
4. **`-O2` is not a clear win here.** Up to 100,000 rows the `-O0` / `-O2` ratios of the medians
   are noisy and go both ways (0.75–1.7, one outlier 3.1). At 200,000 rows `-O2` was 1.2–1.7x faster in both
   runs. Much of the time is spent in the C library (`malloc`, `strtol`, `read`), which is already
   optimized, and in the kernel. The project keeps `-O0 -g` as the default build because it is
   easier to debug and to explain.
5. **Memory.** Validating the 10.4 MB `sales` CSV peaks at 108.1 MiB (about 71 bytes per data cell
   for 1,600,000 cells; `readings`: 83.7 MiB, about 73 bytes per cell). The whole file is read into
   memory, the CSV parser keeps every field as its own `malloc`'d string, and then the typed table
   is built next to it. Loading the 7.9 MB `.btbl` peaks at 45.4 MiB (about 30 bytes per cell):
   the file bytes plus the typed table, with no text fields in between (`readings`: 30.1 MiB, about
   26 bytes per cell). Memory does not change with
   `-O2` and is identical between runs.
6. **Throughput.** On this machine `convert` handled about 0.4–1.4 million rows per second and
   `info` about 2–10 million rows per second at 10,000+ rows (both runs, both builds).

## 8. Repeatability and limits of these numbers

- Two runs, one after the other on the same quiet machine: individual medians differed by up to
  about 50% (for example `sales` 200,000 `convert` at `-O0`: 275.1 ms in run 1, 408.6 ms in
  run 2). WSL2 runs inside a virtual machine; the CPU changes its clock speed (Turbo Boost), and
  Windows keeps running in the background. Read the tables as orders of magnitude and ratios, not
  as exact values. File sizes, round trips and memory were identical in both runs.
- Wall time includes process start-up, reading the input file and (for `read`) writing to
  `/dev/null`. The input files were in the page cache after the warm-up run, so disk read speed is
  not measured; disk write speed is part of `convert`.
- One laptop, one compiler (gcc 13.3.0), one OS. Other machines will give other absolute numbers.
- The data is synthetic. Real files with long text columns will have a BTBL / CSV ratio close to
  100% (each string costs its bytes + 2 instead of its bytes + 1 comma, plus quotes if any).
- Largest size tested: 200,000 rows (1,600,000 data cells, 10.4 MB). The program's limits are
  64 MiB per file and 2,000,000 data cells (`docs/BINARY_FORMAT.md`).
