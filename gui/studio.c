/* Read-only lessons use the CSV snapshot, the validated table and bytes
 * read back after saving. Only the explicitly labelled save button writes. */
#include "app.h"

#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

static const char *titles[] = {
    "Read CSV", "Parse fields", "Check schema", "Typed value",
    "Binary encoding", "File layout", "Safe save", "Verify result"
};

static void render(App *a);

static void pack(GtkWidget *box, GtkWidget *child, gboolean expand)
{
    gtk_box_pack_start(GTK_BOX(box), child, expand, expand, 0);
}

static GtkWidget *row_box(GtkWidget *box)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    pack(box, row, FALSE);
    return row;
}

/* CSV bytes need not be valid UTF-8. Bound only the displayed text. */
static char *preview(const char *text, size_t n)
{
    size_t cut = MIN(n, 180);
    if (cut < n)
        while (cut && ((unsigned char)text[cut] & 0xc0) == 0x80)
            cut--;
    char *valid = g_utf8_make_valid(text, cut);
    char *result = g_strconcat(valid, cut < n ? "…" : "", NULL);
    g_free(valid);
    return result;
}

static GtkWidget *line(GtkWidget *box, const char *style, const char *format, ...)
    G_GNUC_PRINTF(3, 4);

static GtkWidget *line(GtkWidget *box, const char *style, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    char *text = g_strdup_vprintf(format, args);
    va_end(args);
    char *valid = g_utf8_make_valid(text, -1);
    GtkWidget *label = ui_label(valid, style, 0);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(label), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 45);
    pack(box, label, FALSE);
    g_free(text);
    g_free(valid);
    return label;
}

static GtkWidget *action(GtkWidget *box, const char *name, const char *style,
                         GCallback callback, App *a)
{
    GtkWidget *button = gtk_button_new_with_label(name);
    ui_add_class(button, style);
    g_signal_connect(button, "clicked", callback, a);
    pack(box, button, FALSE);
    return button;
}

static void card(GtkWidget *row, const char *color, const char *title, const char *value)
{
    GtkWidget *box = ui_tile(color, 6);
    line(box, "lesson-key", "%s", title);
    line(box, "lesson-value", "%s", value);
    pack(row, box, TRUE);
}

static void go_page(GtkButton *b, gpointer data)
{
    App *a = data;
    int page = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "page"));
    if (page == PAGE_READER || page == PAGE_HEX) {
        /* A saved result can be replaced by another program during a replay. */
        if (!app_open_binary(a, a->conv_out_path))
            return;
        if (!a->bin_ok || a->bin_len != a->conv_bin_size ||
            memcmp(a->bin_bytes, a->studio.saved, a->bin_len)) {
            app_show_page(a, PAGE_READER);
            app_status(a, MSG_ERROR, "File changed since verification. Reader shows current contents.");
            return;
        }
        if (page == PAGE_HEX) {
            size_t off = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(b), "offset"));
            hex_select_byte(a, off);
            if (off >= HEX_MAX_BYTES)
                app_status(a, MSG_INFO, "Byte %zu is beyond the 16 KiB Hex preview.", off);
        }
    }
    app_show_page(a, page);
}

static void link_to(App *a, GtkWidget *box, const char *title, int page, size_t offset)
{
    GtkWidget *b = action(box, title, "secondary", G_CALLBACK(go_page), a);
    g_object_set_data(G_OBJECT(b), "page", GINT_TO_POINTER(page));
    g_object_set_data(G_OBJECT(b), "offset", GSIZE_TO_POINTER(offset));
}

static void original(App *a, const CsvRow *row, const char *label)
{
    size_t n = row->end - row->start;
    char *raw = preview((const char *)a->studio.source + row->start, n);
    line(a->studio.body, "lesson-key", "%s   ·   line %zu   ·   %zu B before line ending", label, row->line, n);
    line(a->studio.body, "raw-code", "%s", raw);
    g_free(raw);
}

static void fields(App *a, const CsvRow *row, size_t selected, gboolean validate)
{
    GtkWidget *box = a->studio.body;
    if (validate) {
        line(box, "summary", "The schema assigns a type to each column. An integer needs digits after an optional sign. Empty values, extra characters and out-of-range numbers fail.");
        if (!a->table_ready) {
            line(box, "issue", "%zu problems • first reported error: %s", a->errors.total, a->errors.items[0].message);
            link_to(a, box, "Review schema", PAGE_SCHEMA, 0);
        }
    } else {
        original(a, row, "CSV record");
        line(box, "summary", "ST_FIELD_START chooses a path. ST_UNQUOTED ends at a separator. ST_QUOTED keeps commas and line breaks. ST_QUOTE_IN_QUOTED checks whether the next quote escapes the first.");
        line(box, "lesson-key", "Example   101,\"Kenzy, Amir\",95   →   3 fields. Only the two outside commas split the record.");
    }
    GtkWidget *view = ui_table_view();
    char *headers[] = {"Column", "Parsed text", "Expected type", "Result"};
    GtkListStore *store = ui_table_store(view, validate ? 4 : 2, headers);
    size_t count = MAX(row->count, a->sch_count);
    for (size_t c = 0; c < count; c++) {
        char *name = c < a->sch_count ? a->csv.rows[0].fields[c] : "(extra)";
        char *value = c < row->count ? row->fields[c] : "(missing)";
        char *type = "—";
        if (c < a->sch_count)
            type = gtk_combo_box_get_active(GTK_COMBO_BOX(a->sch_combo[c])) == 0 ? "int32" : "string";
        char *result = a->table_ready ? "Valid" : "Unconfirmed";
        for (size_t i = 0; i < a->errors.count; i++) {
            BtError *e = &a->errors.items[i];
            if (e->line == row->line && (e->column < 0 || e->column == (long)c)) {
                result = "Error";
                if (validate && i != 0 && (e->column == (long)c || (e->column < 0 && c == 0)))
                    line(box, "issue", "%s", e->message);
                break;
            }
        }
        char *short_value = preview(value, strlen(value));
        char *values[] = {name, short_value, type, result};
        ui_table_add_row(store, c + 1, validate ? 4 : 2, values);
        g_free(short_value);
    }
    ui_table_attach(view, store);
    GtkTreePath *path = gtk_tree_path_new_from_indices((int)selected, -1);
    gtk_tree_view_set_cursor(GTK_TREE_VIEW(view), path, NULL, FALSE);
    gtk_tree_path_free(path);
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_widget_set_size_request(scroll, -1, 203);
    gtk_container_add(GTK_CONTAINER(scroll), view);
    pack(box, scroll, TRUE);
}

static void bit_string(uint8_t byte, char bits[9])
{
    for (int i = 0; i < 8; i++)
        bits[i] = (byte & (1u << (7 - i))) ? '1' : '0';
    bits[8] = '\0';
}

static void show_byte(App *a)
{
    Studio *s = &a->studio;
    for (size_t i = 0; i < 8 && s->cells[i]; i++)
        ui_set_class(s->cells[i], "picked", i == s->byte % 8);
    size_t off = s->offset + s->byte;
    uint8_t byte = s->saved[off];
    char bits[9], text[128];
    bit_string(byte, bits);
    g_snprintf(text, sizeof text, "Offset %zu    •    0x%02X    •    %u    •    %s", off, byte, byte, bits);
    gtk_label_set_text(GTK_LABEL(s->bits), text);
}

static void select_byte(GtkButton *b, gpointer data)
{
    App *a = data;
    Studio *s = &a->studio;
    size_t index = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(b), "byte"));
    s->byte = s->byte / 8 * 8 + index;
    show_byte(a);
}

static void byte_window(GtkSpinButton *spin, gpointer data)
{
    App *a = data;
    a->studio.byte = (size_t)gtk_spin_button_get_value_as_int(spin) - 1;
    Studio *s = &a->studio;
    size_t base = s->byte / 8 * 8;
    for (size_t i = 0; i < 8; i++) {
        gboolean present = base + i < s->length;
        gtk_widget_set_visible(s->cells[i], present);
        if (present) {
            char hex[4];
            g_snprintf(hex, sizeof hex, "%02X", s->saved[s->offset + base + i]);
            gtk_button_set_label(GTK_BUTTON(s->cells[i]), hex);
            ui_set_class(s->cells[i], "prefix-cell", base + i < 2);
        }
    }
    show_byte(a);
}

static void encoding(App *a, const BtValue *v, gboolean integer)
{
    Studio *s = &a->studio;
    const uint8_t *p = s->saved + s->offset;
    if (integer) {
        char bits[4][9];
        for (int i = 0; i < 4; i++)
            bit_string(p[3-i], bits[i]);
        line(s->body, "raw-code", "0x%08X    %s %s %s %s", (unsigned)(uint32_t)v->i32,
             bits[0], bits[1], bits[2], bits[3]);
        line(s->body, "summary", "BTBL uses 8-bit bytes. An int32 needs four. The number above reads high bits first. On disk the least significant byte comes first. Shifting right by 8 moves the next byte down. & 0xFF keeps its lowest eight bits.");
    } else {
        line(s->body, "summary", "Length prefix   %02X %02X   •   %u payload bytes. The reader knows exactly how many bytes to copy, even for an empty string. No terminator is stored.", p[0], p[1], v->str_len);
    }
    if (s->length > 8) {
        GtkWidget *controls = row_box(s->body);
        line(controls, "lesson-key", "Jump to byte (1–%zu)", s->length);
        GtkWidget *spin = gtk_spin_button_new_with_range(1, s->length, 1);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), s->byte + 1);
        g_signal_connect(spin, "value-changed", G_CALLBACK(byte_window), a);
        pack(controls, spin, FALSE);
    }
    line(s->body, "lesson-key", "Select a stored byte to inspect its eight bits");
    GtkWidget *bytes = row_box(s->body);
    size_t start = s->byte / 8 * 8;
    for (size_t i = start; i < MIN(start + 8, s->length); i++) {
        char hex[4];
        g_snprintf(hex, sizeof hex, "%02X", p[i]);
        GtkWidget *b = action(bytes, hex, "byte-cell", G_CALLBACK(select_byte), a);
        ui_set_class(b, "prefix-cell", !integer && i < 2);
        s->cells[i] = b;
        g_object_set_data(G_OBJECT(b), "byte", GSIZE_TO_POINTER(i));
    }
    s->bits = line(s->body, "raw-code", "%s", "");
    show_byte(a);
}

static void typed_value(GtkWidget *box, const char *text, const BtValue *v, gboolean integer)
{
    if (!integer) {
        char *valid = preview(v->str ? v->str : "", v->str_len);
        line(box, "raw-code", "string   “%s”   ·   %u bytes", valid, v->str_len);
        line(box, "summary", "The typed table owns a copy. Length counts bytes, so a UTF-8 letter can occupy several bytes. The in-memory terminator is excluded.");
        g_free(valid);
        return;
    }
    line(box, "summary", "bt_parse_int32 consumes the optional sign first. The digits are consecutive in C, so subtracting '0' gives the digit. Each × 10 makes room for the next digit.");
    /* Replay only a value the engine has already accepted. */
    const char *p = text;
    if (*p == '+' || *p == '-')
        p++;
    long long value = 0;
    GString *trace = g_string_new(NULL);
    for (int i = 0; p[i] && i < 12; i++) {
        int digit = p[i] - '0';
        g_string_append_printf(trace, "'%c'     %lld × 10 + %d = %lld\n", p[i], value, digit, value * 10 + digit);
        value = value * 10 + digit;
        if (i == 11 && p[i + 1])
            g_string_append(trace, "… first 12 digits shown\n");
    }
    g_string_append_printf(trace, "Apply sign %c    →    %d", text[0] == '-' ? '-' : '+', v->i32);
    line(box, "raw-code", "%s", trace->str);
    g_string_free(trace, TRUE);
    line(box, "summary", "A wider accumulator checks the magnitude after each digit. The negative limit allows 2147483648. Positive values stop at 2147483647.");
}

static void compare_field(App *a, size_t r, size_t c)
{
    Studio *s = &a->studio;
    BtTable *t = &a->table;
    const BtValue *v = bt_table_cell_const(t, r, c);
    const char *text = a->csv.rows[r+1].fields[c];
    gboolean integer = t->schema.columns[c].type == BT_TYPE_INT32;
    char *short_text = preview(text, strlen(text));
    char *typed = integer ? g_strdup_printf("int32   %d", v->i32) : g_strdup_printf("string   “%s”", short_text);
    GtkWidget *cards = row_box(s->body);
    gtk_box_set_homogeneous(GTK_BOX(cards), TRUE);
    card(cards, "lesson-peach", "Parsed CSV text", *text ? short_text : "“”");
    card(cards, "hero-mint", "Typed value", typed);
    g_free(short_text);
    g_free(typed);
    s->length = btbl_field_size(t, r, c);
    if (a->conv_done) {
        s->offset = a->conv_layout.header_size + a->conv_layout.schema_size;
        for (size_t i = 0; i < r; i++)
            s->offset += btbl_row_size(t, i);
        for (size_t i = 0; i < c; i++)
            s->offset += btbl_field_size(t, r, i);
        GString *hex = g_string_new(NULL);
        for (size_t i = 0; i < MIN(8, s->length); i++)
            g_string_append_printf(hex, "%02X ", s->saved[s->offset+i]);
        if (s->length > 8)
            g_string_append(hex, "…");
        card(cards, "lesson-violet", "Stored bytes", hex->str);
        g_string_free(hex, TRUE);
        line(s->body, "lesson-key", "%zu B parsed payload   →   %zu B encoded   •   starts at byte %zu", strlen(text), s->length, s->offset);
    }
    if (s->step == TYPED)
        typed_value(s->body, text, v, integer);
    else {
        encoding(a, v, integer);
        link_to(a, row_box(s->body), "Inspect field in Hex", PAGE_HEX, s->offset);
    }
}

static void file_lesson(App *a)
{
    Studio *s = &a->studio;
    GtkWidget *box = s->body;
    BtFileLayout *l = &a->conv_layout;
    BtTable *t = &a->table;
    if (s->step == SAVE) {
        line(box, "lesson-key", "Implementation order   •   replay of a successful save, not a system call log");
        const char *steps[] = {
            "Check the destination path and reject an empty name.",
            "Compare paths and file identity to protect the input CSV.",
            "Validate and encode, then create a fresh .tmp with O_EXCL. Preserve existing permissions.",
            "Loop over write() until every byte is accepted. Retry interruptions.",
            "Call fsync() to request storage of the file contents.",
            "Check close() for delayed errors before publishing.",
            "Use rename() for atomic replacement, then try to sync the parent directory."
        };
        for (size_t i = 0; i < G_N_ELEMENTS(steps); i++)
            line(box, "save-step", "%02zu    %s", i + 1, steps[i]);
        return;
    }
    if (s->step == LAYOUT) {
        char h[96], schema[96], records[96];
        g_snprintf(h, sizeof h, "%zu B  ·  @0", l->header_size);
        g_snprintf(schema, sizeof schema, "%zu B  ·  @%zu", l->schema_size, l->header_size);
        g_snprintf(records, sizeof records, "%zu B  ·  @%zu", l->records_size, l->header_size + l->schema_size);
        GtkWidget *cards = row_box(box);
        gtk_box_set_homogeneous(GTK_BOX(cards), TRUE);
        card(cards, "lesson-peach", "Header", h);
        card(cards, "hero-mint", "Schema", schema);
        card(cards, "lesson-violet", "Records", records);
        line(box, "raw-code", "%zu + %zu + %zu = %zu B     •     CSV %zu B     •     %+lld B",
             l->header_size, l->schema_size, l->records_size, l->file_size, a->csv_size,
             (long long)l->file_size - (long long)a->csv_size);
        line(box, "summary", "Magic %.4s   •   v%u   •   %zu columns   •   %zu records. Four-byte integers and length prefixes plus metadata can outweigh removed CSV syntax.", (char *)s->saved, s->saved[4], t->schema.column_count, t->row_count);
        GtkWidget *links = row_box(box);
        link_to(a, links, "Header in Hex", PAGE_HEX, 0);
        link_to(a, links, "Schema in Hex", PAGE_HEX, l->header_size);
        if (l->records_size)
            link_to(a, links, "Records in Hex", PAGE_HEX, l->header_size + l->schema_size);
    } else {
        GtkWidget *banner = ui_tile("hero-mint", 6);
        line(banner, "hero-name", "All %zu values match", t->row_count * t->schema.column_count);
        line(banner, "hero-text", "%zu B read back   •   %zu records   •   %zu columns", l->file_size, t->row_count, t->schema.column_count);
        pack(box, banner, FALSE);
        line(box, "summary", "After decoding the file, ByteTable compared every column name and type, then each integer and every string length and byte.");
        GtkWidget *links = row_box(box);
        link_to(a, links, "Binary Reader", PAGE_READER, 0);
        link_to(a, links, "Inspect bytes", PAGE_HEX, 0);
        link_to(a, links, "Convert another file", PAGE_IMPORT, 0);
    }
    if (s->step == LAYOUT)
        line(box, "summary", "Record order follows the schema. Each int32 uses 4 bytes. Each string uses 2 length bytes followed by the payload.");
    line(box, "lesson-key", "Stored schema   •   type tag, name length in bytes, name");
    for (size_t c = 0; c < t->schema.column_count; c++) {
        const BtColumn *col = &t->schema.columns[c];
        line(box, "mono", "%02X    %02zX    %-16s   %s", (unsigned)col->type, strlen(col->name), col->name, bt_type_name(col->type));
    }
}

static void render(App *a)
{
    Studio *s = &a->studio;
    size_t r = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(s->record)) - 1;
    int c = gtk_combo_box_get_active(GTK_COMBO_BOX(s->field));
    const CsvRow *record = a->csv.row_count > 1 ? &a->csv.rows[r+1] : NULL;
    ui_clear_container(s->body);
    s->bits = NULL;
    memset(s->cells, 0, sizeof s->cells);
    GtkWidget *box = s->body;
    for (int i = 0; i < LESSONS; i++) {
        ui_set_class(s->jump[i], "current", i == (int)s->step);
        gtk_widget_set_sensitive(s->jump[i], i <= CHECK_TYPES || (i == TYPED && a->table_ready) || a->conv_done);
    }
    gtk_widget_set_sensitive(s->prev, s->step != SOURCE);
    gtk_widget_set_sensitive(s->next, s->step != CHECK_TYPES || a->table_ready);
    const char *next = s->step == VERIFY ? "Finish" : "Next step";
    if (s->step == TYPED && !a->conv_done)
        next = "Save & continue";
    gtk_button_set_label(GTK_BUTTON(s->next), next);
    line(box, "lesson-key", "%s    /    %02d OF 08", a->conv_done ? "READ-ONLY REPLAY" : "BEFORE SAVING", s->step + 1);
    line(box, "lesson-title", "%s", titles[s->step]);
    if (s->step == SOURCE) {
        GtkWidget *banner = ui_tile("hero-mint", 6);
        char *name = g_filename_display_basename(a->csv_path);
        line(banner, "hero-name", "%s", name);
        g_free(name);
        line(banner, "hero-text", "%zu B on disk    •    %zu records    •    %zu columns", a->csv_size, a->csv.row_count - 1, a->sch_count);
        pack(box, banner, FALSE);
        line(box, "summary", "The CSV file stores values as text. The program reads its bytes into memory before parsing the fields.");
        line(box, "lesson-key", "Input operations    open()   →   read() until EOF   →   close()");
        original(a, &a->csv.rows[0], "Header");
        if (record)
            original(a, record, "Selected record");
    } else if (s->step >= LAYOUT) {
        file_lesson(a);
    } else if (!record) {
        line(box, "summary", "Header only. There are no record values to inspect.");
        if (!a->table_ready)
            link_to(a, box, "Review schema", PAGE_SCHEMA, 0);
    } else if (s->step <= CHECK_TYPES) {
        fields(a, record, c, s->step == CHECK_TYPES);
        if (s->step == CHECK_TYPES && a->table_ready)
            link_to(a, box, "Review schema", PAGE_SCHEMA, 0);
    } else {
        compare_field(a, r, c);
    }
    if (s->step == TYPED && !a->conv_done)
        line(box, "lesson-key", "Save once to verify and replay   →   %s", gtk_entry_get_text(GTK_ENTRY(a->conv_entry)));
    if (s->step == ENCODE && !record)
        line(box, "summary", "Only header and schema bytes are stored.");
    gtk_widget_show_all(box);
    gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(s->scroll)), 0);
}

static void navigate(GtkWidget *button, gpointer data)
{
    App *a = data;
    Studio *s = &a->studio;
    if (button == s->prev)
        s->step--;
    else if (button == s->next) {
        if (s->step == VERIFY) {
            gtk_stack_set_visible_child_name(GTK_STACK(s->stack), "normal");
            return;
        }
        if (s->step == TYPED && !a->conv_done) {
            gtk_button_clicked(GTK_BUTTON(a->btn_convert));
            if (!a->conv_done)
                return; /* normal page has the real failure message */
            gtk_stack_set_visible_child_name(GTK_STACK(s->stack), "lesson");
            s->step = TYPED;
        }
        s->step++;
    } else if (button == s->restart)
        s->step = SOURCE;
    else {
        for (int i = 0; i < LESSONS; i++)
            if (s->jump[i] == button)
                s->step = i;
    }
    s->byte = 0;
    render(a);
}

static void selection_changed(GtkWidget *widget, gpointer data)
{
    (void)widget;
    App *a = data;
    Studio *s = &a->studio;
    if (!s->updating && !strcmp(gtk_stack_get_visible_child_name(GTK_STACK(s->stack)), "lesson")) {
        s->byte = 0;
        render(a);
    }
}

void studio_reset(App *a)
{
    Studio *s = &a->studio;
    free(s->saved);
    s->saved = NULL;
    s->bits = NULL;
    memset(s->cells, 0, sizeof s->cells);
    s->length = s->offset = s->byte = 0;
    gtk_stack_set_visible_child_name(GTK_STACK(s->stack), "normal");
    ui_clear_container(s->body);
}

void studio_start(App *a)
{
    Studio *s = &a->studio;
    s->updating = TRUE;
    s->step = SOURCE;
    s->byte = 0;
    size_t rows = a->csv.row_count - 1;
    gtk_spin_button_set_range(GTK_SPIN_BUTTON(s->record), 1, rows ? rows : 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(s->record), 1);
    gtk_widget_set_sensitive(s->record, rows > 0);
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(s->field));
    for (size_t i = 0; i < a->sch_count; i++) {
        char *name = preview(a->csv.rows[0].fields[i], strlen(a->csv.rows[0].fields[i]));
        char *short_name = g_utf8_substring(name, 0, MIN(14, g_utf8_strlen(name, -1)));
        char *label = g_strdup_printf("%zu  ·  %s", i+1, short_name);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(s->field), label);
        g_free(short_name);
        g_free(label);
        g_free(name);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(s->field), 0);
    s->updating = FALSE;
    gtk_stack_set_visible_child_name(GTK_STACK(s->stack), "lesson");
    render(a);
}

static void leave(GtkButton *b, gpointer data)
{
    (void)b;
    App *a = data;
    gtk_stack_set_visible_child_name(GTK_STACK(a->studio.stack), "normal");
}

GtkWidget *studio_wrap(App *a, GtkWidget *normal)
{
    Studio *s = &a->studio;
    s->stack = gtk_stack_new();
    gtk_stack_add_named(GTK_STACK(s->stack), normal, "normal");
    GtkWidget *controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    line(controls, "lesson-key", "Record");
    s->record = gtk_spin_button_new_with_range(1, 1, 1);
    gtk_entry_set_width_chars(GTK_ENTRY(s->record), 7);
    pack(controls, s->record, FALSE);
    line(controls, "lesson-key", "Field");
    s->field = gtk_combo_box_text_new();
    pack(controls, s->field, FALSE);
    g_signal_connect(s->record, "value-changed", G_CALLBACK(selection_changed), a);
    g_signal_connect(s->field, "changed", G_CALLBACK(selection_changed), a);
    GtkWidget *body;
    GtkWidget *page = ui_page("Conversion walkthrough", "Explore the real data one field at a time.", controls, &body);
    gtk_stack_add_named(GTK_STACK(s->stack), page, "lesson");
    GtkWidget *area = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    pack(body, area, TRUE);
    GtkWidget *rail = ui_tile("profile", 6);
    pack(area, rail, FALSE);
    for (int i = 0; i < LESSONS; i++) {
        char *text = g_strdup_printf("%02d    %s", i+1, titles[i]);
        s->jump[i] = action(rail, text, "lesson-step", G_CALLBACK(navigate), a);
        gtk_label_set_xalign(GTK_LABEL(gtk_bin_get_child(GTK_BIN(s->jump[i]))), 0);
        g_free(text);
    }
    GtkWidget *panel = ui_tile("comparison", 8);
    pack(area, panel, TRUE);
    s->scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s->scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    pack(panel, s->scroll, TRUE);
    s->body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_container_add(GTK_CONTAINER(s->scroll), s->body);
    GtkWidget *footer = row_box(body);
    action(footer, "Back to Convert", "secondary", G_CALLBACK(leave), a);
    s->restart = action(footer, "Restart explanation", "secondary", G_CALLBACK(navigate), a);
    pack(footer, gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), TRUE);
    s->prev = action(footer, "Previous step", "secondary", G_CALLBACK(navigate), a);
    s->next = action(footer, "Next step", "primary", G_CALLBACK(navigate), a);
    return s->stack;
}
