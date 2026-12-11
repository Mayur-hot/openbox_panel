# openbox_panel

A lightweight C panel for X11/Openbox modeled after the Windows 7 taskbar—focused on a few practical options and nothing more.

## Features

- **Dock & struts**: Reserves screen space with `_NET_WM_STRUT` and `_NET_WM_STRUT_PARTIAL`, supporting top or bottom placement and 22–64 px height.
- **Start menu**: Scans standard `.desktop` directories, supports live search, pinned entries, All Programs toggle, and quick links.
- **Taskbar**: Tracks X11 windows with icons, rendering, and window menus.
- **System tray**: Supports legacy XEmbed icons as well as StatusNotifierItem (SNI) and DBusMenu.
- **Clock & calendar**: Shows time/date on the bar with a calendar popup and an offset + `zone1970.tab` timezone dialog (no root required).
- **Volume & Show Desktop**: Built-in volume control and Show Desktop button at the panel edge.
- **Themes**: `system`, `win2k`, `win7`, `xp-blue`, `xp-silver`, `xp-green`, and `xp-neon`.

## Dependencies

Build packages (`pkg-config` modules: `gtk+-3.0`, `gio-unix-2.0`, `x11`):

- **Debian / Ubuntu**: `sudo apt install -y build-essential pkg-config libgtk-3-dev libglib2.0-dev libx11-dev`
- **Arch**: `sudo pacman -S base-devel pkgconf gtk3 glib2 libx11`
- **Fedora**: `sudo dnf install gcc make pkgconf-pkg-config gtk3-devel glib2-devel libX11-devel`

## Build

```sh
git clone https://github.com
cd openbox_panel
make
```

This builds the `./panel` binary. Clean build output with `make clean`.

## Run with Openbox

Add to `~/.config/openbox/autostart` (adjust the path):

```sh
/path/to/openbox_panel/panel &
```

Right-click the panel to switch **Top / Bottom** or open **Panel Settings...**.

## Configuration

Settings are stored in `~/.config/my-panel/panel.ini`:

- `[panel]`: `bottom`, `height` (`22`–`64`), `theme`
- `[start_menu]`: `pinned`, `width`, `height`, `show_right`
- `[clock]`: `offset_sec`, `tz`

## Notes

- Some Start menu right-column shortcuts call `xfce4-settings-manager`, `xfce4-appearance-settings`, `x-terminal-emulator`, `openbox --exit`, and `systemctl poweroff`.
- `panel.c` is an older standalone prototype and is not compiled by `Makefile`.
