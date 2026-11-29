// The street around the listener, measured against the city's triangles (sdk gpu/world_geometry.h), for a reverb shaped
// by it (.local/research/street-reverb.md). For now only measured and logged: PGR2_STREET_LOG=file turns the geometry
// store on and writes a CSV line twice a second, beside the executable unless a path.
//   12 level rays around the listener: the opposite pair with the shortest sum is across the street (width W, the near
//   and far facade, their direction), with no camera orientation needed
//   4 rays up toward each of those facades (30, 50, 70 and 85 degrees): its height, from the highest that still hits
//   1 ray straight up: a ceiling (tunnel, underpass, bridge) under 25 m
//   16 rays over the upper half (20 to 80 degrees): the share that reaches open sky within 150 m
// The world's up is +y (the race cameras' heights, planar water's level).
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <thread>

#include "app/app.h"
#include "gpu/world_geometry.h"
#include "kernel/kernel.h"

namespace {
using kernel::R32;
constexpr uint32_t kManager = 0x458964, kListener = 0x2CC, kListenerPos = 0x18C;
constexpr float kPi = 3.14159265f, kFar = 100, kSky = 150;

float F(uint32_t a) {
    const uint32_t v = R32(a);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

struct Street {
    float width = -1, near_d = -1, far_d = -1, axis = 0, h_near = -1, h_far = -1, ceiling = -1, sky = -1;
};

float Cast(const float o[3], float az, float el, float far) {
    const float d[3] = {std::cos(el) * std::cos(az), std::sin(el), std::cos(el) * std::sin(az)};
    return gpu::geo::Ray(o, d, far);
}

// a facade's height above the listener toward azimuth az: the highest angled ray that still hits it
float Height(const float o[3], float az) {
    float h = 0;
    for (float deg : {30.0f, 50.0f, 70.0f, 85.0f}) {
        const float el = deg * kPi / 180, t = Cast(o, az, el, kFar);
        if (t > 0) h = std::max(h, t * std::sin(el));
    }
    return h;
}

Street Probe(const float o[3]) {
    Street s;
    float r[12];
    for (int i = 0; i < 12; i++) {
        const float t = Cast(o, float(i) * kPi / 6, 0, kFar);
        r[i] = t > 0 ? t : kFar;
    }
    int best = -1;
    float sum = 2 * kFar;
    for (int i = 0; i < 6; i++)
        if (r[i] + r[i + 6] < sum) sum = r[i] + r[i + 6], best = i;
    if (best >= 0 && sum < 2 * kFar) {
        const int a = r[best] <= r[best + 6] ? best : best + 6, b = (a + 6) % 12;
        s.width = sum, s.near_d = r[a], s.far_d = r[b], s.axis = float(a) * 30;
        s.h_near = r[a] < kFar ? Height(o, float(a) * kPi / 6) : 0;
        s.h_far = r[b] < kFar ? Height(o, float(b) * kPi / 6) : 0;
    }
    const float up = Cast(o, 0, kPi / 2, 25);
    s.ceiling = up > 0 ? up : -1;
    int open = 0;
    for (int i = 0; i < 16; i++) {
        const float el = (20 + 60 * float(i / 8)) * kPi / 180 + float(i % 2) * 0.35f;  // 20 and 80 degrees, staggered
        if (Cast(o, float(i % 8) * kPi / 4 + float(i / 8) * kPi / 8, el, kSky) < 0) open++;
    }
    s.sky = float(open) / 16;
    return s;
}

void Run(FILE* f) {
    using namespace std::chrono;
    const auto start = steady_clock::now();
    for (;;) {
        std::this_thread::sleep_for(milliseconds(500));
        const uint32_t m = R32(kManager), lis = m ? R32(m + kListener) : 0;
        if (!lis) continue;
        const float o[3] = {F(lis + kListenerPos), F(lis + kListenerPos + 4), F(lis + kListenerPos + 8)};
        const auto t0 = steady_clock::now();
        const Street s = Probe(o);
        const double us = duration<double, std::micro>(steady_clock::now() - t0).count();
        std::fprintf(f, "%.1f,%u,%llu,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.0f,%.1f,%.1f,%.1f,%.2f,%.0f\n",
                     duration<double>(steady_clock::now() - start).count(), gpu::geo::Scene(),
                     (unsigned long long)gpu::geo::Triangles(), o[0], o[1], o[2], s.width, s.near_d, s.far_d, s.axis, s.h_near,
                     s.h_far, s.ceiling, s.sky, us);
        std::fflush(f);
    }
}

}  // namespace

namespace pgr2 {
// from GameInfo::init (game code registers by an explicit call, never a static initializer: FINDINGS)
void InstallStreetProbe() {
    const char* e = std::getenv("PGR2_STREET_LOG");
    if (!e || !*e) return;
    std::filesystem::path p = e;
    if (p.is_relative()) p = app::ExeDir() / p;
    FILE* f = std::fopen(p.string().c_str(), "w");
    if (!f) return;
    std::fprintf(f, "time,scene,triangles,x,y,z,width,near,far,axis_deg,h_near,h_far,ceiling,sky,probe_us\n");
    gpu::geo::g_enabled = true;
    std::thread(Run, f).detach();
}
}  // namespace pgr2
