/* ByteTable GUI — binary side: Binary Reader and Hex Viewer.
 * The file is read once (bt_read_file); the same bytes are decoded by the
 * engine (btbl_decode) for the reader and shown raw in the hex viewer. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"

static void refresh_hex(App *app);
static void refresh_inspector(App *app);

void bin_state_free(App *app)
{
    free(app->bin_bytes); /* malloc'd by bt_read_file */
    app->bin_bytes = NULL;
    app->bin_len = 0;
    bt_table_free(&app->bin);
    g_free(app->bin_path);
    app->bin_path = NULL;
    app->bin_ok = FALSE;
    app->bin_error[0] = '\0';
}

/* ======================= Binary Reader page ======================= */

static void refresh_reader(App *app)
{
    char buf[128];
    gtk_label_set_text(GTK_LABEL(app->rd_path), app->bin_path);
    ui_set_size(app->rd_size, app->rd_size_sub, app->bin_len);
    ui_clear_container(app->rd_chips);

    if (!app->bin_ok) {
        gtk_label_set_text(GTK_LABEL(app->rd_rows), "—");
        gtk_label_set_text(GTK_LABEL(app->rd_cols), "—");
        gtk_label_set_text(GTK_LABEL(app->rd_layout), "—");
        char *msg = g_strdup_printf("Not a valid BTBL file: %s. Its raw bytes are still available in the Hex Viewer.",
                                    app->bin_error);
        ui_banner_set(app->rd_banner, MSG_ERROR, msg);
        g_free(msg);
        ui_table_attach(app->rd_preview, ui_table_store(app->rd_preview, 0, NULL));
        gtk_label_set_text(GTK_LABEL(app->rd_note), "");
        return;
    }

    const BtTable *t = &app->bin;
    const BtSchema *s = &t->schema;
    snprintf(buf, sizeof buf, "%zu", t->row_count);
    gtk_label_set_text(GTK_LABEL(app->rd_rows), buf);
    snprintf(buf, sizeof buf, "%zu", s->column_count);
    gtk_label_set_text(GTK_LABEL(app->rd_cols), buf);
    snprintf(buf, sizeof buf, "%zu + %zu + %zu", app->layout.header_size, app->layout.schema_size,
             app->layout.records_size);
    gtk_label_set_text(GTK_LABEL(app->rd_layout), buf);
    snprintf(buf, sizeof buf,
             "Decoded %zu records × %zu columns from the binary file alone (the CSV is not needed).",
             t->row_count, s->column_count);
    ui_banner_set(app->rd_banner, MSG_OK, buf);

    /* schema chips */
    char *titles[BT_MAX_COLUMNS];
    for (size_t c = 0; c < s->column_count; c++) {
        char *text = g_strdup_printf("%s  ·  %s", s->columns[c].name, bt_type_name(s->columns[c].type));
        char *safe = g_utf8_make_valid(text, -1);
        GtkWidget *chip = ui_label(safe, "chip", 0.5);
        gtk_widget_set_halign(chip, GTK_ALIGN_START); /* keep the chip as wide as its text */
        ui_add_class(chip, s->columns[c].type == BT_TYPE_INT32 ? "chip-int" : "chip-str");
        gtk_flow_box_insert(GTK_FLOW_BOX(app->rd_chips), chip, -1);
        g_free(safe);
        g_free(text);
        titles[c] = (char *)s->columns[c].name;
    }
    gtk_widget_show_all(app->rd_chips);

    /* decoded table: int32 values are turned into text here, only for display */
    size_t ncols = s->column_count;
    GtkListStore *store = ui_table_store(app->rd_preview, ncols, titles);
    char **values = g_new(char *, ncols);
    char *numbers = g_new(char, ncols * 16);
    size_t shown = t->row_count < PREVIEW_MAX_ROWS ? t->row_count : PREVIEW_MAX_ROWS;
    for (size_t r = 0; r < shown; r++) {
        for (size_t c = 0; c < ncols; c++) {
            const BtValue *v = bt_table_cell_const(t, r, c);
            if (s->columns[c].type == BT_TYPE_INT32) {
                snprintf(numbers + c * 16, 16, "%ld", (long)v->i32);
                values[c] = numbers + c * 16;
            } else {
                values[c] = v->str;
            }
        }
        ui_table_add_row(store, r + 1, ncols, values);
    }
    g_free(numbers);
    g_free(values);
    ui_table_attach(app->rd_preview, store);
    snprintf(buf, sizeof buf, "Showing %zu of %zu records", shown, t->row_count);
    gtk_label_set_text(GTK_LABEL(app->rd_note), buf);
}

void app_open_binary(App *app, const char *path)
{
    uint8_t *data;
    size_t len;
    BtError err;
    if (bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) < 0) {
        app_status(app, MSG_ERROR, "Cannot open file: %s", err.message);
        return;
    }
    bin_state_free(app);
    app->bin_bytes = data; /* the app owns the bytes now */
    app->bin_len = len;
    app->bin_path = g_strdup(path);
    app->bin_ok = btbl_decode(data, len, &app->bin, &app->layout, &err) == 0;
    if (!app->bin_ok)
        snprintf(app->bin_error, sizeof app->bin_error, "%s", err.message);

    refresh_reader(app);
    refresh_hex(app);
    refresh_inspector(app);
    if (app->bin_ok)
        app_status(app, MSG_OK, "Opened %s: %zu records decoded.", path, app->bin.row_count);
    else
        app_status(app, MSG_ERROR, "%s is not a valid BTBL file: %s", path, app->bin_error);
}

static void on_open_binary(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    char *path = ui_choose_file(app, "Open binary table", GTK_FILE_CHOOSER_ACTION_OPEN,
                                "ByteTable files (*.btbl)", "*.btbl", NULL);
    if (path != NULL) {
        app_open_binary(app, path);
        g_free(path);
    }
}

GtkWidget *page_reader_new(App *app)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    ui_add_class(page, "page");
    GtkWidget *open = ui_button("document-open-symbolic", "Open .btbl…", "primary");
    g_signal_connect(open, "clicked", G_CALLBACK(on_open_binary), app);
    gtk_box_pack_start(GTK_BOX(page),
                       ui_page_header("Binary Reader",
                                      "Decode a .btbl file using only the schema stored inside it.", open),
                       FALSE, FALSE, 0);

    GtkWidget *info = ui_card(NULL, NULL);
    GtkWidget *path_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(path_row),
                       gtk_image_new_from_icon_name("drive-harddisk-symbolic", GTK_ICON_SIZE_BUTTON),
                       FALSE, FALSE, 0);
    app->rd_path = ui_label("No binary file opened", "mono", 0);
    ui_add_class(app->rd_path, "path");
    gtk_label_set_ellipsize(GTK_LABEL(app->rd_path), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_selectable(GTK_LABEL(app->rd_path), TRUE);
    gtk_box_pack_start(GTK_BOX(path_row), app->rd_path, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(info), path_row, FALSE, FALSE, 0);
    app->rd_banner = ui_banner_new();
    ui_banner_set(app->rd_banner, MSG_INFO, "Open a .btbl file, or convert a CSV and press \"Open in Binary Reader\".");
    gtk_box_pack_start(GTK_BOX(info), app->rd_banner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), info, FALSE, FALSE, 0);

    GtkWidget *stats = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(stats), 14);
    gtk_grid_set_column_homogeneous(GTK_GRID(stats), TRUE);
    GtkWidget *sub;
    gtk_grid_attach(GTK_GRID(stats), ui_stat_card("drive-harddisk-symbolic", "FILE SIZE", &app->rd_size, &app->rd_size_sub), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(stats), ui_stat_card("view-list-symbolic", "RECORDS", &app->rd_rows, &sub), 1, 0, 1, 1);
    gtk_label_set_text(GTK_LABEL(sub), "row_count from the header");
    gtk_grid_attach(GTK_GRID(stats), ui_stat_card("view-grid-symbolic", "COLUMNS", &app->rd_cols, &sub), 2, 0, 1, 1);
    gtk_label_set_text(GTK_LABEL(sub), "column_count from the header");
    gtk_grid_attach(GTK_GRID(stats), ui_stat_card("view-paged-symbolic", "LAYOUT (BYTES)", &app->rd_layout, &sub), 3, 0, 1, 1);
    gtk_label_set_text(GTK_LABEL(sub), "header + schema + records");
    gtk_box_pack_start(GTK_BOX(page), stats, FALSE, FALSE, 0);

    GtkWidget *extra;
    GtkWidget *table_card = ui_card("Decoded records", &extra);
    app->rd_note = ui_label("", "muted", 1);
    gtk_box_pack_end(GTK_BOX(extra), app->rd_note, FALSE, FALSE, 0);
    app->rd_chips = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(app->rd_chips), GTK_SELECTION_NONE);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(app->rd_chips), 12);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(app->rd_chips), 6);
    gtk_box_pack_start(GTK_BOX(table_card), app->rd_chips, FALSE, FALSE, 0);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    ui_add_class(scroll, "table-frame");
    app->rd_preview = ui_table_view();
    gtk_container_add(GTK_CONTAINER(scroll), app->rd_preview);
    gtk_box_pack_start(GTK_BOX(table_card), scroll, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(page), table_card, TRUE, TRUE, 0);
    return page;
}

/* ======================= Hex Viewer page ======================= */

static size_t schema_end(const App *app)
{
    return app->layout.header_size + app->layout.schema_size;
}

/* Byte offset where record r starts (r < row_count). */
static size_t record_offset(const App *app, size_t r)
{
    size_t off = schema_end(app);
    for (size_t i = 0; i < r; i++)
        off += btbl_row_size(&app->bin, i);
    return off;
}

/* Which part of the file does byte "off" belong to? Advances *row / *row_end
 * as offsets increase (offsets are visited in order). */
static const char *byte_region(const App *app, size_t off, size_t *row, size_t *row_end)
{
    if (!app->bin_ok)
        return "plain";
    if (off < BTBL_HEADER_SIZE)
        return "hdr";
    if (off < schema_end(app))
        return "sch";
    while (*row + 1 < app->bin.row_count && off >= *row_end) {
        (*row)++;
        *row_end += btbl_row_size(&app->bin, *row);
    }
    return (*row % 2 == 0) ? "rec0" : "rec1";
}

/* Scroll the hex view vertically so the inspected record is visible, and keep
 * it at the left edge (a 16-byte line always fits, so never scroll sideways). */
static gboolean scroll_hex_to_record(gpointer data)
{
    App *app = data;
    GtkTextView *view = GTK_TEXT_VIEW(app->hex_view);
    GtkTextMark *mark = gtk_text_buffer_get_mark(gtk_text_view_get_buffer(view), "insp");
    if (mark != NULL && app->bin_ok && app->bin.row_count > 0) {
        GtkTextIter it;
        int y, h;
        gtk_text_buffer_get_iter_at_mark(gtk_text_view_get_buffer(view), &it, mark);
        gtk_text_view_get_line_yrange(view, &it, &y, &h);
        gtk_adjustment_set_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)),
                                 y > 2 * h ? y - 2 * h : 0);
    }
    gtk_adjustment_set_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)), 0);
    return G_SOURCE_REMOVE;
}

static size_t inspected_row(const App *app)
{
    return (size_t)gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(app->hex_spin)) - 1;
}

static void refresh_hex(App *app)
{
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app->hex_view));
    gtk_text_buffer_set_text(buf, "", 0);
    gtk_label_set_text(GTK_LABEL(app->hex_path), app->bin_path != NULL ? app->bin_path : "No file opened");
    if (app->bin_bytes == NULL)
        return;

    size_t shown = app->bin_len < HEX_MAX_BYTES ? app->bin_len : HEX_MAX_BYTES;
    gboolean has_rows = app->bin_ok && app->bin.row_count > 0;
    size_t row = 0;
    size_t row_end = has_rows ? schema_end(app) + btbl_row_size(&app->bin, 0) : 0;
    size_t insp = has_rows ? inspected_row(app) : SIZE_MAX;
    GtkTextMark *mark = gtk_text_buffer_get_mark(buf, "insp");
    gboolean mark_set = FALSE;

    GtkTextIter it;
    gtk_text_buffer_get_start_iter(buf, &it);
    for (size_t line = 0; line < shown; line += 16) {
        const char *tags[16];
        gboolean hl[16];
        size_t n = shown - line < 16 ? shown - line : 16;
        char text[16];

        snprintf(text, sizeof text, "%08zx  ", line);
        gtk_text_buffer_insert_with_tags_by_name(buf, &it, text, -1, "offset", NULL);

        for (size_t i = 0; i < 16; i++) {
            if (i < n) {
                size_t off = line + i;
                tags[i] = byte_region(app, off, &row, &row_end);
                hl[i] = has_rows && off >= schema_end(app) && row == insp;
                if (hl[i] && !mark_set) {
                    if (mark == NULL)
                        mark = gtk_text_buffer_create_mark(buf, "insp", &it, TRUE);
                    else
                        gtk_text_buffer_move_mark(buf, mark, &it);
                    mark_set = TRUE;
                }
                snprintf(text, sizeof text, "%02x", app->bin_bytes[off]);
                gtk_text_buffer_insert_with_tags_by_name(buf, &it, text, -1, tags[i],
                                                         hl[i] ? "insp" : NULL, NULL);
                gtk_text_buffer_insert(buf, &it, " ", -1);
            } else {
                gtk_text_buffer_insert(buf, &it, "   ", -1);
            }
            if (i == 7)
                gtk_text_buffer_insert(buf, &it, " ", -1);
        }
        gtk_text_buffer_insert(buf, &it, "  ", -1);
        for (size_t i = 0; i < n; i++) {
            uint8_t b = app->bin_bytes[line + i];
            text[0] = (b >= 0x20 && b < 0x7F) ? (char)b : '.';
            text[1] = '\0';
            gtk_text_buffer_insert_with_tags_by_name(buf, &it, text, -1, tags[i],
                                                     hl[i] ? "insp" : NULL, NULL);
        }
        gtk_text_buffer_insert(buf, &it, "\n", -1);
    }

    char note[160];
    if (shown < app->bin_len)
        snprintf(note, sizeof note, "Showing the first %zu of %zu bytes", shown, app->bin_len);
    else
        snprintf(note, sizeof note, "%zu bytes", app->bin_len);
    if (!app->bin_ok)
        g_strlcat(note, "  ·  not a valid BTBL file, no layout colors", sizeof note);
    gtk_label_set_text(GTK_LABEL(app->hex_note), note);

    /* scroll after GTK has laid out the new text (idle callback) */
    g_idle_add_full(G_PRIORITY_LOW, scroll_hex_to_record, app, NULL);
}

static void grid_cell(GtkWidget *grid, int col, int row, const char *text, const char *cls)
{
    char *safe = g_utf8_make_valid(text, -1);
    GtkWidget *l = ui_label(safe, cls, 0);
    g_free(safe);
    gtk_label_set_selectable(GTK_LABEL(l), TRUE);
    /* only data cells are shortened; headers and messages are shown in full */
    if (cls == NULL || (strcmp(cls, "insp-head") != 0 && strcmp(cls, "muted") != 0)) {
        gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(l), 30);
        ui_add_class(l, "insp-cell");
    }
    gtk_grid_attach(GTK_GRID(grid), l, col, row, 1, 1);
}

/* Show how every field of one record is stored: offset, raw bytes, decoded value. */
static void refresh_inspector(App *app)
{
    ui_clear_container(app->hex_grid);
    gboolean has_rows = app->bin_ok && app->bin.row_count > 0;

    g_signal_handlers_block_matched(app->hex_spin, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, app);
    gtk_spin_button_set_range(GTK_SPIN_BUTTON(app->hex_spin), 1, has_rows ? (double)app->bin.row_count : 1);
    g_signal_handlers_unblock_matched(app->hex_spin, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, app);
    gtk_widget_set_sensitive(app->hex_spin, has_rows);

    if (!has_rows) {
        grid_cell(app->hex_grid, 0, 0,
                  app->bin_bytes == NULL ? "Open a .btbl file to inspect its records."
                  : !app->bin_ok ? "This file could not be decoded, so records cannot be inspected."
                                 : "This table has no records.",
                  "muted");
        gtk_widget_show_all(app->hex_grid);
        return;
    }

    size_t r = inspected_row(app);
    size_t off = record_offset(app, r);
    char text[160];
    snprintf(text, sizeof text, "Record %zu starts at byte %zu (0x%zx), %zu bytes long", r + 1, off, off,
             btbl_row_size(&app->bin, r));
    GtkWidget *title = ui_label(text, "muted", 0);
    gtk_grid_attach(GTK_GRID(app->hex_grid), title, 0, 0, 4, 1);

    const char *heads[] = {"COLUMN", "OFFSET", "BYTES (LITTLE-ENDIAN)", "VALUE"};
    for (int i = 0; i < 4; i++)
        grid_cell(app->hex_grid, i, 1, heads[i], "insp-head");

    const BtSchema *s = &app->bin.schema;
    for (size_t c = 0; c < s->column_count; c++) {
        const BtValue *v = bt_table_cell_const(&app->bin, r, c);
        int gr = (int)c + 2;
        snprintf(text, sizeof text, "%s (%s)", s->columns[c].name, bt_type_name(s->columns[c].type));
        grid_cell(app->hex_grid, 0, gr, text, NULL);
        snprintf(text, sizeof text, "0x%04zx", off);
        grid_cell(app->hex_grid, 1, gr, text, "mono");

        const uint8_t *p = app->bin_bytes + off;
        if (s->columns[c].type == BT_TYPE_INT32) {
            snprintf(text, sizeof text, "%02x %02x %02x %02x", p[0], p[1], p[2], p[3]);
            grid_cell(app->hex_grid, 2, gr, text, "mono");
            /* reading the bytes backwards gives the hexadecimal number */
            snprintf(text, sizeof text, "0x%02x%02x%02x%02x = %ld", p[3], p[2], p[1], p[0], (long)v->i32);
            grid_cell(app->hex_grid, 3, gr, text, "mono");
            off += 4;
        } else {
            int used = snprintf(text, sizeof text, "%02x %02x |", p[0], p[1]);
            for (size_t i = 0; i < v->str_len && i < 8 && used > 0 && (size_t)used < sizeof text; i++)
                used += snprintf(text + used, sizeof text - (size_t)used, " %02x", p[2 + i]);
            if (v->str_len > 8 && (size_t)used < sizeof text)
                snprintf(text + used, sizeof text - (size_t)used, " …");
            grid_cell(app->hex_grid, 2, gr, text, "mono");
            snprintf(text, sizeof text, "len %u: \"%.60s\"", (unsigned)v->str_len, v->str);
            grid_cell(app->hex_grid, 3, gr, text, NULL);
            off += 2 + (size_t)v->str_len;
        }
    }
    gtk_widget_show_all(app->hex_grid);
}

static void on_spin_changed(GtkSpinButton *spin, gpointer data)
{
    (void)spin;
    App *app = data;
    refresh_hex(app);
    refresh_inspector(app);
}

static GtkWidget *legend_chip(const char *text, const char *cls)
{
    GtkWidget *l = ui_label(text, "chip", 0.5);
    ui_add_class(l, cls);
    ui_add_class(l, "mono");
    return l;
}

GtkWidget *page_hex_new(App *app)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    ui_add_class(page, "page");
    GtkWidget *open = ui_button("document-open-symbolic", "Open any file…", "secondary");
    g_signal_connect(open, "clicked", G_CALLBACK(on_open_binary), app);
    gtk_box_pack_start(GTK_BOX(page),
                       ui_page_header("Hex Viewer",
                                      "The real bytes on disk. Colors follow the BTBL layout: header, schema, then one record after another.",
                                      open),
                       FALSE, FALSE, 0);

    /* bytes on top (full width, so a 16-byte line always fits), inspector below */
    GtkWidget *cols = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);

    GtkWidget *extra;
    GtkWidget *bytes_card = ui_card("Bytes", &extra);
    app->hex_note = ui_label("", "muted", 1);
    gtk_box_pack_end(GTK_BOX(extra), app->hex_note, FALSE, FALSE, 0);
    app->hex_path = ui_label("No file opened", "mono", 0);
    ui_add_class(app->hex_path, "muted");
    gtk_label_set_ellipsize(GTK_LABEL(app->hex_path), PANGO_ELLIPSIZE_MIDDLE);
    gtk_box_pack_start(GTK_BOX(bytes_card), app->hex_path, FALSE, FALSE, 0);

    GtkWidget *legend = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(legend), legend_chip("header 12 B", "legend-hdr"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(legend), legend_chip("schema", "legend-sch"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(legend), legend_chip("record (odd)", "legend-rec0"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(legend), legend_chip("record (even)", "legend-rec1"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(legend), legend_chip("inspected record", "legend-insp"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bytes_card), legend, FALSE, FALSE, 0);

    app->hex_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(app->hex_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(app->hex_view), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(app->hex_view), TRUE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(app->hex_view), 14);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(app->hex_view), 10);
    ui_add_class(app->hex_view, "hexview");
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app->hex_view));
    gtk_text_buffer_create_tag(buf, "offset", "foreground", "#5B6B82", NULL);
    gtk_text_buffer_create_tag(buf, "plain", "foreground", "#CBD5E1", NULL);
    gtk_text_buffer_create_tag(buf, "hdr", "foreground", "#5EEAD4", "background", "#134E4A", NULL);
    gtk_text_buffer_create_tag(buf, "sch", "foreground", "#FCD34D", "background", "#4A3B12", NULL);
    gtk_text_buffer_create_tag(buf, "rec0", "foreground", "#E2E8F0", NULL);
    gtk_text_buffer_create_tag(buf, "rec1", "foreground", "#93C5FD", NULL);
    gtk_text_buffer_create_tag(buf, "insp", "background", "#3B4B66", "weight", PANGO_WEIGHT_BOLD, NULL);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    /* never scroll sideways: the card is always wide enough for a full 16-byte line */
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    ui_add_class(scroll, "hex-frame");
    gtk_container_add(GTK_CONTAINER(scroll), app->hex_view);
    gtk_box_pack_start(GTK_BOX(bytes_card), scroll, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cols), bytes_card, TRUE, TRUE, 0);

    GtkWidget *spin_box;
    GtkWidget *insp_card = ui_card("Record inspector", &spin_box);
    gtk_widget_set_size_request(insp_card, -1, 290);
    gtk_box_pack_start(GTK_BOX(spin_box), ui_label("Record", "muted", 1), FALSE, FALSE, 0);
    app->hex_spin = gtk_spin_button_new_with_range(1, 1, 1);
    gtk_entry_set_width_chars(GTK_ENTRY(app->hex_spin), 5);
    gtk_widget_set_sensitive(app->hex_spin, FALSE);
    g_signal_connect(app->hex_spin, "value-changed", G_CALLBACK(on_spin_changed), app);
    gtk_box_pack_start(GTK_BOX(spin_box), app->hex_spin, FALSE, FALSE, 0);
    GtkWidget *explain = ui_label("INT32 is stored least-significant byte first: 65 00 00 00 is 0x00000065 = 101. "
                                  "A STRING is a 2-byte length, then its bytes (no '\\0').", "muted", 0);
    gtk_label_set_line_wrap(GTK_LABEL(explain), TRUE);
    gtk_box_pack_start(GTK_BOX(insp_card), explain, FALSE, FALSE, 0);
    GtkWidget *insp_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(insp_scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    app->hex_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(app->hex_grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(app->hex_grid), 14);
    gtk_container_add(GTK_CONTAINER(insp_scroll), app->hex_grid);
    gtk_box_pack_start(GTK_BOX(insp_card), insp_scroll, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cols), insp_card, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(page), cols, TRUE, TRUE, 0);
    refresh_inspector(app);
    return page;
}
