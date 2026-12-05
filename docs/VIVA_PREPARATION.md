# Viva Preparation (grows after every checkpoint)

Categories: **S** System · **F** Fekra (idea) · **C** Coding · **L** Logic.
Practice: each member answers alone first, then compare with the short answer.

## Phase 0 — Design (2026-12-05)
1. **F** What does ByteTable do and why convert CSV to binary?
   *Converts a CSV text table into a schema-described binary file and reads it back. Numbers are stored in fixed 4-byte form instead of text, so files can be smaller and faster to parse, with types validated once at conversion time.*
2. **F** Is the binary file always smaller? Give an example.
   *No. Our 3-row example is 39 bytes as CSV and 58 bytes as `.btbl`. Size depends on the data, not on the row count: an INT32 is always 4 bytes, so it saves space only for values written with 4+ characters, and an unquoted string costs 1 extra byte (2-byte length vs 1 comma). We measure actual sizes instead of assuming.*
3. **F** Why do we need a schema?
   *Binary bytes have no meaning by themselves. The schema tells the writer how to encode each column and tells the reader how to decode it. It is stored inside the file so the CSV is not needed later.*
4. **S/C** Why not `write(fd, &row, sizeof row)` for a struct?
   *Structs contain compiler padding, host-dependent endianness and pointers (for strings) that are meaningless in a file. We encode each field explicitly, byte by byte, in little-endian.*
5. **C** Write the 4 bytes of int32 `101` and `-1` in little-endian.
   *`65 00 00 00` and `FF FF FF FF`.*
6. **L** How can the reader detect a truncated file?
   *Every read goes through a cursor that checks `pos + n <= length` first. If it fails, the file is truncated, so we return an error with the row and column instead of reading out of bounds.*
7. **S** Why write to a temp file and then `rename`?
   *If the conversion fails half-way, the old output stays intact. `rename` on the same filesystem replaces the file atomically. `fsync` asks the kernel to flush the data to storage first.*
8. **F** Why no threads or networking?
   *The project is a local file converter. Adding them would add complexity and bugs without serving a requirement. We use them only where justified, as the course guidance says.*

## Exercise (each member, on paper)
Write the full hex bytes of a `.btbl` file for schema `x:int32` with rows `-2` and `300`.
(Check: header `42 54 42 4C 01 00 01 00 02 00 00 00`, column `01 01 78`, rows `FE FF FF FF`, `2C 01 00 00`.)
