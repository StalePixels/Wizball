#include <string.h>
#include "rules.h"

/* zsdcc warns (346) that shots_move can leave `cell`. It cannot: the place has five
 * bits of the line and five of the column, and `cell` has 0x400. zsdcc gives the
 * warning after the last line, so it cannot be off for that function only. */
#ifdef __SDCC
#pragma disable_warning 346
#endif

static uint8_t v_now;                   /* the speed along x of this step */
static uint16_t old_scroll;
static uint8_t old_y, old_yf;
static uint8_t trail[8], trail_at, cat_wait, roll_f;
static uint8_t shield_f, spray_low, wiggle_n, wiggle_idle;
static uint8_t wiggle;                  /* the side that must come next: 0 is left, 3 is right */

/* What the scenery covers in this pass: its place at the pass's start. */
typedef struct { uint8_t col, row, w, h, skip, shift; uint16_t gfx; uint8_t n; } seen_t;
/* WORKAROUND(z88dk #3217): z80asm warns "integer range" for an index into an array of a
 * 16K bank, so each has a pointer to it. The plain form has none. */
static seen_t seen_body[PIECES];
static seen_t *const seen = seen_body;
static uint8_t seen_n;
static uint8_t ground_at, ground_next;  /* the ground's place, in the last pass and in this one */

/* The tables of the original. */
#define T_LEVELS 0xB343
#define T_TUNNELS 0xBCEC
#define T_NEEDS 0xA250
#define T_COLOURS 0xBCDA
#define T_WAVES 0xB2BF
#define T_CIRCLE 0xAFE1
#define T_GROUND 0x84E8
#define T_STARS 0xBAE4
#define MAPS_MOVED (0xF000 - 0x5B00)
#define ANIM_HIT 0xB06A
#define ANIM_BANG 0xB05F
#define ANIM_DROP 0xB075
static const uint16_t template_at[9] = {
    0, 0xB11C, 0xB0F2, 0xB107, 0xB131, 0xB08B, 0xB0A0, 0xB0B5, 0xB0CA
};

static uint8_t near(uint8_t a, uint8_t b, uint8_t d)
{
    uint8_t n = a >= b ? a - b : b - a;
    return n < d;
}

/* A speed is a signed number of sixteenths of a pixel. */
static uint8_t whole(uint8_t v) { return (v >> 4) | (v & 0x80 ? 0xF0 : 0); }

/* ---- the scenery, in the cells of the screen ---- */

static void scenery(void)
{
    piece_t *p = piece;
    seen_t *s = seen;
    uint8_t n, col, room, skip, w, l;
    uint16_t at;

    cells_shown = 0;
    ground_at = ground_next;
    ground_next = (uint8_t)scroll + 1;
    for (n = piece_count; n; --n, ++p) {
        at = p->x - scroll + 0x20;
        if (at >> 8) continue;
        l = at;
        col = l >> 3;
        if (col >= 0x1D) continue;
        room = 0x1D - col;
        skip = col < 4 ? 4 - col : 0;
        if (skip >= p->w) continue;
        w = (p->w < room ? p->w : room) - skip;
        cells_shown += w * p->h;
        s->col = col - 3 + skip;
        s->row = p->row;
        s->w = w;
        s->h = p->h;
        s->skip = skip;
        s->shift = l & 6;
        s->gfx = p->gfx;
        s->n = piece_count - n;
        ++s;
    }
    seen_n = s - seen;
}

/* The eight pixels that the original has at a line and a column. The first
 * piece of the level's list is on top, and covers its cells wholly. */
uint8_t rules_pixels(uint8_t y, uint8_t col)
{
    seen_t *s = seen;
    uint8_t n, row = y >> 3, c, r, v;
    uint16_t a;

    if (row >= 18) {                    /* two bytes a line, at four places */
        c = (ground_at & 8 ? 1 : 0) ^ (col & 1 ? 0 : 1);
        return ORIG_LOW(T_GROUND + ((uint16_t)(~ground_at & 6) << 4) + ((y - 144) << 1) + c);
    }
    for (n = seen_n; n; --n, ++s) {
        c = col - s->col;
        if (c >= s->w) continue;
        r = row - s->row;
        if (r >= s->h) continue;
        c += s->skip;
        a = s->gfx + (uint16_t)(r << 3 | (y & 7)) * piece[s->n].w + c;
        v = ORIG_PIC(a) >> s->shift;
        if (c && s->shift) v |= ORIG_PIC(a - 1) << (8 - s->shift);
        return v;
    }
    return 0;
}

static void cells_of(uint16_t at, uint8_t w, uint8_t h, uint8_t v)
{
    uint8_t *p = cell + at, i;

    for (; h; --h, p += 32)
        for (i = 0; i < w; ++i) p[i] = v;
}
#define CELL(x, y) ((uint16_t)((y) & 0xF8) << 2 | (x) >> 3)

static void cells_scenery(void)
{
    uint8_t n, row;
    seen_t *s;

    memset(cell, 0x46, 28);
    memset(cell + 18 * 32 + 1, col_ground, 25);
    memset(cell + 19 * 32 + 1, col_ground, 25);
    for (n = seen_n; n; --n) {
        s = &seen[n - 1];
        row = piece[s->n].second ? col_near : col_far;
        cells_of((uint16_t)s->row << 5 | s->col, s->w, s->h, row);
    }
}

static void cells_enemies(void)
{
    uint8_t i, col, h, a, b, c, *p;
    enemy_t *e;

    for (i = ENEMIES; i; --i) {
        e = &enemy[i - 1];
        if (!e->shown) continue;
        a = b = c = e->colour & 0x7F;
        col = e->sx >> 3;
        if (col == 0) a = 0x40;
        if (col == 0x19) b = 0x40;
        if (col >= 0x18) c = 0x40;
        p = cell + CELL(e->sx, e->y & 0xFE);
        for (h = e->colour & 0x80 ? 3 : 4; h; --h, p += 32) {
            p[0] = a;
            p[1] = b;
            p[2] = c;
        }
    }
}

/* ---- the start of a game, a life and a level ---- */

static void colours_of(uint8_t n)
{
    uint8_t i, *p, *to[3];
    uint8_t from = 6;                   /* 6, 12, 0: the place of each table */


    to[0] = &col_near;
    to[1] = &col_ground;
    to[2] = &col_far;
    col_need = 0;
    for (i = 0; i < 3; ++i) {
        p = &colours[from + level];
        from = from == 6 ? 12 : 0;
        if (*p & 0x80) {
            if (--n) {
                if (!col_need) col_need = *p & 0x3F;
                *to[i] = 0x47;
                continue;
            }
            *p &= 0x7F;
        }
        *to[i] = *p;
    }
}

void rules_unlock(uint8_t n) { colours_of(n); }

uint8_t rules_open(void)
{
    uint8_t i;

    for (i = 0; i < LEVELS; ++i)
        if (colours[i] & 0x80) {
            level_open = i;
            if (level < i) level = i + 2 < 6 ? i + 2 : 5;
            return 1;
        }
    won = LEVELS;
    return 0;
}

void rules_template(void)
{
    memcpy(icon, perm, 7);
    icon_now = 0xFF;
    mode = perm_mode;
    flags = perm_flags;
    shield = icon[6];
}

static void waves_first(void)
{
    uint8_t i, at = 0x23;

    memset(spawn, 0, sizeof spawn);
    for (i = 0; i < 8; ++i, at += 16) spawn[at] = 1;
    to_kill = 8;
}

static void wave_next(void)
{
    uint8_t n, i, k, at = 0x23;

    if (fire_rate != 0x19) fire_rate -= 0x19;
    to_kill = 0x38;
    n = (rules_rand() >> 1) & 7;
    if (!n && level >= 2) n = 1;
    for (i = 0; i < 7; ++i, at += 6)
        for (k = 0; k < 8; ++k, at += 2) spawn[at] = ORIG(T_WAVES + n + i);
}

void rules_new_game(void)
{
    level = level_open = 0;
    if (!won) {
        lives = 3;
        memset(score, 0, 6);
    }
    won = 0;
    memset(cauldron, 0, 3);
    cauldron_all = 0;
    memset(perm, 0, 7);
    perm_mode = M_BOUNCE;
    perm_flags = 0;
    icon_count = 7;
    memcpy(colours, &ORIG(T_COLOURS), 18);
    {
        uint8_t i;
        for (i = 0; i < 18; ++i) colours[i] |= 0x80;
    }
    fire_rate = fire_wait = 0xFA;
    keys_used = 0;
}

/* The very first game starts in the middle of a pass, with no wave. */
void rules_first(void)
{
    rules_new_game();
    rules_lives_down();
    scroll = 0x386;
    guard = 1;
    shield_f = 0x80;
    cat_x = 8;
    cat_y = 0x14;
    memset(trail, 0x14, 8);
    hit = R_DEAD;
    rules_level();
}

void rules_lives_down(void)
{
    rules_template();
    waves_first();
}

static void pieces_load(void)
{
    uint16_t a = ORIGW(T_LEVELS + 2 * level) + MAPS_MOVED;
    piece_t *p = piece;
    uint8_t b;

    ORIG_MAPS_IN();
    for (piece_count = 0; ORIG_MAP(a + 1); a += 8, ++p, ++piece_count) {
        p->gfx = ORIG_MAP(a) | (uint16_t)ORIG_MAP(a + 1) << 8;
        b = ORIG_MAP(a + 2);
        p->w = b & 7;
        p->h = (b >> 3) & 15;
        b = ORIG_MAP(a + 4);
        p->x = ORIG_MAP(a + 3) | (uint16_t)(b & 15) << 8;
        p->second = b >> 7;
        p->row = ORIG_MAP(a + 5) >> 3;
    }
    ORIG_MAPS_OUT();
}

void rules_level(void)
{
    uint8_t i;

    memset(shot, 0, sizeof shot);
    memset(&spray, 0, sizeof spray);
    for (i = 0; i < ESHOTS; ++i) eshot[i].time = 1;
    for (i = 0; i < ENEMIES; ++i) enemy[i].flags = 0;

    if (level_open + 2 < level) --level;
    if (level >= LEVELS) --level;
    walls = 0;
    if (level == 5 && (scroll >> 8) >= 4) scroll = 0x300 | (scroll & 0xFF);
    pieces_load();
    colours_of(0);
    ball_y = 0x14;
    if (hit != R_DEAD) {
        memset(spawn, 0, sizeof spawn);
        if (level >= 3 || level >= level_open) wave_next();
    }
    hit = 0;
    ball_vy = 0x18;
    ball_vx = ball_roll = 0;
    drop = level % 3;
    drop_attr = drop == 2 ? 0xC1 : 0xC2 + 2 * drop;
    memcpy(need, &ORIG(T_NEEDS + 3 * col_need), 3);
    cauldron_all = 0;
    for (i = 0; i < 3; ++i)
        cauldron_all += cauldron[i] < need[i] ? cauldron[i] : need[i];
    scenery();
    ground_at = ground_next;
    cells_scenery();
}

/* ---- enemies ---- */

static void spawn_try(enemy_t *e)
{
    uint16_t x = scroll, a;
    uint8_t at, t;

    if (!ball_vx) return;
    if (!(ball_vx & 0x80)) x += 0xD0;
    at = x >> 3;
    if (at >= 0xC6) return;
    t = spawn[at] & 0x7F;
    if (!t) return;
    spawn[at] = 0;
    a = template_at[t];
    e->vx = ORIG(a);
    e->vy = ORIG(a + 1);
    e->xf = ORIG(a + 2);
    e->x = x;
    e->yf = ORIG(a + 5);
    e->y = t == 1 ? (rules_rand() & 0x3E) + 8 : ORIG(a + 6);
    e->oldy = ORIG(a + 8);
    e->frame = ORIG(a + 10);
    e->sx = ORIG(a + 11);
    e->idx = ORIG(a + 13);
    e->seq = ORIG(a + 14);
    e->flags = ORIG(a + 15);
    e->colour = t == 2 || t == 3 ? drop_attr : ORIG(a + 16);
    e->anim = ORIGW(a + 17);
    e->type = ORIG(a + 19);
    e->place = at;
    if (t > 2 && !(ball_vx & 0x80)) e->vx = -e->vx;
}

static void enemy_back(enemy_t *e)
{
    if (e->flags & E_WHOLE) spawn[e->place] = e->type;
    e->flags = 0;
}

static void score_hit(void)
{
    uint8_t v = score[4] + 2;

    if (v >= 10) { ++score[3]; v -= 10; }
    score[4] = v;
    v = score[3] + 1;
    if (v >= 10) { ++score[2]; v -= 10; }
    score[3] = v;
    if (score[2] < 10) return;
    score[2] -= 10;
    ++score[1];
    ++lives;
    sound = 0;
    if (score[1] < 10) return;
    score[1] -= 10;
    ++score[0];
}

static void killed(void)
{
    score_hit();
    if (!--to_kill) {
        sound = S_WAVE;
        wave_next();
    }
}

/* What a hit makes of an enemy. Returns the animation to use in this pass. */
static uint16_t enemy_hit(enemy_t *e)
{
    static uint8_t eighth;
    uint16_t anim = e->anim;
    uint8_t f = e->flags;

    if (f & E_WHOLE) return anim;
    if ((f & E_KIND) == E_DROP) {
        if (f & E_HITS) {
            e->flags = 0xCA;
            e->vx = 0;
            e->vy = 0x10;
            e->frame = 3;
            e->idx = e->seq = 0;
            killed();
        }
        return ANIM_DROP;
    }
    if ((f & E_KIND) == E_BANG) {
        if (!(f & E_HITS)) return ANIM_BANG;
        e->colour |= 0x80;
        anim = ANIM_BANG;
        eighth = (eighth + 1) & 7;
        if (!eighth) {
            f = (f & 0x3F) | E_PEARL;
            e->colour = 0xC4;
        }
    } else {
        anim = ANIM_HIT;
        if (!(f & E_HITS)) return anim;
        e->colour = 0xC4;
    }
    e->flags = (f ^ E_HITS) | E_SMALL | E_STILL;
    e->frame = e->idx = e->seq = 0;
    sound = S_HIT;
    killed();
    return anim;
}

static void enemy_frame(enemy_t *e, uint16_t anim)
{
    uint8_t v = ORIG(ORIGW(anim + 5 + 2 * (e->seq > 2 ? 2 : e->seq)) + e->idx);

    if (v == 0xFE) {
        e->flags = 0;
        return;
    }
    if (v == 0xFF) {
        e->idx = e->seq = 0;
        v = ORIG(ORIGW(anim + 5));
    }
    e->frame = v;
    ++e->idx;
}

static uint8_t enemy_x(enemy_t *e)
{
    uint16_t x = e->x - scroll;

    if (x >= 0xD0) return 0;
    e->sx = x;
    return 1;
}

static void enemy_circle(enemy_t *e)
{
    uint8_t p = (e->vx + 1) & 0x1F, d;

    e->vx = p;
    d = ORIG(T_CIRCLE + (p & 15));
    e->y += p & 16 ? -d : d;
    p = (p + 8) & 0x1F;
    d = ORIG(T_CIRCLE + (p & 15));
    if (p & 16) e->x -= d;
    else e->x += d;
}

static void enemy_move(enemy_t *e)
{
    uint8_t old, v;

    if (e->flags & E_STILL) return;
    if (!(e->flags & E_LEVEL)) {
        if (e->flags & E_CIRCLE) {
            enemy_circle(e);
            return;
        }
        if (e->vy < 0x78 || e->vy >= 0x80) e->vy += 8;
    }
    old = e->yf;
    e->yf += e->vy << 4;
    e->oldy = e->y;
    e->y += whole(e->vy) + (e->yf < old);
    old = e->xf;
    e->xf += e->vx << 4;
    v = whole(e->vx);
    e->x += (uint16_t)(v | (v & 0x80 ? 0xFF00 : 0)) + (e->xf < old);
    if (e->y >= 8 && e->y < (e->flags & E_SMALL ? 0x7F : 0x77)) return;
    e->idx = 0;
    e->seq = 1;
    e->y = e->oldy;
    e->vy = -e->vy;
}

/* An enemy turns where one of its four corners meets the scenery. */
static void enemy_bounce(enemy_t *e)
{
    uint8_t *p = cell + CELL(e->sx, e->y & 0xFE), right = (e->sx >> 3) < 0x19;
    int8_t up = 0, side = 0;

    if (p[-33] == col_far) { ++up; --side; }
    if (right && p[-29] == col_far) { ++up; ++side; }
    p += e->flags & E_SMALL ? 64 : 96;
    if (p[-1] == col_far) { --up; --side; }
    if (right && p[3] == col_far) { --up; ++side; }
    if ((up < 0 && !(e->vy & 0x80)) || (up > 0 && (e->vy & 0x80))) {
        e->vy = -e->vy;
        e->y = e->oldy;
    }
    if ((side < 0 && (e->vx & 0x80)) || (side > 0 && !(e->vx & 0x80))) {
        e->vx = -e->vx;
        e->x &= 0xFFFE;
    }
}

static void enemy_shoots(enemy_t *e)
{
    uint8_t i, d;
    eshot_t *s = eshot;

    if (--fire_wait) return;
    fire_wait = fire_rate;
    for (i = 0; i < ESHOTS && s->time != 1; ++i) ++s;
    if (i == ESHOTS) return;
    s->sx = e->sx;
    s->dir = (e->sx < 0x50 ? 2 : 0) | (e->sx >= 0x88 ? 1 : 0);
    s->y = e->y & 0xFE;
    s->x = e->x;
    d = ball_y - s->y;
    if (d >= 8 && d < 0xE8) s->dir |= d & 0x80 ? 8 : 4;
    s->time = 0x7D;
    sound = S_ENEMY_SHOT;
}

static void drop_in(void)
{
    if (cauldron[drop] == 0x15) return;
    if (++cauldron[drop] <= need[drop]) ++cauldron_all;
}

/* Everything that can touch an enemy. Returns 0 when it is gone. */
static uint8_t enemy_touch(enemy_t *e)
{
    uint8_t y = e->y & 0xFE, col = e->sx >> 3, reach, i, d;
    shot_t *s;

    if ((e->flags & 0xE0) == E_DROP) {
        if (near(cat_x, e->sx, 14) && near(cat_y, y, 14)) {
            e->flags = 0;
            drop_in();
            return 0;
        }
        return 1;
    }
    if (near(BALL_X + 1, e->sx, 14) && near(ball_y + 1, y, 14)) {
        if ((e->flags & 0xE0) == E_PEARL) {
            ++pearls;
            e->flags = 0;
            sound = S_PEARL;
            return 0;
        }
        if ((e->flags & 0xE0) != E_BANG) hit = 0xFF;
    }
    if (!(e->flags & E_WHOLE)) return 1;
    if ((flags & F_BEAM) && guard != 1
        && near(BALL_X + 1, e->sx, 10) && near(ball_y + 1, y, 0x1C)) {
        e->flags &= ~E_WHOLE;
        return 0;
    }
    if (icon[2] && near(cat_x, e->sx, 14) && near(cat_y, y, 14)) {
        e->flags &= ~E_WHOLE;
        if (shield) return 1;
        if (--icon[2]) sound = S_CAT_HIT;
        else {
            sound = S_CAT_DEAD;
            flags &= ~F_CAT;
        }
        return 1;
    }
    reach = e->type == 1 || e->type == 4 ? 0x18 : 0x10;
    for (s = shot, i = SHOTS; i; --i, ++s) {
        if (s->y < y || (uint8_t)(s->y - y) >= reach) continue;
        d = (s->col & 0x1F) - col;
        if (d > 1) continue;
        s->col = s->y = 0;
        e->flags &= ~E_WHOLE;
    }
    if (spray.y >= y && (uint8_t)(spray.y - y) < reach)
        for (i = 0; i < 3; ++i)
            if (spray.col[i] == col || spray.col[i] == (uint8_t)(col + 1)) {
                spray.y = 0;
                e->flags &= ~E_WHOLE;
                break;
            }
    return 1;
}

static void enemy_pass(enemy_t *e)
{
    uint16_t anim;

    if ((uint16_t)(e->x - scroll + 0x18) >> 8) {
        enemy_back(e);
        return;
    }
    anim = enemy_hit(e);
    enemy_frame(e, anim);
    if (!e->flags) return;
    enemy_move(e);
    if (!enemy_x(e)) return;
    if ((e->flags & 0xE0) != E_DROP && !(e->flags & (E_STILL | E_CIRCLE))) {
        enemy_bounce(e);
        if (!enemy_x(e)) return;
    }
    if (!enemy_touch(e)) return;
    e->shown = 1;
    ++enemies_shown;
    if ((e->flags & E_WHOLE) && e->type != 1 && (e->type >= 4 || level >= 3))
        enemy_shoots(e);
}

static void eshots_move(void)
{
    uint8_t i;
    uint16_t x;
    eshot_t *s = eshot;

    for (i = 0; i < ESHOTS; ++i, ++s) {
        s->shown = 0;
        if (!--s->time) goto gone;
        if (s->dir & 1) s->x -= 2;
        if (s->dir & 2) s->x += 2;
        x = s->x - scroll;
        if (x >= 0xD0 || x < 8) goto gone;
        s->sx = x;
        if (s->dir & 4) {
            if (s->y >= 0x8E) goto gone;
            s->y += 2;
        }
        if (s->dir & 8) {
            if (s->y < 10) goto gone;
            s->y -= 2;
        }
        if (cell[CELL(s->sx, s->y)] == col_far) goto gone;
        s->shown = 1;
        continue;
gone:
        s->time = 1;
    }
}

static void ball_hurt(void)
{
    uint8_t i, d = 0;
    eshot_t *s = eshot;

    if (hit != 0xFF) {
        for (i = 0; i < ESHOTS; ++i, ++s) {
            if (s->time == 1) continue;
            if ((uint8_t)(s->y - ball_y - 1) >= 14) continue;
            d = s->sx - (BALL_X + 1);
            if (d < 14) break;
        }
        if (i == ESHOTS) return;
        s->time = d;
    }
    if (shield >= 10) {
        shield -= 10;
        hit = 0;
        return;
    }
    shield = 0;
    icon[6] = 0;
    hit = R_DEAD;
    sound = S_DEAD;
}

uint8_t rules_enemies(void)
{
    uint8_t i, n;
    enemy_t *e = enemy;

    scenery();
    shield_f ^= 0x80;
    if (!shield_f && shield) --shield;
    icon[6] = shield;
    enemies_shown = 0;
    n = ENEMIES;
    if (cells_shown >= 0x20) {
        i = cells_shown - 0x20;
        n = i >= 0x28 ? 1 : ENEMIES - (i >> 3);
    }
    for (i = 0; i < ENEMIES; ++i, ++e) {
        e->shown = 0;
        if (i >= n) {
            enemy_back(e);
            continue;
        }
        if (!e->flags) spawn_try(e);
        if (e->flags) enemy_pass(e);
    }
    icon[6] = shield;
    eshots_move();
    ball_hurt();
    return hit == R_DEAD ? R_DEAD : R_GOES_ON;
}

/* ---- the ball ---- */

static void ball_keys(void)
{
    uint8_t vx = ball_vx, vy = ball_vy, dy, most = 0x70;

    keys_used = keys;
    dy = 12;
    if (!(mode & M_FLY)) {
        dy = 2;
        keys_used = (keys | K_DOWN) & ~K_UP;
    }
    if ((flags & F_CAT) && fire_held >= 5) return;
    if (keys_used & K_LEFT) vx -= 6;
    if (keys_used & K_RIGHT) vx += 6;
    if (keys_used & K_DOWN) vy += dy;
    if (keys_used & K_UP) vy -= dy;
    if (mode & M_FLY) {
        most = 0x40;
        if (vx & 0x80) ++vx;
        else if (vx) --vx;
        if (vy & 0x80) vy = vy >= 0xFA ? 0 : vy + 6;
        else vy = vy < 6 ? 0 : vy - 6;
    }
    if (vx & 0x80) { if (vx <= 0xE0) vx = 0xE0; }
    else if (vx > 0x20) vx = 0x20;
    if (vy & 0x80) { if (vy <= (uint8_t)-most) vy = -most; }
    else if (vy > most) vy = most;
    if (vx) facing = cat_facing = vx;
    ball_vx = vx;
    ball_vy = vy;
}

static void ball_move(void)
{
    uint8_t v = ball_vy, old = ball_yf;

    old_y = ball_y;
    old_yf = old;
    ball_yf += v << 4;
    ball_y += whole(v) + (ball_yf < old);
    v_now = v = mode & M_BOUNCE ? ball_roll : ball_vx;
    old = scroll_f;
    old_scroll = scroll;
    scroll_f += v << 4;
    v = whole(v);
    scroll += (uint16_t)(v | (v & 0x80 ? 0xFF00 : 0)) + (scroll_f < old);
}

static uint8_t wall_low(uint8_t w) { return w == 4 || (w & 10) == 8; }
static uint8_t wall_high(uint8_t w) { return w == 1 || (w & 10) == 2; }

static void ball_walls(void)
{
    uint8_t w = walls >> 4;

    if (v_now & 0x80 ? wall_low(w) : wall_high(w)) scroll = old_scroll;
    else if (scroll < 0x700) goto sides_done;
    else scroll = (scroll >> 8) == 7 ? 0x6FF : 0;
    v_now = -v_now;
    if (v_now & 0x80 ? !(ball_vx & 0x80) : (ball_vx & 0x80)) ball_vx = -ball_vx;
    ball_roll = ball_vx;
sides_done:
    w = walls & 15;
    if (ball_vy & 0x80 ? !wall_low(w) : !wall_high(w))
        if (ball_y >= 8 && ball_y < 0x7F) return;
    ball_y = old_y;
    ball_yf = old_yf;
    ball_vy = -ball_vy;
    bounced = ball_vy;
    ball_roll = ball_vx;
}

static void ball_turn(void)
{
    uint8_t v = ball_vx & 0x80 ? -ball_vx : ball_vx, old = roll_f;

    v = v << 2 | v >> 6;
    roll_f += v;
    if (roll_f >= old) return;
    ball_frame = (ball_frame + (ball_vx & 0x80 ? -1 : 1)) & 15;
}

/* ---- the cat ---- */

static void cat_near(uint8_t *p, uint8_t to)
{
    uint8_t d = *p - to;

    if (!d) return;
    if (d & 0x80) *p += d == 0xFF ? 1 : 2;
    else *p -= d == 1 ? 1 : 2;
}

static void cat_move(void)
{
    uint8_t y, to, v;

    if (!(flags & F_CAT)) return;
    trail[trail_at] = ball_y;
    trail_at = (trail_at + 1) & 7;
    y = trail[trail_at];
    if (fire_held < 5) {
        if (!cat_wait) {
            cat_y = y;
            goto across;
        }
        --cat_wait;
    } else {
        cat_wait = 0x40;
        v = cat_y;
        if (keys & K_UP) v -= 2;
        else if (keys & K_DOWN) v += 2;
        if (v < 8 || v >= 0x7F) goto across;
        cat_y = v;
        if (keys & (K_UP | K_DOWN)) goto across;
    }
    if (cat_y == y) cat_wait = 0;
    else cat_near(&cat_y, y);
across:
    if (fire_held >= 5) {
        v = cat_x;
        if (keys_used & K_LEFT) {
            v -= 2;
            cat_facing = 0x80;
        } else if (keys_used & K_RIGHT) {
            v += 2;
            cat_facing = 0;
        }
        if (v < 8 || v >= 0xBF) goto walk;
        cat_x = v;
        if (keys_used & (K_LEFT | K_RIGHT)) goto walk;
    }
    to = facing & 0x80 ? BALL_X + 0x16 : BALL_X - 0x10;
    if (cat_x != to) cat_x += (uint8_t)(cat_x - to) & 0x80 ? 2 : -2;
walk:
    cat_anim += 0x20;
    if (!cat_anim) {
        if (ball_vx & 0x80) cat_frame = (cat_frame + 1) & 3;
        else cat_frame = (cat_frame - 1) & 3;
    }
}

static void cat_comes(void)
{
    flags |= F_CAT;
    cat_wait = 0x40;
    cat_x = cat_y = 8;
    trail[trail_at] = ball_y;
    trail_at = (trail_at + 1) & 7;
    trail[trail_at] = ball_y;
}

/* ---- the end of a pass ---- */

/* For the columns at the left and the right of the ball, the bits that count. */
/* WORKAROUND(z88dk #3217): z80asm warns "integer range" for an index into an array of a
 * 16K bank, so each has a pointer to it. The plain form has none. */
static const uint8_t left_body[14] = { 1, 3, 7, 7, 15, 15, 15, 15, 15, 15, 15, 15, 7, 7 };
static const uint8_t right_body[14] = {
    0xE0, 0xF0, 0x78, 0x78, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x36, 0x78, 0x78
};
static const uint8_t *const left = left_body, *const right = right_body;

static void walls_find(void)
{
    uint8_t col = BALL_X / 8, i, y = ball_y, top = 0, mid = 0, low = 0, w = 0;

    for (i = 0; i < 6; ++i) {
        if (rules_pixels(y + i, col)) top |= 1;
        if (rules_pixels(y + i, col + 1)) top |= 2;
        if (rules_pixels(y + 14 + i, col)) low |= 1;
        if (rules_pixels(y + 14 + i, col + 1)) low |= 2;
    }
    if (top & 1) w |= 0x48;
    if (top & 2) w |= 0x18;
    if (low & 1) w |= 0x42;
    if (low & 2) w |= 0x12;
    top = low = 0;
    for (i = 0; i < 14; ++i) {
        uint8_t l = rules_pixels(y + 2 + i, col - 1) & left[i];
        uint8_t r = rules_pixels(y + 2 + i, col + 2) & right[i];
        if (i < 4) { top |= l; mid |= r; }
        if (i >= 4 && i < 12) {
            if (l) w |= 0x80;
            if (r) w |= 0x20;
        }
    }
    if (top) w |= 0x44;
    if (mid) w |= 0x14;
    top = rules_pixels(y + 14, col - 1) & 7;
    top |= rules_pixels(y + 15, col - 1) & 7;
    top |= rules_pixels(y + 16, col - 1) & 3;
    top |= rules_pixels(y + 17, col - 1) & 1;
    if (top) w |= 0x41;
    low = rules_pixels(y + 14, col + 2) & 0x78;
    low |= rules_pixels(y + 15, col + 2) & 0x78;
    low |= rules_pixels(y + 16, col + 2) & 0xF0;
    low |= rules_pixels(y + 17, col + 2) & 0xE0;
    if (low) w |= 0x11;
    walls = w;
}

static uint8_t tunnel(void)
{
    uint16_t a;
    uint8_t i, lo = scroll, at;

    if (!(bounced & 0x80)) return 0;
    a = T_TUNNELS + ((uint16_t)level << 4);
    for (i = 0; i < 4; ++i, a += 4) {
        at = ORIG(a);
        if (lo < at || (uint8_t)(lo - 0x18) >= at) continue;
        if ((uint8_t)(scroll >> 8) != ORIG(a + 1) || ball_y < 0x28) continue;
        level += ORIG(a + 3);
        return 1;
    }
    return 0;
}

static void guard_down(void)
{
    if ((flags & F_BEAM) && guard != 1) --guard;
}

static void ball_step(void)
{
    ball_keys();
    if ((flags & F_CAT) && fire_held >= 5) return;
    ball_move();
    ball_walls();
    ball_turn();
}

uint8_t rules_step(uint8_t n)
{
    if (n == 1) {
        ball_step();
        if (flags & F_CAT) {
            guard_down();
            cat_move();
        }
        if (tunnel()) return R_TUNNEL;
        bounced = 0;
        return R_GOES_ON;
    }
    ball_step();
    cat_move();
    return cauldron_all == 0x15 ? R_FULL : R_GOES_ON;
}

static void shot_new(shot_t *s, uint8_t x, uint8_t y, uint8_t right, uint8_t gap)
{
    uint8_t n = flags & F_BLAZERS ? 2 : 1;

    for (; n; --n, ++s) {
        if (s->col) continue;
        s->col = CELL(x, y) + (right ? gap : 0);
        s->line = y & 0xFE;
        s->y = y;
        s->dir = right ? 1 : 0xFF;
        sound = S_SHOT;
        return;
    }
}

static void spray_new(void)
{
    uint8_t x = BALL_X, y = ball_y, down = 0x14, i;

    if (spray.y) return;
    if (flags & F_SPRAY_CAT) {
        if (!(flags & F_CAT)) return;
        x = cat_x;
        y = cat_y;
        down = 0x0E;
    } else if (!(flags & F_SPRAY_BALL)) return;
    spray_low ^= 0x80;
    if (spray_low) y += down;
    for (i = 0; i < 3; ++i) spray.col[i] = (x >> 3) + i;
    spray.y = y & 0xFC;
    spray.dir = spray_low;
}

static void shots_move(void)
{
    uint8_t i, c;
    shot_t *s = shot;
    uint8_t *p;

    for (i = SHOTS; i; --i, ++s) {
        if (!s->col) continue;
        s->col += s->dir;
        c = s->col & 0x1F;
        if (!c || c == 0x1A) goto gone;
        p = cell + CELL(0, s->line) + c;
        if (*p == col_far && rules_pixels(s->line, c)) goto gone;
        *p = 0x46;
        continue;
gone:
        memset(s, 0, sizeof *s);
    }
}

static void spray_move(void)
{
    uint8_t y = spray.y, i;

    if (!y) return;
    if (spray.dir & 0x80) {
        y += 16;
        if (y >= 0x90) goto gone;
    } else {
        if (y < 0x18) goto gone;
        y -= 16;
    }
    spray.y = y;
    if (spray.col[0]) --spray.col[0];
    if (spray.col[2] && ++spray.col[2] == 0x1A) spray.col[2] = 0;
    for (i = 0; i < 3; ++i)
        if (spray.col[i]) cell[CELL(0, y) | spray.col[i]] = 0x47;
    return;
gone:
    memset(&spray, 0, sizeof spray);
}

static void trigger(void)
{
    if (!(keys_used & K_FIRE)) {
        fire_held = 0;
        return;
    }
    if (fire_held != 0xFF) ++fire_held;
    if (fire_held > 1 && fire_held < 5) return;
    guard = 4;
    flags ^= F_TURN;
    if (flags & F_DOUBLE)
        shot_new(shot, BALL_X, ball_y + 8, !(flags & F_TURN), 2);
    else
        shot_new(shot, BALL_X, ball_y + 8, !(facing & 0x80), 2);
    if (flags & F_CAT) shot_new(shot + 2, cat_x, cat_y, !(cat_facing & 0x80), 1);
    spray_new();
}

void rules_pearl(uint8_t which)
{
    if (++which == icon_count) which = 0;
    icon_now = which;
}

/* Takes the icon that is lit. */
void rules_choose(void)
{
    uint8_t n = icon_now, i;

    switch (n) {
    case 0:
    case 1:
        icon[n] = icon[n] << 1 | 1;
        break;
    case 2:
        if (!icon[2]) icon[2] = 9;
        break;
    case 3:
        icon[3] = 1;
        break;
    case 4:
        icon[4] = icon[4] == 0x10 ? 0x20 : 0x10;
        break;
    case 5:
        for (i = 0; i < ENEMIES; ++i) enemy[i].flags &= ~E_WHOLE;
        break;
    case 6:
        if (!shield) shield = icon[6] = 0xFF;
        break;
    }
    if (icon[2] && !(flags & F_CAT)) cat_comes();
    if (icon[1] & 1) flags |= F_BEAM;
    if (icon[1] & 2) flags |= F_DOUBLE;
    if (icon[0] & 1) mode = icon[0] & 2 ? M_FLY : M_THRUST;
    if (icon[3] & 1) flags |= F_BLAZERS;
    flags = (flags & 0xCF) | icon[4];
    icon_now = 0xFF;
}

/* Left and right in turn, four times and without a rest, takes the icon. */
static uint8_t wiggled(void)
{
    if ((keys_used & 3) == (wiggle ^ 1)) {
        wiggle ^= 3;
        if (++wiggle_n != 4) return 0;
        wiggle_n = wiggle_idle = 0;
        return 1;
    }
    if (++wiggle_idle == 5) wiggle_n = wiggle_idle = 0;
    return 0;
}

void rules_fire(void)
{
    uint8_t i;
    uint16_t at;

    memset(cell, 0, sizeof cell);
    cells_scenery();
    walls_find();
    if (pearls) rules_pearl(icon_now);
    pearls = 0;
    trigger();
    shots_move();
    spray_move();
    if (flags & F_CAT)
        cells_of(CELL(cat_x, cat_y), 3, 3, shield ? 0x46 : icon[2] == 1 ? 0x43 : 0x44);
    cells_of(CELL(BALL_X, ball_y), 3, 3, shield ? 0x46 : 0x44);
    if ((flags & F_BEAM) && guard != 1) {
        --guard;
        i = ball_y - 10;
        if (ball_y >= 10 && i >= 8) cells_of(CELL(BALL_X, i), 2, 2, shield ? 0x46 : 0x44);
        i = ball_y + 0x14;
        if (i < 0x88) cells_of(CELL(BALL_X, i), 2, 2, shield ? 0x46 : 0x44);
    }
    cells_enemies();
    for (i = 0; i < 5; ++i) {
        at = ORIGW(T_STARS + 4 * i) - 0x5800;
        if (!cell[at]) cell[at] = 6;
    }
    for (i = 0; i < ESHOTS; ++i)
        if (eshot[i].shown) {
            at = CELL(eshot[i].sx, eshot[i].y);
            if (!(cell[at] & 0x40)) cell[at] = 7;
        }
    if (wiggled()) rules_choose();
}

/* The lab: what the player takes there is for each ball from the next one on. */
static uint8_t keep_icon[7], keep_now, keep_mode, keep_flags, keep_shield;

void rules_lab_in(void)
{
    memcpy(keep_icon, icon, 7);
    keep_now = icon_now;
    keep_mode = mode;
    keep_flags = flags;
    keep_shield = shield;
    rules_template();
    icon_count = 5;
}

void rules_lab_take(void)
{
    rules_choose();
    memcpy(perm, icon, 7);
    perm_mode = mode;
    perm_flags = flags;
}

/* Returns 1 when the player has won. */
uint8_t rules_lab_out(void)
{
    memcpy(icon, keep_icon, 7);
    icon_now = keep_now;
    mode = keep_mode;
    flags = keep_flags;
    shield = keep_shield;
    icon_count = 7;
    icon[2] = 9;
    ++lives;
    rules_unlock(1);
    return !col_need && !rules_open();
}

uint8_t rules_pour(void)
{
    uint8_t i;

    if (!cauldron_all) return 0;
    --cauldron_all;
    for (i = 0; i < 3; ++i)
        if (need[i]) {
            --need[i];
            --cauldron[i];
            break;
        }
    return 1;
}
