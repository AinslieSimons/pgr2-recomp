// Lighting export (testing, PGR2_LIGHT_EXPORT=folder): the draws of a race's main view, each unique one once, with world
// positions and vertex colours, for the offline check of which shadows the game's baked light holds. The file format is
// tools/lighting/FORMAT.md. The files hold the game's geometry: keep them local.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/log.h"
#include "gpu/shaders.h"
#include "gpu/state.h"
#include "gpu/texture.h"
#include "gpu/vertex.h"
#include "kernel/kernel.h"

namespace pgr2 {
bool DrawingWaterReflection();  // src/game/planar_water.cpp
bool CityProgram(uint64_t hash);  // src/game/baked_ao.cpp

namespace {
using kernel::R32;

constexpr uint32_t kCamera = 0x3CD804, kCamKind = 0x40, kCamView = 0xF0;  // the camera being drawn; kind 0 the main view
constexpr uint32_t kCity = 0x38317C, kNight = 0x49EF6C, kWeather = 0x383184;
constexpr uint32_t kSunDirection = 0x49EE8C, kSunColour = 0x49EEA8, kAmbient = 0x49EEAC;
constexpr uint32_t kViewProjection = 114;  // c114 to c117: dp4 rows, position to clip

enum : uint32_t { kCityFlag = 1, kInput = 2, kAlphaTest = 4, kBlend = 8, kZWrite = 16, kColour = 32, kWorld = 64, kCar = 128 };
constexpr uint32_t kTransformsPerMesh = 32, kRecordsPerProgram = 40000;
constexpr uint64_t kFileLimit = uint64_t(1500) << 20;

struct File {
    std::FILE* f = nullptr;
    uint64_t bytes = 0, records = 0, triangles = 0, unread = 0;
    std::unordered_set<uint64_t> seen;
    std::unordered_map<uint32_t, uint32_t> transforms, programs;
};
std::string g_folder;
std::map<std::tuple<uint32_t, uint32_t, uint32_t>, File> g_files;

// the main view's city view-projection, from the last city draw, and the camera's view then: another view since (the next
// frame's, the camera moved) makes it stale
struct {
    bool have = false;
    double inverse[16] = {};
    float rows[16] = {};
    uint8_t view[64] = {};
} g_city;

bool Invert(const double* m, double* out) {
    double a[4][8] = {};
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) a[r][c] = m[r * 4 + c];
        a[r][4 + r] = 1;
    }
    for (int c = 0; c < 4; c++) {
        int p = c;
        for (int r = c + 1; r < 4; r++)
            if (std::fabs(a[r][c]) > std::fabs(a[p][c])) p = r;
        if (std::fabs(a[p][c]) < 1e-12) return false;
        if (p != c)
            for (int k = 0; k < 8; k++) std::swap(a[p][k], a[c][k]);
        const double d = a[c][c];
        for (int k = 0; k < 8; k++) a[c][k] /= d;
        for (int r = 0; r < 4; r++) {
            if (r == c) continue;
            const double f = a[r][c];
            for (int k = 0; k < 8; k++) a[r][k] -= f * a[c][k];
        }
    }
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) out[r * 4 + c] = a[r][4 + c];
    return true;
}

// the object's transform: inverse(city view-projection) x the draw's c114..c117, when that comes out affine
bool ObjectWorld(const gpu::State& s, float world[12]) {
    double w[16], m[16];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) w[r * 4 + c] = s.vsc[kViewProjection + size_t(r)][size_t(c)];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            double v = 0;
            for (int k = 0; k < 4; k++) v += g_city.inverse[r * 4 + k] * w[k * 4 + c];
            m[r * 4 + c] = v;
        }
    // float constants through the inverse: the bottom row to a few thousandths of (0 0 0 1)
    if (std::fabs(m[12]) > 2e-3 || std::fabs(m[13]) > 2e-3 || std::fabs(m[14]) > 2e-3 || std::fabs(m[15] - 1) > 2e-2) return false;
    for (int i = 0; i < 12; i++) {
        if (!std::isfinite(m[i])) return false;
        world[i] = float(m[i]);
    }
    return true;
}

File* FileFor(uint32_t city, uint32_t night, uint32_t weather) {
    File& file = g_files[{city, night, weather}];
    if (file.f) return &file;
    if (file.bytes) return nullptr;  // failed before
    char name[80];
    std::snprintf(name, sizeof name, "city%u_night%u_weather%u.lx", city, night, weather);
    std::error_code ec;
    std::filesystem::create_directories(g_folder, ec);
    const std::string path = (std::filesystem::path(g_folder) / name).string();
    file.f = std::fopen(path.c_str(), "wb");
    file.bytes = 1;
    if (!file.f) {
        LOGR("pgr2: light export: cannot write %s", path.c_str());
        return nullptr;
    }
    struct {
        char magic[8];
        uint32_t city, night, weather;
        uint8_t sun[12];
        uint32_t colour, ambient, reserved[7];
    } head{};
    static_assert(sizeof head == 68);
    std::memcpy(head.magic, "PGRLX001", 8);
    head.city = city, head.night = night, head.weather = weather;
    std::memcpy(head.sun, &kernel::G<uint8_t>(kSunDirection), 12);
    head.colour = R32(kSunColour), head.ambient = R32(kAmbient);
    std::fwrite(&head, sizeof head, 1, file.f);
    file.bytes = sizeof head;
    float sun[3];
    std::memcpy(sun, head.sun, 12);
    LOGR("pgr2: light export: %s, sun travels %.3f %.3f %.3f, colour %08X, ambient %08X", path.c_str(), sun[0], sun[1], sun[2],
         head.colour, head.ambient);
    return &file;
}

void Census(const gpu::State& s, uint32_t prim, uint32_t start, uint32_t count, const uint8_t* indices) {
    const uint32_t camera = R32(kCamera);
    if (!camera || R32(camera + kCamKind) != 0 || DrawingWaterReflection()) return;
    const bool programmable = s.vs_handle & 1;
    // depth maps (no colour target) and screen space draws (D3DFVF_XYZRHW) are not the scene
    if (!s.rt.data || (!programmable && (s.vs_handle & 0xE) == 0x4)) return;
    const uint32_t modes = s.rs[gpu::kRsPsTextureModes];
    const bool city = programmable && s.vs && CityProgram(s.vs->hash) && modes != 0x64621 && !s.input_active;
    const bool car = modes == 0x8401 || modes == 0x8421 || modes == 0x8021 || modes == 0x0421;
    const bool blend = s.simple[gpu::kMBlendEnable >> 2] != 0;

    const uint8_t* view = &kernel::G<uint8_t>(camera + kCamView);
    if (city && !blend) {
        float rows[16];
        for (int r = 0; r < 4; r++) std::memcpy(rows + r * 4, s.vsc[kViewProjection + size_t(r)].data(), 16);
        if (!g_city.have || std::memcmp(rows, g_city.rows, sizeof rows)) {
            double m[16];
            for (int i = 0; i < 16; i++) m[i] = rows[i];
            g_city.have = Invert(m, g_city.inverse);
            std::memcpy(g_city.rows, rows, sizeof rows);
        }
        std::memcpy(g_city.view, view, 64);
    }

    float world[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    bool known = city;
    if (!city && programmable && g_city.have && !std::memcmp(g_city.view, view, 64)) {
        float m[12];
        if (ObjectWorld(s, m)) std::memcpy(world, m, sizeof m), known = true;
    }

    const bool input = s.input_active;
    const auto& streams = input ? s.input_streams : s.streams;
    struct {
        uint32_t data[3], indices, count, base, prim, start, vs;
    } mesh{};
    for (int i = 0; i < 3; i++) mesh.data[i] = streams[size_t(i)].vb ? R32(streams[size_t(i)].vb + 4) : 0;
    mesh.indices = indices ? uint32_t(indices - kernel::g_base) : 0;
    mesh.count = count, mesh.base = s.base_vertex, mesh.prim = prim, mesh.start = indices ? 0 : start, mesh.vs = s.vs_handle;
    const uint32_t draw_key = uint32_t(gpu::Hash(&mesh, sizeof mesh));

    uint32_t flags = (city ? kCityFlag : 0) | (input ? kInput : 0) | (s.simple[gpu::kMAlphaTestEnable >> 2] ? kAlphaTest : 0) |
                     (blend ? kBlend : 0) | (s.simple[gpu::kMZWriteEnable >> 2] ? kZWrite : 0) | (known ? kWorld : 0) | (car ? kCar : 0);
    // the same mesh at the same place once: to 10 cm, and a hundredth in the turn and scale
    struct {
        uint32_t key, flags;
        int32_t at[12];
    } place{};
    place.key = draw_key, place.flags = flags;
    for (int i = 0; i < 12; i++) place.at[i] = int32_t(std::lround(world[i] * (i % 4 == 3 ? 10.0f : 100.0f)));
    const uint64_t seen = gpu::Hash(&place, sizeof place);

    File* file = FileFor(R32(kCity), R32(kNight), R32(kWeather));
    if (!file || file->bytes > kFileLimit || !file->seen.insert(seen).second) return;
    if (++file->transforms[draw_key] > kTransformsPerMesh || ++file->programs[s.vs_handle] > kRecordsPerProgram) return;

    static std::vector<float> xyz, rgb;
    xyz.clear(), rgb.clear();
    uint32_t colour_type = 0;
    if (input) {
        if (s.input_layout[3].stream >= 0) colour_type = s.input_layout[3].type;
    } else if (programmable && s.vs && s.vs->inputs[3].stream >= 0) {
        colour_type = s.vs->inputs[3].type;
    }
    if (prim >= 5 && gpu::DrawTriangles(s, prim, start, count, indices, 0, xyz, true)) {
        if (colour_type && (!gpu::DrawTriangles(s, prim, start, count, indices, 3, rgb, true) || rgb.size() != xyz.size())) rgb.clear();
    } else {
        xyz.clear();
        if (prim >= 5) file->unread++;
    }
    const uint32_t triangles = uint32_t(xyz.size() / 9);
    if (!rgb.empty()) flags |= kColour;

    gpu::TextureDesc texture;
    const bool textured = s.textures[0] && gpu::Describe(s.textures[0], texture);
    struct {
        uint32_t vs;
        uint32_t hash_lo, hash_hi;
        uint32_t flags, modes, prim, count, texture, format, alpha_ref, colour_type, draw_key;
        float world[12];
        uint32_t triangles;
    } head{};
    static_assert(sizeof head == 100);
    const uint64_t hash = programmable && s.vs ? s.vs->hash : 0;
    head = {s.vs_handle, uint32_t(hash), uint32_t(hash >> 32), flags, modes, prim, count, textured ? texture.data : 0,
            textured ? texture.format : 0, s.simple[gpu::kMAlphaRef >> 2], colour_type, draw_key, {}, triangles};
    std::memcpy(head.world, world, sizeof world);
    const uint32_t bytes = uint32_t(sizeof head + (size_t(triangles) * 9) * 4 + rgb.size() * 4);
    std::fwrite(&bytes, 4, 1, file->f);
    std::fwrite(&head, sizeof head, 1, file->f);
    if (triangles) std::fwrite(xyz.data(), 4, size_t(triangles) * 9, file->f);
    if (!rgb.empty()) std::fwrite(rgb.data(), 4, rgb.size(), file->f);
    std::fflush(file->f);  // the test run ends the game by a signal
    file->bytes += bytes + 4;
    file->records++;
    file->triangles += triangles;
    if (file->records % 5000 == 0)
        LOGR("pgr2: light export: city %u: %llu records, %llu triangles, %llu unread, %.0f MB", R32(kCity),
             (unsigned long long)file->records, (unsigned long long)file->triangles, (unsigned long long)file->unread,
             double(file->bytes) / 1048576.0);
}

}  // namespace

void InstallLightExport() {
    const char* folder = std::getenv("PGR2_LIGHT_EXPORT");
    if (!folder || !*folder) return;
    g_folder = folder;
    gpu::g_draw_census = Census;
    LOGR("pgr2: light export on, into %s", folder);
}

}  // namespace pgr2
