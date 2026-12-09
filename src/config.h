#pragma once
#include <stdbool.h>
#include <stddef.h>

#define MAX_GRADIENT 8
#define MAX_GLYPHS 16
#define GLYPH_BYTES 16

struct config {
    /* [general] */
    int framerate;
    int live_config;

    /* [snow] */
    double density;         /* flakes / sec / column */
    double speed;           /* base fall speed, rows / sec */
    double speed_variation; /* 0..1, random spread of speeds */
    double wind;            /* columns / sec, negative = to the left */
    double wobble;          /* sideways swing, columns / sec */
    int max_flakes;
    char glyphs[MAX_GLYPHS][GLYPH_BYTES];
    int glyph_count;

    /* [drifts] */
    int drifts;             /* 1 = flakes pile up at the bottom */
    double drift_max_height;/* percent of terminal height */
    double melt;            /* rows / sec */
    double flake_mass;      /* rows added per landed flake */
    int avalanche;          /* 1 = drifts slide to stay smooth */

    /* [color] */
    char background[16];
    char foreground[16];
    char drift_color[16];
    int gradient;
    int gradient_count;
    char gradient_colors[MAX_GRADIENT][16];
    char color_by[16];      /* height | column | size */

    /* [audio] — optional, off by default */
    int audio;              /* 1 = snow reacts to sound */
    char method[16];        /* pulse | fifo */
    char source[256];       /* auto | pulse source name | fifo path */
    int sample_rate;        /* fifo only */
    int autosens;
    double sensitivity;     /* percent */
    int bands;              /* 0 = auto (fill terminal) */
    int band_width;         /* terminal columns per band when auto */
    int lower_cutoff_freq;
    int higher_cutoff_freq;
    double audio_density;   /* extra flakes / sec / column at full volume */
    double speed_boost;     /* louder band = faster new flakes */
    double react;           /* falling flakes speed up when their band is loud */
    double burst;           /* extra flakes on a sudden hit (beat) */

    /* [smoothing] (audio only) */
    double monstercat;
    int waves;
    double noise_reduction; /* 0..100 */
    double gravity;         /* percent */
};

void config_defaults(struct config *c);
/* Returns 0 on success. Writes a default config to `path` if it is missing. */
int config_load(struct config *c, const char *path, char *err, size_t errlen);
void config_default_path(char *buf, size_t len);
/* Change one option in memory (validated). */
int config_set(struct config *c, const char *section, const char *key, const char *val, char *err, size_t errlen);
/* Write one option into the config file, keeping its comments. */
int config_save_key(const char *path, const char *section, const char *key, const char *val, char *err,
                    size_t errlen);
