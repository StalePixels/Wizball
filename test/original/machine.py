"""Runs the player's own copy of the original in a 128K Spectrum, from Python.

Needs WIZBALL_ROM, the path of a 48K Spectrum ROM: the original prints with its
letters.
"""
import ctypes as C
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
import memory  # noqa: E402


class Z80(C.Structure):
    _fields_ = [('ram', C.c_uint8 * 16384 * 9)] + \
        [(n, C.c_uint8) for n in 'a f b c d e h l a2 f2 b2 c2 d2 e2 h2 l2 i r'.split()] + \
        [(n, C.c_uint16) for n in 'ix iy sp pc'.split()] + \
        [(n, C.c_uint8) for n in 'iff im halted'.split()] + \
        [('keys', C.c_uint8 * 8), ('kempston', C.c_uint8), ('bank', C.c_uint8),
         ('is48', C.c_uint8), ('ay_reg', C.c_uint8), ('ay', C.c_uint8 * 16),
         ('t', C.c_longlong), ('frame', C.c_longlong)]


def library():
    out = os.path.join(ROOT, 'build', 'test')
    lib = os.path.join(out, 'z80.so')
    src = os.path.join(HERE, 'z80.c')
    if not os.path.exists(lib) or os.path.getmtime(lib) < os.path.getmtime(src):
        os.makedirs(out, exist_ok=True)
        own = '%s-%d' % (lib, os.getpid())      # many tests can start at once
        subprocess.check_call(['cc', '-O2', '-Wall', '-shared', '-fPIC', '-o', own, src])
        os.replace(own, lib)
    lib = C.CDLL(lib)
    lib.z80_run.argtypes = [C.POINTER(Z80), C.c_int, C.c_longlong]
    lib.z80_peek.argtypes = [C.POINTER(Z80), C.c_uint16]
    lib.z80_peek.restype = C.c_uint8
    lib.z80_poke.argtypes = [C.POINTER(Z80), C.c_uint16, C.c_uint8]
    assert lib.z80_size() == C.sizeof(Z80)
    return lib


LIB = library()
FRAME = 70908
KEYS = {k: (r, b) for r, row in enumerate(
    ('^zxcv', 'asdfg', 'qwert', '12345', '09876', 'poiuy', '\nlkjh', ' .mnb')) for b, k in enumerate(row)}


class Machine:
    def __init__(self, is48=False):
        rom = os.environ.get('WIZBALL_ROM')
        if not rom:
            sys.exit('set WIZBALL_ROM to the path of a 48K Spectrum ROM')
        self.z = z = Z80()
        with open(rom, 'rb') as f:
            z.ram[8][:] = f.read()[:16384]
        data = memory.tape()
        mem = memory.load()
        at, n = memory.SCREEN
        mem[0x4000:0x4000 + n] = data[at:at + n]
        for bank, a in ((5, 0x4000), (2, 0x8000), (0, 0xC000)):
            z.ram[bank][:] = mem[a:a + 16384]
        z.pc, z.sp, z.is48, z.frame = memory.START, 0x5F00, is48, -1

    def run(self, stop=-1, limit=FRAME * 500):
        return LIB.z80_run(C.byref(self.z), stop, limit)

    def frames(self, n):
        self.run(-1, FRAME * n)

    def peek(self, a):
        return LIB.z80_peek(C.byref(self.z), a)

    def word(self, a):
        return self.peek(a) | self.peek(a + 1) << 8

    def poke(self, a, *v):
        for i, x in enumerate(v):
            LIB.z80_poke(C.byref(self.z), a + i, x & 255)

    def bytes(self, a, n):
        return bytes(self.peek(a + i) for i in range(n))

    def keys(self, text=''):
        self.z.keys[:] = [0] * 8
        for k in text:
            r, b = KEYS[k]
            self.z.keys[r] |= 1 << b

    def tap(self, text, down=6, up=6):
        self.keys(text)
        self.frames(down)
        self.keys()
        self.frames(up)

    def screen(self):
        return bytes(self.z.ram[5][:6912])
