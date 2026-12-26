# performance notes

## hamster

run the gesture check on a private 1920 × 1080 sway output after building the plugin.

```sh
nix shell --inputs-from . nixpkgs#sway-unwrapped nixpkgs#grim --command python3 tests/hamster.py
```

one run on a 144 hz headless output with pixman, five seconds per row. cpu is the standalone renderer thread as a fraction of one core. these figures exclude the compositor, studio, gpu and test driver. fps counts submitted frames. results vary with the route and host.

| activity | fps | cpu |
|---|---:|---:|
| automatic run and pauses | 22.2 | 1.73% |
| following the pointer | 30.0 | 2.40% |
| right button held still | 12.0 | 0.92% |
| petting | 12.0 | 1.02% |
| small hamster with petals | 35.2 | 0.98% |
| full circle with the pointer | 59.5 | 4.91% |
| paused, no effects | 0 | 0.00% |

the first four cases use the golden coat at 100% scale, ultra detail and 30 fps, with shimmer and seasonal effects off. stops use up to 12 fps. the small case uses 27% scale, 200% motion speed, shimmer and 44 petals. the circle uses the golden coat at 100% scale with a 60 fps limit and a 230 px radius. the test checks that a single hold reaches two moving targets and that the hamster stays put during strokes.

## ocean

cpu time per frame in a standalone render at 1920 × 1080, ultra detail and 100% scale. each row averages 144 samples across a 12-second loop. the scene uses its original colors, 112% glow, 24 small fish and 135 plankton specks, with shimmer and seasonal particles off. these numbers exclude display and compositing.

| swimmer | ms per frame |
|---|---:|
| manta | 3.71 |
| whale shark | 4.29 |
| clownfish | 2.32 |
| blue tang | 2.73 |
| lionfish | 3.68 |

## desktop output in noctalia 5.8.0

run each mode separately after building the plugin.

```sh
for mode in direct native; do
  BACKEND="$mode" nix shell --inputs-from . nixpkgs#sway-unwrapped nixpkgs#grim --command dbus-run-session -- bash tests/headless.sh
done
```

luna at 1920 × 1080 with a 24 fps limit, five seconds per sample. cpu usage is a percentage of one core. the test checks that six captures differ and that disabling the plugin restores the previous background.

| output | noctalia | renderer | total |
|---|---:|---:|---:|
| direct wayland | 0.0 | 7.0 | 7.0 |
| noctalia pixel stream | 69.2 | 11.2 | 80.4 |

headless sway used pixman with software rendering. the totals exclude the compositor. hardware acceleration can change the cost of uploading and drawing the stream. this test measures neither delivered frame rate nor power use on niri.

## wallpaper renderer

build the plugin first, then run the benchmark on a headless 1920 × 1080 sway output.

```sh
nix shell --inputs-from . nixpkgs#sway-unwrapped --command python3 tests/bench.py
```

the default refresh rate is 144 hz. set `TEST_HZ` to change it or `SECONDS_PER_CASE` to change the six-second sample window. each case warms up for 0.8 seconds. the script counts submitted frames and reports cpu usage of the renderer thread as a percentage of one core, plus process rss in mebibytes. compositor and gpu costs are outside this measurement.

in a separate file browser check, a directory with 1,025 entries became selectable in roughly 0.1 seconds under headless sway. the fixture used hard links to a 1920 × 1080 png. this measures the first usable page. thumbnail decoding continued in the background. the old synchronous directory scan exceeded noctalia's 25 ms callback budget on the same fixture.

### jupiter

measure the direct wayland renderer with the panel closed. build the plugin first. the current renderer always uses the wide view. the older close-up measurements below are historical.

```sh
JUPITER=1 nix shell --inputs-from . nixpkgs#sway-unwrapped --command python3 tests/bench.py
```

these samples used an amd ryzen 5 7500f, headless sway with pixman at 1920 × 1080 and 144 hz, 0.8 seconds of warmup and six seconds per row. both builds used a monochrome close-up with moons, 121% glow and 65% motion speed. version 0.8.0 (`79feeea`) started at the system time and accelerated the orbits. version 0.9.0 uses wall time, with 220 stars unless disabled. to repeat the older run, replace `JUPITER=1` with `JUPITER=baseline RENDERER=/path/to/0.8.0/asciispace`.

| detail and scale | effect | limit | fps before → after | cpu before → after (% of one core) | rss before → after (mib) |
|---|---|---:|---:|---:|---:|
| ultra 51% | none | 120 | 120.1 → 1.0 | 43.61 → 0.39 | 19.14 → 19.25 |
| classic 100% | none | 24 | 24.0 → 1.0 | 11.55 → 0.47 | 19.15 → 19.27 |
| ultra 100% | none | 120 | 82.9 → 1.0 | 98.97 → 1.22 | 19.24 → 19.24 |
| ultra 51% | 44 flakes | 60 | 60.0 → 60.0 | 22.26 → 0.97 | 19.23 → 19.28 |
| ultra 51% | shimmer | 24 | 24.0 → 24.0 | 9.95 → 9.26 | 19.21 → 19.24 |
| ultra 51% | stars off | 120 | — → 1.0 | — → 0.36 | — → 19.26 |

most of the savings come from drawing the real-time system once per second. snow can reuse those pixels between updates. shimmer and breathing still redraw the globe at the configured rate. fps counts submissions. cpu and memory exclude noctalia, the compositor and gpu work. these short samples give an indication of cost on this machine. small differences can vary across runs.

### orbit speed

run the same benchmark with `JUPITER=speed` to compare rates. version 0.9.1 used the same 51% ultra close-up, a 120 fps limit and no secondary effects.

| speed | submitted fps | cpu (% of one core) | rss (mib) |
|---|---:|---:|---:|
| 1× | 1.0 | 0.37 | 19.24 |
| 60× | 4.0 | 1.52 | 19.17 |
| 300× | 16.0 | 5.89 | 19.20 |
| 1200× | 30.1 | 10.97 | 19.16 |
| 3600× | 30.0 | 11.05 | 19.20 |

### star effects

run `JUPITER=stars nix shell --inputs-from . nixpkgs#sway-unwrapped --command python3 tests/bench.py` after building the plugin. these six-second samples use the same headless sway setup as above. version 0.10.0 uses wide view, ultra at 38% scale, 1× orbit speed, 89% fx speed and a limit of 120 fps. moons are visible. breathing, planet shimmer and snow are off.

| effects | stars | submitted fps | cpu (% of one core) | rss (mib) |
|---|---:|---:|---:|---:|
| still | 276 | 1.0 | 0.10 | 19.19 |
| twinkle | 276 | 12.0 | 0.27 | 19.32 |
| drift | 276 | 30.0 | 0.50 | 19.26 |
| twinkle and drift | 276 | 30.0 | 0.52 | 19.33 |
| twinkle and drift | 600 | 30.0 | 0.78 | 19.47 |

each row includes the planet. the renderer reuses it between orbit updates. faster orbits and planet effects can make the globe itself the main cost. a separate six-second sample on the active desktop at 73% scale, 1200× orbit speed, 96% fx speed and 276 stars with both effects enabled measured 6.80% of one core and 19.37 mib for the renderer. these numbers exclude the compositor, gpu and shell.

### space

the seven new lighting effects were timed at 1920 × 1080 with fine detail, 103% scale, 112% glow, the original scene palettes and 112 static stars. each measurement averages two 288-frame cycles of cpu time in the renderer with no compositor or video encoding. each scene ran at 0%, 100%, 100%, then 0% strength. small differences can fall within run-to-run variation.

| scene | 0% (ms/frame) | 100% (ms/frame) |
|---|---:|---:|
| whirlpool | 4.39 | 4.44 |
| nursery | 4.46 | 4.47 |
| comet | 2.14 | 2.26 |
| binary | 3.02 | 3.15 |
| sombrero | 3.71 | 3.90 |
| pulsar | 2.59 | 2.60 |
| sun | 4.76 | 5.16 |

#### earlier desktop measurements

version 0.11.0, direct wayland output on a ryzen 5 7500f. each scene ran on headless sway at 1920 × 1080 and 144 hz with the panel closed. these six-second samples follow 0.8 seconds of warmup. settings were ultra detail, 100% scale, speed and glow, the whirlpool palette, and 220 stars with twinkle and drift. shimmer and seasonal particles were off. cpu and rss cover the renderer only. frame counts measure submissions to the compositor.

| scene | submitted fps | cpu (% of one core) | rss (mib) |
|---|---:|---:|---:|
| whirlpool | 24.0 | 14.50 | 19.45 |
| nursery | 24.0 | 13.94 | 19.48 |
| comet | 24.0 | 9.60 | 19.39 |
| binary | 24.0 | 9.88 | 19.43 |
| helix | 24.0 | 13.47 | 19.39 |
| sombrero | 24.0 | 12.42 | 19.35 |
| pulsar | 24.0 | 10.10 | 19.33 |
| sun | 24.0 | 17.87 | 19.39 |
| whirlpool, 12 fps limit | 12.0 | 7.52 | 19.43 |
| whirlpool, only stars moving | 24.0 | 0.23 | 19.51 |

for a lighter wallpaper, lower **motion → fps limit** or turn off **animate scene** and **shimmer**. in the last row the renderer reuses the galaxy and only updates the stars. run both sets after building the plugin.

```sh
SPACE=1 nix shell --inputs-from . nixpkgs#sway-unwrapped --command python3 tests/bench.py
SPACE=budget nix shell --inputs-from . nixpkgs#sway-unwrapped --command python3 tests/bench.py
```

## experimental video playback

the plugin imports still images. the following measurements come from a separate prototype that compared video playback approaches. they describe the original test machine and clips. the prototype, video files and external recordings are outside this repository.

### synthetic clip

the test used sway at 1920 × 1080 and 120 hz. [mpv](https://mpv.io/manual/stable/#options-hwdec) ran without audio or user configuration. the test confirmed the selected hardware or software decoder. to recreate the ten-second input, run the following after building the project.

```sh
ffmpeg -f lavfi -i testsrc2=size=1920x1080:rate=30:duration=10 -an -c:v libx264 -threads 4 -preset fast -crf 20 -pix_fmt yuv420p build/motion.mp4
```

| playback | fps | cpu (% of one core) | rss (mebibytes) |
|---|---:|---:|---:|
| mpv gpu, nvdec | 29.8 | 2.0 | 344 |
| mpv wlshm, software | 29.8 | 26.98 | 182 |
| 640 × 360 brightness maps, fine | 30 | 9.3 | 11 |
| 640 × 360 brightness maps, ultra | 30 | 12.5 | 11 |
| compressed 480 × 180 grid | 30 | 1.5 | 11.2 |
| same grid, alternate frames | 15 | 0.7 | 11.3 |

[ffmpeg](https://ffmpeg.org/ffmpeg-formats.html#rawvideo) reduced each frame to 480 × 180 using area sampling. each byte selected a brightness and glyph. the prototype compressed frames individually with zstd level 1 and used a table of 256 precomputed 4 × 6 cells. the resulting grid took 2,294,446 bytes compared with 10,094,138 bytes for h.264. this loses the original colors and fine edges inside cells. noisy or detailed clips may compress poorly.

samples from `/proc` covered all player threads for six seconds after a 1.3-second warmup. rss includes shared pages. extra effects were off. measurements excluded conversion, the compositor, video memory and power consumption.

### monochrome animation

the second experiment used all 450 frames of [monochrome abstract wallpaper](https://steamcommunity.com/sharedfiles/filedetails/?id=3383461588) by pennies at 30 fps. the author credits [gam-ol](https://pixabay.com/videos/ornament-wall-modern-monochrome-84206/). the test excluded the clock overlay and wallpaper engine itself.

the 3840 × 2160 source was 13.97 megabytes. a 1920 × 1080 copy encoded with lanczos, libx264, preset fast and crf 20 took 2.93 megabytes. that copy supplied the 640 × 360 fine brightness maps and the 480 × 180 grid. compressing each 256-level frame with zstd produced 21.76 megabytes, or 7.4 times the size of the 1080p video. playback at 15 fps skipped alternate frames in the same file.

the table averages two runs in opposite order on headless sway with gles2 at 1920 × 1080 and 120 hz. each run warmed up for 1.3 seconds and sampled for seven seconds. cpu columns show percentages of one core. rss covers the player process including shared pages.

| playback | fps | player cpu | sway cpu | total cpu | rss (mebibytes) |
|---|---:|---:|---:|---:|---:|
| mpv nvdec 1080p | 30.0 | 1.86 | 1.43 | 3.29 | 344 |
| mpv nvdec 4k | 29.9 | 2.00 | 1.43 | 3.43 | 458 |
| mpv wlshm 1080p | 29.8 | 26.98 | 9.35 | 36.33 | 183 |
| fine brightness maps | 30.0 | 9.14 | 9.93 | 19.07 | 11 |
| 256-level grid | 30.0 | 1.57 | 9.21 | 10.78 | 11 |
| 256-level grid | 15.0 | 0.86 | 4.79 | 5.65 | 11 |
| 12-level grid | 30.0 | 1.43 | 9.57 | 11.00 | 11 |

quantizing brightness to the midpoint of each of 12 bands preserved all 38,880,000 glyph choices with fewer shades. grid size fell to 2.58 megabytes. shared-memory presentation cost stayed similar.

nvdec had the lowest combined cpu usage on this setup. the grid used less player memory and outperformed software playback on both measures. sway's virtual backend reported no drm file descriptor for dma-buf feedback. mpv confirmed nvdec with zero dropped frames. results on niri need separate measurement. gpu utilization, vram and energy use were outside the test.
