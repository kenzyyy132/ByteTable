# Manual GUI checklist (T-GUI-01)

The automated walkthrough (`bash tests/gui_tour.sh`) presses the real buttons but cannot use file
dialogs, drag and drop, the keyboard or a mouse-resized window. These checks are done by hand.

Start: `cd ~/bytetable && make && ./build/bytetable-gui`. Write **PASS** / **FAIL + what you saw** in
the Result column. Record only what you really observed.

Tester: ________  Date: ________  Machine: ________

| # | Area | Do this | Expected | Result |
|---|---|---|---|---|
| 1 | Open dialog | Import page → **Open CSV…** → pick `demo/students.csv` | Preview shows 12 records × 7 columns; status bar shows the file | |
| 2 | Open dialog | Press **Cancel** in the dialog | Nothing changes, no error | |
| 3 | Shortcut | `Ctrl+O`, then `Ctrl+Shift+O` | CSV dialog opens, then the .btbl dialog opens | |
| 4 | Shortcut | `Ctrl+1` … `Ctrl+5` | Import, Schema, Convert, Binary reader, Hex inspector pages in order | |
| 5 | Drag and drop | Drag `demo/sales_large.csv` from the file manager onto the window | Loads: 10,000 records × 8 columns | |
| 6 | Drag and drop | Drag `demo/students.btbl` onto the window | Opens in the Binary reader: 12 records | |
| 7 | Demo menu | Sidebar **Load demo dataset** → each of the 5 items | Each opens on the page named in `demo/README.md` | |
| 8 | Workflow | Students demo → Schema page → **Validate** (or `F5`) | "All 12 records are valid" | |
| 9 | Save dialog | Convert page → **Choose…** → pick a folder and a name → Save | Path appears in the Destination field | |
| 10 | Workflow | **Convert** (or `Ctrl+Enter`) | Saved message; CSV 672 B, BTBL 717 B, "BTBL is larger" | |
| 11 | Workflow | **Open in Binary reader** | Same 12 records, decoded from the file | |
| 12 | Hex | Hex inspector → click several bytes in header, schema and a record | Inspector names the right region and field for each byte | |
| 13 | Hex | Change the record number | Dump scrolls to that record and highlights it | |
| 14 | Errors | **Students with errors** → Validate | 7 problems (lines 3–9); clicking one selects its column | |
| 15 | Errors | Then press Convert | Refused: "Not converted: validation found 7 problem(s)… No file was written." | |
| 16 | Errors | Load students.csv, set the Destination to the same `students.csv` path, Convert | Refused: "The output file must not be the input CSV." | |
| 17 | Errors | Destination in a folder that does not exist, Convert | "Write failed: … Any existing file was left unchanged." | |
| 18 | Errors | **students_corrupted.btbl** from the demo menu | Reader: "truncated file: row 12, column 'level' is incomplete"; hex still shows 708 bytes | |
| 19 | Errors | `Ctrl+Shift+O` → choose `demo/students.csv` (a CSV) | "not a ByteTable file (bad magic bytes)" | |
| 20 | Resize | On the Hex inspector, drag the window to its smallest width, then wider again | Nothing is cut off or overlapping; the inspector panel moves below the dump when the page is narrower than 960 px | |
| 21 | Resize | Maximize, then restore | Layout fills the space and returns cleanly | |
| 22 | Keyboard | Use `Tab` through the Schema page | Visible focus ring on every control | |

Notes / problems found:

-
