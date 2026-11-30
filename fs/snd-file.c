// Sound output that appends raw guest audio to the file named by ISH_SND_FILE, at the rate a
// real device would play it. For testing without speakers.
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "kernel/errno.h"
#include "fs/snd.h"

struct file_out {
    FILE *file;
    struct snd_config config;
    unsigned chunk;
    char *buf;
    pthread_t thread;
    atomic_bool playing;
    atomic_bool quit;
};

static void *file_thread(void *data) {
    struct file_out *o = data;
    struct timespec tick = {
        .tv_sec = o->chunk / o->config.rate,
        .tv_nsec = (long) ((uint64_t) (o->chunk % o->config.rate) * 1000000000 / o->config.rate),
    };
    while (!atomic_load(&o->quit)) {
        if (atomic_load(&o->playing)) {
            unsigned got = snd_pull(o->buf, o->chunk);
            fwrite(o->buf, o->config.frame_bytes, got, o->file);
        }
        nanosleep(&tick, NULL);
    }
    return NULL;
}

static int file_open(const struct snd_config *config, void **out) {
    const char *path = getenv("ISH_SND_FILE");
    if (path == NULL)
        return _ENODEV;
    struct file_out *o = calloc(1, sizeof(*o));
    if (o == NULL)
        return _ENOMEM;
    o->config = *config;
    o->chunk = config->period_frames;
    if (o->chunk > config->rate / 50)
        o->chunk = config->rate / 50;
    if (o->chunk == 0)
        o->chunk = 1;
    o->buf = malloc((size_t) o->chunk * config->frame_bytes);
    o->file = fopen(path, "ab");
    if (o->buf == NULL || o->file == NULL) {
        if (o->file)
            fclose(o->file);
        free(o->buf);
        free(o);
        return _EIO;
    }
    if (pthread_create(&o->thread, NULL, file_thread, o) != 0) {
        fclose(o->file);
        free(o->buf);
        free(o);
        return _ENOMEM;
    }
    *out = o;
    return 0;
}

static void file_start(void *out) {
    atomic_store(&((struct file_out *) out)->playing, true);
}

static void file_pause(void *out) {
    atomic_store(&((struct file_out *) out)->playing, false);
}

static unsigned file_delay(void *UNUSED(out)) {
    return 0;
}

static void file_close(void *out) {
    struct file_out *o = out;
    atomic_store(&o->quit, true);
    pthread_join(o->thread, NULL);
    fclose(o->file);
    free(o->buf);
    free(o);
}

const struct snd_output snd_file_output = {
    .open = file_open,
    .start = file_start,
    .pause = file_pause,
    .delay = file_delay,
    .close = file_close,
};
