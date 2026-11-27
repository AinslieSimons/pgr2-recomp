// Baked ambient occlusion for the city (gpu/baked_ao.h, Metal): which draws are the city's static meshes, and which city
// they belong to. Setting baked_ao, percent of the occlusion as baked (0 off).
#include "gpu/baked_ao.h"

#include <algorithm>
#include <mutex>
#include <unordered_set>

#include <cmath>

#include "core/log.h"
#include "draw_world.h"
#include "gpu/shaders.h"
#include "gpu/state.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern uint32_t baked_ao;
bool MainView(const gpu::State& s);  // src/game/car_reflections.cpp

namespace {
constexpr uint32_t kCamera = 0x3CD804;  // the camera being drawn (src/game/draw_filter.cpp)
constexpr uint32_t kCity = 0x38317C;    // the race's city index

}  // namespace

// The city's vertex programs, by their microcode's hash. Their handles are guest addresses and move with the game's memory
// layout: the list was of handles (B1001B61 and its kin) until they had all moved down by 0x400 and no draw matched
// (found 2026-11-25). Hashes read from the draws at the moved handles
bool CityProgram(uint64_t hash) {
    switch (hash) {
        case 0x6FD9949A24871A4Full: case 0x688BF2603729FA17ull: case 0x25D3D2ECF2193F11ull: case 0x543F1DFCC87392EBull:
        case 0xC7FBE3CE58CE965Dull: case 0xB5669124108C79C5ull: case 0x2FFD55A9156D76D5ull: case 0x112F681A61FC4B5Full: return true;
        default: return false;
    }
}

namespace {
// the city's blocks: drawn by these vertex programs with their vertices in world coordinates and never changed (a census
// of the five demos' draws, 2026-11-09). Water (modes 0x64621) and blended draws left out
bool CityDraw(const gpu::State& s) {
    if (!(s.vs_handle & 1) || !s.vs || !CityProgram(s.vs->hash)) return false;
    if (s.rs[gpu::kRsPsTextureModes] == 0x64621 || s.simple[gpu::kMBlendEnable >> 2] || !kernel::R32(kCamera)) return false;
    if (s.vs) {
        static std::unordered_set<uint32_t> told;
        if (told.insert(s.vs_handle).second) LOGR("pgr2: baked ao: city program %08X, microcode hash %016llX", s.vs_handle, (unsigned long long)s.vs->hash);
    }
    gpu::ao::g_scene.store(kernel::R32(kCity) + 1, std::memory_order_relaxed);
    if (gpu::ao::g_want_camera.load(std::memory_order_relaxed) && MainView(s) && gpu::ao::g_want_camera.exchange(false)) {
        // the clip rows and the screen scale and offset (src/game/draw_world.h)
        const int rows[6] = {114, 115, 116, 117, 58, 59};
        for (int r : rows)
            LOGR("pgr2: view camera, city %u: c%d %.9g %.9g %.9g %.9g", kernel::R32(kCity) + 1, r, s.vsc[r][0], s.vsc[r][1], s.vsc[r][2],
                 s.vsc[r][3]);
    }
    return true;
}
}  // namespace

namespace {

// gpu::ao::g_facing for the city: its draws are one sided (D3DRS_CULLMODE), and which way their front winds on screen,
// with the handedness of the camera, says which way it faces in the world
int CityFacing(const gpu::State& s, float viewer[3]) {
    double back[16];
    if (!draw_world::LensInverse(s, back)) return 0;
    for (int i = 0; i < 3; i++) viewer[i] = float(back[i * 4 + 3]);
    const uint32_t cull = s.rs[gpu::kRsCullMode];  // D3DCULL: 0 none, 0x900 clockwise culled, 0x901 counter clockwise
    if (cull != 0x900 && cull != 0x901) return 0;
    // a test triangle ten units ahead, its cross(b - a, c - a) pointing away from the viewer, and how it winds on screen
    const auto& w_row = s.vsc[draw_world::kViewProjection + 3];
    const auto& x_row = s.vsc[draw_world::kViewProjection];
    double ahead[3] = {w_row[0], w_row[1], w_row[2]}, right[3] = {x_row[0], x_row[1], x_row[2]};
    auto unit = [](double* v) {
        const double n = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (!(n > 0)) return false;
        v[0] /= n, v[1] /= n, v[2] /= n;
        return true;
    };
    if (!unit(ahead)) return 0;
    const double along = right[0] * ahead[0] + right[1] * ahead[1] + right[2] * ahead[2];
    for (int i = 0; i < 3; i++) right[i] -= along * ahead[i];
    if (!unit(right)) return 0;
    const double up[3] = {ahead[1] * right[2] - ahead[2] * right[1], ahead[2] * right[0] - ahead[0] * right[2],
                          ahead[0] * right[1] - ahead[1] * right[0]};  // cross(right, up) = ahead
    const auto &k = s.vsc[58], &o = s.vsc[59];
    double at[3][2];
    for (int corner = 0; corner < 3; corner++) {
        double p[3], h[3] = {};
        for (int i = 0; i < 3; i++) p[i] = viewer[i] + 10 * ahead[i] + (corner == 1 ? right[i] : corner == 2 ? up[i] : 0.0);
        const int rows[3] = {0, 1, 3};
        for (int r = 0; r < 3; r++) {
            const auto& c = s.vsc[draw_world::kViewProjection + size_t(rows[r])];
            h[r] = c[0] * p[0] + c[1] * p[1] + c[2] * p[2] + c[3];
        }
        if (!(h[2] > 0)) return 0;
        at[corner][0] = h[0] / h[2] * k[0] + o[0], at[corner][1] = h[1] / h[2] * k[1] + o[1];
    }
    // y down the screen: a positive area winds clockwise to the eye
    const bool seen_clockwise = (at[1][0] - at[0][0]) * (at[2][1] - at[0][1]) - (at[1][1] - at[0][1]) * (at[2][0] - at[0][0]) > 0;
    // from the side cross() points to, that is the other way about
    const bool cross_side_clockwise = !seen_clockwise;
    const bool front_clockwise = cull == 0x901;
    return cross_side_clockwise == front_clockwise ? 1 : -1;
}

}  // namespace

void SetBakedAo(uint32_t percent) {
    baked_ao = std::min<uint32_t>(percent, 100);
    gpu::ao::g_strength.store(float(baked_ao) / 100.0f, std::memory_order_relaxed);
}

void InstallBakedAo() {
    gpu::ao::g_eligible = CityDraw;
    gpu::ao::g_facing = CityFacing;
    SetBakedAo(baked_ao);
}

}  // namespace pgr2
