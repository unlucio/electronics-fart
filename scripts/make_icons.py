#!/usr/bin/env python3
"""Draws the web app icons in src/web/: the page header's sage dot on black.

Run it again only to change the icons; the firmware embeds the PNG files it writes.
"""
import struct
import zlib
from pathlib import Path

INK = (0x11, 0x11, 0x11)
SAGE = (0x9C, 0xAF, 0x88)
# The dot stays inside the middle 80%, the part a masked (round) home screen icon keeps.
DOT_DIAMETER_SHARE = 0.5
# Samples per pixel side, for a smooth dot edge.
SAMPLES = 4
ICON_SIZES = (192, 512)
OUTPUT_DIR = Path(__file__).resolve().parent.parent / "src" / "web"


def dot_coverage(x, y, size):
    center = size / 2
    radius = size * DOT_DIAMETER_SHARE / 2
    inside = 0
    for sample_y in range(SAMPLES):
        for sample_x in range(SAMPLES):
            dx = x + (sample_x + 0.5) / SAMPLES - center
            dy = y + (sample_y + 0.5) / SAMPLES - center
            inside += dx * dx + dy * dy <= radius * radius
    return inside / (SAMPLES * SAMPLES)


def blend(coverage):
    return bytes(round(ink + (sage - ink) * coverage) for ink, sage in zip(INK, SAGE))


def pixel_rows(size):
    for y in range(size):
        # Each PNG row starts with its filter type; 0 is none.
        yield b"\x00" + b"".join(blend(dot_coverage(x, y, size)) for x in range(size))


def png_chunk(kind, data):
    body = kind + data
    return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))


def png_bytes(size):
    # 8 bits per channel, color type 2 (RGB), default compression, filter and interlace.
    header = struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0)
    pixels = zlib.compress(b"".join(pixel_rows(size)), 9)
    return b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", header) + png_chunk(b"IDAT", pixels) + png_chunk(b"IEND", b"")


def main():
    OUTPUT_DIR.mkdir(parents=True, exist_ok=True)
    for size in ICON_SIZES:
        (OUTPUT_DIR / f"icon-{size}.png").write_bytes(png_bytes(size))


if __name__ == "__main__":
    main()
