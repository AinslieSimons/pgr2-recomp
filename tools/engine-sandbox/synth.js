// A small procedural engine synth: no samples. Each cylinder makes a pressure pulse at its
// firing angle; the pulses go through one exhaust pipe per bank (a delay line with a damped,
// inverting reflection) and a muffler (a low pass plus a few resonances). Intake noise,
// turbo / supercharger whine and overrun pops are added on top. This is not a physics
// simulation, only enough to judge how synthetic engines might sound next to the game's loops.

export const DEFAULTS = {
  events: [[0, 0], [180, 0], [360, 0], [540, 0]], pipe: [3.0], pulse: 170, lag: 0,
  aspiration: "na",
  rpm: 900, throttle: 0, redline: 7000,
  tone: 0.5,      // muffler brightness
  resonance: 0.5, // how much the pipes ring
  rough: 0.35,    // cycle-to-cycle variation
  intake: 0.4,
  growl: 0.5,     // unevenness between cylinders (adds low "half order" notes)
  pops: 0.4,
  boost: 0.5,     // turbo / supercharger whine level
  transpose: 0,   // semitones, to line the pitch up with the game's loops
};

// Topology-preserving state-variable filter.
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

class Pipe {
  constructor(rate) { this.rate = rate; this.buffer = new Float32Array(4096); this.at = 0; this.lp = 0; }
  // metres of pipe: a round trip at about 520 m/s (hot exhaust gas).
  run(x, metres, feedback) {
    const delay = Math.min(4000, Math.max(2, (2 * metres / 520) * this.rate));
    const read = (this.at - delay + 4096) % 4096, i = Math.floor(read), f = read - i;
    const old = this.buffer[i] * (1 - f) + this.buffer[(i + 1) % 4096] * f;
    this.lp += 0.45 * (old - this.lp);
    const y = x - feedback * this.lp;
    this.buffer[this.at] = y; this.at = (this.at + 1) % 4096;
    return y;
  }
}

export class EngineSynth {
  constructor(rate, seed = 1) {
    this.rate = rate; this.seed = seed;
    this.p = { ...DEFAULTS };
    this.rpm = 900; this.throttle = 0; this.angle = 0;
    this.pipes = [new Pipe(rate), new Pipe(rate)];
    this.late = [new Float32Array(2048), new Float32Array(2048)]; this.lateAt = 0;
    this.muffler = new SVF(); this.body = [new SVF(), new SVF(), new SVF()];
    this.intakeFilter = new SVF(); this.popFilter = new SVF(); this.blowFilter = new SVF();
    this.body[0].set(110, 2.5, rate); this.body[1].set(320, 2.0, rate); this.body[2].set(1100, 1.6, rate);
    this.popFilter.set(900, 0.8, rate); this.blowFilter.set(2600, 0.9, rate);
    this.dcIn = 0; this.dcOut = 0; this.spool = 0; this.turbo = 0; this.charger = 0; this.blow = 0;
    this.pop = 0; this.count = 0; this.level = 0.2;
    this.reset();
  }
  random() { // xorshift, so renders repeat
    let s = this.seed | 0; s ^= s << 13; s ^= s >>> 17; s ^= s << 5; this.seed = s;
    return (s >>> 0) / 4294967296;
  }
  reset() {
    const n = this.p.events.length;
    // fixed per-cylinder strength, then a new random part every firing
    this.fixed = Array.from({ length: n }, () => this.random() * 2 - 1);
    this.amp = new Float32Array(n).fill(1);
    this.last = new Float32Array(n).fill(720);
  }
  set(params) {
    const events = params.events && JSON.stringify(params.events) !== JSON.stringify(this.p.events);
    Object.assign(this.p, params);
    if (events) this.reset();
  }
  process(out) {
    const p = this.p, rate = this.rate, n = p.events.length;
    for (let s = 0; s < out.length; s++) {
      this.rpm += (p.rpm - this.rpm) * 0.002;
      const before = this.throttle;
      this.throttle += (p.throttle - this.throttle) * 0.002;
      const rev = Math.min(1.2, this.rpm / p.redline), load = this.throttle;
      if ((this.count++ & 31) === 0) {
        this.muffler.set(250 + 5200 * p.tone * p.tone + 2600 * load * (0.3 + rev) * (0.4 + p.tone), 0.7, rate);
        this.intakeFilter.set(300 + 2200 * rev, 1.1, rate);
      }
      const speed = this.rpm * Math.pow(2, p.transpose / 12) * 6 / rate; // crank degrees per sample
      this.angle = (this.angle + speed) % 720;

      let bank0 = 0, bank1 = 0, breathing = 0;
      for (let i = 0; i < n; i++) {
        let d = this.angle - p.events[i][0]; if (d < 0) d += 720;
        if (d < this.last[i]) { // this cylinder just fired
          this.amp[i] = Math.max(0.1, 1 + p.growl * 0.45 * this.fixed[i] + p.rough * (this.random() - 0.5) * (1.2 - 0.7 * load));
          if (load < 0.08 && rev > 0.45 && this.random() < p.pops * 0.02) this.pop = 0.6 + this.random();
        }
        this.last[i] = d;
        if (d < p.pulse) {
          const u = d / p.pulse;
          // sharp opening, longer tail, with a little suction after it
          const shape = u < 0.12 ? u / 0.12 : Math.exp(-5.5 * (u - 0.12)) * (1 - u) - 0.18 * Math.sin(Math.PI * u) * u;
          const gas = shape * this.amp[i] * (1 + (this.random() - 0.5) * p.rough * 0.9);
          if (p.events[i][1]) bank1 += gas; else bank0 += gas;
          breathing += Math.sin(Math.PI * u);
        }
      }
      const drive = 0.22 + 0.78 * load;
      bank0 *= drive; bank1 *= drive;
      const feedback = 0.25 + 0.5 * p.resonance;
      let exhaust = this.pipes[0].run(bank0, p.pipe[0], feedback);
      if (p.pipe.length > 1) {
        // the second bank's longer way to the collector
        this.late[0][this.lateAt] = this.pipes[1].run(bank1, p.pipe[1], feedback);
        const lag = Math.min(2047, Math.round((p.lag || 0) * 0.001 * rate));
        exhaust += this.late[0][(this.lateAt - lag + 2048) % 2048];
        this.lateAt = (this.lateAt + 1) % 2048;
      }
      let y = this.muffler.run(exhaust).low * 0.8;
      y += this.body[0].run(exhaust).band * 0.35 + this.body[1].run(exhaust).band * 0.3;
      y += this.body[2].run(exhaust).band * 0.25 * (0.3 + p.tone);

      const noise = this.random() * 2 - 1;
      y += this.intakeFilter.run(noise * breathing).band * p.intake * load * (0.15 + rev) * 0.5;
      y += noise * 0.006 * (0.3 + rev); // valve train and other mechanical hiss

      if (this.pop > 0.001) { y += this.popFilter.run(noise).band * this.pop * 1.6; this.pop *= 0.9975; }

      if (p.aspiration === "turbo") {
        this.spool += (load * rev - this.spool) * (load * rev > this.spool ? 0.00006 : 0.00012);
        this.turbo = (this.turbo + (1400 + 6200 * this.spool) / rate) % 1;
        y += Math.sin(2 * Math.PI * this.turbo) * this.spool * this.spool * p.boost * 0.16;
        // lifting off with the turbo spinning: blow-off hiss
        if (before - this.throttle > 0.0004 && this.spool > 0.25) this.blow = Math.max(this.blow, this.spool);
        if (this.blow > 0.001) { y += this.blowFilter.run(noise).band * this.blow * p.boost * 0.7; this.blow *= 0.99988; }
      } else if (p.aspiration === "sc") {
        this.charger = (this.charger + this.rpm * 2.1 * 6 / 60 / rate) % 1;
        const t = 2 * Math.PI * this.charger;
        y += (Math.sin(t) + 0.4 * Math.sin(2 * t)) * (0.2 + 0.8 * load) * rev * p.boost * 0.12;
      }

      // remove DC, then keep the level steady across engine types before a soft limit
      const dc = y - this.dcIn + 0.9975 * this.dcOut; this.dcIn = y; this.dcOut = dc;
      this.level += (dc * dc - this.level) * 0.00008;
      const gain = (0.17 + 0.09 * load) / Math.max(0.05, Math.sqrt(this.level));
      out[s] = Math.tanh(dc * gain * 1.6) * 0.6;
    }
    return out;
  }
}
