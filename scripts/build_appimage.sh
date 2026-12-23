#!/usr/bin/env bash
# Builds release/Shell_Utility-v<version>-x86_64.AppImage.
#
# Needs qmake6 (Qt 6.5 or newer) on PATH, CMake, Ninja, and linuxdeploy with
# its Qt plugin: their AppImages in the folder $LINUXDEPLOY_DIR.
set -euo pipefail

cd "$(dirname "$0")/.."
: "${LINUXDEPLOY_DIR:?set it to the folder with the linuxdeploy AppImages}"

version=$(sed -nE 's/^project\(Shell_Utility VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
appdir="$PWD/build/AppDir"

cmake -S . -B build/linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build/linux-release

rm -rf "$appdir"
DESTDIR="$appdir" cmake --install build/linux-release

mkdir -p "$appdir/usr/share/doc/shell-utility" release
cp LICENSE THIRD_PARTY.md licenses/GPL-3.0.txt "$appdir/usr/share/doc/shell-utility/"

# The runners have no FUSE: unpack the tools instead of mounting them
export APPIMAGE_EXTRACT_AND_RUN=1
export QMAKE="${QMAKE:-$(command -v qmake6 || command -v qmake)}"
export LDAI_OUTPUT="release/Shell_Utility-v${version}-x86_64.AppImage"
export PATH="$LINUXDEPLOY_DIR:$PATH"

"$LINUXDEPLOY_DIR/linuxdeploy-x86_64.AppImage" --appdir "$appdir" \
    --desktop-file "$appdir/usr/share/applications/shell-utility.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/256x256/apps/shell-utility.png" \
    --plugin qt

# HTTPS (online update) needs the OpenSSL backend of Qt
tls="usr/plugins/tls/libqopensslbackend.so"
if [ ! -f "$appdir/$tls" ]; then
    mkdir -p "$appdir/usr/plugins/tls"
    cp "$("$QMAKE" -query QT_INSTALL_PLUGINS)/tls/libqopensslbackend.so" "$appdir/$tls"
fi

"$LINUXDEPLOY_DIR/linuxdeploy-x86_64.AppImage" --appdir "$appdir" --output appimage

ls -l "$LDAI_OUTPUT"
