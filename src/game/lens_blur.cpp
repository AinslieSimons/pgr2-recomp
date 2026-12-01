// Camera blur: PGR2's replay depth of field (the attract demo and PGR 2 Demos too) as a lens would blur, in place of the
// console's (depth_of_field, 1 by default; 0 the console's). macOS (Metal) only.
//
// The console's: the race view's draw (0x17FCC0) works out the sharp range from its camera (0x17C090) and calls 0x8C160,
// which shrinks the frame to 320x240 (0x8B7E0, depth not looked at, so a sharp car's colour spreads into the background
// around it) and blends that back over the frame by the depth buffer. 0x8C160's arguments are depths as the W-buffer
// holds them, 0 to 1 of the camera's far plane: (near, far, 1), sharp between them, or (0, 2 x far, 0) when far is 1% or
// less. Called with the draw's return address 0x17FFFA only: the pause and menu blurs (0xE4AD0, 0xF69A8) stay as they are.
//
// Here its two draws are marked by gpu::State::pass_tag with the range's number; on the render thread the shrink is left
// out and the blend becomes the renderer's lens blur (gpu::DrawAdjust::lens).
//
// Motion blur (motion_blur, src/game/motion.cpp) is made at the same place, before the HUD: after the lens blur, or with
// depth_of_field 0 after the console's blend.
//
// PGR2_DOF=0|1, PGR2_DOF_STRENGTH=percent (the widest blur, 100: 1.2% of the picture's height in radius),
// PGR2_DOF_DEBUG=1: blur sizes shown (green sharp, red behind, blue in front). PGR2_DOF_LOG=1: the ranges, now and then.
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "cpu/x86_ops.h"
#include "gpu/backend.h"
#include "gpu/state.h"
#include "gpu/texture.h"
#include "kernel/kernel.h"

namespace pgr2 {
extern uint32_t depth_of_field, dof_strength, motion_blur;  // src/common/game_info.cpp
uint32_t MotionDebugMode();                    // src/game/motion.cpp
void MotionSample(gpu::MotionSet& out);
}

namespace {
constexpr uint32_t kCameraBlurReturn = 0x17FFFA;
constexpr float kRadiusShare = 0.012f;  // of the picture's height, at strength 100
constexpr uint32_t kTagShift = 16, kTagMask = 0x1Fu << kTagShift;  // gpu::State::pass_tag: the range's number from 1
constexpr uint32_t kRanges = 31;  // more than the render thread is ever behind

struct Range {
    float near = 0, far = 1, radius = 0;
    float shutter = 0;  // motion blur: the share of each frame's motion smeared
    bool lens = false;  // the lens blur in place of the console's (depth_of_field)
};
Range g_ranges[kRanges];  // written before the tag that names them reaches a draw
gpu::MotionSet g_motion[kRanges];  // and each one's frame's motion, while it is blurred or shown (src/game/motion.cpp)
uint32_t g_next = 0;

float Arg(uint32_t addr) {
    const uint32_t v = kernel::R32(addr);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t Env(const char* name, uint32_t otherwise) {
    const char* e = std::getenv(name);
    return e && *e ? uint32_t(std::atoi(e)) : otherwise;
}
}  // namespace

// stdcall in ecx 0x35B3F0: [4] near, [8] far, [12] which blend
X86_EXTERN_FUNC(__imp__sub_0008C160);
X86_FUNC(sub_0008C160) {
    const uint32_t debug_motion = pgr2::MotionDebugMode();
    if ((!pgr2::depth_of_field && !pgr2::motion_blur && !debug_motion) || !gpu::g_lens_blur_ready.load(std::memory_order_relaxed) ||
        kernel::R32(ctx.esp) != kCameraBlurReturn) {
        __imp__sub_0008C160(ctx, base);
        return;
    }
    const bool two_sided = (kernel::R32(ctx.esp + 12) & 0xFF) != 0;
    const float a = Arg(ctx.esp + 4), b = Arg(ctx.esp + 8);
    Range r;
    r.near = two_sided ? std::clamp(std::min(a, b), 0.0f, 1.0f) : 0.0f;
    r.far = two_sided ? std::clamp(std::max(a, b), 0.0f, 1.0f) : std::clamp(b * 0.5f, 0.0f, 1.0f);
    r.radius = kRadiusShare * float(std::min<uint32_t>(pgr2::dof_strength, 400)) / 100.0f;
    static const bool log = std::getenv("PGR2_DOF_LOG") != nullptr;
    static uint32_t calls = 0;
    if (log && calls++ % 120 == 0) LOGR("pgr2: lens blur: sharp %.5f to %.5f of the far plane (%g %g, %d)", r.near, r.far, a, b, int(two_sided));
    r.lens = pgr2::depth_of_field || debug_motion;
    // 100: a film camera's shutter, open half of each frame
    r.shutter = 0.5f * float(std::min<uint32_t>(pgr2::motion_blur, 200)) / 100.0f;
    const uint32_t n = g_next++ % kRanges;
    g_ranges[n] = r;
    if (r.shutter > 0 || debug_motion) pgr2::MotionSample(g_motion[n]);
    const uint32_t was = gpu::g_pass_tag;
    gpu::g_pass_tag = (was & ~kTagMask) | (n + 1) << kTagShift;
    __imp__sub_0008C160(ctx, base);
    gpu::g_pass_tag = was;
}

namespace pgr2 {
// the draw filter (render thread): the console's two blur draws. The blend reads the depth buffer as LIN_A8B8G8R8; the
// other is the shrink, left out
void LensDraw(const gpu::State& s, gpu::DrawAdjust& adjust) {
    const uint32_t tag = (s.pass_tag & kTagMask) >> kTagShift;
    if (!tag || tag > kRanges) return;
    constexpr uint32_t kDepthAsColour = 0x3F;
    static const uint32_t debug = Env("PGR2_DOF_DEBUG", 0);
    gpu::TextureDesc t;
    const Range& r = g_ranges[tag - 1];
    if (!s.textures[0] || !gpu::Describe(s.textures[0], t) || t.format != kDepthAsColour) {
        adjust.skip = r.lens;
        return;
    }
    adjust.lens = r.lens;
    adjust.lens_near = r.near, adjust.lens_far = r.far, adjust.lens_radius = r.radius;
    adjust.lens_debug = debug;
    const uint32_t motion = MotionDebugMode();
    if (r.shutter > 0 || motion) adjust.motion = &g_motion[tag - 1], adjust.motion_debug = motion;
    if (!motion) adjust.motion_shutter = r.shutter;
}
}  // namespace pgr2
