/* Every page and bank of the game above those of SPO/OGE (src/spooge.h). All
 * are below 96: the game runs on a Next with 1 MB. */
#ifndef PAGES_H
#define PAGES_H

#define BANK_RULES 16           /* pages 32, 33 */
#define BANK_VIEW 17            /* pages 34, 35 */
#define BANK_FLOW 18            /* pages 36, 37 */

#define PAGE_ORIG 48            /* 48 to 52: the original's 0x6000 to 0xFFFF */
#define PAGE_PACKED 53          /* 53 to 56: the packed data. Free after the start */
#define PAGE_ART 57             /* 57 to 70: the finished pictures, a byte a pixel */
#define PAGE_COLOURS 71         /* data/art.nxp */
#define ORIG_PAGE(a) ((uint8_t)(PAGE_ORIG - 3 + ((uint16_t)(a) >> 13)))
#define ART_PAGE(o) ((uint8_t)(PAGE_ART + (uint8_t)((uint32_t)(o) >> 13)))
#define ART_OFS(o) ((uint16_t)(o) & 0x1FFF)

#endif
