#ifndef TRAY_INTERNAL_H
#define TRAY_INTERNAL_H

#include "panel.h"
#include <X11/Xlib.h>

#define TRAY_ICON_SIZE 18

typedef struct SniHost SniHost;

GHashTable *tray_load_hidden_keys(void);
void tray_save_hidden_keys(GHashTable *set);
SniHost *sni_host_new(void (*on_changed)(gpointer), gpointer user_data);
guint sni_host_len(SniHost *sh);
void sni_host_get(SniHost *sh, guint i, const char **key,
                  const char **label, GtkWidget **widget);
void sni_host_free(SniHost *sh);

typedef struct {
    GtkWidget *widget;
    char *key;
    char *label;
} XEmbedItem;

typedef struct {
    GtkWidget *panel_win;
    const PanelState *state;
    GtkWidget *root_box;
    GtkWidget *visible_box;
    GtkWidget *overflow_btn;
    GtkWidget *overflow_popup;
    GtkWidget *overflow_grid;
    GPtrArray *xembed;
    GHashTable *hidden_keys;
    SniHost *sni;
    Display *dpy;
    Window root;
    Window mgr_win;
    Atom sel_atom;
    Atom opcode_atom;
    Atom orient_atom;
    Atom show_desktop_atom;
} Tray;

void tray_relayout(Tray *tr);
void tray_open_customize(GtkButton *btn, gpointer user_data);

#endif
