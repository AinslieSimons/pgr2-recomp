// The detailed synth. For each cylinder: gas pressure left after combustion escapes through the
// exhaust valve (a blow-down that takes about a fixed time, so its shape changes with revs), then
// the piston pushes the rest out. Each pulse runs down its own runner to the bank's collector, a
// two-way pipe with reflections at both ends. Engine Simulator's audio stages follow (see
// engine-sim-audio.js). The page then applies the exhaust impulse response, and any per-car
// tuning, to output 0; output 1 (intake, mechanical and turbo sounds) skips the impulse response.
// Everything runs at twice the output rate to cut aliasing. Not a gas-dynamics simulation.
import { ExhaustStage } from "./engine-sim-audio.js";

const GAS = 500; // m/s, speed of sound in the hot exhaust

class SVF {
  constructor() { this.a = 0; this.b = 0; this.set(1000, 0.7, 48000); }
  set(hz, q, rate) {
    const g = Math.tan(Math.PI * Math.min(hz, rate * 0.45) / rate);
    this.k = 1 / q; this.a1 = 1 / (1 + g * (g + this.k)); this.a2 = g * this.a1; this.a3 = g * this.a2;
  }
  run(x) {
    const v3 = x - this.b, v1 = this.a1 * this.a + this.a2 * v3, v2 = this.b + this.a2 * this.a + this.a3 * v3;
    this.a = 2 * v1 - this.a; this.b = 2 * v2 - this.b;
    this.low = v2; this.band = v1 * this.k; this.high = x - this.k * v1 - v2;
    return this;
  }
}

class Delay {
  constructor() { this.buffer = new Float32Array(4096); this.at = 0; }
  read(samples) {
    const d = Math.max(1, Math.min(4090, samples)), i = Math.floor(d), f = d - i;
    return this.buffer[(this.at - i) & 4095] * (1 - f) + this.buffer[(this.at - i - 1) & 4095] * f;
  }
  write(x) { this.buffer[this.at] = x; this.at = (this.at + 1) & 4095; }
}

// A collector-to-tailpipe run: one delay line each way. The open end sends the low notes back
// upside down; the engine end sends back part of what returns.
class Waveguide {
  constructor() { this.out = new Delay(); this.back = new Delay(); this.lp = 0; }
  run(x, samples, open, damp) {
    const arriving = this.out.read(samples), returning = this.back.read(samples);
    this.lp += damp * (arriving - this.lp);
    const reflected = -open * this.lp;
    this.out.write(x + 0.55 * returning);
    this.back.write(reflected);
    return arriving + reflected; // what leaves the pipe
  }
}

export class DetailedSynth {
  constructor(rate, seed = 7) {
    this.rate = rate; this.fast = rate * 2; this.seed = seed;
    this.p = {
      events: [[0, 0], [180, 0], [360, 0], [540, 0]], pipe: [3], pulse: 160, lag: 0, aspiration: "na",
      rpm: 900, throttle: 0, redline: 7000, tone: 0.5, resonance: 0.5, rough: 0.35, intake: 0.4, growl: 0.5,
      pops: 0.4, boost: 0.5, transpose: 0, jitter: 0.35, air: 0.35, sharp: 0.2,
    };
    this.rpm = 900; this.throttle = 0; this.angle = 0; this.count = 0;
    const random = () => this.random();
    this.stage = [new ExhaustStage(this.fast, random), new ExhaustStage(this.fast, random)];
    this.guides = [new Waveguide(), new Waveguide()];
    this.toneFilter = new SVF(); this.down = [new SVF(), new SVF()]; this.downDirect = [new SVF(), new SVF()];
    this.down[0].set(rate * 0.45, 0.54, this.fast); this.down[1].set(rate * 0.45, 1.31, this.fast);
    this.downDirect[0].set(rate * 0.45, 0.54, this.fast); this.downDirect[1].set(rate * 0.45, 1.31, this.fast);
    this.intakeFilter = new SVF(); this.runnerFilter = new SVF(); this.tickFilter = new SVF(); this.blowFilter = new SVF();
    this.tickFilter.set(3200, 1.4, this.fast); this.blowFilter.set(2600, 0.9, this.fast);
    this.dcIn = [0, 0]; this.dcOut = [0, 0];
    this.spool = 0; this.turbo = 0; this.charger = 0; this.blow = 0; this.tick = 0; this.pop = 0;
    this.reset();
  }
  random() { // xorshift, so renders repeat
    let s = this.seed | 0; s ^= s << 13; s ^= s >>> 17; s ^= s << 5; this.seed = s;
    return (s >>> 0) / 4294967296;
  }
  gauss() { return (this.random() + this.random() + this.random() - 1.5) * 2; }
  reset() {
    const events = this.p.events;
    this.cylinders = events.map(([angle, bank]) => ({
      angle, bank,
      strength: this.gauss(), length: this.gauss(), // fixed differences between cylinders
      pressure: 0, offset: 0, last: 720, next: true, runner: new Delay(),
    }));
  }
  set(params) {
    const events = params.events && JSON.stringify(params.events) !== JSON.stringify(this.p.events);
    Object.assign(this.p, params);
    if (events) this.reset();
  }
  // exhaust and direct are Float32Arrays of the same length at the output rate
  process(exhaust, direct) {
    const p = this.p, fast = this.fast, cylinders = this.cylinders, n = cylinders.length;
    const open = 240; // crank degrees the exhaust valve is open
    const tau = 0.0011 * (p.pulse / 150); // blow-down time in seconds
    const drain = 1 / (tau * fast);
    // runner lengths in samples, and their loudness
    const runners = cylinders.map((c) => {
      let metres = 0.55 + 0.16 * p.growl * c.length;
      if (p.lag && c.bank) metres += p.lag * 0.35; // one side's long header (a boxer's rumble)
      metres = Math.max(0.25, metres);
      return [metres / GAS * fast, Math.min(1.6, (0.55 / metres) ** 2)];
    });
    const guideLength = [0, 1].map((b) => (p.pipe[b] ?? p.pipe[0]) / GAS * fast);
    const twoPipes = p.pipe.length > 1;
    const reflect = 0.3 + 0.55 * p.resonance;
    const norm = 0.9 / Math.sqrt(n / 4);

    for (let s = 0; s < exhaust.length; s++) {
      let outExhaust = 0, outDirect = 0;
      for (let half = 0; half < 2; half++) {
        this.rpm += (p.rpm - this.rpm) * 0.001;
        const before = this.throttle;
        this.throttle += (p.throttle - this.throttle) * 0.001;
        const rev = Math.min(1.2, this.rpm / p.redline), load = this.throttle;
        if ((this.count++ & 63) === 0) {
          this.toneFilter.set(500 + 9000 * p.tone * p.tone + 5000 * load * (0.2 + rev) * p.tone, 0.65, fast);
          this.intakeFilter.set(250 + 1900 * rev, 1.3, fast);
          this.runnerFilter.set(110 + 260 * rev, 3.5, fast);
        }
        this.angle = (this.angle + this.rpm * 2 ** (p.transpose / 12) * 6 / fast) % 720;

        const bank = [0, 0];
        let breathing = 0;
        const noise = this.random() * 2 - 1;
        for (let i = 0; i < n; i++) {
          const c = cylinders[i];
          let d = (this.angle - c.angle - c.offset + 1440) % 720;
          if (d < c.last - 360) { // the exhaust valve opens: how much pressure is left in this cylinder
            const idle = 0.23;
            let strength = idle + (1 - idle) * load ** 1.3;
            strength *= 1 + 0.3 * p.growl * c.strength;
            strength *= 1 + p.rough * this.gauss() * (0.45 - 0.33 * load);
            // closed throttle at speed: weak and missed firings, and now and then unburnt fuel lights in the pipe
            if (load < 0.1 && rev > 0.35) {
              if (this.random() < 0.3 * p.rough) strength *= 0.4;
              if (this.random() < p.pops * 0.018) this.pop = 1.5 + 2.5 * this.random();
            }
            c.pressure = Math.max(0.03, strength);
            c.next = true;
            this.tick = Math.max(this.tick, 0.5 + 0.5 * this.random());
          }
          if (c.next && d > 360) { // while the valve is shut, pick the next firing's timing error
            c.offset = this.gauss() * p.rough * (3.5 - 2.5 * load);
            c.next = false;
            d = (this.angle - c.angle - c.offset + 1440) % 720;
          }
          c.last = d;
          let flow = 0;
          if (d < open) {
            const lift = Math.min(1, d / 28) * Math.min(1, (open - d) / 70);
            const escaping = c.pressure * lift;
            c.pressure -= escaping * drain * Math.min(1, this.rpm / 900);
            flow = escaping * (1 + 0.35 * p.rough * noise) * 1.25
              + Math.sin(Math.PI * d / open) * Math.min(1, rev) * (0.1 + 0.28 * load); // the piston pushing
          } else if (d >= 340 && d < 580) {
            breathing += Math.sin(Math.PI * (d - 340) / 240); // intake stroke
          }
          const [samples, gain] = runners[i];
          bank[c.bank] += c.runner.read(samples) * gain;
          c.runner.write(flow);
        }
        if (this.pop > 0.01) { bank[0] += this.pop * (this.random() * 2 - 1); this.pop *= 0.996; }

        let sum = 0;
        if (twoPipes) {
          for (let b = 0; b < 2; b++) {
            sum += this.stage[b].run(this.guides[b].run(bank[b], guideLength[b], reflect, 0.3), p.jitter, p.air, p.sharp);
          }
        } else {
          sum = this.stage[0].run(this.guides[0].run(bank[0] + bank[1], guideLength[0], reflect, 0.3), p.jitter, p.air, p.sharp);
        }
        let y = this.toneFilter.run(sum * norm).low;

        // intake roar: air rushing in time with the intake strokes, plus the runners' own note
        breathing /= Math.sqrt(n);
        let x = this.intakeFilter.run(noise * breathing).band * p.intake * load * (0.2 + rev) * 0.5;
        x += this.runnerFilter.run(breathing - 0.4).band * p.intake * load * 0.07;
        x += this.tickFilter.run(noise * this.tick).band * 0.012 * (0.5 + rev); // valve gear
        this.tick *= 0.992;

        if (p.aspiration === "turbo") {
          const want = load * rev;
          this.spool += (want - this.spool) * (want > this.spool ? 0.00003 : 0.00006);
          this.turbo = (this.turbo + (1400 + 6200 * this.spool) / fast) % 1;
          const t = 2 * Math.PI * this.turbo;
          x += (Math.sin(t) + 0.15 * Math.sin(2.02 * t)) * this.spool ** 2 * p.boost * 0.05;
          x += noise * this.spool ** 2 * p.boost * 0.012;
          y *= 1 - 0.15 * this.spool; // the turbine takes some of the bark away
          if (before - this.throttle > 0.0002 && this.spool > 0.25) this.blow = Math.max(this.blow, this.spool);
          if (this.blow > 0.001) { x += this.blowFilter.run(noise).band * this.blow * p.boost * 0.25; this.blow *= 0.99994; }
        } else if (p.aspiration === "sc") {
          this.charger = (this.charger + this.rpm * 2.1 * 6 / 60 / fast) % 1;
          const t = 2 * Math.PI * this.charger;
          x += (Math.sin(t) + 0.4 * Math.sin(2 * t)) * (0.2 + 0.8 * load) * rev * p.boost * 0.045;
        }

        outExhaust = this.down[1].run(this.down[0].run(y).low).low;
        outDirect = this.downDirect[1].run(this.downDirect[0].run(x).low).low;
      }
      // remove any offset; the level is left alone so that load and revs change the loudness
      const both = [outExhaust * 1.15, outDirect * 2];
      for (let k = 0; k < 2; k++) {
        const y = both[k] - this.dcIn[k] + 0.9975 * this.dcOut[k];
        this.dcIn[k] = both[k]; this.dcOut[k] = y;
      }
      exhaust[s] = this.dcOut[0];
      direct[s] = this.dcOut[1];
    }
  }
}
