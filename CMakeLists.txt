cmake_minimum_required(VERSION 3.16)
project(wayland-magnifier VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Use GNUInstallDirs for standard installation paths
include(GNUInstallDirs)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PIPEWIRE REQUIRED libpipewire-0.3)

add_executable(wayland-magnifier
    src/main.cpp
    src/WaylandMagnifierWindow.cpp
    src/WaylandMagnifierWindow.h
    src/ScreenCastPortal.cpp
    src/ScreenCastPortal.h
    src/PipeWireStream.cpp
    src/PipeWireStream.h
)

target_include_directories(wayland-magnifier PRIVATE ${PIPEWIRE_INCLUDE_DIRS})

target_link_libraries(wayland-magnifier
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::DBus
    ${PIPEWIRE_LIBRARIES}
)

# Installation rules

# Install binary
install(TARGETS wayland-magnifier
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Generate launcher script with correct path
set(LAUNCHER_SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/wayland-magnifier-launch")
file(WRITE ${LAUNCHER_SCRIPT}
"#!/bin/bash
# Wayland Magnifier launcher
# Requires XWayland mode for proper window position detection
QT_QPA_PLATFORM=xcb exec ${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/wayland-magnifier \"$@\"
")

# Install launcher script
install(PROGRAMS ${LAUNCHER_SCRIPT}
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Install icon
install(FILES icons/wayland-magnifier.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)

# Generate .desktop file with correct path
set(DESKTOP_FILE "${CMAKE_CURRENT_BINARY_DIR}/wayland-magnifier.desktop")
file(WRITE ${DESKTOP_FILE}
"[Desktop Entry]
Name=Wayland Magnifier
Comment=Pixel magnifier with freeze capability for Wayland
Exec=${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/wayland-magnifier-launch
Icon=wayland-magnifier
Terminal=false
Type=Application
Categories=Graphics;Utility;
Keywords=magnifier;zoom;pixel;color;picker;screen;capture;
")

# Install .desktop file
install(FILES ${DESKTOP_FILE}
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

# Print installation info
message(STATUS "")
message(STATUS "Installation prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "")
message(STATUS "To install for current user only:")
message(STATUS "  cmake -DCMAKE_INSTALL_PREFIX=~/.local ..")
message(STATUS "  make && make install")
message(STATUS "")
message(STATUS "To install system-wide:")
message(STATUS "  cmake -DCMAKE_INSTALL_PREFIX=/usr ..")
message(STATUS "  make && sudo make install")
message(STATUS "")
