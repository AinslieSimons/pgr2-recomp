// The game's engine synth outside the game, for tools/engine-sandbox/parity.mjs and for timing.
//   render <layout file> <seconds> <out.f32>   the synth's exhaust and direct outputs, interleaved floats, and the
//                                              exhaust through the car's response (a third channel)
//   render --bench                             the time 1 and 8 cars take with their whole chain
// A layout file: cylinders, then "angle bank" lines, pipes and their metres, pulse, lag, aspiration, redline, response,
// then lines "seconds rpm throttle" until the end.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "../../src/game/engine_synth_core.h"

using namespace pgr2::synth;

static int Bench() {
    constexpr int kRate = 48000, kBlock = 256, kSeconds = 30;
    for (int cars : {1, 8}) {
        struct Car {
            Engine engine;
            Convolver echo;
            Peak eq[kBands];
        };
        std::vector<Car> field(cars);
        for (int c = 0; c < cars; c++) {
            Layout l{};
            l.cylinders = 8;
            for (int i = 0; i < 8; i++) l.angle[i] = 90 * i, l.bank[i] = i & 1;
            l.pipes = 2, l.pipe[0] = 2.4, l.pipe[1] = 2.55, l.pulse = 130;
            field[c].engine.set_layout(l);
            field[c].engine.p.rpm = 3000 + 600 * c, field[c].engine.p.throttle = 1;
            field[c].engine.p.aspiration = Aspiration::turbo;
            field[c].echo.set(MakeResponse(Response::sports, kRate, 2.4));
            for (int b = 0; b < kBands; b++) field[c].eq[b].set(BandHz(b), kEqQ, 3, kRate);
        }
        float e[kBlock], d[kBlock], sink = 0;
        const int blocks = kSeconds * kRate / kBlock;
        double slowest = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (int n = 0; n < blocks; n++) {
            const auto b0 = std::chrono::steady_clock::now();
            for (Car& car : field) {
                car.engine.process(e, d, kBlock);
                for (int i = 0; i < kBlock; i++) {
                    double y = 0.3 * e[i] + 0.7 * car.echo.run(e[i]) + d[i];
                    for (Peak& f : car.eq) y = f.run(y);
                    sink += SoftLimit(float(y * 0.3));
                }
            }
            slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - b0).count());
        }
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("%d car(s): %.1f%% of one core; slowest %d frame block %.2f ms of %.2f ms%s\n", cars, s / kSeconds * 100,
                    kBlock, slowest, kBlock * 1000.0 / kRate, sink == 12345.0f ? "." : "");
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--bench") return Bench();
    if (argc != 4) return std::fprintf(stderr, "render <layout file> <seconds> <out.f32> | --bench\n"), 2;
    std::ifstream in(argv[1]);
    Layout l{};
    in >> l.cylinders;
    for (int i = 0; i < l.cylinders; i++) in >> l.angle[i] >> l.bank[i];
    in >> l.pipes;
    for (int i = 0; i < l.pipes; i++) in >> l.pipe[i];
    int aspiration = 0, response = 0;
    double redline = 7000;
    in >> l.pulse >> l.lag >> aspiration >> redline >> response;
    Engine engine;
    engine.set_layout(l);
    engine.p.aspiration = Aspiration(aspiration), engine.p.redline = redline;
    struct Step {
        double at, rpm, throttle;
    };
    std::vector<Step> steps;
    for (Step s; in >> s.at >> s.rpm >> s.throttle;) steps.push_back(s);
    Convolver echo;
    echo.set(MakeResponse(Response(response), 48000, l.pipe[0]));
    const uint32_t frames = uint32_t(std::atof(argv[2]) * 48000);
    std::vector<float> out;
    size_t next = 0;
    for (uint32_t at = 0; at < frames; at += 128) {
        while (next < steps.size() && steps[next].at * 48000 <= at) engine.p.rpm = steps[next].rpm, engine.p.throttle = steps[next].throttle, next++;
        float e[128], d[128];
        engine.process(e, d, 128);
        for (int i = 0; i < 128; i++) out.push_back(e[i]), out.push_back(d[i]), out.push_back(echo.run(e[i]));
    }
    FILE* f = std::fopen(argv[3], "wb");
    if (!f) return 1;
    std::fwrite(out.data(), sizeof(float), out.size(), f);
    std::fclose(f);
    return 0;
}
