"""From export records to caster classes and receiver points."""

import numpy as np

import lxio

FLAT = 0.9          # |normal y| from which a city triangle counts as ground-like (a receiver)
UPRIGHT = 0.7       # city triangles flatter than this do not join buildings together
LARGE_HEIGHT = 4.0  # a city piece this tall ...
LARGE_WIDTH = 3.0   # ... and this wide is "large city geometry"
HEIGHT_SQUARE = 8.0
TRANSFORM_CAP = 32  # the writer stops after this many transforms of one draw key
MOVING_STEP = 1.5   # >= 8 transforms of one mesh, typically this close to the nearest other: it moves


def unique_rows(a):
    """np.unique(a, axis=0, return_index, return_inverse) for integer rows, much faster."""
    a = np.ascontiguousarray(a, np.int64)
    if len(a) == 0:
        return np.zeros(0, np.int64), np.zeros(0, np.int64)
    order = np.lexsort(a.T[::-1])
    s = a[order]
    new = np.ones(len(a), bool)
    new[1:] = (s[1:] != s[:-1]).any(1)
    ids = np.cumsum(new) - 1
    inverse = np.empty(len(a), np.int64)
    inverse[order] = ids
    return order[new], inverse


class Scene:
    def __init__(self, path, unit=1.0):
        self.header, records, self.note = lxio.read(path)
        self.stats = {"records": len(records), "triangles_in_file": 0, "degenerate": 0,
                      "no_world": {}, "car_triangles": 0, "moving_triangles": 0, "repeat_records": 0,
                      "moving_meshes": 0, "capped_meshes": 0}
        transforms = {}
        for r in records:
            transforms.setdefault(r.key, {})[tuple(np.round(r.matrix, 3))] = r.matrix[[3, 7, 11]]
        moving = set()
        for key, places in transforms.items():
            if len(places) >= 8:
                # Frame after frame of a moving thing lies close together; instanced props stand apart.
                t = np.array(list(places.values()), np.float64)[:256] * unit
                gap = np.linalg.norm(t[:, None] - t[None], axis=2)
                np.fill_diagonal(gap, np.inf)
                if np.median(gap.min(1)) < MOVING_STEP:
                    moving.add(key)
                elif len(places) >= TRANSFORM_CAP:
                    self.stats["capped_meshes"] += 1
        self.stats["moving_meshes"] = len(moving)

        seen, kept, parts, cols, rec_of = set(), [], [], [], []
        for r in records:
            tris = len(r.pos)
            self.stats["triangles_in_file"] += tris
            if not tris:
                continue
            if r.flags & lxio.CAR:
                self.stats["car_triangles"] += tris
                continue
            if not r.flags & lxio.WORLD:
                name = f"{r.handle:08X}"
                self.stats["no_world"][name] = self.stats["no_world"].get(name, 0) + tris
                continue
            if r.key in moving:
                self.stats["moving_triangles"] += tris
                continue
            identity = (r.key, tuple(np.round(r.matrix, 3)), r.tex, r.flags)
            if identity in seen:
                self.stats["repeat_records"] += 1
                continue
            seen.add(identity)
            m = r.matrix.astype(np.float64).reshape(3, 4)
            p = (r.pos.reshape(-1, 3).astype(np.float64) @ m[:, :3].T + m[:, 3]) * unit
            p = p.reshape(-1, 3, 3)
            with np.errstate(invalid="ignore", over="ignore"):
                finite = np.isfinite(p).all((1, 2)) & (np.abs(p) < 1e6).all((1, 2))
                p = np.where(finite[:, None, None], p, 0.0)
                n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
                good = finite & ((n * n).sum(1) > (1e-5) ** 2)
            self.stats["degenerate"] += int((~good).sum())
            if not good.any():
                continue
            parts.append(p[good])
            cols.append(np.nan_to_num(r.col[good]) if r.col is not None
                        else np.full((int(good.sum()), 3, 3), np.nan, np.float32))
            rec_of.append(np.full(int(good.sum()), len(kept), np.int32))
            kept.append(r)
        if not parts:
            raise ValueError("no triangles in world space")
        pos = np.concatenate(parts)
        self.centre = np.round((pos.reshape(-1, 3).min(0) + pos.reshape(-1, 3).max(0)) / 2)
        self.pos = (pos - self.centre).astype(np.float32)   # centred: floats keep their precision
        del pos, parts
        self.col = np.concatenate(cols).astype(np.float32)
        self.rec = np.concatenate(rec_of)
        self.records = kept
        self.flags = np.array([r.flags for r in kept], np.uint32)[self.rec]
        n = np.cross(self.pos[:, 1] - self.pos[:, 0], self.pos[:, 2] - self.pos[:, 0]).astype(np.float64)
        self.double_area = np.linalg.norm(n, axis=1)
        self.ny = np.abs(n[:, 1]) / np.maximum(self.double_area, 1e-20)
        self._classify()

    # ---- caster classes -------------------------------------------------------------------------

    def _city_components(self, city):
        """Splits the plain city triangles into large pieces, small pieces and unattached flat ones."""
        index = np.nonzero(city)[0]
        kind = np.full(len(index), 2, np.int8)   # 0 large, 1 small, 2 flat
        if not len(index):
            return index, kind
        points = self.pos[index].reshape(-1, 3)
        _, vertex = unique_rows(np.round(points / 0.02))
        corner = vertex.reshape(-1, 3)
        upright = self.ny[index] <= UPRIGHT
        joins = corner[upright]
        label = np.arange(vertex.max() + 1)
        while len(joins):
            low = label[joins].min(1)
            new = label.copy()
            for k in range(3):
                np.minimum.at(new, label[joins[:, k]], low)
                np.minimum.at(new, joins[:, k], low)
            while True:
                jumped = new[new]
                if np.array_equal(jumped, new):
                    break
                new = jumped
            if np.array_equal(new, label):
                break
            label = new
        piece = label[corner[upright, 0]]
        lo = np.full((len(label), 3), np.inf)
        hi = np.full((len(label), 3), -np.inf)
        up_points = self.pos[index[upright]]
        np.minimum.at(lo, piece, up_points.min(1))
        np.maximum.at(hi, piece, up_points.max(1))
        # Height is taken within 8 m squares: a kerb or rail climbing a hill is not tall.
        corners = up_points.reshape(-1, 3)
        owner = np.repeat(piece, 3)
        squares = np.floor(corners[:, [0, 2]] / HEIGHT_SQUARE).astype(np.int64)
        _, local = unique_rows(np.column_stack([owner, squares]))
        if len(local):
            low = np.full(local.max() + 1, np.inf)
            high = np.full(local.max() + 1, -np.inf)
            np.minimum.at(low, local, corners[:, 1])
            np.maximum.at(high, local, corners[:, 1])
            of = np.zeros(local.max() + 1, np.int64)
            of[local] = owner
            tall = np.zeros(len(label))
            np.maximum.at(tall, of, high - low)
        else:
            tall = np.zeros(len(label))
        with np.errstate(invalid="ignore"):
            size = hi - lo
            large = (tall >= LARGE_HEIGHT) & (np.maximum(size[:, 0], size[:, 2]) >= LARGE_WIDTH)
        kind[upright] = np.where(large[piece], 0, 1)
        # Flatter triangles (roofs, ledges) go with a piece they touch; large wins.
        vertex_kind = np.full(len(label), 2, np.int8)
        np.minimum.at(vertex_kind, corner[upright].ravel(), np.repeat(kind[upright], 3))
        touching = vertex_kind[corner[~upright]]
        # A roof shares all corners with its walls; terrain at a wall's foot shares only some.
        roof = (touching < 2).all(1)
        kind[~upright] = np.where(roof, touching.min(1), 2)
        return index, kind

    def _classify(self):
        f = self.flags
        names = np.empty(len(f), object)
        inp = (f & lxio.INPUT) != 0
        alpha = (f & lxio.ALPHATEST) != 0
        blend = ((f & lxio.BLEND) != 0) & ~inp & ~alpha
        city = ((f & lxio.CITY) != 0) & ~inp & ~alpha & ~blend
        names[inp & ~alpha] = "input"
        names[inp & alpha] = "input+alpha"
        names[alpha & ~inp] = "alpha"
        names[blend] = "blend"
        index, kind = self._city_components(city)
        for value, name in enumerate(("city_large", "city_small", "city_flat")):
            names[index[kind == value]] = name
        other = ~(inp | alpha | blend | city)
        program = np.array([f"{r.handle:08X}" + (f"/{r.hash:016x}"[:9] if r.hash else "")
                            for r in self.records], object)
        names[other] = np.char.add("prog_", program[self.rec[other]].astype(str)).astype(object)
        found, inverse, counts = np.unique(names.astype(str), return_inverse=True, return_counts=True)
        found = [str(n) for n in found]
        order = sorted(range(len(found)), key=lambda i: (not found[i].startswith("city_"), -counts[i]))
        if len(order) > 32:      # the smallest programs share one class
            rest = set(order[31:])
            order = order[:31]
        else:
            rest = set()
        remap = np.zeros(len(found), np.int8)
        self.class_names = []
        for new, old in enumerate(order):
            remap[old] = new
            self.class_names.append(found[old])
        if rest:
            for old in rest:
                remap[old] = len(self.class_names)
            self.class_names.append("prog_other")
        self.cls = remap[inverse]

    def class_index(self, name):
        return self.class_names.index(name) if name in self.class_names else None

    def class_triangles(self):
        return [self.pos[self.cls == c] for c in range(len(self.class_names))]

    def ground_mask(self):
        """Upward-facing opaque city triangles with colours: the receivers."""
        f = self.flags
        return (((f & lxio.CITY) != 0) & ((f & lxio.COLOUR) != 0)
                & ((f & (lxio.INPUT | lxio.ALPHATEST | lxio.BLEND)) == 0) & (self.ny >= FLAT))


class Receivers:
    """The distinct vertices of the ground triangles, each with the colour the game gave it.

    Vertices are kept per mesh, so that colours are only ever compared inside a group: one mesh
    (one texture, one paint) inside one square of `cell` metres.
    """

    def __init__(self, scene, cell=24.0, limit=600000, seed=1):
        tri = np.nonzero(scene.ground_mask())[0]
        if not len(tri):
            raise ValueError("no upward-facing city triangles with colours")
        points = scene.pos[tri].reshape(-1, 3)
        colour = scene.col[tri].reshape(-1, 3)
        mesh = np.repeat(scene.rec[tri], 3)
        first, vertex = unique_rows(np.column_stack([mesh, np.round(points / 0.01).astype(np.int64)]))
        count = len(first)
        # Move each vertex a little into its own triangles: a vertex on a wall's foot is ambiguous.
        centroid = np.repeat(scene.pos[tri].mean(1), 3, axis=0)
        toward = np.zeros((count, 3))
        np.add.at(toward, vertex, centroid - points)
        toward /= np.bincount(vertex, minlength=count)[:, None]
        length = np.linalg.norm(toward, axis=1)
        toward *= (np.minimum(length, 0.1) / np.maximum(length, 1e-9))[:, None]
        pos = points[first] + toward.astype(np.float32)
        col = colour[first]
        mesh = mesh[first]
        usable = np.isfinite(col).all(1) & (col.max(1) >= 2 / 255)
        self.black = int((~usable).sum())
        pos, col, mesh = pos[usable], col[usable], mesh[usable]
        world = pos + scene.centre
        squares = np.floor(world[:, [0, 2]] / cell).astype(np.int64)
        _, group = unique_rows(np.column_stack([mesh, squares]))
        self.total = len(pos)
        if len(pos) > limit:   # whole groups are kept, so the comparisons inside them stay intact
            rng = np.random.default_rng(seed)
            order = rng.permutation(group.max() + 1)
            sizes = np.bincount(group)[order]
            chosen = np.zeros(len(order), bool)
            chosen[order[np.cumsum(sizes) <= limit]] = True
            keep = chosen[group]
            pos, col, mesh, group, world = pos[keep], col[keep], mesh[keep], group[keep], world[keep]
        self.pos = pos.astype(np.float32)
        self.world = world
        self.col = np.clip(col, 0.0, 4.0).astype(np.float64)
        self.mesh = mesh
        _, self.group = np.unique(group, return_inverse=True)
        # Neighbouring groups are not independent: confidence intervals resample 48 m squares.
        _, self.cluster = unique_rows(np.floor(world[:, [0, 2]] / (2 * cell)).astype(np.int64))
        self.covered = 0

    def __len__(self):
        return len(self.pos)

    def keep(self, mask):
        for name in ("pos", "world", "col", "mesh"):
            setattr(self, name, getattr(self, name)[mask])
        _, self.group = np.unique(self.group[mask], return_inverse=True)
        _, self.cluster = np.unique(self.cluster[mask], return_inverse=True)

    def jittered(self, samples, radius, lift):
        """(samples * N, 3) ray origins: `samples` points on a small flat ring above each vertex."""
        out = []
        for j in range(samples):
            a = 2 * np.pi * j / samples + 0.35
            r = radius if samples > 1 else 0.0
            out.append(self.pos + np.array([r * np.cos(a), lift, r * np.sin(a)], np.float32))
        return np.concatenate(out)
