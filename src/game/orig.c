/* The player's tape in memory. docs/map.md has the packed form. */
#include <stdint.h>
#include <arch/zxn.h>

#include "mem/mem.h"
#include "spooge.h"
#include "orig.h"

#define TAPE_PACKED 7110UL
#define TAPE_LENGTH 27145
#define MARK 0x9A

static orig_read_t packed = { 0, TAPE_PACKED, TAPE_LENGTH, PAGE_PACKED, 0 };

void orig_windows(void)
{
    ZXN_WRITE_MMU0(ORIG_PAGE(0xA000));
    ZXN_WRITE_MMU1(ORIG_PAGE(0xC000));
    ZXN_WRITE_MMU2(ORIG_PAGE(0x8000));
    ZXN_WRITE_MMU3(ORIG_PAGE(0x6000));
}

/* The packed data is read from its end, in MMU3. The output goes down from
 * 0xFDE3. A copy comes from less than 2K above, so MMU6 has the page of the
 * output and MMU7 the page above it. */
static const uint8_t *from;
static uint8_t from_page;

static uint8_t packed_byte(void)
{
    if (from == (const uint8_t *)0x6000) {
        from = (const uint8_t *)0x8000;
        ZXN_WRITE_MMU3(--from_page);
    }
    return *--from;
}

static void unpack(void)
{
    uint8_t *to = (uint8_t *)0xC000 + (0xFDE4 & 0x1FFF), *copy;
    uint8_t page = ORIG_PAGE(0xE000), v, n;
    uint16_t left = 0xFDE4 - 0x6100;

    from_page = PAGE_PACKED + (TAPE_LENGTH >> 13);
    from = (const uint8_t *)0x6000 + (TAPE_LENGTH & 0x1FFF);
    ZXN_WRITE_MMU3(from_page);
    ZXN_WRITE_MMU6(page);
    ZXN_WRITE_MMU7(page + 1);
    while (left) {
        n = 1;
        copy = 0;
        v = packed_byte();
        if (v == MARK) {
            v = packed_byte();
            if (v) {
                n = (v >> 3) + 3;
                copy = to + ((uint16_t)(v & 7) << 8 | packed_byte());
            } else v = MARK;
        }
        left -= n;
        do {
            if (to == (uint8_t *)0xC000) {
                to = (uint8_t *)0xE000;
                if (copy) copy += 0x2000;
                ZXN_WRITE_MMU7(page);
                ZXN_WRITE_MMU6(--page);
            }
            --to;
            *to = copy ? *copy-- : v;
        } while (--n);
    }
}

uint8_t orig_load(void)
{
    uint8_t r, old3, old6, old7;

    r = (uint8_t)(uint16_t)sp_far8_ptr(orig_read, &packed, SPO_PAGE_DISK);
    if (r != SPO_OK) return r;
    old3 = ZXN_READ_MMU3();
    old6 = ZXN_READ_MMU6();
    old7 = ZXN_READ_MMU7();
    unpack();
    ZXN_WRITE_MMU3(old3);
    ZXN_WRITE_MMU6(old6);
    ZXN_WRITE_MMU7(old7);
    return SPO_OK;
}
