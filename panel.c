#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>

#define BAR_HEIGHT 28
#define PANEL_BOTTOM FALSE

static const char *PANEL_CSS =
    "window.xfce-like-panel {"
    "  background-color: #1e222a;"
    "  color: #e5e9f0;"
    "  border-bottom: 1px solid #3b4252;"
    "}"
    "button.panel-btn {"
    "  background: transparent;"
    "  color: inherit;"
    "  border: none;"
    "  border-radius: 0;"
    "  padding: 0 10px;"
    "}"
    "button.panel-btn:hover {"
    "  background-color: rgba(255, 255, 255, 0.12);"
    "}";

typedef struct {
    GdkRectangle geom;
    int height;
    gboolean bottom;
} PanelState;

static int panel_target_y(const PanelState *state) {
    return state->bottom
        ? (state->geom.y + state->geom.height - state->height)
        : state->geom.y;
}

static void configure_openbox_dock(GtkWidget *win, const PanelState *state) {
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

static void set_strut_enabled(GtkWidget *widget, const PanelState *state, gboolean enabled) {
    GdkWindow *gdk_win = gtk_widget_get_window(widget);
    if (!gdk_win || !GDK_IS_X11_WINDOW(gdk_win)) {
        return;
    }

    Display *dpy = GDK_DISPLAY_XDISPLAY(gdk_window_get_display(gdk_win));
    Window xid = GDK_WINDOW_XID(gdk_win);
    Atom strut = XInternAtom(dpy, "_NET_WM_STRUT", False);
    Atom partial = XInternAtom(dpy, "_NET_WM_STRUT_PARTIAL", False);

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

static void on_realize(GtkWidget *widget, gpointer user_data) {
    PanelState *state = (PanelState *)user_data;
    set_strut_enabled(widget, state, TRUE);
}

static gboolean on_map_event(GtkWidget *widget, GdkEvent *event, gpointer user_data) {
    (void)event;
    PanelState *state = (PanelState *)user_data;
    gtk_window_move(GTK_WINDOW(widget), state->geom.x, panel_target_y(state));
    gtk_window_resize(GTK_WINDOW(widget), state->geom.width, state->height);
    set_strut_enabled(widget, state, TRUE);
    return GDK_EVENT_PROPAGATE;
}

static gboolean update_clock(gpointer user_data) {
    GtkLabel *label = GTK_LABEL(user_data);
    GDateTime *now = g_date_time_new_now_local();
    char *text = g_date_time_format(now, "%a %d %b  %H:%M");
    gtk_label_set_text(label, text);
    g_free(text);
    g_date_time_unref(now);
    return G_SOURCE_CONTINUE;
}

static void launch_cmd(GtkMenuItem *item, gpointer cmd) {
    (void)item;
    g_spawn_command_line_async((const char *)cmd, NULL);
}

static void on_apps_clicked(GtkButton *btn, gpointer user_data) {
    GtkMenu *menu = GTK_MENU(user_data);
    gtk_menu_popup_at_widget(menu, GTK_WIDGET(btn),
                             GDK_GRAVITY_SOUTH_WEST,
                             GDK_GRAVITY_NORTH_WEST,
                             NULL);
}

static GtkWidget *build_apps_menu(void) {
    GtkWidget *menu = gtk_menu_new();

    GtkWidget *term = gtk_menu_item_new_with_label("Terminal");
    g_signal_connect(term, "activate", G_CALLBACK(launch_cmd), "xfce4-terminal");
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), term);

    GtkWidget *files = gtk_menu_item_new_with_label("File Manager");
    g_signal_connect(files, "activate", G_CALLBACK(launch_cmd), "thunar");
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), files);

    gtk_widget_show_all(menu);
    return menu;
}

int main(int argc, char **argv) {
    gdk_set_program_class("my-panel");
    gtk_init(&argc, &argv);

    GdkDisplay *display = gdk_display_get_default();
    GdkMonitor *monitor = gdk_display_get_primary_monitor(display);
    if (!monitor) {
        monitor = gdk_display_get_monitor(display, 0);
    }

    PanelState state = {
        .height = BAR_HEIGHT,
        .bottom = PANEL_BOTTOM,
    };
    gdk_monitor_get_geometry(monitor, &state.geom);

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, PANEL_CSS, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(css),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    configure_openbox_dock(win, &state);
    gtk_style_context_add_class(gtk_widget_get_style_context(win), "xfce-like-panel");

    g_signal_connect(win, "realize", G_CALLBACK(on_realize), &state);
    g_signal_connect(win, "map-event", G_CALLBACK(on_map_event), &state);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_container_add(GTK_CONTAINER(win), hbox);

    GtkWidget *apps_btn = gtk_button_new_with_label("Applications");
    gtk_style_context_add_class(gtk_widget_get_style_context(apps_btn), "panel-btn");
    GtkWidget *apps_menu = build_apps_menu();
    g_signal_connect(apps_btn, "clicked", G_CALLBACK(on_apps_clicked), apps_menu);
    gtk_box_pack_start(GTK_BOX(hbox), apps_btn, FALSE, FALSE, 0);

    GtkWidget *clock_lbl = gtk_label_new("");
    gtk_widget_set_margin_end(clock_lbl, 12);
    gtk_box_pack_end(GTK_BOX(hbox), clock_lbl, FALSE, FALSE, 0);
    update_clock(clock_lbl);
    g_timeout_add_seconds(1, update_clock, clock_lbl);

    gtk_widget_show_all(win);
    gtk_main();
    return 0;
}
