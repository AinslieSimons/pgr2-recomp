// Which engine samples each car gets (FINDINGS "Sound"): uncompressed engines for every car, and a log of the sound
// definitions and wave banks the game loads (a few lines a race load, so always on).
//
// A car has a full bank (<Car>.xwb, PCM) and an ADPCM one (<Car>_AI.xwb). Its definition <Car>_PCM names the first,
// <Car> and the smaller <Car>_AI the second. The console gives _PCM only in small fields: the player up to 4 cars, so in
// a 6 car race every engine is ADPCM. With pgr2::full_engine_sound (Engine Samples: Full):
//  - a plain definition becomes _PCM, the choice the game makes itself in a small field;
//  - an _AI definition is kept, and its ADPCM bank's name is changed to the full bank's where the two hold the same
//    loops in the same slots (kSameLoops), so the car sounds as the game designed it, only uncompressed;
//  - an _AI definition of any other car becomes _PCM, which names the bank its own curves were made for. That is 23 of
//    the disc's 104, whose two banks reorder or replace loops or match only weakly, and any DLC car (not compared).
// About 1.1 MB more of the guest's memory for each car model in a race.
//
// 0x11D670 makes an audio object from a definition: thiscall, ret 0x14: (listeners, listener count, ?, car slot or -1,
// name). The name has no extension; for a car it ends _PCM, _AI or nothing, chosen at 0x12BA27 from the slot's dword at
// 0x39B31C + slot * 0x2498, the dword at 0x2973A0 and the dword at 0x383814. All three are logged beside it.
// 0x130740 reads a wave bank (XACT wave bank version 1) from disc: thiscall on the bank, (file name), ret 4, true when
// read; then +4 the wave count, +8 the entries (20 bytes: format, offset, length, loop start, loop length), +0x10 the
// bytes of wave data. 0x1309C0, thiscall (file name), ret 4, finds a bank by name or reads it: renaming there, before the
// search, makes cars that want the same samples share one copy. A bank still loaded is not read, or logged, again. Its
// two callers (0x1238EC, 0x124C1C) pass a name made on their stack, so it can be shortened in place.
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>

#include "core/log.h"
#include "engine_synth.h"
#include "cpu/x86_ops.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

X86_EXTERN_FUNC(__imp__sub_0011D670);
X86_EXTERN_FUNC(__imp__sub_00130740);
X86_EXTERN_FUNC(__imp__sub_001309C0);

namespace pgr2 {
void SurroundCar(int32_t slot, const char* definition);  // src/game/surround.cpp
extern bool full_engine_sound;  // src/common/game_info.cpp
}

namespace {
using kernel::R32;

constexpr uint32_t kCarLoopReturn = 0x12BB64;  // the return address of the race's car loop's call (0x12BB5F)
constexpr uint32_t kName = 0x20, kNameSize = 0x100;  // the object's copy of its definition name, loaded later

// the disc's ADPCM banks that hold their car's full loops in the same slots, by the full bank's name: decoded and
// compared 2026-11-30, every loop within 20 dB once the stretch to whole ADPCM blocks is undone
constexpr const char* kSameLoops[] = {
    "2000gt", "300sl", "340", "350z", "550", "911", "959", "966", "996turbo", "aero8", "beetle", "camero",
    "cameroz28", "carreragt", "cayenne", "cc_vbs", "clio_v6", "clk", "cobra", "datsun_240z", "delta", "elise",
    "enzo", "esprit", "exige", "f246", "f275", "f355", "f360", "f40", "f50", "f512", "gt2", "gt40", "gt40_2002",
    "gto", "gto_twinturbo", "iceni", "lancer", "m12", "m3", "mazda_roadster", "mini", "ml55", "mr2_s",
    "mustang", "mustang1970", "nsx", "rx7", "rx8", "s4", "sc430", "seat_leon", "skyline", "sl55", "speed12",
    "spider", "ssr", "stingray", "stratos", "supra", "svt_lightning", "tamora", "transam", "tt", "ttv6",
    "tuscan", "viper", "vipergts", "vx220", "vx220turbo", "wrx", "x5", "xc90", "xj220", "xkr", "z06", "zonda",
};
// definitions whose _AI bank is another name's and in kSameLoops: the three F360 variants and the Clio V6
constexpr const char* kSharedLoops[] = {"f360m", "f360sp", "f360st", "cliov6"};

std::string Text(uint32_t addr) {
    std::string s;
    for (uint32_t i = 0; addr && i < 260; i++) {
        const char c = char(kernel::G<uint8_t>(addr + i));
        if (!c) break;
        s += c;
    }
    return s;
}

// ASCII, ignoring case
bool EndsWith(const std::string& s, const char* tail) {
    const size_t n = std::strlen(tail);
    return s.size() >= n && std::equal(s.end() - n, s.end(), tail, [](char a, char b) {
        return std::tolower(uint8_t(a)) == std::tolower(uint8_t(b));
    });
}

// the file's name without its folder and a tail of `tail` characters, in lower case
std::string Car(const std::string& path, size_t tail) {
    std::string s = path.substr(path.find_last_of('\\') + 1);
    s.resize(s.size() >= tail ? s.size() - tail : 0);
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    return s;
}

template <size_t N>
bool Listed(const char* const (&list)[N], const std::string& name) {
    return std::any_of(list, list + N, [&](const char* l) { return name == l; });
}

void Write(uint32_t addr, const std::string& s) {
    for (size_t i = 0; i <= s.size(); i++) kernel::G<uint8_t>(addr + uint32_t(i)) = uint8_t(s.c_str()[i]);
}
}  // namespace

X86_FUNC(sub_0011D670) {
    const uint32_t object = ctx.ecx, caller = R32(ctx.esp);
    const int32_t slot = int32_t(R32(ctx.esp + 16));
    std::string name = Text(R32(ctx.esp + 20));  // read before the call: it may be on the caller's stack
    __imp__sub_0011D670(ctx, base);
    if (pgr2::full_engine_sound && caller == kCarLoopReturn && !EndsWith(name, "_PCM") && name.size() + 5 <= kNameSize) {
        std::string full = name + "_PCM";
        if (EndsWith(name, "_AI")) {
            const std::string car = Car(name, 3);
            if (Listed(kSameLoops, car) || Listed(kSharedLoops, car))
                full.clear();  // kept: its bank is renamed below
            else
                full = name.substr(0, name.size() - 3) + "_PCM";
        }
        if (!full.empty()) {
            name = full;
            Write(object + kName, name);
        }
    }
    if (caller == kCarLoopReturn) {  // the race's cars
        pgr2::EngineSynthCar(slot, name.c_str());
        pgr2::SurroundCar(slot, name.c_str());
    }
    if (slot >= 0 && slot < 16) {
        LOGR("pgr2: sound: definition %s, car %d: type %u, count (0x2973A0) %u, 0x383814 %u", name.c_str(), slot,
             R32(0x39B31C + uint32_t(slot) * 0x2498), R32(0x2973A0), R32(0x383814));
    } else {
        LOGR("pgr2: sound: definition %s (slot %d)", name.c_str(), slot);
    }
}

X86_FUNC(sub_001309C0) {
    const uint32_t at = R32(ctx.esp + 4);
    if (pgr2::full_engine_sound) {
        const std::string name = Text(at);
        if (EndsWith(name, "_AI.xwb") && Listed(kSameLoops, Car(name, 7)))
            Write(at, name.substr(0, name.size() - 7) + ".xwb");
    }
    __imp__sub_001309C0(ctx, base);
}

X86_FUNC(sub_00130740) {
    const uint32_t bank = ctx.ecx;
    const std::string name = Text(R32(ctx.esp + 4));
    __imp__sub_00130740(ctx, base);
    if (!(ctx.eax & 0xFF)) {
        LOGR("pgr2: sound: bank %s not read", name.c_str());
        return;
    }
    const uint32_t waves = R32(bank + 4), entries = R32(bank + 8), bytes = R32(bank + 0x10);
    uint32_t adpcm = 0;
    for (uint32_t i = 0; i < waves && i < 4096; i++) adpcm += R32(entries + i * 20) & 1;  // format bit 0: Xbox ADPCM
    LOGR("pgr2: sound: bank %s: %u waves (%u PCM, %u ADPCM), %u bytes of wave data; %u KB of memory free by the kernel's count",
         name.c_str(), waves, waves - adpcm, adpcm, bytes, mem::Query().available_pages * (mem::kPage / 1024));
}
