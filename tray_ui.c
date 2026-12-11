#include "tray_internal.h"

typedef struct {
    Tray *tr;
    char *key;
} ToggleKeyCtx;

static void place_icon(Tray *tr, GtkWidget *w, const char *key, guint *ov_idx) {
    gboolean hidden = g_hash_table_contains(tr->hidden_keys, key);
    GtkWidget *target = hidden ? tr->overflow_grid : tr->visible_box;
    GtkWidget *parent = gtk_widget_get_parent(w);

    if (parent != target) {
        g_object_ref(w);
        if (parent) {
            gtk_container_remove(GTK_CONTAINER(parent), w);
        }
        if (target == tr->visible_box) {
            gtk_box_pack_start(GTK_BOX(tr->visible_box), w, FALSE, FALSE, 1);
        } else {
            gtk_grid_attach(GTK_GRID(tr->overflow_grid), w,
                            (gint)(*ov_idx % 4), (gint)(*ov_idx / 4), 1, 1);
        }
        g_object_unref(w);
    }
    if (hidden) {
        (*ov_idx)++;
    }
}

void tray_relayout(Tray *tr) {
    guint ov_idx = 0;

    for (guint i = 0; i < tr->xembed->len; i++) {
        XEmbedItem *it = g_ptr_array_index(tr->xembed, i);
        place_icon(tr, it->widget, it->key, &ov_idx);
    }
    for (guint i = 0; i < sni_host_len(tr->sni); i++) {
        const char *key = NULL, *label = NULL;
        GtkWidget *w = NULL;
        sni_host_get(tr->sni, i, &key, &label, &w);
        place_icon(tr, w, key, &ov_idx);
    }

    gtk_button_set_label(GTK_BUTTON(tr->overflow_btn), tr->state->bottom ? "^" : "v");
    gtk_widget_show_all(tr->visible_box);
    gtk_widget_show_all(tr->overflow_grid);
}

static void toggle_key_free(gpointer data, GClosure *closure) {
    (void)closure;
    ToggleKeyCtx *c = (ToggleKeyCtx *)data;
    g_free(c->key);
    g_free(c);
}

static void on_icon_vis_changed(GtkComboBox *combo, gpointer user_data) {
    ToggleKeyCtx *c = (ToggleKeyCtx *)user_data;
    if (gtk_combo_box_get_active(combo) == 1) {
        g_hash_table_add(c->tr->hidden_keys, g_strdup(c->key));
    } else {
        g_hash_table_remove(c->tr->hidden_keys, c->key);
    }
    tray_save_hidden_keys(c->tr->hidden_keys);
    tray_relayout(c->tr);
}

static void add_row(GtkWidget *box, Tray *tr, const char *key, const char *label) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *lbl = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);

    GtkWidget *combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Show on bar");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Hide in popup");
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo),
                             g_hash_table_contains(tr->hidden_keys, key) ? 1 : 0);

    ToggleKeyCtx *ctx = g_new0(ToggleKeyCtx, 1);
    ctx->tr = tr;
    ctx->key = g_strdup(key);
    g_signal_connect_data(combo, "changed", G_CALLBACK(on_icon_vis_changed),
                          ctx, toggle_key_free, 0);

    gtk_box_pack_start(GTK_BOX(row), lbl, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(row), combo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);
}

void tray_open_customize(GtkButton *btn, gpointer user_data) {
    (void)btn;
    Tray *tr = (Tray *)user_data;
    gtk_widget_hide(tr->overflow_popup);

    GtkWidget *dlg = gtk_dialog_new_with_buttons(
        "Notification Area Icons", NULL, GTK_DIALOG_DESTROY_WITH_PARENT,
        "_Close", GTK_RESPONSE_CLOSE, NULL);
    gtk_window_set_default_size(GTK_WINDOW(dlg), 320, -1);

    GtkWidget *list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(list), 12);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))),
                       list, TRUE, TRUE, 0);

    GHashTable *seen = g_hash_table_new(g_str_hash, g_str_equal);
    for (guint i = 0; i < tr->xembed->len; i++) {
        XEmbedItem *it = g_ptr_array_index(tr->xembed, i);
        if (!g_hash_table_contains(seen, it->key)) {
            g_hash_table_add(seen, it->key);
            add_row(list, tr, it->key, it->label);
        }
    }
    for (guint i = 0; i < sni_host_len(tr->sni); i++) {
        const char *key = NULL, *label = NULL;
        GtkWidget *w = NULL;
        sni_host_get(tr->sni, i, &key, &label, &w);
        if (!g_hash_table_contains(seen, (gpointer)key)) {
            g_hash_table_add(seen, (gpointer)key);
            add_row(list, tr, key, label);
        }
    }
    if (g_hash_table_size(seen) == 0) {
        gtk_box_pack_start(GTK_BOX(list),
                           gtk_label_new("No active tray icons yet."),
                           FALSE, FALSE, 0);
    }
    g_hash_table_destroy(seen);

    gtk_widget_show_all(dlg);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}
