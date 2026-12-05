#ifndef GUI_APP_H
#define GUI_APP_H

/* ByteTable GTK 3 GUI. The GUI only displays data and calls the engine in
 * src/ (the same library the CLI uses). No engine logic lives here. */

#include <gtk/gtk.h>

#include "btbl.h"
#include "csv.h"
#include "io_util.h"
#include "schema.h"
#include "validate.h"

#define PREVIEW_MAX_ROWS 1000          /* rows shown in table previews */
#define HEX_MAX_BYTES ((size_t)16384)  /* bytes rendered in the hex viewer */

enum { PAGE_IMPORT, PAGE_SCHEMA, PAGE_CONVERT, PAGE_READER, PAGE_HEX, PAGE_COUNT };

typedef enum { MSG_INFO, MSG_OK, MSG_ERROR } MsgKind;

typedef struct {
    GtkWidget *window;
    GtkWidget *stack;
    GtkWidget *nav[PAGE_COUNT];
    GtkWidget *status_icon, *status_label, *status_bar;

    /* ---- CSV side (owned) ---- */
    char *csv_path;            /* g_strdup */
    size_t csv_size;
    CsvTable csv;              /* csv_free */
    gboolean csv_loaded;
    BtTable table;             /* last successful validation, bt_table_free */
    gboolean table_ready;
    BtErrorList errors;

    /* import page */
    GtkWidget *imp_path, *imp_size, *imp_size_sub, *imp_rows, *imp_cols, *imp_preview, *imp_note;
    /* schema page */
    GtkWidget *sch_list;
    GtkWidget *sch_combo[BT_MAX_COLUMNS];
    size_t sch_count;
    GtkWidget *val_banner, *val_list, *val_count;
    /* convert page */
    GtkWidget *conv_entry, *conv_csv, *conv_csv_sub, *conv_bin, *conv_bin_sub, *conv_diff,
              *conv_diff_sub, *conv_shape, *conv_banner, *conv_chart, *conv_open_btn;
    size_t conv_csv_size, conv_bin_size;
    BtFileLayout conv_layout;
    gboolean conv_done;
    char *conv_out_path;       /* g_strdup */

    /* ---- binary side (owned) ---- */
    char *bin_path;            /* g_strdup */
    uint8_t *bin_bytes;        /* malloc (from bt_read_file), free() */
    size_t bin_len;
    BtTable bin;               /* bt_table_free */
    BtFileLayout layout;
    gboolean bin_ok;           /* bytes decoded successfully */
    char bin_error[BT_ERROR_MSG_SIZE];

    /* reader page */
    GtkWidget *rd_path, *rd_size, *rd_size_sub, *rd_rows, *rd_cols, *rd_layout, *rd_banner,
              *rd_chips, *rd_preview, *rd_note;
    /* hex page */
    GtkWidget *hex_view, *hex_path, *hex_note, *hex_spin, *hex_grid;

    /* buttons the automated walkthrough (tour.c) presses */
    GtkWidget *btn_suggest, *btn_validate, *btn_convert;
} App;

/* main.c — shell and shared widgets */
void app_status(App *app, MsgKind kind, const char *fmt, ...) G_GNUC_PRINTF(3, 4);
void app_show_page(App *app, int page);
void ui_add_class(GtkWidget *w, const char *cls);
GtkWidget *ui_label(const char *text, const char *cls, float xalign);
GtkWidget *ui_page_header(const char *title, const char *subtitle, GtkWidget *actions);
GtkWidget *ui_card(const char *title, GtkWidget **header_extra_box);
GtkWidget *ui_stat_card(const char *icon, const char *caption, GtkWidget **value, GtkWidget **sub);
GtkWidget *ui_button(const char *icon, const char *text, const char *cls);
GtkWidget *ui_banner_new(void);
void ui_banner_set(GtkWidget *banner, MsgKind kind, const char *text);
void ui_clear_container(GtkWidget *container);
void ui_set_size(GtkWidget *value, GtkWidget *sub, size_t bytes);
GtkWidget *ui_table_view(void);
GtkListStore *ui_table_store(GtkWidget *view, size_t ncols, char **titles);
void ui_table_add_row(GtkListStore *store, size_t number, size_t ncols, char **values);
void ui_table_attach(GtkWidget *view, GtkListStore *store);
char *ui_choose_file(App *app, const char *title, GtkFileChooserAction action,
                     const char *filter_name, const char *pattern, const char *suggested);

/* page_csv.c — Import, Schema & Validation, Convert */
GtkWidget *page_import_new(App *app);
GtkWidget *page_schema_new(App *app);
GtkWidget *page_convert_new(App *app);
void app_load_csv(App *app, const char *path);
void csv_state_free(App *app);

/* page_binary.c — Binary Reader, Hex Viewer */
GtkWidget *page_reader_new(App *app);
GtkWidget *page_hex_new(App *app);
void app_open_binary(App *app, const char *path);
void bin_state_free(App *app);

/* tour.c — automated GUI walkthrough that presses the real buttons and saves
 * a PNG of the window after each step (GUI smoke test). */
void tour_start(App *app, const char *out_dir);

#endif /* GUI_APP_H */
