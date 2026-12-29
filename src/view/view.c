/* Draws the state of the game. It reads the state and never changes it.
 *
 * Layer 2 is a ring of 256 columns: column x of the world is at x & 255, and
 * the scroll register moves it. Each frame draws only the columns that come
 * in. What moves is on sprites, and the panel is on the tilemap. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <z80.h>

#include "../rules/rules.h"
#include "../game/game.h"
#include "../spooge.h"
#include "art.h"
#include "view.h"

#define TOP 8
#define BOTTOM 159
#define LINES 152               /* the play area and the ground */
#define WIDTH 200
#define SKY 0x10                /* 19 colours, one for each 8 lines */

#define WIN2 ((uint8_t *)0x4000)
#define WIN3 ((uint8_t *)0x6000)

typedef struct { uint16_t gfx, at; } index_t;
/* WORKAROUND(z88dk #3217): z80asm warns "integer range" for an index into an array of a
 * 16K bank, so each has a pointer to it. The plain form has none. */
static const index_t art_of_body[ART_PIECES] = { ART_PIECE_LIST };
static const index_t *const art_of = art_of_body;

typedef struct { uint16_t x; uint8_t w, y, h, page; uint16_t ofs; } seen_t;
static seen_t seen_body[PIECES];
static seen_t *const seen = seen_body;
static uint8_t left;            /* the Layer 2 column at the left edge of the screen */
static uint16_t drawn;          /* the first world column of the ring that is right */
static uint8_t column_body[LINES];
static uint8_t *const column = column_body;
static uint8_t playing;         /* the level's colours are there, not the title's */

static void pieces_find(void)
{
    uint8_t n, k;
    uint32_t at;

    for (n = 0; n < piece_count; ++n) {
        for (k = 0; art_of[k].gfx != piece[n].gfx; ++k)
            ;
        at = (uint32_t)art_of[k].at << 6;
        seen[n].x = piece[n].x;
        seen[n].w = piece[n].w << 3;
        seen[n].y = (piece[n].row << 3) - TOP;
        seen[n].h = piece[n].h << 3;
        seen[n].page = ART_PAGE(at);
        seen[n].ofs = ART_OFS(at);
    }
}

/* The sky of an even and of an odd column. A band goes into the next one with
 * a pattern of dots. */
static uint8_t sky_body[272];
static uint8_t *const sky_column = sky_body;

static void sky_make(void)
{
    uint8_t y, x, v, *to = sky_column;

    for (x = 0; x < 2; ++x)
        for (y = 0; y < 136; ++y) {
            v = SKY + (y >> 3);
            if (v < SKY + 16 && ((y & 7) >= 6 ? (y ^ x) & 1 : (y & 7) >= 3 && (y ^ x) & 1 && y & 2)) ++v;
            *to++ = v;
        }
}

/* A column of the world, from its back to its front, then to Layer 2. */
static void column_draw(uint16_t x)
{
    uint8_t n, dx, h, page, *to, v;
    const uint8_t *from;

    memcpy(column, sky_column + (x & 1 ? 136 : 0), 136);
    to = column + 136;
    ZXN_WRITE_MMU2(ART_PAGE(ART_GROUND0));
    from = WIN2 + ART_OFS(ART_GROUND0) + (x & 15);
    for (n = 16; n; --n) {
        *to++ = *from;
        from += 16;
    }
    for (n = piece_count; n; ) {
        --n;
        if (x < seen[n].x) continue;
        if (x - seen[n].x >= seen[n].w) continue;
        dx = x - seen[n].x;
        page = seen[n].page;
        ZXN_WRITE_MMU2(page);
        from = WIN2 + seen[n].ofs + dx;
        to = column + seen[n].y;
        dx = seen[n].w;
        for (h = seen[n].h; h; --h) {
            if (from >= WIN2 + 0x2000) {
                from -= 0x2000;
                ZXN_WRITE_MMU2(++page);
            }
            v = *from;
            if (v != PIC_TRANSPARENT) *to = v;
            from += dx;
            ++to;
        }
    }
    from = column;
    page = SPO_PAGE_L2;
    ZXN_WRITE_MMU3(page);
    to = WIN3 + (TOP << 8) + (uint8_t)x;
    for (n = LINES; n; --n) {
        *to = *from++;
        to += 256;
        if (to >= WIN3 + 0x2000) {
            to -= 0x2000;
            ZXN_WRITE_MMU3(++page);
        }
    }
}

/* The world's column at the left edge of the screen is scroll - 8. */
static void scenery_show(void)
{
    uint16_t first = scroll;

    while (drawn > first) column_draw(--drawn);
    while (drawn < first) {
        column_draw(drawn + WIDTH);
        ++drawn;
    }
    left = first - 8;
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, left);
}

/* ---- palettes ---- */

static void colours_set(uint8_t first, uint8_t n, const uint8_t *from)
{
    ZXN_NEXTREGA(REG_PALETTE_INDEX, first);
    for (; n; --n) {
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *from++);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *from++);
    }
}
#define LAYER2_COLOURS() ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x10)
#define SPRITE_COLOURS() ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x20)
#define TILE_COLOURS() ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x30)

#define RAMP 16                         /* bytes: 8 colours */
#define SPRITE_RAMPS_AT (6 * 6 * RAMP)
#define SCREEN_RAMPS_AT (SPRITE_RAMPS_AT + 13 * RAMP)

/* The sky of a level that has all its colours: from line 48 down, 2 bytes for
 * each 8 lines. Until then it is black, as in the original. */
static const uint8_t sky[LEVELS][24] = {
    { 0x00, 0x01, 0x00, 0x01, 0x21, 0x00, 0x21, 0x00, 0x21, 0x00, 0x41, 0x00, 0x45, 0x01, 0x45, 0x01, 0x45, 0x01, 0x66, 0x00, 0x66, 0x00, 0x66, 0x00 },
    { 0x00, 0x01, 0x00, 0x01, 0x05, 0x00, 0x05, 0x00, 0x05, 0x00, 0x09, 0x00, 0x29, 0x01, 0x29, 0x01, 0x29, 0x01, 0x2E, 0x00, 0x2E, 0x00, 0x2E, 0x00 },
    { 0x00, 0x01, 0x00, 0x01, 0x01, 0x00, 0x05, 0x00, 0x05, 0x01, 0x05, 0x01, 0x25, 0x01, 0x26, 0x00, 0x2A, 0x00, 0x2A, 0x01, 0x2A, 0x01, 0x2A, 0x01 },
    { 0x00, 0x01, 0x00, 0x01, 0x04, 0x01, 0x04, 0x01, 0x04, 0x01, 0x09, 0x00, 0x29, 0x00, 0x29, 0x00, 0x29, 0x00, 0x2D, 0x00, 0x2D, 0x00, 0x2D, 0x00 },
    { 0x00, 0x01, 0x00, 0x01, 0x01, 0x00, 0x21, 0x00, 0x21, 0x00, 0x21, 0x00, 0x25, 0x01, 0x25, 0x01, 0x45, 0x01, 0x46, 0x00, 0x46, 0x00, 0x46, 0x00 },
    { 0x00, 0x01, 0x00, 0x01, 0x20, 0x01, 0x25, 0x00, 0x25, 0x00, 0x45, 0x00, 0x45, 0x00, 0x45, 0x00, 0x49, 0x01, 0x69, 0x01, 0x69, 0x01, 0x69, 0x01 }
};

static void level_colours(void)
{
    const uint8_t *all = WIN2 + ((uint16_t)level * (6 * RAMP));
    const uint8_t *c;
    uint8_t i;

    ZXN_WRITE_MMU2(PAGE_COLOURS);
    LAYER2_COLOURS();
    colours_set(INK_FAR, 8, all + (col_far == 0x47 ? 3 * RAMP : 0));
    colours_set(INK_NEAR, 8, all + (col_near == 0x47 ? 4 * RAMP : RAMP));
    colours_set(INK_GROUND, 8, all + (col_ground == 0x47 ? 5 * RAMP : 2 * RAMP));
    ZXN_NEXTREGA(REG_PALETTE_INDEX, SKY);
    for (i = 34; i; --i) ZXN_NEXTREG(REG_PALETTE_VALUE_16, 0);
    if (col_far != 0x47) {
        c = sky[level];
        ZXN_NEXTREGA(REG_PALETTE_INDEX, SKY + 5);
        for (i = 12; i; --i) {
            ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *c++);
            ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *c++);
        }
    }
    SPRITE_COLOURS();                   /* drops have the colour of the level */
    all = WIN2 + SCREEN_RAMPS_AT + RAMP * (drop == 0 ? 2 : drop == 1 ? 4 : 1);
    colours_set((uint8_t)(INK_SPRITES + 3 * 8), 8, all);
}

/* ---- the start ---- */

/* Pattern numbers, in the order that the pictures have. */
#define P_BALL 0
#define P_CAT 16
#define P_APPEAR 20
#define P_PEARL 36
#define P_DROP 37
#define P_DISH 43
#define P_BANG 49
#define P_RING 52
#define P_TILE 53
#define P_HOOP 54
#define P_MOLECULE 55
#define P_GUARD 57
#define P_SHOT 59
#define P_ESHOT 60
#define P_SPRAY 61
#define P_STAR 62

static void pattern(uint8_t n, uint32_t at, uint8_t lines)
{
    const uint8_t *from = WIN2 + ART_OFS(at);
    uint8_t page = ART_PAGE(at), i, k;

    z80_outp(0x303B, n);
    ZXN_WRITE_MMU2(page);
    for (i = 0; i < 16; ++i)
        for (k = 0; k < 16; ++k) {
            if (from == WIN2 + 0x2000) {
                from = WIN2;
                ZXN_WRITE_MMU2(++page);
            }
            z80_outp(0x5B, i < lines ? *from++ : PIC_TRANSPARENT);
        }
}

/* Our own small ones: a shape of up to 4 lines of 16 pixels. */
static void pattern_own(uint8_t n, const uint16_t *bits, uint8_t ink)
{
    uint8_t i, k;
    uint16_t v;

    z80_outp(0x303B, n);
    for (i = 0; i < 16; ++i) {
        v = i < 4 ? bits[i] : 0;
        for (k = 16; k; --k, v <<= 1)
            z80_outp(0x5B, v & 0x8000 ? ink + (i & 1) : PIC_TRANSPARENT);
    }
}

static void patterns(void)
{
    static const uint16_t shot[4] = { 0xFF00, 0xFF00 }, eshot[4] = { 0x6000, 0xF000, 0xF000, 0x6000 },
        spray[4] = { 0x3000, 0x7800, 0xCC00 }, star[4] = { 0x4000, 0xE000, 0x4000 };
    static const struct { uint8_t n, count, lines; uint32_t at; } set[] = {
        { P_BALL, 16, 16, ART_BALL0 }, { P_CAT, 4, 13, ART_CAT0 }, { P_APPEAR, 16, 16, ART_APPEAR0 },
        { P_PEARL, 1, 16, ART_PEARL0 }, { P_DROP, 6, 16, ART_DROP0 }, { P_DISH, 6, 16, ART_DISH0 },
        { P_BANG, 3, 16, ART_BANG0 }, { P_RING, 1, 16, ART_RING0 }, { P_TILE, 1, 16, ART_TILE0 },
        { P_HOOP, 1, 16, ART_HOOP0 }, { P_MOLECULE, 2, 16, ART_MOLECULE0 }, { P_GUARD, 2, 8, ART_GUARD0 },
    };
    uint8_t i, k;
    uint32_t at;

    for (i = 0; i < sizeof set / sizeof *set; ++i) {
        at = set[i].at;
        for (k = 0; k < set[i].count; ++k) {
            pattern(set[i].n + k, at, set[i].lines);
            at += (uint16_t)set[i].lines << 4;
        }
    }
    pattern_own(P_SHOT, shot, (uint8_t)(INK_SPRITES + 2 * 8 + 5));
    pattern_own(P_ESHOT, eshot, (uint8_t)(INK_SPRITES + 5 * 8 + 5));
    pattern_own(P_SPRAY, spray, (uint8_t)(INK_SPRITES + 4 * 8 + 5));
    pattern_own(P_STAR, star, (uint8_t)(INK_SPRITES + 2 * 8 + 3));
}

/* ---- sprites ---- */

static uint8_t used, used_last;

static void sprite(uint8_t x, uint8_t y, uint8_t n)
{
    uint16_t at = x + 32;

    z80_outp(0x57, at);
    z80_outp(0x57, y + 32);
    z80_outp(0x57, at >> 8);
    z80_outp(0x57, 0x80 | n);
    ++used;
}

static void sprites_begin(void)
{
    used = 0;
    z80_outp(0x303B, 0);
}

static void sprites_end(void)
{
    uint8_t i, n = used;

    for (i = used; i < used_last; ++i) {
        z80_outp(0x57, 0);
        z80_outp(0x57, 0);
        z80_outp(0x57, 0);
        z80_outp(0x57, 0);
    }
    used_last = n;
}

static uint8_t enemy_pattern(enemy_t *e)
{
    uint8_t kind = e->flags & E_KIND;

    if (kind == E_DROP) return P_DROP + e->frame;
    if (!(e->flags & E_WHOLE)) return kind == E_BANG ? P_BANG + e->frame : P_PEARL;
    switch (e->type) {
    case 2: case 3: return P_DROP + e->frame;
    case 5: return P_MOLECULE + (e->frame & 1);
    case 6: return P_HOOP;
    case 7: return P_RING;
    case 8: return P_TILE;
    }
    return P_DISH + e->frame;
}

static uint16_t was_x_body[ENEMIES];
static uint16_t *const was_x = was_x_body;
static uint8_t was_y_body[ENEMIES];
static uint8_t *const was_y = was_y_body;

static void sprites_show(uint8_t step)
{
    uint8_t i, y, k;
    uint16_t x;
    enemy_t *e = enemy;

    sprites_begin();
    if (shield && shield < 60 && ticks & 4) goto no_ball;       /* the shield runs out */
    sprite(BALL_X, ball_y + 1, P_BALL + ball_frame);
no_ball:
    if ((flags & F_BEAM) && guard > 1) {
        if (ball_y >= 18) sprite(BALL_X + 1, ball_y - 10, P_GUARD);
        if (ball_y < 0x74) sprite(BALL_X + 1, ball_y + 0x14, P_GUARD + 1);
    }
    if (flags & F_CAT) sprite(cat_x, cat_y, P_CAT + cat_frame);
    for (i = 0; i < ENEMIES; ++i, ++e) {
        if (!e->shown || !e->flags) {
            was_x[i] = e->x;
            was_y[i] = e->y;
            continue;
        }
        x = e->x;
        y = e->y;
        /* The rules move an enemy once in two frames: the first shows it half way. */
        if (step == 1 && (uint16_t)(x - was_x[i] + 8) < 17 && (uint8_t)(y - was_y[i] + 16) < 33) {
            x = (x + was_x[i]) >> 1;
            y = ((uint16_t)y + was_y[i]) >> 1;
        } else {
            was_x[i] = e->x;
            was_y[i] = e->y;
        }
        x -= scroll;
        if (x < 0xD0) sprite(x, y, enemy_pattern(e));
    }
    for (i = 0; i < ESHOTS; ++i)
        if (eshot[i].shown && (x = eshot[i].x - scroll) < 0xD0) sprite(x, eshot[i].y, P_ESHOT);
    for (i = 0; i < SHOTS; ++i)
        if (shot[i].col) {
            k = shot[i].col << 3;
            if (step == 1) k += shot[i].dir & 0x80 ? -4 : 4;
            sprite(k, shot[i].line, P_SHOT);
        }
    if (spray.y)
        for (i = 0; i < 3; ++i)
            if (spray.col[i]) sprite(spray.col[i] << 3, spray.y, P_SPRAY);
    for (i = 0; i < 5; ++i) {
        x = ORIGW(0xBAE4 + 4 * i);
        if (cell[x - 0x5800] == 6) sprite((x & 31) << 3, ((x - 0x5800) >> 5) << 3, P_STAR);
    }
    sprites_end();
}

/* ---- what the game asks for ---- */

static void level_show(void)
{
    uint8_t n;

    playing = 1;
    pieces_find();
    level_colours();
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x03);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 8);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 207);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, TOP);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, BOTTOM);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, 8);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, 207);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, TOP);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, 143);
    drawn = scroll;
    for (n = 0; n < WIDTH; ++n) column_draw(scroll + n);
    scenery_show();
    memset(was_y, 0, ENEMIES);
}

static void clear(void)
{
    uint8_t page;

    playing = 0;
    sprites_begin();
    sprites_end();
    panel_hide();
    for (page = SPO_PAGE_L2; page < SPO_PAGE_L2 + 3; ++page) {
        ZXN_WRITE_MMU3(page * 2 - SPO_PAGE_L2);
        memset(WIN3, 0, 0x2000);
        ZXN_WRITE_MMU3(page * 2 - SPO_PAGE_L2 + 1);
        memset(WIN3, 0, 0x2000);
    }
    left = 0;
    ZXN_NEXTREG(REG_LAYER_2_OFFSET_X, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x01);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 255);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 191);
    ZXN_WRITE_MMU2(PAGE_COLOURS);
    LAYER2_COLOURS();
    colours_set(0, 64, WIN2 + SCREEN_RAMPS_AT);
    colours_set(INK_SPRITES, 13 * 8, WIN2 + SPRITE_RAMPS_AT);
}

static void start(void)
{
    sky_make();
    patterns();
    ZXN_WRITE_MMU2(PAGE_COLOURS);
    SPRITE_COLOURS();
    colours_set(INK_SPRITES, 13 * 8, WIN2 + SPRITE_RAMPS_AT);
    ZXN_NEXTREG(REG_SPRITE_TRANSPARENCY_INDEX, PIC_TRANSPARENT);
    ZXN_NEXTREG(REG_SPRITE_LAYER_SYSTEM, 0x49);  /* on: sprites, tilemap, Layer 2 from the front */
    used_last = 128;
    sprites_begin();
    sprites_end();
    panel_start();
}

/* A letter of the ROM in rows of colour. */
static void letter(uint8_t c, uint8_t x, uint8_t y)
{
    const uint8_t *from = font + ((uint16_t)(c - 32) << 3);
    uint8_t i, k, v, *to;

    ZXN_WRITE_MMU3(SPO_PAGE_L2 + (y >> 5));
    x += left;
    for (i = 0; i < 8; ++i, ++y) {
        v = *from++;
        to = WIN3 + ((uint16_t)(y & 31) << 8);
        for (k = 0; k < 8; ++k, v <<= 1)
            if (v & 0x80 || !playing) to[(uint8_t)(x + k)] = v & 0x80 ? (playing ? INK_SPRITES + 22 : 54) - (i >> 1) : 0;
    }
}

static void text(uint16_t at, uint8_t x, uint8_t y)
{
    uint8_t c;

    for (; (c = ORIG(at)) != 0; ++at, x += 8) letter(c, x, y);
}

/* A picture of 8 x a pixels a line, 24 or 16 lines, at any place. */
static void picture(uint16_t place, uint8_t w, uint8_t h, uint8_t x, uint8_t y)
{
    uint32_t at = (uint32_t)place << 6;
    const uint8_t *from = WIN2 + ART_OFS(at);
    uint8_t page = ART_PAGE(at), i, k, v, *to;

    ZXN_WRITE_MMU2(page);
    for (i = 0; i < h; ++i, ++y) {
        ZXN_WRITE_MMU3(SPO_PAGE_L2 + (y >> 5));
        to = WIN3 + ((uint16_t)(y & 31) << 8) + x;
        for (k = w; k; --k) {
            if (from == WIN2 + 0x2000) {
                from = WIN2;
                ZXN_WRITE_MMU2(++page);
            }
            v = *from++;
            *to++ = v == PIC_TRANSPARENT ? 0 : v;
        }
    }
}

static void title(void)
{
    uint8_t i;

    clear();
    for (i = 0; i < 4; ++i) {
        ZXN_WRITE_MMU2(ART_PAGE(ART_TITLE) + i);
        ZXN_WRITE_MMU3(SPO_PAGE_L2 + i);
        memcpy(WIN3, WIN2, 0x2000);
    }
}

/* The pipe comes down over the scenery and goes up again. What is under it is
 * kept from the first line on. */
#define PIPE_X 152
#define PIPE_W 40
#define PIPE_H 33

static uint8_t under_body[PIPE_W * PIPE_H];
static uint8_t *const under = under_body;

static void pipe(uint8_t lines)
{
    static uint8_t shown;
    uint8_t y, k, x, v, *to, *kept = under;
    const uint8_t *from = WIN2 + ART_OFS(ART_PIPE0);

    from += (uint16_t)(PIPE_H - lines) * PIPE_W;
    ZXN_WRITE_MMU2(ART_PAGE(ART_PIPE0));
    for (y = 0; y < PIPE_H; ++y) {
        ZXN_WRITE_MMU3(SPO_PAGE_L2 + ((y + TOP) >> 5));
        to = WIN3 + ((uint16_t)((y + TOP) & 31) << 8);
        x = left + PIPE_X;
        if (!shown && lines) {
            for (k = PIPE_W; k; --k) *kept++ = to[x++];
            x -= PIPE_W;
            kept -= PIPE_W;
            if (y >= lines) {
                kept += PIPE_W;
                continue;
            }
        }
        if (y > lines) break;           /* one line more: the one that the pipe left */
        for (k = PIPE_W; k; --k, ++x) {
            v = y < lines ? *from++ : PIC_TRANSPARENT;
            to[x] = v == PIC_TRANSPARENT ? *kept : v;
            ++kept;
        }
    }
    shown = lines;
}

static void clip_sprites(uint8_t right, uint8_t bottom)
{
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x02);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, 8);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, right);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, TOP);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, bottom);
}

void *view_entry(void *arg)
{
    view_t *v = &view_args;

    (void)arg;
    switch (v->what) {
    case V_START: start(); break;
    case V_LEVEL: level_show(); panel_all(); break;
    case V_FRAME:
        sprites_show(v->a);
        scenery_show();
        panel_frame();
        break;
    case V_CLEAR: clear(); break;
    case V_TITLE: title(); break;
    case V_TEXT: text(v->at, v->x, v->y); break;
    case V_PANEL: panel_all(); break;
    case V_CHANGE: panel_frame(); break;
    case V_PIC: picture(v->at, v->a & 0x80 ? 8 : 24, v->a & 0x7F, v->x, v->y); break;
    case V_CHAR: letter(v->a, v->x, v->y); break;
    case V_APPEAR:
        sprites_begin();
        sprite(BALL_X, ball_y + 1, v->a < 16 ? P_APPEAR + v->a : P_BALL + ball_frame);
        sprites_end();
        break;
    case V_SINK:
        clip_sprites(207, ball_y + 25);
        sprites_begin();
        sprite(BALL_X, ball_y + 1 + v->a, P_BALL + ball_frame);
        sprites_end();
        break;
    case V_PIPE: pipe(v->a); break;
    case V_OUT:
        clip_sprites(v->a == BALL_X ? 207 : PIPE_X, 143);
        sprites_begin();
        sprite(v->a, ball_y + 1, P_BALL + (((v->a - BALL_X) >> 2) & 15));
        sprites_end();
        break;
    }
    orig_windows();
    return 0;
}
