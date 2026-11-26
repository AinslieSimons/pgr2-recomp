// Cones (the cone challenges and the cones some events set out). The console lights and shades them weakly next to the port's
// shadow mapped cars and its street light shadows; the cone_lighting setting (on by default) lights them as the city around them.
//
// How the game draws them (the cone list 0x288A18, a pointer per cone at +4, the count at +0x968; a cone's place at +0x1858):
// - The update (0x35770) asks the road's collision mesh (0xC74D0) what is under each cone: its height (+0x1948), the road's colour
//   there (+0x1954, ARGB, the lighting baked into the collision mesh, the night set's at night) and, by day, whether that road is
//   in a building's shade (+0x1950).
// - The bodies (0x35BF0, each cone through 0x34920, its model drawn by 0x34780) use two vertex programs (kConeProgram, kConeTipProgram): oD0 = c34 + c34.w x
//   c33 x max(N.-c31, 0), N in view space; c31 the light's way in view space, c33 the light's colour (white, 0x28F91C), c34 the
//   road colour under the cone /255 (+0.25 in camera views 3, 4 and 13) with w 1 in the sun, 0 in shade. The road colour already
//   holds the sun, so a sunlit cone's shaded side is as bright as sunlit road and its lit side saturates: they look flat. At night
//   c31 is the player's headlights' way to the cone where their beam reaches it (0x16EF0), else whatever was set last, and c33
//   stays white: every cone is lit at full strength, glowing in the dark.
// - The shadows (0x360E0 from the view at 0x17FDB0, by day only) flatten each cone onto the road along the sun (D3DXMatrixShadow,
//   0x354B0) and draw it with Begin/End as a multiply of one shade: ambient / (ambient + sun), blended halfway to white (0x1AF80),
//   about 0.78 against the city's own building shadows on the road of about 0.5.
//
// Here (cone_lighting on):
// - By day the road colour G is split into sky and sun by the game's own shade s = ambient / (ambient + sun x sin elevation) per
//   channel (0x49EEAC, 0x49EEA8, 0x49EE8C): c34 = G s, c33 = G (1 - s) / sin elevation, so a face turned up is the road's colour, a
//   face in its own shade s of it, and one facing the sun brighter. A cone in a building's shade keeps the road colour (sky alone).
// - The shadow's shade is cubed (0.78 to 0.47), as dark as the buildings' shadows on the road.
// - At night a cone is lit by the street lights within reach (the light records at 0x2D97FC, strengths as 0x409E0 gives them,
//   their radius scaled by street_light_reach) and by each car's two headlights, each lamp a spotlight shaped as the road's beam
//   strip (0x1D4A0: 12.5 m ahead, widening to 10 m each side). The 4 strongest go to the draw as its own point and spot lights
//   (gpu::DrawAdjust::lights, the SDK), each from its own way; the rest go into the ambient at kSpill, with the road colour under
//   it. A headlight whose way to a cone passes through another cone does not light it.
// - At night each upright cone near the camera or the player's car casts a shadow from up to kConeShadows lights, the strongest at
//   the cone first, street lights and headlights alike. Each is the ground the cone (base and tapered body to its narrow top) hides from that light,
//   worked out on the CPU; a headlight is lower than the cone's top, so its shadow does not close and ends with the beam. Its shade
//   at each point is 1 less that light's share of all the light on the road there (every street light reaching the cone by its
//   distance, every headlight's beam, the road's own). The frame's shadows are drawn after the pass, darkest first, each pixel
//   darkened once (a stencil mark), so overlapping shadows take the darkest. Each point of a shadow lies at the road's height there
//   (the collision mesh's). A fallen cone keeps the game's flattened shadow.
//
// The lamps: each car's light table (car + 0xB68, 11 entries of 0x60) holds each lamp's world place (+0x30), way (+0x3C), colour
// (+0x24) and whether it is lit (+0x5D present, +0x5C broken, +0x58 above 0.01, as 0x1C850). The headlights are entries 7 and 8,
// or 0 and 1 (which 0x32850 asks of other cars than the followed one).
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "cpu/x86_ops.h"
#include "gpu/state.h"
#include "gpu/shaders.h"
#include "core/log.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

namespace pgr2 {
extern bool cone_lighting;           // src/common/game_info.cpp
extern uint32_t street_light_reach;  // src/common/game_info.cpp: percent of each light's radius
bool DrawingWaterReflection();       // src/game/planar_water.cpp
}

X86_EXTERN_FUNC(__imp__sub_00034920);
X86_EXTERN_FUNC(__imp__sub_00034780);
X86_EXTERN_FUNC(__imp__sub_000354B0);
X86_EXTERN_FUNC(__imp__sub_001C0CF0);
X86_EXTERN_FUNC(__imp__sub_00116690);

namespace {
using kernel::G;
using kernel::R32;

constexpr uint32_t kCones = 0x288A18;            // the cone list (thiscall object of 0x360E0 and 0x35BF0)
constexpr uint32_t kShadowPass = 0x360E0;        // the cone shadows, thiscall on the list
constexpr uint32_t kConeShadow = 0x354B0;        // one cone's shadow, thiscall on the cone
constexpr uint32_t kFromModelDraw = 0x34E0C;     // 0x34920's call of the cone's model (0x34780) returns here
constexpr uint32_t kFromShadowColour = 0x35763;  // 0x354B0's SetVertexDataColor(diffuse, shade) returns here
constexpr uint32_t kFromViewSetup = 0x17FD8D;    // the view's call of 0x116690, just before its cone shadows by day
constexpr uint32_t kSetVSConstant = 0x1BFEF0;    // fastcall (ecx register + 96, edx data; count of dwords)
constexpr uint32_t kConeInShade = 0x1950, kConePlace = 0x1858, kConeRoad = 0x1954;
constexpr uint32_t kSunWay = 0x49EE8C, kSunColour = 0x49EEA8, kAmbient = 0x49EEAC, kNight = 0x49EF6C;
constexpr uint32_t kCamera = 0x3CD804, kCameraRotation = 0xF0;  // its view rotation's columns at +0xF0, +0x100, +0x110
constexpr uint32_t kLights = 0x2D97FC, kLightCount = 0x2D9800, kLightRecord = 0x54;
constexpr uint32_t kLightRadius = 0x28, kLightFade = 0x2C, kLightColour = 0x24, kLightPlace = 0x38, kLightType = 0x50;
constexpr uint32_t kCarList = 0x297390, kCarCount = 0x0C, kCars = 0x1C00, kCarStride = 0x6990;  // the race's cars
constexpr uint32_t kCarRows = 0x14, kCarPlace = 0x44;  // a car's rows (x, y, z; 0x10 apart) and place
constexpr uint32_t kCarDrawn = 0x1C900;          // thiscall on the car: al
constexpr uint32_t kLampTable = 0xB68, kLampEntry = 0x60;  // a car's lamps
constexpr uint32_t kLampColour = 0x24, kLampCarPlace = 0x48, kLampLevel = 0x58, kLampBroken = 0x5C, kLampPresent = 0x5D;
constexpr uint32_t kConeHidden = 0x1945, kConeGround = 0x1948, kConeUp = 0x1838;  // its up axis (row 1)
constexpr uint32_t kDevice = 0x1D09E0, kDeviceTransforms = 0xC50;  // D3D's device (game.toml) and its transforms (layout.toml)
constexpr uint32_t kSetWorld = 0x1854F0;         // cdecl (matrix): SetTransform(world)
constexpr uint32_t kBegin = 0x1C0D40, kEnd = 0x1C0D80, kVertexColour = 0x1C0CF0, kVertexData = 0x1C0C50;
constexpr uint32_t kSetStencilEnable = 0x1C2180, kSetStencilFail = 0x1C2210;  // stdcall (value)
// the road's height under a place, from its collision mesh: thiscall on the mesh (list, place, 0, 0, 2, flag out, colour out; ret
// 0x1C), the height in st0. With no list it looks up the mesh's grid, as the game's own call at 0x18484 does
constexpr uint32_t kRoadQuery = 0xC74D0, kRoadMesh = 0x381910;
constexpr uint32_t kSetSimple = 0x1C0E00;  // SetRenderState_Simple, fastcall (method, value)
constexpr uint32_t kMethodStencilWriteMask = 0x360, kMethodStencilFunc = 0x364, kMethodStencilRef = 0x368, kMethodStencilMask = 0x36C,
                   kMethodStencilZFail = 0x374, kMethodStencilPass = 0x378;
constexpr uint32_t kStencilNotEqual = 0x205, kStencilKeep = 0x1E00, kStencilReplace = 0x1E01;
constexpr uint32_t kSetCullMode = 0x1C11D0, kCullModeCopy = 0x486146;  // stdcall (value); the game's copy (16 bits)
constexpr uint32_t kRegLight = 0x7F, kRegColour = 0x81, kRegAmbient = 0x82;  // c31, c33, c34
constexpr uint32_t kConeRows = 0x1828;           // its axes in the world (x, y, z; 0x10 apart), then its place (+0x1858)
// at night a cone's lights go to the draw as gpu::DrawAdjust::lights: a mark in hardware register 15 (count, kLightsMark), then
// 4 registers a light. The cone programs read none of 0 to 57 and the game sets none of them (dump of a cone draw's constants)
constexpr uint32_t kLightsMarkReg = 15, kLightsReg = 16;
constexpr float kLightsMark = 4242.0f;
// the cone models' two vertex programs, by their microcode's hash (gpu::VertexShader::hash). Handles are guest addresses and
// move with the game's memory layout: the first was matched by handle (B1001AF1) until the programs had moved down by 0x400
// (to B10016F1) and no cone took its lights (found 2026-11-26). The second (B10016D1 then, one texture coordinate to the
// first's two, the same lighting) draws the tip from 0.976 to 1.376 m and the base's top; unlit, the tips stayed dim. Other
// things use it too, without the lights' mark
constexpr uint64_t kConeProgram = 0x3D0F215F5DF78DF5ull, kConeTipProgram = 0xCC5ECCF3C367DACBull;
constexpr int kExtraLights = 4;
constexpr uint32_t kGameLightColour = 0x28F91C;  // the game's c33 (white), which 0x35BF0 leaves set by day for what follows

// tuning
constexpr float kDayShadowPower = 3.0f;     // the shadow's shade cubed: 0.78 (the console's) to 0.47
// At night the cone's colour is about 4 times its vertex colour on screen (ambient 0.22 alone gave its white 221 of 255), so
// every light is in quarters: a lit side stays short of white and shows its shape
constexpr float kNightAmbient = 0.3f;       // a cone's ambient at night, of the road colour under it
constexpr float kLampStrength = 0.4f;       // a light's colour on a cone (street lights and headlights)
constexpr float kHeadlightStrength = 0.7f;  // one headlight's colour at full strength on a cone
constexpr float kSpill = 0.4f;              // the lights other than the strongest, into the ambient
constexpr float kBeamLength = 12.5f;        // a headlight's reach (0x1F2A0's strip), full to kBeamFull of it
constexpr float kBeamFull = 0.65f;
constexpr float kBeamCore = 0.918f, kBeamEdge = 0.811f;  // a headlight as a spot: cosines of its full core and its edge
                                                         // (the strip's wedge: tan 0.72 at the edge, softening over 40%)
constexpr float kBeamSpread = 0.72f;        // its half width a metre ahead (the strip: 10 m each side at 12.5 m)
constexpr float kLampLight = 1.5f;          // a street light's light on the road at full strength, the road's own being 1 (its shadow 0.4)
constexpr float kBeamShadow = 0.25f;        // a headlight's shadow at full beam: its share of the lit road (both: 79 -> 45 of 255)
constexpr float kBeamLight = 0.5f;          // a headlight's at full beam (a quarter of the road's light with both lamps: 79 -> 45 of 255)
// the cone models (both cone programs' vertices, measured): a square base 0.1 m high (0.28 m from the middle to a side), then a body
// tapering straight from 0.268 m in radius at 0.097 m to 0.036 m at 1.376 m (the second program's tip from 0.976 m, where it is
// 0.109 m, was left out until 2026-11-26); not scaled by the cone's matrix
constexpr float kBaseTop = 0.097f, kBaseRadius = 0.3f, kBodyRadius = 0.268f, kConeTop = 1.376f, kTopRadius = 0.036f;
constexpr float kLampShadowLength = 4.0f;   // a street light's cone shadow at most this long (m)
constexpr int kFallenShadows = 3;           // a fallen cone's (the game's own shadow, each a whole pass)
constexpr int kConeShadows = 12;           // the shadows a cone casts at night at most: each headlight reaching it, then its
                                            // strongest street lights
constexpr float kLowestLamp = 0.35f;        // a lamp's way to a cone at least this steep (its shadow at most ~2.7 x the cone's height)
constexpr float kPullToEye = 0.015f;       // the cone shadows drawn this much of the way toward the eye
constexpr float kNightShadowReach = 60.0f;  // street light shadows only on cones this near the camera (m)

struct Vec {
    float x = 0, y = 0, z = 0;
};
float F(uint32_t va) {
    const uint32_t v = R32(va);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
void WF(uint32_t va, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    kernel::W32(va, v);
}
Vec V(uint32_t va) { return {F(va), F(va + 4), F(va + 8)}; }
Vec Sub(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec Add(Vec a, Vec b, float k) { return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec Normal(Vec a) {
    const float l = std::sqrt(Dot(a, a));
    return l > 0 ? Vec{a.x / l, a.y / l, a.z / l} : Vec{0, -1, 0};
}
// ARGB as r g b in 0..1
Vec Colour(uint32_t argb) { return {float(argb >> 16 & 0xFF) / 255.0f, float(argb >> 8 & 0xFF) / 255.0f, float(argb & 0xFF) / 255.0f}; }

float Reach() { return float(std::clamp<uint32_t>(pgr2::street_light_reach, 50, 400)) / 100.0f; }

// the street lights that cast (types 2 and 3), copied out of the records once a light set and reach, in a grid of cells as wide as
// the farthest reach, so a cone looks only at the lamps in its cell and the eight around it
struct Lamp {
    Vec place, colour;
    float radius, fade;
};
struct Lamps {
    uint32_t records = 0, count = 0;
    float reach = 0, cell = 1;
    std::vector<Lamp> all;
    std::unordered_map<uint64_t, std::vector<uint32_t>> grid;
};
Lamps g_lamps;

uint64_t Cell(float x, float z, float cell) {
    return uint64_t(uint32_t(int32_t(std::floor(x / cell)))) << 32 | uint32_t(int32_t(std::floor(z / cell)));
}

const Lamps& TheLamps(float reach) {
    Lamps& l = g_lamps;
    const uint32_t records = R32(kLights), count = std::min<uint32_t>(R32(kLightCount), 65536);
    if (records == l.records && count == l.count && reach == l.reach) return l;
    l.records = records, l.count = count, l.reach = reach;
    l.all.clear();
    l.grid.clear();
    for (uint32_t i = 0; records && i < count; i++) {
        const uint32_t rec = records + i * kLightRecord, type = R32(rec + kLightType) & 0x1F;
        if (type != 2 && type != 3) continue;
        l.all.push_back({V(rec + kLightPlace), Colour(R32(rec + kLightColour)), F(rec + kLightRadius) * reach, F(rec + kLightFade) * reach});
    }
    l.cell = 1;
    for (const Lamp& lamp : l.all) l.cell = std::max(l.cell, lamp.radius);
    for (uint32_t i = 0; i < l.all.size(); i++) l.grid[Cell(l.all[i].place.x, l.all[i].place.z, l.cell)].push_back(i);
    return l;
}

// each lamp reaching a point, with its strength as 0x409E0 gives it for an upward surface but without its cosine (the cone's own
// normals take the light's way): 1 within radius - fade, falling to 0 at the radius
float LampStrength(const Lamp& lamp, Vec at) {
    const Vec d = Sub(lamp.place, at);
    if (d.y < 0) return 0;
    const float dist2 = Dot(d, d);
    if (dist2 > lamp.radius * lamp.radius) return 0;
    const float full = lamp.radius - lamp.fade, dist = std::sqrt(dist2);
    return dist <= full ? 1.0f : lamp.fade > 0 ? std::max(0.0f, 1.0f - (dist - full) / lamp.fade) : 0.0f;
}

template <typename Each>
void LampsAt(Vec at, Each each) {
    const Lamps& l = TheLamps(Reach());
    const int32_t cx = int32_t(std::floor(at.x / l.cell)), cz = int32_t(std::floor(at.z / l.cell));
    for (int32_t x = cx - 1; x <= cx + 1; x++)
        for (int32_t z = cz - 1; z <= cz + 1; z++) {
            const auto found = l.grid.find(uint64_t(uint32_t(x)) << 32 | uint32_t(z));
            if (found == l.grid.end()) continue;
            for (const uint32_t i : found->second) {
                const Lamp& lamp = l.all[i];
                if (const float s = LampStrength(lamp, at); s > 0) each(lamp, s);
            }
        }
}

// the cars' lit headlights, read once a frame (at the view's 0x116690), with the cones each lights
struct Headlight {
    Vec place, way, colour;
};
std::vector<Headlight> g_headlights;
struct Lit {
    uint32_t lamp;  // in g_headlights
    float strength;
    bool blocked;   // another cone stands in the way
};
std::unordered_map<uint32_t, std::vector<Lit>> g_lit;  // by cone

// a headlight's strength at a point: inside the beam strip's wedge, full to kBeamFull of its length, softening at its sides
float Beam(const Headlight& l, Vec at) {
    const Vec d = Sub(at, l.place);
    const float along = d.x * l.way.x + d.z * l.way.z;
    if (along <= 0.05f || along >= kBeamLength) return 0;
    const float side = std::fabs(d.x * l.way.z - d.z * l.way.x), half = 0.3f + along * kBeamSpread;
    const float edge = std::clamp((half - side) / (0.4f * half), 0.0f, 1.0f);
    const float far = along <= kBeamLength * kBeamFull ? 1.0f : (kBeamLength - along) / (kBeamLength * (1 - kBeamFull));
    return edge * far;
}

uint32_t ConeCount() { return std::min<uint32_t>(R32(kCones + 4 + 0x968), 0x258); }
uint32_t ConeAt(uint32_t i) { return R32(kCones + 4 + i * 4); }
bool Upright(uint32_t cone) { return !G<uint8_t>(cone + kConeHidden) && F(cone + kConeUp + 4) > 0.9f; }

// a cone's radius at a height over its ground (0 above its top)
float ConeRadius(float y) {
    if (y < 0 || y > kConeTop) return 0;
    if (y < kBaseTop) return kBaseRadius;
    return kBodyRadius + (kTopRadius - kBodyRadius) * (y - kBaseTop) / (kConeTop - kBaseTop);
}

// whether the way from a lamp to a point on a cone passes through another cone
bool Blocked(const Headlight& l, uint32_t cone, Vec to, const std::vector<uint32_t>& others) {
    for (const uint32_t o : others) {
        if (o == cone) continue;
        const Vec c = V(o + kConePlace);
        const float gx = to.x - l.place.x, gz = to.z - l.place.z, len2 = gx * gx + gz * gz;
        if (len2 < 1e-4f) continue;
        const float t = ((c.x - l.place.x) * gx + (c.z - l.place.z) * gz) / len2;
        if (t <= 0 || t >= 1) continue;
        const float px = l.place.x + gx * t - c.x, pz = l.place.z + gz * t - c.z;
        const float y = l.place.y + (to.y - l.place.y) * t - F(o + kConeGround);
        const float r = ConeRadius(y);
        if (px * px + pz * pz < r * r) return true;
    }
    return false;
}

void ReadHeadlights(X86Context& ctx) {
    g_headlights.clear();
    g_lit.clear();
    if (R32(kNight) != 1) return;
    const uint32_t count = std::min<uint32_t>(R32(kCarList + kCarCount), 16);
    auto lit = [](uint32_t e) {
        return G<uint8_t>(e + kLampPresent) && !G<uint8_t>(e + kLampBroken) && F(e + kLampLevel) > 0.01f;
    };
    for (uint32_t k = 0; k < count; k++) {
        // the player's car (the first) always, as in the bumper and bonnet views it is not drawn; the others when drawn (the race's
        // list holds cars a cone challenge never shows, with their lamps lit). Each lamp is placed from its car-space place (+0x48)
        // by the car's rows and place: the world place (+0x30) is not kept up for a car not drawn
        const uint32_t car = kCarList + kCars + k * kCarStride;
        if (k > 0) {
            ctx.ecx = car;
            if (!(kernel::CallGuest(ctx, kCarDrawn, {}) & 0xFF)) continue;
        }
        const Vec r0 = V(car + kCarRows), r1 = V(car + kCarRows + 0x10), r2 = V(car + kCarRows + 0x20), at = V(car + kCarPlace);
        for (const uint32_t pair : {7u, 0u}) {
            const uint32_t a = car + kLampTable + pair * kLampEntry, b = a + kLampEntry;
            if (!lit(a) && !lit(b)) continue;
            for (const uint32_t e : {a, b}) {
                if (!lit(e)) continue;
                const Vec p = V(e + kLampCarPlace);
                const Vec place = Add(Add(Add(at, r0, p.x), r1, p.y), r2, p.z);
                const Vec way = Normal({-r2.x, 0, -r2.z});  // cars face their local -z
                g_headlights.push_back({place, way, Colour(R32(e + kLampColour))});
            }
            break;
        }
    }
    if (g_headlights.empty()) return;
    std::vector<uint32_t> near;
    for (uint32_t l = 0; l < g_headlights.size(); l++) {
        const Headlight& h = g_headlights[l];
        near.clear();
        for (uint32_t i = 0, n = ConeCount(); i < n; i++)
            if (const uint32_t c = ConeAt(i); c && Upright(c) && Beam(h, V(c + kConePlace)) > 0) near.push_back(c);
        for (const uint32_t c : near) {
            Vec mid = V(c + kConePlace);
            mid.y += kConeTop * 0.5f;
            g_lit[c].push_back({l, Beam(h, mid), Blocked(h, c, mid, near)});
        }
    }
}

// a world way into the view's space, as 0x35BF0 turns the sun for c31
Vec ToView(Vec w) {
    const uint32_t cam = R32(kCamera);
    if (!cam) return w;
    const uint32_t m = cam + kCameraRotation;
    return {F(m) * w.x + F(m + 0x10) * w.y + F(m + 0x20) * w.z, F(m + 4) * w.x + F(m + 0x14) * w.y + F(m + 0x24) * w.z,
            F(m + 8) * w.x + F(m + 0x18) * w.y + F(m + 0x28) * w.z};
}

uint32_t g_upload = 0;  // guest memory for the constants pushed
void PushBlock(X86Context& ctx, uint32_t reg, const float* v, uint32_t count) {
    if (!g_upload) g_upload = mem::AllocSystem(16 * 32, 16);
    std::memcpy(&G<uint8_t>(g_upload), v, 16 * count);
    ctx.ecx = reg;
    ctx.edx = g_upload;
    kernel::CallGuest(ctx, kSetVSConstant, {4 * count});  // count of dwords; every register put back
}
void Push(X86Context& ctx, uint32_t reg, const float (&v)[4]) { PushBlock(ctx, reg, v, 1); }

// the camera views in which 0x34920 adds 0.25 to a cone's ambient
bool BrightView() {
    const uint32_t cam = R32(kCamera);
    if (!cam || !R32(cam + 0x10)) return false;
    const uint32_t view = R32(R32(cam + 0x10) + 0x128);
    return view == 3 || view == 4 || view == 13;
}

// the cone's light colour, ambient and (at night) light way, in place of the game's, just before its model is drawn
void LightCone(X86Context& ctx, uint32_t cone) {
    const uint32_t ecx = ctx.ecx, edx = ctx.edx;
    Vec road = Colour(R32(cone + kConeRoad));
    if (BrightView()) road = Add(road, {1, 1, 1}, 0.25f);
    const float g[3] = {road.x, road.y, road.z};
    float ambient[4], colour[4] = {0, 0, 0, 1};
    if (R32(kNight) != 1) {
        // the game's shade per channel, as 0x354B0 works it out (bytes; the sum saturates)
        const Vec sun = Colour(R32(kSunColour)), sky = Colour(R32(kAmbient));
        const float lift = std::max(-F(kSunWay + 4), 0.2f), sk[3] = {sky.x, sky.y, sky.z}, sn[3] = {sun.x, sun.y, sun.z};
        const bool shaded = G<uint8_t>(cone + kConeInShade) != 0;
        for (int c = 0; c < 3; c++) {
            const float s = sk[c] > 0 ? std::clamp(sk[c] / std::min(sk[c] + sn[c] * lift, 1.0f), 0.2f, 1.0f) : 1.0f;
            ambient[c] = shaded ? g[c] : g[c] * s;  // in shade the road colour is sky alone
            colour[c] = g[c] * (1.0f - s) / lift;
        }
        ambient[3] = shaded ? 0.0f : 1.0f;
    } else {
        // the street lights within reach and the headlights, each its own light in the draw (gpu::DrawAdjust::lights, set by
        // ConeLightsDraw): the strongest kExtraLights, in the cone's own space, from hardware register kLightsReg; the rest
        // spilled into the ambient. The program's own light is left out (c34.w 0)
        Vec at = V(cone + kConePlace);
        at.y += kConeTop * 0.5f;
        struct Light {
            float level;
            Vec place, colour, way;
            float reach, fade, core, edge;
        };
        Light lights[16];
        int n = 0;
        Vec spill{};
        auto add = [&](const Light& l) {
            if (n < 16) {
                lights[n++] = l;
                return;
            }
            int weakest = 0;
            for (int k = 1; k < n; k++) weakest = lights[k].level < lights[weakest].level ? k : weakest;
            const Light& out = l.level > lights[weakest].level ? lights[weakest] : l;
            spill = Add(spill, out.colour, out.level / std::max(out.colour.x + out.colour.y + out.colour.z, 1e-4f));
            if (&out != &l) lights[weakest] = l;
        };
        LampsAt(at, [&](const Lamp& lamp, float s) {
            add({s * (lamp.colour.x + lamp.colour.y + lamp.colour.z), lamp.place, lamp.colour, {}, lamp.radius, lamp.fade, 0, 0});
        });
        if (const auto found = g_lit.find(cone); found != g_lit.end())
            for (const Lit& lit : found->second) {
                if (lit.blocked || lit.strength <= 0) continue;
                const Headlight& h = g_headlights[lit.lamp];
                const Vec c{h.colour.x * kHeadlightStrength, h.colour.y * kHeadlightStrength, h.colour.z * kHeadlightStrength};
                add({lit.strength * (c.x + c.y + c.z), h.place, c, h.way, kBeamLength, kBeamLength * (1 - kBeamFull), kBeamCore, kBeamEdge});
            }
        std::sort(lights, lights + n, [](const Light& a, const Light& b) { return a.level > b.level; });
        for (int k = kExtraLights; k < n; k++) spill = Add(spill, lights[k].colour, lights[k].level / std::max(lights[k].colour.x + lights[k].colour.y + lights[k].colour.z, 1e-4f));
        n = std::min(n, kExtraLights);
        // into the cone's space: its rows are its axes in the world, of length 1
        const Vec rx = V(cone + kConeRows), ry = V(cone + kConeRows + 0x10), rz = V(cone + kConeRows + 0x20), o = V(cone + kConePlace);
        auto local = [&](Vec w) { return Vec{Dot(w, rx), Dot(w, ry), Dot(w, rz)}; };
        float block[(1 + 4 * kExtraLights) * 4] = {float(n), kLightsMark, 0, 0};
        for (int k = 0; k < n; k++) {
            const Light& l = lights[k];
            const Vec p = local(Sub(l.place, o)), w = local(l.way);
            const float c[16] = {p.x, p.y, p.z, l.reach,
                                 l.colour.x * kLampStrength, l.colour.y * kLampStrength, l.colour.z * kLampStrength, l.fade,
                                 w.x, w.y, w.z, 0,
                                 l.core, l.edge, 0, 0};
            std::memcpy(block + 4 + 16 * k, c, sizeof c);
        }
        PushBlock(ctx, kLightsMarkReg, block, 1 + 4 * kExtraLights);  // all 4 (unused ones dark, reach 0): one shader
        colour[0] = colour[1] = colour[2] = 0;
        ambient[0] = g[0] * kNightAmbient + spill.x * kSpill * kLampStrength;
        ambient[1] = g[1] * kNightAmbient + spill.y * kSpill * kLampStrength;
        ambient[2] = g[2] * kNightAmbient + spill.z * kSpill * kLampStrength;
        ambient[3] = 0;
    }
    Push(ctx, kRegColour, colour);
    Push(ctx, kRegAmbient, ambient);
    ctx.ecx = ecx, ctx.edx = edx;
}

uint32_t g_cone = 0;        // the cone 0x34920 is drawing
bool g_night_pass = false;  // our run of the shadow pass at night
bool g_inner = false;       // our own calls of 0x354B0
uint32_t g_shade = 0;       // at night, the shade 0x354B0's draw takes in place of its own (0: its own, to the power)

// a byte channel to a power
uint32_t PowerChannel(uint32_t v, float p) { return uint32_t(std::lround(std::pow(float(v) / 255.0f, p) * 255.0f)); }

uint32_t g_identity = 0;  // guest memory: an identity matrix for the world transform
uint32_t Bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
uint32_t Grey(float shade) {
    const uint32_t v = uint32_t(std::lround(std::clamp(shade, 0.0f, 1.0f) * 255.0f));
    return 0xFF000000u | v << 16 | v << 8 | v;
}

// A cone's shadow on the road under it from a point light: the band the cone hides from the light, as a triangle strip in
// world space. At a distance D from the light (the cone at d, the light hl above the road), the way to the light crosses the cone
// at height hl (1 - d / D), so the band's half width is r (1 - hl (1 - d / D) / h): from a light below the tip (a headlight) it
// narrows but never closes, and ends where it is cut off; from one above it (a street light) it closes at d hl / (hl - h).
// Drawn inside 0x360E0's state (FVF 0x42, multiply, depth writes off) with the world transform at identity and no culling; each
// vertex's shade from shade(place).
// the eye of the view being drawn, from the device's view transform (D3DTS_VIEW, rows; p.R + t): -t R^T. 0x3CD804 is not it in a
// replay, nor at the time of the view's 0x116690 (the water reflection's camera, mirrored, by then)
Vec Eye() {
    const uint32_t m = kDevice + kDeviceTransforms;  // type 0, the view
    const Vec t{F(m + 48), F(m + 52), F(m + 56)};
    return {-(t.x * F(m) + t.y * F(m + 4) + t.z * F(m + 8)), -(t.x * F(m + 16) + t.y * F(m + 20) + t.z * F(m + 24)),
            -(t.x * F(m + 32) + t.y * F(m + 36) + t.z * F(m + 40))};
}

// The night's cone shadows: gathered over the shadow pass, then drawn darkest first, each pixel taking only the first (the
// darkest) shadow over it. A stencil mark per frame does it: PGR2 uses no stencil in a race (src/game/draw_filter.cpp's car
// shadows mark the same way, by day). So shadows from several lights do not multiply the road down to black where they overlap
struct ShadowBand {
    std::vector<Vec> points;  // a strip: two a row, across
    std::vector<float> shades;
    float darkest = 1;
    bool stack = false;  // a headlight's: multiplied over the others, not darkest-wins
};
std::vector<ShadowBand> g_bands;
uint32_t g_band_count = 0;  // those of g_bands in use this frame (the rest kept for their memory)

// the road's height at (x, z), a way from a cone whose ground height is ground. Where the query finds nothing, or something
// further from the cone's height than a road could climb over that way (another deck, the ground past a barrier), ground.
// Heights are kept: a standing cone's shadows from street lights fall on the same places every frame, and looked up afresh the
// 1,400 or so of a cone course's start cost 1 ms a frame
uint32_t g_probe = 0;  // guest memory: the query's place
struct RoadAt {
    float ground, y;  // the cone's, as another track's may ask at the same place
};
std::unordered_map<uint64_t, RoadAt> g_road;
constexpr size_t kRoadKept = 20000;  // then all dropped (moving headlights add places every frame)
float RoadHeight(X86Context& ctx, float x, float z, float ground, float way) {
    const uint64_t key = uint64_t(Bits(x)) << 32 | Bits(z);
    if (const auto kept = g_road.find(key); kept != g_road.end() && kept->second.ground == ground) return kept->second.y;
    if (!g_probe) g_probe = mem::AllocSystem(16, 16);
    const float reach = 0.15f + 0.12f * way;
    WF(g_probe, x), WF(g_probe + 4, ground + reach), WF(g_probe + 8, z);
    const uint32_t ecx = ctx.ecx;
    ctx.ecx = kRoadMesh;
    kernel::CallGuest(ctx, kRoadQuery, {0, g_probe, 0, 0, 2, 0, 0});
    ctx.ecx = ecx;
    const float y = float(X87_ST(0));
    x87_pop(ctx);
    const float road = std::fabs(y - ground) <= reach ? y : ground;
    if (g_road.size() >= kRoadKept) g_road.clear();
    g_road[key] = {ground, road};
    return road;
}

// the shadow on the ground of the cone (base and body to its narrow top) from a point light: the ground under each of its level slices, a
// circle of the slice's radius moved away from the light and grown by hl / (hl - y), together. As rows across from the cone's
// middle along the way from the light, to cut metres from the light at most; shade(point) its shade there. The shape is worked out
// on the level of the cone's ground; each point is then put at the road's height there, as the road slopes: drawn level, it went
// under a road rising 3 cm or more (kPullToEye's clearance) and showed only a stub with a straight end
template <typename Shade>
void AddBand(X86Context& ctx, uint32_t cone, Vec light, float cut, bool stack, Shade shade) {
    const Vec base = V(cone + kConePlace);
    const float ground = F(cone + kConeGround), hl = light.y - ground;
    const float dx = base.x - light.x, dz = base.z - light.z, d = std::sqrt(dx * dx + dz * dz);
    if (hl <= 0.05f || d < 0.5f) return;
    // the slices: from the ground to the top, or to just under the light (higher ones' shadows go off to the horizon)
    // about 2 cm apart: a whole shadow's (within kLampShadowLength) circles then overlap up to the narrow top; at 4 cm its
    // end broke off as a dot
    constexpr int kSlices = 64;
    const float top = std::min(kConeTop, hl * 0.97f);
    float centre[kSlices + 1], radius[kSlices + 1], far = 0;
    for (int i = 0; i <= kSlices; i++) {
        const float y = top * i / kSlices, grow = hl / (hl - y);
        centre[i] = d * grow, radius[i] = ConeRadius(y) * grow;
        far = std::max(far, centre[i] + radius[i]);
    }
    const bool closed = hl > kConeTop && far < cut;  // the whole shadow drawn: a round end, the top's
    const float end = std::min({closed ? far : cut, d + 15.0f});
    if (end <= d + 0.1f) return;
    auto half = [&](float D) {
        float h = 0;
        for (int i = 0; i <= kSlices; i++)
            if (const float off = D - centre[i]; std::abs(off) < radius[i]) h = std::max(h, std::sqrt(radius[i] * radius[i] - off * off));
        return h;
    };
    // rows: closer together near the cone, and round the end
    float rows[24];
    int n = 0;
    static const float steps[] = {0, 0.3f, 0.8f, 1.6f, 3.0f, 5.0f, 8.0f, 12.0f};
    const float cap = closed ? radius[kSlices] : 0.0f, body = std::max(end - cap, d);
    for (const float step : steps) {
        const float D = d + std::min(step, (body - d) * (step / 3.0f));
        if (D >= body) break;
        rows[n++] = D;
    }
    if (closed)
        for (int k = 0; k <= 6; k++) rows[n++] = body + (end - body) * std::sin(k * 0.2618f);  // to 90 degrees in 15s
    else
        rows[n++] = end;
    const float ux = dx / d, uz = dz / d, vx = -uz, vz = ux;
    if (g_band_count == g_bands.size()) g_bands.emplace_back();
    ShadowBand& band = g_bands[g_band_count++];
    band.points.clear();
    band.shades.clear();
    band.darkest = 1;
    band.stack = stack;
    for (int r = 0; r < n; r++) {
        const float D = rows[r], w = r == n - 1 && closed ? 0.0f : half(D);
        for (const float side : {-1.0f, 1.0f}) {
            Vec at{light.x + ux * D + vx * w * side, ground, light.z + uz * D + vz * w * side};
            at.y = RoadHeight(ctx, at.x, at.z, ground, std::hypot(at.x - base.x, at.z - base.z));
            const float sh = std::clamp(shade(at), 0.0f, 1.0f);
            band.points.push_back(at);
            band.shades.push_back(sh);
            band.darkest = std::min(band.darkest, sh);
        }
    }
}

void SetSimple(X86Context& ctx, uint32_t method, uint32_t value) {
    ctx.ecx = method;
    ctx.edx = value;
    kernel::CallGuest(ctx, kSetSimple, {});
}

// this frame's shadows, darkest first, and the states put back
void DrawBands(X86Context& ctx) {
    if (!g_band_count) return;
    static std::vector<const ShadowBand*> order;
    order.clear();
    for (uint32_t i = 0; i < g_band_count; i++) order.push_back(&g_bands[i]);
    // street lights' darkest first under the stencil, then headlights' over them all: a car's two lamps' shadows overlap behind a
    // cone, and there both lamps are gone, so theirs must add up where darkest-wins would keep only one
    std::sort(order.begin(), order.end(), [](const ShadowBand* a, const ShadowBand* b) {
        return a->stack != b->stack ? b->stack : a->darkest < b->darkest;
    });
    static uint32_t mark = 0;
    mark = mark % 255 + 1;
    const uint32_t ecx = ctx.ecx, edx = ctx.edx;
    if (!g_identity) {
        g_identity = mem::AllocSystem(64, 16);
        const float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        std::memcpy(&G<uint8_t>(g_identity), m, 64);
    }
    kernel::CallGuest(ctx, kSetWorld, {g_identity});
    const uint16_t cull = kernel::G<uint16_t>(kCullModeCopy);
    kernel::CallGuest(ctx, kSetCullMode, {0});  // the strips' winding then matters not
    kernel::CallGuest(ctx, kSetStencilEnable, {1});
    kernel::CallGuest(ctx, kSetStencilFail, {kStencilKeep});
    SetSimple(ctx, kMethodStencilFunc, kStencilNotEqual);
    SetSimple(ctx, kMethodStencilRef, mark);
    SetSimple(ctx, kMethodStencilMask, 0xFF);
    SetSimple(ctx, kMethodStencilWriteMask, 0xFF);
    SetSimple(ctx, kMethodStencilZFail, kStencilKeep);
    SetSimple(ctx, kMethodStencilPass, kStencilReplace);
    // each point pulled toward the eye, kPullToEye of the way: where it shows is unchanged, but it clears the road, seen nearly edge
    // on from a replay's far, low cameras, where a few centimetres of road over the cone's ground is more depth than the draw's
    // polygon offset
    const Vec eye = Eye();
    bool stencil = true;
    for (const ShadowBand* band : order) {
        if (band->stack && stencil) {
            kernel::CallGuest(ctx, kSetStencilEnable, {0});
            stencil = false;
        }
        kernel::CallGuest(ctx, kBegin, {6});
        for (size_t i = 0; i < band->points.size(); i++) {
            const Vec drawn = Add(band->points[i], Sub(eye, band->points[i]), kPullToEye);
            kernel::CallGuest(ctx, kVertexColour, {3, Grey(band->shades[i])});
            kernel::CallGuest(ctx, kVertexData, {0xFFFFFFFFu, Bits(drawn.x), Bits(drawn.y), Bits(drawn.z), Bits(1.0f)});
        }
        kernel::CallGuest(ctx, kEnd, {});
    }
    if (stencil) kernel::CallGuest(ctx, kSetStencilEnable, {0});
    kernel::CallGuest(ctx, kSetCullMode, {cull});
    kernel::G<uint16_t>(kCullModeCopy) = cull;
    ctx.ecx = ecx, ctx.edx = edx;
    g_band_count = 0;
}

// A cone's shadows at night. Each takes away its light's share of all the light on the road there: the street lights reaching the
// cone (each by its distance, as LampStrength) and every headlight's beam, over the road's own light (1). Measured shares fix the
// units: a street light at full strength kLampLight (its shadow alone 0.4 of the road), a headlight at full beam kBeamLight (79 to
// 45 of 255 under both). So a street light's shadow inside a beam is lighter by itself, and a headlight's darker away from the
// street lights. Up to kConeShadows lights cast, the strongest at the cone first, street lights and headlights alike.
// Upright cones' shadows are gathered for DrawBands; a fallen cone's are the game's own (the sun turned to each lamp in turn)
void NightShadows(X86Context& ctx, uint32_t cone) {
    const Vec at = V(cone + kConePlace);
    // near the camera or the player's car: in a replay 0x3CD804 is not the replay's camera (it keeps an earlier one, or the water
    // reflection's), and the replay's cameras watch the car from far off
    auto near = [&](Vec p) {
        const Vec d = Sub(at, p);
        return Dot(d, d) <= kNightShadowReach * kNightShadowReach;
    };
    const uint32_t cam = R32(kCamera);
    if (!near(V(kCarList + kCars + kCarPlace)) && !(cam && near(V(cam + 0xE0)))) return;
    static std::vector<const Lamp*> lamps;
    lamps.clear();
    LampsAt(at, [&](const Lamp& lamp, float) { lamps.push_back(&lamp); });
    auto total = [&](Vec p) {  // all the light on the road at p
        float sum = 1;
        for (const Lamp* l : lamps) sum += kLampLight * LampStrength(*l, p);
        for (const Headlight& h : g_headlights) sum += kBeamLight * Beam(h, p);
        return sum;
    };
    struct Caster {
        float light;  // at the cone
        const Lamp* lamp;
        const Headlight* head;
    };
    static std::vector<Caster> casters;
    casters.clear();
    for (const Lamp* l : lamps)
        if (const float s = LampStrength(*l, at); s > 0.05f) casters.push_back({kLampLight * s, l, nullptr});
    const bool upright = Upright(cone);
    std::sort(casters.begin(), casters.end(), [](const Caster& a, const Caster& b) { return a.light > b.light; });
    if (casters.size() > size_t(upright ? kConeShadows : kFallenShadows)) casters.resize(upright ? kConeShadows : kFallenShadows);
    // headlights on top of the street lights' kConeShadows, never crowded out by them: by the street lights' units a beam is weak,
    // so with a dozen lamps about it lost its place every time, though on the road the beam is what shows
    if (const auto lit = g_lit.find(cone); upright && lit != g_lit.end())
        for (const Lit& l : lit->second)
            if (!l.blocked && l.strength > 0.05f) casters.push_back({kBeamLight * l.strength, nullptr, &g_headlights[l.lamp]});
    if (upright) {
        for (const Caster& c : casters) {
            if (c.lamp) {
                const Lamp& l = *c.lamp;
                const Vec off = Sub(at, l.place);
                AddBand(ctx, cone, l.place, std::sqrt(off.x * off.x + off.z * off.z) + kLampShadowLength, false,
                        [&](Vec p) { return 1.0f - kLampLight * LampStrength(l, p) / total(p); });
            } else {
                const Headlight& h = *c.head;
                const float dx = at.x - h.place.x, dz = at.z - h.place.z, d = std::sqrt(dx * dx + dz * dz);
                const float along = d > 0 ? (dx * h.way.x + dz * h.way.z) / d : 0;
                if (along <= 0.1f) continue;
                // its share of the road as measured under the beam (where the street lights were already on), not over total(): the
                // street lights' units overstate them beside a beam, and the shadow all but vanished
                AddBand(ctx, cone, h.place, kBeamLength / along, true, [&](Vec p) { return 1.0f - kBeamShadow * Beam(h, p); });
            }
        }
        return;
    }
    const float all = total(at);
    const int found = int(casters.size());
    if (!found) return;
    float sun[3];
    std::memcpy(sun, &G<uint8_t>(kSunWay), 12);
    const uint8_t shaded = G<uint8_t>(cone + kConeInShade);
    G<uint8_t>(cone + kConeInShade) = 0;  // set by day only: at night a cone has the lamps wherever it stands
    const uint32_t ecx = ctx.ecx;
    g_inner = true;
    for (int k = 0; k < found; k++) {
        Vec d = Normal(Sub(at, casters[k].lamp->place));
        if (d.y > -kLowestLamp) {
            const float flat = std::sqrt(std::max(d.x * d.x + d.z * d.z, 1e-6f)), keep = std::sqrt(1 - kLowestLamp * kLowestLamp) / flat;
            d = {d.x * keep, -kLowestLamp, d.z * keep};
        }
        WF(kSunWay, d.x), WF(kSunWay + 4, d.y), WF(kSunWay + 8, d.z);
        const uint32_t shade = uint32_t(std::lround((1.0f - casters[k].light / all) * 255.0f));
        g_shade = 0xFF000000u | shade << 16 | shade << 8 | shade;
        ctx.ecx = cone;
        kernel::CallGuest(ctx, kConeShadow, {});
    }
    g_inner = false;
    g_shade = 0;
    ctx.ecx = ecx;
    G<uint8_t>(cone + kConeInShade) = shaded;
    std::memcpy(&G<uint8_t>(kSunWay), sun, 12);
}

}  // namespace

// a cone's body (thiscall on the cone)
X86_FUNC(sub_00034920) {
    g_cone = ctx.ecx;
    __imp__sub_00034920(ctx, base);
    g_cone = 0;
}

// a cone's model drawn (thiscall on the model): from 0x34920, its light set first
X86_FUNC(sub_00034780) {
    const bool ours = pgr2::cone_lighting && g_cone && R32(ctx.esp) == kFromModelDraw;
    if (ours) LightCone(ctx, g_cone);
    __imp__sub_00034780(ctx, base);
    if (!ours) return;
    // the game's light colour back for the draws after the cones (c31 and c34 the game sets again after its loop)
    const uint32_t eax = ctx.eax, ecx = ctx.ecx, edx = ctx.edx;
    ctx.ecx = kRegColour;
    ctx.edx = kGameLightColour;
    kernel::CallGuest(ctx, kSetVSConstant, {4});
    if (R32(kNight) == 1) {  // the lights' mark off, for the draws after
        static const float none[4] = {0, 0, 0, 0};
        Push(ctx, kLightsMarkReg, none);
    }
    ctx.eax = eax, ctx.ecx = ecx, ctx.edx = edx;
}

// a cone's shadow (thiscall on the cone; ret): by day the game's; in our night pass one a street light
X86_FUNC(sub_000354B0) {
    if (g_night_pass && !g_inner) {
        NightShadows(ctx, ctx.ecx);
        ctx.esp += 4;  // ret
        return;
    }
    __imp__sub_000354B0(ctx, base);
}

// SetVertexDataColor (register, ARGB; ret 8): the shadow's shade, to the power by day, the street light's at night
X86_FUNC(sub_001C0CF0) {
    if (pgr2::cone_lighting && R32(ctx.esp) == kFromShadowColour) {
        uint32_t v = R32(ctx.esp + 8);
        if (g_shade) v = g_shade;
        else v = (v & 0xFF000000u) | PowerChannel(v >> 16 & 0xFF, kDayShadowPower) << 16 | PowerChannel(v >> 8 & 0xFF, kDayShadowPower) << 8 |
                 PowerChannel(v & 0xFF, kDayShadowPower);
        kernel::W32(ctx.esp + 8, v);
    }
    __imp__sub_001C0CF0(ctx, base);
}

// called by the view (0x17FCC0) just before its cone shadows, which it draws by day only: at night ours, from the street lights.
// Not into the water's reflection, where the road under the cones is not seen.
X86_FUNC(sub_00116690) {
    const bool from_view = R32(ctx.esp) == kFromViewSetup;
    __imp__sub_00116690(ctx, base);
    if (!from_view || !pgr2::cone_lighting || pgr2::DrawingWaterReflection()) return;
    const uint32_t ecx = ctx.ecx;
    ReadHeadlights(ctx);
    ctx.ecx = ecx;
    if (R32(kNight) != 1) return;
    g_night_pass = true;
    ctx.ecx = kCones;
    kernel::CallGuest(ctx, kShadowPass, {});
    DrawBands(ctx);
    ctx.ecx = ecx;
    g_night_pass = false;
}

namespace pgr2 {
// the draw filter (render thread): a cone drawn at night with its lights in constants (LightCone) takes them as the draw's lights
void ConeLightsDraw(const gpu::State& s, gpu::DrawAdjust& adjust) {
    if (s.vsc[kLightsMarkReg][1] != kLightsMark || !(s.vs_handle & 1) || !s.vs) return;
    // a program's first draw reaches the filters before the backend has hashed it (gpu::EnsureProgramHash, the same hash)
    const uint64_t hash = s.vs->hash ? s.vs->hash : gpu::Hash(s.vs->program.data(), s.vs->program.size() * 4) | 1;
    if (hash != kConeProgram && hash != kConeTipProgram) return;
    static bool told[2] = {};
    if (bool& t = told[hash == kConeTipProgram]; !t)
        t = true, LOGR("pgr2: cone lights: cone program %08X, microcode hash %016llX", s.vs_handle, (unsigned long long)hash);
    adjust.lights = kExtraLights;
    adjust.lights_reg = kLightsReg, adjust.lights_place = 0, adjust.lights_normal = 1;
}
}  // namespace pgr2
