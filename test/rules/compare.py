#!/usr/bin/env python3
"""Plays the original and the new rules with the same keys and the same random
numbers, and compares the state after every pass.

    WIZBALL_ROM=48.rom test/rules/compare.py [SEED] [PASSES] [SETUP ...]

SETUP is NAME=VALUE for a state that both start with: level, mode, flags, cat,
shield, open (the colours that are there, 0 to 18).
"""
import ctypes as C
import os
import random
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'test', 'original'))
from machine import FRAME, Machine  # noqa: E402
import memory  # noqa: E402

PASS = 0x8FA1
U8, U16 = C.c_uint8, C.c_uint16


class Enemy(C.Structure):
    _fields_ = [(n, U8) for n in ('vx', 'vy', 'xf')] + [('x', U16)] + \
        [(n, U8) for n in 'yf y oldy frame sx idx seq flags colour'.split()] + \
        [('anim', U16), ('type', U8), ('place', U8), ('shown', U8)]


class Eshot(C.Structure):
    _fields_ = [('sx', U8), ('y', U8), ('x', U16), ('dir', U8), ('time', U8), ('shown', U8)]


class Shot(C.Structure):
    _fields_ = [('col', U8), ('line', U8), ('y', U8), ('dir', U8)]


class Spray(C.Structure):
    _fields_ = [('col', U8 * 3), ('y', U8), ('dir', U8)]


def build():
    out = os.path.join(ROOT, 'build', 'test')
    os.makedirs(out, exist_ok=True)
    lib = os.path.join(out, 'rules-%d.so' % os.getpid())
    subprocess.run(['cc', '-O2', '-Wall', '-Wextra', '-DRULES_HOST', '-shared', '-fPIC', '-o', lib,
                           os.path.join(HERE, 'host.c'), os.path.join(ROOT, 'src', 'rules', 'rules.c'), os.path.join(ROOT, 'src', 'rules', 'state.c')],
                   check=True, stderr=subprocess.PIPE)
    r = C.CDLL(lib)
    os.unlink(lib)
    return r


# name here: address in the original
BYTES = {
    'level': 0xB34F, 'ball_y': 0xB30B, 'ball_yf': 0xB30A, 'ball_vx': 0xB30F, 'ball_vy': 0xB310,
    'ball_roll': 0xB30E, 'scroll_f': 0xB307, 'facing': 0xB311, 'cat_facing': 0xB312, 'walls': 0xB35B,
    'shield': 0xB6B5, 'mode': 0xB6B7, 'flags': 0xB6B8, 'icon_now': 0xB6B6, 'fire_held': 0xB304,
    'guard': 0xB306, 'lives': 0xB94C, 'to_kill': 0xB2E0, 'fire_rate': 0xBCD5, 'fire_wait': 0xBCD6,
    'cauldron_all': 0xA135, 'drop': 0xA12F, 'drop_attr': 0xA130, 'col_far': 0xBCD7, 'col_near': 0xBCD8,
    'cells_shown': 0xB303, 'enemies_shown': 0xB353,
}
CAT = {'cat_x': 0xB333, 'cat_y': 0xB334}
ARRAYS = {'score': (0xB933, 6), 'cauldron': (0xA132, 3), 'need': (0xA136, 3), 'colours': None}


class Game:
    """The new rules, with the order of a pass that the game has."""

    def __init__(self):
        self.r = r = build()
        C.memmove(r.orig_mem if False else (U8 * 65536).in_dll(r, 'orig_mem'), bytes(memory.load()), 65536)
        for f in ('rules_enemies', 'rules_step', 'rules_open', 'rules_pixels', 'rules_pour'):
            getattr(r, f).restype = U8

    def b(self, n):
        return U8.in_dll(self.r, n).value

    def set(self, n, v):
        U8.in_dll(self.r, n).value = v & 255

    def arr(self, n, k, t=U8):
        return (t * k).in_dll(self.r, n)

    def start(self):
        self.r.rules_first()
        self.play(True)

    def play(self, first=False):
        r = self.r
        if not first and r.rules_enemies() == 1:
            if self.b('lives') == 0:
                return 'over'
            self.set('lives', self.b('lives') - 1)
            r.rules_lives_down()
            r.rules_level()
            return 'dead'
        e = r.rules_step(1)
        if e == 2:
            r.rules_level()
            return 'tunnel'
        if r.rules_step(2) == 3:
            return 'full'
        r.rules_fire()
        return ''


def original_state(m):
    s = {n: m.peek(a) for n, a in BYTES.items()}
    s['scroll'] = m.word(0xB308)
    s['score'] = m.bytes(0xB933, 6).hex()
    s['cauldron'] = m.bytes(0xA132, 3).hex()
    s['need'] = m.bytes(0xA136, 3).hex()
    s['icon'] = m.bytes(0xB6AF, 6).hex()
    if s['flags'] & 0x40:
        s.update({n: m.peek(a) for n, a in CAT.items()})
    for i in range(6):
        a = 0xC151 + 21 * i
        f = m.peek(a + 15)
        s['enemy%d' % i] = None if not f else (
            'flags %02x' % f, 'v', m.peek(a), m.peek(a + 1), 'x', m.word(a + 3), m.peek(a + 2), 'y', m.peek(a + 6),
            m.peek(a + 5), 'frame', m.peek(a + 10), m.peek(a + 13), m.peek(a + 14), 'col %02x' % m.peek(a + 16),
            'type', m.peek(a + 19), m.peek(a + 20))
    for i in range(4):
        a = 0xBCBC + 6 * i
        s['eshot%d' % i] = None if m.peek(a + 5) == 1 else (m.word(a + 2), m.peek(a + 1), m.peek(a + 4), m.peek(a + 5))
        a = 0xB35F + 5 * i
        s['shot%d' % i] = None if not m.peek(a) else (m.peek(a), m.peek(a + 2), m.peek(a + 3))
    s['spray'] = None if not m.peek(0xB376) else m.bytes(0xB373, 5).hex()
    s['spawn'] = m.bytes(0x8701, 0xC6).hex()
    return s


def new_state(g):
    s = {n: g.b(n) for n in BYTES}
    s['scroll'] = U16.in_dll(g.r, 'scroll').value
    for n, k in (('score', 6), ('cauldron', 3), ('need', 3), ('icon', 6)):
        s[n] = bytes(g.arr(n, k)).hex()
    if s['flags'] & 0x40:
        s.update({n: g.b(n) for n in CAT})
    for i, e in enumerate(g.arr('enemy', 6, Enemy)):
        s['enemy%d' % i] = None if not e.flags else (
            'flags %02x' % e.flags, 'v', e.vx, e.vy, 'x', e.x, e.xf, 'y', e.y, e.yf, 'frame', e.frame, e.idx, e.seq,
            'col %02x' % e.colour, 'type', e.type, e.place)
    for i, e in enumerate(g.arr('eshot', 4, Eshot)):
        s['eshot%d' % i] = None if e.time == 1 else (e.x, e.y, e.dir, e.time)
    for i, e in enumerate(g.arr('shot', 4, Shot)):
        s['shot%d' % i] = None if not e.col else (e.col, e.y, e.dir)
    p = g.arr('spray', 1, Spray)[0]
    s['spray'] = None if not p.y else (bytes(p.col) + bytes([p.y, p.dir])).hex()
    s['spawn'] = bytes(g.arr('spawn', 256))[:0xC6].hex()
    return s


def both(m, g, name, value):
    m.poke(BYTES[name], value)
    g.set(name, value)


def main():
    seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
    passes = int(sys.argv[2]) if len(sys.argv) > 2 else 3000
    setup = dict(a.split('=') for a in sys.argv[3:])
    rnd = random.Random(seed)
    m, g = Machine(), Game()
    m.frames(60)
    m.tap('4', 8, 8)
    m.frames(60)
    m.keys('p')
    m.run(0xB95F)
    m.keys()
    # `ld a,r` becomes `ld a,N` at the two places that take a random number.
    for a in (0xB1D0, 0xB290):
        m.poke(a, 0x3E, 0x55)
    U8.in_dll(g.r, 'test_rand').value = 0x55
    m.run(PASS)
    m.poke(0x8701, 0)       # the original leaves a picture's byte here, see docs/map.md
    g.start()
    if 'level' in setup or 'open' in setup:
        n = int(setup.get('open', 0))
        for i in range(n):
            v = m.peek(0xBCDA + i) & 0x7F
            m.poke(0xBCDA + i, v)
            g.arr('colours', 18)[i] = v
        lv = int(setup.get('level', 0))
        m.poke(0x920D, 5)
        g.set('level_open', 5)
        both(m, g, 'level', lv)
        m.z.pc = 0x90AC
        m.run(PASS)
        g.r.rules_level()
    for n in ('mode', 'flags', 'shield', 'fire_rate', 'fire_wait'):
        if n in setup:
            both(m, g, n, int(setup[n], 0))
    if 'cat' in setup:
        m.poke(0xB6B1, int(setup['cat']))
        g.arr('icon', 7)[2] = int(setup['cat'])
        both(m, g, 'mode', int(setup.get('mode', '1'), 0))
    k, last, events = '', None, {}
    for n in range(passes):
        a, b = original_state(m), new_state(g)
        for s in (a, b):
            s['cat_facing'] &= 0x80     # only this bit counts
        bad = [x for x in a if a[x] != b[x]]
        if bad:
            print('seed %d %s: different after pass %d, keys "%s"' % (seed, setup, n, k))
            print('  now:', {x: a[x] for x in a if x[:5] in ('enemy', 'eshot', 'shot0', 'shot2', 'spray') and a[x]})
            for x in bad:
                print('  %-13s original %s\n  %-13s new      %s' % (x, a[x], '', b[x]))
            if last:
                print('  before:', {x: last[x] for x in tuple(k for k in last if k[:5] in ('enemy', 'eshot', 'shot0', 'spray') and last[k]) + ('scroll', 'ball_y', 'ball_vx', 'ball_vy', 'walls', 'level') + tuple(bad)})
            return 1
        last = a
        if n % 9 == 0:
            k = rnd.choice(('i', 'o', '', 'q', 'a', 'ip', 'op', 'p', 'p', 'iq', 'oa', 'iap', 'oqp', 'w'))
        if k == 'w' or n % 200 > 185:       # left and right in turn
            keys = 'io'[n & 1]
        else:
            keys = k
        v = rnd.randrange(256)
        for x in (0xB1D1, 0xB291):
            m.poke(x, v)
        g.set('test_rand', v)
        m.keys(keys)
        g.set('keys', sum(1 << 'ioaqp'.index(c) for c in keys))
        if a['lives'] < 3:
            both(m, g, 'lives', 5)
        ev = g.play()
        if ev:
            events[ev] = events.get(ev, 0) + 1
        if ev == 'full':
            break
        if not m.run(PASS, FRAME * 1500):
            print('the original does not come back, pc %04X, event "%s"' % (m.z.pc, ev))
            return 1
    print('seed %d %s: %d passes are the same, events %s' % (seed, setup, n + 1, events))
    return 0


if __name__ == '__main__':
    sys.exit(main())
