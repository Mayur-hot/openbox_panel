#include "taskbar_internal.h"
#include <gdk/gdkx.h>

static void on_cfg_changed(gpointer d) {
    tb_refresh((Taskbar *)d);
}

static GdkFilterReturn on_root_xevent(GdkXEvent *xe, GdkEvent *ev, gpointer d) {
    (void)ev;
    Taskbar *tb = (Taskbar *)d;
    XEvent *x = (XEvent *)xe;
    if (x->type == PropertyNotify && x->xproperty.window == tb->root) {
        Atom a = x->xproperty.atom;
        if (a == tb->client_list) {
            tb_refresh(tb);
        } else if (a == tb->active_win) {
            tb_update_active(tb);
        }
    }
    return GDK_FILTER_CONTINUE;
}

static void on_destroy(GtkWidget *w, gpointer d) {
    (void)w;
    Taskbar *tb = (Taskbar *)d;
    taskbar_cfg_set_listener(NULL, NULL);
    gdk_window_remove_filter(gdk_get_default_root_window(), on_root_xevent, tb);
    g_free(tb);
}

GtkWidget *taskbar_new(void) {
    taskbar_cfg_load();
    Taskbar *tb = g_new0(Taskbar, 1);
    tb->dpy = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
    tb->root = DefaultRootWindow(tb->dpy);

    tb->client_list = XInternAtom(tb->dpy, "_NET_CLIENT_LIST", False);
    tb->active_win = XInternAtom(tb->dpy, "_NET_ACTIVE_WINDOW", False);
    tb->net_name = XInternAtom(tb->dpy, "_NET_WM_NAME", False);
    tb->net_vis_name = XInternAtom(tb->dpy, "_NET_WM_VISIBLE_NAME", False);
    tb->utf8_str = XInternAtom(tb->dpy, "UTF8_STRING", False);
    tb->wm_state = XInternAtom(tb->dpy, "_NET_WM_STATE", False);
    tb->state_skip_tb = XInternAtom(tb->dpy, "_NET_WM_STATE_SKIP_TASKBAR", False);
    tb->state_hidden = XInternAtom(tb->dpy, "_NET_WM_STATE_HIDDEN", False);
    tb->state_max_v = XInternAtom(tb->dpy, "_NET_WM_STATE_MAXIMIZED_VERT", False);
    tb->state_max_h = XInternAtom(tb->dpy, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
    tb->win_type = XInternAtom(tb->dpy, "_NET_WM_WINDOW_TYPE", False);
    tb->type_dock = XInternAtom(tb->dpy, "_NET_WM_WINDOW_TYPE_DOCK", False);
    tb->type_desktop = XInternAtom(tb->dpy, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
    tb->close_win = XInternAtom(tb->dpy, "_NET_CLOSE_WINDOW", False);
    tb->wm_pid = XInternAtom(tb->dpy, "_NET_WM_PID", False);

    tb->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    taskbar_cfg_set_listener(on_cfg_changed, tb);
    g_signal_connect(tb->box, "destroy", G_CALLBACK(on_destroy), tb);

    GdkWindow *gdk_root = gdk_get_default_root_window();
    gdk_window_set_events(gdk_root,
                          gdk_window_get_events(gdk_root) | GDK_PROPERTY_CHANGE_MASK);
    gdk_window_add_filter(gdk_root, on_root_xevent, tb);

    tb_refresh(tb);
    return tb->box;
}
