#include "tray_internal.h"
#include <gdk/gdkx.h>
#include <X11/Xatom.h>
#include <string.h>

GPtrArray *tray_xembed_list_new(void);
GdkFilterReturn tray_xembed_filter(GdkXEvent *xevent, GdkEvent *event, gpointer user_data);

static void on_sni_changed(gpointer user_data) {
    tray_relayout((Tray *)user_data);
}

static void on_overflow_clicked(GtkButton *btn, gpointer user_data) {
    Tray *tr = (Tray *)user_data;
    if (gtk_widget_get_visible(tr->overflow_popup)) {
        gtk_widget_hide(tr->overflow_popup);
        return;
    }

    tray_relayout(tr);
    gtk_widget_show_all(tr->overflow_popup);

    int px = 0, py = 0, pw = 0, ph = 0, pop_w = 0, pop_h = 0;
    GtkAllocation alloc;
    gtk_window_get_position(GTK_WINDOW(tr->panel_win), &px, &py);
    gtk_window_get_size(GTK_WINDOW(tr->panel_win), &pw, &ph);
    gtk_window_get_size(GTK_WINDOW(tr->overflow_popup), &pop_w, &pop_h);
    gtk_widget_get_allocation(GTK_WIDGET(btn), &alloc);

    int x = px + alloc.x + (alloc.width / 2) - (pop_w / 2);
    if (x < px) {
        x = px;
    }
    if (x + pop_w > px + pw) {
        x = px + pw - pop_w;
    }
    gtk_window_move(GTK_WINDOW(tr->overflow_popup), x,
                    tr->state->bottom ? (py - pop_h) : (py + ph));
    gtk_window_present(GTK_WINDOW(tr->overflow_popup));
}

static gboolean on_overflow_focus_out(GtkWidget *w, GdkEvent *ev, gpointer user_data) {
    (void)ev;
    (void)user_data;
    gtk_widget_hide(w);
    return GDK_EVENT_PROPAGATE;
}

static void on_tray_destroy(GtkWidget *w, gpointer user_data) {
    (void)w;
    Tray *tr = (Tray *)user_data;
    gdk_window_remove_filter(NULL, tray_xembed_filter, tr);
    sni_host_free(tr->sni);
    if (tr->mgr_win != None) {
        if (XGetSelectionOwner(tr->dpy, tr->sel_atom) == tr->mgr_win) {
            XSetSelectionOwner(tr->dpy, tr->sel_atom, None, CurrentTime);
        }
        XDestroyWindow(tr->dpy, tr->mgr_win);
        XFlush(tr->dpy);
    }
    if (tr->overflow_popup) {
        gtk_widget_destroy(tr->overflow_popup);
    }
    g_hash_table_destroy(tr->hidden_keys);
    g_ptr_array_free(tr->xembed, TRUE);
    g_free(tr);
}

GtkWidget *tray_new(GtkWidget *panel_win, const PanelState *state) {
    Tray *tr = g_new0(Tray, 1);
    tr->panel_win = panel_win;
    tr->state = state;
    tr->xembed = tray_xembed_list_new();
    tr->hidden_keys = tray_load_hidden_keys();
    tr->dpy = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());

    int scr = DefaultScreen(tr->dpy);
    tr->root = RootWindow(tr->dpy, scr);

    char *sel_name = g_strdup_printf("_NET_SYSTEM_TRAY_S%d", scr);
    tr->sel_atom = XInternAtom(tr->dpy, sel_name, False);
    g_free(sel_name);
    tr->opcode_atom = XInternAtom(tr->dpy, "_NET_SYSTEM_TRAY_OPCODE", False);
    tr->orient_atom = XInternAtom(tr->dpy, "_NET_SYSTEM_TRAY_ORIENTATION", False);
    tr->show_desktop_atom = XInternAtom(tr->dpy, "_NET_SHOWING_DESKTOP", False);

    tr->root_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_style_context_add_class(gtk_widget_get_style_context(tr->root_box), "tray-area");
    tr->overflow_btn = gtk_button_new_with_label(state->bottom ? "^" : "v");
    gtk_button_set_relief(GTK_BUTTON(tr->overflow_btn), GTK_RELIEF_NONE);
    gtk_style_context_add_class(gtk_widget_get_style_context(tr->overflow_btn), "tray-btn");
    g_signal_connect(tr->overflow_btn, "clicked", G_CALLBACK(on_overflow_clicked), tr);

    tr->visible_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_valign(tr->visible_box, GTK_ALIGN_CENTER);

    gtk_box_pack_start(GTK_BOX(tr->root_box), tr->overflow_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tr->root_box), tr->visible_box, FALSE, FALSE, 0);

    tr->overflow_popup = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(tr->overflow_popup), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(tr->overflow_popup), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(tr->overflow_popup), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(tr->overflow_popup), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_window_set_keep_above(GTK_WINDOW(tr->overflow_popup), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(tr->overflow_popup), "win7-popup");
    g_signal_connect(tr->overflow_popup, "focus-out-event", G_CALLBACK(on_overflow_focus_out), tr);

    GtkWidget *pop_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(pop_vbox), 8);
    tr->overflow_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(tr->overflow_grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(tr->overflow_grid), 6);

    GtkWidget *cust_btn = gtk_button_new_with_label("Customize...");
    gtk_button_set_relief(GTK_BUTTON(cust_btn), GTK_RELIEF_NONE);
    g_signal_connect(cust_btn, "clicked", G_CALLBACK(tray_open_customize), tr);

    gtk_box_pack_start(GTK_BOX(pop_vbox), tr->overflow_grid, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pop_vbox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pop_vbox), cust_btn, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(tr->overflow_popup), pop_vbox);

    if (XGetSelectionOwner(tr->dpy, tr->sel_atom) == None) {
        tr->mgr_win = XCreateSimpleWindow(tr->dpy, tr->root, -1, -1, 1, 1, 0, 0, 0);
        unsigned long orient = 0;
        XChangeProperty(tr->dpy, tr->mgr_win, tr->orient_atom, XA_CARDINAL, 32,
                        PropModeReplace, (unsigned char *)&orient, 1);
        GdkVisual *rgba = gdk_screen_get_rgba_visual(gdk_screen_get_default());
        if (rgba) {
            unsigned long vid = (unsigned long)XVisualIDFromVisual(
                gdk_x11_visual_get_xvisual(rgba));
            Atom vis_atom = XInternAtom(tr->dpy, "_NET_SYSTEM_TRAY_VISUAL", False);
            XChangeProperty(tr->dpy, tr->mgr_win, vis_atom, XA_VISUALID, 32,
                            PropModeReplace, (unsigned char *)&vid, 1);
        }
        XSetSelectionOwner(tr->dpy, tr->sel_atom, tr->mgr_win, CurrentTime);
        if (XGetSelectionOwner(tr->dpy, tr->sel_atom) == tr->mgr_win) {
            XEvent ev;
            memset(&ev, 0, sizeof(ev));
            ev.xclient.type = ClientMessage;
            ev.xclient.window = tr->root;
            ev.xclient.message_type = XInternAtom(tr->dpy, "MANAGER", False);
            ev.xclient.format = 32;
            ev.xclient.data.l[0] = CurrentTime;
            ev.xclient.data.l[1] = (long)tr->sel_atom;
            ev.xclient.data.l[2] = (long)tr->mgr_win;
            XSendEvent(tr->dpy, tr->root, False, StructureNotifyMask, &ev);
        }
        XFlush(tr->dpy);
    }

    tr->sni = sni_host_new(on_sni_changed, tr);
    gdk_window_add_filter(NULL, tray_xembed_filter, tr);
    g_signal_connect(tr->root_box, "destroy", G_CALLBACK(on_tray_destroy), tr);
    return tr->root_box;
}

static void on_show_desktop_btn(GtkButton *btn, gpointer user_data) {
    (void)btn;
    (void)user_data;
    Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
    Window root = DefaultRootWindow(dpy);
    Atom atom = XInternAtom(dpy, "_NET_SHOWING_DESKTOP", False);

    Atom type;
    int fmt;
    unsigned long n, after, cur = 0;
    unsigned char *data = NULL;
    if (XGetWindowProperty(dpy, root, atom, 0, 1, False,
                           XA_CARDINAL, &type, &fmt, &n, &after, &data) == Success && data) {
        if (n >= 1) {
            cur = *(unsigned long *)data;
        }
        XFree(data);
    }

    XEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.xclient.type = ClientMessage;
    ev.xclient.window = root;
    ev.xclient.message_type = atom;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = cur ? 0 : 1;
    ev.xclient.data.l[1] = 2;
    XSendEvent(dpy, root, False,
               SubstructureRedirectMask | SubstructureNotifyMask, &ev);
    XFlush(dpy);
}

GtkWidget *show_desktop_new(void) {
    GtkWidget *btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
    gtk_widget_set_size_request(btn, 4, -1);
    gtk_widget_set_tooltip_text(btn, "Show desktop");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "show-desktop-btn");
    g_signal_connect(btn, "clicked", G_CALLBACK(on_show_desktop_btn), NULL);
    return btn;
}
