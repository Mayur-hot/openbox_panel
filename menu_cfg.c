#include "panel.h"

typedef struct {
    GHashTable *pinned;
    int width;
    int height;
    gboolean show_right;
    guint save_timer;
} MenuCfg;

static MenuCfg g_mcfg = {0};

static char *mcfg_ini_path(void) {
    return g_build_filename(g_get_user_config_dir(), "my-panel", "panel.ini", NULL);
}

void menu_cfg_load(void) {
    if (!g_mcfg.pinned) {
        g_mcfg.pinned = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    } else {
        g_hash_table_remove_all(g_mcfg.pinned);
    }
    g_mcfg.width = 430;
    g_mcfg.height = 440;
    g_mcfg.show_right = TRUE;

    char *path = mcfg_ini_path();
    GKeyFile *kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        gsize len = 0;
        char **list = g_key_file_get_string_list(kf, "start_menu", "pinned", &len, NULL);
        if (list) {
            for (gsize i = 0; i < len; i++) {
                if (list[i] && *list[i]) {
                    g_hash_table_add(g_mcfg.pinned, g_strdup(list[i]));
                }
            }
            g_strfreev(list);
        }
        int w = g_key_file_get_integer(kf, "start_menu", "width", NULL);
        int h = g_key_file_get_integer(kf, "start_menu", "height", NULL);
        if (w >= 260 && w <= 900) {
            g_mcfg.width = w;
        }
        if (h >= 260 && h <= 900) {
            g_mcfg.height = h;
        }
        GError *err = NULL;
        gboolean sr = g_key_file_get_boolean(kf, "start_menu", "show_right", &err);
        if (!err) {
            g_mcfg.show_right = sr;
        }
        g_clear_error(&err);
    }
    g_key_file_free(kf);
    g_free(path);
}

void menu_cfg_save(void) {
    if (!g_mcfg.pinned) {
        menu_cfg_load();
    }
    char *path = mcfg_ini_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);

    GPtrArray *arr = g_ptr_array_new();
    if (g_mcfg.pinned) {
        GHashTableIter it;
        gpointer k;
        g_hash_table_iter_init(&it, g_mcfg.pinned);
        while (g_hash_table_iter_next(&it, &k, NULL)) {
            g_ptr_array_add(arr, k);
        }
    }
    if (arr->len > 0) {
        g_key_file_set_string_list(kf, "start_menu", "pinned",
                                   (const char *const *)arr->pdata, arr->len);
    } else {
        g_key_file_remove_key(kf, "start_menu", "pinned", NULL);
    }
    g_ptr_array_free(arr, TRUE);

    g_key_file_set_integer(kf, "start_menu", "width", g_mcfg.width);
    g_key_file_set_integer(kf, "start_menu", "height", g_mcfg.height);
    g_key_file_set_boolean(kf, "start_menu", "show_right", g_mcfg.show_right);
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

gboolean menu_cfg_is_pinned(const char *id) {
    return (g_mcfg.pinned && id) ? g_hash_table_contains(g_mcfg.pinned, id) : FALSE;
}

guint menu_cfg_pinned_count(void) {
    return g_mcfg.pinned ? g_hash_table_size(g_mcfg.pinned) : 0;
}

void menu_cfg_toggle_pin(const char *id) {
    if (!g_mcfg.pinned || !id || !*id) {
        return;
    }
    if (g_hash_table_contains(g_mcfg.pinned, id)) {
        g_hash_table_remove(g_mcfg.pinned, id);
    } else {
        g_hash_table_add(g_mcfg.pinned, g_strdup(id));
    }
    menu_cfg_save();
}

int menu_cfg_width(void) { return g_mcfg.width > 0 ? g_mcfg.width : 430; }
int menu_cfg_height(void) { return g_mcfg.height > 0 ? g_mcfg.height : 440; }
gboolean menu_cfg_show_right(void) { return g_mcfg.show_right; }

static gboolean flush_menu_cfg_save(gpointer d) {
    (void)d;
    g_mcfg.save_timer = 0;
    menu_cfg_save();
    return G_SOURCE_REMOVE;
}

static void schedule_menu_cfg_save(void) {
    if (g_mcfg.save_timer) {
        g_source_remove(g_mcfg.save_timer);
    }
    g_mcfg.save_timer = g_timeout_add(250, flush_menu_cfg_save, NULL);
}

static void on_w(GtkSpinButton *s, gpointer d) {
    (void)d;
    g_mcfg.width = gtk_spin_button_get_value_as_int(s);
    schedule_menu_cfg_save();
}

static void on_h(GtkSpinButton *s, gpointer d) {
    (void)d;
    g_mcfg.height = gtk_spin_button_get_value_as_int(s);
    schedule_menu_cfg_save();
}

static void on_sr(GtkToggleButton *b, gpointer d) {
    (void)d;
    g_mcfg.show_right = gtk_toggle_button_get_active(b);
    menu_cfg_save();
}

void menu_cfg_add_settings(GtkWidget *area) {
    if (!g_mcfg.pinned) {
        menu_cfg_load();
    }
    GtkWidget *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(r1), 8);
    GtkWidget *ws = gtk_spin_button_new_with_range(260, 900, 10);
    GtkWidget *hs = gtk_spin_button_new_with_range(260, 900, 10);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(ws), menu_cfg_width());
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(hs), menu_cfg_height());
    g_signal_connect(ws, "value-changed", G_CALLBACK(on_w), NULL);
    g_signal_connect(hs, "value-changed", G_CALLBACK(on_h), NULL);
    gtk_box_pack_start(GTK_BOX(r1), gtk_label_new("Menu size"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(r1), hs, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(r1), gtk_label_new("x"), FALSE, FALSE, 2);
    gtk_box_pack_end(GTK_BOX(r1), ws, FALSE, FALSE, 0);

    GtkWidget *r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(r2), 8);
    GtkWidget *cb = gtk_check_button_new_with_label("Show right column");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(cb), menu_cfg_show_right());
    g_signal_connect(cb, "toggled", G_CALLBACK(on_sr), NULL);
    gtk_box_pack_start(GTK_BOX(r2), cb, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(area), r1, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(area), r2, FALSE, FALSE, 0);
}
