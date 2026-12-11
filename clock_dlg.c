#include "panel.h"
#include <string.h>

static char *clock_ini_path(void) {
    return g_build_filename(g_get_user_config_dir(), "my-panel", "panel.ini", NULL);
}

void clock_load_cfg(gint64 *offset_sec, char **tz_out) {
    char *path = clock_ini_path();
    GKeyFile *kf = g_key_file_new();
    *offset_sec = 0;
    *tz_out = NULL;

    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        *offset_sec = g_key_file_get_int64(kf, "clock", "offset_sec", NULL);
        *tz_out = g_key_file_get_string(kf, "clock", "tz", NULL);
    }
    g_key_file_free(kf);
    g_free(path);
}

void clock_save_cfg(gint64 offset_sec, const char *tz) {
    char *path = clock_ini_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);
    g_key_file_set_int64(kf, "clock", "offset_sec", offset_sec);
    if (tz && *tz) {
        g_key_file_set_string(kf, "clock", "tz", tz);
    } else {
        g_key_file_remove_key(kf, "clock", "tz", NULL);
    }
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

GDateTime *clock_now(gint64 offset_sec, const char *tz_id) {
    GTimeZone *tz = (tz_id && *tz_id)
        ? g_time_zone_new_identifier(tz_id)
        : NULL;
    if (!tz) {
        tz = g_time_zone_new_local();
    }
    GDateTime *base = g_date_time_new_now(tz);
    GDateTime *adj = g_date_time_add_seconds(base, (gdouble)offset_sec);
    g_date_time_unref(base);
    g_time_zone_unref(tz);
    return adj;
}

static void load_zoneinfo(GtkComboBoxText *combo, const char *cur_tz) {
    char *contents = NULL;
    GPtrArray *zones = g_ptr_array_new_with_free_func(g_free);

    if (g_file_get_contents("/usr/share/zoneinfo/zone1970.tab", &contents, NULL, NULL)) {
        char **lines = g_strsplit(contents, "\n", -1);
        for (int i = 0; lines[i] != NULL; i++) {
            if (!lines[i][0] || lines[i][0] == '#') {
                continue;
            }
            char **cols = g_strsplit(lines[i], "\t", 4);
            if (cols[0] && cols[1] && cols[2] && *cols[2]) {
                g_ptr_array_add(zones, g_strdup(cols[2]));
            }
            g_strfreev(cols);
        }
        g_strfreev(lines);
        g_free(contents);
    }

    if (zones->len == 0) {
        g_ptr_array_add(zones, g_strdup("UTC"));
    }

    gtk_combo_box_text_append_text(combo, "System local");
    int active = 0;
    for (guint i = 0; i < zones->len; i++) {
        const char *z = g_ptr_array_index(zones, i);
        gtk_combo_box_text_append_text(combo, z);
        if (cur_tz && g_strcmp0(cur_tz, z) == 0) {
            active = (int)i + 1;
        }
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), active);
    g_ptr_array_free(zones, TRUE);
}

void clock_open_settings(GtkWindow *parent, gint64 *offset_sec, char **tz_id) {
    GtkWidget *dlg = gtk_dialog_new_with_buttons(
        "Date and Time", parent, GTK_DIALOG_MODAL,
        "_Reset", GTK_RESPONSE_REJECT,
        "_Cancel", GTK_RESPONSE_CANCEL,
        "_Apply", GTK_RESPONSE_APPLY, NULL);

    GtkWidget *cal = gtk_calendar_new();
    GtkWidget *h_spin = gtk_spin_button_new_with_range(0, 23, 1);
    GtkWidget *m_spin = gtk_spin_button_new_with_range(0, 59, 1);
    GtkWidget *s_spin = gtk_spin_button_new_with_range(0, 59, 1);
    GtkWidget *tz_combo = gtk_combo_box_text_new();

    GDateTime *now = clock_now(*offset_sec, *tz_id);
    gtk_calendar_select_month(GTK_CALENDAR(cal),
                              (guint)(g_date_time_get_month(now) - 1),
                              (guint)g_date_time_get_year(now));
    gtk_calendar_select_day(GTK_CALENDAR(cal),
                            (guint)g_date_time_get_day_of_month(now));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(h_spin), g_date_time_get_hour(now));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(m_spin), g_date_time_get_minute(now));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(s_spin), g_date_time_get_second(now));
    g_date_time_unref(now);

    load_zoneinfo(GTK_COMBO_BOX_TEXT(tz_combo), *tz_id);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 10);

    GtkWidget *trow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_pack_start(GTK_BOX(trow), gtk_label_new("Time:"), FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(trow), h_spin, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(trow), gtk_label_new(":"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(trow), m_spin, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(trow), gtk_label_new(":"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(trow), s_spin, FALSE, FALSE, 0);

    GtkWidget *tzrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(tzrow), gtk_label_new("Time zone:"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tzrow), tz_combo, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(vbox), cal, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), trow, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), tzrow, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))),
                       vbox, TRUE, TRUE, 0);
    gtk_widget_show_all(dlg);

    int resp = gtk_dialog_run(GTK_DIALOG(dlg));
    if (resp == GTK_RESPONSE_REJECT) {
        *offset_sec = 0;
        g_free(*tz_id);
        *tz_id = NULL;
        clock_save_cfg(0, NULL);
    } else if (resp == GTK_RESPONSE_APPLY) {
        char *picked = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(tz_combo));
        g_free(*tz_id);
        *tz_id = (picked && g_strcmp0(picked, "System local") != 0) ? picked : NULL;
        if (!*tz_id) {
            g_free(picked);
        }

        GTimeZone *tz = *tz_id ? g_time_zone_new_identifier(*tz_id) : NULL;
        if (!tz) {
            tz = g_time_zone_new_local();
        }
        guint y = 0, m = 0, d = 0;
        gtk_calendar_get_date(GTK_CALENDAR(cal), &y, &m, &d);

        GDateTime *target = g_date_time_new(
            tz, (gint)y, (gint)(m + 1), (gint)d,
            gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(h_spin)),
            gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(m_spin)),
            (gdouble)gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(s_spin)));
        GDateTime *real_now = g_date_time_new_now(tz);
        if (target) {
            *offset_sec = g_date_time_to_unix(target) - g_date_time_to_unix(real_now);
            g_date_time_unref(target);
        }
        g_date_time_unref(real_now);
        g_time_zone_unref(tz);
        clock_save_cfg(*offset_sec, *tz_id);
    }

    gtk_widget_destroy(dlg);
}
