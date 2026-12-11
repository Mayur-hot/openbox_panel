#include "tray_internal.h"
#include <gtk/gtkx.h>
#include <gdk/gdkx.h>
#include <X11/Xatom.h>
#include <string.h>

static void xembed_item_free(gpointer data) {
    XEmbedItem *it = (XEmbedItem *)data;
    if (!it) {
        return;
    }
    g_free(it->key);
    g_free(it->label);
    g_free(it);
}

static char *xembed_client_key(Display *dpy, Window w, char **label_out) {
    char *res_name = NULL, *res_class = NULL;
    Atom type;
    int fmt;
    unsigned long n, after;
    unsigned char *data = NULL;

    GdkDisplay *gd = gdk_display_get_default();
    gdk_x11_display_error_trap_push(gd);
    int rc = XGetWindowProperty(dpy, w, XA_WM_CLASS, 0, 128, False, XA_STRING,
                                &type, &fmt, &n, &after, &data);
    if (gdk_x11_display_error_trap_pop(gd) == 0 && rc == Success && data) {
        if (n > 0) {
            res_name = g_strdup((const char *)data);
            size_t first = strlen((const char *)data) + 1;
            if (first < n) {
                res_class = g_strdup((const char *)(data + first));
            }
        }
        XFree(data);
    }

    const char *chosen = (res_class && *res_class) ? res_class
                       : (res_name && *res_name) ? res_name : NULL;
    char *key = chosen ? g_strdup_printf("xembed:%s", chosen)
                       : g_strdup_printf("xembed:0x%lx", (unsigned long)w);
    *label_out = g_strdup(chosen ? chosen : key);
    g_free(res_name);
    g_free(res_class);
    return key;
}

static gboolean on_socket_removed(GtkSocket *sock, gpointer user_data) {
    Tray *tr = (Tray *)user_data;
    for (guint i = 0; i < tr->xembed->len; i++) {
        XEmbedItem *it = g_ptr_array_index(tr->xembed, i);
        if (it->widget == GTK_WIDGET(sock)) {
            g_ptr_array_remove_index(tr->xembed, i);
            break;
        }
    }
    tray_relayout(tr);
    return FALSE;
}

static void tray_dock_client(Tray *tr, Window client) {
    char *label = NULL;
    char *key = xembed_client_key(tr->dpy, client, &label);

    GtkWidget *sock = gtk_socket_new();
    gtk_widget_set_size_request(sock, TRAY_ICON_SIZE, TRAY_ICON_SIZE);
    g_signal_connect(sock, "plug-removed", G_CALLBACK(on_socket_removed), tr);

    XEmbedItem *it = g_new0(XEmbedItem, 1);
    it->widget = sock;
    it->key = key;
    it->label = label;

    g_ptr_array_add(tr->xembed, it);
    tray_relayout(tr);
    gtk_widget_realize(sock);

    GdkDisplay *gd = gdk_display_get_default();
    gdk_x11_display_error_trap_push(gd);
    gtk_socket_add_id(GTK_SOCKET(sock), client);
    XMapRaised(tr->dpy, client);
    XFlush(tr->dpy);
    gdk_x11_display_error_trap_pop_ignored(gd);
}

GPtrArray *tray_xembed_list_new(void) {
    return g_ptr_array_new_with_free_func(xembed_item_free);
}

GdkFilterReturn tray_xembed_filter(GdkXEvent *xevent, GdkEvent *event, gpointer user_data) {
    (void)event;
    Tray *tr = (Tray *)user_data;
    XEvent *ev = (XEvent *)xevent;

    if (ev->type == ClientMessage &&
        ev->xclient.window == tr->mgr_win &&
        ev->xclient.message_type == tr->opcode_atom &&
        ev->xclient.data.l[1] == 0) {
        tray_dock_client(tr, (Window)ev->xclient.data.l[2]);
        return GDK_FILTER_REMOVE;
    }
    return GDK_FILTER_CONTINUE;
}
