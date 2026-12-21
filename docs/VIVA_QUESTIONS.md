# Viva practice · CSC4041 project 63

Practise a short answer, then point to one line or test. Start with [the 44-byte example](CONVERSION_DRY_RUN.md).

## SYSTEM

**Why C?** C17 gives us explicit control over byte layout, pointers, allocation and POSIX I/O. We must supply our own bounds and lifetime checks.

**What is a descriptor?** A process-local integer referring to an open resource. Zero can be valid. Check a failed open with `fd < 0`.

**Why can read return fewer bytes?** It reports what it transferred. The file can end or change. For a positive request, zero indicates EOF. A negative result requires checking errno.

**What if write is interrupted?** Retry a negative return with EINTR. For a positive short result advance the pointer by the completed count. Other failures stop publishing.

**Why fsync and close?** A successful write can still be buffered. Request persistence and check close for delayed errors before rename.

**Why rename?** Readers opening the path should see a complete old or new file. Same-directory temporary creation keeps replacement on one filesystem. Directory sync is best effort.

**What if someone already owns the temporary path?** O_EXCL refuses creation. We do not reuse or delete their file. The CLI and GUI also check file identity before saving.

**What is heap ownership?** The owner must release an allocation exactly once. A borrowed cell pointer is invalid after its table is freed.

**What if malloc fails?** Return an error and release completed pieces. The validator's zeroed array lets cleanup safely free unfilled string slots.

**How do you prevent leaks?** Follow each transfer. CSV owns copied fields, typed tables own string copies, the GUI owns snapshots. Test with ASan and Memcheck. Passing checks cover exercised paths only.

## FEKRA

**What problem does this solve?** Convert textual CSV into a self-describing typed table. A reader can recover the schema and values without the source.

**Why a schema?** `001` can be an integer or an identifier. Choosing string preserves the zeros. A proposed type is editable.

**Why can binary be larger?** The header costs 12 bytes, every column has a descriptor, every integer costs four bytes and every string adds a two-byte prefix. Our example grows by 17 bytes. Long decimal numbers may save space.

**Does the converter preserve original spelling?** Typed values survive. Quotes, optional signs and line ending choices may change. The source preview retains original bytes separately.

**Is this compression or encryption?** It is serialization. There is no secret key or compression algorithm.

**What does the walkthrough prove?** It displays a real parsing result and actual saved bytes. The verification pass decodes the saved file and checks schema and values. Navigation replays that result without writing again.

## CODING

**Why pointers?** A function can return a status and fill caller storage. `uint8_t **out_data` lets the reader return a heap address. `const` marks borrowed read-only data.

**Why a temporary pointer for realloc?** On failed growth the original remains allocated. Overwriting the only pointer would lose it.

**Why not strtok?** It loses empty fields and cannot treat commas differently inside quotes. Four parser states capture both quoted delimiters and doubled quotes.

**Why not atoi?** The validator must distinguish no digits, bad syntax, overflow and a valid zero. `bt_parse_int32` reports each explicitly.

**Why subtract '0' and multiply by 10?** Digit character codes are consecutive. Appending 3 after 12 gives `12 * 10 + 3`.

**What happens during overflow?** We stop while the magnitude is still in a safe 64-bit range. The negative limit allows one more unit than the positive limit.

**Why uint8_t?** It represents one unsigned eight-bit unit on the target. An integer uses four such units.

**Why shift by eight? What does 0xFF do?** A right shift moves the next byte into the low position. The mask keeps eight bits. `0x1234` becomes `34 12` in little-endian order.

**Why not write structs directly?** Padding, integer byte order and pointer addresses do not define a portable file. BTBL specifies each field.

**Why a string length prefix?** It locates the next field even for an empty string. `ك` uses two UTF-8 bytes, so the prefix is `02 00`.

## LOGIC

**Why four parser states?** At the start a quote can open a field. Inside ordinary text a quote is invalid. Inside quotes a comma is data. After a quote another quote means a literal quote.

**How do you detect truncation?** Check the header, descriptor sizes, minimum possible row size, remaining bytes for each field and exact end. Never allocate based only on the row count.

**Can every damaged file be detected?** No. One changed integer can still make a valid BTBL. Comparing with the original catches that during conversion. A standalone reader lacks that reference.

**Why compare more than dimensions?** Replacing 95 with 96 leaves counts unchanged. Compare types, ordered names, integer values, string lengths and payload bytes.

**How do you find a field?** Skip header and schema, add previous row sizes and the sizes of earlier fields in the row. Kenzy's length starts at decimal offset 33.

**What is the time complexity?** Let B be input bytes, C columns, N data cells, and F output bytes. Typical conversion and verification cost O(B + N + F), plus O(C²) bounded name comparisons for duplicates. A random replay lookup can scan O(N) cells. There is no row index.

**What is the space complexity?** O(B + N + F) plus bounded schema and diagnostics. GUI snapshots and the temporary decoded table increase the constant. The converter holds complete files in memory.

**How do tests establish confidence?** Compare independent hand-written bytes, exercise bad inputs, check real CLI exits, run round trips, test the actual GTK controls and use sanitizers. A round trip alone could miss matching bugs in the writer and reader.

**لو الدكتور طلب دليل سريع؟** افتح `tests/test_btbl.c` وورّيه مثال البايتات المكتوب يدوي، وبعده اختبار جدولين بنفس الأبعاد وقيمة مختلفة. شغّل `make test` وفسّر النتيجة.
