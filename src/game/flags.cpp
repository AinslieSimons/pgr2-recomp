// The hanging flags wave at any distance. When they do on the console is in FINDINGS.md, "When the hanging flags wave".
// Each flag is a cloth record. Its step (0x3E430) returns at once unless the record's first byte is set, and clears it.
// Only the draw (0x3DD90, thiscall on the record) sets it, when the flag is large enough on screen, so a small one holds
// its last shape, and one never come near stays barely fallen from the flat sheet it starts as. Here every call of the
// draw leaves the byte set. The draw is called for each of the city's flags (at most 50), those out of view too (it
// returns early for them), so all are stepped, and have settled before they are first seen.
// The step calls the game's rand(). For a step the console would not have made, rand() is lent a seed of the flags' own
// and the game's is put back after, so the game's sequence is as it was.
#include <unordered_set>

#include "cpu/x86_ops.h"
#include "kernel/kernel.h"

X86_EXTERN_FUNC(__imp__sub_0003DD90);
X86_EXTERN_FUNC(__imp__sub_0003E430);

namespace pgr2 {
extern bool flags_always_wave;

namespace {
constexpr uint32_t kThreadData = 0x1B5E78, kRandState = 0x14;  // rand()'s state: its thread data's +0x14
std::unordered_set<uint32_t> g_extra;  // records whose next step is only for this setting
uint32_t g_seed = 0x2F6E2B1;           // the flags' own
}  // namespace
}  // namespace pgr2

X86_FUNC(sub_0003DD90) {
    const uint32_t flag = ctx.ecx;
    // a step already asked for as on the console, not by this setting: some frames draw the flags twice
    const bool asked = kernel::G<uint8_t>(flag) && !pgr2::g_extra.count(flag);
    kernel::G<uint8_t>(flag) = 0;
    __imp__sub_0003DD90(ctx, base);
    uint8_t& step = kernel::G<uint8_t>(flag);
    const bool console = asked || step;  // what the byte would hold on the console
    if (pgr2::flags_always_wave && !console) pgr2::g_extra.insert(flag);
    else pgr2::g_extra.erase(flag);
    step = console || pgr2::flags_always_wave;
}

// thiscall (wind), ret 4
X86_FUNC(sub_0003E430) {
    if (!pgr2::g_extra.erase(ctx.ecx)) {
        __imp__sub_0003E430(ctx, base);
        return;
    }
    const uint32_t state = kernel::CallGuest(ctx, pgr2::kThreadData, {}) + pgr2::kRandState;
    const uint32_t games = kernel::R32(state);
    kernel::W32(state, pgr2::g_seed);
    __imp__sub_0003E430(ctx, base);
    pgr2::g_seed = kernel::R32(state);
    kernel::W32(state, games);
}
