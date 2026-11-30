#ifndef FS_SND_H
#define FS_SND_H
#include <stdbool.h>
#include "fs/dev.h"

// ALSA sound card 0: /dev/snd/controlC0 and /dev/snd/pcmC0D0p (playback only)
#define SND_MAJOR 116
#define SND_CONTROL_MINOR 0
#define SND_PCM_PLAYBACK_MINOR 16

#define SND_FORMAT_U8 1
#define SND_FORMAT_S16_LE 2
#define SND_FORMAT_S24_LE 6
#define SND_FORMAT_S32_LE 10
#define SND_FORMAT_FLOAT_LE 14
#define SND_FORMAT_S24_3LE 32

struct snd_config {
    int format; // SND_FORMAT_*
    unsigned channels;
    unsigned rate;
    unsigned frame_bytes;
    unsigned period_frames;
};

// A host audio output. It plays what snd_pull gives it, from a thread of its own, between start
// and pause. The device never calls open, start, pause or close with its lock held, nor two at once.
struct snd_output {
    int (*open)(const struct snd_config *config, void **out);
    void (*start)(void *out);
    void (*pause)(void *out);
    // frames pulled but not heard yet; called with the device lock held, so it must not block
    unsigned (*delay)(void *out);
    // let pulled audio finish, then free; snd_pull is never called for this output again
    void (*close)(void *out);
};

// Fills buf with up to frames frames of guest audio and pads it with silence.
// Returns how many frames were guest audio.
unsigned snd_pull(void *buf, unsigned frames);

// Install an output and create the device nodes. Call once at boot, after the root is mounted.
void snd_setup(const struct snd_output *output);

extern struct dev_ops snd_dev;

extern const struct snd_output snd_file_output;
#if __APPLE__
extern const struct snd_output snd_coreaudio_output;
#endif

#endif
