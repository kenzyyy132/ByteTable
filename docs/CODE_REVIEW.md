# Code review for project 63

Start at [the real example](CONVERSION_DRY_RUN.md). This review classifies difficulty for discussion, not authorship. A means a direct exercise, B combines familiar techniques, C needs a platform or format rule, D is avoidable complexity. The last group below records what changed.

## Tutorial anchors

| Course material | Apply it here |
|---|---|
| Section 1, slides 6–17 | Comments, branches, loops, array indexing, C strings and bounded formatting |
| Section 2, slides 3–13 | Pointer arithmetic, array decay, output parameters, structs, const and callbacks |
| Section 3, slides 5–11 and 16–21 | Allocation checks, preserving realloc inputs, ownership, dynamic strings, ASan and Valgrind |
| Section 4, slides 5–8, 11, 13–17 | Descriptors, short transfers, errno, synchronization and atomic replacement |
| Tutorial 5 | The converter runs in one process. No pipes or child process needed. |
| Tutorial 6, slides 10–11 | A useful analogy for GTK dispatch and state transitions. No socket layer. |
| Tutorial 7 | No shared worker state, locks or threads. Long actions still run synchronously. |

The separate Project Catalog PDF was unavailable. [Project requirements](REQUIREMENTS.md) records the team's transcription for Project 63. Endianness, the BTBL wire format and GTK conventions are project applications, not assumed tutorial exercises.

## File review

Each engine header declares the public contract for its corresponding implementation. `btbl.h` serves both reader and writer.

| File and key functions | Original difficulty and cost | Decision |
|---|---|---|
| src/bt_version.c, bt_version | A, constant | Keep the shared version string. |
| src/bt_error.c, bt_error_set, bt_error_list_add | A/C, bounded | Keep one checked formatter and the 50-message cap. Variable arguments avoid a separate formatter per error. |
| src/csv.c, csv_parse, row_push_field, table_push_row | B/D, linear scan plus amortized growth | Two macros jumped out of the caller and repeated separator logic. One branch now handles outside separators and EOF. Keep all four states, allocation guards and common cleanup. Preserve original row spans for replay. |
| src/schema.c, bt_schema_parse, bt_schema_add_column | B, quadratic duplicate scan in column count | At most 256 columns. Keep simple bounded comparisons. The CLI syntax disallows commas and colons inside names. |
| src/validate.c, bt_parse_int32, bt_validate_csv, bt_suggest_schema | B/D, linear in values and text | Replace nested error selection with explicit branches. Keep two passes to report bad characters before range errors. |
| src/table.c, bt_table_create, bt_table_cell, bt_table_free | A/B, linear storage and release | Keep contiguous storage and checked multiplication. New bt_table_equal compares schema and every value. |
| src/btbl_writer.c, btbl_encode, btbl_save | B/C, two linear passes | Extract btbl_field_size from row sizing. The walkthrough and writer share the prefix rule. Keep overflow checks and explicit shifts. |
| src/btbl_reader.c, btbl_decode, btbl_load, bt_hex_line | C, linear plus schema checks | Keep bounded cursor reads, minimum-size check and exact end. They protect allocations and prevent overreads. |
| src/io_util.c, bt_read_file, bt_write_all, bt_write_file_atomic | C, linear transfers | Preserve retries, file limits, exclusive temporary creation, permission handling, close checks and best-effort directory sync. |
| cli/main.c, parse_args, csv_to_table, cmd_convert, cmd_read, cmd_info, cmd_hex | B, engine cost plus output | Keep commands, exit codes and quoting. |
| gui/app.h and gui/main.c, app_show_page, app_refresh_meta | C, event driven | Keep five pages and one owner for state. GTK owns widgets through their containers. |
| gui/page_csv.c, app_load_csv, app_validate, on_convert | B/D, previously compared only counts after decoding | Compare exact size, names, types and cells. Retain input and read-back bytes. Clear stale lessons on changes or failed attempts. |
| gui/studio.c, studio_start, navigate, render, compare_field | New B/C | Enum and GTK signals. Scan preceding rows to locate a field, avoiding a second index. Only Save & continue invokes the existing writer. |
| gui/page_binary.c, app_open_binary, hex_select_byte | C | Report open failure to the caller. Jump to the selected byte. Keep the 16 KiB display bound. |
| gui/ui.c, gui/visuals.c, resources | C | Keep reusable tables, CSS, embedded SVG, Cairo chart and Pango text handling to preserve the approved design. |
| gui/demo.c and gui/tour.c | B/C | Keep real demo handlers. Extend the timed screenshot tour with widget and data assertions. Test timing is separate from conversion. |
| Makefile and tests | A/B | Existing wildcards build studio.c. Retain dependency files, separate sanitizer output and fixture line endings. |

## Evidence and boundaries

`test_csv.c` exercises quoting and source spans. `test_schema.c` checks schema rules. `test_validate.c` checks types, messages and limits. `test_btbl.c` compares hand-written bytes, damaged inputs, range extremes, Arabic and same-shape mismatches. `test_io.c` exercises permissions and path failures. `test_version.c` checks version. `test_main.c` and `test_util.h` count checks. `integration.sh` runs actual CLI commands. `gui_tour.sh` runs the application and rejects GTK warnings.

The engine holds whole inputs in memory. GUI snapshots add up to one CSV buffer and one output buffer, each capped at 64 MiB plus allocation slack. The decoded comparison table is temporary. Record lookup costs up to O(rows × columns). Text previews are bounded and invalid display bytes are replaced. Schema failures can leave values unconfirmed. A replay describes a successful snapshot, not live file changes. The inspector reopens the path and checks for changes. No checksum or crash-proof guarantee is claimed.
