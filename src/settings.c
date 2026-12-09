#define _XOPEN_SOURCE_EXTENDED
#include "settings.h"

#include <limits.h>
#include <math.h>
#include <ncurses.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "snow.h"

enum stype { S_HEADER, S_INT, S_DOUBLE, S_BOOL, S_ENUM, S_COLOR, S_TEXT, S_GLYPHS };

struct setting {
    enum stype t;
    const char *section, *key, *label;
    size_t off;
    double min, max, step;
    const char *const *opts; /* S_ENUM: choices; S_COLOR / S_GLYPHS: presets */
};

static const char *const methods[] = {"pulse", "fifo", NULL};
static const char *const color_bys[] = {"height", "column", "size", NULL};
static const char *const colors[] = {
    "default", "white",   "black",   "#ffffff", "#e8f4ff", "#d6ecff", "#a8d8ff", "#7cc4ff", "#56a8f5",
    "#3d86e0", "#1f4fa0", "#0b1a33", "#b19cff", "#ff9cd6", "#ffd59c", "#9cffc8", "#ff6b6b", "cyan",
    "blue",    "magenta", "green",   "yellow",  "red",     NULL};
static const char *const glyph_sets[] = {"· ∗ ✻ ❅ ❆ ❄", "❄ ❅ ❆", "· • ●", ". * + *", ". o O", "*", "❄", NULL};

#define O(f) offsetof(struct config, f)
#define H(label) {S_HEADER, NULL, NULL, label, 0, 0, 0, 0, NULL}
#define GC(n) {S_COLOR, "color", "gradient_color_" #n, "  колір " #n, O(gradient_colors[n - 1]), 0, 0, 0, colors}

static const struct setting items[] = {
    H("Сніг"),
    {S_DOUBLE, "snow", "density", "Кількість снігу", O(density), 0, 3, 0.01, NULL},
    {S_DOUBLE, "snow", "speed", "Швидкість падіння", O(speed), 0.5, 40, 0.5, NULL},
    {S_DOUBLE, "snow", "speed_variation", "Різна швидкість", O(speed_variation), 0, 1, 0.05, NULL},
    {S_DOUBLE, "snow", "wind", "Вітер", O(wind), -30, 30, 0.5, NULL},
    {S_DOUBLE, "snow", "wobble", "Гойдання", O(wobble), 0, 10, 0.1, NULL},
    {S_INT, "snow", "max_flakes", "Макс. сніжинок", O(max_flakes), 100, 20000, 100, NULL},
    {S_GLYPHS, "snow", "glyphs", "Сніжинки", 0, 0, 0, 0, glyph_sets},

    H("Кучугури"),
    {S_BOOL, "drifts", "enable", "Кучугури", O(drifts), 0, 1, 1, NULL},
    {S_DOUBLE, "drifts", "max_height", "Макс. висота, %", O(drift_max_height), 0, 100, 5, NULL},
    {S_DOUBLE, "drifts", "melt", "Танення", O(melt), 0, 1, 0.005, NULL},
    {S_DOUBLE, "drifts", "flake_mass", "Вага сніжинки", O(flake_mass), 0.01, 2, 0.01, NULL},
    {S_BOOL, "drifts", "avalanche", "Згладжувати", O(avalanche), 0, 1, 1, NULL},

    H("Кольори"),
    {S_COLOR, "color", "background", "Фон", O(background), 0, 0, 0, colors},
    {S_COLOR, "color", "foreground", "Сніжинки", O(foreground), 0, 0, 0, colors},
    {S_COLOR, "color", "drift", "Кучугури", O(drift_color), 0, 0, 0, colors},
    {S_BOOL, "color", "gradient", "Градієнт", O(gradient), 0, 1, 1, NULL},
    {S_ENUM, "color", "color_by", "Градієнт за", O(color_by), 0, 0, 0, color_bys},
    {S_INT, "color", "gradient_count", "Кольорів у градієнті", O(gradient_count), 2, 8, 1, NULL},
    GC(1), GC(2), GC(3), GC(4), GC(5), GC(6), GC(7), GC(8),

    H("Звук"),
    {S_BOOL, "audio", "enable", "Реакція на звук", O(audio), 0, 1, 1, NULL},
    {S_ENUM, "audio", "method", "Джерело", O(method), 0, 0, 0, methods},
    {S_TEXT, "audio", "source", "Пристрій / fifo", O(source), 0, 0, 0, NULL},
    {S_BOOL, "audio", "autosens", "Автечутливість", O(autosens), 0, 1, 1, NULL},
    {S_DOUBLE, "audio", "sensitivity", "Чутливість, %", O(sensitivity), 10, 1000, 10, NULL},
    {S_INT, "audio", "bands", "Смуг (0 = авто)", O(bands), 0, 512, 1, NULL},
    {S_INT, "audio", "band_width", "Ширина смуги", O(band_width), 1, 10, 1, NULL},
    {S_INT, "audio", "lower_cutoff_freq", "Нижня частота, Гц", O(lower_cutoff_freq), 20, 1000, 10, NULL},
    {S_INT, "audio", "higher_cutoff_freq", "Верхня частота, Гц", O(higher_cutoff_freq), 1000, 20000, 500, NULL},
    {S_DOUBLE, "audio", "density", "Сніг від звуку", O(audio_density), 0, 30, 0.5, NULL},
    {S_DOUBLE, "audio", "speed_boost", "Прискорення нових", O(speed_boost), 0, 5, 0.1, NULL},
    {S_DOUBLE, "audio", "react", "Прискорення в польоті", O(react), 0, 5, 0.1, NULL},
    {S_DOUBLE, "audio", "burst", "Сніг на ударах", O(burst), 0, 20, 0.5, NULL},

    H("Згладжування"),
    {S_DOUBLE, "smoothing", "monstercat", "Monstercat", O(monstercat), 0, 5, 0.1, NULL},
    {S_BOOL, "smoothing", "waves", "Waves", O(waves), 0, 1, 1, NULL},
    {S_DOUBLE, "smoothing", "noise_reduction", "Noise reduction", O(noise_reduction), 0, 100, 1, NULL},
    {S_DOUBLE, "smoothing", "gravity", "Gravity, %", O(gravity), 0, 500, 10, NULL},

    H("Загальні"),
    {S_INT, "general", "framerate", "Кадрів на секунду", O(framerate), 1, 240, 5, NULL},
    {S_BOOL, "general", "live-config", "Стежити за файлом", O(live_config), 0, 1, 1, NULL},
};
#define N_ITEMS ((int)(sizeof(items) / sizeof(items[0])))

/* ---------- values ---------- */

static void get_value(const struct setting *s, const struct config *c, char *out, size_t len) {
    const char *base = (const char *)c + s->off;
    switch (s->t) {
    case S_INT:
    case S_BOOL: snprintf(out, len, "%d", *(const int *)base); break;
    case S_DOUBLE: snprintf(out, len, "%.4g", *(const double *)base); break;
    case S_ENUM:
    case S_COLOR:
    case S_TEXT: snprintf(out, len, "%s", base); break;
    case S_GLYPHS:
        out[0] = 0;
        for (int i = 0; i < c->glyph_count; i++) {
            if (i) strncat(out, " ", len - strlen(out) - 1);
            strncat(out, c->glyphs[i], len - strlen(out) - 1);
        }
        break;
    case S_HEADER: out[0] = 0; break;
    }
}

static int set_value(struct settings_ui *ui, struct config *c, const char *path, const struct setting *s,
                     const char *val) {
    char err[256];
    if (config_set(c, s->section, s->key, val, err, sizeof(err))) {
        snprintf(ui->msg, sizeof(ui->msg), "помилка: %s", err);
        return SETTINGS_NONE;
    }
    /* Save what validation kept, not what was typed. */
    char saved[256];
    get_value(s, c, saved, sizeof(saved));
    if (config_save_key(path, s->section, s->key, saved, err, sizeof(err)))
        snprintf(ui->msg, sizeof(ui->msg), "не зберіглось: %s", err);
    else
        snprintf(ui->msg, sizeof(ui->msg), "збережено: [%s] %s = %s", s->section, s->key, saved);
    return SETTINGS_CHANGED;
}

static int cycle(const char *const *opts, const char *cur, int dir) {
    int n = 0, at = -1;
    for (; opts[n]; n++)
        if (!strcmp(opts[n], cur)) at = n;
    if (at < 0) return dir > 0 ? 0 : n - 1;
    return ((at + dir) % n + n) % n;
}

static int change(struct settings_ui *ui, struct config *c, const char *path, const struct setting *s, int dir,
                  double mul) {
    char cur[256], val[256];
    get_value(s, c, cur, sizeof(cur));
    switch (s->t) {
    case S_INT:
    case S_DOUBLE: {
        double v = atof(cur) + dir * s->step * mul;
        v = round(v / s->step) * s->step; /* no 0.30000000004 */
        if (v < s->min) v = s->min;
        if (v > s->max) v = s->max;
        snprintf(val, sizeof(val), s->t == S_INT ? "%.0f" : "%.4g", v);
        break;
    }
    case S_BOOL: snprintf(val, sizeof(val), "%d", !atoi(cur)); break;
    case S_ENUM:
    case S_COLOR:
    case S_GLYPHS: snprintf(val, sizeof(val), "%s", s->opts[cycle(s->opts, cur, dir)]); break;
    default: return SETTINGS_NONE;
    }
    return set_value(ui, c, path, s, val);
}

/* ---------- navigation ---------- */

static void move_sel(struct settings_ui *ui, int dir) {
    int i = ui->sel;
    do {
        i += dir;
        if (i < 0) i = N_ITEMS - 1;
        if (i >= N_ITEMS) i = 0;
    } while (items[i].t == S_HEADER);
    ui->sel = i;
}

void settings_open(struct settings_ui *ui) {
    ui->open = 1;
    ui->editing = 0;
    ui->msg[0] = 0;
    if (items[ui->sel].t == S_HEADER) move_sel(ui, 1);
}

static void buf_pop_utf8(char *b) {
    size_t n = strlen(b);
    while (n > 0 && ((unsigned char)b[n - 1] & 0xC0) == 0x80) n--; /* continuation bytes */
    if (n > 0) n--;
    b[n] = 0;
}

int settings_key(struct settings_ui *ui, struct config *cfg, const char *path, int key, int is_key) {
    const struct setting *s = &items[ui->sel];

    if (ui->editing) {
        if (!is_key && key == 27) {
            ui->editing = 0;
            ui->msg[0] = 0;
        } else if ((!is_key && (key == '\n' || key == '\r')) || (is_key && key == KEY_ENTER)) {
            ui->editing = 0;
            return set_value(ui, cfg, path, s, ui->buf);
        } else if ((is_key && key == KEY_BACKSPACE) || (!is_key && (key == 127 || key == 8))) {
            buf_pop_utf8(ui->buf);
        } else if (!is_key && key >= 32) {
            char mb[MB_LEN_MAX + 1];
            mbstate_t st = {0};
            size_t n = wcrtomb(mb, (wchar_t)key, &st);
            if (n != (size_t)-1 && strlen(ui->buf) + n < sizeof(ui->buf)) {
                mb[n] = 0;
                strcat(ui->buf, mb);
            }
        }
        return SETTINGS_NONE;
    }

    if (is_key) {
        switch (key) {
        case KEY_UP: move_sel(ui, -1); break;
        case KEY_DOWN: move_sel(ui, 1); break;
        case KEY_PPAGE: for (int i = 0; i < 8; i++) move_sel(ui, -1); break;
        case KEY_NPAGE: for (int i = 0; i < 8; i++) move_sel(ui, 1); break;
        case KEY_LEFT: return change(ui, cfg, path, s, -1, 1);
        case KEY_RIGHT: return change(ui, cfg, path, s, 1, 1);
        case KEY_SLEFT: return change(ui, cfg, path, s, -1, 10);
        case KEY_SRIGHT: return change(ui, cfg, path, s, 1, 10);
        case KEY_ENTER: goto enter;
        }
        return SETTINGS_NONE;
    }

    switch (key) {
    case 'k': move_sel(ui, -1); break;
    case 'j': move_sel(ui, 1); break;
    case 'h': return change(ui, cfg, path, s, -1, 1);
    case 'l': return change(ui, cfg, path, s, 1, 1);
    case 'H': return change(ui, cfg, path, s, -1, 10);
    case 'L': return change(ui, cfg, path, s, 1, 10);
    case ' ':
        if (s->t == S_BOOL || s->t == S_ENUM) return change(ui, cfg, path, s, 1, 1);
        break;
    case '\t': /* next section */
        for (int i = ui->sel + 1; i < N_ITEMS; i++)
            if (items[i].t == S_HEADER) {
                ui->sel = i;
                move_sel(ui, 1);
                return SETTINGS_NONE;
            }
        ui->sel = 0;
        move_sel(ui, 1);
        break;
    case 'd': { /* back to the default value */
        struct config def;
        char val[256];
        config_defaults(&def);
        get_value(s, &def, val, sizeof(val));
        return set_value(ui, cfg, path, s, val);
    }
    case 'e': ui->open = 0; return SETTINGS_EDITOR;
    case 'o': case 'q': case 27: ui->open = 0; break;
    case '\n':
    case '\r':
    enter:
        if (s->t == S_BOOL || s->t == S_ENUM) return change(ui, cfg, path, s, 1, 1);
        get_value(s, cfg, ui->buf, sizeof(ui->buf));
        ui->editing = 1;
        ui->msg[0] = 0;
        break;
    }
    return SETTINGS_NONE;
}

/* ---------- drawing ---------- */

/* Print at most `cols` characters of a UTF-8 string, never cutting a character in half. */
static void put(int y, int x, const char *str, int cols) {
    wchar_t w[512];
    size_t n = mbstowcs(w, str, 511);
    if (n == (size_t)-1) return;
    w[n] = 0;
    if (cols < 0) cols = 0;
    mvaddnwstr(y, x, w, cols);
}

enum { PAIR_PANEL = 40, PAIR_DIM, PAIR_HEAD, PAIR_SWATCH = 48 };

void settings_draw(const struct settings_ui *ui, const struct config *cfg, const char *path) {
    (void)path;
    int H, W;
    getmaxyx(stdscr, H, W);
    int bw = W - 4 < 68 ? W - 4 : 68;
    int bh = H - 2 < N_ITEMS + 6 ? H - 2 : N_ITEMS + 6;
    if (bw < 30 || bh < 8) return;
    int x0 = (W - bw) / 2, y0 = (H - bh) / 2;

    int accent = color_index(cfg->gradient ? cfg->gradient_colors[cfg->gradient_count / 2] : cfg->foreground);
    if (has_colors()) {
        init_pair(PAIR_PANEL, -1, -1);
        init_pair(PAIR_DIM, COLORS >= 256 ? 244 : COLOR_WHITE, -1);
        init_pair(PAIR_HEAD, accent, -1);
    }

    /* box */
    attron(COLOR_PAIR(PAIR_PANEL));
    for (int y = y0; y < y0 + bh; y++) mvhline(y, x0, ' ', bw);
    for (int x = x0 + 1; x < x0 + bw - 1; x++) {
        mvaddstr(y0, x, "─");
        mvaddstr(y0 + bh - 1, x, "─");
    }
    for (int y = y0 + 1; y < y0 + bh - 1; y++) {
        mvaddstr(y, x0, "│");
        mvaddstr(y, x0 + bw - 1, "│");
    }
    mvaddstr(y0, x0, "╭");
    mvaddstr(y0, x0 + bw - 1, "╮");
    mvaddstr(y0 + bh - 1, x0, "╰");
    mvaddstr(y0 + bh - 1, x0 + bw - 1, "╯");
    attroff(COLOR_PAIR(PAIR_PANEL));
    attron(COLOR_PAIR(PAIR_HEAD) | A_BOLD);
    mvaddstr(y0, x0 + 2, " ❄ snowva · налаштування ");
    attroff(COLOR_PAIR(PAIR_HEAD) | A_BOLD);

    /* list, scrolled so the selection is visible */
    int rows = bh - 5;
    struct settings_ui *mut = (struct settings_ui *)ui;
    if (ui->sel < ui->scroll + 1) mut->scroll = ui->sel - 1;
    if (ui->sel >= ui->scroll + rows) mut->scroll = ui->sel - rows + 1;
    if (mut->scroll < 0) mut->scroll = 0;
    if (mut->scroll > N_ITEMS - rows) mut->scroll = N_ITEMS - rows > 0 ? N_ITEMS - rows : 0;

    int lx = x0 + 3, vx = x0 + 30, vw = bw - 33;
    for (int r = 0; r < rows && ui->scroll + r < N_ITEMS; r++) {
        int i = ui->scroll + r;
        const struct setting *s = &items[i];
        int y = y0 + 1 + r;
        if (s->t == S_HEADER) {
            attron(COLOR_PAIR(PAIR_HEAD) | A_BOLD);
            mvaddstr(y, x0 + 2, s->label);
            attroff(COLOR_PAIR(PAIR_HEAD) | A_BOLD);
            continue;
        }
        int sel = i == ui->sel;
        char val[256], shown[300];
        get_value(s, cfg, val, sizeof(val));
        if (sel && ui->editing) {
            snprintf(shown, sizeof(shown), "%s▏", ui->buf);
        } else if (!val[0]) {
            snprintf(shown, sizeof(shown), sel ? "‹ — ›" : "  —");
        } else if (s->t == S_BOOL) {
            snprintf(shown, sizeof(shown), "%s", atoi(val) ? "● увімкнено" : "○ вимкнено");
        } else {
            snprintf(shown, sizeof(shown), sel ? "‹ %s ›" : "  %s", val);
        }

        if (sel) attron(A_REVERSE);
        mvhline(y, x0 + 1, ' ', bw - 2);
        mvaddstr(y, lx, s->label);
        int sx = vx;
        if (s->t == S_COLOR && val[0] && has_colors()) {
            init_pair(PAIR_SWATCH + (r % 40), color_index(val), -1);
            attron(COLOR_PAIR(PAIR_SWATCH + (r % 40)));
            mvaddstr(y, vx, strcmp(val, "default") ? "██" : "░░");
            attroff(COLOR_PAIR(PAIR_SWATCH + (r % 40)));
            sx += 3;
        }
        put(y, sx, shown, vw - (sx - vx));
        if (sel) attroff(A_REVERSE);
    }

    /* message (or the key of the selected row) + help */
    const struct setting *s = &items[ui->sel];
    char line[700];
    if (ui->msg[0])
        snprintf(line, sizeof(line), "%s", ui->msg);
    else
        snprintf(line, sizeof(line), "[%s] %s", s->section, s->key);
    const char *help1 = ui->editing ? "Enter зберегти   Esc скасувати" : "↑↓ вибір   ←→ змінити   Shift+←→ ×10   Enter ввести";
    const char *help2 = ui->editing ? "" : "Tab розділ   d типово   e редактор   o закрити";
    attron(COLOR_PAIR(PAIR_DIM));
    for (int k = 4; k >= 2; k--) mvhline(y0 + bh - k, x0 + 1, ' ', bw - 2);
    put(y0 + bh - 4, x0 + 3, line, bw - 6);
    put(y0 + bh - 3, x0 + 3, help1, bw - 6);
    put(y0 + bh - 2, x0 + 3, help2, bw - 6);
    attroff(COLOR_PAIR(PAIR_DIM));
}
