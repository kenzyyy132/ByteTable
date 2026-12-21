# Tasbih Ali · 692400760

Study assignment only. Everyone should explain CSV bytes → parsed fields → schema and validation → typed table → BTBL bytes → safe save → decode and compare. Use the [same dry run](CONVERSION_DRY_RUN.md) for handoffs.

## Files, ownership and testing · Sections 3 and 4

Trace `src/io_util.c` from `bt_read_file` through `bt_same_file`, `bt_write_all`, `bt_write_file_atomic` and `sync_parent_dir`. Open `src/table.c` for creation and cleanup, `src/bt_error.c` for diagnostic counts, `Makefile` for the archive and link commands, `tests/test_io.c` and `tests/integration.sh` for failures.

```sh
make clean
make
make test
make sanitize
valgrind --leak-check=full --error-exitcode=1 ./build/run_tests
d=$(mktemp -d)
cp demo/students.csv "$d/in.csv"
./build/bytetable convert "$d/in.csv" "$d/in.btbl"
cmp "$d/in.btbl" demo/students.btbl
./build/bytetable convert "$d/in.csv" "$d/./in.csv"
cmp "$d/in.csv" demo/students.csv
```

Run on Linux with the required tools as a normal user. The same-file command must refuse the request. The comparisons should succeed silently. Explain `-c`, the static archive, linking, `pkg-config` and why sanitized objects live separately.

```c
ssize_t n = write(fd, data + done, len - done);
```

If `len` is 44 and the call writes 17, advance to offset 17 and request 27. A negative EINTR retries without moving. A real failure stops the save. Explain why exclusive creation, checking close and renaming are separate decisions.

**Common mistakes** include assuming one read fills a buffer, comparing filenames alone, overwriting a pointer with a failed realloc and forgetting partial cleanup.

**Why calloc?** Zeroed cells allow the cleanup loop to free unused pointers safely on this target. **Why fsync the directory?** File contents and the name binding are different persistence concerns. Directory sync here is best effort.

إنتِ بتشرحي وصول الملف لكنزي، وكتابة البايتات اللي محمد شرحها. حددي مين مالك كل بافر، وإمتى يتعمله free حتى لو حصل خطأ.
