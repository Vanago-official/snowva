#define _XOPEN_SOURCE_EXTENDED
#include "snow.h"

#include <math.h>
#include <ncurses.h>
#include <stdlib.h>
#include <string.h>

static double frand(void) { return rand() / (RAND_MAX + 1.0); }

static float size_frac(const struct config *cfg, int glyph) {
    return cfg->glyph_count > 1 ? (float)glyph / (cfg->glyph_count - 1) : 1.0f;
}

static void spawn(struct snow *s, const struct config *cfg, float x, float y, double v) {
    if (s->n >= cfg->max_flakes) return;
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 256;
        s->f = realloc(s->f, s->cap * sizeof(*s->f));
    }
    int g = cfg->glyph_count;
    /* Mostly small flakes; loud audio pushes towards big ones. */
    double r = pow(frand(), 1.6) + v * 0.7;
    int glyph = (int)(r * g);
    if (glyph >= g) glyph = g - 1;

    float sf = size_frac(cfg, glyph);
    double vy = cfg->speed * (0.65 + 0.5 * sf);
    vy *= 1.0 + cfg->speed_variation * (frand() * 2 - 1) * 0.6;
    if (cfg->audio) vy *= 1.0 + cfg->speed_boost * v;
    if (vy < 0.3) vy = 0.3;

    struct flake *f = &s->f[s->n++];
    f->x = x;
    f->y = y;
    f->vy = vy;
    f->phase = frand() * 2 * M_PI;
    f->wob = cfg->wobble * (0.4 + frand());
    f->glyph = glyph;
}

void snow_resize(struct snow *s, const struct config *cfg, int w, int h) {
    int fresh = s->w == 0;
    float *old = s->drift;
    int oldw = s->w;

    s->drift = calloc(w, sizeof(float));
    if (old) /* keep the drifts we already have */
        for (int x = 0; x < w && x < oldw; x++) s->drift[x] = old[x];
    free(old);
    free(s->acc);
    free(s->prev);
    s->acc = calloc(w, sizeof(double));
    s->prev = calloc(w, sizeof(double));
    for (int x = 0; x < w; x++) s->acc[x] = frand(); /* so columns don't all spawn at once */
    s->w = w;
    s->h = h;

    /* Drop flakes that left the screen. */
    int k = 0;
    for (int i = 0; i < s->n; i++)
        if (s->f[i].x < w && s->f[i].y < h) s->f[k++] = s->f[i];
    s->n = k;

    /* First start: the sky is already full of snow, no empty screen. */
    if (fresh && cfg->speed > 0) {
        int count = (int)(cfg->density * w * h / cfg->speed);
        for (int i = 0; i < count; i++) spawn(s, cfg, frand() * w, frand() * h, 0);
    }
}

void snow_clear_drifts(struct snow *s) {
    if (s->drift) memset(s->drift, 0, s->w * sizeof(float));
}

void snow_update(struct snow *s, const struct config *cfg, const double *level, double dt, double wind_extra,
                 double density_mul) {
    int w = s->w, h = s->h;
    if (w <= 0 || h <= 0) return;
    double wind = cfg->wind + wind_extra;
    float maxdrift = cfg->drifts ? h * cfg->drift_max_height / 100.0f : 0;

    /* Spawn. With strong wind flakes enter from the side too, so spawn a bit wider. */
    for (int x = 0; x < w; x++) {
        double v = level ? level[x] : 0;
        double rate = cfg->density * density_mul;
        if (level) {
            rate += cfg->audio_density * v * v;
            double hit = v - s->prev[x];
            if (hit > 0.15) s->acc[x] += cfg->burst * hit;
            s->prev[x] = v;
        }
        s->acc[x] += rate * dt;
        while (s->acc[x] >= 1.0) {
            s->acc[x] -= 1.0;
            spawn(s, cfg, x + frand(), -frand(), v);
        }
        if (s->acc[x] > 50) s->acc[x] = 50; /* max_flakes reached: don't build a backlog */
    }

    /* Move and land. */
    int k = 0;
    for (int i = 0; i < s->n; i++) {
        struct flake f = s->f[i];
        int col = (int)f.x;
        if (col < 0) col = 0;
        if (col >= w) col = w - 1;
        double v = level ? level[col] : 0;

        double boost = level ? 1.0 + cfg->react * v : 1.0;
        f.y += f.vy * boost * dt;
        f.phase += dt * (1.2 + f.wob * 0.5);
        /* Small flakes feel the wind more. */
        double push = wind * (1.3 - 0.6 * size_frac(cfg, f.glyph));
        f.x += (push + sin(f.phase) * f.wob) * dt;
        while (f.x < 0) f.x += w;
        while (f.x >= w) f.x -= w;

        col = (int)f.x;
        float ground = h - (cfg->drifts ? s->drift[col] : 0);
        if (f.y >= ground) {
            if (cfg->drifts) {
                s->drift[col] += cfg->flake_mass * (0.5 + size_frac(cfg, f.glyph));
                if (s->drift[col] > maxdrift) s->drift[col] = maxdrift;
            }
            continue;
        }
        s->f[k++] = f;
    }
    s->n = k;

    if (!cfg->drifts) return;

    /* Melt. */
    for (int x = 0; x < w; x++) {
        s->drift[x] -= cfg->melt * dt;
        if (s->drift[x] < 0) s->drift[x] = 0;
    }

    /* Avalanche: a column much higher than its neighbour slides into it. */
    if (cfg->avalanche) {
        for (int pass = 0; pass < 3; pass++) {
            for (int x = 0; x + 1 < w; x++) {
                float d = s->drift[x] - s->drift[x + 1];
                float ad = fabsf(d);
                if (ad <= 0.35f) continue;
                float m = (ad - 0.35f) * 0.3f;
                if (d > 0) {
                    s->drift[x] -= m;
                    s->drift[x + 1] += m;
                } else {
                    s->drift[x] += m;
                    s->drift[x + 1] -= m;
                }
            }
        }
    }
}

void snow_free(struct snow *s) {
    free(s->f);
    free(s->drift);
    free(s->acc);
    free(s->prev);
    memset(s, 0, sizeof(*s));
}

/* ---------- ncurses output ---------- */

enum { PAIR_BG = 1, PAIR_FG, PAIR_DRIFT, PAIR_STATUS, PAIR_GRAD };

static int nearest_256(int r, int g, int b) {
    static const int steps[6] = {0, 95, 135, 175, 215, 255};
    int best = 16, bestd = 1 << 30;
    for (int i = 0; i < 216; i++) {
        int cr = steps[i / 36], cg = steps[(i / 6) % 6], cb = steps[i % 6];
        int d = (r - cr) * (r - cr) + (g - cg) * (g - cg) + (b - cb) * (b - cb);
        if (d < bestd) bestd = d, best = 16 + i;
    }
    for (int i = 0; i < 24; i++) {
        int c = 8 + i * 10;
        int d = (r - c) * (r - c) + (g - c) * (g - c) + (b - c) * (b - c);
        if (d < bestd) bestd = d, best = 232 + i;
    }
    return best;
}

static int nearest_8(int r, int g, int b) {
    static const int rgb[8][3] = {{0, 0, 0},     {205, 0, 0},   {0, 205, 0},   {205, 205, 0},
                                  {0, 0, 238},   {205, 0, 205}, {0, 205, 205}, {229, 229, 229}};
    int best = 7, bestd = 1 << 30;
    for (int i = 0; i < 8; i++) {
        int d = (r - rgb[i][0]) * (r - rgb[i][0]) + (g - rgb[i][1]) * (g - rgb[i][1]) +
                (b - rgb[i][2]) * (b - rgb[i][2]);
        if (d < bestd) bestd = d, best = i;
    }
    return best;
}

static int parse_color(const char *s) {
    static const char *names[] = {"black", "red", "green", "yellow", "blue", "magenta", "cyan", "white"};
    for (int i = 0; i < 8; i++)
        if (!strcmp(s, names[i])) return i;
    if (s[0] == '#' && strlen(s) == 7) {
        unsigned v = strtoul(s + 1, NULL, 16);
        int r = (v >> 16) & 255, g = (v >> 8) & 255, b = v & 255;
        return COLORS >= 256 ? nearest_256(r, g, b) : nearest_8(r, g, b);
    }
    return -1; /* default */
}

void draw_init_colors(const struct config *cfg) {
    if (!has_colors()) return;
    start_color();
    use_default_colors();
    int bg = parse_color(cfg->background);
    init_pair(PAIR_BG, -1, bg);
    init_pair(PAIR_FG, parse_color(cfg->foreground), bg);
    init_pair(PAIR_DRIFT, parse_color(cfg->drift_color), bg);
    init_pair(PAIR_STATUS, parse_color(cfg->foreground), bg);
    for (int i = 0; i < cfg->gradient_count; i++) init_pair(PAIR_GRAD + i, parse_color(cfg->gradient_colors[i]), bg);
    bkgd(COLOR_PAIR(PAIR_BG));
}

static int flake_pair(const struct snow *s, const struct config *cfg, const struct flake *f) {
    if (!cfg->gradient) return PAIR_FG;
    int n = cfg->gradient_count;
    double t;
    if (!strcmp(cfg->color_by, "column"))
        t = f->x / s->w;
    else if (!strcmp(cfg->color_by, "size"))
        t = size_frac(cfg, f->glyph);
    else
        t = f->y / s->h;
    int i = (int)(t * n);
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return PAIR_GRAD + i;
}

void draw_frame(const struct snow *s, const struct config *cfg, const char *status) {
    static const char *eighths[] = {" ", "▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
    erase();

    for (int i = 0; i < s->n; i++) {
        const struct flake *f = &s->f[i];
        int row = (int)f->y, col = (int)f->x;
        if (row < 0 || row >= s->h || col < 0 || col >= s->w) continue;
        attron(COLOR_PAIR(flake_pair(s, cfg, f)));
        mvaddstr(row, col, cfg->glyphs[f->glyph]);
        attroff(COLOR_PAIR(flake_pair(s, cfg, f)));
    }

    if (cfg->drifts) {
        attron(COLOR_PAIR(PAIR_DRIFT));
        for (int x = 0; x < s->w; x++) {
            float d = s->drift[x];
            int full = (int)d;
            int part = (int)((d - full) * 8);
            for (int r = 0; r < full && r < s->h; r++) mvaddstr(s->h - 1 - r, x, eighths[8]);
            if (part > 0 && full < s->h) mvaddstr(s->h - 1 - full, x, eighths[part]);
        }
        attroff(COLOR_PAIR(PAIR_DRIFT));
    }

    if (status && *status) {
        attron(COLOR_PAIR(PAIR_STATUS) | A_BOLD);
        mvaddnstr(0, 0, status, s->w);
        attroff(COLOR_PAIR(PAIR_STATUS) | A_BOLD);
    }
}
