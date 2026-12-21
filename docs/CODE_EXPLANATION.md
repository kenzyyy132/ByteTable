# ByteTable engine in English and Egyptian Arabic

Follow one data row through these cards. Paths below are relative to `src/`. Each heading gives the real parameters in order and the relevant tutorial numbers. Unless a card says otherwise, an integer status is 0 on success and −1 on failure. Inputs are borrowed during a call. An output pointer lets the function change the caller's object. The caller supplies a fresh or released destination. `err` points to a caller-owned diagnostic.

## Read the bytes

### io_util.c · bt_read_file(path, max_size, out_data, out_len, err) · 2, 3, 4

Open with `O_NONBLOCK` to avoid hanging on a FIFO, check `fstat` for a regular file, then clear the flag. `capacity` starts from the reported size with room to test EOF and terminate. Grow when needed, retry EINTR, advance `len` by each actual read. Reject oversized input, I/O failures or allocation failures. Close the descriptor and release partial storage. Success transfers the buffer to the caller, who calls `free`. A 27-byte example has a terminator after byte 26.

**ليه بنقرأ تاني حتى لو الحجم معروف؟** الحجم ممكن يتغير. الصفر من قراءة بطول موجب هو اللي بيأكد نهاية الملف. المؤشر المزدوج بيرجّع عنوان البافر للي نادى الدالة.

### csv.c · csv_parse(data, len, out, err) and csv_free(table) · 1–3

`i` walks bytes, `line` counts physical lines and `row.line` marks where a record began. `boundary` is captured before skipping the LF in CRLF. The parser skips an initial BOM. A comma ends a field outside `ST_QUOTED`. Empty fields survive. Blank unquoted lines do not. EOF closes a pending record unless a quote remains open. NUL, bad quoting, limits and allocation failures return an empty output after cleanup. `start` and `end` are offsets into the original input. The parsed table owns copies. `csv_free` returns void, walks the rows and resets the table.

**إزاي `"a,b",c` يطلع قيمتين؟** الفاصلة الأولى جوه النص. بعد علامة القفل بندخل `ST_QUOTE_IN_QUOTED`. لو جت علامة تانية بنضيف واحدة للنص، ولو جت فاصلة بنقفل الحقل.

### csv.c · field_append(fb,c), row_push_field(row,fb), table_push_row(t,row), row_free(row) · 2, 3

The append helpers return status. `fb` reuses a growing array. A temporary pointer protects the old block if `realloc` fails. Copy `len+1` storage for a field, including a terminator even when empty. Moving a completed row copies the structure and clears the local pointers. `row_free` returns void and frees only the fields it still owns.

**ليه منعملش free للصف بعد نقله؟** الجدول بقى المالك. لو حررنا النص مرتين هيحصل double free. مثلاً الحقل الفاضي محتاج مكان لبايت الصفر.

## Decide what each column means

### schema.c · bt_schema_init(schema), bt_schema_add_column(schema,name,name_len,type,err) · 1, 2

Initialization returns void and resets the count. Addition checks 1–64 name bytes, delimiters, control characters, boundary spaces, BOM, type, duplicates and the 256-column bound. It copies the span into the next inline slot and terminates it. No separate free. Adding `id` twice fails on the second call.

**ليه بنبعت الطول؟** الاسم ممكن يكون جزء من نص أطول ومفيش صفر بعده مباشرة. بننسخ الطول المسموح بس.

### schema.c · bt_schema_parse(text,out,err), bt_schema_format(schema,buf,cap) · 1, 2

`item_end` stops at a comma. `memchr` searches that item for a colon. `trim` moves the start and end pointers over spaces and tabs. Accept exactly `int32` or `string`. Stop on the first bad item and ignore partial output. Formatting accumulates `used` with checked `snprintf` and fails on truncation. All buffers belong to callers.

**إيه نتيجة `id:int32, name:string`؟** عمودين، والمسافة قبل الاسم بتتشال. `bt_trim_span` بيرجّع عنوان جوه النص وطول عن طريق مؤشر، فمينفعش تحرر العنوان ده.

### validate.c · bt_suggest_schema(csv,out,err) · 1, 2

For each header column, `all_int` starts true only if there are data records. Stop at a missing or non-integer cell. Add the trimmed name and chosen type. A missing header or invalid column fails. No heap allocation for the schema.

**هل `001` كود ولا رقم؟** الاقتراح هيعتبره رقم. لو الأصفار مهمة اختار string. الاقتراح لوحده مش إثبات إن الملف سليم.

### validate.c · bt_parse_int32(text,out) · 1, 2

`p` skips one optional sign. Empty or sign-only gives `BT_INT_EMPTY`. The first pass rejects non-digits as `BT_INT_INVALID`. The second builds a 64-bit magnitude. `value = value * 10 + (*p - '0')` changes 12 with digit 3 into 123. Each prior magnitude is at most 2147483648, so one more decimal step fits safely. Return `BT_INT_OVERFLOW` if too large, otherwise store the signed value and return `BT_INT_OK`. No allocation.

**ليه السالب ليه حد مختلف؟** أصغر عدد هو −2147483648 وأكبر موجب 2147483647. بنحط الإشارة بعد الحساب وقبل التحويل. `99999999999x` خطأ حروف لأننا بنفحص الحروف الأول.

### validate.c · bt_validate_csv(csv,schema,out,errors) · 1–3

`check_header` checks ordered names and count. Allocate one typed table without the header. For each `r`, use CSV row `r+1`. A wrong width skips that row's values. For column `c`, parse into `v->i32` or copy a string after checking its 65535-byte maximum. On failures discard the typed table. `errors->total` can exceed the 50 retained details. The caller owns the successful table.

**لو grade فاضي؟** لو النوع int32 هنرفضه ونسجل السطر والعمود. لو string الطول صفر عادي. فشل تخصيص نص بيوقف الشغل وبيحرر اللي اتعمل.

### table.c · bt_table_create(t,schema,row_count,err), bt_table_cell(t,row,col), bt_table_cell_const(t,row,col), bt_table_free(t) · 2, 3

Copy the fixed schema, reject zero columns or rows exceeding `BT_MAX_CELLS / cols`, then allocate zeroed slots. Zero rows need no allocation. On allocation failure there are no owned values. Cell access returns a borrowed mutable or read-only pointer. The caller must check bounds. Free each string before the array and reset the pointer and count. Free returns void.

**الصف التاني والعمود التالت في جدول عرضه ٣ فين؟** الفهرس `1 * 3 + 2 = 5`. المؤشر مبقاش صالح بعد تحرير الجدول.

### table.c · bt_table_equal(a,b) · 1, 2

Borrow two valid tables. Return 0 on the first different dimension, column name, type, integer, string length or payload. Return 1 after all loops. No allocation or separate error path.

**ليه منقارنش البايتات بتاعة الـ struct كلها؟** عنوانين مختلفين ممكن يشاوروا على نفس النص. بنقارن المحتوى. تغيير 95 إلى 96 لازم يفشل حتى لو الأبعاد زي ما هي.

## Encode and publish

### btbl_writer.c · btbl_field_size(t,row,col), btbl_row_size(t,row), add_size(total,n) · 1, 2

With valid indexes, size helpers return bytes including the string prefix. A row with two integers and Kenzy costs 4 + 7 + 4. `add_size` checks `n > SIZE_MAX - *total` before adding and returns failure on overflow. No ownership transfer.

**ليه بنطرح قبل الجمع؟** عشان الجمع نفسه ممكن يلف ويرجع حجم صغير فنحجز أقل من المطلوب.

### btbl_writer.c · btbl_encode(t,out_data,out_len,err), put_u16(p,v), put_u32(p,v) · 1–3

First count header, descriptors and rows. Reject inconsistent strings or size limits. Allocate once. `p` points at the next output byte. Store magic, version, counts, descriptors and cells. The void helpers mask and shift unsigned pieces into caller-provided space. `p - buf` gives the final byte count. Caller frees the encoded block. Failures leave no output buffer.

**ليه `0x1234` بيتكتب `34 12`؟** ده ترتيب BTBL v1. الماسك بيختار أقل ٨ بت والإزاحة بتنزّل البايت اللي بعده. العنوان والـ padding ملهمش معنى جوه الملف.

### btbl_writer.c · btbl_save(t,path,out_size,err) · 3, 4

Encode, call the atomic writer and free the intermediate block on both paths. Set optional `out_size` only on success. A bad path can fail after encoding. The table remains with the caller.

**مين بيحرر الـ ٤٤ بايت؟** لو استخدمت save هي اللي بتحرر الناتج المؤقت، ولو ناديت encode بنفسك المسؤولية عليك.

### io_util.c · bt_same_file(a,b), bt_file_size(path,out_size,err) · 2, 4

`stat` supplies device, inode and size. Identity returns 1 only when both lookups succeed and both IDs match. Missing files give 0, which does not prove a path is writable. Size uses the usual status contract. Neither function allocates.

**إزاي `x.csv` و`./x.csv` يبقوا نفس الملف؟** الاسم مختلف بس الجهاز والـ inode واحد. عشان كده مقارنة النص لوحدها مش كفاية.

### io_util.c · bt_write_all(fd,data,len) · 2, 4

Borrow the descriptor and buffer. Reissue the remaining suffix after a short write, retry EINTR and report failure with errno on an error or no progress. If three of eight bytes succeed, the next request starts at byte 3 for five bytes.

**مين بيقفل الـ fd؟** اللي فتحه. الدالة دي مسؤولة عن اكتمال الكتابة بس.

### io_util.c · bt_write_file_atomic(path,data,len,err), sync_parent_dir(path) · 3, 4

`tmp_path` has a bounded name. Refuse an existing temporary entry using O_EXCL, preserve replacement permissions, write, sync, check close, then rename. On failure attempt to unlink only the temporary file created here. `sync_parent_dir` returns void and tries to persist the directory entry. A pre-existing `x.btbl.tmp` causes a safe refusal.

**هل rename لوحدها تكفي لو الكهرباء قطعت؟** بتبدّل الاسم بشكل ذري على نفس نظام الملفات. تثبيت البيانات محتاج fsync وتثبيت الاسم بيعتمد على مزامنة المجلد ودعم النظام.

## Decode and report

### btbl_reader.c · remaining(br), rd_u8/rd_u16/rd_u32(br,out), u32_to_i32(u) · 1, 2

`remaining` returns `len - pos`. Each read checks the required width, returns −1 if short, or stores a value and advances `pos` on success. The unsigned conversion helper returns the corresponding signed value without a direct out-of-range cast. All inputs are borrowed.

**إزاي `FF FF FF FF` يبقى −1؟** بنحسب `-(0xFFFFFFFF - u) - 1` للقيم العالية. الفرق هنا صفر.

### btbl_reader.c · btbl_decode(data,len,out,layout,err), btbl_load(path,out,layout,err) · 2–4

Decode checks the 12-byte minimum, signature, version, descriptors and counts. Compare rows with remaining bytes divided by minimum row size before allocating. Require every length and payload to fit. Reject embedded NUL and extra bytes. A failed row releases the partial table. A successful table needs `bt_table_free`. Optional layout receives sizes. Load reads, decodes and frees its byte buffer. Conversion Studio instead retains its own read-back buffer to show real bytes.

**لو شيلنا آخر بايت من مثالنا؟** آخر رقم مش هيكمل أربع بايتات. القارئ يرفض الملف بدل ما يقرأ بره البافر.

### btbl_reader.c · bt_hex_line(data,len,offset,out,cap) · 1, 2

Write at most 16 bytes as hex and printable characters into a caller buffer of at least 80 bytes. A valid last line can be short. Void return. No allocation. **هل النقطة معناها صفر؟** لأ، أي بايت مش قابل للطباعة ممكن يظهر كنقطة. بص على الهكس.

### bt_error.c and bt_version.c · diagnostics · 1–3

`bt_error_set(err,code,line,column,fmt,...)` uses bounded formatting. `bt_error_clear(err)` resets one diagnostic. `bt_error_list_add(list,err)` copies available details and increments total. `bt_error_list_clear(list)` resets counts. These are void operations on caller storage. `bt_error_code_name` and `bt_version` return borrowed strings.

**لو فيه ٥١ مشكلة؟** العداد ٥١ والتفاصيل المحفوظة ٥٠. عشان كده العرض مبيفترضش إن كل قيمة ملهاش رسالة اتفحصت ونجحت.
