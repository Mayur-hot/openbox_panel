#ifndef PANEL_H
#define PANEL_H

#include <gtk/gtk.h>

#define BAR_HEIGHT 28
#define PANEL_BOTTOM FALSE

typedef struct {
    GdkRectangle geom;
    int height;
    gboolean bottom;
    char *theme;
} PanelState;

typedef struct StartMenu StartMenu;

int panel_target_y(const PanelState *state);
void configure_openbox_dock(GtkWidget *win, const PanelState *state);
void set_strut_enabled(GtkWidget *widget, const PanelState *state, gboolean enabled);
void dock_on_realize(GtkWidget *widget, gpointer user_data);
gboolean dock_on_map_event(GtkWidget *widget, GdkEvent *event, gpointer user_data);

void panel_set_edge(GtkWidget *win, PanelState *state, gboolean bottom);
gboolean panel_load_bottom(void);
void panel_save_bottom(gboolean bottom);
StartMenu *start_menu_new(GtkWidget *panel_win, const PanelState *state);
void start_menu_toggle(GtkButton *btn, gpointer user_data);
void start_menu_free(StartMenu *sm);

GtkWidget *taskbar_new(void);

void panel_apply_theme(const char *id);
char *panel_load_theme(void);
void panel_set_theme(PanelState *state, const char *id);

GtkWidget *tray_new(GtkWidget *panel_win, const PanelState *state);

GtkWidget *clock_new(GtkWidget *panel_win, const PanelState *state);

GtkWidget *show_desktop_new(void);

GtkWidget *start_btn_new(void);
void start_btn_add_settings(GtkWidget *area);

void menu_cfg_add_settings(GtkWidget *area);

void taskbar_cfg_add_settings(GtkWidget *area);

int panel_load_height(void);
void panel_set_height(GtkWidget *win, PanelState *state, int height);
void panel_reset_defaults(GtkWidget *win, PanelState *state);

GtkWidget *volume_new(GtkWidget *panel_win, const PanelState *state);

#endif
