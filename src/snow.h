#pragma once
#include "config.h"

struct flake {
    float x, y;       /* columns, rows */
    float vy;         /* rows / sec */
    float phase, wob; /* sideways swing */
    int glyph;        /* index into cfg->glyphs, small to big */
};

struct snow {
    int w, h;
    struct flake *f;
    int n, cap;
    float *drift;  /* per column, height in rows */
    double *acc;   /* per column spawn accumulator */
    double *prev;  /* per column audio level of the last frame */
};

void snow_resize(struct snow *s, const struct config *cfg, int w, int h);
/* level: per column loudness 0..1, or NULL when audio is off. */
void snow_update(struct snow *s, const struct config *cfg, const double *level, double dt, double wind_extra,
                 double density_mul);
void snow_clear_drifts(struct snow *s);
void snow_free(struct snow *s);

/* ncurses output */
void draw_init_colors(const struct config *cfg);
void draw_frame(const struct snow *s, const struct config *cfg, const char *status);
/* Color name / '#rrggbb' / default to a curses color number (-1 = default). */
int color_index(const char *s);
