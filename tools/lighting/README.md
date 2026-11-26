# Lighting export analysis

Offline answers to the four questions in [FORMAT.md](FORMAT.md) (Phase 0 of the global-lighting plan).

Needs macOS with Metal ray tracing, `swiftc` and numpy. The Swift ray caster is compiled on first use into the
temporary folder and fed through pipes, so no geometry is written to disk.

**Exports, and anything made from them (reports, CSV, pictures), stay under `.local/`. Never commit or upload them.**

```bash
python3 -I tools/lighting/analyse.py .local/lighting/city0_night0_weather0.lx
```

```bash
python3 -I tools/lighting/analyse.py .local/lighting/city0_night0_weather0.lx --csv .local/lighting/csv > .local/lighting/city0_night0_weather0.txt
```

Several files may be given; each is analysed alone. `--csv` writes the class table, the sun search grid, the ratio
and the ground programs. It refuses a folder outside `.local/` when the export is inside it. The text report is
yours to redirect: keep it under `.local/` too.

| option | default | |
|---|---|---|
| `--sun AZ EL` | | classify with this sun (the fit is still reported) |
| `--no-fit` | | skip the sun search |
| `--unit` | 1 | metres per world unit (every distance below is in metres) |
| `--cell` | 24 | size of the squares inside which colours are compared |
| `--max-receivers` / `--fit-receivers` | 600000 / 100000 | ground vertices used |
| `--samples`, `--jitter` | 3, 0.15 | rays a vertex and their spread (questions 1 and 3) |
| `--lift` | 0.05 | ray start above the vertex |
| `--flat-lift` | 0.3 | the same against mostly flat classes (terrain, decals, overlays) |
| `--keep-covered` | | keep ground that has large city geometry straight above it |

## Caster classes

`city_large`: opaque city geometry in welded upright pieces at least 4 m tall (measured inside 8 m squares) and
3 m wide, with the roofs on them. `city_small`: the other upright pieces. `city_flat`: the rest of the city
(ground, terrain, decks). `input`, `input+alpha`: `SetVertexShaderInput` draws. `alpha`: other alpha-tested draws.
`blend`: other blended draws. `prog_XXXXXXXX[/hash]`: each remaining vertex program (the smallest share
`prog_other` beyond 32 classes).

Cars, draws without a known world transform and moving meshes cast nothing. The report counts them; **read the
"no known world transform" warning**, because a missing caster class cannot be judged at all.

## How it decides

**Receivers** are the vertices of upward-facing opaque city triangles, because the bake is per vertex.

**Local comparison.** Log colour is compared only between vertices of one mesh inside one 24 m square, which removes
paint and slow ambient change. Confidence intervals resample whole 48 m squares.

**Turned-sun control.** Artists also darken the ground *near* things, whatever the sun's direction. So each class is
traced four ways: towards the sun, and with the sun turned by 90, 180 and 270 degrees. For each direction, vertices
the class blocks that way are compared with those it does not, among vertices it blocks equally many of the *other
three* ways. All four are treated alike, so darkening with no direction cancels.
`excess = effect(sun) - mean effect(turned)`.

**Overlap.** A class is judged where the *other* baked classes do not shade, so a post inside a building's shadow
cannot borrow it. The baked set grows one class at a time (most explained first), and members that stop holding up
are dropped. `in set%` shows the overlap; `strict` uses only vertices that no other class at all shades.

| verdict | meaning |
|---|---|
| `BAKED` | `ratio` (excess / the reference class's excess) >= 0.65, interval above 0.4 |
| `not baked` | ratio <= 0.3, interval below 0.5 |
| `partial or mixed` | in between: part of the class baked, a weaker bake, or a poorly traced class |
| `uncertain` / `too few samples` | interval too wide; or under 200 informative shaded vertices or 8 squares |
| `no shadow found` | no class qualified at all, and this one's excess is below 0.05 |

**Warnings.** The report calls its evidence weak when the reference class darkens by under 0.25 or the sun fit is
not confident, and warns when the two estimates of the shade ratio differ by more than 0.06. A `BAKED` under these
warnings is a lead, not an answer: the reference is judged only against zero.

**Sun fit.** A 6 degree search, then about 1 degree steps, of the same local correlation less its turned control,
over `city_large` (or everything solid if that is not confident), then again over the baked set. It does not use the
header. "Confident" needs a score >= 0.05, no rival over 25 degrees away within 80% of it, and a tight bootstrap.
If it is not confident, classification uses the header's sun. If the sun used and the header differ by more than
3 degrees, the class table is printed for both.

**Shade ratio.** `exp(-excess)` per channel behind the baked set, using vertices wholly shaded or wholly lit. The
"median of per-square medians" is a second estimate without the turned control; shade edges and outliers move it
differently. Quote the range between the two.

**Ground.** Edge lengths; at 150,000 points spread by area, other ground-like city surfaces above or below (by
height gap, mesh, texture, opacity); and exact duplicate city triangles.

## Limits

- Alpha-tested casters are solid: the export has no UVs. A baked alpha-cut shadow would read low (`partial`).
  A solid slab judged `not baked` is weaker evidence than the same verdict for an opaque class.
- Only what was exported can cast. Unseen blocks, the writer's caps (32 places of one mesh, 40,000 records a
  program, 1.5 GB), unread draws and point-sprite trees are missing. A baked caster that is missing also leaves its
  shadow on "lit" vertices, which lowers every effect and pulls k towards 1.
- Per-vertex colour can only hold a shadow where there are vertices. A thin caster's shadow that falls between
  vertices of a coarse road leaves no evidence either way; check the sample counts.
- One set of classes per program and flags. If one program draws both baked and unbaked kinds of object, it reads
  `partial or mixed`. `local` (the share of squares that show the shadow alone) is only a rough clue: small classes
  have few squares with enough samples.
- Ratios are relative to the reference class, so something must be baked for them to mean anything.
- The turned control removes darkening with no direction. Hand-painted darkening that leans one way would pass it.
- The fit's interval is sampling noise only, on a grid of about 1 degree.
- k is in the colour's stored values (what the shader multiplies), not linear light.
- Wall copies at other levels of detail are not detected (only exact repeats and ground layers).

## Self-test

```bash
python3 tools/lighting/selftest.py
```

It takes about a minute. It first checks the ray caster against brute force. Then [synth.py](synth.py) makes a
500 m scene (1.5 m ground grid, buildings, posts, barriers, solid "trees", bollards). Colours carry per-mesh paint,
ambient variation, vertex noise, darkening near *every* object, and shade only from the chosen casters, with shadows
computed by ray-and-box arithmetic. Five cases are checked: buildings baked; buildings and posts with a header sun
25 degrees wrong; buildings, barriers and trees; posts baked in half the map; and nothing baked. `--keep DIR` keeps
the files and full reports, `--only NAME` runs one case. The synthetic scene is far cleaner than a real city.

A 1.44 million triangle scene takes about 20 s on an M4 Pro (about 2 billion ray tests, 1.7 GB peak footprint).
Memory grows with the file's size.
