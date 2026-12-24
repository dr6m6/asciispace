# Development

Run commands from the repository root. The [Nix shell](../flake.nix) supplies the compiler, Wayland headers and protocols, scanner, Make, pkg-config and Node.js. The full checks also need Noctalia, FFmpeg, Python 3, fonts and dbus-run-session on the host.

```sh
node --test
nix develop --command make -j3 check
nix shell --inputs-from . nixpkgs#sway-unwrapped nixpkgs#grim --command dbus-run-session -- bash tests/headless.sh
```

The Make target builds the plugin, runs Node tests and Noctalia's linter, and checks the renderer, image sampling and motion. The headless script starts an isolated 1920 × 1080 Sway session. It clicks the bar widget, imports images, drags sliders, saves and removes templates, tests palette preferences, then checks that the system wallpaper returns. Find the temporary home and screenshots via `build/last`.

Outside Nix, pass `WAYLAND_PROTOCOLS="$(pkg-config --variable=pkgdatadir wayland-protocols)"` to Make and supply Sway and grim yourself.

## Renderer

The [Noctalia plugin](../plugin) uses Luau for the studio, service, bar widget and Control Center shortcut. The service hides Noctalia's wallpaper only after the C renderer reports that it has submitted a frame. It restores the system wallpaper on exit and watches for path changes while running.

[The renderer](../engine/main.c) creates a background layer-shell surface per display with an empty input region. Each output uses up to two shared XRGB buffers at four bytes per pixel. The total area per buffer is capped at 1920 × 1080 pixels. The compositor scales the result on larger displays. Wayland frame callbacks and the configured frame limit govern redraws. A still scene sleeps until the scene file changes. With snow as the only moving layer, each buffer restores just the pixels under the last flakes.

[The asset builder](../engine/assets.mjs) generates glyphs and six text grids at build time. [Shape motion](../engine/motion.h) maps each destination cell back to the original grid, interpolates the light levels and takes the character from the strongest contributor. The two animation clocks keep their phase across speed edits. The renderer reads new settings via atomic file replacement and inotify.

The studio uses [Noctalia's declarative UI](https://docs.noctalia.dev/noctalia/v5.2.0/plugins/development/declarative-ui/). Its preview renders at the desktop grid density, then averages pixels for Fit or samples the center for 100%. The panel reads local BMP frames from the Wayland runtime directory and drops superseded slider positions while a frame is in flight.

## Images and storage

A Node.js process reads and sorts directories outside [Noctalia's callback time budget](https://github.com/noctalia-dev/noctalia/blob/8240b170dbbbf47b231170a795b24ae9ac7923f6/src/scripting/script_runtime.cpp#L42). The panel gets 12 entries per grid page or 80 per list page. Up to two FFmpeg processes generate thumbnails at a time. The cache lives under `$XDG_CACHE_HOME/asciispace/thumbs`, normally `~/.cache/asciispace/thumbs`.

At import, [FFmpeg](https://ffmpeg.org/ffmpeg-scaler.html) resizes the source with Lanczos into a grayscale PGM up to 1280 × 720, at most 900 KiB plus its header. The original file stays in place. The renderer samples the brightness map both across each cell and inside the glyph. The old 320 × 120 maps still load. Import the original again to recover fine detail.

Noctalia's plugin data directory holds `session.json`, `palettes.json`, `templates.json`, the current `image.gray` and individual copies for saved image templates. A legacy favorite becomes **My scene**. Older scenes default to silver snow, 100% glow and disabled shape animation. Their previous speed initializes both clocks.

The [layer-shell XML](../engine/wlr-layer-shell-unstable-v1.xml) comes from [Noctalia's protocol sources](https://github.com/noctalia-dev/noctalia/blob/8240b170dbbbf47b231170a795b24ae9ac7923f6/protocols/wlr-layer-shell-unstable-v1.xml). The original permission notice is included in that file.

## Layer-shell protocol notice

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
