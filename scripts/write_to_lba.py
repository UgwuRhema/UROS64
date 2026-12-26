#!/usr/bin/env python3
import sys
from pathlib import Path

SECTOR_SIZE = 512


def main() -> int:
    if len(sys.argv) not in (3, 4):
        print(f"Usage: {sys.argv[0]} <file> <lba> [image]", file=sys.stderr)
        return 1

    source = Path(sys.argv[1])

    try:
        lba = int(sys.argv[2], 0)
    except ValueError:
        print(f"Invalid LBA: {sys.argv[2]!r}", file=sys.stderr)
        return 1

    if lba < 0:
        print("LBA must be non-negative", file=sys.stderr)
        return 1

    if len(sys.argv) == 4:
        image = Path(sys.argv[3])
    else:
        image = Path(__file__).resolve().parent.parent / "uros.img"

    if not source.is_file():
        print(f"Source file not found: {source}", file=sys.stderr)
        return 1

    if not image.is_file():
        print(f"Image not found: {image}", file=sys.stderr)
        return 1

    data = source.read_bytes()
    offset = lba * SECTOR_SIZE
    image_size = image.stat().st_size

    if offset + len(data) > image_size:
        print(
            f"Data ({len(data)} bytes at offset {offset}) does not fit in "
            f"{image} ({image_size} bytes)",
            file=sys.stderr,
        )
        return 1

    with image.open("r+b") as img:
        img.seek(offset)
        img.write(data)

    print(f"Wrote {len(data)} bytes from {source} to LBA {lba} in {image}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
