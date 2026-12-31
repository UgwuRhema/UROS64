#!/usr/bin/env python3
"""Turn a PSF1/PSF2 console font into a C header, header stripped.

Like source/VGA_funcs/mode_13h/font8x16.h:

    #ifndef FONT8X16_H
    #define FONT8X16_H

    #include <stdint.h>

    static const uint8_t font8x16[256][16] = {
      {0x00,0x00,...},
      ...
    };

    #endif /* FONT8X16_H */

Glyph bytes are copied verbatim (one row per line, no repacking), so this
is a drop-in for mode_13h only when width <= 8 (one byte per row there).
A PSF2 unicode table, if present, is dropped with the header.
"""
import argparse
import gzip
import re
import struct
import sys
from pathlib import Path

PSF1_MAGIC = bytes([0x36, 0x04])
PSF2_MAGIC = bytes([0x72, 0xB5, 0x4A, 0x86])


def parse_psf(data: bytes) -> tuple[bytes, int, int]:
    """Return (glyph_data, glyph_count, bytes_per_glyph)."""
    if data[:2] == PSF1_MAGIC:
        if len(data) < 4:
            raise ValueError("truncated PSF1 header")
        mode, charsize = data[2], data[3]
        count = 512 if mode & 0x01 else 256
        offset = 4
    elif data[:4] == PSF2_MAGIC:
        if len(data) < 32:
            raise ValueError("truncated PSF2 header")
        _version, header_size, _flags, count, charsize, _height, _width = \
            struct.unpack_from("<IIIIIII", data, 4)
        if header_size < 32:
            raise ValueError(f"bad PSF2 header size {header_size}")
        offset = header_size
    else:
        raise ValueError("not a PSF font (bad magic)")

    glyphs = data[offset:offset + count * charsize]
    if len(glyphs) < count * charsize:
        raise ValueError(
            f"truncated glyph data: {len(glyphs)} of {count * charsize} bytes")
    return glyphs, count, charsize


def sanitize(name: str) -> str:
    name = re.sub(r"[^0-9A-Za-z_]", "_", name)
    if not name or name[0].isdigit():
        name = "font_" + name
    return name


def render(glyphs: bytes, count: int, charsize: int, name: str) -> str:
    guard = f"{name.upper()}_H"
    rows = []
    for i in range(count):
        glyph = glyphs[i * charsize:(i + 1) * charsize]
        rows.append("  {" + ",".join(f"0x{b:02x}" for b in glyph) + "},")
    return (
        f"#ifndef {guard}\n"
        f"#define {guard}\n"
        f"\n"
        f"#include <stdint.h>\n"
        f"\n"
        f"static const uint8_t {name}[{count}][{charsize}] = {{\n"
        + "\n".join(rows) + "\n"
        f"}};\n"
        f"\n"
        f"#endif /* {guard} */\n"
    )


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("input", help=".psf file (gzipped .psf.gz also works)")
    ap.add_argument("-o", "--output", help="output .h file (default: stdout)")
    ap.add_argument("--name", help="C array name (default: sanitized file stem)")
    ap.add_argument("--glyphs", type=int, metavar="N",
                    help="emit only the first N glyphs (e.g. 256 of a 512-glyph font)")
    args = ap.parse_args()

    if args.name is not None and not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", args.name):
        print(f"Invalid C identifier: {args.name!r}", file=sys.stderr)
        return 1

    source = Path(args.input)
    if not source.is_file():
        print(f"Source file not found: {source}", file=sys.stderr)
        return 1

    data = source.read_bytes()
    if data[:2] == b"\x1f\x8b":
        data = gzip.decompress(data)

    try:
        glyphs, count, charsize = parse_psf(data)
    except ValueError as e:
        print(f"{source}: {e}", file=sys.stderr)
        return 1

    if args.glyphs is not None:
        if not 0 < args.glyphs <= count:
            print(f"--glyphs must be 1..{count}, got {args.glyphs}", file=sys.stderr)
            return 1
        count = args.glyphs

    name = args.name or sanitize(source.name.removesuffix(".gz").removesuffix(".psf"))
    text = render(glyphs, count, charsize, name)

    if args.output:
        Path(args.output).write_text(text)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
