#!/usr/bin/env python3
"""A made-up city in the export's format, with a known sun, shade ratio and set of baked casters.

Ground vertex colour = paint (one per mesh) x slow ambient variation x vertex noise x darkening near
every object (direction-less, like painted occlusion: the trap) x the shade ratio where a BAKED caster
blocks the sun. Shadows here come from ray-and-box arithmetic, not from the tool's ray caster.
"""

import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import numpy as np

import lxio

SUN = (137.0, 38.0)             # azimuth, elevation of the direction towards the sun
RATIO = (0.45, 0.50, 0.62)      # shaded / lit per channel
SPACING = 1.5
TILE = 48.0
CASTERS = ("buildings", "posts", "barriers", "trees", "bollards")
# the class name the analysis gives each of them
CLASS = {"buildings": "city_large", "posts": "input", "barriers": "prog_B1001C01",
         "trees": "alpha", "bollards": "city_small"}


def box_triangles(w, h, d):
    """Four walls and a roof of a box standing on the ground, centred in x and z: (10, 3, 3)."""
    x, z = w / 2, d / 2
    base = [(-x, -z), (x, -z), (x, z), (-x, z)]
    quads = []
    for i in range(4):
        (ax, az), (bx, bz) = base[i], base[(i + 1) % 4]
        quads.append([(ax, 0, az), (bx, 0, bz), (bx, h, bz), (ax, h, az)])
    quads.append([(ax, h, az) for ax, az in base])
    return np.array([[q[i] for i in tri] for q in quads for tri in ((0, 1, 2), (0, 2, 3))], np.float64)


def turn(yaw):
    c, s = np.cos(yaw), np.sin(yaw)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


class Box:
    def __init__(self, x, y, z, w, h, d, yaw):
        self.centre, self.size, self.yaw = np.array([x, y, z]), np.array([w, h, d]), yaw

    def local(self):
        return box_triangles(*self.size)

    def world(self):
        return self.local() @ turn(self.yaw).T + self.centre


def shadowed(points, boxes, sun):
    """Which points have a box between them and the sun (slab test in each box's own frame)."""
    a, e = np.radians(sun)
    d = np.array([np.cos(e) * np.sin(a), np.sin(e), np.cos(e) * np.cos(a)])
    out = np.zeros(len(points), bool)
    order = np.argsort(points[:, 0])
    xs = points[order, 0]
    for b in boxes:
        reach = np.hypot(b.size[0], b.size[2]) / 2
        far = (b.centre[1] + b.size[1]) / np.tan(e)
        ends = np.array([b.centre[[0, 2]], b.centre[[0, 2]] - d[[0, 2]] / np.cos(e) * far])
        lo, hi = ends.min(0) - reach, ends.max(0) + reach
        i = order[np.searchsorted(xs, lo[0]):np.searchsorted(xs, hi[0])]
        i = i[(points[i, 2] >= lo[1]) & (points[i, 2] <= hi[1])]
        if not len(i):
            continue
        r = turn(b.yaw)
        o = (points[i] - b.centre) @ r
        v = d @ r
        v = np.where(np.abs(v) < 1e-9, 1e-9, v)
        t0 = (np.array([-b.size[0] / 2, 0, -b.size[2] / 2]) - o) / v
        t1 = (np.array([b.size[0] / 2, b.size[1], b.size[2] / 2]) - o) / v
        enter = np.minimum(t0, t1).max(1)
        leave = np.maximum(t0, t1).min(1)
        out[i] |= (leave >= enter) & (leave > 0.02)
    return out


def nearness(points, boxes, reach=1.5):
    """exp(-distance / reach) to the nearest box's footprint, for the direction-less darkening."""
    out = np.zeros(len(points))
    order = np.argsort(points[:, 0])
    xs = points[order, 0]
    for b in boxes:
        r = np.hypot(b.size[0], b.size[2]) / 2 + 4 * reach
        i = order[np.searchsorted(xs, b.centre[0] - r):np.searchsorted(xs, b.centre[0] + r)]
        i = i[np.abs(points[i, 2] - b.centre[2]) <= r]
        o = (points[i] - b.centre) @ turn(b.yaw)
        gap = np.maximum(np.abs(o[:, [0, 2]]) - b.size[[0, 2]] / 2, 0)
        out[i] = np.maximum(out[i], np.exp(-np.hypot(gap[:, 0], gap[:, 1]) / reach))
    return out


def make_boxes(size, rng):
    area = (size / 500) ** 2
    buildings = []
    while len(buildings) < int(90 * area):
        w, d = rng.uniform(8, 22, 2)
        x, z = rng.uniform(-size / 2 + 20, size / 2 - 20, 2)
        b = Box(x, 0, z, w, rng.uniform(6, 22), d, rng.uniform(0, np.pi))
        if all(np.hypot(*(b.centre - o.centre)[[0, 2]]) > 26 for o in buildings):
            buildings.append(b)

    def beside(low, high):
        """Most thin things stand close by a building, where the shadows overlap."""
        if rng.random() < 0.65:
            b = buildings[rng.integers(len(buildings))]
            a = rng.uniform(0, 2 * np.pi)
            r = np.hypot(b.size[0], b.size[2]) / 2 + rng.uniform(low, high)
            return b.centre[0] + r * np.cos(a), b.centre[2] + r * np.sin(a)
        return tuple(rng.uniform(-size / 2 + 5, size / 2 - 5, 2))

    out = {"buildings": buildings}
    out["posts"] = [Box(x, 0, z, 0.4, 7.0, 0.4, 0) for x, z in
                    (beside(0, 9) for _ in range(int(1100 * area)))]
    out["barriers"] = [Box(x, 0, z, rng.uniform(8, 14), 1.6, 0.4, rng.uniform(0, np.pi)) for x, z in
                       (beside(0, 8) for _ in range(int(220 * area)))]
    out["trees"] = [Box(x, 2.0, z, 3.5, 4.0, 3.5, rng.uniform(0, np.pi)) for x, z in
                    (beside(1, 12) for _ in range(int(220 * area)))]
    out["bollards"] = [Box(x, 0, z, 0.7, 1.8, 0.7, 0) for x, z in
                       (beside(0, 6) for _ in range(int(500 * area)))]
    return out


def identity():
    return np.array([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0], np.float32)


def strip_joins(tris):
    """Degenerate triangles, as the strip joins of the game's meshes leave them."""
    joins = np.repeat(tris[::40, :1], 3, axis=1)
    return np.concatenate([tris, joins])


def generate(path, size=500.0, baked=("buildings",), half_baked=(), header_sun=SUN, seed=5):
    """Writes the scene; returns what the analysis should find."""
    rng = np.random.default_rng(seed)
    boxes = make_boxes(size, rng)
    cells = int(round(TILE / SPACING))
    tiles = int(np.ceil(size / TILE))
    origin = -tiles * TILE / 2
    side = tiles * cells + 1
    line = origin + np.arange(side) * SPACING
    gx, gz = np.meshgrid(line, line, indexing="ij")
    points = np.stack([gx.ravel(), np.zeros(side * side), gz.ravel()], 1)

    casting = []
    for name in baked:
        casting += boxes[name]
    for name in half_baked:      # baked in one half of the map only
        casting += [b for b in boxes[name] if b.centre[0] < 0]
    # A soft edge: the mean of four points around each vertex.
    shade = np.mean([shadowed(points + [dx, 0.02, dz], casting, SUN)
                     for dx, dz in ((0.12, 0.05), (-0.05, 0.12), (-0.12, -0.05), (0.05, -0.12))], axis=0) \
        if casting else np.zeros(len(points))
    everything = [b for name in CASTERS for b in boxes[name]]
    occlusion = 1 - 0.3 * nearness(points, everything)
    phase = rng.uniform(0, 6, 4)
    ambient = 1 + 0.12 * np.sin(points[:, 0] / 23 + phase[0]) * np.sin(points[:, 2] / 31 + phase[1]) \
        + 0.08 * np.sin(points[:, 0] / 7 + points[:, 2] / 11 + phase[2])
    light = occlusion * ambient * np.exp(rng.normal(0, 0.04, len(points)))
    shaded = (1 - shade[:, None]) + shade[:, None] * np.array(RATIO)

    records, key = [], [100]

    def add(flags, tris, colour=None, handle=0xB1001B61, tex=1, matrix=None, **kw):
        key[0] += 1
        col = None if colour is None else np.asarray(colour, np.float32)
        records.append(lxio.Record(handle=handle, hash=0, flags=flags, key=kw.get("k", key[0]), tex=tex,
                                   matrix=identity() if matrix is None else matrix.astype(np.float32),
                                   pos=np.asarray(tris, np.float32), col=col, v3type=0x40))
        return records[-1]

    index = np.arange(side * side).reshape(side, side)
    ground_flags = lxio.CITY | lxio.WORLD | lxio.COLOUR | lxio.ZWRITE
    for i in range(tiles):
        for j in range(tiles):
            v = index[i * cells:(i + 1) * cells + 1, j * cells:(j + 1) * cells + 1]
            a, b, c, d = v[:-1, :-1].ravel(), v[1:, :-1].ravel(), v[1:, 1:].ravel(), v[:-1, 1:].ravel()
            tri = np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])
            paint = rng.uniform(0.35, 0.75) * rng.uniform(0.9, 1.1, 3)
            colour = np.clip(paint * light[:, None] * shaded, 0, 1)
            pos, col = strip_joins(points[tri]), strip_joins(colour[tri])
            record = add(ground_flags, pos, col, tex=10 + (i + j) % 3)
            if (i, j) == (0, 0):       # the same mesh once more: exact duplicates
                add(ground_flags, record.pos, record.col, tex=record.tex)

    # Layers: road markings 5 cm up (blended), and a coarse copy of one block 12 cm down.
    def sheet(x0, z0, w, d, y, step):
        xs, zs = np.arange(x0, x0 + w + 1e-6, step), np.arange(z0, z0 + d + 1e-6, step)
        out = []
        for a in range(len(xs) - 1):
            for b in range(len(zs) - 1):
                q = [(xs[a], y, zs[b]), (xs[a + 1], y, zs[b]), (xs[a + 1], y, zs[b + 1]), (xs[a], y, zs[b + 1])]
                out += [[q[0], q[1], q[2]], [q[0], q[2], q[3]]]
        return np.array(out)

    marks = sheet(origin + 10, origin + 10, 4, -2 * origin - 20, 0.05, 2.0)
    add(ground_flags | lxio.BLEND, marks, np.full(marks.shape, 0.8), tex=99)
    lod = sheet(-48, -48, 96, 96, -0.12, 12.0)
    add(ground_flags, lod, np.full(lod.shape, 0.5), tex=10)

    wall = lambda tris: np.full(tris.shape, 0.6)
    for b in boxes["buildings"]:
        add(ground_flags, b.world(), wall(b.world()), tex=50)
    for b in boxes["bollards"]:
        add(ground_flags, b.world(), wall(b.world()), tex=51)
    if boxes["posts"]:
        tris = np.concatenate([b.world() for b in boxes["posts"]])
        add(lxio.INPUT | lxio.WORLD | lxio.COLOUR, tris, wall(tris), handle=0xB1001001, tex=60)
    if boxes["trees"]:
        tris = np.concatenate([b.world() for b in boxes["trees"]])
        add(lxio.ALPHATEST | lxio.WORLD | lxio.COLOUR, tris, wall(tris), handle=0xB1001D01, tex=61)
    # Barriers are instances with their own world matrix: two shapes by length, many transforms.
    for b in boxes["barriers"]:
        m = np.column_stack([turn(b.yaw), b.centre]).ravel()
        add(lxio.WORLD, b.local(), handle=0xB1001C01, tex=70, matrix=m, k=8)   # one key: instanced

    # Things the reader must leave out: a car, a draw in unknown space, a moving mesh, points.
    big = box_triangles(60, 40, 60)
    add(lxio.CAR | lxio.WORLD, big, handle=0xB1001A21)
    add(lxio.CITY | lxio.COLOUR, big, wall(big), handle=0xB1001E01)
    for step in range(10):
        m = identity()
        m[3] = step * 1.0
        add(lxio.WORLD, big, handle=0xB1001F01, matrix=m, k=7)
    add(lxio.WORLD, np.zeros((0, 3, 3)), handle=0xB1001F11)

    a, e = np.radians(header_sun)
    travel = (-np.cos(e) * np.sin(a), -np.sin(e), -np.cos(e) * np.cos(a))
    lxio.write(path, lxio.Header(1, 0, 0, travel, 0xFFFFF0D0, 0x00606878), records)
    return {"sun": SUN, "ratio": RATIO, "baked": sorted(CLASS[n] for n in baked),
            "partial": sorted(CLASS[n] for n in half_baked),
            "duplicates": int(2 * cells * cells), "triangles": sum(len(r.pos) for r in records)}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", help="the .lx file to write")
    p.add_argument("--size", type=float, default=500.0, help="side of the map, m")
    p.add_argument("--baked", nargs="*", default=["buildings"], choices=CASTERS)
    p.add_argument("--half-baked", nargs="*", default=[], choices=CASTERS)
    p.add_argument("--header-sun", nargs=2, type=float, default=SUN)
    a = p.parse_args()
    print(generate(a.out, a.size, a.baked, a.half_baked, a.header_sun))


if __name__ == "__main__":
    main()
