// PGR2_REVERB_LOG=file (testing): what moves the game's reverb blend (FINDINGS "Sound"), twice a second, as a CSV beside
// the executable unless a path. The blend (0x12E850, each audio tick) mixes preset A and B by t = ((byte [M + 0xBE0 +
// viewport] >> 3) & 7) / 7, set by the listener builder (0x129010); nothing names M+0xBE0 directly, so this logs it and
// its neighbours with where the listener is, to see what changes it (tunnels, streets, open ground).
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#include "app/app.h"
#include "cpu/x86_ops.h"
#include "kernel/kernel.h"

X86_EXTERN_FUNC(__imp__sub_0012E850);

namespace {
using kernel::R32;

constexpr uint32_t kManager = 0x458964, kListener = 0x2CC, kListenerPos = 0x18C, kListenerViewport = 0x154;
constexpr uint32_t kPresets = 0x28F788, kPresetSize = 48;

float F(uint32_t a) {
    const uint32_t v = R32(a);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint8_t B(uint32_t a) { return uint8_t(R32(a & ~3u) >> (8 * (a & 3))); }

FILE* Log() {
    static FILE* f = [] {
        const char* e = std::getenv("PGR2_REVERB_LOG");
        if (!e || !*e) return (FILE*)nullptr;
        std::filesystem::path p = e;
        if (p.is_relative()) p = app::ExeDir() / p;
        FILE* f = std::fopen(p.string().c_str(), "w");
        if (f)
            std::fprintf(f, "time,vp,zone0,zone1,zone2,zone3,zone_vp_bits,t,preset_a,preset_b,room_scale,x,y,z,camera_kind,"
                            "bb8,bcc,height\n");
        return f;
    }();
    return f;
}

}  // namespace

X86_FUNC(sub_0012E850) {
    const uint32_t blend = ctx.ecx;
    __imp__sub_0012E850(ctx, base);
    FILE* f = Log();
    if (!f) return;
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    static std::atomic<int64_t> last{-1000};
    const int64_t ms = duration_cast<milliseconds>(steady_clock::now() - start).count();
    if (ms - last.load() < 500) return;
    last = ms;
    const uint32_t m = R32(kManager);
    if (!m) return;
    const uint32_t lis = R32(m + kListener);
    const uint32_t vp = lis ? std::min<uint32_t>(R32(lis + kListenerViewport), 3) : 0;
    auto preset = [&](uint32_t p) { return p >= kPresets ? int((p - kPresets) / kPresetSize) : -1; };
    const uint8_t zone = B(m + 0xBE0 + vp);
    std::fprintf(f, "%.1f,%u,%u,%u,%u,%u,%u,%.3f,%d,%d,%.3f,%.1f,%.1f,%.1f,%d,%u,%u,%.2f\n", ms / 1000.0, vp, B(m + 0xBE0),
                 B(m + 0xBE1), B(m + 0xBE2), B(m + 0xBE3), (zone >> 3) & 7, F(blend + 0x30), preset(R32(blend + 0x40)),
                 preset(R32(blend + 0x44)), F(blend + 0x34), lis ? F(lis + kListenerPos) : 0.0f, lis ? F(lis + kListenerPos + 4) : 0.0f,
                 lis ? F(lis + kListenerPos + 8) : 0.0f, int(R32(m + 0xB88 + 4 * vp)), B(m + 0xBB8 + vp), B(m + 0xBCC + vp),
                 F(m + 0xBD0 + 4 * vp));
    std::fflush(f);
}
