#!/usr/bin/env python3
"""Answers the four questions of FORMAT.md for a lighting export. See README.md.

    python3 -I tools/lighting/analyse.py .local/<folder>/city0_night0_weather0.lx
"""

import argparse
import csv
import os
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # python -I leaves it out

import numpy as np

import ground
import lxio
from scene import Receivers, Scene
from tracer import Tracer

BOOTSTRAPS = 400
MIN_BLOCKED = 200      # informative blocked samples a class needs for a verdict
MIN_SQUARES = 8        # ... spread over this many 48 m squares
MIN_EFFECT = 0.05      # a shadow must darken by this much (log units, about 5%) to count
WEAK_EFFECT = 0.25     # below this the report calls the evidence weak
TURNS = (90.0, 180.0, 270.0)   # the control directions: the sun turned about the vertical


def direction(az, el):
    """Unit vector towards the sun. Azimuth = atan2(x, z) in degrees, elevation above the ground."""
    a, e = np.radians(az), np.radians(el)
    return np.stack([np.cos(e) * np.sin(a), np.sin(e), np.cos(e) * np.cos(a)], -1).astype(np.float32)


def angles(v):
    v = np.asarray(v, float) / np.linalg.norm(v)
    return float(np.degrees(np.arctan2(v[0], v[2])) % 360), float(np.degrees(np.arcsin(v[1])))


def separation(a, b):
    return float(np.degrees(np.arccos(np.clip(np.dot(direction(*a), direction(*b)), -1, 1))))


def turn_difference(a, b):
    return (a - b + 180) % 360 - 180


def trace_lifted(tracer, rec, dirs, samples, opts, flat_bits=0, mask=0xFFFFFFFF):
    """Rays from just above each receiver; against the classes of `flat_bits` (mostly flat ones, whose
    layers lie within centimetres of the ground) they start higher. Returns (len(dirs), samples, N)."""
    out = None
    for lift, part in ((opts.lift, mask & ~flat_bits), (opts.flat_lift, mask & flat_bits)):
        if part & ((1 << tracer.classes) - 1):
            bits = tracer.trace(rec.jittered(samples, opts.jitter, lift), dirs, opts.tmin, opts.far, part)
            out = bits.copy() if out is None else out | bits
    if out is None:
        out = np.zeros((len(dirs), samples * len(rec)), np.uint32)
    return out.reshape(len(dirs), samples, len(rec))


class Within:
    """The slope of y on x inside each group (one mesh in one square), as sums per 48 m square."""

    def __init__(self, rec):
        self.group, self.cluster = rec.group, rec.cluster
        self.groups, self.clusters = int(rec.group.max()) + 1, int(rec.cluster.max()) + 1
        rng = np.random.default_rng(7)
        self.weights = rng.multinomial(self.clusters, np.full(self.clusters, 1 / self.clusters),
                                       BOOTSTRAPS).astype(np.float64)

    def stats(self, y, x, eligible, strata=None):
        """`strata` (0 to 3 a vertex) splits each group further."""
        i = np.nonzero(eligible)[0]
        g, groups = self.group[i], self.groups
        if strata is not None:
            g, groups = g * 4 + strata[i], groups * 4
        x, y, c = x[i], y[i], self.cluster[i]
        n = np.bincount(g, minlength=groups)
        inv = 1 / np.maximum(n, 1)
        dx = x - (np.bincount(g, x, groups) * inv)[g]
        # y holds log colours; a few wild vertices (decals, painted marks) must not steer the result.
        dy = np.clip(y - (np.bincount(g, y, groups) * inv)[g], -1.5, 1.5)
        informative = (np.bincount(g, dx * dx, groups) > 1e-9)[g]
        blocked = informative & (x >= 0.5)
        return {"sxy": np.bincount(c, dx * dy, self.clusters),
                "sxx": np.bincount(c, dx * dx, self.clusters),
                "blocked": int(blocked.sum()), "lit": int((informative & (x < 0.5)).sum()),
                "squares": len(np.unique(c[blocked]))}

    def effect(self, s):
        """(effect, bootstrap effects). Positive = darker where blocked, in log units."""
        total = s["sxx"].sum()
        if total < 3:
            return np.nan, np.full(BOOTSTRAPS, np.nan)
        with np.errstate(invalid="ignore", divide="ignore"):
            return float(-s["sxy"].sum() / total), -(self.weights @ s["sxy"]) / (self.weights @ s["sxx"])


def interval(boot):
    b = boot[np.isfinite(boot)]
    if len(b) < BOOTSTRAPS / 2:
        return (np.nan, np.nan)
    return tuple(np.percentile(b, [2.5, 97.5]))


class Visibility:
    """Per-class blocking for each receiver sample, for the sun (index 0) and the three turned suns."""

    def __init__(self, tracer, rec, sun, opts, flat_bits):
        dirs = direction(np.array([sun[0]] + [sun[0] + t for t in TURNS]), np.full(4, sun[1]))
        self.bits = trace_lifted(tracer, rec, dirs, opts.samples, opts, flat_bits)

    def blocked(self, turn, mask):
        """Share of each vertex's samples that any class of `mask` blocks."""
        return ((self.bits[turn] & np.uint32(mask)) != 0).mean(0)


def bit_mask(classes):
    return sum(1 << c for c in set(classes))


class Classifier:
    def __init__(self, scene, rec, within, vis, y):
        self.scene, self.rec, self.within, self.vis, self.y = scene, rec, within, vis, y
        self.count = len(scene.class_names)

    def excess(self, y, mask, eligible):
        """Darkening behind `mask` for the sun, less the same for the turned suns.

        The turned suns are the control: occlusion painted round objects, dirt by walls or any other
        darkening that goes with nearness, not with the sun's direction, appears for them too. The
        comparison is made the same way for all four directions: blocked against not blocked for
        this one, between vertices that `mask` blocks from equally many of the other three. So with
        no direction in the colours the four are interchangeable, and the excess is nothing."""
        w = self.within
        f = [self.vis.blocked(turn, mask) for turn in range(4)]
        hits = np.sum([v > 0 for v in f], axis=0)
        found = [w.stats(y, f[turn], eligible, hits - (f[turn] > 0)) for turn in range(4)]
        true = found[0]
        e, boot = w.effect(true)
        controls, boots = [], []
        for s in found[1:]:
            value, b = w.effect(s)
            if np.isfinite(value) and s["sxx"].sum() >= 10:
                controls.append(value)
                boots.append(b)
        control = float(np.mean(controls)) if controls else 0.0
        control_boot = np.mean(boots, axis=0) if boots else 0.0
        return {"effect": e, "control": control, "excess": e - control, "boot": boot - control_boot,
                "stats": true, "controls": len(controls)}

    def naive(self, y, mask):
        """All vertices, no control: what a plain comparison would say."""
        return self.within.effect(self.within.stats(y, self.vis.blocked(0, mask), np.ones(len(self.rec), bool)))[0]

    def without(self, others):
        return self.vis.blocked(0, bit_mask(others)) == 0

    def evaluate(self, c, baked, reference=None):
        others = [b for b in baked if b != c]
        r = self.excess(self.y, 1 << c, self.without(others))
        r["lo"], r["hi"] = interval(r["boot"])
        if reference is not None:
            if reference == c:
                r["ratio"], r["ratio_lo"], r["ratio_hi"] = 1.0, 1.0, 1.0
            else:
                ref = self.excess(self.y, 1 << reference, self.without([b for b in baked if b != reference]))
                with np.errstate(invalid="ignore", divide="ignore"):
                    ratios = r["boot"] / ref["boot"]
                r["ratio"] = r["excess"] / ref["excess"] if ref["excess"] > 0 else np.nan
                r["ratio_lo"], r["ratio_hi"] = interval(ratios)
        return r

    def passes(self, r):
        s = r["stats"]
        if s["blocked"] < MIN_BLOCKED or s["squares"] < MIN_SQUARES or not np.isfinite(r["excess"]):
            return False
        sd = np.nanstd(r["boot"])
        return r["excess"] >= MIN_EFFECT and sd > 0 and r["excess"] / sd >= 4

    def baked_set(self):
        """Greedy: take the class that explains most, judge the rest only where the taken ones do not
        shade, repeat. Then drop any member that no longer holds up beside the others."""
        baked, seen = [], set()
        for _ in range(4 * self.count):
            reference = self.reference(baked)
            best, best_score = None, 0.0
            for c in range(self.count):
                if c in baked:
                    continue
                r = self.evaluate(c, baked, reference)
                if not self.passes(r) or (reference is not None and not r["ratio"] >= 0.6):
                    continue
                score = r["excess"] ** 2 * r["stats"]["sxx"].sum()
                if score > best_score:
                    best, best_score = c, score
            changed = best is not None and frozenset(baked + [best]) not in seen
            if changed:
                baked.append(best)
                seen.add(frozenset(baked))
            if len(baked) > 1:
                reference = self.reference(baked)
                for c in list(baked):
                    if c == reference:
                        continue
                    r = self.evaluate(c, baked, reference)
                    if not self.passes(r) or not r["ratio"] >= 0.5:
                        baked.remove(c)
                        changed = True
                        break
            if not changed:
                break
        return baked

    def reference(self, baked):
        """The member of the baked set that explains most."""
        best, score = None, -1.0
        for c in baked:
            r = self.evaluate(c, baked)
            value = max(r["excess"], 0) ** 2 * r["stats"]["sxx"].sum()
            if value > score:
                best, score = c, value
        return best

    def table(self, baked):
        reference = self.reference(baked)
        rows = []
        everything = list(range(self.count))
        for c in range(self.count):
            r = self.evaluate(c, baked, reference)
            strict = self.excess(self.y, 1 << c, self.without([o for o in everything if o != c]))
            s = r["stats"]
            x = self.vis.blocked(0, 1 << c)
            others = self.vis.blocked(0, bit_mask(baked) & ~(1 << c)) > 0
            overlap = float((others & (x > 0)).sum() / max((x > 0).sum(), 1))
            row = {"class": self.scene.class_names[c], "index": c,
                   "triangles": int((self.scene.cls == c).sum()), "shaded": int((x >= 0.5).sum()),
                   "overlap": overlap, "naive": self.naive(self.y, 1 << c),
                   "blocked": s["blocked"], "lit": s["lit"], "squares": s["squares"],
                   "effect": r["effect"], "control": r["control"], "excess": r["excess"],
                   "lo": r["lo"], "hi": r["hi"], "strict": strict["excess"],
                   "strict_blocked": strict["stats"]["blocked"],
                   "ratio": r.get("ratio", np.nan), "ratio_lo": r.get("ratio_lo", np.nan),
                   "ratio_hi": r.get("ratio_hi", np.nan), "in_set": c in baked}
            # Mixed baking: in how many squares, each judged alone, does the shadow show?
            enough = s["sxx"] >= 1.0
            yard = self.evaluate(reference, baked)["excess"] if reference is not None else np.nan
            row["local_squares"] = int(enough.sum())
            row["local_share"] = float(((-s["sxy"][enough] / s["sxx"][enough]) > 0.5 * yard).mean()) \
                if enough.any() and np.isfinite(yard) else np.nan
            row["verdict"] = verdict(row, reference)
            rows.append(row)
        return rows, reference


def verdict(r, reference):
    if r["blocked"] < MIN_BLOCKED or r["squares"] < MIN_SQUARES or not np.isfinite(r["excess"]):
        return "too few samples"
    if reference is None:
        return "no shadow found" if r["hi"] < MIN_EFFECT else "uncertain"
    if r["ratio"] >= 0.65 and r["ratio_lo"] >= 0.4 and r["lo"] > 0 and r["excess"] >= MIN_EFFECT:
        return "BAKED"
    if r["ratio"] <= 0.3 and r["ratio_hi"] <= 0.5:
        return "not baked"
    if not (r["ratio_hi"] - r["ratio_lo"]) / 2 <= 0.3:
        return "uncertain"
    return "partial or mixed"


# ---- question 2: the sun the bake used ----------------------------------------------------------

class SunScorer:
    """Within-group correlation between "blocked towards (az, el)" and darker colour."""

    def __init__(self, rec, y):
        self.group = rec.group
        self.groups, self.clusters = int(rec.group.max()) + 1, int(rec.cluster.max()) + 1
        self.cluster = rec.cluster
        self.n = np.maximum(np.bincount(rec.group, minlength=self.groups), 1)
        mean = np.bincount(rec.group, y, self.groups) / self.n
        self.dy = np.clip(y - mean[rec.group], -1.5, 1.5)
        self.dy -= (np.bincount(rec.group, self.dy, self.groups) / self.n)[rec.group]
        self.group_cluster = np.zeros(self.groups, np.int64)
        self.group_cluster[rec.group] = rec.cluster
        self.syy = np.bincount(rec.cluster, self.dy ** 2, self.clusters)

    def sums(self, x):
        sxy = np.bincount(self.cluster, x * self.dy, self.clusters)
        gx = np.bincount(self.group, x, self.groups)
        gxx = np.bincount(self.group, x * x, self.groups)
        sxx = np.bincount(self.group_cluster, gxx - gx * gx / self.n, self.clusters)
        return sxy, sxx

    def evaluate(self, tracer, rec, pairs, samples, opts, keep=False):
        """Correlation for each (az, el) of `pairs`; with keep=True also the per-square sums."""
        scores = np.zeros(len(pairs))
        store = (np.zeros((len(pairs), self.clusters)), np.zeros((len(pairs), self.clusters))) if keep else None
        batch = max(1, 6_000_000 // (samples * len(rec)))
        total = self.syy.sum()
        for first in range(0, len(pairs), batch):
            part = pairs[first:first + batch]
            # The fitter holds two classes: 0 the upright casters, 1 the mostly flat ones.
            bits = trace_lifted(tracer, rec, direction(part[:, 0], part[:, 1]), samples, opts, flat_bits=2)
            for k in range(len(part)):
                x = (bits[k] != 0).mean(0)
                sxy, sxx = self.sums(x)
                vx = sxx.sum()
                scores[first + k] = -sxy.sum() / np.sqrt(vx * total) if vx > 3 else 0.0
                if keep:
                    store[0][first + k], store[1][first + k] = sxy, sxx
        return scores, store


def with_turns(pairs):
    return np.concatenate([pairs + np.array([t, 0.0]) for t in (0.0,) + TURNS])


def fit_sun(tracer, rec, y, header_angles, opts):
    """Grid search, then 1 degree steps round the best, then a bootstrap over squares.

    The score of a direction is its correlation less the mean for the same direction turned by 90,
    180 and 270 degrees, so darkening that has no direction scores nothing."""
    scorer = SunScorer(rec, y)
    az = np.arange(0, 360, 6.0)
    el = np.arange(6, 85, 6.0)
    pairs = np.array([(a, e) for e in el for a in az])
    raw, _ = scorer.evaluate(tracer, rec, pairs, 1, opts)
    raw = raw.reshape(len(el), len(az))
    quarter = len(az) // 4
    score = raw - sum(np.roll(raw, -quarter * k, 1) for k in (1, 2, 3)) / 3
    at = np.unravel_index(np.argmax(score), score.shape)
    best = (az[at[1]], el[at[0]])
    away = np.array([[separation(best, (a, e)) > 25 for a in az] for e in el])
    second_at = np.unravel_index(np.argmax(np.where(away, score, -np.inf)), score.shape)
    result = {"coarse": (az, el, score), "coarse_best": best,
              "second": (az[second_at[1]], el[second_at[0]]),
              "second_share": float(score[second_at] / score[at]) if score[at] > 0 else 1.0}

    centre = best
    for attempt in range(3):
        da, de = np.arange(-9, 10.0), np.arange(-9, 10.0)
        els = np.unique(np.clip(centre[1] + de, 1, 89))
        # Near the zenith a degree of azimuth is a small angle: the azimuth step grows with it.
        stretch = min(4.0, 1 / max(np.cos(np.radians(centre[1])), 0.25))
        azs = centre[0] + da * stretch
        fine = np.array([(a, e) for e in els for a in azs])
        values, store = scorer.evaluate(tracer, rec, with_turns(fine), 3, opts, keep=True)
        n = len(fine)
        excess = values[:n] - (values[n:2 * n] + values[2 * n:3 * n] + values[3 * n:]) / 3
        top = int(np.argmax(excess))
        row, column = divmod(top, len(azs))
        edge = column in (0, len(azs) - 1) or (row == 0 and els[0] > 1) or (row == len(els) - 1 and els[-1] < 89)
        centre = (float(fine[top, 0]), float(fine[top, 1]))
        if not edge:
            break
    best = (centre[0] % 360, centre[1])

    rng = np.random.default_rng(11)
    weights = rng.multinomial(scorer.clusters, np.full(scorer.clusters, 1 / scorer.clusters), 300).astype(float)
    syy = weights @ scorer.syy
    sxy, sxx = weights @ store[0].T, weights @ store[1].T
    with np.errstate(invalid="ignore", divide="ignore"):
        boot = np.where(sxx > 3, -sxy / np.sqrt(sxx * syy[:, None]), 0.0)
    boot = boot[:, :n] - (boot[:, n:2 * n] + boot[:, 2 * n:3 * n] + boot[:, 3 * n:]) / 3
    winners = fine[np.argmax(boot, axis=1)]
    az_off = np.percentile(turn_difference(winners[:, 0], best[0]), [2.5, 97.5])
    el_range = np.percentile(winners[:, 1], [2.5, 97.5])
    spread = np.percentile([separation(best, w) for w in winners], 95)

    coarse = result["coarse"][2]
    mad = 1.4826 * np.median(np.abs(coarse - np.median(coarse)))
    result.update(best=best, score=float(excess[top]), edge=edge,
                  az_interval=(best[0] + az_off[0], best[0] + az_off[1]), el_interval=tuple(el_range),
                  spread=float(spread), z=float((excess[top] - np.median(coarse)) / max(mad, 1e-9)))
    if header_angles is not None:
        h = np.array([header_angles])
        v, _ = scorer.evaluate(tracer, rec, with_turns(h), 3, opts)
        result["header_score"] = float(v[0] - v[1:].mean())
    result["confident"] = bool(result["score"] >= 0.05 and result["second_share"] < 0.8
                               and result["spread"] <= 8 and not edge)
    return result


# ---- question 3: the shade ratio ----------------------------------------------------------------

def shade_ratio(cl, baked):
    rec, w = cl.rec, cl.within
    mask = bit_mask(baked)
    x = cl.vis.blocked(0, mask)
    clipped = (rec.col >= 0.999).any(1)
    pure = ((x == 0) | (x == 1)) & ~clipped
    out = {"clipped": float(clipped.mean()), "channels": [], "programs": []}
    logs = np.log(np.maximum(rec.col, 1 / 255))
    program = np.array([r.handle for r in cl.scene.records], np.int64)[rec.mesh]
    for c in range(3):
        r = cl.excess(logs[:, c], mask, pure)
        lo, hi = interval(r["boot"])
        out["channels"].append({"k": float(np.exp(-r["excess"])), "lo": float(np.exp(-hi)),
                                "hi": float(np.exp(-lo)), "raw": float(np.exp(-r["effect"])),
                                "median": median_ratio(rec.group, logs[:, c], x, pure),
                                "blocked": r["stats"]["blocked"], "lit": r["stats"]["lit"]})
    values, counts = np.unique(program[pure & (x == 1)], return_counts=True)
    for value in values[np.argsort(-counts)][:8]:
        only = pure & (program == value)
        ks, n = [], 0
        for c in range(3):
            r = cl.excess(logs[:, c], mask, only)
            ks.append(float(np.exp(-r["excess"])))
            n = r["stats"]["blocked"]
        if n >= MIN_BLOCKED:
            out["programs"].append((f"{value:08X}", ks, n))
    return out


def median_ratio(group, y, x, eligible):
    """The middle, over groups, of median(shaded) / median(lit): sturdier against odd vertices."""
    i = np.nonzero(eligible)[0]
    shaded = (x[i] == 1)
    order = np.lexsort((y[i], shaded, group[i]))
    g, s, v = group[i][order], shaded[order], y[i][order]
    key = g * 2 + s
    keys, start, count = np.unique(key, return_index=True, return_counts=True)
    medians = (v[start + (count - 1) // 2] + v[start + count // 2]) / 2
    pairs = np.nonzero((keys[:-1] % 2 == 0) & (keys[1:] == keys[:-1] + 1))[0]
    pairs = pairs[(count[pairs] >= 3) & (count[pairs + 1] >= 3)]
    if not len(pairs):
        return np.nan
    difference = medians[pairs + 1] - medians[pairs]
    weight = count[pairs] * count[pairs + 1] / (count[pairs] + count[pairs + 1])
    return float(np.exp(ground.weighted_percentiles(difference, weight, [50])[0]))


# ---- the report ---------------------------------------------------------------------------------

def num(v, width=6, places=3, sign=False):
    if not np.isfinite(v):
        return "-".rjust(width)
    return f"{v:{'+' if sign else ''}{width}.{places}f}"


def print_classes(rows, reference, names, baked, say):
    say("  Effects are darkening in log colour (0.10 is about 10% darker) between vertices of one mesh in one")
    say("  24 m square. naive: all vertices, no control. excl: only where the OTHER baked classes do not shade,")
    say("  between vertices the class blocks from equally many of the sun turned 90, 180 and 270 degrees.")
    say("  turned: the same for the sun turned 90/180/270 degrees (nearness without direction). excess = excl - turned.")
    say("  ratio = excess / the reference's excess. strict: excess where NO other class at all shades.")
    say(f"  baked set: {', '.join(names[c] for c in baked) or '(none)'}"
        + (f"; reference: {names[reference]}" if reference is not None else ""))
    say("")
    say(f"  {'class':<26}{'tris':>9}{'shaded':>8}{'in set%':>8}{'naive':>7}{'excl':>7}{'turned':>7}"
        f"{'excess [95% interval]':>25}{'ratio [95%]':>21}{'strict(n)':>15}{'n blk/lit':>16}{'sq':>5}"
        f"{'local':>7}  verdict")
    for r in sorted(rows, key=lambda r: (-r["in_set"], -r["shaded"])):
        say(f"  {r['class']:<26}{r['triangles']:>9}{r['shaded']:>8}{100 * r['overlap']:>7.0f}%"
            f"{num(r['naive'], 7)}{num(r['effect'], 7)}{num(r['control'] if np.isfinite(r['effect']) else np.nan, 7)}"
            f"{num(r['excess'], 8)} [{num(r['lo'])},{num(r['hi'])}]"
            f"{num(r['ratio'], 6, 2)} [{num(r['ratio_lo'], 5, 2)},{num(r['ratio_hi'], 5, 2)}]"
            f"{num(r['strict'], 8)}{'(%d)' % r['strict_blocked']:>8}"
            f"{'%d/%d' % (r['blocked'], r['lit']):>16}{r['squares']:>5}"
            f"{'-' if not np.isfinite(r['local_share']) else '%.0f%%' % (100 * r['local_share']):>7}"
            f"  {r['verdict']}")
    say("  'in set%': how much of this class's shadow the other baked classes also cast (overlap).")
    say("  'local': share of 48 m squares which, alone, show more than half the reference's darkening. A BAKED")
    say("  class with a low share beside the reference's, or 'partial', can mean only part of it is baked.")


def flat_classes(scene):
    """Classes with most of their area ground-like (terrain, decals, overlays)."""
    out = []
    for c in range(len(scene.class_names)):
        m = scene.cls == c
        area = scene.double_area[m]
        if area.sum() > 0 and area[scene.ny[m] >= 0.9].sum() > 0.7 * area.sum():
            out.append(c)
    return out


def analyse(path, opts, say=print):
    started = time.time()
    scene = Scene(path, opts.unit)
    h, st = scene.header, scene.stats
    travel = np.array(h.sun_travel)
    header_sun = angles(-travel) if np.linalg.norm(travel) > 0.5 else None
    say(f"== {os.path.basename(path)}: city {h.city}, night {h.night}, weather {h.weather} ==")
    say(f"  sun words: colour 0x{h.sun_colour:08X}, ambient 0x{h.ambient:08X} (ambient's format not verified)")
    say(f"  {st['records']} records, {st['triangles_in_file']} triangles; {st['degenerate']} degenerate dropped; "
        f"used {len(scene.pos)}")
    if scene.note:
        say(f"  note: {scene.note}")
    say(f"  left out: car {st['car_triangles']}, moving meshes {st['moving_triangles']} ({st['moving_meshes']} meshes), "
        f"repeat records {st['repeat_records']}")
    if st["capped_meshes"]:
        say(f"  WARNING: {st['capped_meshes']} standing meshes reached the writer's 32-transform limit: further places "
            f"of theirs are missing from the casters")
    if st["no_world"]:
        total = sum(st["no_world"].values())
        top = sorted(st["no_world"].items(), key=lambda kv: -kv[1])[:8]
        say(f"  WARNING: {total} triangles have no known world transform and cast nothing here: "
            + ", ".join(f"{k} {v}" for k, v in top))
    extent = np.ptp(scene.pos.reshape(-1, 3), axis=0)
    say(f"  extent {extent[0]:.0f} x {extent[1]:.0f} x {extent[2]:.0f} (x, y up, z)")

    rec = Receivers(scene, opts.cell, opts.max_receivers)
    results = {"scene": scene, "header_sun": header_sun}
    with Tracer() as tracer, Tracer() as fitter:
        tracer.geometry(scene.class_triangles())
        flat = flat_classes(scene)
        flat_bits = bit_mask(flat)
        large = scene.class_index("city_large")
        if large is not None and not opts.keep_covered:
            # Ground inside a building's footprint is never seen: its colour says nothing.
            up = tracer.trace(rec.jittered(1, 0, opts.flat_lift), [(0, 1, 0)], opts.tmin, opts.far, 1 << large)[0]
            covered = int((up != 0).sum())
            if covered < 0.8 * len(rec):
                rec.keep(up == 0)
                rec.covered = covered
        if flat:
            say(f"  mostly flat caster classes (rays start {opts.flat_lift} m up for them, {opts.lift} m for others): "
                + ", ".join(scene.class_names[c] for c in flat))
        say(f"  receivers: {len(rec)} ground vertices of {rec.total} (limit {opts.max_receivers}); "
            f"{rec.black} black and {rec.covered} under large city geometry left out; "
            f"{rec.group.max() + 1} mesh-squares in {rec.cluster.max() + 1} 48 m squares")
        luminance = rec.col.mean(1)
        y = np.log(np.maximum(luminance, 1 / 255))
        within = Within(rec)

        fit_rec = rec
        if len(rec) > opts.fit_receivers:
            groups = np.random.default_rng(3).permutation(rec.group.max() + 1)
            sizes = np.bincount(rec.group)[groups]
            chosen = np.zeros(len(groups), bool)
            chosen[groups[np.cumsum(sizes) <= opts.fit_receivers]] = True
            fit_rec = shallow_copy(rec)
            fit_rec.keep(chosen[rec.group])
        fit_y = np.log(np.maximum(fit_rec.col.mean(1), 1 / 255))

        def fit_with(classes):
            fitter.geometry([scene.pos[np.isin(scene.cls, [c for c in classes if (c in flat) == high])]
                             for high in (False, True)])
            f = fit_sun(fitter, fit_rec, fit_y, header_sun, opts)
            f["casters"] = [scene.class_names[c] for c in classes]
            return f

        fits = []
        forced = tuple(opts.sun) if opts.sun else None
        if not opts.no_fit:
            if large is not None:
                fits.append(fit_with([large]))
            if not fits or not fits[-1]["confident"]:
                # Maybe large geometry is not what is baked: try with everything solid.
                solid = [c for c, n in enumerate(scene.class_names)
                         if n.startswith(("city_", "prog_")) or n == "input"]
                fits.append(fit_with(solid))

        def choose():
            good = [f for f in fits if f["confident"]]
            if forced:
                return forced, "--sun"
            if good:
                return good[-1]["best"], "the fit"
            if header_sun is None:
                if not fits:
                    raise ValueError("no sun in the header: give --sun az el")
                return fits[-1]["best"], "the fit (NOT confident; the header has no sun)"
            return header_sun, "the header (no confident fit)"

        def classify(sun):
            cl = Classifier(scene, rec, within, Visibility(tracer, rec, sun, opts, flat_bits), y)
            return cl, cl.baked_set()

        sun, source = choose()
        cl, baked = classify(sun)
        # Fit again with the casters found to be baked, and classify again if the sun moved.
        names = [scene.class_names[c] for c in baked]
        if fits and baked and sorted(names) != sorted(fits[-1]["casters"]):
            fits.append(fit_with(sorted(baked)))
            new, new_source = choose()
            if separation(new, sun) > 1.0:
                sun, source = new, new_source
                cl, baked = classify(sun)
            else:
                source = new_source
        rows, reference = cl.table(baked)

        say("")
        say("-- 1. Which casters does the baked vertex colour already hold? --")
        say(f"  sun used: azimuth {sun[0]:.1f}, elevation {sun[1]:.1f} (from {source})")
        print_classes(rows, reference, scene.class_names, baked, say)
        for label, test in (("baked", lambda v: v == "BAKED"), ("not baked", lambda v: v == "not baked"),
                            ("unsettled", lambda v: v not in ("BAKED", "not baked"))):
            say(f"  {label + ':':<11}" + (", ".join(
                r["class"] + (f" ({r['verdict']})" if label == "unsettled" else "")
                for r in rows if test(r["verdict"])) or "-"))
        weak = []
        if reference is not None:
            strength = next(r["excess"] for r in rows if r["index"] == reference)
            if strength < WEAK_EFFECT:
                weak.append(f"the reference darkens by only {strength:.3f} (a clear bake gives several times more)")
        if baked and not (forced or any(f["confident"] for f in fits)):
            weak.append("the sun fit is not confident")
        if weak:
            say(f"  WARNING, weak evidence: {'; '.join(weak)}. Treat every verdict above as provisional.")
        if any(r["class"].endswith("alpha") for r in rows):
            say("  Alpha-tested classes are traced as solid (no UVs in the export): their shadows are too large, which")
            say("  lowers their effect even if baked. Judge them with that in mind.")

        header_rows = None
        if header_sun is not None and separation(header_sun, sun) > 3:
            other, other_baked = classify(header_sun)
            header_rows, header_reference = other.table(other_baked)
            say("")
            say(f"  The same with the HEADER's sun (azimuth {header_sun[0]:.1f}, elevation {header_sun[1]:.1f}), "
                f"{separation(header_sun, sun):.1f} degrees away:")
            print_classes(header_rows, header_reference, scene.class_names, other_baked, say)

        say("")
        say("-- 2. The sun direction the bake was made with --")
        say("  Azimuth = atan2(x, z) of the direction TOWARDS the sun, degrees; elevation above the ground.")
        if header_sun is None:
            say("  header: no usable sun vector")
        else:
            say(f"  header: azimuth {header_sun[0]:.1f}, elevation {header_sun[1]:.1f}"
                + ("  (WARNING: travel y is not negative)" if travel[1] >= 0 else ""))
        for f in fits:
            say(f"  fit with {', '.join(f['casters'])} ({len(fit_rec)} receivers):")
            say(f"    best azimuth {f['best'][0]:.1f} [95%: {f['az_interval'][0]:.1f} to {f['az_interval'][1]:.1f}], "
                f"elevation {f['best'][1]:.1f} [{f['el_interval'][0]:.1f} to {f['el_interval'][1]:.1f}]; "
                f"95% of resamples within {f['spread']:.1f} degrees")
            line = f"    score {f['score']:.3f} (correlation less turned control), {f['z']:.1f} spreads above the grid's middle"
            if "header_score" in f:
                line += f"; header scores {f['header_score']:.3f}; fit and header differ by " \
                        f"{separation(f['best'], header_sun):.1f} degrees"
            say(line)
            say(f"    next best direction over 25 degrees away: az {f['second'][0]:.0f} el {f['second'][1]:.0f} at "
                f"{100 * f['second_share']:.0f}% of the best  ->  {'confident' if f['confident'] else 'NOT confident'}"
                + (" (best on the search edge)" if f["edge"] else ""))
        if fits:
            say("  The intervals cover sampling noise only. Coarse vertex spacing, soft or hand-painted bake edges and")
            say("  missing casters can shift the fit by more than they show.")

        say("")
        say("-- 3. Shade ratio k = shaded colour / lit colour, per channel --")
        ratio = None
        if not baked:
            say("  no baked class found: no ratio")
        else:
            ratio = shade_ratio(cl, baked)
            say(f"  shaded = behind {', '.join(scene.class_names[c] for c in baked)}; only vertices wholly in or out; "
                f"{100 * ratio['clipped']:.1f}% with a channel at full left out")
            for name, c in zip("rgb", ratio["channels"]):
                say(f"    {name}: k = {c['k']:.3f} [95%: {c['lo']:.3f} to {c['hi']:.3f}]   "
                    f"without the turned control {c['raw']:.3f}; median of per-square medians {num(c['median'], 5)}; "
                    f"n shaded {c['blocked']}, lit {c['lit']}")
            for name, ks, n in ratio["programs"]:
                say(f"    ground program {name}: k = {ks[0]:.3f} {ks[1]:.3f} {ks[2]:.3f} (n shaded {n})")
            say("  Shade-edge vertices and any error in the sun direction pull k towards 1.")
            gap = max(abs(c["k"] - c["median"]) for c in ratio["channels"])
            if not gap <= 0.06:
                say(f"  WARNING: the two estimates of k differ by up to {gap:.2f}: the darkening is patchy (a few squares or")
                say("  a few vertices carry it), or not a plain shadow ratio. Do not use this k yet.")

        say("")
        say("-- 4. Ground triangles, layers and duplicates --")
        e = ground.edges(scene)
        say(f"  ground = upward-facing opaque city triangles: {e['triangles']}, area {e['area']:.0f}")
        say("  percentile          " + "".join(f"{q:>8}" for q in e["q"]))
        for label, key in (("all edges", "edge"), ("longest edge", "longest"), ("longest, by area", "longest_by_area")):
            say(f"  {label:<20}" + "".join(f"{v:8.2f}" for v in e[key]))
        say("  share of ground area on triangles with longest edge <= "
            + ", ".join(f"{s:g} m: {100 * v:.0f}%" for s, v in e["area_within"]))
        say(f"  {'program':<10}{'triangles':>10}{'area':>12}{'median longest':>16}{'by area':>9}{'area <=4 m':>12}")
        for p in e["programs"][:10]:
            say(f"  {p[0]:<10}{p[1]:>10}{p[2]:>12.0f}{p[3]:>16.2f}{p[4]:>9.2f}{100 * p[5]:>11.0f}%")
        lay = ground.layers(scene)
        if lay:
            say(f"  layers: at {lay['samples']} points on opaque ground, share with another ground-like city surface:")
            say(f"    {'height apart':<22}{'any':>8}{'other mesh':>12}{'other texture':>15}{'opaque':>9}")
            for name, *v in lay["layers"]:
                say(f"    {name:<22}" + f"{100 * v[0]:>7.1f}%{100 * v[1]:>11.1f}%{100 * v[2]:>14.1f}%{100 * v[3]:>8.1f}%")
            say("    (opaque coplanar or near layers of the SAME texture from another mesh suggest level-of-detail copies;")
            say("    a different texture suggests road markings or decals. Exact repeats are counted below instead.)")
            if lay["skipped_huge"]:
                say(f"    {lay['skipped_huge']} very large triangles were left out of this test")
        d = ground.duplicates(scene)
        say(f"  exact duplicates among {d['city_triangles']} city triangles (to 1 cm): {d['extra_copies']} extra copies "
            f"of {d['shapes_repeated']} triangles; {d['other_mesh']} from another mesh or record, "
            f"{d['other_colour']} with other colours")
        say("  Walls' level-of-detail copies that differ in shape are not detected.")
        say("")
        say(f"  {(tracer.rays + fitter.rays) / 1e6:.0f} M rays, {time.time() - started:.1f} s")

    results.update(rows=rows, reference=reference, baked=[scene.class_names[c] for c in baked], sun=sun,
                   fits=fits, ratio=ratio, edges=e, layers=lay, duplicates=d, receivers=len(rec),
                   header_rows=header_rows)
    if opts.csv:
        write_csv(opts.csv, path, results)
        say(f"  CSV in {opts.csv}")
    return results


def shallow_copy(rec):
    copy = Receivers.__new__(Receivers)
    copy.__dict__.update(rec.__dict__)
    return copy


def write_csv(folder, path, results):
    os.makedirs(folder, exist_ok=True)
    stem = os.path.splitext(os.path.basename(path))[0]

    def out(name, header, rows):
        with open(os.path.join(folder, f"{stem}_{name}.csv"), "w", newline="") as f:
            w = csv.writer(f)
            w.writerow(header)
            w.writerows(rows)

    keys = [k for k in results["rows"][0] if k != "index"]
    out("classes", keys, [[r[k] for k in keys] for r in results["rows"]])
    if results["fits"]:
        az, el, score = results["fits"][-1]["coarse"]
        out("sun_grid", ["azimuth", "elevation", "score"],
            [[a, e, score[j, i]] for j, e in enumerate(el) for i, a in enumerate(az)])
    if results["ratio"]:
        out("ratio", ["channel"] + list(results["ratio"]["channels"][0]),
            [[i] + list(c.values()) for i, c in enumerate(results["ratio"]["channels"])])
    out("ground_programs", ["program", "triangles", "area", "median_longest", "area_median_longest",
                            "area_share_within_4m"], results["edges"]["programs"])


def parser():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("files", nargs="+", help="*.lx exports, analysed one by one")
    p.add_argument("--csv", metavar="DIR", help="also write tables as CSV (inside .local/ for real exports)")
    p.add_argument("--sun", nargs=2, type=float, metavar=("AZ", "EL"), help="classify with this sun")
    p.add_argument("--no-fit", action="store_true", help="skip the sun fit")
    p.add_argument("--unit", type=float, default=1.0, help="metres per world unit (default 1)")
    p.add_argument("--cell", type=float, default=24.0, help="size of the squares compared within, m")
    p.add_argument("--max-receivers", type=int, default=600000)
    p.add_argument("--fit-receivers", type=int, default=100000)
    p.add_argument("--samples", type=int, default=3, help="sun samples a vertex for questions 1 and 3")
    p.add_argument("--jitter", type=float, default=0.15, help="radius of those samples, m")
    p.add_argument("--lift", type=float, default=0.05, help="ray start above the vertex, m")
    p.add_argument("--flat-lift", type=float, default=0.3,
                   help="the same against mostly flat classes, to skip ground layers, m")
    p.add_argument("--tmin", type=float, default=0.02)
    p.add_argument("--far", type=float, default=2000.0, help="longest sun ray, m")
    p.add_argument("--keep-covered", action="store_true", help="keep ground under large city geometry")
    return p


def main():
    opts = parser().parse_args()
    if opts.csv:
        private = lambda p: ".local" in os.path.realpath(p).split(os.sep)
        if any(private(f) for f in opts.files) and not private(opts.csv):
            sys.exit("the export is under .local/: --csv must be under .local/ too")
    for path in opts.files:
        analyse(path, opts)


if __name__ == "__main__":
    main()
