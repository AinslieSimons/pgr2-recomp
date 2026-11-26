// Live lighting tuning (testing): PGR2_LIGHT_TUNE, else lighting_tune.txt beside the exe: "name = value" lines, # comments,
// read again within half a second of a change, so a running game shows it. What the file leaves out goes back to what the
// game started with; no file changes nothing. Names:
//   view       0 normal; on the city's draws alone: 1 the baked occlusion, 2 the game's baked vertex colour
//   baked_ao   the baked occlusion's strength, percent (0 off)
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "app/app.h"
#include "core/log.h"
#include "gpu/baked_ao.h"

namespace pgr2 {
extern uint32_t baked_ao;  // src/common/game_info.cpp

namespace {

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
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line)) {
            line = line.substr(0, line.find('#'));
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string name = line.substr(0, eq);
            name.erase(0, name.find_first_not_of(" \t"));
            name.erase(name.find_last_not_of(" \t") + 1);
            const long value = std::strtol(line.c_str() + eq + 1, nullptr, 0);
            if (name == "view") view = uint32_t(std::clamp(value, 0L, 2L));
            else if (name == "baked_ao") ao = float(std::clamp(value, 0L, 100L)) / 100.0f;
            else LOGR("pgr2: lighting tune: no setting named '%s'", name.c_str());
        }
        gpu::ao::g_view = view, gpu::ao::g_strength = ao;
        LOGR("pgr2: lighting tune: view %u, baked_ao %.0f%%", view, ao * 100.0f);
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
