"""Question 4: ground triangle edge lengths, layered surfaces and duplicates in the store."""

import numpy as np

import lxio
from scene import FLAT, unique_rows

EDGE_STEPS = (0.5, 1, 2, 4, 8, 16, 32)
LAYERS = (("coplanar (<= 2 cm)", 0.0, 0.02), ("2 to 25 cm", 0.02, 0.25), ("25 cm to 2 m", 0.25, 2.0))


def weighted_percentiles(values, weights, q):
    order = np.argsort(values)
    c = np.cumsum(weights[order])
    return values[order][np.searchsorted(c, np.asarray(q) / 100 * c[-1]).clip(0, len(values) - 1)]


def edges(scene):
    mask = scene.ground_mask()
    p = scene.pos[mask]
    area = scene.double_area[mask] / 2
    e = np.stack([np.linalg.norm(p[:, (i + 1) % 3] - p[:, i], axis=1) for i in range(3)], 1)
    longest = e.max(1).astype(np.float64)
    q = (10, 25, 50, 75, 90, 99)
    out = {"triangles": int(mask.sum()), "area": float(area.sum()), "q": q,
           "edge": np.percentile(e, q), "longest": np.percentile(longest, q),
           "longest_by_area": weighted_percentiles(longest, area, q),
           "area_within": [(s, float(area[longest <= s].sum() / area.sum())) for s in EDGE_STEPS],
           "programs": []}
    program = np.array([r.handle for r in scene.records], np.int64)[scene.rec[mask]]
    for value in np.unique(program):
        m = program == value
        out["programs"].append((f"{value:08X}", int(m.sum()), float(area[m].sum()),
                                float(np.median(longest[m])),
                                float(weighted_percentiles(longest[m], area[m], [50])[0]),
                                float(area[m & (longest <= 4)].sum() / area[m].sum())))
    out["programs"].sort(key=lambda r: -r[2])
    return out


def layers(scene, samples=150000, cell=4.0, seed=2):
    """At points spread over the ground by area, what other ground-like city surfaces lie above or below?

    Decals and blended or alpha-tested layers are counted too, and reported apart."""
    flat = np.nonzero(((scene.flags & lxio.CITY) != 0) & (scene.ny >= FLAT))[0]
    opaque = (scene.flags[flat] & (lxio.BLEND | lxio.ALPHATEST)) == 0
    p = scene.pos[flat].astype(np.float64)
    weight = scene.double_area[flat] * opaque
    if not weight.sum():
        return None
    rng = np.random.default_rng(seed)
    own = rng.choice(len(flat), samples, p=weight / weight.sum())
    bary = rng.dirichlet((1, 1, 1), samples) * 0.97 + 0.01   # off the edges
    point = (p[own] * bary[:, :, None]).sum(1)

    # A grid in x and z: each triangle goes into every square its bounding box touches.
    lo = np.floor(p[:, :, [0, 2]].min(1) / cell).astype(np.int64)
    hi = np.floor(p[:, :, [0, 2]].max(1) / cell).astype(np.int64)
    span = hi - lo + 1
    n = span[:, 0] * span[:, 1]
    huge = n > 4096
    n = np.where(huge, 0, n)
    tri = np.repeat(np.arange(len(flat)), n)
    step = np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n)
    square = lo[tri] + np.stack([step % span[tri, 0], step // span[tri, 0]], 1)
    key = square[:, 0] * (1 << 32) + square[:, 1]
    order = np.argsort(key, kind="stable")
    key, tri = key[order], tri[order]
    sq = np.floor(point[:, [0, 2]] / cell).astype(np.int64)
    want = sq[:, 0] * (1 << 32) + sq[:, 1]
    begin = np.searchsorted(key, want, "left")
    many = np.searchsorted(key, want, "right") - begin

    # Triangles that repeat each other exactly share an identity.
    q = np.round(p / 0.01).astype(np.int64)
    corner_order = np.lexsort((q[:, :, 2], q[:, :, 1], q[:, :, 0]), axis=1)
    q = np.take_along_axis(q, corner_order[:, :, None], 1).reshape(len(flat), 9)
    _, shape = unique_rows(q)

    rec = scene.rec[flat]
    tex = np.array([r.tex for r in scene.records], np.int64)[rec]
    found = np.zeros((len(LAYERS), 4, samples), bool)   # any, another mesh, another texture, opaque
    for start in range(0, samples, 10000):
        stop = min(start + 10000, samples)
        count = many[start:stop]
        s = np.repeat(np.arange(start, stop), count)
        if not len(s):
            continue
        j = np.arange(count.sum()) - np.repeat(np.cumsum(count) - count, count)
        t = tri[begin[s] + j]
        m = shape[t] != shape[own[s]]
        s, t = s[m], t[m]
        a, b, c = p[t, 0], p[t, 1], p[t, 2]
        d = (b[:, 2] - c[:, 2]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 2] - c[:, 2])
        ok = np.abs(d) > 1e-9
        d = np.where(ok, d, 1)
        px, pz = point[s, 0] - c[:, 0], point[s, 2] - c[:, 2]
        u = ((b[:, 2] - c[:, 2]) * px + (c[:, 0] - b[:, 0]) * pz) / d
        v = ((c[:, 2] - a[:, 2]) * px + (a[:, 0] - c[:, 0]) * pz) / d
        inside = ok & (u >= 0) & (v >= 0) & (u + v <= 1)
        y = u * a[:, 1] + v * b[:, 1] + (1 - u - v) * c[:, 1]
        gap = np.abs(y - point[s, 1])
        for i, (_, low, high) in enumerate(LAYERS):
            hit = inside & (gap <= high) & ((gap > low) if i else True)
            found[i, 0, s[hit]] = True
            found[i, 1, s[hit & (rec[t] != rec[own[s]])]] = True
            found[i, 2, s[hit & (tex[t] != tex[own[s]])]] = True
            found[i, 3, s[hit & opaque[t]]] = True
    return {"samples": samples, "skipped_huge": int(huge.sum()),
            "layers": [(name, *found[i].mean(1)) for i, (name, _, _) in enumerate(LAYERS)]}


def duplicates(scene):
    """City triangles that occur more than once, corner for corner (to 1 cm)."""
    index = np.nonzero((scene.flags & lxio.CITY) != 0)[0]
    q = np.round(scene.pos[index].astype(np.float64) / 0.01).astype(np.int64)
    corner_order = np.lexsort((q[:, :, 2], q[:, :, 1], q[:, :, 0]), axis=1)
    flat = np.take_along_axis(q, corner_order[:, :, None], 1).reshape(len(index), 9)
    first, shape = unique_rows(flat)
    copies = np.bincount(shape)
    extra = int(len(index) - len(first))
    # Compare every copy with the first occurrence: its mesh and its mean colour.
    ref = first[shape]
    other = np.arange(len(index)) != ref
    rec = scene.rec[index]
    colour = scene.col[index].mean(1)
    differs = np.abs(colour - colour[ref]).max(1) > 4 / 255
    return {"city_triangles": int(len(index)), "extra_copies": extra,
            "shapes_repeated": int((copies > 1).sum()),
            "other_mesh": int((other & (rec != rec[ref])).sum()),
            "other_colour": int((other & np.nan_to_num(differs).astype(bool)).sum())}
