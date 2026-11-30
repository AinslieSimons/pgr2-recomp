// Which engine samples each car gets (FINDINGS "Sound"): the full engine sound for the player's car, and a log of the
// sound definitions and wave banks the game loads (a few lines a race load, so always on).
//
// The game gives a single player's car the definition _PCM, which names the full bank (<Car>.xwb), only in races of 4
// cars or fewer; in bigger ones it gets the plain definition, which names the ADPCM bank (<Car>_AI.xwb). With
// pgr2::full_engine_sound the car loop's definition for it is _PCM whatever the field: the choice the game makes itself
// in a small race, so its curves and wave slots belong to that bank. About 1.1 MB more of the console's memory. Split
// screen, replays and demos (0x383814 not 1) and the other cars are as the game chooses.
//
// 0x11D670 makes an audio object from a definition: thiscall, ret 0x14: (listeners, listener count, ?, car slot or -1,
// name). The name has no extension; for a car it ends _PCM, _AI or nothing, chosen at 0x12BA27 from the slot's dword at
// 0x39B31C + slot * 0x2498, the dword at 0x2973A0 and the dword at 0x383814. All three are logged beside it.
// 0x130740 reads a wave bank (XACT wave bank version 1) from disc: thiscall on the bank, (file name), ret 4, true when
// read; then +4 the wave count, +8 the entries (20 bytes: format, offset, length, loop start, loop length), +0x10 the
// bytes of wave data. 0x1309C0 keeps banks by name, so a bank still loaded is not read, or logged, again.
#include <cstdint>
#include <cstring>
#include <string>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/kernel.h"

X86_EXTERN_FUNC(__imp__sub_0011D670);
X86_EXTERN_FUNC(__imp__sub_00130740);

namespace pgr2 {
extern bool full_engine_sound;  // src/common/game_info.cpp
}

namespace {
using kernel::R32;

constexpr uint32_t kCarLoopReturn = 0x12BB64;  // the return address of the race's car loop's call (0x12BB5F)
constexpr uint32_t kName = 0x20, kNameSize = 0x100;  // the object's copy of its definition name, loaded later

std::string Text(uint32_t addr) {
    std::string s;
    for (uint32_t i = 0; addr && i < 260; i++) {
        const char c = char(kernel::G<uint8_t>(addr + i));
        if (!c) break;
        s += c;
    }
    return s;
}

bool EndsWith(const std::string& s, const char* tail) {
    const size_t n = std::strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}
}  // namespace

X86_FUNC(sub_0011D670) {
    const uint32_t object = ctx.ecx, caller = R32(ctx.esp);
    const int32_t slot = int32_t(R32(ctx.esp + 16));
    std::string name = Text(R32(ctx.esp + 20));  // read before the call: it may be on the caller's stack
    __imp__sub_0011D670(ctx, base);
    if (pgr2::full_engine_sound && caller == kCarLoopReturn && slot >= 0 && slot < 16 && R32(0x383814) == 1 &&
        R32(0x39B31C + uint32_t(slot) * 0x2498) == 0 && !EndsWith(name, "_PCM") && !EndsWith(name, "_AI") &&
        name.size() + 5 <= kNameSize) {
        name += "_PCM";
        for (size_t i = 0; i <= name.size(); i++) kernel::G<uint8_t>(object + kName + uint32_t(i)) = uint8_t(name.c_str()[i]);
        LOGR("pgr2: sound: car %d is the player's: its full engine sound in place of the compressed one", slot);
    }
    if (slot >= 0 && slot < 16) {
        LOGR("pgr2: sound: definition %s, car %d: type %u, count (0x2973A0) %u, 0x383814 %u", name.c_str(), slot,
             R32(0x39B31C + uint32_t(slot) * 0x2498), R32(0x2973A0), R32(0x383814));
    } else {
        LOGR("pgr2: sound: definition %s (slot %d)", name.c_str(), slot);
    }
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
    LOGR("pgr2: sound: bank %s: %u waves (%u PCM, %u ADPCM), %u bytes of wave data", name.c_str(), waves, waves - adpcm,
         adpcm, bytes);
}
