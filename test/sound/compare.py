#!/usr/bin/env python3
"""Compares the AY registers of the original and of src/sound/tune.c in every
frame, for each tune and each effect.

    WIZBALL_ROM=48.rom test/sound/compare.py [FRAMES]
"""
import ctypes as C
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'test', 'original'))
from machine import FRAME, Machine  # noqa: E402
import memory  # noqa: E402

PLAY, COMMAND = 0xBA97, 0xBA96
# the bits that the chip has
MASK = [255, 15, 255, 15, 255, 15, 31, 63, 31, 31, 31, 255, 255, 15]


COUNT = [0]


def library():
    COUNT[0] += 1           # a new name: the loader would give the old state again
    out = os.path.join(ROOT, 'build', 'test')
    os.makedirs(out, exist_ok=True)
    lib = os.path.join(out, 'tune-%d-%d.so' % (os.getpid(), COUNT[0]))
    subprocess.run(['cc', '-O2', '-Wall', '-Wextra', '-DRULES_HOST', '-shared', '-fPIC', '-o', lib,
                    os.path.join(ROOT, 'src', 'sound', 'tune.c'), '-x', 'c', '-'],
                   input=b'unsigned char orig_mem[65536];', check=True, stderr=subprocess.PIPE)
    r = C.CDLL(lib)
    os.unlink(lib)
    C.memmove((C.c_uint8 * 65536).in_dll(r, 'orig_mem'), bytes(memory.load()), 65536)
    return r


def frame(m, r, command):
    """One call of each player, with a command or 0."""
    z = m.z
    m.poke(COMMAND, command)
    m.poke(0x5F00, 0x34, 0x12)
    z.sp, z.pc, z.iff, z.halted = 0x5F00, PLAY, 0, 0
    if not m.run(0x1234, FRAME * 2):
        sys.exit('the original does not come back')
    if command:
        r.tune_sound(command)
    r.tune_frame()
    a = [z.ay[i] & MASK[i] for i in range(11)]
    b = [v & MASK[i] for i, v in enumerate(list((C.c_uint8 * 14).in_dll(r, 'ay'))[:11])]
    return a, b


def heard(r):
    """The registers without what makes no sound: the pitch of a silent channel,
    and the noise that no channel uses."""
    r = list(r)
    noise = False
    mix = r[7]
    r[7] = [mix >> i & 9 for i in range(3) if r[8 + i]]
    for i in range(3):
        if not r[8 + i]:
            r[2 * i] = r[2 * i + 1] = None
        elif mix >> i & 1:
            r[2 * i] = r[2 * i + 1] = None
        noise = noise or (r[8 + i] and not mix >> (3 + i) & 1)
    if not noise:
        r[6] = None
    return r


def main():
    frames = int(sys.argv[1]) if len(sys.argv) > 1 else 6000
    bad = 0
    runs = [('tune %d' % n, {0: n}) for n in range(5, 13)]
    runs += [('effect %d' % n, {0: 3, 5: n}) for n in range(13, 22)]
    runs += [('tune 8 with effects', {0: 8, **{40 + 23 * i: 13 + i % 9 for i in range(60)}})]
    runs += [('tune 10, stopped', {0: 10, 300: 3})]
    for name, commands in runs:
        m, r = Machine(), library()
        m.frames(20)                    # the start-up, up to the menu's tune
        for i in range(3):
            frame(m, r, 3)
        last, differ, changes = None, 0, 0
        for n in range(frames if 'tune' in name else 400):
            a, b = frame(m, r, commands.get(n, 0))
            changes += a != last
            last = a
            a, b = heard(a), heard(b)
            if a != b:
                if not differ:
                    print('%s, frame %d:\n  original %s\n  new      %s' % (name, n, a, b))
                differ += 1
        print('%-22s %5d frames, %5d changes, %d different' % (name, n + 1, changes, differ))
        bad += bool(differ)
    return bad


if __name__ == '__main__':
    sys.exit(main())
