#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "default_config.h" /* generated from example_files/config */

void config_defaults(struct config *c) {
    memset(c, 0, sizeof(*c));
    c->framerate = 60;
    c->live_config = 1;

    c->density = 0.15;
    c->speed = 5.0;
    c->speed_variation = 0.5;
    c->wind = 0.0;
    c->wobble = 1.2;
    c->max_flakes = 4000;
    const char *g[] = {"·", "∗", "✻", "❅", "❆", "❄"};
    for (int i = 0; i < 6; i++) strcpy(c->glyphs[i], g[i]);
    c->glyph_count = 6;

    c->drifts = 1;
    c->drift_max_height = 25;
    c->melt = 0.01;
    c->flake_mass = 0.2;
    c->avalanche = 1;

    strcpy(c->background, "default");
    strcpy(c->foreground, "#e8f4ff");
    strcpy(c->drift_color, "#ffffff");
    c->gradient = 1;
    const char *gc[] = {"#ffffff", "#d6ecff", "#a8d8ff", "#7cc4ff", "#56a8f5", "#3d86e0"};
    for (int i = 0; i < 6; i++) strcpy(c->gradient_colors[i], gc[i]);
    c->gradient_count = 6;
    strcpy(c->color_by, "height");

    c->audio = 0;
    strcpy(c->method, "pulse");
    strcpy(c->source, "auto");
    c->sample_rate = 44100;
    c->autosens = 1;
    c->sensitivity = 100;
    c->bands = 0;
    c->band_width = 2;
    c->lower_cutoff_freq = 50;
    c->higher_cutoff_freq = 10000;
    c->audio_density = 5.0;
    c->speed_boost = 1.5;
    c->react = 1.0;
    c->burst = 4.0;

    c->monstercat = 0;
    c->waves = 0;
    c->noise_reduction = 77;
    c->gravity = 100;
}

void config_default_path(char *buf, size_t len) {
    const char *xdg = getenv("XDG_CONFIG_HOME");
    if (xdg && *xdg)
        snprintf(buf, len, "%s/snowva/config", xdg);
    else
        snprintf(buf, len, "%s/.config/snowva/config", getenv("HOME") ? getenv("HOME") : ".");
}

static void mkdirs_for(const char *path) {
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
}

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

static char *unquote(char *s) {
    size_t n = strlen(s);
    if (n >= 2 && ((s[0] == '\'' && s[n - 1] == '\'') || (s[0] == '"' && s[n - 1] == '"'))) {
        s[n - 1] = 0;
        return s + 1;
    }
    return s;
}

static void copy(char *dst, size_t len, const char *src) { snprintf(dst, len, "%s", src); }

#define KEY(sec, name) (!strcmp(section, sec) && !strcmp(key, name))

static int apply(struct config *c, const char *section, const char *key, char *val, char *err, size_t errlen) {
    double d = atof(val);
    int i = atoi(val);

    if (KEY("general", "framerate")) c->framerate = i;
    else if (KEY("general", "live-config")) c->live_config = i;

    else if (KEY("snow", "density")) c->density = d;
    else if (KEY("snow", "speed")) c->speed = d;
    else if (KEY("snow", "speed_variation")) c->speed_variation = d;
    else if (KEY("snow", "wind")) c->wind = d;
    else if (KEY("snow", "wobble")) c->wobble = d;
    else if (KEY("snow", "max_flakes")) c->max_flakes = i;
    else if (KEY("snow", "glyphs")) {
        c->glyph_count = 0;
        for (char *tok = strtok(val, " \t"); tok && c->glyph_count < MAX_GLYPHS; tok = strtok(NULL, " \t"))
            copy(c->glyphs[c->glyph_count++], GLYPH_BYTES, tok);
    }

    else if (KEY("drifts", "enable")) c->drifts = i;
    else if (KEY("drifts", "max_height")) c->drift_max_height = d;
    else if (KEY("drifts", "melt")) c->melt = d;
    else if (KEY("drifts", "flake_mass")) c->flake_mass = d;
    else if (KEY("drifts", "avalanche")) c->avalanche = i;

    else if (KEY("color", "background")) copy(c->background, sizeof(c->background), val);
    else if (KEY("color", "foreground")) copy(c->foreground, sizeof(c->foreground), val);
    else if (KEY("color", "drift")) copy(c->drift_color, sizeof(c->drift_color), val);
    else if (KEY("color", "gradient")) c->gradient = i;
    else if (KEY("color", "gradient_count")) c->gradient_count = i;
    else if (KEY("color", "color_by")) copy(c->color_by, sizeof(c->color_by), val);
    else if (!strcmp(section, "color") && !strncmp(key, "gradient_color_", 15)) {
        int n = atoi(key + 15);
        if (n < 1 || n > MAX_GRADIENT) {
            snprintf(err, errlen, "%s: index must be 1..%d", key, MAX_GRADIENT);
            return -1;
        }
        copy(c->gradient_colors[n - 1], sizeof(c->gradient_colors[0]), val);
    }

    else if (KEY("audio", "enable")) c->audio = i;
    else if (KEY("audio", "method")) copy(c->method, sizeof(c->method), val);
    else if (KEY("audio", "source")) copy(c->source, sizeof(c->source), val);
    else if (KEY("audio", "sample_rate")) c->sample_rate = i;
    else if (KEY("audio", "autosens")) c->autosens = i;
    else if (KEY("audio", "sensitivity")) c->sensitivity = d;
    else if (KEY("audio", "bands")) c->bands = i;
    else if (KEY("audio", "band_width")) c->band_width = i;
    else if (KEY("audio", "lower_cutoff_freq")) c->lower_cutoff_freq = i;
    else if (KEY("audio", "higher_cutoff_freq")) c->higher_cutoff_freq = i;
    else if (KEY("audio", "density")) c->audio_density = d;
    else if (KEY("audio", "speed_boost")) c->speed_boost = d;
    else if (KEY("audio", "react")) c->react = d;
    else if (KEY("audio", "burst")) c->burst = d;

    else if (KEY("smoothing", "monstercat")) c->monstercat = d;
    else if (KEY("smoothing", "waves")) c->waves = i;
    else if (KEY("smoothing", "noise_reduction")) c->noise_reduction = d;
    else if (KEY("smoothing", "gravity")) c->gravity = d;
    else {
        snprintf(err, errlen, "unknown option [%s] %s", section, key);
        return -1;
    }
    return 0;
}

static int validate(struct config *c, char *err, size_t errlen) {
    if (c->framerate < 1) c->framerate = 1;
    if (c->band_width < 1) c->band_width = 1;
    if (c->bands < 0) c->bands = 0;
    if (c->lower_cutoff_freq < 1) c->lower_cutoff_freq = 1;
    if (c->higher_cutoff_freq <= c->lower_cutoff_freq) {
        snprintf(err, errlen, "higher_cutoff_freq must be greater than lower_cutoff_freq");
        return -1;
    }
    if (strcmp(c->method, "pulse") && strcmp(c->method, "fifo")) {
        snprintf(err, errlen, "input method '%s' is not supported (pulse, fifo)", c->method);
        return -1;
    }
    if (c->glyph_count < 1) {
        snprintf(err, errlen, "[snow] glyphs must list at least one glyph");
        return -1;
    }
    if (strcmp(c->color_by, "height") && strcmp(c->color_by, "column") && strcmp(c->color_by, "size")) {
        snprintf(err, errlen, "color_by must be height, column or size");
        return -1;
    }
    if (c->gradient_count < 2) c->gradient_count = 2;
    if (c->gradient_count > MAX_GRADIENT) c->gradient_count = MAX_GRADIENT;
    for (int i = 0; i < c->gradient_count; i++)
        if (!c->gradient_colors[i][0]) strcpy(c->gradient_colors[i], c->foreground);
    if (c->noise_reduction < 0) c->noise_reduction = 0;
    if (c->noise_reduction > 100) c->noise_reduction = 100;
    if (c->max_flakes < 1) c->max_flakes = 1;
    if (c->speed_variation < 0) c->speed_variation = 0;
    if (c->speed_variation > 1) c->speed_variation = 1;
    if (c->drift_max_height < 0) c->drift_max_height = 0;
    if (c->drift_max_height > 100) c->drift_max_height = 100;
    return 0;
}

int config_load(struct config *c, const char *path, char *err, size_t errlen) {
    config_defaults(c);

    FILE *f = fopen(path, "r");
    if (!f && errno == ENOENT) {
        mkdirs_for(path);
        FILE *w = fopen(path, "w");
        if (w) {
            fwrite(default_config, 1, sizeof(default_config) - 1, w);
            fclose(w);
        }
        return validate(c, err, errlen);
    }
    if (!f) {
        snprintf(err, errlen, "cannot open %s: %s", path, strerror(errno));
        return -1;
    }

    char line[1024], section[64] = "";
    int lineno = 0, rc = 0;
    while (fgets(line, sizeof(line), f)) {
        lineno++;
        char *s = trim(line);
        if (!*s || *s == ';' || *s == '#') continue;
        if (*s == '[') {
            char *e = strchr(s, ']');
            if (!e) {
                snprintf(err, errlen, "%s:%d: bad section", path, lineno);
                rc = -1;
                break;
            }
            *e = 0;
            copy(section, sizeof(section), trim(s + 1));
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq) {
            snprintf(err, errlen, "%s:%d: expected key = value", path, lineno);
            rc = -1;
            break;
        }
        *eq = 0;
        char *key = trim(s);
        char *val = unquote(trim(eq + 1));
        char e2[256];
        if (apply(c, section, key, val, e2, sizeof(e2))) {
            snprintf(err, errlen, "%s:%d: %s", path, lineno, e2);
            rc = -1;
            break;
        }
    }
    fclose(f);
    if (rc) return rc;
    return validate(c, err, errlen);
}

int config_set(struct config *c, const char *section, const char *key, const char *val, char *err, size_t errlen) {
    struct config next = *c;
    char buf[512];
    copy(buf, sizeof(buf), val);
    if (apply(&next, section, key, buf, err, errlen)) return -1;
    if (validate(&next, err, errlen)) return -1;
    *c = next;
    return 0;
}

/* Does `line` set `key` (commented out with ';' or not)? */
static int line_sets(const char *line, const char *key) {
    while (isspace((unsigned char)*line)) line++;
    if (*line == ';') {
        line++;
        while (isspace((unsigned char)*line)) line++;
    }
    size_t n = strlen(key);
    if (strncmp(line, key, n)) return 0;
    line += n;
    while (isspace((unsigned char)*line)) line++;
    return *line == '=';
}

static int is_section(const char *line, char *name, size_t len) {
    while (isspace((unsigned char)*line)) line++;
    if (*line != '[') return 0;
    const char *e = strchr(line, ']');
    if (!e) return 0;
    snprintf(name, len, "%.*s", (int)(e - line - 1), line + 1);
    return 1;
}

int config_save_key(const char *path, const char *section, const char *key, const char *val, char *err,
                    size_t errlen) {
    char out_line[600];
    int quote = strchr(val, '#') || strchr(val, ' ') || strchr(val, ';') || !*val;
    snprintf(out_line, sizeof(out_line), quote ? "%s = '%s'\n" : "%s = %s\n", key, val);

    /* Read the whole file as lines. */
    FILE *f = fopen(path, "r");
    char **lines = NULL;
    size_t n = 0, cap = 0;
    char buf[1024];
    while (f && fgets(buf, sizeof(buf), f)) {
        if (n == cap) lines = realloc(lines, (cap = cap ? cap * 2 : 128) * sizeof(char *));
        lines[n++] = strdup(buf);
    }
    if (f) fclose(f);

    /* Replace the key in its section; if missing, insert right after the section header. */
    char cur[64] = "";
    long hit = -1, header = -1;
    for (size_t i = 0; i < n; i++) {
        char name[64];
        if (is_section(lines[i], name, sizeof(name))) {
            snprintf(cur, sizeof(cur), "%s", name);
            if (!strcmp(cur, section) && header < 0) header = i;
            continue;
        }
        if (!strcmp(cur, section) && line_sets(lines[i], key)) {
            /* Prefer an active line over a commented one. */
            const char *p = lines[i];
            while (isspace((unsigned char)*p)) p++;
            if (hit < 0 || *p != ';') hit = i;
        }
    }

    char tmp[1100];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    mkdirs_for(path);
    FILE *w = fopen(tmp, "w");
    if (!w) {
        snprintf(err, errlen, "cannot write %s: %s", tmp, strerror(errno));
        for (size_t i = 0; i < n; i++) free(lines[i]);
        free(lines);
        return -1;
    }
    for (size_t i = 0; i < n; i++) {
        if ((long)i == hit)
            fputs(out_line, w);
        else
            fputs(lines[i], w);
        if (hit < 0 && (long)i == header) fputs(out_line, w);
    }
    if (header < 0) fprintf(w, "\n[%s]\n%s", section, out_line);
    fclose(w);
    for (size_t i = 0; i < n; i++) free(lines[i]);
    free(lines);

    if (rename(tmp, path)) {
        snprintf(err, errlen, "cannot replace %s: %s", path, strerror(errno));
        return -1;
    }
    return 0;
}
