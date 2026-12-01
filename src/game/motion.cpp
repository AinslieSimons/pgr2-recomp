// Per pixel motion for motion blur: for each frame of a replay camera, how to carry a pixel's place in this frame's view
// into the last frame's, for what stands still and for each car (gpu::MotionSet). The Metal backend blurs along it
// (setting motion_blur, percent of a film camera's half open shutter; PGR2_MOTION_BLUR) or shows it (PGR2_MOTION_DEBUG: 1
// the motion as colours, 2 the cars' boxes, 3 and 4 how well the last frame carried over matches). macOS (Metal) only.
// Sampled at the camera's depth of field draw (src/game/lens_blur.cpp), so the views without one have no blur.
//
// The view is the camera's +0xF0 and the projection its +0x130 (row vectors, as sent to D3D by 0x187BD0), the depth
// buffer's 0..1 the view depth over the far plane (+0x18). A car's matrix is its rows at +0x14 (x, y, z, place, in the
// city's metres). A pixel is a car's where its place, taken into that car's own frame, is inside a box around it
// (PGR2_MOTION_BOX="half_x low high half_z road", metres from the car's place along its axes), but for what is below
// road and faces up, the road under it; everything else stands still.
// A camera that moved over 8 m or turned over 20 degrees in a frame is a cut: no motion that frame.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "gpu/state.h"
#include "kernel/kernel.h"

namespace pgr2 {
namespace {
using kernel::R32;

constexpr uint32_t kActiveCamera = 0x3CD804, kCamFar = 0x18, kCamView = 0xF0, kCamProjection = 0x130;
constexpr uint32_t kCars = 0x297390, kCarCount = 0x0C, kCarFirst = 0x1C00, kCarStride = 0x6990, kCarRows = 0x14;
constexpr float kCutMetres = 8.0f, kCutCos = 0.9397f /* 20 degrees */, kCarJumpMetres = 8.0f;

float F(uint32_t addr) {
    const uint32_t v = R32(addr);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

struct M4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};
M4 Mul(const M4& a, const M4& b) {
    M4 o;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            float v = 0;
            for (int k = 0; k < 4; k++) v += a.m[r * 4 + k] * b.m[k * 4 + c];
            o.m[r * 4 + c] = v;
        }
    return o;
}
// of a matrix of rows with 0 0 0 1 down the last column
bool Invert(const M4& a, M4& o) {
    const float* m = a.m;
    const float c0 = m[5] * m[10] - m[6] * m[9], c1 = m[6] * m[8] - m[4] * m[10], c2 = m[4] * m[9] - m[5] * m[8];
    const float det = m[0] * c0 + m[1] * c1 + m[2] * c2;
    if (!(std::fabs(det) > 1e-9f)) return false;
    const float d = 1 / det;
    o = M4{};
    o.m[0] = c0 * d, o.m[1] = (m[2] * m[9] - m[1] * m[10]) * d, o.m[2] = (m[1] * m[6] - m[2] * m[5]) * d;
    o.m[4] = c1 * d, o.m[5] = (m[0] * m[10] - m[2] * m[8]) * d, o.m[6] = (m[2] * m[4] - m[0] * m[6]) * d;
    o.m[8] = c2 * d, o.m[9] = (m[1] * m[8] - m[0] * m[9]) * d, o.m[10] = (m[0] * m[5] - m[1] * m[4]) * d;
    for (int c = 0; c < 3; c++) o.m[12 + c] = -(m[12] * o.m[c] + m[13] * o.m[4 + c] + m[14] * o.m[8 + c]);
    return true;
}
bool Finite(const M4& a) {
    for (float v : a.m)
        if (!std::isfinite(v)) return false;
    return true;
}
M4 View(uint32_t camera) {
    M4 v;
    for (int i = 0; i < 16; i++) v.m[i] = F(camera + kCamView + i * 4);
    v.m[3] = v.m[7] = v.m[11] = 0, v.m[15] = 1;
    return v;
}
M4 Car(uint32_t car) {
    M4 w;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 3; c++) w.m[r * 4 + c] = F(car + kCarRows + (r * 4 + c) * 4);
    return w;
}

struct Past {
    uint64_t frame = ~0ull;
    uint32_t camera = 0, cars = 0;
    M4 view, eye, car[gpu::kMotionCars];
    float proj[4] = {};
};
Past g_past;             // the title thread's
uint64_t g_frame = 0;    // the title's frames (MotionTick)
}  // namespace

void MotionTick() { g_frame++; }  // once a frame step (src/game/hooks.cpp)

uint32_t MotionDebugMode() {
    static const uint32_t mode = [] {
        const char* e = std::getenv("PGR2_MOTION_DEBUG");
        return e ? uint32_t(std::atoi(e)) : 0u;
    }();
    return mode;
}

// the motion from the last frame to this one, for the camera being drawn
void MotionSample(gpu::MotionSet& out) {
    out = gpu::MotionSet{};
    const uint32_t camera = R32(kActiveCamera);
    if (!camera) return;
    Past now;
    now.frame = g_frame;
    now.camera = camera;
    now.view = View(camera);
    if (!Finite(now.view) || !Invert(now.view, now.eye)) return;
    now.cars = std::min<uint32_t>(R32(kCars + kCarCount), gpu::kMotionCars);
    for (uint32_t i = 0; i < now.cars; i++) now.car[i] = Car(kCars + kCarFirst + i * kCarStride);

    float box[5] = {1.15f, -0.6f, 1.25f, 2.8f, 0.0f};
    static const char* tune = std::getenv("PGR2_MOTION_BOX");
    if (tune) std::sscanf(tune, "%f %f %f %f %f", &box[0], &box[1], &box[2], &box[3], &box[4]);
    out.box_lo[0] = -box[0], out.box_lo[1] = box[1], out.box_lo[2] = -box[3];
    out.box_lo[3] = box[4];  // under it, a surface facing up is the road
    out.box_hi[0] = box[0], out.box_hi[1] = box[2], out.box_hi[2] = box[3];
    const uint32_t p = camera + kCamProjection;
    out.proj[0] = F(p), out.proj[1] = F(p + 5 * 4), out.proj[2] = F(p + 8 * 4), out.proj[3] = F(p + 9 * 4);
    std::memcpy(now.proj, out.proj, sizeof(now.proj));
    out.depth[0] = F(camera + kCamFar), out.depth[1] = F(p + 11 * 4), out.depth[2] = F(p + 15 * 4);

    static const bool log = std::getenv("PGR2_MOTION_LOG") != nullptr;
    static uint32_t calls = 0;
    const bool say = log && calls++ % 150 == 0;

    const Past& was = g_past;
    if (was.frame + 1 == now.frame && was.camera == camera) {
        float moved = 0, facing = 0;
        for (int c = 0; c < 3; c++) moved += (now.eye.m[12 + c] - was.eye.m[12 + c]) * (now.eye.m[12 + c] - was.eye.m[12 + c]);
        for (int c = 0; c < 3; c++) facing += now.eye.m[8 + c] * was.eye.m[8 + c];
        if (moved < kCutMetres * kCutMetres && facing > kCutCos) {
            const M4 still = Mul(now.eye, was.view);
            std::memcpy(out.still, still.m, sizeof(still.m));
            std::memcpy(out.proj_was, was.proj, sizeof(out.proj_was));
            out.valid = true;
            for (uint32_t i = 0; i < now.cars && i < was.cars; i++) {
                const M4 here = Mul(now.car[i], now.view), then = Mul(was.car[i], was.view);
                M4 to_car;
                if (!Finite(here) || !Finite(then) || !Invert(here, to_car)) continue;
                float jump = 0;
                for (int c = 0; c < 3; c++) jump += (now.car[i].m[12 + c] - was.car[i].m[12 + c]) * (now.car[i].m[12 + c] - was.car[i].m[12 + c]);
                if (!(jump < kCarJumpMetres * kCarJumpMetres)) continue;
                const M4 move = Mul(to_car, then);
                std::memcpy(out.car[out.cars].to_car, to_car.m, sizeof(to_car.m));
                std::memcpy(out.car[out.cars].move, move.m, sizeof(move.m));
                out.cars++;
            }
            if (say) {
                LOGR("pgr2: motion: camera moved %.3f m, %u of %u cars; proj %g %g %g %g, w from z %g + %g, far %g", std::sqrt(moved),
                     out.cars, now.cars, out.proj[0], out.proj[1], out.proj[2], out.proj[3], out.depth[1], out.depth[2], out.depth[0]);
                for (uint32_t i = 0; i < now.cars && i < 2; i++) {
                    const float* m = now.car[i].m;
                    LOGR("pgr2: motion: car %u rows (%.3f %.3f %.3f) (%.3f %.3f %.3f) (%.3f %.3f %.3f) at %.2f %.2f %.2f", i, m[0], m[1],
                         m[2], m[4], m[5], m[6], m[8], m[9], m[10], m[12], m[13], m[14]);
                }
            }
        } else if (log) {
            LOGR("pgr2: motion: a cut (moved %.1f m, facing %.3f)", std::sqrt(moved), facing);
        }
    }
    g_past = now;
}
}  // namespace pgr2
