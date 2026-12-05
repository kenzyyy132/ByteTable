# ByteTable Binary Format — `.btbl` version 1 (PROPOSED, pending approval D4)

Status: design only. Nothing implemented yet.

## Rules
- All multi-byte integers are **little-endian**, written byte-by-byte with shifts
  (`buf[0] = v & 0xFF; buf[1] = (v >> 8) & 0xFF; ...`). Never `write()` a C struct
  directly (padding, alignment, host endianness, pointers are meaningless on disk).
- No padding anywhere. Fields follow each other directly.
- Strings are raw bytes (UTF-8 passes through unchanged), **length-prefixed, no NUL** on disk.
- The file is self-describing: the reader needs only the `.btbl` file, never the CSV.
- Binary is not encryption or compression. Small files may grow because of the header.

## Layout

```
+---------------- HEADER (12 bytes) ----------------+
| off | size | field         | value / rule         |
|  0  |  4   | magic         | "BTBL" 42 54 42 4C   |
|  4  |  2   | version       | u16 = 1              |
|  6  |  2   | column_count  | u16, 1..256          |
|  8  |  4   | row_count     | u32, 0..2^32-1       |
+---------------- SCHEMA (column_count times) ------+
|      1     | type          | u8: 1=INT32 2=STRING |
|      1     | name_len      | u8, 1..64            |
|  name_len  | name          | bytes, no NUL        |
+---------------- RECORDS (row_count times) --------+
| for each column in schema order:                  |
|   INT32  : 4 bytes, two's complement, LE          |
|   STRING : u16 length (0..65535) + length bytes   |
+---------------------------------------------------+
| EOF must come exactly after the last record       |
```

Type code 3 is reserved for FLOAT64 (optional, only if approved, D6).

## Worked example (to be verified byte-by-byte by a known-byte test, T-BIN-01)

CSV (39 bytes, LF endings):
```
id,name,grade
101,Ahmed,90
102,Mona,85
```
Schema: `id:int32, name:string, grade:int32`

```
42 54 42 4C  01 00  03 00  02 00 00 00     header: "BTBL", v1, 3 cols, 2 rows   (12)
01 02 69 64                                 INT32  "id"                          (4)
02 04 6E 61 6D 65                           STRING "name"                        (6)
01 05 67 72 61 64 65                        INT32  "grade"                       (7)
65 00 00 00  05 00 41 68 6D 65 64  5A 00 00 00   row 1: 101, "Ahmed", 90         (15)
66 00 00 00  04 00 4D 6F 6E 61     55 00 00 00   row 2: 102, "Mona", 85          (14)
```
Total = 58 bytes > 39 bytes CSV. For this file, binary is **larger**.

### Size is data-dependent, not row-count-dependent (do not over-claim)
Per field, compared with the CSV text including its 1 delimiter byte (`,` or `\n`):
| Field | CSV bytes | BTBL bytes | Result |
|---|---|---|---|
| INT32 with d characters (`90` → d=2) | d + 1 | 4 | smaller only if d ≥ 4 (e.g. `1000`, `-100`); `90` costs +1 |
| STRING of n bytes, unquoted | n + 1 | n + 2 | always +1 byte |
| STRING that needed CSV quotes | n + 3 + escaped quotes | n + 2 | smaller |
Plus fixed overhead: 12-byte header + schema. CRLF files have 1 extra CSV byte per row.
So more rows **only** helps if the typical row saves bytes. A table of small numbers and short
strings can stay larger forever. We will **measure real files** (CLI `info` prints both sizes)
and record results in TEST_RESULTS.md. Negative example: `-1` → `FF FF FF FF`.

## Reader validation (each one is an error, never a crash)
1. File shorter than 12 bytes → truncated header.
2. Magic != "BTBL" → not a ByteTable file.
3. Version != 1 → unsupported version.
4. column_count == 0 or > 256 → invalid header.
5. Unknown type code, name_len 0 or > 64 → invalid schema.
6. Any read past end of data → truncated file (report row/column).
7. row_count larger than the remaining bytes could possibly hold (each row needs at
   least a minimum size) → reject **before** allocating memory (protects from huge malloc).
8. Extra bytes after the last record → trailing garbage error.

## Writer safety
Encode into a memory buffer → write to `output.tmp` with a full write loop (short writes,
EINTR) → `fsync` → `close` (checked) → `rename(tmp, output)`. On any failure: delete the
temp file and leave any existing output untouched (D8).
