// One horizontal wind field per output. Pointer input is in the same 960x540
// space as the stems. A sample is a displacement, independent of event rate.
enum { WIND_N = 61, WIND_HISTORY = 32 };
struct wind_sample {
    double t, air[WIND_N];
};
struct seed_group {
    double released, dir, offset;
};
struct nature_wind {
    int tracking, used, head;
    double x, y, when, origin, edge, travel, centre, distance;
    double flow[WIND_N], sway[WIND_N];
    struct wind_sample history[WIND_HISTORY];
    int shed, scattered;
    struct seed_group seeds[3];
};
static struct nature_wind *wind_input;
static double plant_time, breeze, plant_zoom, air[WIND_N], response[WIND_N];
static double smooth(double x) {
    x = fade(x);
    return x * x * (3 - 2 * x);
}
static double mix(double a, double b, double t) {
    return a + (b - a) * t;
}
static double project_x(double x) {
    return 480 + (x - 480) * plant_zoom;
}
static double sample_wind(const double *values, double x) {
    double p = fade(x / 960) * (WIND_N - 1);
    int i = (int)p;
    return i == WIND_N - 1 ? values[i] : mix(values[i], values[i + 1], p - i);
}
static double wind(double x) {
    return sample_wind(air, project_x(x));
}
static inline void wind_leave(struct nature_wind *s) {
    s->tracking = 0;
    s->travel = s->centre = s->distance = 0;
}
static inline void wind_pointer(struct nature_wind *s, int w, int h, double px, double py, double when) {
    if(w <= 0 || h <= 0)
        return;
    double scale = fmin(w / 960., h / 540.) * scene.size * .01;
    double x = 480 + (px - w * .5) / scale, y = 270 + (py - h * .5) / scale;
    double dx = x - s->x, dy = y - s->y, cx = (x + s->x) * .5, cy = (y + s->y) * .5;
    int start = !s->tracking || when - s->when > .105 || when < s->when;
    s->x = x;
    s->y = y;
    s->when = when;
    s->tracking = 1;
    if(start) {
        s->origin = s->edge = x;
        return;
    }
    if(!dx)
        return;
    double heading = s->edge - s->origin;
    if(heading && (x - s->edge) * copysign(1, heading) < -4)
        s->origin = s->edge;
    if((x - s->edge) * heading > 0 || s->origin == s->edge)
        s->edge = x;
    double drag = smooth((fabs(x - s->origin) - 18) / 54) * smooth((fabs(dx) / hypot(dx, dy) - .28) / .56);
    double weight = smooth((385 - fabs(cx - 480)) / 130) * smooth((440 - cy) / 123) * smooth(cy / 85);
    double push = dx * drag * weight;
    s->travel += push;
    s->centre += fabs(push) * cx;
    s->distance += fabs(push);
}

static double ambient_gain, wind_limit, gust_strength;
static double gust_wave(double x, double t) {
    double age = t - scene.gust_at;
    if(age < 0 || age > 3.7 || !scene.motion)
        return 0;
    return gust_strength * smooth(age / .62) * smooth((3.7 - age) / .94) * exp(-sq((x - 306 * age) / 209));
}
static double wind_target(double x, double t, double push) {
    double f = t - x * .0036;
    double base =
        breeze * (.064 + .187 * sin(1.13 * f) + .088 * sin(1.91 * f + .66) + .054 * cos(.67 * f + x * .002));
    return wind_limit * tanh((base * ambient_gain + push) / wind_limit);
}
// Delay the tips relative to the branch carrying them. Exports and thumbnails
// can sample the free breeze at any instant without replaying previous frames.
static double air_at(double x, double t) {
    struct nature_wind *s = wind_input;
    if(t >= plant_time)
        return sample_wind(air, x);
    if(s && s->used) {
        int i = s->head;
        for(int n = 1; n < s->used; n++) {
            struct wind_sample *b = &s->history[i];
            i = (i + WIND_HISTORY - 1) % WIND_HISTORY;
            struct wind_sample *a = &s->history[i];
            if(t >= a->t)
                return mix(sample_wind(a->air, x), sample_wind(b->air, x), (t - a->t) / (b->t - a->t));
        }
    }
    return wind_target(x, t, gust_wave(x, t));
}
static void update_wind(void) {
    struct nature_wind *s = wind_input;
    double upper = pow(fade((breeze - .20) / .8), 1.55);
    ambient_gain = 1 + 1.45 * upper;
    gust_strength = .25 + .21 * breeze + .88 * upper;
    wind_limit = .58 + 1.04 * upper;
    double dt = 0, centre = 480, push = 0, next[WIND_N];
    if(s) {
        if(s->used) {
            double elapsed = plant_time - s->history[s->head].t;
            if(elapsed < 0 || elapsed > .5 || !breeze)
                *s = (struct nature_wind){0};
            else
                dt = fmin(.085, elapsed);
        }
        if(s->distance)
            centre = s->centre / s->distance;
        if(dt)
            push = .35 * sqrt(breeze) * tanh(s->travel / (dt * 480));
        s->travel = s->centre = s->distance = 0;
    }
    for(int i = 0; i < WIND_N; i++) {
        double x = i * 16;
        response[i] = gust_wave(x, plant_time);
        if(s && dt) {
            double goal = push * exp(-sq((x - centre) / 146));
            double arrival = sample_wind(s->flow, x - 154 * dt * tanh(s->flow[i] * 21));
            double lag = fabs(goal) > fabs(arrival) ? .115 : .34;
            next[i] = mix(arrival, goal, 1 - exp(-dt / lag));
            s->sway[i] = mix(s->sway[i], next[i], 1 - exp(-dt / .16));
        }
        if(s)
            response[i] += s->sway[i] * (1 + 3.35 * upper);
        air[i] = wind_target(x, plant_time, response[i]);
        if(s && dt) {
            double prev = s->history[s->head].air[i];
            air[i] = fmax(prev - 2.65 * dt, fmin(prev + 2.65 * dt, air[i]));
        }
    }
    if(!s)
        return;
    if(dt)
        memcpy(s->flow, next, sizeof next);
    // Coalesce sub-frame samples against the last committed point. The
    // newest point keeps moving when the motion speed is very low.
    int previous = (s->head + WIND_HISTORY - 1) % WIND_HISTORY;
    if(s->used < 2 || plant_time - s->history[previous].t > .03) {
        s->head = (s->head + 1) % WIND_HISTORY;
        if(s->used < WIND_HISTORY)
            s->used++;
    }
    s->history[s->head].t = plant_time;
    memcpy(s->history[s->head].air, air, sizeof air);
}
