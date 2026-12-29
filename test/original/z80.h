/* A Z80 with the memory, the timing, the paging and the AY registers of a 128K
 * Spectrum. It runs the player's own copy of the original, for comparison.
 * machine.py has the same structure. */
#ifndef Z80_H
#define Z80_H
#include <stdint.h>

typedef struct {
    uint8_t ram[9][16384];  /* banks 0 to 7, then the ROM */
    uint8_t a, f, b, c, d, e, h, l, a2, f2, b2, c2, d2, e2, h2, l2, i, r;
    uint16_t ix, iy, sp, pc;
    uint8_t iff, im, halted;
    uint8_t keys[8];        /* half rows from CAPS to SPACE, 1 = pressed */
    uint8_t kempston;
    uint8_t bank, is48, ay_reg, ay[16];
    long long t;            /* T-states since the start */
    long long frame;        /* the frame of the last interrupt */
} z80_t;

#define FRAME_T 70908
#define LINE_T 228
void z80_step(z80_t *z);
int z80_run(z80_t *z, int stop, long long limit);
#endif
