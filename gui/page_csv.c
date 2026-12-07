/* ByteTable GUI — CSV side: Import, Schema & validation, Convert.
 * Every number shown here comes from the engine or from the real files. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"

/* ======================= state ======================= */

void csv_state_free(App *app)
{
    csv_free(&app->csv);
    bt_table_free(&app->table);
    g_free(app->csv_path);
    g_free(app->conv_out_path);
    app->csv_path = NULL;
    app->conv_out_path = NULL;
    app->csv_loaded = FALSE;
    app->table_ready = FALSE;
    app->conv_done = FALSE;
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
        snprintf(buf, sizeof buf, "All %zu records", records);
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

GtkWidget *page_import_new(App *app)
{
    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *open = ui_button("bt-open-symbolic", "Open CSV…", "secondary", "Open a CSV file (Ctrl+O)");
    g_signal_connect(open, "clicked", G_CALLBACK(on_open_csv), app);
    gtk_box_pack_start(GTK_BOX(actions), open, FALSE, FALSE, 0);

    GtkWidget *body;
    GtkWidget *page = ui_page("Import",
                              "Load a comma-separated file whose first row holds the column names. "
                              "The file is only read, never changed.",
                              actions, &body);
    app->imp_stack = gtk_stack_new();
    gtk_box_pack_start(GTK_BOX(body), app->imp_stack, TRUE, TRUE, 0);

    /* ---- before a file is loaded: a large drop tile and two tiles with the real rules ---- */
    GtkWidget *eg = ui_bento();
    GtkWidget *drop = ui_tile("hero-lavender", 8);
    ui_add_class(drop, "dropzone");
    gtk_widget_set_hexpand(drop, TRUE);
    gtk_widget_set_vexpand(drop, TRUE);
    GtkWidget *di = ui_icon("bt-import-symbolic", 40);
    ui_add_class(di, "hero-icon");
    gtk_widget_set_halign(di, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(drop), di, FALSE, FALSE, 0);
    GtkWidget *grow = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(drop), grow, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(drop), ui_label("Drop a CSV file here", "hero-title", 0), FALSE, FALSE, 0);
    GtkWidget *dt = ui_label("Or browse for one. The whole window accepts a dropped .csv or .btbl file.",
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
    gtk_grid_attach(GTK_GRID(eg), drop, 0, 0, 2, 2);

    GtkWidget *rules = ui_tile(NULL, 12);
    gtk_box_pack_start(GTK_BOX(rules), ui_label("What the file needs", "tile-title", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rules), tile_rule("First row holds the column names"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rules), tile_rule("Comma separated; quotes, LF or CRLF allowed"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rules), tile_rule("Up to 64 MiB and 256 columns"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rules), tile_rule("Column types: int32 or string"), FALSE, FALSE, 0);
    gtk_widget_set_vexpand(rules, TRUE);
    gtk_grid_attach(GTK_GRID(eg), rules, 2, 0, 1, 1);

    GtkWidget *keys = ui_tile(NULL, 10);
    gtk_box_pack_start(GTK_BOX(keys), ui_label("Shortcuts", "tile-title", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("Ctrl+O", "Open a CSV file"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("Ctrl+Shift+O", "Open a .btbl file"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("Ctrl+1 … 5", "Switch page"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("F5", "Validate"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(keys), tile_line("Ctrl+Enter", "Convert"), FALSE, FALSE, 0);
    gtk_widget_set_vexpand(keys, TRUE);
    gtk_grid_attach(GTK_GRID(eg), keys, 2, 1, 1, 1);
    gtk_stack_add_named(GTK_STACK(app->imp_stack), eg, "empty");

    /* ---- after loading: file hero, two counts, then the preview ---- */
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
    gtk_grid_attach(GTK_GRID(lg), hero, 0, 0, 2, 2);

    GtkWidget *sub;
    GtkWidget *rt = ui_tile("tile-stat", 0);
    gtk_box_pack_start(GTK_BOX(rt), ui_metric("Records", &app->imp_rows, &sub), FALSE, FALSE, 0);
    gtk_label_set_text(GTK_LABEL(sub), "rows after the header");
    gtk_grid_attach(GTK_GRID(lg), rt, 2, 0, 1, 1);
    GtkWidget *ct = ui_tile("tile-stat", 0);
    gtk_box_pack_start(GTK_BOX(ct), ui_metric("Columns", &app->imp_cols, &sub), FALSE, FALSE, 0);
    gtk_label_set_text(GTK_LABEL(sub), "fields in the header row");
    gtk_grid_attach(GTK_GRID(lg), ct, 2, 1, 1, 1);

    GtkWidget *extra, *pbody;
    GtkWidget *preview = ui_panel("Data preview", &extra, &pbody, FALSE);
    gtk_widget_set_vexpand(preview, TRUE);
    app->imp_note = ui_label("", "panel-meta", 1);
    gtk_box_pack_end(GTK_BOX(extra), app->imp_note, FALSE, FALSE, 0);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    app->imp_preview = ui_table_view();
    gtk_container_add(GTK_CONTAINER(scroll), app->imp_preview);
    gtk_box_pack_start(GTK_BOX(pbody), scroll, TRUE, TRUE, 0);
    gtk_grid_attach(GTK_GRID(lg), preview, 0, 2, 3, 1);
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
        ui_set_class(app->sch_check[c], "bad", state == CHECK_BAD);
        ui_set_class(app->sch_row[c], "has-error", state == CHECK_BAD);
        n_ok += state == CHECK_OK;
        n_bad += state == CHECK_BAD;
    }
    char n[24];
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
        snprintf(title, sizeof title, "All %zu records are valid", app->table.row_count);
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
        app_status(app, MSG_ERROR, "Validation failed: %zu problem(s).", app->errors.total);
    }
    app_refresh_meta(app);
    return rc == 0;
}

static void on_validate(GtkWidget *b, gpointer data)
{
    (void)b;
    app_validate(data);
}

static void on_schema_changed(GtkComboBox *combo, gpointer data)
{
    (void)combo;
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
    snprintf(meta, sizeof meta, "%zu from the header row", header->count);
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
    GtkWidget *page = ui_page("Schema",
                              "Each column takes its name from the CSV header. Choose a type per column, "
                              "then validate every record.",
                              actions, &body);
    GtkWidget *split = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_box_pack_start(GTK_BOX(body), split, TRUE, TRUE, 0);

    /* left: compact column editor */
    GtkWidget *extra, *lbody;
    GtkWidget *left = ui_panel("Columns", &extra, &lbody, FALSE);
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

    /* right: column counts, the verdict, then the problem inspector */
    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_size_request(right, 340, -1);
    GtkWidget *counts = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_box_set_homogeneous(GTK_BOX(counts), TRUE);
    GtkWidget *csub;
    GtkWidget *okt = ui_tile("tile-mint", 0);
    gtk_box_pack_start(GTK_BOX(okt), ui_metric("Valid columns", &app->sch_ok_n, &csub), FALSE, FALSE, 0);
    gtk_label_set_text(GTK_LABEL(csub), "no problem found");
    gtk_box_pack_start(GTK_BOX(counts), okt, TRUE, TRUE, 0);
    GtkWidget *badt = ui_tile("tile-peach", 0);
    gtk_box_pack_start(GTK_BOX(badt), ui_metric("With issues", &app->sch_bad_n, &csub), FALSE, FALSE, 0);
    gtk_label_set_text(GTK_LABEL(csub), "columns to fix");
    gtk_box_pack_start(GTK_BOX(counts), badt, TRUE, TRUE, 0);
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
    gtk_label_set_max_width_chars(GTK_LABEL(app->val_text), 40);
    gtk_box_pack_start(GTK_BOX(vt), app->val_title, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vt), app->val_text, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(app->val_verdict), vt, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(right), app->val_verdict, FALSE, FALSE, 0);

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
    GtkWidget *none = ui_label("No problems to show.", "muted", 0.5);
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
    gtk_label_set_text(GTK_LABEL(app->step_sub[i]), sub);
    gtk_widget_set_tooltip_text(app->step_sub[i], sub);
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
    gdk_cairo_set_source_rgba(cr, c);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, pl);
    g_object_unref(pl);
}

static gboolean on_chart_draw(GtkWidget *w, cairo_t *cr, gpointer data)
{
    App *app = data;
    double width = gtk_widget_get_allocated_width(w);
    GdkRGBA text2, muted, track, csv, c;
    ui_color(w, "bt_text2", &text2);
    ui_color(w, "bt_muted", &muted);
    ui_color(w, "bt_raised", &track);
    ui_color(w, "bt_text2", &csv);
    csv.alpha = 0.55;

    if (!app->conv_done) {
        draw_text(w, cr, 0, 6, "Convert the file to measure both sizes on disk.", &muted);
        return FALSE;
    }

    const double label_w = 58, value_w = 112, bar_h = 26, gap = 16, r = bar_h / 2;
    double avail = width - label_w - value_w;
    if (avail < 60)
        avail = 60;
    double maxv = (double)(app->conv_csv_size > app->conv_bin_size ? app->conv_csv_size : app->conv_bin_size);
    if (maxv <= 0)
        maxv = 1;
    char *text;

    /* CSV: one neutral bar on a rounded track */
    double y = 0;
    draw_text(w, cr, 0, y + 4, "CSV", &text2);
    gdk_cairo_set_source_rgba(cr, &track);
    ui_rounded_rect(cr, label_w, y, avail, bar_h, r);
    cairo_fill(cr);
    double cw = avail * (double)app->conv_csv_size / maxv;
    gdk_cairo_set_source_rgba(cr, &csv);
    ui_rounded_rect(cr, label_w, y, cw > bar_h ? cw : bar_h, bar_h, r);
    cairo_fill(cr);
    text = g_strdup_printf("%zu B", app->conv_csv_size);
    draw_text(w, cr, label_w + avail + 12, y + 4, text, &text2);
    g_free(text);

    /* BTBL: the same scale, split into header / schema / records */
    y += bar_h + gap;
    draw_text(w, cr, 0, y + 4, "BTBL", &text2);
    gdk_cairo_set_source_rgba(cr, &track);
    ui_rounded_rect(cr, label_w, y, avail, bar_h, r);
    cairo_fill(cr);
    size_t parts[3] = {app->conv_layout.header_size, app->conv_layout.schema_size, app->conv_layout.records_size};
    const char *tokens[3] = {"region_header", "region_schema", "region_records"};
    const char *names[3] = {"Header", "Schema", "Records"};
    double bw = avail * (double)app->conv_bin_size / maxv;
    double x = label_w;
    cairo_save(cr);
    ui_rounded_rect(cr, label_w, y, bw > bar_h ? bw : bar_h, bar_h, r);
    cairo_clip(cr);
    for (int i = 0; i < 3; i++) {
        double pw = avail * (double)parts[i] / maxv;
        if (parts[i] > 0 && pw < 4)
            pw = 4;
        ui_color(w, tokens[i], &c);
        gdk_cairo_set_source_rgba(cr, &c);
        cairo_rectangle(cr, x, y, pw > 2 ? pw - 2 : pw, bar_h);
        cairo_fill(cr);
        x += pw;
    }
    cairo_restore(cr);
    text = g_strdup_printf("%zu B", app->conv_bin_size);
    draw_text(w, cr, label_w + avail + 12, y + 4, text, &text2);
    g_free(text);

    /* legend: the real byte count of each region */
    y += bar_h + 18;
    x = label_w;
    for (int i = 0; i < 3; i++) {
        ui_color(w, tokens[i], &c);
        gdk_cairo_set_source_rgba(cr, &c);
        cairo_arc(cr, x + 5, y + 9, 5, 0, 2 * G_PI);
        cairo_fill(cr);
        text = g_strdup_printf("%s %zu B", names[i], parts[i]);
        PangoLayout *pl = gtk_widget_create_pango_layout(w, text);
        int tw, th;
        pango_layout_get_pixel_size(pl, &tw, &th);
        gdk_cairo_set_source_rgba(cr, &text2);
        cairo_move_to(cr, x + 16, y);
        pango_cairo_show_layout(cr, pl);
        g_object_unref(pl);
        g_free(text);
        x += 16 + tw + 22;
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
    g_free(app->conv_out_path);
    app->conv_out_path = NULL;
    ui_set_size(app->conv_m_csv, app->conv_m_csv_sub, app->csv_size);
    gtk_label_set_text(GTK_LABEL(app->conv_m_bin), "—");
    gtk_label_set_text(GTK_LABEL(app->conv_m_bin_sub), "not written yet");
    gtk_label_set_text(GTK_LABEL(app->conv_m_diff), "—");
    gtk_label_set_text(GTK_LABEL(app->conv_m_diff_sub), " ");
    ui_set_class(app->conv_m_diff, "up", FALSE);
    ui_set_class(app->conv_m_diff, "down", FALSE);
    gtk_label_set_text(GTK_LABEL(app->conv_m_shape), "—");
    gtk_label_set_text(GTK_LABEL(app->conv_summary), "");
    gtk_widget_set_sensitive(app->conv_open_btn, FALSE);
    gtk_widget_queue_draw(app->conv_chart);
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

static void show_convert_result(App *app, size_t written, gboolean same_shape);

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
    if (bt_file_size(out, &disk_size, &err) < 0 || btbl_load(out, &check, &layout, &err) < 0) {
        snprintf(msg, sizeof msg, "File written, but reading it back failed: %s", err.message);
        ui_notice_set(app->conv_banner, MSG_ERROR, msg);
        app_status(app, MSG_ERROR, "%s", msg);
        g_free(out);
        return;
    }
    gboolean same_shape = check.row_count == app->table.row_count &&
                          check.schema.column_count == app->table.schema.column_count;
    bt_table_free(&check);

    app->conv_done = TRUE;
    app->conv_csv_size = app->csv_size;
    app->conv_bin_size = disk_size;
    app->conv_layout = layout;
    app->conv_out_path = out; /* the app now owns the string (cleared above) */

    /* The Reader and Hex pages show this same file: load its new bytes, otherwise
     * they keep showing what was there before the rename replaced it. */
    if (app->bin_path != NULL && (g_strcmp0(app->bin_path, out) == 0 || bt_same_file(app->bin_path, out)))
        app_open_binary(app, out);
    show_convert_result(app, written, same_shape);
}

/* Fill the Convert page from the successful conversion stored in app->conv_*. */
static void show_convert_result(App *app, size_t written, gboolean same_shape)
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
    snprintf(buf, sizeof buf, "%zu × %zu", app->table.row_count, app->table.schema.column_count);
    gtk_label_set_text(GTK_LABEL(app->conv_m_shape), buf);

    /* Honest explanation: binary is not compression, it can be larger. */
    double pct = app->csv_size > 0 ? 100.0 * (double)disk_size / (double)app->csv_size : 0.0;
    if (diff > 0)
        snprintf(msg, sizeof msg, "The BTBL file is %lld bytes larger than the CSV (%.1f%% of its size). Every int32 "
                 "takes 4 bytes and every string carries a 2-byte length, so short values can need more space "
                 "than their CSV text.", diff, pct);
    else if (diff < 0)
        snprintf(msg, sizeof msg, "The BTBL file is %lld bytes smaller than the CSV (%.1f%% of its size). Numbers "
                 "with many digits fit in 4 bytes, and commas, quotes and line breaks are not stored.", -diff, pct);
    else
        snprintf(msg, sizeof msg, "Both files are exactly %zu bytes.", disk_size);
    gtk_label_set_text(GTK_LABEL(app->conv_summary), msg);

    char *base = g_filename_display_basename(out);
    snprintf(msg, sizeof msg, "Saved %s (%zu bytes) and read it back from disk: %zu record%s × %zu column%s%s.",
             base, written, app->table.row_count, PLURAL(app->table.row_count),
             app->table.schema.column_count, PLURAL(app->table.schema.column_count),
             same_shape ? "" : " — SHAPE MISMATCH");
    g_free(base);
    ui_notice_set(app->conv_banner, same_shape ? MSG_OK : MSG_ERROR, msg);
    app_status(app, same_shape ? MSG_OK : MSG_ERROR, "Converted %zu record%s → %s", app->table.row_count,
               PLURAL(app->table.row_count), app->conv_out_path);
    gtk_widget_set_sensitive(app->conv_open_btn, TRUE);
    gtk_widget_queue_draw(app->conv_chart);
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
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    ui_add_class(bar, "panel");
    ui_add_class(bar, "pipeline");
    for (int i = 0; i < STEP_COUNT; i++) {
        if (i > 0) {
            app->step_link[i - 1] = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
            ui_add_class(app->step_link[i - 1], "step-link");
            gtk_widget_set_valign(app->step_link[i - 1], GTK_ALIGN_CENTER);
            gtk_widget_set_size_request(app->step_link[i - 1], 12, 1);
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
        gtk_label_set_max_width_chars(GTK_LABEL(app->step_sub[i]), 24);
        gtk_box_pack_start(GTK_BOX(text), app->step_sub[i], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(step), text, FALSE, TRUE, 0);
        app->step_box[i] = step;
        gtk_box_pack_start(GTK_BOX(bar), step, FALSE, TRUE, 0);
    }
    return bar;
}

/* A gradient end tile of the conversion: key, big size, exact bytes. */
static GtkWidget *end_tile(const char *cls, const char *icon, const char *key, GtkWidget **value, GtkWidget **sub)
{
    GtkWidget *t = ui_tile(cls, 2);
    gtk_widget_set_hexpand(t, TRUE);
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *i = ui_icon(icon, 16);
    ui_add_class(i, "chip-icon");
    gtk_box_pack_start(GTK_BOX(top), i, FALSE, FALSE, 0);
    GtkWidget *k = ui_label(key, "hero-key", 0);
    gtk_widget_set_valign(k, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(top), k, FALSE, FALSE, 0);
    gtk_widget_set_margin_bottom(top, 6);
    gtk_box_pack_start(GTK_BOX(t), top, FALSE, FALSE, 0);
    *value = ui_label("—", "hero-number", 0);
    gtk_box_pack_start(GTK_BOX(t), *value, FALSE, FALSE, 0);
    *sub = ui_label(" ", "hero-sub", 0);
    gtk_box_pack_start(GTK_BOX(t), *sub, FALSE, FALSE, 0);
    return t;
}

GtkWidget *page_convert_new(App *app)
{
    app->conv_open_btn = ui_button("bt-reader-symbolic", "Open in Binary reader", "secondary",
                                   "Decode the file you just wrote (Ctrl+4 shows the reader)");
    gtk_widget_set_sensitive(app->conv_open_btn, FALSE);
    g_signal_connect(app->conv_open_btn, "clicked", G_CALLBACK(on_open_in_reader), app);

    GtkWidget *body;
    GtkWidget *page = ui_page("Conversion studio",
                              "Validate the data, encode every value as little-endian binary, and save the file safely.",
                              app->conv_open_btn, &body);

    /* source → change → output, all measured on disk */
    GtkWidget *flow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_box_pack_start(GTK_BOX(flow),
                       end_tile("hero-mint", "bt-file-symbolic", "Source CSV", &app->conv_m_csv, &app->conv_m_csv_sub),
                       TRUE, TRUE, 0);
    GtkWidget *mid = ui_tile("tile-delta", 2);
    gtk_widget_set_size_request(mid, 210, -1);
    GtkWidget *mtop = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *arrow = ui_icon("bt-arrow-right-symbolic", 16);
    ui_add_class(arrow, "delta-icon");
    gtk_box_pack_start(GTK_BOX(mtop), arrow, FALSE, FALSE, 0);
    GtkWidget *mk = ui_label("Size change", "kv-key", 0);
    gtk_widget_set_valign(mk, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(mtop), mk, FALSE, FALSE, 0);
    gtk_widget_set_margin_bottom(mtop, 6);
    gtk_box_pack_start(GTK_BOX(mid), mtop, FALSE, FALSE, 0);
    app->conv_m_diff = ui_label("—", "delta-number", 0);
    gtk_box_pack_start(GTK_BOX(mid), app->conv_m_diff, FALSE, FALSE, 0);
    app->conv_m_diff_sub = ui_label(" ", "kv-sub", 0);
    gtk_box_pack_start(GTK_BOX(mid), app->conv_m_diff_sub, FALSE, FALSE, 0);
    GtkWidget *shape = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(shape, 8);
    gtk_box_pack_start(GTK_BOX(shape), ui_label("Encoded", "kv-key", 0), FALSE, FALSE, 0);
    app->conv_m_shape = ui_label("—", "shape-value", 0);
    gtk_box_pack_start(GTK_BOX(shape), app->conv_m_shape, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(mid), shape, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(mid), ui_label("records × columns", "kv-sub", 0), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(flow), mid, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(flow),
                       end_tile("hero-lavender", "bt-hex-symbolic", "BTBL file", &app->conv_m_bin, &app->conv_m_bin_sub),
                       TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(body), flow, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(body), build_pipeline(app), FALSE, FALSE, 0);

    GtkWidget *lower = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_box_set_homogeneous(GTK_BOX(lower), TRUE);

    /* destination and the convert action */
    GtkWidget *dbody;
    GtkWidget *dest = ui_panel("Destination", NULL, &dbody, TRUE);
    app->conv_entry = gtk_entry_new();
    ui_add_class(app->conv_entry, "mono");
    gtk_entry_set_placeholder_text(GTK_ENTRY(app->conv_entry), "/path/to/output.btbl");
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(row), app->conv_entry, TRUE, TRUE, 0);
    app->btn_convert = ui_button("bt-convert-symbolic", "Convert", "primary", "Validate, encode and save (Ctrl+Enter)");
    g_signal_connect(app->btn_convert, "clicked", G_CALLBACK(on_convert), app); /* Ctrl+Enter: main.c */
    GtkWidget *browse = ui_button("bt-save-symbolic", NULL, "secondary", "Choose the output file");
    g_signal_connect(browse, "clicked", G_CALLBACK(on_browse_output), app);
    gtk_box_pack_start(GTK_BOX(row), browse, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), app->btn_convert, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(dbody), row, FALSE, FALSE, 0);
    GtkWidget *note = ui_label("Written to a temporary file, flushed with fsync(), then renamed over the target, "
                               "so an existing file is never left half-written.", "muted", 0);
    gtk_label_set_line_wrap(GTK_LABEL(note), TRUE);
    gtk_box_pack_start(GTK_BOX(dbody), note, FALSE, FALSE, 0);
    app->conv_banner = ui_notice_new();
    gtk_box_pack_start(GTK_BOX(dbody), app->conv_banner, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(lower), dest, TRUE, TRUE, 0);

    /* real sizes on disk, same scale for both files */
    GtkWidget *sbody;
    GtkWidget *sizes = ui_panel("Size comparison", NULL, &sbody, TRUE);
    app->conv_chart = gtk_drawing_area_new();
    gtk_widget_set_size_request(app->conv_chart, -1, 112);
    g_signal_connect(app->conv_chart, "draw", G_CALLBACK(on_chart_draw), app);
    gtk_box_pack_start(GTK_BOX(sbody), app->conv_chart, FALSE, FALSE, 0);
    app->conv_summary = ui_label("", "summary", 0);
    gtk_label_set_line_wrap(GTK_LABEL(app->conv_summary), TRUE);
    gtk_box_pack_start(GTK_BOX(sbody), app->conv_summary, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(lower), sizes, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(body), lower, TRUE, TRUE, 0);

    ui_notice_set(app->conv_banner, MSG_INFO, "Load a CSV file, then convert it here.");
    return page;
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
    free(data); /* malloc'd by bt_read_file; the parser copied every field */
    if (rc < 0) {
        app_status(app, MSG_ERROR, "Cannot load CSV: %s", err.message);
        return; /* the previously loaded file stays loaded */
    }
    if (csv.row_count == 0) {
        csv_free(&csv);
        app_status(app, MSG_ERROR, "Cannot load CSV: the file is empty (no header row).");
        return;
    }
    /* The schema editor keeps one widget per column in arrays of BT_MAX_COLUMNS.
     * csv_parse already refuses a longer row; this guard keeps the arrays safe
     * even if that parser limit changes. */
    if (csv.rows[0].count > BT_MAX_COLUMNS) {
        csv_free(&csv);
        app_status(app, MSG_ERROR, "Cannot load CSV: more than %d columns.", BT_MAX_COLUMNS);
        return;
    }

    csv_state_free(app);
    app->csv = csv; /* struct copy: the app now owns the rows */
    app->csv_loaded = TRUE;
    app->csv_path = g_strdup(path);
    app->csv_size = len;

    refresh_import(app);
    rebuild_schema(app);
    reset_convert(app);
    app_refresh_meta(app);
    size_t records = app->csv.row_count - 1, cols = app->csv.rows[0].count;
    app_status(app, MSG_OK, "Loaded %s: %zu record%s × %zu column%s.", path, records, PLURAL(records),
               cols, PLURAL(cols));
}
