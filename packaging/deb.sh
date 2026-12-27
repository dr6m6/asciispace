#!/usr/bin/env bash
# Package the same tested release tree. No maintainer scripts or user data.
set -euo pipefail
version=$(<VERSION)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name=asciispace-$version-linux-x86_64
output="build/asciispace-$version-linux-amd64.deb"
stage=$(mktemp -d "$PWD/build/deb.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
tar -xzf "build/$name.tar.gz" -C "$stage"
mkdir -p "$stage/pkg/DEBIAN"
chmod 755 "$stage/pkg" "$stage/pkg/DEBIAN"
mv "$stage/$name" "$stage/pkg/usr"
cat > "$stage/pkg/DEBIAN/control" <<CONTROL
Package: asciispace
Version: $version
Section: graphics
Priority: optional
Architecture: amd64
Maintainer: dr6m6 <269206532+dr6m6@users.noreply.github.com>
Homepage: https://github.com/dr6m6/asciispace
Depends: nodejs (>= 18), libc6 (>= 2.38), libstdc++6 (>= 13), libwayland-client0, libwayland-cursor0, libqt6widgets6t64 (>= 6.4) | libqt6widgets6 (>= 6.4), libqt6network6t64 (>= 6.4) | libqt6network6 (>= 6.4), qt6-wayland, ca-certificates
Recommends: ffmpeg
Description: Live ASCII wallpapers and a desktop studio
 Choose a scene or import a photo, tune colors and motion, and export a PNG.
CONTROL
dpkg-deb --root-owner-group --build "$stage/pkg" "$output"
dpkg-deb --info "$output"
dpkg-deb --extract "$output" "$stage/test"
bash packaging/check-install.sh "$stage/test/usr"
