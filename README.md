# Wayland Magnifier

A pixel magnifier application with image freeze capability for Linux, written in Qt6/C++.

Uses PipeWire ScreenCast for screen capture - works on Ubuntu with Wayland and X11.

## How it works

1. Launch the application - a black window appears
2. **Click in the window** - a system dialog will appear asking for screen sharing permission
3. **Select the screen** and confirm
4. **Click and hold** the left mouse button in the magnifier window
5. **Move the mouse across the screen** - the magnifier window shows magnified content under the cursor
6. **Release the mouse button** - the image freezes and remains in the magnifier window
7. **Click and hold on the frozen image** - the crosshair follows the cursor inside the image
8. **Release the button** - the pixel position is locked, the status bar shows color and position
9. **Right-click** - context menu with copy to clipboard options
10. To capture a new area - click and drag outside the application window

## Requirements

- Qt6 (Core, Gui, Widgets, DBus)
- PipeWire (libpipewire-0.3-dev)
- CMake >= 3.16
- C++ compiler with C++17 support

## Installing dependencies (Ubuntu 22.04+)

```bash
sudo apt install qt6-base-dev libpipewire-0.3-dev cmake build-essential
```

## Building

```bash
mkdir build
cd build
cmake ..
make
```

## Installation (optional)

### Install for current user only (~/.local)

```bash
cd build
cmake -DCMAKE_INSTALL_PREFIX=~/.local ..
make
make install
```

### Install system-wide (/usr)

```bash
cd build
cmake -DCMAKE_INSTALL_PREFIX=/usr ..
make
sudo make install
sudo gtk-update-icon-cache /usr/share/icons/hicolor/
```

This installs:
- `wayland-magnifier` - the binary
- `wayland-magnifier-launch` - launcher script (sets QT_QPA_PLATFORM=xcb)
- Icon in `share/icons/hicolor/scalable/apps/`
- Desktop entry in `share/applications/`

## Running

### Method 1: Use the launch script (recommended)
```bash
./run.sh
```

### Method 2: Manual launch

```bash
QT_QPA_PLATFORM=xcb ./build/wayland-magnifier
```

> **Note:** The application requires running in XWayland mode (`QT_QPA_PLATFORM=xcb`) because:
> 1. PipeWire ScreenCast requires XDG portal for screen capture
> 2. Window position (needed for cursor-to-frame coordinate mapping) is only available on X11/XWayland

## Controls

### Screen capture
- **Left mouse button (click)**: First click starts the portal and asks for permission
- **Left mouse button (hold) + move outside window**: Capture from screen
- **Left mouse button (release)**: Freeze image

### Frozen image inspection
- **Left mouse button (hold) inside window**: Crosshair follows the mouse
- **Left mouse button (release)**: Locks pixel position
- **Right mouse button**: Context menu (copy RGB/position to clipboard)
- **Ctrl+C**: Copy color in #RRGGBB format

### Mode switching
- **During inspection, drag outside window**: Switches to capture mode
- **During capture, enter window**: Freezes and switches to inspection mode

### Other
- **Scroll wheel** or **+/-**: Change magnification (also works on frozen image)
- **Alt + Left mouse button + drag**: Move magnifier window
- **Q** or **Esc**: Exit application

## Features

- Screen capture via PipeWire ScreenCast (secure, with user consent)
- Real-time pixel magnification under mouse cursor
- Image freeze on mouse button release
- **Status bar** with information:
  - Color preview (swatch)
  - Color in HEX format (#RRGGBB)
  - Color in decimal format (R, G, B)
  - Pixel position on screen
  - Current magnification
- **Pixel inspector** - click and hold on frozen image to select pixel
- **Context menu** with clipboard copy options:
  - Copy RGB (#RRGGBB)
  - Copy RGB (R, G, B)
  - Copy position
- Grid showing pixel boundaries
- HiDPI support (screen scaling)
- Always-on-top window
- Interactive zoom control

## Architecture

The application consists of three main components:

1. **ScreenCastPortal** - XDG portal communication via DBus, user consent handling
2. **PipeWireStream** - video frame capture from PipeWire
3. **WaylandMagnifierWindow** - user interface, magnification and display

## Differences from standard magnifier

- Does not automatically track mouse movement
- Requires active mouse button hold to track
- Allows freezing image for careful analysis
- Two modes with held button:
  - Inside window: frozen image inspection
  - Outside window: screen capture
- Pixel inspector with RGB color reading and clipboard copy
- Ideal for precise single pixel examination
- Works on Wayland (via portal, with user consent)

## License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## Acknowledgments

This program was written with significant help from [Claude](https://claude.ai) and [Claude Code](https://claude.ai/claude-code) - an AI assistant by Anthropic.
