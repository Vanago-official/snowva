#define _XOPEN_SOURCE_EXTENDED
#define _GNU_SOURCE
#include <locale.h>
#include <math.h>
#include <ncurses.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "config.h"
#include "core.h"
#include "input.h"
#include "settings.h"
#include "snow.h"

#define VERSION "0.1.0"
#define RING 16384

static volatile sig_atomic_t quit_flag, reload_flag;
static void on_quit(int sig) { (void)sig; quit_flag = 1; }
static void on_reload(int sig) { (void)sig; reload_flag = 1; }

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static time_t mtime_of(const char *path) {
    struct stat st;
    return stat(path, &st) ? 0 : st.st_mtime;
}

/* Leave curses, run $VISUAL / $EDITOR (nano or vi if unset) on the config, come back. */
static void open_config(const char *path) {
    const char *ed = getenv("VISUAL");
    if (!ed || !*ed) ed = getenv("EDITOR");
    if (!ed || !*ed) ed = access("/usr/bin/nano", X_OK) == 0 ? "nano" : "vi";

    def_prog_mode();
    endwin();
    signal(SIGINT, SIG_IGN); /* Ctrl+C belongs to the editor now */
    pid_t pid = fork();
    if (pid == 0) {
        signal(SIGINT, SIG_DFL);
        execlp("sh", "sh", "-c", "exec $0 \"$1\"", ed, path, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) waitpid(pid, NULL, 0);
    signal(SIGINT, on_quit);
    reset_prog_mode();
    clearok(stdscr, TRUE);
    refresh();
}

static void usage(void) {
    printf("Usage: snowva [options]\n"
           "snowva — console snowfall, built like cava. Can also react to sound.\n\n"
           "Options:\n"
           "  -p path   path to config file (default ~/.config/snowva/config)\n"
           "  -v        print version\n"
           "  -h        print this help\n\n"
           "Keys while running:\n"
           "  up / down       more / less snow\n"
           "  left / right    wind to the left / right\n"
           "  + / -           audio sensitivity (with [audio] enable = 1)\n"
           "  c               clear drifts\n"
           "  o               settings (changes apply live and are saved)\n"
           "  e               open config in $VISUAL / $EDITOR\n"
           "  r               reload config\n"
           "  q or ESC        quit\n");
}

static int audio_changed(const struct config *a, const struct config *b) {
    return a->audio != b->audio || strcmp(a->method, b->method) || strcmp(a->source, b->source) ||
           a->sample_rate != b->sample_rate;
}

int main(int argc, char **argv) {
    setlocale(LC_ALL, "");
    char path[1024];
    config_default_path(path, sizeof(path));

    int opt;
    while ((opt = getopt(argc, argv, "p:vh")) != -1) {
        switch (opt) {
        case 'p': snprintf(path, sizeof(path), "%s", optarg); break;
        case 'v': printf("snowva " VERSION "\n"); return 0;
        case 'h': usage(); return 0;
        default: usage(); return 1;
        }
    }

    struct config cfg;
    char err[512];
    if (config_load(&cfg, path, err, sizeof(err))) {
        fprintf(stderr, "snowva: %s\n", err);
        return 1;
    }

    struct audio audio = {0};
    if (cfg.audio && audio_start(&audio, cfg.method, cfg.source, cfg.sample_rate, RING)) {
        fprintf(stderr, "snowva: cannot start audio thread\n");
        return 1;
    }

    signal(SIGINT, on_quit);
    signal(SIGTERM, on_quit);
    signal(SIGUSR1, on_reload);

    initscr();
    cbreak();
    noecho();
    curs_set(0);
    nodelay(stdscr, TRUE);
    keypad(stdscr, TRUE);
    set_escdelay(25);
    draw_init_colors(&cfg);

    srand(time(NULL));
    struct snow snow = {0};
    struct core *core = NULL;
    int core_bands = 0, core_rate = 0;
    float *samples = malloc(sizeof(float) * RING);
    double *bands = NULL, *level = NULL;
    int level_w = 0;

    double wind_extra = 0, density_mul = 1, sens_mul = 1;
    char status[600] = "";
    double status_until = 0;
    time_t cfg_mtime = mtime_of(path);
    double last_cfg_check = now();
    double last = now();
    char fatal[300] = "";
    struct settings_ui ui = {0};
    struct config prev_cfg = cfg;
    int reapply = 0;

    while (!quit_flag) {
        double t0 = now();
        int h, w;
        getmaxyx(stdscr, h, w);
        if (w != snow.w || h != snow.h) snow_resize(&snow, &cfg, w, h);

        /* keys */
        wint_t wc;
        int r;
        while ((r = get_wch(&wc)) != ERR) {
            int is_key = r == KEY_CODE_YES;
            int ch = (int)wc;
            if (ui.open) {
                int res = settings_key(&ui, &cfg, path, ch, is_key);
                if (res == SETTINGS_CHANGED) {
                    /* our own save must not look like an outside edit */
                    cfg_mtime = mtime_of(path);
                    reapply = 1;
                } else if (res == SETTINGS_EDITOR) {
                    open_config(path);
                    reload_flag = 1;
                    last = now();
                }
                continue;
            }
            if (is_key) {
                switch (ch) {
                case KEY_LEFT: wind_extra -= 1; break;
                case KEY_RIGHT: wind_extra += 1; break;
                case KEY_UP: density_mul *= 1.25; break;
                case KEY_DOWN: density_mul /= 1.25; break;
                }
                if (ch == KEY_LEFT || ch == KEY_RIGHT) {
                    snprintf(status, sizeof(status), " wind %+.1f ", cfg.wind + wind_extra);
                    status_until = t0 + 1.5;
                } else if (ch == KEY_UP || ch == KEY_DOWN) {
                    snprintf(status, sizeof(status), " snow %.3f ", cfg.density * density_mul);
                    status_until = t0 + 1.5;
                }
                continue;
            }
            switch (ch) {
            case 'q': case 'Q': case 27: quit_flag = 1; break;
            case 'r': case 'R': reload_flag = 1; break;
            case 'c': case 'C': snow_clear_drifts(&snow); break;
            case 'o': case 'O': settings_open(&ui); break;
            case 'e': case 'E':
                open_config(path);
                reload_flag = 1;
                last = now(); /* no time jump after the editor */
                break;
            case '+': case '=': sens_mul *= 1.1; if (core) core->sens *= 1.1; break;
            case '-': case '_': sens_mul /= 1.1; if (core) core->sens /= 1.1; break;
            }
        }

        /* live config, like cava's live-config */
        if (cfg.live_config && t0 - last_cfg_check > 1.0) {
            last_cfg_check = t0;
            time_t m = mtime_of(path);
            if (m != cfg_mtime) {
                cfg_mtime = m;
                reload_flag = 1;
            }
        }
        if (reload_flag) {
            reload_flag = 0;
            struct config next;
            if (config_load(&next, path, err, sizeof(err))) {
                snprintf(status, sizeof(status), " config error: %s ", err);
                status_until = t0 + 5;
            } else {
                prev_cfg = cfg;
                cfg = next;
                reapply = 1;
                snprintf(status, sizeof(status), " config reloaded ");
                status_until = t0 + 1.5;
            }
        }
        /* Apply a changed cfg: audio thread, fft core, colors. prev_cfg is what is running now. */
        if (reapply) {
            reapply = 0;
            if (audio_changed(&prev_cfg, &cfg)) {
                audio_stop(&audio);
                if (cfg.audio) audio_start(&audio, cfg.method, cfg.source, cfg.sample_rate, RING);
            }
            prev_cfg = cfg;
            core_destroy(core);
            core = NULL;
            draw_init_colors(&cfg);
        }

        /* audio: the cava pipeline, samples -> fft -> smoothed bands -> per column level */
        double *lvl = NULL;
        if (cfg.audio && audio.running) {
            if (audio.error) {
                snprintf(fatal, sizeof(fatal), "%s", audio.errmsg);
                break;
            }
            int nb = cfg.bands ? cfg.bands : w / cfg.band_width;
            if (nb < 1) nb = 1;
            if (nb > 512) nb = 512;
            int rate = audio_latest(&audio, samples, 4096);
            if (!core || nb != core_bands || rate != core_rate) {
                core_destroy(core);
                core = core_init(nb, rate, cfg.lower_cutoff_freq, cfg.higher_cutoff_freq, cfg.framerate,
                                 cfg.autosens, cfg.sensitivity * sens_mul, cfg.noise_reduction, cfg.gravity);
                core_bands = nb;
                core_rate = rate;
                bands = realloc(bands, sizeof(double) * nb);
            }
            float peak = 0;
            for (int i = 0; i < 4096; i++) peak = fmaxf(peak, fabsf(samples[i]));
            core_execute(core, samples, bands, peak < 1e-5f);
            monstercat_filter(bands, nb, cfg.monstercat, cfg.waves);

            if (level_w != w) {
                level = realloc(level, sizeof(double) * w);
                level_w = w;
            }
            for (int x = 0; x < w; x++) level[x] = bands[(long)x * nb / w];
            lvl = level;
        }

        double dt = t0 - last;
        last = t0;
        if (dt > 0.1) dt = 0.1;
        snow_update(&snow, &cfg, lvl, dt, wind_extra, density_mul);
        draw_frame(&snow, &cfg, t0 < status_until && !ui.open ? status : NULL);
        if (ui.open) settings_draw(&ui, &cfg, path);
        refresh();

        double frame = 1.0 / cfg.framerate;
        double left = frame - (now() - t0);
        if (left > 0) {
            struct timespec ts = {(time_t)left, (long)((left - (time_t)left) * 1e9)};
            nanosleep(&ts, NULL);
        }
    }

    endwin();
    audio_stop(&audio);
    core_destroy(core);
    snow_free(&snow);
    free(samples);
    free(bands);
    free(level);
    if (*fatal) {
        fprintf(stderr, "snowva: %s\n", fatal);
        return 1;
    }
    return 0;
}
