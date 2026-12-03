// A reverb shaped by the street around the listener (Recomp > Game > Reverb: Street), measured against the city's
// triangles (sdk gpu/world_geometry.h) and handed to the host reverb (audio/reverb.h Street) through app reverb_street.
// Not the console's: PGR2's race reverb is one preset whatever the street (FINDINGS "Sound").
//
// The probe, four times a second from the listener, the world's up +y:
//   12 level rays around it: the opposite pair with the shortest sum is across the street (width W, near and far facade)
//   4 rays up toward each of those facades (30, 50, 70, 85 degrees): its height, from the highest that still hits
//   1 ray straight up: a ceiling (tunnel, underpass, bridge) under 25 m
//   16 rays over the upper half: the share that reaches open sky within 150 m
// smoothed over about half a second, and started again on a camera cut.
// The model (metres, seconds, c = 343 m/s), its constants to tune by ear:
//   reflections: the images of the sound between the two facades (2a, 2b, 2W, 2W + 2a, ...), each wall bounce losing
//   kWallLoss, spread as kNear / (kNear + path), a low facade (under kTallWall) reflecting less, more open sky letting
//   later bounces out; panned to their side by the camera's right vector. Under a ceiling, the bounces between road and
//   ceiling too.
//   tail: longer and louder the more enclosed and taller the street (its sky share and facades), longest under a ceiling.
// PGR2_STREET_LOG=file (testing): a CSV line a probe, beside the executable unless a path.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>

#include "app/app.h"
#include "audio/reverb.h"
#include "gpu/world_geometry.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern bool street_reverb;  // src/common/game_info.cpp
}

namespace {
using kernel::R32;
constexpr uint32_t kManager = 0x458964, kListener = 0x2CC, kListenerRight = 0x15C, kListenerPos = 0x18C;
constexpr float kPi = 3.14159265f, kFar = 100, kSky = 150, kSound = 343;
// the model's constants
constexpr float kWallLoss = 0.2f;   // a facade's absorption a bounce (stone, glass, signs, the gaps between buildings)
constexpr float kNear = 6;          // the source's distance the spread is against (most of a race's sound is the cars near)
constexpr float kTallWall = 10;     // a facade lower than this (above the listener) reflects in proportion
constexpr float kReflGain = 6.0f;   // all reflections, on the reverb's input (the game's sends are well under the dry sound)
constexpr float kMinTap = 0.008f;   // a tap below this gain is left out

float F(uint32_t a) {
    const uint32_t v = R32(a);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

struct Street {
    bool valid = false;
    float width = 0, near_d = 0, far_d = 0, h_near = 0, h_far = 0, ceiling = -1, sky = 1;
    float near_az = 0;  // the near facade's direction, radians in the world's x-z plane
};

float Cast(const float o[3], float az, float el, float far) {
    const float d[3] = {std::cos(el) * std::cos(az), std::sin(el), std::cos(el) * std::sin(az)};
    return gpu::geo::Ray(o, d, far);
}

float Height(const float o[3], float az) {
    float h = 0;
    for (float deg : {30.0f, 50.0f, 70.0f, 85.0f}) {
        const float el = deg * kPi / 180, t = Cast(o, az, el, kFar);
        if (t > 0) h = std::max(h, t * std::sin(el));
    }
    return h;
}

Street Probe(const float o[3]) {
    Street s;
    float r[12];
    for (int i = 0; i < 12; i++) {
        const float t = Cast(o, float(i) * kPi / 6, 0, kFar);
        r[i] = t > 0 ? t : kFar;
    }
    int best = -1;
    float sum = 2 * kFar;
    for (int i = 0; i < 6; i++)
        if (r[i] + r[i + 6] < sum) sum = r[i] + r[i + 6], best = i;
    if (best >= 0) {
        const int a = r[best] <= r[best + 6] ? best : best + 6, b = (a + 6) % 12;
        s.width = sum, s.near_d = r[a], s.far_d = r[b], s.near_az = float(a) * kPi / 6;
        s.h_near = r[a] < kFar ? Height(o, float(a) * kPi / 6) : 0;
        s.h_far = r[b] < kFar ? Height(o, float(b) * kPi / 6) : 0;
    }
    const float up = Cast(o, 0, kPi / 2, 25);
    s.ceiling = up > 0 ? up : -1;
    int open = 0;
    for (int i = 0; i < 16; i++) {
        const float el = (20 + 60 * float(i / 8)) * kPi / 180 + float(i % 2) * 0.35f;
        if (Cast(o, float(i % 8) * kPi / 4 + float(i / 8) * kPi / 8, el, kSky) < 0) open++;
    }
    s.sky = float(open) / 16;
    s.valid = gpu::geo::Triangles() > 0 && (s.width < 2 * kFar || s.ceiling > 0);
    return s;
}

// the reverb's settings for a street; pan: the near facade's side, -1 left to 1 right
audio::Street Model(const Street& s, float pan) {
    audio::Street out;
    out.on = s.valid;
    if (!s.valid) return out;
    const float open = std::clamp(s.sky, 0.0f, 1.0f);
    auto add = [&](float path, int bounces, float gain, float p) {
        if (out.taps >= audio::Street::kMaxTaps || path / kSound > 0.38f) return;
        const float g = kReflGain * gain * std::pow(1 - kWallLoss, float(bounces)) * kNear / (kNear + path);
        if (g < kMinTap) return;
        // each bounce loses some highs (stone, concrete, the air between): a later echo is duller, not a bright ring
        out.dark[out.taps] = std::min(0.9f, 1 - std::pow(0.8f, float(bounces)));
        out.delay[out.taps] = path / kSound, out.gain[out.taps] = g, out.pan[out.taps] = p, out.taps++;
    };
    // the facades: how much each reflects, by its height
    const bool near_wall = s.near_d < kFar, far_wall = s.far_d < kFar;
    // (under a ceiling the walls reach it: the up rays meet the ceiling, not the facades)
    const bool covered = s.ceiling > 0;
    auto reach = [&](bool wall, float h) { return !wall ? 0.0f : covered ? 1.0f : std::clamp(h / kTallWall, 0.15f, 1.0f); };
    const float wn = reach(near_wall, s.h_near), wf = reach(far_wall, s.h_far);
    // the near facade's echo first and loudest, panned hard to its side; the far one quieter on the other
    const float side = pan == 0 ? 0.0f : std::copysign(std::sqrt(std::fabs(pan)), pan);
    if (near_wall) add(2 * s.near_d, 1, wn, side);
    if (far_wall) add(2 * s.far_d, 1, wf * 0.6f, -side * 0.8f);
    if (near_wall && far_wall) {
        // the images between the two: each pair of bounces a width further, later ones let out by the open sky
        const float w = s.width, both = wn * wf;
        for (int k = 1; k < 12 && out.taps < audio::Street::kMaxTaps; k++) {
            const float escape = std::pow(1 - 0.6f * open, float(k));
            add(2 * k * w, 2 * k, both * escape, 0.0f);
            add(2 * k * w + 2 * s.near_d, 2 * k + 1, both * wn * escape, side * 0.6f);
            add(2 * k * w + 2 * s.far_d, 2 * k + 1, both * wf * escape, -side * 0.5f);
        }
    }
    if (s.ceiling > 0) {
        // the road and the ceiling: the listener about 1.5 m up, the bounces up and down between them
        const float h = s.ceiling + 1.5f;
        // (short: a colour more than an echo; evenly spaced they ring as a comb, the metallic tone, so each is moved off
        // the even spacing as a real, uneven road and roof would)
        static constexpr float kUneven[6] = {0, 1.0f, 0.83f, 1.11f, 0.91f, 1.07f};
        for (int k = 1; k < 4; k++) add((2 * k * h - 3.0f * float(k & 1)) * kUneven[k], k, 0.3f, 0.0f);
    }
    // the tail: how enclosed the street is (its sky share) and how tall; Sabine for a length of street gives seconds for
    // any canyon (it treats the street as a closed room), so a mapping from measured streets and tunnels: 0.4 s open, up
    // to 1.6 s tall and closed in (quiet, the open top lets most out), under a ceiling 2.5 s and more by its width
    const float w = std::clamp(s.width, 4.0f, 2 * kFar);
    const float h = covered ? s.ceiling + 1.5f : 0.5f * (s.h_near + s.h_far);
    const float enclosed = covered ? 1.0f : std::clamp((1 - open - 0.15f) / 0.45f, 0.0f, 1.0f);
    // a canyon of high rises (facades over 30 m) rings longer still, up to 2.4 s at 70 m, and a little louder
    const float tall = covered ? 0.0f : enclosed * std::clamp((h - 30) / 40, 0.0f, 1.0f);
    out.decay = covered ? std::clamp(2.2f + 0.04f * w, 2.5f, 3.5f)
                        : std::clamp(0.4f + 1.2f * enclosed * std::min(h / 30, 1.0f) + 0.8f * tall, 0.35f, 2.4f);
    out.decay_hf = covered ? 0.6f : 0.8f;
    out.reverb = int32_t(covered ? -600 : -2600 + 1400 * enclosed + 400 * tall);
    out.reverb_delay = std::clamp(out.taps ? out.delay[0] + 0.01f : 0.03f, 0.01f, 0.1f);
    return out;
}

std::mutex g_mu;
audio::Street g_street;
bool g_changed = false;
FILE* g_log = nullptr;
std::atomic<bool> g_loaded{false};  // the image is in the guest's memory (GameInfo::loaded)

void Run() {
    using namespace std::chrono;
    const auto start = steady_clock::now();
    Street sm;
    float last[3] = {};
    bool have = false;
    for (;;) {
        std::this_thread::sleep_for(milliseconds(250));
        const bool on = pgr2::street_reverb;
        gpu::geo::g_enabled = on || g_log;
        if (!on && !g_log) {
            if (have) {
                std::lock_guard lock(g_mu);
                g_street = audio::Street{};
                g_changed = true;
                have = false;
            }
            continue;
        }
        // the guest's memory is mapped by the boot, after this starts: with Street on in the settings file, the first
        // look came before it and crashed the game at start
        if (!g_loaded.load(std::memory_order_acquire)) continue;
        const uint32_t m = R32(kManager), lis = m ? R32(m + kListener) : 0;
        if (!lis) continue;
        const float o[3] = {F(lis + kListenerPos), F(lis + kListenerPos + 4), F(lis + kListenerPos + 8)};
        const float right[3] = {F(lis + kListenerRight), F(lis + kListenerRight + 4), F(lis + kListenerRight + 8)};
        const auto t0 = steady_clock::now();
        const Street s = Probe(o);
        const double us = duration<double, std::micro>(steady_clock::now() - t0).count();
        // smoothed over about half a second (a = 0.4 at 4 a second); a camera cut (30 m at once) starts again
        const float jump = std::sqrt((o[0] - last[0]) * (o[0] - last[0]) + (o[1] - last[1]) * (o[1] - last[1]) + (o[2] - last[2]) * (o[2] - last[2]));
        std::memcpy(last, o, sizeof last);
        if (!have || jump > 30 || !sm.valid || !s.valid) {
            sm = s;
        } else {
            auto mix = [](float& a, float b) { a += (b - a) * 0.4f; };
            mix(sm.width, s.width), mix(sm.near_d, s.near_d), mix(sm.far_d, s.far_d), mix(sm.h_near, s.h_near), mix(sm.h_far, s.h_far);
            mix(sm.sky, s.sky);
            sm.ceiling = s.ceiling > 0 && sm.ceiling > 0 ? sm.ceiling + (s.ceiling - sm.ceiling) * 0.4f : s.ceiling;
            sm.near_az = s.near_az, sm.valid = s.valid;
        }
        have = true;
        // the near facade's side: its direction against the camera's right
        const float side = std::cos(sm.near_az) * right[0] + std::sin(sm.near_az) * right[2];
        const float norm = std::sqrt(right[0] * right[0] + right[2] * right[2]);
        const float pan = norm > 1e-3f ? std::clamp(side / norm, -1.0f, 1.0f) : 0.0f;
        const audio::Street st = on ? Model(sm, pan) : audio::Street{};
        {
            std::lock_guard lock(g_mu);
            g_street = st;
            g_changed = true;
        }
        if (g_log) {
            std::fprintf(g_log, "%.2f,%u,%llu,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.2f,%.2f,%d,%d,%.2f,%d,%.0f\n",
                         duration<double>(steady_clock::now() - start).count(), gpu::geo::Scene(),
                         (unsigned long long)gpu::geo::Triangles(), o[0], o[1], o[2], sm.width, sm.near_d, sm.far_d, sm.h_near,
                         sm.h_far, sm.ceiling, sm.sky, pan, st.on, st.taps, st.decay, st.reverb, us);
            std::fflush(g_log);
        }
    }
}

}  // namespace

namespace pgr2 {
// app reverb_street (src/common/game_info.cpp): the latest street when it has changed
bool StreetReverbPoll(audio::Street& out) {
    std::lock_guard lock(g_mu);
    if (!g_changed) return false;
    out = g_street;
    g_changed = false;
    return true;
}

// from GameInfo::init (game code registers by an explicit call, never a static initializer: FINDINGS)
// GameInfo::loaded: the guest's memory is there to read
void StreetReverbLoaded() { g_loaded.store(true, std::memory_order_release); }

void InstallStreetReverb() {
    if (const char* e = std::getenv("PGR2_STREET_LOG"); e && *e) {
        std::filesystem::path p = e;
        if (p.is_relative()) p = app::ExeDir() / p;
        g_log = std::fopen(p.string().c_str(), "w");
        if (g_log)
            std::fprintf(g_log, "time,scene,triangles,x,y,z,width,near,far,h_near,h_far,ceiling,sky,pan,on,taps,decay,reverb_mb,probe_us\n");
    }
    std::thread(Run).detach();
}
}  // namespace pgr2
