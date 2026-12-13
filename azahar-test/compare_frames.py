"""Compare the frames dumped by two test runs and save PNGs of a few.

usage: py -I compare_frames.py "test output" original-azahar-run1 round2-azahar-run1
Frames are raw RGB565, named f<frame>_<w>x<h>.raw.
"""
import os
import struct
import sys
import zlib


def png(path, w, h, raw565):
    rows = []
    for y in range(h):
        row = bytearray(b'\x00')
        for x in range(w):
            p = raw565[(y * w + x) * 2] | (raw565[(y * w + x) * 2 + 1] << 8)
            r, g, b = (p >> 11) & 31, (p >> 5) & 63, p & 31
            row += bytes(((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)))
        rows.append(bytes(row))

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b'IDAT', zlib.compress(b''.join(rows), 9)))
        f.write(chunk(b'IEND', b''))


root, a, b = sys.argv[1:4]
pngs = sys.argv[4:]
fa = {f for f in os.listdir(os.path.join(root, a)) if f.endswith('.raw')}
fb = {f for f in os.listdir(os.path.join(root, b)) if f.endswith('.raw')}
same = diff = 0
for name in sorted(fa | fb, key=lambda s: int(s[1:].split('_')[0])):
    if name not in fa or name not in fb:
        print('%-22s only in %s' % (name, a if name in fa else b))
        diff += 1
        continue
    da = open(os.path.join(root, a, name), 'rb').read()
    db = open(os.path.join(root, b, name), 'rb').read()
    w, h = map(int, name[:-4].split('_')[1].split('x'))
    expected = w * h * 2
    if w <= 0 or h <= 0 or len(da) != expected or len(db) != expected:
        print('%-22s INVALID RGB565 (expected %d bytes, got %d and %d)' %
              (name, expected, len(da), len(db)))
        diff += 1
        continue
    if da == db:
        same += 1
        print('%-22s same' % name)
    else:
        diff += 1
        n = sum(1 for i in range(0, len(da), 2) if da[i:i + 2] != db[i:i + 2])
        print('%-22s DIFFERENT (%d pixels)' % (name, n))
    if name.split('_')[0][1:] in pngs:
        for run, d in ((a, da), (b, db)):
            png(os.path.join(root, '%s_%s.png' % (run, name[:-4])), w, h, d)
print('frames same: %d of %d' % (same, same + diff))
