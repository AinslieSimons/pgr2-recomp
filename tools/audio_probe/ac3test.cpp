// AC-3 encoder test: writes test.ac3 from a test signal (6 channels, Xbox order) and the same signal as ref.wav;
// decode test.ac3 with afconvert and compare (tools/audio_probe/ac3test.sh)
//   ac3test <kind> <out dir>   kind: tones (a sine per channel), noise (white noise at falling levels), solo (noise on
//                              one channel at a time), lnoise (noise below 17 kHz, falling 6 dB every 10 frames)
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

#include "audio/ac3.h"

int main(int argc, char** argv) {
    if (argc < 3) return std::printf("usage: ac3test tones|noise|solo|lnoise <dir>\n"), 1;
    const std::string kind = argv[1], dir = argv[2];
    const int frames = kind == "lnoise" ? 300 : 120;  // 3.84 s, or 9.6 s
    const int n = frames * 1536;
    std::vector<float> x(size_t(n) * 6);
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(-1, 1);
    for (int i = 0; i < n; i++)
        for (int c = 0; c < 6; c++) {
            float v = 0;
            if (kind == "tones") {
                const double f = c == 3 ? 60.0 : 300.0 * (c + 1);
                v = 0.5f * float(std::sin(2 * M_PI * f * i / 48000));
            } else if (kind == "noise") {
                // falling 10 dB a half second, from -6 dBFS
                const float db = -6 - 10 * float(i / 24000);
                v = u(rng) * std::pow(10.0f, db / 20);
            } else if (kind == "lnoise") {
                // noise low passed at about 17 kHz (below the coded band's end), falling 6 dB every 0.32 s from -6 dBFS
                // (whole frames: 10 frames a step), each channel its own
                static float h[63];
                static bool init = [] {
                    for (int k = 0; k < 63; k++) {
                        const double t = k - 31, fc = 17000.0 / 48000;
                        const double sinc = t == 0 ? 2 * fc : std::sin(2 * M_PI * fc * t) / (M_PI * t);
                        h[k] = float(sinc * (0.54 - 0.46 * std::cos(2 * M_PI * k / 62)));
                    }
                    return true;
                }();
                (void)init;
                static std::vector<float> raw;
                if (raw.empty()) {
                    raw.resize(size_t(n + 64) * 6);
                    for (float& r : raw) r = u(rng);
                }
                float acc = 0;
                for (int k = 0; k < 63; k++) acc += h[k] * raw[size_t(i + k) * 6 + c];
                const float db = -6 - 6 * float(i / 15360);
                v = acc * std::pow(10.0f, db / 20);
            } else if (kind == "solo") {
                v = (i / 48000 % 6 == c) ? 0.3f * u(rng) : 0;
            }
            x[size_t(i) * 6 + c] = v;
        }
    audio::Ac3Encoder enc;
    FILE* f = std::fopen((dir + "/test.ac3").c_str(), "wb");
    std::vector<uint8_t> frame(audio::Ac3Encoder::kFrameBytes);
    int snr_min = 9999, snr_max = 0;
    for (int k = 0; k < frames; k++) {
        enc.Encode(&x[size_t(k) * 1536 * 6], frame.data());
        if (enc.last_bits() > 20480 - 18 || enc.block1_end() > 12800 || (std::getenv("SHOW") && std::atoi(std::getenv("SHOW")) == k))
            std::printf("frame %d: %d bits used, block 1 ends at %d, snr %d\n", k, enc.last_bits(), enc.block1_end(), enc.last_snr());
        snr_min = std::min(snr_min, enc.last_snr());
        snr_max = std::max(snr_max, enc.last_snr());
        std::fwrite(frame.data(), 1, frame.size(), f);
    }
    std::fclose(f);
    std::printf("snr offset %d..%d\n", snr_min, snr_max);
    // the reference in AC-3's channel order (L C R Ls Rs LFE), 32 bit float
    f = std::fopen((dir + "/ref.raw").c_str(), "wb");
    const int order[6] = {0, 2, 1, 4, 5, 3};
    for (int i = 0; i < n; i++)
        for (int c = 0; c < 6; c++) std::fwrite(&x[size_t(i) * 6 + order[c]], 4, 1, f);
    std::fclose(f);
    return 0;
}
