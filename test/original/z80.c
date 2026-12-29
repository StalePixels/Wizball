#include "z80.h"

#define SF 0x80
#define ZF 0x40
#define HF 0x10
#define PF 0x04
#define NF 0x02
#define CF 0x01
#define W(h, l) ((uint16_t)((h) << 8 | (uint8_t)(l)))

/* The ULA holds the CPU back while it reads the picture. */
static void wait_ula(z80_t *z, uint16_t a)
{
    static const uint8_t d[8] = {6, 5, 4, 3, 2, 1, 0, 0};
    long t;
    if ((a & 0xC000) != 0x4000 && !((a & 0xC000) == 0xC000 && (z->bank & 1))) return;
    t = (long)(z->t % FRAME_T) - 14361;
    if (t < 0 || t >= 192 * LINE_T || t % LINE_T >= 128) return;
    z->t += d[(t % LINE_T) & 7];
}
static uint8_t *at(z80_t *z, uint16_t a)
{
    static const uint8_t bank[3] = {8, 5, 2};
    return &z->ram[a < 0xC000 ? bank[a >> 14] : z->bank][a & 0x3FFF];
}
uint8_t z80_peek(z80_t *z, uint16_t a) { return *at(z, a); }
void z80_poke(z80_t *z, uint16_t a, uint8_t v) { *at(z, a) = v; }
static uint8_t rd(z80_t *z, uint16_t a) { wait_ula(z, a); z->t += 3; return *at(z, a); }
static void wr(z80_t *z, uint16_t a, uint8_t v) { wait_ula(z, a); z->t += 3; if (a >= 0x4000) *at(z, a) = v; }
static uint8_t n8(z80_t *z) { return rd(z, z->pc++); }
static uint16_t n16(z80_t *z) { uint8_t l = n8(z); return W(n8(z), l); }
static uint16_t rd16(z80_t *z, uint16_t a) { uint8_t l = rd(z, a); return W(rd(z, a + 1), l); }
static void wr16(z80_t *z, uint16_t a, uint16_t v) { wr(z, a, v); wr(z, a + 1, v >> 8); }
static void push(z80_t *z, uint16_t v) { z->sp -= 2; wr16(z, z->sp, v); }
static uint16_t pop(z80_t *z) { uint16_t v = rd16(z, z->sp); z->sp += 2; return v; }

static uint8_t szp(uint8_t v)
{
    uint8_t p = v; p ^= p >> 4; p ^= p >> 2; p ^= p >> 1;
    return (v & 0xA8) | (v ? 0 : ZF) | (p & 1 ? 0 : PF);
}
static uint8_t in(z80_t *z, uint16_t port)
{
    uint8_t v = 0xFF; int i;
    z->t += 4;
    if (!(port & 1)) { for (i = 0; i < 8; i++) if (!(port >> (8 + i) & 1)) v &= ~z->keys[i]; return v; }
    if ((port & 0xFF) == 0x1F) return z->kempston;
    return v;
}
static void out(z80_t *z, uint16_t port, uint8_t v)
{
    z->t += 4;
    if ((port & 0x8002) == 0) { if (!z->is48) z->bank = v & 7; }
    else if ((port & 0xC002) == 0xC000) z->ay_reg = v & 15;
    else if ((port & 0xC002) == 0x8000) z->ay[z->ay_reg] = v;
}

static void alu(z80_t *z, int op, uint8_t v)
{
    int a = z->a, c = (op == 1 || op == 3) ? z->f & CF : 0, r;
    switch (op) {
    case 0: case 1:
        r = a + v + c;
        z->f = (r & 0xA8) | ((r & 0xFF) ? 0 : ZF) | ((a ^ v ^ r) & HF) | ((~(a ^ v) & (a ^ r) & 0x80) >> 5) | (r >> 8 & 1);
        z->a = r; break;
    case 2: case 3: case 7:
        r = a - v - c;
        z->f = (r & 0xA8) | ((r & 0xFF) ? 0 : ZF) | ((a ^ v ^ r) & HF) | (((a ^ v) & (a ^ r) & 0x80) >> 5) | NF | (r >> 8 & 1);
        if (op != 7) z->a = r; break;
    case 4: z->a &= v; z->f = szp(z->a) | HF; break;
    case 5: z->a ^= v; z->f = szp(z->a); break;
    case 6: z->a |= v; z->f = szp(z->a); break;
    }
}
static uint8_t incdec(z80_t *z, uint8_t v, int dec)
{
    uint8_t r = dec ? v - 1 : v + 1;
    z->f = (z->f & CF) | (r & 0xA8) | (r ? 0 : ZF);
    if (dec) z->f |= NF | ((v & 15) ? 0 : HF) | (v == 0x80 ? PF : 0);
    else z->f |= ((r & 15) ? 0 : HF) | (r == 0x80 ? PF : 0);
    return r;
}
static uint8_t shift(z80_t *z, int op, uint8_t v)
{
    uint8_t c = z->f & CF, r = 0, o = 0;
    switch (op) {
    case 0: o = v >> 7; r = v << 1 | o; break;
    case 1: o = v & 1; r = v >> 1 | o << 7; break;
    case 2: o = v >> 7; r = v << 1 | c; break;
    case 3: o = v & 1; r = v >> 1 | c << 7; break;
    case 4: o = v >> 7; r = v << 1; break;
    case 5: o = v & 1; r = (v >> 1) | (v & 0x80); break;
    case 6: o = v >> 7; r = v << 1 | 1; break;
    case 7: o = v & 1; r = v >> 1; break;
    }
    z->f = szp(r) | o;
    return r;
}
static int cond(z80_t *z, int c)
{
    static const uint8_t m[4] = {ZF, CF, PF, SF};
    return !(z->f & m[c >> 1]) == !(c & 1);
}
static uint16_t hl(z80_t *z, int ix) { return ix == 1 ? z->ix : ix == 2 ? z->iy : W(z->h, z->l); }
static void sethl(z80_t *z, int ix, uint16_t v)
{
    if (ix == 1) z->ix = v; else if (ix == 2) z->iy = v; else { z->h = v >> 8; z->l = v; }
}
static uint8_t getr(z80_t *z, int r, int ix)
{
    switch (r) {
    case 0: return z->b; case 1: return z->c; case 2: return z->d; case 3: return z->e;
    case 4: return hl(z, ix) >> 8; case 5: return hl(z, ix);
    default: return z->a;
    }
}
static void setr(z80_t *z, int r, int ix, uint8_t v)
{
    switch (r) {
    case 0: z->b = v; break; case 1: z->c = v; break; case 2: z->d = v; break; case 3: z->e = v; break;
    case 4: sethl(z, ix, W(v, hl(z, ix))); break;
    case 5: sethl(z, ix, W(hl(z, ix) >> 8, v)); break;
    default: z->a = v;
    }
}
static uint16_t rp(z80_t *z, int i, int ix)
{
    return i == 0 ? W(z->b, z->c) : i == 1 ? W(z->d, z->e) : i == 2 ? hl(z, ix) : z->sp;
}
static void setrp(z80_t *z, int i, int ix, uint16_t v)
{
    if (i == 0) { z->b = v >> 8; z->c = v; } else if (i == 1) { z->d = v >> 8; z->e = v; }
    else if (i == 2) sethl(z, ix, v); else z->sp = v;
}
static uint16_t disp(z80_t *z, int ix)
{
    int8_t d;
    if (!ix) return hl(z, 0);
    d = n8(z); z->t += 5;
    return hl(z, ix) + d;
}
#define SWAP(x, y) do { uint8_t t_ = x; x = y; y = t_; } while (0)

static void ed(z80_t *z)
{
    uint8_t op = rd(z, z->pc++), y = op >> 3 & 7, o = op & 7, v, k;
    uint16_t a, h, bc, de;
    long r;
    z->t++;
    if (op >= 0x40 && op < 0x80) switch (o) {
    case 0: v = in(z, W(z->b, z->c)); if (y != 6) setr(z, y, 0, v); z->f = (z->f & CF) | szp(v); break;
    case 1: out(z, W(z->b, z->c), y == 6 ? 0 : getr(z, y, 0)); break;
    case 2:
        h = hl(z, 0); a = rp(z, y >> 1, 0); z->t += 7;
        if (y & 1) {
            r = (long)h + a + (z->f & CF);
            z->f = (~(h ^ a) & (h ^ r) & 0x8000) >> 13;
        } else {
            r = (long)h - a - (z->f & CF);
            z->f = NF | (((h ^ a) & (h ^ r) & 0x8000) >> 13);
        }
        z->f |= (r >> 8 & 0xA8) | ((r & 0xFFFF) ? 0 : ZF) | ((h ^ a ^ r) >> 8 & HF) | (r >> 16 & 1);
        sethl(z, 0, r); break;
    case 3: a = n16(z); if (y & 1) setrp(z, y >> 1, 0, rd16(z, a)); else wr16(z, a, rp(z, y >> 1, 0)); break;
    case 4: v = z->a; z->a = 0; alu(z, 2, v); break;
    case 5: z->pc = pop(z); break;
    case 6: z->im = (y & 3) ? (y & 3) - 1 : 0; break;
    case 7:
        a = hl(z, 0);
        switch (y) {
        case 0: z->i = z->a; z->t++; break;
        case 1: z->r = z->a; z->t++; break;
        case 2: z->a = z->i; z->t++; z->f = (z->f & CF) | (szp(z->a) & ~PF) | (z->iff ? PF : 0); break;
        case 3: z->a = z->r; z->t++; z->f = (z->f & CF) | (szp(z->a) & ~PF) | (z->iff ? PF : 0); break;
        case 4: v = rd(z, a); z->t += 4; wr(z, a, v >> 4 | z->a << 4); z->a = (z->a & 0xF0) | (v & 15); z->f = (z->f & CF) | szp(z->a); break;
        case 5: v = rd(z, a); z->t += 4; wr(z, a, v << 4 | (z->a & 15)); z->a = (z->a & 0xF0) | v >> 4; z->f = (z->f & CF) | szp(z->a); break;
        }
    }
    else if (op >= 0xA0 && (o == 0 || o == 1)) {
        k = y & 1; h = hl(z, 0); bc = W(z->b, z->c); de = W(z->d, z->e);
        v = rd(z, h); bc--;
        if (o == 0) {
            wr(z, de, v); z->t += 2; de = k ? de - 1 : de + 1;
            z->f = (z->f & (SF | ZF | CF)) | (bc ? PF : 0);
        } else {
            z->t += 5; r = z->a - v;
            z->f = (z->f & CF) | NF | (r & SF) | ((r & 0xFF) ? 0 : ZF) | ((z->a ^ v ^ r) & HF) | (bc ? PF : 0);
        }
        h = k ? h - 1 : h + 1;
        sethl(z, 0, h); z->b = bc >> 8; z->c = bc; z->d = de >> 8; z->e = de;
        if (y >= 6 && bc && !(o == 1 && (z->f & ZF))) { z->pc -= 2; z->t += 5; }
    }
}

void z80_step(z80_t *z)
{
    uint8_t op, x, y, o, v;
    uint16_t a, h;
    long r;
    int ix = 0;

    if (z->t / FRAME_T != z->frame) {
        if (z->iff == 1 && z->t % FRAME_T < 32) {
            z->frame = z->t / FRAME_T;
            if (z->halted) { z->halted = 0; z->pc++; }
            z->iff = 0; z->t += 7;
            push(z, z->pc);
            z->pc = z->im == 2 ? rd16(z, W(z->i, 0xFF)) : 0x38;
        } else if (z->t % FRAME_T >= 32) z->frame = z->t / FRAME_T;
    }
    if (z->iff == 2) z->iff = 1;                /* EI works after the next instruction */
    if (z->halted) { z->t += 4; z->r = (z->r & 0x80) | ((z->r + 1) & 0x7F); return; }
    for (;;) {
        op = rd(z, z->pc++); z->t++;
        z->r = (z->r & 0x80) | ((z->r + 1) & 0x7F);
        if (op == 0xDD) ix = 1; else if (op == 0xFD) ix = 2; else break;
    }
    x = op >> 6; y = op >> 3 & 7; o = op & 7;
    if (op == 0xED) { z->r = (z->r & 0x80) | ((z->r + 1) & 0x7F); ed(z); return; }
    if (op == 0xCB) {
        a = 0;
        if (ix) { a = hl(z, ix) + (int8_t)n8(z); z->t += 1; }
        op = rd(z, z->pc++); z->t++; x = op >> 6; y = op >> 3 & 7; o = op & 7;
        z->r = (z->r & 0x80) | ((z->r + 1) & 0x7F);
        if (ix || o == 6) { if (!ix) a = hl(z, 0); v = rd(z, a); z->t++; } else v = getr(z, o, 0);
        if (x == 1) { z->f = (z->f & CF) | HF | (v & (1 << y) ? (y == 7 ? SF : 0) : ZF | PF) | (v & 0x28); return; }
        if (x == 0) v = shift(z, y, v); else if (x == 2) v &= ~(1 << y); else v |= 1 << y;
        if (ix || o == 6) wr(z, a, v);
        if (o != 6) setr(z, o, 0, v);
        return;
    }
    if (x == 1) {
        if (op == 0x76) { z->halted = 1; z->pc--; return; }
        if (o == 6) { a = disp(z, ix); setr(z, y, 0, rd(z, a)); }
        else if (y == 6) { a = disp(z, ix); wr(z, a, getr(z, o, 0)); }
        else setr(z, y, ix, getr(z, o, ix));
        return;
    }
    if (x == 2) { if (o == 6) { a = disp(z, ix); v = rd(z, a); } else v = getr(z, o, ix); alu(z, y, v); return; }
    if (x == 0) switch (o) {
    case 0:
        if (y == 0) return;
        if (y == 1) { SWAP(z->a, z->a2); SWAP(z->f, z->f2); return; }
        if (y == 2) z->t++;
        v = n8(z);
        if (y == 2) { if (!--z->b) return; } else if (y > 3 && !cond(z, y - 4)) return;
        z->t += 5; z->pc += (int8_t)v; return;
    case 1:
        if (!(y & 1)) { setrp(z, y >> 1, ix, n16(z)); return; }
        h = hl(z, ix); a = rp(z, y >> 1, ix); r = (long)h + a; z->t += 7;
        z->f = (z->f & (SF | ZF | PF)) | (r >> 8 & 0x28) | ((h ^ a ^ r) >> 8 & HF) | (r >> 16 & 1);
        sethl(z, ix, r); return;
    case 2:
        switch (y) {
        case 0: wr(z, W(z->b, z->c), z->a); return;
        case 1: z->a = rd(z, W(z->b, z->c)); return;
        case 2: wr(z, W(z->d, z->e), z->a); return;
        case 3: z->a = rd(z, W(z->d, z->e)); return;
        case 4: a = n16(z); wr16(z, a, hl(z, ix)); return;
        case 5: a = n16(z); sethl(z, ix, rd16(z, a)); return;
        case 6: a = n16(z); wr(z, a, z->a); return;
        default: a = n16(z); z->a = rd(z, a); return;
        }
    case 3: setrp(z, y >> 1, ix, rp(z, y >> 1, ix) + (y & 1 ? -1 : 1)); z->t += 2; return;
    case 4: case 5:
        if (y == 6) { a = disp(z, ix); v = rd(z, a); z->t++; wr(z, a, incdec(z, v, o == 5)); }
        else setr(z, y, ix, incdec(z, getr(z, y, ix), o == 5));
        return;
    case 6:
        if (y == 6) {
            if (ix) { a = hl(z, ix) + (int8_t)n8(z); v = n8(z); z->t += 2; } else { a = hl(z, 0); v = n8(z); }
            wr(z, a, v);
        } else setr(z, y, ix, n8(z));
        return;
    case 7:
        switch (y) {
        case 0: v = z->a >> 7; z->a = z->a << 1 | v; goto rot;
        case 1: v = z->a & 1; z->a = z->a >> 1 | v << 7; goto rot;
        case 2: v = z->a >> 7; z->a = z->a << 1 | (z->f & CF); goto rot;
        case 3: v = z->a & 1; z->a = z->a >> 1 | (z->f & CF) << 7;
        rot: z->f = (z->f & (SF | ZF | PF)) | (z->a & 0x28) | v; return;
        case 4: {
            uint8_t c = z->f & CF, k = 0, old = z->a;
            if ((z->f & HF) || (old & 15) > 9) k = 6;
            if (c || old > 0x99) { k |= 0x60; c = 1; }
            z->a = z->f & NF ? old - k : old + k;
            z->f = szp(z->a) | (z->f & NF) | ((old ^ z->a) & HF) | c;
            return;
        }
        case 5: z->a = ~z->a; z->f |= HF | NF; return;
        case 6: z->f = (z->f & (SF | ZF | PF)) | CF; return;
        default: z->f = ((z->f & (SF | ZF | PF | CF)) ^ CF) | (z->f & CF ? HF : 0); return;
        }
    }
    switch (o) {
    case 0: z->t++; if (cond(z, y)) z->pc = pop(z); return;
    case 1:
        if (!(y & 1)) { a = pop(z); if (y == 6) { z->a = a >> 8; z->f = a; } else setrp(z, y >> 1, ix, a); return; }
        if (y == 1) z->pc = pop(z);
        else if (y == 3) {
            SWAP(z->b, z->b2); SWAP(z->c, z->c2); SWAP(z->d, z->d2); SWAP(z->e, z->e2); SWAP(z->h, z->h2); SWAP(z->l, z->l2);
        } else if (y == 5) z->pc = hl(z, ix);
        else { z->sp = hl(z, ix); z->t += 2; }
        return;
    case 2: a = n16(z); if (cond(z, y)) z->pc = a; return;
    case 3:
        switch (y) {
        case 0: z->pc = n16(z); return;
        case 2: v = n8(z); out(z, W(z->a, v), z->a); return;
        case 3: v = n8(z); z->a = in(z, W(z->a, v)); return;
        case 4: a = rd16(z, z->sp); wr16(z, z->sp, hl(z, ix)); sethl(z, ix, a); z->t += 3; return;
        case 5: SWAP(z->d, z->h); SWAP(z->e, z->l); return;
        case 6: z->iff = 0; return;
        case 7: z->iff = 2; return;
        }
        return;
    case 4: a = n16(z); if (cond(z, y)) { z->t++; push(z, z->pc); z->pc = a; } return;
    case 5:
        z->t++;
        if (y & 1) { z->t--; a = n16(z); z->t++; push(z, z->pc); z->pc = a; return; }
        push(z, y == 6 ? W(z->a, z->f) : rp(z, y >> 1, ix)); return;
    case 6: alu(z, y, n8(z)); return;
    default: z->t++; push(z, z->pc); z->pc = y * 8; return;
    }
}

/* Runs until PC is `stop`, or for `limit` T-states. Returns 1 at `stop`. */
int z80_run(z80_t *z, int stop, long long limit)
{
    long long end = z->t + limit;
    do {
        z80_step(z);
        if (z->pc == stop) return 1;
    } while (z->t < end);
    return 0;
}
int z80_size(void) { return sizeof(z80_t); }
