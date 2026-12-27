#!/usr/bin/env bash
# Run from the repository root in Git Bash or the macOS terminal.
set -euo pipefail
platform=${1:?choose windows or macos}
case "$platform" in
  windows|macos) ;;
  *) exit 2 ;;
esac
mkdir -p build
work=$(mktemp -d "build/$platform.XXXXXX")
package="$work/package"
mkdir "$package"
version=$(cat VERSION)
node engine/assets.mjs > "$work/assets.h"
node desktop/portable/catalog.mjs > "$work/wall-catalog.h"
common=(-std=gnu11 -O2 -Wall -Wextra -Wno-unused-function -I"$work" -Iengine -Idesktop/portable)
cp LICENSE plugin/astronomy-license.txt docs/portable.md "$package/"
echo "https://github.com/dr6m6/asciispace/tree/$(git rev-parse HEAD)" > "$package/source.txt"

if [[ $platform == windows ]]; then
    compiler=${CC:-gcc}
    "$compiler" -dumpmachine | grep -q '^x86_64-w64-mingw32'
    "${WINDRES:-windres}" -I desktop/windows -I packaging desktop/windows/app.rc -O coff -o "$work/app.o"
    # Cross builds may need an additional static library search path.
    read -ra link <<< "${LDFLAGS:-}"
    "$compiler" "${common[@]}" -static "${link[@]}" tests/portable.c -lm -o "$work/test.exe"
    "$compiler" "${common[@]}" -static "${link[@]}" -mwindows -municode -s desktop/portable/wall.c \
        desktop/windows/main.c "$work/app.o" -lgdi32 -luser32 -lshell32 -ladvapi32 -lm -o "$package/asciispace.exe"
    ${WINE:+"$WINE"} "$work/test.exe"
    ${WINE:+"$WINE"} "$package/asciispace.exe" --smoke
else
    app="$work/disk/asciispace.app"
    binary="$app/Contents/MacOS/asciispace"
    resources="$app/Contents/Resources"
    icons="$work/asciispace.iconset"
    mkdir -p "$app/Contents/MacOS" "$resources" "$icons"
    sed "s/@VERSION@/$version/g" desktop/mac/Info.plist > "$app/Contents/Info.plist"
    plutil -lint "$app/Contents/Info.plist"
    for size in 16 32 128 256 512; do
        sips -z "$size" "$size" packaging/asciispace.png --out "$icons/icon_${size}x$size.png" >/dev/null
        sips -z "$((size*2))" "$((size*2))" packaging/asciispace.png --out "$icons/icon_${size}x${size}@2x.png" >/dev/null
    done
    iconutil -c icns "$icons" -o "$resources/asciispace.icns"
    clang "${common[@]}" tests/portable.c -o "$work/test"
    "$work/test"
    target=(-mmacosx-version-min=11.0 -arch arm64 -arch x86_64)
    clang "${common[@]}" "${target[@]}" -c desktop/portable/wall.c -o "$work/wall.o"
    clang "${common[@]}" "${target[@]}" -fobjc-arc desktop/mac/main.m "$work/wall.o" \
        -framework Cocoa -framework QuartzCore -framework CoreGraphics -framework ServiceManagement -o "$binary"
    lipo "$binary" -verify_arch arm64 x86_64
    cp "$package"/* "$resources/"
    codesign --force --sign - "$app"
    codesign --verify --strict --all-architectures "$app"
    "$binary" --smoke
    ln -s /Applications "$work/disk/Applications"
    image="$package/asciispace-$version-universal.dmg"
    hdiutil create -quiet -volname asciispace -format UDZO -srcfolder "$work/disk" "$image"
    hdiutil verify "$image"
fi
echo "Package in $package"
if [[ -n ${GITHUB_OUTPUT:-} ]]; then echo "path=$package" >> "$GITHUB_OUTPUT"; fi
