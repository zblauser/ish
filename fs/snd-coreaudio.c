// Sound output through an AudioQueue, for both iOS and macOS. The queue converts the guest's
// format and rate to the hardware's, the same as for any app.
#include <AudioToolbox/AudioToolbox.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include "kernel/errno.h"
#include "fs/snd.h"

#define NBUFFERS 3

struct coreaudio_out {
    AudioQueueRef queue;
    AudioQueueBufferRef buffers[NBUFFERS];
    unsigned chunk;
    unsigned frame_bytes;
    bool primed;
    bool playing;
    atomic_uint unheard;
    atomic_bool closing;
    pthread_mutex_t lock;
    pthread_cond_t idle;
    unsigned queued;
};

static void enqueue(struct coreaudio_out *o, AudioQueueBufferRef buf) {
    unsigned got = snd_pull(buf->mAudioData, o->chunk);
    buf->mAudioDataByteSize = o->chunk * o->frame_bytes;
    buf->mUserData = (void *) (uintptr_t) got;
    atomic_fetch_add(&o->unheard, got);
    if (AudioQueueEnqueueBuffer(o->queue, buf, 0, NULL) != noErr) {
        atomic_fetch_sub(&o->unheard, got);
        pthread_mutex_lock(&o->lock);
        o->queued--;
        pthread_cond_broadcast(&o->idle);
        pthread_mutex_unlock(&o->lock);
    }
}

static void played(void *data, AudioQueueRef UNUSED(queue), AudioQueueBufferRef buf) {
    struct coreaudio_out *o = data;
    atomic_fetch_sub(&o->unheard, (unsigned) (uintptr_t) buf->mUserData);
    if (!atomic_load(&o->closing)) {
        enqueue(o, buf);
        return;
    }
    pthread_mutex_lock(&o->lock);
    o->queued--;
    pthread_cond_broadcast(&o->idle);
    pthread_mutex_unlock(&o->lock);
}

static int coreaudio_open(const struct snd_config *config, void **out) {
    AudioStreamBasicDescription desc = {
        .mSampleRate = config->rate,
        .mFormatID = kAudioFormatLinearPCM,
        .mFramesPerPacket = 1,
        .mChannelsPerFrame = config->channels,
        .mBytesPerFrame = config->frame_bytes,
        .mBytesPerPacket = config->frame_bytes,
    };
    switch (config->format) {
        case SND_FORMAT_U8:
            desc.mBitsPerChannel = 8;
            desc.mFormatFlags = kAudioFormatFlagIsPacked;
            break;
        case SND_FORMAT_S16_LE:
            desc.mBitsPerChannel = 16;
            desc.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
            break;
        case SND_FORMAT_S24_LE:
            desc.mBitsPerChannel = 24;
            desc.mFormatFlags = kAudioFormatFlagIsSignedInteger;
            break;
        case SND_FORMAT_S24_3LE:
            desc.mBitsPerChannel = 24;
            desc.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
            break;
        case SND_FORMAT_S32_LE:
            desc.mBitsPerChannel = 32;
            desc.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
            break;
        case SND_FORMAT_FLOAT_LE:
            desc.mBitsPerChannel = 32;
            desc.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
            break;
        default:
            return _EINVAL;
    }

    struct coreaudio_out *o = calloc(1, sizeof(*o));
    if (o == NULL)
        return _ENOMEM;
    o->frame_bytes = config->frame_bytes;
    o->chunk = config->period_frames;
    if (o->chunk < config->rate / 200)
        o->chunk = config->rate / 200;
    if (o->chunk > config->rate / 20)
        o->chunk = config->rate / 20;
    pthread_mutex_init(&o->lock, NULL);
    pthread_cond_init(&o->idle, NULL);

    if (AudioQueueNewOutput(&desc, played, o, NULL, kCFRunLoopCommonModes, 0, &o->queue) != noErr)
        goto fail;
    for (int i = 0; i < NBUFFERS; i++)
        if (AudioQueueAllocateBuffer(o->queue, o->chunk * o->frame_bytes, &o->buffers[i]) != noErr)
            goto fail_queue;
    *out = o;
    return 0;

fail_queue:
    AudioQueueDispose(o->queue, true);
fail:
    pthread_cond_destroy(&o->idle);
    pthread_mutex_destroy(&o->lock);
    free(o);
    return _EINVAL;
}

static void coreaudio_start(void *out) {
    struct coreaudio_out *o = out;
    if (!o->primed) {
        o->primed = true;
        o->queued = NBUFFERS;
        for (int i = 0; i < NBUFFERS; i++)
            enqueue(o, o->buffers[i]);
    }
    AudioQueueStart(o->queue, NULL);
    o->playing = true;
}

static void coreaudio_pause(void *out) {
    struct coreaudio_out *o = out;
    AudioQueuePause(o->queue);
    o->playing = false;
}

static unsigned coreaudio_delay(void *out) {
    return atomic_load(&((struct coreaudio_out *) out)->unheard);
}

static void coreaudio_close(void *out) {
    struct coreaudio_out *o = out;
    atomic_store(&o->closing, true);
    if (o->playing) {
        struct timespec deadline;
        clock_gettime(CLOCK_REALTIME, &deadline);
        deadline.tv_sec += 2;
        pthread_mutex_lock(&o->lock);
        while (o->queued > 0)
            if (pthread_cond_timedwait(&o->idle, &o->lock, &deadline) != 0)
                break;
        pthread_mutex_unlock(&o->lock);
    }
    AudioQueueDispose(o->queue, true);
    pthread_cond_destroy(&o->idle);
    pthread_mutex_destroy(&o->lock);
    free(o);
}

const struct snd_output snd_coreaudio_output = {
    .open = coreaudio_open,
    .start = coreaudio_start,
    .pause = coreaudio_pause,
    .delay = coreaudio_delay,
    .close = coreaudio_close,
};
