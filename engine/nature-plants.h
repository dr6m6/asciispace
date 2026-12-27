// The woody arch and its shoots share moving control points. Only the
// upper trunk flexes. The roots stay fixed at the waterline.
struct willow_arm {
    double x0, y0, cx, cy, ex, ey, len, k;
};
static double trunk(double load, double y) {
    return 7 * load * sq(fade((344 - y) / 190));
}
static void curtains(const struct willow_arm *forks, const struct willow_arm *arms, int lo, int hi,
                     double density, double length) {
    for(int id = lo; id < hi; id++) {
        struct willow_arm a = arms[id];
        double x0 = a.x0, y0 = a.y0, cx = a.cx, cy = a.cy, ex = a.ex, ey = a.ey, l = a.len, k = a.k;
        // The middle tip can swing past its root. Keep the bend on its resting side.
        double dir = copysign(1, forks[id].ex - forks[id].x0);
        plant_seed = 18773 + 719 * id;
        for(int j = 0; j < 10 + 13 * density; j++) {
            double f = j == 0 ? 1 : .53 + .54 * sprout(), g = 1 - f;
            double base = g * g * x0 + 2 * f * g * cx + f * f * ex + (sprout() - .45) * 32,
                   bow = dir * (14 + 26 * sprout());
            double y = g * g * y0 + 2 * f * g * cy + f * f * ey + (sprout() - .64) * 19;
            double rest_len = (.43 + .58 * sprout()) * l * (.6 + .47 * f);
            double len = rest_len * (.47 + length * .53);
            double light = k * (.41 + .6 * sprout());
            double q = sprout() * tau;
            int c = sprout() > .77;
            // A gust travels down the flexible part of each shoot. Integrate
            // its angle along the hanging length so the tip also lifts in wind.
            double delay = .16 + .00094 * len;
            double upper = air_at(base, plant_time - .045);
            double middle = air_at(base + bow * .82, plant_time - .5 * delay);
            double lower = air_at(base + bow, plant_time - delay);
            double softness = .31 + .054 * sin(q * 3.1);
            double x = base, yy = y, drift = 0, shortening = 0;
            // Keep leaf positions and the random sequence for later shoots stable as length changes.
            for(int i = 1, n = ceil(rest_len / 5); i <= n; i++) {
                double t = (double)i / n, g = 1 - t;
                double sway = g * g * upper + 2 * g * t * middle + t * t * lower;
                double flutter = .063 * sqrt(breeze) * sin(q + plant_time * 2.15 - t * 3.4);
                double angle = (.26 + 1.07 * t) * (softness * sway + flutter);
                drift += len / n * sin(angle);
                shortening += len / n * (1 - cos(angle));
                double bx = base + bow * (1 - g * g * g * g * g) + drift + 2 * sin(q + t * 8);
                double by = y + len * t - 18 * pow(sin(t * pi), .63) * g - shortening;
                fibre(x, yy, bx, by, .38, light * .55, c);
                double s = i % 2 ? 1 : -1, size = (.65 + sprout() * .62) * (1 - .44 * t);
                double dx = s * (3 + 5 * sprout()) + sin(angle) * 10;
                if(sprout() > .12) {
                    double tip_y = by + (7 + 6 * sprout()) * size, lightness = light * (.42 + .7 * sprout());
                    taper(bx, by, bx + dx * size, tip_y, 1.36 * size, lightness, c, 0);
                }
                x = bx;
                yy = by;
            }
        }
    }
}
static void willow(double length, double density) {
    const struct willow_arm forks[] = {

        // fork, crown, falling edge, reach, light
        {444, 233, 355, 28, 291, 126, 185, .67},  {479, 203, 535, -4, 600, 108, 207, .7},
        {454, 165, 424, -23, 346, 102, 169, .76}, {469, 238, 605, 32, 678, 135, 194, .86},
        {451, 252, 297, 73, 222, 171, 153, .82},  {445, 210, 354, 11, 312, 111, 160, 1},
        {471, 185, 483, -14, 546, 92, 151, .9},   {457, 178, 415, -10, 388, 83, 143, 1},
        {460, 166, 455, -26, 457, 76, 108, .8},   {462, 230, 587, 33, 627, 120, 166, 1.08},
        {453, 243, 302, 61, 270, 144, 156, 1.06}, {455, 184, 500, 18, 484, 98, 105, 1.16},
        {448, 196, 384, 13, 346, 111, 147, 1.03}, {469, 232, 548, 62, 556, 146, 116, 1.02},
    };
    enum { count = sizeof forks / sizeof *forks };
    struct willow_arm arms[count];
    double water = 388;
    double load = .46 * air_at(456, plant_time - .29) +
                  .27 * (air_at(303, plant_time - .24) + air_at(623, plant_time - .24));
    for(int id = 0; id < count; id++) {
        struct willow_arm a = forks[id];
        double x0 = a.x0, y0 = a.y0, cx = a.cx, cy = a.cy, ex = a.ex, ey = a.ey;
        double root = x0 + trunk(load, y0);
        double joint = .62 * load + .38 * air_at(cx, plant_time - .19);
        double outer = air_at(ex, plant_time - .135) +
                       .09 * sqrt(breeze) * sin(1.63 * plant_time - ex * .018 + id * 1.1);
        double bend = .095 * (.58 * joint + .42 * outer);
        double tip = .091 * (.24 * joint + .76 * outer);
        double dx = cx - x0, dy = cy - y0, u = ex - x0, v = ey - y0;
        arms[id] = (struct willow_arm){root,
                                       y0,
                                       root + dx * cos(bend) - dy * sin(bend),
                                       y0 + dx * sin(bend) + dy * cos(bend),
                                       root + u * cos(tip) - v * sin(tip) + 6 * outer,
                                       y0 + u * sin(tip) + v * cos(tip),
                                       a.len,
                                       a.k};
    }
    curtains(forks, arms, 0, 5, density, length);
    // Exposed roots and asymmetric ropes of bark.
    plant_seed = 7334;
    for(int i = 0; i < 34; i++) {
        double a = 2 * sprout() - 1;
        double base_y = 349 - 24 * sprout(), end_y = water - 5 * sprout(), width = 4 + sprout() * 2,
               brightness = .43 + sprout() * .57;
        curve(453 + 10 * a, base_y, 462 + 22 * a, 382, 455 + 97 * a, end_y, width, brightness, 2, .8, 12);
    }
    for(int i = 0; i < 18; i++) {
        double t = i / 17. - .5;
        double joint = 452 + t * 22 + trunk(load, 266);
        curve(455 + t * 38, 380, 480 + t * 25, 337, joint, 266, 2, .3 + .44 * sprout() + t * .51, 2, 2, 12);
        curve(joint, 266, 440 + t * 19 + trunk(load, 224), 224, 476 + t * 9 + trunk(load, 155), 155, 2,
              .31 + .45 * sprout(), 2, .85, 12);
    }
    for(int id = 0; id < count; id++) {
        struct willow_arm a = arms[id];
        double x0 = a.x0, y0 = a.y0, cx = a.cx, cy = a.cy, x1 = a.ex, y1 = a.ey, k = a.k;
        curve(457 + trunk(load, 292), 292, 439 + (x0 - 439) * .43 + trunk(load, 242) * .57, 242, x0, y0, 5,
              k * .68, 2, 2.4, 12);
        for(int j = 0; j < 5; j++) {
            double t = sprout() * .4 + .46;
            double tip_y = cy + (sprout() - .5) * 17, end_x = x1 + (sprout() - .5) * 22,
                   end_y = y1 + 12 * sprout();
            curve(x0, y0, cx, tip_y, end_x, end_y, 3.4, k * t, 2, .12, 12);
        }
    }
    curtains(forks, arms, 5, count, density, length);
    plant_seed = 292;
    for(int i = 0; i < 125; i++) {
        double dx = sprout() * 2 - 1, w = (1 - dx * dx), x = 467 + dx * 191, y = water - 10 * w * sprout();
        double tip_x = x + 13 * sprout(), lightness = .42 + .48 * sprout();
        int color = sprout() > .5 ? 0 : 2;
        taper(x, y, tip_x, y, .9, lightness, color, .2);
    }
    tuft(461, 383, 135, 193, 35, .9, 1);
}
static void parachute(double x, double y, double angle, double size, double k, int col) {
    double u = cos(angle), v = sin(angle);
    fibre(x, y, x - u * size * 14, y - v * size * 14, .24 * size, .84 * k, col);
    taper(x - u * size * 14, y - v * size * 14, x - u * size * 19, y - v * size * 19, .86 * size, k, 3, .1);
    for(int j = -4; j <= 4; j++) {
        double a = angle + j * .38;
        double x1 = x + cos(a) * size * 7, y1 = y + sin(a) * size * 7;
        fibre(x, y, x1, y1, .15 * size, k * .89, col);
        bud(x1, y1, .15 * size, k, col);
    }
}
static void flower(double ox, double cx, double cy, double rad, double lum, int id, double puff,
                   double flight) {
    plant_seed = id * 1001;
    double h = 452 - cy, w = wind(cx);
    double mx = cx + h * .077 * w, my = cy + h * .009 * w * w;
    curve(ox, 457, ox + (cx - ox) * .1, cy + h * .24, mx, my, 2.75, .97 * lum, 2, 1.74, 30);
    curve(ox + 2, 455, ox + (cx - ox) * .1 + 2, cy + h * .24, mx + 2, my, .71, lum, 0, .26, 30);
    bud(mx, my, rad * .095, lum, 3);
    int n = ceil((78 + rad * .49) * puff);
    for(int i = 0; i < n; i++) {
        plant_seed = id * 17023 + i * 1949;
        double theta = i * 2.3999632, z = 1 - (2. * i + 1) / n, f = sqrt(1 - z * z);
        double scale = rad * (.93 + .09 * sprout()) * f;
        double a = theta + .043 * sin(plant_time * .78) + .04 * w;
        double u = cos(a), v = sin(a);
        double x = mx + u * scale, y = my + v * scale;
        double k = (.61 + .28 * z + .18 * sprout()) * lum;
        int col = z < -.25;
        double opening = fade((cos(theta) - sin(theta) * .6 - .33) * 3) * fade(f * 1.3);
        if(opening > 0 && sprout() < opening * .55 * flight)
            continue;
        fibre(mx + u * rad * .12, my + v * rad * .12, x, y, .12, k * .84, col);
        taper(mx + u * rad * .084, my + v * rad * .084, mx + u * rad * .21, my + v * rad * .21, .98, k * 1.5,
              3, .33);
        double radius = rad * (.063 + .058 * sprout());
        for(int j = -3; j <= 3; j++) {
            double ang = a + j * .51;
            double xx = x + radius * cos(ang), yy = y + radius * sin(ang);
            fibre(x, y, xx, yy, .17, k * 1.45, col);
            bud(xx, yy, .39, k * 1.46, col);
        }
    }
}
static void dandelion(double puff, double flight) {
    tuft(488, 466, 164, 168, 91, .58, 2);
    for(int j = 0; j < 14; j++) {
        double side = j % 2 ? 1 : -1;
        double h = 57 + 94 * sprout(), w = (49 + 78 * sprout()) * side, ox = 482 + 75 * (sprout() - .5);
        double x = ox, y = 460;
        for(int i = 1; i <= 27; i++) {
            double f = i / 27., dx = ox + (w + wind(x) * 25) * pow(f, 1.5), dy = 460 - h * f + 30 * f * f * f;
            double l = (2 + 7. * (i % 4) / 3) * sin(pi * f);
            fibre(x, y, dx, dy, l, .42 + .45 * sprout(), 2);
            fibre(x, y, dx, dy, .31, .89, 2);
            x = dx;
            y = dy;
        }
    }
    flower(523, 590, 299, 58, .68, 2, puff, flight);
    flower(460, 375, 187, 115, 1.15, 1, puff, flight);
    plant_seed = 3325;
    for(int j = 0; j < round(11 * flight); j++) {
        double start = sprout(), v = fmod(start + plant_time * (.039 + .017 * sprout()), 1);
        double angle = sprout() * 2.2 - 1.42;
        double w = wind(375 + v * 438);
        double y = 187 + sin(angle) * 115 + v * (sprout() * 173 - 139) + 16 * sin(v * 9 + j) - w * 13;
        double x = 375 + cos(angle) * 113 + v * 416 + 23 * w;
        double size = .75 + sprout() * .53;
        if(y > 9)
            parachute(x, y, -1.08 + sin(7 * v + j) * .58 + w * .32, size,
                      1.21 * smooth((1 - v) * 6) * smooth((y - 9) / 20), 0);
    }

    // A sustained stroke releases one small group. Wait for the air to settle
    // before releasing another, even if the pointer reverses direction.
    struct nature_wind *s = wind_input;
    if(s) {
        double front = sample_wind(response, project_x(375));
        if(fabs(front) < .045)
            s->shed = 0;
        if(!s->shed && fabs(front) > .105 && (!s->scattered || plant_time - s->seeds[0].released > 2.2)) {
            s->shed = 1;
            // Each group lives five seconds. At most three can overlap.
            s->seeds[2] = s->seeds[1];
            s->seeds[1] = s->seeds[0];
            s->seeds[0] = (struct seed_group){plant_time, copysign(1, front), wind(375)};
            if(s->scattered < 3)
                s->scattered++;
        }
    }
    // A preview can jump straight to any phase of its one manual gust.
    int count = s ? s->scattered : scene.motion && plant_time - scene.gust_at < 6;
    for(int i = 0; i < count; i++) {
        struct seed_group group = s ? s->seeds[i] : (struct seed_group){scene.gust_at + .74, 1, .2};
        plant_seed = 323 + (uint32_t)floor(fmod(fabs(group.released), 100000) * 432);
        for(int j = 0; j < 3.6 * flight; j++) {
            double a = (sprout() - .57) * pi, p = sprout() * 6, t = plant_time - group.released - j * .058;
            if(t < 0 || t > 5)
                continue;
            double x = 375 + group.offset * 20 + group.dir * (108 * cos(a) + t * 122) + 14 * sin(t * 3 + p);
            double y = 187 + 111 * sin(a) + sq(group.offset) * 2.4 - t * 46 + 6 * t * t + 18 * cos(t * 3 + p);
            parachute(x, y, -1.55 + group.dir * .85 + .52 * sin(t * 4 + p), .93, 1.17 * smooth(5 - t), 0);
        }
    }
}
static void stem(double x, double y, double u, double v, double light) {
    double w = wind(u);
    curve(x, y, x + (u - x) * .15 - 18 * w, v + 68, u, v, 2, light * .77, 2, 1.15, 30);
    curve(x - 1, y, x + (u - x) * .15 - 18 * w - 1, v + 68, u - 1, v, .7, light, 4, .28, 32);
}
static void poppies(double opening, double ruffle) {
    tuft(470, 461, 258, 245, 145, .54, 2);
    const double flowers[][7] = {{467, 301, 238, 58, .51, -.43, .67},
                                 {493, 669, 224, 53, .54, .33, .85},
                                 {451, 438, 153, 95, .78, -.19, 1},
                                 {522, 551, 274, 64, .85, .39, 1}};
    plant_seed = 27126;
    for(int i = 0; i < 8; i++) {
        double x = 433 + sprout() * 112, dir = i % 2 ? 1 : -1;
        double a = 200 + sprout() * 168, dx = dir * (70 + 123 * sprout()), u = x + dx + wind(x + dx) * 23,
               v = a + fabs(wind(u)) * 4;
        stem(x, 458, u, v, .53);
        curve(u, v, u + dir * 11, v - 22, u + dir * 23, v + 4, 1.2, .73, 2, .12, 12);
        taper(u + dir * 22, v, u + dir * 25 + wind(u) * 3, v + 16, 4.7, .78, 2, 6);
        taper(u + dir * 21, v + 3, u + dir * 24 + wind(u) * 3, v + 16, 1.1, .84, 4, .3);
    }
    for(int flower_id = 0; flower_id < 4; flower_id++) {
        const double *flower = flowers[flower_id];
        double x = flower[0], u = flower[1], v = flower[2], rad = flower[3], proj = flower[4], a0 = flower[5],
               k = flower[6];
        double w = wind(u), cx = u + w * (455 - v) * .099, cy = v + w * w * 4;
        double tilt = a0 + w * .17, cs = cos(tilt), sn = sin(tilt);
        stem(x, 458, cx, cy + 4, k);
        const int petals = 5;
        double offset = fmod(u, 4);
        // Each cup has a pleated edge and overlapping, veined lobes.
        for(int i = 0; i < petals; i++) {
            double centre = i * tau / petals + offset;
            for(int j = 0; j <= 53; j++) {
                double f = j / 53., t = 2 * f - 1;
                double a = centre + t * .68;
                double ruffle_wave = sin(a * 15 + v + plant_time * 1.6) + .52 * cos(27 * a - u + plant_time);
                double flap = .048 * ruffle * ruffle_wave + .026 * wind(u) * cos(a * 5 - plant_time * 3);
                double len = rad * (.47 + .57 * (pow(sin(f * pi), .29)) + flap) * (.69 + .31 * opening);
                double dx = cos(a) * len, dy = sin(a) * len * proj - (1 - opening) * len * .37;
                double shade =
                    k * (.25 + .46 * sin(pi * f) + .17 * cos(10 * a + sin(7 * a)) + .23 * sprout());
                double px = cs * dx - sn * dy, py = sn * dx + cs * dy;
                double inner = .24 + .075 * sprout();
                taper(cx + px * inner, cy + py * inner, cx + px * .91, cy + py * .91, .97, shade * .92, 1,
                      1.91);
                taper(cx + px * .41, cy + py * .41, cx + px, cy + py, .12, shade * (j % 4 == 0 ? 1.26 : 1), 0,
                      1.2);
                taper(cx + px * .92, cy + py * .92, cx + px, cy + py, .83, k * (.72 + .41 * sprout()), 0,
                      .51);
            }
        }
        // Dark heart under the ring of stamens.
        for(int j = floor((cy - rad * .33) * plant_zoom * NY); j <= (cy + rad * .33) * plant_zoom * NY; j++) {
            for(int i = floor(project_x(cx - rad * .33) * NX); i <= project_x(cx + rad * .33) * NX; i++) {
                double dx = ((i + .5) / NX - project_x(cx)) / plant_zoom,
                       dy = (j + .5) / NY / plant_zoom - cy;
                double d = hypot(dx * cs + dy * sn, (dy * cs - dx * sn) / proj) / rad;
                plant[j * NC + i] *= .07 + .93 * smooth((d - .18) / .12);
            }
        }
        for(int i = 0; i < 22; i++) {
            double a = i / 22. * tau, b = rad * (.15 + .09 * sprout());
            double dx = cos(a) * b, dy = sin(a) * b * proj;
            double x1 = cx + cs * dx - sn * dy, y1 = cy + sn * dx + cs * dy;
            fibre(cx, cy, x1, y1, .12, k * .35, 3);
            bud(x1, y1, .94, k * 1.36, 3);
        }
        bud(cx, cy, rad * .056, k * .86, 3);
    }
    plant_seed = 1531;
    for(int j = 0; j < 21; j++) {
        double x0 = 401 + sprout() * 149, y0 = 455, l = 78 + sprout() * 68, s = j % 2 ? 1 : -1;
        double x = x0, y = y0;
        double dx = (38 + 103 * sprout()) * s;
        for(int i = 1; i <= 29; i++) {
            double f = i / 29., xx = x0 + dx * f + wind(x0 + dx) * 21 * f * f,
                   yy = y0 - l * (1.72 * f - .88 * f * f);
            double width = (.42 + sin(i * 1.88 + j) * .31) * 11 * sin(pi * f);
            fibre(x, y, xx, yy, width, .43 + .31 * sprout(), 2);
            fibre(x, y, xx, yy, .13, .86, 4);
            x = xx;
            y = yy;
        }
    }
    tuft(471, 461, 136, 68, 71, .84, 2);
    plant_seed = 297;
    for(int j = 0; j < 11; j++) {
        double f = fmod(sprout() + plant_time * .089, 1);
        double u = 311 + 346 * sprout(), w = wind(u);
        double x = u + f * 62 + sin(plant_time * 2 + j) * 22 + w * 46,
               y = 202 + 245 * f + 40 * sin(j) - 5 * fabs(w);
        double a = plant_time * 2.7 + j;
        taper(x, y, x + 12 * cos(a), y + 9 * sin(a), 1.2, sin(f * pi) * .91, 0, 2.7);
    }
}
static void wheat(double amount, double bristle) {
    plant_seed = 3712;
    for(int j = 0; j < 90; j++) {
        double f = sprout() * 2 - 1, x = 480 + 231 * f;
        double len = 59 + 136 * sprout(), lean = 102 * (sprout() - .47) + 47 * f;
        grass(x, 458, len, lean, .23 + .24 * sprout(), 3, .49);
    }
    const double ears[][4] = {{464, -42, 74, .9},    {531, 120, 164, .8},   {415, -138, 202, .82},
                              {463, 48, 128, 1},     {513, -12, 191, 1},    {424, -64, 151, 1},
                              {501, 186, 238, .92},  {435, -204, 257, .88}, {476, 100, 206, .67},
                              {422, -138, 129, .67}, {493, 146, 136, .75},  {455, 26, 82, .84},
                              {517, 17, 245, 1}};
    int n = fmin(sizeof ears / sizeof *ears, fmax(2, round(amount * 8)));
    for(int j = 0; j < n; j++) {
        double ox = ears[j][0], dx = ears[j][1], yt = ears[j][2], k = ears[j][3];
        plant_seed = j + 4381;
        double wave = wind(ox + dx);
        double lean = dx * .56 + wave * 29;
        double ax = ox + lean, ay = yt + 105 + wave * wave * 6;
        curve(ox, 457, ox + 6, ay + 99, ax, ay, 1.73, k * .84, 2, .8, 26);
        for(int side = -1; side <= 1; side += 2) {
            double f = sprout() * .22 + .61;
            double x = ox + lean * f * f, y = 457 + (ay - 457) * f + f * (1 - f) * (ay - 457 + 198);
            double length = 146 * sprout() + 50;
            double u = x, v = y;
            for(int i = 1; i <= 23; i++) {
                double t = i / 23., xx = x + (side * length * .66 + lean * .27) * pow(t, 1.57),
                       yy = y - length * (t - .4 * t * t * t) + 9 * wave * t;
                fibre(u, v, xx, yy, 4.3 * sin(pi * t), .59 * k, 2);
                fibre(u - 1, v, xx - 1, yy, .47, .89 * k, 0);
                u = xx;
                v = yy;
            }
        }
        double x = ax, y = ay;
        for(int i = 0; i < 17; i++) {
            double t = i / 17., a = dx * .0023 + lean * .004 + wave * .105 + .17 * t * copysign(1, dx);
            double side = i % 2 ? 1 : -1;
            double q = sin(a), z = cos(a);
            double scale = .6 + .45 * pow(sin(t * pi), .6);
            double reach = (.46 + bristle * .54) * scale;
            double u = x + q * 18 + side * z * 10 * scale, v = y - z * 18 + side * q * 10 * scale;
            taper(x, y, u, v, 1.31, k * .85, 1, 3.55 * scale);
            taper(x + side * 2, y, u + side * 2, v, .66, k * (.91 + .23 * sprout()), 0, 1.3);
            taper(u, v, u + (q * 41 + z * side * 15) * reach, v + (-z * 41 + q * side * 15) * reach, .45, k,
                  0, 0);
            fibre(x, y, x + q * 5.7, y - z * 5.7, 1.2, k, 1);
            x += q * 5.7;
            y -= z * 5.7;
        }
        fibre(x, y, x + sin(lean * .009) * 39, y - 36, .82, k, 0);
    }
    plant_seed = 1474;
    tuft(482, 462, 193, 166, 142, .76, 2);
}
static void fir(double x, double y, double h, double width, double light, int col, uint32_t salt) {
    plant_seed = salt;
    double sway = wind(x) * (.04 + .05 * sprout()) * h;
    curve(x, y, x, y - h * .51, x + sway, y - h, fmax(1, h * .011), light * .91, col, .45, 12);
    int n = ceil(h / (h > 120 ? 13 : 7));
    for(int i = 0; i < n; i++) {
        double t = (i + 1.) / n, f = 1 - t, base = x + sway * t * t, v = y - t * h;
        for(int sign = -1; sign <= 1; sign += 2) {
            double len = (.65 + .43 * sprout()) * width * pow(f, .72) + 2;
            double reach = base + sign * len;
            double yy = v + len * (.36 + .2 * sprout() + sign * wind(base) * .089);
            double L = (.38 + sprout() * .59) * light;
            curve(base, v, reach, yy + len * .24, reach + sign * len * .06, yy - len * .076,
                  fmax(.72, len * .036), L, col, .47, 6);
            for(int j = 0; j < len * .43; j++) {
                double q = sprout(), x1 = mix(base, reach, q), y1 = mix(v, yy, q) + len * .067;
                double tip_x = x1 + len * sign * sprout() * .21, tip_y = y1 + len * (sprout() - .53) * .28,
                       lightness = L * (.77 + .42 * sprout());
                taper(x1, y1, tip_x, tip_y, .97, lightness, col, .13);
            }
        }
    }
}
static void fog(double v, double span, double k, double mist) {
    plant_seed = v * 173;
    for(int p = 0; p < 1970; p++) {
        double x0 = sprout() * 2 - 1, x = 480 + span * x0;
        double amt = 1 - x0 * x0;
        double y = v + (406 - v) * (1 - amt) - fabs(wind(x)) * amt * 12 +
                   amt * (10 * sin(x * .02 - plant_time * .57) + 8 * sin(x * .039 - plant_time * .44) +
                          35 * (sprout() + sprout() - 1));
        double mix1 = cos(x * .042 + plant_time * .64) * .08;
        double l = (.13 + mix1 + sprout() * .31) * mist * k * (.19 + amt * .81);
        fibre(x, y, x + 2 + 8 * sprout(), y, .42, l, 1);
    }
}
static void forest(double density, double mist) {
    for(int layer = 0; layer < 3; layer++) {
        int n = round((48 - layer * 12) * density);
        double width = 330 - layer * 34;
        for(int i = 0; i <= n; i++) {
            plant_seed = 18782 + i * 361 + layer * 47;
            double t = 2 * (double)i / n - 1, x = 480 + t * width + sprout() * 9;
            double h = (46 + 57 * sprout()) * (1 - .66 * t * t);
            double ridge = 90 + layer * 63;
            double y = 406 - (1 - t * t) * (ridge + 31 * sin(4 * t + layer * 1.25) + 11 * cos(9 * t + 2)) -
                       sprout() * 15;
            fir(x, y, h, h * .23, .4 - layer * .084, layer == 2 ? 3 : 2, plant_seed + layer);
        }
    }
    fog(228, 316, .89, mist);
    const double large[][3] = {{340, 188, .51}, {409, 185, .51},  {520, 183, .49},  {663, 143, .61},
                               {584, 219, .61}, {279, 227, .93},  {447, 216, .83},  {642, 237, .85},
                               {726, 137, .78}, {368, 302, 1.17}, {556, 333, 1.07}, {471, 156, .7},
                               {212, 142, .84}};
    for(int i = 0; i < (int)(sizeof large / sizeof *large); i++) {
        double x = large[i][0], h = large[i][1], k = large[i][2];
        fir(x, 406 - 42, h, h * .204, k, i % 3 == 0 ? 1 : 0, 488342 + i * 16);
    }
    fog(315, 345, 1.16, mist);
    for(int i = 0; i < 23; i++) {
        plant_seed = 72419 + i * 153;
        double f = i / 11. - 1;
        fir(481 + f * 286, 406 - 8, (34 + sprout() * 91) * (1 - .88 * f * f), 19, .62, 3, 4363 + i * 53);
    }
    fog(380, 330, 1.24, mist);
}
