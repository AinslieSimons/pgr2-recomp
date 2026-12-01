// Audio-stage ideas ported to JavaScript from Engine Simulator by Ange Yaghi (AngeTheGreat),
// https://github.com/ange-yaghi/engine-sim at commit 85f7c3b (src/synthesizer.cpp,
// include/jitter_filter.h, src/piston_engine_simulator.cpp). MIT licence:
//
//   Copyright 2022 AngeTheGreat (Ange Yaghi)
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
//   associated documentation files (the "Software"), to deal in the Software without restriction,
//   including without limitation the rights to use, copy, modify, merge, publish, distribute,
//   sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
//   furnished to do so, subject to the following conditions:
//
//   The above copyright notice and this permission notice shall be included in all copies or
//   substantial portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
//   BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
//   NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
//   DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//
// Changed from the original: scaling and filter types differ so that the controls run 0..1, and
// the air noise is rescaled so that turning it up keeps the level. Nothing from Engine Simulator's
// sound files is used.
//
// The ideas taken: (1) each cylinder's pulse reaches the exhaust after its own pipe length's delay
// and is weaker for a longer pipe (about 1/length^2); (2) a random, smoothed, very short delay on
// the exhaust signal ("jitter"); (3) air noise that multiplies the signal, so the hiss follows the
// pulses; (4) a mix of the signal with its rate of change; (5) the result convolved with an
// exhaust impulse response (done by the page).

class OnePole {
  constructor(hz, rate) { this.set(hz, rate); this.y = 0; }
  set(hz, rate) { this.a = 1 - Math.exp(-2 * Math.PI * Math.min(hz, rate * 0.45) / rate); }
  run(x) { this.y += this.a * (x - this.y); return this.y; }
}

export class ExhaustStage {
  constructor(rate, random) {
    this.random = random;
    this.history = new Float32Array(64); this.at = 0;
    // The original smooths the jitter and noise with fourth-order filters; two poles are enough here.
    this.jitterA = new OnePole(2500, rate); this.jitterB = new OnePole(2500, rate);
    this.airA = new OnePole(2000, rate); this.airB = new OnePole(2000, rate);
    this.dc = new OnePole(20, rate);
    this.previous = 0;
    this.maxJitter = Math.min(60, Math.round(10 * rate / 44100)); // 10 samples at 44.1 kHz
    this.derivativeGain = rate / (2 * Math.PI * 1500); // unity at 1.5 kHz
  }
  run(x, jitter, airNoise, sharp) {
    this.history[this.at] = x;
    const wander = this.jitterB.run(this.jitterA.run(this.random()));
    const delay = Math.max(0, Math.min(this.maxJitter, wander * this.maxJitter * jitter * 1.6));
    const i = Math.floor(delay), f = delay - i;
    const sample = this.history[(this.at - i) & 63] * (1 - f) + this.history[(this.at - i - 1) & 63] * f;
    this.at = (this.at + 1) & 63;

    const flat = sample - this.dc.run(sample);
    const slope = (sample - this.previous) * this.derivativeGain; this.previous = sample;
    const air = this.airB.run(this.airA.run(this.random() * 2 - 1)); // about 0.1 rms
    const modulated = flat * (1 - airNoise + airNoise * Math.abs(air) * 9);
    return sharp * slope + (1 - sharp) * modulated;
  }
}
