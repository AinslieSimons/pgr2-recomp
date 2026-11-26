// Cars shadowing themselves (car_self_shadows, Metal): in the sun by day, and from the street lights by night. The console shades only the followed car by its own
// shadow map, with the map's heavy polygon offset and one comparison; other cars' paint reads no map at all. Here every car
// that gets a ground shadow (car_shadows.cpp draws each its own map) keeps that map in a slot of its own until the cars are
// drawn, and each car draw of the main view reads its car's map in the pixel shader (gpu::DrawAdjust::self_map).
//
// The maps are drawn before the cars are (car_shadows.cpp SelfShadowMaps): the cars' solid paint comes between the game's
// own map and its ground mesh pass, which reads the others' maps from their slots afterwards.
//
// Title thread: each map's texture matrix is read back from c[0x8F] to c[0x92] after 0x1892E0 (as the ground mesh reads it:
// the camera's view space to map texels and depth). The followed car keeps the game's own surface, which holds its map when
// the cars are flushed; the others' go to slots 2048 renderer pixels across. In the views where the game leaves
// the followed car's map empty (0x188C20) but still draws the car, its map is drawn into a slot too. Once the maps of the
// main view are drawn, the set is published and its number put in gpu::g_pass_tag, which each draw carries to the render
// thread. The tag stays on until the next set; a set is read in the frame it first reaches a draw and the one after, so
// that a menu's cars after a race read none.
//
// Render thread: a car draw's place in the camera's view comes from its constants (car_reflections.cpp CarLensDraw), and it
// takes the map of the car nearest that place.
//
// Night: the road's street light shadows (night_shadows.cpp) already draw a map of each car from each lamp near it, as many
// as the game's own shadows have, so nothing more is drawn. The cars' solid paint is drawn with the world (0x117C40),
// before that pass, so it reads the last frame's maps, carried to this frame by the car's and the camera's move (a map is
// fixed to its car, which does not change its shape). What is drawn after the pass (the glass among it) reads the frame's
// own. The paint is lit by one light sample for all the lamps together, so each lamp takes a share of it, by how dark its
// road shadow is: w = d / max(sum of d, ref) x cap, which fades in and out with the lamp.
//
// Not done: the mirror, the reflection cubes and the water.
// Testing: PGR2_CAR_SELF_SHADOWS=0/1, PGR2_CAR_SELF_BIAS="slope offset" (the map draws' polygon offset, the console's "8 128"),
// PGR2_CAR_SELF_TUNE="normal light radius" (the shader's offsets and filter, guest map texels), XBE_CAR_SELF_DEBUG=1 (the
// shadow alone in place of the colour on the draws that read a map), PGR2_CAR_SELF_NIGHT="cap ref" (the night shares).
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "gpu/backend.h"
#include "gpu/state.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"
#include "xdk/d3d8.h"

namespace pgr2 {

extern bool car_self_shadows;               // src/common/game_info.cpp
extern uint32_t car_self_shadow_strength;   // src/common/game_info.cpp: percent
bool DrawingWaterReflection();              // src/game/planar_water.cpp
// src/game/car_reflections.cpp
bool CarLensDraw(const gpu::State& s, float origin[3], float from[12], bool night);
extern const uint32_t kPassTagCube, kPassTagCarCube;                    // src/game/car_reflections.cpp

namespace {
using kernel::R32;

constexpr uint32_t kShadowObject = 0x49E110;
constexpr uint32_t kDrawMap = 0x1892E0;  // thiscall (car, strength); ret 8
constexpr uint32_t kNight = 0x49EF6C;    // 1 in a night race
constexpr uint32_t kCamera = 0x3CD804, kCamKind = 0x40, kCamView = 0xF0;  // the view: row vectors, rows of 4
constexpr uint32_t kCarPosition = 0x44;
constexpr uint32_t kMapSurface = 0x486190, kMapColour = 0x486198, kMapTexture = 0x486194, kMapSize = 0x4861B4;
constexpr uint32_t kSetSurfaceHeader = 0x1E0604;  // XGSetSurfaceHeader (width, height, format, header, data, pitch)
constexpr uint32_t kSetTextureHeader = 0x1E0645;  // XGSetTextureHeader (w, h, levels, usage, format, pool, header, data, pitch)
constexpr uint32_t kFormatDepth = 0x30, kFormatColour = 0x11;  // LIN_D16 (as the game's map), the map's colour surface
constexpr uint32_t kMatrixRegister = 143;  // c[0x8F] on: the map's texture matrix, transposed
constexpr uint32_t kGroundMesh = 0x21920;  // thiscall on the car
constexpr uint32_t kCullModeCopy = 0x486146, kCullMap = 0x900;  // the game's copy of the cull mode, the map's
constexpr uint32_t kZEnableCopy = 0x486148, kZEnableW = 2;
constexpr uint32_t kSetCullMode = 0x1C11D0, kSetZEnable = 0x1C20F0;  // stdcall (value)
constexpr uint32_t kCameraSetup = 0x185640;   // thiscall on the camera
constexpr uint32_t kSetVSConstant = 0x1BFEF0;  // fastcall (ecx register, edx data; bytes / 4)
constexpr uint32_t kBiasSlope = 0x293D10, kBiasOffset = 0x293D14;  // the map draw's polygon offset (floats, 8 and 128)
constexpr uint32_t kArena = 0x75000000, kArenaBytes = 0x03000000;  // past planar_water.cpp's memory, up to night_shadows.cpp's
// a slot's width in renderer pixels, whatever the game's map size (512 seen in races: the game's own surface is 1707 across
// at render scale 3.33)
constexpr uint32_t kSlotPixels = 2048;
constexpr uint32_t kSlots = 8;      // a race's cars
// the renderer takes any depth target as 4 bytes a pixel and reads that much of it: a slot's room for the largest map
constexpr uint32_t kLargestMap = 1024, kSlotBytes = 0x1000 + kLargestMap * kLargestMap * 4;
static_assert(kSlots * uint64_t(kSlotBytes) <= kArenaBytes);
constexpr uint32_t kEntries = 9;    // the slots and the followed car in the game's own surface
constexpr uint32_t kSets = 32;      // published sets: more than the render thread is ever behind
constexpr uint32_t kTagShift = 8, kTagMask = 0x3Fu << kTagShift;  // gpu::State::pass_tag: the set's number from 1
constexpr float kMatch = 3.5f;      // metres from a car's place its draws' origins lie (wheels about 1.6)
// cars small on screen fade out, by the metres a console pixel spans at the car (about 60 and 90 m off through the race
// camera's lens). By size, not distance: the replays' long lenses fill the frame with cars 75 to 140 m off
constexpr float kFadeFrom = 0.11f, kFadeTo = 0.17f;

struct Entry {
    uint32_t car = 0, texture = 0, size = 0;
    uint32_t lamps = 0;     // night: the count in Set::lamp, in place of texture and matrix
    float at[3] = {};      // the car's place in the camera's view
    float matrix[16] = {};  // map = (dot(c0, p1), dot(c1, p1), ...): the four constants, p1 the place in view and 1
};
struct Set {
    uint32_t serial = 0;  // from 1, each set published
    uint32_t count = 0;
    Entry entry[kEntries];
    bool night = false;
    gpu::SelfLamp lamp[kEntries][gpu::kSelfLamps];  // night: each entry's lamps
};
Set g_current;       // the title thread's, being drawn
Set g_night;         // the title thread's: the night pass's maps (lamp[].weight each one's darkness until it is done)
Set g_last;          // the title thread's: the last main view's night pass, for the next frame's paint
float g_last_frame[kEntries][16];  // each of its cars' own space to that frame's view
uint32_t g_last_camera = 0;
constexpr uint32_t kCarRows = 0x14;  // the car's world matrix, rows of 16 bytes, its place the fourth (+0x44)
Set g_sets[kSets];   // published: written before the tag that names them reaches a draw
const Set* g_published = nullptr;  // the title thread's: the set last published
uint32_t g_next = 0, g_upload = 0;

struct Slot {
    uint32_t surface = 0, colour = 0, texture = 0, data = 0, size = 0;  // size: the map's, as the headers were made
};
Slot g_slots[kSlots];
uint32_t g_slots_used = 0;
bool g_slots_failed = false;

constexpr uint32_t kCamMirrored = 0x14;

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

bool Enabled() {
    static const int env = std::getenv("PGR2_CAR_SELF_SHADOWS") ? std::atoi(std::getenv("PGR2_CAR_SELF_SHADOWS")) : -1;
    return env >= 0 ? env != 0 : car_self_shadows;
}

}  // namespace

// the maps being drawn are the main view's, on a renderer that reads them
bool SelfShadowActive() {
    if (!Enabled() || !gpu::g_self_shadow_backend.load(std::memory_order_relaxed) || DrawingWaterReflection()) return false;
    const uint32_t camera = R32(kCamera);
    return camera && R32(camera + kCamKind) == 0;
}

// by day: the maps made here, before the cars (at night the street light maps are read)
bool SelfShadowByDay() {
    return R32(kNight) != 1 && SelfShadowActive();
}

namespace {

// the slot's headers for the size the game's map is now (512 in some races, 1024 in others, within one run), its memory
// room for the largest
bool EnsureSlot(X86Context& ctx, uint32_t i) {
    Slot& t = g_slots[i];
    const uint32_t size = R32(kMapSize);
    if (!size || size > kLargestMap || g_slots_failed) return false;
    if (t.surface && t.size == size) return true;
    if (uint64_t(i + 1) * kSlotBytes > kArenaBytes) return false;
    const uint32_t at = kArena + i * kSlotBytes;
    if (!t.surface) {
        // the renderer takes a depth target at these addresses as kSlotPixels wide, whatever its guest size
        gpu::g_fixed_pixels2 = kSlotPixels;
        gpu::g_fixed_scale2_lo = kArena;
        gpu::g_fixed_scale2_hi = kArena + kArenaBytes;
        if (!mem::Commit(at, kSlotBytes)) {
            g_slots_failed = true;
            LOGR("car self shadows: no room for a map at %08X", at);
            return false;
        }
    }
    static uint32_t told = 0;
    if (told != size) told = size, LOGR("car self shadows: maps of %ux%u, drawn %u across", size, size, kSlotPixels);
    t.surface = at, t.colour = at + 0x40, t.texture = at + 0x80, t.data = at + 0x1000, t.size = size;
    std::memset(&kernel::G<uint8_t>(t.data), 0xFF, size * size * 2);  // the far plane: a lost target casts nothing
    kernel::CallGuest(ctx, kSetSurfaceHeader, {size, size, kFormatDepth, t.surface, t.data, size * 2});
    // the colour surface on the depth's memory: the map writes no colour (night_shadows.cpp PrepareSlot)
    kernel::CallGuest(ctx, kSetSurfaceHeader, {size, size, kFormatColour, t.colour, t.data, 0});
    kernel::CallGuest(ctx, kSetTextureHeader, {size, size, 1, 0, kFormatDepth, 0, t.texture, t.data, size * 2});
    return true;
}

// the car's map as just drawn, its matrix still in the constants, into the set being drawn
void Note(uint32_t car, uint32_t texture) {
    const uint32_t camera = R32(kCamera), size = R32(kMapSize);
    if (!camera || !car || !texture || !size) return;
    Entry e;
    e.car = car, e.texture = texture, e.size = size;
    const gpu::State& s = d3d::State();
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) e.matrix[r * 4 + c] = s.vsc[kMatrixRegister + r][size_t(c)];
    for (float v : e.matrix)
        if (!std::isfinite(v)) return;
    float place[3];
    for (int i = 0; i < 3; i++) place[i] = F(car + kCarPosition + i * 4);
    for (int c = 0; c < 3; c++) {
        float v = F(camera + kCamView + (12 + c) * 4);
        for (int r = 0; r < 3; r++) v += place[r] * F(camera + kCamView + (r * 4 + c) * 4);
        e.at[c] = v;
    }
    for (uint32_t i = 0; i < g_current.count; i++)
        if (g_current.entry[i].car == car) {
            g_current.entry[i] = e;
            return;
        }
    if (g_current.count < kEntries) g_current.entry[g_current.count++] = e;
}

}  // namespace

// While the map draws read a lighter polygon offset than the console's: the shader keeps its own (the console's slope of 8 is
// several centimetres on a surface slanted to the sun, which loses the mirrors', wipers' and spoilers' shadows). The ground
// shadow reads the same maps, and the ground is not drawn into them, so it has nothing to speckle
struct SelfShadowBias {
    bool on;
    float slope = 0, offset = 0;
    SelfShadowBias() : on(SelfShadowActive()) {
        if (!on) return;
        static const auto wanted = [] {
            std::pair<float, float> v{3.0f, 64.0f};
            if (const char* e = std::getenv("PGR2_CAR_SELF_BIAS")) std::sscanf(e, "%f %f", &v.first, &v.second);
            return v;
        }();
        slope = F(kBiasSlope), offset = F(kBiasOffset);
        WF(kBiasSlope, wanted.first);
        WF(kBiasOffset, wanted.second);
    }
    ~SelfShadowBias() {
        if (!on) return;
        WF(kBiasSlope, slope);
        WF(kBiasOffset, offset);
    }
};

// the game's own draw of a map (0x1892E0, car_shadows.cpp's override): the draw, lighter biased while active
void SelfShadowDrawGameMap(X86Context& ctx, uint8_t* base, void (*draw)(X86Context&, uint8_t*)) {
    SelfShadowBias bias;
    draw(ctx, base);
}

// the followed car's map in the game's own surface, just drawn
void SelfShadowNoteGameMap(uint32_t car) {
    if (SelfShadowByDay()) Note(car, R32(kMapTexture));
}

// a car's map into a slot of its own, kept for its draws and its ground mesh: true when drawn
bool SelfShadowDrawMap(X86Context& ctx, uint32_t car, uint32_t strength) {
    if (!SelfShadowByDay() || g_slots_used >= kSlots || !EnsureSlot(ctx, g_slots_used)) return false;
    const Slot& t = g_slots[g_slots_used++];
    const uint32_t surface = R32(kMapSurface), colour = R32(kMapColour);
    kernel::W32(kMapSurface, t.surface);
    kernel::W32(kMapColour, t.colour);
    ctx.ecx = kShadowObject;
    kernel::CallGuest(ctx, kDrawMap, {car, strength});  // through the override, which sets the bias
    kernel::W32(kMapSurface, surface);
    kernel::W32(kMapColour, colour);
    Note(car, t.texture);
    return true;
}

// the car's ground mesh (0x21920) reading its slot's map, in place of drawing the map again: the states the map's draw
// leaves, which the mesh draws with, its matrix back at c[0x8F] and its texture in the map's place (as night_shadows.cpp
// DrawMesh). False where the car has no slot in the view's set
bool SelfShadowGroundMesh(X86Context& ctx, uint32_t car) {
    if (!SelfShadowByDay() || !g_published) return false;
    const Entry* e = nullptr;
    for (uint32_t i = 0; i < g_published->count; i++)
        if (g_published->entry[i].car == car) e = &g_published->entry[i];
    if (!e || e->texture == R32(kMapTexture)) return false;
    const uint32_t camera = R32(kCamera);
    if (kernel::R16(kCullModeCopy) != kCullMap) {
        kernel::W16(kCullModeCopy, kCullMap);
        kernel::CallGuest(ctx, kSetCullMode, {kCullMap});
    }
    if (kernel::G<uint8_t>(kZEnableCopy) != kZEnableW) {
        kernel::G<uint8_t>(kZEnableCopy) = kZEnableW;
        kernel::CallGuest(ctx, kSetZEnable, {kZEnableW});
    }
    ctx.ecx = camera;
    kernel::CallGuest(ctx, kCameraSetup, {});
    if (!g_upload) g_upload = mem::AllocSystem(sizeof(e->matrix), 16);
    std::memcpy(&kernel::G<uint8_t>(g_upload), e->matrix, sizeof(e->matrix));
    ctx.ecx = 0x8F;
    ctx.edx = g_upload;
    kernel::CallGuest(ctx, kSetVSConstant, {16});
    const uint32_t games_map = R32(kMapTexture);
    kernel::W32(kMapTexture, e->texture);
    ctx.ecx = car;
    kernel::CallGuest(ctx, kGroundMesh, {});
    kernel::W32(kMapTexture, games_map);
    return true;
}

namespace {

using M4 = float[16];  // D3DX layout: row vectors, rows of 4

void Mul4(const M4 a, const M4 b, M4 out) {
    M4 o;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            float v = 0;
            for (int k = 0; k < 4; k++) v += a[r * 4 + k] * b[k * 4 + c];
            o[r * 4 + c] = v;
        }
    std::memcpy(out, o, sizeof(M4));
}

// the inverse of a rotation, scale and move (the fourth column 0 0 0 1)
bool Invert4(const M4 m, M4 o) {
    const float c0 = m[5] * m[10] - m[6] * m[9], c1 = m[6] * m[8] - m[4] * m[10], c2 = m[4] * m[9] - m[5] * m[8];
    const float det = m[0] * c0 + m[1] * c1 + m[2] * c2;
    if (!(std::fabs(det) > 1e-9f)) return false;
    const float d = 1 / det;
    std::memset(o, 0, sizeof(M4));
    o[0] = c0 * d, o[1] = (m[2] * m[9] - m[1] * m[10]) * d, o[2] = (m[1] * m[6] - m[2] * m[5]) * d;
    o[4] = c1 * d, o[5] = (m[0] * m[10] - m[2] * m[8]) * d, o[6] = (m[2] * m[4] - m[0] * m[6]) * d;
    o[8] = c2 * d, o[9] = (m[1] * m[8] - m[0] * m[9]) * d, o[10] = (m[0] * m[5] - m[1] * m[4]) * d;
    for (int c = 0; c < 3; c++) o[12 + c] = -(m[12] * o[c] + m[13] * o[4 + c] + m[14] * o[8 + c]);
    o[15] = 1;
    return true;
}

// the car's own space to the camera's view as they are now
bool CarFrame(uint32_t car, uint32_t camera, M4 out) {
    M4 world = {}, view;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 3; c++) world[r * 4 + c] = F(car + kCarRows + (r * 4 + c) * 4);
    world[15] = 1;
    for (int i = 0; i < 16; i++) view[i] = F(camera + kCamView + i * 4);
    view[3] = view[7] = view[11] = 0, view[15] = 1;
    Mul4(world, view, out);
    for (int i = 0; i < 16; i++)
        if (!std::isfinite(out[i])) return false;
    return true;
}

// a set of maps, if it has any, goes to the draws that follow
void Publish(Set& from) {
    if (from.count) {
        const uint32_t n = g_next++ % kSets;
        static uint32_t serial = 0;
        from.serial = ++serial;
        g_sets[n] = from;
        g_published = &g_sets[n];
        std::atomic_thread_fence(std::memory_order_release);
        gpu::g_pass_tag = (gpu::g_pass_tag & ~kTagMask) | (n + 1) << kTagShift;
        static bool said = false;  // said without the draws' own line: no car draw carried the tag
        if (!said) said = true, LOGR("car self shadows: the first set of maps published, %u of them", from.count);
    }
    from.count = 0;
}

}  // namespace

// the view's maps are drawn: the set goes to its car draws
void SelfShadowPublish() {
    if (!SelfShadowByDay()) return;
    g_current.night = false;
    Publish(g_current);
    g_slots_used = 0;
}

// a view's world is about to be drawn, its cars' solid paint with it (0x117C40, car_reflections.cpp's override): at night
// the main view's draws take the last frame's maps, carried to where the cars and the camera are now
void SelfShadowBeforeWorld() {
    if (R32(kNight) != 1) return;
    gpu::g_pass_tag &= ~kTagMask;
    if (!SelfShadowActive()) return;
    const uint32_t camera = R32(kCamera);
    if (kernel::G<uint8_t>(camera + kCamMirrored) || camera != g_last_camera) return;
    static Set carried;
    carried.night = true;
    carried.count = 0;
    for (uint32_t n = 0; n < g_last.count; n++) {
        const Entry& was = g_last.entry[n];
        M4 now, back, move;
        if (!was.lamps || !CarFrame(was.car, camera, now) || !Invert4(now, back)) continue;
        Mul4(back, g_last_frame[n], move);  // this view to the car, to the last view
        const uint32_t i = carried.count++;
        carried.entry[i] = was;
        for (int c = 0; c < 3; c++) carried.entry[i].at[c] = now[12 + c];
        for (uint32_t k = 0; k < was.lamps; k++) {
            gpu::SelfLamp& lamp = carried.lamp[i][k];
            lamp = g_last.lamp[n][k];
            // the constants are the map matrix's columns: each is moved as a column of move x matrix
            for (int r = 0; r < 4; r++)
                for (int c = 0; c < 4; c++) {
                    float v = 0;
                    for (int j = 0; j < 4; j++) v += move[c * 4 + j] * g_last.lamp[n][k].matrix[r * 4 + j];
                    lamp.matrix[r * 4 + c] = v;
                }
        }
    }
    g_last.count = 0;  // this frame's pass keeps its own
    Publish(carried);
}

// night_shadows.cpp: its pass is about to draw its maps
void SelfShadowNightPass() {
    gpu::g_pass_tag &= ~kTagMask;
    g_night.count = 0;
    g_night.night = true;
}

// night_shadows.cpp: it has drawn a car's map from a lamp into the slot texture names. matrix: the texture matrix (D3DX
// layout, from the view being drawn); dark: how much of the road's light the lamp's shadow takes
void SelfShadowNightMap(uint32_t car, uint32_t texture, uint32_t size, const float matrix[16], float dark) {
    // what was in this slot is gone, whichever view draws now: a pass with more lamps than slots draws over its first maps,
    // and any pass over the last frame's
    for (Set* set : {&g_night, &g_last})
        for (uint32_t i = 0; i < set->count; i++)
            for (uint32_t k = 0; k < set->entry[i].lamps; k++)
                if (set->lamp[i][k].map == texture) set->lamp[i][k] = set->lamp[i][--set->entry[i].lamps], k--;
    if (!SelfShadowActive() || !size || !(dark > 0)) return;
    const uint32_t camera = R32(kCamera);
    if (kernel::G<uint8_t>(camera + kCamMirrored)) return;
    uint32_t n = 0;
    while (n < g_night.count && g_night.entry[n].car != car) n++;
    if (n == g_night.count) {
        if (n >= kEntries) return;
        Entry& e = g_night.entry[n];
        e = Entry{};
        e.car = car, e.size = size;
        float place[3];
        for (int i = 0; i < 3; i++) place[i] = F(car + kCarPosition + i * 4);
        for (int c = 0; c < 3; c++) {
            float v = F(camera + kCamView + (12 + c) * 4);
            for (int r = 0; r < 3; r++) v += place[r] * F(camera + kCamView + (r * 4 + c) * 4);
            e.at[c] = v;
        }
        g_night.count++;
    }
    Entry& e = g_night.entry[n];
    uint32_t k = e.lamps;
    if (k < gpu::kSelfLamps) {
        e.lamps++;
    } else {  // full: in the faintest one's place, if darker
        k = 0;
        for (uint32_t i = 1; i < gpu::kSelfLamps; i++)
            if (g_night.lamp[n][i].weight < g_night.lamp[n][k].weight) k = i;
        if (!(dark > g_night.lamp[n][k].weight)) return;
    }
    gpu::SelfLamp& lamp = g_night.lamp[n][k];
    for (int r = 0; r < 4; r++)  // transposed, as the shader reads it
        for (int c = 0; c < 4; c++) lamp.matrix[r * 4 + c] = matrix[c * 4 + r];
    lamp.weight = std::min(dark, 1.0f);
    lamp.inv_size = 1.0f / float(size);
    lamp.map = texture;
}

// night_shadows.cpp: the pass's maps are all drawn: each lamp's share worked out, and the set to the draws that follow
void SelfShadowNightDone() {
    static const auto share = [] {
        std::pair<float, float> v{0.7f, 0.5f};
        if (const char* e = std::getenv("PGR2_CAR_SELF_NIGHT")) std::sscanf(e, "%f %f", &v.first, &v.second);
        return v;
    }();
    uint32_t most = 0, total = 0;
    for (uint32_t n = 0; n < g_night.count; n++) {
        const uint32_t lamps = g_night.entry[n].lamps;
        float sum = 0;
        for (uint32_t k = 0; k < lamps; k++) sum += g_night.lamp[n][k].weight;
        for (uint32_t k = 0; k < lamps; k++) g_night.lamp[n][k].weight *= share.first / std::max(sum, share.second);
        most = std::max(most, lamps), total += lamps;
    }
    if (g_night.count) {
        static uint32_t frames = 0;
        if (++frames % 600 == 1)
            LOGR("car self shadows: night, %u cars with %u lamp maps (the most for one car %u, %u read at most)", g_night.count, total, most,
                 uint32_t(gpu::kSelfLamps));
    }
    // kept for the next frame's paint, with where each car is in this view
    const uint32_t camera = R32(kCamera);
    if (g_night.count && SelfShadowActive() && !kernel::G<uint8_t>(camera + kCamMirrored)) {
        g_last = g_night;
        g_last_camera = camera;
        for (uint32_t n = 0; n < g_last.count; n++)
            if (!CarFrame(g_last.entry[n].car, camera, g_last_frame[n])) g_last.entry[n].lamps = 0;
    }
    Publish(g_night);
}

// the draw filter's part (src/game/draw_filter.cpp), on the render thread
void CarSelfShadowDraw(const gpu::State& s, gpu::DrawAdjust& adjust) {
    const uint32_t tag = (s.pass_tag & kTagMask) >> kTagShift;
    if (!tag || tag > kSets || (s.pass_tag & (kPassTagCube | kPassTagCarCube))) return;
    float origin[3], from[12];
    std::atomic_thread_fence(std::memory_order_acquire);
    const Set& set = g_sets[tag - 1];
    if (!CarLensDraw(s, origin, from, set.night)) return;
    static uint32_t seen_serial = 0;
    static uint64_t seen_frame = 0;
    if (set.serial != seen_serial) seen_serial = set.serial, seen_frame = adjust.frame;
    else if (adjust.frame > seen_frame + 1) return;  // the race has stopped drawing maps
    const Entry* best = nullptr;
    float best_d2 = kMatch * kMatch;
    float nearest = 1e30f;  // any entry's, for the log
    for (uint32_t i = 0; i < set.count && i < kEntries; i++) {
        float d2 = 0;
        for (int k = 0; k < 3; k++) d2 += (origin[k] - set.entry[i].at[k]) * (origin[k] - set.entry[i].at[k]);
        nearest = std::min(nearest, d2);
        if (d2 < best_d2) best_d2 = d2, best = &set.entry[i];
    }
    // how well the draws find their maps, a line every 600 frames (the first after 60): matched none means the place in view
    // worked out here and the game's are not the same
    static uint64_t matched = 0, missed = 0, next_say = 0;
    static double off = 0;
    static float miss_nearest = 1e30f;
    if (best) matched++, off += std::sqrt(best_d2);
    else missed++, miss_nearest = std::min(miss_nearest, nearest);
    if (!next_say) next_say = adjust.frame + 60;
    if (adjust.frame >= next_say) {
        LOGR("car self shadows: %llu car draws read their car's map (%.2f m from its place), %llu found none (nearest %.1f m), %u maps",
             (unsigned long long)matched, matched ? off / double(matched) : 0.0, (unsigned long long)missed,
             miss_nearest < 1e29f ? std::sqrt(miss_nearest) : -1.0f, set.count);
        matched = missed = 0, off = 0, miss_nearest = 1e30f;
        next_say = adjust.frame + 600;
    }
    if (!best) return;
    // from's first column: the view's move for a console pixel across, a metre ahead
    const float pixel = std::sqrt(from[0] * from[0] + from[4] * from[4] + from[8] * from[8]) * std::fabs(best->at[2]);
    const float fade = std::clamp((kFadeTo - pixel) / (kFadeTo - kFadeFrom), 0.0f, 1.0f);
    const float strength = fade * float(std::min<uint32_t>(car_self_shadow_strength, 100)) / 100.0f;
    if (strength <= 0) return;
    static const auto tune = [] {
        struct {
            float normal = 1.5f, light = 1.0f, radius = 0.6f;
        } v;
        if (const char* e = std::getenv("PGR2_CAR_SELF_TUNE")) std::sscanf(e, "%f %f %f", &v.normal, &v.light, &v.radius);
        return v;
    }();
    static const float debug = std::getenv("XBE_CAR_SELF_DEBUG") && *std::getenv("XBE_CAR_SELF_DEBUG") == '1' ? 1.0f : 0.0f;
    std::memcpy(adjust.self_from, from, sizeof(adjust.self_from));
    if (set.night) {
        adjust.self_lamps = set.lamp[best - set.entry];
        adjust.self_lamp_count = best->lamps;
    } else {
        adjust.self_map = best->texture;
        std::memcpy(adjust.self_matrix, best->matrix, sizeof(adjust.self_matrix));
    }
    adjust.self_tune[0] = tune.normal, adjust.self_tune[1] = tune.light, adjust.self_tune[2] = tune.radius, adjust.self_tune[3] = strength;
    adjust.self_size = float(best->size);
    adjust.self_debug = debug;
}

}  // namespace pgr2
