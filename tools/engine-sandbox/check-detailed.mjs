import { DetailedSynth } from "./synth2.js";
import { LAYOUTS } from "./engines.js";
import { makeResponse } from "./ir.js";
import { convolve } from "./tune.js";
// Checks the detailed synth for every engine type:  node check-detailed.mjs
const rate = 48000;
let failed = 0;
const power = (x, hz) => { const c = 2 * Math.cos(2 * Math.PI * hz / rate); let a = 0, b = 0; for (let i = 0; i < x.length; i++) { const v = x[i] * (0.5 - 0.5 * Math.cos(2 * Math.PI * i / x.length)) + c * a - b; b = a; a = v; } return a * a + b * b - c * a * b; };
const stats = (x) => ({ peak: x.reduce((m, v) => Math.max(m, Math.abs(v)), 0), rms: Math.sqrt(x.reduce((a, v) => a + v * v, 0) / x.length) });
for (const [name, l] of Object.entries(LAYOUTS)) {
  const run = (rpm, throttle, extra = {}) => {
    const s = new DetailedSynth(rate);
    s.set({ events: l.events, pipe: l.pipe, pulse: l.pulse, lag: l.lag || 0, redline: 7000, rpm, throttle, ...extra }); s.rpm = rpm; s.throttle = throttle;
    const e = new Float32Array(rate * 2), d = new Float32Array(rate * 2);
    const t0 = performance.now(); s.process(e, d); const speed = 2000 / (performance.now() - t0);
    const w = convolve(e, makeResponse("sports", rate, l.pipe[0]));
    return { x: e.map((v, i) => 0.3 * v + 0.7 * w[i] + d[i]).subarray(rate), speed };
  };
  const full = run(3000, 1), idle = run(900, 0), coast = run(3000, 0, { pops: 0 }), top = run(14000, 1);
  const f = stats(full.x), i = stats(idle.x), c = stats(coast.x), t = stats(top.x);
  const firing = l.events.length * 3000 / 120;
  // best of the first three harmonics of the firing note, against the gaps beside it
  const stand = Math.max(...[1, 2, 3].map((h) => 10 * Math.log10(2 * power(full.x, firing * h) / (power(full.x, firing * (h + 0.13)) + power(full.x, firing * (h - 0.13)) + 1e-12))));
  const ok = [f, i, c, t].every((v) => Number.isFinite(v.rms)) && f.rms > 0.03 && f.peak < 1 && t.peak < 1.4 && c.rms < f.rms * 0.5 && stand > 10 && full.speed > 4;
  if (!ok) failed++;
  console.log(`${ok ? "ok  " : "FAIL"} ${name.padEnd(8)} full rms ${f.rms.toFixed(3)} peak ${f.peak.toFixed(2)} | idle ${i.rms.toFixed(3)} | coasting ${(20 * Math.log10(c.rms / f.rms)).toFixed(0)} dB | top peak ${t.peak.toFixed(2)} | firing +${stand.toFixed(0)} dB | ${full.speed.toFixed(0)}x realtime`);
}
console.log(failed ? `${failed} engine types failed` : "all engine types pass");
process.exit(failed ? 1 : 0);
