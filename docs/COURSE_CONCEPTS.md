# Course Concepts → ByteTable (planned mapping; update with real file:function refs as code lands)

| Tutorial | Concepts | Where in ByteTable |
|---|---|---|
| T1 C fundamentals (pp.2–20) | compile/link, headers as interfaces, `size_t`, `<stdint.h>` exact widths, loops, `switch`, strings and NUL, `snprintf` truncation check, `-Wall -Wextra -Wpedantic` | Makefile, module headers, CSV state machine (`switch` on state), BtError messages via `snprintf`, `uint8_t/uint16_t/int32_t` in format |
| T2 Pointers (pp.2–16) | addresses, little-endian bytes (`42` → `2A 00 00 00`), pointer arithmetic, passing pointers to modify caller data, `->`, `const` data, ASan/UBSan, GDB `x/4xw`, IntVec dynamic array API | Byte encoding/decoding with shifts, `const char *` inputs, output params (`BtError *err`, `BtTable **out`), dynamic row arrays modelled on IntVec |
| T3 Heap and ownership (pp.2–24) | malloc/calloc/realloc safe pattern, overflow guard, cleanup on every path, leaks/double free/UAF, ownership contracts, dynamic string, sanitizers, Valgrind | CsvTable/BtTable create/free, growing field buffers, `goto cleanup` error paths, `make sanitize`, ownership notes in headers |
| T4 Syscalls and file I/O (pp.2–18) | FDs, `open/read/write/close`, short reads/writes, EOF = 0, `errno`/`strerror`, EINTR, raw vs stdio, `fsync`, atomic `rename`, TLV, truncated-record recovery | `io_util.c`: `read_all`, `write_all`, `safe_write_file`; length-prefixed strings (TLV idea); reader detects truncation |
| T5 Processes/signals | fork/exec/pipes | **Not used** (GUI links the library directly). Can be mentioned as an alternative design |
| T6 Networking | TCP stream has no message boundaries, buffering, partial data | Concept only: our parser handles input as a byte stream and keeps state across field/line boundaries |
| T7 Threads | mutex, condvar, TSan | **Not used**. Conversion is fast for in-scope sizes. Background thread possible future work |
