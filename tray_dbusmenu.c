#include "panel.h"

typedef struct {
    GDBusConnection *bus;
    char *dest;
    char *path;
    gint32 id;
} DbusMenuItemCtx;

static void dm_ctx_free(gpointer data, GClosure *closure) {
    (void)closure;
    DbusMenuItemCtx *c = (DbusMenuItemCtx *)data;
    g_free(c->dest);
    g_free(c->path);
    g_free(c);
}

static void on_dm_activate(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    DbusMenuItemCtx *c = (DbusMenuItemCtx *)user_data;
    g_dbus_connection_call(
        c->bus, c->dest, c->path, "com.canonical.dbusmenu", "Event",
        g_variant_new("(isvu)", c->id, "clicked",
                      g_variant_new_string(""), (guint32)0),
        NULL, G_DBUS_CALL_FLAGS_NONE, 500, NULL, NULL, NULL);
}

static void build_dm_children(GtkMenuShell *shell, GDBusConnection *bus,
                              const char *dest, const char *path,
                              GVariant *children) {
    GVariantIter iter;
    GVariant *child = NULL;
    g_variant_iter_init(&iter, children);

    while ((child = g_variant_iter_next_value(&iter)) != NULL) {
        GVariant *node = g_variant_get_variant(child);
        g_variant_unref(child);
        if (!node) {
            continue;
        }

        gint32 id = 0;
        GVariant *props = NULL;
        GVariant *sub = NULL;
        g_variant_get(node, "(i@a{sv}@av)", &id, &props, &sub);

        const char *label = NULL;
        const char *type = NULL;
        gboolean visible = TRUE;
        gboolean enabled = TRUE;
        g_variant_lookup(props, "label", "&s", &label);
        g_variant_lookup(props, "type", "&s", &type);
        g_variant_lookup(props, "visible", "b", &visible);
        g_variant_lookup(props, "enabled", "b", &enabled);

        if (visible) {
            if (g_strcmp0(type, "separator") == 0) {
                gtk_menu_shell_append(shell, gtk_separator_menu_item_new());
            } else if (label && *label) {
                GtkWidget *mi = gtk_menu_item_new_with_mnemonic(label);
                gtk_widget_set_sensitive(mi, enabled);
                if (sub && g_variant_n_children(sub) > 0) {
                    GtkWidget *sm = gtk_menu_new();
                    build_dm_children(GTK_MENU_SHELL(sm), bus, dest, path, sub);
                    gtk_menu_item_set_submenu(GTK_MENU_ITEM(mi), sm);
                } else {
                    DbusMenuItemCtx *ctx = g_new0(DbusMenuItemCtx, 1);
                    ctx->bus = bus;
                    ctx->dest = g_strdup(dest);
                    ctx->path = g_strdup(path);
                    ctx->id = id;
                    g_signal_connect_data(mi, "activate",
                                          G_CALLBACK(on_dm_activate),
                                          ctx, dm_ctx_free, 0);
                }
                gtk_menu_shell_append(shell, mi);
            }
        }

        if (props) {
            g_variant_unref(props);
        }
        if (sub) {
            g_variant_unref(sub);
        }
        g_variant_unref(node);
    }
}

gboolean sni_popup_dbusmenu(GDBusConnection *bus, const char *dest,
                            const char *menu_path, const GdkEvent *ev) {
    if (!bus || !dest || !menu_path || !*menu_path || g_strcmp0(menu_path, "/") == 0) {
        return FALSE;
    }

    GVariant *ats = g_dbus_connection_call_sync(
        bus, dest, menu_path, "com.canonical.dbusmenu", "AboutToShow",
        g_variant_new("(i)", 0), G_VARIANT_TYPE("(b)"),
        G_DBUS_CALL_FLAGS_NONE, 250, NULL, NULL);
    if (ats) {
        g_variant_unref(ats);
    }

    const char *want[] = { "label", "type", "visible", "enabled", NULL };
    GVariant *res = g_dbus_connection_call_sync(
        bus, dest, menu_path, "com.canonical.dbusmenu", "GetLayout",
        g_variant_new("(ii^as)", 0, 2, want),
        G_VARIANT_TYPE("(u(ia{sv}av))"),
        G_DBUS_CALL_FLAGS_NONE, 400, NULL, NULL);
    if (!res) {
        return FALSE;
    }

    GVariant *root_children = NULL;
    g_variant_get(res, "(u(i@a{sv}@av))", NULL, NULL, NULL, &root_children);

    GtkWidget *menu = gtk_menu_new();
    g_signal_connect(menu, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);
    if (root_children) {
        build_dm_children(GTK_MENU_SHELL(menu), bus, dest, menu_path, root_children);
        g_variant_unref(root_children);
    }
    g_variant_unref(res);

    GList *items = gtk_container_get_children(GTK_CONTAINER(menu));
    if (!items) {
        gtk_widget_destroy(menu);
        return FALSE;
    }
    g_list_free(items);

    gtk_widget_show_all(menu);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), ev);
    return TRUE;
}
