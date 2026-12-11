#ifndef TASKBAR_INTERNAL_H
#define TASKBAR_INTERNAL_H

#include "panel.h"
#include <X11/Xlib.h>

void taskbar_cfg_load(void);
void taskbar_cfg_set_listener(void (*cb)(gpointer), gpointer data);
gboolean taskbar_cfg_group(void);
gboolean taskbar_cfg_hide_names(void);
gboolean taskbar_cfg_center(void);

typedef struct {
    GtkWidget *box;
    Display *dpy;
    Window root;
    Atom client_list, active_win, net_name, net_vis_name, utf8_str;
    Atom wm_state, state_skip_tb, state_hidden, state_max_v, state_max_h;
    Atom win_type, type_dock, type_desktop, close_win, wm_pid;
} Taskbar;

gboolean tb_has_atom(Display *dpy, Window w, Atom prop, Atom target);
char *tb_get_title(Taskbar *tb, Window w);
char *tb_get_class(Taskbar *tb, Window w);
Window tb_get_active(Taskbar *tb);
void tb_send_msg(Taskbar *tb, Window w, Atom msg,
                 long d0, long d1, long d2, long d3);
void tb_toggle_or_focus(Taskbar *tb, Window w);

void tb_add_ctx_item(GtkWidget *m, const char *lbl,
                     GCallback cb, Taskbar *tb, Window w);
void tb_on_pick_win(GtkMenuItem *i, gpointer d);
gboolean tb_on_rclick(GtkWidget *w, GdkEventButton *ev, gpointer d);

void tb_refresh(Taskbar *tb);
void tb_update_active(Taskbar *tb);

GtkWidget *tb_make_icon(Taskbar *tb, Window w, int size);

#endif
