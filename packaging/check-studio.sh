#!/usr/bin/env bash
# Only exercise the preview. Keep the builder's wallpaper and settings untouched.
set -euo pipefail
home=$(mktemp -d)
trap 'rm -rf -- "$home"' EXIT
export HOME="$home" XDG_RUNTIME_DIR="$home" XDG_CONFIG_HOME="$home/config"
export XDG_STATE_HOME="$home/state" XDG_DATA_HOME="$home/data" XDG_CACHE_HOME="$home/cache"
unset WAYLAND_DISPLAY DISPLAY
export QT_QPA_PLATFORM=offscreen
timeout 20 "$1" "$(command -v node)" "$(realpath "$2")" --check
