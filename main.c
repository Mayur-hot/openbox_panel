#include "panel.h"

static const char *PANEL_CSS =
    "button.show-desktop-btn {"
    "  min-width: 0;"
    "  padding: 0;"
    "  border-radius: 0;"
    "  border-left: 1px solid rgba(255, 255, 255, 0.25);"
    "}"
    ".tray-area {"
    "  margin: 2px 4px;"
    "  padding: 0 6px;"
    "  border-radius: 3px;"
    "  background-color: rgba(0, 0, 0, 0.14);"
    "  border: 1px solid rgba(255, 255, 255, 0.16);"
    "}"
    "button.tray-btn {"
    "  min-width: 0; min-height: 0;"
    "  padding: 0 3px; margin: 0;"
    "  border: none; background: transparent;"
    "}"
    "button.tray-btn:hover { background-color: rgba(255, 255, 255, 0.18); }"
    "button.panel-btn {"
    "  border-radius: 0;"
    "  padding: 0 10px;"
    "}"
    ".win7-popup {"
    "  padding: 6px;"
    "}"
    ".win7-app-row {"
    "  padding: 4px 8px;"
    "}"
    ".win7-place-btn {"
    "  padding: 4px 8px;"
    "}";

typedef struct {
    GtkWidget *win;
    PanelState *state;
} PanelCtrl;

static void on_edge_top(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    PanelCtrl *c = (PanelCtrl *)user_data;
    panel_set_edge(c->win, c->state, FALSE);
}

static void on_edge_bottom(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    PanelCtrl *c = (PanelCtrl *)user_data;
    panel_set_edge(c->win, c->state, TRUE);
}

static void on_pref_edge_changed(GtkComboBox *combo, gpointer user_data) {
    PanelCtrl *c = (PanelCtrl *)user_data;
    panel_set_edge(c->win, c->state, gtk_combo_box_get_active(combo) == 1);
}

static const char *THEME_IDS[] = {
    "system", "win2k", "win7", "xp-blue", "xp-silver", "xp-green", "xp-neon"
};

static void on_pref_theme_changed(GtkComboBox *combo, gpointer user_data) {
    PanelCtrl *c = (PanelCtrl *)user_data;
    int idx = gtk_combo_box_get_active(combo);
    if (idx >= 0 && idx < (int)G_N_ELEMENTS(THEME_IDS)) {
        panel_set_theme(c->state, THEME_IDS[idx]);
    }
}

static void on_pref_height_changed(GtkSpinButton *spin, gpointer user_data) {
    PanelCtrl *c = (PanelCtrl *)user_data;
    panel_set_height(c->win, c->state, gtk_spin_button_get_value_as_int(spin));
}

static void on_open_settings(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    PanelCtrl *c = (PanelCtrl *)user_data;

    GtkWidget *dlg = gtk_dialog_new_with_buttons(
        "Panel Settings",
        NULL,
        GTK_DIALOG_DESTROY_WITH_PARENT,
        "_Reset to defaults",
        GTK_RESPONSE_REJECT,
        "_Close",
        GTK_RESPONSE_CLOSE,
        NULL);
    gtk_window_set_default_size(GTK_WINDOW(dlg), 260, -1);

    GtkWidget *area = gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(row), 12);

    GtkWidget *lbl = gtk_label_new("Position");
    GtkWidget *combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Top");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), "Bottom");
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), c->state->bottom ? 1 : 0);
    g_signal_connect(combo, "changed", G_CALLBACK(on_pref_edge_changed), c);

    gtk_box_pack_start(GTK_BOX(row), lbl, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(row), combo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(area), row, FALSE, FALSE, 0);
    GtkWidget *hrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(hrow), 12);
    GtkWidget *hspin = gtk_spin_button_new_with_range(22, 64, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(hspin), c->state->height);
    g_signal_connect(hspin, "value-changed", G_CALLBACK(on_pref_height_changed), c);
    gtk_box_pack_start(GTK_BOX(hrow), gtk_label_new("Height (px)"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(hrow), hspin, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(area), hrow, FALSE, FALSE, 0);

    GtkWidget *trow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(trow), 12);
    GtkWidget *tlbl = gtk_label_new("Theme");
    GtkWidget *tcombo = gtk_combo_box_text_new();
    const char *labels[] = {
        "System (GTK)", "Win2000 Classic", "Windows 7",
        "WinXP Blue", "WinXP Silver", "WinXP Green", "WinXP Neon"
    };
    int active_idx = 0;
    for (int i = 0; i < (int)G_N_ELEMENTS(THEME_IDS); i++) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(tcombo), labels[i]);
        if (c->state->theme && g_strcmp0(c->state->theme, THEME_IDS[i]) == 0) {
            active_idx = i;
        }
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(tcombo), active_idx);
    g_signal_connect(tcombo, "changed", G_CALLBACK(on_pref_theme_changed), c);
    gtk_box_pack_start(GTK_BOX(trow), tlbl, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(trow), tcombo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(area), trow, FALSE, FALSE, 0);
    start_btn_add_settings(area);
    menu_cfg_add_settings(area);
    taskbar_cfg_add_settings(area);

    gtk_widget_show_all(dlg);

    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_REJECT) {
        panel_reset_defaults(c->win, c->state);
    }
    gtk_widget_destroy(dlg);
}

static gboolean on_panel_button_press(GtkWidget *widget, GdkEventButton *ev, gpointer user_data) {
    (void)widget;
    if (ev->type != GDK_BUTTON_PRESS || ev->button != GDK_BUTTON_SECONDARY) {
        return GDK_EVENT_PROPAGATE;
    }

    PanelCtrl *c = (PanelCtrl *)user_data;
    GtkWidget *menu = gtk_menu_new();
    g_signal_connect(menu, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);

    GtkWidget *top_item = gtk_check_menu_item_new_with_label("Top");
    GtkWidget *bot_item = gtk_check_menu_item_new_with_label("Bottom");
    gtk_check_menu_item_set_draw_as_radio(GTK_CHECK_MENU_ITEM(top_item), TRUE);
    gtk_check_menu_item_set_draw_as_radio(GTK_CHECK_MENU_ITEM(bot_item), TRUE);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(top_item), !c->state->bottom);
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(bot_item), c->state->bottom);

    g_signal_connect(top_item, "activate", G_CALLBACK(on_edge_top), c);
    g_signal_connect(bot_item, "activate", G_CALLBACK(on_edge_bottom), c);

    GtkWidget *prefs = gtk_menu_item_new_with_label("Panel Settings...");
    g_signal_connect(prefs, "activate", G_CALLBACK(on_open_settings), c);

    gtk_menu_shell_append(GTK_MENU_SHELL(menu), top_item);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), bot_item);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), prefs);

    gtk_widget_show_all(menu);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), (const GdkEvent *)ev);
    return GDK_EVENT_STOP;
}

static const PanelState *g_tooltip_state = NULL;

static gboolean on_tooltip_map_hook(GSignalInvocationHint *ihint,
                                    guint n_params,
                                    const GValue *params,
                                    gpointer data) {
    (void)ihint;
    (void)n_params;
    (void)data;
    const PanelState *st = g_tooltip_state;
    GObject *obj = g_value_get_object(&params[0]);
    if (GTK_IS_WINDOW(obj)) {
        GtkWindow *w = GTK_WINDOW(obj);
        if (gtk_window_get_type_hint(w) == GDK_WINDOW_TYPE_HINT_TOOLTIP) {
            gtk_window_set_keep_above(w, TRUE);
            int tx = 0, ty = 0, tw = 0, th = 0;
            gtk_window_get_position(w, &tx, &ty);
            gtk_window_get_size(w, &tw, &th);
            if (th <= 0) {
                GtkRequisition nat = {0};
                gtk_widget_get_preferred_size(GTK_WIDGET(w), NULL, &nat);
                th = nat.height > 0 ? nat.height : 28;
            }
            GdkDisplay *disp = gtk_widget_get_display(GTK_WIDGET(w));
            GdkMonitor *mon = gdk_display_get_monitor_at_point(disp, tx, ty);
            if (!mon) {
                mon = gdk_display_get_primary_monitor(disp);
            }
            if (mon && st && st->bottom) {
                GdkRectangle geom = {0};
                gdk_monitor_get_geometry(mon, &geom);
                int bar_top = geom.y + geom.height - st->height;
                int want_y = bar_top - th - 8;
                if (ty + th > bar_top - 2 && ty != want_y) {
                    gtk_window_move(w, tx, want_y);
                }
            }
        }
    }
    return TRUE;
}

int main(int argc, char **argv) {
    gdk_set_program_class("my-panel");
    gtk_init(&argc, &argv);
    g_type_class_unref(g_type_class_ref(GTK_TYPE_WINDOW));
    g_signal_add_emission_hook(g_signal_lookup("map", GTK_TYPE_WINDOW),
                               0, on_tooltip_map_hook, NULL, NULL);

    GdkDisplay *display = gdk_display_get_default();
    GdkMonitor *monitor = gdk_display_get_primary_monitor(display);
    if (!monitor) {
        monitor = gdk_display_get_monitor(display, 0);
    }

    PanelState state = {
        .height = panel_load_height(),
        .bottom = panel_load_bottom(),
        .theme = panel_load_theme(),
    };
    gdk_monitor_get_geometry(monitor, &state.geom);

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, PANEL_CSS, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(css),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(css);
    panel_apply_theme(state.theme);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GdkVisual *rgba = gdk_screen_get_rgba_visual(gdk_screen_get_default());
    if (rgba) {
        gtk_widget_set_visual(win, rgba);
    }
    configure_openbox_dock(win, &state);
    gtk_style_context_add_class(gtk_widget_get_style_context(win), "xfce-like-panel");

    g_signal_connect(win, "realize", G_CALLBACK(dock_on_realize), &state);
    g_signal_connect(win, "map-event", G_CALLBACK(dock_on_map_event), &state);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_container_add(GTK_CONTAINER(win), hbox);

    g_tooltip_state = &state;
    PanelCtrl *ctrl = g_new0(PanelCtrl, 1);
    ctrl->win = win;
    ctrl->state = &state;
    g_object_set_data_full(G_OBJECT(win), "panel-ctrl", ctrl, g_free);
    gtk_widget_add_events(win, GDK_BUTTON_PRESS_MASK);
    g_signal_connect(win, "button-press-event", G_CALLBACK(on_panel_button_press), ctrl);
    StartMenu *start_menu = start_menu_new(win, &state);

    GtkWidget *apps_btn = start_btn_new();
    g_signal_connect(apps_btn, "clicked", G_CALLBACK(start_menu_toggle), start_menu);
    gtk_box_pack_start(GTK_BOX(hbox), apps_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hbox), taskbar_new(), TRUE, TRUE, 0);



    gtk_box_pack_end(GTK_BOX(hbox), show_desktop_new(), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(hbox), clock_new(win, &state), FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(hbox), volume_new(win, &state), FALSE, FALSE, 2);
    gtk_box_pack_end(GTK_BOX(hbox), tray_new(win, &state), FALSE, FALSE, 0);
    gtk_widget_show_all(win);
    gtk_main();

    start_menu_free(start_menu);
    g_free(state.theme);
    return 0;
}
