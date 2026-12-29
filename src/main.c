/* Start-up, then the game. Interrupts are off until the game turns them on. */
#include <stdint.h>
#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "mem/mem.h"
#include "file/file.h"
#include "spooge.h"
#include "game/game.h"
#include "game/orig.h"
#include "view/art.h"
#include "flow/flow.h"

#define COLOURS_SIZE 912        /* data/art.nxp, after data/art.msk */

uint8_t font[96 * 8];           /* the letters of the ROM */

/* Our data is before SPO/OGE's in the NEX: art.msk, then art.nxp. */
static uint8_t data_load(void)
{
    uint8_t page = PAGE_ART, r = SPO_OK, old = sp_mmu_slot_get(3);
    uint32_t left = ART_SIZE;
    int32_t back = ART_SIZE + COLOURS_SIZE;

    if (sp_nex_data_seek(-back)) return SPO_PROGRAM;
    for (; left && r == SPO_OK; left -= 8192) {
        ZXN_WRITE_MMU3(page++);
        if (sp_nex_data_read((void *)0x6000, 8192) != 8192) r = SPO_PROGRAM;
    }
    ZXN_WRITE_MMU3(PAGE_COLOURS);
    if (sp_nex_data_read((void *)0x6000, COLOURS_SIZE) != COLOURS_SIZE) r = SPO_PROGRAM;
    ZXN_WRITE_MMU3(old);
    return r;
}

typedef struct { uint16_t at, count; } run_t;
static const run_t runs[ART_RUNS] = { ART_RUN_LIST };
static uint8_t *art;
static uint8_t art_page;

/* Eight pixels: the original's bits as 0 and 255 over the mask. */
static void art_byte(uint8_t v)
{
    uint8_t k;

    for (k = 8; k; --k, v <<= 1) {
        if (v & 0x80) *art ^= 0xFF;
        ++art;
    }
    if (art == (uint8_t *)0x8000) {
        art = (uint8_t *)0x6000;
        ZXN_WRITE_MMU3(++art_page);
    }
}

static void art_finish(void)
{
    uint8_t i, y, k;
    uint16_t n;
    const uint8_t *from;

    art_page = PAGE_ART;
    art = (uint8_t *)0x6000;
    ZXN_WRITE_MMU3(art_page);
    for (i = 0; i < ART_RUNS; ++i) {
        ZXN_WRITE_MMU2(ORIG_PAGE(runs[i].at));
        from = (const uint8_t *)0x4000 + (runs[i].at & 0x1FFF);
        for (n = runs[i].count; n; --n) art_byte(*from++);
    }
    /* The title has the order of the Spectrum's screen. */
    art_page = ART_PAGE(ART_TITLE);
    art = (uint8_t *)0x6000;
    ZXN_WRITE_MMU3(art_page);
    ZXN_WRITE_MMU2(ORIG_PAGE(0xE000));
    for (y = 0; y < 128; ++y) {
        from = (const uint8_t *)0x4000 + ((uint16_t)(y & 0xC0) << 5 | (uint16_t)(y & 7) << 8 | (y & 0x38) << 2);
        for (k = 32; k; --k) art_byte(*from++);
    }
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    memcpy(font, (const void *)0x3D00, sizeof font);
    if (orig_load() != SPO_OK || data_load() != SPO_OK)
        for (;;)                            /* the card failed after the start */
            ;
    art_finish();                           /* no file call after this */
    orig_windows();
    machine_start();
    sp_far16(flow_run, SP_BANK16(BANK_FLOW));
    for (;;)
        ;
}
