#!/usr/bin/env bash
set -euo pipefail

prefix=$(realpath "$1")
cd "$prefix"
test -r lib/asciispace/desktop/ui/index.html
test -r lib/asciispace/plugin/plugin.toml
test -s share/licenses/asciispace/wayland-license.txt
test -r share/gnome-shell/extensions/asciispace@dr6m6/metadata.json
test -r share/plasma/wallpapers/io.github.dr6m6.asciispace/contents/ui/main.qml
bin/asciispace --help >/dev/null
test "$(bin/asciispace list | wc -l)" -eq 38
if [[ ${2:-} == /nix/store/* ]]; then
    # Exercise the stripped ELF even on NixOS without a system ELF loader.
    "$2" --library-path "$(pkg-config --variable=libdir wayland-client)" bin/asciispace-render --check
else
    bin/asciispace-render --check
fi
