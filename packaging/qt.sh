#!/usr/bin/env bash
# Unpack the official, relocatable kits in portable.sh's private staging area.
# Versions and SHA-256 digests come from download.qt.io, not the selected mirror.
set -euo pipefail
platform=$1
work=$2
sdk=$work/sdk
licenses=$work/package/licenses
downloads=${ASCIISPACE_QT_DOWNLOADS:-$work/downloads}
repository=https://download.qt.io/online/qtsdkrepository
sources=https://download.qt.io/archive/qt/6.11/6.11.3/submodules
version=6.11.3-0-202610220312
mkdir -p "$sdk" "$licenses" "$downloads"
seven=$(command -v 7zz || command -v 7z)

fetch() {
    local file="$downloads/${1##*/}"
    if [[ ! -f $file ]]; then
        curl --fail --show-error --silent --location --retry 3 --connect-timeout 20 \
            --proto '=https' -o "$file.part" "$1"
        mv "$file.part" "$file"
    fi
    if command -v sha256sum >/dev/null; then
        echo "$2  $file" | sha256sum -c -
    else
        echo "$2  $file" | shasum -a 256 -c -
    fi
}

unpack() {
    fetch "$1" "$2"
    "$seven" x -y -bd -o"$3" "$downloads/${1##*/}" >/dev/null
}

case $platform in
    windows)
        repo=$repository/windows_x86/desktop/qt6_6113/qt6_6113_mingw/qt.qt6.6113
        suffix=Windows-Windows_11_24H2-Mingw-Windows-Windows_11_24H2-X86_64.7z
        unpack "$repo.win64_mingw/${version}qtbase-$suffix" \
            643531b7858fd8e0b4cd1ffe65bd5c134c4f6d246803c80a09c80e28796a6c83 "$sdk"
        unpack "$repo.addons.qtimageformats.win64_mingw/${version}qtimageformats-$suffix" \
            ebc917b671acb4850bb794f6519f979dbf5d86ed71fb5806a95ec267f6775329 "$sdk"
        unpack "$repository/windows_x86/desktop/tools_mingw1310/qt.tools.win64_mingw1310/13.1.0-202407240918mingw1310.7z" \
            a7b502294a903b64fccd4a41ba39f48d3f6c9a5ece167f0cfaeac920d15b344f "$work"
        mingw=$work/Tools/mingw1310_64
        cp "$mingw/bin/"{libgcc_s_seh-1,libstdc++-6,libwinpthread-1}.dll "$sdk/bin/"
        cp -R "$mingw/licenses/"{gcc,mingw-w64,winpthreads} "$licenses/"
        window=qwindows.dll
        tls=qschannelbackend.dll
        formats=(qjpeg.dll qwebp.dll qico.dll)
        ;;
    macos)
        repo=$repository/mac_x64/desktop/qt6_6113/qt6_6113/qt.qt6.6113
        suffix=MacOS-MacOS_15-Clang-MacOS-MacOS_15-X86_64-ARM64.7z
        unpack "$repo.clang_64/${version}qtbase-$suffix" \
            fb9e4a68f2d217dcea330208a79b087b3f729cc7118ff2ca40be193cf80c7606 "$sdk"
        unpack "$repo.addons.qtimageformats.clang_64/${version}qtimageformats-$suffix" \
            bb0d218d2661d8c56b83ff025740b42792735771ef804c4e8490ddb6d60a9420 "$sdk"
        window=libqcocoa.dylib
        tls=libqsecuretransportbackend.dylib
        formats=(libqjpeg.dylib libqwebp.dylib)
        ;;
    *) exit 2 ;;
esac

# Keep the deployment tools from bundling unrelated image decoders, print
# support, database drivers and other plugins. PNG is built into QtGui.
mv "$sdk/plugins" "$work/plugins"
mkdir -p "$sdk/plugins/platforms" "$sdk/plugins/imageformats"
mkdir -p "$sdk/plugins/tls"
cp "$work/plugins/tls/$tls" "$sdk/plugins/tls/"
cp "$work/plugins/platforms/$window" "$sdk/plugins/platforms/"
for plugin in "${formats[@]}"; do
    cp "$work/plugins/imageformats/$plugin" "$sdk/plugins/imageformats/"
done
printf '[Paths]\nPrefix=..\n' > "$sdk/bin/qt.conf"

# Include the LGPL and third-party license texts, plus Qt's per-kit copyright
# and attribution records. Keep the source archive out of the application.
archive=qtbase-everywhere-src-6.11.3
fetch "$sources/$archive.tar.xz" 46de0710b594945a5d446ae44354daa386141c6903c53781b2ca547bc62f8f8f
"$seven" x -so "$downloads/$archive.tar.xz" | tar -xf - -C "$work" "$archive/LICENSES"
mv "$work/$archive/LICENSES" "$licenses/Qt"
test -s "$licenses/Qt/LGPL-3.0-only.txt"
cp "$sdk/sbom/"{qtbase,qtimageformats}-6.11.3.spdx.json "$licenses/Qt/"
cat > "$licenses/Qt.txt" <<NOTICE
asciispace dynamically links the Qt 6.11.3 libraries and plugins from
qtbase and qtimageformats. Copyright (C) The Qt Company Ltd. and other
contributors. These libraries are distributed under the GNU Lesser
General Public License version 3. See Qt/LGPL-3.0-only.txt and
Qt/GPL-3.0-only.txt. The Qt folder also contains third-party license
texts and Qt's SPDX attribution records for the two SDK modules.

You may replace the Qt libraries with compatible builds. To rebuild
the application and reapply its local signature on macOS, use the
source revision in source.txt and packaging/portable.sh.

Corresponding Qt sources
$sources/qtbase-everywhere-src-6.11.3.tar.xz
$sources/qtimageformats-everywhere-src-6.11.3.tar.xz
NOTICE
