#include "panel.h"

static gboolean tb_syncing = FALSE;


typedef struct {
    gboolean group;
    gboolean hide_names;
    gboolean center;
} TaskbarCfg;

static TaskbarCfg g_tcfg = { FALSE, FALSE, FALSE };
static void (*g_on_change)(gpointer) = NULL;
static gpointer g_on_change_data = NULL;

static char *tcfg_ini_path(void) {
    return g_build_filename(g_get_user_config_dir(), "my-panel", "panel.ini", NULL);
}

void taskbar_cfg_load(void) {
    char *path = tcfg_ini_path();
    GKeyFile *kf = g_key_file_new();
    g_tcfg.group = FALSE;
    g_tcfg.hide_names = FALSE;
    g_tcfg.center = FALSE;

    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        g_tcfg.group = g_key_file_get_boolean(kf, "taskbar", "group", NULL);
        g_tcfg.hide_names = g_key_file_get_boolean(kf, "taskbar", "hide_names", NULL);
        g_tcfg.center = g_key_file_get_boolean(kf, "taskbar", "center", NULL);
    }
    g_key_file_free(kf);
    g_free(path);
}

static void taskbar_cfg_save(void) {
    char *path = tcfg_ini_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);
    g_key_file_set_boolean(kf, "taskbar", "group", g_tcfg.group);
    g_key_file_set_boolean(kf, "taskbar", "hide_names", g_tcfg.hide_names);
    g_key_file_set_boolean(kf, "taskbar", "center", g_tcfg.center);
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

void taskbar_cfg_set_listener(void (*cb)(gpointer), gpointer data) {
    g_on_change = cb;
    g_on_change_data = data;
}

gboolean taskbar_cfg_group(void) { return g_tcfg.group; }
gboolean taskbar_cfg_hide_names(void) { return g_tcfg.hide_names; }
gboolean taskbar_cfg_center(void) { return g_tcfg.center; }

static void notify_change(void) {
    taskbar_cfg_save();
    if (g_on_change) {
        g_on_change(g_on_change_data);
    }
}

static void on_group(GtkToggleButton *b, gpointer d) {
    (void)d;
    g_tcfg.group = gtk_toggle_button_get_active(b);
    notify_change();
}

static void on_hide(GtkToggleButton *b, gpointer d) {
    (void)d;
    g_tcfg.hide_names = gtk_toggle_button_get_active(b);
    notify_change();
}

static void on_center(GtkComboBox *c, gpointer d) {
    (void)d;
    g_tcfg.center = (gtk_combo_box_get_active(c) == 1);
    notify_change();
}

void taskbar_cfg_add_settings(GtkWidget *area) {
    GtkWidget *g_cb = gtk_check_button_new_with_label("Group windows by app");
    tb_syncing = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_cb), g_tcfg.group);
    tb_syncing = FALSE;
    g_signal_connect(g_cb, "toggled", G_CALLBACK(on_group), NULL);

    GtkWidget *h_cb = gtk_check_button_new_with_label("Hide window names");
    tb_syncing = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(h_cb), g_tcfg.hide_names);
    tb_syncing = FALSE;
    g_signal_connect(h_cb, "toggled", G_CALLBACK(on_hide), NULL);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(row), 8);
    GtkWidget *pos = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pos), "Left");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pos), "Center (Win11)");
    gtk_combo_box_set_active(GTK_COMBO_BOX(pos), g_tcfg.center ? 1 : 0);
    g_signal_connect(pos, "changed", G_CALLBACK(on_center), NULL);
    gtk_box_pack_start(GTK_BOX(row), gtk_label_new("Taskbar align"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(row), pos, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(area),
                       gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(area), g_cb, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(area), h_cb, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(area), row, FALSE, FALSE, 0);
}
