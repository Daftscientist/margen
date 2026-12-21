#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (c) 2026 Margen contributors
"""Writes the small sample images the imgcodec tests decode, next to this script.

The PNG, ICO and CUR files are written byte by byte here, so their exact contents (bit depth, interlacing, colour
type, no gamma or colour profile chunks) are under control. The JPEG, GIF, WebP and BMP files come from Pillow
(`pip install pillow`, built with WebP support). The tests (crates/support/imgcodec/tests/*.rs) state the expected pixels;
keep them in step if a picture here changes.

Usage: python3 make-samples.py
"""
import io
import struct
import zlib
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent

# The 2x2 picture several formats share: opaque red, half-transparent green, fully transparent blue, opaque white.
RGBA_2X2 = [[(255, 0, 0, 255), (0, 255, 0, 128)], [(0, 0, 255, 0), (255, 255, 255, 255)]]

# The three frames of the animations (4x4): red, then green, then green with a blue 2x2 square at the top left.
RED, GREEN, BLUE = (255, 0, 0), (0, 255, 0), (0, 0, 255)


def png_chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xFFFFFFFF)


# Adam7 passes: (start x, start y, step x, step y).
ADAM7 = [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)]


def png(rows, color_type, bit_depth, interlaced=False):
    """A PNG of rows of sample tuples (RGB or RGBA), filter type 0 on every scanline."""
    height, width = len(rows), len(rows[0])
    sample_bytes = bit_depth // 8

    def scanline(pixels):
        out = bytearray([0])
        for pixel in pixels:
            for sample in pixel:
                out += sample.to_bytes(sample_bytes, 'big')
        return bytes(out)

    raw = b''
    if interlaced:
        for x0, y0, dx, dy in ADAM7:
            for y in range(y0, height, dy):
                pixels = [rows[y][x] for x in range(x0, width, dx)]
                if pixels:
                    raw += scanline(pixels)
    else:
        raw = b''.join(scanline(row) for row in rows)
    header = struct.pack('>IIBBBBB', width, height, bit_depth, color_type, 0, 0, 1 if interlaced else 0)
    return b'\x89PNG\r\n\x1a\n' + png_chunk(b'IHDR', header) + png_chunk(b'IDAT', zlib.compress(raw, 9)) + png_chunk(b'IEND', b'')


def bmp_dib_32(rows):
    """The DIB inside an ICO or CUR entry: a BITMAPINFOHEADER with the height doubled (XOR image plus AND mask),
    32-bit BGRA rows bottom to top, then a 1-bit AND mask of zeros (every row padded to 4 bytes)."""
    height, width = len(rows), len(rows[0])
    header = struct.pack('<IiiHHIIiiII', 40, width, height * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    pixels = b''.join(bytes((b, g, r, a)) for row in reversed(rows) for (r, g, b, a) in row)
    mask_row = ((width + 31) // 32) * 4
    return header + pixels + bytes(mask_row * height)


def icon_file(kind, entries):
    """An ICO (kind 1) or CUR (kind 2) file. entries: (width, height, hot spot or None, image bytes)."""
    out = struct.pack('<HHH', 0, kind, len(entries))
    offset = 6 + 16 * len(entries)
    images = b''
    for width, height, hot_spot, image in entries:
        planes, bits = hot_spot if hot_spot else (1, 32)
        out += struct.pack('<BBBBHHII', width % 256, height % 256, 0, 0, planes, bits, len(image), offset + len(images))
        images += image
    return out + images


def pil_bytes(image, fmt, **options):
    buffer = io.BytesIO()
    image.save(buffer, fmt, **options)
    return buffer.getvalue()


def rgba_image(rows):
    image = Image.new('RGBA', (len(rows[0]), len(rows)))
    image.putdata([pixel for row in rows for pixel in row])
    return image


def two_blocks(left, right):
    """16x8: an 8x8 block of each colour, so each JPEG block is one flat colour."""
    image = Image.new('RGB', (16, 8), left)
    image.paste(right, (8, 0, 16, 8))
    return image


def animation_frames(mode):
    frames = [Image.new(mode, (4, 4), RED), Image.new(mode, (4, 4), GREEN), Image.new(mode, (4, 4), GREEN)]
    frames[2].paste(BLUE, (0, 0, 2, 2))
    return frames


def main():
    samples = {}

    # PNG: 8-bit RGBA; 8-bit RGB with Adam7 interlacing; 16-bit RGBA (each sample v * 257, so v after stripping to 8 bits).
    samples['rgba-2x2.png'] = png(RGBA_2X2, 6, 8)
    samples['interlaced-8x8.png'] = png([[(x * 32, y * 32, 255 - (x + y) * 16) for x in range(8)] for y in range(8)], 2, 8, interlaced=True)
    samples['rgba16-3x2.png'] = png([[(v * 257, (255 - v) * 257, 7 * 257, 255 * 257) for v in (0, 100, 200)],
                                     [(10 * 257, 20 * 257, 30 * 257, 51 * 257) for _ in range(3)]], 6, 16)

    # JPEG, 4:4:4 at quality 100: baseline; progressive; and baseline with EXIF orientation 6 (turn 90 degrees clockwise).
    blocks = two_blocks((200, 40, 40), (30, 90, 220))
    samples['baseline-16x8.jpg'] = pil_bytes(blocks, 'JPEG', quality=100, subsampling=0)
    samples['progressive-16x8.jpg'] = pil_bytes(blocks, 'JPEG', quality=100, subsampling=0, progressive=True)
    exif = Image.Exif()
    exif[0x0112] = 6
    samples['orientation6-16x8.jpg'] = pil_bytes(blocks, 'JPEG', quality=100, subsampling=0, exif=exif.tobytes())

    # GIF: three frames shown for 50 ms, 0 ms (which the engine shows for 100 ms) and 200 ms, looped twice (played 3 times).
    gif_frames = animation_frames('RGB')
    samples['animated-3.gif'] = pil_bytes(gif_frames[0], 'GIF', save_all=True, append_images=gif_frames[1:], duration=[50, 0, 200], loop=2)

    # WebP: lossless 2x2 RGBA (exact keeps the colour under full transparency); lossy 16x16 flat colour; an animation
    # of the three frames, 50, 10 (shown for 100) and 200 ms, looping forever.
    samples['lossless-2x2.webp'] = pil_bytes(rgba_image(RGBA_2X2), 'WEBP', lossless=True, exact=True)
    samples['lossy-16x16.webp'] = pil_bytes(Image.new('RGB', (16, 16), (40, 120, 200)), 'WEBP', quality=100)
    webp_frames = animation_frames('RGBA')
    samples['animated-3.webp'] = pil_bytes(webp_frames[0], 'WEBP', save_all=True, append_images=webp_frames[1:], duration=[50, 10, 200], loop=0, lossless=True)

    # BMP: 24-bit 3x2 (rows padded from 9 to 12 bytes); 32-bit 2x2 with alpha (no fully transparent pixel, so the
    # alpha channel is used from the first pixel on).
    rgb = Image.new('RGB', (3, 2))
    rgb.putdata([(255, 0, 0), (0, 255, 0), (0, 0, 255), (10, 20, 30), (40, 50, 60), (70, 80, 90)])
    samples['rgb24-3x2.bmp'] = pil_bytes(rgb, 'BMP')
    samples['rgba32-2x2.bmp'] = pil_bytes(rgba_image([[(255, 0, 0, 255), (0, 255, 0, 128)], [(0, 0, 255, 64), (255, 255, 255, 255)]]), 'BMP')

    # ICO with two entries: a 2x2 BMP image and a 4x4 PNG image (decoded by the PNG decoder); CUR with one 2x2 BMP
    # image whose hot spot is (1, 0).
    four = [[(0, 0, 255, 255)] * 4 for _ in range(4)]
    samples['two-sizes.ico'] = icon_file(1, [(2, 2, None, bmp_dib_32(RGBA_2X2)), (4, 4, None, png(four, 6, 8))])
    samples['hotspot.cur'] = icon_file(2, [(2, 2, (1, 0), bmp_dib_32(RGBA_2X2))])

    for name, data in samples.items():
        (HERE / name).write_bytes(data)
        print(f'{name}: {len(data)} bytes')


if __name__ == '__main__':
    main()
