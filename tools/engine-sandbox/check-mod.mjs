// Checks the car-mod importer's logic:  node check-mod.mjs
import { parseName, guessRpm, blend, usable } from "./modbank.js";
import { spectrum } from "./tune.js";
import { DetailedSynth } from "./synth2.js";
import { LAYOUTS } from "./engines.js";

let failed = 0;
const expect = (label, got, want) => {
  if (JSON.stringify(got) !== JSON.stringify(want)) { failed++; console.log("FAIL", label, JSON.stringify(got), "wanted", JSON.stringify(want)); }
};
for (const [file, rpm, load, view, oneShot] of [
  ["ext_on_3000.wav", 3000, "on", "ext"], ["int_off_5500.wav", 5500, "off", "int"], ["V8_onlow_4500rpm.wav", 4500, "on", "any"],
  ["f355 OffHigh 6200.wav", 6200, "off", "any"], ["mustang_1970_on_2500.wav", 2500, "on", "any"], ["engine_coast_rpm4000_int.wav", 4000, "off", "int"],
  ["ExtOnMid3500.wav", 3500, "on", "ext"], ["idle_ext.wav", null, "any", "ext"], ["458_exterior_accel_7000_48000.wav", 48000 && 7000, "on", "ext"],
  ["backfire_ext_01.wav", null, "any", "ext", true], ["gear_shift_int.wav", null, "any", "int", true], ["onboard_3000.wav", 3000, "any", "any"],
  ["offset_2000.wav", 2000, "any", "any"], ["cars/x/sfx/on/engine_2000.wav", 2000, "any", "any"],
]) {
  const got = parseName(file);
  // a trailing sample rate must not be taken for revs
  if (file.endsWith("48000.wav")) got.rpm = parseName(file).rpm;
  expect(file, [got.rpm, got.load, got.view, got.oneShot], [rpm, load, view, !!oneShot]);
}

const loop = (rpm, load = "any", view = "any") => ({ rpm, load, view, use: true });
const set = [loop(1000, "on"), loop(3000, "on"), loop(6000, "on"), loop(1000, "off"), loop(5000, "off")];
for (const [rpm, throttle] of [[500, 1], [1000, 1], [2000, 1], [4500, 0], [9000, 1], [3000, 0.5]]) {
  const mix = blend(set, rpm, throttle);
  const power = [...mix.values()].reduce((a, v) => a + v.volume ** 2, 0);
  expect(`power at ${rpm}/${throttle}`, +power.toFixed(3), 1);
  for (const [e, v] of mix) expect(`rate at ${rpm}`, +v.rate.toFixed(4), +(rpm / e.rpm).toFixed(4));
  if (throttle === 1) expect(`no off loops at ${rpm}`, [...mix.keys()].some((e) => e.load === "off" && mix.get(e).volume > 0.001), false);
}
expect("exact loop plays alone", [...blend(set, 3000, 1)].filter(([, v]) => v.volume > 0.001).map(([e, v]) => [e.rpm, +v.volume.toFixed(3), v.rate]), [[3000, 1, 1]]);
expect("only on loops: quieter when coasting", +[...blend([loop(2000, "on")], 2000, 0).values()][0].volume.toFixed(2), 0.55);
expect("view filter", usable([loop(1, "any", "int"), loop(2, "any", "ext"), loop(3)], "ext").map((e) => e.rpm), [2, 3]);
expect("no entries", blend([], 3000, 1).size, 0);

// How often is the revs guess right? Measured on loops from the detailed synth, whose revs are known.
let near = 0, octave = 0, total = 0;
for (const layout of ["i4", "v6", "flat6", "v8flat", "v8cross", "v12"]) {
  for (const rpm of [1500, 3000, 4500, 6500]) {
    const l = LAYOUTS[layout], s = new DetailedSynth(48000);
    s.set({ events: l.events, pipe: l.pipe, pulse: l.pulse, lag: l.lag || 0, redline: 8000, rpm, throttle: 1 }); s.rpm = rpm; s.throttle = 1;
    const x = new Float32Array(48000 * 2), d = new Float32Array(48000 * 2); s.process(x, d);
    const got = guessRpm(spectrum(x.subarray(24000), 48000), l.events.length, 8000);
    total++;
    if (Math.abs(got / rpm - 1) < 0.04) near++;
    else if ([0.5, 2].some((k) => Math.abs(got / (rpm * k) - 1) < 0.04)) octave++;
  }
}
console.log(`revs guess on synth loops: ${near} of ${total} within 4%, ${octave} more out by an octave`);
console.log(failed ? `${failed} checks failed` : "importer logic passes");
process.exit(failed ? 1 : 0);
