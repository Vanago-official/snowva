#include "input.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <pulse/error.h>
#include <pulse/simple.h>

#define CHUNK 512 /* frames per read */

static void push(struct audio *a, const float *mono, int n) {
    pthread_mutex_lock(&a->lock);
    for (int i = 0; i < n; i++) {
        a->ring[a->pos] = mono[i];
        a->pos = (a->pos + 1) % a->size;
    }
    pthread_mutex_unlock(&a->lock);
}

static void fail(struct audio *a, const char *fmt, const char *detail) {
    snprintf(a->errmsg, sizeof(a->errmsg), fmt, detail);
    a->error = 1;
}

static void *pulse_thread(void *arg) {
    struct audio *a = arg;
    pa_sample_spec ss = {.format = PA_SAMPLE_FLOAT32LE, .rate = 44100, .channels = 2};
    pa_buffer_attr attr = {
        .maxlength = (uint32_t)-1,
        .fragsize = CHUNK * 2 * sizeof(float),
    };
    const char *dev = strcmp(a->source, "auto") ? a->source : "@DEFAULT_MONITOR@";
    int err;
    pa_simple *s = pa_simple_new(NULL, "snowva", PA_STREAM_RECORD, dev, "snowva audio visualizer", &ss,
                                 NULL, &attr, &err);
    if (!s) {
        fail(a, "pulse: cannot open source: %s", pa_strerror(err));
        return NULL;
    }
    pthread_mutex_lock(&a->lock);
    a->rate = ss.rate;
    pthread_mutex_unlock(&a->lock);

    float buf[CHUNK * 2], mono[CHUNK];
    while (!a->terminate) {
        if (pa_simple_read(s, buf, sizeof(buf), &err) < 0) {
            fail(a, "pulse: read failed: %s", pa_strerror(err));
            break;
        }
        for (int i = 0; i < CHUNK; i++) mono[i] = 0.5f * (buf[2 * i] + buf[2 * i + 1]);
        push(a, mono, CHUNK);
    }
    pa_simple_free(s);
    return NULL;
}

static void *fifo_thread(void *arg) {
    struct audio *a = arg;
    int16_t buf[CHUNK * 2];
    float mono[CHUNK];
    int fd = -1;

    while (!a->terminate) {
        if (fd < 0) {
            fd = open(a->source, O_RDONLY | O_NONBLOCK);
            if (fd < 0) {
                fail(a, "fifo: cannot open %s", a->source);
                return NULL;
            }
        }
        struct pollfd p = {.fd = fd, .events = POLLIN};
        int r = poll(&p, 1, 100);
        if (r <= 0) continue;
        ssize_t n = read(fd, buf, sizeof(buf));
        if (n == 0) { /* writer went away: wait for the next one */
            close(fd);
            fd = -1;
            nanosleep(&(struct timespec){0, 100000000}, NULL);
            continue;
        }
        if (n < 0) {
            if (errno == EAGAIN || errno == EINTR) continue;
            break;
        }
        int frames = n / (2 * sizeof(int16_t));
        for (int i = 0; i < frames; i++) mono[i] = (buf[2 * i] + buf[2 * i + 1]) / 65536.0f;
        push(a, mono, frames);
    }
    if (fd >= 0) close(fd);
    return NULL;
}

int audio_start(struct audio *a, const char *method, const char *source, int fifo_rate, int ring_size) {
    memset(a, 0, sizeof(*a));
    pthread_mutex_init(&a->lock, NULL);
    a->size = ring_size;
    a->ring = calloc(ring_size, sizeof(float));
    a->rate = fifo_rate;
    snprintf(a->method, sizeof(a->method), "%s", method);
    snprintf(a->source, sizeof(a->source), "%s", source);

    void *(*fn)(void *) = strcmp(method, "fifo") ? pulse_thread : fifo_thread;
    if (pthread_create(&a->thread, NULL, fn, a)) return -1;
    a->running = 1;
    return 0;
}

void audio_stop(struct audio *a) {
    if (!a->running) return;
    a->terminate = 1;
    pthread_join(a->thread, NULL);
    a->running = 0;
    free(a->ring);
    a->ring = NULL;
    pthread_mutex_destroy(&a->lock);
}

int audio_latest(struct audio *a, float *dst, int n) {
    pthread_mutex_lock(&a->lock);
    int start = (a->pos - n + a->size * 2) % a->size;
    for (int i = 0; i < n; i++) dst[i] = a->ring[(start + i) % a->size];
    int rate = a->rate;
    pthread_mutex_unlock(&a->lock);
    return rate;
}
