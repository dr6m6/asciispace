# development

run commands from the repository root. the [nix shell](../flake.nix) supplies the c and c++ compilers, qt 6 widgets, wayland headers and protocols, scanner, make, pkg-config and node.js. the full checks also need noctalia, ffmpeg, python 3, fonts and dbus-run-session on the host.

```sh
node --test
nix develop --command make -j3 check
nix shell --inputs-from . nixpkgs#sway-unwrapped nixpkgs#grim --command dbus-run-session -- bash tests/headless.sh
```

the make target builds the plugin, runs node tests and noctalia's linter, and checks the renderer, image sampling and motion. the headless script starts an isolated 1920 × 1080 sway session. it clicks the bar widget, imports images, drags sliders, saves and removes templates, tests palette preferences, then checks that the system wallpaper returns. find the temporary home and screenshots via `build/last`.

set `TEST_NATIVE=1` for the same suite on the noctalia layer. for the api 25 build, run `make legacy` and set `PLUGIN_DIR="$PWD/build/legacy"` on the older host.

the last headless check locks the private sway session, checks that a stale scene stays hidden, compares frames away from the clock, then switches the plugin off and checks that the original background returns. it never submits a password.

outside nix, pass `WAYLAND_PROTOCOLS="$(pkg-config --variable=pkgdatadir wayland-protocols)"` to make and supply sway and grim yourself.

## keeping the github page current

the [pre-commit hook](../scripts/pre-commit) builds from a temporary copy of the git index. it updates the collection links and counts in the readme and builds the [animated gallery](gallery.md) from the same catalogue as the studio. imported images stay out of the gallery. changes to scenes, the renderer or the demo settings rebuild the cover and scene gifs. the normal push publishes them with the code.

use `git add` followed by `git commit` without path arguments. the hook stages only changed outputs. if an output needs updating and already has edits, review it and stage the regenerated file yourself.

to enable it in another checkout with the default hooks directory, run this once. the link leaves any existing hook in place and fails if the name is taken.

```sh
ln -s "$PWD/scripts/pre-commit" "$(git rev-parse --git-path hooks)/pre-commit"
```

to review the changes before committing, run the generators directly. the catalogue uses node.js alone. the gifs use the studio's c renderer and [ffmpeg palette filters](https://ffmpeg.org/ffmpeg-filters.html#palettegen), with drawtext and dejavu sans mono for the cover. the hook uses make and a c compiler if available, or the nix development shell.

```sh
node scripts/catalogue.mjs
nix develop --command make demos
node --test tests/showcase.test.mjs
```

new scenes get an entry in the full gallery and their collection page under `docs/gallery/`. the short pages open directly on the selected collection while the rest of the recordings stay unloaded. use [the demo settings](../scripts/demos.mjs) to tune their recording speed or framing. the gallery reuses five recordings from the [generator guide](generators.md). keep the featured examples in the [readme](../README.md#gallery) in sync with the collections.

## renderer

the [noctalia plugin](../plugin) uses luau for the studio, service, bar widget and control center shortcut. the service watches for wallpaper path changes while running. both modes leave noctalia's wallpaper underneath the scene so disabling the plugin reveals it immediately.

the [native desktop entry](../plugin/desktop.luau) uses a [background layer](https://docs.noctalia.dev/noctalia/v5.8.0/plugins/development/manifest/#layer-entries) per output. the layer declaration requires api 36. [pixel streams](https://docs.noctalia.dev/noctalia/v5.8.0/plugins/development/declarative-ui/#pixel-streams) bring the minimum to 40. [the producer](../engine/stream.h) sends a shared rgba buffer over a private unix socket and waits for a new request before overwriting it. static scenes wait for edits or a new connection. resizing an output restarts the layers.

in direct mode [the renderer](../engine/main.c) creates a background layer-shell surface per display. the input region stays empty except when pet or wind interaction is enabled. each output uses up to two shared xrgb buffers at four bytes per pixel. the total area per buffer is capped at 1920 × 1080 pixels. the compositor scales the result on larger displays. wayland frame callbacks and the configured frame limit govern redraws. a still scene sleeps until the scene file changes. between backdrop updates each buffer saves and restores just the pixels under moving stars and seasonal particles. restoring patches in reverse order handles overlaps.

[the asset builder](../engine/assets.mjs) generates glyphs and six text grids at build time. [shape motion](../engine/motion.h) maps each destination cell back to the original grid, interpolates the light levels and takes the character from the strongest contributor. the [first five live scenes](../engine/scenery.h) and [eight more classics](../engine/collection.h) generate the same four channels at runtime, leaving slot 6 (zero-based) for imported pictures. this keeps occlusion and changing lighting in the renderer without shipping frame sequences. luna uses a small procedural albedo map wrapped around a sphere, inspired by the [nasa cgi moon kit](https://svs.gsfc.nasa.gov/4720/). the craters are fictional. no external maps are required.

the two animation clocks keep their phase across speed edits. the fourth field selects a particle type. 0 and 1 retain snow for older settings, 2 selects petals, 3 dandelion seeds and 4 autumn leaves. the particle layer shares one clock and one count across seasons. the renderer reads new settings via atomic file replacement and inotify.

### space

[space.h](../engine/space.h) projects the eight stylized scenes on a bounded grid. the renderer interpolates intensity and accent color on the selected text grid, then adds grain per glyph. this keeps most trigonometry independent of character density. all scenes use the existing glyphs, cached overlays, settings transport and effects clock. no video assets or extra runtime packages are required.

the designs draw on the geometry of [spiral and edge-on galaxies](https://science.nasa.gov/universe/galaxies/types/) and [comet tails](https://science.nasa.gov/solar-system/comets/facts/). these animations loop in 12 seconds at 100% speed. the astronomical position calculations below are specific to jupiter. the other eight reuse the five sky fields with an accent instead of the moon color, then append the three controls in the order defined in [scenes.luau](../plugin/scenes.luau).

all eight projections accept a lighting percentage after the three controls. the studio stores a separate value per scene and sends only the active one. zero or an absent field in the renderer input retains the original lighting. the effects use the existing projection grid and motion phase, so the renderer can still cache a stationary scene while the stars move.

### ocean

[reef.h](../engine/reef.h) renders the five top-down swimmers on the same glyph grid as the pets. the manta retains its id. short legacy renderer inputs still use the original projection. the eight fields after motion speed carry the small fish count, swim range, plankton count, accent, water life color and three species controls. wing contours are sampled once per half-unit along each wing and interpolated across the glyphs. the two schools and plankton share the 12-second swim clock. the studio follows the lead swimmer in crop mode.

### nature

[the plant renderer](../engine/nature-plants.h) draws tapered stems and leaves on a 384 × 144 grid. [the water pass](../engine/nature.h) samples the current frame above the shoreline before the renderer applies glow and sets the glyphs. fireflies use screen coordinates so they reach the edges at any scale. their glints follow the waterline.

[the wind field](../engine/nature-wind.h) tracks horizontal travel separately on each display. the first 18 units of a stroke and vertical movement have no effect. the willow samples recent wind at different points along each branch. without pointer input the renderer can calculate the pose at any time, including for a paused preview and its png export.

the seven fields after motion speed carry the mouse toggle, wind strength, firefly count, accent and firefly colors, and two plant controls. the optional last field holds the gust start time for preview and export. a streaming preview uses `-1` to start a gust at the current animation time. saved scenes omit this field.

### animals

[hamster.h](../engine/hamster.h) advances an independent pose per output. it samples local body, head and paw coordinates on the selected glyph grid. the fields after motion speed hold the interaction flag, decimal rgb accent and an optional paw print flag. the steering model limits angular acceleration, keeps the head on the same arc as the body and lets the tail follow. the direct renderer checks angular velocity before reducing the frame rate at rest. up to 20 ascii footprints fade over 3.2 seconds of animation time. their rectangles reuse the star patch budget since pets have no stars. each buffer restores its last seasonal particle patches and clears the previous animal rectangle. the wayland damage region covers the old and new screen positions of the animal and the particles, independent of which buffer the compositor released.

[pointer.h](../engine/pointer.h) handles [wayland pointer events](https://wayland.freedesktop.org/docs/html/apa.html#protocol-spec-wl_pointer) on the background surface and maps logical coordinates to the scaled buffer. button holds and strokes use monotonic time, so reducing the animation speed still allows a short stroke. the studio and lock screen receive no input from this handler.

[koi.h](../engine/koi.h) samples each glyph directly to keep the fins and scales visible. the angle around the pond gives distance along the spine. radial displacement increases towards the tail and lags behind the head. the two fish, fins and ripples share a 12-second loop. the renderer reuses the space color pass and the sky fields for static motes. the last three fields control tail sweep, markings and ripple intensity.

### jupiter

[orbits.h](../engine/orbits.h) uses the position terms for earth, jupiter and the four galilean moons from [astronomy engine v2.1.19](https://github.com/cosinekitty/astronomy/blob/v2.1.19/source/c/astronomy.c). the truncated vsop87 and l1.2 series fit in the binary and work across dates without fetching ephemerides or installing packages. the observer is at earth's center. the calculation uses a fixed 69.184 s offset from utc to terrestrial time, accounts for light travel from jupiter and projects shadows onto an oblate spheroid. [motion tests](../tests/motion.c) compare two times with independent projections of [jpl horizons](https://ssd.jpl.nasa.gov/horizons/) vectors.

[jupiter.h](../engine/jupiter.h) samples a generated cloud map at the chosen character density. at 1× the desktop, preview and lock screen use the current unix second for the orbits and the cloud rotation. faster orbits use the same monotonic clock as the other effects, with their own rate. the renderer adapts from 1 to 30 fps unless shimmer, seasonal particles or a lock transition needs more frames. the star field uses screen coordinates and a visibility check against the projected discs. brightness sets the drift speed. bilinear sampling lets glyphs move by fractions of a pixel per frame. drift targets 30 fps and twinkle alone targets 12 fps, subject to the frame limit. both use the effects clock.

five fields follow the common 17 fields for jupiter. they hold a bit mask for the sky, moon visibility, star count (0 disables stars), moon rgb and star rgb. the renderer ignores the former camera bit (1), so both old values give a wide view. twinkle uses 2 and drift uses 4. luau resolves inherited colors before writing the scene. accelerated playback appends the rate, the monotonic time of the speed change and the corresponding simulated unix time. the service publishes these values to the preview even while the desktop is off. templates keep the optional overrides and rate. loading a template starts a new timeline from the system clock.

### preview and lock screen

the studio uses [noctalia's declarative ui](https://docs.noctalia.dev/noctalia/v5.8.0/plugins/development/declarative-ui/). its preview renders at the desktop grid density, then averages pixels for fit or samples the center for 100%. on api 40 a single pixel stream stays attached to the preview. replacing the image path on each frame let the asynchronous texture loader flash an empty background. the panel now writes settings only on edits. the renderer observes changes via inotify, keeps its own clock and stops when the panel removes its settings file. api 25 still reads bmp frames and drops superseded slider positions while a frame is in flight.

noctalia resolves its [lock wallpaper](https://github.com/noctalia-dev/noctalia/blob/8240b170dbbbf47b231170a795b24ae9ac7923f6/src/shell/lockscreen/lock_screen.cpp#L928-L937) from a configured path. the desktop layer is hidden when locked. the optional [lock widget](../plugin/lock.luau) starts a separate [renderer](../engine/lock.h) behind the clock. both processes read a monotonic timestamp and the accumulated motion and particle phases from the second line of `scene`. on api 40 the lock widget uses the same pixel stream as the native desktop. on api 25 the renderer alternates two in-memory bmp paths under `/proc/<pid>/fd`, replacing each descriptor only after the new frame is complete. in this older mode the rise starts once the shell opens the first image or after 250 ms. on exit the widget writes its last relative height to `return` so the desktop can resume even if the compositor withheld frame callbacks. the widget has no input handlers.

the [slide](../engine/render.h) uses five keyframes with shared velocities, following the [after effects speed graph](https://helpx.adobe.com/after-effects/desktop/animate-in-after-effects/speed-between-keyframes/speed.html) approach. both directions ease into a longer stop. since the figure only translates vertically, the renderer samples the path over 10 ms and filters each column once before drawing seasonal particles. this avoids rendering the whole scene for each exposure sample. the api 25 lock renderer waits up to 50 ms for each subsequent frame to open during the rise so a slow shell can keep up.

the [optional include](../README.md#smooth-lock-and-unlock) disables noctalia's screenshot transitions while the wallpaper runs. the primary output supplies a private bmp in `$XDG_RUNTIME_DIR` for the initial lock background. it contains only the rendered scene. the plugin clears the include and removes the file when switched off.

## images and storage

a node.js process reads and sorts directories outside [noctalia's callback time budget](https://github.com/noctalia-dev/noctalia/blob/8240b170dbbbf47b231170a795b24ae9ac7923f6/src/scripting/script_runtime.cpp#L42). the panel gets 12 entries per grid page or 80 per list page. up to two ffmpeg processes generate thumbnails at a time. the cache lives under `$XDG_CACHE_HOME/asciispace/thumbs`, normally `~/.cache/asciispace/thumbs`.

at import, [ffmpeg](https://ffmpeg.org/ffmpeg-scaler.html) resizes the source with lanczos into a binary rgb ppm up to 1280 × 720, at most 2700 kibibytes plus its header. the original file stays in place. the renderer uses brightness for glyph density and samples rgb inside each glyph. changing the palette leaves the saved rgb data intact. older grayscale pgm files and 320 × 120 maps still load. import the original again to recover its colors.

[picture.h](../engine/picture.h) computes [fit and crop geometry](https://www.w3.org/TR/css-images-3/#cover-contain) per output before sampling the character grid. keeping the full map lets the desktop, lock screen and preview use different dimensions without rerunning ffmpeg. stretch uses separate axis scales. only visible columns need sampling tables. the fields after motion speed for images are mode (1 fit, 2 crop, 3 stretch), horizontal and vertical alignment in percent and an optional color flag (1 source, 0 palette). older images default to centered fit at their saved scale and keep their palette.

noctalia's plugin data directory holds `session.json`, `palettes.json`, `templates.json`, the current `image.gray` and individual copies for saved image templates. a legacy favorite becomes **my scene**. older scenes default to silver snow, 100% glow and disabled shape animation. their previous speed initializes both clocks.

the [layer-shell xml](../engine/wlr-layer-shell-unstable-v1.xml) comes from [noctalia's protocol sources](https://github.com/noctalia-dev/noctalia/blob/8240b170dbbbf47b231170a795b24ae9ac7923f6/protocols/wlr-layer-shell-unstable-v1.xml). the original permission notice is included in that file.

## layer-shell protocol notice

Copyright © 2017 Drew DeVault

Permission to use, copy, modify, distribute, and sell this
software and its documentation for any purpose is hereby granted
without fee, provided that the above copyright notice appear in
all copies and that both that copyright notice and this permission
notice appear in supporting documentation, and that the name of
the copyright holders not be used in advertising or publicity
pertaining to distribution of the software without specific,
written prior permission.  The copyright holders make no
representations about the suitability of this software for any
purpose.  It is provided "as is" without express or implied
warranty.

THE COPYRIGHT HOLDERS DISCLAIM ALL WARRANTIES WITH REGARD TO THIS
SOFTWARE, INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND
FITNESS, IN NO EVENT SHALL THE COPYRIGHT HOLDERS BE LIABLE FOR ANY
SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN
AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF
THIS SOFTWARE.

## standalone app

[controller.mjs](../desktop/controller.mjs) and [scenes.mjs](../desktop/scenes.mjs) let the cli and studio share validated scene settings and templates. the desktop process observes atomic changes to its own scene file, so an edit doesn't restart the renderer. the plugin keeps its own data and uses the same scene protocol. use one wallpaper controller at a time.

[qt 6 widgets](https://doc.qt.io/qt-6/qtwidgets-index.html) provides a native window, color and file dialogs, keyboard navigation and a preview. both qt and [gtk](https://docs.gtk.org/gtk4/getting_started.html) support a native linux interface. qt lets this project use its existing c++ toolchain, qt's json support and the same toolkit used by plasma. the standalone window links qt widgets, gui and core. there is no embedded web view or network service.

the [studio theme](../desktop/native/widgets.h) follows the [noctalia panel](../plugin/panel.luau) at 90% scale. [qt style sheets](https://doc.qt.io/qt-6/stylesheet-examples.html) keep the black surface and white selections independent of the desktop theme. [font selection](https://doc.qt.io/qt-6/qfontdatabase.html) prefers jetbrains mono and falls back to the system monospace font. the app needs no noctalia files or extra theme packages. in tall windows the preview spans both columns above the controls.

the launcher starts the [native studio](../desktop/native/main.cpp), which uses [qprocess](https://doc.qt.io/qt-6/qprocess.html) to run [studio.mjs](../desktop/studio.mjs) over private pipes. each request is one json line. replies start with two big-endian unsigned 32-bit sizes, followed by json and an optional image. only one preview is in flight at a time. scene edits are coalesced and written before a library action or close. the preview uses an 800 × 450 bmp sampled from a 1080p frame. the existing png encoder renders full-size exports. [qsavefile](https://doc.qt.io/qt-6/qsavefile.html) replaces the destination only after a successful write.

direct output uses the existing wayland path on sway, niri and hyprland. gnome and plasma own their desktop surfaces. their adapters reuse the native renderer with a 20 fps cap and an atomic bmp under `$XDG_RUNTIME_DIR/asciispace`. this costs an extra copy but avoids a separate engine per shell or a network service for the desktop. [gnome](../integrations/gnome/extension.js) monitors the file, uploads bytes through [st.imagecontent](https://gnome.pages.gitlab.gnome.org/gnome-shell/st/method.ImageContent.set_bytes.html) and attaches actors to the shell's background group. this internal group can change across gnome releases. [plasma](../integrations/kde/contents/ui/main.qml) uses [wallpaperitem](https://github.com/KDE/plasma-workspace/blob/master/wallpapers/color/contents/ui/main.qml) and [qt quick image](https://doc.qt.io/qt-6/qml-qtquick-image.html#retainWhileLoading-prop). it periodically reloads the file while visible, including for a still scene.

the backend follows `XDG_CURRENT_DESKTOP`. for a custom session set `ASCIISPACE_BACKEND` to `wayland`, `kde` or `gnome` before launch. `ASCIISPACE_WIDTH` and `ASCIISPACE_HEIGHT` change the aspect ratio of the shared desktop frame, default 1920 × 1080. restart the renderer to change backends or dimensions. the area is capped at 1080p.

### tests

```sh
nix develop --command make -j3 check-desktop
nix develop --command make -j3 check-studio-ui
python3 tests/nested.py sway
python3 tests/nested.py niri
python3 tests/nested.py hyprland
python3 tests/nested.py gnome
python3 tests/nested.py kde
```

the qt test runs the real window with the offscreen platform, a temporary profile and an isolated wallpaper. add `STUDIO_SCREENSHOTS=out/qt` to the make command to inspect the controls and previews. the nested tests need sway, grim and the programs listed in [nested.py](../tests/nested.py). each starts private compositors with an empty home and checks actual desktop frames before, during and after a scene switch. for plasma, include the desktop and workspace share directories in XDG_DATA_DIRS and the desktop qml modules in QML_IMPORT_PATH when using split nix packages.

### noctalia community package

use the [thumbnail generator](https://assets.noctalia.dev/plugins/thumbnail-generator.html) and save a 960 × 540 webp in `out/community/thumbnail.webp`. run `integrations/noctalia/prepare.sh` to stage a single plugin in a fresh directory under build. the script prints the root path. the catalog version uses the external `asciispace-render` command for pixel streams, with no executable or standalone studio shipped inside the plugin. put that command on PATH, set `PLUGIN_DIR` to the staged asciispace directory and run the headless test. follow the [community validation instructions](https://github.com/noctalia-dev/community-plugins#manifest-validation) on the staged root before submission.

## Mac and Windows studio

Both [desktop apps](portable.md) use the Linux [Qt Widgets editor](../desktop/native/main.cpp). Reusing the widgets keeps keyboard controls, palettes, templates and dialogs in sync. [Qt 6.11](https://doc.qt.io/qt-6.11/supported-platforms.html) raises the minimum to macOS 13 and Windows 10 version 1809. The Linux controller expects Wayland, inotify and /proc. The [in-process controller](../desktop/portable/bridge.h) uses [QImageReader](https://doc.qt.io/qt-6/qimagereader.html) and the [Qt Image Formats](https://doc.qt.io/qt-6/qtimageformats-index.html) WebP plugin to avoid shipping Node.js and FFmpeg. The [library](../desktop/portable/library.h) stores the session in a single atomic JSON file and shares immutable RGB images between templates.

Node generates both the menu and the [studio catalog](../desktop/portable/models.mjs) from [scenes.mjs](../desktop/scenes.mjs). The portable test compares the C++ encoder with the original JS encoder at default and boundary values. [wall.c](../desktop/portable/wall.c) keeps one clock, frame cache and animal per display on the UI thread. A single worker handles preview and export in [frame.c](../desktop/portable/frame.c). Each translation unit owns separate renderer globals. The worker takes an immutable snapshot of the picture and settings so it can render a 4K export while the desktop keeps moving.

The [AppKit version](../desktop/mac/main.m) uses the [desktop window levels](https://developer.apple.com/documentation/coregraphics/cgwindowlevelkey) with a click-through panel on every screen. This keeps the original wallpaper in place. The [Windows version](../desktop/windows/main.c) uses child windows in Explorer. [IDesktopWallpaper](https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-idesktopwallpaper) handles images and slideshows. To show live frames, the app checks for both known [Explorer arrangements](https://github.com/lively-community/lively/issues/2074) and retries if the shell rebuilds them. The hierarchy is undocumented and Windows updates can change it. Delegating the window to [Lively](https://github.com/lively-community/lively/wiki/Application-Wallpaper) would require a separate installation with application support. The native hosts let us ship one self-contained app per platform.

Use Node.js 22.2+ to generate resources. On Linux, run `nix develop --command make -j3 check-portable-studio check-studio-ui` to test both controllers with the same editor. The portable suite also covers the library, menu and per-display behavior. To capture the portable editor, add `PORTABLE_SCREENSHOTS=out/portable-studio`.

Run `bash packaging/portable.sh macos` on a Mac with current Xcode tools in a logged-in session, or `bash packaging/portable.sh windows` in Git Bash on Windows x64. Both need Node, curl, tar and 7z or 7zz. The [kit installer](../packaging/qt.sh) downloads and checks the Qt 6.11.3 SDK and the Windows compiler in a private build directory. Set `ASCIISPACE_QT_DOWNLOADS` to reuse verified archives. [macdeployqt](https://doc.qt.io/qt-6/macos-deployment.html) and [windeployqt](https://doc.qt.io/qt-6/windows-deployment.html) copy the shared libraries and plugins into each package. The package includes [Qt license notices](https://doc.qt.io/qt-6/licenses-used-in-qt.html), attribution and source links.

The [update dialog](../desktop/native/updates.h) uses [Qt Network](https://doc.qt.io/qt-6/qnetworkaccessmanager.html) to check the [latest stable GitHub release](https://docs.github.com/en/rest/releases/releases#get-the-latest-release) on request. It checks the tag against VERSION and offers only the exact asset for the current installation. The browser handles downloads and the OS handles installation. This keeps the app independent of a signing service and a second update feed.

For releases, run both packaging workflows on the same commit. The Windows job uses WiX 3 to package the tested directory, installs the MSI, runs the installed studio and uninstalls it. The Linux job repacks the tested archive with [deb.sh](../packaging/deb.sh) and checks the extracted package. Publish the DMG, MSI, DEB and Linux archive with their original filenames and checksums under the matching `vX.Y.Z` tag.

The installed app accepts `--smoke` to exercise the editor, photo import, templates, 4K export, desktop and window lifecycle in a temporary profile. It leaves login settings and existing profiles alone. The Windows test uses private windows to stand in for Explorer.

On the macOS 26 Intel runner, [a sample of the first launch](https://github.com/dr6m6/asciispace/actions/runs/52035989091/job/160894579557) showed the main thread waiting indefinitely for IconServices. [Qt 6.11.3's Cocoa plugin](https://github.com/qt/qtbase/blob/v6.11.3/src/plugins/platforms/cocoa/qcocoaintegration.mm) queries the generic application icon on first focus, even for an agent with a fixed bundle icon. On macOS 26 and later, `keepBundleIcon` disconnects that plugin's icon update. Recheck the platform keyboard's parent and the focus callback when updating Qt.

Both packages include the project icon. The 1024 px PNG and multi-size ICO in packaging are raster exports of asciispace.svg. The Windows test discovers the desktop and icon layers in two private window layouts, checks gesture targets and reads pixels back from GDI. A desktop session with real Explorer is still needed to check attachment. The Mac test checks the menu, animated panels, window levels and hit testing with a window covering part of the desktop. The build host can be Apple silicon or Intel. Use the Intel option in the workflow if arm64 runners are busy. A separate Intel runner mounts the universal disk image and runs the same checks from a copy of the bundled app. Neither test changes login settings. See the [hands-on checks](portable.md#what-to-check) before releasing.
