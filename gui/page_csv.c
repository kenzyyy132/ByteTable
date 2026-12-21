/* ByteTable GUI — CSV side: Import, Schema & validation, Convert.
 * Every number shown here comes from the engine or from the real files. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"

/* ======================= state ======================= */

void csv_state_free(App *app)
{
    free(app->studio.source);
    free(app->studio.saved);
    app->studio.source = app->studio.saved = NULL;
    csv_free(&app->csv);
    bt_table_free(&app->table);
    g_free(app->csv_path);
    g_free(app->conv_out_path);
    app->csv_path = NULL;
    app->conv_out_path = NULL;
    app->csv_loaded = FALSE;
    app->table_ready = FALSE;
    app->conv_done = FALSE;
    app->conv_layout = (BtFileLayout){0};
    app->val_state = VAL_NONE;
}

static void clear_convert_result(App *app); /* Convert page, below */

/* Forget the last validation result (schema or data changed). */
static void invalidate_table(App *app)
{
    bt_table_free(&app->table);
    app->table_ready = FALSE;
}

/* ======================= Import page ======================= */

static void refresh_import(App *app)
{
    const CsvTable *csv = &app->csv;
    const CsvRow *header = &csv->rows[0];
    size_t ncols = header->count;
    size_t records = csv->row_count - 1;
    char buf[64];

    char *base = g_filename_display_basename(app->csv_path);
    gtk_label_set_text(GTK_LABEL(app->imp_name), base);
    g_free(base);
    char *disp = g_filename_display_name(app->csv_path); /* path bytes -> valid UTF-8 */
    gtk_label_set_text(GTK_LABEL(app->imp_path), disp);
    g_free(disp);
    ui_set_size(app->imp_size, app->imp_size_sub, app->csv_size);
    if (app->csv_size < 1000)
        gtk_label_set_text(GTK_LABEL(app->imp_size_sub), "");
    snprintf(buf, sizeof buf, "%zu", records);
    gtk_label_set_text(GTK_LABEL(app->imp_rows), buf);
    snprintf(buf, sizeof buf, "%zu", ncols);
    gtk_label_set_text(GTK_LABEL(app->imp_cols), buf);

    GtkListStore *store = ui_table_store(app->imp_preview, ncols, header->fields);
    char **values = g_new(char *, ncols);
    char empty[] = "";
    size_t shown = records < PREVIEW_MAX_ROWS ? records : PREVIEW_MAX_ROWS;
    for (size_t r = 1; r <= shown; r++) {
        const CsvRow *row = &csv->rows[r];
        /* rows with too few fields are shown padded; validation reports them */
        for (size_t c = 0; c < ncols; c++)
            values[c] = c < row->count ? row->fields[c] : empty;
        ui_table_add_row(store, r, ncols, values);
    }
    g_free(values);
    ui_table_attach(app->imp_preview, store);

    if (shown < records)
        snprintf(buf, sizeof buf, "First %zu of %zu records", shown, records);
    else
        snprintf(buf, sizeof buf, "All %zu record%s", records, PLURAL(records));
    gtk_label_set_text(GTK_LABEL(app->imp_note), buf);

    gtk_stack_set_visible_child_name(GTK_STACK(app->imp_stack), "loaded");
    gtk_widget_set_sensitive(app->imp_continue, TRUE);
}

void app_open_csv_dialog(App *app)
{
    char *path = ui_choose_file(app, "Open CSV file", GTK_FILE_CHOOSER_ACTION_OPEN,
                                "CSV files (*.csv)", "*.csv", NULL);
    if (path != NULL) {
        app_load_csv(app, path);
        app_show_page(app, PAGE_IMPORT);
        g_free(path);
    }
}

static void on_open_csv(GtkWidget *b, gpointer data)
{
    (void)b;
    app_open_csv_dialog(data);
}

static void on_continue(GtkWidget *b, gpointer data)
{
    (void)b;
    app_show_page(data, PAGE_SCHEMA);
}

/* One "key  text" line in a tile (shortcuts, rules). */
static GtkWidget *tile_line(const char *key, const char *text)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *k = ui_label(key, "kbd", 0);
    gtk_box_pack_start(GTK_BOX(row), k, FALSE, FALSE, 0);
    GtkWidget *t = ui_label(text, "tile-text", 0);
    gtk_label_set_ellipsize(GTK_LABEL(t), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(row), t, TRUE, TRUE, 0);
    return row;
}

static GtkWidget *tile_rule(const char *text)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *i = ui_icon("bt-check-symbolic", 14);
    ui_add_class(i, "rule-icon");
    gtk_box_pack_start(GTK_BOX(row), i, FALSE, FALSE, 0);
    GtkWidget *t = ui_label(text, "tile-text", 0);
    gtk_label_set_line_wrap(GTK_LABEL(t), TRUE);
    gtk_box_pack_start(GTK_BOX(row), t, TRUE, TRUE, 0);
    return row;
}

/* Read the current choices when returning from Schema, including manual edits. */
static void update_profile(GtkWidget *page, gpointer data)
{
    (void)page;
    App *app = data;
    ui_clear_container(app->imp_fields);
    size_t ints = 0;
    for (size_t i = 0; i < app->sch_count; i++) {
        gboolean integer = gtk_combo_box_get_active(GTK_COMBO_BOX(app->sch_combo[i])) == 0;
        GtkWidget *row = ui_column(app->csv.rows[0].fields[i], i, integer);
        gtk_box_pack_start(GTK_BOX(app->imp_fields), row, FALSE, FALSE, 0);
        ints += integer;
    }
    app->types[0] = app->sch_count - ints;
    app->types[2] = ints;
    char text[32];
    g_snprintf(text, sizeof text, "%zu", ints);
    gtk_label_set_text(GTK_LABEL(app->imp_ints), text);
    g_snprintf(text, sizeof text, "%zu", app->types[0]);
    gtk_label_set_text(GTK_LABEL(app->imp_strings), text);
    g_snprintf(text, sizeof text, "%zu", app->sch_count);
    gtk_label_set_text(GTK_LABEL(app->imp_total), text);
    gtk_widget_show_all(app->imp_fields);
    gtk_widget_queue_draw(app->imp_types);
}

static GtkWidget *profile_panel(App *app)
{
    GtkWidget *panel = ui_tile("profile", 14);
    gtk_box_pack_start(GTK_BOX(panel), ui_label("Column types", "tile-title", 0), FALSE, FALSE, 0);
    GtkWidget *summary = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    app->imp_types = ui_ring(app->types, &app->imp_total);
    gtk_box_pack_start(GTK_BOX(summary), app->imp_types, FALSE, FALSE, 0);
    GtkWidget *labels = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_valign(labels, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(labels), ui_key("int32", "sw-violet", &app->imp_ints), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(labels), ui_key("string", "sw-mint", &app->imp_strings), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(summary), labels, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(panel), summary, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(panel), ui_label("Current schema", "section-title", 0), FALSE, FALSE, 0);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    app->imp_fields = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_container_add(GTK_CONTAINER(scroll), app->imp_fields);
    gtk_box_pack_start(GTK_BOX(panel), scroll, TRUE, TRUE, 0);
    g_signal_connect(panel, "map", G_CALLBACK(update_profile), app);
    return panel;
}

GtkWidget *page_import_new(App *app)
{
    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *open = ui_button("bt-open-symbolic", "Open CSV…", "secondary", "Open a CSV file (Ctrl+O)");
    g_signal_connect(open, "clicked", G_CALLBACK(on_open_csv), app);
    gtk_box_pack_start(GTK_BOX(actions), open, FALSE, FALSE, 0);

    GtkWidget *body;
    GtkWidget *page = ui_page("Import CSV", "Preview the source data and review column types before conversion.",
                              actions, &body);
    app->imp_stack = gtk_stack_new();
    gtk_box_pack_start(GTK_BOX(body), app->imp_stack, TRUE, TRUE, 0);

    /* Drop target, format guide, requirements and shortcuts. */
    GtkWidget *eg = ui_bento();
    GtkWidget *drop = ui_tile("hero-mint", 8);
    ui_add_class(drop, "dropzone");
    gtk_widget_set_hexpand(drop, TRUE);
    gtk_widget_set_vexpand(drop, TRUE);
    GtkWidget *di = ui_icon("bt-import-symbolic", 32);
    ui_add_class(di, "hero-icon");
    gtk_widget_set_halign(di, GTK_ALIGN_START);
    GtkWidget *prompt = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(prompt), di, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(prompt), ui_label("CSV", "hero-name", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(drop), prompt, FALSE, FALSE, 0);
    GtkWidget *grow = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(drop), grow, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(drop), ui_label("Drop a CSV file here", "hero-title", 0), FALSE, FALSE, 0);
    GtkWidget *dt = ui_label("Drop a .btbl file anywhere to open it in the binary reader.",
                             "hero-text", 0);
    gtk_label_set_line_wrap(GTK_LABEL(dt), TRUE);
    gtk_box_pack_start(GTK_BOX(drop), dt, FALSE, FALSE, 0);
    GtkWidget *drow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_top(drow, 14);
    GtkWidget *browse = ui_button("bt-open-symbolic", "Browse files…", "primary", "Ctrl+O");
    g_signal_connect(browse, "clicked", G_CALLBACK(on_open_csv), app);
    gtk_box_pack_start(GTK_BOX(drow), browse, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(drow), demo_menu_button_new(app, "light", FALSE), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(drop), drow, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(eg), drop, 0, 0, 2, 1);

    static const BtFileLayout empty = {0};
    GtkWidget *format = ui_tile("profile", 12);
    gtk_box_pack_start(GTK_BOX(format), ui_label("Inside a BTBL file", "tile-title", 0), FALSE, FALSE, 0);
    GtkWidget *layers = ui_layers(&empty);
    gtk_box_pack_start(GTK_BOX(format), layers, TRUE, TRUE, 0);
    GtkWidget *about = ui_label("The header identifies the format. The schema describes each column so the reader can decode the records.", "tile-text", 0);
    gtk_label_set_line_wrap(GTK_LABEL(about), TRUE);
    gtk_box_pack_end(GTK_BOX(format), about, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(eg), format, 2, 0, 1, 1);

    GtkWidget *rules = ui_tile("rules", 13);
    gtk_box_pack_start(GTK_BOX(rules), ui_label("CSV requirements", "tile-title", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rules), tile_rule("First row holds the column names"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rules), tile_rule("Comma-separated fields with optional quotes and LF, CRLF or CR endings"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rules), tile_rule("Up to 64 MiB and 256 columns"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rules), tile_rule("Each column stores int32 or string values"), FALSE, FALSE, 0);
    gtk_widget_set_vexpand(rules, FALSE);
    gtk_grid_attach(GTK_GRID(eg), rules, 0, 1, 2, 1);

    GtkWidget *keys = ui_tile(NULL, 10);
    gtk_box_pack_start(GTK_BOX(keys), ui_label("Shortcuts", "tile-title", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("Ctrl+O", "Open a CSV file"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("Ctrl+Shift+O", "Open a .btbl file"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("Ctrl+1 … 5", "Switch page"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("F5", "Validate"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("Ctrl+Enter", "Convert"), FALSE, FALSE, 0);
    gtk_widget_set_vexpand(keys, FALSE);
    gtk_grid_attach(GTK_GRID(eg), keys, 2, 1, 1, 1);
    gtk_stack_add_named(GTK_STACK(app->imp_stack), eg, "empty");

    /* File summary, counts, preview and the chosen column types. */
    GtkWidget *lg = ui_bento();
    GtkWidget *hero = ui_tile("hero-mint", 4);
    gtk_widget_set_hexpand(hero, TRUE);
    GtkWidget *ident = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *icon = ui_icon("bt-file-symbolic", 18);
    ui_add_class(icon, "chip-icon");
    gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(ident), icon, FALSE, FALSE, 0);
    GtkWidget *names = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_widget_set_valign(names, GTK_ALIGN_CENTER);
    app->imp_name = ui_label("", "hero-name", 0);
    gtk_label_set_ellipsize(GTK_LABEL(app->imp_name), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(names), app->imp_name, FALSE, FALSE, 0);
    app->imp_path = ui_label("", "hero-path", 0);
    ui_add_class(app->imp_path, "mono");
    gtk_label_set_ellipsize(GTK_LABEL(app->imp_path), PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_selectable(GTK_LABEL(app->imp_path), TRUE);
    gtk_box_pack_start(GTK_BOX(names), app->imp_path, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ident), names, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(hero), ident, FALSE, FALSE, 0);
    GtkWidget *hgrow = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(hero), hgrow, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(hero), ui_label("Size on disk", "hero-key", 0), FALSE, FALSE, 0);
    GtkWidget *nrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    app->imp_size = ui_label("—", "hero-number", 0);
    gtk_box_pack_start(GTK_BOX(nrow), app->imp_size, FALSE, FALSE, 0);
    app->imp_size_sub = ui_label("", "hero-sub", 0);
    gtk_widget_set_valign(app->imp_size_sub, GTK_ALIGN_END);
    gtk_widget_set_margin_bottom(app->imp_size_sub, 8);
    gtk_box_pack_start(GTK_BOX(nrow), app->imp_size_sub, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hero), nrow, FALSE, FALSE, 0);
    GtkWidget *brow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_top(brow, 10);
    app->imp_continue = ui_button("bt-arrow-right-symbolic", "Continue to schema", "primary",
                                  "Choose a type for each column and validate (Ctrl+2)");
    gtk_widget_set_sensitive(app->imp_continue, FALSE);
    g_signal_connect(app->imp_continue, "clicked", G_CALLBACK(on_continue), app);
    gtk_box_pack_start(GTK_BOX(brow), app->imp_continue, FALSE, FALSE, 0);
    GtkWidget *again = ui_button("bt-open-symbolic", "Open another…", "light", "Ctrl+O");
    g_signal_connect(again, "clicked", G_CALLBACK(on_open_csv), app);
    gtk_box_pack_start(GTK_BOX(brow), again, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hero), brow, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(lg), hero, 0, 0, 6, 2);

    GtkWidget *sub;
    GtkWidget *rt = ui_tile("tile-stat", 0);
    GtkWidget *records = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_pack_start(GTK_BOX(records), ui_metric("Records", &app->imp_rows, &sub), TRUE, TRUE, 0);
    GtkWidget *rows_icon = ui_icon("bt-reader-symbolic", 18);
    gtk_widget_set_valign(rows_icon, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(records), rows_icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rt), records, TRUE, TRUE, 0);
    gtk_label_set_text(GTK_LABEL(sub), "Data rows");
    ui_add_class(rt, "tile-mint");
    gtk_grid_attach(GTK_GRID(lg), rt, 6, 0, 3, 1);
    GtkWidget *ct = ui_tile("tile-stat", 0);
    GtkWidget *columns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_pack_start(GTK_BOX(columns), ui_metric("Columns", &app->imp_cols, &sub), TRUE, TRUE, 0);
    GtkWidget *cols_icon = ui_icon("bt-schema-symbolic", 18);
    gtk_widget_set_valign(cols_icon, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(columns), cols_icon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ct), columns, TRUE, TRUE, 0);
    gtk_label_set_text(GTK_LABEL(sub), "Header fields");
    ui_add_class(ct, "tile-purple");
    gtk_grid_attach(GTK_GRID(lg), ct, 6, 1, 3, 1);
    gtk_grid_attach(GTK_GRID(lg), profile_panel(app), 9, 0, 4, 3);

    GtkWidget *extra, *pbody;
    GtkWidget *preview = ui_panel("Data preview", &extra, &pbody, FALSE);
    ui_add_class(preview, "table-panel");
    gtk_widget_set_vexpand(preview, TRUE);
    app->imp_note = ui_label("", "panel-meta", 1);
    gtk_box_pack_end(GTK_BOX(extra), app->imp_note, FALSE, FALSE, 0);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    app->imp_preview = ui_table_view();
    gtk_container_add(GTK_CONTAINER(scroll), app->imp_preview);
    gtk_box_pack_start(GTK_BOX(pbody), scroll, TRUE, TRUE, 0);
    gtk_grid_attach(GTK_GRID(lg), preview, 0, 2, 9, 1);
    gtk_stack_add_named(GTK_STACK(app->imp_stack), lg, "loaded");
    return page;
}

/* ======================= Schema & validation page ======================= */

static void set_combos_from_schema(App *app, const BtSchema *s)
{
    for (size_t c = 0; c < app->sch_count && c < s->column_count; c++)
        gtk_combo_box_set_active(GTK_COMBO_BOX(app->sch_combo[c]),
                                 s->columns[c].type == BT_TYPE_INT32 ? 0 : 1);
}

/* Build a BtSchema from the CSV header names + the type chosen in each combo. */
static int schema_from_ui(App *app, BtSchema *s, BtError *err)
{
    const CsvRow *header = &app->csv.rows[0];
    bt_schema_init(s);
    for (size_t c = 0; c < app->sch_count; c++) {
        BtType type = gtk_combo_box_get_active(GTK_COMBO_BOX(app->sch_combo[c])) == 0
                          ? BT_TYPE_INT32 : BT_TYPE_STRING;
        size_t name_len; /* the same trimmed name as bt_suggest_schema */
        const char *name = bt_trim_span(header->fields[c], &name_len);
        if (bt_schema_add_column(s, name, name_len, type, err) < 0)
            return -1;
    }
    return 0;
}

static void set_verdict(App *app, MsgKind kind, const char *title, const char *text)
{
    static const char *classes[] = {"verdict-info", "verdict-ok", "verdict-error"};
    static const char *icons[] = {"bt-info-symbolic", "bt-check-symbolic", "bt-error-symbolic"};
    for (int i = 0; i < 3; i++)
        ui_set_class(app->val_verdict, classes[i], i == (int)kind);
    gtk_image_set_from_icon_name(GTK_IMAGE(app->val_icon), icons[kind], GTK_ICON_SIZE_BUTTON);
    gtk_label_set_text(GTK_LABEL(app->val_title), title);
    gtk_widget_set_visible(app->sch_next, kind == MSG_OK);
    char *safe = g_utf8_make_valid(text, -1); /* text may quote non-UTF-8 CSV bytes */
    gtk_label_set_text(GTK_LABEL(app->val_text), safe);
    g_free(safe);
}

/* State of one column in the "Check" column of the editor. */
typedef enum { CHECK_UNKNOWN, CHECK_OK, CHECK_BAD } ColumnCheck;

/* The "Check" column of the editor: how many listed problems each column has.
 * After a failed validation a column without listed problems is shown as "Valid"
 * only if its values were really checked:
 *   - the schema could be built (otherwise no value was looked at),
 *   - every problem is listed (the list keeps the first BT_MAX_REPORTED_ERRORS),
 *   - every problem belongs to one column (a row with the wrong number of
 *     fields has column -1 and its values are skipped).
 * Otherwise the column shows "—" (unknown). */
static void refresh_column_checks(App *app)
{
    size_t counts[BT_MAX_COLUMNS] = {0}; /* sch_count <= BT_MAX_COLUMNS (app_load_csv) */
    gboolean all_placed = TRUE;
    for (size_t i = 0; i < app->errors.count; i++) {
        long col = app->errors.items[i].column;
        if (col >= 0 && (size_t)col < app->sch_count)
            counts[col]++;
        else
            all_placed = FALSE;
    }
    gboolean others_checked = app->val_state == VAL_FAIL && app->val_values_checked &&
                              app->errors.total == app->errors.count && all_placed;
    size_t n_ok = 0, n_bad = 0;
    for (size_t c = 0; c < app->sch_count; c++) {
        char buf[48];
        ColumnCheck state = CHECK_UNKNOWN;
        if (app->val_state == VAL_OK) {
            state = CHECK_OK;
        } else if (app->val_state == VAL_FAIL && counts[c] > 0) {
            state = CHECK_BAD;
        } else if (others_checked) {
            state = CHECK_OK;
        }
        if (state == CHECK_OK)
            snprintf(buf, sizeof buf, "Valid");
        else if (state == CHECK_BAD)
            snprintf(buf, sizeof buf, "%zu issue%s", counts[c], counts[c] == 1 ? "" : "s");
        else
            snprintf(buf, sizeof buf, "—");
        gtk_label_set_text(GTK_LABEL(app->sch_check[c]), buf);
        ui_set_class(app->sch_check[c], "ok", state == CHECK_OK);
        ui_set_class(app->sch_combo[c], "integer", gtk_combo_box_get_active(GTK_COMBO_BOX(app->sch_combo[c])) == 0);
        ui_set_class(app->sch_check[c], "bad", state == CHECK_BAD);
        ui_set_class(app->sch_row[c], "has-error", state == CHECK_BAD);
        n_ok += state == CHECK_OK;
        n_bad += state == CHECK_BAD;
    }
    app->checks[0] = n_ok;
    app->checks[1] = n_bad;
    app->checks[2] = app->sch_count - n_ok - n_bad;
    char n[24];
    g_snprintf(n, sizeof n, "%zu", app->sch_count);
    gtk_label_set_text(GTK_LABEL(app->sch_total), n);
    g_snprintf(n, sizeof n, "%zu", app->checks[2]);
    gtk_label_set_text(GTK_LABEL(app->sch_unknown), n);
    gtk_widget_queue_draw(app->sch_ring);
    if (app->val_state == VAL_NONE || app->sch_count == 0) {
        gtk_label_set_text(GTK_LABEL(app->sch_ok_n), "—");
        gtk_label_set_text(GTK_LABEL(app->sch_bad_n), "—");
    } else {
        snprintf(n, sizeof n, "%zu", n_ok);
        gtk_label_set_text(GTK_LABEL(app->sch_ok_n), n);
        snprintf(n, sizeof n, "%zu", n_bad);
        gtk_label_set_text(GTK_LABEL(app->sch_bad_n), n);
    }
}

static void show_errors(App *app)
{
    ui_clear_container(app->val_list);
    for (size_t i = 0; i < app->errors.count; i++) {
        const BtError *e = &app->errors.items[i];
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        GtkWidget *tags = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        char where[32];
        if (e->line > 0)
            snprintf(where, sizeof where, "Line %zu", e->line);
        else
            snprintf(where, sizeof where, "File");
        GtkWidget *loc = ui_label(where, "tag", 0);
        ui_add_class(loc, "tag-loc");
        gtk_box_pack_start(GTK_BOX(tags), loc, FALSE, FALSE, 0);
        if (e->column >= 0 && (size_t)e->column < app->sch_count) {
            char *name = g_utf8_make_valid(app->csv.rows[0].fields[e->column], -1);
            GtkWidget *col = ui_label(name, "tag", 0);
            ui_add_class(col, "tag-col");
            gtk_label_set_ellipsize(GTK_LABEL(col), PANGO_ELLIPSIZE_END);
            gtk_box_pack_start(GTK_BOX(tags), col, FALSE, FALSE, 0);
            g_free(name);
        }
        gtk_box_pack_start(GTK_BOX(row), tags, FALSE, FALSE, 0);
        char *safe = g_utf8_make_valid(e->message, -1);
        GtkWidget *msg = ui_label(safe, "error-msg", 0);
        g_free(safe);
        gtk_label_set_line_wrap(GTK_LABEL(msg), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(msg), 40);
        gtk_box_pack_start(GTK_BOX(row), msg, FALSE, FALSE, 0);

        gtk_list_box_insert(GTK_LIST_BOX(app->val_list), row, -1);
        GtkWidget *lrow = gtk_widget_get_parent(row);
        ui_add_class(lrow, "error-row");
        g_object_set_data(G_OBJECT(lrow), "column", GINT_TO_POINTER((int)e->column));
        if (e->column >= 0)
            gtk_widget_set_tooltip_text(lrow, "Click to jump to this column");
    }
    char buf[48];
    snprintf(buf, sizeof buf, "%zu problem%s", app->errors.total, app->errors.total == 1 ? "" : "s");
    gtk_label_set_text(GTK_LABEL(app->val_count), buf);
    gtk_widget_show_all(app->val_list);
}

/* Clicking a problem moves keyboard focus to the type of its column. */
static void on_error_activated(GtkListBox *list, GtkListBoxRow *row, gpointer data)
{
    (void)list;
    App *app = data;
    int col = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "column"));
    if (col >= 0 && (size_t)col < app->sch_count)
        gtk_widget_grab_focus(app->sch_combo[col]);
}

/* Validate the loaded CSV with the schema from the UI. Returns TRUE if valid. */
static gboolean app_validate(App *app)
{
    char title[96], text[320];
    if (!app->csv_loaded) {
        app_status(app, MSG_ERROR, "Load a CSV file first.");
        return FALSE;
    }
    invalidate_table(app);
    bt_error_list_clear(&app->errors);
    app->val_values_checked = FALSE;

    BtSchema schema;
    BtError err;
    if (schema_from_ui(app, &schema, &err) < 0) {
        bt_error_list_add(&app->errors, &err);
        app->val_state = VAL_FAIL;
        show_errors(app);
        refresh_column_checks(app);
        set_verdict(app, MSG_ERROR, "The schema cannot be used", err.message);
        app_status(app, MSG_ERROR, "Invalid schema: %s", err.message);
        app_refresh_meta(app);
        return FALSE;
    }

    int rc = bt_validate_csv(&app->csv, &schema, &app->table, &app->errors);
    app->val_state = rc == 0 ? VAL_OK : VAL_FAIL;
    app->val_values_checked = TRUE;
    show_errors(app);
    refresh_column_checks(app);
    if (rc == 0) {
        app->table_ready = TRUE;
        snprintf(title, sizeof title, "%zu valid record%s", app->table.row_count, PLURAL(app->table.row_count));
        snprintf(text, sizeof text, "Every value matches its column type (%zu columns). You can convert now.",
                 schema.column_count);
        set_verdict(app, MSG_OK, title, text);
        app_status(app, MSG_OK, "Validation passed: %zu record%s.", app->table.row_count,
                   PLURAL(app->table.row_count));
    } else {
        snprintf(title, sizeof title, "%zu problem%s found", app->errors.total, app->errors.total == 1 ? "" : "s");
        if (app->errors.total > app->errors.count)
            snprintf(text, sizeof text, "The first %zu are listed. Fix the CSV or change a column type, then "
                     "validate again.", app->errors.count);
        else
            snprintf(text, sizeof text, "Fix the CSV or change a column type, then validate again. "
                     "Click a problem to jump to its column.");
        set_verdict(app, MSG_ERROR, title, text);
        app_status(app, MSG_ERROR, "Validation failed: %zu problem%s.", app->errors.total, PLURAL(app->errors.total));
    }
    app_refresh_meta(app);
    return rc == 0;
}

static void on_explain(GtkWidget *button, gpointer data)
{
    (void)button;
    App *app = data;
    if (!app->csv_loaded) {
        app_show_page(app, PAGE_IMPORT);
        app_status(app, MSG_INFO, "Choose a CSV to start the walkthrough.");
        return;
    }
    if (!app->table_ready)
        app_validate(app);
    studio_start(app);
}

static void on_validate(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    if (!app_validate(app) && app->conv_done)
        clear_convert_result(app);
}

static void on_schema_changed(GtkComboBox *combo, gpointer data)
{
    ui_set_class(GTK_WIDGET(combo), "integer", gtk_combo_box_get_active(combo) == 0);
    App *app = data;
    if (app->val_state == VAL_NONE)
        return;
    invalidate_table(app);
    app->val_state = VAL_NONE;
    bt_error_list_clear(&app->errors);
    show_errors(app);
    refresh_column_checks(app);
    set_verdict(app, MSG_INFO, "Not validated", "The schema changed. Press Validate to check every record again.");
    if (app->conv_done) /* a file written with the old types is no longer the result */
        ui_notice_set(app->conv_banner, MSG_INFO, "The schema changed. Convert again to write a new file.");
    clear_convert_result(app);
    app_refresh_meta(app);
}

/* Set the type combos from a schema text such as "id:int32,name:string".
 * The names must match the CSV header (used by the demo datasets). */
gboolean app_apply_schema_text(App *app, const char *text)
{
    BtSchema s;
    BtError err;
    if (!app->csv_loaded || bt_schema_parse(text, &s, &err) < 0 || s.column_count != app->sch_count)
        return FALSE;
    for (size_t c = 0; c < s.column_count; c++)
        if (strcmp(s.columns[c].name, app->csv.rows[0].fields[c]) != 0)
            return FALSE;
    set_combos_from_schema(app, &s);
    set_verdict(app, MSG_INFO, "Not validated", "The documented schema of this demo file is applied. "
                "Press Validate (F5) to check every record.");
    return TRUE;
}

static void on_suggest(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    BtSchema s;
    BtError err;
    if (!app->csv_loaded) {
        app_status(app, MSG_ERROR, "Load a CSV file first.");
        return;
    }
    if (bt_suggest_schema(&app->csv, &s, &err) < 0) {
        app_status(app, MSG_ERROR, "Cannot suggest a schema: %s", err.message);
        return;
    }
    set_combos_from_schema(app, &s);
    app_status(app, MSG_INFO, "Types suggested: int32 where every value is a whole number, otherwise string.");
}

/* One fixed-width cell of the column editor (header and rows use the same widths). */
static GtkWidget *cell(GtkWidget *row, const char *text, const char *cls, int width, gboolean expand)
{
    GtkWidget *l = ui_label(text, cls, 0);
    gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END);
    if (width > 0)
        gtk_widget_set_size_request(l, width, -1);
    gtk_box_pack_start(GTK_BOX(row), l, expand, expand, 0);
    return l;
}

enum { W_POS = 24, W_NAME = 120, W_TYPE = 100, W_CHECK = 70 };

static void rebuild_schema(App *app)
{
    const CsvRow *header = &app->csv.rows[0];
    ui_clear_container(app->sch_list);
    app->sch_count = header->count;

    for (size_t c = 0; c < header->count; c++) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        char text[48];
        snprintf(text, sizeof text, "%zu", c + 1);
        GtkWidget *pos = cell(row, text, "col-pos", W_POS, FALSE);
        ui_add_class(pos, "mono");

        char *name = g_utf8_make_valid(header->fields[c], -1);
        GtkWidget *name_l = cell(row, name, "col-name", W_NAME, FALSE);
        gtk_widget_set_tooltip_text(name_l, name);
        g_free(name);

        const char *first = (app->csv.row_count > 1 && c < app->csv.rows[1].count) ? app->csv.rows[1].fields[c] : "";
        char *sample = g_utf8_make_valid(first, -1);
        GtkWidget *sample_l = cell(row, sample, "col-sample", 40, TRUE);
        ui_add_class(sample_l, "mono");
        g_free(sample);

        GtkWidget *combo = gtk_combo_box_text_new();
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "int32");
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "string");
        gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 1);
        gtk_widget_set_size_request(combo, W_TYPE, -1);
        gtk_widget_set_valign(combo, GTK_ALIGN_CENTER);
        gtk_widget_set_tooltip_text(combo, "int32: whole numbers from -2147483648 to 2147483647 (4 bytes).\n"
                                           "string: any text up to 65535 bytes (2-byte length + bytes).");
        g_signal_connect(combo, "changed", G_CALLBACK(on_schema_changed), app);
        gtk_box_pack_start(GTK_BOX(row), combo, FALSE, FALSE, 0);
        app->sch_combo[c] = combo;
        app->sch_check[c] = cell(row, "—", "col-check", W_CHECK, FALSE);

        gtk_list_box_insert(GTK_LIST_BOX(app->sch_list), row, -1);
        app->sch_row[c] = gtk_widget_get_parent(row);
        ui_add_class(app->sch_row[c], "schema-row");
    }
    gtk_widget_show_all(app->sch_list);

    char meta[64];
    snprintf(meta, sizeof meta, "%zu column%s", header->count, PLURAL(header->count));
    gtk_label_set_text(GTK_LABEL(app->sch_meta), meta);

    app->val_state = VAL_NONE;
    bt_error_list_clear(&app->errors);
    show_errors(app);

    BtSchema s;
    BtError err;
    if (bt_suggest_schema(&app->csv, &s, &err) == 0) {
        set_combos_from_schema(app, &s);
        set_verdict(app, MSG_INFO, "Not validated",
                    "Types were suggested from the data. Review them, then press Validate (F5).");
    } else {
        set_verdict(app, MSG_ERROR, "The header cannot be used as a schema", err.message);
    }
    refresh_column_checks(app);
}

static void on_go_import(GtkWidget *b, gpointer data)
{
    (void)b;
    app_show_page(data, PAGE_IMPORT);
}

static void on_go_convert(GtkWidget *button, gpointer data)
{
    (void)button;
    app_show_page(data, PAGE_CONVERT);
}

GtkWidget *page_schema_new(App *app)
{
    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    app->btn_suggest = ui_button("bt-suggest-symbolic", "Suggest types", "secondary",
                                 "int32 where every value is a whole number, otherwise string");
    app->btn_validate = ui_button("bt-check-symbolic", "Validate", "primary", "Check every record against the schema (F5)");
    g_signal_connect(app->btn_suggest, "clicked", G_CALLBACK(on_suggest), app);
    g_signal_connect(app->btn_validate, "clicked", G_CALLBACK(on_validate), app); /* F5: main.c */
    gtk_box_pack_start(GTK_BOX(actions), app->btn_suggest, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(actions), app->btn_validate, FALSE, FALSE, 0);

    GtkWidget *body;
    GtkWidget *page = ui_page("Schema & validation", "Choose a type for each column, then check every record.",
                              actions, &body);
    GtkWidget *split = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_box_pack_start(GTK_BOX(body), split, TRUE, TRUE, 0);

    /* left: compact column editor */
    GtkWidget *extra, *lbody;
    GtkWidget *left = ui_panel("Column editor", &extra, &lbody, FALSE);
    gtk_box_set_spacing(GTK_BOX(lbody), 0);
    app->sch_meta = ui_label("", "panel-meta", 1);
    gtk_box_pack_end(GTK_BOX(extra), app->sch_meta, FALSE, FALSE, 0);
    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    ui_add_class(head, "grid-head");
    cell(head, "#", NULL, W_POS, FALSE);
    cell(head, "Column", NULL, W_NAME, FALSE);
    cell(head, "First value", NULL, 40, TRUE);
    cell(head, "Type", NULL, W_TYPE, FALSE);
    cell(head, "Check", NULL, W_CHECK, FALSE);
    gtk_box_pack_start(GTK_BOX(lbody), head, FALSE, FALSE, 0);
    GtkWidget *ls = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(ls), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    app->sch_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(app->sch_list), GTK_SELECTION_NONE);
    GtkWidget *go = ui_button("bt-import-symbolic", "Go to Import", "secondary", "Ctrl+1");
    g_signal_connect(go, "clicked", G_CALLBACK(on_go_import), app);
    GtkWidget *placeholder = ui_empty_state("bt-schema-symbolic", "No CSV loaded",
                                            "The header row of a CSV file becomes this column list.", go);
    gtk_widget_show_all(placeholder);
    gtk_list_box_set_placeholder(GTK_LIST_BOX(app->sch_list), placeholder);
    gtk_container_add(GTK_CONTAINER(ls), app->sch_list);
    /* keyboard focus on a type box scrolls it into view */
    gtk_container_set_focus_vadjustment(GTK_CONTAINER(app->sch_list),
                                        gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(ls)));
    gtk_box_pack_start(GTK_BOX(lbody), ls, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(split), left, TRUE, TRUE, 0);

    /* Right side: column checks and problem list. The verdict sits below the editor. */
    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_size_request(right, 352, -1);
    GtkWidget *counts = ui_tile("profile", 10);
    gtk_box_pack_start(GTK_BOX(counts), ui_label("Column checks", "tile-title", 0), FALSE, FALSE, 0);
    GtkWidget *chart = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 20);
    app->sch_ring = ui_ring(app->checks, &app->sch_total);
    gtk_box_pack_start(GTK_BOX(chart), app->sch_ring, FALSE, FALSE, 0);
    GtkWidget *labels = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_valign(labels, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(labels), ui_key("Valid", "sw-mint", &app->sch_ok_n), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(labels), ui_key("With issues", "sw-peach", &app->sch_bad_n), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(labels), ui_key("Unchecked", "sw-violet", &app->sch_unknown), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(chart), labels, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(counts), chart, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(right), counts, FALSE, FALSE, 0);

    app->val_verdict = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    ui_add_class(app->val_verdict, "tile");
    ui_add_class(app->val_verdict, "verdict");
    app->val_icon = ui_icon("bt-info-symbolic", 20);
    gtk_widget_set_valign(app->val_icon, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(app->val_verdict), app->val_icon, FALSE, FALSE, 0);
    GtkWidget *vt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    app->val_title = ui_label("", "verdict-title", 0);
    gtk_label_set_line_wrap(GTK_LABEL(app->val_title), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(app->val_title), 36);
    app->val_text = ui_label("", "verdict-text", 0);
    gtk_label_set_line_wrap(GTK_LABEL(app->val_text), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(app->val_text), PANGO_WRAP_WORD_CHAR);
    gtk_box_pack_start(GTK_BOX(vt), app->val_title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vt), app->val_text, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(app->val_verdict), vt, TRUE, TRUE, 0);
    app->sch_next = ui_button("bt-arrow-right-symbolic", "Continue", "primary", "Go to Convert (Ctrl+3)");
    gtk_widget_set_valign(app->sch_next, GTK_ALIGN_CENTER);
    gtk_widget_show_all(app->sch_next);
    gtk_widget_set_no_show_all(app->sch_next, TRUE);
    g_signal_connect(app->sch_next, "clicked", G_CALLBACK(on_go_convert), app);
    gtk_box_pack_end(GTK_BOX(app->val_verdict), app->sch_next, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left), app->val_verdict, FALSE, FALSE, 0);

    GtkWidget *rbody;
    GtkWidget *probs = ui_panel("Problems", &extra, &rbody, FALSE);
    gtk_box_set_spacing(GTK_BOX(rbody), 0);
    app->val_count = ui_label("", "panel-meta", 1);
    gtk_box_pack_end(GTK_BOX(extra), app->val_count, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), probs, TRUE, TRUE, 0);

    GtkWidget *rs = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(rs), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    app->val_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(app->val_list), GTK_SELECTION_NONE);
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(app->val_list), TRUE);
    g_signal_connect(app->val_list, "row-activated", G_CALLBACK(on_error_activated), app);
    GtkWidget *none = ui_label("No problems to show", "muted", 0.5);
    gtk_widget_set_margin_top(none, 24);
    gtk_widget_show(none);
    gtk_list_box_set_placeholder(GTK_LIST_BOX(app->val_list), none);
    gtk_container_add(GTK_CONTAINER(rs), app->val_list);
    gtk_box_pack_start(GTK_BOX(rbody), rs, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(split), right, FALSE, FALSE, 0);

    gtk_label_set_text(GTK_LABEL(app->sch_ok_n), "—");
    gtk_label_set_text(GTK_LABEL(app->sch_bad_n), "—");
    set_verdict(app, MSG_INFO, "Nothing to validate yet", "Load a CSV file on the Import page first.");
    show_errors(app);
    return page;
}

/* ======================= Convert page ======================= */

static void set_step(App *app, int i, const char *state, const char *sub)
{
    ui_set_class(app->step_box[i], "done", g_strcmp0(state, "done") == 0);
    ui_set_class(app->step_box[i], "failed", g_strcmp0(state, "failed") == 0);
    char *safe = g_utf8_make_valid(sub, -1);
    gtk_label_set_text(GTK_LABEL(app->step_sub[i]), safe);
    gtk_widget_set_tooltip_text(app->step_sub[i], safe);
    g_free(safe);
    if (i > 0)
        ui_set_class(app->step_link[i - 1], "done", g_strcmp0(state, "done") == 0);
}

/* CSV → Validate → Encode → BTBL, each step from the real state. */
void convert_refresh_steps(App *app)
{
    char buf[200];
    if (!app->csv_loaded) {
        set_step(app, STEP_SOURCE, NULL, "No CSV loaded");
        set_step(app, STEP_VALIDATE, NULL, "Waiting for a CSV");
        set_step(app, STEP_ENCODE, NULL, "Waiting");
        set_step(app, STEP_FILE, NULL, "Not written");
        return;
    }
    char *base = g_filename_display_basename(app->csv_path);
    char *size = ui_size_text(app->csv_size);
    snprintf(buf, sizeof buf, "%s, %s", base, size);
    set_step(app, STEP_SOURCE, "done", buf);
    g_free(base);
    g_free(size);

    if (app->val_state == VAL_OK) {
        snprintf(buf, sizeof buf, "%zu record%s valid", app->table.row_count, PLURAL(app->table.row_count));
        set_step(app, STEP_VALIDATE, "done", buf);
    } else if (app->val_state == VAL_FAIL) {
        snprintf(buf, sizeof buf, "%zu problem%s", app->errors.total, app->errors.total == 1 ? "" : "s");
        set_step(app, STEP_VALIDATE, "failed", buf);
    } else {
        set_step(app, STEP_VALIDATE, NULL, "Runs when you convert");
    }

    if (app->conv_done) {
        /* short text: the exact byte counts are in the "Size on disk" panel below */
        char *rec = ui_size_text(app->conv_layout.records_size);
        size = ui_size_text(app->conv_bin_size);
        snprintf(buf, sizeof buf, "records %s, file %s", rec, size);
        g_free(rec);
        g_free(size);
        set_step(app, STEP_ENCODE, "done", buf);
        base = g_filename_display_basename(app->conv_out_path);
        snprintf(buf, sizeof buf, "%s, read back OK", base);
        g_free(base);
        set_step(app, STEP_FILE, "done", buf);
    } else {
        set_step(app, STEP_ENCODE, NULL, app->val_state == VAL_FAIL ? "Blocked by problems" : "Little-endian records");
        set_step(app, STEP_FILE, NULL, "Not written yet");
    }
}

/* Size comparison of the REAL files measured on disk after the last conversion. */
static void draw_text(GtkWidget *w, cairo_t *cr, double x, double y, const char *text, const GdkRGBA *c)
{
    PangoLayout *pl = gtk_widget_create_pango_layout(w, text);
    int width;
    pango_layout_get_pixel_size(pl, &width, NULL);
    gdk_cairo_set_source_rgba(cr, c);
    cairo_move_to(cr, x - width / 2, y);
    pango_cairo_show_layout(cr, pl);
    g_object_unref(pl);
}

static gboolean on_chart_draw(GtkWidget *w, cairo_t *cr, gpointer data)
{
    App *app = data;
    double width = gtk_widget_get_allocated_width(w);
    double baseline = gtk_widget_get_allocated_height(w) - 24;
    const char *labels[] = {"CSV", "BTBL", "Header", "Schema", "Records"};
    const char *colors[] = {"bt_lavender", "bt_accent", "region_header", "region_schema", "region_records"};
    const BtFileLayout *layout = &app->conv_layout;
    size_t sizes[] = {app->csv_size, layout->file_size, layout->header_size, layout->schema_size, layout->records_size};
    double scale = MAX(sizes[0], sizes[1]);
    double slot = width / 5.5;
    GdkRGBA text;
    ui_color(w, "bt_text2", &text);
    /* File totals on the left, BTBL regions on the right. Zero bytes
     * get no bar, and no previous result survives a failed conversion. */
    cairo_set_source_rgba(cr, 1, 1, 1, .12);
    cairo_set_line_width(cr, 1);
    cairo_move_to(cr, 2.25 * slot, 10);
    cairo_line_to(cr, 2.25 * slot, baseline);
    cairo_stroke(cr);
    for (int i = 0; i < 5; i++) {
        double x = slot * (i + (i < 2 ? .5 : 1.0));
        double bar = MIN(84, slot * .68);
        double height = scale ? (baseline - 25) * sizes[i] / scale : 0;
        double y = baseline - height;
        GdkRGBA color;
        ui_color(w, colors[i], &color);
        draw_text(w, cr, x, baseline + 4, labels[i], &text);
        if (i > 0 && !app->conv_done)
            continue;
        if (height > 0) {
            cairo_pattern_t *fill = cairo_pattern_create_linear(x, y, x, baseline);
            cairo_pattern_add_color_stop_rgb(fill, 0, color.red, color.green, color.blue);
            cairo_pattern_add_color_stop_rgba(fill, 1, color.red, color.green, color.blue, .38);
            ui_rounded_rect(cr, x - bar / 2, y, bar, height, 10);
            cairo_set_source(cr, fill);
            cairo_fill(cr);
            cairo_pattern_destroy(fill);
        }
        char *value = ui_size_text(sizes[i]);
        draw_text(w, cr, x, y - 21, value, &color);
        g_free(value);
    }
    return FALSE;
}

/* Forget the shown conversion result: sizes, summary, chart, "done" steps and
 * "Open in Binary reader". Called when a CSV is loaded, when a column type
 * changes and at the start of every convert attempt, so the page never shows
 * an earlier file as the current result. The caller refreshes the steps
 * (app_refresh_meta). */
static void clear_convert_result(App *app)
{
    app->conv_done = FALSE;
    app->conv_layout = (BtFileLayout){0};
    g_free(app->conv_out_path);
    app->conv_out_path = NULL;
    studio_reset(app);
    ui_set_size(app->conv_m_csv, app->conv_m_csv_sub, app->csv_size);
    if (app->csv_size < 1000)
        gtk_label_set_text(GTK_LABEL(app->conv_m_csv_sub), "Original file");
    gtk_label_set_text(GTK_LABEL(app->conv_m_bin), "—");
    gtk_label_set_text(GTK_LABEL(app->conv_m_bin_sub), "not written yet");
    gtk_label_set_text(GTK_LABEL(app->conv_m_diff), "—");
    gtk_label_set_text(GTK_LABEL(app->conv_m_diff_sub), " ");
    ui_set_class(app->conv_m_diff, "up", FALSE);
    ui_set_class(app->conv_m_diff, "down", FALSE);
    gtk_label_set_text(GTK_LABEL(app->conv_m_shape), "—");
    gtk_label_set_text(GTK_LABEL(app->conv_summary), "Convert to compare file sizes and see how many bytes each BTBL region uses.");
    gtk_widget_set_sensitive(app->conv_open_btn, FALSE);
    gtk_widget_queue_draw(app->conv_chart);
    gtk_widget_queue_draw(app->conv_layers);
}

/* A new CSV was loaded: suggest an output name next to it and clear the result. */
static void reset_convert(App *app)
{
    char *out;
    if (g_str_has_suffix(app->csv_path, ".csv"))
        out = g_strdup_printf("%.*s.btbl", (int)(strlen(app->csv_path) - 4), app->csv_path);
    else
        out = g_strdup_printf("%s.btbl", app->csv_path);
    char *disp = g_filename_display_name(out); /* an entry holds UTF-8 text */
    gtk_entry_set_text(GTK_ENTRY(app->conv_entry), disp);
    g_free(disp);
    g_free(out);

    clear_convert_result(app);
    ui_notice_set(app->conv_banner, MSG_INFO,
                  "Validation runs automatically before anything is written.");
}

static void destination_changed(GtkEntry *entry, gpointer data)
{
    (void)entry;
    App *app = data;
    if (app->conv_done) {
        clear_convert_result(app);
        ui_notice_set(app->conv_banner, MSG_INFO, "Destination changed. Convert to save here.");
        app_refresh_meta(app);
    }
}

static void on_browse_output(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    const char *current = gtk_entry_get_text(GTK_ENTRY(app->conv_entry));
    char *path = ui_choose_file(app, "Save binary table", GTK_FILE_CHOOSER_ACTION_SAVE,
                                "ByteTable files (*.btbl)", "*.btbl",
                                current[0] != '\0' ? current : NULL);
    if (path != NULL) {
        char *disp = g_filename_display_name(path);
        gtk_entry_set_text(GTK_ENTRY(app->conv_entry), disp);
        g_free(disp);
        g_free(path);
    }
}

static void show_convert_result(App *app, size_t written);

static void on_convert(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    char msg[512];
    BtError err;

    if (!app->csv_loaded) {
        ui_notice_set(app->conv_banner, MSG_ERROR, "Load a CSV file first (Import CSV).");
        app_status(app, MSG_ERROR, "Load a CSV file first (Import CSV).");
        return;
    }
    /* a new attempt: the result of an earlier one is no longer shown */
    clear_convert_result(app);
    app_refresh_meta(app);

    /* entry text (UTF-8) -> file name bytes; the same bytes on a UTF-8 system */
    const char *text = gtk_entry_get_text(GTK_ENTRY(app->conv_entry));
    char *out = g_filename_from_utf8(text, -1, NULL, NULL, NULL);
    if (out == NULL)
        out = g_strdup(text);
    if (out[0] == '\0') {
        g_free(out);
        ui_notice_set(app->conv_banner, MSG_ERROR, "Choose an output file first.");
        return;
    }
    if (g_strcmp0(out, app->csv_path) == 0 || bt_same_file(out, app->csv_path)) {
        g_free(out);
        ui_notice_set(app->conv_banner, MSG_ERROR, "The output file must not be the input CSV.");
        return;
    }
    if (!app->table_ready && !app_validate(app)) {
        g_free(out);
        snprintf(msg, sizeof msg, "Not converted: validation found %zu problem(s). "
                 "See Schema & validation. No file was written.", app->errors.total);
        ui_notice_set(app->conv_banner, MSG_ERROR, msg);
        return;
    }

    size_t written;
    if (btbl_save(&app->table, out, &written, &err) < 0) {
        snprintf(msg, sizeof msg, "Write failed: %s. Any existing file was left unchanged.", err.message);
        ui_notice_set(app->conv_banner, MSG_ERROR, msg);
        app_status(app, MSG_ERROR, "%s", msg);
        g_free(out);
        return;
    }

    /* Verify: measure the real file and decode it again from disk. */
    size_t disk_size;
    BtTable check;
    BtFileLayout layout;
    uint8_t *bytes = NULL;
    if (bt_read_file(out, BT_MAX_FILE_SIZE, &bytes, &disk_size, &err) < 0 ||
        btbl_decode(bytes, disk_size, &check, &layout, &err) < 0) {
        free(bytes);
        snprintf(msg, sizeof msg, "File written, but reading it back failed: %s", err.message);
        ui_notice_set(app->conv_banner, MSG_ERROR, msg);
        app_status(app, MSG_ERROR, "%s", msg);
        g_free(out);
        return;
    }
    gboolean match = written == disk_size && bt_table_equal(&app->table, &check);
    bt_table_free(&check);
    if (!match) {
        free(bytes);
        g_free(out);
        ui_notice_set(app->conv_banner, MSG_ERROR, "Saved file differs in size, schema or values. Verification failed.");
        app_status(app, MSG_ERROR, "Verification failed. Check the saved file.");
        return;
    }
    app->studio.saved = bytes; /* independent of any file opened in Reader */

    app->conv_done = TRUE;
    app->conv_csv_size = app->csv_size;
    app->conv_bin_size = disk_size;
    app->conv_layout = layout;
    app->conv_out_path = out; /* the app now owns the string (cleared above) */

    /* The Reader and Hex pages show this same file: load its new bytes, otherwise
     * they keep showing what was there before the rename replaced it. */
    if (app->bin_path != NULL && (g_strcmp0(app->bin_path, out) == 0 || bt_same_file(app->bin_path, out)))
        app_open_binary(app, out);
    show_convert_result(app, written);
}

/* Fill the Convert page from the successful conversion stored in app->conv_*. */
static void show_convert_result(App *app, size_t written)
{
    char msg[512];
    size_t disk_size = app->conv_bin_size;
    const char *out = app->conv_out_path;

    ui_set_size(app->conv_m_csv, app->conv_m_csv_sub, app->csv_size);
    ui_set_size(app->conv_m_bin, app->conv_m_bin_sub, disk_size);
    long long diff = (long long)disk_size - (long long)app->csv_size;
    char buf[96];
    snprintf(buf, sizeof buf, "%+lld B", diff);
    gtk_label_set_text(GTK_LABEL(app->conv_m_diff), buf);
    ui_set_class(app->conv_m_diff, "up", diff > 0);
    ui_set_class(app->conv_m_diff, "down", diff < 0);
    double change = app->csv_size > 0 ? 100.0 * (double)diff / (double)app->csv_size : 0.0;
    if (diff > 0)
        snprintf(buf, sizeof buf, "BTBL is %.1f%% larger", change);
    else if (diff < 0)
        snprintf(buf, sizeof buf, "BTBL is %.1f%% smaller", -change);
    else
        snprintf(buf, sizeof buf, "same size");
    gtk_label_set_text(GTK_LABEL(app->conv_m_diff_sub), buf);
    if (app->csv_size < 1000)
        gtk_label_set_text(GTK_LABEL(app->conv_m_csv_sub), "Original file");
    if (disk_size < 1000)
        gtk_label_set_text(GTK_LABEL(app->conv_m_bin_sub), "Saved file");
    snprintf(buf, sizeof buf, "%zu record%s × %zu column%s", app->table.row_count, PLURAL(app->table.row_count),
             app->table.schema.column_count, PLURAL(app->table.schema.column_count));
    gtk_label_set_text(GTK_LABEL(app->conv_m_shape), buf);

    /* Honest explanation: binary is not compression, it can be larger. */
    double pct = app->csv_size > 0 ? 100.0 * (double)disk_size / (double)app->csv_size : 0.0;
    if (diff > 0)
        snprintf(msg, sizeof msg, "BTBL uses %.1f%% of the CSV size. Each integer needs 4 bytes and each string adds a 2-byte length.", pct);
    else if (diff < 0)
        snprintf(msg, sizeof msg, "BTBL uses %.1f%% of the CSV size. Integers take 4 bytes each and CSV delimiters are omitted.", pct);
    else
        snprintf(msg, sizeof msg, "Both files are exactly %zu bytes.", disk_size);
    gtk_label_set_text(GTK_LABEL(app->conv_summary), msg);

    char *base = g_filename_display_basename(out);
    snprintf(msg, sizeof msg, "Saved %s (%zu bytes) and read it back from disk: %zu record%s × %zu column%s%s.",
             base, written, app->table.row_count, PLURAL(app->table.row_count),
             app->table.schema.column_count, PLURAL(app->table.schema.column_count),
             " · All values verified");
    g_free(base);
    ui_notice_set(app->conv_banner, MSG_OK, msg);
    app_status(app, MSG_OK, "Converted %zu record%s → %s", app->table.row_count,
               PLURAL(app->table.row_count), app->conv_out_path);
    gtk_widget_set_sensitive(app->conv_open_btn, TRUE);
    gtk_widget_queue_draw(app->conv_chart);
    gtk_widget_queue_draw(app->conv_layers);
    app_refresh_meta(app);
}

static void on_open_in_reader(GtkWidget *b, gpointer data)
{
    (void)b;
    App *app = data;
    if (app->conv_out_path != NULL) {
        app_open_binary(app, app->conv_out_path);
        app_show_page(app, PAGE_READER);
    }
}

static GtkWidget *build_pipeline(App *app)
{
    static const char *titles[STEP_COUNT] = {"Source CSV", "Validate", "Encode", "BTBL file"};
    static const char *icons[STEP_COUNT] = {"bt-file-symbolic", "bt-check-symbolic", "bt-convert-symbolic",
                                            "bt-hex-symbolic"};
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    ui_add_class(bar, "panel");
    ui_add_class(bar, "pipeline");
    for (int i = 0; i < STEP_COUNT; i++) {
        if (i > 0) {
            app->step_link[i - 1] = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
            ui_add_class(app->step_link[i - 1], "step-link");
            gtk_widget_set_halign(app->step_link[i - 1], GTK_ALIGN_START);
            gtk_widget_set_size_request(app->step_link[i - 1], 18, 8);
            gtk_box_pack_start(GTK_BOX(bar), app->step_link[i - 1], TRUE, TRUE, 0);
        }
        GtkWidget *step = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        ui_add_class(step, "step");
        GtkWidget *icon = ui_icon(icons[i], 14);
        ui_add_class(icon, "step-icon");
        gtk_widget_set_valign(icon, GTK_ALIGN_CENTER);
        gtk_box_pack_start(GTK_BOX(step), icon, FALSE, FALSE, 0);
        GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
        gtk_widget_set_valign(text, GTK_ALIGN_CENTER);
        gtk_box_pack_start(GTK_BOX(text), ui_label(titles[i], "step-title", 0), FALSE, FALSE, 0);
        app->step_sub[i] = ui_label("", "step-sub", 0);
        gtk_label_set_ellipsize(GTK_LABEL(app->step_sub[i]), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(app->step_sub[i]), 36);
        gtk_box_pack_start(GTK_BOX(text), app->step_sub[i], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(step), text, TRUE, TRUE, 0);
        app->step_box[i] = step;
        gtk_box_pack_start(GTK_BOX(bar), step, FALSE, TRUE, 0);
    }
    return bar;
}

GtkWidget *page_convert_new(App *app)
{
    app->conv_open_btn = ui_button("bt-reader-symbolic", "Open in reader", "secondary",
                                   "Decode the file you just wrote");
    gtk_widget_set_sensitive(app->conv_open_btn, FALSE);
    g_signal_connect(app->conv_open_btn, "clicked", G_CALLBACK(on_open_in_reader), app);

    GtkWidget *body;
    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    app->studio.explain = ui_button(NULL, "Explain step by step", "primary", "Explore a record and its stored bytes");
    g_signal_connect(app->studio.explain, "clicked", G_CALLBACK(on_explain), app);
    gtk_container_add(GTK_CONTAINER(actions), app->studio.explain);
    gtk_container_add(GTK_CONTAINER(actions), app->conv_open_btn);
    GtkWidget *page = ui_page("Conversion Studio", "Convert normally or follow one field from text to bytes.",
                              actions, &body);
    GtkWidget *grid = ui_bento();
    gtk_box_pack_start(GTK_BOX(body), grid, TRUE, TRUE, 0);

    GtkWidget *dest = ui_tile("hero-mint", 8);
    ui_add_class(dest, "destination");
    gtk_widget_set_hexpand(dest, TRUE);
    gtk_box_pack_start(GTK_BOX(dest), ui_label("Output file", "hero-name", 0), FALSE, FALSE, 0);
    app->conv_entry = gtk_entry_new();
    g_signal_connect(app->conv_entry, "changed", G_CALLBACK(destination_changed), app);
    ui_add_class(app->conv_entry, "mono");
    gtk_entry_set_placeholder_text(GTK_ENTRY(app->conv_entry), "/path/to/output.btbl");
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(row), app->conv_entry, TRUE, TRUE, 0);
    GtkWidget *browse = ui_button("bt-save-symbolic", NULL, "light", "Choose the output file");
    g_signal_connect(browse, "clicked", G_CALLBACK(on_browse_output), app);
    gtk_box_pack_start(GTK_BOX(row), browse, FALSE, FALSE, 0);
    app->btn_convert = ui_button("bt-convert-symbolic", "Convert normally", "primary", "Validate, encode and save (Ctrl+Enter)");
    g_signal_connect(app->btn_convert, "clicked", G_CALLBACK(on_convert), app);
    gtk_box_pack_start(GTK_BOX(row), app->btn_convert, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(dest), row, FALSE, FALSE, 0);
    GtkWidget *note = ui_label("ByteTable writes a temporary file, calls fsync(), then renames it into place.",
                               "hero-text", 0);
    gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
    gtk_box_pack_start(GTK_BOX(dest), note, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(grid), dest, 0, 0, 2, 1);

    GtkWidget *results = ui_tile("comparison", 9);
    gtk_widget_set_vexpand(results, TRUE);
    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(head), ui_label("Size on disk", "tile-title", 0), TRUE, TRUE, 0);
    app->conv_m_shape = ui_label("—", "panel-meta", 1);
    gtk_widget_set_tooltip_text(app->conv_m_shape, "Encoded records × columns");
    gtk_box_pack_end(GTK_BOX(head), app->conv_m_shape, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(results), head, FALSE, FALSE, 0);

    GtkWidget *metrics = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_set_homogeneous(GTK_BOX(metrics), TRUE);
    GtkWidget *source = ui_metric("Source CSV", &app->conv_m_csv, &app->conv_m_csv_sub);
    GtkWidget *binary = ui_metric("Binary table", &app->conv_m_bin, &app->conv_m_bin_sub);
    GtkWidget *delta = ui_metric("Change", &app->conv_m_diff, &app->conv_m_diff_sub);
    ui_add_class(source, "tile-purple");
    ui_add_class(binary, "tile-mint");
    ui_add_class(app->conv_m_diff, "delta-number");
    gtk_box_pack_start(GTK_BOX(metrics), source, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(metrics), binary, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(metrics), delta, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(results), metrics, FALSE, FALSE, 0);

    app->conv_chart = gtk_drawing_area_new();
    gtk_widget_set_size_request(app->conv_chart, -1, 106);
    ui_add_class(app->conv_chart, "size-chart");
    gtk_widget_set_tooltip_text(app->conv_chart, "File sizes on the left and the three BTBL regions on the right. All five bars use the same byte scale.");
    g_signal_connect(app->conv_chart, "draw", G_CALLBACK(on_chart_draw), app);
    gtk_box_pack_start(GTK_BOX(results), app->conv_chart, TRUE, TRUE, 0);
    app->conv_summary = ui_label("Convert a CSV to compare both file sizes.", "summary", 0);
    gtk_label_set_line_wrap(GTK_LABEL(app->conv_summary), TRUE);
    gtk_box_pack_start(GTK_BOX(results), app->conv_summary, FALSE, FALSE, 0);
    app->conv_banner = ui_notice_new();
    gtk_box_pack_start(GTK_BOX(results), app->conv_banner, FALSE, FALSE, 0);
    ui_notice_set(app->conv_banner, MSG_INFO, "Load a CSV file, then convert it here.");
    gtk_grid_attach(GTK_GRID(grid), results, 0, 1, 2, 1);

    GtkWidget *rail = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    GtkWidget *format = ui_tile("profile", 16);
    gtk_box_pack_start(GTK_BOX(format), ui_label("BTBL layout", "tile-title", 0), FALSE, FALSE, 0);
    app->conv_layers = ui_layers(&app->conv_layout);
    gtk_box_pack_start(GTK_BOX(format), app->conv_layers, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(rail), format, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(rail), build_pipeline(app), TRUE, TRUE, 0);
    gtk_grid_attach(GTK_GRID(grid), rail, 2, 0, 1, 2);
    return studio_wrap(app, page);
}

/* ======================= loading a CSV ======================= */

void app_load_csv(App *app, const char *path)
{
    uint8_t *data;
    size_t len;
    BtError err;
    CsvTable csv;

    if (bt_read_file(path, BT_MAX_FILE_SIZE, &data, &len, &err) < 0) {
        app_status(app, MSG_ERROR, "Cannot open CSV: %s", err.message);
        return;
    }
    int rc = csv_parse((const char *)data, len, &csv, &err);
    if (rc < 0) {
        free(data);
        app_status(app, MSG_ERROR, "Cannot load CSV: %s", err.message);
        return; /* the previously loaded file stays loaded */
    }
    if (csv.row_count == 0) {
        free(data);
        csv_free(&csv);
        app_status(app, MSG_ERROR, "Cannot load CSV: the file is empty (no header row).");
        return;
    }
    /* The schema editor keeps one widget per column in arrays of BT_MAX_COLUMNS.
     * csv_parse already refuses a longer row; this guard keeps the arrays safe
     * even if that parser limit changes. */
    if (csv.rows[0].count > BT_MAX_COLUMNS) {
        free(data);
        csv_free(&csv);
        app_status(app, MSG_ERROR, "Cannot load CSV: more than %d columns.", BT_MAX_COLUMNS);
        return;
    }

    csv_state_free(app);
    app->studio.source = data;
    app->csv = csv; /* struct copy: the app now owns the rows */
    app->csv_loaded = TRUE;
    app->csv_path = g_strdup(path);
    app->csv_size = len;

    refresh_import(app);
    rebuild_schema(app);
    update_profile(NULL, app);
    reset_convert(app);
    app_refresh_meta(app);
    size_t records = app->csv.row_count - 1, cols = app->csv.rows[0].count;
    app_status(app, MSG_OK, "Loaded %s: %zu record%s × %zu column%s.", path, records, PLURAL(records),
               cols, PLURAL(cols));
}
