// The plants and their reflections share one field of glyph intensities.
// Coordinates are independent of output size and the selected type size.
#include "nature-wind.h"
enum { NC = 384, NR = 144, CELLS = NC * NR };
static const double NX = NC / 960., NY = NR / 540., pi = 3.141592653589793, tau = 6.283185307179586;
static float plant[CELLS], grain_noise[CELLS];
static unsigned char pigment[CELLS];
static uint32_t plant_seed;
static double sprout(void) {
    plant_seed = plant_seed * 1664525u + 1013904223u;
    return plant_seed / 4294967296.;
}
// Taper each segment and keep the brightest fibre at a crossing.
static void taper(double ax, double ay, double bx, double by, double rad, double lum, int col, double end) {
    ax = project_x(ax);
    bx = project_x(bx);
    ay *= plant_zoom;
    by *= plant_zoom;
    rad *= plant_zoom;
    end *= plant_zoom;
    double dx = bx - ax, dy = by - ay, inv = 1 / (.0001 + dx * dx + dy * dy);
    double pad = fmax(rad, end) + 2.4;
    int x1 = fmax(0, ceil((fmin(ax, bx) - pad) * NX - .5)),
        x2 = fmin(NC - 1, floor((fmax(ax, bx) + pad) * NX - .5));
    int y1 = fmax(0, ceil((fmin(ay, by) - pad) * NY - .5)),
        y2 = fmin(NR - 1, floor((fmax(ay, by) + pad) * NY - .5));
    for(int j = y1; j <= y2; j++) {
        double y = (j + .5) / NY - ay;
        for(int i = x1, p = j * NC + x1; i <= x2; i++, p++) {
            double x = (i + .5) / NX - ax, t = fade((dx * x + dy * y) * inv);
            double u = x - dx * t, v = y - dy * t;
            double value = lum * fade((rad + (end - rad) * t + 2.35 - sqrt(u * u + v * v)) * .36);
            if(value > plant[p]) {
                plant[p] = value;
                pigment[p] = col;
            }
        }
    }
}
static void fibre(double x, double y, double u, double v, double r, double light, int col) {
    taper(x, y, u, v, r, light, col, r);
}
static void bud(double x, double y, double r, double light, int col) {
    fibre(x, y, x, y, r, light, col);
}
static void curve(double x0, double y0, double cx, double cy, double x1, double y1, double w, double k,
                  int col, double tip, int n) {
    double x = x0, y = y0;
    for(int i = 1; i <= n; i++) {
        double t = (double)i / n, s = 1 - t, xx = s * s * x0 + 2 * s * t * cx + t * t * x1,
               yy = s * s * y0 + 2 * s * t * cy + t * t * y1;
        taper(x, y, xx, yy, mix(w, tip, t - 1. / n), k, col, mix(w, tip, t));
        x = xx;
        y = yy;
    }
}
static void grass(double x, double y, double len, double lean, double k, int col, double bend) {
    double ox = x, oy = y, end = lean + wind(x) * len * bend;
    for(int j = 1; j <= 5; j++) {
        double t = j / 5., u = x + end * t * t, v = y - len * (t - .18 * sq(end / len) * t * t * t);
        fibre(ox, oy, u, v, 1.28 * (1 - t), k, col);
        ox = u;
        oy = v;
    }
}
static void tuft(double x, double y, double span, int n, double height, double lum, int col) {
    for(int i = 0; i < n; i++) {
        double t = sprout() * 2 - 1, q = 1 - t * t;
        double length = height * (.18 + .82 * sprout()) * (.28 + .72 * q);
        double base = y - 3 * sprout(), lean = length * (sprout() - .53 + t * .4);
        grass(x + t * span, base, length, lean, lum * (.37 + .63 * sprout()), col, .32);
    }
}
#include "nature-plants.h"

// Compress and refract the live glyphs below the shoreline. Sample adjacent
// rows together so fine twigs don't blink in and out as a ripple passes.
static void reflect_plants(double level, double amount) {
    int shore = round(level * NY), depth = NR - shore;
    memset(plant + shore * NC, 0, depth * NC * sizeof *plant);
    for(int j = shore; j < NR; j++) {
        int v = j - shore;
        double f = (v + .5) / depth;
        double a = sin(plant_time * 1.14 + v * .79) + .54 * sin(plant_time * 1.78 - v * 1.71);
        double b = cos(plant_time * .93 + v * 1.88);
        double attenuation = (.72 - .26 * f) * smooth((1 - f) * 3.65);
        for(int i = 1; i < NC - 1; i++) {
            int p = j * NC + i, u = i - NC / 2;
            double w = wind((i + .5) / NX);
            double wave = sin(u * .082 + v * .61 - plant_time * 1.09);
            double cross = cos(u * .163 + v * 1.43 + plant_time * .8);
            double dist = amount * (.24 + f * 2.39) * (1 + fabs(w) * .46);
            double dx = (a * .76 + wave * .72 + cross * .36) * dist + w * 4 * f;
            double dy = (b * .54 + wave * .42 + cross * .31) * dist;
            double row = shore - 1 - (v + .18) * shore / depth + dy, col = i + dx;
            int j0 = floor(row), i0 = floor(col);
            if(i0 < 0 || i0 + 1 >= NC || j0 < 1)
                continue;
            double value = 0, peak = 0;
            for(int y = j0 - 1; y < shore && y <= j0 + 2; y++) {
                double wt = fmax(0, 1 - fabs(y - row) * .49);
                int k = y * NC + i0;
                double l = plant[k] * (1 + i0 - col), r = plant[k + 1] * (col - i0);
                double light = wt * (l + r);
                value += light;
                if(light > peak) {
                    peak = light;
                    pigment[p] = pigment[l > r ? k : k + 1];
                }
            }
            double band = .81 + .18 * b + .17 * wave + .15 * cross;
            double fleck = grain_noise[p] > .925 - .13 * f ? .25 : .84 + grain_noise[p] * .31;
            plant[p] = (.47 * value + .14 * peak) * attenuation * band * fleck;
        }
    }
    plant_seed = 602;
    for(int n = 0; n < 115; n++) {
        double x = 171 + 601 * sprout(), u = (x - 476) / 311, q = sq(sprout()), p = sprout() * tau;
        double t = plant_time * (.67 + sprout() * .54) + p;
        double y = level + 1.6 + q * depth / NY * .84;
        double len = (3 + 21 * sprout()) * (.63 + .37 * cos(t));
        double shine = (.21 + .53 * sprout()) * (.77 + .23 * sin(t)) * (1 - .79 * q) * (1 - .65 * u * u);
        double start = x + sin(t) * 5 + wind(x) * 9;
        taper(start, y, start + len, y, .35, shine, 0, .12);
    }
}

#include "architecture.h"

struct firefly {
    double x, y, p, f, z;
};
static struct firefly flies[MAX_STARS];
static void flight_at(const struct firefly *bug, double t, double *x, double *y) {
    double p = bug->p, a = bug->f * t, push = air_at(bug->x, t);
    *x = bug->x + 32 * cos(.68 * a + p) + 13 * sin(1.46 * a + p) + 4 * cos(2.4 * a - p) +
         push * (10 + 11 * bug->z);
    *y = bug->y + 16 * sin(.88 * a + p) + 9 * cos(1.67 * a + 2 * p) + 4 * sin(2.6 * a + p) - fabs(push) * 5;
}
static void glint(uint32_t *dst, int w, int h, double x, double y, double rx, double ry, double intensity) {
    if(intensity <= 0)
        return;
    const unsigned char *color = scene.star_color;
    double ix = 1 / rx, iy = 1 / ry;
    for(int j = fmax(0, floor(y - ry)); j < h && j <= y + ry; j++) {
        double row = sq((j + .5 - y) * iy);
        int start = fmax(0, floor(x - rx));
        for(int i = start; i < w && i <= x + rx; i++) {
            double d = sq((i + .5 - x) * ix) + row;
            if(d >= 1)
                continue;
            double k = intensity * (1 - d) / (1 + 46 * d);
            uint32_t bg = dst[j * w + i];
            int r = bg >> 16, g = (bg >> 8) & 255, b = bg & 255;
            if(3 * r + 6 * g + b > 3 * color[0] + 6 * color[1] + color[2])
                dst[j * w + i] = blend(bg, color, (int)(fade(k) * 255));
            else
                dst[j * w + i] = rgb(r + color[0] * k, g + color[1] * k * .82, b + color[2] * k * .64);
        }
    }
}
// Like stars, the swarm fills the display independently of plant scale.
static void fireflies(uint32_t *dst, int w, int h, double plant_scale, double shore) {
    double scale = sqrt(w * h / (960. * 540.));
    double bottom = h * .5 - scene.lift + (shore - 270) * plant_scale;
    for(int i = 0; i < scene.fireflies; i++) {
        const struct firefly *bug = flies + i;
        double z = bug->z, p = bug->p, a = plant_time * bug->f;
        double u, v;
        flight_at(bug, plant_time, &u, &v);
        double x = (u / 960 - floor(u / 960)) * w, y = (v / 540 - floor(v / 540)) * h;
        // Let the bright parts of the drawing obscure passing lights.
        int col = floor(NC * .5 + (x - w * .5) * NX / plant_scale);
        int row = floor(NR * .5 + (y - h * .5 + scene.lift) * NY / plant_scale);
        double visible = 1;
        if((unsigned)col < NC && (unsigned)row < NR)
            visible = 1 - smooth((plant[row * NC + col] - .08) / .4);
        if(!visible)
            continue;
        double pulse = .14 + .86 * sq(.5 + .5 * sin(a * 2.35 + p * 3));
        double energy = visible * pulse * (.53 + .47 * z);
        double radius = (7 + z * 11) * (1 + .42 * pulse) * scale;
        if(energy > .19) {
            for(int j = 1; j <= 6; j++) {
                double tx, ty;
                flight_at(bug, plant_time - j * .062, &tx, &ty);
                double size = 1 + (1 - j * .12) * (1.55 + z) * scale;
                glint(dst, w, h, x + (tx - u) * w / 960, y + (ty - v) * h / 540, size, size,
                      energy * (1 - j / 7.));
            }
        }
        glint(dst, w, h, x, y, radius, radius, energy * scene.glow_level * .01);
        double step = fmax(.7, (.46 + z * .44) * scale);
        if(z > .48 && energy > .39) {
            double flap = sin(21 * plant_time + p);
            for(int s = -1; s <= 1; s += 2)
                for(int j = 1; j <= 3; j++)
                    glint(dst, w, h, x + s * (j + 2) * step, y - step * (2 + flap * j), 2, 2, .75 * energy);
        }
        unsigned ch = energy > .54 ? '*' : energy > .29 ? '+' : '.';
        for(int j = 0; j < 7; j++)
            for(int k = 0; k < 5; k++)
                if(font[ch][j] & (16 >> k))
                    glint(dst, w, h, x + (k - 2) * step, y + (j - 3) * step, step + 1.2, step + 1.2,
                          .36 * visible + 1.3 * energy);
        if(y < bottom && bottom < h) {
            double level = (bottom - y) / bottom, mirrored = bottom + level * (h - bottom);
            glint(dst, w, h, x + 4 * scale * sin(plant_time * 1.3 + p), mirrored, 6 * scale, 2 * scale,
                  .82 * energy * (1 - level));
            glint(dst, w, h, x + 5 * scale * cos(plant_time * 1.15 + p), mirrored + 3 * scale, 9 * scale,
                  1.5 * scale, .42 * energy * (1 - level));
        }
    }
}

// One summed area table for both the close glow and the broad halo.
static int lamps[NR + 1][NC + 1][3];
static double halo(int x, int y, int c, int radius) {
    int l = x < radius ? 0 : x - radius, r = x + radius < NC ? x + radius + 1 : NC;
    int a = y < radius ? 0 : y - radius, b = y + radius < NR ? y + radius + 1 : NR;
    return (lamps[b][r][c] - lamps[b][l][c] - lamps[a][r][c] + lamps[a][l][c]) / sq(2 * radius + 1);
}
static void typeset_grid(uint32_t *dst, int w, int h, double scale, double time, double hour) {
    static const char *ramp[] = {".,'", "::-,", "-:;+", "+/x*", "xo<V>", "YXVZK", "0AHNM", "WB8%#", "@#&$"};
    static const unsigned char detail[][3] = {
        {141, 251, 217}, {255, 215, 133}, {255, 192, 136}, {110, 144, 234}, {166, 123, 81}};
    static const unsigned char veins[] = {172, 230, 149};
    const unsigned char *colors[] = {scene.colors[0], scene.colors[1], scene.moon_color,
                                     hour >= 0 ? scene.star_color : detail[scene.shape - WILLOW], veins};
    if(!scene.custom_sky)
        for(int i = 1; i < 5; i++)
            colors[i] = scene.colors[0];
    int base[] = {scene.background >> 16, (scene.background >> 8) & 255, scene.background & 255};
    // Radial light behind the skyline follows the same sun as the windows.
    double sky[3] = {0};
    if(hour >= 0) {
        double sun = sin((hour - 6) * pi / 12), day = smooth((sun + .37) * 1.59), dusk = exp(-sq(sun * 3.1));
        sky[0] = 15 + 25 * day + 76 * dusk - base[0];
        sky[1] = 21 + 56 * day + 14 * dusk - base[1];
        sky[2] = 51 + 69 * day + 11 * dusk - base[2];
    }
    int light = base[0] * 3 + base[1] * 6 + base[2] > 1440;
    for(int i = 0; i < w * h; i++)
        dst[i] = scene.background;
    for(int j = 0, p = 0; j < NR; j++) {
        int sum[3] = {0};
        for(int i = 0; i < NC; i++, p++) {
            double v = plant[p] < .042 ? 0 : plant[p] * (.81 + grain_noise[p] * .39);
            if(scene.shimmer && v)
                v *= 1 + .18 * sin(time * (1.1 + grain_noise[p] * 1.2) + unit(p) * tau);
            plant[p] = v;
            if(!scene.glow_level)
                continue;
            double g = fmax(0, (fmin(255, 19 + v * 187) / 166 - .2) * .75);
            for(int c = 0; c < 3; c++) {
                const unsigned char *lamp = scene.custom_sky ? colors[pigment[p]] : scene.colors[1];
                sum[c] += (int)((lamp[c] - base[c]) * g);
                lamps[j + 1][i + 1][c] = lamps[j][i + 1][c] + sum[c];
            }
        }
    }
    int level = scene.detail - 1, cw = widths[level], ch = heights[level];
    double dx = NX / scale, dy = NY / scale;
    // Max coverage keeps thin stalks legible on a coarse glyph grid.
    for(int y = 0; y < h; y += ch) {
        double v = NR * .5 + (y - h * .5 + scene.lift) * dy;
        int j0 = fmax(0, floor(v)), j1 = fmin(NR, ceil(v + ch * dy));
        if(j0 >= j1)
            continue;
        int j = (j0 + j1) / 2;
        for(int x = 0; x < w; x += cw) {
            double u = NC * .5 + (x - w * .5) * dx;
            int i0 = fmax(0, floor(u)), i1 = fmin(NC, ceil(u + cw * dx));
            if(i0 >= i1)
                continue;
            int i = (i0 + i1) / 2, peak = j * NC + i;
            double sum = 0;
            for(int b = j0; b < j1; b++)
                for(int a = i0; a < i1; a++) {
                    int k = b * NC + a;
                    sum += plant[k];
                    if(plant[k] > plant[peak])
                        peak = k;
                }
            double value = .54 * plant[peak] + .46 * sum / ((i1 - i0) * (j1 - j0));
            int bg[3], fg[3];
            double haze = hour < 0 || light || !scene.custom_sky ? 0 : fmin(1,scene.glow_level * .01) * fade(1 - sqrt(sq(u / NX - 480) + sq(v / NY - 319)) / 384);
            for(int c = 0; c < 3; c++) {
                double g =
                    scene.glow_level
                        ? scene.glow_level * .01 *
                              (.42 * halo(i, j, c, 12) + .47 * halo(i, j, c, 2) + .28 * halo(i, j, c, 0))
                        : 0;
                bg[c] = byte(base[c] + haze * sky[c] + g);
                double ink = fmin(255, 19 + value * 187) / 166;
                fg[c] = light ? mix(bg[c], colors[pigment[peak]][c], fade(ink))
                              : bg[c] + colors[pigment[peak]][c] * ink;
            }
            uint32_t glow = rgb(bg[0], bg[1], bg[2]);
            if(glow != scene.background)
                for(int b = y; b < y + ch && b < h; b++)
                    for(int a = x; a < x + cw && a < w; a++)
                        dst[b * w + a] = glow;
            if(value < .042)
                continue;
            unsigned color = rgb(fg[0], fg[1], fg[2]), seed = hash(j * NC + i);
            if(level < 2) {
                const char *letters = ramp[(int)fmin(8, value * 7.7)];
                glyph(dst, w, h, x, y + 2 - level, 2 - level, letters[seed % strlen(letters)], color);
            } else {
                int index = glyph_index(fmin(255, value * 210), seed);
                const unsigned char *bits = level == 2 ? small[index] : tiny[index];
                int rows = level == 2 ? 5 : 4;
                for(int b = 0; b < rows && y + b < h; b++)
                    for(int a = 0; a < 3 && x + a < w; a++)
                        if(bits[b] & (4 >> a))
                            dst[(y + b) * w + x + a] = color;
            }
        }
    }
}
static void landscape_draw(uint32_t *dst, int w, int h, double time) {
    static int initialized;
    if(!initialized) {
        plant_seed = 38;
        for(int i = 0; i < CELLS; i++)
            grain_noise[i] = sprout();
        // A jittered low-discrepancy sequence covers all edges even with
        // small counts. Changing the count leaves existing paths intact.
        for(int i = 0; i < MAX_STARS; i++) {
            flies[i].x = 960 * fmod(.5 + i * .754877666 + .06 * sprout(), 1);
            flies[i].y = 540 * fmod(.5 + i * .569840296 + .06 * sprout(), 1);
            flies[i].p = sprout() * tau;
            flies[i].f = .5 + sprout();
            flies[i].z = sprout();
        }
        initialized = 1;
    }
    plant_time = scene.motion ? time : 0;
    memset(plant, 0, sizeof plant);
    memset(pigment, 0, sizeof pigment);
    double scale = fmin(w / 960., h / 540.) * scene.size * .01;
    if(is_architecture(scene.shape)) {
        double hour = scene.minutes / 60. + (scene.day_cycle ? fmod(plant_time, 90.) * 24 / 90 : 0);
        plant_seed = 256;
        plant_zoom = 1;
        memset(air, 0, sizeof air);
        architecture(scene.shape - LIGHTHOUSE, plant_time, hour, scene.birds, scene.controls[1], scene.controls[2]);
        typeset_grid(dst, w, h, scale, time, hour);
        if(scene.radius) blur_figure(dst, w, h, 0, 0, w, h);
        return;
    }
    breeze = scene.controls[0];
    update_wind();
    plant_seed = 52276;
    plant_zoom = scene.shape == WILLOW || scene.shape == SPRUCE_FOREST ? 1 : .86;
    double a = scene.controls[1], b = scene.controls[2], shore;
    switch(scene.shape) {
    case WILLOW:
        willow(a, b);
        shore = 390;
        break;
    case DANDELION:
        dandelion(a, b);
        shore = 401.25;
        break;
    case POPPIES:
        poppies(a, b);
        shore = 397.5;
        break;
    case SPRUCE_FOREST:
        forest(a, b);
        shore = 405;
        break;
    default:
        wheat(a, b);
        shore = 397.5;
        break;
    }
    plant_zoom = 1;
    reflect_plants(shore, scene.shape == SPRUCE_FOREST ? 1.08 : .94);
    typeset_grid(dst, w, h, scale, time, -1);
    fireflies(dst, w, h, scale, shore);
    if(scene.radius)
        blur_figure(dst, w, h, 0, 0, w, h);
}
