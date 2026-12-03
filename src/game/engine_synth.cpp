// Engine Samples: Synth (setting engine_synth, off by default; `PGR2_ENGINE_SYNTH=1`). Each car's engine is made by the
// synth in engine_synth_core.h, tuned beforehand to that car's own loops (engine_synth_cars.inc, written by
// tools/engine-sandbox/pretune.mjs), in place of the game's loops.
//
// Where it goes in (FINDINGS "Sound"): all of a car's engine loops, and nothing else, send to mix bin 11 + the car's
// index; the DSP image's distortion works that bin and the car's FX-in voice plays it. Here the bin's samples are
// replaced before that effect (GameInfo::fx_source), so the synth is treated as the loops are:
// - the loops' own low pass and EQ (those of the loudest one), run on the synth the same way;
// - the engine distortion, Console, Smooth or Off (with Smooth, the same saturation, driven as the loudest loop is);
// - the copy some loops also play straight to the speakers and the reverb: faded out for the loops and played for the
//   synth at the same levels for what is in the bin (sender_dry_level, FxSource::beside);
// - the FX-in voice's pan, distance level, volume curve and reverb send, so the game's reverb and Street reverb;
// - Doppler: the whole synth sound, echoes and noises too, played faster or slower as a recording is.
// The loops still play, unheard: the synth is silent while they are, and its level follows theirs, before the effect,
// while the throttle is down. The player's car's synth is also kPlayerBoost louder after the effect. Turbo cars and
// supercharged ones have the synth's own whine (the user's choice: it goes through the same effects), beside the turbo
// and compressor sounds the game plays itself.
//
// From the game: the car's revs and throttle from its engine sound's inputs after each update (0x11F460: the RPM input at
// object+0x310 is the engine's rpm / 10,000, THRO at +0x33C, each value at +8; object+4 is the car's index), its name
// from the definition set up for it (sound_banks.cpp), and its Doppler factor (doppler.cpp). The game's per loop low
// pass and EQ filters are read from the mixer (above).
//
// A car with no tuning (the disc's "default", DLC cars), a bin with no
// fresh inputs, and every bin with the setting off keep the game's own sound.
// PGR2_ENGINE_SYNTH_LOG=1: every 5 s each live slot's revs, throttle, levels, gain and the time its blocks took.
// PGR2_ENGINE_SYNTH_LOG=2: also a line a block for car 0 (revs, throttle, the loops' and the synth's levels, gain, gate, mix).
// PGR2_ENGINE_SYNTH_FLIP=N (testing): the setting turned on and off every N seconds, to try the change in play.
#include "engine_synth.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "app/app.h"
#include "core/log.h"
#include "cpu/x86_ops.h"
#include "engine_synth_core.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern bool engine_synth, engine_extras, engine_distortion, engine_distortion_smooth;  // src/common/game_info.cpp
extern uint32_t synth_pops, synth_whine, synth_brightness, synth_echo;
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
// Full + Extras: the extras alone are all sharp bursts, so less of the response and of the equaliser (both tuned for the
// steady engine, and ringing on a bang), and their peaks held under this by turning them down, not by clipping
// They are added after the console's effect, which would bury and clip them: the peak is so many times the loops' level
// (rms) there, at most kExtrasPeak. Before it, they are made to a peak of 1; their copy beside the bin is that many times
// the loops' level in the bin
constexpr float kExtrasWet = 0.3f, kExtrasPeak = 0.9f, kExtrasOver = 4.0f, kExtrasGain = 0.67f;
constexpr float kExtrasBeside = 5.0f;
constexpr double kExtrasStrength = 0.35;
constexpr double kPopTone = 2400;      // Hz, the pops' low pass at the middle of Synth Brightness
constexpr double kRpmScale = 10000;    // the game's RPM input is the engine's rpm over this
constexpr float kPlayerBoost = 1.41f;  // the player's synth after the effect, +3 dB: the user found it a little quiet
constexpr int64_t kStaleMs = 1000;     // inputs older than this: the car's sound is not being updated
// a synth just started runs unheard while its pipes fill, and measures its own level once they have
constexpr uint32_t kSettle = kRate / 20, kWarm = kRate * 3 / 20;  // 50 and 150 ms

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// what the game's thread writes and the audio thread reads
struct Inputs {
    std::atomic<float> rev{0}, throttle{0}, doppler{1}, distance{100};  // distance: the camera's from the car, metres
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
    // Doppler: the synth runs at its own time and is read at the factor's pace
    float made_was[4] = {};  // its last samples, for the 4 point interpolation
    double made_at = 0;      // how far between made_was[1] and [2] the next output is
    // the loops' filters, followed as the mixer follows them
    float lp_g = 0, lp_k = 1, lp_mix = 0, eq_g = 0, eq_k = 1, eq_gain = 0, lp_s[2] = {}, eq_s[2] = {};
    bool tuned_filters = false;
    float smooth_drive = 0, smooth_gain = 0;  // Smooth distortion: into the saturation, and back to the loops' level
    float unsaturated = 0;  // the loops' level before Smooth's saturation over their level in the bin; 0 not yet known
    uint32_t age = 0;  // frames since it started
    double warm_orig = 0, warm_synth = 0;
    bool running = false, extras_mode = false;
    float camera = 100;  // the camera's distance from the car, metres
    float cabin = 0, cabin_lp = 0;  // 1 when the camera is in the car; the muffled exhaust's filter state
    float peak = 0;  // the extras' peak, followed, that their limiter turns down by
    // the extras made this block (peak 1), for after the effect, and the loops' mean square there
    std::vector<float> extras;
    double heard_after = 0, added_peak = 0;
    uint64_t after_frames = 0;
    float env_fast = 0, env_slow = 0;  // of the synth, to find its pops and barks (sounds that start suddenly)
    double base_sat = 1;  // how hard Smooth distortion drives this car's engine
    double base_pops = 0.4, base_burble = 0, base_boost = 0.5, base_tone = 0.5;  // the car's, before the sliders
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

// how a car limits its revs and what it does with the throttle shut. A fuel cut leaves unburnt fuel to bang in the
// exhaust; an ignition or throttle cut is a dull flutter; old cars and racers cut harder and louder, turbo cars add
// the bangs of a wastegate and of anti lag
struct Style {
    const char* what;
    double rate, keep, pop, pops, burble;  // cut rate scale, firing left in a cut, pop size, pops and burble off the throttle
    double bark, edge, mech, valve, whine;  // intake bark, harshness under load, gear whine, valve gear, turbo/blower whine
    double sat;  // how hard Smooth distortion drives the engine (a raw car's grit; a modern road car's is gentler)
};
constexpr Style kRacing{"racing: hard fuel cut, fast, loud bangs", 1.3, 0.05, 1.5, 0.9, 1.0, 1.0, 0.9, 1.0, 1.0, 1.0, 1.4};
constexpr Style kClassic{"classic: slow rough cut, open exhaust bangs", 0.7, 0.1, 1.3, 0.7, 0.8, 0.6, 0.5, 0.4, 0.8, 1.0, 1.1};
constexpr Style kSport{"sport: fast cut, sharp crack", 1.2, 0.1, 1.1, 0.6, 0.6, 0.8, 0.8, 0.6, 1.0, 1.0, 1.2};
constexpr Style kModern{"modern road: soft ignition cut, dull flutter", 0.85, 0.5, 0.4, 0.3, 0.25, 0.4, 0.4, 0.3, 0.4, 0.9, 0.7};
constexpr Style kTurbo{"turbo: bangs and flutter, anti lag", 1.0, 0.1, 1.2, 1.0, 1.1, 1.0, 0.7, 0.6, 0.7, 1.2, 1.2};
constexpr Style kKart{"kart: very fast raw cut, small cracks", 1.8, 0.2, 0.6, 0.4, 0.2, 0.6, 1.0, 0.2, 0.3, 1.0, 1.5};
constexpr Style kRotary{"rotary: buzzing fast cut, raspy cracks", 1.5, 0.15, 1.0, 0.8, 0.9, 0.8, 1.0, 0.5, 0.1, 1.0, 1.3};
constexpr Style kVtec{"high revving four: fast clean cut, sharp small cracks", 1.5, 0.15, 0.8, 0.4, 0.4, 0.9, 0.8, 0.6, 1.2, 1.0, 1.1};
constexpr Style kExotic{"exotic: fast smooth cut, clean loud crack, long burble", 1.25, 0.08, 1.2, 0.8, 1.0, 0.9, 0.8, 0.8, 0.9, 1.0, 1.2};
constexpr Style kMuscle{"V8 muscle: slow cut, deep thuds, heavy burble", 0.6, 0.1, 1.5, 0.9, 1.2, 0.5, 0.6, 0.3, 1.0, 1.0, 1.2};
constexpr Style kBoxer{"boxer: uneven cut, burbling pops", 0.9, 0.12, 1.0, 0.8, 1.0, 0.6, 0.6, 0.5, 0.7, 1.0, 1.0};
constexpr Style kDiesel{"turbo diesel: slow soft cut, clatter, no crackle", 0.6, 0.5, 0.3, 0.05, 0.1, 0.6, 0.5, 0.5, 2.0, 1.0, 1.0};
const Style& StyleOf(const CarTuning& car) {
    static const std::pair<const char*, const Style*> kNamed[] = {
        {"kz1", &kKart}, {"iceni", &kDiesel},
        {"gt1", &kRacing}, {"gt3", &kRacing}, {"s7r", &kRacing}, {"speed12", &kRacing}, {"caterham7", &kRacing},
        {"cc_vbs", &kRacing}, {"feroce", &kRacing}, {"f40", &kRacing}, {"stratos", &kRacing},
        {"rx7", &kRotary}, {"rx8", &kRotary},
        {"civic", &kVtec}, {"integra", &kVtec}, {"s2000", &kVtec}, {"exige", &kVtec}, {"elise", &kVtec}, {"nsx", &kVtec},
        {"cliov6", &kVtec},
        {"zonda", &kExotic}, {"enzo", &kExotic}, {"f50", &kExotic}, {"f355", &kExotic}, {"f360", &kExotic},
        {"f360m", &kExotic}, {"f360sp", &kExotic}, {"f360st", &kExotic}, {"f550", &kExotic}, {"f575", &kExotic},
        {"carreragt", &kExotic}, {"vanquish", &kExotic}, {"f246", &kExotic}, {"f275", &kExotic}, {"f250", &kExotic},
        {"340", &kExotic}, {"f512", &kExotic},
        {"cobra", &kMuscle}, {"mustang", &kMuscle}, {"mustang1970", &kMuscle}, {"camero", &kMuscle}, {"cameroz28", &kMuscle},
        {"stingray", &kMuscle}, {"z06", &kMuscle}, {"transam", &kMuscle}, {"viper", &kMuscle}, {"vipergts", &kMuscle},
        {"gt40", &kMuscle}, {"ssr", &kMuscle}, {"aero8", &kMuscle}, {"svt_lightning", &kMuscle}, {"gt40_2002", &kMuscle},
        {"911", &kBoxer}, {"966", &kBoxer}, {"550", &kBoxer}, {"beetle", &kBoxer}, {"boxster", &kBoxer},
        {"2000gt", &kClassic}, {"300sl", &kClassic}, {"e_type", &kClassic}, {"datsun_240z", &kClassic}, {"esprit", &kClassic},
        {"gto", &kClassic}, {"tamora", &kSport}, {"tuscan", &kSport}, {"m3", &kSport}, {"z4", &kModern},
        {"bentleygt", &kModern}, {"cayenne", &kModern}, {"ml55", &kModern}, {"x5", &kModern}, {"xc90", &kModern},
        {"sc430", &kModern}, {"sl55", &kModern}, {"xlr", &kModern}, {"xkr", &kModern}, {"clk", &kModern},
        {"golfr32", &kModern}, {"ttv6", &kModern}, {"tt", &kModern}, {"mini", &kModern}, {"spider", &kModern},
        {"default", &kModern}, {"mazda_roadster", &kModern}, {"mr2_s", &kModern}, {"vx220", &kModern}, {"350z", &kModern},
        {"s4", &kModern}, {"rs6", &kModern},
        {"skyline", &kTurbo}, {"supra", &kTurbo}, {"lancer", &kTurbo}, {"wrx", &kTurbo}, {"focusrs", &kTurbo},
        {"seat_leon", &kTurbo}, {"gto_twinturbo", &kTurbo}, {"959", &kTurbo}, {"966turbo", &kTurbo}, {"996turbo", &kTurbo},
        {"gt2", &kTurbo}, {"vx220turbo", &kTurbo}, {"delta", &kTurbo}, {"m12", &kTurbo}, {"xj220", &kTurbo},
    };
    for (const auto& [name, style] : kNamed)
        if (!std::strcmp(name, car.name)) return *style;
    // any other: by what it is
    if (car.aspiration == Aspiration::turbo) return kTurbo;
    if (car.redline >= 7500) return kSport;
    return kModern;
}

int LogLevel() {
    static const int level = [] {
        const char* e = std::getenv("PGR2_ENGINE_SYNTH_LOG");
        return e ? std::atoi(e) : 0;
    }();
    return level;
}
bool LogOn() {
    static const bool on = [] {
        const char* e = std::getenv("PGR2_ENGINE_SYNTH_LOG");
        return e && *e && *e != '0';
    }();
    return on;
}
struct Seen {
    double out = 0, orig = 0, us_max = 0, us = 0;
    uint64_t frames = 0, blocks = 0;
};
Seen g_seen[kSlots];

float F(uint32_t address) {
    const uint32_t v = kernel::R32(address);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

// one chunk of the synth with its impulse response and tuning, at its own pace
void Render(Slot& s, float rev, float throttle, float* out, uint32_t frames) {
    // the player's sliders (percent), over the car's own character
    // 1 inside the car (the cockpit, bonnet and bumper views, up to about 3 m), 0 from a chase camera (over 5 m)
    s.cabin += (std::clamp((5.0f - s.camera) / 2.0f, 0.0f, 1.0f) - s.cabin) * 0.05f;
    s.engine.p.pops = s.base_pops * pgr2::synth_pops / 100.0;
    s.engine.p.burble = s.base_burble * pgr2::synth_pops / 100.0;
    s.engine.p.boost = s.base_boost * pgr2::synth_whine / 100.0;
    s.engine.p.tone = std::clamp(s.base_tone * pgr2::synth_brightness / 100.0, 0.05, 1.0);
    s.engine.p.pop_tone = std::clamp(kPopTone * pgr2::synth_brightness / 100.0, 600.0, 6000.0);
    s.engine.p.rpm = std::max(600.0, double(rev) * kRpmScale);
    s.engine.p.throttle = std::clamp(throttle, 0.0f, 1.0f);
    double gains[kBands], level_db = 0;
    TuningAt(s.car->tuning, rev, gains, level_db);
    for (int b = 0; b < kBands; b++) s.eq[b].set(BandHz(b), kEqQ, gains[b] * (s.extras_mode ? kExtrasStrength : kStrength), kRate);
    s.level_was = s.level;
    s.level = std::pow(10.0, level_db / 20);
    float exhaust[kChunk], direct[kChunk];
    s.engine.process(exhaust, direct, frames);
    // in the cabin the exhaust is muffled and further away, and the intake and the machinery are close: the same engine
    // heard from inside. The level is followed from the loops afterwards, so only the balance and the tone change here
    const double cabin = s.cabin, lp_a = 1 - std::exp(-2 * 3.14159265 * 1800.0 / kRate);
    for (uint32_t i = 0; i < frames; i++) {
        const double wet = s.extras_mode ? kExtrasWet : kWet;
        double pipe = double(exhaust[i]) * (1 - wet) + double(s.echo.run(exhaust[i])) * wet;
        s.cabin_lp += float(lp_a * (pipe - s.cabin_lp));
        pipe = (pipe + (s.cabin_lp - pipe) * 0.7 * cabin) * (1 - 0.35 * cabin);
        double y = pipe + double(direct[i]) * (1 + 1.2 * cabin);
        for (Peak& f : s.eq) y = f.run(y);
        out[i] = float(y * (s.level_was + (s.level - s.level_was) * (i + 1) / double(frames)));
    }
}

// the same, heard through Doppler: as many of the synth's samples as the factor asks for each one played, so every part
// of the sound moves in pitch together, as a recording played faster or slower does
void RenderDoppler(Slot& s, float rev, float throttle, float doppler, float* out, uint32_t frames) {
    const double step = std::clamp(double(doppler), 0.5, 2.0);
    float own[2 * kChunk + 8];
    // exactly as many new samples as the read position passes, so the last four made are the four kept
    const uint32_t needed = ReadAhead(s.made_at, step, frames);
    for (uint32_t done = 0; done < needed;) {
        const uint32_t n = std::min<uint32_t>(needed - done, kChunk);
        Render(s, rev, throttle, own + 4 + done, n);
        done += n;
    }
    std::copy(s.made_was, s.made_was + 4, own);
    s.made_at = ReadAt(own, s.made_at, step, out, frames);
    std::copy(own + needed, own + needed + 4, s.made_was);
}

// the loops' low pass and parametric peak, as the mixer runs them on a voice (dsound.cpp), gliding as there
void FilterAsLoops(Slot& s, const app::FxSource& bin, float* x, uint32_t frames) {
    if (!s.tuned_filters) s.lp_g = bin.lp_g, s.lp_k = bin.lp_k, s.eq_g = bin.eq_g, s.eq_k = bin.eq_k, s.tuned_filters = true;
    for (uint32_t i = 0; i < frames; i++) {
        s.lp_g += (bin.lp_g - s.lp_g) * 0.01f, s.lp_k += (bin.lp_k - s.lp_k) * 0.01f;
        s.lp_mix = bin.lp_mix > s.lp_mix ? std::min(bin.lp_mix, s.lp_mix + 1.0f / 240) : std::max(bin.lp_mix, s.lp_mix - 1.0f / 240);
        s.eq_g += (bin.eq_g - s.eq_g) * 0.01f, s.eq_k += (bin.eq_k - s.eq_k) * 0.01f;
        s.eq_gain = bin.eq_gain > s.eq_gain ? std::min(bin.eq_gain, s.eq_gain + 1.0f / 240)
                                            : std::max(bin.eq_gain, s.eq_gain - 1.0f / 240);
        float v = x[i];
        auto section = [](float g, float k, float* z, float in, float& band) {
            const float a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = in - z[1], v1 = a1 * z[0] + a2 * v3, v2 = z[1] + a2 * z[0] + a3 * v3;
            z[0] = 2 * v1 - z[0], z[1] = 2 * v2 - z[1];
            band = v1;
            return v2;
        };
        if (s.lp_g > 0) {
            float band;
            const float low = section(s.lp_g, s.lp_k, s.lp_s, v, band);
            v += (low - v) * s.lp_mix;
        }
        if (s.eq_g > 0) {
            float band;
            section(s.eq_g, s.eq_k, s.eq_s, v, band);
            v += s.eq_gain * s.eq_k * band;
        }
        x[i] = v;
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
        // each car's character: its engine's layout and revs, with a small fixed difference of its own from its name
        uint32_t h = 2166136261u;
        for (const char* c = car->name; *c; c++) h = (h ^ uint8_t(*c)) * 16777619u;
        const double own = (h % 1000) / 1000.0 - 0.5;  // -0.5 .. 0.5
        Params& p = made->engine.p;
        const bool boosted = car->aspiration != Aspiration::na;
        const bool high = car->redline >= 8000;
        p.rough = std::clamp((layout.cylinders >= 8 ? 0.42 : layout.cylinders <= 4 ? 0.3 : 0.36) + 0.12 * own, 0.15, 0.6);
        p.growl = std::clamp((high ? 0.35 : 0.6) + 0.2 * own, 0.1, 0.9);
        p.sharp = high ? 0.3 : 0.2;
        const Style& style = StyleOf(*car);
        p.limiter = 1, p.bark = style.bark * (boosted ? 1.2 : 1.0), p.edge = style.edge, p.mech = style.mech, p.valve = style.valve;
        p.flutter = boosted ? 1.0 : 0.0;
        p.cut_rate = style.rate, p.cut_keep = style.keep, p.cut_pop = style.pop;
        made->base_pops = style.pops;
        made->base_sat = style.sat;
        made->base_burble = style.burble;
        made->base_boost = p.boost * style.whine * (car->aspiration == Aspiration::sc ? 1.3 : 1.0), made->base_tone = p.tone;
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
    LOGR("pgr2: engine synth: car %d %s: %s%s%s", slot, definition, car ? car->name : "no tuning, the game's own sound",
         car ? ", limiter " : "", car ? StyleOf(*car).what : "");
}

void EngineSynthDoppler(uint32_t source, float factor, float distance) {
    for (Inputs& in : g_in)
        if (in.object == source && factor > 0 && std::isfinite(factor)) in.doppler = factor, in.distance = distance;
}

bool EngineSynthPlaying(uint32_t slot) { return slot < kSlots && g_dry[slot] < 1.0f && NowMs() - g_dry_when[slot] < 100; }

void EngineSynthAfterEffect(uint32_t slot, float* x, uint32_t frames) {
    if (slot != 0) return;  // the player's car
    const float gain = 1 + (kPlayerBoost - 1) * (1 - g_dry[slot]);
    for (uint32_t i = 0; i < frames; i++) x[i] *= gain;
}

void EngineSynthSource(app::FxSource& bin) {
    // effect n works bin 11 + n, car n's
    const uint32_t slot = bin.bin - 11, frames = bin.frames;
    if (slot >= kSlots || bin.effect != slot || !g_have[slot] || (!engine_synth && !engine_extras && !(g_dry[slot] < 1.0f))) return;
    float layer = 0, total = 0;
    SmoothLayerLevels(slot, layer, total);  // asked every block, so they are this block's
    std::lock_guard lock(g_mutex);
    Slot* s = g_slot[slot].get();
    if (!s) return;
    const auto start = std::chrono::steady_clock::now();
    float* x = bin.samples;
    const float rev = g_in[slot].rev, throttle = g_in[slot].throttle, doppler = g_in[slot].doppler;
    s->camera = g_in[slot].distance;
    const int64_t when = g_in[slot].when;
    const bool fresh = when && NowMs() - when < kStaleMs && std::isfinite(rev) && std::isfinite(throttle);
    const float want = engine_synth && fresh ? 1.0f : 0.0f;
    // Full + Extras: the loops play as they are and the synth's pops and the like are added to them
    const bool extras = engine_extras && !engine_synth && fresh;
    if (s->extras_mode != extras) s->extras_mode = extras, s->running = false;  // the other kind of level: start again
    s->engine.p.extras_only = extras;
    if (want == 0 && s->mix == 0 && !extras) {
        s->running = false;
        g_dry[slot] = 1.0f;
        return;
    }
    if (!s->running) {  // starting: at the car's revs, not gliding to them
        s->engine.jump(std::max(600.0, double(rev) * kRpmScale), throttle);
        s->engine.p.rpm = std::max(600.0, double(rev) * kRpmScale), s->engine.p.throttle = throttle;
        s->heard_orig = s->heard_synth = s->gain = 0, s->gate = 0; s->peak = 0, s->heard_after = 0;
        s->warm_orig = s->warm_synth = 0, s->age = 0;
        s->tuned_filters = false, s->smooth_drive = s->smooth_gain = s->unsaturated = 0;
        s->running = true;
    }
    s->extras.clear();
    static std::vector<float> beside;  // the audio thread's only
    beside.assign(frames, 0.0f);
    static std::vector<float> echo;  // the same, to the reverb alone: the sudden sounds, louder
    echo.assign(frames, 0.0f);
    float most_sudden = 0;
    const float punch = 1.4f * pgr2::synth_echo / 100.0f;
    const bool smooth = engine_distortion && engine_distortion_smooth;
    // With Smooth, the bin already holds the loops saturated, which raises them many times over, while their direct
    // copies are not saturated. So the synth's direct copy is taken at the loops' level from before the saturation
    float direct_scale = 1.0f;
    if (smooth) {
        double bin_square = 0;
        for (uint32_t i = 0; i < frames; i++) bin_square += double(x[i]) * x[i];
        const float in_bin = float(std::sqrt(bin_square / std::max<uint32_t>(frames, 1)));
        if (total > 1e-6f && in_bin > 1e-5f) {
            const float now = std::clamp(total / in_bin, 0.0f, 1.5f);
            s->unsaturated = s->unsaturated > 0 ? s->unsaturated + (now - s->unsaturated) * 0.1f : now;
        }
        direct_scale = s->unsaturated;  // none until known
    }
    for (uint32_t done = 0; done < frames;) {
        const uint32_t n = std::min<uint32_t>(frames - done, kChunk);
        float made[kChunk];
        RenderDoppler(*s, fresh ? rev : float(s->engine.p.rpm / kRpmScale), fresh ? throttle : 0.0f, doppler, made, n);
        FilterAsLoops(*s, bin, made, n);
        double loops = 0, synth = 0;
        for (uint32_t i = 0; i < n; i++) {
            loops += double(x[done + i]) * x[done + i];
            synth += double(made[i]) * made[i];
        }
        loops /= n, synth /= n;
        const float open = float(std::clamp((std::sqrt(loops) - 0.0003) / 0.001, 0.0, 1.0));  // are the loops sounding
        // the level: the loops' going into the effect, followed over half a second while the throttle is down, so that
        // lifting off sounds as much quieter as the synth makes it (before whatever the distortion does to it)
        double gain_was = s->gain;
        const bool heard = open >= 1 && loops > 1e-10 && synth > 1e-10;
        s->age = std::min(s->age + n, 2 * kWarm);
        if (extras) {
            // the extras' level is the loops' alone, below
        } else if (s->gain == 0) {  // the first level, from the loops and the synth over the end of the warm up
            if (heard && s->age > kSettle) s->warm_orig += loops * n, s->warm_synth += synth * n;
            if (s->age >= kWarm && s->warm_synth > 0) {
                s->gain = std::clamp(std::sqrt(s->warm_orig / s->warm_synth), 0.0005, 24.0);
                s->heard_synth = std::max(synth, 1e-10);
                s->heard_orig = s->heard_synth * s->gain * s->gain;
            }
        } else if (heard && (throttle > 0.7f || loops > 2.0 * synth * s->gain * s->gain)) {
            // Under throttle, the level follows the loops slowly. Off the throttle it holds, so that lifting off is as
            // quiet as the synth makes it, unless the game's loops are far louder than that (the throttle read has
            // dropped out while the car is still sounding), when it follows them up quickly rather than cutting out
            const bool louder = throttle <= 0.7f;
            const double a = 1.0 - std::exp(-double(n) / ((louder ? 0.15 : 0.5) * kRate));
            s->heard_orig += a * (loops - s->heard_orig);
            s->heard_synth += a * (synth - s->heard_synth);
            s->gain = std::clamp(std::sqrt(s->heard_orig / s->heard_synth), 0.0005, 24.0);
        }
        if (extras && open >= 1 && loops > 1e-10) {  // the extras' level follows the loops': pops as loud as the engine they are over
            s->heard_orig += (loops - s->heard_orig) * (1.0 - std::exp(-double(n) / (0.5 * kRate)));
            s->gain = kExtrasGain;
        }
        if (gain_was == 0) gain_was = s->gain;
        const float target = s->gain > 0 ? want : 0.0f;  // the game's sound until the synth has a level
        bool finite = true;
        for (uint32_t i = 0; i < n; i++) {
            s->gate += (open - s->gate) * (open > s->gate ? 0.002f : 0.00035f);  // about 10 and 60 ms
            const double gain = gain_was + (s->gain - gain_was) * (i + 1) / double(n);
            // a guard only, with room over the peaks: the bin still goes through the effect and the car's own level
            float y = float(made[i] * gain);
            if (extras) {  // down at once for a bang, back over about 60 ms: its shape is kept
                s->peak = std::max(std::fabs(y), s->peak * 0.99965f);
                if (s->peak > 1.0f) y /= s->peak;
            }
            made[i] = SoftLimit(y / kCeiling) * kCeiling * s->gate;
            finite &= std::isfinite(made[i]);
        }
        if (LogLevel() >= 2 && slot == 0)
            LOGR("pgr2: engine synth block: t %lld car 0 rev %.3f thr %.2f open %.2f loops %.5f synth %.5f gain %.3f gate %.3f mix %.3f target %.0f age %u",
                 (long long)NowMs(), rev, throttle, open, std::sqrt(loops), std::sqrt(synth), s->gain, s->gate, s->mix, target, s->age);
        if (!finite) {  // never expected: drop the car back to the game's sound and say so
            LOGR_FIRST(4, "pgr2: engine synth: car %u made a value that is not a number: the game's own sound again", slot);
            g_slot[slot].reset();
            g_have[slot] = false;
            g_dry[slot] = 1.0f;
            return;
        }
        // beside the bin, as the loops' direct copies are: clean, before any distortion
        float clean[kChunk];
        std::copy(made, made + n, clean);
        // not the extras: mostly silence between bangs, so driving them to a layer's level would square every bang off
        if (smooth && !extras && layer > 1e-5f) {
            // Smooth saturates each loop alone before the sum, so the synth is saturated as one more layer: driven as
            // hard as the loudest loop is, then put back to the level it had, which already matches the loops' sum
            double before = 0;
            for (uint32_t i = 0; i < n; i++) before += double(made[i]) * made[i];
            const double rms = std::sqrt(before / n);
            if (rms > 1e-6) {
                const float drive = float(std::clamp(double(layer) / rms * s->base_sat, 0.05, 20.0));
                s->smooth_drive = s->smooth_drive > 0 ? s->smooth_drive + (drive - s->smooth_drive) * 0.2f : drive;
                for (uint32_t i = 0; i < n; i++) made[i] *= s->smooth_drive;
                FxSend(bin.effect, bin.state, bin.words, ~0u, made, n);
                double after = 0;
                for (uint32_t i = 0; i < n; i++) after += double(made[i]) * made[i];
                if (after > 1e-12) {
                    const float back = float(std::sqrt(before / after));
                    const float was = s->smooth_gain > 0 ? s->smooth_gain : back;
                    s->smooth_gain = was + (back - was) * 0.2f;
                    for (uint32_t i = 0; i < n; i++) made[i] *= was + (s->smooth_gain - was) * float(i + 1) / float(n);
                }
            }
        }
        for (uint32_t i = 0; i < n; i++) {
            const float step = 1.0f / (0.03f * kRate);  // 30 ms between the two sounds
            s->mix = target > s->mix ? std::min(target, s->mix + step) : std::max(target, s->mix - step);
            const float level = extras ? 1.0f : s->mix;  // the extras are added over the loops, not instead of them
            const float over = extras ? kExtrasBeside * float(std::sqrt(s->heard_orig)) : 1.0f;
            beside[done + i] = clean[i] * over * direct_scale * level * (slot == 0 ? kPlayerBoost : 1.0f);
            // a sudden sound (a pop, a bark): the fast level well over the slow one. It goes to the reverb as well,
            // so the street answers it, where the steady engine's own reverb is left as it was
            const float a = std::fabs(clean[i]);
            s->env_fast += (a - s->env_fast) * 0.04f, s->env_slow += (a - s->env_slow) * 0.0007f;
            const float sudden = std::max(0.0f, s->env_fast - 1.5f * s->env_slow) / (s->env_fast + 1e-6f);
            echo[done + i] = beside[done + i] * sudden * punch;
            most_sudden = std::max(most_sudden, sudden * level);
            if (extras)
                s->extras.push_back(made[i]);  // the loops are left as they are: added after the effect
            else
                x[done + i] = x[done + i] * (1 - s->mix) + made[i] * s->mix;
        }
        if (LogOn()) {
            Seen& seen = g_seen[slot];
            seen.orig += loops * n, seen.frames += n;
            for (uint32_t i = 0; i < n; i++) seen.out += double(x[done + i]) * x[done + i];
        }
        done += n;
    }
    bin.beside = beside.data();
    bin.beside_reverb = echo.data();
    // the steady engine's own reverb ducks as a pop goes by, so the pop's echo stands out of it
    bin.reverb_scale = 1.0f - std::clamp(0.6f * pgr2::synth_echo / 100.0f, 0.0f, 0.8f) * most_sudden;
    g_dry[slot] = 1.0f - s->mix;
    g_dry_when[slot] = NowMs();
    if (LogOn()) {
        Seen& seen = g_seen[slot];
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
        seen.us += us, seen.us_max = std::max(seen.us_max, us), seen.blocks++;
        if (seen.frames >= 5 * kRate) {
            LOGR("pgr2: engine synth: car %u %-14s rev %.3f throttle %.2f doppler %.3f | rms before the effect: loops %.4f, "
                 "bin %.4f | gain %.2f mix %.2f | low pass %.3f g %.3f eq %.2f smooth layer %.4f | %.0f us a block on average, "
                 "%.0f at most", slot, s->car->name, rev, throttle, doppler, std::sqrt(seen.orig / seen.frames),
                 std::sqrt(seen.out / seen.frames), s->gain, s->mix, bin.lp_mix, bin.lp_g, bin.eq_gain, layer,
                 seen.us / seen.blocks, seen.us_max);
            seen = Seen{};
        }
    }
}

bool EngineSynthExtras(uint32_t slot, float* x, uint32_t frames) {
    if (slot >= kSlots || !g_have[slot]) return false;
    std::lock_guard lock(g_mutex);
    Slot* s = g_slot[slot].get();
    if (!s || !s->extras_mode || s->extras.size() != frames) return false;
    double square = 0;
    for (uint32_t i = 0; i < frames; i++) square += double(x[i]) * x[i];
    square /= std::max<uint32_t>(frames, 1);
    if (square > 1e-8)  // the loops sounding: followed over half a second, at once the first time
        s->heard_after = s->heard_after > 0 ? s->heard_after + (square - s->heard_after) * (1.0 - std::exp(-double(frames) / (0.5 * kRate)))
                                            : square;
    const float level = std::min(kExtrasPeak, kExtrasOver * float(std::sqrt(s->heard_after)));
    for (uint32_t i = 0; i < frames; i++) {
        const float add = s->extras[i] * level;
        x[i] += add;
        s->added_peak = std::max(s->added_peak, double(std::fabs(add)));
    }
    s->extras.clear();
    if (LogOn() && (s->after_frames += frames) >= 5 * kRate) {
        LOGR("pgr2: engine synth: car %u extras after the effect: loops rms %.4f, extras' largest peak %.4f", slot,
             std::sqrt(s->heard_after), s->added_peak);
        s->after_frames = 0, s->added_peak = 0;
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
    static std::atomic<int> was{-1};  // said when it changes, to place what is heard in the log
    if (was.exchange(pgr2::engine_synth) != int(pgr2::engine_synth))
        LOGR("pgr2: engine synth: setting %s", pgr2::engine_synth ? "on" : "off");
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
