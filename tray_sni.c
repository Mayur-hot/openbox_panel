#include <string.h>
#include "panel.h"

gboolean sni_popup_dbusmenu(GDBusConnection *bus, const char *dest,
                            const char *menu_path, const GdkEvent *ev);


typedef struct {
    char *bus_name;
    char *owner;
    char *obj_path;
    char *key;
    char *title;
    char *icon_name;
    GtkWidget *btn;
    GtkWidget *img;
    guint sig_id;
} SniItem;

typedef struct {
    GPtrArray *items;
    void (*on_changed)(gpointer user_data);
    gpointer user_data;
    GDBusConnection *bus;
    guint owner_id;
    guint reg_id;
    guint watch_sub;
} SniHost;

static const char WATCHER_XML[] =
    "<node>"
    "  <interface name='org.kde.StatusNotifierWatcher'>"
    "    <method name='RegisterStatusNotifierItem'>"
    "      <arg type='s' name='service' direction='in'/>"
    "    </method>"
    "    <method name='RegisterStatusNotifierHost'>"
    "      <arg type='s' name='service' direction='in'/>"
    "    </method>"
    "    <property name='RegisteredStatusNotifierItems' type='as' access='read'/>"
    "    <property name='IsStatusNotifierHostRegistered' type='b' access='read'/>"
    "    <property name='ProtocolVersion' type='i' access='read'/>"
    "  </interface>"
    "</node>";

static void sni_set_image(GtkWidget *img, const char *icon) {
    if (icon && g_file_test(icon, G_FILE_TEST_IS_REGULAR)) {
        GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale(icon, 16, 16, TRUE, NULL);
        if (pb) {
            gtk_image_set_from_pixbuf(GTK_IMAGE(img), pb);
            g_object_unref(pb);
            return;
        }
    }
    const char *name = (icon && *icon) ? icon : "bluetooth";
    gtk_image_set_from_icon_name(GTK_IMAGE(img), name, GTK_ICON_SIZE_MENU);
    gtk_image_set_pixel_size(GTK_IMAGE(img), 16);
}

static void sni_item_free(gpointer data) {
    SniItem *it = (SniItem *)data;
    if (!it) {
        return;
    }
    GDBusConnection *bus = it->btn ? g_object_get_data(G_OBJECT(it->btn), "sni-bus") : NULL;
    if (bus && it->sig_id) {
        g_dbus_connection_signal_unsubscribe(bus, it->sig_id);
    }
    if (it->btn) {
        gtk_widget_destroy(it->btn);
    }
    g_free(it->bus_name);
    g_free(it->owner);
    g_free(it->obj_path);
    g_free(it->key);
    g_free(it->title);
    g_free(it->icon_name);
    g_free(it);
}

static char *sni_get_str(GDBusConnection *bus, const char *dest,
                         const char *path, const char *prop) {
    const char *ifaces[2] = {
        "org.kde.StatusNotifierItem",
        "org.ayatana.StatusNotifierItem"
    };
    for (int i = 0; i < 2; i++) {
        GVariant *res = g_dbus_connection_call_sync(
            bus, dest, path, "org.freedesktop.DBus.Properties", "Get",
            g_variant_new("(ss)", ifaces[i], prop),
            G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 250, NULL, NULL);
        if (!res) {
            continue;
        }
        GVariant *inner = NULL;
        g_variant_get(res, "(v)", &inner);
        char *out = (inner && g_variant_is_of_type(inner, G_VARIANT_TYPE_STRING))
            ? g_variant_dup_string(inner, NULL)
            : NULL;
        if (inner) {
            g_variant_unref(inner);
        }
        g_variant_unref(res);
        if (out && *out) {
            return out;
        }
        g_free(out);
    }
    return NULL;
}

static char *sni_owner_comm(GDBusConnection *bus, const char *dest) {
    GVariant *res = g_dbus_connection_call_sync(
        bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
        "org.freedesktop.DBus", "GetConnectionUnixProcessID",
        g_variant_new("(s)", dest),
        G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 250, NULL, NULL);
    if (!res) {
        return NULL;
    }
    guint32 pid = 0;
    g_variant_get(res, "(u)", &pid);
    g_variant_unref(res);
    if (!pid) {
        return NULL;
    }
    char *p = g_strdup_printf("/proc/%u/comm", pid);
    char *comm = NULL;
    if (g_file_get_contents(p, &comm, NULL, NULL) && comm) {
        g_strstrip(comm);
    }
    g_free(p);
    return (comm && *comm) ? comm : (g_free(comm), NULL);
}

static void sni_refresh_meta(GDBusConnection *bus, SniItem *it);

static gboolean on_sni_query_tooltip(GtkWidget *w, gint x, gint y,
                                     gboolean kb, GtkTooltip *tip,
                                     gpointer user_data) {
    (void)x;
    (void)y;
    (void)kb;
    SniItem *it = (SniItem *)user_data;
    if (!it->title || !*it->title || it->title[0] == ':') {
        GDBusConnection *bus = g_object_get_data(G_OBJECT(w), "sni-bus");
        if (bus) {
            sni_refresh_meta(bus, it);
        }
    }
    if (!it->title || !*it->title) {
        return FALSE;
    }
    gtk_tooltip_set_text(tip, it->title);
    GtkAllocation alloc;
    gtk_widget_get_allocation(w, &alloc);
    gtk_tooltip_set_tip_area(tip, &alloc);
    return TRUE;
}


static void on_sni_item_signal(GDBusConnection *bus, const char *sender,
                               const char *path, const char *iface,
                               const char *sig, GVariant *params,
                               gpointer user_data) {
    (void)sender;
    (void)path;
    (void)iface;
    (void)params;
    SniItem *it = (SniItem *)user_data;
    if (g_strcmp0(sig, "NewIcon") == 0 || g_strcmp0(sig, "NewToolTip") == 0) {
        sni_refresh_meta(bus, it);
    } else if (FALSE) {
        /* handled by sni_refresh_meta above */
    } else if (g_strcmp0(sig, "NewTitle") == 0) {
        char *title = sni_get_str(bus, it->bus_name, it->obj_path, "Title");
        if (title && *title) {
            g_free(it->title);
            it->title = title;
            gtk_widget_set_has_tooltip(it->btn, TRUE);
    g_signal_connect(it->btn, "query-tooltip", G_CALLBACK(on_sni_query_tooltip), it);
        } else {
            g_free(title);
        }
    }
}

static char *sni_get_obj_path(GDBusConnection *bus, const char *dest,
                              const char *path, const char *prop) {
    const char *ifaces[2] = {
        "org.kde.StatusNotifierItem",
        "org.ayatana.StatusNotifierItem"
    };
    for (int i = 0; i < 2; i++) {
        GVariant *res = g_dbus_connection_call_sync(
            bus, dest, path, "org.freedesktop.DBus.Properties", "Get",
            g_variant_new("(ss)", ifaces[i], prop),
            G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 250, NULL, NULL);
        if (!res) {
            continue;
        }
        GVariant *inner = NULL;
        g_variant_get(res, "(v)", &inner);
        char *out = (inner && g_variant_is_of_type(inner, G_VARIANT_TYPE_OBJECT_PATH))
            ? g_variant_dup_string(inner, NULL)
            : NULL;
        if (inner) {
            g_variant_unref(inner);
        }
        g_variant_unref(res);
        if (out && *out) {
            return out;
        }
        g_free(out);
    }
    return NULL;
}

static char *sni_get_tooltip(GDBusConnection *bus, const char *dest, const char *path) {
    const char *ifaces[2] = {
        "org.kde.StatusNotifierItem",
        "org.ayatana.StatusNotifierItem"
    };
    for (int i = 0; i < 2; i++) {
        GVariant *res = g_dbus_connection_call_sync(
            bus, dest, path, "org.freedesktop.DBus.Properties", "Get",
            g_variant_new("(ss)", ifaces[i], "ToolTip"),
            G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 250, NULL, NULL);
        if (!res) {
            continue;
        }
        GVariant *inner = NULL;
        g_variant_get(res, "(v)", &inner);
        char *out = NULL;
        if (inner && g_variant_is_of_type(inner, G_VARIANT_TYPE("(sa(iiay)ss)"))) {
            const char *tt_title = NULL, *tt_body = NULL;
            g_variant_get(inner, "(&s@a(iiay)&s&s)", NULL, NULL, &tt_title, &tt_body);
            if (tt_title && *tt_title && tt_body && *tt_body) {
                out = g_strdup_printf("%s\n%s", tt_title, tt_body);
            } else if (tt_title && *tt_title) {
                out = g_strdup(tt_title);
            } else if (tt_body && *tt_body) {
                out = g_strdup(tt_body);
            }
        }
        if (inner) {
            g_variant_unref(inner);
        }
        g_variant_unref(res);
        if (out && *out) {
            return out;
        }
        g_free(out);
    }
    return NULL;
}

static void free_sni_px(guchar *px, gpointer d) { (void)d; g_free(px); }

static gboolean sni_try_pixmap(GDBusConnection *bus, const char *dest,
                               const char *path, GtkWidget *img) {
    GVariant *res = g_dbus_connection_call_sync(
        bus, dest, path, "org.freedesktop.DBus.Properties", "Get",
        g_variant_new("(ss)", "org.kde.StatusNotifierItem", "IconPixmap"),
        G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 250, NULL, NULL);
    if (!res) {
        return FALSE;
    }
    GVariant *inner = NULL;
    g_variant_get(res, "(v)", &inner);
    gboolean ok = FALSE;
    if (inner && g_variant_is_of_type(inner, G_VARIANT_TYPE("a(iiay)"))) {
        GVariantIter it;
        gint32 w = 0, h = 0;
        GVariant *bytes = NULL;
        g_variant_iter_init(&it, inner);
        while (g_variant_iter_next(&it, "(ii@ay)", &w, &h, &bytes)) {
            gsize n = 0;
            const guchar *argb = g_variant_get_fixed_array(bytes, &n, 1);
            if (w > 0 && h > 0 && n == (gsize)w * (gsize)h * 4) {
                guchar *rgba = g_malloc(n);
                for (gsize i = 0; i < (gsize)w * (gsize)h; i++) {
                    rgba[i * 4 + 0] = argb[i * 4 + 1];
                    rgba[i * 4 + 1] = argb[i * 4 + 2];
                    rgba[i * 4 + 2] = argb[i * 4 + 3];
                    rgba[i * 4 + 3] = argb[i * 4 + 0];
                }
                GdkPixbuf *full = gdk_pixbuf_new_from_data(
                    rgba, GDK_COLORSPACE_RGB, TRUE, 8, w, h, w * 4, free_sni_px, NULL);
                GdkPixbuf *scaled = gdk_pixbuf_scale_simple(full, 16, 16, GDK_INTERP_BILINEAR);
                g_object_unref(full);
                gtk_image_set_from_pixbuf(GTK_IMAGE(img), scaled);
                g_object_unref(scaled);
                g_variant_unref(bytes);
                ok = TRUE;
                break;
            }
            g_variant_unref(bytes);
        }
    }
    if (inner) {
        g_variant_unref(inner);
    }
    g_variant_unref(res);
    return ok;
}

static void sni_refresh_meta(GDBusConnection *bus, SniItem *it) {
    char *icon = sni_get_str(bus, it->bus_name, it->obj_path, "IconName");
    if (icon && *icon) {
        g_free(it->icon_name);
        it->icon_name = icon;
        sni_set_image(it->img, it->icon_name);
    } else {
        g_free(icon);
        if (!sni_try_pixmap(bus, it->bus_name, it->obj_path, it->img)) {
            sni_set_image(it->img, it->icon_name);
        }
    }

    char *tip = sni_get_tooltip(bus, it->bus_name, it->obj_path);
    if (!tip || !*tip) {
        g_free(tip);
        tip = sni_get_str(bus, it->bus_name, it->obj_path, "Title");
    }
    if (!tip || !*tip) {
        g_free(tip);
        tip = sni_get_str(bus, it->bus_name, it->obj_path, "XAyatanaLabel");
    }
    if (!tip || !*tip) {
        g_free(tip);
        tip = sni_get_str(bus, it->bus_name, it->obj_path, "Id");
    }
    if ((!tip || !*tip || tip[0] == ':') && it->obj_path && it->obj_path[0] == '/') {
        const char *base = strrchr(it->obj_path, '/');
        if (base && base[1] && g_strcmp0(base + 1, "StatusNotifierItem") != 0) {
            g_free(tip);
            tip = g_strdup(base + 1);
        }
    }
    if (!tip || !*tip || tip[0] == ':') {
        char *comm = sni_owner_comm(bus, it->bus_name);
        if (comm) {
            g_free(tip);
            tip = g_str_has_prefix(comm, "blueman") ? g_strdup("Bluetooth") : comm;
            if (tip != comm) {
                g_free(comm);
            }
        }
    }
    if (tip && *tip) {
        g_free(it->title);
        it->title = tip;
    } else {
        g_free(tip);
    }
}

static gboolean on_sni_button_press(GtkWidget *w, GdkEventButton *ev, gpointer user_data) {
    if (ev->type != GDK_BUTTON_PRESS || ev->button != GDK_BUTTON_SECONDARY) {
        return GDK_EVENT_PROPAGATE;
    }
    SniItem *it = (SniItem *)user_data;
    GDBusConnection *bus = g_object_get_data(G_OBJECT(w), "sni-bus");
    if (bus) {
        char *mpath = sni_get_obj_path(bus, it->bus_name, it->obj_path, "Menu");
        gboolean opened = sni_popup_dbusmenu(bus, it->bus_name, mpath, (const GdkEvent *)ev);
        g_free(mpath);
        if (!opened) {
            g_dbus_connection_call(
                bus, it->bus_name, it->obj_path, "org.kde.StatusNotifierItem",
                "ContextMenu",
                g_variant_new("(ii)", (gint)ev->x_root, (gint)ev->y_root),
                NULL, G_DBUS_CALL_FLAGS_NONE, 500, NULL, NULL, NULL);
        }
    }
    return GDK_EVENT_STOP;
}

static void on_sni_clicked(GtkButton *btn, gpointer user_data) {
    SniItem *it = (SniItem *)user_data;
    GDBusConnection *bus = g_object_get_data(G_OBJECT(btn), "sni-bus");
    if (!bus) {
        return;
    }
    g_dbus_connection_call(
        bus, it->bus_name, it->obj_path, "org.kde.StatusNotifierItem",
        "Activate", g_variant_new("(ii)", 0, 0), NULL,
        G_DBUS_CALL_FLAGS_NONE, 500, NULL, NULL, NULL);
}

static void sni_add_service(SniHost *sh, const char *sender, const char *svc) {
    const char *dest = sender;
    const char *path = "/StatusNotifierItem";

    if (svc && svc[0] == '/') {
        path = svc;
    } else if (svc && *svc) {
        dest = svc;
    }
    if (!dest) {
        return;
    }

    for (guint i = 0; i < sh->items->len; i++) {
        SniItem *ex = g_ptr_array_index(sh->items, i);
        if ((g_strcmp0(ex->bus_name, dest) == 0 ||
             (sender && g_strcmp0(ex->owner, sender) == 0)) &&
            g_strcmp0(ex->obj_path, path) == 0) {
            return;
        }
    }

    char *id = sni_get_str(sh->bus, dest, path, "Id");
    char *title = sni_get_str(sh->bus, dest, path, "Title");
    char *icon = sni_get_str(sh->bus, dest, path, "IconName");

    SniItem *it = g_new0(SniItem, 1);
    it->bus_name = g_strdup(dest);
    it->owner = g_strdup(sender ? sender : dest);
    it->obj_path = g_strdup(path);
    char *key_id = (id && *id) ? g_strdup(id) : sni_owner_comm(sh->bus, dest);
    if (key_id && g_str_has_prefix(key_id, "blueman")) {
        g_free(key_id);
        key_id = g_strdup("blueman");
    }
    it->key = g_strdup_printf("sni:%s", (key_id && *key_id) ? key_id : dest);
    g_free(key_id);
    it->title = (title && *title) ? title : g_strdup((id && *id) ? id : dest);
    it->icon_name = (icon && *icon) ? icon : g_strdup("application-x-executable");
    g_free(id);

    it->btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(it->btn), GTK_RELIEF_NONE);
    gtk_widget_set_tooltip_text(it->btn, it->title);
    gtk_style_context_add_class(gtk_widget_get_style_context(it->btn), "tray-btn");

    it->img = gtk_image_new();
    sni_refresh_meta(sh->bus, it);
    gtk_container_add(GTK_CONTAINER(it->btn), it->img);
    it->sig_id = g_dbus_connection_signal_subscribe(
        sh->bus, it->owner, "org.kde.StatusNotifierItem",
        NULL, it->obj_path, NULL, G_DBUS_SIGNAL_FLAGS_NONE,
        on_sni_item_signal, it, NULL);

    g_object_set_data(G_OBJECT(it->btn), "sni-bus", sh->bus);
    g_object_ref_sink(it->btn);
    g_signal_connect(it->btn, "clicked", G_CALLBACK(on_sni_clicked), it);
    g_signal_connect(it->btn, "button-press-event", G_CALLBACK(on_sni_button_press), it);

    g_ptr_array_add(sh->items, it);
    sh->on_changed(sh->user_data);
}

static void on_name_owner_changed(GDBusConnection *bus, const char *sender,
                                  const char *path, const char *iface,
                                  const char *sig, GVariant *params,
                                  gpointer user_data) {
    (void)bus;
    (void)sender;
    (void)path;
    (void)iface;
    (void)sig;
    SniHost *sh = (SniHost *)user_data;
    const char *name = NULL, *old_o = NULL, *new_o = NULL;
    g_variant_get(params, "(&s&s&s)", &name, &old_o, &new_o);
    if (!new_o || *new_o) {
        return;
    }

    gboolean removed = FALSE;
    for (gint i = (gint)sh->items->len - 1; i >= 0; i--) {
        SniItem *it = g_ptr_array_index(sh->items, (guint)i);
        if (g_strcmp0(it->bus_name, name) == 0 ||
            g_strcmp0(it->owner, name) == 0) {
            g_ptr_array_remove_index(sh->items, (guint)i);
            removed = TRUE;
        }
    }
    if (removed) {
        sh->on_changed(sh->user_data);
    }
}

static void on_watcher_call(GDBusConnection *bus, const char *sender,
                            const char *path, const char *iface,
                            const char *method, GVariant *params,
                            GDBusMethodInvocation *inv, gpointer user_data) {
    (void)bus;
    (void)path;
    (void)iface;
    SniHost *sh = (SniHost *)user_data;
    if (g_strcmp0(method, "RegisterStatusNotifierItem") == 0) {
        const char *svc = NULL;
        g_variant_get(params, "(&s)", &svc);
        sni_add_service(sh, sender, svc);
    }
    g_dbus_method_invocation_return_value(inv, NULL);
}

static GVariant *on_watcher_prop(GDBusConnection *bus, const char *sender,
                                 const char *path, const char *iface,
                                 const char *prop, GError **err, gpointer user_data) {
    (void)bus;
    (void)sender;
    (void)path;
    (void)iface;
    (void)err;
    SniHost *sh = (SniHost *)user_data;

    if (g_strcmp0(prop, "IsStatusNotifierHostRegistered") == 0) {
        return g_variant_new_boolean(TRUE);
    }
    if (g_strcmp0(prop, "ProtocolVersion") == 0) {
        return g_variant_new_int32(0);
    }
    if (g_strcmp0(prop, "RegisteredStatusNotifierItems") == 0) {
        GVariantBuilder b;
        g_variant_builder_init(&b, G_VARIANT_TYPE("as"));
        for (guint i = 0; i < sh->items->len; i++) {
            SniItem *it = g_ptr_array_index(sh->items, i);
            g_variant_builder_add(&b, "s", it->bus_name);
        }
        return g_variant_builder_end(&b);
    }
    return NULL;
}

static void on_bus_acquired(GDBusConnection *bus, const char *name, gpointer user_data) {
    (void)name;
    SniHost *sh = (SniHost *)user_data;
    sh->bus = bus;

    static const GDBusInterfaceVTable vt = {
        on_watcher_call, on_watcher_prop, NULL, {0}
    };
    GDBusNodeInfo *node = g_dbus_node_info_new_for_xml(WATCHER_XML, NULL);
    sh->reg_id = g_dbus_connection_register_object(
        bus, "/StatusNotifierWatcher", node->interfaces[0], &vt, sh, NULL, NULL);
    g_dbus_node_info_unref(node);

    sh->watch_sub = g_dbus_connection_signal_subscribe(
        bus, "org.freedesktop.DBus", "org.freedesktop.DBus",
        "NameOwnerChanged", "/org/freedesktop/DBus", NULL,
        G_DBUS_SIGNAL_FLAGS_NONE, on_name_owner_changed, sh, NULL);
}

SniHost *sni_host_new(void (*on_changed)(gpointer), gpointer user_data) {
    SniHost *sh = g_new0(SniHost, 1);
    sh->items = g_ptr_array_new_with_free_func(sni_item_free);
    sh->on_changed = on_changed;
    sh->user_data = user_data;
    sh->owner_id = g_bus_own_name(
        G_BUS_TYPE_SESSION, "org.kde.StatusNotifierWatcher",
        G_BUS_NAME_OWNER_FLAGS_NONE, on_bus_acquired, NULL, NULL, sh, NULL);
    return sh;
}

guint sni_host_len(SniHost *sh) {
    return sh ? sh->items->len : 0;
}

void sni_host_get(SniHost *sh, guint i, const char **key,
                  const char **label, GtkWidget **widget) {
    SniItem *it = g_ptr_array_index(sh->items, i);
    *key = it->key;
    *label = it->title;
    *widget = it->btn;
}

void sni_host_free(SniHost *sh) {
    if (!sh) {
        return;
    }
    if (sh->bus && sh->watch_sub) {
        g_dbus_connection_signal_unsubscribe(sh->bus, sh->watch_sub);
    }
    if (sh->bus && sh->reg_id) {
        g_dbus_connection_unregister_object(sh->bus, sh->reg_id);
    }
    if (sh->owner_id) {
        g_bus_unown_name(sh->owner_id);
    }
    g_ptr_array_free(sh->items, TRUE);
    g_free(sh);
}
