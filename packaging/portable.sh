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
qt="$PWD/$work/sdk"
mkdir "$package"
bash packaging/qt.sh "$platform" "$work"
version=$(cat VERSION)
node engine/assets.mjs > "$work/assets.h"
node desktop/portable/catalog.mjs > "$work/wall-catalog.h"
node desktop/portable/models.mjs > "$work/studio-models.h"
common=(-O2 -Wall -Wextra -Wno-unused-function -I"$work" -Iengine -Idesktop/portable)
cflags=(-std=gnu11 "${common[@]}")
cxxflags=(-std=c++17 "${common[@]}" -DASCIISPACE_PORTABLE -DQT_NO_DEBUG -DASCIISPACE_VERSION=\"$version\" -DQT_NETWORK_LIB -DQT_WIDGETS_LIB -DQT_GUI_LIB -DQT_CORE_LIB)
objects=("$work/wall.o" "$work/frame.o" "$work/host.o")
cp LICENSE plugin/astronomy-license.txt docs/portable.md "$package/"
echo "https://github.com/dr6m6/asciispace/tree/$(git rev-parse HEAD)" > "$package/source.txt"

if [[ $platform == windows ]]; then
    # Keep the kit on PATH only for compilation and deployment. The smoke
    # check must load the packaged DLLs and plugins, not the SDK's copies.
    (
        if [[ -z ${WINE:-} ]]; then
            export PATH="$PWD/$work/Tools/mingw1310_64/bin:$qt/bin:$PATH"
        fi
        cc=${CC:-gcc}
        cxx=${CXX:-g++}
        "$cc" -dumpmachine | grep -q '^x86_64-w64-mingw32'
        "${WINDRES:-windres}" -I desktop/windows -I packaging desktop/windows/app.rc -O coff -o "$work/app.o"
        read -ra extra <<< "${CPPFLAGS:-}"
        read -ra link <<< "${LDFLAGS:-}"
        "$cc" "${cflags[@]}" "${extra[@]}" -static "${link[@]}" tests/portable.c -lm -o "$work/test.exe"
        for source in wall frame; do
            "$cc" "${cflags[@]}" "${extra[@]}" -c "desktop/portable/$source.c" -o "$work/$source.o"
        done
        "$cc" "${cflags[@]}" "${extra[@]}" -c desktop/windows/main.c -o "$work/host.o"
        "$cxx" "${cxxflags[@]}" "${extra[@]}" -mwindows -s -I"$qt/mkspecs/win32-g++" \
            -I"$qt/include" -I"$qt/include/QtNetwork" -I"$qt/include/QtWidgets" -I"$qt/include/QtGui" -I"$qt/include/QtCore" \
            desktop/native/main.cpp "${objects[@]}" "$work/app.o" -L"$qt/lib" -lQt6Widgets -lQt6Gui -lQt6Network -lQt6Core \
            -lgdi32 -luser32 -lshell32 -ladvapi32 "${link[@]}" -o "$package/asciispace.exe"
        ${WINE:+"$WINE"} "$qt/bin/windeployqt.exe" --release --qtpaths "$work/sdk/bin/qtpaths.exe" \
            --compiler-runtime --no-translations --no-opengl-sw --no-system-d3d-compiler \
            --no-system-dxc-compiler "$package/asciispace.exe"
    )
    for file in Qt6Widgets Qt6Gui Qt6Network tls/qschannelbackend Qt6Core libgcc_s_seh-1 libstdc++-6 libwinpthread-1 \
                platforms/qwindows imageformats/qjpeg imageformats/qwebp; do
        test -s "$package/$file.dll" || { echo "Missing $file.dll" >&2; exit 1; }
    done
    printf '[Paths]\nPrefix=.\nPlugins=.\n' > "$package/qt.conf"
    ${WINE:+"$WINE"} "$work/test.exe"
    QT_LOGGING_TO_CONSOLE=1 ${WINE:+"$WINE"} "$package/asciispace.exe" --smoke
    if [[ ${GITHUB_ACTIONS:-} == true && ${ASCIISPACE_MSI:-} == 1 ]]; then
        node packaging/windows-msi.mjs "$package" > "$work/studio.wxs"
        pwsh -NoProfile -File packaging/windows-msi.ps1 -Work "$(cygpath -aw "$work")"
    fi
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
    clang "${cflags[@]}" tests/portable.c -o "$work/test"
    "$work/test"
    target=(-mmacosx-version-min=13.0 -arch arm64 -arch x86_64)
    for source in wall frame; do
        clang "${cflags[@]}" "${target[@]}" -c "desktop/portable/$source.c" -o "$work/$source.o"
    done
    clang "${cflags[@]}" "${target[@]}" -fobjc-arc -c desktop/mac/main.m -o "$work/host.o"
    for module in QtWidgets QtGui QtNetwork QtCore; do
        cxxflags+=(-I"$qt/lib/$module.framework/Headers" -framework "$module")
    done
    clang++ "${cxxflags[@]}" "${target[@]}" -F"$qt/lib" -Wl,-rpath,"$qt/lib" -Wl,-headerpad_max_install_names \
        desktop/native/main.cpp "${objects[@]}" -framework Cocoa -framework QuartzCore \
        -framework CoreGraphics -framework ServiceManagement -lobjc -o "$binary"
    cp -R "$package"/* "$resources/"
    "$qt/bin/macdeployqt" "$app" -codesign=-
    lipo "$binary" -verify_arch arm64 x86_64
    for module in QtWidgets QtGui QtNetwork QtCore QtDBus; do
        lipo "$app/Contents/Frameworks/$module.framework/Versions/A/$module" -verify_arch arm64 x86_64
    done
    for plugin in platforms/libqcocoa tls/libqsecuretransportbackend imageformats/libqjpeg imageformats/libqwebp; do
        lipo "$app/Contents/PlugIns/$plugin.dylib" -verify_arch arm64 x86_64
    done
    codesign --verify --deep --strict --all-architectures "$app"
    "$binary" --smoke
    ln -s /Applications "$work/disk/Applications"
    image="$package/asciispace-$version-macos-universal.dmg"
    hdiutil create -quiet -volname asciispace -format UDZO -srcfolder "$work/disk" "$image"
    hdiutil verify "$image"
fi
echo "Package in $package"
if [[ -n ${GITHUB_OUTPUT:-} ]]; then echo "path=$package" >> "$GITHUB_OUTPUT"; fi
