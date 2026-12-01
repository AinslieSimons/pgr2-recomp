// Tunes every car against its loops, through the running server, and measures the result from a
// fresh render with the filters applied (not the prediction).
import { tune, tuningAt, estimatePitch, spectrum, gameBands, renderSynth, cascade, BANDS, ANCHORS, EQ_Q } from "./tune.js";
import { LAYOUTS, CARS } from "./engines.js";
import { makeResponse } from "./ir.js";
const base = "http://127.0.0.1:8765", rate = 48000;
const wave = new Map();
const load = async (bank, i) => {
  const key = bank + i;
  if (!wave.has(key)) { const b = Buffer.from(await (await fetch(`${base}/api/wave?bank=${bank}&wave=${i}`)).arrayBuffer()); const x = new Float32Array((b.length - 44) / 2); for (let k = 0; k < x.length; k++) x[k] = b.readInt16LE(44 + 2 * k) / 32768; wave.set(key, spectrum(x, b.readUInt32LE(24))); }
  return wave.get(key);
};
const names = process.argv.length > 2 ? process.argv.slice(2) : await (await fetch(`${base}/api/cars`)).json();
const rows = [];
for (const name of names) {
  const car = await (await fetch(`${base}/api/car?name=${name}`)).json();
  if (!car.slots.length) continue;
  for (const s of car.slots) s.spectrum = await load(s.bank, s.wave);
  const [, layout, redline, aspiration] = CARS[name]; const l = LAYOUTS[layout];
  const params = { events: l.events, pipe: l.pipe, pulse: l.pulse, lag: l.lag || 0, redline, aspiration };
  const pitch = estimatePitch(car.slots, l.events.length * redline / 120);
  params.transpose = process.env.PITCH ? Math.round(pitch.semitones * 2) / 2 : 0; // the page leaves pitch alone by default
  const response = makeResponse(aspiration === "na" ? "sports" : "road", rate, l.pipe[0]);
  const t0 = performance.now(); const points = tune(rate, car.slots, params, response, 0.7); const ms = performance.now() - t0;
  const mean = (k) => points.reduce((a, p) => a + p[k], 0) / points.length;
  // measured: render again and apply the filter chain's response to its spectrum
  let measured = 0, levels = [], bad = 0;
  for (const p of points) {
    const x = renderSynth(rate, params, response, 0.7, p.rev);
    const { power, hz } = spectrum(x, rate), game = gameBands(car.slots, p.rev);
    const made = BANDS.map(() => 0);
    for (let k = 1; k < power.length; k++) { const f = k * hz; const i = Math.round(Math.log(f / BANDS[0]) / Math.log(BANDS[1] / BANDS[0])); if (i >= 0 && i < BANDS.length) made[i] += power[k] * 10 ** (cascade(p.gains, f, rate) / 10); }
    const db = (v) => 10 * Math.log10(v + 1e-20), top = Math.max(...game);
    const w = Array.from(game, (g) => Math.max(0, Math.min(1, (db(g / top) + 45) / 20))), d = Array.from(game, (g, i) => db(g) - db(made[i]));
    const tw = w.reduce((a, b) => a + b, 0), m = d.reduce((a, v, i) => a + v * w[i], 0) / tw;
    measured += Math.sqrt(d.reduce((a, v, i) => a + w[i] * (v - m) ** 2, 0) / tw) / points.length;
    const gsum = game.reduce((a, b) => a + b, 0), ssum = made.reduce((a, b) => a + b, 0);
    levels.push(db(gsum) - db(ssum) - p.level);
    if (!p.gains.every(Number.isFinite) || !Number.isFinite(p.level)) bad++;
  }
  rows.push({ name, points: points.length, before: mean("before"), after: mean("after"), measured, levelError: Math.max(...levels.map(Math.abs)), semis: params.transpose, ms, bad });
}
const avg = (k) => rows.reduce((a, r) => a + r[k], 0) / rows.length;
console.log(`cars ${rows.length}; tone difference dB: before ${avg("before").toFixed(1)}, predicted after ${avg("after").toFixed(1)}, measured after ${avg("measured").toFixed(1)}; worst level error dB (mean of cars) ${avg("levelError").toFixed(1)}; ${avg("ms").toFixed(0)} ms per car`);
console.log("not better:", rows.filter((r) => r.measured >= r.before).map((r) => r.name), "non-finite:", rows.filter((r) => r.bad).length, "points<5:", rows.filter((r) => r.points < 5).map((r) => r.name));
console.log("pitch estimate at the search edge (|semitones| >= 4.5):", rows.filter((r) => Math.abs(r.semis) >= 4.5).length);
console.log(rows.filter((r) => ["F355", "Enzo", "WRX", "Viper", "RX7", "S2000"].includes(r.name)).map((r) => `${r.name}: ${r.before.toFixed(1)} -> ${r.measured.toFixed(1)} dB, level err ${r.levelError.toFixed(1)}, pitch ${r.semis}`).join("\n"));
