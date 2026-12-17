# ByteTable — CSV-to-Binary Table Converter

CSC4041 Systems Programming, Project 63, Egyptian Chinese University.

ByteTable converts a CSV file into a schema-described binary table (`.btbl`),
validates every field against the schema, and reads the binary table back without the
original CSV. One C17 engine (`src/`) is shared by a command-line tool and a GTK 3 desktop GUI.

Verification status is recorded in [docs/PROGRESS.md](docs/PROGRESS.md) and [docs/TEST_RESULTS.md](docs/TEST_RESULTS.md).

## Prerequisites
Linux or WSL2 (Ubuntu 24.04) with:
```bash
sudo apt install -y build-essential pkg-config libgtk-3-dev   # gdb valgrind optional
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

## GUI
The GTK 3 app and CLI use the same C17 engine. Use the top navigation or `Ctrl+1` through
`Ctrl+5` to switch between the five pages.

- **Import** previews the CSV and shows the current type choices for its columns.
- **Schema** distinguishes checked, invalid and unchecked columns. Select a problem to focus its column.
- **Convert** compares the two files and the three BTBL regions on one byte scale. The stacked
  cards show file order. Each card gives the exact byte count after a successful read-back.
- **Reader** decodes the stored schema. If decoding fails, it offers a raw preview and a link to Hex.
- **Hex** links the hex and ASCII views to the selected byte, its eight bits and the decoded record.

Across the binary views, apricot marks the header, mint the schema and violet the records.
See the [GTK walkthrough](docs/GUI_WALKTHROUGH.md) for a short explanation of the code.

| Import | Schema & validation | Convert |
|---|---|---|
| ![Import](docs/screenshots/2-import.png) | ![Schema](docs/screenshots/3-schema-validation.png) | ![Convert](docs/screenshots/4-convert.png) |

| Binary reader | Hex inspector |
|---|---|
| ![Reader](docs/screenshots/5-binary-reader.png) | ![Hex](docs/screenshots/6-hex-inspector.png) |

Larger demo dataset (10,000 rows): here the binary file is smaller than the CSV.

![Sales demo convert](docs/screenshots/7-demo-sales-convert.png)

| Valid schema | Invalid demo (7 errors) | Corrupted .btbl |
|---|---|---|
| ![Valid](docs/screenshots/8-schema-valid.png) | ![Invalid](docs/screenshots/9-demo-invalid-7-errors.png) | ![Corrupted](docs/screenshots/10-corrupted-file.png) |

- Open files with the buttons, `Ctrl+O` (CSV) / `Ctrl+Shift+O` (.btbl), drag and drop, or
  `./build/bytetable-gui file.csv`. `Ctrl+1..5` switch pages, `F5` validates, `Ctrl+Enter` converts.
- The palette and spacing live in `gui/resources/theme.css`. The Makefile embeds the CSS, logo,
  icons and gradient artwork with `glib-compile-resources`.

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
gui/     GTK 3 app: main.c, ui.c, visuals.c, page_csv.c, page_binary.c, demo.c, tour.c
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
