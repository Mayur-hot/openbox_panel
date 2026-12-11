#include <signal.h>
#include "panel.h"
#include <stdlib.h>
#include <string.h>

static gint64 vol_last_hide_us = 0;

static void vol_hide_popup(GtkWidget *popup) {
    vol_last_hide_us = g_get_monotonic_time();
    gtk_widget_hide(popup);
}


typedef struct {
    GtkWidget *panel_win;
    const PanelState *state;
    GtkWidget *btn;
    GtkWidget *img;
    GtkWidget *popup;
    GtkWidget *scale;
    GtkWidget *pct_lbl;
    GtkWidget *mute_btn;
    gboolean use_pactl;
    gboolean updating;
    int pct;
    gboolean muted;
    guint timer_id;
    GPid sub_pid;
    guint sub_watch;
} VolumeCtrl;

static gboolean detect_pactl(void) {
    char *p = g_find_program_in_path("pactl");
    gboolean ok = (p != NULL);
    g_free(p);
    return ok;
}

static void read_audio(VolumeCtrl *vc) {
    char *out = NULL;
    vc->pct = 0;
    vc->muted = FALSE;

    if (vc->use_pactl) {
        if (g_spawn_command_line_sync("pactl get-sink-volume @DEFAULT_SINK@",
                                      &out, NULL, NULL, NULL) && out) {
            char *p = strchr(out, '%');
            if (p) {
                while (p > out && g_ascii_isdigit(*(p - 1))) {
                    p--;
                }
                vc->pct = CLAMP(atoi(p), 0, 100);
            }
            g_free(out);
            out = NULL;
        }
        if (g_spawn_command_line_sync("pactl get-sink-mute @DEFAULT_SINK@",
                                      &out, NULL, NULL, NULL) && out) {
            vc->muted = (strstr(out, "yes") != NULL);
            g_free(out);
        }
        return;
    }

    if (g_spawn_command_line_sync("amixer get Master",
                                  &out, NULL, NULL, NULL) && out) {
        char *lb = strchr(out, '[');
        if (lb) {
            vc->pct = CLAMP(atoi(lb + 1), 0, 100);
        }
        vc->muted = (strstr(out, "[off]") != NULL);
        g_free(out);
    }
}

static void write_volume(const VolumeCtrl *vc, int pct) {
    char *cmd = vc->use_pactl
        ? g_strdup_printf("pactl set-sink-volume @DEFAULT_SINK@ %d%%", pct)
        : g_strdup_printf("amixer -q set Master %d%%", pct);
    g_spawn_command_line_async(cmd, NULL);
    g_free(cmd);
}

static void write_mute_toggle(const VolumeCtrl *vc) {
    const char *cmd = vc->use_pactl
        ? (vc->muted ? "pactl set-sink-mute @DEFAULT_SINK@ 1"
                     : "pactl set-sink-mute @DEFAULT_SINK@ 0")
        : (vc->muted ? "amixer -q set Master mute"
                     : "amixer -q set Master unmute");
    g_spawn_command_line_async(cmd, NULL);
}

static const char *icon_for(int pct, gboolean muted) {
    if (muted || pct <= 0) {
        return "audio-volume-muted";
    }
    if (pct < 34) {
        return "audio-volume-low";
    }
    if (pct < 67) {
        return "audio-volume-medium";
    }
    return "audio-volume-high";
}

static void sync_ui(VolumeCtrl *vc) {
    vc->updating = TRUE;

    gtk_image_set_from_icon_name(GTK_IMAGE(vc->img),
                                 icon_for(vc->pct, vc->muted),
                                 GTK_ICON_SIZE_MENU);
    gtk_image_set_pixel_size(GTK_IMAGE(vc->img), 16);

    char *tip = vc->muted
        ? g_strdup_printf("Speakers: %d%% (Muted)", vc->pct)
        : g_strdup_printf("Speakers: %d%%", vc->pct);
    gtk_widget_set_tooltip_text(vc->btn, tip);
    g_free(tip);

    char *txt = g_strdup_printf("%d", vc->pct);
    gtk_label_set_text(GTK_LABEL(vc->pct_lbl), txt);
    g_free(txt);

    gtk_range_set_value(GTK_RANGE(vc->scale), (double)vc->pct);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(vc->mute_btn), vc->muted);
    gtk_button_set_label(GTK_BUTTON(vc->mute_btn), vc->muted ? "Unmute" : "Mute");

    vc->updating = FALSE;
}

static gboolean on_pactl_line(GIOChannel *ch, GIOCondition cond, gpointer data) {
    VolumeCtrl *vc = (VolumeCtrl *)data;
    if (cond & (G_IO_HUP | G_IO_ERR | G_IO_NVAL)) {
        vc->sub_watch = 0;
        return G_SOURCE_REMOVE;
    }
    char *line = NULL;
    if (g_io_channel_read_line(ch, &line, NULL, NULL, NULL) == G_IO_STATUS_NORMAL && line) {
        if (strstr(line, "on sink") || strstr(line, "on server")) {
            read_audio(vc);
            sync_ui(vc);
        }
        g_free(line);
    }
    return G_SOURCE_CONTINUE;
}

static void start_pactl_subscribe(VolumeCtrl *vc) {
    char *argv[] = { "pactl", "subscribe", NULL };
    int out_fd = -1;
    if (!g_spawn_async_with_pipes(NULL, argv, NULL,
                                  G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD,
                                  NULL, NULL, &vc->sub_pid,
                                  NULL, &out_fd, NULL, NULL)) {
        return;
    }
    GIOChannel *ch = g_io_channel_unix_new(out_fd);
    g_io_channel_set_close_on_unref(ch, TRUE);
    vc->sub_watch = g_io_add_watch(ch, G_IO_IN | G_IO_HUP | G_IO_ERR,
                                   on_pactl_line, vc);
    g_io_channel_unref(ch);
}

static gboolean poll_audio(gpointer data) {
    VolumeCtrl *vc = (VolumeCtrl *)data;
    read_audio(vc);
    sync_ui(vc);
    return G_SOURCE_CONTINUE;
}

static void on_scale_changed(GtkRange *range, gpointer data) {
    VolumeCtrl *vc = (VolumeCtrl *)data;
    if (vc->updating) {
        return;
    }
    vc->pct = CLAMP((int)(gtk_range_get_value(range) + 0.5), 0, 100);
    write_volume(vc, vc->pct);
    sync_ui(vc);
}

static void on_mute_toggled(GtkToggleButton *tb, gpointer data) {
    VolumeCtrl *vc = (VolumeCtrl *)data;
    if (vc->updating) {
        return;
    }
    vc->muted = gtk_toggle_button_get_active(tb);
    write_mute_toggle(vc);
    sync_ui(vc);
}

static gboolean on_btn_scroll(GtkWidget *w, GdkEventScroll *ev, gpointer data) {
    (void)w;
    VolumeCtrl *vc = (VolumeCtrl *)data;
    int delta = 0;
    if (ev->direction == GDK_SCROLL_UP) {
        delta = 5;
    } else if (ev->direction == GDK_SCROLL_DOWN) {
        delta = -5;
    } else if (ev->direction == GDK_SCROLL_SMOOTH) {
        delta = (ev->delta_y < 0) ? 5 : (ev->delta_y > 0 ? -5 : 0);
    }
    if (delta == 0) {
        return GDK_EVENT_PROPAGATE;
    }
    vc->pct = CLAMP(vc->pct + delta, 0, 100);
    write_volume(vc, vc->pct);
    sync_ui(vc);
    return GDK_EVENT_STOP;
}

static void on_btn_clicked(GtkButton *btn, gpointer data) {
    if (g_get_monotonic_time() - vol_last_hide_us < 180000) return;
    VolumeCtrl *vc = (VolumeCtrl *)data;
    if (gtk_widget_get_visible(vc->popup)) {
        vol_hide_popup(vc->popup);
        return;
    }

    read_audio(vc);
    sync_ui(vc);
    gtk_widget_show_all(vc->popup);

    int px = 0, py = 0, pw = 0, ph = 0;
    GtkRequisition nat = {0};
    GtkAllocation alloc;
    gtk_window_get_position(GTK_WINDOW(vc->panel_win), &px, &py);
    gtk_window_get_size(GTK_WINDOW(vc->panel_win), &pw, &ph);
    gtk_widget_get_preferred_size(vc->popup, NULL, &nat);
    gtk_widget_get_allocation(GTK_WIDGET(btn), &alloc);

    int pop_w = nat.width > 0 ? nat.width : 84;
    int pop_h = nat.height > 0 ? nat.height : 220;
    int x = px + alloc.x + (alloc.width / 2) - (pop_w / 2);
    x = CLAMP(x, px, px + pw - pop_w);
    int y = vc->state->bottom ? (py - pop_h) : (py + ph);

    gtk_window_move(GTK_WINDOW(vc->popup), x, y);
    gtk_window_present(GTK_WINDOW(vc->popup));
}

static gboolean on_popup_key(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)data;
    if (ev->keyval == GDK_KEY_Escape) {
        gtk_widget_hide(w);
        return GDK_EVENT_STOP;
    }
    return GDK_EVENT_PROPAGATE;
}

static void on_destroy(GtkWidget *w, gpointer data) {
    (void)w;
    VolumeCtrl *vc = (VolumeCtrl *)data;
    if (vc->timer_id) {
        g_source_remove(vc->timer_id);
    }
    if (vc->sub_watch) {
        g_source_remove(vc->sub_watch);
    }
    if (vc->sub_pid > 0) {
        kill(vc->sub_pid, 15);
        g_spawn_close_pid(vc->sub_pid);
    }
    if (vc->popup) {
        gtk_widget_destroy(vc->popup);
    }
    g_free(vc);
}

GtkWidget *volume_new(GtkWidget *panel_win, const PanelState *state) {
    VolumeCtrl *vc = g_new0(VolumeCtrl, 1);
    vc->panel_win = panel_win;
    vc->state = state;
    vc->use_pactl = detect_pactl();

    vc->btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(vc->btn), GTK_RELIEF_NONE);
    gtk_widget_add_events(vc->btn, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    gtk_style_context_add_class(gtk_widget_get_style_context(vc->btn), "tray-btn");

    vc->img = gtk_image_new();
    gtk_container_add(GTK_CONTAINER(vc->btn), vc->img);

    vc->popup = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(vc->popup), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(vc->popup), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(vc->popup), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(vc->popup), GDK_WINDOW_TYPE_HINT_POPUP_MENU);
    gtk_window_set_keep_above(GTK_WINDOW(vc->popup), TRUE);
    gtk_window_set_gravity(GTK_WINDOW(vc->popup), GDK_GRAVITY_STATIC);
    gtk_style_context_add_class(gtk_widget_get_style_context(vc->popup), "win7-popup");
    g_signal_connect(vc->popup, "key-press-event", G_CALLBACK(on_popup_key), vc);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 10);

    vc->pct_lbl = gtk_label_new("0");
    vc->scale = gtk_scale_new_with_range(GTK_ORIENTATION_VERTICAL, 0, 100, 1);
    gtk_range_set_inverted(GTK_RANGE(vc->scale), TRUE);
    gtk_scale_set_draw_value(GTK_SCALE(vc->scale), FALSE);
    gtk_widget_set_size_request(vc->scale, 32, 140);

    vc->mute_btn = gtk_toggle_button_new_with_label("Mute");
    gtk_button_set_relief(GTK_BUTTON(vc->mute_btn), GTK_RELIEF_NONE);

    gtk_box_pack_start(GTK_BOX(vbox), vc->pct_lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), vc->scale, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), vc->mute_btn, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(vc->popup), vbox);

    g_signal_connect(vc->scale, "value-changed", G_CALLBACK(on_scale_changed), vc);
    g_signal_connect(vc->mute_btn, "toggled", G_CALLBACK(on_mute_toggled), vc);
    g_signal_connect(vc->btn, "clicked", G_CALLBACK(on_btn_clicked), vc);
    g_signal_connect(vc->btn, "scroll-event", G_CALLBACK(on_btn_scroll), vc);
    g_signal_connect(vc->btn, "destroy", G_CALLBACK(on_destroy), vc);

    read_audio(vc);
    sync_ui(vc);
    if (vc->use_pactl) {
        start_pactl_subscribe(vc);
    }
    if (!vc->sub_watch) {
        vc->timer_id = g_timeout_add_seconds(2, poll_audio, vc);
    }
    return vc->btn;
}
