#!/usr/bin/env python3
"""Decodes every item of map.json from the player's tape, and lists what is in
no item: the bytes of the file, and those of the memory that it unpacks to.

Writes the pictures and texts to build/map/. Stops at an item that is outside
its place, at a pointer to something that is not an item, and at a packed
stream that does not end where it must.
"""
import json
import os
import struct
import sys
import zlib

import memory

OUT = os.path.join(memory.ROOT, 'build', 'map', 'items')


def png(path, width, rows, zoom=4):
    """rows: lists of 0 and 1."""
    body = b''
    for r in rows:
        body += (b'\0' + b''.join((b'\xff' if v else b'\0') * zoom for v in r)) * zoom
    out = b'\x89PNG\r\n\x1a\n'
    for kind, data in ((b'IHDR', struct.pack('>IIBBBBB', width * zoom, len(rows) * zoom, 8, 0, 0, 0, 0)),
                       (b'IDAT', zlib.compress(body)), (b'IEND', b'')):
        out += struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(path, 'wb') as f:
        f.write(out)


def bits(data):
    return [v >> i & 1 for v in data for i in range(7, -1, -1)]


def screen(data, lines):
    return [bits(data[(y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2:][:32]) for y in range(lines)]


def ranges(used, first):
    at = None
    for i, v in enumerate(list(used) + [1]):
        if not v and at is None:
            at = i
        elif v and at is not None:
            yield first + at, first + i - 1
            at = None


def main():
    with open(os.path.join(memory.ROOT, 'tools', 'map', 'map.json')) as f:
        items = json.load(f)
    data = memory.tape()
    mem, low = memory.unpack(data)
    if low != memory.BASE:
        sys.exit('the packed data ends at 0x%04X' % low)
    os.makedirs(OUT, exist_ok=True)
    in_file, in_mem = bytearray(len(data)), bytearray(memory.TOP - memory.BASE)
    at_address, ids = {}, set()
    for i in items:
        if i['id'] in ids:
            sys.exit(i['id'] + ' is there twice')
        ids.add(i['id'])
        if 'pieces' in i:
            part = b''
            for p in i['pieces']:
                a, n = p['offset'], p['length']
                if a + n > len(data):
                    sys.exit(i['id'] + ' is outside the file')
                if any(in_file[a:a + n]):
                    sys.exit(i['id'] + ' is on another item')
                in_file[a:a + n] = b'\1' * n
                part += data[a:a + n]
        else:
            a, n = int(i['address'], 16), i['length']
            if a < memory.BASE or a + n > memory.TOP:
                sys.exit(i['id'] + ' is outside the memory')
            o = a - memory.BASE
            if any(in_mem[o:o + n]):
                sys.exit(i['id'] + ' is on another item')
            in_mem[o:o + n] = b'\1' * n
            part = bytes(mem[a:a + n])
            at_address[a] = i
        i['data'] = part
        path = os.path.join(OUT, i['id'].replace('/', '-'))
        kind = i['kind']
        if kind == 'bitmap':
            w = i['width_bytes']
            png(path + '.png', w * 8, [bits(part[y * w:y * w + w]) for y in range(i['height'])])
        elif kind == 'screen':
            png(path + '.png', 256, screen(part.ljust(6144, b'\0'), 192), 2)
        elif kind == 'text':
            with open(path + '.txt', 'wb') as f:
                f.write(part.rstrip(b'\0'))
        elif kind in ('header', 'basic'):
            x = 0
            for v in part[2:]:
                x ^= v
            if x:
                sys.exit(i['id'] + ' has a wrong checksum')
    for i in items:                     # the pointers of the levels
        if i['kind'] != 'pieces':
            continue
        d = i['data']
        for a in range(0, len(d) - 2, 8):
            g = at_address.get(d[a] | d[a + 1] << 8)
            size = (d[a + 2] & 7, (d[a + 2] >> 3 & 15) * 8)
            if not g or g['width_bytes'] != size[0] or g['height'] < size[1]:
                sys.exit('%s: the piece at %d leads to no picture' % (i['id'], a))
        if d[-1]:
            sys.exit(i['id'] + ' does not end with 0')
    print('%d items decoded, no error' % len(items))
    left = list(ranges(in_file, 0))
    print('bytes of the file in no item:', ', '.join('%d-%d' % r for r in left) or 'none')
    print('memory in no item (code, or a gap of zeros):')
    for a, b in ranges(in_mem, memory.BASE):
        print('  0x%04X-0x%04X %5d %s' % (a, b, b - a + 1, '' if any(mem[a:b + 1]) else 'zeros'))


if __name__ == '__main__':
    main()
