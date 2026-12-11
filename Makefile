CC=gcc
CFLAGS=-Wall -Wextra -O2
PKGS=gtk+-3.0 gio-unix-2.0 x11
SRCS=main.c dock.c menu_apps.c menu_cfg.c menu_ui.c taskbar.c taskbar_cfg.c taskbar_x11.c taskbar_menu.c taskbar_render.c taskbar_icon.c theme.c tray.c tray_cfg.c tray_sni.c tray_dbusmenu.c tray_ui.c tray_xembed.c clock.c clock_dlg.c start_btn.c volume.c

panel: $(SRCS) panel.h tray_internal.h taskbar_internal.h
	$(CC) $(CFLAGS) $(SRCS) -o $@ $$(pkg-config --cflags --libs $(PKGS))

clean:
	rm -f panel
