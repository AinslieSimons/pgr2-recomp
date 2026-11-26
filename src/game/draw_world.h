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

// The matrix to solve with: the rows c114, c115, c117 (a place to the program's x, y and w) and 0 0 0 1, inverted. Its
// last column is the viewer's place, where all three are 0. Not the depth row, c116: it is the w row scaled and moved by a
// hair, so a 4 x 4 inverse with it rests on a difference the float constants hardly hold (places metres out under a
// replay's long lens, a different way each frame)
inline bool LensInverse(const gpu::State& s, double back[16]) {
    double rows[16] = {};
    const int from[3] = {0, 1, 3};
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) rows[r * 4 + c] = s.vsc[kViewProjection + size_t(from[r])][size_t(c)];
    rows[15] = 1;
    return Invert(rows, back);
}

// the city's camera, from one of its draws (their places are world places)
struct City {
    double back[16] = {};  // LensInverse
    double depth[4] = {};  // its c116
    bool Set(const gpu::State& s) {
        for (int c = 0; c < 4; c++) depth[c] = s.vsc[kViewProjection + 2][size_t(c)];
        return LensInverse(s, back);
    }
};

// the object's transform (3 rows of 4): the city's camera undone from the draw's own x, y and w rows. False where the
// draw's depth row does not then follow, as with another camera's draw or a program that places its vertices otherwise
inline bool ObjectWorld(const gpu::State& s, const City& city, float world[12]) {
    double own[16] = {}, m[16] = {};
    const int from[3] = {0, 1, 3};
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) own[r * 4 + c] = s.vsc[kViewProjection + size_t(from[r])][size_t(c)];
    own[15] = 1;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            for (int k = 0; k < 4; k++) m[r * 4 + c] += city.back[r * 4 + k] * own[k * 4 + c];
    for (int i = 0; i < 12; i++)
        if (!std::isfinite(m[i])) return false;
    double size = 0, off = 0;
    for (int c = 0; c < 4; c++) {
        double depth = 0;
        for (int k = 0; k < 4; k++) depth += city.depth[k] * m[k * 4 + c];
        const double have = s.vsc[kViewProjection + 2][size_t(c)];
        if (c < 3) size += have * have, off += (depth - have) * (depth - have);
        else if (std::fabs(depth - have) > 2e-3 * std::fabs(have) + 1.0) return false;
    }
    if (!(off <= 4e-4 * size)) return false;
    for (int i = 0; i < 12; i++) world[i] = float(m[i]);
    return true;
}

}  // namespace pgr2::draw_world
