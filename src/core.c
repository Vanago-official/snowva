#include "core.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FFTSIZE 4096

struct core *core_init(int bands, int rate, int lower, int higher, int framerate, int autosens,
                       double sensitivity, double noise_reduction, double gravity) {
    struct core *c = calloc(1, sizeof(*c));
    c->bands = bands;
    c->rate = rate;
    c->fftsize = FFTSIZE;
    c->framerate = framerate;
    c->autosens = autosens;
    c->sens = sensitivity / 100.0;
    c->sens_init = autosens;
    c->noise_reduction = noise_reduction / 100.0;

    /* Same falloff tuning as cava: framerate independent, slowed down by noise_reduction. */
    double nr = c->noise_reduction > 0.01 ? c->noise_reduction : 0.01;
    c->gravity_mod = pow(60.0 / framerate, 2.5) * 1.54 / nr;
    if (c->gravity_mod < 1) c->gravity_mod = 1;
    c->gravity_mod *= gravity / 100.0;

    c->in = fftw_malloc(sizeof(double) * c->fftsize);
    c->out = fftw_malloc(sizeof(fftw_complex) * (c->fftsize / 2 + 1));
    c->plan = fftw_plan_dft_r2c_1d(c->fftsize, c->in, c->out, FFTW_ESTIMATE);
    c->window = malloc(sizeof(double) * c->fftsize);
    for (int i = 0; i < c->fftsize; i++) c->window[i] = 0.5 * (1 - cos(2 * M_PI * i / (c->fftsize - 1)));

    c->lo = calloc(bands, sizeof(int));
    c->hi = calloc(bands, sizeof(int));
    c->eq = calloc(bands, sizeof(double));
    c->mem = calloc(bands, sizeof(double));
    c->peak = calloc(bands, sizeof(double));
    c->fall = calloc(bands, sizeof(double));
    c->prev = calloc(bands, sizeof(double));

    /* Log spaced cut-off frequencies; every band gets at least one bin of its own. */
    double binhz = (double)rate / c->fftsize;
    int maxbin = c->fftsize / 2;
    if (higher > rate / 2) higher = rate / 2;
    for (int i = 0; i < bands; i++) {
        double f0 = lower * pow((double)higher / lower, (double)i / bands);
        double f1 = lower * pow((double)higher / lower, (double)(i + 1) / bands);
        int lo = (int)ceil(f0 / binhz);
        int hi = (int)floor(f1 / binhz);
        if (i > 0 && lo <= c->hi[i - 1]) lo = c->hi[i - 1] + 1;
        if (lo > maxbin) lo = maxbin;
        if (hi < lo) hi = lo;
        if (hi > maxbin) hi = maxbin;
        c->lo[i] = lo;
        c->hi[i] = hi;
        double fc = sqrt(f0 * f1);
        /* High frequencies carry less energy: tilt them up, like cava's eq. */
        c->eq[i] = pow(fc, 0.6) / c->fftsize / 40.0;
    }
    return c;
}

void core_execute(struct core *c, const float *samples, double *out, int silence) {
    for (int i = 0; i < c->fftsize; i++) c->in[i] = samples[i] * c->window[i];
    fftw_execute(c->plan);

    int overshoot = 0;
    for (int n = 0; n < c->bands; n++) {
        double sum = 0;
        for (int b = c->lo[n]; b <= c->hi[n]; b++) sum += hypot(c->out[b][0], c->out[b][1]);
        double v = sum / (c->hi[n] - c->lo[n] + 1) * c->eq[n];
        v *= c->sens;

        /* gravity */
        if (v < c->prev[n] && c->noise_reduction > 0.1) {
            v = c->peak[n] * (1.0 - c->fall[n] * c->fall[n] * c->gravity_mod);
            if (v < 0) v = 0;
            c->fall[n] += 0.028;
        } else {
            c->peak[n] = v;
            c->fall[n] = 0;
        }
        c->prev[n] = v;

        /* integral (noise reduction) */
        v = c->mem[n] * c->noise_reduction + v;
        c->mem[n] = v;

        if (v > 1.0) overshoot = 1;
        out[n] = v;
    }

    if (c->autosens) {
        if (overshoot) {
            c->sens *= 0.98;
            c->sens_init = 0;
        } else if (!silence) {
            c->sens *= 1.001;
            if (c->sens_init) c->sens *= 1.1;
        }
    }

    for (int n = 0; n < c->bands; n++) {
        if (out[n] > 1) out[n] = 1;
        if (out[n] < 0) out[n] = 0;
    }
}

void monstercat_filter(double *b, int n, double monstercat, int waves) {
    if (monstercat <= 0 && !waves) return;
    for (int z = 0; z < n; z++) {
        if (waves) {
            for (int m = z - 1, d = 1; m >= 0; m--, d++) {
                double v = b[z] - d * d / 400.0;
                if (v > b[m]) b[m] = v;
            }
            for (int m = z + 1, d = 1; m < n; m++, d++) {
                double v = b[z] - d * d / 400.0;
                if (v > b[m]) b[m] = v;
            }
        } else {
            double base = monstercat * 1.5;
            if (base < 1.01) base = 1.01;
            for (int m = z - 1, d = 1; m >= 0; m--, d++) {
                double v = b[z] / pow(base, d);
                if (v > b[m]) b[m] = v;
            }
            for (int m = z + 1, d = 1; m < n; m++, d++) {
                double v = b[z] / pow(base, d);
                if (v > b[m]) b[m] = v;
            }
        }
    }
}

void core_destroy(struct core *c) {
    if (!c) return;
    fftw_destroy_plan(c->plan);
    fftw_free(c->in);
    fftw_free(c->out);
    free(c->window);
    free(c->lo);
    free(c->hi);
    free(c->eq);
    free(c->mem);
    free(c->peak);
    free(c->fall);
    free(c->prev);
    free(c);
}
