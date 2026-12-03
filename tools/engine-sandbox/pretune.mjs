// Tunes the detailed synth for every car on the disc and writes the table the game builds in
// (src/game/engine_synth_cars.inc). Needs the server running:  node pretune.mjs
// The table holds each car's engine type and, at five rev points, 16 equaliser gains and a level: numbers this tool
// works out by comparing the synth with the car's own loops. It holds no audio.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { tune, spectrum, ANCHORS, BANDS } from "./tune.js";
import { LAYOUTS, CARS, ASPIRATION } from "./engines.js";
import { makeResponse } from "./ir.js";

const base = "http://127.0.0.1:8765", rate = 48000, WET = 0.7;
const here = path.dirname(fileURLToPath(import.meta.url));
const waves = new Map();
async function load(bank, i) {
  const key = `${bank}/${i}`;
  if (!waves.has(key)) {
    const b = Buffer.from(await (await fetch(`${base}/api/wave?bank=${bank}&wave=${i}`)).arrayBuffer());
    const x = new Float32Array((b.length - 44) / 2);
    for (let k = 0; k < x.length; k++) x[k] = b.readInt16LE(44 + 2 * k) / 32768;
    waves.set(key, spectrum(x, b.readUInt32LE(24)));
  }
  return waves.get(key);
}
// cars whose definitions have no loop records this reads: tuned as the closest car's
const SAME_AS = { F360: "F360M", "966Turbo": "996Turbo" };

const names = await (await fetch(`${base}/api/cars`)).json();
const rows = new Map(), skipped = [];
for (const name of names) {
  const car = await (await fetch(`${base}/api/car?name=${name}`)).json();
  if (!car.slots.length) { if (!SAME_AS[name]) skipped.push(name); continue; }
  for (const s of car.slots) s.spectrum = await load(s.bank, s.wave);
  const [, layout, redline, aspiration] = CARS[name], l = LAYOUTS[layout];
  const response = aspiration === "na" ? "sports" : "road";
  const params = { events: l.events, pipe: l.pipe, pulse: l.pulse, lag: l.lag || 0, redline, aspiration };
  const points = tune(rate, car.slots, params, makeResponse(response, rate, l.pipe[0]), WET);
  if (!points.length) { skipped.push(name); continue; }
  rows.set(name, { layout, redline, aspiration, response, points });
}
for (const [name, like] of Object.entries(SAME_AS)) if (rows.has(like)) rows.set(name, rows.get(like));

const f = (x) => { const s = Number(x.toFixed(3)).toString(); return (s.includes(".") ? s : `${s}.0`) + "f"; };
const list = (a) => `{${a.join(", ")}}`;
const layouts = Object.keys(LAYOUTS);
let out = `// Written by tools/engine-sandbox/pretune.mjs: do not edit. Each car's engine type (a guess from general knowledge,
// tools/engine-sandbox/engines.js) and the synth's tuning to the car's own loops: at ${ANCHORS.length} rev points (rpm / 10,000),
// ${BANDS.length} equaliser gains (dB) and a level (dB). Numbers about the sound's balance; no audio.
// clang-format off
inline constexpr Layout kLayouts[] = {
`;
for (const key of layouts) {
  const l = LAYOUTS[key], pad = (a, n) => [...a, ...Array(n - a.length).fill(0)];
  out += `    {${l.events.length}, ${list(pad(l.events.map((e) => Number(e[0].toFixed(6))), 12))}, ${list(pad(l.events.map((e) => e[1]), 12))}, ${l.pipe.length}, ${list(pad(l.pipe, 2))}, ${l.pulse}, ${l.lag || 0}},  // ${key}\n`;
}
out += `};\ninline constexpr CarTuning kCars[] = {\n`;
for (const [name, r] of [...rows].sort((a, b) => a[0].toLowerCase().localeCompare(b[0].toLowerCase()))) {
  const p = r.points, pad = (get, fill) => Array.from({ length: ANCHORS.length }, (_, i) => (p[i] ? get(p[i]) : fill));
  out += `    {"${name.toLowerCase()}", ${layouts.indexOf(r.layout)}, ${r.redline}, Aspiration::${r.aspiration}, Response::${r.response},\n     {${p.length}, ${list(pad((q) => f(q.rev), "0.0f"))}, ${list(pad((q) => f(q.level), "0.0f"))},\n      ${list(pad((q) => list(q.gains.map(f)), "{}"))}}},\n`;
}
out += `};\n// clang-format on\n`;
fs.writeFileSync(path.join(here, "../../src/game/engine_synth_cars.inc"), out);
const mean = (k) => [...rows.values()].reduce((a, r) => a + r.points.reduce((s, p) => s + p[k], 0) / r.points.length, 0) / rows.size;
console.log(`${rows.size} cars tuned (mean tone difference ${mean("before").toFixed(1)} dB before, ${mean("after").toFixed(1)} dB predicted after); not tuned: ${skipped.join(", ") || "none"}`);
