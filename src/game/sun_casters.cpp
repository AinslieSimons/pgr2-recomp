// New sun shadows on the city (gpu/sun_shadow.h, Metal; off unless the lighting tune file's "sun" sets a strength): what
// casts them and which draws take them. Day and clear weather only.
//
// Casters, gathered from the main view's draws as they are first seen. Held (the game's own light holds their shadows):
// the city's opaque meshes, steep triangles alone, so the ground does not shade itself. New: opaque props drawn through
// SetVertexShaderInput. Left out of both: alpha tested and blended draws, so leaves and fences cast nothing yet, and the
// game's own tree shade, a blended city layer over the road, stays as it is.
#include "gpu/state.h"
#ifndef __APPLE__  // the maps are the Metal renderer's
namespace pgr2 {
void SunShadowDraw(const gpu::State&, gpu::DrawAdjust&) {}
void InstallSunShadows() {}
}  // namespace pgr2
#else
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/log.h"
#include "draw_world.h"
#include "gpu/shaders.h"
#include "gpu/state.h"
#include "gpu/sun_shadow.h"
#include "gpu/vertex.h"
#include "kernel/kernel.h"

namespace pgr2 {
bool DrawingWaterReflection();       // src/game/planar_water.cpp
bool CityProgram(uint64_t hash);     // src/game/baked_ao.cpp
bool MainView(const gpu::State& s);  // src/game/car_reflections.cpp

namespace {
using kernel::R32;

constexpr uint32_t kCamera = 0x3CD804, kCamKind = 0x40, kCamView = 0xF0;  // the camera being drawn; kind 0 the main view
constexpr uint32_t kCity = 0x38317C, kNight = 0x49EF6C, kWeather = 0x383184;
constexpr uint32_t kSunDirection = 0x49EE8C;  // the way its light travels
constexpr int kScale = 58, kOffset = 59;
constexpr uint32_t kWaterModes = 0x64621;
// a mesh at ever new places is moving, or its place is read a little differently each time: its first places only. Known
// short: a model repeated along a street loses its later places (412 models passed 32 in a demo run), while 4096 filled
// the layer's 2 million triangles
constexpr uint32_t kTransformsPerMesh = 32;
// the map is drawn around a place ahead of the viewer: this far for each unit of zoom (the cotangent of half the view's
// width; a replay's long lens is near 20), at least and at most so far
constexpr float kAheadPerZoom = 30.0f, kAheadLeast = 30.0f, kAheadMost = 120.0f;
constexpr float kSteep = 0.7f;  // a held caster's triangle: its normal's |y| below this

void (*g_next_census)(const gpu::State&, uint32_t, uint32_t, uint32_t, const uint8_t*) = nullptr;

bool OpaqueCity(const gpu::State& s) {
    return (s.vs_handle & 1) && s.vs && !s.input_active && CityProgram(s.vs->hash) && s.rs[gpu::kRsPsTextureModes] != kWaterModes &&
           !s.simple[gpu::kMBlendEnable >> 2];
}

// on the thread that issues draws
struct {
    uint32_t scene = 0;
    bool have = false;
    double inverse[16] = {};
    float rows[16] = {};
    uint8_t view[64] = {};
    std::unordered_set<uint64_t> seen;
    std::unordered_map<uint32_t, uint32_t> transforms;
} g;

// the inverse of the matrix whose rows are the city's c114, c115, c117 (a place to the program's x, y and w) and 0 0 0 1:
// its last column is the viewer's place, where all three are 0
bool LensInverse(const gpu::State& s, double back[16]) {
    double rows[16] = {};
    const int from[3] = {0, 1, 3};
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) rows[r * 4 + c] = s.vsc[draw_world::kViewProjection + size_t(from[r])][size_t(c)];
    rows[15] = 1;
    return draw_world::Invert(rows, back);
}

void Collect(const gpu::State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices) {
    const uint32_t camera = R32(kCamera);
    if (!camera || R32(camera + kCamKind) != 0 || DrawingWaterReflection() || !s.rt.data) return;
    const bool city = OpaqueCity(s);
    if (R32(kNight) == 1 || R32(kWeather) != 0) {
        if (city) gpu::sun::SetScene(0);
        return;
    }
    const uint8_t* view = &kernel::G<uint8_t>(camera + kCamView);
    if (city) {
        const uint32_t scene = R32(kCity) + 1;
        if (scene != g.scene) g.scene = scene, g.seen.clear(), g.transforms.clear();
        gpu::sun::SetScene(scene);
        float rows[16];
        for (int r = 0; r < 4; r++) std::memcpy(rows + r * 4, s.vsc[draw_world::kViewProjection + size_t(r)].data(), 16);
        if (!g.have || std::memcmp(rows, g.rows, sizeof rows)) {
            double m[16];
            for (int i = 0; i < 16; i++) m[i] = rows[i];
            g.have = draw_world::Invert(m, g.inverse);
            std::memcpy(g.rows, rows, sizeof rows);
            float travel[3], eye[3];
            std::memcpy(travel, &kernel::G<uint8_t>(kSunDirection), 12);
            // not c126, the eye of the programs that reflect: others leave in it whatever the last user wrote
            double lens[16];
            if (LensInverse(s, lens)) {
                // ahead of the viewer, further the longer the lens: a replay's cameras watch from far off
                auto length = [&](int row) { return std::sqrt(rows[row * 4] * rows[row * 4] + rows[row * 4 + 1] * rows[row * 4 + 1] + rows[row * 4 + 2] * rows[row * 4 + 2]); };
                const float w = length(3), zoom = w > 0 ? length(0) / w : 1.0f;
                const float ahead = std::clamp(kAheadPerZoom * zoom, kAheadLeast, kAheadMost);
                for (int i = 0; i < 3; i++) eye[i] = float(lens[i * 4 + 3]) + (w > 0 ? rows[12 + i] / w * ahead : 0.0f);
                gpu::sun::SetView(travel, eye);
            }
        }
        std::memcpy(g.view, view, 64);
    } else {
        // a prop: opaque, input bound, its place known against this frame's city draws
        const uint32_t modes = s.rs[gpu::kRsPsTextureModes];
        const bool car = modes == 0x8401 || modes == 0x8421 || modes == 0x8021 || modes == 0x0421;
        if (!s.input_active || car || !(s.vs_handle & 1) || s.simple[gpu::kMBlendEnable >> 2] || s.simple[gpu::kMAlphaTestEnable >> 2] ||
            !s.simple[gpu::kMZWriteEnable >> 2] || !g.have || std::memcmp(g.view, view, 64))
            return;
    }
    if (prim < 5 || !g.scene) return;
    float world[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    if (!city && !draw_world::ObjectWorld(s, g.inverse, world)) return;

    const auto& streams = s.input_active ? s.input_streams : s.streams;
    struct {
        uint32_t data[3], indices, count, base, prim, start, vs;
    } mesh{};
    for (int i = 0; i < 3; i++) mesh.data[i] = streams[size_t(i)].vb ? R32(streams[size_t(i)].vb + 4) : 0;
    mesh.indices = indices ? uint32_t(indices - kernel::g_base) : 0;
    mesh.count = count, mesh.base = s.base_vertex, mesh.prim = prim, mesh.start = indices ? 0 : start, mesh.vs = s.vs_handle;
    // the same mesh at the same place once: to 10 cm, and a hundredth in the turn and scale
    struct {
        uint32_t key;
        int32_t at[12];
    } place{};
    place.key = uint32_t(gpu::Hash(&mesh, sizeof mesh));
    for (int i = 0; i < 12; i++) place.at[i] = int32_t(std::lround(world[i] * (i % 4 == 3 ? 10.0f : 100.0f)));
    if (!g.seen.insert(gpu::Hash(&place, sizeof place)).second) return;
    if (!city && ++g.transforms[place.key] > kTransformsPerMesh) return;

    static std::vector<float> xyz, out;
    xyz.clear(), out.clear();
    if (!gpu::DrawTriangles(s, prim, start, count, indices, 0, xyz, true)) return;
    for (size_t t = 0; t + 9 <= xyz.size(); t += 9) {
        float v[9];
        for (int k = 0; k < 3; k++) {
            const float* p = &xyz[t + size_t(k) * 3];
            for (int r = 0; r < 3; r++) v[k * 3 + r] = world[r * 4] * p[0] + world[r * 4 + 1] * p[1] + world[r * 4 + 2] * p[2] + world[r * 4 + 3];
        }
        const float a[3] = {v[3] - v[0], v[4] - v[1], v[5] - v[2]}, b[3] = {v[6] - v[0], v[7] - v[1], v[8] - v[2]};
        const float n[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
        const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (!(len > 1e-6f) || (city && std::fabs(n[1]) > kSteep * len)) continue;  // strip joins, and the ground
        out.insert(out.end(), v, v + 9);
    }
    if (!out.empty()) gpu::sun::AddCasters(g.scene, city ? gpu::sun::kHeld : gpu::sun::kNew, out.data(), out.size());
}

void Census(const gpu::State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices) {
    if (g_next_census) g_next_census(s, prim, start, count, indices);
    if (gpu::sun::g_strength.load(std::memory_order_relaxed) > 0) Collect(s, prim, start, count, indices);
}

}  // namespace

// the draw filter (src/game/draw_filter.cpp), on the render thread: an opaque city draw of the main view takes the sun's
// shadows. Decided from the draw's own state; the maps are only there by day
void SunShadowDraw(const gpu::State& s, gpu::DrawAdjust& adjust) {
    if (gpu::sun::g_strength.load(std::memory_order_relaxed) <= 0 || !OpaqueCity(s) || !MainView(s)) return;
    // the pixel's place in the world, from (x w, y w, w, 1): the program's pixel is (X k + o W) / W with X, Y, W the
    // rows c114, c115, c117 times the place
    const auto &k = s.vsc[kScale], &o = s.vsc[kOffset];
    if (k[0] == 0 || k[1] == 0) return;
    double back[16], unscale[16] = {1 / double(k[0]), 0, -double(o[0]) / k[0], 0,  //
                                                  0, 1 / double(k[1]), -double(o[1]) / k[1], 0,  //
                                                  0, 0, 1, 0,                                    //
                                                  0, 0, 0, 1};
    if (!LensInverse(s, back)) return;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) {
            double v = 0;
            for (int i = 0; i < 4; i++) v += back[r * 4 + i] * unscale[i * 4 + c];
            adjust.sun_from[r * 4 + c] = float(v);
        }
    adjust.sun_receive = true;
}

// after InstallLightExport: the census hook is shared with it
void InstallSunShadows() {
    g_next_census = gpu::g_draw_census;
    gpu::g_draw_census = Census;
}

}  // namespace pgr2
#endif
