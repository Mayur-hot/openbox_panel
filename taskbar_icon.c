#include "taskbar_internal.h"
#include <gdk/gdkx.h>
#include <X11/Xatom.h>
#include <string.h>

static void free_pixels(guchar *pixels, gpointer data) {
    (void)data;
    g_free(pixels);
}

static GdkPixbuf *pixbuf_from_net_wm_icon(Display *dpy, Window w, int target) {
    Atom prop = XInternAtom(dpy, "_NET_WM_ICON", False);
    Atom type;
    int fmt;
    unsigned long n, after;
    unsigned char *raw = NULL;

    GdkDisplay *gd = gdk_display_get_default();
    gdk_x11_display_error_trap_push(gd);
    int rc = XGetWindowProperty(dpy, w, prop, 0, 131072, False, XA_CARDINAL,
                                &type, &fmt, &n, &after, &raw);
    if (gdk_x11_display_error_trap_pop(gd) != 0 || rc != Success || !raw) {
        if (raw) {
            XFree(raw);
        }
        return NULL;
    }

    const unsigned long *arr = (const unsigned long *)raw;
    const unsigned long *best = NULL;
    unsigned long best_w = 0, best_h = 0;

    for (unsigned long i = 0; i + 2 <= n; ) {
        unsigned long iw = arr[i];
        unsigned long ih = arr[i + 1];
        if (iw == 0 || ih == 0 || iw > 512 || ih > 512) {
            break;
        }
        unsigned long count = iw * ih;
        if (i + 2 + count > n) {
            break;
        }
        if (!best ||
            (best_w < (unsigned long)target && iw > best_w) ||
            (iw >= (unsigned long)target && (best_w < (unsigned long)target || iw < best_w))) {
            best = arr + i + 2;
            best_w = iw;
            best_h = ih;
        }
        i += 2 + count;
    }

    GdkPixbuf *out = NULL;
    if (best) {
        guchar *rgba = g_malloc((gsize)(best_w * best_h * 4));
        for (unsigned long p = 0; p < best_w * best_h; p++) {
            unsigned long argb = best[p] & 0xFFFFFFFFUL;
            rgba[p * 4 + 0] = (guchar)((argb >> 16) & 0xFF);
            rgba[p * 4 + 1] = (guchar)((argb >> 8) & 0xFF);
            rgba[p * 4 + 2] = (guchar)(argb & 0xFF);
            rgba[p * 4 + 3] = (guchar)((argb >> 24) & 0xFF);
        }
        GdkPixbuf *full = gdk_pixbuf_new_from_data(
            rgba, GDK_COLORSPACE_RGB, TRUE, 8,
            (int)best_w, (int)best_h, (int)(best_w * 4),
            free_pixels, NULL);
        if ((int)best_w != target || (int)best_h != target) {
            out = gdk_pixbuf_scale_simple(full, target, target, GDK_INTERP_BILINEAR);
            g_object_unref(full);
        } else {
            out = full;
        }
    }

    XFree(raw);
    return out;
}

GtkWidget *tb_make_icon(Taskbar *tb, Window w, int size) {
    GdkPixbuf *pb = pixbuf_from_net_wm_icon(tb->dpy, w, size);
    if (pb) {
        GtkWidget *img = gtk_image_new_from_pixbuf(pb);
        g_object_unref(pb);
        return img;
    }

    char *cls = tb_get_class(tb, w);
    char *low = g_ascii_strdown(cls, -1);
    g_free(cls);

    GtkIconTheme *theme = gtk_icon_theme_get_default();
    const char *name = gtk_icon_theme_has_icon(theme, low)
        ? low
        : "application-x-executable";
    GtkWidget *img = gtk_image_new_from_icon_name(name, GTK_ICON_SIZE_MENU);
    gtk_image_set_pixel_size(GTK_IMAGE(img), size);
    g_free(low);
    return img;
}
