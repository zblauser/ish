// ALSA kernel interface for one playback-only sound card, so that alsa-lib (aplay, mpv, sox,
// ffmpeg...) works unmodified. Audio goes to a host output (see snd.h).
//
// Struct layouts are the i386 ones with 64-bit time_t, which is what musl's alsa-lib uses.
// mmap of the status/control pages is refused, so alsa-lib falls back to SYNC_PTR.
// Only RW_INTERLEAVED access is offered, so the data buffer is never mapped either.
// The interval arithmetic in hw_refine follows alsa-lib's src/pcm/interval.c.
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "kernel/calls.h"
#include "kernel/errno.h"
#include "kernel/fs.h"
#include "fs/fd.h"
#include "fs/path.h"
#include "fs/poll.h"
#include "fs/snd.h"
#include "util/sync.h"

#define PROTOCOL(major, minor, sub) (((major) << 16) | ((minor) << 8) | (sub))
#define PCM_VERSION PROTOCOL(2, 0, 15)
#define CTL_VERSION PROTOCOL(2, 0, 9)

struct snd_timespec_ {
    sqword_t sec;
    sdword_t nsec;
    sdword_t pad;
} __attribute__((packed));

struct snd_pcm_info_ {
    dword_t device;
    dword_t subdevice;
    sdword_t stream;
    sdword_t card;
    char id[64];
    char name[80];
    char subname[32];
    sdword_t dev_class;
    sdword_t dev_subclass;
    dword_t subdevices_count;
    dword_t subdevices_avail;
    char pad1[16];
    char reserved[64];
} __attribute__((packed));

#define IV_OPENMIN 1
#define IV_OPENMAX 2
#define IV_INTEGER 4
#define IV_EMPTY 8
struct snd_interval_ {
    dword_t min, max;
    dword_t flags;
} __attribute__((packed));

struct snd_mask_ {
    dword_t bits[8];
} __attribute__((packed));

#define PARAM_ACCESS 0
#define PARAM_FORMAT 1
#define PARAM_SUBFORMAT 2
#define NMASKS 3
#define PARAM_SAMPLE_BITS 8
#define PARAM_FRAME_BITS 9
#define PARAM_CHANNELS 10
#define PARAM_RATE 11
#define PARAM_PERIOD_TIME 12
#define PARAM_PERIOD_SIZE 13
#define PARAM_PERIOD_BYTES 14
#define PARAM_PERIODS 15
#define PARAM_BUFFER_TIME 16
#define PARAM_BUFFER_SIZE 17
#define PARAM_BUFFER_BYTES 18
#define PARAM_TICK_TIME 19
#define FIRST_INTERVAL PARAM_SAMPLE_BITS
#define NINTERVALS 12

struct snd_pcm_hw_params_ {
    dword_t flags;
    struct snd_mask_ masks[NMASKS];
    struct snd_mask_ mres[5];
    struct snd_interval_ intervals[NINTERVALS];
    struct snd_interval_ ires[9];
    dword_t rmask;
    dword_t cmask;
    dword_t info;
    dword_t msbits;
    dword_t rate_num;
    dword_t rate_den;
    dword_t fifo_size;
    char sync[16];
    char reserved[48];
} __attribute__((packed));

struct snd_pcm_sw_params_ {
    sdword_t tstamp_mode;
    dword_t period_step;
    dword_t sleep_min;
    dword_t avail_min;
    dword_t xfer_align;
    dword_t start_threshold;
    dword_t stop_threshold;
    dword_t silence_threshold;
    dword_t silence_size;
    dword_t boundary;
    dword_t proto;
    dword_t tstamp_type;
    char reserved[56];
} __attribute__((packed));

struct snd_pcm_status_ {
    sdword_t state;
    char pad1[4];
    struct snd_timespec_ trigger_tstamp;
    struct snd_timespec_ tstamp;
    dword_t appl_ptr;
    dword_t hw_ptr;
    sdword_t delay;
    dword_t avail;
    dword_t avail_max;
    dword_t overrange;
    sdword_t suspended_state;
    dword_t audio_tstamp_data;
    struct snd_timespec_ audio_tstamp;
    struct snd_timespec_ driver_tstamp;
    dword_t audio_tstamp_accuracy;
    char reserved[20];
} __attribute__((packed));

struct snd_pcm_sync_ptr_ {
    dword_t flags;
    char pad1[4];
    union {
        struct {
            sdword_t state;
            sdword_t pad1;
            dword_t hw_ptr;
            dword_t pad2;
            struct snd_timespec_ tstamp;
            sdword_t suspended_state;
            sdword_t pad3;
            struct snd_timespec_ audio_tstamp;
        } __attribute__((packed)) status;
        char reserved[64];
    } s;
    union {
        struct {
            dword_t appl_ptr;
            dword_t avail_min;
        } __attribute__((packed)) control;
        char reserved[64];
    } c;
} __attribute__((packed));
#define SYNC_PTR_HWSYNC 1
#define SYNC_PTR_APPL 2
#define SYNC_PTR_AVAIL_MIN 4

struct snd_xferi_ {
    sdword_t result;
    addr_t buf;
    dword_t frames;
} __attribute__((packed));

struct snd_pcm_channel_info_ {
    dword_t channel;
    sdword_t offset;
    dword_t first;
    dword_t step;
} __attribute__((packed));

struct snd_ctl_card_info_ {
    sdword_t card;
    sdword_t pad;
    char id[16];
    char driver[16];
    char name[32];
    char longname[80];
    char reserved_[16];
    char mixername[80];
    char components[128];
} __attribute__((packed));

struct snd_ctl_elem_list_ {
    dword_t offset;
    dword_t space;
    dword_t used;
    dword_t count;
    addr_t pids;
    char reserved[52];
} __attribute__((packed));

_Static_assert(sizeof(struct snd_pcm_info_) == 288, "snd_pcm_info");
_Static_assert(sizeof(struct snd_pcm_hw_params_) == 604, "snd_pcm_hw_params");
_Static_assert(offsetof(struct snd_pcm_hw_params_, intervals) == 260, "hw_params.intervals");
_Static_assert(offsetof(struct snd_pcm_hw_params_, rmask) == 512, "hw_params.rmask");
_Static_assert(sizeof(struct snd_pcm_sw_params_) == 104, "snd_pcm_sw_params");
_Static_assert(offsetof(struct snd_pcm_sw_params_, boundary) == 36, "sw_params.boundary");
_Static_assert(sizeof(struct snd_pcm_status_) == 128, "snd_pcm_status");
_Static_assert(offsetof(struct snd_pcm_status_, appl_ptr) == 40, "status.appl_ptr");
_Static_assert(offsetof(struct snd_pcm_status_, audio_tstamp) == 72, "status.audio_tstamp");
_Static_assert(sizeof(struct snd_pcm_sync_ptr_) == 136, "snd_pcm_sync_ptr");
_Static_assert(offsetof(struct snd_pcm_sync_ptr_, s.status.hw_ptr) == 16, "sync_ptr.hw_ptr");
_Static_assert(offsetof(struct snd_pcm_sync_ptr_, s.status.tstamp) == 24, "sync_ptr.tstamp");
_Static_assert(offsetof(struct snd_pcm_sync_ptr_, s.status.suspended_state) == 40, "sync_ptr.suspended_state");
_Static_assert(offsetof(struct snd_pcm_sync_ptr_, c.control.avail_min) == 76, "sync_ptr.avail_min");
_Static_assert(sizeof(struct snd_xferi_) == 12, "snd_xferi");
_Static_assert(sizeof(struct snd_ctl_card_info_) == 376, "snd_ctl_card_info");
_Static_assert(sizeof(struct snd_ctl_elem_list_) == 72, "snd_ctl_elem_list");

#define PCM_IOCTL_PVERSION 0x80044100
#define PCM_IOCTL_INFO 0x81204101
#define PCM_IOCTL_TSTAMP 0x40044102
#define PCM_IOCTL_TTSTAMP 0x40044103
#define PCM_IOCTL_USER_PVERSION 0x40044104
#define PCM_IOCTL_HW_REFINE 0xc25c4110
#define PCM_IOCTL_HW_PARAMS 0xc25c4111
#define PCM_IOCTL_HW_FREE 0x00004112
#define PCM_IOCTL_SW_PARAMS 0xc0684113
#define PCM_IOCTL_STATUS 0x80804120
#define PCM_IOCTL_DELAY 0x80044121
#define PCM_IOCTL_HWSYNC 0x00004122
#define PCM_IOCTL_SYNC_PTR 0xc0884123
#define PCM_IOCTL_STATUS_EXT 0xc0804124
#define PCM_IOCTL_CHANNEL_INFO 0x80104132
#define PCM_IOCTL_PREPARE 0x00004140
#define PCM_IOCTL_RESET 0x00004141
#define PCM_IOCTL_START 0x00004142
#define PCM_IOCTL_DROP 0x00004143
#define PCM_IOCTL_DRAIN 0x00004144
#define PCM_IOCTL_PAUSE 0x40044145
#define PCM_IOCTL_REWIND 0x40044146
#define PCM_IOCTL_RESUME 0x00004147
#define PCM_IOCTL_XRUN 0x00004148
#define PCM_IOCTL_FORWARD 0x40044149
#define PCM_IOCTL_WRITEI_FRAMES 0x400c4150
#define PCM_IOCTL_LINK 0x40044160
#define PCM_IOCTL_UNLINK 0x00004161

#define CTL_IOCTL_PVERSION 0x80045500
#define CTL_IOCTL_CARD_INFO 0x81785501
#define CTL_IOCTL_ELEM_LIST 0xc0485510
#define CTL_IOCTL_ELEM_INFO 0xc1105511
#define CTL_IOCTL_ELEM_READ 0xc2c45512
#define CTL_IOCTL_ELEM_WRITE 0xc2c45513
#define CTL_IOCTL_SUBSCRIBE_EVENTS 0xc0045516
#define CTL_IOCTL_HWDEP_NEXT_DEVICE 0xc0045520
#define CTL_IOCTL_PCM_NEXT_DEVICE 0x80045530
#define CTL_IOCTL_PCM_INFO 0xc1205531
#define CTL_IOCTL_PCM_PREFER_SUBDEVICE 0x40045532
#define CTL_IOCTL_RAWMIDI_NEXT_DEVICE 0xc0045540
#define CTL_IOCTL_UMP_NEXT_DEVICE 0xc0045543
#define CTL_IOCTL_POWER_STATE 0x800455d1

#define IOC_SIZE(cmd) (((cmd) >> 16) & 0x3fff)

#define STATE_OPEN 0
#define STATE_SETUP 1
#define STATE_PREPARED 2
#define STATE_RUNNING 3
#define STATE_XRUN 4
#define STATE_DRAINING 5
#define STATE_PAUSED 6

#define ACCESS_RW_INTERLEAVED 3
#define INFO_INTERLEAVED 0x100
#define INFO_BATCH 0x10
#define INFO_BLOCK_TRANSFER 0x10000
#define INFO_PAUSE 0x80000

static const struct snd_output *output;

static struct {
    // order: out_lock, then fd_lock, then lock
    lock_t out_lock; // held around every call into the output
    lock_t fd_lock; // keeps fd alive while snd_pull wakes its pollers
    lock_t lock;
    cond_t cond;

    struct fd *fd;
    void *out; // written with out_lock and lock held

    int state;
    struct snd_config config;
    dword_t buffer_size;
    dword_t boundary;
    char *ring;

    dword_t hw_ptr;
    dword_t appl_ptr;
    dword_t avail_max;
    dword_t avail_min;
    dword_t start_threshold;
    dword_t stop_threshold;

    int tstamp_type;
    struct timespec trigger;
} pcm;

// --- interval arithmetic

struct iv {
    unsigned min, max;
    bool openmin, openmax, integer, empty;
};

static struct iv iv_get(const struct snd_interval_ *g) {
    return (struct iv) {
        .min = g->min, .max = g->max,
        .openmin = g->flags & IV_OPENMIN, .openmax = g->flags & IV_OPENMAX,
        .integer = g->flags & IV_INTEGER, .empty = g->flags & IV_EMPTY,
    };
}

static void iv_put(struct snd_interval_ *g, struct iv i) {
    g->min = i.min;
    g->max = i.max;
    g->flags = (i.openmin ? IV_OPENMIN : 0) | (i.openmax ? IV_OPENMAX : 0) |
        (i.integer ? IV_INTEGER : 0) | (i.empty ? IV_EMPTY : 0);
}

static bool iv_checkempty(const struct iv *i) {
    return i->min > i->max || (i->min == i->max && (i->openmin || i->openmax));
}

static bool iv_single(const struct iv *i) {
    return i->min == i->max || (i->min + 1 == i->max && (i->openmin || i->openmax));
}

static unsigned iv_value(const struct iv *i) {
    if (i->openmin && !i->openmax)
        return i->max;
    return i->min;
}

static bool iv_contains(const struct iv *i, unsigned v) {
    return !i->empty && (v > i->min || (v == i->min && !i->openmin)) &&
        (v < i->max || (v == i->max && !i->openmax));
}

// 1 if changed, 0 if not, _EINVAL if it became empty
static int iv_refine(struct iv *i, const struct iv *v) {
    int changed = 0;
    if (i->empty || v->empty)
        return _EINVAL;
    if (i->min < v->min) {
        i->min = v->min;
        i->openmin = v->openmin;
        changed = 1;
    } else if (i->min == v->min && !i->openmin && v->openmin) {
        i->openmin = true;
        changed = 1;
    }
    if (i->max > v->max) {
        i->max = v->max;
        i->openmax = v->openmax;
        changed = 1;
    } else if (i->max == v->max && !i->openmax && v->openmax) {
        i->openmax = true;
        changed = 1;
    }
    if (!i->integer && v->integer) {
        i->integer = true;
        changed = 1;
    }
    if (i->integer) {
        if (i->openmin) {
            i->min++;
            i->openmin = false;
        }
        if (i->openmax) {
            i->max--;
            i->openmax = false;
        }
    } else if (!i->openmin && !i->openmax && i->min == i->max) {
        i->integer = true;
    }
    if (iv_checkempty(i)) {
        i->empty = true;
        return _EINVAL;
    }
    return changed;
}

static void iv_first(struct iv *i) {
    unsigned last_max = i->max;
    if (iv_single(i))
        return;
    i->max = i->min;
    if (i->openmin)
        i->max++;
    i->openmax = i->openmax && i->max >= last_max;
}

static void iv_last(struct iv *i) {
    unsigned last_min = i->min;
    if (iv_single(i))
        return;
    i->min = i->max;
    if (i->openmax)
        i->min--;
    i->openmin = i->openmin && i->min <= last_min;
}

static unsigned mul32(unsigned a, unsigned b) {
    if (b != 0 && a > UINT_MAX / b)
        return UINT_MAX;
    return a * b;
}

static unsigned muldiv32(unsigned a, unsigned b, unsigned c, unsigned *rem) {
    if (c == 0) {
        *rem = 0;
        return UINT_MAX;
    }
    uint64_t n = (uint64_t) a * b;
    if (n / c > UINT_MAX) {
        *rem = 0;
        return UINT_MAX;
    }
    *rem = n % c;
    return n / c;
}

static struct iv iv_mul(struct iv a, struct iv b) {
    return (struct iv) {
        .min = mul32(a.min, b.min), .openmin = a.openmin || b.openmin,
        .max = mul32(a.max, b.max), .openmax = a.openmax || b.openmax,
        .integer = a.integer && b.integer,
    };
}

// a * k / b, or a / b when k is 1
static struct iv iv_mulkdiv(struct iv a, unsigned k, struct iv b) {
    struct iv c = {};
    unsigned r;
    c.min = muldiv32(a.min, k, b.max, &r);
    c.openmin = r || a.openmin || b.openmax;
    if (b.min > 0) {
        c.max = muldiv32(a.max, k, b.min, &r);
        if (r) {
            c.max++;
            c.openmax = true;
        } else {
            c.openmax = a.openmax || b.openmin;
        }
    } else {
        c.max = UINT_MAX;
    }
    return c;
}

// a * b / k
static struct iv iv_muldivk(struct iv a, struct iv b, unsigned k) {
    struct iv c = {};
    unsigned r;
    c.min = muldiv32(a.min, b.min, k, &r);
    c.openmin = r || a.openmin || b.openmin;
    c.max = muldiv32(a.max, b.max, k, &r);
    if (r) {
        c.max++;
        c.openmax = true;
    } else {
        c.openmax = a.openmax || b.openmax;
    }
    return c;
}

// --- hw params

static const struct {
    int format;
    unsigned physical;
    unsigned significant;
} formats[] = {
    {SND_FORMAT_S16_LE, 16, 16},
    {SND_FORMAT_FLOAT_LE, 32, 32},
    {SND_FORMAT_S32_LE, 32, 32},
    {SND_FORMAT_S24_LE, 32, 24},
    {SND_FORMAT_S24_3LE, 24, 24},
    {SND_FORMAT_U8, 8, 8},
};
#define NFORMATS (sizeof(formats) / sizeof(formats[0]))

static bool mask_test(const struct snd_mask_ *m, unsigned bit) {
    return m->bits[bit / 32] & (1u << (bit % 32));
}

static bool mask_empty(const struct snd_mask_ *m) {
    for (int i = 0; i < 8; i++)
        if (m->bits[i])
            return false;
    return true;
}

static bool mask_single(const struct snd_mask_ *m) {
    int n = 0;
    for (int i = 0; i < 256; i++)
        n += mask_test(m, i);
    return n == 1;
}

static void mask_only(struct snd_mask_ *m, unsigned bit) {
    memset(m, 0, sizeof(*m));
    m->bits[bit / 32] = 1u << (bit % 32);
}

static struct snd_mask_ hw_mask(int param) {
    struct snd_mask_ m = {};
    switch (param) {
        case PARAM_ACCESS:
            mask_only(&m, ACCESS_RW_INTERLEAVED);
            break;
        case PARAM_FORMAT:
            for (unsigned i = 0; i < NFORMATS; i++)
                m.bits[formats[i].format / 32] |= 1u << (formats[i].format % 32);
            break;
        case PARAM_SUBFORMAT:
            mask_only(&m, 0);
            break;
    }
    return m;
}

static struct iv hw_interval(int param) {
    struct iv i = {.min = 0, .max = UINT_MAX};
    switch (param) {
        case PARAM_SAMPLE_BITS: i.min = 8; i.max = 32; i.integer = true; break;
        case PARAM_FRAME_BITS: i.min = 8; i.max = 32 * 8; i.integer = true; break;
        case PARAM_CHANNELS: i.min = 1; i.max = 8; i.integer = true; break;
        case PARAM_RATE: i.min = 8000; i.max = 192000; i.integer = true; break;
        case PARAM_PERIOD_SIZE: i.min = 1; i.integer = true; break;
        case PARAM_PERIOD_BYTES: i.min = 64; i.max = 1 << 21; i.integer = true; break;
        case PARAM_PERIODS: i.min = 2; i.max = 1024; i.integer = true; break;
        case PARAM_BUFFER_SIZE: i.min = 1; i.integer = true; break;
        case PARAM_BUFFER_BYTES: i.min = 128; i.max = 1 << 22; i.integer = true; break;
    }
    return i;
}

#define OP_MUL 0
#define OP_MULKDIV 1
#define OP_MULDIVK 2
static const struct {
    int var, op, a, b;
    unsigned k;
} rules[] = {
    {PARAM_SAMPLE_BITS, OP_MULKDIV, PARAM_FRAME_BITS, PARAM_CHANNELS, 1},
    {PARAM_FRAME_BITS, OP_MUL, PARAM_SAMPLE_BITS, PARAM_CHANNELS, 1},
    {PARAM_FRAME_BITS, OP_MULKDIV, PARAM_PERIOD_BYTES, PARAM_PERIOD_SIZE, 8},
    {PARAM_FRAME_BITS, OP_MULKDIV, PARAM_BUFFER_BYTES, PARAM_BUFFER_SIZE, 8},
    {PARAM_CHANNELS, OP_MULKDIV, PARAM_FRAME_BITS, PARAM_SAMPLE_BITS, 1},
    {PARAM_RATE, OP_MULKDIV, PARAM_PERIOD_SIZE, PARAM_PERIOD_TIME, 1000000},
    {PARAM_RATE, OP_MULKDIV, PARAM_BUFFER_SIZE, PARAM_BUFFER_TIME, 1000000},
    {PARAM_PERIODS, OP_MULKDIV, PARAM_BUFFER_SIZE, PARAM_PERIOD_SIZE, 1},
    {PARAM_PERIOD_SIZE, OP_MULKDIV, PARAM_BUFFER_SIZE, PARAM_PERIODS, 1},
    {PARAM_PERIOD_SIZE, OP_MULKDIV, PARAM_PERIOD_BYTES, PARAM_FRAME_BITS, 8},
    {PARAM_PERIOD_SIZE, OP_MULDIVK, PARAM_PERIOD_TIME, PARAM_RATE, 1000000},
    {PARAM_BUFFER_SIZE, OP_MUL, PARAM_PERIOD_SIZE, PARAM_PERIODS, 1},
    {PARAM_BUFFER_SIZE, OP_MULKDIV, PARAM_BUFFER_BYTES, PARAM_FRAME_BITS, 8},
    {PARAM_BUFFER_SIZE, OP_MULDIVK, PARAM_BUFFER_TIME, PARAM_RATE, 1000000},
    {PARAM_PERIOD_BYTES, OP_MULDIVK, PARAM_PERIOD_SIZE, PARAM_FRAME_BITS, 8},
    {PARAM_BUFFER_BYTES, OP_MULDIVK, PARAM_BUFFER_SIZE, PARAM_FRAME_BITS, 8},
    {PARAM_PERIOD_TIME, OP_MULKDIV, PARAM_PERIOD_SIZE, PARAM_RATE, 1000000},
    {PARAM_BUFFER_TIME, OP_MULKDIV, PARAM_BUFFER_SIZE, PARAM_RATE, 1000000},
};
#define NRULES (sizeof(rules) / sizeof(rules[0]))

static int refine_all(struct snd_mask_ *masks, struct iv *iv, dword_t *changed) {
    for (int m = 0; m < NMASKS; m++) {
        struct snd_mask_ hw = hw_mask(m);
        struct snd_mask_ old = masks[m];
        for (int i = 0; i < 8; i++)
            masks[m].bits[i] &= hw.bits[i];
        if (mask_empty(&masks[m]))
            return _EINVAL;
        if (memcmp(&old, &masks[m], sizeof(old)) != 0)
            *changed |= 1 << m;
    }
    for (int k = 0; k < NINTERVALS; k++) {
        struct iv hw = hw_interval(FIRST_INTERVAL + k);
        int err = iv_refine(&iv[k], &hw);
        if (err < 0)
            return err;
        if (err)
            *changed |= 1 << (FIRST_INTERVAL + k);
    }

    for (int pass = 0; pass < 100; pass++) {
        bool again = false;

        struct iv bits = {.min = UINT_MAX, .max = 0, .integer = true};
        for (unsigned f = 0; f < NFORMATS; f++) {
            if (!mask_test(&masks[PARAM_FORMAT], formats[f].format))
                continue;
            if (!iv_contains(&iv[PARAM_SAMPLE_BITS - FIRST_INTERVAL], formats[f].physical)) {
                masks[PARAM_FORMAT].bits[formats[f].format / 32] &= ~(1u << (formats[f].format % 32));
                *changed |= 1 << PARAM_FORMAT;
                again = true;
                continue;
            }
            if (formats[f].physical < bits.min)
                bits.min = formats[f].physical;
            if (formats[f].physical > bits.max)
                bits.max = formats[f].physical;
        }
        if (mask_empty(&masks[PARAM_FORMAT]))
            return _EINVAL;
        int err = iv_refine(&iv[PARAM_SAMPLE_BITS - FIRST_INTERVAL], &bits);
        if (err < 0)
            return err;
        if (err) {
            *changed |= 1 << PARAM_SAMPLE_BITS;
            again = true;
        }

        for (unsigned r = 0; r < NRULES; r++) {
            struct iv a = iv[rules[r].a - FIRST_INTERVAL];
            struct iv b = iv[rules[r].b - FIRST_INTERVAL];
            struct iv t;
            if (rules[r].op == OP_MUL)
                t = iv_mul(a, b);
            else if (rules[r].op == OP_MULKDIV)
                t = iv_mulkdiv(a, rules[r].k, b);
            else
                t = iv_muldivk(a, b, rules[r].k);
            err = iv_refine(&iv[rules[r].var - FIRST_INTERVAL], &t);
            if (err < 0)
                return err;
            if (err) {
                *changed |= 1 << rules[r].var;
                again = true;
            }
        }
        if (!again)
            return 0;
    }
    return 0;
}

static int hw_refine(struct snd_pcm_hw_params_ *p) {
    struct iv iv[NINTERVALS];
    for (int k = 0; k < NINTERVALS; k++)
        iv[k] = iv_get(&p->intervals[k]);
    dword_t changed = 0;
    int err = refine_all(p->masks, iv, &changed);
    if (err < 0)
        return err;
    for (int k = 0; k < NINTERVALS; k++)
        iv_put(&p->intervals[k], iv[k]);

    p->cmask = changed;
    p->rmask = 0;
    p->info = INFO_INTERLEAVED | INFO_BATCH | INFO_BLOCK_TRANSFER | INFO_PAUSE;
    p->msbits = 0;
    if (mask_single(&p->masks[PARAM_FORMAT]))
        for (unsigned f = 0; f < NFORMATS; f++)
            if (mask_test(&p->masks[PARAM_FORMAT], formats[f].format))
                p->msbits = formats[f].significant;
    p->rate_num = p->rate_den = 0;
    struct iv *rate = &iv[PARAM_RATE - FIRST_INTERVAL];
    if (iv_single(rate)) {
        p->rate_num = iv_value(rate);
        p->rate_den = 1;
    }
    p->fifo_size = 0;
    return 0;
}

// pin every param still open to one value, the way the kernel's snd_pcm_hw_params_choose does
static int hw_choose(struct snd_pcm_hw_params_ *p) {
    static const int order[] = {
        PARAM_ACCESS, PARAM_FORMAT, PARAM_SUBFORMAT, PARAM_CHANNELS, PARAM_RATE,
        PARAM_PERIOD_TIME, PARAM_BUFFER_SIZE, PARAM_TICK_TIME,
    };
    for (unsigned o = 0; o < sizeof(order) / sizeof(order[0]); o++) {
        int param = order[o];
        if (param < NMASKS) {
            struct snd_mask_ *m = &p->masks[param];
            if (param == PARAM_FORMAT) {
                for (unsigned f = 0; f < NFORMATS; f++) {
                    if (mask_test(m, formats[f].format)) {
                        mask_only(m, formats[f].format);
                        break;
                    }
                }
            } else {
                for (unsigned bit = 0; bit < 256; bit++) {
                    if (mask_test(m, bit)) {
                        mask_only(m, bit);
                        break;
                    }
                }
            }
        } else {
            struct iv i = iv_get(&p->intervals[param - FIRST_INTERVAL]);
            if (param == PARAM_BUFFER_SIZE)
                iv_last(&i);
            else
                iv_first(&i);
            iv_put(&p->intervals[param - FIRST_INTERVAL], i);
        }
        int err = hw_refine(p);
        if (err < 0)
            return err;
    }
    return 0;
}

static unsigned param_value(const struct snd_pcm_hw_params_ *p, int param) {
    struct iv i = iv_get(&p->intervals[param - FIRST_INTERVAL]);
    return iv_value(&i);
}

// --- pointers, all modulo boundary

static dword_t ptr_add(dword_t ptr, dword_t n) {
    ptr += n;
    if (ptr >= pcm.boundary)
        ptr -= pcm.boundary;
    return ptr;
}

// frames written and not yet pulled
static dword_t hw_avail(void) {
    sqword_t queued = (sqword_t) pcm.appl_ptr - pcm.hw_ptr;
    if (queued < 0)
        queued += pcm.boundary;
    return queued;
}

// frames of room for writing
static dword_t avail(void) {
    return pcm.buffer_size - hw_avail();
}

static bool output_wanted(int state) {
    return state == STATE_RUNNING || state == STATE_DRAINING || state == STATE_PAUSED;
}

static bool output_playing(int state) {
    return state == STATE_RUNNING || state == STATE_DRAINING;
}

static void now(struct timespec *ts) {
    clock_gettime(pcm.tstamp_type == 0 ? CLOCK_REALTIME : CLOCK_MONOTONIC, ts);
}

static struct snd_timespec_ guest_time(struct timespec ts) {
    return (struct snd_timespec_) {.sec = ts.tv_sec, .nsec = ts.tv_nsec};
}

static void set_state(int state) {
    if (state != pcm.state && (state == STATE_RUNNING || state == STATE_XRUN || pcm.state == STATE_RUNNING))
        now(&pcm.trigger);
    pcm.state = state;
    notify(&pcm.cond);
}

// Bring the output in line with the state: open it for a running, draining or paused stream,
// close it otherwise, and play it only while running or draining. Call with no locks held.
static int output_sync(void) {
    static bool playing;
    int err = 0;
    lock(&pcm.out_lock);
    lock(&pcm.lock);
    int state = pcm.state;
    struct snd_config config = pcm.config;
    void *out = pcm.out;
    if (!output_wanted(state) && out != NULL)
        pcm.out = NULL;
    unlock(&pcm.lock);

    if (!output_wanted(state)) {
        if (out != NULL)
            output->close(out);
        playing = false;
        unlock(&pcm.out_lock);
        return 0;
    }
    if (out == NULL) {
        err = output->open(&config, &out);
        if (err < 0) {
            lock(&pcm.lock);
            set_state(STATE_XRUN);
            unlock(&pcm.lock);
            unlock(&pcm.out_lock);
            return err;
        }
        lock(&pcm.lock);
        pcm.out = out;
        unlock(&pcm.lock);
        playing = false;
    }
    if (output_playing(state) && !playing)
        output->start(out);
    else if (!output_playing(state) && playing)
        output->pause(out);
    playing = output_playing(state);
    unlock(&pcm.out_lock);
    return err;
}

unsigned snd_pull(void *buf, unsigned frames) {
    lock(&pcm.fd_lock);
    lock(&pcm.lock);
    unsigned got = 0;
    unsigned fb = pcm.config.frame_bytes;
    int silence = pcm.config.format == SND_FORMAT_U8 ? 0x80 : 0;
    struct fd *wake = NULL;
    if (pcm.ring != NULL && output_playing(pcm.state)) {
        dword_t queued = hw_avail();
        got = frames < queued ? frames : queued;
        dword_t pos = pcm.hw_ptr % pcm.buffer_size;
        dword_t first = pcm.buffer_size - pos < got ? pcm.buffer_size - pos : got;
        memcpy(buf, pcm.ring + pos * fb, first * fb);
        memcpy((char *) buf + first * fb, pcm.ring, (got - first) * fb);
        pcm.hw_ptr = ptr_add(pcm.hw_ptr, got);
        if (pcm.state == STATE_DRAINING && hw_avail() == 0)
            set_state(STATE_SETUP);
        else if (pcm.state == STATE_RUNNING && avail() >= pcm.stop_threshold)
            set_state(STATE_XRUN);
        if (avail() > pcm.avail_max)
            pcm.avail_max = avail();
        notify(&pcm.cond);
        wake = pcm.fd;
    }
    unlock(&pcm.lock);
    memset((char *) buf + got * fb, silence, (frames - got) * fb);
    if (wake != NULL)
        poll_wakeup(wake, POLL_WRITE);
    unlock(&pcm.fd_lock);
    return got;
}

// --- pcm device

static int pcm_open(struct fd *fd) {
    if (output == NULL)
        return _ENODEV;
    lock(&pcm.fd_lock);
    lock(&pcm.lock);
    int err = 0;
    if (pcm.fd != NULL) {
        err = _EBUSY;
    } else {
        pcm.fd = fd;
        pcm.state = STATE_OPEN;
        pcm.tstamp_type = 0;
    }
    unlock(&pcm.lock);
    unlock(&pcm.fd_lock);
    return err;
}

static void pcm_free_buffer(void) {
    lock(&pcm.lock);
    pcm.state = STATE_OPEN;
    unlock(&pcm.lock);
    output_sync();
    lock(&pcm.lock);
    free(pcm.ring);
    pcm.ring = NULL;
    pcm.buffer_size = 0;
    unlock(&pcm.lock);
}

static int pcm_close(struct fd *UNUSED(fd)) {
    pcm_free_buffer();
    lock(&pcm.fd_lock);
    lock(&pcm.lock);
    pcm.fd = NULL;
    unlock(&pcm.lock);
    unlock(&pcm.fd_lock);
    return 0;
}

static int pcm_hw_params(struct snd_pcm_hw_params_ *p) {
    lock(&pcm.lock);
    int state = pcm.state;
    unlock(&pcm.lock);
    if (state != STATE_OPEN && state != STATE_SETUP && state != STATE_PREPARED)
        return _EBADFD;
    int err = hw_refine(p);
    if (err == 0)
        err = hw_choose(p);
    if (err < 0)
        return err;

    struct snd_config config = {};
    for (unsigned f = 0; f < NFORMATS; f++)
        if (mask_test(&p->masks[PARAM_FORMAT], formats[f].format))
            config.format = formats[f].format;
    config.channels = param_value(p, PARAM_CHANNELS);
    config.rate = param_value(p, PARAM_RATE);
    config.frame_bytes = param_value(p, PARAM_FRAME_BITS) / 8;
    config.period_frames = param_value(p, PARAM_PERIOD_SIZE);
    dword_t buffer_size = param_value(p, PARAM_BUFFER_SIZE);
    if (config.frame_bytes == 0 || buffer_size == 0 || config.period_frames == 0)
        return _EINVAL;
    char *ring = calloc(buffer_size, config.frame_bytes);
    if (ring == NULL)
        return _ENOMEM;

    pcm_free_buffer();
    lock(&pcm.lock);
    pcm.config = config;
    pcm.buffer_size = buffer_size;
    pcm.ring = ring;
    pcm.boundary = buffer_size;
    while (pcm.boundary * 2 <= INT32_MAX - buffer_size)
        pcm.boundary *= 2;
    pcm.hw_ptr = pcm.appl_ptr = pcm.avail_max = 0;
    pcm.avail_min = config.period_frames;
    pcm.start_threshold = 1;
    pcm.stop_threshold = buffer_size;
    pcm.state = STATE_SETUP;
    unlock(&pcm.lock);
    return 0;
}

static int pcm_sw_params(struct snd_pcm_sw_params_ *p) {
    lock(&pcm.lock);
    int err = 0;
    if (pcm.state == STATE_OPEN) {
        err = _EBADFD;
    } else if (p->avail_min == 0) {
        err = _EINVAL;
    } else {
        pcm.avail_min = p->avail_min;
        pcm.start_threshold = p->start_threshold;
        pcm.stop_threshold = p->stop_threshold;
        if (p->proto >= PROTOCOL(2, 0, 12))
            pcm.tstamp_type = p->tstamp_type;
        p->boundary = pcm.boundary;
    }
    unlock(&pcm.lock);
    return err;
}

static void fill_status(struct snd_pcm_status_ *s) {
    struct timespec ts;
    now(&ts);
    memset(s, 0, sizeof(*s));
    s->state = pcm.state;
    s->trigger_tstamp = guest_time(pcm.trigger);
    s->tstamp = guest_time(ts);
    s->appl_ptr = pcm.appl_ptr;
    s->hw_ptr = pcm.hw_ptr;
    if (pcm.state != STATE_OPEN) {
        s->delay = hw_avail();
        if (pcm.out != NULL && output_wanted(pcm.state))
            s->delay += output->delay(pcm.out);
        s->avail = avail();
    }
    s->avail_max = pcm.avail_max > s->avail ? pcm.avail_max : s->avail;
    pcm.avail_max = 0;
}

static int pcm_sync_ptr(struct snd_pcm_sync_ptr_ *p) {
    lock(&pcm.lock);
    int err = 0;
    if (p->flags & SYNC_PTR_HWSYNC && pcm.state == STATE_XRUN)
        err = _EPIPE;
    if (err == 0 && !(p->flags & SYNC_PTR_APPL) && pcm.state != STATE_OPEN) {
        dword_t appl = p->c.control.appl_ptr % (pcm.boundary ? pcm.boundary : 1);
        sqword_t queued = (sqword_t) appl - pcm.hw_ptr;
        if (queued < 0)
            queued += pcm.boundary;
        if (queued > pcm.buffer_size)
            err = _EINVAL;
        else
            pcm.appl_ptr = appl;
    }
    if (err == 0 && !(p->flags & SYNC_PTR_AVAIL_MIN) && p->c.control.avail_min > 0)
        pcm.avail_min = p->c.control.avail_min;
    if (err == 0) {
        struct timespec ts;
        now(&ts);
        memset(&p->s, 0, sizeof(p->s));
        p->s.status.state = pcm.state;
        p->s.status.hw_ptr = pcm.hw_ptr;
        p->s.status.tstamp = guest_time(ts);
        memset(&p->c, 0, sizeof(p->c));
        p->c.control.appl_ptr = pcm.appl_ptr;
        p->c.control.avail_min = pcm.avail_min;
    }
    unlock(&pcm.lock);
    return err;
}

static void start_locked(void) {
    set_state(STATE_RUNNING);
}

static ssize_t pcm_write(struct fd *fd, addr_t buf, dword_t frames) {
    lock(&pcm.lock);
    unsigned fb = pcm.config.frame_bytes;
    dword_t done = 0;
    int err = 0;
    while (done < frames) {
        if (pcm.state == STATE_XRUN) {
            err = _EPIPE;
            break;
        }
        if (pcm.state != STATE_PREPARED && pcm.state != STATE_RUNNING) {
            err = _EBADFD;
            break;
        }
        dword_t room = avail();
        if (room == 0) {
            if (fd->flags & O_NONBLOCK_) {
                err = _EAGAIN;
                break;
            }
            if (pcm.state == STATE_PREPARED) {
                start_locked();
                unlock(&pcm.lock);
                output_sync();
                lock(&pcm.lock);
                continue;
            }
            err = wait_for(&pcm.cond, &pcm.lock, NULL);
            if (err < 0)
                break;
            continue;
        }
        dword_t n = frames - done < room ? frames - done : room;
        dword_t pos = pcm.appl_ptr % pcm.buffer_size;
        dword_t first = pcm.buffer_size - pos < n ? pcm.buffer_size - pos : n;
        if (user_read(buf + done * fb, pcm.ring + pos * fb, first * fb) ||
                user_read(buf + (done + first) * fb, pcm.ring, (n - first) * fb)) {
            err = _EFAULT;
            break;
        }
        pcm.appl_ptr = ptr_add(pcm.appl_ptr, n);
        done += n;
        if (pcm.state == STATE_PREPARED && hw_avail() >= pcm.start_threshold) {
            start_locked();
            unlock(&pcm.lock);
            output_sync();
            lock(&pcm.lock);
        }
    }
    unlock(&pcm.lock);
    if (done > 0)
        return done;
    return err;
}

static int pcm_drain(struct fd *fd) {
    lock(&pcm.lock);
    switch (pcm.state) {
        case STATE_OPEN:
            unlock(&pcm.lock);
            return _EBADFD;
        case STATE_PREPARED:
            set_state(hw_avail() > 0 ? STATE_DRAINING : STATE_SETUP);
            break;
        case STATE_RUNNING:
        case STATE_PAUSED:
            set_state(STATE_DRAINING);
            break;
        case STATE_XRUN:
            set_state(STATE_SETUP);
            break;
    }
    unlock(&pcm.lock);
    output_sync();
    lock(&pcm.lock);
    int err = 0;
    if (pcm.state == STATE_DRAINING && fd->flags & O_NONBLOCK_)
        err = _EAGAIN;
    while (err == 0 && pcm.state == STATE_DRAINING)
        err = wait_for(&pcm.cond, &pcm.lock, NULL);
    unlock(&pcm.lock);
    output_sync();
    return err;
}

// state changes that need no waiting; returns 1 if the output needs syncing
static int pcm_transition(int cmd, dword_t arg) {
    switch (cmd) {
        case PCM_IOCTL_PREPARE:
            if (pcm.state == STATE_OPEN)
                return _EBADFD;
            pcm.hw_ptr = pcm.appl_ptr = pcm.avail_max = 0;
            set_state(STATE_PREPARED);
            return 1;
        case PCM_IOCTL_START:
            if (pcm.state != STATE_PREPARED)
                return _EBADFD;
            if (hw_avail() == 0)
                return _EPIPE;
            start_locked();
            return 1;
        case PCM_IOCTL_DROP:
            if (pcm.state == STATE_OPEN)
                return _EBADFD;
            set_state(STATE_SETUP);
            return 1;
        case PCM_IOCTL_PAUSE:
            if (arg && pcm.state == STATE_RUNNING)
                set_state(STATE_PAUSED);
            else if (!arg && pcm.state == STATE_PAUSED)
                set_state(STATE_RUNNING);
            else
                return _EBADFD;
            return 1;
        case PCM_IOCTL_XRUN:
            if (pcm.state != STATE_RUNNING && pcm.state != STATE_PAUSED && pcm.state != STATE_DRAINING)
                return _EBADFD;
            set_state(STATE_XRUN);
            return 1;
        case PCM_IOCTL_RESET:
            if (pcm.state == STATE_OPEN)
                return _EBADFD;
            pcm.appl_ptr = pcm.hw_ptr;
            return 0;
        case PCM_IOCTL_HWSYNC:
            if (pcm.state == STATE_XRUN)
                return _EPIPE;
            if (pcm.state == STATE_OPEN)
                return _EBADFD;
            return 0;
    }
    return _ENOTTY;
}

static ssize_t pcm_ioctl_size(int cmd) {
    switch ((dword_t) cmd) {
        case PCM_IOCTL_PAUSE:
        case PCM_IOCTL_LINK:
            return 0;
        case PCM_IOCTL_PVERSION: case PCM_IOCTL_INFO: case PCM_IOCTL_TSTAMP:
        case PCM_IOCTL_TTSTAMP: case PCM_IOCTL_USER_PVERSION: case PCM_IOCTL_HW_REFINE:
        case PCM_IOCTL_HW_PARAMS: case PCM_IOCTL_HW_FREE: case PCM_IOCTL_SW_PARAMS:
        case PCM_IOCTL_STATUS: case PCM_IOCTL_STATUS_EXT: case PCM_IOCTL_DELAY:
        case PCM_IOCTL_HWSYNC: case PCM_IOCTL_SYNC_PTR: case PCM_IOCTL_CHANNEL_INFO:
        case PCM_IOCTL_PREPARE: case PCM_IOCTL_RESET: case PCM_IOCTL_START:
        case PCM_IOCTL_DROP: case PCM_IOCTL_DRAIN: case PCM_IOCTL_REWIND:
        case PCM_IOCTL_RESUME: case PCM_IOCTL_XRUN: case PCM_IOCTL_FORWARD:
        case PCM_IOCTL_WRITEI_FRAMES: case PCM_IOCTL_UNLINK:
            return IOC_SIZE((dword_t) cmd);
    }
    return -1;
}

static int pcm_ioctl(struct fd *fd, int cmd, void *arg) {
    int err;
    switch ((dword_t) cmd) {
        case PCM_IOCTL_PVERSION:
            *(dword_t *) arg = PCM_VERSION;
            return 0;
        case PCM_IOCTL_INFO: {
            struct snd_pcm_info_ *info = arg;
            memset(info, 0, sizeof(*info));
            strcpy(info->id, "iSH");
            strcpy(info->name, "iSH");
            strcpy(info->subname, "subdevice #0");
            info->subdevices_count = info->subdevices_avail = 1;
            return 0;
        }
        case PCM_IOCTL_TSTAMP:
        case PCM_IOCTL_USER_PVERSION:
            return 0;
        case PCM_IOCTL_TTSTAMP:
            lock(&pcm.lock);
            pcm.tstamp_type = *(sdword_t *) arg;
            unlock(&pcm.lock);
            return 0;
        case PCM_IOCTL_HW_REFINE:
            return hw_refine(arg);
        case PCM_IOCTL_HW_PARAMS:
            return pcm_hw_params(arg);
        case PCM_IOCTL_HW_FREE:
            pcm_free_buffer();
            return 0;
        case PCM_IOCTL_SW_PARAMS:
            return pcm_sw_params(arg);
        case PCM_IOCTL_STATUS:
        case PCM_IOCTL_STATUS_EXT:
            lock(&pcm.lock);
            fill_status(arg);
            unlock(&pcm.lock);
            return 0;
        case PCM_IOCTL_DELAY:
            lock(&pcm.lock);
            err = 0;
            if (pcm.state == STATE_XRUN)
                err = _EPIPE;
            else if (pcm.state == STATE_OPEN || pcm.state == STATE_SETUP)
                err = _EBADFD;
            else
                *(sdword_t *) arg = hw_avail() + (pcm.out != NULL ? output->delay(pcm.out) : 0);
            unlock(&pcm.lock);
            return err;
        case PCM_IOCTL_SYNC_PTR:
            return pcm_sync_ptr(arg);
        case PCM_IOCTL_CHANNEL_INFO: {
            struct snd_pcm_channel_info_ *info = arg;
            lock(&pcm.lock);
            info->offset = 0;
            info->first = info->channel * pcm.config.frame_bytes * 8 / (pcm.config.channels ? pcm.config.channels : 1);
            info->step = pcm.config.frame_bytes * 8;
            unlock(&pcm.lock);
            return 0;
        }
        case PCM_IOCTL_WRITEI_FRAMES: {
            struct snd_xferi_ *x = arg;
            ssize_t res = pcm_write(fd, x->buf, x->frames);
            if (res < 0)
                return res;
            x->result = res;
            return 0;
        }
        case PCM_IOCTL_DRAIN:
            return pcm_drain(fd);
        case PCM_IOCTL_REWIND:
        case PCM_IOCTL_FORWARD: {
            dword_t *frames = arg;
            lock(&pcm.lock);
            dword_t n = (dword_t) cmd == PCM_IOCTL_REWIND ? hw_avail() : avail();
            if (*frames < n)
                n = *frames;
            if ((dword_t) cmd == PCM_IOCTL_REWIND)
                pcm.appl_ptr = ptr_add(pcm.appl_ptr, pcm.boundary - n);
            else
                pcm.appl_ptr = ptr_add(pcm.appl_ptr, n);
            *frames = n;
            unlock(&pcm.lock);
            return 0;
        }
        case PCM_IOCTL_RESUME:
        case PCM_IOCTL_LINK:
        case PCM_IOCTL_UNLINK:
            return _ENOSYS;
    }
    lock(&pcm.lock);
    err = pcm_transition(cmd, (dword_t) (uintptr_t) arg);
    unlock(&pcm.lock);
    if (err > 0)
        err = output_sync();
    return err;
}

static int pcm_poll(struct fd *UNUSED(fd)) {
    lock(&pcm.lock);
    int types;
    switch (pcm.state) {
        case STATE_PREPARED:
        case STATE_RUNNING:
        case STATE_PAUSED:
            types = avail() >= pcm.avail_min ? POLL_WRITE : 0;
            break;
        case STATE_DRAINING:
            types = 0;
            break;
        default:
            types = POLL_WRITE | POLL_ERR;
    }
    unlock(&pcm.lock);
    return types;
}

static const struct fd_ops pcm_fd_ops = {
    .ioctl_size = pcm_ioctl_size,
    .ioctl = pcm_ioctl,
    .poll = pcm_poll,
    .close = pcm_close,
};

// --- control device

static ssize_t ctl_ioctl_size(int cmd) {
    switch ((dword_t) cmd) {
        case CTL_IOCTL_PVERSION: case CTL_IOCTL_CARD_INFO: case CTL_IOCTL_ELEM_LIST:
        case CTL_IOCTL_ELEM_INFO: case CTL_IOCTL_ELEM_READ: case CTL_IOCTL_ELEM_WRITE:
        case CTL_IOCTL_SUBSCRIBE_EVENTS: case CTL_IOCTL_HWDEP_NEXT_DEVICE:
        case CTL_IOCTL_PCM_NEXT_DEVICE: case CTL_IOCTL_PCM_INFO:
        case CTL_IOCTL_PCM_PREFER_SUBDEVICE: case CTL_IOCTL_RAWMIDI_NEXT_DEVICE:
        case CTL_IOCTL_UMP_NEXT_DEVICE: case CTL_IOCTL_POWER_STATE:
            return IOC_SIZE((dword_t) cmd);
    }
    return -1;
}

static int ctl_ioctl(struct fd *UNUSED(fd), int cmd, void *arg) {
    switch ((dword_t) cmd) {
        case CTL_IOCTL_PVERSION:
            *(dword_t *) arg = CTL_VERSION;
            return 0;
        case CTL_IOCTL_CARD_INFO: {
            struct snd_ctl_card_info_ *info = arg;
            memset(info, 0, sizeof(*info));
            strcpy(info->id, "iSH");
            strcpy(info->driver, "iSH");
            strcpy(info->name, "iSH");
            strcpy(info->longname, "iSH audio output");
            return 0;
        }
        case CTL_IOCTL_ELEM_LIST: {
            struct snd_ctl_elem_list_ *list = arg;
            list->used = list->count = 0;
            return 0;
        }
        case CTL_IOCTL_ELEM_INFO:
        case CTL_IOCTL_ELEM_READ:
        case CTL_IOCTL_ELEM_WRITE:
            return _ENOENT;
        case CTL_IOCTL_SUBSCRIBE_EVENTS:
            if (*(sdword_t *) arg < 0)
                *(sdword_t *) arg = 0;
            return 0;
        case CTL_IOCTL_PCM_NEXT_DEVICE: {
            sdword_t *device = arg;
            *device = *device < 0 ? 0 : -1;
            return 0;
        }
        case CTL_IOCTL_PCM_INFO: {
            struct snd_pcm_info_ *info = arg;
            if (info->device != 0 || info->subdevice != 0)
                return _ENXIO;
            if (info->stream != 0)
                return _ENOENT;
            return pcm_ioctl(NULL, PCM_IOCTL_INFO, arg);
        }
        case CTL_IOCTL_PCM_PREFER_SUBDEVICE:
            return 0;
        case CTL_IOCTL_HWDEP_NEXT_DEVICE:
        case CTL_IOCTL_RAWMIDI_NEXT_DEVICE:
        case CTL_IOCTL_UMP_NEXT_DEVICE:
            *(sdword_t *) arg = -1;
            return 0;
        case CTL_IOCTL_POWER_STATE:
            *(dword_t *) arg = 0;
            return 0;
    }
    return _ENOTTY;
}

static ssize_t ctl_read(struct fd *UNUSED(fd), void *UNUSED(buf), size_t UNUSED(bufsize)) {
    return _EAGAIN;
}

static int ctl_poll(struct fd *UNUSED(fd)) {
    return 0;
}

static const struct fd_ops ctl_fd_ops = {
    .read = ctl_read,
    .ioctl_size = ctl_ioctl_size,
    .ioctl = ctl_ioctl,
    .poll = ctl_poll,
};

static int snd_open(int UNUSED(major), int minor, struct fd *fd) {
    if (output == NULL)
        return _ENODEV;
    switch (minor) {
        case SND_CONTROL_MINOR:
            fd->ops = &ctl_fd_ops;
            return 0;
        case SND_PCM_PLAYBACK_MINOR:
            fd->ops = &pcm_fd_ops;
            return pcm_open(fd);
    }
    return _ENXIO;
}

struct dev_ops snd_dev = {
    .open = snd_open,
};

void snd_setup(const struct snd_output *out) {
    lock_init(&pcm.out_lock);
    lock_init(&pcm.fd_lock);
    lock_init(&pcm.lock);
    cond_init(&pcm.cond);
    output = out;
    generic_mkdirat(AT_PWD, "/dev/snd", 0755);
    generic_mknodat(AT_PWD, "/dev/snd/controlC0", S_IFCHR|0666, dev_make(SND_MAJOR, SND_CONTROL_MINOR));
    generic_mknodat(AT_PWD, "/dev/snd/pcmC0D0p", S_IFCHR|0666, dev_make(SND_MAJOR, SND_PCM_PLAYBACK_MINOR));
}
