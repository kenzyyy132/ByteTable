/* ByteTable GUI — "Load demo dataset": one click opens a prepared file from
 * the demo/ folder (see demo/README.md). CSV demos also get their documented
 * schema, so the invalid file really shows its validation problems. */
#include <string.h>

#include "app.h"

/* BT_DEMO_DIR is set by the Makefile to the absolute path of demo/. */
#ifndef BT_DEMO_DIR
#define BT_DEMO_DIR "demo"
#endif

#define STUDENTS_SCHEMA "student_id:int32,name:string,faculty:string,city:string,level:int32,credits:int32,score:int32"
#define SALES_SCHEMA "order_id:int32,customer_id:int32,product_code:int32,quantity:int32," \
                     "unit_price_piastres:int32,total_piastres:int32,city:string,channel:string"

typedef struct {
    const char *file;
    const char *title;
    const char *description;
    const char *schema;   /* NULL for .btbl files: they carry their own schema */
    int page;             /* page to show after loading */
} DemoItem;

static const DemoItem DEMOS[DEMO_COUNT] = {
    {"students.csv", "Students", "Valid CSV, 12 records, 7 columns", STUDENTS_SCHEMA, PAGE_IMPORT},
    {"sales_large.csv", "Sales orders", "Larger CSV, 10,000 records: compare file sizes", SALES_SCHEMA, PAGE_IMPORT},
    {"students_invalid.csv", "Students with errors", "Invalid CSV: press Validate to see 7 problems", STUDENTS_SCHEMA, PAGE_SCHEMA},
    {"students.btbl", "students.btbl", "Valid binary table for the reader and hex inspector", NULL, PAGE_READER},
    {"students_corrupted.btbl", "students_corrupted.btbl", "Damaged binary: the last 9 bytes are missing", NULL, PAGE_READER},
};

static char *demo_path(const char *file)
{
    const char *dir = g_file_test(BT_DEMO_DIR, G_FILE_TEST_IS_DIR) ? BT_DEMO_DIR : "demo";
    return g_build_filename(dir, file, NULL);
}

void demo_load(App *app, int index)
{
    const DemoItem *d = &DEMOS[index];
    char *path = demo_path(d->file);
    if (!g_file_test(path, G_FILE_TEST_IS_REGULAR)) {
        app_status(app, MSG_ERROR, "Demo file not found: %s. Run: bash demo/make_demo.sh", path);
        g_free(path);
        return;
    }
    if (d->schema == NULL) {
        app_open_binary(app, path);
    } else {
        app_load_csv(app, path);
        /* only if this file is now the loaded one (loading can fail) */
        if (app->csv_loaded && g_strcmp0(app->csv_path, path) == 0)
            app_apply_schema_text(app, d->schema);
    }
    app_show_page(app, d->page);
    g_free(path);
}

static void on_demo_clicked(GtkWidget *button, gpointer data)
{
    App *app = data;
    GtkWidget *popover = gtk_widget_get_ancestor(button, GTK_TYPE_POPOVER);
    if (popover != NULL)
        gtk_widget_hide(popover);
    demo_load(app, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "demo")));
}

/* A button that opens a small menu with the five demo files. */
GtkWidget *demo_menu_button_new(App *app, const char *cls, gboolean remember)
{
    GtkWidget *mb = gtk_menu_button_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(box), ui_icon("bt-suggest-symbolic", 16), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), gtk_label_new(remember ? "Demo" : "Load demo dataset"), FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(mb), box);
    ui_add_class(mb, cls);
    gtk_widget_set_tooltip_text(mb, "Open a prepared example file from the demo folder");

    GtkWidget *popover = gtk_popover_new(mb);
    ui_add_class(popover, "demo-menu");
    GtkWidget *list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    for (int i = 0; i < DEMO_COUNT; i++) {
        GtkWidget *b = gtk_button_new();
        gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
        ui_add_class(b, "demo-item");
        GtkWidget *text = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
        GtkWidget *title = ui_label(DEMOS[i].title, "demo-title", 0);
        if (DEMOS[i].schema == NULL)
            ui_add_class(title, "mono");
        gtk_box_pack_start(GTK_BOX(text), title, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(text), ui_label(DEMOS[i].description, "demo-desc", 0), FALSE, FALSE, 0);
        gtk_container_add(GTK_CONTAINER(b), text);
        g_object_set_data(G_OBJECT(b), "demo", GINT_TO_POINTER(i));
        g_signal_connect(b, "clicked", G_CALLBACK(on_demo_clicked), app);
        gtk_box_pack_start(GTK_BOX(list), b, FALSE, FALSE, 0);
        if (remember)
            app->demo_btn[i] = b;
        if (i == 2) /* CSV demos above, binary demos below */
            gtk_box_pack_start(GTK_BOX(list), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
    }
    gtk_widget_show_all(list);
    gtk_container_add(GTK_CONTAINER(popover), list);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(mb), popover);
    return mb;
}
