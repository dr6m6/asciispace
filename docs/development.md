# development

run commands from the repository root. the [nix shell](../flake.nix) supplies the compiler, wayland headers and protocols, scanner, make, pkg-config and node.js. the full checks also need noctalia, ffmpeg, python 3, fonts and dbus-run-session on the host.

```sh
node --test
nix develop --command make -j3 check
nix shell --inputs-from . nixpkgs#sway-unwrapped nixpkgs#grim --command dbus-run-session -- bash tests/headless.sh
```

the make target builds the plugin, runs node tests and noctalia's linter, and checks the renderer, image sampling and motion. the headless script starts an isolated 1920 × 1080 sway session. it clicks the bar widget, imports images, drags sliders, saves and removes templates, tests palette preferences, then checks that the system wallpaper returns. find the temporary home and screenshots via `build/last`.

set `TEST_NATIVE=1` for the same suite on the noctalia layer. for the api 25 build, run `make legacy` and set `PLUGIN_DIR="$PWD/build/legacy"` on the older host.

the last headless check locks the private sway session, checks that a stale scene stays hidden, compares frames away from the clock, then switches the plugin off and checks that the original background returns. it never submits a password.

outside nix, pass `WAYLAND_PROTOCOLS="$(pkg-config --variable=pkgdatadir wayland-protocols)"` to make and supply sway and grim yourself.

## renderer

the [noctalia plugin](../plugin) uses luau for the studio, service, bar widget and control center shortcut. the service watches for wallpaper path changes while running. both modes leave noctalia's wallpaper underneath the scene so disabling the plugin reveals it immediately.

the [native desktop entry](../plugin/desktop.luau) uses a [background layer](https://docs.noctalia.dev/noctalia/v5.8.0/plugins/development/manifest/#layer-entries) per output. the layer declaration requires api 36. [pixel streams](https://docs.noctalia.dev/noctalia/v5.8.0/plugins/development/declarative-ui/#pixel-streams) bring the minimum to 40. [the producer](../engine/stream.h) sends a shared rgba buffer over a private unix socket and waits for a new request before overwriting it. static scenes wait for edits or a new connection. resizing an output restarts the layers.

in direct mode [the renderer](../engine/main.c) creates a background layer-shell surface per display. the input region stays empty except for interactive pets. each output uses up to two shared xrgb buffers at four bytes per pixel. the total area per buffer is capped at 1920 × 1080 pixels. the compositor scales the result on larger displays. wayland frame callbacks and the configured frame limit govern redraws. a still scene sleeps until the scene file changes. between backdrop updates each buffer saves and restores just the pixels under moving stars and seasonal particles. restoring patches in reverse order handles overlaps.

[the asset builder](../engine/assets.mjs) generates glyphs and six text grids at build time. [shape motion](../engine/motion.h) maps each destination cell back to the original grid, interpolates the light levels and takes the character from the strongest contributor. the [first five live scenes](../engine/scenery.h) and [the other three live scenes and five nature scenes](../engine/collection.h) generate the same four channels at runtime, leaving slot 6 (zero-based) for imported pictures. this keeps occlusion and changing lighting in the renderer without shipping frame sequences. luna uses a small procedural albedo map wrapped around a sphere, inspired by the [nasa cgi moon kit](https://svs.gsfc.nasa.gov/4720/). the craters are fictional. no external maps are required.

the two animation clocks keep their phase across speed edits. the fourth field selects a particle type. 0 and 1 retain snow for older settings, 2 selects petals, 3 dandelion seeds and 4 autumn leaves. the particle layer shares one clock and one count across seasons. the renderer reads new settings via atomic file replacement and inotify.

### space

[space.h](../engine/space.h) projects the eight stylized scenes on a bounded grid. the renderer interpolates intensity and accent color on the selected text grid, then adds grain per glyph. this keeps most trigonometry independent of character density. all scenes use the existing glyphs, cached overlays, settings transport and effects clock. no video assets or extra runtime packages are required.

the designs draw on the geometry of [spiral and edge-on galaxies](https://science.nasa.gov/universe/galaxies/types/) and [comet tails](https://science.nasa.gov/solar-system/comets/facts/). these animations loop in 12 seconds at 100% speed. the astronomical position calculations below are specific to jupiter. the other eight reuse the five sky fields with an accent instead of the moon color, then append the three controls in the order defined in [scenes.luau](../plugin/scenes.luau).

all eight projections accept a lighting percentage after the three controls. the studio stores a separate value per scene and sends only the active one. zero or an absent field in the renderer input retains the original lighting. the effects use the existing projection grid and motion phase, so the renderer can still cache a stationary scene while the stars move.

### ocean

[reef.h](../engine/reef.h) renders the five top-down swimmers on the same glyph grid as the pets. the manta retains its id. short legacy renderer inputs still use the original projection. the eight fields after motion speed carry the small fish count, swim range, plankton count, accent, water life color and three species controls. wing contours are sampled once per half-unit along each wing and interpolated across the glyphs. the two schools and plankton share the 12-second swim clock. the studio follows the lead swimmer in crop mode.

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

at import, [ffmpeg](https://ffmpeg.org/ffmpeg-scaler.html) resizes the source with lanczos into a grayscale pgm up to 1280 × 720, at most 900 kibibytes plus its header. the original file stays in place. the renderer samples the brightness map both across each cell and inside the glyph. the old 320 × 120 maps still load. import the original again to recover fine detail.

[picture.h](../engine/picture.h) computes [fit and crop geometry](https://www.w3.org/TR/css-images-3/#cover-contain) per output before sampling the character grid. keeping the full map lets the desktop, lock screen and preview use different dimensions without rerunning ffmpeg. stretch uses separate axis scales. only visible columns need sampling tables. the optional three fields after motion speed for images are mode (1 fit, 2 crop, 3 stretch) and horizontal and vertical alignment in percent. older images default to centered fit at their saved scale.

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
