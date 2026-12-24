# Static wallpapers

Both command-line generators run with Node.js 22.2 or newer and its built-in modules. They write 16∶9 PNGs under `out/`. Running the same command again replaces the same files.

## ASCII shapes

```sh
node draw.mjs moth lilac 3 1 3840 384 85
node draw.mjs rift wine 6 1 3840 320 100
node draw.mjs nova ice 7 1 3840 320 88
node draw.mjs quill silver 6 1 3840 384 100
node draw.mjs lunar jade 5 1 3840 320 90
node draw.mjs thorn amber 6 1 3840 384 82
```

Each example produces a PNG and a matching text file under `out/ascii/`. View the text in a monospace font with wrapping off. Zoom out to see the silhouette. Use 100% zoom on the PNG to inspect individual characters, colors and glow.

Arguments are positional. Omit trailing arguments to use the defaults.

| Argument | Default | Values |
|---|---:|---|
| Shape | moth | moth, rift, nova (Star), quill, lunar (Moon), thorn |
| Palette | wine | wine, ice, jade, lilac, amber, silver |
| First seed | 1 | 0–4294967295 |
| Count | 1 | 1–100 consecutive seeds within range |
| Width | 3840 | 1280–7680 px, multiple of 16 |
| Columns | 384 | 160–640, multiple of 8, at least 3 px per character |
| Shape size | 100 | 40–100% |

Bézier curves define the shapes. The seed varies the tilt, bends, strands and glyphs. Changing the palette or output width preserves the text when the other settings stay the same.

## Halftone patterns

```sh
node make.mjs
node make.mjs veil 30 12 1600
node make.mjs veil 34
node make.mjs orbit 12 1 1600 4
```

The first command writes `out/veil-12-3840-4.png`. The next two generate a sheet's worth of candidates and render seed 34 at full resolution. The last command creates the source PNG for the Orbit example in the [gallery](../README.md#gallery).

| Argument | Default | Values |
|---|---:|---|
| Series | veil | veil, lace, orbit, wave |
| First seed | 12 | 0–4294967295 |
| Count | 1 | 1–100 consecutive seeds within range |
| Width | 3840 | 800–7680 px, multiple of 16 |
| Dot spacing | 4 | 2–12 in the 1600 × 900 reference grid |

Layers of curves form a surface. Noise distorts the surface, height differences determine the light, and two blurred copies supply the red halo. A diagonal grid turns the light into dots. Resizing preserves the composition and regenerates the fine grain. Small previews can show moiré.

Other seeds to try include Veil 12 and 17, Lace 13 and 14, Orbit 15 and 18, and Wave 13 and 14. The [PNG encoder](../png.mjs) uses [Node's zlib module](https://nodejs.org/api/zlib.html) for deflate and CRC32.
