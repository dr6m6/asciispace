# asciispace

Live ASCII wallpapers for [Noctalia](https://github.com/noctalia-dev/noctalia) on Wayland. Animate a moth, a crescent moon or four other built-in shapes. You can also turn a local image into a field of characters and adjust the glow, contrast and snowfall while you watch.

![A lilac moth drawn with ASCII characters and falling snow on a dark background](docs/screenshots/moth.png)

[Installation](#installation) · [Studio](#studio) · [Gallery](#gallery) · [Static exports](docs/generators.md) · [Development](docs/development.md)

## Installation

Tested with **Noctalia 5.2.1** (plugin API 25) on niri and headless Sway. The renderer needs Linux and a Wayland compositor with layer-shell and viewporter support. All displays share one scene.

Keep **Node.js 22.2+** and **FFmpeg** on Noctalia's PATH for the file browser and image imports. The build uses Node.js to generate glyph tables. No npm packages are required.

### Build

```sh
git clone https://github.com/dr6m6/asciispace.git
cd asciispace
```

With Nix on x86-64 Linux, use the included development shell.

```sh
nix develop --command make -j3
```

On other Linux setups, install a C compiler with GNU C11 support, GNU Make, pkg-config, Wayland client development files, wayland-scanner and wayland-protocols. Then run the following command.

```sh
make -j3 WAYLAND_PROTOCOLS="$(pkg-config --variable=pkgdatadir wayland-protocols)"
```

### Enable the plugin

Run these commands from the repository root in your Noctalia session. The link points to the built plugin, so keep the checkout in place. If you already have an installation at that path, follow [Updating](#updating).

```sh
plugins="${XDG_DATA_HOME:-$HOME/.local/share}/noctalia/plugins"
mkdir -p "$plugins"
ln -sT "$PWD/plugin" "$plugins/asciispace"
noctalia msg config-reload
noctalia msg plugins enable dr6m6/asciispace
```

Once **asciispace** shows as enabled in Noctalia, open the studio and turn on the switch in the upper right.

```sh
noctalia msg panel-open dr6m6/asciispace:studio
```

For quick access, open **Settings → Bar → Widget List → Add Widget**, leave **Named Widget** off and choose **asciispace**. Left-click the sparkle icon to open the studio. Right-click it to toggle the wallpaper. A Control Center shortcut is available too.

## Studio

The preview works even when the desktop wallpaper is off. **Fit** shows the full composition. **100%** shows the center of the render grid so you can inspect individual characters. The preview runs at up to 10 fps between edits and has its own animation clock.

| Motion | Palettes |
|:---:|:---:|
| ![The Motion tab with Flap wings enabled and Speed at 1%](docs/screenshots/motion.png) | ![Three monochrome palettes and two color palettes with swatches](docs/screenshots/palettes.png) |

**Try the moth above.** Select **Dusk** from Quick templates, set Scale to 94% and Glow level to 135%. In **Motion**, turn on Flap wings and Shimmer, turn off Breathe, and set Speed to 1%. Set the frame limit to 24 fps. Under **Snow**, set Amount to 72 and Fall speed to 15%.

- **Image** lets you change text, glow and background colors with RGB sliders, a hex value or the system picker. Glow ranges from 0% to 200%. For imported images, **Invert image** reverses brightness while keeping the palette and snow colors.
- **Motion** sets the speed of the shape, breathing and shimmer from **1% to 200%** in steps of one percentage point. At 1%, a minute advances the animation by 0.6 seconds. The 5–120 fps limit controls how often the renderer draws the scene.
- **Snow** has its own switch, color, flake count and **1–200%** fall speed. To freeze the scene, turn off snow, shape motion, breathing and shimmer.
- **Palettes** saves just the three image colors. Star a palette to reuse it for new imports and shapes. For grayscale, try Mono, Graphite or Paper. You can delete any palette and restore the defaults later.
- **Templates** saves the entire scene, including the brightness map for an imported image. The first three templates appear below the preview.

### Use a picture

Choose **Use wallpaper** to import Noctalia's current static wallpaper, or **Choose image** to browse PNG, JPEG and WebP files. Paste a file or directory path and press Enter. The browser accepts relative paths, absolute paths, `~/` and local `file://` URLs. It offers back and forward navigation, mounted drives, GTK bookmarks, hidden files and a list view that skips thumbnails.

Images start at 100%, fitted to the screen. Scale ranges from 25% to 200% for pictures and 25% to 100% for shapes. Zooming in crops around the center. Turn off Breathe to hold the scale steady.

| Detail | Cell size | Grid for a 16∶9 picture at 1920 × 1080 and 100% |
|---|---:|---:|
| Coarse | 12 × 18 px | 160 × 60 |
| Classic | 6 × 9 px | 320 × 120 |
| Fine (default) | 4 × 6 px | 480 × 180 |
| Ultra | 3 × 4 px | 640 × 270 |

## Gallery

These are cropped screenshots from a Wayland session. Open an image at full size to see the glyphs. The Orbit example uses a PNG from the [bundled generator](docs/generators.md).

| Rift · splitting seam | Moon · drifting crescent | Quill · bending feather |
|:---:|:---:|:---:|
| ![Crimson Rift](docs/screenshots/rift.png) | ![Blue Moon and a small star](docs/screenshots/moon.png) | ![Monochrome Quill](docs/screenshots/quill.png) |
| **Star · rotation** | **Thorn · unfolding spikes** | **Orbit · image import** |
| ![Amber Star](docs/screenshots/star.png) | ![Green Thorn](docs/screenshots/thorn.png) | ![Fine ASCII detail on a violet ring](docs/screenshots/orbit.png) |

## Updating

Turn off the wallpaper, pull the changes and rebuild from the repository root. Use the same build command as for installation.

```sh
noctalia msg plugin dr6m6/asciispace:engine all off
git pull --ff-only
nix develop --command make -j3
noctalia msg plugins disable dr6m6/asciispace
noctalia msg plugins enable dr6m6/asciispace
```

Re-enabling the plugin also refreshes the panel dimensions. This fixes clipped controls after an update if Noctalia has retained the old window size. Turn the wallpaper back on from the studio or run `noctalia msg plugin dr6m6/asciispace:engine all on`.

Turning the switch off restores the system wallpaper. Changing the wallpaper path in Noctalia also stops the renderer, usually within 1.2 seconds. Choosing the same path again leaves it running.

In [niri's overview](https://github.com/niri-wm/niri/wiki/Overview), the compositor scales the background along with the workspace. Small glyphs can blend together and look lighter or darker. The scene itself stays the same.

## Development

See [build checks and renderer internals](docs/development.md), [performance experiments](docs/benchmarks.md) and [standalone PNG and text exports](docs/generators.md). The [layer-shell protocol](engine/wlr-layer-shell-unstable-v1.xml) includes its original copyright and permission notice.
