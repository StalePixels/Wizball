/* The way through the game: menu, balls, levels, the lab, the end. */
#include <stdint.h>
#include <string.h>

#include "../rules/rules.h"
#include "../game/game.h"
#include "../view/art.h"
#include "flow.h"

/* The texts of the original. */
#define TX_LAB 0xA265
#define TX_GO 0xA27D
#define TX_OPTIONS 0xA295
#define TX_READY 0xA2A3
#define TX_CHOOSE 0xA2EC
#define TX_CORRECT 0xA338
#define TX_SOFTWARE 0xA346
#define TX_GRAPHICS 0xA364
#define TX_OVER 0xA37F
#define TX_WON 0xA389
#define T_LETTERS 0xA577        /* the letter of each key */

static void text(uint16_t at, uint8_t x, uint8_t y) { view_at(V_TEXT, at, 0, x, y); }
static void wait(uint16_t n) { for (; n; --n) tick_wait(); }

static void sound_send(void)
{
    sound_play(sound);
    sound = 0;
}

static uint8_t fire(void) { return keys_read() & K_FIRE; }

static void fire_wait_new(void)
{
    while (fire()) tick_wait();
    while (!fire()) tick_wait();
}

/* ---- the menu ---- */

/* Any key: its place in the original's table of letters, or 0xFF. */
static uint8_t key_any(uint8_t *row, uint8_t *bit)
{
    static const uint8_t rows[8] = { 0xFE, 0xFD, 0xFB, 0xF7, 0xEF, 0xDF, 0xBF, 0x7F };
    uint8_t i, k;

    for (i = 0; i < 8; ++i)
        for (k = 0; k < 5; ++k)
            if (key_down(rows[i], 1 << k)) {
                *row = rows[i];
                *bit = 1 << k;
                return i * 5 + k;
            }
    return 0xFF;
}

static uint8_t key_new(uint8_t *row, uint8_t *bit)
{
    uint8_t k;

    while (key_any(row, bit) != 0xFF) tick_wait();
    while ((k = key_any(row, bit)) == 0xFF) tick_wait();
    return k;
}

static void menu_show(void)
{
    static const uint16_t at[5] = { 0xA2C7, 0xA2D4, 0xA2E1, 0xA2BC, 0xA2AE };
    uint8_t i;

    view(V_TITLE, 0);
    text(TX_OPTIONS, 0x50, 0x38);
    for (i = 0; i < 5; ++i) text(at[i], 0x50, 0x48 + (i << 3));
    text(TX_SOFTWARE, 0x10, 0xB0);
    text(TX_GRAPHICS, 0x18, 0xB8);
}

/* Left, right, down, up, fire. Each key counts once. */
static void keys_choose(void)
{
    static const uint16_t name[5] = { 0xA2FA, 0xA307, 0xA314, 0xA31F, 0xA32A };
    uint8_t i, k, j, row, bit, n;

again:
    view(V_TITLE, 0);
    text(TX_CHOOSE, 0x50, 0x38);
    for (i = 0; i < 5; ++i) text(name[i], 0x50, 0x48 + (i << 3));
    for (i = 0; i < 5; ) {
        k = key_new(&row, &bit);
        for (j = 0; j < i; ++j)
            if (key_row[4 - j] == row && key_bit[4 - j] == bit) break;
        if (j < i) continue;
        key_row[4 - i] = row;
        key_bit[4 - i] = bit;
        view_at(V_CHAR, 0, ORIG(T_LETTERS + k), 0x98, 0x48 + (i << 3));
        ++i;
    }
    text(TX_CORRECT, 0x50, 0x38);
    for (;;) {
        n = ORIG(T_LETTERS + key_new(&row, &bit));
        if (n == 'N') goto again;
        if (n == 'Y') return;
    }
}

static void keys_from(uint16_t a)
{
    uint8_t i;

    for (i = 0; i < 5; ++i) {
        key_row[i] = ORIG(a++);
        key_bit[i] = ORIG(a++);
    }
}

static void menu(void)
{
    uint8_t i;

    keys_from(0xA3A2);
    menu_show();
    sound_play(S_TUNE_MENU);
    for (;;) {
        tick_wait();
        for (i = 0; i < 5 && !key_down(0xF7, 1 << i); ++i)
            ;
        if (i == 5) continue;
        if (i < 4) break;
        while (key_down(0xF7, 0x10)) tick_wait();
        keys_choose();                  /* choice 4 has them, as in the original */
        menu_show();
    }
    control = i + 1;
    if (i == 0) keys_from(0xA3AC);
    if (i == 1) keys_from(0xA3B6);
    sound_play(S_STOP);
    wait(2);
}

static void ready(void)
{
    view(V_CLEAR, 0);
    text(TX_READY, 0x48, 0x50);
    text(TX_SOFTWARE, 0x10, 0xB0);
    text(TX_GRAPHICS, 0x18, 0xB8);
    sound_play(S_TUNE_READY);
    fire_wait_new();
    while (fire()) tick_wait();
    sound_play(S_STOP);
    wait(2);
}

/* ---- a ball ---- */

static void ball_appears(void)
{
    uint8_t i;

    for (i = 0; i <= 16; ++i) {
        view(V_APPEAR, i);
        wait(4);
    }
}

static void level_in(void)
{
    rules(RU_LEVEL);
    view(V_LEVEL, 0);
}

/* The ball comes out of a pipe, and not from nothing. */
static void level_pipe(void)
{
    uint8_t i;

    level_in();
    sound_play(S_TUNNEL);
    for (i = 1; i <= 33; ++i) {
        view(V_PIPE, i);
        tick_wait();
    }
    for (i = 0xA0; i != BALL_X; i -= 2) {
        view(V_OUT, i);
        wait(2);
    }
    view(V_OUT, BALL_X);
    for (i = 33; i; ) {
        view(V_PIPE, --i);
        tick_wait();
    }
}

static void tunnel(void)
{
    uint8_t i;

    for (i = 0; i < 26; ++i) {
        view(V_SINK, i);
        wait(i & 3 ? 2 : 1);
    }
    level_pipe();
}

/* Three full cauldrons. Returns 1 when the game is won. */
static uint8_t lab(void)
{
    uint8_t n = 0, k, was = 0xFF, taken = 0;

    rules(RU_LAB_IN);
    rules(RU_PEARL);
    view(V_CLEAR, 0);
    text(TX_LAB, 0x10, 0x10);
    sound_play(S_TUNE_LAB);
    view(V_PANEL, 0);
    view_at(V_PIC, ART_POT0 / 64, 24, 0x68, 0x78);
    for (;;) {
        tick_wait();
        n = (n + 1) & 31;
        if (!(n & 15)) {                /* two pictures in turn */
            k = n >> 4;
            view_at(V_PIC, ART_WIZARD0 / 64 + 18 * k, 24, 0x80, 0x60);
            view_at(V_PIC, ART_WIZARD0 / 64 + 18 * k + 9, 24, 0x80, 0x78);
            view_at(V_PIC, ART_LABCAT0 / 64 + 9 * k, 24, 0x30, 0x78);
            if (!k) {
                if (!rules(RU_POUR)) break;
                view(V_CHANGE, 0);
            }
        }
        k = keys_read();
        if (k == was) continue;
        was = k;
        if (taken) continue;
        if (k & K_DOWN) {
            rules(RU_PEARL);
            view(V_CHANGE, 0);
        }
        if (k & K_FIRE) {
            rules(RU_LAB_TAKE);
            taken = 1;
            view(V_CHANGE, 0);
            text(TX_GO, 0x10, 0x10);
        }
    }
    sound_play(S_STOP);
    wait(2);
    return rules(RU_LAB_OUT);
}

static void game_over(void)
{
    if (won) text(TX_WON, 0x38, 0x50);
    else text(TX_OVER, 0x48, 0x50);
    sound_play(S_TUNE_OVER);
    wait(400);
    fire_wait_new();
    ready();
    rules(RU_NEW_GAME);
    rules(RU_LIVES_DOWN);
    level_in();
    ball_appears();
}

static void ball_lost(void)
{
    sound_send();
    view(V_FRAME, 2);
    wait(100);
    if (!lives) {
        game_over();
        return;
    }
    --lives;
    rules(RU_LIVES_DOWN);
    level_in();
    ball_appears();
}

/* Two frames. `first`: the first game starts after the enemies' part. */
static void pass(uint8_t first)
{
    if (!first && rules(RU_ENEMIES) == R_DEAD) {
        ball_lost();
        return;
    }
    keys = keys_read();
    if (rules(RU_STEP1) == R_TUNNEL) {
        sound_send();
        tunnel();
        return;
    }
    view(V_FRAME, 1);
    tick_wait();
    keys = keys_read();
    if (rules(RU_STEP2) == R_FULL) {
        if (lab()) game_over();
        else level_pipe();
        return;
    }
    rules(RU_FIRE);
    sound_send();
    view(V_FRAME, 2);
    tick_wait();
}

void *flow_run(void)
{
    view(V_START, 0);
    menu();
    ready();
    rules(RU_FIRST);
    view(V_LEVEL, 0);
    ball_appears();
    pass(1);
    for (;;) pass(0);
}
