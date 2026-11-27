// Object distance, and car and mirror detail, more than the console's. The numbers are in FINDINGS.md, "Level of detail".
// Placed objects (posts, signs and other props): the city pak gives each model a draw distance in metres (model +0x12, 75 for
// most of the smallest), which the city's walk (0x11A390) multiplies by cam +0x20 at 0x11A543 and cuts at, with no fade. The
// viewer's modes 1 and 2 (the PGR 2 Demos' cameras are 2) and trees take no cut. Its queue for ordinary props holds 1000 and
// drops the rest.
// A car's level (car +0x15D0, written by 0x3215D for each camera, read as it is drawn by 0x23020) picks one of up to 10 index
// sets over the same vertices, so a lower level costs triangles but no draws. It grows with distance / (viewport width x the
// float 0x2919C8), plus a term for the cars in view. The mirror's camera is 200 wide against the main view's 640, sees 500 against
// 3000 (the float 0x291A08) and draws each object to 0.3 of its range (cam +0x20).
// A tree takes its detail from its size on screen (0x49780, pixels): 0x49F30 draws size x 0.0025 of its leaf points (0x49B40, one
// point list; past 0.5 the fuller shader) and nothing below the int 0x2DF470, and 0x49E70 picks one of 6 mesh levels from the
// table 0x2DF324..0x2DF374, stride 0x10, the largest first. Full tree detail reports a size past all of those, in the main view and
// with full mirror detail the mirror. The city's own object ranges are not what limits trees: 100 times them drew the same points.
// PGR2_DETAIL_AFTER=seconds (test): these take effect that long after the first race camera, to compare at one pose in one run.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>

#include "cpu/x86_ops.h"
#include "kernel/kernel.h"

X86_EXTERN_FUNC(__imp__sub_00049780);

namespace pgr2 {
extern uint32_t object_distance_percent;  // how far placed objects are drawn, percent of the console's
extern uint32_t car_detail;  // 0 the console's, 1 high (detail falls 4 times as slowly), 2 highest (always level 0)
extern bool mirror_detail;   // the mirror sees and draws as the main view does
extern bool tree_detail;     // trees at full detail at any distance

namespace {
using kernel::G;
using kernel::R32;

constexpr uint32_t kCamera = 0x3CD804, kSizeFactor = 0x2919C8, kMirrorFar = 0x291A08, kRaceFar = 0x49DFDC;
constexpr uint32_t kCamKind = 0x40, kCamRange = 0x20, kCamFactor = 0x24, kCarLevel = 0x15D0, kMain = 0, kMirror = 1;
constexpr float kConsoleSize = 11, kHighSize = 44, kFullPoints = 400;
constexpr uint32_t kTreeLevels = 0x2DF324;
constexpr double kMirrorTreeScale = 8;  // a mirror tree's size on screen times this (see sub_00049780 below)

void PutFloat(uint32_t va, float f) { std::memcpy(&G<uint32_t>(va), &f, 4); }
float Float(uint32_t va) {
    float f;
    std::memcpy(&f, &G<uint32_t>(va), 4);
    return f;
}

bool Active() {
    static const double after = std::getenv("PGR2_DETAIL_AFTER") ? std::atof(std::getenv("PGR2_DETAIL_AFTER")) : 0;
    if (after <= 0) return true;
    static const auto first = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - first).count() >= after;
}
uint32_t CarDetail() { return Active() ? car_detail : 0; }
float ObjectScale() { return Active() ? float(std::clamp<uint32_t>(object_distance_percent, 100, 400)) / 100.0f : 1.0f; }
bool MirrorDetail() { return Active() && mirror_detail; }
}  // namespace

// each frame
void ApplyDetail() { PutFloat(kSizeFactor, CarDetail() == 1 ? kHighSize : kConsoleSize); }

// before a car is drawn at its level, for the camera in use
void ApplyCarDetail(uint32_t car) {
    uint32_t detail = CarDetail();
    if (detail == 2) {
        G<uint8_t>(car + kCarLevel) = 0;
        return;
    }
    uint32_t cam = R32(kCamera);
    // about the main view's level for that distance: its viewport is 3.2 times as wide, at nearly the same scale
    if (cam && MirrorDetail() && R32(cam + kCamKind) == kMirror) G<uint8_t>(car + kCarLevel) = G<uint8_t>(car + kCarLevel) / 3;
}

// around each race camera's set up (0x1859A0)
void MirrorFarBefore(uint32_t cam) {
    static float console = 0, written = 0;
    if (R32(cam + kCamKind) != kMirror) return;
    float cur = Float(kMirrorFar);
    if (cur != written) console = cur;  // the game's own, set at race setup
    written = MirrorDetail() ? Float(kRaceFar) : console;
    PutFloat(kMirrorFar, written);
}
void RangeAfter(uint32_t cam) {
    const uint32_t kind = R32(cam + kCamKind);
    if (kind == kMirror && MirrorDetail()) PutFloat(cam + kCamRange, Float(cam + kCamFactor));
    // the main view's placed objects (object distance): the setup has just written cam +0x20 afresh, so this does not build up
    if (kind == kMain) PutFloat(cam + kCamRange, Float(cam + kCamRange) * ObjectScale());
}
}  // namespace pgr2

// thiscall (matrix, out depth), ret 8: a tree's size on screen, on the FPU stack
X86_FUNC(sub_00049780) {
    __imp__sub_00049780(ctx, base);
    if (!pgr2::tree_detail) return;
    const uint32_t kind = kernel::R32(kernel::R32(pgr2::kCamera) + pgr2::kCamKind);
    // the mirror's trees (mirror detail): their size on screen times 8, not full detail. Full detail drew every tree's leaf
    // points out to 3000 m: a night in-car race at 2560x1600 (scale 3.33, MSAA 4x) had 39% of frames slow, GPU 18.9 ms a
    // frame. Times 8: 12%, 14.8 ms, and the mirror's far tree lines as full detail's; times 3.2 (the main view's width over
    // the mirror's) 9% but some far trees gone; the console's 8%, more gone. PGR2_MIRROR_TREES=2 full, 0 the console's;
    // PGR2_MIRROR_TREE_SCALE=N another factor.
    static const int mirror_trees = std::getenv("PGR2_MIRROR_TREES") ? std::atoi(std::getenv("PGR2_MIRROR_TREES")) : 1;
    static const double scale = std::getenv("PGR2_MIRROR_TREE_SCALE") ? std::atof(std::getenv("PGR2_MIRROR_TREE_SCALE")) : pgr2::kMirrorTreeScale;
    const double full = double(std::max(pgr2::kFullPoints, pgr2::Float(pgr2::kTreeLevels)) + 1);
    if (kind == 0) X87_ST(0) = std::max(double(X87_ST(0)), full);
    else if (kind == pgr2::kMirror && pgr2::MirrorDetail() && mirror_trees == 2) X87_ST(0) = std::max(double(X87_ST(0)), full);
    else if (kind == pgr2::kMirror && pgr2::MirrorDetail() && mirror_trees == 1) X87_ST(0) = double(X87_ST(0)) * scale;
}
