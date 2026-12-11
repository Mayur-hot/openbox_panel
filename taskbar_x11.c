#include "taskbar_internal.h"
#include <gdk/gdkx.h>
#include <X11/Xatom.h>
#include <string.h>

static int safe_get_prop(Display *dpy, Window w, Atom prop, long len,
                         Atom req_type, Atom *type, int *fmt,
                         unsigned long *n, unsigned long *after,
                         unsigned char **data) {
    GdkDisplay *gd = gdk_display_get_default();
    gdk_x11_display_error_trap_push(gd);
    int rc = XGetWindowProperty(dpy, w, prop, 0, len, False, req_type,
                                type, fmt, n, after, data);
    if (gdk_x11_display_error_trap_pop(gd) != 0) {
        if (*data) {
            XFree(*data);
            *data = NULL;
        }
        return BadWindow;
    }
    return rc;
}

gboolean tb_has_atom(Display *dpy, Window w, Atom prop, Atom target) {
    Atom type;
    int fmt;
    unsigned long n, after;
    unsigned char *data = NULL;
    gboolean found = FALSE;

    if (safe_get_prop(dpy, w, prop, 64, XA_ATOM,
                           &type, &fmt, &n, &after, &data) == Success && data) {
        Atom *atoms = (Atom *)data;
        for (unsigned long i = 0; i < n; i++) {
            if (atoms[i] == target) {
                found = TRUE;
                break;
            }
        }
        XFree(data);
    }
    return found;
}

char *tb_get_title(Taskbar *tb, Window w) {
    Atom type;
    int fmt;
    unsigned long n, after;
    unsigned char *data = NULL;
    Atom props[2] = { tb->net_vis_name, tb->net_name };

    for (int i = 0; i < 2; i++) {
        if (safe_get_prop(tb->dpy, w, props[i], 256, tb->utf8_str,
                               &type, &fmt, &n, &after, &data) == Success && data) {
            if (n > 0) {
                char *out = g_strndup((const char *)data, n);
                XFree(data);
                return out;
            }
            XFree(data);
            data = NULL;
        }
    }
    char *legacy = NULL;
    GdkDisplay *gd = gdk_display_get_default();
    gdk_x11_display_error_trap_push(gd);
    Status ok = XFetchName(tb->dpy, w, &legacy);
    if (gdk_x11_display_error_trap_pop(gd) == 0 && ok && legacy) {
        char *out = g_strdup(legacy);
        XFree(legacy);
        return out;
    }
    return g_strdup("Untitled");
}

char *tb_get_class(Taskbar *tb, Window w) {
    Atom type;
    int fmt;
    unsigned long n, after;
    unsigned char *data = NULL;
    char *out = NULL;

    if (safe_get_prop(tb->dpy, w, XA_WM_CLASS, 128, XA_STRING,
                           &type, &fmt, &n, &after, &data) == Success && data) {
        if (n > 0) {
            size_t first = strlen((const char *)data) + 1;
            const char *pick = (first < n && data[first])
                ? (const char *)(data + first)
                : (const char *)data;
            if (*pick) {
                out = g_strdup(pick);
            }
        }
        XFree(data);
    }
    return out ? out : g_strdup_printf("win-0x%lx", (unsigned long)w);
}

Window tb_get_active(Taskbar *tb) {
    Atom type;
    int fmt;
    unsigned long n, after;
    unsigned char *data = NULL;
    Window active = None;

    if (XGetWindowProperty(tb->dpy, tb->root, tb->active_win, 0, 1, False, XA_WINDOW,
                           &type, &fmt, &n, &after, &data) == Success && data) {
        if (n >= 1) {
            active = *(Window *)data;
        }
        XFree(data);
    }
    return active;
}

void tb_send_msg(Taskbar *tb, Window w, Atom msg,
                 long d0, long d1, long d2, long d3) {
    XEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.xclient.type = ClientMessage;
    ev.xclient.window = w;
    ev.xclient.message_type = msg;
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = d0;
    ev.xclient.data.l[1] = d1;
    ev.xclient.data.l[2] = d2;
    ev.xclient.data.l[3] = d3;
    XSendEvent(tb->dpy, tb->root, False,
               SubstructureRedirectMask | SubstructureNotifyMask, &ev);
    XFlush(tb->dpy);
}

void tb_toggle_or_focus(Taskbar *tb, Window w) {
    if (w == tb_get_active(tb) &&
        !tb_has_atom(tb->dpy, w, tb->wm_state, tb->state_hidden)) {
        XIconifyWindow(tb->dpy, w, DefaultScreen(tb->dpy));
        XFlush(tb->dpy);
        return;
    }
    tb_send_msg(tb, w, tb->active_win, 2, CurrentTime, 0, 0);
}
