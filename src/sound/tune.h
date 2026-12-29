/* Plays the original's tunes and effects from the player's file. docs/map.md
 * has the formats. */
#ifndef TUNE_H
#define TUNE_H
#include <stdint.h>

extern uint8_t ay[14];          /* what the AY must have after this frame */

/* A sound by the original's number: 3 stops the tune, 5 to 12 start one, 13 to
 * 21 are effects. Any other number does nothing. */
void tune_sound(uint8_t n);
void tune_frame(void);          /* 50 times a second */
#endif
