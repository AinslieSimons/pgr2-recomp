// Live lighting tuning (testing): PGR2_LIGHT_TUNE, else lighting_tune.txt beside the exe: "name = value" lines, # comments,
// read again within half a second of a change, so a running game shows it. What the file leaves out goes back to what the
// game started with; no file changes nothing. Names:
//   view       0 normal; on the city's draws alone: 1 the baked occlusion, 2 the game's baked vertex colour, 3 to 6
//              texture stage 0 to 3 alone (magenta: none), 7 the vertex alpha; 8 every blended 3D draw left out; 9 the new sun shadows' terms (blue added, red held),
//              10 the place each pixel's shadow is looked up at (1 m stripes, height as red),
//              11 the new casters' shadows alone, whatever the held ones do;
//              12 each kind of 3D draw in a flat colour, listed in the log ("draw pick")
//   sun           the new sun shadows' strength, percent (0 off, as without the file; src/game/sun_casters.cpp)
//   sun_shade     "r g b": the colour in their shade over lit, 0 to 1
//   hide_program  a vertex program microcode hash (hex), up to 8 lines: view 8 leaves out only these programs' draws
//   baked_ao   the baked occlusion's strength, percent (0 off)
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "app/app.h"
#include "core/log.h"
#include "gpu/baked_ao.h"
#include "gpu/sun_shadow.h"

namespace pgr2 {
extern uint32_t baked_ao;  // src/common/game_info.cpp

namespace {

constexpr float kShade[3] = {0.55f, 0.58f, 0.66f};  // gpu/sun_shadow.h's own

void SetSun(float strength, const float shade[3], uint32_t debug) {
    for (int i = 0; i < 3; i++) gpu::sun::g_shade[i] = std::clamp(shade[i], 0.0f, 1.0f);
    gpu::sun::g_debug = debug;
    gpu::sun::g_strength = strength;
}

void Watch(std::filesystem::path path) {
    std::filesystem::file_time_type seen{};
    bool applied = false;
    uint32_t start_view = 0;
    float start_ao = 0;
    for (;; std::this_thread::sleep_for(std::chrono::milliseconds(500))) {
        std::error_code ec;
        const auto when = std::filesystem::last_write_time(path, ec);
        if (ec) {
            if (applied) {  // the file went: as the game started
                gpu::ao::g_view = start_view, gpu::ao::g_strength = start_ao;
                for (auto& h : gpu::ao::g_hide) h = 0;
                SetSun(0, kShade, 0);
                applied = false, seen = {};
                LOGR("pgr2: lighting tune file gone, back to the start");
            }
            continue;
        }
        if (when == seen) continue;
        seen = when;
        if (!applied) start_view = gpu::ao::g_view, start_ao = gpu::ao::g_strength, applied = true;
        uint32_t view = start_view;
        float ao = start_ao;
        uint64_t hide[8] = {};
        long sun = 0;
        float shade[3] = {kShade[0], kShade[1], kShade[2]};
        int hidden = 0;
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line)) {
            line = line.substr(0, line.find('#'));
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string name = line.substr(0, eq);
            name.erase(0, name.find_first_not_of(" \t"));
            name.erase(name.find_last_not_of(" \t") + 1);
            if (name == "sun_shade") {
                std::sscanf(line.c_str() + eq + 1, "%f %f %f", &shade[0], &shade[1], &shade[2]);
                continue;
            }
            if (name == "hide_program") {
                if (hidden < 8) hide[hidden++] = std::strtoull(line.c_str() + eq + 1, nullptr, 16);
                continue;
            }
            const long value = std::strtol(line.c_str() + eq + 1, nullptr, 0);
            if (name == "view") view = uint32_t(std::clamp(value, 0L, 12L));
            else if (name == "sun") sun = std::clamp(value, 0L, 100L);
            else if (name == "baked_ao") ao = float(std::clamp(value, 0L, 100L)) / 100.0f;
            else LOGR("pgr2: lighting tune: no setting named '%s'", name.c_str());
        }
        for (int i = 0; i < 8; i++) gpu::ao::g_hide[i] = hide[i];
        SetSun(float(sun) / 100.0f, shade, view >= 9 && view <= 11 ? view - 8 : 0u);
        gpu::ao::g_view = view, gpu::ao::g_strength = ao;
        LOGR("pgr2: lighting tune: view %u, baked_ao %.0f%%, sun %ld%%", view, ao * 100.0f, sun);
    }
}

}  // namespace

void InstallLightingTune() {
#ifdef __APPLE__  // the settings it holds are the Metal renderer's
    const char* e = std::getenv("PGR2_LIGHT_TUNE");
    std::thread(Watch, e && *e ? std::filesystem::path(e) : app::ExeDir() / "lighting_tune.txt").detach();
#endif
}

}  // namespace pgr2
