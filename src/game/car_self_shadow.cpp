// Cars shadowing themselves in the sun (car_self_shadows, by day, Metal). The console shades only the followed car by its own
// shadow map, with the map's heavy polygon offset and one comparison; other cars' paint reads no map at all. Here every car
// that gets a ground shadow (car_shadows.cpp draws each its own map) keeps that map in a slot of its own until the cars are
// drawn, and each car draw of the main view reads its car's map in the pixel shader (gpu::DrawAdjust::self_map).
//
// Title thread: each map's texture matrix is read back from c[0x8F] to c[0x92] after 0x1892E0 (as the ground mesh reads it:
// the camera's view space to map texels and depth). The followed car keeps the game's own surface, which holds its map when
// the cars are flushed; the others' go to slots at a fixed 2 renderer pixels a guest pixel. In the views where the game leaves
// the followed car's map empty (0x188C20) but still draws the car, its map is drawn into a slot too. Once the maps of the
// main view are drawn, the set is published and its number put in gpu::g_pass_tag, which each draw carries to the render
// thread; the main view's flush takes it off again.
//
// Render thread: a car draw's place in the camera's view comes from its constants (car_reflections.cpp CarLensDraw), and it
// takes the map of the car nearest that place.
//
// Not done: night (the street lights), the mirror, the reflection cubes and the water.
// Testing: PGR2_CAR_SELF_SHADOWS=0/1, PGR2_CAR_SELF_BIAS="slope offset" (the map draws' polygon offset, the console's "8 128"),
// PGR2_CAR_SELF_TUNE="normal light radius" (the shader's offsets and filter, guest map texels), XBE_CAR_SELF_DEBUG=1 (the
// shadow alone in place of the colour on the draws that read a map).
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
bool CarLensDraw(const gpu::State& s, float origin[3], float from[12]);  // src/game/car_reflections.cpp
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
constexpr uint32_t kBiasSlope = 0x293D10, kBiasOffset = 0x293D14;  // the map draw's polygon offset (floats, 8 and 128)
constexpr uint32_t kArena = 0x75000000, kArenaBytes = 0x03000000;  // past planar_water.cpp's memory, up to night_shadows.cpp's
constexpr float kSlotScale = 2.0f;  // renderer pixels a slot's pixel: 2048 across for the game's 1024
constexpr uint32_t kSlots = 8;      // a race's cars
constexpr uint32_t kEntries = 9;    // the slots and the followed car in the game's own surface
constexpr uint32_t kSets = 32;      // published sets: more than the render thread is ever behind
constexpr uint32_t kTagShift = 8, kTagMask = 0x3Fu << kTagShift;  // gpu::State::pass_tag: the set's number from 1
constexpr float kMatch = 3.5f;      // metres from a car's place its draws' origins lie (wheels about 1.6)
constexpr float kFadeFrom = 60.0f, kFadeTo = 90.0f;  // metres from the eye: far cars' maps and meshes differ too much

struct Entry {
    uint32_t car = 0, texture = 0, size = 0;
    float at[3] = {};      // the car's place in the camera's view
    float matrix[16] = {};  // map = (dot(c0, p1), dot(c1, p1), ...): the four constants, p1 the place in view and 1
};
struct Set {
    uint32_t count = 0;
    Entry entry[kEntries];
};
Set g_current;       // the title thread's, being drawn
Set g_sets[kSets];   // published: written before the tag that names them reaches a draw
uint32_t g_next = 0;

struct Slot {
    uint32_t surface = 0, colour = 0, texture = 0, data = 0;
};
Slot g_slots[kSlots];
uint32_t g_slots_used = 0, g_map_size = 0, g_slot_bytes = 0;
bool g_slots_failed = false;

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

// the maps being drawn are the main view's, by day, on a renderer that reads them
bool Active() {
    if (!Enabled() || !gpu::g_self_shadow_backend.load(std::memory_order_relaxed) || R32(kNight) == 1 || DrawingWaterReflection())
        return false;
    const uint32_t camera = R32(kCamera);
    return camera && R32(camera + kCamKind) == 0;
}

bool EnsureSlot(X86Context& ctx, uint32_t i) {
    Slot& t = g_slots[i];
    if (t.surface) return true;
    if (g_slots_failed) return false;
    if (!g_map_size) {
        g_map_size = R32(kMapSize);
        if (!g_map_size || g_map_size > 2048) return false;
        // the renderer takes any depth target as 4 bytes a pixel and reads that much of it: room for it
        g_slot_bytes = (0x1000 + g_map_size * g_map_size * 4 + 0xFFF) & ~0xFFFu;
        gpu::g_fixed_scale2 = kSlotScale;
        gpu::g_fixed_scale2_lo = kArena;
        gpu::g_fixed_scale2_hi = kArena + kArenaBytes;
        LOGR("car self shadows: maps of %ux%u, drawn at %.1f", g_map_size, g_map_size, kSlotScale);
    }
    if (uint64_t(i + 1) * g_slot_bytes > kArenaBytes) return false;
    const uint32_t at = kArena + i * g_slot_bytes, s = g_map_size;
    if (!mem::Commit(at, g_slot_bytes)) {
        g_slots_failed = true;
        LOGR("car self shadows: no room for a map at %08X", at);
        return false;
    }
    t.surface = at, t.colour = at + 0x40, t.texture = at + 0x80, t.data = at + 0x1000;
    std::memset(&kernel::G<uint8_t>(t.data), 0xFF, s * s * 2);  // the far plane: a lost target casts nothing
    kernel::CallGuest(ctx, kSetSurfaceHeader, {s, s, kFormatDepth, t.surface, t.data, s * 2});
    // the colour surface on the depth's memory: the map writes no colour (night_shadows.cpp PrepareSlot)
    kernel::CallGuest(ctx, kSetSurfaceHeader, {s, s, kFormatColour, t.colour, t.data, 0});
    kernel::CallGuest(ctx, kSetTextureHeader, {s, s, 1, 0, kFormatDepth, 0, t.texture, t.data, s * 2});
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
    SelfShadowBias() : on(Active()) {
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
    if (Active()) Note(car, R32(kMapTexture));
}

// another car's map into a slot of its own, kept until the cars are drawn: the slot's texture for its ground mesh, or 0 to draw
// it into the game's surface as before
uint32_t SelfShadowDrawMap(X86Context& ctx, uint32_t car, uint32_t strength) {
    if (!Active() || g_slots_used >= kSlots || !EnsureSlot(ctx, g_slots_used)) return 0;
    const Slot& t = g_slots[g_slots_used++];
    const uint32_t surface = R32(kMapSurface), colour = R32(kMapColour);
    kernel::W32(kMapSurface, t.surface);
    kernel::W32(kMapColour, t.colour);
    ctx.ecx = kShadowObject;
    kernel::CallGuest(ctx, kDrawMap, {car, strength});  // through the override, which sets the bias
    kernel::W32(kMapSurface, surface);
    kernel::W32(kMapColour, colour);
    Note(car, t.texture);
    return t.texture;
}

// the view's maps are drawn: the set goes to its car draws
void SelfShadowPublish() {
    if (!Active()) return;
    if (g_current.count) {
        const uint32_t n = g_next++ % kSets;
        g_sets[n] = g_current;
        std::atomic_thread_fence(std::memory_order_release);
        gpu::g_pass_tag = (gpu::g_pass_tag & ~kTagMask) | (n + 1) << kTagShift;
        static bool said = false;  // said without the draws' own line: no car draw carried the tag
        if (!said) said = true, LOGR("car self shadows: the first set of maps published, %u of them", g_current.count);
    }
    g_current.count = 0;
    g_slots_used = 0;
}

// the camera's draw lists flushed (car_reflections.cpp, 0x186B20): after the main view's no more draws read its maps
void SelfShadowFlushed(uint32_t camera_kind) {
    if (camera_kind == 0) gpu::g_pass_tag &= ~kTagMask;
}

// the draw filter's part (src/game/draw_filter.cpp), on the render thread
void CarSelfShadowDraw(const gpu::State& s, gpu::DrawAdjust& adjust) {
    const uint32_t tag = (s.pass_tag & kTagMask) >> kTagShift;
    if (!tag || tag > kSets || (s.pass_tag & (kPassTagCube | kPassTagCarCube))) return;
    float origin[3], from[12];
    if (!CarLensDraw(s, origin, from)) return;
    std::atomic_thread_fence(std::memory_order_acquire);
    const Set& set = g_sets[tag - 1];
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
    const float eye = std::sqrt(best->at[0] * best->at[0] + best->at[1] * best->at[1] + best->at[2] * best->at[2]);
    const float fade = std::clamp((kFadeTo - eye) / (kFadeTo - kFadeFrom), 0.0f, 1.0f);
    const float strength = fade * float(std::min<uint32_t>(car_self_shadow_strength, 100)) / 100.0f;
    if (strength <= 0) return;
    static const auto tune = [] {
        struct {
            float normal = 1.5f, light = 1.0f, radius = 1.0f;
        } v;
        if (const char* e = std::getenv("PGR2_CAR_SELF_TUNE")) std::sscanf(e, "%f %f %f", &v.normal, &v.light, &v.radius);
        return v;
    }();
    static const float debug = std::getenv("XBE_CAR_SELF_DEBUG") && *std::getenv("XBE_CAR_SELF_DEBUG") == '1' ? 1.0f : 0.0f;
    adjust.self_map = best->texture;
    std::memcpy(adjust.self_from, from, sizeof(adjust.self_from));
    std::memcpy(adjust.self_matrix, best->matrix, sizeof(adjust.self_matrix));
    adjust.self_tune[0] = tune.normal, adjust.self_tune[1] = tune.light, adjust.self_tune[2] = tune.radius, adjust.self_tune[3] = strength;
    adjust.self_size = float(best->size);
    adjust.self_debug = debug;
}

}  // namespace pgr2
