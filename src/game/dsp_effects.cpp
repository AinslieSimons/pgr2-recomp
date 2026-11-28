// PGR2's engine distortion, effects 0-7 of D:\data\audio\6WayDistortion.bin, run on the host for the engines' FX-in
// voices (app::GameInfo::dsp_effect, sdk xdk/dsound.cpp). Read from the decrypted DSP code (FINDINGS "Sound"): each
// works its mix bin (11 + n) in place, per sample
//   s = sat(BQ1(x))            the filter's sum stored in the scale up mode: its value doubled, saturated
//   d = sat(sat(16 s) x g)      asl #4 then a 24 bit move: a hard clip, then the gain
//   y = sat(BQ2(d) / 2)         the last store after the scaling is turned off: half the filter's value
// with the state words 7-17 (SetEffectData's 11, from offset 28): g, then each biquad's b0 b1 b2 -a1 -a2, halved.
// The filters' histories are the DSP's Y memory, x[n-1] x[n-2] y[n-1] y[n-2], y saturated as stored.
// Off (Recomp > Game > Engine Distortion, PGR2_DSP_FX=0) leaves the bins as mixed: the FX-in voices play the engines clean.
// PGR2_DSP_LOG=file (testing): a CSV line a call, beside the executable unless a path: the time in frames, the effect,
// frames, g, the input's peak, the first filter's peak (s), the share of samples clipped (|16 s| >= 1), the output's
// peak, biquad 1's b0, and the camera view (the audio manager 0x458964 +0xBA8, the viewer's kind).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

#include "app/app.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern bool engine_distortion;  // src/common/game_info.cpp
namespace {

constexpr uint32_t kEngines = 8, kWords = 18;

float Frac(int32_t w) { return float((w << 8) >> 8) / 8388608.0f; }  // a DSP 24 bit fraction, as stored in a dword
float Sat(float v) { return std::clamp(v, -1.0f, 8388607.0f / 8388608.0f); }

struct Biquad {
    float b0, b1, b2, a1, a2;  // as the DSP adds them (a1 a2 already negated), doubled back to their value
    void Set(const int32_t* w) {
        b0 = 2 * Frac(w[0]), b1 = 2 * Frac(w[1]), b2 = 2 * Frac(w[2]), a1 = 2 * Frac(w[3]), a2 = 2 * Frac(w[4]);
    }
    float Sum(float x, const float* h) const { return b0 * x + b1 * h[0] + b2 * h[1] + a1 * h[2] + a2 * h[3]; }
};

float g_hist[kEngines][8];  // Y memory: biquad 1's then biquad 2's history

FILE* LogFile() {
    static FILE* f = [] {
        const char* e = std::getenv("PGR2_DSP_LOG");
        if (!e || !*e) return (FILE*)nullptr;
        std::filesystem::path p = e;
        if (p.is_relative()) p = app::ExeDir() / p;
        FILE* f = std::fopen(p.string().c_str(), "w");
        if (f) std::fprintf(f, "time,effect,frames,g,in_peak,s_peak,clipped,out_peak,bq1_b0,view\n");
        return f;
    }();
    return f;
}
uint64_t g_time[kEngines];

}  // namespace

bool DspEffect(uint32_t effect, int32_t* st, uint32_t words, float* x, uint32_t frames) {
    if (effect >= kEngines || words < kWords || !engine_distortion) return false;
    // its first run sets g, until the title writes it (the code at 0x05: bset #0 of the flags, word 7 = 0x370000)
    if (!(st[4] & 1)) {
        st[4] |= 1;
        st[7] = 0x370000;
        std::fill(std::begin(g_hist[effect]), std::end(g_hist[effect]), 0.0f);
    }
    Biquad f1, f2;
    f1.Set(st + 8);
    f2.Set(st + 13);
    const float g = Frac(st[7]);
    const bool add = st[4] & 2;  // flag bit 1: added to what the bin held (the engines replace it)
    float* h = g_hist[effect];
    FILE* log = LogFile();
    float in_peak = 0, s_peak = 0, out_peak = 0;
    uint32_t clipped = 0;
    for (uint32_t i = 0; i < frames; i++) {
        const float in = Sat(x[i]);
        const float s = Sat(f1.Sum(in, h));
        if (log) {
            in_peak = std::max(in_peak, std::fabs(in)), s_peak = std::max(s_peak, std::fabs(s));
            clipped += std::fabs(16 * s) >= 1.0f;
        }
        h[1] = h[0], h[0] = in, h[3] = h[2], h[2] = s;
        const float d = Sat(Sat(16 * s) * g);
        const float t = f2.Sum(d, h + 4);
        h[5] = h[4], h[4] = d, h[7] = h[6], h[6] = Sat(t);
        const float y = Sat(t / 2);
        x[i] = add ? Sat(x[i] + y) : y;
        if (log) out_peak = std::max(out_peak, std::fabs(x[i]));
    }
    if (log) {
        const uint32_t m = kernel::R32(0x458964);
        std::fprintf(log, "%llu,%u,%u,%.4f,%.4f,%.4f,%.3f,%.4f,%.4f,%d\n", (unsigned long long)g_time[effect], effect, frames, g,
                     in_peak, s_peak, frames ? double(clipped) / frames : 0.0, out_peak, f1.b0, m ? int(kernel::R32(m + 0xBA8)) : -1);
        static uint64_t flushed = 0;
        if (g_time[effect] - flushed >= 48000) flushed = g_time[effect], std::fflush(log);
    }
    g_time[effect] += frames;
    return true;
}

}  // namespace pgr2
