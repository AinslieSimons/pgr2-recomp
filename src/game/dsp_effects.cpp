// PGR2's engine distortion, effects 0-7 of D:\data\audio\6WayDistortion.bin, run on the host for the engines' FX-in
// voices (app::GameInfo::dsp_effect, sdk xdk/dsound.cpp). Read from the decrypted DSP code (FINDINGS "Sound"): each
// works its mix bin (11 + n) in place, per sample
//   s = sat(BQ1(x))            the filter's sum stored in the scale up mode: its value doubled, saturated
//   d = sat(sat(16 s) x g)      asl #4 then a 24 bit move: a hard clip, then the gain
//   y = sat(BQ2(d) / 2)         the last store after the scaling is turned off: half the filter's value
// with the state words 7-17 (SetEffectData's 11, from offset 28): g, then each biquad's b0 b1 b2 -a1 -a2, halved.
// The filters' histories are the DSP's Y memory, x[n-1] x[n-2] y[n-1] y[n-2], y saturated as stored.
// Off (Recomp > Game > Engine Distortion, PGR2_DSP_FX=0) leaves the bins as mixed: the FX-in voices play the engines clean.
// Smooth (engine_distortion_smooth): not the console's, a gentler grit with no crackle. Each engine layer alone (app
// fx_send) gets biquad 1, then a soft, uneven saturation, tanh(D u + b) - tanh(b), at twice the rate (a Hermite
// midpoint up, a half band filter down) so its harmonics do not fold back; the summed bin then gets g and biquad 2
// (which takes out the bias's DC) and the half, as the console. Saturating the layers apart leaves out the tones a clip
// of their sum makes between them.
// PGR2_DSP_LOG=file (testing): a CSV line a call, beside the executable unless a path: the time in frames, the effect,
// frames, g, the input's peak, the first filter's peak (s), the share of samples clipped (|16 s| >= 1), the output's
// peak, biquad 1's b0, and the camera view (the audio manager 0x458964 +0xBA8, the viewer's kind).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <unordered_map>

#include "app/app.h"
#include "engine_synth.h"
#include "core/log.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern bool engine_distortion, engine_distortion_smooth;  // src/common/game_info.cpp
namespace {

constexpr uint32_t kEngines = 8, kWords = 18;
constexpr float kSmoothDrive = 12, kSmoothBias = 0.25f;  // D (about the console's level) and b (for even harmonics)

float Frac(int32_t w) { return float((w << 8) >> 8) / 8388608.0f; }  // a DSP 24 bit fraction, as stored in a dword
// the DSP's 24 bit saturation; a value that is not a number (a filter run away) becomes 0, as the DSP never holds one
float Sat(float v) { return v == v ? std::clamp(v, -1.0f, 8388607.0f / 8388608.0f) : 0.0f; }

struct Biquad {
    float b0, b1, b2, a1, a2;  // as the DSP adds them (a1 a2 already negated), doubled back to their value
    void Set(const int32_t* w) {
        b0 = 2 * Frac(w[0]), b1 = 2 * Frac(w[1]), b2 = 2 * Frac(w[2]), a1 = 2 * Frac(w[3]), a2 = 2 * Frac(w[4]);
    }
    float Sum(float x, const float* h) const { return b0 * x + b1 * h[0] + b2 * h[1] + a1 * h[2] + a2 * h[3]; }
};

float g_hist[kEngines][8];  // Y memory: biquad 1's then biquad 2's history

// Smooth: one engine layer's state, by voice and effect
constexpr int kTaps = 15;
struct Layer {
    float h[4] = {};      // biquad 1's history
    float q[4] = {};      // its last 4 outputs, for the midpoint up
    float z[kTaps] = {};  // the saturated samples at twice the rate, newest first
    uint64_t seen = 0;
};
std::unordered_map<uint64_t, Layer> g_layers;
uint64_t g_epoch = 0;
const float* HalfBand() {
    static float h[kTaps];
    static const bool made = [] {
        double sum = 0;
        for (int n = 0; n < kTaps; n++) {
            const double k = n - (kTaps - 1) / 2.0, x = k / 2.0;
            const double sinc = k == 0 ? 1.0 : std::sin(M_PI * x) / (M_PI * x);
            const double w = 0.42 - 0.5 * std::cos(2 * M_PI * n / (kTaps - 1)) + 0.08 * std::cos(4 * M_PI * n / (kTaps - 1));
            h[n] = float(sinc * w);
            sum += h[n];
        }
        for (float& v : h) v = float(v / sum);
        return true;
    }();
    (void)made;
    return h;
}
float Soft(float u) {
    static const float t0 = std::tanh(kSmoothBias);
    return std::tanh(kSmoothDrive * u + kSmoothBias) - t0;
}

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

// the layers before their saturation, by effect, since they were last asked (audio thread): the loudest one's mean
// square, and all of theirs summed
static double g_layer_loudest[kEngines], g_layer_total[kEngines];
void SmoothLayerLevels(uint32_t effect, float& loudest, float& total) {
    loudest = total = 0;
    if (effect >= kEngines) return;
    loudest = float(std::sqrt(g_layer_loudest[effect])), total = float(std::sqrt(g_layer_total[effect]));
    g_layer_loudest[effect] = g_layer_total[effect] = 0;
}

void FxSend(uint32_t effect, int32_t* st, uint32_t words, uint32_t voice, float* x, uint32_t frames) {
    if (effect >= kEngines || words < kWords || !engine_distortion || !engine_distortion_smooth) return;
    if (voice != ~0u && frames) {  // a loop's (the synth's own layer is voice ~0)
        double energy = 0;
        for (uint32_t i = 0; i < frames; i++) energy += double(x[i]) * x[i];
        g_layer_loudest[effect] = std::max(g_layer_loudest[effect], energy / frames);
        g_layer_total[effect] += energy / frames;
    }
    Biquad f1;
    f1.Set(st + 8);
    Layer& L = g_layers[(uint64_t(voice) << 3) | effect];
    L.seen = g_epoch;
    const float* hb = HalfBand();
    for (uint32_t i = 0; i < frames; i++) {
        // saturated as the DSP stores it, so the filter never runs away while the title moves its coefficients
        const float in = Sat(x[i]), s = Sat(f1.Sum(in, L.h));
        L.h[1] = L.h[0], L.h[0] = in, L.h[3] = L.h[2], L.h[2] = s;
        L.q[0] = L.q[1], L.q[1] = L.q[2], L.q[2] = L.q[3], L.q[3] = s;
        const float on = L.q[1], mid = (-L.q[0] + 9 * L.q[1] + 9 * L.q[2] - L.q[3]) / 16;
        std::memmove(L.z + 2, L.z, sizeof(float) * (kTaps - 2));
        L.z[1] = Soft(on), L.z[0] = Soft(mid);
        float y = 0;
        for (int k = 0; k < kTaps; k++) y += hb[k] * L.z[k];
        x[i] = y;
    }
    if (!std::isfinite(x[frames ? frames - 1 : 0])) {  // never expected now: start the layer again, and say so
        LOGR_FIRST(4, "dsp effects: Smooth layer of voice %08X (effect %u) ran away, started again", voice, effect);
        L = Layer{};
        std::fill(x, x + frames, 0.0f);
    }
}

// the console's effect (or nothing, with it off) on an engine bin
static bool ConsoleEffect(uint32_t effect, int32_t* st, uint32_t words, float* x, uint32_t frames) {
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
    if (engine_distortion_smooth) {
        // the layers came saturated (FxSend): the gain, biquad 2 and the half. Layers not heard for a while forgotten
        if (++g_epoch % 64 == 0)
            for (auto it = g_layers.begin(); it != g_layers.end();) it = g_epoch - it->second.seen > 64 ? g_layers.erase(it) : std::next(it);
        FILE* log = LogFile();
        float in_peak = 0, out_peak = 0;
        for (uint32_t i = 0; i < frames; i++) {
            in_peak = std::max(in_peak, std::fabs(x[i]));
            const float d = Sat(x[i] * g);
            const float t = f2.Sum(d, h + 4);
            h[5] = h[4], h[4] = d, h[7] = h[6], h[6] = Sat(t);
            const float y = Sat(t / 2);
            x[i] = add ? Sat(x[i] + y) : y;
            out_peak = std::max(out_peak, std::fabs(x[i]));
        }
        if (log) {  // Smooth: in_peak is the saturated layers' sum, s_peak the number of layers, clipped -1
            uint32_t layers = 0;
            for (const auto& [key, L] : g_layers) layers += (key & 7) == effect && g_epoch - L.seen <= 8;
            std::fprintf(log, "%llu,%u,%u,%.4f,%.4f,%u,-1,%.4f,%.4f,-1\n", (unsigned long long)g_time[effect], effect, frames, g,
                         in_peak, layers, out_peak, f1.b0);
        }
        g_time[effect] += frames;
        return true;
    }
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

// effect n works engine bin 11 + n, which is car n's. With the engine synth on, the synth is already in the bin
// (GameInfo::fx_source), so it goes through the same effect as the loops
bool DspEffect(uint32_t effect, int32_t* st, uint32_t words, float* x, uint32_t frames) {
    const bool worked = ConsoleEffect(effect, st, words, x, frames);
    const bool added = EngineSynthExtras(effect, x, frames);
    if (!EngineSynthPlaying(effect)) return worked || added;
    EngineSynthAfterEffect(effect, x, frames);
    return true;
}

}  // namespace pgr2
