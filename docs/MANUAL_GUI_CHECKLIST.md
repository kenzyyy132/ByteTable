# Manual GUI checklist (T-GUI-01)

The automated walkthrough (`bash tests/gui_tour.sh`) presses the real buttons but cannot use file
dialogs, drag and drop, the keyboard or a mouse-resized window. These checks are done by hand.

Start: `cd ~/bytetable && make && ./build/bytetable-gui`. Write **PASS** / **FAIL + what you saw** in
the Result column. Record only what you really observed.

Tester: ________  Date: ________  Machine: ________

**AUTO** in the Result column means the same behaviour was verified on 2026-12-06 by the automated
walkthrough (`bash tests/gui_tour.sh`, `[check]` lines), through the real handlers but without a
person, mouse or file dialog. Those rows still need the hand check described; leave AUTO in place
and add your own PASS / FAIL.

| # | Area | Do this | Expected | Result |
|---|---|---|---|---|
| 1 | Open dialog | Import page → **Open CSV…** → pick `demo/students.csv` | Preview shows 12 records × 7 columns; status bar shows the file | |
| 2 | Open dialog | Press **Cancel** in the dialog | Nothing changes, no error | |
| 3 | Shortcut | `Ctrl+O`, then `Ctrl+Shift+O` | CSV dialog opens, then the .btbl dialog opens | |
| 4 | Shortcut | `Ctrl+1` … `Ctrl+5` | Import, Schema, Convert, Binary reader, Hex inspector pages in order | AUTO: Ctrl+1…5 switch to the right page (tour step 17) |
| 5 | Drag and drop | Drag `demo/sales_large.csv` from the file manager onto the window, then again onto the destination box of the Convert page | Loads: 10,000 records × 8 columns, both times (the box does not get the file name as text) | AUTO: the box is not a drop target of its own (tour step 27) |
| 6 | Drag and drop | Drag `demo/students.btbl` onto the window, then again onto the hex dump of the Hex inspector | Opens in the Binary reader: 12 records, both times | AUTO: the dump and the record box are not drop targets of their own (tour step 27) |
| 7 | Demo menu | Title bar **Demo** → each of the 5 items | Each opens on the page named in `demo/README.md` | |
| 8 | Workflow | Students demo → Schema page → **Validate** (or `F5`) | "All 12 records are valid" | AUTO: F5 validates (tour step 17 on the Schema page, step 26 from Import, fixture CSV) |
| 9 | Save dialog | Convert page → **Choose…** → pick a folder and a name → Save | Path appears in the Destination field | |
| 10 | Workflow | **Convert** (or `Ctrl+Enter`) | Saved message; CSV 672 B, BTBL 717 B, "BTBL is larger" | AUTO: Ctrl+Enter converts (step 17; from Import: step 26); 672 → 717 B in CLI round trip |
| 11 | Workflow | **Open in Binary reader** | Same 12 records, decoded from the file | |
| 12 | Hex | Hex inspector → click several bytes in header, schema and a record | Inspector names the right region and field for each byte | |
| 13 | Hex | Change the record number | Dump scrolls to that record and highlights it | AUTO: a record past the first 16 KiB: the dump scrolls to its end and the inspector says why (step 28) |
| 14 | Errors | **Students with errors** → Validate | 7 problems (lines 3–9); clicking one selects its column | AUTO: 7 problems; clicking one focuses its column (step 18) |
| 15 | Errors | Then press Convert | Refused: "Not converted: validation found 7 problem(s)… No file was written." | |
| 16 | Errors | Load students.csv, set the Destination to the same `students.csv` path, Convert | Refused: "The output file must not be the input CSV." | AUTO: refused with this message, CSV byte-identical after (step 16) |
| 17 | Errors | Destination in a folder that does not exist, Convert | "Write failed: … Any existing file was left unchanged." | AUTO: "Write failed: … left unchanged", no file created (step 17) |
| 18 | Errors | **students_corrupted.btbl** from the demo menu | Reader: "truncated file: row 12, column 'level' is incomplete"; hex still shows 708 bytes | AUTO: reader shows the truncation message (step 15) |
| 19 | Errors | `Ctrl+Shift+O` → choose `demo/students.csv` (a CSV) | "not a ByteTable file (bad magic bytes)" | AUTO: bad magic bytes message (step 10, opened without the dialog) |
| 20 | Resize | On the Hex inspector, drag the window to its smallest width, then wider again | Nothing is cut off or overlapping; the inspector panel moves below the dump when the page is narrower than 960 px | |
| 21 | Resize | Maximize, then restore | Layout fills the space and returns cleanly | |
| 22 | Keyboard | Use `Tab` through the Schema page | Visible focus ring on every control | |
| 23 | Open dialog | Hex inspector → **Open file…** → go to `demo/` | Every file is listed (no `*.btbl` filter), so `students.csv` can be picked: its bytes are shown, marked "not valid BTBL" | |

Notes / problems found:

-
