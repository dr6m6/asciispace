// The foreground is drawn back to front on the same glyph grid as the plants.
static void masonry(double x, double y, double w, double h, double l, int col) {
    for(int j = fmax(0, round(y * NY)); j < fmin(NR, round((y + h) * NY)); j++)
        for(int i = fmax(0, round(x * NX)); i < fmin(NC, round((x + w) * NX)); i++) {
            int p = j * NC + i;
            plant[p] = l * (.86 + .25 * grain_noise[p]);
            pigment[p] = col;
        }
}
static void skyline_light(double t, double hour, double day, double dusk, int id) {
    double a = (hour - 6) * pi / 12;
    for(int i = 0; i < 2; i++) {
        double b = a + i * pi, x = 480 + (id == 0 ? -1 : 1) * 245 * cos(b),
               y = 375 - 273 * sqrt(fade(sin(b)));
        double rad = (i ? 52 : 58) + (id == 1 ? 21 : 0);
        if(sin(b) < -.2)
            continue;
        y += fmax(0, -sin(b)) * 470;
        for(int row = 0; row < 108; row++)
            for(int col = 0; col < NC; col++) {
                double u = ((col + .5) / NX - x) / rad, v = ((row + .5) / NY - y) / rad,
                       d = sqrt(u * u + v * v);
                if(d > 3.1)
                    continue;
                int p = row * NC + col;
                double l = .28 * exp(-d * d * .78),
                       disk = smooth((1 - d) * 16) * (.74 + .23 * grain_noise[p]);
                if(i && id == 0)
                    disk *= 1 - .96 * smooth((1 - sq(u + .47) - sq(v + .36)) * 8);
                else if(i)
                    disk *= .87 + .09 * sin(u * 11 + sin(v * 20)) + .07 * cos(v * 23 + u * 5);
                else if(v > .08 && row % 4 == 0)
                    disk *= .15;
                if(l + disk > plant[p]) {
                    plant[p] = l + disk;
                    pigment[p] = i && id != 1 ? 0 : 3;
                }
            }
    }
    plant_seed = 693;
    for(int i = 0; i < 175; i++) {
        double x = 90 + 780 * sprout(), y = 20 + 298 * sprout();
        double gain = (.19 + .45 * sprout()) * (1 - day) * (.82 + .18 * sin(t + i));
        bud(x, y, .44 + sprout(), gain, 0);
        if(i % 13 == 0) {
            fibre(x, y - 4, x, y + 4, .4, gain, 0);
            fibre(x - 3, y, x + 3, y, .25, gain, 0);
        }
    }
    for(int j = 0; j < 12; j++) {
        double x = 480 + 285 * sin(6.28 * sprout() + t * .034), y = 92 + 204 * sprout(),
               size = 35 + 65 * sprout();
        for(int k = 0; k < 37; k++) {
            double u = (sprout() - .5), left = x + size * u * 1.6, v = y + 26 * sprout() * (1 - 4 * u * u);
            taper(left, v, left + size * (.35 + sprout() * .35), v, 1.3 + 2 * sprout(),
                  (.09 + .2 * dusk + .13 * day) * sprout(), dusk > .42 ? 2 : 0, .14);
        }
    }
    if(id == 2)
        return;
    // Distant ridgelines in layers of mist.
    for(int layer = 0; layer < 3; layer++)
        for(int i = 32; i < 352; i++) {
            double x = (i + .5) / NX, u = (x - 480) / 360;
            double m = sin(x * .034 + layer) + .6 * sin(.073 * x + 4 * layer) + .27 * sin(.153 * x + layer) +
                       .14 * sin(.37 * x);
            double y = 343 + layer * 21 + 23 * sin(x * .016 + layer * 3) + m * 9 + 27 * u * u;
            if(id == 1)
                y -= 131 * exp(-sq((x - (layer ? 260 : 646)) / (layer ? 180 : 117))) + 21;
            double fog = (.23 + .085 * day + .1 * dusk) * (1 - layer * .23) * smooth((1 - fabs(u)) * 4);
            masonry(x - 1.25, y, 2.5, 410 - y, fog, 1);
            taper(x, y, x - 5, y + 15 + 17 * sin(x * .16), .95, fog * 1.56, 0, .15);
        }
}
static void arch_shade(double x, double y, double rad, double lum, int col) {
    for(int j = fmax(0, (y - rad) * NY); j < fmin(NR, (y + rad) * NY + 1); j++)
        for(int i = fmax(0, (x - rad) * NX); i < fmin(NC, (x + rad) * NX + 1); i++) {
            int p = j * NC + i;
            double u = sq(((i + .5) / NX - x) / rad) + sq(((j + .5) / NY - y) / rad);
            double l = lum * (1 - u) / (1 + 7 * u);
            if(l > plant[p]) {
                plant[p] = l;
                pigment[p] = col;
            }
        }
}
static void surf(double t, double power) {
    plant_seed = 950;
    for(int k = 0; k < 580; k++) {
        double x = 145 + 658 * sprout(), z = sprout(), u = t * (.55 + sprout() * .16) + x * .042 + z * 2;
        double y = 355 + z * 53 + sin(u) * 3;
        double glow = sq(fade(.58 + .48 * cos(u + z * 132)));
        taper(x, y, x + 8 + sprout() * 29, y - 1, .38, (.12 + .6 * glow) * power, 0, .18);
    }
}
static void keeper(double x, double y, double day, double t) {
    double l = .75 + .21 * day;
    masonry(x - 45, y - 48, 92, 48, l * .4, 0);
    masonry(x - 45, y - 48, 41, 48, l, 0);
    masonry(x + 15, y - 89, 12, 35, .48, 2);
    masonry(x + 12, y - 89, 18, 4, .86, 0);
    for(int i = 0; i < 50; i++) {
        double f = i / 50., q = f + t * .19;
        q -= floor(q);
        bud(x + 20 + q * q * 43 + 4 * sin(8 * q + t), y - 92 - 51 * q, .8 + q * 7, .39 * (1 - q), 0);
    }
    for(int j = 0; j < 32; j++) {
        masonry(x - 24 - j * .85, y - 79 + j, 2 + j * 1.55, 1.1, l, 0);
        masonry(x - 24 + j * .82, y - 79 + j, 56, 1.1, .42 + .23 * sq(sin(j * .4)), 2);
    }
    fibre(x - 53, y - 46, x - 24, y - 80, 1.8, .85, 2);
    fibre(x - 24, y - 80, x + 3, y - 46, 1.8, .91, 2);
    fibre(x + 3, y - 46, x + 57, y - 46, 1.2, .82, 0);
    for(int i = 0; i < 4; i++) {
        double u = x - 38 + i * 22;
        masonry(u, y - 37, 12, 20, .035, 1);
        masonry(u + 2, y - 35, 8, 15, .22 + (1 - day) * .9, 3);
        masonry(u, y - 28, 12, 2.7, .22, 1);
    }
    masonry(x - 32, y - 17, 14, 18, .1, 1);
    bud(x - 24, y - 59, 4, .28 + .69 * (1 - day), 3);
}
static void beacon(double t, double day, double a, double b) {
    const double c = 405;
    double turn = t * .69;
    for(int side = -1; side <= 1; side += 2) {
        double dist = (side > 0 ? 419 : 306) * cos(turn) * side;
        for(int i = 0; i < NC; i++) {
            double x = (i + .5) / NX, u = (x - c) / (dist + .001);
            if(u < 0 || u > 1)
                continue;
            double y = 113 + u * (8 + 65 * sin(turn) * side), width = 6 + u * 57 * a;
            for(int j = 0; j < 75; j++) {
                int p = j * NC + i;
                double d = fabs((j + .5) / NY - y) / width;
                double v =
                    (1 - u) * (.12 + .78 * (1 - day)) * smooth((1 - d) * 9) * (.78 + .22 * grain_noise[p]);
                if(side < 0)
                    v *= .46;
                if(v > plant[p]) {
                    plant[p] = v;
                    pigment[p] = 3;
                }
            }
        }
    }
    surf(t, b);
    // A cutter crossing the channel with two taut sails.
    double s = 700 + 59 * sin(.13 * t), z = 361 + 2 * sin(t * 1.3);
    fibre(s, z - 68, s, z, 1, .75, 0);
    for(int i = 0; i < 42; i++) {
        double h = 43 * sq(1 - i / 43.);
        fibre(s + i * .75, z - 6, s + i * .75, z - 7 - h, 1, .62, 0);
        fibre(s - 4 - i * .64, z - 9, s - 4 - i * .64, z - 9 - 53 * (1 - i / 43.), 1, .94, 0);
    }
    taper(s - 35, z - 3, s + 35, z - 1, 2.6, .81, 2, 1.8);
    bud(s, z - 68, 1.7, 1.2, 3);
    plant_seed = 125;
    // The rough ledge under the lantern, cut by angled fractures.
    for(int i = 75; i < 268; i++) {
        double x = (i + .5) / NX, u = (x - 425) / 218;
        double n = 6 * sin(.081 * x) + 4 * sin(.21 * x) + 4 * grain_noise[i];
        double y = 303 + 104 * u * u + n;
        masonry(x - 1.25, y, 2.5, 410 - y, .11 + .14 * grain_noise[i], 1);
        taper(x, y, x - 13, y + 15 + 34 * grain_noise[i], 1, .28 + .37 * grain_noise[i], 0, .1);
    }
    for(int i = 0; i < 112; i++) {
        double x = 228 + 375 * sprout(), y = 321 + 71 * sprout() + 87 * sq((x - 420) / 211);
        if(y > 404)
            continue;
        double w = 9 + 21 * sprout(), h = 10 + 25 * sprout();
        for(int j = 0; j < h; j += 3) {
            double q = 1 - j / h;
            masonry(x - j * .42, y + j, w * (1 - .4 * q), 3.25, .12 + .17 * q, 1);
            fibre(x - j * .42, y + j, x + q * w * .42 - j * .42, y + j, .73, .11 + .46 * q, 0);
        }
    }
    for(int i = 0; i < 34; i++) {
        double x = 293 + i * 8, y = 307 + 53 * sq((x - 425) / 163);
        fibre(x, y, x, y - 11, .76, .62, 0);
        fibre(x, y - 9, x + 8, y - 9, .55, .72, 0);
    }
    keeper(510, 316, day, t);
    // Circular tower, offset lantern windows, cornice and gallery rail.
    for(int j = 39; j <= 83; j++) {
        double y = (j + .5) / NY, radius = 26 + (y - 145) * .113;
        for(int i = 140; i <= 183; i++) {
            double u = ((i + .5) / NX - c) / radius;
            if(fabs(u) > 1)
                continue;
            int p = j * NC + i;
            double v = sqrt(1 - u * u);
            plant[p] = (.19 + .59 * v - .34 * u + .12 * day) * (.9 + .16 * grain_noise[p]);
            pigment[p] = ((int)(y - 139 - v * 5) / 35) % 2 ? 2 : 0;
        }
    }
    for(int i = 0; i < 4; i++) {
        double x = c - 7 + sin(i * 1.9) * 14, y = 158 + i * 39;
        masonry(x, y, 11, 22, .042, 1);
        masonry(x + 3, y + 3, 5, 16, .21 + .84 * (1 - day), 3);
    }
    masonry(c - 14, 282, 22, 32, .08, 1);
    masonry(c - 11, 285, 14, 27, .52, 2);
    masonry(c - 47, 313, 94, 5, .67, 0);
    masonry(c - 34, 90, 68, 46, .13, 1);
    for(int i = -3; i <= 3; i++)
        fibre(c + i * 10, 89, c + i * 10, 128, 1, .75, 0);
    for(int j = 0; j < 27; j++)
        masonry(c - 1.51 * j, 63 + j, 3.02 * j + 1, 1.2, .67 + .09 * sin(j * .92), 2);
    fibre(c, 36, c, 68, 1.1, .94, 0);
    bud(c, 43, 3.5, 1.1, 3);
    fibre(c - 41, 91, c + 41, 91, 1.8, .92, 0);
    double flash = sq(sq(sq(sq(fade(sin(turn))))));
    arch_shade(c, 110, 59, .71 + flash, 3);
    bud(c, 110, 11, 1.44, 3);
    for(int i = -5; i <= 5; i++)
        fibre(c + 9 * i, 121, c + 9 * i, 135, .67, .91, 0);
    fibre(c - 46, 121, c + 46, 121, 1, .78, 0);
    for(int j = 0; j < 12; j++)
        masonry(c - 47 + j * 1.75, 134 + j, 94 - 3.5 * j, 1.2, j < 4 ? .91 : .39, 0);
    for(int i = 0; i < 155; i++) {
        double x = 242 + 265 * (i % 2) + 46 * sprout(), f = t * .44 + sprout() * .35 + (i % 2) * .52;
        f -= floor(f);
        double v = 4 * f * (1 - f);
        bud(x + 23 * f, 402 - (8 + 41 * sprout()) * v * b, .7 + sprout(), (.29 + .52 * v) * b, 0);
    }
}
static void cherry_tree(double x, double y, double size, double t) {
    double u = x, v = y;
    for(int k = 0; k < 8; k++) {
        double px = u + size * (23 * sin(k * 2.7) - 7), py = v - size * 21;
        taper(u, v, px, py, (10 - k) * size, .24, 1, (9 - k) * size);
        fibre(u - 4, v, px - 4, py, 1.3 * size, .72, 2);
        u = px;
        v = py;
        if(k < 2)
            continue;
        for(int dir = -1; dir <= 1; dir += 2) {
            double len = size * (34 + 63 * sprout()), bx = u + len * dir,
                   by = v - (15 + sprout() * 25) * size;
            curve(u, v, bx, by + 37 * size, bx, by, 4 * size, .53, 2, .7, 10);
            for(int l = 0; l < 14; l++) {
                double a = sprout(), cx = mix(u, bx, .42 + .75 * a), cy = by + size * (sprout() - .5) * 43;
                fibre(mix(u, bx, a), mix(v, by + 12, a), cx, cy, .73, .43, 2);
                for(int j = 0; j < 18; j++) {
                    double r = 18 * size * sprout(), phase = tau * sprout(), s = cy + r * .59 * sin(phase);
                    double shade = .28 + .64 * sprout() - .15 * sin(phase);
                    bud(cx + r * cos(phase) + sin(t + cy) * size, s, (1 + sprout() * 2.2) * size, shade,
                        j % 3 ? 2 : 0);
                }
            }
        }
    }
    for(int j = 0; j < 85; j++) {
        double f = sprout() + t * (.09 + .04 * sprout());
        f -= floor(f);
        double px = x + size * (sprout() * 210 - 119 + 36 * f + 13 * sin(f * 9 + j));
        bud(px, y - (1 - f) * (104 + 64 * sprout()) * size, 1.4 * size, .79, 0);
    }
}
static void pagoda(double t, double day, double a, double b) {
    const double c = 498;
    plant_seed = 791;
    for(int i = 0; i < 38; i++) {
        double x = 163 + 620 * sprout(), y = 409 - 34 * sprout(), h = 31 + 80 * sprout();
        for(int j = 0; j < 38; j++) {
            double f = j / 38., v = y - h * (1 - f);
            fibre(x, v, x + h * (sprout() - .5) * .57 * f, v + 5, .9, .28 + .23 * sprout(), 1);
        }
    }
    // Stone causeway and the arc of a vermilion footbridge.
    for(int i = 0; i < 13; i++)
        masonry(c - 82 - 3 * i, 369 + i * 3, 164 + 6 * i, 3, .54 - i * .021, i % 2 ? 0 : 1);
    for(int j = 0; j <= 60; j++) {
        double x = 552 + 4 * j, f = (j - 30) / 30., y = 350 + 46 * f * f;
        masonry(x, y, 4.2, 11, .75, 2);
        masonry(x, y + 11, 4.2, 6, .47, 1);
        fibre(x, y - 15, x + 5, y - 15 + 3 * f, 1.1, .94, 2);
        if(j % 3 == 0)
            fibre(x, y, x, y - 19, 1.1, .85, 2);
        if(j % 12 == 0)
            bud(x, y - 18, 2, 1.04, 3);
        if(j == 12 || j == 48)
            masonry(x, y + 12, 9, 47, .5, 2);
    }
    fibre(c, 20, c, 106, 1.08, .87, 3);
    for(int i = 0; i < 7; i++)
        fibre(c - 2 - i * .93, 44 + i * 6, c + 2 + i * .93, 44 + i * 6, 1.1, .79, 3);
    // One vanishing corner. Show the darker return wall behind the sunlit facade.
    for(int tier = 0; tier <= 3; tier++) {
        double y = 139 + tier * 68, r = 97 + 13 * tier, span = .56 * r;
        for(int i = -1; i <= 1; i += 2) {
            double w = i == 1 ? span * .69 : span * 1.14;
            for(int k = 0; k < w; k += 2) {
                double u = k / w, top = y - 12 * u;
                masonry(c + i * k - 1.3, top, 2.6, 68, .11, 1);
            }
            int bays = i == 1 ? 4 : 6;
            for(int k = 0; k < bays; k++) {
                double u = (double)k / bays, xx = c + i * u * w, v = y - 12 * u;
                fibre(xx, v, xx, v + 62, 1.78, .74, 2);
                double lamp =
                    .12 + (.83 + .18 * cos(t * .7 + tier + k)) * (1 - day) * ((k + tier) % 3 ? .96 : .63);
                if(i == 1)
                    lamp *= .7;
                for(int p = 0; p < 2; p++)
                    for(int j = 0; j < 3; j++)
                        masonry(xx + i * (w / bays) * (.23 + .41 * p) - 1.5, v + 6 + 7 * j, w / bays * .27, 5,
                                lamp, 3);
                fibre(xx, v + 3, xx + i * w / bays, v + 1, 1, .62, 2);
            }
            for(int k = 0; k <= 18; k++) {
                double u = k / 18., xx = c + i * u * w * 1.26, v = y - 16 * u;
                fibre(xx, v + 27, xx, v + 39, .7, .7, 2);
                fibre(xx, v + 38, xx + i * 7, v + 37, 1.8, .74, 2);
                fibre(xx, v + 27, xx + i * 7, v + 26, .96, .85, 3);
            }
        }
        for(int i = -1; i <= 1; i += 2) {
            double w = r * (i == 1 ? .88 : 1.13), ox = c, oy = y;
            for(int k = 0; k <= w; k += 2) {
                double f = k / w, u = c + i * k, lo = y - 11 * f - 24 * a * sq(sq(f)),
                       hi = y - (tier ? 38 : 59) * sq(1 - f) - 10 * f - 23 * a * sq(sq(f)) - 7;
                masonry(u - 1.25, hi, 2.55, lo - hi, (k % 8 < 3 ? .62 : .28) * (i > 0 ? .73 : 1) + .14 * day,
                        1);
                masonry(u - 1.25, lo, 2.55, 5, .06, 1);
                if(k % 10 == 0)
                    fibre(u, lo, u, lo + 7, .6, .77, 2);
                fibre(ox, oy, u, lo, 1.6, .93, 2);
                if(k % 12 == 0)
                    fibre(u, hi, u, lo, .52, .62, 0);
                ox = u;
                oy = lo;
            }
            double shift = 4 * sin(t * 1.8 + tier + i);
            fibre(ox, oy, ox + shift, oy + 14, .6, .77, 2);
            bud(ox + shift, oy + 16, 4.3 * b, .75 + .42 * (1 - day), 3);
            taper(ox - 6 * i, oy + 1, ox + 9 * i, oy - 11, 1.9, 1, 3, .2);
        }
    }
    cherry_tree(279, 399, 1.02, t);
    cherry_tree(731, 408, .57, t);
    for(int j = 0; j < 7; j++) {
        double x = 292 + 23 * j, y = 396 - 14 * sin(j * .46);
        fibre(x, y + 9, x, y - 21, 1, .66, 1);
        bud(x, y - 21, 3.8, .98, 3);
        fibre(x - 7, y - 28, x + 7, y - 28, 1, .79, 2);
    }
}
static void highrise(double c, double bottom, double w, double h, int type, double day, double t,
                     double lit) {
    double top = bottom - h, left = c - w * .5;
    // Crown setbacks and vertical facade ribs.
    if(type == 1) {
        for(int i = 1; i <= 3; i++) {
            double d = w * (.46 - .11 * i);
            masonry(c - d, top - 18 * i, 2 * d, 19, .4, 1);
            for(int k = -2; k <= 2; k++)
                fibre(c + .4 * d * k, top - 18 * i, c + .4 * d * k, top - 18 * i + 18, 1, .75, k % 2 ? 3 : 0);
        }
        taper(c, top - 51, c, top - 99, 3.8, .89, 0, .4);
        bud(c, top - 98, 1.52, 1 + .39 * sin(t * 3), 2);
    }
    if(type == 2) {
        fibre(c - 3, top, c - 3, top - 31, .69, .76, 0);
        fibre(c + 6, top, c + 6, top - 19, .64, .59, 0);
        masonry(c - w * .23, top - 10, w * .48, 11, .48, 1);
    }
    for(int j = 0; j < h; j += 3) {
        double v = j / h, dx = type == 3 ? sq(1 - v) * w * .36 : 0;
        masonry(left + dx, top + j, w - dx, 3.15, .22 + .13 * day, 1);
        masonry(c + .16 * w, top + j, .34 * w, 3.15, .09 + .07 * day, 1);
        if(type == 3)
            fibre(left + dx, top + j, left + dx, top + j + 3, 1.1, .94, 2);
        if(j == 0 || (type == 2 && j % 33 == 0))
            masonry(left + dx, top + j, w - dx, 2, .61, type == 2 ? 2 : 0);
        if(j % 9 == 3 && j < h - 6) {
            for(int k = 4; k < w - 2; k += 7) {
                double noise = sprout(), phase = t * (.18 + .26 * sprout()) + noise * 381;
                if(k < dx)
                    continue;
                double on = smooth((noise - (.44 + .5 * day) + .14 * sin(phase)) * 14);
                masonry(left + k, top + j, 4.2, 4.3, lit * (.11 + .82 * on),
                        noise > .83 ? 3
                        : type == 3 ? 2
                                    : 0);
            }
        }
    }
    for(int i = 0; i < 3; i++) {
        double x = left + (i == 0 ? 0 : i == 1 ? .66 : 1) * w;
        if(type != 3 || i != 0)
            fibre(x, top, x, bottom, .65, lit * (i == 2 ? .33 : .64), type == 1 ? 3 : 0);
    }
}
static void skyline(double t, double day, double a, double b) {
    plant_seed = 543;
    for(int i = 0; i < 50; i++) {
        double x = 97 + 756 * sprout(), y = 386 - 139 * (1 - sq((x - 480) / 390)) * sprout();
        masonry(x - 16, y, 33, 403 - y, .21 + .12 * sprout(), 1);
        fibre(x - 16, y, x - 16, 397, .59, .56, 1);
    }
    for(int i = 0; i < 8; i++) {
        const double xs[] = {188, 253, 340, 399, 463, 522, 580, 658},
                     hs[] = {98, 176, 232, 146, 209, 279, 171, 135};
        highrise(xs[i], 392, 47 + i % 3 * 8, hs[i] * a, i == 2 ? 1 : i == 4 ? 3 : i % 2 ? 2 : 0, day, t, .87);
    }
    for(int i = 0; i < 12; i++)
        highrise(155 + i * 53, 404, 48, 33 + 93 * sprout() * a, i % 4, day, t, .68);
    // Rim, gondolas and spokes of the riverside wheel.
    double cx = 696, cy = 280, r = 80;
    for(int dir = -1; dir <= 1; dir += 2)
        fibre(cx, cy, cx + dir * 44, 400, 2.1, .86, 0);
    for(int j = 0; j < 36; j++) {
        double angle = t * .094 + tau * j / 36;
        double x = cx + r * cos(angle), y = cy + r * sin(angle);
        if(j % 2 == 0)
            fibre(cx, cy, x, y, .55, .72, 2);
        fibre(x, y, cx + r * cos(angle + tau / 36), cy + r * sin(angle + tau / 36), 1.2, .86, 0);
        bud(x, y + 3, 1.96, .97, 2);
    }
    bud(cx, cy, 4, 1.25, 3);
    // Sweeping bridge cables, illuminated towers and two rows of traffic.
    for(int i = 0; i <= 168; i++) {
        double x = 144 + 4 * i, u = (x - 480) / 184, v = fabs(u);
        double y = 356 - 84 * sq(v > 1 ? 2 - v : v), deck = 377 - 9 * u * u;
        masonry(x - 2, deck, 4.3, 13, .1, 1);
        fibre(x, deck, x + 4, deck, .93, .79, 0);
        if(i % 3 == 0)
            fibre(x, y, x, deck, .47, .59, 0);
        if(i % 2 == 0)
            bud(x, y, .9, .98, 3);
        fibre(x, y, x + 4, y + (u < 0 ? 1 : -1) * (v > 1 ? -2 : 2) * v, 1, .75, 2);
    }
    for(int j = 0; j < 2; j++)
        for(int k = 0; k < 28; k++) {
            double u = sprout() + t * (j ? -.112 : .11) * (.6 + sprout() * .5) * b;
            double x = 144 + 672 * (u - floor(u)), y = 379 + j * 5 - 9 * sq((x - 480) / 184);
            taper(x, y, x + (j ? 10 : -10), y, .89, 1.15, j ? 2 : 3, .21);
        }
    for(int i = -1; i <= 1; i += 2) {
        double x = 480 + i * 184;
        masonry(x - 8, 261, 16, 146, .24, 1);
        for(int k = -1; k <= 1; k += 2)
            fibre(x + 7 * k, 261, x + 7 * k, 405, 1.64, .81, 2);
        for(int k = 0; k < 6; k++)
            fibre(x - 7, 270 + 20 * k, x + 7, 270 + 20 * k, 1.12, .84, 0);
        bud(x, 257, 2, 1.16, 3);
    }
}
static void architecture(int id, double t, double hour, int birds, double a, double b) {
    double sun = sin((hour - 6) * pi / 12), day = smooth((sun + .37) * 1.59), dusk = exp(-sq(sun * 3.1));
    skyline_light(t, hour, day, dusk, id);
    if(id == 0)
        beacon(t, day, a, b);
    if(id == 1)
        pagoda(t, day, a, b);
    if(id == 2)
        skyline(t, day, a, b);
    for(int k = 0; k < birds; k++) {
        int g = k / 6, n = k % 6;
        double z = .83 + .36 * cos(k * 8.4), phase = t * (.037 + .004 * sin(7 * g)) + g * .32 + .21;
        double x = -60 + (phase - floor(phase)) * 1120 - 25 * n;
        if(g % 2)
            x = 960 - x;
        z *= smooth((x - 64) / 71) * smooth((896 - x) / 71);
        if(z < .1)
            continue;
        double y = 117 + 43 * sin(2.6 * g + t * .24) + 15 * cos(k * 19. + t * .67) + 7 * (n % 2 ? 1 : -1) * n;
        double v = sin(t * (4.4 + .22 * k) + k * 3), len = z * (11 - 2 * v * v);
        for(int i = -1; i <= 1; i += 2)
            curve(x, y, x + i * len * .46, y - 4 + v * 5 * z, x + i * len, y + z * (v * 9 - 1), 1.2,
                  .88 * fade(z * 2), 0, .35, 5);
    }
    reflect_plants(408, .83);
}
