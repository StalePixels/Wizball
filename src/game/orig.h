/* The original's memory in the game. Five windows stay where they are during
 * play, so a read costs no paging. There is no ROM then, and no file call is
 * possible.
 *
 *   MMU0  0xA000 to 0xBFFF   tables                ORIG(a)
 *   MMU1  0xC000 to 0xDFFF   sound                 ORIG_SOUND(a)
 *   MMU2  0x8000 to 0x9FFF   sprites, the ground   ORIG_LOW(a)
 *   MMU3  0x6000 to 0x7FFF   the scenery           ORIG_PIC(a)
 *
 * A function that maps something else in MMU2 or MMU3 calls orig_windows()
 * before it returns. The interrupt uses MMU1 only. */
#ifndef ORIG_H
#define ORIG_H

#include <stdint.h>

#define ORIG(a) (*(const uint8_t *)((uint16_t)(a) - 0xA000))
#define ORIG_SOUND(a) ((const uint8_t *)((uint16_t)(a) - 0xA000))
#define ORIG_LOW(a) (*(const uint8_t *)((uint16_t)(a) - 0x4000))
#define ORIG_PIC(a) (*(const uint8_t *)(uint16_t)(a))

/* The maps of the levels are at 0xF000, in MMU3 between these two. */
#define ORIG_MAPS_IN() ZXN_WRITE_MMU3(ORIG_PAGE(0xF000))
#define ORIG_MAPS_OUT() ZXN_WRITE_MMU3(ORIG_PAGE(0x6000))
#define ORIG_MAP(a) (*(const uint8_t *)((uint16_t)(a) - 0x8000))

#include <arch/zxn.h>
#include "pages.h"

uint8_t orig_load(void);        /* reads and unpacks. SPO_OK, or a result of spooge.h */
void orig_windows(void);

#endif
