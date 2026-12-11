#include "taskbar_internal.h"
#include <gdk/gdkx.h>
#include <X11/Xatom.h>

typedef struct {
    char *cls;
    GArray *wins;
} WinGroup;

static void on_task_clicked(GtkButton *btn, gpointer d) {
    Taskbar *tb = (Taskbar *)d;
    GArray *wins = g_object_get_data(G_OBJECT(btn), "group-wins");
    if (!wins || wins->len <= 1) {
        Window w = (Window)GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(btn), "xid"));
        tb_toggle_or_focus(tb, w);
        return;
    }

    GtkWidget *m = gtk_menu_new();
    g_signal_connect(m, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);
    for (guint i = 0; i < wins->len; i++) {
        Window w = g_array_index(wins, Window, i);
        char *title = tb_get_title(tb, w);
        tb_add_ctx_item(m, title, G_CALLBACK(tb_on_pick_win), tb, w);
        g_free(title);
    }
    gtk_widget_show_all(m);
    gtk_menu_popup_at_widget(GTK_MENU(m), GTK_WIDGET(btn),
                             GDK_GRAVITY_SOUTH_WEST, GDK_GRAVITY_NORTH_WEST, NULL);
}

static void group_free(gpointer d) {
    WinGroup *g = (WinGroup *)d;
    g_free(g->cls);
    g_array_free(g->wins, TRUE);
    g_free(g);
}

static void free_group_data(gpointer d) {
    g_array_unref((GArray *)d);
}

static gboolean skip_window(Taskbar *tb, Window w) {
    return tb_has_atom(tb->dpy, w, tb->wm_state, tb->state_skip_tb) ||
           tb_has_atom(tb->dpy, w, tb->win_type, tb->type_dock) ||
           tb_has_atom(tb->dpy, w, tb->win_type, tb->type_desktop);
}

static void add_task_btn(Taskbar *tb, const char *label, const char *tip,
                         gboolean active, Window primary, GArray *group_wins) {
    GtkWidget *btn = gtk_toggle_button_new();
    gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn), active);
    gtk_widget_set_tooltip_text(btn, tip);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "panel-btn");

    gboolean hide = taskbar_cfg_hide_names();
    gboolean grouped = (group_wins && group_wins->len > 1);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, hide ? 2 : 6);
    gtk_box_pack_start(GTK_BOX(box), tb_make_icon(tb, primary, 16), FALSE, FALSE, 0);

    if (!hide || grouped) {
        GtkWidget *lbl = gtk_label_new(label);
        gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(lbl), hide ? 6 : 22);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        gtk_box_pack_start(GTK_BOX(box), lbl, FALSE, FALSE, 0);
    }
    gtk_container_add(GTK_CONTAINER(btn), box);

    g_object_set_data(G_OBJECT(btn), "xid", GSIZE_TO_POINTER((gsize)primary));
    if (group_wins) {
        g_object_set_data_full(G_OBJECT(btn), "group-wins",
                               g_array_ref(group_wins), free_group_data);
    }
    g_signal_connect(btn, "clicked", G_CALLBACK(on_task_clicked), tb);
    g_signal_connect(btn, "button-press-event", G_CALLBACK(tb_on_rclick), tb);
    gtk_box_pack_start(GTK_BOX(tb->box), btn, FALSE, FALSE, 0);
}

void tb_refresh(Taskbar *tb) {
    gtk_widget_set_halign(tb->box,
                         taskbar_cfg_center() ? GTK_ALIGN_CENTER : GTK_ALIGN_START);

    GList *ch = gtk_container_get_children(GTK_CONTAINER(tb->box));
    for (GList *l = ch; l != NULL; l = l->next) {
        gtk_widget_destroy(GTK_WIDGET(l->data));
    }
    g_list_free(ch);

    Atom type;
    int fmt;
    unsigned long n, after;
    unsigned char *data = NULL;
    if (XGetWindowProperty(tb->dpy, tb->root, tb->client_list, 0, 256, False, XA_WINDOW,
                           &type, &fmt, &n, &after, &data) != Success || !data) {
        return;
    }

    Window active = tb_get_active(tb);
    Window *wins = (Window *)data;
    gboolean hide = taskbar_cfg_hide_names();

    gdk_x11_display_error_trap_push(gdk_display_get_default());
    if (!taskbar_cfg_group()) {
        for (unsigned long i = 0; i < n; i++) {
            if (skip_window(tb, wins[i])) {
                continue;
            }
            char *title = tb_get_title(tb, wins[i]);
            add_task_btn(tb, hide ? "•" : title, title, wins[i] == active, wins[i], NULL);
            g_free(title);
        }
    } else {
        GPtrArray *groups = g_ptr_array_new_with_free_func(group_free);
        for (unsigned long i = 0; i < n; i++) {
            if (skip_window(tb, wins[i])) {
                continue;
            }
            char *cls = tb_get_class(tb, wins[i]);
            WinGroup *found = NULL;
            for (guint k = 0; k < groups->len; k++) {
                WinGroup *g = g_ptr_array_index(groups, k);
                if (g_ascii_strcasecmp(g->cls, cls) == 0) {
                    found = g;
                    break;
                }
            }
            if (!found) {
                found = g_new0(WinGroup, 1);
                found->cls = cls;
                found->wins = g_array_new(FALSE, FALSE, sizeof(Window));
                g_ptr_array_add(groups, found);
            } else {
                g_free(cls);
            }
            g_array_append_val(found->wins, wins[i]);
        }

        for (guint k = 0; k < groups->len; k++) {
            WinGroup *g = g_ptr_array_index(groups, k);
            Window first = g_array_index(g->wins, Window, 0);
            gboolean act = FALSE;
            for (guint j = 0; j < g->wins->len; j++) {
                if (g_array_index(g->wins, Window, j) == active) {
                    act = TRUE;
                }
            }
            if (g->wins->len == 1) {
                char *title = tb_get_title(tb, first);
                add_task_btn(tb, hide ? "•" : title, title, act, first, g->wins);
                g_free(title);
            } else {
                char *lbl = hide
                    ? g_strdup_printf("(%u)", g->wins->len)
                    : g_strdup_printf("%s (%u)", g->cls, g->wins->len);
                add_task_btn(tb, lbl, g->cls, act, first, g->wins);
                g_free(lbl);
            }
        }
        g_ptr_array_free(groups, TRUE);
    }
    gdk_x11_display_error_trap_pop_ignored(gdk_display_get_default());

    XFree(data);
    gtk_widget_show_all(tb->box);
}

void tb_update_active(Taskbar *tb) {
    Window active = tb_get_active(tb);
    GList *ch = gtk_container_get_children(GTK_CONTAINER(tb->box));
    for (GList *l = ch; l != NULL; l = l->next) {
        GtkWidget *btn = GTK_WIDGET(l->data);
        if (!GTK_IS_TOGGLE_BUTTON(btn)) {
            continue;
        }
        GArray *wins = g_object_get_data(G_OBJECT(btn), "group-wins");
        gboolean is_act = FALSE;
        if (wins && wins->len > 0) {
            for (guint i = 0; i < wins->len; i++) {
                if (g_array_index(wins, Window, i) == active) {
                    is_act = TRUE;
                    break;
                }
            }
        } else {
            Window w = (Window)GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(btn), "xid"));
            is_act = (w == active);
        }
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(btn)) != is_act) {
            g_signal_handlers_block_by_func(btn, G_CALLBACK(on_task_clicked), tb);
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn), is_act);
            g_signal_handlers_unblock_by_func(btn, G_CALLBACK(on_task_clicked), tb);
        }
    }
    g_list_free(ch);
}
