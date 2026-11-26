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
#include <array>
#include <atomic>
#include <chrono>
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
// A prop is a mesh at a place, the place read from the draw's constants a little differently from frame to frame: within
// kSamePlace it is the same one. It casts once it has been seen there again kSettle seconds on, so what moves (never
// twice in one place so far apart) stays out; one not seen again within kForget seconds is forgotten
constexpr float kSamePlace = 0.25f, kCell = 0.5f;
constexpr double kSettle = 0.5, kForget = 5.0;
// the map is drawn around a place ahead of the viewer: this far for each unit of zoom (the cotangent of half the view's
// width; a replay's long lens is near 20), at least and at most so far
constexpr float kAheadPerZoom = 30.0f, kAheadLeast = 30.0f, kAheadMost = 120.0f;
// the trees, trunks and leaves, drawn through SetVertexShaderInput with no alpha test (told apart on screen by view 12,
// 2026-11-26): the game's own tree shade is a layer over the road, so they cast nothing here
constexpr uint64_t kTreeProgram = 0xEF731346A747B5C1ull;
// one prop triangle for a kPatch cube, a facing (to about 40 degrees) and a size: copies that got past the rules on
// places cannot fill the layer
constexpr float kPatch = 0.15f;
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
    draw_world::City city;
    float rows[16] = {};
    uint8_t view[64] = {};
    std::unordered_set<uint64_t> seen;  // the city's meshes read
    struct Prop {
        uint32_t mesh;
        float at[3];
        double first, last;
        bool cast;
    };
    std::unordered_map<uint64_t, std::vector<Prop>> props;  // by mesh and the kCell cube its place is in
    std::unordered_set<uint64_t> patches;  // the prop triangles held (kPatch)
    // by mesh, since the scene began, for the report: what fills the layer
    struct Model {
        uint64_t program = 0;
        uint32_t places = 0, kept = 0, drawn = 0, count = 0, modes = 0;
        std::vector<std::array<float, 3>> at;  // the first places
    };
    std::unordered_map<uint32_t, Model> models;
    // since the last report
    uint32_t repeats = 0, added = 0, unplaced = 0, forgotten = 0;
    double report = 0, swept = 0;
} g;

uint64_t CellKey(uint32_t mesh, int x, int y, int z) {
    const int32_t k[4] = {int32_t(mesh), x, y, z};
    return gpu::Hash(k, sizeof k);
}

// whether this sight of a prop is the one it starts casting at
bool Settled(uint32_t mesh, const float at[3], double now) {
    const int cell[3] = {int(std::floor(at[0] / kCell)), int(std::floor(at[1] / kCell)), int(std::floor(at[2] / kCell))};
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            for (int z = -1; z <= 1; z++) {
                auto it = g.props.find(CellKey(mesh, cell[0] + x, cell[1] + y, cell[2] + z));
                if (it == g.props.end()) continue;
                for (auto& prop : it->second) {
                    const float d[3] = {prop.at[0] - at[0], prop.at[1] - at[1], prop.at[2] - at[2]};
                    if (prop.mesh != mesh || d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > kSamePlace * kSamePlace) continue;
                    prop.last = now;
                    if (prop.cast || now - prop.first < kSettle) return false;
                    return prop.cast = true;
                }
            }
    g.props[CellKey(mesh, cell[0], cell[1], cell[2])].push_back({mesh, {at[0], at[1], at[2]}, now, now, false});
    return false;
}

void Tidy(double now) {
    if (now - g.swept >= kForget) {
        g.swept = now;
        for (auto it = g.props.begin(); it != g.props.end();) {
            g.forgotten += uint32_t(std::erase_if(it->second, [&](const auto& prop) { return !prop.cast && now - prop.last > kForget; }));
            it = it->second.empty() ? g.props.erase(it) : std::next(it);
        }
    }
    if (now - g.report >= 30) {
        g.report = now;
        LOGR("sun shadows: props since the last report: %u started casting, %u forgotten unsettled, %u draws whose place was not read, %u repeated triangles left out",
             g.added, g.forgotten, g.unplaced, g.repeats);
        g.added = g.forgotten = g.unplaced = g.repeats = 0;
        std::vector<std::pair<uint32_t, const std::remove_reference_t<decltype(g)>::Model*>> top;
        uint64_t all = 0;
        for (const auto& [mesh, model] : g.models) top.emplace_back(model.kept, &model), all += model.kept;
        std::sort(top.begin(), top.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        LOGR("sun shadows: %zu prop meshes hold %llu triangles; the most:", g.models.size(), (unsigned long long)all);
        for (size_t i = 0; i < top.size() && i < 6; i++) {
            const auto& m = *top[i].second;
            // how far each of the first places lies from its nearest other
            std::vector<float> gaps;
            for (size_t a = 0; a < m.at.size(); a++) {
                float best = 1e30f;
                for (size_t b = 0; b < m.at.size(); b++)
                    if (a != b) {
                        float d2 = 0;
                        for (int r = 0; r < 3; r++) d2 += (m.at[a][r] - m.at[b][r]) * (m.at[a][r] - m.at[b][r]);
                        best = std::min(best, d2);
                    }
                if (m.at.size() > 1) gaps.push_back(std::sqrt(best));
            }
            std::sort(gaps.begin(), gaps.end());
            LOGR("sun shadows:   program %016llX, %u vertices, modes %05X: %u places, %u triangles kept of %u drawn, nearest other place median %.2f m",
                 (unsigned long long)m.program, m.count, m.modes, m.places, m.kept, m.drawn, gaps.empty() ? 0.0f : gaps[gaps.size() / 2]);
        }
    }
}

using draw_world::LensInverse;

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
        if (scene != g.scene) g.scene = scene, g.seen.clear(), g.props.clear(), g.patches.clear(), g.models.clear();
        gpu::sun::SetScene(scene);
        float rows[16];
        for (int r = 0; r < 4; r++) std::memcpy(rows + r * 4, s.vsc[draw_world::kViewProjection + size_t(r)].data(), 16);
        if (!g.have || std::memcmp(rows, g.rows, sizeof rows)) {
            g.have = g.city.Set(s);
            std::memcpy(g.rows, rows, sizeof rows);
            float travel[3], eye[3];
            std::memcpy(travel, &kernel::G<uint8_t>(kSunDirection), 12);
            // not c126, the eye of the programs that reflect: others leave in it whatever the last user wrote
            if (g.have) {
                const double* lens = g.city.back;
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
        if (!s.input_active || car || !(s.vs_handle & 1) || (s.vs && s.vs->hash == kTreeProgram) || s.simple[gpu::kMBlendEnable >> 2] || s.simple[gpu::kMAlphaTestEnable >> 2] ||
            !s.simple[gpu::kMZWriteEnable >> 2] || !g.have || std::memcmp(g.view, view, 64))
            return;
    }
    if (prim < 5 || !g.scene) return;
    float world[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    if (!city && !draw_world::ObjectWorld(s, g.city, world)) {
        g.unplaced++;
        return;
    }

    const auto& streams = s.input_active ? s.input_streams : s.streams;
    struct {
        uint32_t data[3], indices, count, base, prim, start, vs;
    } mesh{};
    for (int i = 0; i < 3; i++) mesh.data[i] = streams[size_t(i)].vb ? R32(streams[size_t(i)].vb + 4) : 0;
    mesh.indices = indices ? uint32_t(indices - kernel::g_base) : 0;
    mesh.count = count, mesh.base = s.base_vertex, mesh.prim = prim, mesh.start = indices ? 0 : start, mesh.vs = s.vs_handle;
    const uint32_t key = uint32_t(gpu::Hash(&mesh, sizeof mesh));
    std::remove_reference_t<decltype(g)>::Model* model = nullptr;
    if (city) {
        if (!g.seen.insert(key).second) return;  // in the world already: once
    } else {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        Tidy(now);
        const float at[3] = {world[3], world[7], world[11]};
        if (!Settled(key, at, now)) return;
        g.added++;
        model = &g.models[key];
        model->program = s.vs ? s.vs->hash : 0, model->count = count, model->modes = s.rs[gpu::kRsPsTextureModes];
        model->places++;
        if (model->at.size() < 128) model->at.push_back({at[0], at[1], at[2]});
    }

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
        if (!city) {
            if (model) model->drawn++;
            float longest = 0;
            for (int k = 0; k < 3; k++) {
                float d2 = 0;
                for (int r = 0; r < 3; r++) d2 += (v[(k + 1) % 3 * 3 + r] - v[k * 3 + r]) * (v[(k + 1) % 3 * 3 + r] - v[k * 3 + r]);
                longest = std::max(longest, d2);
            }
            // either winding is the one face
            const float way = n[0] + n[1] * 1.01f + n[2] * 1.02f < 0 ? -1.5f / len : 1.5f / len;
            int32_t patch[7];
            for (int r = 0; r < 3; r++) {
                patch[r] = int32_t(std::lround((v[r] + v[3 + r] + v[6 + r]) / 3 / kPatch));
                patch[3 + r] = int32_t(std::lround(n[r] * way));
            }
            patch[6] = int32_t(std::lround(std::sqrt(longest) / (2 * kPatch)));
            if (!g.patches.insert(gpu::Hash(patch, sizeof patch)).second) {
                g.repeats++;
                continue;
            }
        }
        if (model) model->kept++;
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
    float lens[16];
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) lens[r * 4 + c] = s.vsc[draw_world::kViewProjection + size_t(r == 2 ? 3 : r)][size_t(c)];
    lens[12] = k[0], lens[13] = k[1], lens[14] = o[0], lens[15] = o[1];
    gpu::sun::SetLens(lens);
    adjust.sun_receive = true;
}

// after InstallLightExport: the census hook is shared with it
void InstallSunShadows() {
    g_next_census = gpu::g_draw_census;
    gpu::g_draw_census = Census;
}

}  // namespace pgr2
#endif
