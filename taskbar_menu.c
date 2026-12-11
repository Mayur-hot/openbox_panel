#include "taskbar_internal.h"
#include <X11/Xatom.h>
#include <string.h>

typedef struct {
    Taskbar *tb;
    Window win;
} TaskMenuCtx;

static void task_ctx_free(gpointer d, GClosure *c) {
    (void)c;
    g_free(d);
}

void tb_on_pick_win(GtkMenuItem *i, gpointer d) {
    (void)i;
    TaskMenuCtx *c = (TaskMenuCtx *)d;
    tb_send_msg(c->tb, c->win, c->tb->active_win, 2, CurrentTime, 0, 0);
}

static void on_menu_min(GtkMenuItem *i, gpointer d) {
    (void)i;
    TaskMenuCtx *c = (TaskMenuCtx *)d;
    tb_toggle_or_focus(c->tb, c->win);
}

static void on_menu_max(GtkMenuItem *i, gpointer d) {
    (void)i;
    TaskMenuCtx *c = (TaskMenuCtx *)d;
    tb_send_msg(c->tb, c->win, c->tb->wm_state,
                2, (long)c->tb->state_max_v, (long)c->tb->state_max_h, 2);
}

static void on_menu_close(GtkMenuItem *i, gpointer d) {
    (void)i;
    TaskMenuCtx *c = (TaskMenuCtx *)d;
    tb_send_msg(c->tb, c->win, c->tb->close_win, CurrentTime, 2, 0, 0);
}

static void on_menu_new(GtkMenuItem *i, gpointer d) {
    (void)i;
    TaskMenuCtx *c = (TaskMenuCtx *)d;
    Atom type;
    int fmt;
    unsigned long n, after;
    unsigned char *data = NULL;
    if (XGetWindowProperty(c->tb->dpy, c->win, c->tb->wm_pid, 0, 1, False, XA_CARDINAL,
                           &type, &fmt, &n, &after, &data) != Success || !data || n < 1) {
        if (data) {
            XFree(data);
        }
        return;
    }
    unsigned long pid = *(unsigned long *)data;
    XFree(data);

    char *path = g_strdup_printf("/proc/%lu/cmdline", pid);
    char *buf = NULL;
    gsize len = 0;
    if (g_file_get_contents(path, &buf, &len, NULL) && len > 0) {
        GPtrArray *argv = g_ptr_array_new();
        for (gsize k = 0; k < len; ) {
            g_ptr_array_add(argv, buf + k);
            k += strlen(buf + k) + 1;
        }
        g_ptr_array_add(argv, NULL);
        if (argv->len > 1) {
            g_spawn_async(NULL, (char **)argv->pdata, NULL,
                          G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
        }
        g_ptr_array_free(argv, TRUE);
    }
    g_free(path);
    g_free(buf);
}

void tb_add_ctx_item(GtkWidget *m, const char *lbl,
                     GCallback cb, Taskbar *tb, Window w) {
    GtkWidget *it = gtk_menu_item_new_with_label(lbl);
    TaskMenuCtx *ctx = g_new0(TaskMenuCtx, 1);
    ctx->tb = tb;
    ctx->win = w;
    g_signal_connect_data(it, "activate", cb, ctx, task_ctx_free, 0);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), it);
}

gboolean tb_on_rclick(GtkWidget *w, GdkEventButton *ev, gpointer d) {
    if (ev->type != GDK_BUTTON_PRESS || ev->button != GDK_BUTTON_SECONDARY) {
        return GDK_EVENT_PROPAGATE;
    }
    Taskbar *tb = (Taskbar *)d;
    Window win = (Window)GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(w), "xid"));
    gboolean hid = tb_has_atom(tb->dpy, win, tb->wm_state, tb->state_hidden);
    gboolean max = tb_has_atom(tb->dpy, win, tb->wm_state, tb->state_max_v) &&
                   tb_has_atom(tb->dpy, win, tb->wm_state, tb->state_max_h);

    GtkWidget *m = gtk_menu_new();
    g_signal_connect(m, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);
    tb_add_ctx_item(m, hid ? "Restore" : "Minimize", G_CALLBACK(on_menu_min), tb, win);
    tb_add_ctx_item(m, max ? "Unmaximize" : "Maximize", G_CALLBACK(on_menu_max), tb, win);
    tb_add_ctx_item(m, "Launch New", G_CALLBACK(on_menu_new), tb, win);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), gtk_separator_menu_item_new());
    tb_add_ctx_item(m, "Close", G_CALLBACK(on_menu_close), tb, win);
    gtk_widget_show_all(m);
    gtk_menu_popup_at_pointer(GTK_MENU(m), (const GdkEvent *)ev);
    return GDK_EVENT_STOP;
}
