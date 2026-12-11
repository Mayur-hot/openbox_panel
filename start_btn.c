#include "panel.h"

typedef struct {
    GtkWidget *btn;
    GtkWidget *box;
    char *label;
    char *icon;
    char *layout; /* "text", "icon", "icon-text", "text-icon" */
} StartBtn;

static StartBtn *sb_singleton = NULL;

static char *sb_ini_path(void) {
    return g_build_filename(g_get_user_config_dir(), "my-panel", "panel.ini", NULL);
}

static void sb_load(StartBtn *sb) {
    char *path = sb_ini_path();
    GKeyFile *kf = g_key_file_new();
    g_free(sb->label);
    g_free(sb->icon);
    g_free(sb->layout);
    sb->label = NULL;
    sb->icon = NULL;
    sb->layout = NULL;

    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        sb->label = g_key_file_get_string(kf, "start", "label", NULL);
        sb->icon = g_key_file_get_string(kf, "start", "icon", NULL);
        sb->layout = g_key_file_get_string(kf, "start", "layout", NULL);
    }
    g_key_file_free(kf);
    g_free(path);

    if (!sb->label) {
        sb->label = g_strdup("Start");
    }
    if (!sb->icon) {
        sb->icon = g_strdup("start-here");
    }
    if (!sb->layout || !*sb->layout) {
        g_free(sb->layout);
        sb->layout = g_strdup("icon-text");
    }
}

static void sb_save(const StartBtn *sb) {
    char *path = sb_ini_path();
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);
    g_key_file_set_string(kf, "start", "label", sb->label ? sb->label : "");
    g_key_file_set_string(kf, "start", "icon", sb->icon ? sb->icon : "");
    g_key_file_set_string(kf, "start", "layout", sb->layout ? sb->layout : "icon-text");
    g_key_file_save_to_file(kf, path, NULL);
    g_key_file_free(kf);
    g_free(path);
}

static GtkWidget *make_start_icon(const char *icon) {
    if (icon && g_file_test(icon, G_FILE_TEST_IS_REGULAR)) {
        GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale(icon, 18, 18, TRUE, NULL);
        if (pb) {
            GtkWidget *img = gtk_image_new_from_pixbuf(pb);
            g_object_unref(pb);
            return img;
        }
    }
    const char *name = (icon && *icon) ? icon : "start-here";
    GtkWidget *img = gtk_image_new_from_icon_name(name, GTK_ICON_SIZE_MENU);
    gtk_image_set_pixel_size(GTK_IMAGE(img), 18);
    return img;
}

static void sb_render(StartBtn *sb) {
    GList *ch = gtk_container_get_children(GTK_CONTAINER(sb->box));
    for (GList *l = ch; l != NULL; l = l->next) {
        gtk_widget_destroy(GTK_WIDGET(l->data));
    }
    g_list_free(ch);

    gboolean show_icon = g_strcmp0(sb->layout, "text") != 0;
    gboolean show_text = g_strcmp0(sb->layout, "icon") != 0 && sb->label && *sb->label;
    gboolean text_first = g_strcmp0(sb->layout, "text-icon") == 0;

    GtkWidget *img = show_icon ? make_start_icon(sb->icon) : NULL;
    GtkWidget *lbl = show_text ? gtk_label_new(sb->label) : NULL;

    if (text_first) {
        if (lbl) {
            gtk_box_pack_start(GTK_BOX(sb->box), lbl, FALSE, FALSE, 0);
        }
        if (img) {
            gtk_box_pack_start(GTK_BOX(sb->box), img, FALSE, FALSE, 0);
        }
    } else {
        if (img) {
            gtk_box_pack_start(GTK_BOX(sb->box), img, FALSE, FALSE, 0);
        }
        if (lbl) {
            gtk_box_pack_start(GTK_BOX(sb->box), lbl, FALSE, FALSE, 0);
        }
    }
    gtk_widget_show_all(sb->box);
}

static void sb_destroy(GtkWidget *w, gpointer d) {
    (void)w;
    StartBtn *sb = (StartBtn *)d;
    if (sb_singleton == sb) {
        sb_singleton = NULL;
    }
    g_free(sb->label);
    g_free(sb->icon);
    g_free(sb->layout);
    g_free(sb);
}

GtkWidget *start_btn_new(void) {
    StartBtn *sb = g_new0(StartBtn, 1);
    sb_load(sb);

    sb->btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(sb->btn), GTK_RELIEF_NONE);
    gtk_style_context_add_class(gtk_widget_get_style_context(sb->btn), "panel-btn");
    gtk_style_context_add_class(gtk_widget_get_style_context(sb->btn), "start-btn");

    sb->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_container_add(GTK_CONTAINER(sb->btn), sb->box);
    sb_render(sb);

    g_signal_connect(sb->btn, "destroy", G_CALLBACK(sb_destroy), sb);
    sb_singleton = sb;
    return sb->btn;
}

static const char *LAYOUT_IDS[] = { "icon-text", "text-icon", "icon", "text" };

static void apply_from_widgets(GtkEntry *txt, GtkEntry *ico, GtkComboBox *lay) {
    if (!sb_singleton) {
        return;
    }
    int idx = gtk_combo_box_get_active(lay);
    if (idx < 0 || idx >= (int)G_N_ELEMENTS(LAYOUT_IDS)) {
        idx = 0;
    }
    g_free(sb_singleton->label);
    g_free(sb_singleton->icon);
    g_free(sb_singleton->layout);
    sb_singleton->label = g_strdup(gtk_entry_get_text(txt));
    sb_singleton->icon = g_strdup(gtk_entry_get_text(ico));
    sb_singleton->layout = g_strdup(LAYOUT_IDS[idx]);
    sb_render(sb_singleton);
    sb_save(sb_singleton);
}

typedef struct {
    GtkEntry *txt;
    GtkEntry *ico;
    GtkComboBox *lay;
} StartPrefs;

static void on_start_pref_changed(GtkWidget *w, gpointer d) {
    (void)w;
    StartPrefs *p = (StartPrefs *)d;
    apply_from_widgets(p->txt, p->ico, p->lay);
}

static void on_browse_icon(GtkButton *btn, gpointer d) {
    (void)btn;
    StartPrefs *p = (StartPrefs *)d;
    GtkWidget *fc = gtk_file_chooser_dialog_new(
        "Choose Start Icon", NULL, GTK_FILE_CHOOSER_ACTION_OPEN,
        "_Cancel", GTK_RESPONSE_CANCEL, "_Open", GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *flt = gtk_file_filter_new();
    gtk_file_filter_add_pixbuf_formats(flt);
    gtk_file_chooser_set_filter(GTK_FILE_CHOOSER(fc), flt);

    if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
        char *file = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
        if (file) {
            gtk_entry_set_text(p->ico, file);
            g_free(file);
        }
    }
    gtk_widget_destroy(fc);
}

static void prefs_free(gpointer d, GClosure *c) {
    (void)c;
    g_free(d);
}

void start_btn_add_settings(GtkWidget *area) {
    if (!sb_singleton) {
        return;
    }
    StartPrefs *p = g_new0(StartPrefs, 1);

    GtkWidget *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(r1), 8);
    GtkWidget *txt = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(txt), sb_singleton->label);
    gtk_box_pack_start(GTK_BOX(r1), gtk_label_new("Start text"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(r1), txt, TRUE, TRUE, 0);

    GtkWidget *r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(r2), 8);
    GtkWidget *ico = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(ico), sb_singleton->icon);
    GtkWidget *browse = gtk_button_new_with_label("...");
    gtk_box_pack_start(GTK_BOX(r2), gtk_label_new("Start icon"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(r2), browse, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(r2), ico, TRUE, TRUE, 0);

    GtkWidget *r3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(r3), 8);
    GtkWidget *lay = gtk_combo_box_text_new();
    const char *names[] = { "Icon + Text", "Text + Icon", "Icon only", "Text only" };
    int active = 0;
    for (int i = 0; i < (int)G_N_ELEMENTS(LAYOUT_IDS); i++) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(lay), names[i]);
        if (g_strcmp0(sb_singleton->layout, LAYOUT_IDS[i]) == 0) {
            active = i;
        }
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(lay), active);
    gtk_box_pack_start(GTK_BOX(r3), gtk_label_new("Start style"), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(r3), lay, FALSE, FALSE, 0);

    p->txt = GTK_ENTRY(txt);
    p->ico = GTK_ENTRY(ico);
    p->lay = GTK_COMBO_BOX(lay);

    g_signal_connect(txt, "changed", G_CALLBACK(on_start_pref_changed), p);
    g_signal_connect(ico, "changed", G_CALLBACK(on_start_pref_changed), p);
    g_signal_connect(lay, "changed", G_CALLBACK(on_start_pref_changed), p);
    g_signal_connect_data(browse, "clicked", G_CALLBACK(on_browse_icon), p, prefs_free, 0);

    gtk_box_pack_start(GTK_BOX(area), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(area), r1, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(area), r2, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(area), r3, FALSE, FALSE, 0);
}
