// Local coordinates follow the spine. The tail lags the head and the
// manta's stroke travels from the shoulders to the wingtips.
static int reef_x, reef_y;
static unsigned mixc(unsigned a, unsigned b, double f) { return ham_blend(a, b, 255 * ham_limit(f, 0, 1)); }
// Wing contours repeat along each chord. Evaluate them once at half-unit
// spacing, then interpolate for the four coverage samples per glyph.
struct chord {
    double top, bottom, q;
};
struct wing {
    double t;
    struct chord row[422];
};
static void reef_wing(struct wing *w, double t) {
    w->t = t;
    double wing = scene.controls[0];
    for (int i = 0; i < 422; i++) {
        double q = i / 328.;
        q /= 1 + .14 * wing * sin(t - 1.6 * q);
        double move = q * 32 * wing * sin(t - q * 2.7), sn = sin(q * M_PI);
        w->row[i] = (struct chord){58 - 46 * q - 14 * sq(sn) + move,
                                   -71 + 83 * q - 6 * sn - 5 * sin(q * 2 * M_PI) + move, q};
    }
}
static int reef_ray(double x, double y, const struct wing *w, double stroke) {
    double tail = scene.controls[1], spots = scene.controls[2];
    unsigned light_color = ham_color(scene.colors[0]), base = ham_color(scene.colors[1]),
             edge_color = ham_color(scene.moon_color);
    double b = fabs(y), t = w->t;
    if (x < -63 && x > -232) {
        double l = (-63 - x) / 169;
        if (fabs(y - 23 * tail * l * sin(stroke - 4 * l)) < 2.1 + 3.6 * sq(1 - l))
            return mixc(0x37658a, 0x78cad0, l);
    }
    if (x > 34 && x < 86 && b < 40) {
        double k = (x - 34) / 52;
        double d = fabs(b - 24 - 6 * sin(k * M_PI) + 6 * k * k);
        if (d < 9 - 6 * k) return mixc(0x366280, 0xd3ffe8, fade(d / 9 + k * .6));
    }
    if (b > 210) return -1;
    int row = b * 2;
    double f = b * 2 - row;
    const struct chord *e = w->row + row;
    double q = e[0].q + f * (e[1].q - e[0].q);
    if (q > 1) return -1;
    double top = e[0].top + f * (e[1].top - e[0].top);
    double bottom = e[0].bottom + f * (e[1].bottom - e[0].bottom);
    double u = (x - bottom) / (top - bottom + .01);
    if (sq((x - 42) / 6) + sq((b - 32) / 5) < 1) return sq(x - 43) + sq(b - 31) < 4 ? 0xffffff : 0x061124;
    if (u <= 0 || u >= 1) return -1;
    double light = .48 + .34 * sin(t - q * 3 + u * .88) + .15 * cos(9 * u + 3 * q);
    double ridge = gauss(b / 15) * gauss(x / 56);
    unsigned color = mixc(base, light_color, light + ridge * .6);
    double edge = fmin(top - x, x - bottom);
    color = mixc(color, edge_color, .84 * gauss(edge / 3) + .3 * gauss((edge - 4) / 6));
    if (b > 38 && edge > 5) {
        double p = sin(21 * u + q * 7 + sin(t - q));
        color = mixc(color, 0x5bbdbf, .25 * sq(sq(.5 + .5 * p)));
        double X = x * .083, Y = (b + 4 * sin(t - x * .06)) * .088;
        int i = floor(X), j = floor(Y);
        unsigned seed = i + j * 799u;
        double d = sq(X - i - .25 - .5 * unit(seed)) + sq(Y - j - .25 - .5 * unit(seed + 22));
        if (d < .049 * spots * unit(seed + 81)) color = mixc(color, 0xc0fff8, unit(seed + 92) * .88);
    }
    if (x > -14 && x < 52 && fabs(b - 14 - (52 - x) * .47 - 5 * sin(.075 * x)) < 4 + 3 * sin(.05 * x))
        color = mixc(color, 0xccfff5, .88);
    if (x > -24 && x < 24 && b < 3) color = mixc(color, 0x81d0dd, .4);
    return color;
}
static int reef_fish(double x, double y, double t, int id) {
    int clown = id == CLOWNFISH, blue = id == BLUE_TANG, lion = id == LIONFISH;
    double l = (75 - x) / 195;
    if (l < 0 || l > 1.3) return -1;
    double bend = sin(t - l * 4.8);
    y -= scene.controls[0] * (l * l * (id == WHALE_SHARK ? 13 : 18) * bend + 3 * sin(t));
    double b = fabs(y), side = y > 0 ? 1 : -1;
    unsigned cream = 0xfff6df, black = 0x091426, light = ham_color(scene.colors[0]);
    unsigned base = ham_color(scene.colors[1]), accent = ham_color(scene.moon_color);
    double marks = scene.controls[1], fins = scene.controls[2];
    double d = clown || blue || lion ? 1 : .73;
    double width = (l < .245 ? 34 * sqrt(fmax(0, 1 - sq((l - .245) / .245)))
                             : 9 + 25 * sq(.5 + .5 * cos((l - .245) * 4.53))) *
                   d;
    double m = (b - 17 * d) / ((lion ? 72 : id == WHALE_SHARK ? 52 : 24) * (.5 + .5 * fins));
    if (l < .95 && b < width) {
        if (sq(x - 53) + sq(b - 23 * d) < 24) return sq(x - 54) + sq(b - 22 * d) < 3 ? 0xffffff : black;
        double u = b / width, shine = gauss((y + 8) / 16);
        unsigned ink = mixc(light, base, u * .7 + .25 - .23 * shine);
        if (clown) {
            double v = l + .04 * cos(y * .078 + 1.4 * l) + .025 * bend;
            double a = fmin(fabs(v - .19), fmin(fabs(v - .51), fabs(v - .826)));
            if (a < .079 * marks) ink = a < .058 * marks ? mixc(accent, 0xe5b494, u * u) : 0x25101a;
        } else if (blue) {
            if (l > .18 && (fabs(u - .65 - .15 * cos(11 * l)) < .24 * marks || (l > .49 && u < .6 * marks)))
                ink = black;
            if (l > .71 + .06 * u) ink = accent;
        } else if (lion) {
            if (cos(52 * l + .17 * b + 1.1 * cos(28 * l)) > 1 - .95 * marks) ink = mixc(accent, 0xef795a, u);
        } else {
            double a = fmod(b + 2, 9) - 4.5, v = fmod(x + 256 + floor(b / 9) * 4, 12) - 6;
            if (sq(a) + sq(v) < 3 * marks && l < .73) ink = accent;
            if (l > .2 && l < .32 && b > 13 && cos(215 * l + .13 * b) > .4) ink = 0x20324b;
        }
        if (l > .32 && l < .63 && b < 4 * sin((l - .32) * 10)) ink = mixc(base, light, .24 + .54 * (y > 0));
        return mixc(ink, cream, .32 * gauss((width - b) / 1.4));
    }
    if (m > 0 && m < 1) {
        double q = (x - 25 + m * (lion ? 46 : 37) + m * side * 6 * sin(t + 1)) / (lion                ? 41
                                                                                  : id == WHALE_SHARK ? 22
                                                                                                      : 14);
        if (fabs(q) < sqrt(1 - m * m)) {
            double p = cos((q + .25 * m) * (lion ? 24 : 13));
            if (lion && m > .68 + .28 * p) return -1;
            return mixc(base, blue ? 0xffec6b : lion ? cream : light, .45 + .25 * p + .33 * m);
        }
    }
    if (l > .87 && l < 1.26) {
        double v = (l - .87) / .39, u = b / (8 + v * 27);
        if (u < 1 && v < (id == WHALE_SHARK ? .48 + .52 * u : 1 - .24 * sq(u))) {
            if (blue) return u > .9 ? black : accent;
            if (clown && v > .84 - .23 * u * u) return cream;
            return mixc(base, light, .57 + .25 * cos(u * 21) + .16 * v);
        }
    }
    if (l > .6 && l < .76 && b < (l - .6) * 114) return base;
    return -1;
}

static void reef_paint(uint32_t *dst, int w, int h, double cx, double cy, double angle, double scale,
                       double stroke, double phase, double time) {
    int level = scene.detail - 1, cw = widths[level], ch = heights[level];
    double cs = cos(angle), sn = sin(angle);
    int ray = scene.shape == MANTA;
    struct wing wings[2];
    if (ray) {
        reef_wing(&wings[0], stroke - .25 * sin(phase));
        reef_wing(&wings[1], stroke + .25 * sin(phase));
    }
    int radius = ceil((ray ? 246 : 205) * scale);
    double margin = (cw + ch) / scale;
    for (int j = -radius / ch; j <= radius / ch; j++)
        for (int i = -radius / cw; i <= radius / cw; i++) {
            int x0 = round(cx) + i * cw, y0 = round(cy) + j * ch;
            if (x0 < 0 || y0 < 0 || x0 + cw > w || y0 + ch > h) continue;
            double X = (i + .5) * cw / scale, Y = (j + .5) * ch / scale;
            double u = X * cs + Y * sn, v = Y * cs - X * sn;
            if (ray) {
                if (u > 90 + margin || (u < -94 - margin && fabs(v) > 52 + margin)) continue;
            } else {
                if (u > 75 + margin || u < -172 - margin) continue;
                // Bound the stroke and fin reach before sampling transparent cells.
                double l = (75 - u + margin) / 195;
                double span = scene.shape == LIONFISH ? 72 : scene.shape == WHALE_SHARK ? 52 : 24;
                double extent = fmax(36, 17 + span * (.5 + .5 * scene.controls[2]));
                if (fabs(v) > extent + margin + scene.controls[0] * (3 + 18 * l * l)) continue;
            }
            int n = 0, r = 0, g = 0, b = 0;
            for (int m = 0; m < 4; m++) {
                double dx = ((m & 1) ? .25 : -.25) * cw / scale, dy = ((m & 2) ? .25 : -.25) * ch / scale;
                double x = u + dx * cs + dy * sn, y = v + dy * cs - dx * sn;
                int ink = ray ? reef_ray(x, y, &wings[y > 0], stroke) : reef_fish(x, y, stroke, scene.shape);
                if (ink < 0) continue;
                n++;
                r += ink >> 16;
                g += (ink >> 8) & 255;
                b += ink & 255;
            }
            if (n) animal_cell(dst, w, h, x0, y0, i, j, n, r, g, b, time);
        }
}

static void reef_draw(uint32_t *dst, int w, int h, double time) {
    double phase = scene.motion ? fmod(time, 12.) * M_PI / 6 : 0;
    for (int i = 0; i < w * h; i++)
        dst[i] = scene.background;
    double unit_scale = fmin(w / 1280., h / 720.);
    for (int i = 0; i < scene.stars; i++) {
        int x = w * (20 + unit(i + 753) * 1230 + 12 * sin(phase + i)) / 1280;
        int y = h * (18 + unit(i + 97) * 680 + 13 * cos(phase + i)) / 720;
        glyph(dst, w, h, x, y, 1, ".:+"[i % 3],
              blend(scene.background, scene.star_color, 70 + 65 * sin(i + phase * 2)));
    }
    // Two distant schools pass in opposite directions, independent of the subject.
    for (int k = 0; k < scene.shoal; k++) {
        int j = k % 2, i = k / 2, side = j ? -1 : 1;
        double a = phase + i * .085;
        double cx =
            w *
            (.5 + side * (fmod(410 + j * 740 + phase / M_PI * 760 + unit(i + 578) * 199, 1520) - 760) / 1280);
        double cy = h * (.5 + side * (208 + 43 * sin(a * 2) + unit(i + 941) * 75) / 720);
        unsigned ink = ham_color(scene.star_color);
        double wag = sin(i + phase * 19);
        if (unit_scale >= 1.35) {
            glyph(dst, w, h, cx - 2, cy, 1, 'o', ink);
            glyph(dst, w, h, cx - 2 + 6 * side, cy, 1, side > 0 ? '>' : '<', ink);
            glyph(dst, w, h, cx - 2 - 6 * side, cy + wag, 1, side > 0 ? '>' : '<', ink);
        } else {
            // Compact >o> mirrored for the returning school, with a moving tail.
            int x = cx, y = cy, tail = cy + wag;
            if (x < 4 || x + 4 >= w || y < 1 || y + 3 >= h) continue;
            for (int row = 0; row < 3; row++) {
                int mid = row == 1;
                dst[(y + row) * w + x + (3 + mid) * side] = ink;
                dst[(tail + row) * w + x - (4 - mid) * side] = ink;
                dst[(y + row) * w + x - mid] = ink;
                dst[(y + row) * w + x + mid] = ink;
            }
        }
    }
    // Manta keeps its original scene id. The other four ids are consecutive.
    int id = scene.shape == MANTA ? 0 : scene.shape - WHALE_SHARK + 1;
    int count = id == 2 ? 2 : id == 3 ? 3 : 1;
    for (int j = count - 1; j >= 0; j--) {
        double z = phase + .19 * sin(phase * 2);
        double a = z - (j == 1 ? 1.65 : j == 2 ? 3.29 : 0);
        double R = id == 4 ? 190 : j == 1 ? 348 : 300, D = id == 4 ? 124 : j == 1 ? 187 : 166;
        double drift = id == 1 ? 30 : 0;
        double r = atan2(D * cos(a) + 2 * drift * cos(2 * a), -R * sin(a));
        double scale = (double[]){1.18, 1.56, 1.04, 1, 1.22}[id] * unit_scale * scene.size * .01;
        double route = unit_scale * scene.route * .01;
        double cx = w * .5 + R * cos(a) * route,
               cy = h * .5 + (D * sin(a) + drift * sin(2 * a)) * route - scene.lift;
        if (j) scale *= .69;
        else {
            reef_x = round(cx);
            reef_y = round(cy);
        }
        reef_paint(dst, w, h, cx, cy, r, scale, phase * (int[]){4, 7, 13, 11, 6}[id] + j, phase, time);
    }
}
