// Where a main view draw lies in the world, from its constants (light_export.cpp, sun_casters.cpp): city draws are in
// world coordinates, so another draw's transform is the inverse of the city's view-projection times its own.
#pragma once
#include <cmath>
#include <cstddef>
#include <utility>

#include "gpu/state.h"

namespace pgr2::draw_world {

constexpr size_t kViewProjection = 114;  // c114 to c117: dp4 rows, position to clip

inline bool Invert(const double* m, double* out) {
    double a[4][8] = {};
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) a[r][c] = m[r * 4 + c];
        a[r][4 + r] = 1;
    }
    for (int c = 0; c < 4; c++) {
        int p = c;
        for (int r = c + 1; r < 4; r++)
            if (std::fabs(a[r][c]) > std::fabs(a[p][c])) p = r;
        if (std::fabs(a[p][c]) < 1e-12) return false;
        if (p != c)
            for (int k = 0; k < 8; k++) std::swap(a[p][k], a[c][k]);
        const double d = a[c][c];
        for (int k = 0; k < 8; k++) a[c][k] /= d;
        for (int r = 0; r < 4; r++) {
            if (r == c) continue;
            const double f = a[r][c];
            for (int k = 0; k < 8; k++) a[r][k] -= f * a[c][k];
        }
    }
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) out[r * 4 + c] = a[r][4 + c];
    return true;
}

// the object's transform (3 rows of 4): the inverse of the city's view-projection x the draw's c114..c117, when that
// comes out affine
inline bool ObjectWorld(const gpu::State& s, const double inverse[16], float world[12]) {
    double w[16], m[16];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) w[r * 4 + c] = s.vsc[kViewProjection + size_t(r)][size_t(c)];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            double v = 0;
            for (int k = 0; k < 4; k++) v += inverse[r * 4 + k] * w[k * 4 + c];
            m[r * 4 + c] = v;
        }
    // float constants through the inverse: the bottom row to a few thousandths of (0 0 0 1)
    if (std::fabs(m[12]) > 2e-3 || std::fabs(m[13]) > 2e-3 || std::fabs(m[14]) > 2e-3 || std::fabs(m[15] - 1) > 2e-2) return false;
    for (int i = 0; i < 12; i++) {
        if (!std::isfinite(m[i])) return false;
        world[i] = float(m[i]);
    }
    return true;
}

}  // namespace pgr2::draw_world
