#include "panel.h"

GPtrArray *menu_load_apps(void);
void menu_populate_list(GtkWidget *app_list, GPtrArray *apps,
                        const char *query, gboolean show_all);
void menu_cfg_load(void);
int menu_cfg_width(void);
int menu_cfg_height(void);
gboolean menu_cfg_show_right(void);

struct StartMenu {
    GtkWidget *panel_win;
    const PanelState *state;
    GtkWidget *popup;
    GtkWidget *search_entry;
    GtkWidget *app_list;
    GPtrArray *apps;
    GtkWidget *all_btn;
    gboolean show_all;
};

typedef struct {
    StartMenu *sm;
    char *cmd;
} PlaceAction;

static void launch_app_row(StartMenu *sm, GtkListBoxRow *row) {
    GAppInfo *info = row ? g_object_get_data(G_OBJECT(row), "app-info") : NULL;
    gtk_widget_hide(sm->popup);
    while (gtk_events_pending()) {
        gtk_main_iteration();
    }
    if (!info) {
        return;
    }

    GError *err = NULL;
    GdkAppLaunchContext *ctx =
        gdk_display_get_app_launch_context(gdk_display_get_default());
    if (!g_app_info_launch(info, NULL, G_APP_LAUNCH_CONTEXT(ctx), &err)) {
        g_warning("Launch failed (%s): %s",
                  g_app_info_get_id(info),
                  err ? err->message : "unknown");
        g_clear_error(&err);
    }
    g_clear_object(&ctx);
}

static void on_row_activated(GtkListBox *box, GtkListBoxRow *row, gpointer user_data) {
    (void)box;
    launch_app_row((StartMenu *)user_data, row);
}

static void sync_all_btn(StartMenu *sm) {
    gtk_button_set_label(GTK_BUTTON(sm->all_btn),
                         sm->show_all ? "< Back" : "All Programs >");
}

static void on_all_programs_clicked(GtkButton *btn, gpointer d) {
    (void)btn;
    StartMenu *sm = (StartMenu *)d;
    sm->show_all = !sm->show_all;
    sync_all_btn(sm);
    menu_populate_list(sm->app_list, sm->apps,
                       gtk_entry_get_text(GTK_ENTRY(sm->search_entry)),
                       sm->show_all);
}

static void on_search_changed(GtkSearchEntry *entry, gpointer user_data) {
    StartMenu *sm = (StartMenu *)user_data;
    menu_populate_list(sm->app_list, sm->apps,
                       gtk_entry_get_text(GTK_ENTRY(entry)), sm->show_all);
}

static void on_search_activate(GtkEntry *entry, gpointer user_data) {
    (void)entry;
    StartMenu *sm = (StartMenu *)user_data;
    GtkListBoxRow *row = gtk_list_box_get_selected_row(GTK_LIST_BOX(sm->app_list));
    if (!row) {
        row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(sm->app_list), 0);
    }
    launch_app_row(sm, row);
}

static gboolean on_popup_key_press(GtkWidget *widget, GdkEventKey *event, gpointer user_data) {
    (void)user_data;
    if (event->keyval == GDK_KEY_Escape) {
        gtk_widget_hide(widget);
        return GDK_EVENT_STOP;
    }
    return GDK_EVENT_PROPAGATE;
}

static gboolean on_popup_focus_out(GtkWidget *widget, GdkEvent *event, gpointer user_data) {
    (void)event;
    (void)user_data;
    gtk_widget_hide(widget);
    return GDK_EVENT_PROPAGATE;
}

static void place_action_free(gpointer data, GClosure *closure) {
    (void)closure;
    PlaceAction *pa = (PlaceAction *)data;
    g_free(pa->cmd);
    g_free(pa);
}

static void on_place_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    PlaceAction *pa = (PlaceAction *)user_data;
    g_spawn_command_line_async(pa->cmd, NULL);
    gtk_widget_hide(pa->sm->popup);
}

static GtkWidget *make_place_btn(StartMenu *sm, const char *label,
                                 const char *icon_name, char *owned_cmd) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "win7-place-btn");

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *img = gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_MENU);
    GtkWidget *lbl = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(box), img, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), lbl, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(btn), box);

    PlaceAction *pa = g_new0(PlaceAction, 1);
    pa->sm = sm;
    pa->cmd = owned_cmd;
    g_signal_connect_data(btn, "clicked", G_CALLBACK(on_place_clicked),
                          pa, place_action_free, 0);
    return btn;
}

static GtkWidget *make_dir_btn(StartMenu *sm, const char *label,
                               const char *icon_name, const char *path) {
    char *quoted = g_shell_quote(path);
    char *cmd = g_strdup_printf("xdg-open %s", quoted);
    g_free(quoted);
    return make_place_btn(sm, label, icon_name, cmd);
}

StartMenu *start_menu_new(GtkWidget *panel_win, const PanelState *state) {
    menu_cfg_load();
    StartMenu *sm = g_new0(StartMenu, 1);
    sm->panel_win = panel_win;
    sm->state = state;
    sm->apps = menu_load_apps();

    sm->popup = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(sm->popup), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(sm->popup), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(sm->popup), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(sm->popup), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_window_set_keep_above(GTK_WINDOW(sm->popup), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(sm->popup), menu_cfg_width(), menu_cfg_height());
    gtk_style_context_add_class(gtk_widget_get_style_context(sm->popup), "menu");
    gtk_style_context_add_class(gtk_widget_get_style_context(sm->popup), "background");
    gtk_style_context_add_class(gtk_widget_get_style_context(sm->popup), "win7-popup");
    g_signal_connect(sm->popup, "key-press-event", G_CALLBACK(on_popup_key_press), sm);
    g_signal_connect(sm->popup, "focus-out-event", G_CALLBACK(on_popup_focus_out), sm);

    GtkWidget *columns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_container_add(GTK_CONTAINER(sm->popup), columns);

    GtkWidget *left = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_hexpand(left, TRUE);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scroll, TRUE);

    sm->app_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(sm->app_list), GTK_SELECTION_SINGLE);
    g_signal_connect(sm->app_list, "row-activated", G_CALLBACK(on_row_activated), sm);
    gtk_container_add(GTK_CONTAINER(scroll), sm->app_list);

    sm->search_entry = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(sm->search_entry), "Search programs...");
    g_signal_connect(sm->search_entry, "search-changed", G_CALLBACK(on_search_changed), sm);
    g_signal_connect(sm->search_entry, "activate", G_CALLBACK(on_search_activate), sm);

    sm->all_btn = gtk_button_new_with_label("All Programs >");
    gtk_button_set_relief(GTK_BUTTON(sm->all_btn), GTK_RELIEF_NONE);
    gtk_widget_set_halign(sm->all_btn, GTK_ALIGN_START);
    g_signal_connect(sm->all_btn, "clicked", G_CALLBACK(on_all_programs_clicked), sm);
    gtk_box_pack_start(GTK_BOX(left), scroll, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(left), sm->all_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(left), sm->search_entry, FALSE, FALSE, 0);

    GtkWidget *right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_size_request(right, 165, -1);

    GtkWidget *user_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *avatar = gtk_image_new_from_icon_name("avatar-default", GTK_ICON_SIZE_DND);
    GtkWidget *uname = gtk_label_new(g_get_user_name());
    gtk_label_set_xalign(GTK_LABEL(uname), 0.0f);
    gtk_box_pack_start(GTK_BOX(user_hdr), avatar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(user_hdr), uname, TRUE, TRUE, 0);

    const char *home = g_get_home_dir();
    const char *docs = g_get_user_special_dir(G_USER_DIRECTORY_DOCUMENTS);
    const char *dl = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);

    gtk_box_pack_start(GTK_BOX(right), user_hdr, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(right), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(right), make_dir_btn(sm, "Home", "user-home", home), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), make_dir_btn(sm, "Documents", "folder-documents", docs ? docs : home), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), make_dir_btn(sm, "Downloads", "folder-download", dl ? dl : home), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(right), make_place_btn(sm, "Settings", "preferences-system", g_strdup("xfce4-settings-manager")), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), make_place_btn(sm, "Appearance", "preferences-desktop-theme", g_strdup("xfce4-appearance-settings")), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(right), make_place_btn(sm, "Terminal", "utilities-terminal", g_strdup("x-terminal-emulator")), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(right), make_place_btn(sm, "Log Out", "system-log-out", g_strdup("openbox --exit")), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(right), make_place_btn(sm, "Shut Down", "system-shutdown", g_strdup("systemctl poweroff")), FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(columns), left, TRUE, TRUE, 0);
    if (menu_cfg_show_right()) {
        gtk_box_pack_start(GTK_BOX(columns), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(columns), right, FALSE, FALSE, 0);
    } else {
        gtk_widget_destroy(right);
    }

    menu_populate_list(sm->app_list, sm->apps, NULL, FALSE);
    return sm;
}

void start_menu_toggle(GtkButton *btn, gpointer user_data) {
    (void)btn;
    StartMenu *sm = (StartMenu *)user_data;
    if (gtk_widget_get_visible(sm->popup)) {
        gtk_widget_hide(sm->popup);
        return;
    }

    int px = 0, py = 0, pw = 0, ph = 0, pop_w = 0, pop_h = 0;
    sm->show_all = FALSE;
    sync_all_btn(sm);
    gtk_entry_set_text(GTK_ENTRY(sm->search_entry), "");
    menu_populate_list(sm->app_list, sm->apps, NULL, FALSE);
    gtk_widget_show_all(sm->popup);

    gtk_window_get_position(GTK_WINDOW(sm->panel_win), &px, &py);
    gtk_window_get_size(GTK_WINDOW(sm->panel_win), &pw, &ph);
    gtk_window_get_size(GTK_WINDOW(sm->popup), &pop_w, &pop_h);
    (void)pw;
    (void)pop_w;

    gtk_window_move(GTK_WINDOW(sm->popup), px, sm->state->bottom ? (py - pop_h) : (py + ph));
    gtk_window_present(GTK_WINDOW(sm->popup));
    gtk_widget_grab_focus(sm->search_entry);
}

void start_menu_free(StartMenu *sm) {
    if (!sm) {
        return;
    }
    if (sm->popup) {
        gtk_widget_destroy(sm->popup);
    }
    g_ptr_array_free(sm->apps, TRUE);
    g_free(sm);
}
