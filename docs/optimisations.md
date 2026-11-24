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

Seen in play after the first wave (2026-11-20): (1) a few elements flickering, as if their texture or depth order were wrong;
(2) strange texture behaviour on the CPU (AI) cars.

**Found and fixed (2026-11-23).** The method: demo frame sequences locked at 30 fps repeat to the pixel with the timing features
held equal (everything off, twice: 0.000% of pixels differ). So each change can be compared pixel by pixel against all off
(`.local/tools/` in the main worktree: `perfruns.sh lock30`, `pngdiff.py`, `strip.py`).

- **Cause: `raster_w_world` decided its passes from game globals on the render thread.** `RasterW` in
  `src/game/draw_filter.cpp` read `g_extra_cube` and the game's active camera, but the draw filter runs on the render
  thread, a frame behind the title. So some main-view draws got vertex-derived depth whenever the game thread was in a cube
  pass. Layers drawn with two depth modes then fought: flicker, and the CPU cars' paint. Everything on against all off:
  **20% of pixels differed**, at edges all over the main view.
  - Fix: `gpu::State::pass_tag`, set on the title's thread at each draw from `gpu::g_pass_tag`, which the cube pass hook
    sets (SDK 64be211). The filter decides from the draw's own state. After the fix: **0.03–0.04%**.
- **Also narrowed: rt-optimise's depth from vertices on cars.** It is now applied only to other cars (`prog.absolute`) more
  than 25 m from the eye (`PGR2_CAR_RASTER_NEAR`). Before, it also covered the followed car, whose spoiler and roof edges
  then differed from the old picture. `PGR2_CAR_RASTER_W=0` none, 2 all (testing).
- **What is left:** single pixels on other cars' outlines, from rt-optimise's draw cull and gate (`XBE_TRACE_DRAWCULL=0`,
  `XBE_TRACE_GATE=0`). These are the intended traced-reflection changes, not a fight between draws.
- **Not a regression:** a CPU car's reflection changing from frame to frame (seen on the Camaro's rear pillar) is the same
  with every first-wave change off.
- **To confirm in play:** whether the flicker you saw is gone. If anything remains, the switches below still apply.

| Change | Switch off |
|---|---|
| Car reflection cube budget | `PGR2_CAR_CUBE_BUDGET=0`, or F1 "Cars' reflections rest when slow" |
| Depth from vertices: other cars / reflections | `PGR2_CAR_RASTER_W=0` / `PGR2_RASTER_W=0` |
| rt-optimise gate, draw cull | `XBE_TRACE_GATE=0`, `XBE_TRACE_DRAWCULL=0` |
| Repeated encoder state skipped | `XBE_NO_STATESKIP=1` |
| State compare by marks | `XBE_STATE_MARKS=0` |
| Deferred clears | `XBE_NO_DEFER_CLEAR=1` |
| Mirror trees at size times 8 (2026-11-23) | `PGR2_MIRROR_TREES=2` full detail as before |
| Draw without depth stays in the open encoder (2026-11-24) | `XBE_NO_KEEP_DEPTH=1` |
| HUD on the resolved target, not the twin (2026-11-24, off by default) | on: `XBE_HUD_NO_MSAA=1` |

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
| 9 | Tyre smoke physics (wake scan, hash lookups, guest projections) | ❌ tried (branch `claude/smoke-cpu-c59f89`) | Measured: the whole smoke zone is 0.04 ms a frame in the demos; −32% of that (0.013 ms), heavy frames unchanged; not merged | — |
| 10 | Free Metal targets unused for a while (growth over long sessions) | ⬜ | Memory only; check `targets` and `gpu_mem_mb` first | — |
| 11 | Drawable at the frame's size rather than 5K | ⬜ | 0.2–0.6 ms GPU, about 130 MB | — |
| 12 | QoS, App Nap, Game Mode, pacer spin | ◐ QoS and App Nap done; Game Mode and pacer not | Steadier frames, power | SDK 6b363ae |
| 13 | Small items: cache `ClearRects` depth state, ring size, written-set insert, PGO | ◐ written-set insert done | Under 0.5 ms each | SDK 6b363ae |
| 14 | Mirror trees not at full detail with mirror detail (size times 8) | ✅ | Night in-car at 2560x1600: slow frames 38.8% → 11.7%, GPU 18.9 → 14.8 ms measured | 2026-11-23 |
| 16 | HUD encoders: depth-less draws stay in the open encoder (✅); HUD drawn on the resolved target (◐ `XBE_HUD_NO_MSAA=1`, off, changes HUD edges) | ✅/◐ | Night in-car 2560x1600: hud_2d 2.70 → 2.20 ms, frame GPU 15.48 → 15.25; with the second 0.71 ms, 14.99 | SDK hud-pass-breaks |
| 15 | The rest of the in-car view's cost at 2560x1600 (about 10% slow frames, GPU p95 20 ms) | ⬜ | Not looked at | — |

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
| C12 | Pace by `CAMetalDisplayLink` or scheduled presents, no spin | ❌ tried (branch `claude/pacing-2200f2`, SDK `pacing`) | No spin: game thread −0.9 to −1.1 ms, but render +0.3 ms and pacing slightly worse (p95 +0.1–0.3 ms, frames over 18.5 ms +0.2 points); not merged | — |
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
