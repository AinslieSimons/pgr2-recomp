// The player's engine in the first person views (5.1, and the same balance in stereo).
//
// PGR2 pans every sound itself (the emitter update 0x12F740, the pan law 0x12F2F0): each emitter has a position (+0x38,
// a 3x4 matrix, its point at +0x68), relative to its owner's matrix (owner [+4], matrix +0x250) unless flag 8 of +0x2C
// says it is a fixed point. For each listener the point goes into the listener's frame (x across, z ahead) and the pan
// law shares it out by its angle to six levels, in speaker mode 3 (the manager's +0x2C0, Dolby Digital, which the
// kernel's audio flags give). The car's model points its +z back (FINDINGS: the headlight beam is -z).
//
// Measured (a recorded drive, 2026-12-04; PGR2_PAN_LOG=1): in the hood and bumper views (the viewer's +0x128 view mode
// 4) the listener sits at the car's centre (z 0.1 ahead of its origin), facing its front, and already hears
//  - each wheel's sound at its own corner (front wheels FL / FR about 0.95, rear wheels BL / BR, plus the close share),
//  - collisions and scrapes where they happen (flags 0x0B, a fixed point: e.g. right and ahead -> FR 0.99),
//  - the engine (the emitter whose levels the engine's FX-in voice takes, 0x122F50: object +0x54) at a point near the
//    car's back bumper for every car (z +1.9 .. +2.3), so a front-engined car's engine played behind the driver.
// So only the engine is moved: for a front-engined car in view mode 4 the pan law is run twice, once with the point
// moved to the engine bay ahead and once where the game has it (the exhaust), and the levels are kFront of the first
// and the rest of the second by power. Mid- and rear-engined cars and other views keep the game's.
// In view mode 4 every sound is also focused toward its direction (Focus, below): the pan law leaks a close sound into
// the speakers facing away from it.
// Which cars are which: kMid and kRear by name (the car's sound definition, sound_banks.cpp), the rest front.
//
// PGR2_ENGINE_AT=front|mid|rear (testing): every car taken as that. PGR2_PAN_LOG=1: the sounds within 9 m once a second
// each, with the view mode, where the listener hears them and the six levels.
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/kernel.h"

X86_EXTERN_FUNC(__imp__sub_0012F2F0);
X86_EXTERN_FUNC(__imp__sub_00122F50);

namespace {
using kernel::R32;
using kernel::W32;

constexpr uint32_t kCamera = 0x3CD804;  // the camera being drawn: +0x10 its viewer (+0x128 view mode, +0x140 followed car)
constexpr uint32_t kViewer = 0x10, kViewMode = 0x128, kViewerCar = 0x140;
constexpr uint32_t kCars = 0x298F90, kCarSize = 0x6990;  // the cars' records
constexpr uint32_t kOwner = 0x4, kOwnerCar = 0x4, kFlags = 0x2C, kPoint = 0x68, kLevels = 0x10;
constexpr uint32_t kFixedPoint = 0x8;
constexpr int kFirstPerson = 4;  // hood and bumper
constexpr int kSlots = 8;

// the engine bay of a front-engined car, in its model's frame (x across, y up, +z back), and its share by power
constexpr float kBay[3] = {0.0f, 0.1f, -1.3f};
constexpr float kFront = 0.65f;

enum class At : uint8_t { unknown, front, mid, rear };
constexpr const char* kMid[] = {"boxster", "carreragt", "cliov6", "clio_v6", "elise", "enzo", "esprit", "exige", "f246",
                                "f355", "f360", "f360m", "f360sp", "f360st", "f40", "f50", "f512", "gt1", "gt40",
                                "gt40_2002", "gto", "m12", "mr2_s", "nsx", "s7r", "stratos", "vx220", "vx220turbo",
                                "xj220", "zonda"};
constexpr const char* kRear[] = {"911", "959", "966", "966turbo", "996turbo", "gt2", "gt3", "beetle"};
constexpr const char* kCentre[] = {"kz1"};  // not a car's layout: left as the game has it
std::atomic<At> g_at[kSlots];

float F(uint32_t a) {
    const uint32_t v = R32(a);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
void WF(uint32_t a, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    W32(a, v);
}

bool LogOn() {
    static const bool on = [] {
        const char* e = std::getenv("PGR2_PAN_LOG");
        return e && *e && *e != '0';
    }();
    return on;
}

At Forced() {
    static const At at = [] {
        const char* e = std::getenv("PGR2_ENGINE_AT");
        if (!e) return At::unknown;
        const std::string s = e;
        return s == "front" ? At::front : s == "mid" ? At::mid : s == "rear" ? At::rear : At::unknown;
    }();
    return at;
}

int64_t NowUs() {
    using namespace std::chrono;
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

struct Seen {
    float rel[3] = {};
    bool have_rel = false;
    bool fresh = false;  // panned since its levels were last focused
};
std::mutex g_mutex;
std::map<uint32_t, Seen> g_seen;  // emitter -> what the pan law was given last (the log)
std::map<uint32_t, uint32_t> g_engine;  // emitter -> the FX-in engine object that takes its levels (+0x54)

// the camera pointer is only set while a view is drawn: the last viewer seen
std::atomic<uint32_t> g_viewer{0};
int ViewMode(int& car) {
    const uint32_t cam = R32(kCamera), now = cam ? R32(cam + kViewer) : 0;
    if (now) g_viewer = now;
    const uint32_t viewer = g_viewer.load();
    car = -1;
    if (!viewer) return -1;
    const uint32_t followed = R32(viewer + kViewerCar);
    if (followed >= kCars && (followed - kCars) % kCarSize == 0 && (followed - kCars) / kCarSize < kSlots)
        car = int((followed - kCars) / kCarSize);
    return int(R32(viewer + kViewMode));
}

bool IsEngine(uint32_t emitter) {
    std::lock_guard lock(g_mutex);
    return g_engine.count(emitter) != 0;
}

// the front engine bay's share for this pan, or 0 for the game's own
bool MoveToBay(uint32_t emitter) {
    if (R32(emitter + kFlags) & kFixedPoint) return false;
    const uint32_t owner = R32(emitter + kOwner);
    if (!owner) return false;
    const uint32_t slot = R32(owner + kOwnerCar);
    if (slot >= uint32_t(kSlots)) return false;
    int car;
    if (ViewMode(car) != kFirstPerson || car != int(slot)) return false;
    const At at = Forced() != At::unknown ? Forced() : g_at[slot].load();
    return at == At::front && IsEngine(emitter);
}

// the pan law's six levels: its arguments 4 to 9 are where it writes them
constexpr int kOuts = 6;
void ReadOuts(const uint32_t (&frame)[10], float (&out)[kOuts]) {
    for (int i = 0; i < kOuts; i++) out[i] = frame[4 + i] ? F(frame[4 + i]) : 0.0f;
}

// The pan law spreads a sound close to the listener over every speaker: one straight behind in the hood view is
// FL / FR / C 0.23 and BL / BR 0.77, only 10 dB down in front (a recorded drive). In view mode 4 each speaker is
// weighted by how far it faces the sound, kFloor + (1 - kFloor) * max(0, cos(the angle between them)), and the five
// put back to the game's power (no speaker above 1 or the game's loudest for it, if more): from a recorded drive, a sound straight
// behind went from 0.23 in front / 0.77 behind to 0.06 / 0.82 with a floor of 0.1, none in front with none; one ahead
// from 0.32 behind to 0.04 (0.1) or none; a corner stays at its corner. Applied to the emitter's levels after its update (once per pan); a front engine's blend (above) and a
// sound within 0.25 m of the listener as they are; LFE as the game has it. PGR2_FOCUS=0 turns it off, to compare.
constexpr float kFloor = 0.0f;  // 0.1 (-20 dB) still let a loud crash behind be heard in the centre (the user)
// the emitter's levels (+0x10), which the pan law's outputs end in after the emitter update: FL FR BL BR C LFE
constexpr float kSpeakerAngle[kOuts] = {-30, 30, -110, 110, 0, 0};  // degrees, + to the right
constexpr int kLfe = 5;
bool FocusOn() {
    static const bool on = [] {
        const char* e = std::getenv("PGR2_FOCUS");
        return !(e && e[0] == '0');
    }();
    return on;
}
// heard: the point in the listener's frame (x right, z ahead); the emitter's six levels focused in place
void Focus(uint32_t emitter, const float (&heard)[3]) {
    const float x = heard[0], z = heard[2];
    if (x * x + z * z < 0.25f * 0.25f) return;  // at the listener: no direction to go by
    const float at = std::atan2(x, z);
    float level[kOuts], before = 0, after = 0, most = 0;
    for (int i = 0; i < kOuts; i++) {
        level[i] = F(emitter + kLevels + 4 * i);
        if (i == kLfe) continue;
        most = std::max(most, level[i]);
        before += level[i] * level[i];
        level[i] *= kFloor + (1 - kFloor) * std::max(0.0f, std::cos(at - kSpeakerAngle[i] * 3.14159265f / 180));
        after += level[i] * level[i];
    }
    if (!(after > 1e-12f) || !(before > 0)) return;
    const float k = std::sqrt(before / after);
    for (int i = 0; i < kOuts; i++)
        if (i != kLfe) WF(emitter + kLevels + 4 * i, std::min(level[i] * k, std::max(most, 1.0f)));
}

// the other cars' engines in view mode 4, louder by PGR2_OTHER_CARS_DB (default 4 dB): in the pack they were faint next
// to the player's own (0.5 - 0.6 in one speaker at 2 - 6 m, the player's 0.8 - 1.0)
float OthersGain() {
    static const float g = [] {
        const char* e = std::getenv("PGR2_OTHER_CARS_DB");
        return std::pow(10.0f, (e ? float(std::atof(e)) : 4.0f) / 20);
    }();
    return g;
}
void Louder(uint32_t emitter, float gain) {
    for (int i = 0; i < kOuts; i++) WF(emitter + kLevels + 4 * i, F(emitter + kLevels + 4 * i) * gain);
}

// A fixed point sound still at the origin has not been placed yet. Chicago's train (four cars of five sounds, 18 looping
// voices of Chicago_train.xwb) starts so while the race loads, its points and the listener both still at the origin
// (no camera yet), so the pan law gives each the levels of a sound at the listener's head, undimmed by distance, until
// the train is culled half a second later: a loud low chopping roar at every race start in Chicago (the "helicopter").
// No placed sound sits exactly on the origin, so such a sound is held silent until it is placed.
// PGR2_ORIGIN_SOUNDS=1 (testing): heard as the game has them.
bool AtNowhere(uint32_t emitter) {
    static const bool keep = [] {
        const char* e = std::getenv("PGR2_ORIGIN_SOUNDS");
        return e && *e && *e != '0';
    }();
    return !keep && (R32(emitter + kFlags) & kFixedPoint) && !R32(emitter + kPoint) && !R32(emitter + kPoint + 4) &&
           !R32(emitter + kPoint + 8);
}

// one run of the pan law with the point at heard, its levels returned (the frame and ecx put back for another run)
void Pan(X86Context& ctx, uint8_t* base, uint32_t sp, uint32_t emitter, const uint32_t (&frame)[10], const float (&heard)[3],
         float (&out)[kOuts]) {
    const uint32_t v = frame[1];
    ctx.esp = sp, ctx.ecx = emitter;
    for (int i = 0; i < 10; i++) W32(sp + 4 * i, frame[i]);
    WF(v, heard[0]), WF(v + 4, heard[1]), WF(v + 8, heard[2]);
    __imp__sub_0012F2F0(ctx, base);
    ReadOuts(frame, out);
}
}  // namespace

// the pan law: thiscall on the emitter, (the point in the listener's frame, ..., six level pointers), ret 0x24
X86_FUNC(sub_0012F2F0) {
    const uint32_t emitter = ctx.ecx, v = R32(ctx.esp + 4);
    int car;
    const bool first_person = ViewMode(car) == kFirstPerson;
    const bool bay = first_person && MoveToBay(emitter);
    if (LogOn() || first_person) {
        std::lock_guard lock(g_mutex);
        Seen& s = g_seen[emitter];
        // a front engine's levels are already the bay's and the exhaust's: not focused on the exhaust alone
        s.rel[0] = F(v), s.rel[1] = F(v + 4), s.rel[2] = F(v + 8), s.have_rel = true, s.fresh = !bay;
    }
    if (!bay) {
        uint32_t outs[kOuts];
        for (int i = 0; i < kOuts; i++) outs[i] = R32(ctx.esp + 4 * (4 + i));
        const bool nowhere = AtNowhere(emitter);
        __imp__sub_0012F2F0(ctx, base);
        if (nowhere) {
            static std::map<uint32_t, int> told;
            std::lock_guard lock(g_mutex);
            if (told[emitter]++ == 0 && told.size() <= 64)
                LOGR("pgr2: surround: sound %08X (owner %08X) not placed yet: held silent", emitter, R32(emitter + kOwner));
        }
        if (nowhere)
            for (int i = 0; i < kOuts; i++)
                if (outs[i]) WF(outs[i], 0.0f);
        return;
    }
    // the listener in view mode 4 is fixed to the car, facing its front: the model's (x, y, z) is the listener's
    // (-x, y, -z), so moving the point by d in the model moves it by (-dx, dy, -dz) for the listener
    const uint32_t sp = ctx.esp;
    uint32_t frame[10];
    for (int i = 0; i < 10; i++) frame[i] = R32(sp + 4 * i);
    const float game[3] = {F(v), F(v + 4), F(v + 8)};
    float pipe[kOuts];
    {
        const float d[3] = {kBay[0] - F(emitter + kPoint), kBay[1] - F(emitter + kPoint + 4),
                            kBay[2] - F(emitter + kPoint + 8)};
        const float moved[3] = {game[0] - d[0], game[1] + d[1], game[2] - d[2]};
        float front[kOuts];
        Pan(ctx, base, sp, emitter, frame, moved, front);
        Pan(ctx, base, sp, emitter, frame, game, pipe);
        for (int i = 0; i < kOuts; i++) pipe[i] = std::sqrt(kFront * front[i] * front[i] + (1 - kFront) * pipe[i] * pipe[i]);
    }
    for (int i = 0; i < kOuts; i++)
        if (frame[4 + i]) WF(frame[4 + i], pipe[i]);
}

// an engine's FX-in update (thiscall): its levels are those of the emitter at +0x54
X86_FUNC(sub_00122F50) {
    if (const uint32_t e = R32(ctx.ecx + 0x54)) {
        std::lock_guard lock(g_mutex);
        g_engine[e] = ctx.ecx;
    }
    __imp__sub_00122F50(ctx, base);
}

namespace pgr2 {
// a race car's engine sound was set up (sound_banks.cpp): its slot and its definition's name, e.g. data\audio\F355_PCM
void SurroundCar(int32_t slot, const char* definition) {
    if (slot < 0 || slot >= kSlots) return;
    std::string name = definition;
    if (const size_t folder = name.find_last_of("\\/"); folder != std::string::npos) name.erase(0, folder + 1);
    for (char& c : name) c = char(std::tolower((unsigned char)c));
    for (const char* suffix : {"_pcm", "_ai"}) {
        const size_t n = std::strlen(suffix);
        if (name.size() > n && !name.compare(name.size() - n, n, suffix)) name.resize(name.size() - n);
    }
    const auto in = [&](const auto& list) { return std::any_of(std::begin(list), std::end(list), [&](const char* l) { return name == l; }); };
    const At at = in(kCentre) ? At::unknown : in(kMid) ? At::mid : in(kRear) ? At::rear : At::front;
    g_at[slot] = at;
    LOGR("pgr2: surround: car %d %s, engine %s", slot, name.c_str(),
         at == At::front ? "front" : at == At::mid ? "mid" : at == At::rear ? "rear" : "as the game has it");
}

// after the emitter update (src/game/doppler.cpp wraps 0x12F740): the first person focus, then the log
void SurroundEmitter(uint32_t emitter) {
    Seen s;
    {
        std::lock_guard lock(g_mutex);
        auto it = g_seen.find(emitter);
        if (it == g_seen.end()) return;
        s = it->second;
        it->second.fresh = false;
    }
    int car = -1;
    if (s.fresh && ViewMode(car) == kFirstPerson) {
        if (FocusOn()) Focus(emitter, s.rel);
        const uint32_t owner = R32(emitter + kOwner);
        const uint32_t slot = owner ? R32(owner + kOwnerCar) : uint32_t(kSlots);
        if (slot < uint32_t(kSlots) && int(slot) != car && OthersGain() != 1.0f && IsEngine(emitter))
            Louder(emitter, OthersGain());
    }
    if (!LogOn()) return;
    const float d = std::sqrt(s.rel[0] * s.rel[0] + s.rel[1] * s.rel[1] + s.rel[2] * s.rel[2]);
    const float loud = F(emitter + kLevels) + F(emitter + kLevels + 4) + F(emitter + kLevels + 8) +
                       F(emitter + kLevels + 0xC) + F(emitter + kLevels + 0x10);
    static const float within = [] { const char* e = std::getenv("PGR2_PAN_WITHIN"); return e ? float(std::atof(e)) : 9.0f; }();
    if (!s.have_rel || !(d < within) || !(loud > 0.01f)) return;
    const int mode = ViewMode(car);
    static std::map<uint32_t, int64_t> told;
    static int last_mode = -2;
    const int64_t now = NowUs();
    const bool engine = IsEngine(emitter);
    std::lock_guard lock(g_mutex);
    if (mode != last_mode) {
        last_mode = mode;
        LOGR("pgr2: pan: view mode %d, followed car %d", mode, car);
    }
    int64_t& t = told[emitter];
    if (now - t < 1000000) return;
    t = now;
    const uint32_t owner = R32(emitter + kOwner);
    LOGR("pgr2: pan: [%d]%s %08X owner %08X (+4 %08X) flags %02X point %6.2f %6.2f %6.2f heard at %6.2f %6.2f %6.2f "
         "FL %.3f FR %.3f C %.3f LFE %.3f BL %.3f BR %.3f",
         mode, engine ? " ENGINE" : "", emitter, owner, owner ? R32(owner + kOwnerCar) : 0, R32(emitter + kFlags) & 0xFF,
         F(emitter + kPoint), F(emitter + kPoint + 4), F(emitter + kPoint + 8), s.rel[0], s.rel[1], s.rel[2],
         F(emitter + kLevels), F(emitter + kLevels + 4), F(emitter + kLevels + 0x10), F(emitter + kLevels + 0x14),
         F(emitter + kLevels + 8), F(emitter + kLevels + 0xC));
}
}  // namespace pgr2
