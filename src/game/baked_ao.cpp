// Baked ambient occlusion for the city (gpu/baked_ao.h, Metal): which draws are the city's static meshes, and which city
// they belong to. Setting baked_ao, percent of the occlusion as baked (0 off).
#include "gpu/baked_ao.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <unordered_set>

#include <chrono>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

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
constexpr uint32_t kNight = 0x383188;   // 1: the city's night set is loaded
constexpr uint32_t kWeather = 0x383184;  // 2: rain or overcast, the overcast set by day

// the scene of the race's city and set (day, overcast or night: different geometry and lamps, a bake of its own each): the
// city's index plus one, and 0x100 for overcast or 0x200 for night, as the files are named (tools/aobake/city.sh)
uint32_t CityScene() {
    const uint32_t set = kernel::R32(kNight) == 1 ? 2 : kernel::R32(kWeather) == 2 ? 1 : 0;
    return (kernel::R32(kCity) + 1) | set << 8;
}

// what the shader does with the lamps' light (gpu::ao::g_lamp_*): one look by day and in rain, one at night, the race's
// own in force. keep, boost, focus, shadow (by day none: the look chosen there was without; at night a first guess)
std::atomic<float> g_looks[2][4] = {{1.0f, 2.0f, 1.0f, 0.0f}, {1.0f, 0.5f, 1.0f, 1.0f}};
std::atomic<int> g_look{0};  // 0 day and rain, 1 night

void UseLook() {
    const auto& l = g_looks[g_look.load(std::memory_order_relaxed)];
    gpu::ao::g_lamp_keep = l[0].load(), gpu::ao::g_lamp_boost = l[1].load(), gpu::ao::g_lamp_focus = l[2].load();
    gpu::ao::g_lamp_shadow = l[3].load();
}
}  // namespace

void SetLampLook(bool night, const float look[4]) {
    for (int i = 0; i < 4; i++) g_looks[night][i] = look[i];
    UseLook();
}

void GetLampLook(bool night, float out[4]) {
    for (int i = 0; i < 4; i++) out[i] = g_looks[night][i].load();
}

// The city's vertex programs, by their microcode's hash. Their handles are guest addresses and move with the game's memory
// layout: the list was of handles (B1001B61 and its kin) until they had all moved down by 0x400 and no draw matched
// (found 2026-11-25). Hashes read from the draws at the moved handles.
// The first eight were found by day. Night draws most of its city by others, found 2026-11-27 by matching every solid
// draw of the five demos, by day, at night and in rain, against the cities' pak files: these draw their pieces (92 to
// 100% of their draws matched), and with them the list takes all but a trace of what is drawn of the files
bool CityProgram(uint64_t hash) {
    switch (hash) {
        case 0x6FD9949A24871A4Full: case 0x688BF2603729FA17ull: case 0x25D3D2ECF2193F11ull: case 0x543F1DFCC87392EBull:
        case 0xC7FBE3CE58CE965Dull: case 0xB5669124108C79C5ull: case 0x2FFD55A9156D76D5ull: case 0x112F681A61FC4B5Full:
        case 0x333794E5C9744A29ull: case 0x5A0A327CD4ED5E8Dull: case 0x246FA498A1EFBB01ull: case 0x27396AAD136FAA6Bull:  // night
        case 0x67232F9D1A029343ull:  // night and rain
        case 0x82694B5E1AB423FDull:  // day and rain
            return true;
        default: return false;
    }
}

namespace {
// the city's blocks: drawn by these vertex programs with their vertices in world coordinates and never changed (a census
// of the five demos' draws, 2026-11-09). Water (modes 0x64621) and blended draws left out
bool CityDraw(const gpu::State& s);

// Still props (gpu::ao::g_prop): the same draws the sun casters take (src/game/sun_casters.cpp), by the same rules.
// Opaque, depth writing, drawn through SetVertexShaderInput in the main view, not a car, not a tree (their shade is the
// game's own and their leaves are cut out). A prop's place comes from its constants against this frame's city camera, a
// little differently from frame to frame: a mesh within kSamePlace of where it was is the same one, and it counts once
// seen there again kSettle seconds on, so what moves stays out. What settles keeps its first transform
constexpr uint32_t kCamKind = 0x40, kCamView = 0xF0;  // in the camera: kind 0 the main view
constexpr uint64_t kTreeProgram = 0xEF731346A747B5C1ull;
constexpr float kSamePlace = 0.25f, kCell = 0.5f;
constexpr double kSettle = 0.5, kForget = 5.0;

struct Placed {
    uint64_t mesh;
    float world[12];
    double first, last;
    uint32_t id;           // 0 not settled
    uint32_t provisional;  // gpu::ao::kProvisional's id until it is, 0 none
};
// on the thread that issues draws
struct {
    uint32_t scene = 0;
    bool have = false;
    draw_world::City city;
    float rows[16] = {};
    uint8_t view[64] = {};
    std::unordered_map<uint64_t, std::vector<Placed>> places;  // by mesh and the kCell cube its place is in
    uint32_t ids = 0;
    double swept = 0;
} props;

// the camera of the main view's city draws, against which props are placed
void SeeCity(const gpu::State& s) {
    const uint32_t camera = kernel::R32(kCamera);
    if (!camera || kernel::R32(camera + kCamKind) != 0 || !MainView(s)) return;
    float rows[16];
    for (int r = 0; r < 4; r++) std::memcpy(rows + r * 4, s.vsc[draw_world::kViewProjection + size_t(r)].data(), 16);
    if (!props.have || std::memcmp(rows, props.rows, sizeof rows)) {
        props.have = props.city.Set(s);
        std::memcpy(props.rows, rows, sizeof rows);
    }
    std::memcpy(props.view, &kernel::G<uint8_t>(camera + kCamView), 64);
}

uint64_t CellKey(uint64_t mesh, int x, int y, int z) {
    const uint64_t k[4] = {mesh, uint64_t(int64_t(x)), uint64_t(int64_t(y)), uint64_t(int64_t(z))};
    return gpu::Hash(k, sizeof k);
}

uint32_t PropDraw(const gpu::State& s, uint64_t mesh, float world[12]) {
    const uint32_t camera = kernel::R32(kCamera), modes = s.rs[gpu::kRsPsTextureModes];
    const bool car = modes == 0x8401 || modes == 0x8421 || modes == 0x8021 || modes == 0x0421;
    if (!camera || kernel::R32(camera + kCamKind) != 0 || !props.have || car || modes == 0x64621 || !s.vs || s.vs->hash == kTreeProgram ||
        s.simple[gpu::kMBlendEnable >> 2] || s.simple[gpu::kMAlphaTestEnable >> 2] || !s.simple[gpu::kMZWriteEnable >> 2] ||
        std::memcmp(props.view, &kernel::G<uint8_t>(camera + kCamView), 64) || !MainView(s))
        return 0;
    float now_at[12];
    if (!draw_world::ObjectWorld(s, props.city, now_at)) return 0;
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (now - props.swept >= kForget) {
        props.swept = now;
        for (auto it = props.places.begin(); it != props.places.end();) {
            std::erase_if(it->second, [&](const Placed& p) { return !p.id && now - p.last > kForget; });
            it = it->second.empty() ? props.places.erase(it) : std::next(it);
        }
    }
    const float at[3] = {now_at[3], now_at[7], now_at[11]};
    const int cell[3] = {int(std::floor(at[0] / kCell)), int(std::floor(at[1] / kCell)), int(std::floor(at[2] / kCell))};
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            for (int z = -1; z <= 1; z++) {
                auto it = props.places.find(CellKey(mesh, cell[0] + x, cell[1] + y, cell[2] + z));
                if (it == props.places.end()) continue;
                for (Placed& p : it->second) {
                    if (p.mesh != mesh) continue;
                    // the same place, and turned the same way (a thing spinning where it stands is another)
                    float moved = 0, turned = 0, size = 0;
                    for (int r = 0; r < 3; r++) {
                        moved += (p.world[r * 4 + 3] - at[r]) * (p.world[r * 4 + 3] - at[r]);
                        for (int c = 0; c < 3; c++) {
                            turned += (p.world[r * 4 + c] - now_at[r * 4 + c]) * (p.world[r * 4 + c] - now_at[r * 4 + c]);
                            size += p.world[r * 4 + c] * p.world[r * 4 + c];
                        }
                    }
                    if (moved > kSamePlace * kSamePlace || turned > 0.01f * size) continue;
                    p.last = now;
                    if (!p.id) {
                        if (now - p.first < kSettle) {
                            if (!gpu::ao::g_whole.load(std::memory_order_relaxed)) return 0;
                            std::memcpy(world, p.world, sizeof p.world);
                            return p.provisional;
                        }
                        p.id = ++props.ids;
                    }
                    std::memcpy(world, p.world, sizeof p.world);
                    return p.id;
                }
            }
    Placed p{mesh, {}, now, now, 0, 0};
    std::memcpy(p.world, now_at, sizeof p.world);
    // a scene baked whole shows a still prop its occlusion at once: it need not be seen to stay first
    if (gpu::ao::g_whole.load(std::memory_order_relaxed)) p.provisional = ++props.ids | gpu::ao::kProvisional;
    props.places[CellKey(mesh, cell[0], cell[1], cell[2])].push_back(p);
    if (!p.provisional) return 0;
    std::memcpy(world, p.world, sizeof p.world);
    return p.provisional;
}

bool CityDraw(const gpu::State& s) {
    if (!(s.vs_handle & 1) || !s.vs || !CityProgram(s.vs->hash)) return false;
    if (s.rs[gpu::kRsPsTextureModes] == 0x64621 || s.simple[gpu::kMBlendEnable >> 2] || !kernel::R32(kCamera)) return false;
    if (s.vs) {
        static std::unordered_set<uint32_t> told;
        if (told.insert(s.vs_handle).second) LOGR("pgr2: baked ao: city program %08X, microcode hash %016llX", s.vs_handle, (unsigned long long)s.vs->hash);
    }
    const uint32_t scene = CityScene();
    if (scene != props.scene) {
        props.scene = scene, props.have = false, props.places.clear();  // ids go on rising
        g_look = (scene >> 8) == 2;
        UseLook();
    }
    SeeCity(s);
    gpu::ao::g_scene.store(scene, std::memory_order_relaxed);
    return true;
}
}  // namespace

namespace {

// by the draw's camera: where it sees from (viewer), and how a triangle seen from the side its cross(b - a, c - a)
// points to winds on screen (+1 clockwise, -1 counter clockwise, 0 not known), which goes by the camera's handedness
int CrossWinding(const gpu::State& s, float viewer[3]) {
    double back[16];
    if (!draw_world::LensInverse(s, back)) return 0;
    for (int i = 0; i < 3; i++) viewer[i] = float(back[i * 4 + 3]);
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
    return seen_clockwise ? -1 : 1;
}

// gpu::ao::g_facing for the city: most of its draws are one sided (D3DRS_CULLMODE), and which way their front winds on
// screen says which way they face. Guard rails are sheets drawn from both sides
int CityFacing(const gpu::State& s, float viewer[3]) {
    const int winding = CrossWinding(s, viewer);
    const uint32_t cull = s.rs[gpu::kRsCullMode];  // D3DCULL: 0 none, 0x900 clockwise culled, 0x901 counter clockwise
    if (!winding || (cull != 0x900 && cull != 0x901)) return 0;
    const bool front_clockwise = cull == 0x901;
    return (winding > 0) == front_clockwise ? 1 : -1;
}

bool CityCrossClockwise(const gpu::State& s) {
    float viewer[3];
    return CrossWinding(s, viewer) > 0;
}

}  // namespace

void SetBakedAo(uint32_t percent) {
    baked_ao = std::min<uint32_t>(percent, 100);
    gpu::ao::g_strength.store(float(baked_ao) / 100.0f, std::memory_order_relaxed);
}

void InstallBakedAo() {
    gpu::ao::g_eligible = CityDraw;
    gpu::ao::g_facing = CityFacing;
    gpu::ao::g_cross_clockwise = CityCrossClockwise;
    gpu::ao::g_prop = PropDraw;
    // where the bake has the lamps' light (tools/aobake --lamps), by day as chosen by eye in a Chicago tunnel: all of the
    // occlusion's darkening given back where the light is full, and three times as bright there. At night, where the city's
    // painted light already shows its lamps and the bake has two thousand of them, much gentler: half as bright again
    UseLook();
    SetBakedAo(baked_ao);
}

}  // namespace pgr2
