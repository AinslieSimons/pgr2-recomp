// Live lighting tuning (testing): PGR2_LIGHT_TUNE, else lighting_tune.txt beside the exe: "name = value" lines, # comments,
// read again within half a second of a change, so a running game shows it. What the file leaves out goes back to what the
// game started with; no file changes nothing. Names:
//   "@READ name = value" holds from that read of controller 1 on (testing, with a recorded play), "@READ reset" goes back
//   to the file's plain lines
//   view       0 normal; on the city's draws alone: 1 the baked occlusion, 2 the game's baked vertex colour, 3 to 6
//              texture stage 0 to 3 alone (magenta: none), 7 the vertex alpha; 8 every blended 3D draw left out; 9 the new sun shadows' terms (blue added, red held),
//              10 the place each pixel's shadow is looked up at (1 m stripes, height as red),
//              11 the new casters' shadows alone, whatever the held ones do;
//              12 each kind of 3D draw in a flat colour, listed in the log ("draw pick")
//   sun           the new sun shadows' strength, percent (0 off, as without the file; src/game/sun_casters.cpp)
//   sun_shade     "r g b": the colour in their shade over lit, 0 to 1
//   hide_program  a vertex program microcode hash (hex), up to 8 lines: view 8 leaves out only these programs' draws
//              13 the baked lamps' light alone
//   baked_ao   the baked occlusion's strength, percent (0 off)
// Where the bake has the lamps' light (gpu/baked_ao.h), percent each, by day and in rain; the same names with night_
// before them at night. The game's own are 100, 200, 100 and at night 100, 50, 100 (src/game/baked_ao.cpp); 0, 0, 100
// leaves the occlusion as it is without lamps:
//   lamp_keep  how much of the occlusion's darkening the lamps take back (0 to 100)
//   lamp_boost how much brighter lamp lit surfaces are (0 to 300; 100: twice as bright at full light)
//   lamp_focus the lamps' pools: above 100 tighter, below wider (20 to 400; 100 as baked)
//   lamp_shadow how much the shadows of what stands before the lamps darken (0 to 300; 100 the share of the light they
//              block, as baked). The game's own: 0, at night 100. View 14 shows what they leave
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "gpu/baked_ao.h"
#include "gpu/sun_shadow.h"
#include "core/input.h"

namespace pgr2 {
extern uint32_t baked_ao;  // src/common/game_info.cpp
void SetLampLook(bool night, const float look[4]);  // src/game/baked_ao.cpp
void GetLampLook(bool night, float out[4]);

namespace {

constexpr float kShade[3] = {0.55f, 0.58f, 0.66f};  // gpu/sun_shadow.h's own

void SetSun(float strength, const float shade[3], uint32_t debug) {
    for (int i = 0; i < 3; i++) gpu::sun::g_shade[i] = std::clamp(shade[i], 0.0f, 1.0f);
    gpu::sun::g_debug = debug;
    gpu::sun::g_strength = strength;
}

struct Values {
    uint32_t view = 0;
    float ao = 0;
    long sun = 0;
    long lamp[2][4] = {{0, 0, 100, 0}, {0, 0, 100, 0}};  // by day and in rain, at night: keep, boost, focus, shadow
    float shade[3] = {kShade[0], kShade[1], kShade[2]};
    uint64_t hide[8] = {};
    int hidden = 0;
};

void Set(Values& v, const std::string& line) {
    const size_t eq = line.find('=');
    if (eq == std::string::npos) return;
    std::string name = line.substr(0, eq);
    name.erase(0, name.find_first_not_of(" \t"));
    name.erase(name.find_last_not_of(" \t") + 1);
    const char* text = line.c_str() + eq + 1;
    if (name == "sun_shade") {
        std::sscanf(text, "%f %f %f", &v.shade[0], &v.shade[1], &v.shade[2]);
        return;
    }
    if (name == "hide_program") {
        if (v.hidden < 8) v.hide[v.hidden++] = std::strtoull(text, nullptr, 16);
        return;
    }
    const long value = std::strtol(text, nullptr, 0);
    if (name == "view") v.view = uint32_t(std::clamp(value, 0L, 14L));
    else if (name == "lamp_shadow") v.lamp[0][3] = std::clamp(value, 0L, 300L);
    else if (name == "night_lamp_shadow") v.lamp[1][3] = std::clamp(value, 0L, 300L);
    else if (name == "lamp_keep") v.lamp[0][0] = std::clamp(value, 0L, 100L);
    else if (name == "lamp_boost") v.lamp[0][1] = std::clamp(value, 0L, 300L);
    else if (name == "lamp_focus") v.lamp[0][2] = std::clamp(value, 20L, 400L);
    else if (name == "night_lamp_keep") v.lamp[1][0] = std::clamp(value, 0L, 100L);
    else if (name == "night_lamp_boost") v.lamp[1][1] = std::clamp(value, 0L, 300L);
    else if (name == "night_lamp_focus") v.lamp[1][2] = std::clamp(value, 20L, 400L);
    else if (name == "sun") v.sun = std::clamp(value, 0L, 100L);
    else if (name == "baked_ao") v.ao = float(std::clamp(value, 0L, 100L)) / 100.0f;
    else LOGR("pgr2: lighting tune: no setting named '%s'", name.c_str());
}

// what the file says, under g_mutex: the game's own start values, the plain lines, and the "@read" lines in their order
std::mutex g_mutex;
Values g_start;
bool g_have_start = false;
std::vector<std::string> g_plain;
std::vector<std::pair<unsigned long long, std::string>> g_at;
unsigned long long g_read = 0;

void Apply(const Values& v) {
    for (int i = 0; i < 8; i++) gpu::ao::g_hide[i] = v.hide[i];
    SetSun(float(v.sun) / 100.0f, v.shade, v.view >= 9 && v.view <= 11 ? v.view - 8 : 0u);
    gpu::ao::g_view = v.view, gpu::ao::g_strength = v.ao;
    for (int night = 0; night < 2; night++) {
        float look[4];
        for (int i = 0; i < 4; i++) look[i] = float(v.lamp[night][i]) / 100.0f;
        SetLampLook(night != 0, look);
    }
}

// under g_mutex: the plain lines, then the "@read" lines due by now, "reset" among them going back to the plain ones
void Settle(bool say) {
    Values plain = g_start;
    for (const auto& line : g_plain) Set(plain, line);
    Values v = plain;
    for (const auto& [read, line] : g_at) {
        if (read > g_read) continue;
        if (line.find("reset") != std::string::npos && line.find('=') == std::string::npos) v = plain;
        else Set(v, line);
    }
    Apply(v);
    if (say)
        LOGR("pgr2: lighting tune%s: view %u, baked_ao %.0f%%, sun %ld%%, lamps by day and in rain keep %ld%% boost %ld%% focus %ld%% shadow %ld%%, at night keep %ld%% boost %ld%% focus %ld%% shadow %ld%%",
             g_at.empty() ? "" : " (scheduled)", v.view, v.ao * 100.0f, v.sun, v.lamp[0][0], v.lamp[0][1], v.lamp[0][2], v.lamp[0][3], v.lamp[1][0], v.lamp[1][1],
             v.lamp[1][2], v.lamp[1][3]);
}

// on the thread that reads the controller: the schedule's lines for this read take hold
void OnRead(unsigned long long read) {
    std::lock_guard lock(g_mutex);
    bool due = false;
    for (const auto& at : g_at) due = due || (at.first > g_read && at.first <= read);
    g_read = read;
    if (due) Settle(true);
}

void Watch(std::filesystem::path path) {
    std::filesystem::file_time_type seen{};
    bool applied = false;
    for (;; std::this_thread::sleep_for(std::chrono::milliseconds(500))) {
        std::error_code ec;
        const auto when = std::filesystem::last_write_time(path, ec);
        if (ec) {
            if (applied) {  // the file went: as the game started
                std::lock_guard lock(g_mutex);
                g_plain.clear(), g_at.clear();
                Apply(g_start);
                applied = false, seen = {};
                LOGR("pgr2: lighting tune file gone, back to the start");
            }
            continue;
        }
        if (when == seen) continue;
        seen = when;
        std::lock_guard lock(g_mutex);
        if (!g_have_start) {
            g_start.view = gpu::ao::g_view, g_start.ao = gpu::ao::g_strength;
            for (int night = 0; night < 2; night++) {
                float look[4];
                GetLampLook(night != 0, look);
                for (int i = 0; i < 4; i++) g_start.lamp[night][i] = std::lround(look[i] * 100.0f);
            }
            g_have_start = true;
        }
        applied = true;
        g_plain.clear(), g_at.clear();
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line)) {
            line = line.substr(0, line.find('#'));
            const size_t first = line.find_first_not_of(" \t");
            if (first == std::string::npos) continue;
            if (line[first] != '@') {
                g_plain.push_back(line);
                continue;
            }
            char* end = nullptr;
            const unsigned long long read = std::strtoull(line.c_str() + first + 1, &end, 10);
            g_at.emplace_back(read, std::string(end));
        }
        std::stable_sort(g_at.begin(), g_at.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        Settle(true);
    }
}

}  // namespace

void InstallLightingTune() {
#ifdef __APPLE__  // the settings it holds are the Metal renderer's
    const char* e = std::getenv("PGR2_LIGHT_TUNE");
    input::g_on_read = OnRead;
    std::thread(Watch, e && *e ? std::filesystem::path(e) : app::ExeDir() / "lighting_tune.txt").detach();
#endif
}

}  // namespace pgr2
