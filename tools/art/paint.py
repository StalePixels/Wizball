#!/usr/bin/env python3
"""Paints the pictures of the game over the original's, which it reads from the
player's tape, and writes what is ours: data/art.msk, the difference between
each finished picture and the original's plain form.

    tools/art/paint.py          writes data/ and src/view/art.h
    tools/art/paint.py sheet    also build/art/sheet.png, to look at

The original has one bit for each pixel and draws grey as patterns of dots.
Here a pixel gets a tone from the dots around it, 0 (dark) to 6 (light), and
its material turns tones into a ramp of colours.
"""
import json
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
import memory  # noqa: E402

CLEAR = 0xE3
TONES = 7
# A ramp has 7 indexes in a row. A level has these ramps, with the same indexes
# in each level: three materials for each of its three colours.
FAR, NEAR, GROUND = 0x40, 0x58, 0x70
SPRITES = 0x78

# Colours of Layer 2 are RRRGGGBB with one more blue bit: here (r, g, b), 0 to 7.
STONE = [(1, 1, 1), (2, 2, 2), (3, 3, 3), (4, 4, 4), (5, 5, 5), (6, 6, 6), (7, 7, 7)]


def ramp(dark, mid, light):
    """Seven colours through three."""
    out = []
    for i in range(TONES):
        a, b, t = (dark, mid, i / 3.0) if i < 3 else (mid, light, (i - 3) / 3.0)
        out.append(tuple(int(round(a[k] + (b[k] - a[k]) * t)) for k in range(3)))
    return out


def bitmap(mem, a, w, h):
    return [[mem[a + y * w + (x >> 3)] >> (7 - (x & 7)) & 1 for x in range(w * 8)] for y in range(h)]


def tones(b):
    """A tone for each pixel, from the dots around it."""
    h, w = len(b), len(b[0])

    def at(x, y):
        return b[y][x] if 0 <= x < w and 0 <= y < h else 0
    out = []
    for y in range(h):
        row = []
        for x in range(w):
            ring = sum(at(x + i, y + j) for i, j in ((-1, 0), (1, 0), (0, -1), (0, 1)))
            far = sum(at(x + i, y + j) for i, j in ((-1, -1), (1, -1), (-1, 1), (1, 1)))
            dots = at(x, y) != (ring > 2) and abs(2 * ring - 4) == 4     # one dot in a pattern
            v = at(x, y)
            if dots:
                t = 3 if v else 2 + (far > 2)
            elif v:
                t = 4 + (ring >= 2) + (ring + far >= 7)
            else:
                t = 0 if ring + far == 0 else 1 if ring < 3 else 2
            row.append(t)
        out.append(row)
    return out


def outside(b):
    """The background: dark pixels that reach the edge of the picture. A gap of
    one pixel in an outline lets nothing through."""
    h, w = len(b), len(b[0])
    seen = [[0] * w for _ in range(h)]
    todo = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    while todo:
        x, y = todo.pop()
        if not (0 <= x < w and 0 <= y < h) or seen[y][x] or b[y][x]:
            continue
        seen[y][x] = 1
        for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = x + i, y + j
            if 0 <= nx < w and 0 <= ny < h and not b[ny][nx]:
                side = ((nx + j, ny + i), (nx - j, ny - i))
                if all(0 <= u < w and 0 <= v < h and b[v][u] for u, v in side):
                    continue
                todo.append((nx, ny))
    return seen


def paint(b, first, inside=True):
    """Tones to indexes. What is behind stays clear."""
    t, o = tones(b), outside(b)
    return [[CLEAR if o[y][x] or (not inside and not b[y][x]) else first + t[y][x]
             for x in range(len(b[0]))] for y in range(len(b))]


# ---- the pictures ----

def scenery(mem):
    """Every piece that a level shows, once, with the colour that it has."""
    out, seen = [], {}
    for level in range(6):
        p = (mem[0xB343 + 2 * level] | mem[0xB344 + 2 * level] << 8) - 0x5B00 + 0xF000
        while mem[p + 1]:
            g, w, h = mem[p] | mem[p + 1] << 8, mem[p + 2] & 7, (mem[p + 2] >> 3 & 15) * 8
            near = mem[p + 4] >> 7
            if g not in seen or seen[g]['h'] < h:
                if g not in seen:
                    seen[g] = {'g': g, 'w': w, 'h': h, 'near': near, 'level': level}
                    out.append(seen[g])
                seen[g]['h'] = h
            p += 8
    return out


SPRITE_SETS = (     # name, address, frames, bytes to a frame, width in bytes, lines, ramp
    ('ball', 0x8000, 16, 32, 2, 16, 0), ('cat', 0x8248, 4, 32, 2, 13, 1), ('appear', 0x82E8, 16, 32, 2, 16, 0),
    ('pearl', 0x8568, 1, 32, 2, 16, 2), ('drop', 0x8588, 6, 32, 2, 16, 3), ('dish', 0x8648, 6, 32, 2, 16, 4),
    ('bang', 0x8708, 3, 32, 2, 16, 5), ('ring', 0x8768, 1, 32, 2, 16, 6), ('tile', 0x8788, 1, 32, 2, 16, 5),
    ('hoop', 0x87A8, 1, 32, 2, 16, 2), ('molecule', 0x8BF8, 2, 32, 2, 16, 0), ('guard', 0x8D28, 2, 16, 2, 8, 2),
)
SPRITE_RAMPS = (    # 15 colours each on the Next: 7 tones here
    ramp((0, 2, 0), (1, 5, 0), (6, 7, 3)), ramp((1, 2, 3), (2, 4, 7), (7, 7, 7)), ramp((3, 2, 0), (7, 5, 0), (7, 7, 5)),
    ramp((2, 2, 2), (4, 4, 4), (7, 7, 7)), ramp((0, 2, 3), (0, 5, 6), (5, 7, 7)), ramp((3, 0, 0), (7, 3, 0), (7, 7, 2)),
    ramp((3, 0, 3), (6, 1, 6), (7, 6, 7)),
)
# The colours of the original, by their number, in a darker and a lighter kind.
HUES = {
    1: (ramp((0, 0, 3), (1, 3, 7), (6, 7, 7)), ramp((0, 1, 3), (2, 4, 7), (6, 7, 7))),
    2: (ramp((2, 0, 0), (6, 1, 0), (7, 6, 3)), ramp((2, 0, 0), (5, 1, 1), (7, 5, 3))),
    3: (ramp((2, 0, 2), (6, 1, 5), (7, 6, 7)), ramp((1, 0, 2), (5, 1, 6), (7, 5, 7))),
    4: (ramp((0, 2, 0), (1, 5, 0), (6, 7, 3)), ramp((0, 1, 0), (1, 4, 1), (5, 7, 3))),
    5: (ramp((0, 1, 2), (0, 4, 6), (5, 7, 7)), ramp((0, 2, 2), (1, 5, 5), (6, 7, 7))),
    6: (ramp((2, 1, 0), (6, 4, 0), (7, 7, 4)), ramp((2, 1, 0), (7, 5, 0), (7, 7, 5))),
}
# far, near and ground of each level, from the tables at 0xBCDA, 0xBCE0, 0xBCE6
NUMBERS = [[memory.load()[t + level] & 7 for t in (0xBCDA, 0xBCE0, 0xBCE6)] for level in range(6)]
MATERIALS = tuple((HUES[f][0], HUES[n][1], HUES[g][f == g]) for f, n, g in NUMBERS)


def everything(mem):
    """(name, plain, painted) for each picture, in the order of the data."""
    out = []
    for s in scenery(mem):
        b = bitmap(mem, s['g'], s['w'], s['h'])
        out.append(('s%04x' % s['g'], b, paint(b, NEAR if s['near'] else FAR), s))
    for i in range(4):
        b = bitmap(mem, 0x84E8 + 32 * i, 2, 16)
        out.append(('ground%d' % i, b, [[GROUND + v for v in r] for r in tones(b)], None))
    for name, a, n, step, w, h, r in SPRITE_SETS:
        for i in range(n):
            b = bitmap(mem, a + step * i, w, h)
            p = paint(b, SPRITES + 8 * r)
            if name == 'ball':          # its mask is a disc
                p = [[CLEAR if (x - 7.5) ** 2 + (y - 7.5) ** 2 > 66 else SPRITES + v
                      for x, v in enumerate(row)] for y, row in enumerate(tones(b))]
            out.append(('%s%d' % (name, i), b, p, None))
    return out


PANEL_SETS = (      # name, address, count, width in bytes, lines, ramp
    ('icon', 0x87C8, 12, 3, 24, 7), ('cauldron', 0x8B28, 1, 3, 24, 8), ('level', 0x8B70, 1, 3, 24, 9),
    ('knot', 0x8BB8, 1, 3, 16, 9), ('line', 0x8BE8, 1, 1, 16, 9), ('letter', 0x8CB0, 15, 1, 8, 10),
    ('wizard', 0x8D48, 4, 3, 24, 11), ('pot', 0x8E98, 1, 3, 24, 8), ('labcat', 0xBF70, 2, 3, 24, 12),
    ('pipe', 0x7900, 1, 5, 33, 8),
)
PANEL_RAMPS = (
    ramp((0, 1, 3), (2, 4, 6), (7, 7, 7)), ramp((1, 1, 2), (3, 3, 4), (7, 7, 7)), ramp((2, 1, 0), (5, 4, 2), (7, 7, 5)),
    ramp((3, 2, 0), (7, 5, 0), (7, 7, 4)), ramp((0, 2, 5), (3, 4, 7), (7, 7, 7)), ramp((2, 1, 1), (6, 3, 1), (7, 7, 4)),
)


def panel(mem):
    out = []
    for name, a, n, w, h, r in PANEL_SETS:
        for i in range(n):
            b = bitmap(mem, a + w * h * i, w, h)
            first = SPRITES + 8 * r
            if name in ('icon', 'level'):       # plates: nothing shows through
                p = [[first + v for v in row] for row in tones(b)]
            elif name == 'letter':              # by rows, the same for each letter
                p = [[first + 6 - y // 2 if v else CLEAR for v in row] for y, row in enumerate(b)]
            else:
                p = paint(b, first)
            out.append(('%s%d' % (name, i), b, p, None))
    return out


# ---- full screens: the title and the loading screen ----

# A ramp for each colour of the Spectrum: black has a very dark blue one.
SCREEN_RAMPS = (
    ramp((0, 0, 0), (0, 0, 1), (1, 1, 3)), ramp((0, 0, 2), (0, 1, 6), (3, 5, 7)), ramp((2, 0, 0), (6, 0, 0), (7, 3, 1)),
    ramp((2, 0, 2), (6, 0, 5), (7, 4, 7)), ramp((0, 1, 0), (0, 5, 0), (5, 7, 2)), ramp((0, 1, 2), (0, 5, 6), (5, 7, 7)),
    ramp((2, 1, 0), (7, 4, 0), (7, 7, 2)), ramp((1, 1, 2), (4, 4, 5), (7, 7, 7)),
)


def screen(pixels, colours, lines):
    """The bits of a screen, and its picture with 8 ramps of 8 indexes."""
    b = [[pixels[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3] >> (7 - (x & 7)) & 1
          for x in range(256)] for y in range(lines)]
    # A pixel is lit when it is not black. Where ink and paper both have a
    # colour, all of the cell is lit, and only the colours tell them apart.
    colour = [[(colours[(y >> 3) * 32 + (x >> 3)] >> (0 if v else 3)) & 7 for x, v in enumerate(row)]
              for y, row in enumerate(b)]
    t = tones([[int(c > 0) for c in row] for row in colour])
    dark = [[max(colours[(y >> 3) * 32 + (x >> 3)] & 7, colours[(y >> 3) * 32 + (x >> 3)] >> 3 & 7) for x in range(256)]
            for y in range(lines)]
    out = [[(c or dark[y][x] * (t[y][x] > 0)) * 8 + (3 if 0 < c < 3 and c < dark[y][x] else t[y][x])
            for x, c in enumerate(row)] for y, row in enumerate(colour)]
    return b, out


def screens(mem, data):
    at = memory.SCREEN[0]
    load = data[at:at + 6912]
    return (('title', 128) + screen(bytes(mem[0xE000:0xF000]).ljust(6144, b'\0'), mem[0xF800:0xFA00], 128),
            ('loading', 192) + screen(load[:6144], load[6144:], 192))


# ---- a sheet to look at ----

def png(path, w, h, rgb):
    out = b'\x89PNG\r\n\x1a\n'
    body = b''.join(b'\0' + bytes(rgb[y * w * 3:(y + 1) * w * 3]) for y in range(h))
    for kind, data in ((b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)), (b'IDAT', zlib.compress(body)), (b'IEND', b'')):
        out += struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(path, 'wb') as f:
        f.write(out)


def sheet(pictures, path):
    w, z = 1280, 3
    rows, x, y, tall = [], 4, 4, 0
    for p in pictures:
        pw, ph = len(p[1][0]) * z * 2 + 14, len(p[1]) * z + 6
        if x + pw > w:
            x, y, tall = 4, y + tall, 0
        rows.append((p, x, y))
        x, tall = x + pw, max(tall, ph)
    h = y + tall + 4
    rgb = bytearray([24, 24, 56] * (w * h))
    for (name, plain, done, s), x, y in rows:
        look = {}
        for r, c in enumerate(SPRITE_RAMPS + PANEL_RAMPS):
            look.update({SPRITES + 8 * r + i: v for i, v in enumerate(c)})
        level = s['level'] if s else 0
        for k, first in enumerate((FAR, NEAR, GROUND)):
            look.update({first + i: v for i, v in enumerate(MATERIALS[level][k])})
        for j, row in enumerate(plain):
            for i in range(len(row)):
                for at, v in ((x, (7, 7, 7) if row[i] else None), (x + len(row) * z + 4, look.get(done[j][i]))):
                    if v is None:
                        continue
                    for a in range(z):
                        o = ((y + j * z + a) * w + at + i * z) * 3
                        rgb[o:o + 3 * z] = bytes(c * 255 // 7 for c in v) * z
    png(path, w, h, rgb)


def loading_png(done):
    """art/loading/screen.png, for tools/masks.py."""
    path = os.path.join(ROOT, 'art', 'loading')
    os.makedirs(path, exist_ok=True)
    look = [c for r in SCREEN_RAMPS for c in r + [(0, 0, 0)]]
    look += [(0, 0, 0)] * (256 - len(look))
    out = b'\x89PNG\r\n\x1a\n'
    for kind, data in ((b'IHDR', struct.pack('>IIBBBBB', 256, 192, 8, 3, 0, 0, 0)),
                       (b'PLTE', bytes(c * 255 // 7 for v in look for c in v)),
                       (b'IDAT', zlib.compress(b''.join(b'\0' + bytes(r) for r in done))), (b'IEND', b'')):
        out += struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(os.path.join(path, 'screen.png'), 'wb') as f:
        f.write(out)


# ---- what goes in the NEX ----

def nxp(colours):
    """A palette of the Next: RRRGGGBB, then the low bit of blue."""
    return b''.join(bytes((r << 5 | g << 2 | b >> 1, b & 1)) for r, g, b in colours)


def grey(colours):
    return [((r * 2 + g * 4 + b + 3) // 7,) * 3 for r, g, b in colours]


def runs(mem):
    """(address, bytes) of the originals in the order of the data, joined."""
    out = []
    todo = [(s['g'], s['w'] * s['h']) for s in scenery(mem)] + [(0x84E8 + 32 * i, 32) for i in range(4)]
    todo += [(a + step * i, w * h) for _, a, n, step, w, h, _ in SPRITE_SETS for i in range(n)]
    todo += [(a + w * h * i, w * h) for _, a, n, w, h, _ in PANEL_SETS for i in range(n)]
    for a, n in todo:
        if out and out[-1][0] + out[-1][1] == a and (out[-1][0] ^ (a + n - 1)) < 0x2000:
            out[-1][1] += n
        else:
            out.append([a, n])
    return out


def write(pictures, full, mem):
    """data/art.msk: each finished picture XOR the original's bits as 0 and 255,
    row by row. data/art.nxp: the colours. src/view/art.h: where each one is."""
    masks, lines, at = b'', [], 0
    for name, plain, done, _ in pictures:
        lines.append((name, at))
        masks += bytes(d ^ (255 if v else 0) for a, b in zip(plain, done) for v, d in zip(a, b))
        at = len(masks)
    for name, _, plain, done in full:
        masks += b'\0' * (-len(masks) % 8192)      # a full screen starts a page
        lines.append((name, len(masks)))
        masks += bytes(d ^ (255 if v else 0) for a, b in zip(plain, done) for v, d in zip(a, b))
    colours = b''
    for level in MATERIALS:                     # 3 ramps in colour, then in grey
        for part in (level, [grey(r) for r in level]):
            colours += b''.join(nxp(r + [(0, 0, 0)]) for r in part)
    colours += b''.join(nxp(r + [(0, 0, 0)]) for r in SPRITE_RAMPS + PANEL_RAMPS)
    colours += b''.join(nxp(r + [(0, 0, 0)]) for r in SCREEN_RAMPS)
    os.makedirs(os.path.join(ROOT, 'data'), exist_ok=True)
    os.makedirs(os.path.join(ROOT, 'src', 'view'), exist_ok=True)
    with open(os.path.join(ROOT, 'data', 'art.msk'), 'wb') as f:
        f.write(masks)
    with open(os.path.join(ROOT, 'data', 'art.nxp'), 'wb') as f:
        f.write(colours)
    with open(os.path.join(ROOT, 'src', 'view', 'art.h'), 'w') as f:
        f.write('/* Written by tools/art/paint.py. Places in the finished pictures, in pixels. */\n#ifndef ART_H\n#define ART_H\n\n')
        for name, value in (('FAR', FAR), ('NEAR', NEAR), ('GROUND', GROUND), ('SPRITES', SPRITES)):
            f.write('#define INK_%s 0x%02X\n' % (name, value))
        f.write('#define ART_SIZE %dUL\n' % len(masks))
        for name, value in lines:
            if name[-1] == '0' or name in ('title', 'loading') :
                f.write('#define ART_%s %dUL\n' % (name.upper(), value))
        r = runs(mem)
        pieces = [(n, a) for n, a in lines if n[0] == 's' and len(n) == 5]
        f.write('\n/* A picture of the scenery: its address, its place / 64. */\n#define ART_PIECES %d\n#define ART_PIECE_LIST \\\n' % len(pieces))
        f.write(', \\\n'.join('    ' + ', '.join('{ 0x%s, %d }' % (n[1:].upper(), a // 64) for n, a in pieces[i:i + 5]) for i in range(0, len(pieces), 5)) + '\n')
        f.write('\n/* The bits of the originals, in the order of the data: address, bytes. */\n#define ART_RUNS %d\n#define ART_RUN_LIST \\\n' % len(r))
        f.write(', \\\n'.join('    ' + ', '.join('{ 0x%04X, %d }' % tuple(x) for x in r[i:i + 5]) for i in range(0, len(r), 5)) + '\n')
        f.write('\n#endif\n')
    print('art.msk %d bytes, packs to %d; art.nxp %d' % (len(masks), len(zlib.compress(masks, 9)), len(colours)))
    # the check: the mask over the original gives the picture again
    at = 0
    for name, plain, done, _ in pictures:
        for a, b in zip(plain, done):
            for v, d in zip(a, b):
                if masks[at] ^ (255 if v else 0) != d:
                    sys.exit(name + ': the mask is wrong')
                if v and d == CLEAR and not name.startswith('ball'):
                    sys.exit(name + ': a lit pixel is transparent')
                at += 1


def main():
    mem = memory.load()
    pictures = everything(mem)
    if 'sheet' in sys.argv:
        os.makedirs(os.path.join(ROOT, 'build', 'art'), exist_ok=True)
        sheet(pictures, os.path.join(ROOT, 'build', 'art', 'sheet.png'))
        sheet(panel(mem), os.path.join(ROOT, 'build', 'art', 'panel.png'))
        for name, lines, _, done in screens(mem, memory.tape()):
            rgb = b''.join(bytes(c * 255 // 7 for c in (SCREEN_RAMPS[v >> 3] + [(7, 7, 7)])[v & 7]) * 3
                           for row in done for k in range(3) for v in row)
            png(os.path.join(ROOT, 'build', 'art', name + '.png'), 768, lines * 3, rgb)
    full = screens(mem, memory.tape())
    loading_png(full[1][3])
    write(pictures + panel(mem), full[:1], mem)
    print('%d pictures, %d pixels' % (len(pictures), sum(len(p[1]) * len(p[1][0]) for p in pictures)))


if __name__ == '__main__':
    main()
