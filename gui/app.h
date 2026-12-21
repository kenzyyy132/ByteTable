#ifndef GUI_APP_H
#define GUI_APP_H

/* ByteTable GTK 3 GUI. The GUI only displays data and calls the engine in
 * src/ (the same library the CLI uses). No engine logic lives here.
 *
 *   main.c         window shell: top bar, pill navigation, status bar, shortcuts
 *   ui.c           small reusable widgets (panels, notices, tables, ...)
 *   page_csv.c     Import, Schema & validation, Convert
 *   page_binary.c  Binary reader, Hex inspector
 *   demo.c         "Load demo dataset" menu (files in demo/)
 *   tour.c         automated walkthrough used as a GUI smoke test
 *   resources/     theme.css (all colors and spacing), logo and icons */

#include <stdint.h>
#include <gtk/gtk.h>

#include "btbl.h"
#include "csv.h"
#include "io_util.h"
#include "schema.h"
#include "validate.h"

#define PREVIEW_MAX_ROWS 1000          /* rows shown in table previews */
#define HEX_MAX_BYTES ((size_t)16384)  /* bytes rendered in the hex inspector */

enum { PAGE_IMPORT, PAGE_SCHEMA, PAGE_CONVERT, PAGE_READER, PAGE_HEX, PAGE_COUNT };
enum { STEP_SOURCE, STEP_VALIDATE, STEP_ENCODE, STEP_FILE, STEP_COUNT };
#define DEMO_COUNT 5   /* files in demo/ offered by "Load demo dataset" */

typedef enum { MSG_INFO, MSG_OK, MSG_ERROR } MsgKind;
typedef enum { VAL_NONE, VAL_OK, VAL_FAIL } ValState;  /* last validation result */

typedef enum { SOURCE, PARSE, CHECK_TYPES, TYPED, ENCODE, LAYOUT, SAVE, VERIFY, LESSONS } Lesson;

typedef struct {
    Lesson step;
    gboolean updating;
    GtkWidget *stack, *body, *scroll, *record, *field, *prev, *next, *restart, *explain, *cells[8];
    GtkWidget *jump[LESSONS], *bits;
    size_t offset, length, byte;
    uint8_t *source, *saved; /* owned CSV and verified read-back snapshots */
} Studio;

typedef struct {
    Studio studio;
    GtkWidget *window, *header, *stack;
    GtkAccelGroup *accel;
    GtkWidget *nav[PAGE_COUNT];
    GtkWidget *nav_state[PAGE_COUNT];   /* small check / error icon on a nav item */

    /* status bar: message + real facts about the loaded files */
    GtkWidget *status_bar, *status_icon, *status_label;
    GtkWidget *st_file, *st_shape, *st_valid, *st_format;

    /* ---- CSV side (owned) ---- */
    char *csv_path;            /* g_strdup */
    size_t csv_size;
    CsvTable csv;              /* csv_free */
    gboolean csv_loaded;
    BtTable table;             /* last successful validation, bt_table_free */
    gboolean table_ready;
    BtErrorList errors;
    ValState val_state;
    gboolean val_values_checked; /* the last validation reached the values (schema was usable) */

    /* import page */
    GtkWidget *imp_stack, *imp_name, *imp_path, *imp_size, *imp_size_sub, *imp_rows, *imp_cols,
              *imp_preview, *imp_note, *imp_continue;
    GtkWidget *imp_fields, *imp_types, *imp_total, *imp_ints, *imp_strings;
    size_t types[3]; /* strings, unused, integers (ring colors) */
    /* schema page */
    GtkWidget *sch_list, *sch_meta, *sch_ok_n, *sch_bad_n;
    /* one entry per header column: app_load_csv refuses a header above BT_MAX_COLUMNS */
    GtkWidget *sch_combo[BT_MAX_COLUMNS], *sch_check[BT_MAX_COLUMNS], *sch_row[BT_MAX_COLUMNS];
    size_t sch_count;
    size_t checks[3]; /* valid, with issues, unknown */
    GtkWidget *sch_ring, *sch_total, *sch_unknown, *sch_next;
    GtkWidget *val_verdict, *val_icon, *val_title, *val_text, *val_list, *val_count;
    /* convert page */
    GtkWidget *conv_entry, *conv_banner, *conv_chart, *conv_open_btn, *conv_summary;
    GtkWidget *conv_m_csv, *conv_m_csv_sub, *conv_m_bin, *conv_m_bin_sub, *conv_m_diff,
              *conv_m_diff_sub, *conv_m_shape;
    GtkWidget *step_box[STEP_COUNT], *step_sub[STEP_COUNT], *step_link[STEP_COUNT - 1];
    GtkWidget *conv_layers;
    size_t conv_csv_size, conv_bin_size;
    BtFileLayout conv_layout;
    gboolean conv_done;
    char *conv_out_path;       /* g_strdup */

    /* ---- binary side (owned) ---- */
    char *bin_path;            /* g_strdup */
    uint8_t *bin_bytes;        /* malloc (from bt_read_file), free() */
    size_t bin_len;
    BtTable bin;               /* bt_table_free */
    BtFileLayout layout;       /* all zero when the file is not valid BTBL */
    gboolean bin_ok;           /* bytes decoded successfully */
    char bin_error[BT_ERROR_MSG_SIZE];

    /* reader page */
    GtkWidget *rd_stack, *rd_name, *rd_path, *rd_format, *rd_size, *rd_rows, *rd_cols, *rd_bar,
              *rd_legend, *rd_schema, *rd_banner, *rd_preview, *rd_note;
    GtkWidget *rd_layers, *rd_total, *rd_schema_title;
    size_t regions[3]; /* schema, header, records (ring colors) */
    /* hex page */
    GtkWidget *hex_stack, *hex_split, *insp_panel, *hex_view, *hex_name, *hex_note, *hex_bar,
              *hex_legend, *hex_spin, *hex_of, *hex_rec_title, *hex_fields, *hex_byte_info;
    GtkWidget *hex_bits[8];
    size_t hex_sel;            /* selected byte offset, SIZE_MAX = none */

    /* buttons the automated walkthrough (tour.c) presses */
    GtkWidget *btn_suggest, *btn_validate, *btn_convert;
    GtkWidget *demo_btn[DEMO_COUNT];   /* items of the top-bar demo menu */
} App;

/* main.c — shell */
void app_status(App *app, MsgKind kind, const char *fmt, ...) G_GNUC_PRINTF(3, 4);
void app_show_page(App *app, int page);
void app_refresh_meta(App *app);          /* status bar facts + navigation step states */
void app_open_path(App *app, const char *path);

/* ui.c — reusable widgets (styling is in resources/theme.css) */
void ui_add_class(GtkWidget *w, const char *cls);
void ui_remove_class(GtkWidget *w, const char *cls);
void ui_set_class(GtkWidget *w, const char *cls, gboolean on);
GtkWidget *ui_label(const char *text, const char *cls, float xalign);
GtkWidget *ui_icon(const char *name, int pixels);
GtkWidget *ui_button(const char *icon, const char *text, const char *cls, const char *tooltip);
GtkWidget *ui_page(const char *title, const char *subtitle, GtkWidget *actions, GtkWidget **body);
GtkWidget *ui_panel(const char *title, GtkWidget **head_extra, GtkWidget **body, gboolean padded);
GtkWidget *ui_metric(const char *key, GtkWidget **value, GtkWidget **sub);
GtkWidget *ui_tile(const char *cls, int spacing);
GtkWidget *ui_bento(void);
GtkWidget *ui_notice_new(void);
void ui_notice_set(GtkWidget *notice, MsgKind kind, const char *text);
GtkWidget *ui_empty_state(const char *icon, const char *title, const char *text, GtkWidget *button);
void ui_clear_container(GtkWidget *container);
char *ui_size_text(size_t bytes);
/* "s" unless n is 1: "%zu record%s", n, PLURAL(n) prints "1 record" / "2 records" */
#define PLURAL(n) ((n) == 1 ? "" : "s")
void ui_set_size(GtkWidget *value, GtkWidget *sub, size_t bytes);
gboolean ui_color(GtkWidget *w, const char *token, GdkRGBA *out);
void ui_color_hex(GtkWidget *w, const char *token, char out[8]);
void ui_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r);
GtkWidget *ui_layout_bar_new(const BtFileLayout *layout);
void ui_layout_legend_set(GtkWidget *box, const BtFileLayout *layout);
GtkWidget *ui_table_view(void);
GtkWidget *ui_key(const char *title, const char *swatch, GtkWidget **value);
GtkWidget *ui_column(const char *name, size_t index, gboolean integer);

/* visuals.c — drawings backed by App data */
GtkWidget *ui_layers(const BtFileLayout *layout);
GtkWidget *ui_ring(size_t parts[3], GtkWidget **center);
GtkListStore *ui_table_store(GtkWidget *view, size_t ncols, char **titles);
void ui_table_add_row(GtkListStore *store, size_t number, size_t ncols, char **values);
void ui_table_attach(GtkWidget *view, GtkListStore *store);
char *ui_choose_file(App *app, const char *title, GtkFileChooserAction action,
                     const char *filter_name, const char *pattern, const char *suggested);

/* page_csv.c — Import, Schema & validation, Convert */
GtkWidget *page_import_new(App *app);
GtkWidget *page_schema_new(App *app);
GtkWidget *page_convert_new(App *app);
void app_load_csv(App *app, const char *path);
void app_open_csv_dialog(App *app);
GtkWidget *studio_wrap(App *app, GtkWidget *normal);
void studio_start(App *app);
void studio_reset(App *app);
void convert_refresh_steps(App *app);
gboolean app_apply_schema_text(App *app, const char *text);
void csv_state_free(App *app);

/* page_binary.c — Binary reader, Hex inspector */
GtkWidget *page_reader_new(App *app);
GtkWidget *page_hex_new(App *app);
gboolean app_open_binary(App *app, const char *path);
void app_open_binary_dialog(App *app);
size_t hex_record_offset(const App *app, size_t record);
void hex_select_byte(App *app, size_t offset);
void bin_state_free(App *app);

/* demo.c — prepared example files */
void demo_load(App *app, int index);
GtkWidget *demo_menu_button_new(App *app, const char *cls, gboolean remember);

/* tour.c — automated GUI walkthrough: presses the real buttons and saves a
 * PNG of the window after each step (GUI smoke test). */
void tour_start(App *app, const char *out_dir, const char *csv_path);

#endif /* GUI_APP_H */
