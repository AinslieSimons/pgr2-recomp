// Baked ambient occlusion for the city (gpu/baked_ao.h, Metal): which draws are the city's static meshes, and which city
// they belong to. Setting baked_ao, percent of the occlusion as baked (0 off).
#include "gpu/baked_ao.h"

#include <algorithm>
#include <mutex>
#include <unordered_set>

#include "core/log.h"
#include "gpu/shaders.h"
#include "gpu/state.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern uint32_t baked_ao;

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
    return true;
}
}  // namespace

void SetBakedAo(uint32_t percent) {
    baked_ao = std::min<uint32_t>(percent, 100);
    gpu::ao::g_strength.store(float(baked_ao) / 100.0f, std::memory_order_relaxed);
}

void InstallBakedAo() {
    gpu::ao::g_eligible = CityDraw;
    SetBakedAo(baked_ao);
}

}  // namespace pgr2
