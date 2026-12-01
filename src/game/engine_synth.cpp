// Engine Samples: Synth (setting engine_synth, off by default; `PGR2_ENGINE_SYNTH=1`). Each car's engine is made by the
// synth in engine_synth_core.h, tuned beforehand to that car's own loops (engine_synth_cars.inc, written by
// tools/engine-sandbox/pretune.mjs), in place of the game's loops.
//
// Where it goes in (FINDINGS "Sound"): all of a car's engine loops, and nothing else, send to mix bin 11 + the car's
// index; the DSP image's distortion works that bin and the car's FX-in voice plays it. Here the bin's samples are
// replaced after that effect (the synth does not go through the console's hard clip), so the game's own panning,
// distance level, volume curve and reverb send stay. The loops still play, unheard, and are used for two things: the
// synth is silent while they are, and its level follows theirs while the throttle is down. Some loops also play
// straight to the speakers; that copy is faded out as the synth fades in (GameInfo::sender_dry_level).
//
// From the game: the car's revs and throttle from its engine sound's inputs after each update (0x11F460: the RPM input at
// object+0x310 is the engine's rpm / 10,000, THRO at +0x33C, each value at +8; object+4 is the car's index), its name
// from the definition set up for it (sound_banks.cpp), and its Doppler factor (doppler.cpp). The game's per loop low
// pass and EQ filters shape the loops, not the synth.
//
// Not heard by anyone yet. A car with no tuning (the disc's "default", DLC cars), a bin with no
// fresh inputs, and every bin with the setting off keep the game's own sound.
// PGR2_ENGINE_SYNTH_LOG=1: every 5 s each live slot's revs, throttle, levels, gain and the time its blocks took.
// PGR2_ENGINE_SYNTH_FLIP=N (testing): the setting turned on and off every N seconds, to try the change in play.
#include "engine_synth.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "engine_synth_core.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern bool engine_synth;  // src/common/game_info.cpp
}

X86_EXTERN_FUNC(__imp__sub_0011F460);

namespace {
using namespace pgr2::synth;
struct CarTuning {
    const char* name;
    int layout;
    int redline;
    Aspiration aspiration;
    Response response;
    Tuning tuning;
};
#include "engine_synth_cars.inc"

constexpr int kSlots = 8, kRate = 48000, kChunk = 256;
constexpr float kWet = 0.7f;           // of the exhaust through the impulse response, as the tuning had it
constexpr float kCeiling = 1.6f;       // the guard on a bin's samples: straight to 0.96, never past 1.57
constexpr double kStrength = 0.8;      // of the tuned equaliser (the sandbox's default)
constexpr double kRpmScale = 10000;    // the game's RPM input is the engine's rpm over this
constexpr int64_t kStaleMs = 1000;     // inputs older than this: the car's sound is not being updated
// a synth just started runs unheard while its pipes fill, and measures its own level once they have
constexpr uint32_t kSettle = kRate / 20, kWarm = kRate * 3 / 20;  // 50 and 150 ms

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// what the game's thread writes and the audio thread reads
struct Inputs {
    std::atomic<float> rev{0}, throttle{0}, doppler{1};
    std::atomic<int64_t> when{0};
    std::atomic<uint32_t> object{0};
};
Inputs g_in[kSlots];

// one slot's synth. Made on the game's thread (the response allocates), run on the audio thread under g_mutex
struct Slot {
    const CarTuning* car = nullptr;
    Engine engine;
    Convolver echo;
    Peak eq[kBands];
    float mix = 0;    // 0 the game's sound, 1 the synth
    float gate = 0;   // silent while the loops are
    double heard_orig = 0, heard_synth = 0;  // mean squares, followed while the throttle is down
    double gain = 0;  // that brings the synth to the loops' level
    double level = 1, level_was = 1;
    uint32_t age = 0;  // frames since it started
    double warm_orig = 0, warm_synth = 0;
    bool running = false;
};
std::mutex g_mutex;
std::unique_ptr<Slot> g_slot[kSlots];
std::atomic<bool> g_have[kSlots];
std::atomic<float> g_dry[kSlots];
std::atomic<int64_t> g_dry_when[kSlots];

const CarTuning* FindCar(std::string name) {
    if (const size_t folder = name.find_last_of("\\/"); folder != std::string::npos) name.erase(0, folder + 1);
    for (const char* suffix : {"_pcm", "_ai"}) {
        for (char& c : name) c = char(std::tolower((unsigned char)c));
        const size_t n = std::strlen(suffix);
        if (name.size() > n && !name.compare(name.size() - n, n, suffix)) name.resize(name.size() - n);
    }
    for (const CarTuning& car : kCars)
        if (name == car.name) return &car;
    return nullptr;
}

bool LogOn() {
    static const bool on = [] {
        const char* e = std::getenv("PGR2_ENGINE_SYNTH_LOG");
        return e && *e && *e != '0';
    }();
    return on;
}
struct Seen {
    double in = 0, out = 0, orig = 0, us_max = 0, us = 0;
    uint64_t frames = 0, blocks = 0;
};
Seen g_seen[kSlots];

float F(uint32_t address) {
    const uint32_t v = kernel::R32(address);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

// one chunk of a slot's synth, in the bin's units, before its level is matched to the loops'
void Render(Slot& s, float rev, float throttle, float doppler, float* out, uint32_t frames) {
    s.engine.p.rpm = std::max(600.0, double(rev) * kRpmScale);
    s.engine.p.throttle = std::clamp(throttle, 0.0f, 1.0f);
    s.engine.p.transpose = 12 * std::log2(std::clamp(double(doppler), 0.5, 2.0));
    double gains[kBands], level_db = 0;
    TuningAt(s.car->tuning, rev, gains, level_db);
    for (int b = 0; b < kBands; b++) s.eq[b].set(BandHz(b), kEqQ, gains[b] * kStrength, kRate);
    s.level_was = s.level;
    s.level = std::pow(10.0, level_db / 20);
    float exhaust[kChunk], direct[kChunk];
    s.engine.process(exhaust, direct, frames);
    for (uint32_t i = 0; i < frames; i++) {
        double y = double(exhaust[i]) * (1 - kWet) + double(s.echo.run(exhaust[i])) * kWet + direct[i];
        for (Peak& f : s.eq) y = f.run(y);
        out[i] = float(y * (s.level_was + (s.level - s.level_was) * (i + 1) / double(frames)));
    }
}
}  // namespace

namespace pgr2 {

void EngineSynthCar(int32_t slot, const char* definition) {
    if (slot < 0 || slot >= kSlots) return;
    const CarTuning* car = FindCar(definition);
    std::unique_ptr<Slot> made;
    if (car) {
        made = std::make_unique<Slot>();
        made->car = car;
        const Layout& layout = kLayouts[car->layout];
        made->engine.set_layout(layout);
        made->engine.p.redline = car->redline;
        made->engine.p.aspiration = car->aspiration;
        made->echo.set(MakeResponse(car->response, kRate, layout.pipe[0]));
    }
    std::unique_ptr<Slot> old;
    {
        std::lock_guard lock(g_mutex);
        old = std::move(g_slot[slot]);
        g_slot[slot] = std::move(made);
        g_have[slot] = car != nullptr;
        g_dry[slot] = 1.0f;
    }
    g_in[slot].when = 0;  // this car's own inputs, once they come
    LOGR("pgr2: engine synth: car %d %s: %s", slot, definition, car ? car->name : "no tuning, the game's own sound");
}

void EngineSynthDoppler(uint32_t source, float factor) {
    for (Inputs& in : g_in)
        if (in.object == source && factor > 0 && std::isfinite(factor)) in.doppler = factor;
}

bool EngineSynthWants(uint32_t slot) {
    if (slot >= kSlots || !g_have[slot]) return false;
    return engine_synth || g_dry[slot] < 1.0f;  // on, or the synth still to fade out
}

bool EngineSynthProcess(uint32_t slot, const float* mixed, float* x, uint32_t frames) {
    if (slot >= kSlots) return false;
    std::lock_guard lock(g_mutex);
    Slot* s = g_slot[slot].get();
    if (!s) return false;
    const auto start = std::chrono::steady_clock::now();
    const float rev = g_in[slot].rev, throttle = g_in[slot].throttle, doppler = g_in[slot].doppler;
    const int64_t when = g_in[slot].when;
    const bool fresh = when && NowMs() - when < kStaleMs && std::isfinite(rev) && std::isfinite(throttle);
    const float want = engine_synth && fresh ? 1.0f : 0.0f;
    if (want == 0 && s->mix == 0) {
        s->running = false;
        g_dry[slot] = 1.0f;
        return false;
    }
    if (!s->running) {  // starting: at the car's revs, not gliding to them
        s->engine.jump(std::max(600.0, double(rev) * kRpmScale), throttle);
        s->engine.p.rpm = std::max(600.0, double(rev) * kRpmScale), s->engine.p.throttle = throttle;
        s->heard_orig = s->heard_synth = s->gain = 0, s->gate = 0;
        s->warm_orig = s->warm_synth = 0, s->age = 0;
        s->running = true;
    }
    for (uint32_t done = 0; done < frames;) {
        const uint32_t n = std::min<uint32_t>(frames - done, kChunk);
        float made[kChunk];
        Render(*s, fresh ? rev : float(s->engine.p.rpm / kRpmScale), fresh ? throttle : 0.0f, doppler, made, n);
        double in = 0, orig = 0, synth = 0;
        for (uint32_t i = 0; i < n; i++) {
            in += double(mixed[done + i]) * mixed[done + i];
            orig += double(x[done + i]) * x[done + i];
            synth += double(made[i]) * made[i];
        }
        in /= n, orig /= n, synth /= n;
        const float open = float(std::clamp((std::sqrt(in) - 0.0003) / 0.001, 0.0, 1.0));  // are the loops sounding
        // the level: the loops' as the console would play them, followed over half a second while the throttle is down,
        // so that lifting off sounds as much quieter as the synth makes it. Found quickly at first
        double gain_was = s->gain;
        const bool heard = open >= 1 && orig > 1e-8 && synth > 1e-10;
        s->age = std::min(s->age + n, 2 * kWarm);
        if (s->gain == 0) {  // the first level, from the loops and the synth over the end of the warm up
            if (heard && s->age > kSettle) s->warm_orig += orig * n, s->warm_synth += synth * n;
            if (s->age >= kWarm && s->warm_synth > 0) {
                s->gain = std::clamp(std::sqrt(s->warm_orig / s->warm_synth), 0.001, 12.0);
                s->heard_synth = std::max(synth, 1e-10);
                s->heard_orig = s->heard_synth * s->gain * s->gain;
            }
        } else if (heard && throttle > 0.7f) {
            const double a = 1.0 - std::exp(-double(n) / (0.5 * kRate));
            s->heard_orig += a * (orig - s->heard_orig);
            s->heard_synth += a * (synth - s->heard_synth);
            s->gain = std::clamp(std::sqrt(s->heard_orig / s->heard_synth), 0.001, 12.0);
        }
        if (gain_was == 0) gain_was = s->gain;
        const float target = s->gain > 0 ? want : 0.0f;  // the game's sound until the synth has a level
        bool finite = true;
        for (uint32_t i = 0; i < n; i++) {
            s->gate += (open - s->gate) * (open > s->gate ? 0.002f : 0.00035f);  // about 10 and 60 ms
            const float step = 1.0f / (0.03f * kRate);                            // 30 ms between the two sounds
            s->mix = target > s->mix ? std::min(target, s->mix + step) : std::max(target, s->mix - step);
            const double gain = gain_was + (s->gain - gain_was) * (i + 1) / double(n);
            // a guard only, with room over the peaks: the bin still goes through the car's own level (its FX-in voice)
            const float y = SoftLimit(float(made[i] * gain) / kCeiling) * kCeiling * s->gate;
            finite &= std::isfinite(y);
            made[i] = y;
        }
        if (!finite) {  // never expected: drop the car back to the game's sound and say so
            LOGR_FIRST(4, "pgr2: engine synth: car %u made a value that is not a number: the game's own sound again", slot);
            g_slot[slot].reset();
            g_have[slot] = false;
            g_dry[slot] = 1.0f;
            return done > 0;
        }
        for (uint32_t i = 0; i < n; i++) x[done + i] = x[done + i] * (1 - s->mix) + made[i] * s->mix;
        if (LogOn()) {
            Seen& seen = g_seen[slot];
            seen.in += in * n, seen.orig += orig * n, seen.frames += n;
            for (uint32_t i = 0; i < n; i++) seen.out += double(x[done + i]) * x[done + i];
        }
        done += n;
    }
    g_dry[slot] = 1.0f - s->mix;
    g_dry_when[slot] = NowMs();
    if (LogOn()) {
        Seen& seen = g_seen[slot];
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
        seen.us += us, seen.us_max = std::max(seen.us_max, us), seen.blocks++;
        if (seen.frames >= 5 * kRate) {
            LOGR("pgr2: engine synth: car %u %-14s rev %.3f throttle %.2f doppler %.3f | rms: loops mixed %.4f, console %.4f, "
                 "played %.4f | gain %.2f mix %.2f | %.0f us a block on average, %.0f at most",
                 slot, s->car->name, rev, throttle, doppler, std::sqrt(seen.in / seen.frames), std::sqrt(seen.orig / seen.frames),
                 std::sqrt(seen.out / seen.frames), s->gain, s->mix, seen.us / seen.blocks, seen.us_max);
            seen = Seen{};
        }
    }
    return true;
}

float EngineSynthDryLevel(uint32_t bin) {
    const uint32_t slot = bin - 11;
    if (slot >= kSlots) return 1.0f;
    const float dry = g_dry[slot];
    // a bin no longer worked (its FX-in voice stopped) gets its loops back
    return dry < 1.0f && NowMs() - g_dry_when[slot] < 100 ? dry : 1.0f;
}

}  // namespace pgr2

// the car's engine sound update (thiscall on the car's audio object): its inputs are read after it
X86_FUNC(sub_0011F460) {
    const uint32_t object = ctx.ecx;
    __imp__sub_0011F460(ctx, base);
    static const int flip = [] {
        const char* e = std::getenv("PGR2_ENGINE_SYNTH_FLIP");
        return e ? std::atoi(e) : 0;
    }();
    if (flip > 0) pgr2::engine_synth = (NowMs() / 1000 / flip) & 1;
    const uint32_t car = kernel::R32(object + 4);
    if (car >= kSlots) return;
    const uint32_t rpm = kernel::R32(object + 0x310), throttle = kernel::R32(object + 0x33C);
    if (!rpm || !throttle) return;
    Inputs& in = g_in[car];
    in.object = object;
    in.rev = F(rpm + 8);
    in.throttle = F(throttle + 8);
    in.when = NowMs();
}
