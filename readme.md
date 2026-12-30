# deskicons

Desktop icons for wlroots-based Wayland compositors such as Hyprland and Sway. Written in C++ with Qt 6 and LayerShellQt.

## Features

- Shows the contents of your Desktop folder over your wallpaper, and updates when files change
- Drag icons to rearrange them on a grid; positions are remembered
- Box-select multiple icons
- App finder for adding application launchers
- Uses your GNOME icon theme, or any installed theme you pick
- Settings for font, icon theme and highlight color
- Right-click menu: open, rename, move to Trash, new folder, arrange icons

## Requirements

A compositor with `wlr-layer-shell` support. GNOME is not supported.

```bash
# Arch
sudo pacman -S --needed base-devel cmake qt6-base qt6-wayland layer-shell-qt

# Fedora
sudo dnf install gcc-c++ cmake qt6-qtbase-devel qt6-qtwayland layer-shell-qt-devel

# Debian 13 / Ubuntu 24.10+
sudo apt install g++ cmake qt6-base-dev qt6-wayland liblayershellqtinterface-dev
```

`gsettings` is used to read the GNOME icon theme, and `gio` to launch applications.

## Build and install

From the repository folder:

```bash
cmake -B build
cmake --build build
sudo cmake --install build
```

## Autostart

Hyprland (`hyprland.conf`):

```
exec-once = deskicons
```

Sway (`config`):

```
exec deskicons
```

## Usage

| Action | How |
| --- | --- |
| Open | Double-click |
| Move | Drag |
| Select several | Drag a box on empty space |
| Add an app | Right-click the desktop, then **Add Application…** |
| Change settings | Right-click the desktop, then **Settings…** |
| Rename or trash | Right-click an icon |

Settings and icon positions are stored in `~/.config/deskicons/`.

## Limitations

- Shows on one monitor only
- No keyboard shortcuts, because the desktop never takes keyboard focus (this keeps new windows focused)
- No image thumbnails
- No drag and drop into folders or other applications
- Icons are not recolored to match KDE color schemes
