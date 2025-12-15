#!/bin/bash

# Launch Wayland Magnifier with XWayland backend (QT_QPA_PLATFORM=xcb)
# Required because:
# 1. PipeWire ScreenCast works through XDG portal (compatible with both Wayland and X11)
# 2. Window position (needed for cursor-to-frame coordinate mapping) is only
#    available on X11/XWayland, not on native Wayland

SCRIPT_DIR="$(dirname "$0")"
cd "$SCRIPT_DIR/build" || { echo "Build directory not found. Run 'cmake .. && make' first."; exit 1; }

QT_QPA_PLATFORM=xcb ./wayland-magnifier
