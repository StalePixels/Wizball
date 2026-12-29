/* Main memory: the time, the keys, the sound chip, and the ways into the banks. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "mem/mem.h"
#include "irq/irq.h"
#include "rules/rules.h"
#include "sound/tune.h"
#include "game.h"

volatile uint8_t ticks, sound_now;
uint8_t control = 4;
uint8_t key_row[5], key_bit[5];
view_t view_args;

uint16_t late;                          /* frames that began too late, for the tests */

static uint8_t sixty;
static uint8_t vectors[64];             /* 32 bytes of it, on a multiple of 32 */

/* Everything runs 50 times a second. At 60 Hz each sixth frame does nothing. */
static void frame(void)
{
    static uint8_t sixth;
    uint8_t i;

    if (sixty && ++sixth == 6) {
        sixth = 0;
        return;
    }
    ++ticks;
    if (sound_now) {
        tune_sound(sound_now);
        sound_now = 0;
    }
    tune_frame();
    for (i = 0; i < 11; ++i) {
        z80_outp(0xFFFD, i);
        z80_outp(0xBFFD, ay[i]);
    }
}

void machine_start(void)
{
    sixty = sp_video_is_60hz();
    z80_outp(0xFFFD, 0xFF);             /* the first chip, both sides */
    sp_irq_im2_on((void *)(((uint16_t)vectors + 31) & 0xFFE0), frame);
}

/* A frame that takes too long does not make the game slow: the next one starts
 * at once. More than 4 late ones, after a load, are forgotten. */
void tick_wait(void)
{
    static uint8_t last;

    while (ticks == last) intrinsic_halt();
    ++last;
    if (ticks != last) {
        ++late;
        if ((uint8_t)(ticks - last) > 4) last = ticks;
    }
}

void sound_play(uint8_t n)
{
    if (n) sound_now = n;
}

/* 1 when a key is down: the high byte of its port, and its bit. */
uint8_t key_down(uint8_t row, uint8_t bit)
{
    return !(z80_inp((uint16_t)row << 8 | 0xFE) & bit);
}

uint8_t keys_read(void)
{
    uint8_t i, out = 0;

    if (control == 3) {                 /* Kempston: right and left the other way */
        i = z80_inp(0x001F);
        return (i & 0x1C) | (i >> 1 & 1) | (i & 1) << 1;
    }
    for (i = 0; i < 5; ++i) out = out << 1 | key_down(key_row[i], key_bit[i]);
    return out;
}

void *view_entry(void *what);
void *rules_entry(void *what);

void view(uint8_t what, uint8_t a)
{
    view_args.what = what;
    view_args.a = a;
    sp_far16_ptr(view_entry, 0, SP_BANK16(BANK_VIEW));
}

void view_at(uint8_t what, uint16_t at, uint8_t a, uint8_t x, uint8_t y)
{
    view_args.at = at;
    view_args.x = x;
    view_args.y = y;
    view(what, a);
}

uint8_t rules(uint8_t what)
{
    return (uint8_t)(uint16_t)sp_far16_ptr(rules_entry, (void *)what, SP_BANK16(BANK_RULES));
}

uint8_t rules_rand(void)
{
    static uint16_t seed = 1;

    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (uint8_t)seed ^ ticks;
}
