#include "panel.h"
gboolean menu_cfg_is_pinned(const char *id);
guint menu_cfg_pinned_count(void);
#include <gio/gdesktopappinfo.h>
#include <string.h>

typedef struct {
    GDesktopAppInfo *info;
    char *name;
    char *search_blob;
} AppEntry;

static void app_entry_free(gpointer data) {
    AppEntry *e = (AppEntry *)data;
    if (!e) {
        return;
    }
    g_clear_object(&e->info);
    g_free(e->name);
    g_free(e->search_blob);
    g_free(e);
}

static int compare_app_entries(gconstpointer a, gconstpointer b) {
    const AppEntry *ea = *(const AppEntry *const *)a;
    const AppEntry *eb = *(const AppEntry *const *)b;
    return g_utf8_collate(ea->name, eb->name);
}

static void scan_desktop_dir(const char *dir_path, GHashTable *seen, GPtrArray *apps) {
    GDir *dir = g_dir_open(dir_path, 0, NULL);
    if (!dir) {
        return;
    }

    const char *fname = NULL;
    while ((fname = g_dir_read_name(dir)) != NULL) {
        if (!g_str_has_suffix(fname, ".desktop") || g_hash_table_contains(seen, fname)) {
            continue;
        }

        char *full = g_build_filename(dir_path, fname, NULL);
        GDesktopAppInfo *info = g_desktop_app_info_new_from_filename(full);
        g_free(full);
        if (!info) {
            continue;
        }

        if (g_desktop_app_info_get_nodisplay(info) ||
            g_desktop_app_info_get_is_hidden(info) ||
            (!g_app_info_should_show(G_APP_INFO(info)) &&
             !g_desktop_app_info_get_show_in(info, "XFCE"))) {
            g_hash_table_add(seen, g_strdup(fname));
            g_object_unref(info);
            continue;
        }

        const char *name = g_app_info_get_display_name(G_APP_INFO(info));
        const char *desc = g_app_info_get_description(G_APP_INFO(info));
        const char *exec = g_app_info_get_executable(G_APP_INFO(info));
        if (!name) {
            g_object_unref(info);
            continue;
        }
        g_hash_table_add(seen, g_strdup(fname));

        char *raw = g_strdup_printf("%s %s %s", name, desc ? desc : "", exec ? exec : "");
        AppEntry *entry = g_new0(AppEntry, 1);
        entry->info = info;
        entry->name = g_strdup(name);
        entry->search_blob = g_utf8_strdown(raw, -1);
        g_free(raw);
        g_ptr_array_add(apps, entry);
    }

    g_dir_close(dir);
}

GPtrArray *menu_load_apps(void) {
    GPtrArray *apps = g_ptr_array_new_with_free_func(app_entry_free);
    GHashTable *seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);

    char *user_apps = g_build_filename(g_get_user_data_dir(), "applications", NULL);
    char *flatpak_user = g_build_filename(g_get_home_dir(),
                                          ".local/share/flatpak/exports/share/applications",
                                          NULL);
    const char *dirs[] = {
        user_apps,
        "/usr/local/share/applications",
        "/usr/share/applications",
        "/var/lib/snapd/desktop/applications",
        flatpak_user,
        "/var/lib/flatpak/exports/share/applications",
        NULL
    };

    for (int i = 0; dirs[i] != NULL; i++) {
        scan_desktop_dir(dirs[i], seen, apps);
    }

    g_free(user_apps);
    g_free(flatpak_user);
    g_hash_table_destroy(seen);
    g_ptr_array_sort(apps, compare_app_entries);
    return apps;
}

void menu_populate_list(GtkWidget *app_list, GPtrArray *apps,
                        const char *query, gboolean show_all) {
    GList *children = gtk_container_get_children(GTK_CONTAINER(app_list));
    for (GList *l = children; l != NULL; l = l->next) {
        gtk_widget_destroy(GTK_WIDGET(l->data));
    }
    g_list_free(children);

    char *needle = (query && *query) ? g_utf8_strdown(query, -1) : NULL;
    gboolean use_pins = (!needle && !show_all && menu_cfg_pinned_count() > 0);
    int shown = 0;

    for (guint i = 0; i < apps->len; i++) {
        AppEntry *entry = g_ptr_array_index(apps, i);
        const char *id = g_app_info_get_id(G_APP_INFO(entry->info));
        if (needle && !strstr(entry->search_blob, needle)) {
            continue;
        }
        if (use_pins && !menu_cfg_is_pinned(id)) {
            continue;
        }
        if (!needle && !show_all && !use_pins && shown >= 14) {
            break;
        }

        GtkWidget *row = gtk_list_box_row_new();
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_style_context_add_class(gtk_widget_get_style_context(box), "win7-app-row");

        GIcon *gicon = g_app_info_get_icon(G_APP_INFO(entry->info));
        GtkWidget *img = gicon
            ? gtk_image_new_from_gicon(gicon, GTK_ICON_SIZE_LARGE_TOOLBAR)
            : gtk_image_new_from_icon_name("application-x-executable",
                                           GTK_ICON_SIZE_LARGE_TOOLBAR);
        gtk_image_set_pixel_size(GTK_IMAGE(img), 24);

        GtkWidget *lbl = gtk_label_new(entry->name);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);

        gtk_box_pack_start(GTK_BOX(box), img, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(box), lbl, TRUE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(row), box);

        g_object_set_data(G_OBJECT(row), "app-info", entry->info);
        gtk_list_box_insert(GTK_LIST_BOX(app_list), row, -1);
        shown++;
    }

    g_free(needle);
    gtk_widget_show_all(app_list);

    GtkListBoxRow *first = gtk_list_box_get_row_at_index(GTK_LIST_BOX(app_list), 0);
    if (first) {
        gtk_list_box_select_row(GTK_LIST_BOX(app_list), first);
    }
}
