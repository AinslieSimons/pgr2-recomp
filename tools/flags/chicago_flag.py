#!/usr/bin/env python3
"""Draws the Chicago city flag for the American flag that hangs in PGR2's Chicago, as a picture for the SDK's texture
folder (sdk/runtime/gpu/texture.h, OfferPackPicture). All of it is computed here: no artwork and nothing from the game.

    python3 tools/flags/chicago_flag.py build/macapp/textures [--scale 4] [--flat]

The game's flag (D_MetropolitanFlag_03_R) is 64 x 128 and lies turned a quarter: the staff end along the picture's top,
the flag's top edge down its right side, so the stripes run down the picture and the stars sit in a column.
Delete the folder (or the file) to get the game's own flag back.
"""
import argparse
import math
import pathlib
import struct

# the picture's name: gpu::TextureHash of the American flag's level 0 as the disc has it (DXT1, 4096 bytes)
NAME = "62eaf467bf5f5e74.tga"
WIDTH, HEIGHT = 64, 128  # the game's size: across the picture is the flag's height, down it the flag's length

WHITE = (232, 232, 230)  # a little under full, as the game's own cloth is
BLUE = (118, 188, 226)
RED = (200, 16, 46)

# fractions of the flag's height, from its bottom edge: each stripe a sixth, a little under a sixth in from the edges
STRIPES = ((0.17 - 0.015, 0.17 + 0.152), (0.83 - 0.152, 0.83 + 0.015))
STARS_ALONG = (0.20, 0.40, 0.60, 0.80)  # centres, fractions of the length
STAR_RADIUS = 0.145  # of the height, to a tip
# six points of 30 degrees each: the inner corners at sin 15 / sin 45 of the tips
STAR_INNER = math.sin(math.radians(15)) / math.sin(math.radians(45))
SAMPLES = 6  # a side, for smooth edges


def star(radius):
    """The corners as (up, along) offsets, one tip straight up the flag."""
    corners = []
    for i in range(12):
        r = radius if i % 2 == 0 else radius * STAR_INNER
        a = math.radians(30 * i)
        corners.append((r * math.cos(a), r * math.sin(a)))
    return corners


def inside(polygon, x, y):
    hit = False
    for (ax, ay), (bx, by) in zip(polygon, polygon[1:] + polygon[:1]):
        if (ay > y) != (by > y) and x < ax + (y - ay) * (bx - ax) / (by - ay):
            hit = not hit
    return hit


def cloth(up, along):
    """Soft folds, like the shading painted into the game's own flags: a brightness near 1."""
    fold = math.sin(2 * math.pi * (1.7 * along + 0.55 * up)) * 0.6 + math.sin(2 * math.pi * (3.1 * along - 0.9 * up) + 1.3) * 0.4
    return 0.955 + 0.075 * fold * min(1.0, 0.25 + 1.5 * along)  # stiller by the staff


def draw(scale, folds):
    w, h = WIDTH * scale, HEIGHT * scale
    corners = star(STAR_RADIUS * w)
    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            total = [0, 0, 0]
            for sy in range(SAMPLES):
                for sx in range(SAMPLES):
                    px = x + (sx + 0.5) / SAMPLES  # up the flag, in texels
                    py = y + (sy + 0.5) / SAMPLES  # along it
                    colour = WHITE
                    if any(lo <= px / w < hi for lo, hi in STRIPES):
                        colour = BLUE
                    elif any(inside(corners, px - w / 2, py - at * h) for at in STARS_ALONG):
                        colour = RED
                    for c in range(3):
                        total[c] += colour[c]
            light = cloth((x + 0.5) / w, (y + 0.5) / h) if folds else 1.0
            r, g, b = (min(255, round(t / SAMPLES**2 * light)) for t in total)
            row += bytes((b, g, r, 255))
        rows.append(bytes(row))
    return w, h, rows


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=pathlib.Path, help="the texture folder: textures beside the game's executable")
    parser.add_argument("--scale", type=int, default=1, choices=range(1, 9), help="times the game's 64 x 128 (default 1)")
    parser.add_argument("--flat", action="store_true", help="no painted folds")
    args = parser.parse_args()
    w, h, rows = draw(args.scale, not args.flat)
    args.folder.mkdir(parents=True, exist_ok=True)
    out = args.folder / NAME
    # uncompressed 32 bit TGA, top row first
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, w, h, 32, 0x28)
    out.write_bytes(header + b"".join(rows))
    print(f"{out}: {w} x {h}")


if __name__ == "__main__":
    main()
