#pragma once
#include <fftw3.h>

/* The cavacore part: samples in, smoothed 0..1 band values out. */
struct core {
    int bands, rate, fftsize, framerate;
    double *in, *window;
    fftw_complex *out;
    fftw_plan plan;

    int *lo, *hi;
    double *eq;

    double *mem, *peak, *fall, *prev;
    double sens;
    int sens_init;
    int autosens;
    double noise_reduction;
    double gravity_mod;
};

struct core *core_init(int bands, int rate, int lower, int higher, int framerate, int autosens,
                       double sensitivity, double noise_reduction, double gravity);
void core_execute(struct core *c, const float *samples, double *out, int silence);
void core_destroy(struct core *c);

/* Output stage filters, run after core_execute. */
void monstercat_filter(double *bands, int n, double monstercat, int waves);
