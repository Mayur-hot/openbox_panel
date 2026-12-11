#include "panel.h"
#include <string.h>

static GtkCssProvider *theme_provider = NULL;

static char *popup_css(const char *bg, const char *fg,
                       const char *list_bg, const char *list_fg,
                       const char *sel_bg, const char *sel_fg,
                       const char *border, const char *sep,
                       int radius) {
    return g_strdup_printf(
        "window.win7-popup {"
        "  background-color: %s; background-image: none; color: %s;"
        "  border: %s; border-radius: %dpx;"
        "}"
        "window.win7-popup list, window.win7-popup viewport {"
        "  background-color: %s; color: %s;"
        "}"
        "window.win7-popup row { background-color: transparent; color: %s; }"
        "window.win7-popup row:hover,"
        "window.win7-popup row:selected,"
        "window.win7-popup button:hover {"
        "  background-color: %s; background-image: none; color: %s;"
        "}"
        "window.win7-popup button {"
        "  background-color: transparent; background-image: none;"
        "  color: %s; border: none; border-radius: %dpx;"
        "}"
        "window.win7-popup entry {"
        "  background-color: %s; background-image: none; color: %s;"
        "  border: 1px solid %s; border-radius: %dpx;"
        "}"
        "window.win7-popup separator { background-color: %s; min-width: 1px; min-height: 1px; }"
        "window.win7-popup scale trough {"
        "  background-color: %s; background-image: none;"
        "  border: 1px solid %s; border-radius: %dpx; min-width: 6px;"
        "}"
        "window.win7-popup scale highlight {"
        "  background-color: %s; background-image: none; border-radius: %dpx;"
        "}"
        "window.win7-popup scale slider {"
        "  background-color: %s; background-image: none;"
        "  border: 1px solid %s; border-radius: %dpx;"
        "  min-width: 16px; min-height: 10px; margin: 0 -6px;"
        "}"
        "window.win7-popup togglebutton:checked {"
        "  background-color: %s; background-image: none; color: %s;"
        "}",
        bg, fg, border, radius,
        list_bg, list_fg,
        list_fg,
        sel_bg, sel_fg,
        fg, radius,
        list_bg, list_fg, sep, radius,
        sep,
        list_bg, sep, radius,
        sel_bg, radius,
        bg, sel_bg, radius,
        sel_bg, sel_fg);
}

static const char *bar_css_for(const char *id) {
    if (!id || strcmp(id, "system") == 0) {
        return "";
    }
    if (strcmp(id, "win2k") == 0) {
        return
            "window.xfce-like-panel {"
            "  background-color: #d4d0c8; background-image: none; color: #000000;"
            "  border-top: 1px solid #ffffff; border-bottom: 1px solid #808080;"
            "}"
            "button.panel-btn {"
            "  background-color: #d4d0c8; background-image: none; color: #000000;"
            "  border-radius: 0; margin: 2px 1px; padding: 0 8px;"
            "  border-top: 1px solid #ffffff; border-left: 1px solid #ffffff;"
            "  border-right: 1px solid #404040; border-bottom: 1px solid #404040;"
            "}"
            "button.panel-btn:hover { background-color: #dcd8d0; }"
            "button.panel-btn:checked, button.panel-btn:active {"
            "  background-color: #e4e1da; font-weight: bold;"
            "  border-top: 1px solid #404040; border-left: 1px solid #404040;"
            "  border-right: 1px solid #ffffff; border-bottom: 1px solid #ffffff;"
            "}"
            "button.start-btn { font-weight: bold; margin: 2px 4px 2px 2px; }"
            "button.show-desktop-btn {"
            "  background-color: #d4d0c8;"
            "  border-top: 1px solid #ffffff; border-left: 1px solid #808080;"
            "  border-right: 1px solid #404040; border-bottom: 1px solid #404040;"
            "}";
    }
    if (strcmp(id, "win7") == 0) {
        return
            "window.xfce-like-panel {"
            "  background-image: linear-gradient(to bottom,"
            "    rgba(195,222,245,0.88), rgba(62,108,150,0.92) 48%,"
            "    rgba(28,58,88,0.95) 50%, rgba(44,86,124,0.92));"
            "  color: #ffffff;"
            "  border-top: 1px solid rgba(255,255,255,0.45);"
            "  border-bottom: 1px solid rgba(12,24,38,0.85);"
            "}"
            "button.panel-btn { color: #ffffff; text-shadow: 0 1px 2px rgba(0,0,0,0.75); }"
            "button.panel-btn:hover { background-color: rgba(255,255,255,0.22); }"
            "button.panel-btn:checked { background-color: rgba(255,255,255,0.32); }"
            "button.start-btn {"
            "  background-image: radial-gradient(ellipse at center, #46b8ff, #145ea8 65%, #0b2d56);"
            "  border-radius: 12px; margin: 2px 4px; padding: 0 12px; font-weight: bold;"
            "}";
    }
    if (strcmp(id, "xp-blue") == 0) {
        return
            "window.xfce-like-panel {"
            "  background-image: linear-gradient(to bottom, #3b88f5, #245edb 18%, #1f53c8 85%, #1941a5);"
            "  color: #ffffff;"
            "}"
            "button.panel-btn { color: #ffffff; }"
            "button.panel-btn:hover { background-color: #4f94f8; }"
            "button.panel-btn:checked { background-color: #163d96; }"
            "button.start-btn {"
            "  background-image: linear-gradient(to bottom, #63c159, #388e2e 50%, #2d7a24);"
            "  border-radius: 0 10px 10px 0; padding: 0 14px; font-weight: bold;"
            "}";
    }
    if (strcmp(id, "xp-silver") == 0) {
        return
            "window.xfce-like-panel {"
            "  background-image: linear-gradient(to bottom, #f4f5f8, #d4d7e2 45%, #b8bccb 55%, #cfd2de);"
            "  color: #1b1e26;"
            "}"
            "button.panel-btn { color: #1b1e26; }"
            "button.panel-btn:hover { background-color: rgba(255,255,255,0.55); }"
            "button.panel-btn:checked { background-color: #9ea4b8; }"
            "button.start-btn {"
            "  background-image: linear-gradient(to bottom, #63c159, #388e2e 50%, #2d7a24);"
            "  color: #ffffff; border-radius: 0 10px 10px 0; padding: 0 14px; font-weight: bold;"
            "}";
    }
    if (strcmp(id, "xp-green") == 0) {
        return
            "window.xfce-like-panel {"
            "  background-image: linear-gradient(to bottom, #b7c38a, #8b9a5b 20%, #738247 85%, #5c6937);"
            "  color: #ffffff;"
            "}"
            "button.panel-btn { color: #ffffff; }"
            "button.panel-btn:hover { background-color: rgba(255,255,255,0.18); }"
            "button.panel-btn:checked { background-color: #556232; }"
            "button.start-btn {"
            "  background-image: linear-gradient(to bottom, #e89b54, #c96f24 55%, #a85717);"
            "  border-radius: 0 10px 10px 0; padding: 0 14px; font-weight: bold;"
            "}";
    }
    if (strcmp(id, "xp-neon") == 0) {
        return
            "window.xfce-like-panel {"
            "  background-image: linear-gradient(to bottom, #161826, #0d0f18);"
            "  color: #7ef9ff; border-bottom: 1px solid #00f5d4;"
            "}"
            "button.panel-btn { color: #7ef9ff; }"
            "button.panel-btn:hover { background-color: rgba(0,245,212,0.18); }"
            "button.panel-btn:checked { background-color: rgba(255,46,166,0.28); color: #ffffff; }"
            "button.start-btn {"
            "  background-image: linear-gradient(to bottom, #00f5d4, #00bbf9);"
            "  color: #091018; border-radius: 0 10px 10px 0; padding: 0 14px; font-weight: bold;"
            "}";
    }
    return "";
}

static char *popup_css_for(const char *id) {
    if (!id || strcmp(id, "system") == 0) {
        return g_strdup("");
    }
    if (strcmp(id, "win2k") == 0) {
        return popup_css("#d4d0c8", "#000000", "#ffffff", "#000000",
                         "#0a246a", "#ffffff", "2px outset #d4d0c8", "#808080", 0);
    }
    if (strcmp(id, "win7") == 0) {
        return popup_css("#dce8f5", "#142233", "#ffffff", "#142233",
                         "#337acc", "#ffffff", "1px solid #2b4c6f", "#9cb4cc", 4);
    }
    if (strcmp(id, "xp-blue") == 0) {
        return popup_css("#d3e5fa", "#0f2b5b", "#ffffff", "#111111",
                         "#316ac5", "#ffffff", "2px solid #1f53c8", "#8fb3e6", 3);
    }
    if (strcmp(id, "xp-silver") == 0) {
        return popup_css("#e3e5ee", "#1b1e26", "#ffffff", "#1b1e26",
                         "#7a8199", "#ffffff", "2px solid #8f95a8", "#b4b8c8", 3);
    }
    if (strcmp(id, "xp-green") == 0) {
        return popup_css("#e7ebd6", "#242916", "#fbfbf5", "#242916",
                         "#8b9a5b", "#ffffff", "2px solid #6b7842", "#b3be8c", 3);
    }
    if (strcmp(id, "xp-neon") == 0) {
        return popup_css("#101320", "#9efcff", "#161a2b", "#d8fcff",
                         "#ff2ea6", "#ffffff", "1px solid #00f5d4", "#00bbf9", 2);
    }
    return g_strdup("");
}

void panel_apply_theme(const char *id) {
    GdkScreen *screen = gdk_screen_get_default();
    if (!theme_provider) {
        theme_provider = gtk_css_provider_new();
        gtk_style_context_add_provider_for_screen(
            screen,
            GTK_STYLE_PROVIDER(theme_provider),
            GTK_STYLE_PROVIDER_PRIORITY_USER);
    }
    char *pop = popup_css_for(id);
    char *full = g_strdup_printf("%s\n%s", bar_css_for(id), pop);
    gtk_css_provider_load_from_data(theme_provider, full, -1, NULL);
    g_free(pop);
    g_free(full);
}
