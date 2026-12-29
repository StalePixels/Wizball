"""The original's memory as the running game has it, from the player's tape.

The code block of the tape has a small loader, then packed data. The loader
moves the data to 0x6100 and unpacks it from its end downwards.
"""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TAPE = os.path.join(ROOT, 'original', 'WIZBALL.TAP')

SCREEN = (107, 6912)            # offset and length in the file
BLOCK = (7044, 27211)
PACKED = (7044 + 0x42, 0x6A09)  # the packed data in the file
BASE = 0x6100                   # where the packed data goes
TOP = 0xFDE4                    # one above the last unpacked byte
START = 0x8F5C                  # the first instruction of the game
MARK = 0x9A


def tape():
    with open(TAPE, 'rb') as f:
        return f.read()


def unpack(data):
    """Returns 64K of memory, the lowest unpacked address, and the packed bytes read."""
    mem = bytearray(65536)
    offset, length = PACKED
    mem[BASE:BASE + length] = data[offset:offset + length]
    hl, de = BASE + length, TOP
    while hl != de:
        hl -= 1
        de -= 1
        mem[de] = mem[hl]
        if mem[de] != MARK:
            continue
        hl -= 1
        code = mem[hl]
        if code:
            hl -= 1
            src = de + ((code & 7) << 8 | mem[hl]) + 1
            for _ in range((code >> 3) + 3):
                mem[de] = mem[src]
                src -= 1
                de -= 1
            de += 1
        if hl > de:
            raise ValueError('the packed data is damaged')
    return mem, de


def load():
    return unpack(tape())[0]


if __name__ == '__main__':
    mem, low = unpack(tape())
    out = os.path.join(ROOT, 'build', 'map')
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, 'mem.bin'), 'wb') as f:
        f.write(mem)
    print('unpacked down to 0x%04X, start 0x%04X' % (low, START))
