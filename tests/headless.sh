#!/usr/bin/env bash
set -euo pipefail
root=$PWD
export HOME=$(mktemp -d "$root/build/check.XXXXXX")
echo "$HOME" > build/last
export XDG_RUNTIME_DIR="$HOME/run" XDG_CONFIG_HOME="$HOME/.config" XDG_STATE_HOME="$HOME/.local/state" XDG_DATA_HOME="$HOME/.local/share" XDG_CACHE_HOME="$HOME/.cache"
unset WAYLAND_DISPLAY DISPLAY NIRI_SOCKET SWAYSOCK NOCTALIA_CONFIG_HOME NOCTALIA_STATE_HOME NOCTALIA_DATA_HOME
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 LIBGL_ALWAYS_SOFTWARE=1 XDG_CURRENT_DESKTOP=sway
mkdir -p "$XDG_RUNTIME_DIR" "$XDG_STATE_HOME/noctalia" "$XDG_CONFIG_HOME/noctalia" "$XDG_DATA_HOME/noctalia/plugins"
chmod 700 "$XDG_RUNTIME_DIR"
touch "$XDG_STATE_HOME/noctalia/.setup-complete"
ln -s "$root/plugin" "$XDG_DATA_HOME/noctalia/plugins/asciispace"
cat > "$XDG_CONFIG_HOME/noctalia/config.toml" <<'TOML'
[bar]
order = ["default"]
[bar.default]
start = ["dr6m6/asciispace:asciispace"]
center = []
end = []
[plugins]
enabled = ["dr6m6/asciispace"]
auto_update = "none"
[shell]
offline_mode = true
[wallpaper.default]
path = "color:#182033"
[control_center]
shortcuts = [{type="dr6m6/asciispace:toggle"}]
TOML
echo 'xwayland disable
output HEADLESS-1 mode 1920x1080' > "$HOME/sway"
sway -c "$HOME/sway" >"$HOME/sway.log" 2>&1 &
wm=$!
trap 'kill ${pointer:-} ${shellpid:-} "$wm" 2>/dev/null || true' EXIT
sleep .6
export WAYLAND_DISPLAY=$(basename "$(find "$XDG_RUNTIME_DIR" -name 'wayland-*' -type s | head -1)")
export SWAYSOCK=$(find "$XDG_RUNTIME_DIR" -name 'sway-ipc*' -type s |head -1)
test -n "$WAYLAND_DISPLAY"
export GIT_ALLOW_PROTOCOL=file
python3 tests/pointer.py &
pointer=$!
sleep .3
dir="$XDG_STATE_HOME/noctalia/plugins/data/dr6m6/asciispace"
mkdir -p "$dir"
session="$dir/session.json"
echo '{"favorite":{"bg":"#020308","breathe":true,"color":4,"fps":29,"shape":3,"shimmer":true,"size":94,"snow":44,"speed":80}}' > "$session"
noctalia >"$HOME/noctalia.log" 2>&1 &
shellpid=$!
sleep 2
noctalia msg plugins list | grep asciispace
grim "$HOME/static.png"
mkdir -p "$HOME/photos"
cp "$HOME/static.png" "$HOME/photos/test image.png"
for i in {1..9}; do ln "$HOME/static.png" "$HOME/photos/photo $i.png"; done
noctalia msg wallpaper-set "$HOME/photos/test image.png"
sleep .5
click(){
    swaymsg seat seat0 cursor set "$1" "$2" >/dev/null
    sleep .1
    swaymsg seat seat0 cursor press button1 >/dev/null
    sleep .08
    swaymsg seat seat0 cursor release button1 >/dev/null
    sleep .4
}
click 122 17
sleep .4
grim "$HOME/panel.png"
click 1234 269
grim "$HOME/active.png"
click 1110 360
sleep .5
grep -q '"imageVersion":1' "$session"
click 800 360
grim "$HOME/files.png"
click 1050 747
grim "$HOME/page.png"
click 770 400
sleep .6
grep -q '"shape":7' "$session"
grep -q '"imageVersion":2' "$session"
swaymsg seat seat0 cursor set 300 500 >/dev/null
sleep .3
grim "$HOME/import.png"
click 1110 360
sleep .5
grep -q '"imageVersion":3' "$session"
click 1180 480
grep -q '"detail":4' "$session"
grep -q '"size":100' "$session"
click 1050 615
click 1070 320
click 1110 811
grep -q '"snowColor":"#' "$session"
click 780 439
grim "$HOME/color.png"
click 937 328
click 1110 811
grep -q '"ink":"#' "$session"
click 955 439
click 878 378
click 1110 811
grep -q '"glow":"#' "$session"
click 768 525
grep -q '"glowLevel":0,' "$session"
click 1191 525
grep -q '"glowLevel":200,' "$session"
click 1191 751
grim "$HOME/fps.png"
click 1216 312
grim "$HOME/browse.png"
click 1150 337
grim "$HOME/saved.png"
python3 - "$dir" <<'PYTEST'
import json,sys
from pathlib import Path
root=Path(sys.argv[1])
saved=json.loads((root/"templates.json").read_text())["items"]
assert [s["scene"]["shape"] for s in saved]==[7,3]
assert saved[1]["name"]=="My scene" and saved[0]["scene"]["fps"]==120
image=saved[0]["scene"]
assert image["detail"]==4 and image["glowLevel"]==200
assert image["ink"]!=image["snowColor"] and image["snowColor"]!="#F4F7FF"
assert (root/"scene").read_text().split()[-4:]==[image[k][1:] for k in ("ink","glow","snowColor")]+["200"]
assert (root/"image.gray").read_bytes().startswith(b"P5\n1280 720\n255\n")
assert (root/"image.gray").read_bytes()==(root/"template-2.gray").read_bytes()
PYTEST
click 1235 386
grim "$HOME/confirm.png"
test -f "$dir/template-2.gray"
click 1197 386
grim "$HOME/deleted.png"
test ! -e "$dir/template-2.gray"
click 1235 449
click 1197 449
grim "$HOME/hidden.png"
grep -q '"1":true' "$dir/templates.json"
click 932 575
grep -q '"hidden":{}' "$dir/templates.json"
click 1160 386
grep -q '"fps":29' "$session"
click 876 312
grep -q '"shape":1' "$session"
noctalia msg panel-close
sleep 1
grim "$HOME/frame.png"
sleep 1
grim "$HOME/next.png"
if cmp -s "$HOME/frame.png" "$HOME/next.png"; then exit 1; fi
ps -C asciispace -o pid,pcpu,rss,args | grep "$HOME"
noctalia msg panel-open dr6m6/asciispace:studio
sleep .5
click 1100 757
sleep .45
grim "$HOME/picker.png"
grep -q '"enabled":false' "$session"
noctalia msg panel-close
sleep .5
grim "$HOME/off.png"
noctalia msg plugin dr6m6/asciispace:engine all on
sleep .5
noctalia msg wallpaper-set "$HOME/frame.png"
sleep 2
cat "$session"
grep -q '"enabled":false' "$session"
if ps -C asciispace -o args |grep -q "$HOME"; then exit 1; fi
echo "ok: bar widget, file picker, colors, detail, controls, import, presets, animation, switch off, wallpaper change"
