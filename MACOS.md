# macOS (Apple silicon) port

Status and plan for running PGR2 natively on arm64 macOS. Upstream targets Windows (Direct3D, XAudio2) and tests on a
headless Linux VM; this port adds a third platform.

## Status

| Layer | State |
| --- | --- |
| Recompiler, generated code, kernel, XDK | Native arm64 |
| Window and main loop (`runtime/mac/main.mm`, SDL3) | Works |
| Renderer (`runtime/gpu/metal.mm`, `runtime/gpu/msl.cpp`) | Menus, movies and races draw; see the gaps below |
| Keyboard | Played by hand |
| Controllers | Played by hand; rumble and hot plugging not checked |
| Audio (SDL3) | Works, checked by ear |
| F1 settings window | Draws; its mouse and keyboard handling is untried |
| Steering wheels | Stubbed: `core/wheel.cpp` needs DirectInput |
| `.app` bundle, launcher | Not started |

### Renderer gaps

SMAA is ignored (logged once), MSAA covers targets as big as the screen and not the water, a sampler's LOD bias is applied only on macOS 26 and later (`lodBias`), border
colours snap to the nearest of Metal's three, and depth bias is only approximate on `Depth32Float_Stencil8`. A question the game would ask on Windows
("different release") is answered yes and logged.

## Build and play

Put a supported disc image in `assets/` and copy its `default.xbe` beside it, then:

```bash
cmake -S . -B build/macapp -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
```

```bash
cmake --build build/macapp --target PGR2
```

```bash
build/macapp/PGR2
```

Settings, saves (`hdd/`), logs and screenshots go beside the executable. The first start formats the emulated cache and
takes about two minutes, behind the intro movies. Keys are as in the README; on a Mac without a numpad the D-pad keys need
remapping. Testing switches: `XBE_KEYS="seconds:vk:held ..."` presses keys by the clock, `XBE_SHOT_EVERY=N` saves every
Nth frame, `XBE_OPEN_SETTINGS=1` opens the settings window. `XBE_AUDIO_WAV=file` records what the mixer hands the output (16 bit stereo, 48 kHz, beside the executable). `tools/mslcheck` compiles a folder of shaders dumped by the
harness's `AUDIT=N` through the translator.

## Repeatable test runs

`scripts/replay-test.sh` plays a recording of controller 1 in place of the controller, from a fixed start, so every run
of a test sees the same menus, race and replay:

1. `scripts/replay-test.sh snapshot` copies the saves, settings and shader cache of `build/macapp` to
   `.local/replay/start`. Take it with the game shut, just before recording.
2. `scripts/replay-test.sh record race` starts the game from that snapshot and records controller 1 (keyboard or pad) to
   `.local/replay/race.pad` until you quit.
3. `scripts/replay-test.sh play race [ENV=value ..]` starts again from a fresh copy of the snapshot with the recording
   playing, until it ends. `SHOTS="read read .."` takes screenshots at those reads of the controller, the same frames in
   every run (`SHOT_EVERY=N`: every N frames); the log, the sound (`XBE_AUDIO_WAV`) and `shot_NN.png` land in
   `.local/replay/out`. An `ENV=value` changes one thing between runs, for example `PGR2_CAR_REFLECTIONS=0`.

The usual test is `demos`: the five demo replays the game ships (Start Player's Game > Options > PGR 2 Demos: Hong
Kong, Washington DC, Chicago, Florence, Barcelona), played in list order, with two screenshots in each from
`.local/replay/demos.shots`. Two playbacks of it gave 8 of 10 screenshots identical to the pixel; Chicago's two differ
only in tyre smoke, which the game makes at random. The demos played wrong at any race_fps until RSQRTSS was answered as the Pentium III does (2026-11-09, PROGRESS.md).

The recording (`XBE_PAD_RECORD`, `XBE_PAD_PLAY`, `xdk/xapi.cpp`) is keyed to the game's own reads of the controller, once
a frame, not to the clock, so a press lands on the same frame however long loading takes. The game must start from the
same saves and settings it was recorded from, or a press lands on another menu item; and `race_fps` must match, as
the race steps per frame. The headless harness takes the same variables.

## Performance recording

F9 starts and stops a recording (`XBE_PERF=1`: from the start); F10 drops a marker in it, for a moment you noticed.
Each recording is a folder `perf/<date-time>` beside the executable (`build/macapp/perf/...`):

- `frames.csv`: one row a frame: its time (`interval_ms`), that as `fps`, `work_ms` (the time without waits for the display) and target; where it waited (the pacer, the next drawable, frames in flight);
  the GPU's time for the frame's command buffers; CPU time in the backend's draws; shader, pipeline, texture upload and
  read-back costs; waits for GPU reports and in the kernel; draws and triangles in all, by pass (main, mirror, cube,
  car_cubes, light_pool, water, hud_2d, no_camera, other: `src/game/draw_filter.cpp`) and by kind; each pass's vertex and
  fragment time from the GPU's timestamps; the city, replay flag, view mode and car count; the stages of a draw on the
  drawing thread; encoders, binds, bytes copied and state changes; the game's own functions (`src/game/perf_zones.h`); the
  core each main thread was on; memory, live textures, ring use and thermal state.
- `encoders.csv`: every GPU encoder of one frame in ten: kind, pass, target and depth size and format, load and store
  actions, draws, the first draw's shaders and texture, vertex and fragment time. One frame in 120 gives each screen-space
  draw an encoder of its own, so the cost of each shows alone (`probe` 1).
- `threads.csv`: each thread's CPU time each frame. Guest threads are `guest <id>`; `info.txt` names the one that draws
  and presents.
- `events.csv`, `info.txt` and a copy of the settings file.

`python3 sdk/tools/perf/analyze.py build/macapp/perf` turns the newest recording into `report.html` beside it: what
limited the frames (the GPU, the drawing thread, another thread, the pacer, one-off costs), frame timing over time with
the markers, threads, draws by pass, and the worst frames. A frame counts as limited by whatever was busy for 80% of its
interval or more. The code: `sdk/runtime/app/perf.{h,cpp}`, called from the Metal backend and the Mac host.

## Dock app and shader cache

`scripts/mac-app.sh` makes `~/Applications/PGR2 Test.app`. Opening it rebuilds what changed and starts `build/macapp/PGR2`.

`gpu/metal.mm` records each shader and pipeline a run needs in `metalcache/records.bin` beside the executable and rebuilds
them on background threads at the next start. Pipelines also go in a Metal binary archive, `metalcache/pipelines.bin`.
Records last until a shader generator source changes (the hash in `add_xbe_image_mac`). `XBE_NO_SHADER_CACHE=1` turns the
cache off. Each stall over 50 ms logs a `hitch:` line with its shaders, pipelines, uploads and read-backs.

Records hold Metal source translated from the game's own shader programs, so shipping them means redistributing material
derived from the game. Archives are also specific to a GPU family and OS, so they can't simply ship to all Macs.

## Sun shadows on every car

`src/game/car_shadows.cpp`, the `cpu_car_shadows` setting (on by default, F1 > Game). The console draws one depth map and one
ground mesh (`0x21920`), for the followed car, and gives every car a texture blob (`0x32AB0`). This draws the map and the mesh
for each other car in view as well: the followed car's mesh first, the others nearest first, then the followed car's map again.
Overlapping shadows take one darkening: `src/game/draw_filter.cpp` gives each shadow draw a stencil mark that later ones skip.

## Water reflections

`src/game/planar_water.cpp`, the `planar_water` setting (on by default, F1 > Game): the scene is drawn a second time, mirrored, where water reaches the renderer. FINDINGS.md, "Water reflections", has the method and costs.

## Time and weather

F1 > Game, "Time and Weather" (`race_conditions`; `PGR2_CONDITIONS` for tests): Game, Day, Rain or Night for every
race on any track, over what the race would pick (written to 0x383188 and 0x383184 after its setup, 0x0F14E0). It takes
effect at the next race loaded, as the city's set loads with it; the attract demo's too. `PGR2_NIGHT` and
`PGR2_WEATHER` still override it.

## Baked ambient occlusion

`gpu/baked_ao.{h,mm}` and `src/game/baked_ao.cpp`, the `baked_ao` setting (percent of the occlusion as baked, 60 by default,
0 off; F1 > Picture, "Ambient Occlusion"; `PGR2_BAKED_AO`). The city's static meshes are ray traced for ambient
occlusion in the background and the result kept beside the shader cache, in `metalcache/ao/scene_<city>.bin`
(`XBE_AO_DIR` elsewhere). Nothing is shipped or waited for: a street has none the first time it is seen, and has it from
a few seconds later.

- **Which draws.** The game names them (`gpu::ao::g_eligible`): the city programs' draws, not water or blended, with the
  city and its set as the scene. Night draws most of its city by programs of its own (the list in
  `src/game/baked_ao.cpp`; found by matching every solid draw against the paks). Their vertices are in world coordinates and never change. Each is known by its vertex data,
  its indices' guest address and its count, read on the game thread before the render thread copies the indices
  (`render_thread.cpp`), and its entry rides with the draw command (`ao::g_draw`).
- **The bake.** Every new mesh's triangles go into the scene; at 20,000 new triangles, or 3 seconds, a background
  thread builds an acceleration structure of all the scene's triangles and bakes the new ones: a grid of points on
  each triangle (one every 25 cm along its longest edge, at most 16), 128 cosine-weighted rays 8 m long, in command
  buffers of about a millisecond. A one sided draw's triangles are baked on the side its cull mode and winding show
  (`g_facing`). **A draw without culling (guard rails are such sheets) is baked on both sides**, two grids a triangle,
  and the pixel shader takes the side the pixel shows (`front_facing`, with how the draw's camera winds the side
  cross() points to, `g_cross_clockwise`). Until 2026-11-27 it took the side facing the camera at first sight, which
  for a long mesh first drawn from far off was often the other one: rails came out near black on their upper ridges.
  A cache holding such a mesh with one side bakes it again; a `.pre` made before needs baking again. A hit on a surface within about 18 degrees of parallel and 25 cm of the point's plane is not counted:
  roads are laid in overlapping layers. A city's file is about 25 to 80 MB. A later run bakes again what was baked
  against fewer than four fifths of the triangles the scene has since shown, and rewrites the file once half of it is
  superseded.
- **Props.** Still objects drawn through SetVertexShaderInput (`g_prop`) take the occlusion and cast it, as world
  triangles; the world's meshes within 2 m of a new one are baked again. A sample with a quarter or more of its rays
  meeting a surface from behind within 2 m (inside a post through a rail; farther off it is often a tunnel's ceiling)
  takes its neighbours' mean. The lamps' light is never filled so.
- **Baked beforehand.** `scene_<id>.pre` beside the cache (made by `tools/aobake/city.sh ID <ao folder>`) is loaded
  whole where the scene begins, and nothing is baked then: the tool has every mesh as an occluder and keeps each
  triangle's detail by its need. The city's own geometry comes from your disc image (`tools/lighting/disc/export.py`;
  no driving). A city's day, overcast and night sets are different geometry and lamps: each has a scene and a file of
  its own (`scene_<id>.pre` by day, the id plus 0x100 overcast, plus 0x200 night; live caches the same), chosen by the
  race's night and weather (`CityScene`). Placed objects, and some meshes the pak files do
  not hold (two sided ones such as guard rails among them), come only from what the game collected as you drove. What
  the file lacks goes without, into `scene_<id>.missed.bin`, which the next run of the script takes in. Delete the
  `.pre` to bake as you drive. The files hold game geometry: never commit or share them.
- **The lamps.** AO darkens a roofed street almost to black, the lamps' fittings and the light painted round them
  included. `export.py` writes a set's point lamps from its pak's LGHT chunk (by day and overcast only those under a
  surface within 8 m, and where the set has under 20 of those, those of the night file under this set's surfaces too:
  most cities list no lamp by day; at night all). `aobake --lamps` keeps a second value a sample where one reaches: the
  most any lamp gives, (1 - d / reach)^2 x sqrt(facing) x 1.6, reach twice the game's, as much of it as 16 rays to
  points of a 0.6 m ball at the lamp get through (soft edged shadows), and 1 within 0.5 m (the fitting). The shader gives
  back AO's darkening by it and brightens by it. The game's own looks: keep 100, boost 200, focus 100 by day and in
  rain; keep 100, boost 50, focus 100 at night (`UseLook`, src/game/baked_ao.cpp). A third value, where a shadow falls:
  the share of the light its lamps' blockers take, each lamp's own part blocked over all their parts plus 0.35, by the
  game's own reaches; the shader takes `lamp_shadow` times it off (prototype; 0 by day, 100 at night; view 14 shows it). `lighting_tune.txt` changes them
  live: `lamp_keep`, `lamp_boost`, `lamp_focus`, and the same with `night_` before. They act only while Ambient
  Occlusion is on, and only with a `.pre` baked with lamps.
- **Every city.** `tools/aobake/all.sh <ao folder> [ID ..]` bakes every set of every disc city (or those named) through
  `city.sh`, one after another: sets already baked by the same tools are skipped, so a stopped run goes on; it reports
  sets that failed or came out larger than the game holds (aobake's exit 3), stops under 15 GB free and keeps the Mac
  awake. `AO_DRY=1` lists the work.
- **The read.** Pixel shaders of those draws (`PixelKey::ao`) take `[[primitive_id]]` and `[[barycentric_coord]]`,
  interpolate the three grid points around the pixel and multiply the colour before fog. In a strip's odd triangles
  Apple GPUs give the barycentrics as strip vertices i, i + 2, i + 1, and the bake lists them i + 1, i, i + 2: the shader
  puts them in the bake's order. Testing: `XBE_AO_DEBUG=1` shows the occlusion alone.

## What changed for macOS

- `kernel/memory.cpp`: `shm_open` replaces `memfd_create`. Commit and decommit work on whole 16 KB host pages while the
  guest keeps 4 KB pages; decommit clears memory explicitly because `madvise` does not promise zeros.
- `runtime/mac/compat/`: the Win32 and D3D12 names shared code uses, so `d3d_common.cpp` compiles unchanged.
- `gpu/msl.cpp`: translates the generated HLSL to Metal's language by text. Constants become fields of a struct and
  helpers its member functions, so they read as HLSL's globals do.
- `gpu/metal.mm`: `gpu::Backend`, following `d3d11.cpp`. Point sprites are instanced quads, as Metal has no geometry shaders.
- `core/input.cpp`: the main thread pumps SDL events, which Cocoa requires.
- `app/game_files.cpp`: a disc image is used when `assets/` has only a `default.xbe` beside it and no game folders.
- `harness/build.sh`: no x86 flags off x86-64, `-ffp-contract=off`, BSD shell tools.

## Known risks

- **Memory ordering.** x86 guarantees total store order and ARM does not. Locked instructions are emitted as sequentially
  consistent atomics, but plain guest loads and stores are not ordered. Any lock-free guest code that relies on x86 ordering
  could fail rarely. If that shows up, the options are acquire/release accesses in `X86_MEM*` (slower) or running guest
  threads one at a time, as on the single-core console.
- **Floating point.** `-ffp-contract=off` stops clang fusing multiply-adds, which would change results. Results have not yet
  been compared with an x86 build, and NaN sign bits differ between the two architectures.
- **Fibers** use `ucontext` and are untested: `config/game.toml` lists no fiber functions for PGR2.

## Next

1. Play it by hand: keyboard, a controller, sound, the F1 window.
2. Compare frames with the Windows build, especially car reflections, which looked dark in the first captures.
3. SMAA.
4. A `.app` bundle built from the player's own disc, with files in Application Support.
5. Soak tests for memory ordering: long races, saves, and system link against a Windows build.

## Redistribution

`sdk/` is MIT licensed. This repository has no licence file, so get the author's permission before publishing the port.
Never distribute game files or `generated/`.
