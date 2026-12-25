#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
import argparse
from pathlib import Path

LIMIT = 16 * 1024 * 1024

def check(path):
    size = path.stat().st_size
    if not path.is_file() or not 0 < size <= LIMIT:
        raise ValueError(f"Invalid SPI image size: {size}")
    return size

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Necessary size gate only; not layout validation")
    parser.add_argument("image", type=Path)
    args = parser.parse_args()
    try:
        size = check(args.image)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"{exc}\n")
    print(f"{size}/{LIMIT} bytes; layout and boot NOT validated")
