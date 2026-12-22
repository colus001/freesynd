#!/bin/bash
set -euo pipefail
umask 022
src=$(cd "$(dirname "$0")/../.." && pwd)
cmake -G Ninja -S "$src" -B build/linux -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build/linux --target freesynd --parallel 4
version=$(build/linux/src/opensynd --help | sed -n '1s/^OpenSynd v//p')
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+-preview\.[0-9]+$ ]]
arch=$(dpkg --print-architecture)
pkg=$(mktemp -d)
trap 'rm -rf "$pkg"' EXIT
mkdir -p release "$pkg/DEBIAN" "$pkg/usr/share/doc/opensynd"
DESTDIR="$pkg" cmake --install build/linux --strip
install -Dm644 "$src/icon/OpenSynd.png" "$pkg/usr/share/icons/hicolor/1024x1024/apps/opensynd.png"
install -Dm644 "$src/projects/opensynd.desktop" "$pkg/usr/share/applications/opensynd.desktop"
cp "$src"/{README.md,COPYING,AUTHORS,INSTALL} "$pkg/usr/share/doc/opensynd/"
mkdir -p build/linux/debian
touch build/linux/debian/control
deps=$(cd build/linux && dpkg-shlibdeps -O "$pkg/usr/bin/opensynd" | sed 's/^shlibs:Depends=//')
test -n "$deps"
cat > "$pkg/DEBIAN/control" <<EOF
Package: opensynd
Version: ${version/-preview./~preview.}
Architecture: $arch
Maintainer: OpenSynd contributors <colus001@users.noreply.github.com>
Section: games
Priority: optional
Depends: $deps, zenity
Description: OpenSynd engine with Syndicate Plus support
 Original game data is required and is not included.
EOF
chmod 755 "$pkg" "$pkg/DEBIAN"
dpkg-deb --root-owner-group --build "$pkg" "release/OpenSynd-$version-linux-$arch.deb"
