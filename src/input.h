#pragma once
#include <pthread.h>

/* Shared audio state between the input thread and the render loop, like cava's audio_data. */
struct audio {
    pthread_mutex_t lock;
    pthread_t thread;
    int running;

    float *ring;            /* mono samples, newest at ring[(pos - 1) % size] */
    int size;
    int pos;
    int rate;

    volatile int terminate;
    volatile int error;
    char errmsg[300];

    char method[16];
    char source[256];
};

int audio_start(struct audio *a, const char *method, const char *source, int fifo_rate, int ring_size);
void audio_stop(struct audio *a);
/* Copy the newest n samples (oldest first). Returns the sample rate. */
int audio_latest(struct audio *a, float *dst, int n);
