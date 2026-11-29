#!/usr/bin/env python3
"""Turn the preview's PPM pictures into PNGs (no libraries needed).

    python3 ps5/tools/ppm2png.py ps5/build/preview
"""
import glob
import os
import struct
import sys
import zlib


def read_ppm(path):
    with open(path, 'rb') as f:
        data = f.read()
    if not data.startswith(b'P6'):
        raise SystemExit('%s: not a binary PPM' % path)
    fields = []
    at = 2
    while len(fields) < 3:
        while at < len(data) and data[at:at + 1].isspace():
            at += 1
        if data[at:at + 1] == b'#':
            while data[at:at + 1] not in (b'\n', b''):
                at += 1
            continue
        start = at
        while at < len(data) and not data[at:at + 1].isspace():
            at += 1
        fields.append(int(data[start:at]))
    at += 1  # the single whitespace byte before the pixels
    width, height, _ = fields
    return width, height, data[at:]


def write_png(path, width, height, pixels):
    stride = width * 3
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # filter: none
        raw += pixels[y * stride:(y + 1) * stride]

    def chunk(tag, payload):
        return (struct.pack('>I', len(payload)) + tag + payload +
                struct.pack('>I', zlib.crc32(tag + payload) & 0xFFFFFFFF))

    header = struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', header))
        f.write(chunk(b'IDAT', zlib.compress(bytes(raw), 6)))
        f.write(chunk(b'IEND', b''))


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    folder = sys.argv[1]
    for ppm in sorted(glob.glob(os.path.join(folder, '*.ppm'))):
        width, height, pixels = read_ppm(ppm)
        png = ppm[:-4] + '.png'
        write_png(png, width, height, pixels)
        os.remove(ppm)
        print('wrote %s' % png)


if __name__ == '__main__':
    sys.exit(main())
