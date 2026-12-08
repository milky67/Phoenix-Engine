#!/usr/bin/env python3
"""Decode an RGBA8 PNG (as written by stb_image_write) and report pixel
statistics. Used by CI to prove the headless renderer produced real content
instead of a blank clear color.

usage: analyze_screenshot.py <file.png> [--expect-nonblank]
exit code 0 = checks passed
"""
import struct
import sys
import zlib


def decode_png(path: str):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos = 8
    idat = b""
    width = height = 0
    while pos < len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bitdepth, colortype, _, _, interlace = struct.unpack(
                ">IIBBBBB", chunk)
            if bitdepth != 8 or colortype != 6 or interlace != 0:
                raise ValueError(
                    f"unsupported PNG (depth {bitdepth}, color {colortype}, "
                    f"interlace {interlace}); expected 8-bit RGBA")
        elif ctype == b"IDAT":
            idat += chunk
        elif ctype == b"IEND":
            break
    raw = zlib.decompress(idat)
    stride = width * 4
    pixels = bytearray()
    prev = bytearray(stride)
    pos = 0
    for _ in range(height):
        filter_type = raw[pos]
        pos += 1
        line = bytearray(raw[pos:pos + stride])
        pos += stride
        for i in range(stride):
            a = line[i - 4] if i >= 4 else 0
            b = prev[i]
            c = prev[i - 4] if i >= 4 else 0
            if filter_type == 1:
                line[i] = (line[i] + a) & 0xFF
            elif filter_type == 2:
                line[i] = (line[i] + b) & 0xFF
            elif filter_type == 3:
                line[i] = (line[i] + (a + b) // 2) & 0xFF
            elif filter_type == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[i] = (line[i] + pred) & 0xFF
        pixels += line
        prev = line
    return width, height, bytes(pixels)


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 1
    path = sys.argv[1]
    expect_nonblank = "--expect-nonblank" in sys.argv[2:]

    width, height, pixels = decode_png(path)
    total = width * height
    colors = set()
    luminance_sum = 0.0
    bright = 0
    for i in range(0, len(pixels), 4):
        r, g, b = pixels[i], pixels[i + 1], pixels[i + 2]
        colors.add((r, g, b))
        lum = 0.2126 * r + 0.7152 * g + 0.0722 * b
        luminance_sum += lum
        if lum > 40:
            bright += 1

    print(f"file        : {path}")
    print(f"size        : {width}x{height}")
    print(f"unique RGB  : {len(colors)}")
    print(f"mean luma   : {luminance_sum / total:.2f}")
    print(f"bright px   : {bright} ({100.0 * bright / total:.2f}%)")

    # Corner samples and center sample.
    def sample(x, y):
        i = (y * width + x) * 4
        return tuple(pixels[i:i + 3])

    print(f"corner      : {sample(2, 2)}")
    print(f"center      : {sample(width // 2, height // 2)}")

    if expect_nonblank:
        if len(colors) < 16:
            print("FAIL: image has too few distinct colors - looks blank")
            return 1
        if bright == 0:
            print("FAIL: image is entirely dark")
            return 1
        # A clear-color-only frame would have a single dominant color.
        if len(colors) == 1:
            print("FAIL: image is a single flat color")
            return 1
    print("OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
