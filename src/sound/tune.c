#include <string.h>
#include "tune.h"

/* The sound data is in one 8K page of the original, 0xC000 to 0xDFFF. */
#ifdef RULES_HOST
extern uint8_t orig_mem[65536];
#define DATA(a) (&orig_mem[(uint16_t)(a)])
#else
#include "../game/orig.h"
#define DATA(a) ORIG_SOUND(a)
#endif
#define WORD(a) ((uint16_t)(*DATA(a) | (uint16_t)*DATA((a) + 1) << 8))

#define T_NOTES 0xC043
#define T_TUNES 0xC987
#define T_EFFECTS 0xD814
#define T_EFFECT_NUMBERS 0xD954 /* one in each 3 bytes */
#define DEPTH 12

enum { UP, DOWN, HOLD, RELEASE, CUT, QUIET };

/* How the pitch moves, 15 bytes in the data: four parts with a number of
 * steps, four changes for each step, a delay, a speed and what comes last. */
typedef struct {
    uint8_t steps[4];
    int16_t change[4];
    uint8_t delay, speed, last;
} bend_t;

/* How the volume moves, 9 bytes in the data. A volume is in eighths. */
typedef struct {
    uint8_t fall, release, tail, sustain, start, peak, rise, gate, speed;
} shape_t;

typedef struct {
    bend_t bend, next_bend;
    shape_t shape, next_shape;
    uint8_t stage, vol_wait;
    uint8_t part, left, bend_wait;
    int16_t step;
    uint16_t pitch, base, next_base;
    uint8_t length[33];         /* the note lengths of the tune, from 1 */
    uint16_t at, stack[DEPTH];
    uint8_t count[DEPTH], depth;
    uint8_t wait, ended;
    int8_t effect;              /* frames that an effect keeps the channel */
} channel_t;

uint8_t ay[14] = { 0, 0, 0, 0, 0, 0, 0, 0x38 };
static channel_t channel[3];
static uint8_t effect_next;

static void bend_read(bend_t *b, uint16_t a)
{
    uint8_t i;

    for (i = 0; i < 4; ++i) {
        b->steps[i] = *DATA(a + i);
        b->change[i] = WORD(a + 4 + 2 * i);
    }
    b->delay = *DATA(a + 12);
    b->speed = *DATA(a + 13);
    b->last = *DATA(a + 14);
}

static void shape_read(shape_t *s, uint16_t a) { memcpy(s, DATA(a), 9); }

/* Starts what the channel has in bend, shape and base. */
static void channel_go(channel_t *c, uint8_t n, uint8_t mix)
{
    uint8_t mask = 9 << n;

    c->stage = UP;
    c->vol_wait = c->shape.speed;
    c->part = 4;
    c->left = c->bend.steps[3];
    c->step = c->bend.change[3];
    c->bend_wait = c->bend.speed;
    c->pitch = c->base;
    ay[7] = (ay[7] & ~mask & 0x3F) | (mask & mix);
}

static void volume(channel_t *c)
{
    shape_t *s = &c->shape;

    if (--c->vol_wait) return;
    c->vol_wait = s->speed;
    switch (c->stage) {
    case UP:
        s->start += s->rise;
        if (s->start >= s->peak) {
            s->start = s->peak;
            s->rise = s->fall;
            c->stage = DOWN;
        }
        break;
    case DOWN:
        s->peak = s->sustain;
        s->start -= s->rise;
        if (s->start < s->sustain) {
            s->start = s->sustain;
            c->stage = HOLD;
        }
        break;
    case HOLD:
        break;
    case RELEASE:
        if (s->start >= s->rise) {
            s->start -= s->rise;
            return;
        }
        /* fall through */
    case CUT:
        s->start = 0;
        c->stage = QUIET;
        return;
    default:
        return;
    }
    if (--s->gate) return;
    s->rise = s->release;
    s->gate = s->tail;
    s->start = s->sustain;
    c->stage = RELEASE;
}

static void pitch(channel_t *c)
{
    bend_t *b = &c->bend;

    if (b->delay && --b->delay) return;
    if (--c->bend_wait) return;
    c->bend_wait = b->speed;
    if (!c->left) return;
    c->pitch += c->step;
    if (--c->left) return;
    if (!c->part) {
        c->part = 3;
        if (!b->last) return;
        if (b->last & 0x80) c->pitch = c->base;
    } else --c->part;
    c->left = b->steps[c->part];
    c->step = b->change[c->part];
}

/* Reads the tune up to its next note. Returns 1 when a note starts.
 *
 * zsdcc warns here that its optimizer changed the flow (110). The switch has all
 * its cases, and test/sound compares every tune. */
#ifdef __SDCC
#pragma save
#pragma disable_warning 110
#endif
static uint8_t tune_read(channel_t *c)
{
    uint8_t v;
    uint16_t a;

    if (--c->wait) return 0;
    for (;;) {
        v = *DATA(c->at++);
        if (v < 0x80) {
            c->wait = c->length[*DATA(c->at++)];
            if (v < 0x68) {
                c->next_base = WORD(T_NOTES + 2 * v);
                return 1;
            }
            if (v > 0x68) c->stage = CUT;
            return 0;
        }
        a = WORD(c->at);
        switch (v >> 1 & 15) {          /* the low bit does not count */
        case 0:
            c->ended = 0xFF;
            return 0;
        case 1:
            v = c->depth - 1;
            c->depth = v;
            c->at = c->stack[v];
            break;
        case 2:
            c->stack[c->depth++] = c->at + 2;
            /* fall through */
        case 3:
            c->at = a;
            break;
        case 4:
            bend_read(&c->next_bend, a);
            c->at += 2;
            break;
        case 5:
            shape_read(&c->next_shape, a);
            c->at += 2;
            break;
        case 6:
            bend_read(&c->next_bend, a);
            shape_read(&c->next_shape, a + 17);
            c->at += 2;
            break;
        case 7:
            memcpy(c->length + 1, DATA(a), 32);
            c->at += 2;
            break;
        case 9:
            c->count[c->depth] = *DATA(c->at++);
            c->stack[c->depth++] = c->at;
            break;
        case 10:
            if (--c->count[c->depth - 1]) c->at = c->stack[c->depth - 1];
            else --c->depth;
            break;
        default:
            c->ended = 0xFF;
            return 0;
        }
    }
}

#ifdef __SDCC
#pragma restore
#endif

static void effect_start(void)
{
    uint8_t v = effect_next, n = v & 3, mix;
    uint16_t a;
    /* A fault of the original: an effect for channel 2 plays on channel 0, with
     * the mixer of channel 2. */
    channel_t *c = &channel[n & 1];

    if (!v) return;
    effect_next = 0;
    a = WORD(T_EFFECTS + ((v & 0xFC) >> 1));
    c->effect = *DATA(a);
    mix = *DATA(a + 1);
    bend_read(&c->bend, WORD(a + 2));
    c->base = WORD(a + 4);
    shape_read(&c->shape, WORD(a + 6));
    ay[6] = *DATA(a + 8);
    channel_go(c, n, mix);
}

void tune_sound(uint8_t n)
{
    uint8_t i;
    channel_t *c = channel;

    if (n >= 13 && n < 22) {
        effect_next = *DATA(T_EFFECT_NUMBERS + 3 * (n - 13));
        return;
    }
    if (n != 3 && (n < 5 || n > 12)) return;
    for (i = 0; i < 3; ++i, ++c) {
        if (n == 3) {
            c->ended = 1;
            c->stage = CUT;
            continue;
        }
        c->at = WORD(T_TUNES + 8 * (n - 5) + 2 * i);
        c->ended = c->effect = c->depth = 0;
        c->wait = 1;
    }
}

void tune_frame(void)
{
    uint8_t i, n, busy = 0;
    channel_t *c = channel;

    for (i = 0; i < 3; ++i, ++c) {
        volume(c);
        ay[8 + i] = c->shape.start >> 3;
        pitch(c);
        ay[2 * i] = c->pitch;
        ay[2 * i + 1] = c->pitch >> 8;
        if (c->ended) continue;
        n = tune_read(c);
        if (--c->effect >= 0) continue;
        c->effect = 0;
        if (n) {
            c->bend = c->next_bend;
            c->shape = c->next_shape;
            c->base = c->next_base;
            channel_go(c, i, 0x38);
            busy = i;
        }
    }
    /* An effect waits for a frame in which channel 2 starts no note. */
    if (busy != 2) effect_start();
}
