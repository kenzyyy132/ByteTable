# Explaining the GTK 3 interface

## Follow a file through the program

1. In **Import**, open `demo/students.csv`. The window owns one `App` structure in
   `gui/app.h`. The open callback in `page_csv.c` calls `bt_read_file` and `csv_parse`.
   A `GtkListStore` holds the first 1,000 records at most. The engine keeps the full input.
2. In **Schema**, set `name` to `int32` and press F5. The validator reports problems.
   Only columns whose values were checked can be marked valid. Select an error to focus
   its type selector. Restore `string`, validate again and choose **Continue**.
3. In **Convert**, choose an output path and press Ctrl+Enter. The existing save path
   writes the temporary file, calls `fsync` and renames it. The GUI reads the saved
   table back, checks its dimensions and gets the file layout. The chart divides each
   byte count by the larger file size and multiplies by the available chart height.
   Changing a column type clears the old result before the next conversion.
4. Choose **Open in reader**. The reader only needs the BTBL file. For this demo,
   12 header bytes + 56 schema bytes + 649 record bytes = 717 bytes. The CSV is
   672 bytes. Fixed-width integers and length-prefixed strings can increase the size.
5. Choose **Inspect bytes**. Click a hex pair or its ASCII character. The text view
   maps the line and column to a byte offset. For example, the first byte is
   `0x42` (ASCII B). Shifting and masking from bit 7 down to bit 0 displays `01000010`.
   The dump shows up to 16 KiB. Records beyond it can still be inspected by number.

## Where the drawing code lives

- `main.c` connects buttons and accelerators to a `GtkStack`. Navigation keeps the
  same application state and leaves the loaded files in memory.
- `ui.c` builds reusable widgets. The tables use literal header labels so underscores
  survive GTK keyboard mnemonic processing. One boolean per row controls striping.
- `visuals.c` draws the stacked sheets and rings with Cairo. The callbacks read
  counts held in `App`. A ring segment spans its fraction of a full circle.
- `page_csv.c` draws the five size bars. `page_binary.c` applies text tags to the
  dump and updates the bit labels. Both use engine data already held by the GUI.
- `resources/theme.css` defines the palette. SVGs and CSS are embedded at build time.
  No additional chart library, runtime web service or separate process is required.
