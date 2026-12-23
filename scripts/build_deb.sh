#!/usr/bin/env bash
# Builds release/shell-utility_<version>_amd64.deb from build/AppDir, which
# scripts/build_appimage.sh leaves behind.
#
# The package brings its own Qt in /opt/shell-utility: the Qt of Ubuntu 24.04
# is older than the tool needs. Everything else comes from Ubuntu packages.
set -euo pipefail
umask 022

cd "$(dirname "$0")/.."

version=$(sed -nE 's/^project\(Shell_Utility VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
usr="$PWD/build/AppDir/usr"
root="$PWD/build/deb"
app="$root/opt/shell-utility"
deb="$PWD/release/shell-utility_${version}_amd64.deb"

[ -x "$usr/bin/Shell_Utility" ] || { echo "build/AppDir is missing: run scripts/build_appimage.sh first"; exit 1; }

rm -rf "$root"
mkdir -p "$app" "$root/DEBIAN" "$root/usr/bin" "$root/usr/share/applications" \
         "$root/usr/share/icons/hicolor/256x256/apps" "$root/usr/share/doc/shell-utility" release

cp -r "$usr/bin" "$usr/lib" "$usr/plugins" "$app/"
ln -s /opt/shell-utility/bin/Shell_Utility "$root/usr/bin/shell-utility"
sed 's/^Exec=.*/Exec=shell-utility/' resources/linux/shell-utility.desktop > "$root/usr/share/applications/shell-utility.desktop"
cp resources/icons/app_icon.png "$root/usr/share/icons/hicolor/256x256/apps/shell-utility.png"
cp LICENSE THIRD_PARTY.md licenses/*.txt "$root/usr/share/doc/shell-utility/"
cp LICENSE "$root/usr/share/doc/shell-utility/copyright"
chmod -R u=rwX,go=rX "$root"
find "$root/usr/share" -type f -exec chmod 644 {} +

# Ubuntu packages of the libraries that are not in the package itself.
# dpkg-shlibdeps would also name the packages of the libraries that are.
mapfile -t files < <(find "$app" -type f \( -name '*.so*' -o -name Shell_Utility \))
packages=$(
    readelf -d "${files[@]}" | sed -nE 's/.*\(NEEDED\).*\[(.*)\]/\1/p' | sort -u |
    while read -r lib; do
        [ ! -e "$app/lib/$lib" ] || continue
        path=$(ldconfig -p | awk -v lib="$lib" '$1 == lib && /x86-64/ { print $NF; exit }')
        [ -n "$path" ] || { echo "Library not found: $lib" >&2; exit 1; }
        { dpkg -S "$path" 2>/dev/null || dpkg -S "/usr$path" 2>/dev/null || dpkg -S "${path#/usr}"; } |
            grep -v '^diversion' | head -1 | cut -d: -f1
    done | sort -u
)
libc=$(dpkg-query -W -f '${Version}' libc6 | sed 's/-.*//')
depends=$(echo "$packages" | sed "s/^libc6\$/libc6 (>= $libc)/" | paste -sd, | sed 's/,/, /g')
[ -n "$depends" ] || { echo "No dependencies found"; exit 1; }

# OpenSSL is loaded at run time, so it is not in the list
cat > "$root/DEBIAN/control" <<CONTROL
Package: shell-utility
Version: $version
Architecture: amd64
Maintainer: Ziga Miklosic <ziga.miklosic@gmail.com>
Installed-Size: $(du -sk "$root" | cut -f1)
Depends: $depends, libssl3t64, ca-certificates
Section: electronics
Priority: optional
Homepage: https://github.com/GeneralEmbeddedCLibraries/shell-utility
Description: Serial shell for embedded devices
 Command line console, parameters, live plots and control cards for devices
 with a command line on a serial port.
CONTROL

dpkg-deb --root-owner-group --build "$root" "$deb"
