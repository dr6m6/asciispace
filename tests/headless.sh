#!/usr/bin/env bash
set -euo pipefail
root=$PWD
HOME=$(mktemp -d "$root/build/check.XXXXXX")
export HOME
echo "$HOME" > build/last
export XDG_RUNTIME_DIR="$HOME/run" XDG_CONFIG_HOME="$HOME/.config" XDG_STATE_HOME="$HOME/.local/state" XDG_DATA_HOME="$HOME/.local/share" XDG_CACHE_HOME="$HOME/.cache"
export DBUS_SYSTEM_BUS_ADDRESS=unix:path="$HOME/unavailable"
unset XDG_SESSION_ID WAYLAND_DISPLAY DISPLAY NIRI_SOCKET SWAYSOCK NOCTALIA_CONFIG_HOME NOCTALIA_STATE_HOME NOCTALIA_DATA_HOME
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 LIBGL_ALWAYS_SOFTWARE=1 XDG_CURRENT_DESKTOP=sway
mkdir -p "$XDG_RUNTIME_DIR" "$XDG_STATE_HOME/noctalia" "$XDG_CONFIG_HOME/noctalia" "$XDG_DATA_HOME/noctalia/plugins"
chmod 700 "$XDG_RUNTIME_DIR"
touch "$XDG_STATE_HOME/noctalia/.setup-complete"
ln -s "${PLUGIN_DIR:-$root/plugin}" "$XDG_DATA_HOME/noctalia/plugins/asciispace"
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
[lockscreen]
transition = []
[lockscreen_widgets]
enabled = true
schema_version = 2
widget_order = ["asciispace", "clock", "login"]
[lockscreen_widgets.widget.asciispace]
type = "dr6m6/asciispace:lock"
output = "HEADLESS-1"
cx = 960.0
cy = 540.0
box_width = 1920.0
box_height = 1080.0
[lockscreen_widgets.widget.asciispace.settings]
background = false
[lockscreen_widgets.widget.clock]
type = "clock"
output = "HEADLESS-1"
cx = 960.0
cy = 480.0
[lockscreen_widgets.widget.login]
type = "login_box"
output = "HEADLESS-1"
cx = 960.0
cy = 700.0
[control_center]
shortcuts = [{type="dr6m6/asciispace:toggle"}]
TOML
# The store plugin always uses a pixel stream from the external renderer.
if [[ ! -x "${PLUGIN_DIR:-$root/plugin}/asciispace" ]]; then
    [[ ${BACKEND:-native} == native ]]
    command -v asciispace-render
elif [[ -n ${BACKEND:-} ]]; then
    [[ "$BACKEND" == native || "$BACKEND" == direct ]]
    echo '[plugin_settings."dr6m6/asciispace"]' >> "$XDG_CONFIG_HOME/noctalia/config.toml"
    echo "native_layer = $([[ $BACKEND == native ]] && echo true || echo false)" >> "$XDG_CONFIG_HOME/noctalia/config.toml"
elif [[ ${TEST_NATIVE:-0} == 1 ]]; then
    echo '[plugin_settings."dr6m6/asciispace"]' >> "$XDG_CONFIG_HOME/noctalia/config.toml"
    echo "native_layer = true" >> "$XDG_CONFIG_HOME/noctalia/config.toml"
fi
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
touch "$dir/lockscreen.toml"
printf '[include]\nfiles = ["%s/lockscreen.toml"]\n' "$dir" > "$XDG_CONFIG_HOME/noctalia/zz-asciispace.toml"
session="$dir/session.json"
# Existing installations can have a saved copy of the old three-color defaults.
echo '{"items":[{"name":"Mono","ink":"#FFFFFF","glow":"#777777","bg":"#000000"}]}' > "$dir/palettes.json"
# Removed shape 12 should restore as Luna without losing its settings.
echo '{"enabled":false,"scene":{"bg":"#03060B","color":6,"size":71,"fps":24,"snow":0,"shape":12,"breathe":false,"shimmer":false,"speed":81,"motion":true,"motionSpeed":137,"glowLevel":112},"favorite":{"bg":"#020308","breathe":true,"color":4,"fps":29,"shape":26,"wide":false,"shimmer":true,"size":94,"snow":44,"speed":80}}' > "$session"
if [[ -n ${BACKEND:-} ]]; then
    echo '{"enabled":true,"scene":{"bg":"#03060B","color":6,"size":96,"fps":24,"snow":0,"shape":8,"breathe":false,"shimmer":false,"speed":100,"motion":true}}' > "$session"
fi
noctalia >"$HOME/noctalia.log" 2>&1 &
shellpid=$!
sleep 2
noctalia msg plugins list | grep asciispace
if [[ -n ${BACKEND:-} ]]; then
    python3 tests/compare.py "$BACKEND" "$shellpid" "$dir"
    noctalia msg plugin dr6m6/asciispace:engine all off
    sleep .8
    test ! -s "$dir/lockscreen.toml"
    grep -qx off "$dir/scene"
    if ps -C asciispace,asciispace-rend -o args | grep -q "$HOME"; then exit 1; fi
    grim -g '800,450 300x160' "$HOME/off.png"
    noctalia msg plugin dr6m6/asciispace:engine all on
    sleep .8
    if [[ $BACKEND == native ]]; then
        swaymsg output HEADLESS-1 mode 1280x720
        sleep 1
        ps -C asciispace,asciispace-rend -o args | grep -F -- "--layer $dir 1280 720"
        swaymsg output HEADLESS-1 mode 1920x1080
        sleep 1
    fi
    grim -g '800,450 300x160' "$HOME/restarted.png"
    if cmp -s "$HOME/off.png" "$HOME/restarted.png"; then exit 1; fi
    noctalia msg plugins disable dr6m6/asciispace
    sleep 1
    grim -g '800,450 300x160' "$HOME/disabled.png"
    cmp "$HOME/off.png" "$HOME/disabled.png"
    if ps -C asciispace,asciispace-rend -o args | grep -q "$HOME"; then exit 1; fi
    exit 0
fi
grim "$HOME/static.png"
mkdir -p "$HOME/photos"
cp "$HOME/static.png" "$HOME/photos/test image.png"
for i in {1..12}; do ln "$HOME/static.png" "$HOME/photos/photo $i.png"; done
noctalia msg wallpaper-set "$HOME/photos/test image.png"
sleep .5
click(){
    swaymsg seat seat0 cursor set "$1" "$2" >/dev/null
    sleep .1
    swaymsg seat seat0 cursor press button1 >/dev/null
    sleep .08
    swaymsg seat seat0 cursor release button1 >/dev/null
    sleep .28
}
drag(){
    python3 tests/pointer.py "$1" "$2"
}
click 122 17
sleep .45
grim "$HOME/panel.png"
# The preview is available without enabling the desktop renderer.
preview(){
    grim -g '516,350 396x220' "$HOME/$1.png"
}
if [[ ${CHECK_PREVIEW:-1} == 1 ]]; then python3 tests/preview.py "$session"; fi
preview before
sleep .55
preview after
! cmp -s "$HOME/before.png" "$HOME/after.png" || exit 1
grep -q '"enabled":false' "$session"
grep -q '"shape":8' "$session"
grep -q '"motionSpeed":137' "$session"
# A single toggle leaves a still frame when there are no secondary effects.
click 565 624
click 630 696
grep -q '"shape":8' "$session"
grep -q '"motion":true' "$session"
click 1110 318
preview rotating
sleep .65
preview rotated
if cmp -s "$HOME/rotating.png" "$HOME/rotated.png"; then exit 1; fi
click 1385 369
grep -q '"motion":false' "$session"
sleep .35
preview still
sleep .55
preview frozen
cmp "$HOME/still.png" "$HOME/frozen.png"
# Detail changes the resting globe even with the wallpaper switched off.
click 1000 318
click 1000 673
grep -q '"detail":1' "$session"
preview coarse
click 1350 673
grep -q '"detail":4' "$session"
preview ultra
if cmp -s "$HOME/coarse.png" "$HOME/ultra.png"; then exit 1; fi
click 550 734
grep -q '"shape":13' "$session"
grep -q '"detail":4' "$session"
grep -q '"motion":false' "$session"
grep -q '"size":71' "$session"
grep -q '"motionSpeed":137' "$session"
grep -q '"glowLevel":112' "$session"
grep -q '"enabled":false' "$session"
# The three fixed cosmic compositions now live with the other classics.
click 630 734
grep -q '"shape":14' "$session"
click 710 734
grep -q '"shape":16' "$session"
click 790 734
grep -q '"shape":17' "$session"
click 615 626
# Jupiter uses the current palette and wall time even with shape motion off.
click 575 665
grep -q '"shape":26' "$session"
grep -q '"motion":false' "$session"
grep -q '"detail":4' "$session"
if grep -Eq '"(wide|breathe)"' "$session"; then exit 1; fi
grim "$HOME/jupiter.png"
click 1190 534
grep -q '"starCount":' "$session"
click 1100 586
click 1080 556
grep -q '"starColor":"#' "$session"
click 1150 720
if grep -q '"starColor"' "$session"; then exit 1; fi
click 1377 370
click 1100 419
click 1080 556
grep -q '"moonColor":"#' "$session"
click 1377 370
click 1385 485
click 1385 369
grep -q '"stars":false' "$session"
grep -q '"moons":false' "$session"
click 1385 250
sleep .5
grep -q '^25 .* 7 0 0 [0-9A-F]\{6\} [0-9A-F]\{6\}$' "$dir/scene"
click 1385 369
click 1385 485
python3 - "$dir/scene" "$session" <<'PYTEST'
import json,sys
with open(sys.argv[1]) as f:
    scene=f.readline().split()
s=json.load(open(sys.argv[2]))["scene"]
assert len(scene)==22 and scene[0]=="25" and scene[17:19]==["7","1"]
assert int(scene[19])==s["starCount"] and scene[20]==s["moonColor"][1:] and scene[21]==scene[10]
assert "orbitDate" not in s and "hold" not in s
PYTEST
# Applying a palette to Koi must preserve Jupiter's custom moon color.
click 680 630
click 710 685
click 1350 318
click 1324 450
click 615 637
click 575 665
grep -q '"moonColor":"#' "$session"
# Start the water controls check with the original colors.
click 680 630
click 710 685
click 990 318
click 1180 715
click 615 637
click 575 665
# Rate edits share one continuous timeline with the preview, independent of FX.
click 1110 318
grim "$HOME/star-motion.png"
click 1385 522
grep -q '"starTwinkle":false' "$session"
grep -q '^25 .* 5 1 [0-9]* [0-9A-F]\{6\} [0-9A-F]\{6\}$' "$dir/scene"
click 1385 568
grep -q '"starDrift":false' "$session"
grep -q '^25 .* 1 1 [0-9]* [0-9A-F]\{6\} [0-9A-F]\{6\}$' "$dir/scene"
drag 369 1370
grep -q '"orbitSpeed":3600' "$session"
cp "$dir/scene" "$HOME/fast"
preview fast1
sleep .45
preview fast2
if cmp -s "$HOME/fast1.png" "$HOME/fast2.png"; then exit 1; fi
click 1160 370
python3 - "$HOME/fast" "$dir/scene" "${PLUGIN_DIR:-$root/plugin}/plugin.toml" <<'PYTEST'
import sys
from pathlib import Path
fast,current=[Path(p).read_text().splitlines()[0].split() for p in sys.argv[1:3]]
assert len(current)==25
# API 25 passes settings to each BMP command instead of opening a stream.
if "plugin_api = 25" not in Path(sys.argv[3]).read_text():
    preview,=Path(sys.argv[2]).parent.glob("preview-*")
    assert current==preview.read_text().split()[1:]
assert current[:22]==fast[:22]
rate,at,utc=map(float,fast[22:])
new_rate,new_at,new_utc=map(float,current[22:])
assert 1<new_rate<rate==3600
assert abs(new_utc-utc-(new_at-at)*rate)<.001
PYTEST
drag 369 1020
grep -q '"orbitSpeed":1,' "$session"
test "$(head -1 "$dir/scene" | wc -w)" -eq 22
click 990 318
click 1180 715
grep -q '"ink":"#FEDEA5"' "$session"
if grep -q '"moonColor"' "$session"; then exit 1; fi
# Open all the new models on an active desktop.
for shape in {27..34}; do
    i=$((shape-26))
    click $((575+i%3*135)) $((665+i/3*38))
    grep -q "\"shape\":$shape" "$session"
    grep -q "^$((shape-1)) " "$dir/scene"
    test "$(head -1 "$dir/scene" | wc -w)" -eq 26
    test "$(head -1 "$dir/scene" | cut -d' ' -f26)" -eq 100
    click 1110 318
    grim "$HOME/motion-$shape.png"
    click 1150 414
    test "$(head -1 "$dir/scene" | cut -d' ' -f26)" -lt 100
    click 1185 318
    grim "$HOME/space-$shape.png"
done
# Koi has its own motion and water controls, independent of the sky.
click 680 630
for id in 23 41 42 43 44; do
    case "$id" in
        23) click 575 685 ;;
        41) click 845 685 ;;
        42) click 575 730 ;;
        43) click 710 730 ;;
        44) click 845 730 ;;
    esac
    grep -q "\"shape\":$id" "$session"
    grep -q "^$((id-1)) .* 24 100 135 .* 100 100 100$" "$dir/scene"
    grim "$HOME/reef-$id.png"
    click 1140 372
    test "$(head -1 "$dir/scene" | cut -d' ' -f23)" -lt 100
done
click 710 685
grep -q '"shape":35' "$session"
grim "$HOME/koi.png"
# Nature uses its own two controls and a shared, independent breeze.
click 800 645
for id in 45 46 47 48 49; do
    case "$id" in
        45) click 575 685 ;;
        46) click 710 685 ;;
        47) click 840 685 ;;
        48) click 610 729 ;;
        49) click 815 729 ;;
    esac
    grep -q "\"shape\":$id" "$session"
    grep -q "^$((id-1)) .* 1 32 120 .* FFED87 100 100$" "$dir/scene"
    grim "$HOME/nature-$id.png"
done
if [[ -x "${PLUGIN_DIR:-$root/plugin}/asciispace" ]]; then
    click 1385 673
    grep -q '"natureInteract":false' "$session"
    click 575 685
    grep -q '^44 .* 0 32 120 .* FFED87 100 100$' "$dir/scene"
    click 1210 372
    test "$(head -1 "$dir/scene" | cut -d' ' -f19)" -gt 32
    click 772 318
    if compgen -G "$dir/preview-*" >/dev/null; then
        grep -q ' -1$' "$dir"/preview-*
    fi
    test "$(head -1 "$dir/scene" | wc -w)" -eq 24
fi
click 885 645
for id in 50 51 52; do
    click $((575+(id-50)*132)) 685
    grep -q "\"shape\":$id" "$session"
    grep -q "^$((id-1)) .* 1 1215 18 .* 100 100$" "$dir/scene"
    grim "$HOME/architecture-$id.png"
done
click 730 645
for pet in 37 38 39 40; do
    case "$pet" in
        37) click 710 685 ;;
        38) click 840 685 ;;
        39) click 610 729 ;;
        40) click 815 729 ;;
    esac
    grep -q "\"shape\":$pet" "$session"
    grep -q "^$((pet-1)) .* 1$" "$dir/scene"
    grim "$HOME/pet-$pet.png"
done
click 560 685
grep -q '"shape":36' "$session"
grep -q '^35 .* 1 16752007 1$' "$dir/scene"
grim "$HOME/hamster.png"
click 1170 408
grep -q '"glow":"#D2D3E2"' "$session"
if [[ -x "${PLUGIN_DIR:-$root/plugin}/asciispace" ]]; then
    click 1385 560
    grep -q '"tracks":false' "$session"
    click 1385 516
    grep -q '"interact":false' "$session"
else
    click 1385 516
    grep -q '"tracks":false' "$session"
fi
click 680 645
click 710 685
click 1210 372
click 1190 425
click 1240 477
python3 - "$session" "$dir/scene" <<'PYTEST'
import json,sys
s=json.load(open(sys.argv[1]))["scene"]
fields=open(sys.argv[2]).readline().split()
assert fields[0]=="34" and fields[17:20]==["1","1","65"]
assert list(map(int,fields[22:]))==[s[k] for k in ("tailSweep","markings","ripples")]
PYTEST
click 1110 318
click 1385 369
grep -q '"swim":false' "$session"
click 615 637
click 710 665
test "$(head -1 "$dir/scene" | cut -d' ' -f16)" -eq 1
click 1290 372
grep -q '"arms":' "$session"
click 995 528
click 1080 556
click 1377 370
click 990 318
click 995 372
click 1080 556
click 1377 370
cp "$session" "$HOME/custom-space.json"
click 575 665
python3 - "$session" <<'PYTEST'
import json,sys
s=json.load(open(sys.argv[1]))["scene"]
assert s["shape"]==26 and s["ink"]=="#FEDEA5" and s["bg"]=="#05070F"
PYTEST
click 710 665
python3 - "$HOME/custom-space.json" "$session" <<'PYTEST'
import json,sys
before,after=(json.load(open(name))["scene"] for name in sys.argv[1:])
assert before==after
PYTEST
click 990 318
click 1180 715
python3 - "$HOME/custom-space.json" "$session" <<'PYTEST'
import json,sys
before,after=(json.load(open(name))["scene"] for name in sys.argv[1:])
assert before["ink"]!="#C0EFFF" and before["accent"]!="#FFDB9C"
assert after==dict(before,ink="#C0EFFF",glow="#4169CF",bg="#030711",accent="#FFDB9C")
PYTEST
click 1350 318
click 1040 507
click 1324 450
python3 - "$dir/palettes.json" "$dir/scene" <<'PYTEST'
import json,sys
items=json.load(open(sys.argv[1]))["items"]
assert len(items)==5 and items[0]["name"]=="Mono"
assert all(p["accent"]!=p["ink"] for p in items)
fields=open(sys.argv[2]).readline().split()
assert fields[20]==items[0]["accent"][1:] and fields[20]!=fields[10]
PYTEST
click 1324 610
grep -q ' FF8DAD F8E6FF ' "$dir/scene"
grim "$HOME/space-palettes.png"
click 990 318
click 1180 715
click 1350 318
click 1350 368
click 1324 503
grep -q ' A6A6A6 FFFFFF ' "$dir/scene"
click 1324 450
grep -q ' FFDB9C C0EFFF ' "$dir/scene"
click 1390 450
click 1364 450
click 990 318
click 1385 250
sleep .6
click 565 630
click 840 772
grep -q '"shape":25' "$session"
click 715 810
click 1010 318
click 1385 250
grim "$HOME/active.png"
click 810 604
sleep .45
grep -q '"imageVersion":1' "$session"
click 615 603
sleep .65
grim "$HOME/files.png"
click 1373 301
grim "$HOME/list.png"
click 1373 301
click 1390 786
grim "$HOME/page.png"
click 792 386
sleep .4
grep -q '"shape":7' "$session"
grep -q '"imageVersion":2' "$session"
grep -q '"sourceColors":true' "$session"
grim "$HOME/import.png"
click 810 605
sleep .4
grep -q '"imageVersion":3' "$session"
click 1350 707
grep -q '"detail":4' "$session"
grep -q '"size":94' "$session"
click 1385 626
grep -q '"invert":true' "$session"
click 1360 318
click 1324 450
grep -q '"sourceColors":false' "$session"
click 990 318
click 1175 754
grep -q '"sourceColors":true' "$session"
grep -q '"invert":false' "$session"
grep -q '"detail":4' "$session"
grep -q '"size":94' "$session"
click 1385 626
click 1180 579
click 1330 369
grep -q '"framing":3' "$session"
grep -q '"size":100' "$session"
click 1000 369
grep -q '"framing":1' "$session"
click 1175 369
drag 558 1370
drag 611 1020
grep -q '"alignX":100' "$session"
grep -q '"alignY":0,' "$session"
click 1175 661
grep -q '"alignX":50' "$session"
grep -q '"alignY":50' "$session"
drag 454 1370
drag 611 1370
grep -q '"size":200' "$session"
grep -q '"alignY":100' "$session"
grim "$HOME/framing.png"
click 880 320
preview detail
click 828 320
preview fit
! cmp -s "$HOME/detail.png" "$HOME/fit.png" || exit 1
click 1265 320
click 1386 370
grep -q '"snow":0,' "$session"
click 1386 370
grep -q '"snow":44,' "$session"
drag 472 1020
grep -q '"speed":1[,}]' "$session"
click 1340 523
grep -q '"season":4' "$session"
click 995 572
click 1080 556
grep -q '"leafColor":"#' "$session"
click 1377 370
click 1110 523
grep -q '"season":2' "$session"
click 1230 523
grep -q '"season":3' "$session"
click 990 523
grep -q '"season":1' "$session"
click 995 572
click 1110 556
grep -q '"snowColor":"#' "$session"
click 1000 318
click 995 372
grim "$HOME/color.png"
click 1080 556
click 1377 370
grep -q '"ink":"#' "$session"
grep -q '"sourceColors":false' "$session"
click 995 415
click 1100 612
click 1377 370
grep -q '"glow":"#' "$session"
drag 529 1020
grep -q '"glowLevel":0,' "$session"
drag 529 1370
grep -q '"glowLevel":200,' "$session"
click 1110 318
grim "$HOME/motion.png"
# Image motion has no shape-specific toggle.
drag 489 1370
grep -q '"fps":120' "$session"
# Import starts with the photo's own colors, keeping the previous framing.
cp "$session" "$HOME/custom.json"
cp "$dir/scene" "$HOME/custom-clock"
click 565 624
click 630 696
grep -q '"shape":8' "$session"
cp "$session" "$HOME/custom-luna.json"
click 565 624
click 840 772
grep -q '"shape":25' "$session"
cp "$session" "$HOME/custom-peaks.json"
click 810 604
sleep .45
python3 - "$dir" <<'PYTEST'
import json,sys
from pathlib import Path
home,root=Path.home(),Path(sys.argv[1])
def read(p):
    return json.loads(p.read_text())["scene"]
before=read(home/"custom.json")
assert before["snow"]==44 and before["speed"]==1 and before["motionSpeed"]==80
for name,shape in (("luna",8),("peaks",25)):
    assert read(home/f"custom-{name}.json")==dict(before,shape=shape)
assert read(root/"session.json")==dict(before,imageVersion=before["imageVersion"]+1,
                                       sourceColors=True,invert=False,bg="#020308")
def clock(p):
    return list(map(float,p.read_text().splitlines()[1].split()[1:]))
a,m,s=clock(home/"custom-clock")
b,n,t=clock(root/"scene")
assert b>a and abs(n-m-(b-a)*.8)<1e-5 and abs(t-s-(b-a)*.01)<1e-5
PYTEST
click 1264 251
grim "$HOME/browse.png"
click 1324 304
grim "$HOME/saved.png"
python3 - "$dir" <<'PYTEST'
import json,sys
from pathlib import Path
root=Path(sys.argv[1])
saved=json.loads((root/"templates.json").read_text())["items"]
assert [s["scene"]["shape"] for s in saved]==[7,26]
assert saved[1]["name"]=="My scene" and saved[0]["scene"]["fps"]==120
image=saved[0]["scene"]
assert image["detail"]==4 and image["glowLevel"]==200 and not image["invert"] and image["sourceColors"]
assert image["ink"]!=image["snowColor"] and image["snowColor"]!="#F4F7FF"
assert image["speed"]!=image["motionSpeed"]==80
settings,clock=(root/"scene").read_text().splitlines()
assert clock.split()[0]=="clock" and float(clock.split()[1])>0
assert all(float(x)>0 for x in clock.split()[2:])
assert (image["framing"],image["alignX"],image["alignY"],image["size"])==(2,50,100,200)
assert settings.split()[-11:]==[image[k][1:] for k in ("ink","glow","snowColor")]+["200","0","0","80","2","50","100","1"]
assert (root/"image.gray").read_bytes().startswith(b"P6\n1280 720\n255\n")
assert (root/"image.gray").read_bytes()==(root/"template-2.gray").read_bytes()
PYTEST
click 1383 367
grim "$HOME/confirm.png"
test -f "$dir/template-2.gray"
click 1347 367
grim "$HOME/deleted.png"
test ! -e "$dir/template-2.gray"
click 1383 430
click 1347 430
grim "$HOME/hidden.png"
grep -q '"1":true' "$dir/templates.json"
click 940 732
grep -q '"hidden":{}' "$dir/templates.json"
click 1325 367
# Retired framing is discarded on load.
grep -q '"fps":29' "$session"
if grep -Eq '"(wide|breathe)"' "$session"; then exit 1; fi
click 710 809
grep -q '"shape":1' "$session"
click 1350 318
click 1284 450
grep -q '"preferred":1' "$dir/palettes.json"
click 630 660
grep -q '"shape":2' "$session"
grep -q '"ink":"#FFFFFF"' "$session"
click 1350 368
grim "$HOME/palettes.png"
grep -q '"preferred":2' "$dir/palettes.json"
click 1390 450
click 1364 450
grep -q '"preferred":1' "$dir/palettes.json"
click 1390 450
click 1364 450
if grep -q '"Mono"' "$dir/palettes.json"; then exit 1; fi
click 1040 660
grep -q '"Mono"' "$dir/palettes.json"
click 1110 318
click 1385 369
drag 467 1020
grep -q '"motionSpeed":1[,}]' "$session"
grep -q ' 0 1 1$' "$dir/scene"
drag 467 1370
grep -q '"motion":true' "$session"
grep -q '"motionSpeed":200' "$session"
grim "$HOME/moth.png"
noctalia msg panel-close
sleep .6
if ps -C asciispace,asciispace-rend -o args | grep -qF -- "--studio $dir"; then exit 1; fi
if compgen -G "$dir/preview-*" >/dev/null; then exit 1; fi
grep -Fxq 'transition = []' "$dir/lockscreen.toml"
backdrop=$(sed -n 's/^wallpaper = "\(.*\)"$/\1/p' "$dir/lockscreen.toml")
[[ "$backdrop" == "$XDG_RUNTIME_DIR"/asciispace-lock-*.bmp ]]
test "$(head -c 2 "$backdrop")" = BM
test "$(stat -c '%s %a' "$backdrop")" = "8294456 600"
test -z "$(find "$XDG_RUNTIME_DIR" -name 'asciispace-*.bmp' ! -path "$backdrop" -print -quit)"
grim "$HOME/frame.png"
sleep 1
grim "$HOME/next.png"
if cmp -s "$HOME/frame.png" "$HOME/next.png"; then exit 1; fi
ps -C asciispace,asciispace-rend -o pid,pcpu,rss,args | grep "$HOME"
noctalia msg panel-open dr6m6/asciispace:studio
sleep .55
click 1386 250
grep -q '"enabled":false' "$session"
noctalia msg panel-close
sleep .5
grim "$HOME/off.png"
test ! -e "$backdrop"
test ! -s "$dir/lockscreen.toml"
noctalia msg plugin dr6m6/asciispace:engine all on
sleep .5
noctalia msg wallpaper-set "$HOME/frame.png"
sleep 2
cat "$session"
grep -q '"enabled":false' "$session"
if ps -C asciispace,asciispace-rend -o args |grep -q "$HOME"; then exit 1; fi
# Only send lock IPC to the test shell on our private headless display.
[[ "$HOME" == "$root"/build/check.?????? && "$XDG_RUNTIME_DIR" == "$HOME/run" ]]
[[ "$WAYLAND_DISPLAY" == wayland-* && -S "$HOME/run/noctalia-$WAYLAND_DISPLAY.sock" ]]
swaymsg -t get_outputs | grep -q HEADLESS-1
# A previous crash can leave a valid scene behind with the plugin switched off.
echo "1 3 82 1 1 147 60 15 090410" > "$dir/scene"
noctalia msg session lock
sleep 1
noctalia msg status | grep -q '"locked": true'
if ps -C asciispace,asciispace-rend -o args | grep -q "$HOME"; then exit 1; fi
# Compare a region away from the clock, caret and other animated controls.
corner(){
    grim -g '0,0 480x1080' "$HOME/$1.png"
}
corner inactive
noctalia msg plugin dr6m6/asciispace:engine all preset 1
noctalia msg plugin dr6m6/asciispace:engine all on
sleep 1
ps -C asciispace,asciispace-rend -o args | grep -- "--lock $dir"
corner locked
sleep .8
corner moving
if cmp -s "$HOME/locked.png" "$HOME/moving.png"; then exit 1; fi
grim "$HOME/lockscreen.png"
for preset in 5 6; do
    noctalia msg plugin dr6m6/asciispace:engine all preset "$preset"
    sleep .5
    if [[ $preset == 5 ]]; then
        grep -q '^30 .* 110 128 142 100$' "$dir/scene"
    else
        grep -q '^34 .* 65 FF8151 94D1FA 100 100 100$' "$dir/scene"
    fi
    grim -g '630,260 200x320' "$HOME/lock-$preset.png"
    sleep .5
    grim -g '630,260 200x320' "$HOME/move-$preset.png"
    if cmp -s "$HOME/lock-$preset.png" "$HOME/move-$preset.png"; then exit 1; fi
done
noctalia msg plugin dr6m6/asciispace:engine all off
sleep .7
for attempt in {1..15}; do
    corner restored
    if cmp -s "$HOME/inactive.png" "$HOME/restored.png"; then break; fi
    sleep .2
done
cmp "$HOME/inactive.png" "$HOME/restored.png"
noctalia msg status | grep -q '"locked": true'
if grep -E "ui tree: image failed|ERR.*(plugin-panel|asciispace)" "$HOME/noctalia.log"; then exit 1; fi
echo "ok: widget, preview, files, inversion, colors, detail, snow, templates, palettes, motion, switch off, wallpaper change, live lock screen"
