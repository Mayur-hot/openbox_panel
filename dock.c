#include <glib/gstdio.h>
#include "panel.h"
#include <gdk/gdkx.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>

static void sync_panel_geometry(GtkWidget *win, PanelState *state);

int panel_target_y(const PanelState *state) {
    return state->bottom
        ? (state->geom.y + state->geom.height - state->height)
        : state->geom.y;
}

void configure_openbox_dock(GtkWidget *win, const PanelState *state) {
    int y = panel_target_y(state);

    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_DOCK);
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_accept_focus(GTK_WINDOW(win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_gravity(GTK_WINDOW(win), GDK_GRAVITY_STATIC);
    gtk_window_stick(GTK_WINDOW(win));

    gtk_widget_set_size_request(win, state->geom.width, state->height);
    gtk_window_resize(GTK_WINDOW(win), state->geom.width, state->height);
    gtk_window_move(GTK_WINDOW(win), state->geom.x, y);
}

void set_strut_enabled(GtkWidget *widget, const PanelState *state, gboolean enabled) {
    GdkWindow *gdk_win = gtk_widget_get_window(widget);
    if (!gdk_win || !GDK_IS_X11_WINDOW(gdk_win)) {
        return;
    }

    Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_window_get_display(gdk_win));
    Window xid = GDK_WINDOW_XID(gdk_win);
    static Atom strut = None;
    static Atom partial = None;
    if (strut == None) {
        strut = XInternAtom(dpy, "_NET_WM_STRUT", False);
    }
    if (partial == None) {
        partial = XInternAtom(dpy, "_NET_WM_STRUT_PARTIAL", False);
    }

    if (!enabled) {
        unsigned long zero12[12] = {0};
        XChangeProperty(dpy, xid, strut, XA_CARDINAL, 32,
                        PropModeReplace, (unsigned char *)zero12, 4);
        XChangeProperty(dpy, xid, partial, XA_CARDINAL, 32,
                        PropModeReplace, (unsigned char *)zero12, 12);
        XFlush(dpy);
        return;
    }

    int screen_h = HeightOfScreen(DefaultScreenOfDisplay(dpy));
    unsigned long top_s = state->bottom
        ? 0
        : (unsigned long)(state->geom.y + state->height);
    unsigned long bot_s = state->bottom
        ? (unsigned long)((screen_h - (state->geom.y + state->geom.height)) + state->height)
        : 0;

    unsigned long s4[4] = { 0, 0, top_s, bot_s };
    unsigned long s12[12] = {
        0, 0, top_s, bot_s,
        0, 0,
        0, 0,
        state->bottom ? 0 : (unsigned long)state->geom.x,
        state->bottom ? 0 : (unsigned long)(state->geom.x + state->geom.width - 1),
        state->bottom ? (unsigned long)state->geom.x : 0,
        state->bottom ? (unsigned long)(state->geom.x + state->geom.width - 1) : 0
    };

    XChangeProperty(dpy, xid, strut, XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char *)s4, 4);
    XChangeProperty(dpy, xid, partial, XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char *)s12, 12);
    XFlush(dpy);
}

void dock_on_realize(GtkWidget *widget, gpointer user_data) {
    set_strut_enabled(widget, (const PanelState *)user_data, TRUE);
}

gboolean dock_on_map_event(GtkWidget *widget, GdkEvent *event, gpointer user_data) {
    (void)event;
    sync_panel_geometry(widget, (PanelState *)user_data);
    return GDK_EVENT_PROPAGATE;
}

static char *panel_config_path(void) {
    return g_build_filename(g_get_user_config_dir(), "my-panel", "panel.ini", NULL);
}

gboolean panel_load_bottom(void) {
    char *path = panel_config_path();
    GKeyFile *kf = g_key_file_new();
    gboolean bottom = PANEL_BOTTOM;
    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        GError *err = NULL;
        gboolean val = g_key_file_get_boolean(kf, "panel", "bottom", &err);
        if (!err) {
            bottom = val;
        }
        g_clear_error(&err);
    }
    g_key_file_free(kf);
    g_free(path);
    return bottom;
}

void panel_save_bottom(gboolean bottom) {
    char *path = panel_config_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);
    g_key_file_set_boolean(kf, "panel", "bottom", bottom);
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

static void sync_panel_geometry(GtkWidget *win, PanelState *state) {
    GtkRequisition nat = {0};
    gtk_widget_get_preferred_size(win, NULL, &nat);
    int h = nat.height > state->height ? nat.height : state->height;
    gtk_widget_set_size_request(win, state->geom.width, h);
    PanelState eff = *state;
    eff.height = h;
    gtk_window_resize(GTK_WINDOW(win), eff.geom.width, h);
    gtk_window_move(GTK_WINDOW(win), eff.geom.x, panel_target_y(&eff));
    set_strut_enabled(win, &eff, TRUE);
}

void panel_set_edge(GtkWidget *win, PanelState *state, gboolean bottom) {
    state->bottom = bottom;
    sync_panel_geometry(win, state);
    panel_save_bottom(bottom);
}

char *panel_load_theme(void) {
    char *path = panel_config_path();
    GKeyFile *kf = g_key_file_new();
    char *theme = NULL;
    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        theme = g_key_file_get_string(kf, "panel", "theme", NULL);
    }
    g_key_file_free(kf);
    g_free(path);
    return theme ? theme : g_strdup("system");
}

void panel_set_theme(PanelState *state, const char *id) {
    g_free(state->theme);
    state->theme = g_strdup(id);
    panel_apply_theme(state->theme);

    char *path = panel_config_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);
    g_key_file_set_string(kf, "panel", "theme", state->theme);
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

int panel_load_height(void) {
    char *path = panel_config_path();
    GKeyFile *kf = g_key_file_new();
    int h = BAR_HEIGHT;
    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        int val = g_key_file_get_integer(kf, "panel", "height", NULL);
        if (val >= 22 && val <= 64) {
            h = val;
        }
    }
    g_key_file_free(kf);
    g_free(path);
    return h;
}

void panel_set_height(GtkWidget *win, PanelState *state, int height) {
    if (height < 22) {
        height = 22;
    } else if (height > 64) {
        height = 64;
    }
    state->height = height;
    gtk_widget_set_size_request(win, state->geom.width, state->height);
    gtk_window_move(GTK_WINDOW(win), state->geom.x, panel_target_y(state));
    gtk_window_resize(GTK_WINDOW(win), state->geom.width, state->height);
    set_strut_enabled(win, state, TRUE);

    char *path = panel_config_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);
    g_key_file_set_integer(kf, "panel", "height", state->height);
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

void panel_reset_defaults(GtkWidget *win, PanelState *state) {
    char *path = panel_config_path();
    g_unlink(path);
    g_free(path);

    panel_set_height(win, state, BAR_HEIGHT);
    panel_set_edge(win, state, PANEL_BOTTOM);
    panel_set_theme(state, "system");
}
