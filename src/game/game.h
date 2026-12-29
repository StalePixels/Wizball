/* What the banks of the game share. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "pages.h"

/* machine.c, main memory */
extern volatile uint8_t ticks;          /* fiftieths of a second */
extern volatile uint8_t sound_now;      /* the next sound for the interrupt */
extern uint8_t control;                 /* 1 to 4, as in the menu */
extern uint8_t key_row[5], key_bit[5];  /* fire, up, down, right, left */

void machine_start(void);
void tick_wait(void);                   /* to the next fiftieth */
uint8_t keys_read(void);
uint8_t key_down(uint8_t row, uint8_t bit);
void sound_play(uint8_t n);

/* The banks: the first argument says what to do. */
#define V_START 0               /* sprites, palettes, tilemap */
#define V_LEVEL 1               /* the whole play area and the panel */
#define V_FRAME 2               /* a = 1 or 2, the step of the pass */
#define V_CLEAR 3               /* an empty Layer 2, no sprites, no panel */
#define V_TITLE 4
#define V_TEXT 5                /* a text of the original: address, x, y */
#define V_PANEL 6               /* all of it */
#define V_CHANGE 13             /* what changed in the panel */
#define V_PIC 7                 /* the lab: place / 64, width in cells, x, y */
#define V_CHAR 8                /* a = the letter, x, y */
#define V_APPEAR 9              /* a = 0 to 15, 16 for the ball */
#define V_SINK 10               /* a = lines of the ball that are gone */
#define V_PIPE 11               /* a = lines of the pipe, 0 to 33 */
#define V_OUT 12                /* a = x of the ball that comes out of it */
typedef struct { uint8_t what, a, x, y; uint16_t at; } view_t;
extern view_t view_args;
void view(uint8_t what, uint8_t a);
void view_at(uint8_t what, uint16_t at, uint8_t a, uint8_t x, uint8_t y);

#define RU_FIRST 0
#define RU_NEW_GAME 1
#define RU_LIVES_DOWN 2
#define RU_LEVEL 3
#define RU_ENEMIES 4
#define RU_STEP1 5
#define RU_STEP2 6
#define RU_FIRE 7
#define RU_LAB_IN 8
#define RU_LAB_TAKE 9
#define RU_LAB_OUT 10
#define RU_POUR 11
#define RU_PEARL 12
uint8_t rules(uint8_t what);

#endif
