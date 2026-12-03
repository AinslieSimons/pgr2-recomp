// Checks the mix read from each listed mod bank, through the running server:  node check-bank.mjs
import { bankMix, trackDb } from "./modbank.js";
const base = "http://127.0.0.1:8765";
const names = await (await fetch(`${base}/api/mods`)).json();
if (!names.length) console.log("no mod banks listed: nothing to check");
let failed = 0;
for (let n = 0; n < names.length; n++) {
  const mix = await (await fetch(`${base}/api/mod?bank=${n}`)).json();
  for (const [view, tracks] of Object.entries(mix.views)) {
    const gaps = [], odd = [];
    for (const t of tracks.filter((t) => t.loops.length >= 8)) { // the layers meant to cover the rev range
      const span = [Math.max(1000, Math.min(...t.loops.map((l) => l.start))), Math.max(...t.loops.map((l) => l.end)) - 50];
      const full = []; // a layer may fade in from silence at the bottom: judge it from where it is first complete
      for (let rpm = span[0]; rpm <= span[1]; rpm += 25) full.push([rpm, [...bankMix([{ ...t, volume: {} }], rpm, 1)].reduce((a, [, v]) => a + v.fade ** 2, 0)]);
      span[0] = full.find(([, power]) => power > 0.97)?.[0] ?? span[0];
      let low = Infinity, high = 0, rates = [Infinity, 0];
      for (let rpm = span[0]; rpm <= Math.min(span[1], 9200); rpm += 25) {
        const playing = [...bankMix([{ ...t, volume: {} }], rpm, 1)].map(([, v]) => v);
        const power = playing.reduce((a, v) => a + v.fade ** 2, 0);
        low = Math.min(low, power); high = Math.max(high, power);
        for (const v of playing) if (v.fade > 0.7) rates = [Math.min(rates[0], v.rate), Math.max(rates[1], v.rate)];
      }
      console.log(`${view} ${t.label.padEnd(22)} ${Math.round(span[0])}-${Math.round(span[1])} rpm: fade power ${low.toFixed(2)}..${high.toFixed(2)}, pitch x${rates[0].toFixed(2)}..${rates[1].toFixed(2)} | dB at 5000 rpm off/on gas ${trackDb(t, 5000, 0).toFixed(0)}/${trackDb(t, 5000, 1).toFixed(0)}`);
      if (low < 0.25) gaps.push(t.label);
      if (rates[0] < 0.45 || rates[1] > 2.2) odd.push(t.label);
    }
    if (gaps.length || odd.length) { failed++; console.log("FAIL", view, "holes:", gaps, "extreme pitch:", odd); }
  }
}
console.log(failed ? `${failed} views failed` : "bank mixes pass");
process.exit(failed ? 1 : 0);
