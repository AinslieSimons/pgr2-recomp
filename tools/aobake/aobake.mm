// aobake: bakes a city's ambient occlusion whole, outside the game, from what the game has collected of it: its live
// caches (scene_<id>.bin) and the lists of what a whole bake lacked (scene_<id>.missed.bin). Every collected mesh is
// there for every other to be occluded by, and each triangle keeps only the detail its occlusion needs. Writes
// scene_<id>.pre, which the game loads where the scene begins (gpu/baked_ao.h). The files hold the game's geometry:
// each player makes them from their own copy; never commit or share them. Exit 3: written, but more than the game's
// buffers hold.
//
//   aobake [options] out.pre in.bin [in.bin ..]
//     --texel M      metres a step along a triangle's longest edge (0.25)
//     --cap N        the most steps a triangle is sampled at, 1 to 128 (128)
//     --rays N       rays a sample (512)
//     --keep-rms V   a triangle keeps the fewest steps that stay within this of its samples (root mean square, of 255; 1)
//     --keep-max V   and within this at every sample (6). --keep-rms 0 keeps every sample
//     --lamps FILE   lamps, "x y z reach fade" a line (tools/lighting/disc/export.py writes them): the light they give each
//                    sample, shadowed, is kept beside its occlusion wherever one reaches
//     --lamp-reach K their reach this many times the game's (2): the game's own pools are small
// The defaults are the best measured on Chicago (2026-11-27, PROGRESS.md): a finer --texel gained nothing
#import <Metal/Metal.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "gpu/ao_bake.h"

using namespace gpu::ao::core;

namespace {

constexpr size_t kChunkPoints = size_t(8) << 20;  // samples a pass holds at once

double Seconds(std::chrono::steady_clock::time_point from) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
}

size_t SamplesAbout(const Mesh& m, const Settings& how) {
    size_t n = 0;
    for (size_t t = 0; t + 9 <= m.xyz.size(); t += 9) {
        const float* q = &m.xyz[t];
        float longest = 0;
        for (int a = 0; a < 3; a++) {
            float d2 = 0;
            for (int i = 0; i < 3; i++) d2 += (q[a * 3 + i] - q[(a + 1) % 3 * 3 + i]) * (q[a * 3 + i] - q[(a + 1) % 3 * 3 + i]);
            longest = std::max(longest, std::sqrt(d2));
        }
        n += ValuesOf(std::min(uint32_t(longest / how.texel * 1.34f) + 1, how.cap));
    }
    return n;
}

}  // namespace

int main(int argc, char** argv) {
    @autoreleasepool {
        Settings how;
        how.texel = 0.25f, how.cap = 128, how.rays = 512, how.keep_rms = 1, how.keep_max = 6, how.pause_us = 0;
        std::vector<std::string> files;
        std::string lamp_file;
        float lamp_reach = 2;
        for (int i = 1; i < argc; i++) {
            const std::string a = argv[i];
            auto next = [&] { return i + 1 < argc ? std::atof(argv[++i]) : 0.0; };
            if (a == "--texel") how.texel = float(std::max(next(), 0.05));
            else if (a == "--cap") how.cap = uint32_t(std::clamp(next(), 1.0, 128.0));
            else if (a == "--rays") how.rays = uint32_t(std::clamp(next(), 16.0, 4096.0));
            else if (a == "--keep-rms") how.keep_rms = float(next());
            else if (a == "--keep-max") how.keep_max = float(next());
            else if (a == "--lamps") lamp_file = i + 1 < argc ? argv[++i] : "";
            else if (a == "--lamp-reach") lamp_reach = float(std::clamp(next(), 0.5, 6.0));
            else if (a.rfind("--", 0) == 0) {
                std::fprintf(stderr, "aobake: no option %s\n", a.c_str());
                return 2;
            } else files.push_back(a);
        }
        if (files.size() < 2 || files[0].size() < 4 || files[0].compare(files[0].size() - 4, 4, ".pre")) {
            std::fprintf(stderr, "usage: aobake [options] out.pre in.bin [in.bin ..]\n");
            return 2;
        }
        const auto t0 = std::chrono::steady_clock::now();

        // the inputs merged: a mesh once, a prop once for a place
        Meshes all;
        std::unordered_multimap<uint64_t, uint64_t> props;
        size_t again = 0;
        for (size_t i = 1; i < files.size(); i++) {
            Meshes one;
            uint64_t made = 0;
            size_t records = 0;
            bool whole = false;
            if (!Read(files[i], kMagicLive, made, one, records, &whole)) {
                std::fprintf(stderr, "aobake: %s is no collected bake\n", files[i].c_str());
                return 1;
            }
            // another format (a cache from before the records' last field) parses as a record or two and then nonsense
            if (!whole && one.size() < 3) {
                std::fprintf(stderr, "aobake: %s is of another format: left out\n", files[i].c_str());
                continue;
            }
            if (!whole) std::fprintf(stderr, "aobake: %s ends in a cut off record: %zu meshes taken\n", files[i].c_str(), one.size());
            // in the order of their keys: the same bake from the same files every time
            std::map<uint64_t, Mesh*> ordered;
            for (auto& [content, m] : one) ordered[content] = &m;
            for (auto& [content, m] : ordered) {
                if (all.count(content)) {
                    again++;
                    continue;
                }
                if (m->object) {
                    auto [from, to] = props.equal_range(m->object);
                    bool have = false;
                    for (; from != to && !have; ++from) have = SameCorners(all[from->second].xyz, m->xyz);
                    if (have) {
                        again++;
                        continue;
                    }
                    props.emplace(m->object, content);
                }
                m->grid.clear(), m->values.clear();
                all.emplace(content, std::move(*m));
            }
            std::printf("%s: %zu meshes\n", files[i].c_str(), one.size());
        }

        std::map<uint64_t, Mesh*> ordered;
        for (auto& [content, m] : all) ordered[content] = &m;
        std::vector<float> xyz;
        std::vector<int8_t> sides;
        std::vector<std::pair<Mesh*, uint32_t>> every;
        for (auto& [content, m] : ordered) {
            every.emplace_back(m, uint32_t(xyz.size() / 9));
            xyz.insert(xyz.end(), m->xyz.begin(), m->xyz.end());
            sides.insert(sides.end(), TrianglesOf(*m), int8_t(!m->facing ? 0 : Turned(*m) ? -1 : 1));
        }
        const size_t triangles = sides.size();
        std::printf("%zu meshes (%zu repeats left out), %zu triangles; %.2f m up to %u steps, %u rays, keeping within %.1f rms and %.0f at most\n",
                    all.size(), again, triangles, how.texel, how.cap, how.rays, how.keep_rms, how.keep_max);

        id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
        if (!dev || !dev.supportsRaytracing) {
            std::fprintf(stderr, "aobake: no ray tracing on this GPU\n");
            return 1;
        }
        Baker baker;
        std::string error;
        if (!baker.Init(dev, error) || !baker.Scene(xyz, sides)) {
            std::fprintf(stderr, "aobake: could not set up: %s\n", error.c_str());
            return 1;
        }
        if (!lamp_file.empty()) {
            FILE* f = std::fopen(lamp_file.c_str(), "r");
            if (!f) {
                std::fprintf(stderr, "aobake: no lamps file %s\n", lamp_file.c_str());
                return 1;
            }
            std::vector<Lamp> lamps;
            Lamp l;
            while (std::fscanf(f, "%f %f %f %f %f", &l.place[0], &l.place[1], &l.place[2], &l.reach, &l.fade) == 5)
                l.own = l.reach, l.reach *= lamp_reach, l.fade *= lamp_reach, lamps.push_back(l);
            std::fclose(f);
            baker.Lamps(lamps);
            std::printf("%zu lamps, their reach %.1f times the game's\n", lamps.size(), lamp_reach);
        }
        Stats stats;
        size_t done = 0, said = 0;
        for (size_t i = 0; i < every.size();) {
            std::vector<std::pair<Mesh*, uint32_t>> chunk;
            for (size_t samples = 0; i < every.size() && (chunk.empty() || samples < kChunkPoints); i++) {
                samples += SamplesAbout(*every[i].first, how);
                chunk.push_back(every[i]);
                done += every[i].first->xyz.size() / 9;
            }
            @autoreleasepool {
                if (!baker.Bake(chunk, how, stats)) {
                    std::fprintf(stderr, "aobake: the GPU stopped part way\n");
                    return 1;
                }
            }
            if (done * 10 / triangles > said) {
                said = done * 10 / triangles;
                std::printf("  %zu%%, %.0f s\n", said * 10, Seconds(t0));
                std::fflush(stdout);
            }
        }

        std::vector<std::pair<uint64_t, const Mesh*>> out;
        std::map<int, size_t> steps;
        size_t grids = 0;
        for (auto& [content, m] : ordered) {
            m->baked_with = uint32_t(triangles);
            out.emplace_back(content, m);
            for (uint8_t n : m->grid) steps[n]++;
            grids += m->grid.size();
        }
        Write(files[0], kMagicWhole, kFormat, out, true);
        std::error_code ec;
        const auto size = std::filesystem::file_size(files[0], ec);
        if (ec) {
            std::fprintf(stderr, "aobake: could not write %s\n", files[0].c_str());
            return 1;
        }
        std::printf("%zu samples traced (%.1f%% buried), %zu values kept, %.0f MB, %.0f s\n", stats.points,
                    stats.points ? 100.0 * double(stats.buried) / double(stats.points) : 0.0, stats.values, double(size) / 1e6, Seconds(t0));
        if (!lamp_file.empty())
            std::printf("lamps reach %zu grids (%.1f%%), their shadows fall on %zu (%.1f%%)\n", stats.lit,
                        100.0 * double(stats.lit) / double(std::max<size_t>(grids, 1)), stats.shadowed,
                        100.0 * double(stats.shadowed) / double(std::max<size_t>(grids, 1)));
        std::printf("%zu triangles are seen from both sides and baked on each\nsteps kept (sides of triangles):", grids - triangles);
        for (auto& [n, c] : steps) std::printf(" %d:%zu", n, c);
        std::printf("\nthe game holds %.0f%% of %zu triangles and %.0f%% of %zu values%s\n", 100.0 * double(grids) / double(kTriCapacity),
                    kTriCapacity, 100.0 * double(stats.values) / double(kValCapacity), kValCapacity,
                    grids > kTriCapacity || stats.values > kValCapacity ? ": TOO MUCH, some would go without" : "");
        return grids > kTriCapacity || stats.values > kValCapacity ? 3 : 0;
    }
}
