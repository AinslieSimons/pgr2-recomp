# Optimisations: what was suggested, what is done

Mac port (Metal, Apple silicon). The tracker for the performance work of 2026-11-20 and 2026-11-21.

- **Reports with the reasoning** (main checkout, `pgr2-recomp/.local/research/`):
  - `perf-analysis.md` (GPU and memory)
  - `cpu-architecture.md` (CPU, Apple only)
  - `rt-reflections-optimisation.md`
  - `street-shadow-perf-plan.md`
  - `frame-pacing.md`
- **Measurements:** PROGRESS.md, 2026-11-20 and 2026-11-21.
- **Test runs:** the five muted demos, render scale 1.667, MSAA 4x, traced reflections on, race_fps 60, perf recorder on,
  A/B pairs interleaved.

Status: ✅ done · ◐ partly · ⬜ not done · ❌ tried and dropped. "Gain" is measured where it says so, otherwise estimated.

## Known issues since the first wave

Seen in play after the first wave of optimisations (2026-11-20). Not yet looked into:

1. **Flickering of a few elements.** A small number of things flicker, as if their texture or polygon order (depth sorting)
   were wrong.
2. **Strange texture behaviour on the CPU (AI) cars.**

Likely causes, each with its switch, to bisect by playing with one switched off at a time:

| Change | Switch off | Could cause | Why |
|---|---|---|---|
| Car reflection cube budget | `PGR2_CAR_CUBE_BUDGET=0`, or F1 "Cars' reflections rest when slow" off | 2 | While frames run slow, other cars' cubes are redrawn one frame in 4, farthest first. Their reflections lag or jump |
| rt-optimise: other cars' depth from their vertices | No switch: `car_reflections.cpp:380` sets `raster_w` for every traced car draw | 1 and 2 | The depth between vertices is slightly farther than the pixel's own. Decals, lights or glass on a car drawn with per-pixel depth may then fight it and flicker |
| rt-optimise: traced draws drawn three times (cube, gate, then the ray at depth EQUAL) | `XBE_TRACE_GATE=0` | 1 and 2 | A pixel failing the EQUAL test keeps the cube colour; a gate mismatch shows as speckle on car paint |
| rt-optimise: draws with no car in reach drawn untraced | `XBE_TRACE_DRAWCULL=0` | 2 | A car switching between traced and untraced as others come and go changes its reflection |
| Repeated encoder state skipped (stencil ref, blend colour, cull, winding, fill, depth bias) | `XBE_NO_STATESKIP=1` | 1 | A missed reset leaves one draw with the last one's depth bias or cull: z-fighting flicker on decals and shadows |
| State compare by marks | `XBE_STATE_MARKS=0` | 1 | A write not marked leaves a stale render state. `XBE_CHECK_STATE=1` matched the baseline on the demos, but not every scene was played |
| Depth from vertices in the reflections | `PGR2_RASTER_W=0` | 1, in reflections only | The same chord error as above, in the cube, car cubes and water |
| Deferred clears | `XBE_NO_DEFER_CLEAR=1` | 1 | A clear taken by the wrong pass. Would show as whole-target garbage rather than a few elements: unlikely |

Suggested order: `XBE_NO_STATESKIP=1` and `PGR2_CAR_CUBE_BUDGET=0` first (cheap, the likeliest for each symptom), then the
rt-optimise switches. A traced reflections off run (`PGR2_TRACED_REFLECTIONS=0`) says at once whether the car textures are
the ray tracing's.

## GPU and memory (perf-analysis.md)

| # | Optimisation | Status | Gain | Where / commit |
|---|---|---|---|---|
| 1 | Merge `rt-optimise` (cheaper ray traced reflections: depth from vertices, draw cull, gate) | ✅ | −3 ms GPU on its own branch (traced on); not re-measured on main | aaf16fc, SDK 59bfc7c |
| 2 | Depth from vertices for the W-buffered scene, so hidden pixels are skipped | ✅ reflections (`raster_w_world` 1); ◐ race view experimental (2) | −0.1 ms measured (water 0.8 → 0.5); race view −0.2 ms more | 3cd3298 |
| 3 | MSAA: deferred clears (a clear becomes the next pass's load action) | ✅ | −0.7 ms GPU measured | SDK 5c601c7 |
| 3b | MSAA: resolve only when read | ❌ | A net loss on paper: resolving at the read reloads and stores the twin | — |
| 3c | Day per-car shadow maps drawn before the main pass; MSAA twin memoryless | ⬜ | Large: fewer main-pass breaks, about 130 MB | game side |
| 4 | Car reflection cube budget, farthest car first, the followed car never | ✅ | Slow frames 1.9% → 1.4% measured | 3cd3298 |
| 5 | MetalFX spatial upscaling | ✅ an option, off | None at 75% on 2560x1600 (MetalFX costs about 1 ms) | SDK 5c601c7, 87a4c58 |
| 6 | Recorded runs pooled, ops 120 → 72 bytes | ✅ | Part of −0.19 ms CPU measured | SDK 7761abb |
| 7 | Repeated encoder state not set again | ✅ | Part of −0.19 ms CPU measured | SDK 7761abb |
| 8 | Static vertices read in place (`newBufferWithBytesNoCopy` over guest RAM) | ⬜ | 1–2 ms drawing thread; high risk | — |
| 9 | Tyre smoke physics (wake scan, hash lookups, guest projections) | ⬜ | 0–3 ms game thread in heavy smoke; measure first | — |
| 10 | Free Metal targets unused for a while (growth over long sessions) | ⬜ | Memory only; check `targets` and `gpu_mem_mb` first | — |
| 11 | Drawable at the frame's size rather than 5K | ⬜ | 0.2–0.6 ms GPU, about 130 MB | — |
| 12 | QoS, App Nap, Game Mode, pacer spin | ◐ QoS and App Nap done; Game Mode and pacer not | Steadier frames, power | SDK 6b363ae |
| 13 | Small items: cache `ClearRects` depth state, ring size, written-set insert, PGO | ◐ written-set insert done | Under 0.5 ms each | SDK 6b363ae |

## CPU and architecture (cpu-architecture.md)

| # | Optimisation | Status | Gain | Where / commit |
|---|---|---|---|---|
| C1 | App Nap and timer coalescing off while running | ✅ | Background or occluded runs not slowed (not measured) | SDK 6b363ae |
| C2 | User-interactive QoS for guest, render, prep and record threads; thread names | ✅ | Game thread 6.0 → 5.0 ms (a merge landed in between) | SDK 6b363ae |
| C3 | Unretained command buffers, frame-held resources | ❌ | None measured (workers slightly worse) | — |
| C4 | State compare by dirty marks (`simple`, `vsc`) | ✅ | Game thread −0.44 ms measured, state send 1.20 → 0.70 | SDK 3d4be51 |
| C5 | Decide work (keys, constants) on the prep thread | ⬜ | Under 0.9 ms could move off the drawing thread | — |
| C6 | Constants as two bindings, uploads only on change | ⬜ set aside | ≤0.3 ms; shader cache rebuilt | — |
| C7 | Kernel waits per object (no `notify_all` herd, no 50 ms polling) | ⬜ set aside | Nothing measurable (other guest threads about 0.1 ms each) | — |
| C8 | Audio mixer off the shared lock; vDSP | ⬜ set aside | Mixer is 0.4 ms | — |
| C9 | Metal 4 encoding (allocators, argument tables, residency sets) | ⬜ | 2–3 ms drawing thread and workers estimated; a rewrite | — |
| C10 | Static vertices in place (same as GPU 8) | ⬜ | About 1 ms drawing thread | — |
| C11 | ThinLTO and profile-guided build | ⬜ | 0.4–0.8 ms game thread | — |
| C12 | Pace by `CAMetalDisplayLink` or scheduled presents, no spin | ⬜ | About 2 ms of a core back; steadier delivery | — |
| C13 | Small per-draw items | ◐ written-set insert and encoder state done; push-buffer walk fast path and per-batch autorelease pool left | Under 0.2 ms each | SDK 6b363ae, 7761abb |

## Ray traced reflections (rt-reflections-optimisation.md)

| # | Optimisation | Status |
|---|---|---|
| A | `PreferFastIntersection` for the scene's acceleration structure | ⬜ (rt-optimise kept fast build: "no faster" on a small scene) |
| B | Per-draw cull against nearby boxes | ✅ in rt-optimise |
| W2 | Other cars' depth from their vertices | ✅ in rt-optimise |
| E | One ray per 2x2 quad | ⬜ |
| F | One acceleration structure per car mesh plus an instance structure (also −1.5 to 3 ms render-thread CPU) | ⬜ |
| G | Shorter rays, nearer range (settings) | ⬜ |

## Street light shadows (street-shadow-perf-plan.md)

| Optimisation | Status |
|---|---|
| Maps batched after the night pass (mode 3) | ✅ before this work |
| Night pass not drawn again in the water's reflection; road gather once per car | ✅ before this work |
| A per-frame shadow budget (strongest lights per car, frame cap, faint shadows skipped) | ⬜ |
| One shadow atlas instead of a map per light | ⬜ |
| Ground mesh sized by the shadow's length | ⬜ (prototype measured −13% game thread) |

## Results so far (demos, see PROGRESS.md)

| | Before (2026-11-20) | Now |
|---|---|---|
| GPU mean | 10.7 ms | about 9.9 ms |
| Game thread | 6.0 ms | about 5.5 ms |
| All threads | about 17.5 ms | 16.85 ms |
| Frames over 18.5 ms | about 2% | about 1.15% |
