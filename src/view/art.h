/* Written by tools/art/paint.py. Places in the finished pictures, in pixels. */
#ifndef ART_H
#define ART_H

#define INK_FAR 0x40
#define INK_NEAR 0x58
#define INK_GROUND 0x70
#define INK_SPRITES 0x78
#define ART_SIZE 114688UL
#define ART_S7580 11072UL
#define ART_S6770 12672UL
#define ART_S6400 18432UL
#define ART_S64A0 19712UL
#define ART_S6360 21312UL
#define ART_S6310 22592UL
#define ART_S6270 23232UL
#define ART_GROUND0 47808UL
#define ART_BALL0 48832UL
#define ART_BALL10 51392UL
#define ART_CAT0 52928UL
#define ART_APPEAR0 53760UL
#define ART_APPEAR10 56320UL
#define ART_PEARL0 57856UL
#define ART_DROP0 58112UL
#define ART_DISH0 59648UL
#define ART_BANG0 61184UL
#define ART_RING0 61952UL
#define ART_TILE0 62208UL
#define ART_HOOP0 62464UL
#define ART_MOLECULE0 62720UL
#define ART_GUARD0 63232UL
#define ART_ICON0 63488UL
#define ART_ICON10 69248UL
#define ART_CAULDRON0 70400UL
#define ART_LEVEL0 70976UL
#define ART_KNOT0 71552UL
#define ART_LINE0 71936UL
#define ART_LETTER0 72064UL
#define ART_LETTER10 72704UL
#define ART_WIZARD0 73024UL
#define ART_POT0 75328UL
#define ART_LABCAT0 75904UL
#define ART_PIPE0 77056UL
#define ART_TITLE 81920UL

/* A picture of the scenery: its address, its place / 64. */
#define ART_PIECES 50
#define ART_PIECE_LIST \
    { 0x7F9F, 0 }, { 0x7DBF, 12 }, { 0x7D6F, 20 }, { 0x7F3F, 30 }, { 0x7DFF, 42 }, \
    { 0x7E8F, 57 }, { 0x7E77, 63 }, { 0x78B8, 66 }, { 0x7838, 75 }, { 0x7798, 91 }, \
    { 0x76F8, 111 }, { 0x76A8, 131 }, { 0x7648, 141 }, { 0x7558, 153 }, { 0x6298, 158 }, \
    { 0x7580, 173 }, { 0x75F8, 188 }, { 0x6770, 198 }, { 0x6658, 223 }, { 0x6568, 258 }, \
    { 0x6400, 288 }, { 0x64A0, 308 }, { 0x6360, 333 }, { 0x6310, 353 }, { 0x6270, 363 }, \
    { 0x7EBF, 368 }, { 0x6F66, 384 }, { 0x6F1E, 393 }, { 0x7477, 402 }, { 0x7397, 430 }, \
    { 0x71C7, 458 }, { 0x7207, 466 }, { 0x7147, 516 }, { 0x708E, 526 }, { 0x6ECE, 541 }, \
    { 0x6FCE, 551 }, { 0x6FAE, 575 }, { 0x6DDC, 579 }, { 0x6E7C, 589 }, { 0x6E2C, 599 }, \
    { 0x6D6C, 609 }, { 0x6D1C, 623 }, { 0x7A3F, 633 }, { 0x7CF7, 654 }, { 0x7AE7, 669 }, \
    { 0x7C47, 678 }, { 0x7BA7, 690 }, { 0x7B2F, 710 }, { 0x7CA7, 725 }, { 0x79DF, 735 }

/* The bits of the originals, in the order of the data: address, bytes. */
#define ART_RUNS 63
#define ART_RUN_LIST \
    { 0x7F9F, 96 }, { 0x7DBF, 64 }, { 0x7D6F, 80 }, { 0x7F3F, 96 }, { 0x7DFF, 120 }, \
    { 0x7E8F, 48 }, { 0x7E77, 24 }, { 0x78B8, 72 }, { 0x7838, 128 }, { 0x7798, 160 }, \
    { 0x76F8, 160 }, { 0x76A8, 80 }, { 0x7648, 96 }, { 0x7558, 40 }, { 0x6298, 120 }, \
    { 0x7580, 200 }, { 0x6770, 200 }, { 0x6658, 280 }, { 0x6568, 240 }, { 0x6400, 360 }, \
    { 0x6360, 160 }, { 0x6310, 80 }, { 0x6270, 40 }, { 0x7EBF, 128 }, { 0x6F66, 72 }, \
    { 0x6F1E, 72 }, { 0x7477, 224 }, { 0x7397, 224 }, { 0x71C7, 464 }, { 0x7147, 80 }, \
    { 0x708E, 120 }, { 0x6ECE, 80 }, { 0x6FCE, 192 }, { 0x6FAE, 32 }, { 0x6DDC, 80 }, \
    { 0x6E7C, 80 }, { 0x6E2C, 80 }, { 0x6D6C, 112 }, { 0x6D1C, 80 }, { 0x7A3F, 168 }, \
    { 0x7CF7, 120 }, { 0x7AE7, 72 }, { 0x7C47, 96 }, { 0x7BA7, 160 }, { 0x7B2F, 120 }, \
    { 0x7CA7, 80 }, { 0x79DF, 96 }, { 0x84E8, 128 }, { 0x8000, 512 }, { 0x8248, 26 }, \
    { 0x8268, 26 }, { 0x8288, 26 }, { 0x82A8, 26 }, { 0x82E8, 512 }, { 0x8568, 608 }, \
    { 0x8BF8, 64 }, { 0x8D28, 32 }, { 0x87C8, 1072 }, { 0x8CB0, 120 }, { 0x8D48, 288 }, \
    { 0x8E98, 72 }, { 0xBF70, 144 }, { 0x7900, 165 }

#endif
