# static wallpapers

both command-line generators run with node.js 22.2 or newer and its built-in modules. they write 16∶9 png files under `out/`. running the same command again replaces the same files.

## ascii shapes

the generator exports still images. here are five of the same shapes in the [live studio](../README.md#standalone-studio), plus an imported orbit pattern.

| rift | moon | quill |
|:---:|:---:|:---:|
| ![a crimson shape splitting along a moving seam](demos/rift.gif) | ![a blue crescent and a small star rocking together](demos/moon.gif) | ![a silver feather bending from tip to stem](demos/quill.gif) |
| **star** | **thorn** | **orbit** |
| ![an amber star spinning around its center](demos/star.gif) | ![green thorns unfolding one after another](demos/thorn.gif) | ![a violet ring gently expanding and contracting](demos/orbit.gif) |

```sh
node draw.mjs moth lilac 3 1 3840 384 85
node draw.mjs rift wine 6 1 3840 320 100
node draw.mjs nova ice 7 1 3840 320 88
node draw.mjs quill silver 6 1 3840 384 100
node draw.mjs lunar jade 5 1 3840 320 90
node draw.mjs thorn amber 6 1 3840 384 82
```

each example produces a png and a matching text file under `out/ascii/`. view the text in a monospace font with wrapping off. zoom out to see the silhouette. use 100% zoom on the png to inspect individual characters, colors and glow.

arguments are positional. omit trailing arguments to use the defaults.

| argument | default | values |
|---|---:|---|
| shape | moth | moth, rift, nova (star), quill, lunar (moon), thorn |
| palette | wine | wine, ice, jade, lilac, amber, silver |
| first seed | 1 | 0–4294967295 |
| count | 1 | 1–100 consecutive seeds within range |
| width | 3840 | 1280–7680 px, multiple of 16 |
| columns | 384 | 160–640, multiple of 8, at least 3 px per character |
| shape size | 100 | 40–100% |

bézier curves define the shapes. the seed varies the tilt, bends, strands and glyphs. changing the palette or output width preserves the text when the other settings stay the same.

## halftone patterns

```sh
node make.mjs
node make.mjs veil 30 12 1600
node make.mjs veil 34
node make.mjs orbit 12 1 1600 4
```

the first command writes `out/veil-12-3840-4.png`. the next two generate a sheet's worth of candidates and render seed 34 at full resolution. the last command creates the source png for the orbit example above. import it in the studio and set scale to 60%.

| argument | default | values |
|---|---:|---|
| series | veil | veil, lace, orbit, wave |
| first seed | 12 | 0–4294967295 |
| count | 1 | 1–100 consecutive seeds within range |
| width | 3840 | 800–7680 px, multiple of 16 |
| dot spacing | 4 | 2–12 in the 1600 × 900 reference grid |

layers of curves form a surface. noise distorts the surface, height differences determine the light, and two blurred copies supply the red halo. a diagonal grid turns the light into dots. resizing preserves the composition and regenerates the fine grain. small previews can show moiré.

other seeds to try include veil 12 and 17, lace 13 and 14, orbit 15 and 18, and wave 13 and 14. the [png encoder](../png.mjs) uses [node's zlib module](https://nodejs.org/api/zlib.html) for deflate and crc32.
