// The engine synth: a C++ port of the engine sandbox's detailed model (tools/engine-sandbox/synth2.js, ir.js, tune.js),
// kept line for line so that the sandbox's tuning holds here too (tools/engine-sandbox/parity.mjs compares the two,
// sample by sample). No recorded sound: for each cylinder, the gas left after combustion escapes through the exhaust
// valve and the piston pushes out the rest; each pulse runs down its own runner to the bank's two way collector pipe.
// Then a generated exhaust impulse response, a 16 band equaliser tuned to the car's own loops, and a soft limit.
// Not a gas dynamics simulation. Standalone: the C++ standard library only (the game and the parity tool include it).
//
// The ExhaustStage part adapts audio stage ideas from Engine Simulator by Ange Yaghi (AngeTheGreat),
// https://github.com/ange-yaghi/engine-sim at commit 85f7c3b, MIT licence:
//
//   Copyright 2022 AngeTheGreat (Ange Yaghi)
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
//   documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
//   rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
//   permit persons to whom the Software is furnished to do so, subject to the following conditions:
//
//   The above copyright notice and this permission notice shall be included in all copies or substantial portions of
//   the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
//   THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
//   CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
//   IN THE SOFTWARE.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <vector>

namespace pgr2::synth {

constexpr double kPi = 3.141592653589793;
constexpr int kBands = 16, kAnchors = 5, kMaxCylinders = 12;
enum class Aspiration : int { na, turbo, sc };
enum class Response : int { sports, road, open, none };

// an engine type: firing events over one 720 degree cycle (crank angle, exhaust bank)
struct Layout {
    int cylinders;
    double angle[kMaxCylinders];
    int bank[kMaxCylinders];
    int pipes;
    double pipe[2];  // metres, each bank's collector run
    double pulse;    // sets the blow down time
    double lag;      // one bank's long header (a boxer's rumble), 0 none
};
struct Params {
    double rpm = 900, throttle = 0, redline = 7000, tone = 0.5, resonance = 0.5, rough = 0.35, intake = 0.4, growl = 0.5,
           pops = 0.4, boost = 0.5, transpose = 0, jitter = 0.35, air = 0.35, sharp = 0.2;
    // beyond the sandbox's (all off, so the sandbox's sound is as it was): a fuel cut at the redline, a bark when the
    // throttle is thrown open, harsher under load, gear and valve gear noise, unburnt fuel banging in the exhaust
    // after lifting off, and a turbo's blow off fluttering
    double limiter = 0, bark = 0, edge = 0, mech = 0, burble = 0, flutter = 0;
    // the limiter's style: cuts per second scale, how much of the firing is left in a cut, the size of its pops
    double cut_rate = 1, cut_keep = 0.12, cut_pop = 1;
    // only the extras (the pops, burble, limiter bangs, bark and blow off): the steady engine is left to a recording
    bool extras_only = false;
    // the pops' noise low passed here, Hz, so they crack and thud rather than ring and fizz, and a little longer; 0 off
    double pop_tone = 0;
    double valve = 1;  // valve gear's level when mech is on (a rotary has none, a pushrod V8 thumps)
    Aspiration aspiration = Aspiration::na;
};

class Random {  // xorshift, as the sandbox's: the same numbers
public:
    explicit Random(uint32_t seed) : s_(seed) {}
    double next() {
        uint32_t s = s_;
        s ^= s << 13, s ^= s >> 17, s ^= s << 5;
        s_ = s;
        return double(s) / 4294967296.0;
    }

private:
    uint32_t s_;
};

struct Svf {  // topology preserving state variable filter
    double a = 0, b = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, low = 0, band = 0, high = 0;
    void set(double hz, double q, double rate) {
        const double g = std::tan(kPi * std::min(hz, rate * 0.45) / rate);
        k = 1 / q, a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
    }
    Svf& run(double x) {
        const double v3 = x - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3;
        a = 2 * v1 - a, b = 2 * v2 - b;
        low = v2, band = v1 * k, high = x - k * v1 - v2;
        return *this;
    }
};

struct Delay {
    std::array<float, 4096> buffer{};
    int at = 0;
    double read(double samples) const {
        const double d = std::max(1.0, std::min(4090.0, samples));
        const int i = int(d);
        const double f = d - i;
        return double(buffer[(at - i) & 4095]) * (1 - f) + double(buffer[(at - i - 1) & 4095]) * f;
    }
    void write(double x) { buffer[at] = float(x), at = (at + 1) & 4095; }
};

// a collector to tailpipe run, a delay line each way: the open end sends the low notes back upside down
struct Waveguide {
    Delay out, back;
    double lp = 0;
    double run(double x, double samples, double open, double damp) {
        const double arriving = out.read(samples), returning = back.read(samples);
        lp += damp * (arriving - lp);
        const double reflected = -open * lp;
        out.write(x + 0.55 * returning);
        back.write(reflected);
        return arriving + reflected;
    }
};

struct OnePole {
    double a = 0, y = 0;
    void set(double hz, double rate) { a = 1 - std::exp(-2 * kPi * std::min(hz, rate * 0.45) / rate); }
    double run(double x) { return y += a * (x - y); }
};

// (see the licence above) timing jitter, air noise that follows the pulses, and a rate of change mix
class ExhaustStage {
public:
    void init(double rate) {
        jitter_a_.set(2500, rate), jitter_b_.set(2500, rate), air_a_.set(2000, rate), air_b_.set(2000, rate), dc_.set(20, rate);
        max_jitter_ = std::min(60.0, std::floor(10 * rate / 44100 + 0.5));
        derivative_gain_ = rate / (2 * kPi * 1500);
    }
    double run(double x, double jitter, double air_noise, double sharp, Random& random) {
        history_[at_] = float(x);
        const double wander = jitter_b_.run(jitter_a_.run(random.next()));
        const double delay = std::max(0.0, std::min(max_jitter_, wander * max_jitter_ * jitter * 1.6));
        const int i = int(std::floor(delay));
        const double f = delay - i;
        const double sample = double(history_[(at_ - i) & 63]) * (1 - f) + double(history_[(at_ - i - 1) & 63]) * f;
        at_ = (at_ + 1) & 63;
        const double flat = sample - dc_.run(sample);
        const double slope = (sample - previous_) * derivative_gain_;
        previous_ = sample;
        const double air = air_b_.run(air_a_.run(random.next() * 2 - 1));
        const double modulated = flat * (1 - air_noise + air_noise * std::fabs(air) * 9);
        return sharp * slope + (1 - sharp) * modulated;
    }

private:
    std::array<float, 64> history_{};
    int at_ = 0;
    OnePole jitter_a_, jitter_b_, air_a_, air_b_, dc_;
    double max_jitter_ = 0, derivative_gain_ = 0, previous_ = 0;
};

class Engine {
public:
    explicit Engine(double rate = 48000, uint32_t seed = 7) : rate_(rate), fast_(rate * 2), random_(seed) {
        stage_[0].init(fast_), stage_[1].init(fast_);
        // the sandbox's starts as an inline four, so an engine of another type draws its cylinders after those
        set_layout(Layout{4, {0, 180, 360, 540}, {0, 0, 0, 0}, 1, {3, 3}, 160, 0});
        down_[0].set(rate * 0.45, 0.54, fast_), down_[1].set(rate * 0.45, 1.31, fast_);
        down_direct_[0].set(rate * 0.45, 0.54, fast_), down_direct_[1].set(rate * 0.45, 1.31, fast_);
        tick_filter_.set(3200, 1.4, fast_), pop_filter_.set(2400, 0.7, fast_), blow_filter_.set(2600, 0.9, fast_), bark_filter_.set(900, 0.8, fast_);
    }
    // the engine type; with another firing order the cylinders start again
    void set_layout(const Layout& layout) {
        bool same = layout.cylinders == layout_.cylinders;
        for (int i = 0; same && i < layout.cylinders; i++)
            same = layout.angle[i] == layout_.angle[i] && layout.bank[i] == layout_.bank[i];
        layout_ = layout;
        for (int i = 0; !same && i < layout_.cylinders; i++) {
            Cylinder& c = cylinders_[i];
            c = Cylinder{};
            c.strength = gauss(), c.length = gauss();
        }
    }
    Params p;
    // start at these revs rather than gliding to them
    void jump(double rpm, double throttle) { rpm_ = rpm, throttle_ = throttle; }

    // exhaust (for the impulse response) and direct (intake, valve gear, turbo) at the output rate
    void process(float* exhaust, float* direct, uint32_t frames) {
        const int n = layout_.cylinders;
        if (n <= 0) {
            std::fill(exhaust, exhaust + frames, 0.0f), std::fill(direct, direct + frames, 0.0f);
            return;
        }
        constexpr double kOpen = 240;  // crank degrees the exhaust valve is open
        const double tau = 0.0011 * (layout_.pulse / 150);
        const double drain = 1 / (tau * fast_);
        double runner_samples[kMaxCylinders], runner_gain[kMaxCylinders];
        for (int i = 0; i < n; i++) {
            const Cylinder& c = cylinders_[i];
            double metres = 0.55 + 0.16 * p.growl * c.length;
            if (layout_.lag != 0 && layout_.bank[i]) metres += layout_.lag * 0.35;
            metres = std::max(0.25, metres);
            runner_samples[i] = metres / kGas * fast_;
            runner_gain[i] = std::min(1.6, std::pow(0.55 / metres, 2.0));
        }
        const bool two_pipes = layout_.pipes > 1;
        const double guide_length[2] = {layout_.pipe[0] / kGas * fast_,
                                        (two_pipes ? layout_.pipe[1] : layout_.pipe[0]) / kGas * fast_};
        const double reflect = 0.3 + 0.55 * p.resonance;
        const double norm = 0.9 / std::sqrt(n / 4.0);
        const double bend = std::pow(2.0, p.transpose / 12);

        for (uint32_t s = 0; s < frames; s++) {
            double out_exhaust = 0, out_direct = 0;
            for (int half = 0; half < 2; half++) {
                rpm_ += (p.rpm - rpm_) * 0.001;
                const double before = throttle_;
                throttle_ += (p.throttle - throttle_) * 0.001;
                const double rev = std::min(1.2, rpm_ / p.redline), load = throttle_;
                if (p.limiter > 0) {  // at the redline with the throttle open, the fuel is cut in bursts
                    if (cut_ > 0) {
                        if (--cut_ <= 0) gap_ = (0.02 + 0.04 * random_.next()) / p.cut_rate * fast_;  // fuel back for a moment
                    } else if (gap_ > 0) {
                        gap_--;
                    } else if (rev > 0.985 && load > 0.6) {  // cut again, for a different time and with a different pop
                        cut_ = (0.03 + 0.04 * random_.next()) / p.cut_rate * fast_;
                        pop_ = std::max(pop_, (0.9 + 0.7 * random_.next()) * p.cut_pop);
                    }
                }
                if (p.burble > 0) hot_ += (load * rev - hot_) * (load * rev > hot_ ? 0.0002 : 0.00004);
                if (p.bark > 0 && throttle_ - before > 0.0004) bark_ = std::max(bark_, std::min(1.0, (throttle_ - before) * 800));
                if ((count_++ & 63) == 0) {
                    tone_filter_.set(500 + 9000 * p.tone * p.tone + 5000 * load * (0.2 + rev) * p.tone, 0.65, fast_);
                    intake_filter_.set(250 + 1900 * rev, 1.3, fast_);
                    runner_filter_.set(110 + 260 * rev, 3.5, fast_);
                    if (p.pop_tone > 0) pop_filter_.set(p.pop_tone, 0.7, fast_);
                }
                angle_ = wrap(angle_ + rpm_ * bend * 6 / fast_);

                double bank[2] = {0, 0};
                double breathing = 0;
                const double noise = random_.next() * 2 - 1;
                for (int i = 0; i < n; i++) {
                    Cylinder& c = cylinders_[i];
                    double d = wrap(angle_ - layout_.angle[i] - c.offset + 1440);
                    if (d < c.last - 360) {  // the exhaust valve opens
                        constexpr double kIdle = 0.23;
                        double strength = kIdle + (1 - kIdle) * std::pow(std::max(0.0, load), 1.3);
                        strength *= 1 + 0.3 * p.growl * c.strength;
                        const double g = gauss();
                        strength *= 1 + p.rough * g * (0.45 - 0.33 * load);
                        if (load < 0.1 && rev > 0.35) {  // closed throttle at speed: weak firings and pops
                            if (random_.next() < 0.3 * p.rough) strength *= 0.4;
                            if (random_.next() < p.pops * 0.018 * (p.burble > 0 ? 2.0 : 1.0)) pop_ = (1.5 + 2.5 * random_.next()) * (p.burble > 0 ? 1.6 : 1.0);
                        }
                        if (p.extras_only) strength = 0;
                        if (p.limiter > 0 && cut_ > 0) strength *= p.cut_keep;  // the cut: the cylinder fires little or nothing
                        if (p.burble > 0 && load < 0.1 && hot_ > 0.15 && random_.next() < p.burble * 0.05 * hot_) {
                            strength = std::max(strength, 2.6 + 1.4 * random_.next());  // unburnt fuel lights in the exhaust
                            pop_ = std::max(pop_, (1.0 + 2.0 * random_.next()) * 1.6);
                        }
                        c.pressure = p.extras_only ? strength : std::max(0.03, strength);
                        c.next = true;
                        tick_ = std::max(tick_, 0.5 + 0.5 * random_.next());
                    }
                    if (c.next && d > 360) {  // while the valve is shut, the next firing's timing error
                        c.offset = gauss() * p.rough * (3.5 - 2.5 * load);
                        c.next = false;
                        d = wrap(angle_ - layout_.angle[i] - c.offset + 1440);
                    }
                    c.last = d;
                    double flow = 0;
                    if (d < kOpen) {
                        const double lift = std::min(1.0, d / 28) * std::min(1.0, (kOpen - d) / 70);
                        const double escaping = c.pressure * lift;
                        c.pressure -= escaping * drain * std::min(1.0, rpm_ / 900);
                        const double gas = 1 + 0.35 * p.rough * noise;
                        flow = escaping * gas * 1.25 +
                               (p.extras_only ? 0.0 : std::sin(kPi * d / kOpen) * std::min(1.0, rev) * (0.1 + 0.28 * load));
                    } else if (d >= 340 && d < 580) {
                        breathing += std::sin(kPi * (d - 340) / 240);  // intake stroke
                    }
                    bank[layout_.bank[i]] += c.runner.read(runner_samples[i]) * runner_gain[i];
                    c.runner.write(flow);
                }
                double bang = 0;
                if (pop_ > 0.01) {
                    bang = pop_ * (random_.next() * 2 - 1);
                    pop_ *= p.pop_tone > 0 ? 0.998 : 0.996;
                }
                bank[0] += p.pop_tone > 0 ? pop_filter_.run(bang).low : bang;

                double sum = 0;
                // harsher under load, as a working engine is
                const double sharp = p.edge > 0 ? std::clamp(p.sharp * (1 + p.edge * (load - 0.5) * 1.6), 0.0, 0.9) : p.sharp;
                if (two_pipes) {
                    for (int b = 0; b < 2; b++) {
                        const double pipe = guides_[b].run(bank[b], guide_length[b], reflect, 0.3);
                        sum += stage_[b].run(pipe, p.jitter, p.air, sharp, random_);
                    }
                } else {
                    const double pipe = guides_[0].run(bank[0] + bank[1], guide_length[0], reflect, 0.3);
                    sum = stage_[0].run(pipe, p.jitter, p.air, sharp, random_);
                }
                double y = tone_filter_.run(sum * norm).low;

                breathing /= std::sqrt(double(n));
                double x = intake_filter_.run(noise * breathing).band * p.intake * load * (0.2 + rev) * 0.5;
                x += runner_filter_.run(breathing - 0.4).band * p.intake * load * 0.07;
                x += tick_filter_.run(noise * tick_).band * 0.012 * (0.5 + rev);  // valve gear
                tick_ *= 0.992;
                if (p.extras_only) x = 0;  // the steady intake and valve gear are the recording's
                if (p.bark > 0 && bark_ > 0.001) {  // the intake's bark as the throttle is thrown open
                    x += bark_filter_.run(noise).band * bark_ * p.bark * 0.1;
                    bark_ *= 0.9995;
                }
                if (p.mech > 0 && !p.extras_only) {  // gears whining, and more of the valve gear
                    whine_ = std::fmod(whine_ + rpm_ / 60 * 3.7 / fast_, 1.0);
                    x += std::sin(2 * kPi * whine_) * p.mech * 0.006 * (0.2 + rev) * (0.5 + 0.5 * load);
                    x += tick_filter_.run(noise * tick_).band * 0.012 * (0.5 + rev) * p.valve;
                }

                if (p.aspiration == Aspiration::turbo) {
                    const double sound = p.extras_only ? 0.0 : 1.0;  // the whine is the recording's; the blow off is ours
                    const double want = load * rev;
                    spool_ += (want - spool_) * (want > spool_ ? 0.00003 : 0.00006);
                    turbo_ = std::fmod(turbo_ + (1400 + 6200 * spool_) / fast_, 1.0);
                    const double t = 2 * kPi * turbo_;
                    x += sound * (std::sin(t) + 0.15 * std::sin(2.02 * t)) * (spool_ * spool_) * p.boost * 0.05;
                    x += sound * noise * (spool_ * spool_) * p.boost * 0.012;
                    y *= 1 - 0.15 * spool_;
                    if (before - throttle_ > 0.0002 && spool_ > 0.25) blow_ = std::max(blow_, spool_);
                    if (blow_ > 0.001) {
                        flutter_ = std::fmod(flutter_ + 13 / fast_, 1.0);  // the flutter chops the blow off
                        const double chop = p.flutter > 0 ? 1 - p.flutter * 0.7 * (flutter_ < 0.5 ? 1 : 0) : 1;
                        x += blow_filter_.run(noise).band * blow_ * p.boost * 0.25 * chop, blow_ *= 0.99994;
                    }
                } else if (p.aspiration == Aspiration::sc && !p.extras_only) {
                    charger_ = std::fmod(charger_ + rpm_ * 2.1 * 6 / 60 / fast_, 1.0);
                    const double t = 2 * kPi * charger_;
                    x += (std::sin(t) + 0.4 * std::sin(2 * t)) * (0.2 + 0.8 * load) * rev * p.boost * 0.045;
                }
                out_exhaust = down_[1].run(down_[0].run(y).low).low;
                out_direct = down_direct_[1].run(down_direct_[0].run(x).low).low;
            }
            const double both[2] = {out_exhaust * 1.15, out_direct * 2};
            for (int k = 0; k < 2; k++) {  // remove any offset; the level is left alone
                const double y = both[k] - dc_in_[k] + 0.9975 * dc_out_[k];
                dc_in_[k] = both[k], dc_out_[k] = y;
            }
            exhaust[s] = float(dc_out_[0]);
            direct[s] = float(dc_out_[1]);
        }
    }

private:
    static constexpr double kGas = 500;  // m/s, sound in the hot exhaust
    struct Cylinder {
        double strength = 0, length = 0, pressure = 0, offset = 0, last = 720;
        bool next = true;
        Delay runner;
    };
    // as JavaScript's % 720 for the values here (never negative)
    static double wrap(double a) { return std::fmod(a, 720.0); }
    double gauss() {
        const double a = random_.next(), b = random_.next(), c = random_.next();
        return (a + b + c - 1.5) * 2;
    }
    double rate_, fast_;
    Random random_;
    Layout layout_{};
    std::array<Cylinder, kMaxCylinders> cylinders_{};
    ExhaustStage stage_[2];
    Waveguide guides_[2];
    Svf tone_filter_, down_[2], down_direct_[2], intake_filter_, runner_filter_, tick_filter_, blow_filter_, bark_filter_, pop_filter_;
    double rpm_ = 900, throttle_ = 0, angle_ = 0;
    uint32_t count_ = 0;
    double dc_in_[2] = {0, 0}, dc_out_[2] = {0, 0};
    double spool_ = 0, turbo_ = 0, charger_ = 0, blow_ = 0, tick_ = 0, pop_ = 0;
    double cut_ = 0, gap_ = 0, bark_ = 0, hot_ = 0, whine_ = 0, flutter_ = 0;  // the extras' state
};

// a generated exhaust impulse response (ir.js): echoes along the pipe, ringing modes, a short darkening noise tail
inline std::vector<float> MakeResponse(Response kind, double rate, double metres) {
    struct Shape {
        double ms, echo, tail, decay, dark;
        int modes;
        double mode[4][3];
    };
    static const Shape shapes[3] = {
        {90, 0.55, 0.35, 14, 5200, 4, {{105, 28, 0.5}, {235, 16, 0.4}, {610, 8, 0.25}, {1350, 4, 0.2}}},
        {130, 0.35, 0.4, 20, 2200, 3, {{72, 45, 0.8}, {150, 30, 0.55}, {330, 14, 0.25}}},
        {70, 0.8, 0.25, 10, 9000, 3, {{160, 14, 0.25}, {880, 5, 0.3}, {2400, 2.5, 0.25}}},
    };
    if (kind == Response::none) return {1.0f};
    const Shape& r = shapes[int(kind)];
    const int length = int(std::floor(r.ms / 1000 * rate + 0.5));
    std::vector<float> h(size_t(length), 0.0f);
    int32_t seed = 12345;
    auto random = [&seed] {
        uint32_t s = uint32_t(seed);
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        seed = int32_t(s);
        return double(s) / 4294967296.0 * 2 - 1;
    };
    h[0] = 1;
    const int step = int(std::floor(2 * metres * 0.37 / 500 * rate + 0.5));
    double a = -r.echo;
    for (int k = 1; step > 0 && k * step < length && std::fabs(a) > 0.02; k++, a *= -r.echo)
        for (int j = 0; j < 4 * k && k * step + j < length; j++)
            h[k * step + j] = float(h[k * step + j] + a * std::exp(-j / (1.3 * k)) * (1 - std::exp(-1 / (1.3 * k))));
    for (int m = 0; m < r.modes; m++) {
        const double hz = r.mode[m][0], ms = r.mode[m][1], level = r.mode[m][2];
        const double w = 2 * kPi * hz / rate, d = ms / 1000 * rate;
        for (int i = 0; i < length; i++) h[i] = float(h[i] + level * 4 / d * std::sin(w * i) * std::exp(-i / d) * 3);
    }
    double lp = 0;
    const int gap = int(std::floor(0.0015 * rate + 0.5));
    for (int i = gap; i < length; i++) {
        const double t = i / rate, hz = r.dark * std::exp(-t / 0.05) + 300;
        const double next = random();
        lp += (1 - std::exp(-2 * kPi * hz / rate)) * (next - lp);
        h[i] = float(h[i] + lp * r.tail * 0.12 * std::exp(-(i - gap) / (r.decay / 1000 * rate)));
    }
    const double fade = std::floor(length / 5.0 + 0.5);
    for (int i = 0; i < int(fade); i++) h[length - 1 - i] = float(h[length - 1 - i] * (i / fade));
    double norm = 0;
    for (float x : h) norm += double(x) * x;
    norm = std::sqrt(norm);
    for (float& x : h) x = float(x / (norm != 0 ? norm : 1));
    return h;
}

// Convolution with no delay: the response's first kPart samples directly, the rest in kPart sample partitions by FFT
// (each ready a whole partition before its first sample is needed). Any block size.
class Convolver {
public:
    static constexpr int kPart = 128, kFft = 2 * kPart;
    void set(const std::vector<float>& h) {
        head_.assign(kPart, 0.0f);
        for (int i = 0; i < kPart && i < int(h.size()); i++) head_[i] = h[i];
        parts_ = h.size() > kPart ? int((h.size() - 1) / kPart) : 0;
        spectra_.assign(size_t(parts_), {});
        for (int k = 0; k < parts_; k++) {
            Block b{};
            for (int i = 0; i < kPart; i++) {
                const size_t at = size_t(k + 1) * kPart + i;
                if (at < h.size()) b[i] = h[at];
            }
            Fft(b, false);
            spectra_[k] = b;
        }
        history_.assign(size_t(std::max(parts_, 1)), {});
        recent_.fill(0), input_.fill(0), tail_.fill(0);
        at_ = 0, fill_ = 0, slot_ = 0;
    }
    float run(float x) {
        recent_[at_] = x, recent_[at_ + kPart] = x;  // doubled, so the dot product below reads straight through
        float y = tail_[fill_];
        const float* r = recent_.data() + at_ + kPart;
        float sum0 = 0, sum1 = 0, sum2 = 0, sum3 = 0;
        for (int i = 0; i < kPart; i += 4) {
            sum0 += head_[i] * r[-i], sum1 += head_[i + 1] * r[-i - 1];
            sum2 += head_[i + 2] * r[-i - 2], sum3 += head_[i + 3] * r[-i - 3];
        }
        y += sum0 + sum1 + sum2 + sum3;
        at_ = (at_ + 1) % kPart;
        input_[kPart + fill_] = x;
        if (++fill_ == kPart) Partition();
        return y;
    }

private:
    using Block = std::array<std::complex<float>, kFft>;
    static void Fft(Block& x, bool inverse) {
        static const auto twiddle = [] {
            std::array<std::complex<float>, kFft / 2> w{};
            for (int i = 0; i < kFft / 2; i++)
                w[i] = {float(std::cos(-2 * kPi * i / kFft)), float(std::sin(-2 * kPi * i / kFft))};
            return w;
        }();
        for (int i = 1, j = 0; i < kFft; i++) {
            int bit = kFft >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(x[i], x[j]);
        }
        for (int len = 2; len <= kFft; len <<= 1)
            for (int i = 0; i < kFft; i += len)
                for (int j = 0; j < len / 2; j++) {
                    const std::complex<float> w = twiddle[j * (kFft / len)];
                    const float wr = w.real(), wi = inverse ? -w.imag() : w.imag();
                    const std::complex<float> b = x[i + j + len / 2];
                    const std::complex<float> v(b.real() * wr - b.imag() * wi, b.real() * wi + b.imag() * wr);
                    x[i + j + len / 2] = x[i + j] - v;
                    x[i + j] += v;
                }
        if (inverse)
            for (auto& v : x) v *= 1.0f / kFft;
    }
    void Partition() {
        fill_ = 0;
        if (!parts_) {
            std::memmove(input_.data(), input_.data() + kPart, kPart * sizeof(float));
            return;
        }
        Block b{};
        for (int i = 0; i < kFft; i++) b[i] = input_[i];
        Fft(b, false);
        history_[slot_] = b;
        Block sum{};
        for (int k = 0; k < parts_; k++) {
            const Block& x = history_[(slot_ + parts_ - k) % parts_];
            const Block& h = spectra_[k];
            for (int i = 0; i <= kPart; i++) {
                const float re = x[i].real() * h[i].real() - x[i].imag() * h[i].imag();
                const float im = x[i].real() * h[i].imag() + x[i].imag() * h[i].real();
                sum[i] += std::complex<float>(re, im);
            }
        }
        for (int i = 1; i < kPart; i++) sum[kFft - i] = std::conj(sum[i]);  // the signals are real
        Fft(sum, true);
        for (int i = 0; i < kPart; i++) tail_[i] = sum[kPart + i].real();
        slot_ = (slot_ + 1) % parts_;
        std::memmove(input_.data(), input_.data() + kPart, kPart * sizeof(float));
    }
    std::vector<float> head_ = std::vector<float>(kPart, 0.0f);
    std::vector<Block> spectra_, history_;
    std::array<float, 2 * kPart> recent_{};
    std::array<float, kFft> input_{};
    std::array<float, kPart> tail_{};
    int parts_ = 0, at_ = 0, fill_ = 0, slot_ = 0;
};

// the tuning's band centres (tune.js BANDS) and its peaking filters (the Audio EQ Cookbook's, as Web Audio's)
inline double BandHz(int i) { return 55 * std::pow(11000.0 / 55, i / 15.0); }
constexpr double kEqQ = 1.9;
struct Peak {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set(double hz, double q, double db, double rate) {
        const double a = std::pow(10.0, db / 40), w = 2 * kPi * hz / rate, alpha = std::sin(w) / (2 * q), c = std::cos(w);
        const double a0 = 1 + alpha / a;
        b0 = (1 + alpha * a) / a0, b1 = -2 * c / a0, b2 = (1 - alpha * a) / a0;
        a1 = -2 * c / a0, a2 = (1 - alpha / a) / a0;
    }
    double run(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// straight below 0.6, rounding off towards 0.98, so that nothing clips (the sandbox's)
inline float SoftLimit(float x) {
    const float a = std::fabs(x);
    if (a < 0.6f) return x;
    return std::copysign(0.6f + 0.38f * std::tanh((a - 0.6f) / 0.38f), x);
}

// A signal made as it is needed, played faster or slower (Doppler). ReadAt reads `frames` samples from own, step apart,
// starting `at` (0..1) past own[1], by 4 point interpolation: own holds the four samples kept from the last call followed
// by ReadAhead new ones; afterwards own[ReadAhead .. ReadAhead + 3] are the four to keep. Returns the new `at`.
inline uint32_t ReadAhead(double at, double step, uint32_t frames) { return uint32_t(at + step * frames); }
inline double ReadAt(const float* own, double at, double step, float* out, uint32_t frames) {
    const double start = at;
    for (uint32_t i = 0; i < frames; i++) {
        const double here = start + step * i;
        const uint32_t base = uint32_t(here);
        const float t = float(here - base), p0 = own[base], p1 = own[base + 1], p2 = own[base + 2], p3 = own[base + 3];
        out[i] = p1 + 0.5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
    }
    const double end = start + step * frames;
    return end - double(uint32_t(end));
}

// one car's tuning (tune.js): at each anchor revs, the equaliser's gains (dB) and the level (dB)
struct Tuning {
    int points;
    float rev[kAnchors];
    float level[kAnchors];
    float gain[kAnchors][kBands];
};
inline void TuningAt(const Tuning& t, double rev, double* gains, double& level) {
    int i = 0;
    while (i + 1 < t.points && t.rev[i + 1] <= rev) i++;
    const int j = std::min(i + 1, t.points - 1);
    const double span = double(t.rev[j]) - t.rev[i];
    const double f = span > 0 ? std::clamp((rev - t.rev[i]) / span, 0.0, 1.0) : 0.0;
    for (int b = 0; b < kBands; b++) gains[b] = t.gain[i][b] + f * (t.gain[j][b] - t.gain[i][b]);
    level = t.level[i] + f * (t.level[j] - t.level[i]);
}

}  // namespace pgr2::synth
