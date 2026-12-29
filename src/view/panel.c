/* The panel on the tilemap: 40 x 32 cells of 4-bit tiles. The map is in page 11
 * and the tiles are in page 14. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>

#include "../rules/rules.h"
#include "../game/game.h"
#include "../spooge.h"
#include "art.h"
#include "view.h"

#define WIN2 ((uint8_t *)0x4000)
#define WIN3 ((uint8_t *)0x6000)
#define PAGE_MAP 11
#define PAGE_TILES 14
#define CLEAR 7                 /* no ramp uses this value */

/* Tiles, 9 for each picture of 24 x 24. */
#define T_EMPTY 0
#define T_ICONS 1               /* 12 icons */
#define T_LEVEL 109
#define T_LETTERS 118           /* 15: H I P 0 to 9 L and the space */
#define T_POTS 133              /* 4 cauldrons, each with its own tiles */

/* Colours: 11 is the ramp of the icons, 5 the one of the lit icon. */
#define C_ICON 0xB0
#define C_LIT 0x50
#define C_LEVEL 0xC0
#define C_LETTER 0xC0
#define C_POT 0x10              /* 1 red, 2 green, 3 blue, 4 the colour to make */

/* WORKAROUND(z88dk #3217): z80asm warns "integer range" for an index into an array of a
 * 16K bank, so each has a pointer to it. The plain form has none. */
static uint8_t was_body[7];
static uint8_t *const was = was_body;
static uint8_t was_score_body[6], was_pots_body[3];
static uint8_t *const was_score = was_score_body, *const was_pots = was_pots_body;
static uint8_t was_now, was_lives, was_all, was_need, was_level;

/* A picture with a byte a pixel to tiles with 4 bits a pixel. `full` is the
 * number of lines with a liquid, from the bottom. */
static void tiles_from(uint8_t tile, uint32_t at, uint8_t w, uint8_t h, uint8_t full)
{
    uint8_t x, y, a, b, page = ART_PAGE(at), wet, ink;
    const uint8_t *from = WIN2 + ART_OFS(at);
    uint8_t *to;

    ZXN_WRITE_MMU3(PAGE_TILES);
    ZXN_WRITE_MMU2(page);
    for (y = 0; y < h; ++y) {
        wet = full && y >= (uint8_t)(22 - full) && y < 22;
        to = WIN3 + ((uint16_t)(uint8_t)(tile + (y >> 3) * (w >> 3)) << 5) + ((y & 7) << 2);
        for (x = 0; x < w; x += 2) {
            if (from == WIN2 + 0x2000) {
                from = WIN2;
                ZXN_WRITE_MMU2(++page);
            }
            a = *from++;
            b = *from++;
            ink = wet && x > 5 && x < 17 ? 5 - (y & 1) : CLEAR;
            a = a == PIC_TRANSPARENT ? ink : a & 15;
            b = b == PIC_TRANSPARENT ? ink : b & 15;
            *to++ = a << 4 | b;
            if ((x & 6) == 6) to += 28;         /* the same line of the next tile */
        }
    }
}

static void put(uint8_t x, uint8_t y, uint8_t tile, uint8_t colour)
{
    uint8_t *to = WIN3 + ((uint16_t)(y + 4) * 40 + x + 4) * 2;

    *to++ = tile;
    *to = colour;
}

static void put9(uint8_t x, uint8_t y, uint8_t tile, uint8_t colour)
{
    uint8_t i, k;

    for (i = 0; i < 3; ++i)
        for (k = 0; k < 3; ++k) put(x + k, y + i, tile++, colour);
}

static const uint8_t icon_first[7] = { 3, 1, 0, 6, 7, 10, 9 };

/* The picture of an icon says what the player gets next. 11 is an arrow. */
static uint8_t icon_picture(uint8_t n)
{
    const uint8_t *p = icon_first;

    if (n == 4) return icon[4] == 0x10 ? 8 : 7;
    if (n == 5 || !icon[n]) return p[n];
    if (n < 2 && icon[n] == 1) return n ? 2 : 4;
    return 11;
}

static void icons(void)
{
    uint8_t i, k;

    for (i = 0; i < 7; ++i) {
        k = icon_picture(i);
        put9(28, 1 + 3 * i, T_ICONS + 9 * k, i == icon_now ? C_LIT : C_ICON);
        was[i] = icon[i];
    }
    was_now = icon_now;
}

static uint8_t digit(uint8_t v) { return T_LETTERS + 3 + v; }

static void score_put(uint8_t x, uint8_t *s)
{
    uint8_t i;

    for (i = 0; i < 6; ++i) put(x + i, 0, digit(s[i] < 10 ? s[i] : 9), C_LETTER);
}

static void pots(void)
{
    uint8_t i, c;

    for (i = 0; i < 3; ++i)
        if (cauldron[i] != was_pots[i]) {
            was_pots[i] = cauldron[i];
            tiles_from(T_POTS + 9 * i, ART_CAULDRON0, 24, 24, cauldron[i]);
        }
    /* `if (cauldron_all != was_all) was_all = cauldron_all;` is the plain form. With
     * was_all as an element of an array, zsdcc -SO3 stored it in cauldron_all. */
    c = cauldron_all;
    if (was_all != c) {
        was_all = c;
        tiles_from((uint8_t)(T_POTS + 27), ART_CAULDRON0, 24, 24, c);
    }
    if (col_need != was_need) {         /* the liquid of the fourth */
        was_need = col_need;
        ZXN_WRITE_MMU2(PAGE_COLOURS);
        ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x30);
        ZXN_NEXTREG(REG_PALETTE_INDEX, 0x40);
        for (i = 0; i < 14; ++i) {
            c = WIN2[6 * 6 * 16 + 13 * 16 + (uint16_t)(col_need & 7) * 16 + i];
            ZXN_NEXTREGA(REG_PALETTE_VALUE_16, c);
        }
    }
    ZXN_WRITE_MMU3(PAGE_MAP);
}

void panel_frame(void)
{
    uint8_t i;

    pots();
    for (i = 0; i < 7; ++i)
        if (i != 6 ? was[i] != icon[i] : !was[i] != !icon[i]) break;
    if (i < 7 || was_now != icon_now) icons();
    if (memcmp(score, was_score, 6)) {
        memcpy(was_score, score, 6);
        score_put(4, score);
    }
    if (lives != was_lives) {
        was_lives = lives;
        put(2, 22, digit(lives < 10 ? lives : 9), C_LETTER);
    }
    if (level != was_level) {
        was_level = level;
        put(6, 22, digit(level + 1), C_LETTER);
    }
}

void panel_all(void)
{
    static const uint8_t best[6] = { 1, 0, 0, 0, 0, 0 };
    uint8_t i;

    ZXN_WRITE_MMU3(PAGE_MAP);
    memset(WIN3, 0, 40 * 32 * 2);
    put(0, 0, T_LETTERS + 2, C_LETTER);
    put(1, 0, (uint8_t)(T_LETTERS + 13), C_LETTER);
    put(2, 0, digit(1), C_LETTER);
    put(14, 0, T_LETTERS, C_LETTER);
    put(15, 0, T_LETTERS + 1, C_LETTER);
    score_put(17, best);
    put9(5, 21, T_LEVEL, C_LEVEL);
    for (i = 0; i < 4; ++i) put9(i < 3 ? 10 + 3 * i : 20, 21, T_POTS + 9 * i, C_POT + (i << 4));
    memset(was_score, 0xFF, 6);
    was_lives = was_level = was_now = 0xFE;
    was_need = 0xFF;
    panel_frame();
    ZXN_NEXTREG(REG_TILEMAP_CONTROL, 0x81);
}

void panel_hide(void) { ZXN_NEXTREG(REG_TILEMAP_CONTROL, 0x00); }

void panel_start(void)
{
    const uint8_t *all = WIN2;
    uint8_t i, k;

    ZXN_WRITE_MMU3(PAGE_TILES);
    memset(WIN3, CLEAR << 4 | CLEAR, 32);
    for (i = 0; i < 12; ++i) tiles_from(T_ICONS + 9 * i, ART_ICON0 + 576UL * i, 24, 24, 0);
    tiles_from(T_LEVEL, ART_LEVEL0, 24, 24, 0);
    for (i = 0; i < 15; ++i) tiles_from(T_LETTERS + i, ART_LETTER0 + 64UL * i, 8, 8, 0);
    memset(was_pots, 0xFF, 3);
    was_all = 0xFF;
    ZXN_WRITE_MMU2(PAGE_COLOURS);
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x30);
#define SET(first, from, n) ZXN_NEXTREGA(REG_PALETTE_INDEX, first); \
    for (k = 0; k < (n); ++k) ZXN_NEXTREGA(REG_PALETTE_VALUE_16, all[(from) + k])
    SET(0xB0, 36 * 16 + 7 * 16, 96);                    /* the ramps of the panel */
    SET(C_LIT, 36 * 16 + 2 * 16, 16);                   /* gold */
    for (i = 0; i < 4; ++i) {                           /* liquid, then glass */
        SET(C_POT + (i << 4), 36 * 16 + 13 * 16 + 16 * (i == 0 ? 2 : i == 1 ? 4 : 1), 16);
        SET(C_POT + (i << 4) + 8, 36 * 16 + 8 * 16, 16);
    }
    ZXN_NEXTREG(REG_TILEMAP_TRANSPARENCY_INDEX, CLEAR);
    ZXN_NEXTREG(REG_TILEMAP_BASE_ADDRESS, 0x20);
    ZXN_NEXTREG(REG_TILE_DEFINITIONS_BASE_ADDRESS, 0x80);
}
