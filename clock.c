#include "panel.h"

void clock_load_cfg(gint64 *offset_sec, char **tz_out);
GDateTime *clock_now(gint64 offset_sec, const char *tz_id);
void clock_open_settings(GtkWindow *parent, gint64 *offset_sec, char **tz_id);

typedef struct {
    GtkWidget *panel_win;
    const PanelState *state;
    GtkWidget *btn;
    GtkWidget *bar_lbl;
    GtkWidget *popup;
    GtkWidget *big_time;
    GtkWidget *big_date;
    GtkWidget *month_lbl;
    GtkWidget *grid;
    gint64 offset_sec;
    char *tz_id;
    int view_year;
    int view_month; /* 1..12 */
    gint64 last_bar_min;
    guint timer_id;
} PanelClock;

static void render_month(PanelClock *ck) {
    GList *ch = gtk_container_get_children(GTK_CONTAINER(ck->grid));
    for (GList *l = ch; l != NULL; l = l->next) {
        gtk_widget_destroy(GTK_WIDGET(l->data));
    }
    g_list_free(ch);

    GTimeZone *tz = g_time_zone_new_utc();
    GDateTime *first = g_date_time_new(tz, ck->view_year, ck->view_month, 1, 12, 0, 0);
    if (!first) {
        g_time_zone_unref(tz);
        return;
    }
    char *mtitle = g_date_time_format(first, "%B %Y");
    gtk_label_set_text(GTK_LABEL(ck->month_lbl), mtitle);
    g_free(mtitle);

    int start_col = g_date_time_get_day_of_week(first) % 7; /* Sun=0..Sat=6 */
    int dim = g_date_get_days_in_month((GDateMonth)ck->view_month, (GDateYear)ck->view_year);
    g_date_time_unref(first);
    g_time_zone_unref(tz);

    GDateTime *now = clock_now(ck->offset_sec, ck->tz_id);
    int ty = g_date_time_get_year(now);
    int tm = g_date_time_get_month(now);
    int td = g_date_time_get_day_of_month(now);
    g_date_time_unref(now);

    const char *wdays[7] = { "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" };
    for (int c = 0; c < 7; c++) {
        GtkWidget *w = gtk_label_new(wdays[c]);
        gtk_grid_attach(GTK_GRID(ck->grid), w, c, 0, 1, 1);
    }

    for (int d = 1; d <= dim; d++) {
        int cell = start_col + d - 1;
        char txt[8];
        g_snprintf(txt, sizeof(txt), "%d", d);
        GtkWidget *lbl = gtk_label_new(txt);
        gtk_widget_set_size_request(lbl, 28, 22);
        if (ck->view_year == ty && ck->view_month == tm && d == td) {
            char *mark = g_strdup_printf("<b>[%d]</b>", d);
            gtk_label_set_markup(GTK_LABEL(lbl), mark);
            g_free(mark);
        }
        gtk_grid_attach(GTK_GRID(ck->grid), lbl, cell % 7, (cell / 7) + 1, 1, 1);
    }
    gtk_widget_show_all(ck->grid);
}

static void step_month(PanelClock *ck, int delta) {
    ck->view_month += delta;
    if (ck->view_month < 1) {
        ck->view_month = 12;
        ck->view_year--;
    } else if (ck->view_month > 12) {
        ck->view_month = 1;
        ck->view_year++;
    }
    render_month(ck);
}

static void on_prev_month(GtkButton *b, gpointer d) { (void)b; step_month((PanelClock *)d, -1); }
static void on_next_month(GtkButton *b, gpointer d) { (void)b; step_month((PanelClock *)d, 1); }

static gboolean clock_tick(gpointer user_data) {
    PanelClock *ck = (PanelClock *)user_data;
    GDateTime *now = clock_now(ck->offset_sec, ck->tz_id);

    gint64 cur_min = g_date_time_to_unix(now) / 60;
    if (cur_min != ck->last_bar_min) {
        ck->last_bar_min = cur_min;
        char *bar = g_date_time_format(now, "%H:%M\n%d-%m-%Y");
        gtk_label_set_text(GTK_LABEL(ck->bar_lbl), bar);
        g_free(bar);
    }

    if (gtk_widget_get_visible(ck->popup)) {
        char *t = g_date_time_format(now, "%H:%M:%S");
        char *d = g_date_time_format(now, "%A, %d %B %Y");
        gtk_label_set_text(GTK_LABEL(ck->big_time), t);
        gtk_label_set_text(GTK_LABEL(ck->big_date), d);
        g_free(t);
        g_free(d);
    }
    g_date_time_unref(now);
    return G_SOURCE_CONTINUE;
}

static void on_change_dt(GtkButton *btn, gpointer user_data) {
    (void)btn;
    PanelClock *ck = (PanelClock *)user_data;
    gtk_widget_hide(ck->popup);
    clock_open_settings(GTK_WINDOW(ck->panel_win), &ck->offset_sec, &ck->tz_id);
    ck->last_bar_min = -1;
    clock_tick(ck);
}

static void on_clock_clicked(GtkButton *btn, gpointer user_data) {
    if (g_get_monotonic_time() - ck_last_hide_us < 180000) {
        return;
    }
    PanelClock *ck = (PanelClock *)user_data;
    if (gtk_widget_get_visible(ck->popup)) {
        gtk_widget_hide(ck->popup);
        return;
    }

    GDateTime *now = clock_now(ck->offset_sec, ck->tz_id);
    ck->view_year = g_date_time_get_year(now);
    ck->view_month = g_date_time_get_month(now);
    g_date_time_unref(now);

    render_month(ck);
    gtk_widget_show_all(ck->popup);
    clock_tick(ck);

    int px = 0, py = 0, pw = 0, ph = 0;
    GtkRequisition nat = {0};
    GtkAllocation alloc;
    gtk_window_get_position(GTK_WINDOW(ck->panel_win), &px, &py);
    gtk_window_get_size(GTK_WINDOW(ck->panel_win), &pw, &ph);
    gtk_widget_get_preferred_size(ck->popup, NULL, &nat);
    int pop_w = nat.width > 0 ? nat.width : 240;
    int pop_h = nat.height > 0 ? nat.height : 240;
    gtk_widget_get_allocation(GTK_WIDGET(btn), &alloc);

    int x = px + alloc.x + alloc.width - pop_w;
    if (x < px) {
        x = px;
    }
    if (x + pop_w > px + pw) {
        x = px + pw - pop_w;
    }
    gtk_window_move(GTK_WINDOW(ck->popup), x,
                    ck->state->bottom ? (py - pop_h) : (py + ph));
    gtk_window_present(GTK_WINDOW(ck->popup));
}

static gboolean on_key_press(GtkWidget *w, GdkEventKey *e, gpointer d) {
    (void)d;
    if (e->keyval == GDK_KEY_Escape) {
        gtk_widget_hide(w);
        return GDK_EVENT_STOP;
    }
    return GDK_EVENT_PROPAGATE;
}

static gint64 ck_last_hide_us = 0;

static gboolean on_clock_focus_out(GtkWidget *w, GdkEventFocus *e, gpointer d) {
    (void)e;
    (void)d;
    if (gtk_widget_get_visible(w) && !gtk_window_is_active(GTK_WINDOW(w))) {
        ck_last_hide_us = g_get_monotonic_time();
        gtk_widget_hide(w);
    }
    return GDK_EVENT_PROPAGATE;
}

static void on_clock_destroy(GtkWidget *w, gpointer d) {
    (void)w;
    PanelClock *ck = (PanelClock *)d;
    if (ck->timer_id) {
        g_source_remove(ck->timer_id);
    }
    if (ck->popup) {
        gtk_widget_destroy(ck->popup);
    }
    g_free(ck->tz_id);
    g_free(ck);
}

GtkWidget *clock_new(GtkWidget *panel_win, const PanelState *state) {
    PanelClock *ck = g_new0(PanelClock, 1);
    ck->last_bar_min = -1;
    ck->panel_win = panel_win;
    ck->state = state;
    clock_load_cfg(&ck->offset_sec, &ck->tz_id);

    ck->btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(ck->btn), GTK_RELIEF_NONE);
    gtk_style_context_add_class(gtk_widget_get_style_context(ck->btn), "panel-btn");

    ck->bar_lbl = gtk_label_new("");
    gtk_label_set_justify(GTK_LABEL(ck->bar_lbl), GTK_JUSTIFY_CENTER);
    gtk_container_add(GTK_CONTAINER(ck->btn), ck->bar_lbl);

    ck->popup = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_decorated(GTK_WINDOW(ck->popup), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(ck->popup), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(ck->popup), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(ck->popup), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_window_set_keep_above(GTK_WINDOW(ck->popup), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(ck->popup), "win7-popup");
    gtk_window_set_gravity(GTK_WINDOW(ck->popup), GDK_GRAVITY_STATIC);
    g_signal_connect(ck->popup, "key-press-event", G_CALLBACK(on_key_press), ck);
    g_signal_connect(ck->popup, "focus-out-event", G_CALLBACK(on_clock_focus_out), ck);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 10);

    ck->big_time = gtk_label_new("");
    ck->big_date = gtk_label_new("");

    GtkWidget *nav = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    GtkWidget *prev = gtk_button_new_with_label("<");
    GtkWidget *next = gtk_button_new_with_label(">");
    gtk_button_set_relief(GTK_BUTTON(prev), GTK_RELIEF_NONE);
    gtk_button_set_relief(GTK_BUTTON(next), GTK_RELIEF_NONE);
    ck->month_lbl = gtk_label_new("");
    g_signal_connect(prev, "clicked", G_CALLBACK(on_prev_month), ck);
    g_signal_connect(next, "clicked", G_CALLBACK(on_next_month), ck);
    gtk_box_pack_start(GTK_BOX(nav), prev, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(nav), ck->month_lbl, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(nav), next, FALSE, FALSE, 0);

    ck->grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(ck->grid), 3);
    gtk_grid_set_column_spacing(GTK_GRID(ck->grid), 4);

    GtkWidget *cfg = gtk_button_new_with_label("Change date and time...");
    gtk_button_set_relief(GTK_BUTTON(cfg), GTK_RELIEF_NONE);
    g_signal_connect(cfg, "clicked", G_CALLBACK(on_change_dt), ck);

    gtk_box_pack_start(GTK_BOX(vbox), ck->big_time, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), ck->big_date, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), nav, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(vbox), ck->grid, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox),
                       gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(vbox), cfg, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(ck->popup), vbox);

    g_signal_connect(ck->btn, "clicked", G_CALLBACK(on_clock_clicked), ck);
    g_signal_connect(ck->btn, "destroy", G_CALLBACK(on_clock_destroy), ck);

    clock_tick(ck);
    ck->timer_id = g_timeout_add_seconds(1, clock_tick, ck);
    return ck->btn;
}
