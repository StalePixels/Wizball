/* The rules of the game. They change this state and never draw. docs/map.md
 * has every rule with its numbers.
 *
 * A pass is two steps of 1/50 s. Enemies and shots move once a pass, the ball
 * and the cat in each step. Positions are those of the original: X on the
 * screen from its left edge, y from its top edge, in pixels. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

/* A byte or a word of the original's memory. game/orig.h has the windows. */
#ifdef RULES_HOST
extern uint8_t orig_mem[65536];
#define ORIG(a) (orig_mem[(uint16_t)(a)])
#define ORIG_LOW(a) ORIG(a)
#define ORIG_PIC(a) ORIG(a)
#define ORIG_MAP(a) ORIG(a)
#define ORIG_MAPS_IN()
#define ORIG_MAPS_OUT()
#else
#include "../game/orig.h"
#endif
#define ORIGW(a) ((uint16_t)(ORIG(a) | (uint16_t)ORIG((a) + 1) << 8))

#define LEVELS 6
#define PIECES 40
#define ENEMIES 6
#define ESHOTS 4
#define SHOTS 4                 /* 0 and 1 of the ball, 2 and 3 of the cat */
#define BALL_X 0x68

/* The keys. */
#define K_LEFT 0x01
#define K_RIGHT 0x02
#define K_DOWN 0x04
#define K_UP 0x08
#define K_FIRE 0x10

/* flags */
#define F_BLAZERS 0x01          /* two shots at a time */
#define F_DOUBLE 0x04           /* shots go left and right in turn */
#define F_BEAM 0x08             /* a guard above and below the ball */
#define F_SPRAY_BALL 0x10
#define F_SPRAY_CAT 0x20
#define F_CAT 0x40
#define F_TURN 0x80

/* mode */
#define M_BOUNCE 1              /* the ball turns, and moves on a bounce */
#define M_THRUST 2
#define M_FLY 4

/* An enemy's flags. The top two bits say what it is. */
#define E_STILL 0x01
#define E_LEVEL 0x02            /* no gravity */
#define E_CIRCLE 0x04
#define E_SMALL 0x08            /* two cells high */
#define E_HITS 0x10             /* a hit counts */
#define E_WHOLE 0x20            /* not hit yet */
#define E_KIND 0xC0
#define E_PEARL 0x40
#define E_BANG 0x80
#define E_DROP 0xC0

typedef struct {
    uint8_t vx, vy, xf;
    uint16_t x;
    uint8_t yf, y, oldy, frame, sx, idx, seq, flags, colour;
    uint16_t anim;
    uint8_t type, place;
    uint8_t shown;              /* on the screen in this pass */
} enemy_t;

typedef struct { uint8_t sx, y; uint16_t x; uint8_t dir, time, shown; } eshot_t;
typedef struct { uint8_t col, line, y, dir; } shot_t;
typedef struct { uint8_t col[3], y, dir; } spray_t;
typedef struct { uint16_t gfx, x; uint8_t w, h, row, second; } piece_t;

/* What a pass can end in. */
#define R_GOES_ON 0
#define R_DEAD 1
#define R_TUNNEL 2
#define R_FULL 3                /* the last cauldron is full */

/* Sounds, by the original's numbers. */
#define S_STOP 3
#define S_TUNE_OVER 6
#define S_TUNE_MENU 7
#define S_TUNE_READY 8
#define S_TUNE_LAB 10
#define S_SHOT 13
#define S_DEAD 14
#define S_PEARL 15
#define S_HIT 16
#define S_ENEMY_SHOT 17
#define S_WAVE 18
#define S_TUNNEL 19
#define S_CAT_HIT 20
#define S_CAT_DEAD 21

extern uint8_t level, level_open, won, lives, score[6], hiscore[6];
extern uint8_t keys, keys_used, fire_held, guard, sound;
extern uint16_t scroll;
extern uint8_t scroll_f, ball_y, ball_yf, ball_roll, ball_vx, ball_vy, ball_frame;
extern uint8_t facing, cat_facing, bounced, walls;
extern uint8_t cat_x, cat_y, cat_anim, cat_frame;
extern uint8_t icon[7], icon_now, icon_count, perm[7], perm_mode, perm_flags, shield, mode, flags;
extern uint8_t pearls, hit, cauldron[3], need[3], cauldron_all, drop, drop_attr;
extern uint8_t col_far, col_near, col_ground, col_need, colours[18];
extern uint8_t to_kill, fire_rate, fire_wait, spawn[256];
extern uint8_t piece_count, cells_shown, enemies_shown;
extern piece_t piece[PIECES];
extern enemy_t enemy[ENEMIES];
extern eshot_t eshot[ESHOTS];
extern shot_t shot[SHOTS];
extern spray_t spray;
extern uint8_t cell[32 * 32];   /* the colours of the screen's cells. 24 rows count */

uint8_t rules_rand(void);       /* 0 to 255, from the program */

void rules_first(void);         /* the first game after the start, then one half pass */
void rules_new_game(void);      /* each game after that */
void rules_lives_down(void);    /* the icons and the waves after a ball is lost */
void rules_level(void);         /* goes to `level` */
void rules_waves(uint8_t dead);
void rules_unlock(uint8_t n);   /* the colours; n = 1 opens the next one */
uint8_t rules_open(void);       /* finds the first level that is not done */
void rules_pearl(uint8_t which);
void rules_choose(void);
void rules_template(void);
void rules_lab_in(void);
void rules_lab_take(void);
uint8_t rules_lab_out(void);
uint8_t rules_pour(void);       /* one unit out of the cauldrons, 0 at the end */

uint8_t rules_enemies(void);    /* the start of a pass: enemies, their shots */
uint8_t rules_step(uint8_t n);  /* step 1 or 2: the ball and the cat */
void rules_fire(void);          /* the end of a pass: shots and icons */
uint8_t rules_pixels(uint8_t y, uint8_t col);
#endif
