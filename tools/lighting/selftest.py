#!/usr/bin/env python3
"""Builds made-up scenes (synth.py), runs the analysis on them and checks that it recovers the truth.

    python3 tools/lighting/selftest.py [--keep DIR] [--verbose] [--only NAME ...]
"""

import argparse
import os
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import numpy as np

import analyse
import synth
import tracer

SCENARIOS = {
    # name: (baked, half baked, header sun)
    "buildings": (("buildings",), (), synth.SUN),
    "buildings+posts, wrong header sun": (("buildings", "posts"), (), (synth.SUN[0] + 25, synth.SUN[1] + 8)),
    "buildings+barriers+trees": (("buildings", "barriers", "trees"), (), synth.SUN),
    "buildings, posts half baked": (("buildings",), ("posts",), synth.SUN),
    "nothing baked": ((), (), synth.SUN),
}

failures = []


def check(ok, what):
    print(("    ok    " if ok else "    FAIL  ") + what)
    if not ok:
        failures.append(what)


def check_ray_caster():
    """The Metal ray caster against brute force."""
    rng = np.random.default_rng(1)
    classes = [(rng.uniform(-20, 20, (300, 1, 3)) + rng.uniform(-3, 3, (300, 3, 3))).astype(np.float32)
               for _ in range(3)]
    origins = rng.uniform(-20, 20, (500, 3)).astype(np.float32)
    dirs = rng.normal(size=(10, 3))
    dirs = (dirs / np.linalg.norm(dirs, axis=1)[:, None]).astype(np.float32)
    with tracer.Tracer() as t:
        t.geometry(classes)
        bits = t.trace(origins, dirs, 0.01, 1e4)
    wrong = 0
    for c, tris in enumerate(classes):
        v0 = tris[:, 0].astype(float)
        e1, e2 = tris[:, 1] - v0, tris[:, 2] - v0
        for j, d in enumerate(dirs.astype(float)):
            p = np.cross(d, e2)
            det = (e1 * p).sum(1)
            s = origins[:, None, :] - v0[None]
            u = (s * p).sum(2) / det
            q = np.cross(s, e1)
            v = (q @ d) / det
            hit = ((u >= 0) & (v >= 0) & (u + v <= 1) & ((q * e2).sum(2) / det > 0.01)).any(1)
            wrong += int((hit != (((bits[j] >> c) & 1) != 0)).sum())
    check(wrong <= 2, f"ray caster agrees with brute force ({wrong} of 15000 differ)")


def run(name, folder, verbose, extra):
    baked, half, header = SCENARIOS[name]
    path = os.path.join(folder, "".join(c if c.isalnum() else "_" for c in name) + ".lx")
    truth = synth.generate(path, baked=baked, half_baked=half, header_sun=header)
    lines = []
    say = print if verbose else lines.append
    r = analyse.analyse(path, analyse.parser().parse_args([path] + extra), say)
    with open(path + ".txt", "w") as f:
        f.write("\n".join(lines))
    print(f"\n== {name}: {truth['triangles']} triangles, {r['receivers']} receivers; "
          f"{lines[-1].strip() if lines else ''}")
    rows = {row["class"]: row for row in r["rows"]}
    for row in sorted(r["rows"], key=lambda x: x["class"]):
        print(f"    {row['class']:<15} naive {row['naive']:+.3f}  turned {row['control']:+.3f}  excess "
              f"{row['excess']:+.3f} [{row['lo']:+.3f},{row['hi']:+.3f}]  ratio {row['ratio']:5.2f}  "
              f"n {row['blocked']:>6}  {row['verdict']}")
    check(sorted(r["baked"]) == truth["baked"], f"baked set {sorted(r['baked'])}, truth {truth['baked']}")
    for cls in synth.CLASS.values():
        if cls in truth["baked"]:
            check(rows[cls]["verdict"] == "BAKED", f"{cls} says BAKED")
        elif cls in truth["partial"]:
            check(rows[cls]["verdict"] == "partial or mixed", f"{cls} (half baked) says partial or mixed")
        elif truth["baked"]:
            check(rows[cls]["verdict"] == "not baked", f"{cls} says not baked")
        else:
            check(rows[cls]["verdict"] != "BAKED", f"{cls} does not say BAKED")
    if truth["baked"]:
        fit = r["fits"][-1]
        off = analyse.separation(fit["best"], truth["sun"])
        check(off <= 2.5 and fit["confident"],
              f"sun fit az {fit['best'][0]:.1f} el {fit['best'][1]:.1f}, truth {truth['sun']}: off {off:.1f} degrees, "
              f"score {fit['score']:.3f}, confident {fit['confident']}")
        for key, label in (("k", "excess"), ("median", "median")):
            got = [c[key] for c in r["ratio"]["channels"]]
            error = max(abs(g - t) for g, t in zip(got, truth["ratio"]))
            check(error <= 0.04, f"shade ratio ({label}) {' '.join('%.3f' % g for g in got)}, truth "
                                 f"{' '.join('%.3f' % t for t in truth['ratio'])}: worst error {error:.3f}")
    else:
        check(not any(f["confident"] for f in r["fits"]),
              "sun fit is not confident (scores " + ", ".join(f"{f['score']:.3f}" for f in r["fits"]) + ")")
    return truth, r


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--keep", help="folder for the made-up exports and full reports")
    p.add_argument("--verbose", action="store_true")
    p.add_argument("--only", nargs="*", choices=list(SCENARIOS))
    a, extra = p.parse_known_args()
    check_ray_caster()
    with tempfile.TemporaryDirectory() as temporary:
        folder = a.keep or temporary
        os.makedirs(folder, exist_ok=True)
        for name in a.only or SCENARIOS:
            truth, r = run(name, folder, a.verbose, extra)
            if name == "buildings":
                edge = r["edges"]["longest"][2]
                check(abs(edge - synth.SPACING * 2 ** 0.5) < 0.02, f"median longest ground edge {edge:.2f} m")
                got = r["duplicates"]["extra_copies"]
                check(got == truth["duplicates"], f"exact duplicates {got}, made {truth['duplicates']}")
                near = r["layers"]["layers"][1]
                check(0.02 < near[1] < 0.08 and near[1] > near[4], f"layers 2-25 cm: {100 * near[1]:.1f}% of ground, "
                      f"{100 * near[4]:.1f}% opaque (made: marks 5 cm up, a coarse block 12 cm down)")
    print(f"\n{'SELFTEST OK' if not failures else f'SELFTEST FAILED: {len(failures)}'}")
    sys.exit(bool(failures))


if __name__ == "__main__":
    main()
