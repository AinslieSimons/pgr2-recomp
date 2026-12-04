// Doppler: the game's own, or real Doppler for the cars (pgr2::doppler, percent of real Doppler: 100 by default, 0 the
// console's own).
//
// PGR2 never asks DirectSound for Doppler: its buffers are 2D and the listener's 3D calls are not linked. Its emitter
// update (0x12F740) works out a pitch factor itself, stores it at emitter+0xC4, and the voice updates (0x123939,
// 0x12420D, 0x124C40, the streamed loops 0x11C899) multiply it into the frequency they give SetFrequency, which the
// mixer plays. The factor comes from 0x11DAC0 (a moving source, thiscall on the source, the source's k on the stack)
// or 0x12F020 (a fixed point, thiscall on the emitter, k and the listener on the stack):
//
//   d = listener.pos (+0x18C) - source.pos,  u = d / |d|,  v_r = dot(u, listener.vel (+0x19C) - source.vel)  (< 0 closing)
//   pitch = c / (c + sign(v_r) * sqrt(|v_r|)),  c = speed of sound (manager +0x58C, 343) / k
//
// The cars' k is 3 (c about 114 m/s), so it matches real Doppler at about 10 m/s and is milder above: +-116 cents at
// 200 km/h past a still camera, where real Doppler gives +302 and -260. Fixed points have k 1, 3 or 15 (2026-11-21, the
// demos with PGR2_DOPPLER_LOG). Sources: a car's audio object (+0x280 position, +0x290 velocity, copied from the car by
// 0x11F460); a fixed emitter +0x68 / +0x78. The listener is [manager+0x2CC]; its velocity is the camera's own motion,
// a one-frame difference (0x12DDA0), so it jumps at a replay's camera cuts and shakes with the camera.
//
// doppler = 0 calls the game's own functions, as the console. Above 0 (100 by default), a car: 343 / (343 + a v_r), a = doppler / 100,
// clamped to 0.5..2; a fixed point: the game's own formula. Both with v_r smoothed per source over about 80 ms and frozen
// for 100 ms across a camera cut. Only the pitch the audio thread keeps for its
// voices changes, so races, replays and demos play out the same.
//
// PGR2_DOPPLER_LOG=1: once a second, each moving source's numbers (car, distance, closing speed, k, the console's
// factor and this one's), and every 5 s how many emitter updates ran and how many had a factor other than 1.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "engine_synth.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern uint32_t doppler;  // src/common/game_info.cpp
void SurroundEmitter(uint32_t emitter);  // src/game/surround.cpp
}

X86_EXTERN_FUNC(__imp__sub_0011DAC0);
X86_EXTERN_FUNC(__imp__sub_0012F020);
X86_EXTERN_FUNC(__imp__sub_0012F740);

namespace {
using kernel::R32;

constexpr uint32_t kManager = 0x458964;  // the audio manager
constexpr uint32_t kListener = 0x2CC, kSpeedOfSound = 0x58C;
constexpr uint32_t kListenerPos = 0x18C, kListenerVel = 0x19C;
constexpr uint32_t kSourcePos = 0x280, kSourceVel = 0x290, kSourceCar = 0x4;
constexpr uint32_t kFixedPos = 0x68, kFixedVel = 0x78;
constexpr uint32_t kEmitterFactor = 0xC4;

float F(uint32_t addr) {
    const uint32_t v = R32(addr);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
struct Vec {
    float x, y, z;
};
Vec V(uint32_t addr) { return {F(addr), F(addr + 4), F(addr + 8)}; }

bool LogOn() {
    static const bool on = [] {
        const char* e = std::getenv("PGR2_DOPPLER_LOG");
        return e && *e && *e != '0';
    }();
    return on;
}

int64_t NowUs() {
    using namespace std::chrono;
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

// what both functions work out: the closing speed along the line between them, the distance and the speed of sound
struct Geometry {
    float v_r = 0, dist = 0, c = 0, speed = 0;  // c: the speed of sound over the sound's k
    bool ok = false;
};
Geometry Measure(uint32_t listener, Vec pos, Vec vel, float k) {
    Geometry g;
    const uint32_t m = R32(kManager);
    if (!listener || !m) return g;
    const Vec lp = V(listener + kListenerPos), lv = V(listener + kListenerVel);
    const float dx = lp.x - pos.x, dy = lp.y - pos.y, dz = lp.z - pos.z;
    g.dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float speed = F(m + kSpeedOfSound);
    if (!(g.dist > 0.5f) || !(k > 1e-6f) || !(speed > 0) || !std::isfinite(g.dist)) return g;
    const float v_r = (dx * (lv.x - vel.x) + dy * (lv.y - vel.y) + dz * (lv.z - vel.z)) / g.dist;
    if (!std::isfinite(v_r)) {
        // a velocity that is not a number (seen for every car at once, 2026-11-30): left out, so it cannot reach the
        // smoothing, where it stayed until the next camera cut and the game set every engine to 188 Hz
        static std::atomic<int> told{0};
        if (told.fetch_add(1) < 20)
            LOGR("pgr2: doppler: a closing speed that is not a number left out: listener velocity %g %g %g, source "
                 "velocity %g %g %g", lv.x, lv.y, lv.z, vel.x, vel.y, vel.z);
        return g;
    }
    g.v_r = v_r;
    g.speed = speed;
    g.c = speed / k;
    g.ok = true;
    return g;
}
// the game's own factor (0x11DAC0's and 0x12F020's formula), at closing speed -v
float Console(const Geometry& g, float v) {
    if (!g.ok) return 1.0f;
    const float s = v >= 0 ? 1.0f : -1.0f;
    return g.c / (g.c + s * std::sqrt(std::fabs(v)));
}
float Console(const Geometry& g) { return Console(g, g.v_r); }
// the factor the game multiplies into the engine's frequency: never anything but a positive number (a NaN there is 188 Hz)
float Finite(float f) { return std::isfinite(f) && f > 0 ? f : 1.0f; }

// v_r smoothed per source over kTau, so the camera's shake and its one-frame velocity do not wobble the pitch. A camera
// cut (the listener moving faster than kCutSpeed between two looks) freezes every source for kHold, then each starts
// again from its new closing speed rather than gliding there.
constexpr float kTau = 0.08f, kCutSpeed = 150.0f;  // s, m/s
constexpr int64_t kHoldUs = 100000, kForgetUs = 2000000;
struct Smooth {
    float v = 0;
    int64_t t = 0;
    uint32_t cut = 0;  // the camera cut it last followed
};
std::mutex g_mutex;
std::unordered_map<uint32_t, Smooth> g_smooth;
Vec g_last_listener{};
int64_t g_last_listener_t = 0, g_hold_until = 0, g_last_forget = 0;
uint32_t g_cuts = 0;

void WatchListener(uint32_t listener, int64_t now) {
    const Vec p = V(listener + kListenerPos);
    if (p.x == g_last_listener.x && p.y == g_last_listener.y && p.z == g_last_listener.z) return;
    if (g_last_listener_t) {
        const float dx = p.x - g_last_listener.x, dy = p.y - g_last_listener.y, dz = p.z - g_last_listener.z;
        const float dt = std::max(1e-3f, float(now - g_last_listener_t) * 1e-6f);
        if (std::sqrt(dx * dx + dy * dy + dz * dz) / dt > kCutSpeed) {
            g_cuts++;
            g_hold_until = now + kHoldUs;
            if (LogOn()) LOGR("pgr2: doppler: camera cut %u", g_cuts);
        }
    }
    g_last_listener = p;
    g_last_listener_t = now;
}

float Smoothed(uint32_t key, float v_r, int64_t now) {
    if (now - g_last_forget > kForgetUs) {
        for (auto it = g_smooth.begin(); it != g_smooth.end();) it = now - it->second.t > kForgetUs ? g_smooth.erase(it) : std::next(it);
        g_last_forget = now;
    }
    auto [it, fresh] = g_smooth.try_emplace(key);
    Smooth& s = it->second;
    if (now < g_hold_until) return s.v;  // across a cut: as it was
    if (fresh || s.cut != g_cuts || now - s.t > kForgetUs || !std::isfinite(s.v)) {
        s = {v_r, now, g_cuts};
        return v_r;
    }
    const float dt = float(now - s.t) * 1e-6f;
    if (dt > 0) {
        s.v += (v_r - s.v) * (1.0f - std::exp(-dt / kTau));
        s.t = now;
    }
    return s.v;
}

// a car: doppler percent of real Doppler, at the real speed of sound. The game's k (3 for the cars) is a scale for its
// square root curve, so it is left out: with it real Doppler would be three times too strong.
float Strong(const Geometry& g, float v) {
    if (!g.ok) return 1.0f;
    const float a = float(pgr2::doppler) / 100.0f, c = g.speed;
    const float shift = std::clamp(a * v, -0.6f * c, 0.6f * c);
    return std::clamp(c / (c + shift), 0.5f, 2.0f);
}

// the log: once a second per source, and the emitter counts every 5 s
struct Seen {
    int64_t t = 0;
};
std::unordered_map<uint32_t, Seen> g_logged;
std::atomic<uint32_t> g_updates{0}, g_shifted{0}, g_moving{0}, g_fixed{0};
float g_check = 0;  // the largest difference between the game's factor and this reading of it, since the last report

void LogSource(uint32_t key, const char* what, int car, const Geometry& g, float k, float game, float ours, float smooth,
               int64_t now) {
    if (std::isfinite(game) && g.ok) g_check = std::max(g_check, std::fabs(game - Console(g)));
    Seen& s = g_logged[key];
    if (now - s.t < 1000000) return;
    s.t = now;
    LOGR("pgr2: doppler: %s %08X car %d: %.1f m, closing %.1f m/s (smoothed %.1f), k %.3f, console %.4f, used %.4f", what, key, car,
         g.dist, -g.v_r, -smooth, k, std::isfinite(game) ? game : Console(g), ours);  // the game's, worked out here when not called
}

}  // namespace

// how far the listener (the camera) is from a source, metres: the engine synth's cabin and outside sound
static float ListenerDistance(uint32_t src) {
    const uint32_t m = R32(kManager), listener = m ? R32(m + kListener) : 0;
    if (!listener) return 100.0f;
    const Vec a = V(listener + kListenerPos), b = V(src + kSourcePos);
    const float d = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    return std::isfinite(d) ? d : 100.0f;
}

// float source::Doppler(float k): a moving source, ret 4
X86_FUNC(sub_0011DAC0) {
    const uint32_t src = ctx.ecx;
    const float k = F(ctx.esp + 4);
    g_moving++;
    if (!pgr2::doppler && !LogOn()) {
        __imp__sub_0011DAC0(ctx, base);
        pgr2::EngineSynthDoppler(src, float(X87_ST(0)), ListenerDistance(src));
        return;
    }
    const uint32_t m = R32(kManager), listener = m ? R32(m + kListener) : 0;
    const Geometry g = Measure(listener, V(src + kSourcePos), V(src + kSourceVel), k);
    float game = NAN;
    if (!pgr2::doppler) {
        __imp__sub_0011DAC0(ctx, base);
        game = float(X87_ST(0));
    } else {
        ctx.esp += 8;  // the return address and k
    }
    const int64_t now = NowUs();
    std::lock_guard lock(g_mutex);
    if (listener) WatchListener(listener, now);
    const float smooth = g.ok ? Smoothed(src, g.v_r, now) : 0.0f;
    const float ours = pgr2::doppler ? Finite(Strong(g, smooth)) : game;
    if (LogOn()) LogSource(src, "car", int(R32(src + kSourceCar)), g, k, game, ours, smooth, now);
    if (pgr2::doppler) x87_push(ctx, double(ours));
    pgr2::EngineSynthDoppler(src, ours, ListenerDistance(src));
}

// float emitter::FixedDoppler(float k, listener): a sound at a fixed point, ret 8
X86_FUNC(sub_0012F020) {
    const uint32_t emitter = ctx.ecx, listener = R32(ctx.esp + 8);
    const float k = F(ctx.esp + 4);
    g_fixed++;
    if (!pgr2::doppler && !LogOn()) {
        __imp__sub_0012F020(ctx, base);
        return;
    }
    const Geometry g = Measure(listener, V(emitter + kFixedPos), V(emitter + kFixedVel), k);
    float game = NAN;
    if (!pgr2::doppler) {
        __imp__sub_0012F020(ctx, base);
        game = float(X87_ST(0));
    } else {
        ctx.esp += 12;  // the return address, k and the listener
    }
    const int64_t now = NowUs();
    std::lock_guard lock(g_mutex);
    if (listener) WatchListener(listener, now);
    // a fixed point keeps the game's own curve and k (1, 3 or 15: what they are is not known), only smoothed and held
    // across camera cuts as the cars are
    const float smooth = g.ok ? Smoothed(emitter, g.v_r, now) : 0.0f;
    const float ours = pgr2::doppler ? Finite(Console(g, smooth)) : game;
    if (LogOn()) LogSource(emitter, "point", -1, g, k, game, ours, smooth, now);
    if (pgr2::doppler) x87_push(ctx, double(ours));
}

// the emitter update, wrapped only to count (PGR2_DOPPLER_LOG): how many run and how many end with a factor other than 1
X86_FUNC(sub_0012F740) {
    const uint32_t emitter = ctx.ecx;
    __imp__sub_0012F740(ctx, base);
    pgr2::SurroundEmitter(emitter);
    if (!LogOn()) return;
    g_updates++;
    if (F(emitter + kEmitterFactor) != 1.0f) g_shifted++;
    static std::atomic<int64_t> last{0};
    const int64_t now = NowUs();
    if (now - last.load() < 5000000) return;
    last = now;
    float check;
    {
        std::lock_guard lock(g_mutex);
        check = g_check;
        g_check = 0;
    }
    LOGR("pgr2: doppler: in 5 s %u emitter updates, %u with a factor other than 1; %u moving and %u fixed calls; "
         "reading off the game's by %.6f at most; %u camera cuts so far",
         g_updates.exchange(0), g_shifted.exchange(0), g_moving.exchange(0), g_fixed.exchange(0), check, g_cuts);
}
