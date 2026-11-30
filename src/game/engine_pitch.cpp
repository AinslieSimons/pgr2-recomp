// The engine cut-out (testing): the voice update 0x123910 (thiscall on a sound's voice, ret 4; 0 updates, 1 stops)
// gives SetFrequency the wave's rate x a pitch multiplier, raised to 188 Hz (DSBFREQUENCY_MIN) when below. The
// multiplier is curve(+0x6C) x the emitter's Doppler factor ([+0x54] +0xC4) x curve(+0x74); curve(+0x6C) is kept at
// +0x9C, the frequency set at +0x60. When an update leaves a voice at 188 Hz, this logs the parts, so the part that
// goes wrong in a cut-out is named. Always on: a line only when a voice falls to the floor (and when it leaves it).
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "kernel/kernel.h"

X86_EXTERN_FUNC(__imp__sub_00123910);

namespace {
using kernel::R32;

constexpr uint32_t kManager = 0x458964, kListener = 0x2CC, kListenerPos = 0x18C, kListenerVel = 0x19C;

float F(uint32_t a) {
    const uint32_t v = R32(a);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

std::mutex g_mutex;
std::unordered_map<uint32_t, bool> g_floor;  // by voice: at 188 Hz after its last update
int g_lines = 0;

}  // namespace

X86_FUNC(sub_00123910) {
    const uint32_t voice = ctx.ecx, how = R32(ctx.esp + 4);
    __imp__sub_00123910(ctx, base);
    if (how != 0 || !voice) return;
    const uint32_t freq = R32(voice + 0x60);
    const bool floor = freq <= 188;
    std::lock_guard lock(g_mutex);
    bool& was = g_floor[voice];
    if (floor == was) return;
    was = floor;
    if (g_lines >= 300) return;
    g_lines++;
    const uint32_t emitter = R32(voice + 0x54);
    const float c6c = F(voice + 0x9C), dop = emitter ? F(emitter + 0xC4) : 1.0f;
    const uint32_t m = R32(kManager), lis = m ? R32(m + kListener) : 0;
    if (!floor) {
        LOGR("pgr2: engine pitch: voice %08X off the floor: %u Hz, curve 6C %g, doppler %g", voice, freq, c6c, dop);
        return;
    }
    LOGR("pgr2: engine pitch: voice %08X at the floor (%u Hz): curve 6C %g (raw %08X), emitter %08X doppler %g (raw %08X); "
         "listener at %.1f %.1f %.1f moving %.1f %.1f %.1f",
         voice, freq, c6c, R32(voice + 0x9C), emitter, dop, emitter ? R32(emitter + 0xC4) : 0u, lis ? F(lis + kListenerPos) : 0.0f,
         lis ? F(lis + kListenerPos + 4) : 0.0f, lis ? F(lis + kListenerPos + 8) : 0.0f, lis ? F(lis + kListenerVel) : 0.0f,
         lis ? F(lis + kListenerVel + 4) : 0.0f, lis ? F(lis + kListenerVel + 8) : 0.0f);
}
