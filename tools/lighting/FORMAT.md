# Lighting export (`*.lx`)

Written by `src/game/light_export.cpp` when `PGR2_LIGHT_EXPORT=<folder>` is set (Metal, testing only): the draws of the
race's main view, each unique one once, with world positions and vertex colours. One file for each city, time of day and
weather: `city<C>_night<N>_weather<W>.lx`. **The files hold the game's geometry: keep them in `.local/`, never commit or
upload them or pictures made from them.**

Little-endian throughout.

## Header (68 bytes)
| bytes | type | meaning |
|---|---|---|
| 8 | char[8] | `PGRLX001` |
| 4 | u32 | city index (guest 0x38317C) |
| 4 | u32 | night (guest 0x49EF6C, 1 = night) |
| 4 | u32 | weather (guest 0x383184, 0 clear, 2 overcast) |
| 12 | f32[3] | sun's **travel** direction (guest 0x49EE8C; y < 0), world, y up |
| 4 | u32 | the 32-bit word at 0x49EEA8 (sun colour, ARGB) |
| 4 | u32 | the 32-bit word at 0x49EEAC (ambient; **its format is not verified**) |
| 28 | u32[7] | reserved, zero |

## Records, until the end of the file (the last may be cut off if the game was killed: stop there)
| bytes | type | meaning |
|---|---|---|
| 4 | u32 | bytes that follow in this record |
| 4 | u32 | vertex program handle (e.g. 0xB1001B61); bit 0 clear = a fixed function format |
| 8 | u64 | vertex program microcode hash, 0 none |
| 4 | u32 | flags, below |
| 4 | u32 | pixel shader texture modes |
| 4 | u32 | D3D primitive type (1 points, 5 triangle list, 6 strip, 7 fan, 8 quad list ...) |
| 4 | u32 | the draw's vertex or index count |
| 4 | u32 | stage 0 texture's data address (identifies the texture within a run), 0 none |
| 4 | u32 | stage 0 texture's format byte |
| 4 | u32 | alpha test reference |
| 4 | u32 | v3's declared type (D3DVSDT), 0 no v3 |
| 4 | u32 | draw key: the same for every record of one mesh (same vertex data, indices and count) |
| 48 | f32[12] | object to world, 3 rows of 4: `world = M * (x, y, z, 1)` |
| 4 | u32 | triangles T (0 for points and for draws whose vertices could not be read) |
| 36 T | f32[9T] | positions as the draw gives them (apply M) |
| 3x4 T | f32[3x3T]| only with `kColour`: v3's first three components at each vertex, 0 to 1, in r, g, b order for a D3DCOLOR |

Degenerate triangles (strip joins) are kept; drop them when reading.

## Flags
| bit | name | meaning |
|---|---|---|
| 1 | kCity | on baked AO's city program list (world coordinates, static) |
| 2 | kInput | drawn through SetVertexShaderInput (fences, posts, signs among them) |
| 4 | kAlphaTest | alpha test on |
| 8 | kBlend | blending on |
| 16 | kZWrite | depth writes on |
| 32 | kColour | colours follow the positions |
| 64 | kWorld | M is known: the identity for city draws, else the city's camera undone from the draw's c114, c115 and c117 (not the 4 x 4 inverse with c116, which is ill-conditioned; exports made before 2026-11-26 used it, so their placed objects can be metres out), kept where c116 then follows. Without it M is the identity and the positions' space is unknown |
| 128 | kCar | the texture modes of a car draw (0x8401, 0x8421, 0x8021, 0x0421) |

Notes for readers: a mesh with many records at different transforms is moving or instanced (the writer stops after 32
transforms of one draw key). `kWorld` assumes the program makes oPos = c114..c117 . v0; programs that move vertices
first (wind-swayed trees, skinned things) will not satisfy it. **The 32 places a mesh also drop fixed props repeated along a street**, so
an export lacks their later places.

## What the analysis must answer (global-lighting report, Phase 0)
1. Which classes of caster does the game's baked vertex colour already hold shadows of? Compare vertex colour on
   upward-facing city surfaces (the ground first) with sun visibility traced against each class separately
   (buildings = large city geometry; each other vertex program; kInput; alpha-tested).
2. The baked sun direction: fit it (azimuth and elevation) against the colours, and compare with the header's.
3. The baked shade ratio per channel (shaded colour / lit colour), the `k` of the report's section 4.
4. Triangle edge lengths of ground surfaces, and overlapping layers / level-of-detail duplicates in the store.
