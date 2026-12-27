#!/usr/bin/env bash
set -euo pipefail

prefix=$(realpath "$1")
checks=$(dirname "$(realpath "$0")")
cd "$prefix"
studio=lib/asciispace/desktop/asciispace-studio
test -x "$studio"
test -r lib/asciispace/desktop/studio.mjs
test -r lib/asciispace/plugin/plugin.toml
test -s share/licenses/asciispace/wayland-license.txt
test -r share/gnome-shell/extensions/asciispace@dr6m6/metadata.json
test -r share/plasma/wallpapers/io.github.dr6m6.asciispace/contents/ui/main.qml
bin/asciispace --help >/dev/null
test "$(bin/asciispace list | wc -l)" -eq 46
if [[ ${2:-} == /nix/store/* ]]; then
    # The archive targets a system loader that NixOS normally lacks. Run
    # the renderer and check linkage of the stripped studio with nix's loader.
    "$2" --library-path "$(pkg-config --variable=libdir wayland-client)" bin/asciispace-render --check
    "$2" --library-path "$3" --list "$studio" >/dev/null
else
    bin/asciispace-render --check
    bash "$checks/check-studio.sh" "$studio" lib/asciispace/desktop/studio.mjs
fi
