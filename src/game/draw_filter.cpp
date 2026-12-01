// PGR2's draws the renderer changes (gpu::g_draw_filter)
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>

#include <cstring>
#include <cstdio>
#include <set>
#include <vector>
#include <string>

#include "app/perf.h"
#include "core/log.h"
#include "gpu/state.h"
#include "gpu/texture.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

namespace pgr2 {
extern bool dlc, cpu_car_shadows;  // src/common/game_info.cpp
extern uint32_t raster_w_world;    // src/common/game_info.cpp
void LensDraw(const gpu::State& s, gpu::DrawAdjust& adjust);  // src/game/lens_blur.cpp
extern const uint32_t kPassTagCube, kPassTagCarCube;  // src/game/car_reflections.cpp: gpu::State::pass_tag bits
extern std::atomic<uint32_t> g_shadow_mark;  // src/game/car_shadows.cpp
extern bool g_extra_cube;                    // src/game/car_reflections.cpp
extern std::atomic<uint32_t> g_cubes_rested;  // src/game/car_reflections.cpp
bool InWaterReflection(const gpu::State& s);  // src/game/planar_water.cpp
void WaterDraw(const gpu::State& s, gpu::DrawAdjust& adjust);          // src/game/planar_water.cpp
void CarReflectionDraw(const gpu::State& s, gpu::DrawAdjust& adjust);  // src/game/car_reflections.cpp
void CarTraceDraw(const gpu::State& s, gpu::DrawAdjust& adjust);       // src/game/car_reflections.cpp
void WaterRegisterLog();                                               // src/game/planar_water.cpp
void ConeLightsDraw(const gpu::State& s, gpu::DrawAdjust& adjust);  // src/game/cones.cpp
void CarSelfShadowDraw(const gpu::State& s, gpu::DrawAdjust& adjust);  // src/game/car_self_shadow.cpp
void TakeNightShadowCounts(uint32_t& shadows, uint32_t& cars, uint32_t& lights);  // src/game/night_shadows.cpp: since the last call
}

namespace {

// The car's shadow: a ground mesh around the car that the game builds each frame, drawn after the scene with the car's
// shadow map (a depth texture compared in stage 0), a polygon offset, no depth writes and a multiply blend. The mesh
// does not lie on the visible road and reaches behind the camera; on D3D12 parts of it failed the depth test against
// the road, changing as the camera moved: the shadow and the sunlit road around the car flickered. Without the depth
// test it was steady but showed through the car. Measured headless (which shader's depth stopped each failed pixel,
// and by how much): the road and kerbs by at most 4096 units of a 24 bit buffer, the car body by 4096 to 65536. So
// the pass keeps its depth test, 4096 units nearer. 0x300 is GL_SRC_COLOR.
// That was measured with a Z buffer. Since W-buffering (the console's depth for PGR2's draws) 4096 units are about a
// quarter of a metre of w, and in the sun the shadow then reached onto the car's lower body (Harry, 2026-10-20); his
// runs without it showed the shadow right. So it is off unless PGR2_SHADOW_NEARER=1.
constexpr int32_t kCarShadowBias = -4096;

void CarShadowNearer(const gpu::State& s, gpu::DrawAdjust& adjust) {
    auto simple = [&](uint32_t method) { return s.simple[method >> 2]; };
    if (!s.rs[gpu::kRsZEnable] || simple(gpu::kMZWriteEnable) || !simple(gpu::kMSolidOffsetEnable)) return;
    if (!simple(gpu::kMBlendEnable) || simple(gpu::kMSrcBlend) != 0 || simple(gpu::kMDestBlend) != 0x300) return;
    gpu::TextureDesc t;
    if (!s.textures[0] || !gpu::Describe(s.textures[0], t) || !gpu::Format(t.format).depth) return;
    adjust.depth_bias = kCarShadowBias;
    // each vertex shader it applies to, once (a few: the pass is one shader)
    static std::atomic<uint32_t> seen[4]{};
    for (auto& h : seen) {
        uint32_t cur = h.load();
        if (cur == s.vs_handle) break;
        if (cur == 0 && h.compare_exchange_strong(cur, s.vs_handle)) {
            LOGR("pgr2: car shadow pass drawn %d depth units nearer (vertex shader %08X)", -kCarShadowBias, s.vs_handle);
            break;
        }
    }
}

// PGR2's error material: an object whose material the engine cannot set up is drawn with a pixel shader and its
// combiner constant 0 magenta (ARGB 0x00FF00FF). The DLC city packs' meshes in the title update's layout come out that
// way on the disc build, with garbage vertices too: huge magenta triangles over the sky and the HUD (Harry's captures,
// 2026-10-21: draws with pixel shader and c0 = 1 0 1 0, the later fixed function draws only inherit the constant)
constexpr uint32_t kErrorMagenta = 0x00FF00FF;
bool g_skip_error_material = false;

// PGR2_TRACE_SHADOW=1 (headless, drawing on the title's thread): the guest call chain of each kind of car shadow draw, once per
// different chain, for finding the routines that draw them
void TraceShadow(const gpu::State& s) {
    gpu::TextureDesc t;
    const bool have_tex = s.textures[0] && gpu::Describe(s.textures[0], t);
    const bool multiply = s.simple[gpu::kMBlendEnable >> 2] && s.simple[gpu::kMSrcBlend >> 2] == 0 && s.simple[gpu::kMDestBlend >> 2] == 0x300;
    const char* kind = nullptr;
    if ((!s.rt.header || !s.rt.data) && s.zs.header) kind = "depth map";
    else if (multiply && have_tex && gpu::Format(t.format).depth) kind = "mesh";
    else if (multiply && have_tex && t.width == 128 && t.height == 128 && t.format == 1) kind = "blob";
    if (!kind) return;
    kernel::Thread* th = kernel::Current();
    if (!th || !th->ctx) return;
    X86Context& c = *th->ctx;
    std::string chain = kind;
    char num[16];
    std::vector<uint32_t> found;
    for (uint32_t i = 0; i < 160; i++) {
        uint32_t a = c.esp + i * 4;
        if (!mem::IsCommitted(a)) break;
        uint32_t v = kernel::R32(a);
        if (v >= 0x11000 && v < 0x275000) {
            std::snprintf(num, sizeof num, " %X", v);
            chain += num;
        }
    }
    static std::set<std::string> seen;
    static int per_kind[3] = {};
    int& used = per_kind[kind[0] == 'd' ? 0 : kind[0] == 'm' ? 1 : 2];
    if (used < 8 && seen.insert(chain).second && ++used) LOGR("shadow chain: %s esi %08X edi %08X ebx %08X ebp %08X", chain.c_str(), c.esi, c.edi, c.ebx, c.ebp);
}
bool g_trace_shadow = false;

// With a sun shadow on every car (src/game/car_shadows.cpp) overlapping shadows would multiply the ground twice. PGR2 uses no stencil
// in a race, so each shadow draw leaves this frame's mark and skips pixels that have it. A shadow draw is a multiply reading a depth
// texture; the fragments its comparison leaves out are discarded (alpha kill on stage 0), so only shadowed pixels are marked. The
// marks are set for that one draw, here because the guest can't reach it alone, and the next draw's call puts the state back.
class OneShadowEach {
public:
    void Filter(const gpu::State& s) {
        if (set_) {
            gpu::State& state = const_cast<gpu::State&>(s);
            state.rs[gpu::kRsStencilEnable] = enable_;
            state.rs[gpu::kRsStencilFail] = fail_;
            for (int i = 0; i < kSimple; i++) state.simple[kMethods[i] >> 2] = saved_[i];
            set_ = false;
        }
        // at night (0x49EF6C) these draws are the street lights' shadows (src/game/night_shadows.cpp, one per light): they compound
        if (kernel::R32(0x49EF6C) == 1) return;
        if (!pgr2::cpu_car_shadows || !s.simple[gpu::kMBlendEnable >> 2] || s.simple[gpu::kMSrcBlend >> 2] != 0 ||
            s.simple[gpu::kMDestBlend >> 2] != 0x300 || !s.textures[0])
            return;
        gpu::TextureDesc t;
        if (!gpu::Describe(s.textures[0], t) || !gpu::Format(t.format).depth) return;
        gpu::State& state = const_cast<gpu::State&>(s);
        enable_ = s.rs[gpu::kRsStencilEnable];
        fail_ = s.rs[gpu::kRsStencilFail];
        const uint32_t values[kSimple] = {kNotEqual, pgr2::g_shadow_mark, 0xFF, 0xFF, kKeep, kReplace};
        for (int i = 0; i < kSimple; i++) {
            saved_[i] = s.simple[kMethods[i] >> 2];
            state.simple[kMethods[i] >> 2] = values[i];
        }
        state.rs[gpu::kRsStencilEnable] = 1;
        state.rs[gpu::kRsStencilFail] = kKeep;
        set_ = true;
    }

private:
    static constexpr int kSimple = 6;
    static constexpr uint32_t kMethods[kSimple] = {gpu::kMStencilFunc, gpu::kMStencilRef, gpu::kMStencilMask,
                                                   gpu::kMStencilWriteMask, gpu::kMStencilZFail, gpu::kMStencilPass};
    static constexpr uint32_t kNotEqual = 0x205, kKeep = 0x1E00, kReplace = 0x1E01;
    bool set_ = false;
    uint32_t enable_ = 0, fail_ = 0, saved_[kSimple] = {};
};
OneShadowEach g_one_shadow;

// perf (app/perf.h): which part of the frame a draw belongs to, by the camera being drawn (0x3CD804, its kind at +0x40:
// 0 main, 1 mirror, 2 reflection cube, 3 light pool), a car's own cube being drawn, or the water's reflection target.
// The HUD and menus count with the camera last drawn, or "other" outside a race.
std::atomic<uint32_t> g_view_camera{0};  // the last main view's camera: at a present none is being drawn
// perf::g_draw_tag, at each draw on the title's thread while recording: the kind of the camera being drawn plus 1 (0 none)
uint32_t DrawTag() {
    const uint32_t cam = kernel::R32(0x3CD804);
    if (!cam) return 0;
    const uint32_t kind = kernel::R32(cam + 0x40);
    if (kind == 0) g_view_camera.store(cam, std::memory_order_relaxed);
    return kind < 0xFF ? kind + 1 : 0;
}
enum Pass { kOther, kMain, kMirror, kCube, kCarCubes, kLightPool, kWater, kHud2d, kNoCamera, kShadowMap, kStreetShadow };
enum Kind { kKindWorld, kKindBlended, kKindCar, kKindWater, kKindPoints, kKind2d };
void LabelPass(const gpu::State& s) {
    if (!perf::On()) return;
    const uint32_t modes = s.rs[gpu::kRsPsTextureModes];
    // an FVF with transformed positions (D3DFVF_XYZRHW): drawn in screen space
    const bool flat = !(s.vs_handle & 1) && (s.vs_handle & 0xE) == 0x4;
    const bool car = modes == 0x8401 || modes == 0x8421 || modes == 0x8021 || modes == 0x0421;
    perf::SetKind(flat ? kKind2d : car ? kKindCar : modes == 0x64621 ? kKindWater : s.simple[gpu::kMBlendEnable >> 2] ? kKindBlended : kKindWorld);
    int pass = kOther;
    // a car's shadow map (depth only, the sun's or a street light's: night_shadows.cpp), and at night the street lights' car shadows
    // (a multiply: the flattened hull's plain colour, or a ground mesh reading the map)
    const bool night = kernel::R32(0x49EF6C) == 1, multiply = s.simple[gpu::kMBlendEnable >> 2] && s.simple[gpu::kMSrcBlend >> 2] == 0 &&
                                                              s.simple[gpu::kMDestBlend >> 2] == 0x300;
    if (!s.rt.data && s.zs.data) pass = kShadowMap;
    else if (night && multiply && (((s.vs_handle & 0xFFFF) == 0x42) || (s.textures[0] && !flat))) pass = kStreetShadow;
    else if (pgr2::InWaterReflection(s)) pass = kWater;
    else if (pgr2::g_extra_cube) pass = kCarCubes;
    else if (flat) pass = kHud2d;
    else if (!(s.pass_tag >> 24)) pass = kNoCamera;
    else {
        // the camera's kind when the draw was made (DrawTag, on the title's thread): read here, the camera at 0x3CD804 is
        // whichever the title has reached since, and main view draws were counted as no camera or the mirror now and then
        switch ((s.pass_tag >> 24) - 1) {
        case 0: pass = kMain; break;
        case 1: pass = kMirror; break;
        case 2: pass = kCube; break;
        case 3: pass = kLightPool; break;
        }
    }
    perf::SetPass(pass);
}

// raster_w_world: W-buffered draws take their depth from w at their vertices (gpu::DrawAdjust::raster_w) rather than the pixel
// shader writing it, so early depth tests and hidden surface removal skip the pixels they hide. Between vertices the depth is
// the chord, never nearer than the pixel's own w: long triangles near the camera come out slightly behind where they are, which
// the reflections' small, bent faces do not show (1: the cube, the cars' cubes and the water). 2 adds the race view and its
// mirror (experimental: the reason W is per pixel there was long road triangles reaching the camera). The backend leaves out draws
// with a slope polygon offset (decals)
void RasterW(const gpu::State& s, gpu::DrawAdjust& adjust) {
    if (!pgr2::raster_w_world || s.rs[gpu::kRsZEnable] != 2) return;
    // decided from the draw's own state, never the game's globals: this runs on the render thread, behind the title (reading the
    // game's camera and g_extra_cube here gave main view draws the vertex depth now and then: flicker and odd car paint)
    bool on = (s.pass_tag & (pgr2::kPassTagCube | pgr2::kPassTagCarCube)) || pgr2::InWaterReflection(s);
    if (!on && pgr2::raster_w_world >= 2) on = s.rt.data != 0;  // 2: every other W-buffered draw with a colour target too
    if (on) adjust.raster_w = true;
}

void Filter(const gpu::State& s, gpu::DrawAdjust& adjust) {
    LabelPass(s);
    g_one_shadow.Filter(s);
    pgr2::LensDraw(s, adjust);
    if (adjust.skip || adjust.lens || adjust.motion) return;
    pgr2::WaterDraw(s, adjust);
    if (adjust.skip) return;
    RasterW(s, adjust);
    pgr2::CarReflectionDraw(s, adjust);
    pgr2::CarTraceDraw(s, adjust);
    pgr2::CarSelfShadowDraw(s, adjust);
    pgr2::ConeLightsDraw(s, adjust);
    if (g_trace_shadow) TraceShadow(s);
    if (g_skip_error_material && s.ps && s.simple[gpu::kMPsConstant0 >> 2] == kErrorMagenta) {
        static std::atomic<int> said{0};
        if (said++ < 4) LOGR("pgr2: a draw with PGR2's error material (magenta) left out, vertex shader %08X", s.vs_handle);
        adjust.skip = true;
        return;
    }
    static const bool nearer = [] {
        const char* e = std::getenv("PGR2_SHADOW_NEARER");
        return e && *e == '1';
    }();
    if (nearer) CarShadowNearer(s, adjust);
}

}  // namespace

// called from the game's init (src/common/game_info.cpp): a static initializer here never ran in the Windows exe
void InstallDrawFilter() {
    pgr2::WaterRegisterLog();
    perf::SetPassNames({"other", "main", "mirror", "cube", "car_cubes", "light_pool", "water", "hud_2d", "no_camera", "shadow_map", "street_shadow"});  // Pass, in order
    perf::SetKindNames({"world", "blended", "car", "water", "points", "2d"});                                             // Kind, in order
    perf::SetZoneNames({"game_view", "water_view", "cube_pass", "car_cubes", "flush", "queue_cars", "world_draw", "shadows", "night_pass", "street_light"});  // ZoneId, src/game/perf_zones.h
    // the city (the race's index), a replay (as the pause menu tells one), the view mode, the cars in the race
    // and where the main view's camera is (metres, x and z across, y up) and faces (degrees: heading about y, pitch), to find
    // the places slow frames come from
    perf::SetState({"city", "replay", "view_mode", "cars", "street_shadows", "night_cars", "night_lights", "cubes_rested", "cam_x", "cam_y",
                    "cam_z", "cam_heading", "cam_pitch"}, []() -> std::vector<int64_t> {
        uint32_t shadows = 0, cars = 0, lights = 0;
        pgr2::TakeNightShadowCounts(shadows, cars, lights);
        const int32_t mode = int32_t(kernel::R32(0x383190));
        // read between frames, while the game may be tearing a race down: only what looks like an address in its memory
        const uint32_t cam = g_view_camera.load(std::memory_order_relaxed);
        const uint32_t held = cam ? kernel::R32(cam + 0x10) : 0;
        const uint32_t viewer = held >= 0x10000 && held < 0x4000000 ? held : 0;
        // its place at +0xE0; its view (+0xF0, row vectors) has the direction it faces in its third column
        float place[3] = {}, view[16] = {};
        int64_t heading = -1, pitch = 0;
        if (cam) {
            std::memcpy(place, &kernel::G<uint8_t>(cam + 0xE0), sizeof place);
            std::memcpy(view, &kernel::G<uint8_t>(cam + 0xF0), sizeof view);
            const float fx = view[2], fy = view[6], fz = view[10];
            if (std::isfinite(fx) && std::isfinite(fy) && std::isfinite(fz) && fx * fx + fz * fz > 1e-6f) {
                heading = std::lround(std::atan2(fx, fz) * 57.29578f + 360) % 360;
                pitch = std::lround(std::asin(std::clamp(fy, -1.0f, 1.0f)) * 57.29578f);
            }
            for (float& v : place) v = std::isfinite(v) && std::fabs(v) < 1e7f ? v : 0;
        }
        return {int32_t(kernel::R32(0x38317C)), mode >= 0 && mode < 64 && (kernel::G<uint8_t>(0x34C2B0 + uint32_t(mode) * 0x4C) & 4) ? 1 : 0,
                viewer ? int32_t(kernel::R32(viewer + 0x128)) : -1, int32_t(kernel::R32(0x297390 + 0x0C)), int64_t(shadows), int64_t(cars),
                int64_t(lights), int64_t(pgr2::g_cubes_rested.load(std::memory_order_relaxed)), int64_t(std::lround(place[0])),
                int64_t(std::lround(place[1])), int64_t(std::lround(place[2])), heading, pitch};
    });
    const char* nearer = std::getenv("PGR2_SHADOW_NEARER");
    bool shadow = nearer && *nearer == '1';
    g_skip_error_material = pgr2::dlc;
    const char* trace = std::getenv("PGR2_TRACE_SHADOW");
    g_trace_shadow = trace && *trace == '1';
    perf::g_draw_tag = DrawTag;
    gpu::g_draw_filter = Filter;
    if (shadow) LOGR("pgr2: PGR2_SHADOW_NEARER=1, draw filter installed (car shadow pass nearer)");
    if (g_skip_error_material) LOGR("pgr2: DLC cities on, draws with PGR2's error material are left out");
}
