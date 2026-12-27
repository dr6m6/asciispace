<h1 align="center"><img src="docs/demos/moth.gif" width="100%" alt="asciispace · live ascii wallpapers for macos, windows and linux. a lilac moth opens and folds its wings."></h1>

<p align="center">
  <a href="docs/portable.md#macos"><img src="docs/platforms/macos.svg" width="32%" alt="macos · universal dmg"></a>
  <a href="docs/portable.md#windows"><img src="docs/platforms/windows.svg" width="32%" alt="windows · x64 msi"></a>
  <a href="docs/packages.md"><img src="docs/platforms/linux.svg" width="32%" alt="linux · packages and nix"></a>
</p>

turn your desktop into moving ascii art. pick a scene or use a photo, tune the colors and motion in the studio, then set it as your wallpaper or save a png.

[download asciispace for macos, windows or linux](#installation). linux also has a [command line](#linux-command-line) and an optional [noctalia plugin](#noctalia-plugin).

[get started](#installation) · [updates](#updating) · [gallery](#gallery) · [studio](#standalone-studio) · [static exports](docs/generators.md) · [development](docs/development.md) · [license](#license)

## gallery

<!-- scenes:start -->
<a href="docs/gallery.md"><img src="docs/gallery.svg" width="100%" alt="watch all 46 scenes in motion"></a>

[classics · 18](docs/gallery/classics.md) · [space · 9](docs/gallery/space.md) · [ocean · 6](docs/gallery/ocean.md) · [animals · 5](docs/gallery/animals.md) · [nature · 5](docs/gallery/nature.md) · [architecture · 3](docs/gallery/architecture.md)
<!-- scenes:end -->

| [classics](docs/gallery/classics.md) · jelly | [space](docs/gallery/space.md) · helix |
|:---:|:---:|
| ![a blue jellyfish pulses, trailing its tentacles](docs/demos/jelly.gif) | ![waves of blue and rose light cross the helix nebula](docs/demos/helix.gif) |
| **[ocean](docs/gallery/ocean.md) · koi** | **[animals](docs/gallery/animals.md) · hamster** |
| ![two orange and turquoise koi circle through ripples](docs/demos/koi.gif) | ![a golden hamster follows the pointer, leaving little paw prints](docs/demos/hamster.gif) |
| **[nature](docs/gallery/nature.md) · willow** | **[architecture](docs/gallery/architecture.md) · lighthouse** |
| ![willow branches sway above their reflection as fireflies drift past](docs/demos/willow.gif) | ![a lighthouse sweeps the water above a passing sailboat](docs/demos/lighthouse.gif) |

on macos and windows, the hamster is the first wallpaper you’ll see. hold **option** on macos or **ctrl** on windows and move the pointer over the desktop to [lead it around](docs/portable.md#play-with-the-pets).

## installation

| system | get the studio |
| --- | --- |
| [macos 13+](docs/portable.md#macos) · apple silicon and intel | open the [universal dmg](https://github.com/dr6m6/asciispace/releases/download/v0.16.0/asciispace-0.16.0-macos-universal.dmg) and drag asciispace to applications. |
| [windows 10 (1809+) or 11](docs/portable.md#windows) · x64 | run the [windows installer](https://github.com/dr6m6/asciispace/releases/download/v0.16.0/asciispace-0.16.0-windows-x64.msi) and open asciispace from start. |
| [linux](docs/packages.md) · x86-64 | install the [.deb](https://github.com/dr6m6/asciispace/releases/download/v0.16.0/asciispace-0.16.0-linux-amd64.deb) on ubuntu 24.04, download the [archive](https://github.com/dr6m6/asciispace/releases/download/v0.16.0/asciispace-0.16.0-linux-x86_64.tar.gz) or use [arch or nix](docs/packages.md). |

macos and windows may show a security warning. see [signing details and first launch](docs/portable.md#install) and [checksums](https://github.com/dr6m6/asciispace/releases/latest).

with nix on linux, run the studio directly.

```sh
nix run github:dr6m6/asciispace
```

to try it from this checkout on nixos, build the studio and run it directly. no npm packages are needed.

```sh
nix develop --command make -j3 studio
./asciispace
```

## standalone studio

open **asciispace** in your applications menu or run `asciispace`. the native qt 6 window opens with a live preview. choose a scene, adjust it on the right, and use the switch in the upper right to turn live wallpaper on or off. click **start at login** if you want the wallpaper to return on your next login. closing the window leaves the wallpaper running. **templates** saves the whole scene including an imported image. **palettes** saves just the colors.

click a color swatch to open the picker or type a hex code next to it. you can also type a number next to a slider.

**choose image** accepts local png, jpeg and webp files up to 32 mib. switch back to your imported photo with **classics → image**. **save png** exports the scene at 1920 × 1080 or 3840 × 2160. pause the preview to pick a pose. the export uses the full composition even in 100% view. double-click the preview or press f11 for full screen. press esc to return.

| desktop | how to turn it on |
|---|---|
| macos 13+ and windows 10 (1809+) or 11 x64 | starts on. use **open studio** from the menu bar or tray to reopen the editor. |
| sway, niri, hyprland | turn on the switch in the upper right. disable any competing wallpaper manager if it covers the scene. |
| gnome shell | install the package, log out and back in, then enable **asciispace** in extensions or run `gnome-extensions enable asciispace@dr6m6`. |
| kde plasma 6 with qt 6.8+ | install the package, right-click the desktop, open **desktop and wallpaper** and choose **asciispace** as the wallpaper type. repeat on each display. |

on gnome and plasma, also turn on the switch in the studio. both integrations display one shared scene, cropped to fill each monitor, at up to 20 fps. turning it off reveals the original gnome background. plasma shows a dark background until you select another wallpaper type. on linux, interactive pet gestures require direct wayland output. on other wayland compositors the direct renderer needs layer-shell and viewporter support.

### linux command line

```sh
asciispace list
asciispace set koi fps=24
asciispace set moth motionSpeed=70 glowLevel=135
asciispace save dusk
asciispace set hamster tracks=true
asciispace set willow wind=70 fireflies=160 interact=false
asciispace load dusk
asciispace status --json
asciispace off
asciispace on
asciispace autostart on
asciispace autostart off
```

`set` and `import /path/to/photo.jpg` turn on the wallpaper. use `status --json` to see the keys for the current scene. quote hex values like `ink='#9efff4'`. the studio and cli share settings. when using a checkout, replace `asciispace` with `./asciispace` in the commands above.

the window uses a private pipe to the local controller. it does not open a browser, start a web server or listen on a network port. use ctrl+o to import, ctrl+s to save a png and ctrl+t for templates.

the standalone app saves its session under `$XDG_STATE_HOME/asciispace` and templates and palettes under `$XDG_DATA_HOME/asciispace`. default paths are `~/.local/state/asciispace` and `~/.local/share/asciispace`. autostart uses `$XDG_CONFIG_HOME/autostart/asciispace.desktop`. compositors without xdg autostart can run `asciispace on` from their startup configuration.

## noctalia plugin

the optional plugin has its own studio, saved scenes, bar widget and lock screen. switch off the standalone wallpaper before starting it. the steps below install the local build with the renderer included. the [community package](integrations/noctalia/README.md) uses an external renderer and the noctalia layer. see its [catalog submission](https://github.com/noctalia-dev/community-plugins/pull/1975) for the current review status.

use **noctalia 5.8.0** (plugin api 40) for the full plugin. a compatibility build is available for noctalia 5.2.1 (api 25). the renderer needs linux and a wayland compositor with layer-shell and viewporter support. all displays share one scene.

noctalia needs **node.js 22.2+** and **ffmpeg** on its `PATH` to browse and import pictures. the build also uses node.js to generate glyph tables. you don't need any npm packages.

### build

```sh
git clone https://github.com/dr6m6/asciispace.git
cd asciispace
```

with nix on x86-64 linux, use the included development shell.

```sh
nix develop --command make -j3
```

on other linux setups, install a c compiler with gnu c11 support, gnu make, pkg-config, wayland client and cursor development files, wayland-scanner and wayland-protocols. then build the renderer for the plugin and the cli. the standalone window also needs a c++17 compiler and qt 6 widgets and network development files. use `make -j3 studio` to build it.

```sh
make -j3 WAYLAND_PROTOCOLS="$(pkg-config --variable=pkgdatadir wayland-protocols)"
```

for noctalia 5.2.1, run `nix develop --command make -j3 legacy` and link `$PWD/build/legacy` in the next step. repeat the legacy build when updating. this version uses direct wayland output.

### enable the plugin

run these commands from the repository root in your noctalia session. the link points to the built plugin, so keep the checkout in place. if you already have an installation at that path, follow [updating](#updating).

```sh
plugins="${XDG_DATA_HOME:-$HOME/.local/share}/noctalia/plugins"
mkdir -p "$plugins"
ln -sT "$PWD/plugin" "$plugins/asciispace"
noctalia msg config-reload
noctalia msg plugins enable dr6m6/asciispace
```

once **asciispace** shows as enabled in noctalia, open the studio and turn on the switch in the upper right.

```sh
noctalia msg panel-open dr6m6/asciispace:studio
```

for quick access, open **settings → bar → widget list → add widget**, leave **named widget** off and choose **asciispace**. left-click the sparkle icon to open the studio. right-click it to toggle the wallpaper. a control center shortcut is available too.

### desktop output

direct wayland output is the default. it follows compositor frame callbacks and supports a limit of 120 fps. to let noctalia own the surface, open **settings → plugins → asciispace** and turn on **use noctalia background layer**. this mode streams up to 30 fps per display. the studio and your saved scenes work with either mode. see the [comparison](docs/benchmarks.md#desktop-output-in-noctalia-580).

### live lock screen

the optional [lock screen widget](https://docs.noctalia.dev/noctalia/v5.2.0/lockscreen/widgets/) follows the studio switch. it shows the active scene, including imported pictures, to anyone who can see your locked screen. animation runs at up to 30 fps. switching off the wallpaper reveals noctalia's usual lock background.

**upgrading from 0.3.x?** follow [updating](#updating) first. noctalia 5.2.1 can show version 0.4.0 in `plugins list` while the running shell still has the old widget list. if you see the previous wallpaper after `config-reload`, disable and re-enable the plugin, then turn the scene back on.

in your existing `[lockscreen_widgets]` section, put `"asciispace"` **first** in `widget_order`. keep the other ids, including your login box and clock. the editor saves overrides in `~/.local/state/noctalia/settings.toml`, which takes precedence over `~/.config/noctalia/*.toml`.

add this placement for a 1920 × 1080 display. replace both connector names and adjust the dimensions and center to match your logical output size. for additional displays, use separate widget ids.

```toml
[lockscreen_widgets.widget.asciispace]
type = "dr6m6/asciispace:lock"
output = "HDMI-A-1"
cx = 960.0
cy = 540.0
box_width = 1920.0
box_height = 1080.0
placement_width = 1920.0
placement_height = 1080.0

[lockscreen_widgets.widget.asciispace.settings]
background = false
monitor = "HDMI-A-1"
raise_shape = 32
```

`raise_shape` moves built-in shapes up by a percentage of screen height (0–35, default 0). use 32 for a small moth above a centered clock. larger shapes move less to stay on screen. seasonal particles and imported pictures keep their positions. run `noctalia config validate` and `noctalia msg config-reload` to check and apply the layout. to remove the widget, delete its id from the order and remove its two tables.

#### smooth lock and unlock

with `raise_shape` above zero, the figure eases up over 700 ms and slides back down on unlock. the slide targets 60 fps and adds motion blur to the moving figure. seasonal particles stay sharp. once the figure settles, the usual frame rate resumes. noctalia's own transitions can freeze a screenshot over this movement.

to skip those transitions, run this once after setting up the widget. while the scene is active, noctalia will use the first display's ascii wallpaper without blur or tint until the live widget appears. this applies to every lock screen. a brief gap is still possible while the compositor switches surfaces.

```sh
(
  set -eC
  data="${XDG_STATE_HOME:-$HOME/.local/state}/noctalia/plugins/data/dr6m6/asciispace"
  config="${XDG_CONFIG_HOME:-$HOME/.config}/noctalia"
  touch "$data/lockscreen.toml"
  printf '[include]\nfiles = ["%s/lockscreen.toml"]\n' "$data" > "$config/zz-asciispace.toml"
  noctalia config validate
  noctalia msg config-reload
)
```

turn the scene off and on once in the studio. the plugin manages the contents of `lockscreen.toml` and clears it when switched off. to undo the setup, turn the scene off, remove the two files created above and run `noctalia msg config-reload`.

## noctalia studio

you can try a scene with the desktop wallpaper switched off. **fit** shows the whole scene. **100%** zooms in on the center so you can see individual characters. the preview has its own clock and runs at up to 10 fps between edits.

### classics

select **classics** below the preview for shapes, planets and landscapes. try **luna** for a cratered globe that turns once every 24 seconds at 100% speed. the rocking crescent is still under **classics → moon**.

**saturn** has a moon that passes behind the planet. **jelly** pulses and trails its tentacles. **bloom** opens in layers and **tide** moves the reflection of a sunset on water.

**abyss**, **eclipse** and **galaxy** are also under **classics**. find the configurable astronomy scenes under **space**.

the collection also includes northern lights, cherry blossoms, a blinking eye and mountain peaks in drifting fog.

switching scenes keeps your scale, glow level, detail and seasonal effects. if the figure is still, turn on the first toggle in **motion**. loading a template restores its saved settings. older templates for retired scenes use luna with the original settings.

### animals

choose **animals** for a top-down hamster, cat, dog, fox or penguin. **scene → paw prints** toggles the fading trail shared by the five pets. each paw uses an x and three dots. the penguin leaves directional marks. for the hamster, **scene** offers golden, winter and smoky coats. use **image** to change the markings and fur colors, or **scene** for paws and ears. the **hamster** template starts with ultra detail, 100% scale and a 30 fps limit.

- hold the right mouse button on an empty part of the desktop for 140 ms, then move the pointer. your pet follows until you release. a quick click leaves its route alone.
- hold the left button on your pet and stroke its back. it settles down and closes its eyes.
- **scene → mouse interaction** turns both gestures off. **motion → run** pauses movement and interaction. turn off shimmer and seasonal particles too for a still frame.

on the interactive desktop, pets can use up to 60 fps while turning and 30 fps on straight runs. quiet stops drop to 12 fps when shimmer and particles are off. **motion → fps limit** still applies. choose 60 for smoother turns.

gestures work on the desktop only. while interaction is active the plugin uses direct wayland output, even if you selected noctalia's background layer. the desktop surface receives pointer events instead of the wallpaper beneath it. apps keep their own clicks. in the studio, **100%** follows your pet. see [performance measurements](docs/benchmarks.md#hamster).

### nature

[watch all five nature scenes](docs/gallery/nature.md) or choose **nature** below the studio preview. press **gust** to send a single wave of wind through the scene. **scene → wind** starts at 32%. raise it to see the willow branches bend or the wheat bow. the water reflects the moving plants.

| scene | controls |
| --- | --- |
| willow | branch length and crown density |
| dandelion | fluff and seed flight |
| poppies | bloom and petal folds |
| spruce forest | forest density and mist |
| wheat | number of ears and awn length |

**fireflies** starts at 120 and goes from 0 to 600. the lights spread across the whole screen even when you shrink the plants. choose **firefly color** to change their glow.

sweep the pointer sideways on an uncovered part of the desktop to stir the wind. this works on direct wayland output, macos and windows. the bundled noctalia plugin switches to direct output while the gesture is active. turn off **scene → mouse interaction** to keep the breeze, ripples and fireflies moving on their own. **motion → animate scene** pauses them together.

### architecture

open **architecture** (marked **arch.** in the standalone studio) to choose a [lighthouse, pagoda or city](docs/gallery/architecture.md). move **time of day** to hold the light at a specific hour. birds keep flying and the water keeps moving. turn on **day cycle** to run through a full day in 90 seconds at normal speed. the clock, cycle switch and bird count carry over between these three scenes.

| scene | controls |
| --- | --- |
| lighthouse | change the beam width and the surf around the rocks. |
| pagoda | curve the eaves and resize the lanterns. |
| city | adjust tower height and the speed of traffic on the bridge. |

### ocean

choose a swimmer under **ocean** and open **scene**. each of the five top-down scenes has its own palette and three controls. **100%** in the preview follows the lead swimmer.

| swimmer | controls |
|---|---|
| manta | wing stroke, tail sway, spots |
| whale shark | tail sweep, spots, fin span |
| clownfish pair | tail sweep, stripe width, fin span |
| blue tang trio | tail sweep, markings, fin span |
| lionfish | tail sweep, stripes, fan spread |

**swim range** changes the size of the route from 25% to 125%. **small fish** adds up to 48 fish in two passing schools. **plankton** sets the number of drifting specks up to 600. these three settings carry over between the five scenes. set either count to zero to hide that layer. **water life** colors both background layers. **motion → swim** pauses the swimmers and water together. for the full texture, try **image → ultra** at 100% scale.

open **ocean → koi** for two fish circling a pond. under **scene**, adjust how far the tails swing, how much of each fish has contrasting markings, and the strength of the ripples. set **motes** to zero for clear water or pick a color for the specks. **motion → swim** pauses the fish and water together, independently of space animation. the **koi** template restores the turquoise and orange pair at 103% scale.

### space

choose a scene, then adjust it in **scene**. open **image → original colors** to restore its palette without changing the model, size, detail, motion, seasonal effects or glow level. the compositions below are stylized animations. [jupiter](#jupiter) uses an orbital model.

| scene | scene controls | motion slider |
|---|---|---|
| whirlpool | spiral arms, companion galaxy, tilt | arm wave |
| nursery | one to four planets, disk density, tilt | spiral light |
| comet | dust tail length, ion tail brightness, nucleus size | tail wave |
| binary | separation, orbital tilt, gas stream | gas pulses |
| helix | shell width, core glow, filaments | color wave |
| sombrero | disk tilt, dust lane, core light | disk sweep |
| pulsar | axis tilt, beam width, field lines | beam pulses |
| sun | flares, corona, spots | corona wave |

open **motion** to adjust the extra lighting in each scene. 100% gives the full effect and 0% restores the original lighting while the scene keeps moving. the eight sliders remember their values independently. the seven new effects default to 100%, including in existing templates. older helix templates without a color wave setting still start at 0%. load **templates → helix** for the blue and rose version at full strength.

each of these eight scenes remembers its own palette, including an accent color. on leaving these scenes, the previous palette returns. all space scenes share the star controls. use **motion → animate scene** to hold the main figure still while the stars move. the animations run at up to 24 fps. see the [renderer measurements](docs/benchmarks.md#space).

### jupiter

choose **space → jupiter** to keep your current palette and scale. the **jupiter** template starts with warm colors and a wide view. the planet and its four galilean moons start at the current time. at normal speed the changes are subtle over a few seconds. everything runs offline.

- the wide view compresses distances outside the disc to keep the moons in view. a moon may pass behind jupiter.
- **image → scale** resizes the planet and its moons. try 51% for a small jupiter. stars cover the entire screen at every scale.
- **scene → stars** turns the sky on or off. adjust the amount from 1 to 600. the planet can hide some stars. **moons and shadows** has a separate switch.
- **moon color** and **star color** follow the text color by default. choose a custom tint for either, or use **follow text color** to link it again.
- **motion → orbit speed** speeds up the planet and its moons together. try 60× for one minute per second or 3600× for one hour per second. moving between accelerated speeds keeps the current positions. return to 1× to sync with the system clock. templates save the rate and start from the current time.
- **motion → star twinkle** varies the brightness of each star. **star drift** moves brighter stars faster to suggest depth. both start enabled and can be switched off independently. enable **scene → stars** to see these controls.
- **motion → fx speed** controls planet shimmer and both star effects. changing orbit speed leaves the stars at their own pace. for [low cpu use](docs/benchmarks.md#star-effects), leave planet shimmer and seasonal particles off. at 1×, a still sky then needs one update per second, twinkle up to 12 and drift up to 30.

moon positions and shadows are approximate. the discs and shadows are enlarged for legibility. the cloud patterns and background stars are decorative.

### slow down the wings

to try the moth from the cover, pick **dusk** from quick templates. set scale to 112%, detail to classic and glow to 135%. switch off snow and shimmer. under **motion**, turn on **flap wings** and set speed to 70% with a 24 fps limit. drag it down to 1% to see the wings almost stop.

![the speed slider moves from 70% to 1% and back as the moth flaps its wings](docs/demos/motion.gif)

motion speed goes from **1% to 200%** in steps of one percentage point. it also controls shimmer. the **fps limit** sets how often the renderer draws the scene, from 5 to 120 frames per second.

**seasons** adds falling snow, spring petals, summer dandelion seeds or autumn leaves. each type keeps its own color. amount (0–240) and fall speed (1–200%) are shared. turn off particles, scene motion, shimmer, star drift and twinkle for a still frame. jupiter keeps moving at the selected orbit speed.

### switch palettes

the four swatches show text, glow, background and accent. the eight stylized space scenes use the accent for details such as spiral cores and comet dust. change it under **scene → accent** or choose **follow text color**. **dusk** pairs lilac with rose, **frost** pairs ice blue with mint, and **mono**, **graphite** and **paper** use shades of gray.

saving a palette also keeps custom moon and star colors. star a palette to mark it as a favorite and apply its colors. the five nature scenes, five pets, six ocean scenes and eight stylized space scenes each remember their own edits. other scenes share one palette. you can delete any palette and restore the defaults later.

![the same moth in mono, paper, frost and dusk as the palette changes](docs/demos/palettes.gif)

under **image**, pick colors with the rgb sliders, a hex value or the system picker. glow ranges from 0% to 200%. **invert image** turns a photo into a negative. with a palette, it flips the brightness and keeps your chosen colors.

want to keep the whole scene? save a **template**. it includes a resized color copy of the imported picture. the first three templates appear below the preview.

### use a picture

new photos start in their own colors. choose a palette or edit **text** or **glow** to recolor the letters. click **image → original colors** to bring back the photo's colors, reset the background and turn off inversion. framing, detail and motion stay as you set them. for a photo saved before 0.15.0, choose the original file again once. older templates contain only brightness data.

choose **use wallpaper** to import noctalia's current static wallpaper, or **choose image** to browse png, jpeg and webp files. paste a file or directory path and press enter. the browser accepts relative paths, absolute paths, `~/` and local `file://` urls. it offers back and forward navigation, mounted drives, gtk bookmarks, hidden files and a list view that skips thumbnails.

open **framing** after importing a picture. each monitor frames the same source for its own dimensions. choosing a mode sets scale to 100%.

- **fit** shows the whole picture. the background color fills any gaps.
- **crop** fills the screen while keeping the original proportions. use **vertical** to keep a face near the top of a tall photo, or **horizontal** to choose a section of a panorama.
- **stretch** fills the screen with the whole picture. circles may become ovals.

adjust **scale** from 25% to 200%. position runs from 0% (left or top) to 100% (right or bottom). **center image** resets both axes to 50%. templates remember these settings. the **fit** and **100%** buttons above the preview only change how you inspect the result.

### character density

under **image → detail**, choose how tightly characters sit together on any built-in scene or imported picture. **scale** changes the size of the subject independently. try **classic** for the original 5 × 7 letters or **ultra** for the smallest glyphs. switch the preview to **100%** to compare them.

| detail | cell size | grid for a 16∶9 picture at 1920 × 1080 and 100% |
|---|---:|---:|
| coarse | 12 × 18 px | 160 × 60 |
| classic | 6 × 9 px | 320 × 120 |
| fine (default) | 4 × 6 px | 480 × 180 |
| ultra | 3 × 4 px | 640 × 270 |

## updating

from 0.16.0, click **updates** in the standalone studio. on macos and windows you can also choose **check for updates** from the menu bar or tray. the studio checks github when you ask. click **download** to get the matching file in your browser and install it yourself. for older builds, start with the [downloads above](#installation).

- **macos** — choose **quit asciispace**, open the dmg and replace the app in applications.
- **windows** — moving from a zip? switch off **start at login** in the old copy first. choose **quit asciispace**, run the msi and open asciispace from start. turn login back on if you used it. future installers update the same copy.
- **linux** — turn off the wallpaper, close the studio and [update the same package, archive or nix input](docs/packages.md#updating).

your templates, palettes and images live in your profile. [profile locations and backup](docs/portable.md#updating).

### update the noctalia plugin

disable the plugin before changing files in a linked checkout. this prevents noctalia from reloading a module while git is still updating it. rebuild from the repository root with the same build command as for installation.

```sh
noctalia msg plugins disable dr6m6/asciispace
git pull --ff-only
nix develop --command make -j3
noctalia msg plugins enable dr6m6/asciispace
```

wait for `noctalia msg plugins list` to show asciispace as enabled. re-enabling registers new widgets and refreshes the panel dimensions. turn the wallpaper back on from the studio or run `noctalia msg plugin dr6m6/asciispace:engine all on`.

if noctalia lists the plugin as enabled but the switch does nothing after an update, look for a failed `dr6m6/asciispace:engine` entry in `~/.cache/noctalia/noctalia.log`. once the build is complete, restart just the plugin. this keeps your saved scenes and palettes.

```sh
noctalia msg plugins disable dr6m6/asciispace
noctalia msg plugins enable dr6m6/asciispace
noctalia msg plugin dr6m6/asciispace:engine all on
```

turning the switch off restores the system wallpaper. changing the wallpaper path in noctalia also stops the renderer, usually within 1.2 seconds. choosing the same path again leaves it running.

in [niri's overview](https://github.com/niri-wm/niri/wiki/Overview), the compositor scales the background along with the workspace. small glyphs can blend together and look lighter or darker. the scene itself stays the same.

## development

see [build checks and renderer internals](docs/development.md), [performance experiments](docs/benchmarks.md) and [standalone png and text exports](docs/generators.md).

## license

asciispace is licensed under [gpl-3.0](LICENSE), version 3 only. the [layer-shell protocol](engine/wlr-layer-shell-unstable-v1.xml) keeps its [original license](docs/development.md#layer-shell-protocol-notice). the orbital series and calculations adapted from astronomy engine retain their [mit license](plugin/astronomy-license.txt).
