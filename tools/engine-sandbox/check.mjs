// Renders every engine type with the synth outside the browser and checks the output:
//     node check.mjs [folder to write WAVs into]
import fs from "node:fs";
import { EngineSynth } from "./synth.js";
import { LAYOUTS, CARS } from "./engines.js";

const rate = 48000, out = process.argv[2];
// strength of one frequency (Goertzel)
const power = (x, hz) => {
  const c = 2 * Math.cos(2 * Math.PI * hz / rate); let a = 0, b = 0;
  for (let i = 0; i < x.length; i++) { const v = x[i] * (0.5 - 0.5 * Math.cos(2 * Math.PI * i / x.length)) + c * a - b; b = a; a = v; }
  return a * a + b * b - c * a * b;
};
let failed = 0;
for (const [name, layout] of Object.entries(LAYOUTS)) {
  for (const aspiration of ["na", "turbo", "sc"]) {
    const synth = new EngineSynth(rate);
    synth.set({ events: layout.events, pipe: layout.pipe, pulse: layout.pulse, lag: layout.lag || 0, aspiration, redline: 7000, rpm: 3000, throttle: 0.8 });
    synth.rpm = 3000;
    const x = synth.process(new Float32Array(rate * 2)).subarray(rate);
    const peak = x.reduce((m, v) => Math.max(m, Math.abs(v)), 0), level = Math.sqrt(x.reduce((a, v) => a + v * v, 0) / x.length);
    // firing frequency against the notes between its harmonics
    const firing = layout.events.length * 3000 / 120;
    const ratio = 10 * Math.log10(power(x, firing) / (power(x, firing * 1.13) + power(x, firing * 0.87) + 1e-12) * 2);
    const ok = Number.isFinite(level) && peak <= 0.601 && level > 0.03 && ratio > 6;
    if (!ok) failed++;
    if (aspiration === "na" || !ok) console.log(`${ok ? "ok  " : "FAIL"} ${name.padEnd(8)} ${aspiration.padEnd(5)} rms ${level.toFixed(3)} peak ${peak.toFixed(2)} firing ${firing} Hz stands out by ${ratio.toFixed(0)} dB`);
    if (out && aspiration === "na") {
      const s = new EngineSynth(rate); s.set({ events: layout.events, pipe: layout.pipe, pulse: layout.pulse, lag: layout.lag || 0, redline: 7000 });
      const all = new Float32Array(rate * 8);
      for (let i = 0; i < all.length; i += 480) { const t = i / rate; s.set({ rpm: t < 1 ? 900 : t < 6 ? 900 + 6000 * (t - 1) / 5 : 6900 - 6000 * (t - 6) / 2, throttle: t >= 1 && t < 6 ? 1 : 0 }); s.process(all.subarray(i, i + 480)); }
      const pcm = Buffer.alloc(all.length * 2); all.forEach((v, i) => pcm.writeInt16LE(Math.round(v * 32767), i * 2));
      const head = Buffer.alloc(44); head.write("RIFF"); head.writeUInt32LE(36 + pcm.length, 4); head.write("WAVEfmt ", 8); head.writeUInt32LE(16, 16); head.writeUInt16LE(1, 20); head.writeUInt16LE(1, 22); head.writeUInt32LE(rate, 24); head.writeUInt32LE(rate * 2, 28); head.writeUInt16LE(2, 32); head.writeUInt16LE(16, 34); head.write("data", 36); head.writeUInt32LE(pcm.length, 40);
      fs.writeFileSync(`${out}/${name}.wav`, Buffer.concat([head, pcm]));
    }
  }
}
for (const [name, [, layout]] of Object.entries(CARS)) if (!LAYOUTS[layout]) { console.log("FAIL unknown layout for", name); failed++; }
console.log(failed ? `${failed} checks failed` : "all engine types pass");
process.exit(failed ? 1 : 0);
