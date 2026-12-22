# ByteTable — CSV-to-Binary Table Converter

CSC4041 Systems Programming, Project 63, Egyptian Chinese University.

ByteTable converts a CSV file into a schema-described binary table (`.btbl`),
validates every field against the schema, and reads the binary table back without the
original CSV. One C17 engine (`src/`) is shared by a command-line tool and a GTK 3 desktop GUI.

[Import](docs/screenshots/2-import.png) · [Schema](docs/screenshots/8-schema-valid.png) ·
[Convert](docs/screenshots/4-convert.png) · [Reader](docs/screenshots/5-binary-reader.png) ·
[Hex inspector](docs/screenshots/6-hex-inspector.png)

![Convert compares the CSV and BTBL sizes, shows the three file regions, and confirms that all 12 records were read back](docs/screenshots/4-convert.png)

The [student demo](demo/students.csv) grows from 672 to 717 bytes. The chart shows where
the bytes go. A 12-byte header and a 56-byte schema precede 649 bytes of records.
For the [10,000-row sales demo](docs/screenshots/7-demo-sales-convert.png), the binary
table takes **125,454 fewer bytes** than the CSV.

Verification status is recorded in [docs/PROGRESS.md](docs/PROGRESS.md) and [docs/TEST_RESULTS.md](docs/TEST_RESULTS.md).

## Prerequisites
Linux or WSL2 (Ubuntu 24.04) with:
```bash
sudo apt install -y build-essential pkg-config libgtk-3-dev librsvg2-common   # gdb valgrind optional
```
Windows setup: [docs/SETUP.md](docs/SETUP.md).

## Build and test
```bash
make            # build/bytetable (CLI), build/run_tests, build/bytetable-gui
make core       # CLI + tests only (no GTK needed)
make test       # unit tests + end-to-end CLI tests
make sanitize   # same tests built with AddressSanitizer + UndefinedBehaviorSanitizer
make run-gui    # start the GUI (WSLg shows it as a normal Windows window)
make clean
```

## CLI usage
```bash
./build/bytetable convert tests/fixtures/students.csv out.btbl \
        --schema "id:int32,name:string,city:string,grade:int32"
./build/bytetable validate data.csv --schema "id:int32,name:string"
./build/bytetable suggest  data.csv          # prints a schema guessed from the data
./build/bytetable read     out.btbl          # decoded rows as CSV (--limit N)
./build/bytetable info     out.btbl          # header, schema, byte layout
./build/bytetable hex      out.btbl          # hex dump (--limit N bytes)
```
Without `--schema`, `convert` and `validate` use the suggested schema.
Exit codes: `0` ok, `1` data error (CSV / validation / corrupted file), `2` usage, `3` I/O error.

## Conversion Studio

On **Convert**, choose your destination first. **Convert normally** writes and verifies
the file. **Explain step by step** lets you select a record and field, explore CSV
syntax and validation, and inspect typed values. With a fresh input, **Save & continue**
writes once before the encoding lesson. With a verified result, all eight steps replay
from memory. You can restart or navigate without another write. **Ctrl+Enter** remains
the explicit conversion shortcut.

![Conversion walkthrough showing 101 at offset 29](docs/screenshots/studio.png)

Select a byte to see its bits. For long fields, use **Jump to byte**. File layout links
open the existing Hex view, which shows the first 16 KiB. The walkthrough displays
bounded text previews and uses the actual bytes read back from disk. Saving a file
does not encrypt or compress it. Verification checks every name, type and value.

### Study materials

[Code review](docs/CODE_REVIEW.md) · [English and Egyptian Arabic notes](docs/CODE_EXPLANATION.md) ·
[44-byte dry run](docs/CONVERSION_DRY_RUN.md) · [Viva questions](docs/VIVA_QUESTIONS.md)

[Kenzy](docs/STUDY_KENZY.md) · [Mohammad](docs/STUDY_MOHAMMAD.md) · [Tasbih](docs/STUDY_TASBIH.md)

## GUI
Run `make run-gui`, open **Demo** in the title bar and choose the student CSV.
Use the top navigation or `Ctrl+1` through `Ctrl+5` to switch pages.

| 1 · Import | 2 · Schema |
|---|---|
| ![Import preview with 12 student records and seven columns](docs/screenshots/2-import.png) | ![Schema after all seven columns pass validation](docs/screenshots/8-schema-valid.png) |
| Preview the rows and see which columns ByteTable interprets as integers or strings. | Adjust the suggested types and press `F5` to validate. Select a problem to jump to its column. |

**3 · [Convert](docs/screenshots/4-convert.png)** saves the file and reads it back.
Press `Ctrl+Enter` to convert, then select **Open in reader**. The same colors follow
the data across all three binary views. Apricot marks the header, mint the schema
and violet the records.

| 4 · Binary reader | 5 · Hex inspector |
|---|---|
| ![Reader showing the stored schema and decoded student records](docs/screenshots/5-binary-reader.png) | ![Hex and ASCII views highlighting the second letter of Mona in record 2](docs/screenshots/6-hex-inspector.png) |
| Check the file layout and decoded rows using only the saved BTBL file. | Select a byte in either view to see its bits, value and field. At offset `0x007d`, the byte `0x6f` encodes the **o** in Mona. |

<details>
<summary>Explore validation errors and damaged files</summary>

| Schema mismatch | Invalid student data |
|---|---|
| ![Schema highlighting a column with the wrong type](docs/screenshots/3-schema-validation.png) | ![Seven validation problems in the invalid demo](docs/screenshots/9-demo-invalid-7-errors.png) |

| Corrupted BTBL in Reader | Raw bytes in Hex |
|---|---|
| ![Reader reporting a damaged BTBL file](docs/screenshots/10-corrupted-file.png) | ![Hex preview of a CSV opened as a binary file with record decoding disabled](docs/screenshots/11-hex-raw.png) |

</details>

Open a CSV with `Ctrl+O`, a binary file with `Ctrl+Shift+O`, or drop a file onto the
window. You can also pass a path at launch with `./build/bytetable-gui file.csv`.

The [GTK walkthrough](docs/GUI_WALKTHROUGH.md) explains the callbacks and drawing code.
The Makefile embeds the [theme](gui/resources/theme.css), logo, icons and gradient
artwork with `glib-compile-resources`.

Automated GUI smoke test (presses the real buttons, saves a PNG per step, then exits):
```bash
bash tests/gui_tour.sh /tmp/tour 1280x800
```

## Demo datasets
`demo/` holds ready-made files: a valid student CSV, a 10,000-row sales CSV (the binary is
smaller here), an invalid CSV with 7 errors, a converted `.btbl` and a corrupted `.btbl`. In the
GUI, use **Demo** in the title bar. Schemas, expected results and a step-by-step test of
the whole workflow are in [demo/README.md](demo/README.md).

## Rules and limits
- Header row required; header names must equal the schema names in order.
- Types: `int32` (optional sign + digits, range checked, empty is an error) and `string` (0–65535 bytes).
- CSV: commas, quotes with `""` escapes, line breaks inside quotes, LF/CRLF/CR, optional final newline,
  UTF-8 BOM skipped, blank lines skipped. Nothing is silently truncated.
- Because blank lines are skipped, an empty line in a **one-column** CSV is not a record. To store
  an empty string there, write `""` (`bytetable read` prints it that way too).
- `convert` refuses an output path that is the input CSV itself (exit code 2), so the CSV is never
  replaced by mistake.
- Limits: input files 64 MiB, 256 columns, names 1–64 bytes, 2,000,000 cells in total.
- No NULL values, custom delimiters, compression or indexing. The binary file is not always
  smaller than the CSV: it depends on the data (see [docs/BINARY_FORMAT.md](docs/BINARY_FORMAT.md)).

## Project structure
```
src/     engine: bt_error, io_util (POSIX I/O), schema, csv, table, validate, btbl_writer, btbl_reader
cli/     command-line tool
gui/     GTK 3 app: main.c, ui.c, visuals.c, page_csv.c, studio.c, page_binary.c, demo.c, tour.c
tests/   CHECK()-based unit tests, integration.sh, gui_tour.sh, fixtures/ (byte-exact CSV files)
demo/    demo datasets for the presentation (see demo/README.md)
docs/    design, progress, tests, decisions
```

## Documentation
[PROGRESS](docs/PROGRESS.md) · [PROJECT_PLAN](docs/PROJECT_PLAN.md) · [REQUIREMENTS](docs/REQUIREMENTS.md) ·
[ARCHITECTURE](docs/ARCHITECTURE.md) · [BINARY_FORMAT](docs/BINARY_FORMAT.md) · [COURSE_CONCEPTS](docs/COURSE_CONCEPTS.md) ·
[TEST_PLAN](docs/TEST_PLAN.md) · [TEST_RESULTS](docs/TEST_RESULTS.md) · [DECISIONS](docs/DECISIONS.md) ·
[SETUP](docs/SETUP.md) · [GIT_WORKFLOW](docs/GIT_WORKFLOW.md) · [VIVA_PREPARATION](docs/VIVA_PREPARATION.md) ·
[ACCEPTANCE](docs/ACCEPTANCE.md) · [MANUAL_GUI_CHECKLIST](docs/MANUAL_GUI_CHECKLIST.md) · [TEAM_TASKS](docs/TEAM_TASKS.md)
