#!/bin/sh
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
# Packs an existing build with its Qt:  packaging/appimage/build.sh BUILD_DIR OUT_DIR
# Needs linuxdeploy and linuxdeploy-plugin-qt in PATH and qmake of the Qt that was used in $QMAKE.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd); build=$(cd "$1" && pwd); mkdir -p "$2"; out=$(cd "$2" && pwd)
dir=$(mktemp -d); trap 'rm -rf "$dir"' EXIT
DESTDIR="$dir/AppDir" cmake --install "$build" --prefix /usr
export QML_SOURCES_PATHS="$root/ui" EXTRA_QT_MODULES="waylandcompositor;svg" EXTRA_PLATFORM_PLUGINS="libqwayland.so;libqoffscreen.so"
cd "$out"
linuxdeploy --appdir "$dir/AppDir" --plugin qt --output appimage \
  --desktop-file "$dir/AppDir/usr/share/applications/aether-browser.desktop" \
  --icon-file "$dir/AppDir/usr/share/icons/hicolor/scalable/apps/aether-browser.svg"
