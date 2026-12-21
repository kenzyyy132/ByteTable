/* ByteTable GUI — binary side: Binary reader and Hex inspector.
 * The file is read once (bt_read_file); the same bytes are decoded by the
 * engine (btbl_decode) for the reader and shown raw in the hex inspector. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"

static void hex_build(App *app);
static void hex_highlight(App *app, gboolean scroll);
static void refresh_inspector(App *app);
static void refresh_byte_info(App *app);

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
    memset(&app->layout, 0, sizeof app->layout);
    app->hex_sel = SIZE_MAX;
}

/* ======================= Binary reader page ======================= */

static void kv_row(GtkWidget *grid, int row, const char *key, GtkWidget **value)
{
    gtk_grid_attach(GTK_GRID(grid), ui_label(key, "kv-key", 0), 0, row, 1, 1);
    *value = ui_label("—", "kv-inline", 0);
    ui_add_class(*value, "mono");
    gtk_label_set_ellipsize(GTK_LABEL(*value), PANGO_ELLIPSIZE_END);
    gtk_grid_attach(GTK_GRID(grid), *value, 1, row, 1, 1);
}

static void refresh_reader(App *app)
{
    char buf[128];
    gtk_stack_set_visible_child_name(GTK_STACK(app->rd_stack), "content");
    char *base = g_filename_display_basename(app->bin_path);
    gtk_label_set_text(GTK_LABEL(app->rd_name), base);
    g_free(base);
    char *disp = g_filename_display_name(app->bin_path); /* path bytes -> valid UTF-8 */
    gtk_label_set_text(GTK_LABEL(app->rd_path), disp);
    g_free(disp);
    char *size = ui_size_text(app->bin_len);
    if (app->bin_len < 1000)
        g_strlcpy(buf, size, sizeof buf);
    else
        snprintf(buf, sizeof buf, "%s (%zu bytes)", size, app->bin_len);
    g_free(size);
    gtk_label_set_text(GTK_LABEL(app->rd_size), buf);
    ui_clear_container(app->rd_schema);
    ui_layout_legend_set(app->rd_legend, &app->layout);
    app->regions[0] = app->layout.schema_size;
    app->regions[1] = app->layout.header_size;
    app->regions[2] = app->layout.records_size;
    char *total = app->bin_ok ? ui_size_text(app->bin_len) : g_strdup("—");
    gtk_label_set_text(GTK_LABEL(app->rd_total), total);
    g_free(total);
    gtk_widget_queue_draw(app->rd_bar);
    gtk_widget_queue_draw(app->rd_layers);
    gtk_widget_set_visible(app->rd_layers, app->bin_ok);
    gtk_widget_set_visible(app->rd_preview, app->bin_ok);
    gtk_label_set_text(GTK_LABEL(app->rd_schema_title), app->bin_ok ? "Stored schema" : "Raw bytes");

    if (!app->bin_ok) {
        gtk_label_set_text(GTK_LABEL(app->rd_format), "Not BTBL");
        gtk_label_set_text(GTK_LABEL(app->rd_rows), "—");
        gtk_label_set_text(GTK_LABEL(app->rd_cols), "—");
        char *msg = g_strdup_printf("This file is not a valid BTBL table: %s. Its raw bytes can still be "
                                    "inspected in the Hex inspector.", app->bin_error);
        ui_notice_set(app->rd_banner, MSG_ERROR, msg);
        g_free(msg);
        gtk_widget_show(app->rd_banner);
        ui_table_attach(app->rd_preview, ui_table_store(app->rd_preview, 0, NULL));
        gtk_label_set_text(GTK_LABEL(app->rd_note), "Unavailable");
        /* A damaged table has no trusted regions. Only preview the actual
         * input bytes and keep the full hex inspector accessible. */
        GtkWidget *why = ui_label("Cannot decode the table", "raw-title", 0);
        gtk_box_pack_start(GTK_BOX(app->rd_schema), why, FALSE, FALSE, 0);
        GtkWidget *hint = ui_label("The layout and column types are unavailable. Inspect the file as raw bytes.", "tile-text", 0);
        gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
        gtk_box_pack_start(GTK_BOX(app->rd_schema), hint, FALSE, FALSE, 0);
        if (app->bin_len) {
            GString *sample = g_string_new(NULL);
            for (size_t i = 0; i < MIN(app->bin_len, 32); i++) {
                if (i)
                    g_string_append_c(sample, i % 8 ? ' ' : '\n');
                g_string_append_printf(sample, "%02x", app->bin_bytes[i]);
            }
            GtkWidget *bytes = ui_label(sample->str, "raw-sample", 0);
            ui_add_class(bytes, "mono");
            gtk_box_pack_start(GTK_BOX(app->rd_schema), bytes, FALSE, FALSE, 6);
            g_string_free(sample, TRUE);
        }
        gtk_widget_show_all(app->rd_schema);
        return;
    }
    gtk_widget_hide(app->rd_banner);

    const BtTable *t = &app->bin;
    const BtSchema *s = &t->schema;
    /* version as stored in the file: bytes 4-5, little-endian */
    snprintf(buf, sizeof buf, "BTBL v%u", (unsigned)(app->bin_bytes[4] | (app->bin_bytes[5] << 8)));
    gtk_label_set_text(GTK_LABEL(app->rd_format), buf);
    snprintf(buf, sizeof buf, "%zu", t->row_count);
    gtk_label_set_text(GTK_LABEL(app->rd_rows), buf);
    snprintf(buf, sizeof buf, "%zu", s->column_count);
    gtk_label_set_text(GTK_LABEL(app->rd_cols), buf);

    /* schema list, exactly as stored in the file */
    char *titles[BT_MAX_COLUMNS]; /* btbl_decode refuses column_count > BT_MAX_COLUMNS */
    for (size_t c = 0; c < s->column_count; c++) {
        GtkWidget *row = ui_column(s->columns[c].name, c, s->columns[c].type == BT_TYPE_INT32);
        gtk_box_pack_start(GTK_BOX(app->rd_schema), row, FALSE, FALSE, 0);
        titles[c] = (char *)s->columns[c].name;
    }
    gtk_widget_show_all(app->rd_schema);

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
    if (shown < t->row_count)
        snprintf(buf, sizeof buf, "First %zu of %zu records", shown, t->row_count);
    else
        snprintf(buf, sizeof buf, "All %zu record%s", t->row_count, PLURAL(t->row_count));
    gtk_label_set_text(GTK_LABEL(app->rd_note), buf);
}

gboolean app_open_binary(App *app, const char *path)
{
    uint8_t *data;
    size_t len;
    BtError err;
    if (bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) < 0) {
        app_status(app, MSG_ERROR, "Cannot open file: %s", err.message);
        return FALSE;
    }
    bin_state_free(app);
    app->bin_bytes = data; /* the app owns the bytes now */
    app->bin_len = len;
    app->bin_path = g_strdup(path);
    app->bin_ok = btbl_decode(data, len, &app->bin, &app->layout, &err) == 0;
    if (!app->bin_ok) {
        snprintf(app->bin_error, sizeof app->bin_error, "%s", err.message);
        memset(&app->layout, 0, sizeof app->layout); /* no layout colors for an invalid file */
    }

    refresh_reader(app);
    hex_build(app);
    refresh_inspector(app);
    hex_highlight(app, TRUE);
    refresh_byte_info(app);
    app_refresh_meta(app);
    if (app->bin_ok)
        app_status(app, MSG_OK, "Opened %s: %zu record%s decoded.", path, app->bin.row_count,
                   PLURAL(app->bin.row_count));
    else
        app_status(app, MSG_ERROR, "%s is not a valid BTBL file: %s", path, app->bin_error);
    return TRUE;
}

void app_open_binary_dialog(App *app)
{
    char *path = ui_choose_file(app, "Open binary table", GTK_FILE_CHOOSER_ACTION_OPEN,
                                "ByteTable files (*.btbl)", "*.btbl", NULL);
    if (path != NULL) {
        app_open_binary(app, path);
        app_show_page(app, PAGE_READER);
        g_free(path);
    }
}

static void on_open_binary(GtkWidget *b, gpointer data)
{
    (void)b;
    app_open_binary_dialog(data);
}

/* "Open any file" on the hex page stays on the hex page. No filter: GTK would
 * select the first filter added, so the dialog would list only .btbl files. */
static void on_open_any(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    char *path = ui_choose_file(app, "Open a file to inspect", GTK_FILE_CHOOSER_ACTION_OPEN, NULL, NULL, NULL);
    if (path != NULL) {
        app_open_binary(app, path);
        g_free(path);
    }
}

static void on_inspect(GtkWidget *button, gpointer data)
{
    (void)button;
    app_show_page(data, PAGE_HEX);
}

GtkWidget *page_reader_new(App *app)
{
    GtkWidget *open = ui_button("bt-open-symbolic", "Open .btbl…", "primary", "Open a binary table (Ctrl+Shift+O)");
    g_signal_connect(open, "clicked", G_CALLBACK(on_open_binary), app);
    GtkWidget *body;
    GtkWidget *page = ui_page("Binary reader",
                              "Decode records using the schema stored inside the file.",
                              open, &body);
    app->rd_stack = gtk_stack_new();
    gtk_box_pack_start(GTK_BOX(body), app->rd_stack, TRUE, TRUE, 0);

    GtkWidget *open2 = ui_button("bt-open-symbolic", "Open .btbl…", "primary", "Ctrl+Shift+O");
    g_signal_connect(open2, "clicked", G_CALLBACK(on_open_binary), app);
    gtk_stack_add_named(GTK_STACK(app->rd_stack),
                        ui_empty_state("bt-reader-symbolic", "No binary table open",
                                       "Open a .btbl file, or convert a CSV and choose Open in reader.", open2),
                        "empty");

    GtkWidget *content = ui_bento();
    GtkWidget *lbody = ui_tile("hero-mint", 4);
    gtk_widget_set_hexpand(lbody, TRUE);
    gtk_grid_attach(GTK_GRID(content), lbody, 0, 0, 5, 1);
    gtk_box_pack_start(GTK_BOX(lbody), ui_label("Binary table", "hero-key", 0), FALSE, FALSE, 0);
    app->rd_name = ui_label("", "hero-name", 0);
    gtk_label_set_ellipsize(GTK_LABEL(app->rd_name), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(lbody), app->rd_name, FALSE, FALSE, 0);
    app->rd_path = ui_label("", "mono", 0);
    ui_add_class(app->rd_path, "hero-path");
    gtk_label_set_ellipsize(GTK_LABEL(app->rd_path), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_selectable(GTK_LABEL(app->rd_path), TRUE);
    gtk_box_pack_start(GTK_BOX(lbody), app->rd_path, FALSE, FALSE, 0);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 5);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
    kv_row(grid, 0, "Format", &app->rd_format);
    kv_row(grid, 1, "Size", &app->rd_size);
    kv_row(grid, 2, "Records", &app->rd_rows);
    kv_row(grid, 3, "Columns", &app->rd_cols);
    gtk_widget_set_margin_top(grid, 8);
    gtk_box_pack_start(GTK_BOX(lbody), grid, FALSE, FALSE, 0);

    GtkWidget *anat = ui_tile("profile", 10);
    gtk_box_pack_start(GTK_BOX(anat), ui_label("File anatomy", "tile-title", 0), FALSE, FALSE, 0);
    app->rd_bar = ui_ring(app->regions, &app->rd_total);
    ui_add_class(app->rd_total, "ring-size");
    gtk_box_pack_start(GTK_BOX(anat), app->rd_bar, TRUE, TRUE, 0);
    app->rd_legend = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_box_pack_start(GTK_BOX(anat), app->rd_legend, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(content), anat, 5, 0, 3, 1);

    GtkWidget *sch = ui_tile("profile", 14);
    gtk_grid_attach(GTK_GRID(content), sch, 8, 0, 4, 2);
    gtk_box_pack_start(GTK_BOX(sch), ui_label("Binary layout", "tile-title", 0), FALSE, FALSE, 0);
    app->rd_layers = ui_layers(&app->layout);
    gtk_box_pack_start(GTK_BOX(sch), app->rd_layers, FALSE, FALSE, 0);
    app->rd_schema_title = ui_label("Stored schema", "section-title", 0);
    gtk_box_pack_start(GTK_BOX(sch), app->rd_schema_title, FALSE, FALSE, 0);
    GtkWidget *ss = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(ss), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    app->rd_schema = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_add(GTK_CONTAINER(ss), app->rd_schema);
    gtk_box_pack_start(GTK_BOX(sch), ss, TRUE, TRUE, 0);
    GtkWidget *inspect = ui_button("bt-hex-symbolic", "Inspect bytes", "primary", "Open the hex inspector (Ctrl+5)");
    g_signal_connect(inspect, "clicked", G_CALLBACK(on_inspect), app);
    gtk_box_pack_end(GTK_BOX(sch), inspect, FALSE, FALSE, 0);

    /* Decoded records below the file details. */
    GtkWidget *extra, *rbody;
    GtkWidget *right = ui_panel("Decoded records", &extra, &rbody, FALSE);
    ui_add_class(right, "table-panel");
    gtk_box_set_spacing(GTK_BOX(rbody), 0);
    app->rd_note = ui_label("", "panel-meta", 1);
    gtk_box_pack_end(GTK_BOX(extra), app->rd_note, FALSE, FALSE, 0);
    app->rd_banner = ui_notice_new();
    gtk_widget_set_margin_start(app->rd_banner, 14);
    gtk_widget_set_margin_end(app->rd_banner, 14);
    gtk_widget_set_margin_top(app->rd_banner, 14);
    gtk_widget_set_margin_bottom(app->rd_banner, 14);
    gtk_widget_show_all(app->rd_banner);             /* icon + label visible ... */
    gtk_widget_set_no_show_all(app->rd_banner, TRUE); /* ... but the notice itself only on errors */
    gtk_widget_hide(app->rd_banner);
    gtk_box_pack_start(GTK_BOX(rbody), app->rd_banner, FALSE, FALSE, 0);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    app->rd_preview = ui_table_view();
    gtk_container_add(GTK_CONTAINER(scroll), app->rd_preview);
    gtk_box_pack_start(GTK_BOX(rbody), scroll, TRUE, TRUE, 0);
    gtk_widget_set_vexpand(right, TRUE);
    gtk_grid_attach(GTK_GRID(content), right, 0, 1, 8, 1);

    gtk_stack_add_named(GTK_STACK(app->rd_stack), content, "content");
    return page;
}

/* ======================= Hex inspector page ======================= */

/* Line layout of the dump (all ASCII, so character column = byte column):
 *   "00000040  00 04 00 4d 6f 6e 61 04  00 47 69 7a 61 55 00 00  ...Mona..GizaU.."
 *    offset(8)+2 | 16 x "xx " with one extra space after byte 7 | 2 spaces | ASCII */
enum { HEX_COL0 = 10, ASCII_COL0 = 61 };

static int hex_col(size_t i) { return HEX_COL0 + (int)i * 3 + (i >= 8 ? 1 : 0); }

/* Character column -> byte index 0..15 within the line, or -1. */
static int col_to_index(int col)
{
    if (col >= ASCII_COL0 && col < ASCII_COL0 + 16)
        return col - ASCII_COL0;
    int pos = col - HEX_COL0;
    if (pos < 0 || pos >= 49 || pos == 24)
        return -1;
    return pos < 24 ? pos / 3 : 8 + (pos - 25) / 3;
}

static size_t schema_end(const App *app)
{
    return app->layout.header_size + app->layout.schema_size;
}

static size_t shown_bytes(const App *app)
{
    return app->bin_len < HEX_MAX_BYTES ? app->bin_len : HEX_MAX_BYTES;
}

/* Byte offset where record r starts (r < row_count). */
size_t hex_record_offset(const App *app, size_t r)
{
    size_t off = schema_end(app);
    for (size_t i = 0; i < r; i++)
        off += btbl_row_size(&app->bin, i);
    return off;
}

/* Record containing byte "off", or SIZE_MAX if it is not inside a record. */
static size_t record_at(const App *app, size_t off)
{
    if (!app->bin_ok || off < schema_end(app))
        return SIZE_MAX;
    size_t start = schema_end(app);
    for (size_t r = 0; r < app->bin.row_count; r++) {
        size_t end = start + btbl_row_size(&app->bin, r);
        if (off < end)
            return r;
        start = end;
    }
    return SIZE_MAX;
}

static size_t inspected_row(const App *app)
{
    return (size_t)gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(app->hex_spin)) - 1;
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

/* Text tags take their colors from the theme tokens (theme.css). */
static void hex_create_tags(App *app)
{
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app->hex_view));
    GtkWidget *w = app->hex_view;
    GdkRGBA muted, text2, text, bg, hdr, sch, rec, rec_alt, accent, tint;
    ui_color(w, "bt_muted", &muted);
    ui_color(w, "bt_text2", &text2);
    ui_color(w, "bt_text", &text);
    ui_color(w, "bt_bg", &bg);
    ui_color(w, "region_header", &hdr);
    ui_color(w, "region_schema", &sch);
    ui_color(w, "region_records", &rec);
    ui_color(w, "bt_accent", &accent);
    /* every other record: the record color mixed halfway with the text color */
    rec_alt.red = (rec.red + text.red) / 2;
    rec_alt.green = (rec.green + text.green) / 2;
    rec_alt.blue = (rec.blue + text.blue) / 2;
    rec_alt.alpha = 1;

    gtk_text_buffer_create_tag(buf, "offset", "foreground-rgba", &muted, NULL);
    gtk_text_buffer_create_tag(buf, "plain", "foreground-rgba", &text2, NULL);
    tint = hdr;
    tint.alpha = 0.14;
    gtk_text_buffer_create_tag(buf, "hdr", "foreground-rgba", &hdr, "background-rgba", &tint, NULL);
    tint = sch;
    tint.alpha = 0.12;
    gtk_text_buffer_create_tag(buf, "sch", "foreground-rgba", &sch, "background-rgba", &tint, NULL);
    gtk_text_buffer_create_tag(buf, "rec0", "foreground-rgba", &rec, NULL);
    gtk_text_buffer_create_tag(buf, "rec1", "foreground-rgba", &rec_alt, NULL);
    tint = rec;
    tint.alpha = 0.22;
    gtk_text_buffer_create_tag(buf, "insp", "background-rgba", &tint, "foreground-rgba", &text,
                               "weight", PANGO_WEIGHT_BOLD, NULL);
    /* created last = highest priority: the selected byte wins over everything */
    gtk_text_buffer_create_tag(buf, "sel", "background-rgba", &accent, "foreground-rgba", &bg,
                               "weight", PANGO_WEIGHT_BOLD, NULL);
}

static GtkWidget *legend_item(const char *swatch, const char *text);

/* Legend = the three regions with their real sizes + the two highlight colors. */
static void hex_legend_fill(App *app)
{
    ui_layout_legend_set(app->hex_legend, &app->layout);
    gtk_container_add(GTK_CONTAINER(app->hex_legend), legend_item("sw-insp", "Inspected record"));
    gtk_container_add(GTK_CONTAINER(app->hex_legend), legend_item("sw-sel", "Selected byte"));
    gtk_widget_show_all(app->hex_legend);
}

/* Fill the dump once per file: offsets, hex bytes and ASCII, colored by region. */
static void hex_build(App *app)
{
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app->hex_view));
    gtk_text_buffer_set_text(buf, "", 0);
    if (app->bin_bytes == NULL)
        return;
    gtk_stack_set_visible_child_name(GTK_STACK(app->hex_stack), "content");

    size_t shown = shown_bytes(app);
    size_t row = 0;
    size_t row_end = (app->bin_ok && app->bin.row_count > 0) ? schema_end(app) + btbl_row_size(&app->bin, 0) : 0;
    GtkTextIter it;
    gtk_text_buffer_get_start_iter(buf, &it);
    for (size_t line = 0; line < shown; line += 16) {
        const char *tags[16];
        size_t n = shown - line < 16 ? shown - line : 16;
        char text[32]; /* room for any size_t offset */
        snprintf(text, sizeof text, "%08zx  ", line);
        gtk_text_buffer_insert_with_tags_by_name(buf, &it, text, -1, "offset", NULL);
        for (size_t i = 0; i < 16; i++) {
            if (i < n) {
                tags[i] = byte_region(app, line + i, &row, &row_end);
                snprintf(text, sizeof text, "%02x", app->bin_bytes[line + i]);
                gtk_text_buffer_insert_with_tags_by_name(buf, &it, text, -1, tags[i], NULL);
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
            gtk_text_buffer_insert_with_tags_by_name(buf, &it, text, -1, tags[i], NULL);
        }
        if (line + 16 < shown)
            gtk_text_buffer_insert(buf, &it, "\n", -1);
    }

    char *base = g_filename_display_basename(app->bin_path);
    gtk_label_set_text(GTK_LABEL(app->hex_name), base);
    g_free(base);
    char note[160];
    if (shown < app->bin_len)
        snprintf(note, sizeof note, "First %zu of %zu bytes", shown, app->bin_len);
    else
        snprintf(note, sizeof note, "%zu bytes", app->bin_len);
    if (!app->bin_ok)
        g_strlcat(note, ", not valid BTBL", sizeof note);
    gtk_label_set_text(GTK_LABEL(app->hex_note), note);
    hex_legend_fill(app);
    gtk_widget_queue_draw(app->hex_bar);
}

static void tag_byte(GtkTextBuffer *buf, const char *tag, size_t off)
{
    GtkTextIter a, b;
    int line = (int)(off / 16), i = (int)(off % 16);
    gtk_text_buffer_get_iter_at_line_offset(buf, &a, line, hex_col((size_t)i));
    gtk_text_buffer_get_iter_at_line_offset(buf, &b, line, hex_col((size_t)i) + 2);
    gtk_text_buffer_apply_tag_by_name(buf, tag, &a, &b);
    gtk_text_buffer_get_iter_at_line_offset(buf, &a, line, ASCII_COL0 + i);
    gtk_text_buffer_get_iter_at_line_offset(buf, &b, line, ASCII_COL0 + i + 1);
    gtk_text_buffer_apply_tag_by_name(buf, tag, &a, &b);
}

/* Scroll so the inspected record is visible, two lines from the top. */
static gboolean scroll_hex_to_record(gpointer data)
{
    App *app = data;
    GtkTextView *view = GTK_TEXT_VIEW(app->hex_view);
    GtkTextMark *mark = gtk_text_buffer_get_mark(gtk_text_view_get_buffer(view), "insp");
    if (app->hex_sel < shown_bytes(app)) {
        GtkTextIter it;
        gtk_text_buffer_get_iter_at_line(gtk_text_view_get_buffer(view), &it, app->hex_sel / 16);
        gtk_text_view_scroll_to_iter(view, &it, 0, TRUE, 0, .25);
    } else if (mark != NULL) {
        GtkTextIter it;
        int y, h;
        gtk_text_buffer_get_iter_at_mark(gtk_text_view_get_buffer(view), &it, mark);
        gtk_text_view_get_line_yrange(view, &it, &y, &h);
        gtk_adjustment_set_value(gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(view)), y > 2 * h ? y - 2 * h : 0);
    }
    gtk_adjustment_set_value(gtk_scrollable_get_hadjustment(GTK_SCROLLABLE(view)), 0);
    return G_SOURCE_REMOVE;
}

/* Re-apply the "inspected record" and "selected byte" highlights (no rebuild). */
static void hex_highlight(App *app, gboolean scroll)
{
    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app->hex_view));
    GtkTextIter start, end;
    gtk_text_buffer_get_bounds(buf, &start, &end);
    gtk_text_buffer_remove_tag_by_name(buf, "insp", &start, &end);
    gtk_text_buffer_remove_tag_by_name(buf, "sel", &start, &end);
    if (app->bin_bytes == NULL)
        return;
    size_t shown = shown_bytes(app);

    if (app->bin_ok && app->bin.row_count > 0) {
        size_t r = inspected_row(app);
        size_t from = hex_record_offset(app, r);
        size_t to = from + btbl_row_size(&app->bin, r);
        for (size_t off = from; off < to && off < shown; off++)
            tag_byte(buf, "insp", off);
        /* scroll target: the record's first line, or the end of the dump when the
         * record starts after the bytes shown (the inspector says so) */
        GtkTextIter at;
        if (from < shown)
            gtk_text_buffer_get_iter_at_line(buf, &at, (int)(from / 16));
        else
            gtk_text_buffer_get_end_iter(buf, &at);
        GtkTextMark *mark = gtk_text_buffer_get_mark(buf, "insp");
        if (mark == NULL)
            gtk_text_buffer_create_mark(buf, "insp", &at, TRUE);
        else
            gtk_text_buffer_move_mark(buf, mark, &at);
    }
    if (app->hex_sel < shown)
        tag_byte(buf, "sel", app->hex_sel);
    if (scroll)
        g_idle_add_full(G_PRIORITY_LOW, scroll_hex_to_record, app, NULL);
}

/* ---- the record inspector (right panel) ---- */

static GtkWidget *field_kv(const char *key, const char *value)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_box_pack_start(GTK_BOX(box), ui_label(key, "field-key", 0), FALSE, FALSE, 0);
    char *safe = g_utf8_make_valid(value, -1);
    GtkWidget *v = ui_label(safe, "field-val", 0);
    g_free(safe);
    ui_add_class(v, "mono");
    gtk_label_set_ellipsize(GTK_LABEL(v), PANGO_ELLIPSIZE_END);
    gtk_label_set_selectable(GTK_LABEL(v), TRUE);
    gtk_box_pack_start(GTK_BOX(box), v, FALSE, FALSE, 0);
    return box;
}

/* One field: name, type, position, raw bytes, and how the bytes become the value. */
static GtkWidget *field_block(App *app, size_t c, size_t off, const BtValue *v)
{
    const BtColumn *col = &app->bin.schema.columns[c];
    gboolean is_int = col->type == BT_TYPE_INT32;
    size_t len = is_int ? 4 : 2 + (size_t)v->str_len;
    const uint8_t *p = app->bin_bytes + off;
    char text[256];

    GtkWidget *f = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    ui_add_class(f, "field");
    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    char *name = g_utf8_make_valid(col->name, -1);
    GtkWidget *nl = ui_label(name, "field-name", 0);
    g_free(name);
    gtk_label_set_ellipsize(GTK_LABEL(nl), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(head), nl, FALSE, TRUE, 0);
    GtkWidget *tag = ui_label(bt_type_name(col->type), "tag", 0.5);
    ui_add_class(tag, is_int ? "tag-int" : "tag-str");
    gtk_box_pack_start(GTK_BOX(head), tag, FALSE, FALSE, 0);
    snprintf(text, sizeof text, "0x%04zx  %zu B", off, len);
    GtkWidget *where = ui_label(text, "muted", 1);
    ui_add_class(where, "mono");
    gtk_box_pack_end(GTK_BOX(head), where, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(f), head, FALSE, FALSE, 0);

    /* raw bytes; for strings the 2-byte length prefix is dimmed */
    GtkWidget *bytes = ui_label(NULL, "field-bytes", 0);
    ui_add_class(bytes, "mono");
    gtk_label_set_selectable(GTK_LABEL(bytes), TRUE);
    gtk_label_set_line_wrap(GTK_LABEL(bytes), TRUE);
    if (is_int) {
        snprintf(text, sizeof text, "%02x %02x %02x %02x", p[0], p[1], p[2], p[3]);
        gtk_label_set_text(GTK_LABEL(bytes), text);
    } else {
        char muted[8];
        ui_color_hex(app->hex_view, "bt_muted", muted);
        int used = snprintf(text, sizeof text, "<span foreground=\"%s\">%02x %02x</span>", muted, p[0], p[1]);
        for (size_t i = 0; i < v->str_len && i < 12 && used > 0 && (size_t)used < sizeof text; i++)
            used += snprintf(text + used, sizeof text - (size_t)used, " %02x", p[2 + i]);
        if (v->str_len > 12 && used > 0 && (size_t)used < sizeof text)
            snprintf(text + used, sizeof text - (size_t)used, " …");
        gtk_label_set_markup(GTK_LABEL(bytes), text);
    }
    gtk_box_pack_start(GTK_BOX(f), bytes, FALSE, FALSE, 0);

    GtkWidget *kv = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 24);
    if (is_int) {
        /* little-endian: read the bytes backwards to get the hexadecimal number */
        snprintf(text, sizeof text, "0x%02x%02x%02x%02x", p[3], p[2], p[1], p[0]);
        gtk_box_pack_start(GTK_BOX(kv), field_kv("Little-endian", text), FALSE, FALSE, 0);
        snprintf(text, sizeof text, "%ld", (long)v->i32);
        gtk_box_pack_start(GTK_BOX(kv), field_kv("Decimal", text), FALSE, FALSE, 0);
    } else {
        snprintf(text, sizeof text, "%u (0x%02x%02x)", (unsigned)v->str_len, p[1], p[0]);
        gtk_box_pack_start(GTK_BOX(kv), field_kv("Length", text), FALSE, FALSE, 0);
        snprintf(text, sizeof text, "\"%.80s\"", v->str);
        gtk_box_pack_start(GTK_BOX(kv), field_kv("Text", text), TRUE, TRUE, 0);
    }
    gtk_box_pack_start(GTK_BOX(f), kv, FALSE, FALSE, 0);
    return f;
}

static void refresh_inspector(App *app)
{
    ui_clear_container(app->hex_fields);
    gboolean has_rows = app->bin_ok && app->bin.row_count > 0;
    char text[224];

    g_signal_handlers_block_matched(app->hex_spin, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, app);
    gtk_spin_button_set_range(GTK_SPIN_BUTTON(app->hex_spin), 1, has_rows ? (double)app->bin.row_count : 1);
    g_signal_handlers_unblock_matched(app->hex_spin, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, app);
    gtk_widget_set_sensitive(app->hex_spin, has_rows);
    snprintf(text, sizeof text, "of %zu", has_rows ? app->bin.row_count : (size_t)0);
    gtk_label_set_text(GTK_LABEL(app->hex_of), text);

    if (!has_rows) {
        gtk_label_set_text(GTK_LABEL(app->hex_rec_title),
                           app->bin_bytes == NULL ? "Open a .btbl file to inspect its records."
                           : !app->bin_ok ? "This file could not be decoded, so it has no records to inspect."
                                          : "This table has no records.");
        return;
    }
    size_t r = inspected_row(app);
    size_t off = hex_record_offset(app, r);
    int len = snprintf(text, sizeof text, "Record %zu starts at byte %zu (0x%04zx) and is %zu bytes long.", r + 1,
                       off, off, btbl_row_size(&app->bin, r));
    if (off >= shown_bytes(app) && len > 0 && (size_t)len < sizeof text)
        snprintf(text + len, sizeof text - (size_t)len,
                 " The dump shows only the first %zu bytes, so this record is not shown there.", shown_bytes(app));
    gtk_label_set_text(GTK_LABEL(app->hex_rec_title), text);

    const BtSchema *s = &app->bin.schema;
    for (size_t c = 0; c < s->column_count; c++) {
        const BtValue *v = bt_table_cell_const(&app->bin, r, c);
        gtk_box_pack_start(GTK_BOX(app->hex_fields), field_block(app, c, off, v), FALSE, FALSE, 0);
        off += s->columns[c].type == BT_TYPE_INT32 ? 4 : 2 + (size_t)v->str_len;
    }
    gtk_widget_show_all(app->hex_fields);
}

/* How many bytes of NAME to print: at most MAX, and never half of a UTF-8
 * character (a byte 10xxxxxx continues the character before it). */
static int name_cut(const char *name, size_t max)
{
    size_t n = strlen(name);
    if (n <= max)
        return (int)n;
    n = max;
    while (n > 0 && ((unsigned char)name[n] & 0xC0) == 0x80)
        n--;
    return (int)n;
}

/* Explain one byte: its value and which field of the format it belongs to.
 * Column names are cut to 40 bytes with name_cut(). */
static void describe_region(const App *app, size_t off, char *out, size_t n)
{
    static const char *hdr_names[] = {"magic \"BTBL\"", "version (u16)", "column_count (u16)", "row_count (u32)"};
    static const size_t hdr_start[] = {0, 4, 6, 8, 12};
    if (!app->bin_ok) {
        snprintf(out, n, "Not decoded: this file is not valid BTBL.");
        return;
    }
    if (off < BTBL_HEADER_SIZE) {
        for (int i = 0; i < 4; i++)
            if (off < hdr_start[i + 1]) {
                snprintf(out, n, "Header: %s, byte %zu of %zu", hdr_names[i], off - hdr_start[i] + 1,
                         hdr_start[i + 1] - hdr_start[i]);
                return;
            }
    }
    const BtSchema *s = &app->bin.schema;
    if (off < schema_end(app)) {
        size_t pos = BTBL_HEADER_SIZE;
        for (size_t c = 0; c < s->column_count; c++) {
            size_t name_len = strlen(s->columns[c].name);
            if (off == pos) {
                snprintf(out, n, "Schema: column %zu type (1 = int32, 2 = string)", c + 1);
                return;
            }
            if (off == pos + 1) {
                snprintf(out, n, "Schema: column %zu name length", c + 1);
                return;
            }
            if (off < pos + 2 + name_len) {
                snprintf(out, n, "Schema: column %zu name \"%.*s\", byte %zu of %zu", c + 1,
                         name_cut(s->columns[c].name, 40), s->columns[c].name, off - pos - 1, name_len);
                return;
            }
            pos += 2 + name_len;
        }
    }
    size_t r = record_at(app, off);
    if (r == SIZE_MAX) {
        snprintf(out, n, "Outside the decoded layout.");
        return;
    }
    size_t pos = hex_record_offset(app, r);
    for (size_t c = 0; c < s->column_count; c++) {
        const BtValue *v = bt_table_cell_const(&app->bin, r, c);
        const char *name = s->columns[c].name;
        if (s->columns[c].type == BT_TYPE_INT32) {
            if (off < pos + 4) {
                snprintf(out, n, "Record %zu, %.*s (int32): byte %zu of 4%s", r + 1, name_cut(name, 40), name,
                         off - pos + 1, off == pos ? ", least significant" : off == pos + 3 ? ", most significant" : "");
                return;
            }
            pos += 4;
        } else {
            if (off < pos + 2) {
                snprintf(out, n, "Record %zu, %.*s (string): length prefix, byte %zu of 2", r + 1,
                         name_cut(name, 40), name, off - pos + 1);
                return;
            }
            if (off < pos + 2 + v->str_len) {
                snprintf(out, n, "Record %zu, %.*s (string): text byte %zu of %u", r + 1, name_cut(name, 40),
                         name, off - pos - 1, (unsigned)v->str_len);
                return;
            }
            pos += 2 + (size_t)v->str_len;
        }
    }
    snprintf(out, n, "Record %zu", r + 1);
}

static void refresh_byte_info(App *app)
{
    /* Display the actual bits, most significant first. No extra decoding. */
    gboolean selected = app->bin_bytes != NULL && app->hex_sel < shown_bytes(app);
    for (int i = 0; i < 8; i++) {
        gboolean one = selected && (app->bin_bytes[app->hex_sel] & (1u << (7 - i)));
        gtk_label_set_text(GTK_LABEL(app->hex_bits[i]), !selected ? "·" : one ? "1" : "0");
        ui_set_class(app->hex_bits[i], "bit-on", one);
    }
    if (!selected) {
        gtk_label_set_text(GTK_LABEL(app->hex_byte_info), "Click any byte in the dump to see what it encodes.");
        return;
    }
    size_t off = app->hex_sel;
    uint8_t b = app->bin_bytes[off];
    char region[200], text[320], ch[16];
    if (b >= 0x20 && b < 0x7F)
        snprintf(ch, sizeof ch, "'%c'", (char)b);
    else
        snprintf(ch, sizeof ch, "not printable");
    describe_region(app, off, region, sizeof region);
    snprintf(text, sizeof text, "Offset 0x%04zx (%zu)\nValue  0x%02x = %u, %s\n%s", off, off, b, (unsigned)b, ch, region);
    char *safe = g_utf8_make_valid(text, -1); /* a column name from a non-UTF-8 CSV */
    gtk_label_set_text(GTK_LABEL(app->hex_byte_info), safe);
    g_free(safe);
}

/* Select one byte; if it is inside another record, inspect that record. */
void hex_select_byte(App *app, size_t offset)
{
    if (app->bin_bytes == NULL || offset >= shown_bytes(app))
        return;
    app->hex_sel = offset;
    size_t r = record_at(app, offset);
    gboolean changed = r != SIZE_MAX && r != inspected_row(app);
    if (changed) {
        g_signal_handlers_block_matched(app->hex_spin, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, app);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(app->hex_spin), (double)(r + 1));
        g_signal_handlers_unblock_matched(app->hex_spin, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, app);
        refresh_inspector(app);
    }
    hex_highlight(app, FALSE);
    refresh_byte_info(app);
}

static gboolean on_hex_click(GtkWidget *w, GdkEventButton *ev, gpointer data)
{
    App *app = data;
    if (ev->button != 1 || app->bin_bytes == NULL)
        return FALSE;
    int bx, by;
    gtk_text_view_window_to_buffer_coords(GTK_TEXT_VIEW(w), GTK_TEXT_WINDOW_TEXT, (int)ev->x, (int)ev->y, &bx, &by);
    GtkTextIter it;
    gtk_text_view_get_iter_at_location(GTK_TEXT_VIEW(w), &it, bx, by);
    int i = col_to_index(gtk_text_iter_get_line_offset(&it));
    if (i >= 0)
        hex_select_byte(app, (size_t)gtk_text_iter_get_line(&it) * 16 + (size_t)i);
    return FALSE;
}

static void on_spin_changed(GtkSpinButton *spin, gpointer data)
{
    (void)spin;
    App *app = data;
    app->hex_sel = SIZE_MAX;
    refresh_byte_info(app);
    refresh_inspector(app);
    hex_highlight(app, TRUE);
}

/* Narrow windows: put the inspector under the dump instead of beside it. */
static gboolean apply_hex_orientation(gpointer data)
{
    App *app = data;
    int width = gtk_widget_get_allocated_width(app->hex_split);
    GtkOrientation want = width < 960 ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL;
    if (gtk_orientable_get_orientation(GTK_ORIENTABLE(app->hex_split)) != want) {
        gtk_orientable_set_orientation(GTK_ORIENTABLE(app->hex_split), want);
        gtk_widget_set_size_request(app->insp_panel, want == GTK_ORIENTATION_HORIZONTAL ? 320 : -1,
                                    want == GTK_ORIENTATION_HORIZONTAL ? -1 : 300);
    }
    return G_SOURCE_REMOVE;
}

static void on_hex_size(GtkWidget *w, GdkRectangle *alloc, gpointer data)
{
    App *app = data;
    GtkOrientation now = gtk_orientable_get_orientation(GTK_ORIENTABLE(app->hex_split));
    ui_set_class(w, "compact", alloc->width < 1060);
    ui_set_class(w, "wide", alloc->width >= 1210);
    gboolean narrow = alloc->width < 960;
    if ((narrow && now == GTK_ORIENTATION_HORIZONTAL) || (!narrow && now == GTK_ORIENTATION_VERTICAL))
        g_idle_add(apply_hex_orientation, app); /* never change layout inside size-allocate */
}

static GtkWidget *legend_item(const char *swatch, const char *text)
{
    GtkWidget *item = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *sw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    ui_add_class(sw, "swatch");
    ui_add_class(sw, swatch);
    gtk_widget_set_valign(sw, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(item), sw, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(item), ui_label(text, "legend-text", 0), FALSE, FALSE, 0);
    return item;
}

/* Column ruler above the dump, built with the same spacing as each line. */
static GtkWidget *hex_ruler(GtkAdjustment *hadj)
{
    GString *s = g_string_new("OFFSET    ");
    for (int i = 0; i < 16; i++) {
        g_string_append_printf(s, "%02x ", i);
        if (i == 7)
            g_string_append_c(s, ' ');
    }
    g_string_append(s, "  ASCII");
    /* Its own scroller without a scrollbar, moved by the same horizontal
     * adjustment as the dump: the ruler stays aligned and never forces a
     * minimum window width. */
    GtkWidget *scroll = gtk_scrolled_window_new(hadj, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
    ui_add_class(scroll, "hex-ruler");
    GtkWidget *l = ui_label(s->str, "mono", 0);
    gtk_widget_set_margin_start(l, 14); /* same as the text view's left margin */
    gtk_container_add(GTK_CONTAINER(scroll), l);
    g_string_free(s, TRUE);
    return scroll;
}

GtkWidget *page_hex_new(App *app)
{
    GtkWidget *open = ui_button("bt-open-symbolic", "Open file…", "secondary",
                                "Open any file; valid BTBL files get layout colors");
    g_signal_connect(open, "clicked", G_CALLBACK(on_open_any), app);
    GtkWidget *body;
    GtkWidget *page = ui_page("Hex inspector",
                              "Select a byte in the hex or ASCII view to see its bits, value and field.",
                              open, &body);
    app->hex_stack = gtk_stack_new();
    gtk_box_pack_start(GTK_BOX(body), app->hex_stack, TRUE, TRUE, 0);

    GtkWidget *open2 = ui_button("bt-open-symbolic", "Open file…", "primary", NULL);
    g_signal_connect(open2, "clicked", G_CALLBACK(on_open_any), app);
    gtk_stack_add_named(GTK_STACK(app->hex_stack),
                        ui_empty_state("bt-hex-symbolic", "No file open",
                                       "Open a .btbl file to see its header, schema and records byte by byte. "
                                       "Other files can be opened too, without layout colors.", open2),
                        "empty");

    GtkWidget *hex_content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    app->hex_split = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    g_signal_connect(app->hex_split, "size-allocate", G_CALLBACK(on_hex_size), app);

    /* ---- top: binary anatomy of the whole file ---- */
    GtkWidget *strip = ui_tile("tile-anatomy", 10);
    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    app->hex_name = ui_label("", "anatomy-name", 0);
    gtk_label_set_ellipsize(GTK_LABEL(app->hex_name), PANGO_ELLIPSIZE_MIDDLE);
    gtk_box_pack_start(GTK_BOX(head), app->hex_name, TRUE, TRUE, 0);
    app->hex_note = ui_label("", "panel-meta", 1);
    gtk_box_pack_end(GTK_BOX(head), app->hex_note, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(strip), head, FALSE, FALSE, 0);

    /* the legend wraps onto two lines when the panel is narrow */
    app->hex_legend = gtk_flow_box_new();
    ui_add_class(app->hex_legend, "hex-legend");
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(app->hex_legend), GTK_SELECTION_NONE);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(app->hex_legend), 16);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(app->hex_legend), 4);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(app->hex_legend), 5);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(app->hex_legend), 3);
    gtk_widget_set_halign(app->hex_legend, GTK_ALIGN_START); /* keep the items together */
    app->hex_bar = ui_layout_bar_new(&app->layout);
    gtk_widget_set_size_request(app->hex_bar, -1, 10);
    gtk_box_pack_start(GTK_BOX(strip), app->hex_bar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(strip), app->hex_legend, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hex_content), strip, FALSE, FALSE, 0);

    /* ---- left: the dump ---- */
    GtkWidget *dump = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    ui_add_class(dump, "panel");
    ui_add_class(dump, "hexpanel");

    app->hex_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(app->hex_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(app->hex_view), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(app->hex_view), TRUE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(app->hex_view), 14);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(app->hex_view), 8);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(app->hex_view), 8);
    gtk_text_view_set_pixels_below_lines(GTK_TEXT_VIEW(app->hex_view), 7);
    ui_add_class(app->hex_view, "hexview");
    gtk_widget_set_tooltip_text(app->hex_view, "Click a byte to select it");
    g_signal_connect(app->hex_view, "button-release-event", G_CALLBACK(on_hex_click), app);
    hex_create_tags(app);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll), app->hex_view);
    gtk_box_pack_start(GTK_BOX(dump), hex_ruler(gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(scroll))),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(dump), scroll, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(app->hex_split), dump, TRUE, TRUE, 0);

    /* ---- right: record inspector ---- */
    app->insp_panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    ui_add_class(app->insp_panel, "panel");
    gtk_widget_set_size_request(app->insp_panel, 320, -1);
    GtkWidget *ihead = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    ui_add_class(ihead, "panel-head");
    GtkWidget *it = ui_label("Record", "panel-title", 0);
    gtk_widget_set_valign(it, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(ihead), it, FALSE, FALSE, 0);
    app->hex_of = ui_label("of 0", "panel-meta", 0);
    gtk_widget_set_valign(app->hex_of, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(ihead), app->hex_of, FALSE, FALSE, 0);
    app->hex_spin = gtk_spin_button_new_with_range(1, 1, 1);
    gtk_entry_set_width_chars(GTK_ENTRY(app->hex_spin), 4);
    gtk_widget_set_tooltip_text(app->hex_spin, "Record number to inspect");
    gtk_widget_set_sensitive(app->hex_spin, FALSE);
    g_signal_connect(app->hex_spin, "value-changed", G_CALLBACK(on_spin_changed), app);
    gtk_box_pack_end(GTK_BOX(ihead), app->hex_spin, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(app->insp_panel), ihead, FALSE, FALSE, 0);

    GtkWidget *intro = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    ui_add_class(intro, "insp-intro");
    app->hex_rec_title = ui_label("", "text2", 0);
    gtk_label_set_line_wrap(GTK_LABEL(app->hex_rec_title), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(app->hex_rec_title), 40);
    gtk_box_pack_start(GTK_BOX(intro), app->hex_rec_title, FALSE, FALSE, 0);
    GtkWidget *rule = ui_label("int32: 4 bytes, least significant first. string: 2-byte length, then the "
                               "bytes, no terminating zero.", "muted", 0);
    gtk_label_set_line_wrap(GTK_LABEL(rule), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(rule), 40);
    gtk_box_pack_start(GTK_BOX(intro), rule, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(app->insp_panel), intro, FALSE, FALSE, 0);

    GtkWidget *fs = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(fs), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    app->hex_fields = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(fs), app->hex_fields);
    gtk_box_pack_start(GTK_BOX(app->insp_panel), fs, TRUE, TRUE, 0);

    GtkWidget *info = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 20);
    ui_add_class(info, "byte-info");
    GtkWidget *details = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_pack_start(GTK_BOX(info), details, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(details), ui_label("Selected byte", "section-title", 0), FALSE, FALSE, 0);
    GtkWidget *bits = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    for (int i = 0; i < 8; i++) {
        app->hex_bits[i] = ui_label("·", "bit", 0.5);
        if (i == 4)
            gtk_widget_set_margin_start(app->hex_bits[i], 5);
        gtk_box_pack_start(GTK_BOX(bits), app->hex_bits[i], FALSE, FALSE, 0);
    }
    gtk_widget_set_tooltip_text(bits, "Binary value, bit 7 to bit 0");
    gtk_box_pack_start(GTK_BOX(details), bits, FALSE, FALSE, 0);
    app->hex_byte_info = ui_label("", "mono", 0);
    gtk_label_set_line_wrap(GTK_LABEL(app->hex_byte_info), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(app->hex_byte_info), 72);
    gtk_label_set_selectable(GTK_LABEL(app->hex_byte_info), TRUE);
    gtk_box_pack_start(GTK_BOX(info), app->hex_byte_info, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(dump), info, FALSE, FALSE, 0);
    gtk_label_set_line_wrap_mode(GTK_LABEL(app->hex_byte_info), PANGO_WRAP_WORD_CHAR);
    gtk_box_pack_start(GTK_BOX(app->hex_split), app->insp_panel, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(hex_content), app->hex_split, TRUE, TRUE, 0);
    gtk_stack_add_named(GTK_STACK(app->hex_stack), hex_content, "content");
    refresh_inspector(app);
    refresh_byte_info(app);
    return page;
}
