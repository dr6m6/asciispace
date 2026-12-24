# Performance notes

## Wallpaper renderer

Build the plugin first, then run the benchmark on a headless 1920 × 1080 Sway output.

```sh
nix shell --inputs-from . nixpkgs#sway-unwrapped --command python3 tests/bench.py
```

The default refresh rate is 144 Hz. Set `TEST_HZ` to change it or `SECONDS_PER_CASE` to change the six-second sample window. Each case warms up for 0.8 seconds. The script counts submitted frames and reports CPU usage of the renderer thread as a percentage of one core, plus process RSS in MiB. Compositor and GPU costs are outside this measurement.

In a separate file browser check, a directory with 1,025 entries became selectable in roughly 0.1 seconds under headless Sway. The fixture used hard links to a 1920 × 1080 PNG. This measures the first usable page. Thumbnail decoding continued in the background. The old synchronous directory scan exceeded Noctalia's 25 ms callback budget on the same fixture.

## Experimental video playback

The plugin imports still images. The following measurements come from a separate prototype that compared video playback approaches. They describe the original test machine and clips. The prototype, video files and external recordings are outside this repository.

### Synthetic clip

The test used Sway at 1920 × 1080 and 120 Hz. [mpv](https://mpv.io/manual/stable/#options-hwdec) ran without audio or user configuration. The test confirmed the selected hardware or software decoder. To recreate the ten-second input, run the following after building the project.

```sh
ffmpeg -f lavfi -i testsrc2=size=1920x1080:rate=30:duration=10 -an -c:v libx264 -threads 4 -preset fast -crf 20 -pix_fmt yuv420p build/motion.mp4
```

| Playback | fps | CPU (% of one core) | RSS (MiB) |
|---|---:|---:|---:|
| mpv GPU, NVDEC | 29.8 | 2.0 | 344 |
| mpv wlshm, software | 29.8 | 26.98 | 182 |
| 640 × 360 brightness maps, Fine | 30 | 9.3 | 11 |
| 640 × 360 brightness maps, Ultra | 30 | 12.5 | 11 |
| Compressed 480 × 180 grid | 30 | 1.5 | 11.2 |
| Same grid, alternate frames | 15 | 0.7 | 11.3 |

[FFmpeg](https://ffmpeg.org/ffmpeg-formats.html#rawvideo) reduced each frame to 480 × 180 using area sampling. Each byte selected a brightness and glyph. The prototype compressed frames individually with zstd level 1 and used a table of 256 precomputed 4 × 6 cells. The resulting grid took 2,294,446 bytes compared with 10,094,138 bytes for H.264. This loses the original colors and fine edges inside cells. Noisy or detailed clips may compress poorly.

Samples from `/proc` covered all player threads for six seconds after a 1.3-second warmup. RSS includes shared pages. Extra effects were off. Measurements excluded conversion, the compositor, video memory and power consumption.

### Monochrome animation

The second experiment used all 450 frames of [Monochrome Abstract Wallpaper](https://steamcommunity.com/sharedfiles/filedetails/?id=3383461588) by pennies at 30 fps. The author credits [gam-ol](https://pixabay.com/videos/ornament-wall-modern-monochrome-84206/). The test excluded the clock overlay and Wallpaper Engine itself.

The 3840 × 2160 source was 13.97 MB. A 1920 × 1080 copy encoded with Lanczos, libx264, preset fast and CRF 20 took 2.93 MB. That copy supplied the 640 × 360 Fine brightness maps and the 480 × 180 grid. Compressing each 256-level frame with zstd produced 21.76 MB, or 7.4 times the size of the 1080p video. Playback at 15 fps skipped alternate frames in the same file.

The table averages two runs in opposite order on headless Sway with GLES2 at 1920 × 1080 and 120 Hz. Each run warmed up for 1.3 seconds and sampled for seven seconds. CPU columns show percentages of one core. RSS covers the player process including shared pages.

| Playback | fps | Player CPU | Sway CPU | Total CPU | RSS (MiB) |
|---|---:|---:|---:|---:|---:|
| mpv NVDEC 1080p | 30.0 | 1.86 | 1.43 | 3.29 | 344 |
| mpv NVDEC 4K | 29.9 | 2.00 | 1.43 | 3.43 | 458 |
| mpv wlshm 1080p | 29.8 | 26.98 | 9.35 | 36.33 | 183 |
| Fine brightness maps | 30.0 | 9.14 | 9.93 | 19.07 | 11 |
| 256-level grid | 30.0 | 1.57 | 9.21 | 10.78 | 11 |
| 256-level grid | 15.0 | 0.86 | 4.79 | 5.65 | 11 |
| 12-level grid | 30.0 | 1.43 | 9.57 | 11.00 | 11 |

Quantizing brightness to the midpoint of each of 12 bands preserved all 38,880,000 glyph choices with fewer shades. Grid size fell to 2.58 MB. Shared-memory presentation cost stayed similar.

NVDEC had the lowest combined CPU usage on this setup. The grid used less player memory and outperformed software playback on both measures. Sway's virtual backend reported no DRM file descriptor for DMA-BUF feedback. mpv confirmed NVDEC with zero dropped frames. Results on niri need separate measurement. GPU utilization, VRAM and energy use were outside the test.
