// Checks that the game's C++ synth (src/game/engine_synth_core.h) makes the same samples as the sandbox's:
//     node tools/engine-sandbox/parity.mjs      (needs a C++ compiler; works in a temporary folder)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { DetailedSynth } from "./synth2.js";
import { LAYOUTS, CARS } from "./engines.js";
import { makeResponse } from "./ir.js";
import { convolve } from "./tune.js";

const here = path.dirname(fileURLToPath(import.meta.url));
const work = fs.mkdtempSync(path.join(os.tmpdir(), "engine-parity-"));
const tool = path.join(work, "render");
execFileSync(process.env.CXX ?? "c++", ["-std=c++20", "-O2", "-ffp-contract=off", "-o", tool, path.join(here, "../engine-synth/render.cpp")], { stdio: "inherit" });

const RESPONSES = ["sports", "road", "open", "none"], ASPIRATIONS = ["na", "turbo", "sc"];
const steps = [[0, 900, 0], [0.3, 3000, 1], [1.2, 6500, 1], [2, 5500, 0], [2.6, 2000, 0.5]];
const seconds = 3;
let failed = 0, n = 0;
for (const [name, l] of Object.entries(LAYOUTS)) {
  const aspiration = ASPIRATIONS[n % 3], response = RESPONSES[n % 3];
  n++;
  const spec = path.join(work, "spec.txt"), out = path.join(work, "out.f32");
  fs.writeFileSync(spec, [l.events.length, ...l.events.map((e) => e.join(" ")), l.pipe.length, l.pipe.join(" "),
    l.pulse, l.lag || 0, ASPIRATIONS.indexOf(aspiration), 7500, RESPONSES.indexOf(response), ...steps.map((s) => s.join(" "))].join("\n"));
  execFileSync(tool, [spec, String(seconds), out]);
  const raw = fs.readFileSync(out), c = new Float32Array(raw.buffer, raw.byteOffset, raw.length / 4);
  const js = new DetailedSynth(48000);
  js.set({ events: l.events, pipe: l.pipe, pulse: l.pulse, lag: l.lag || 0, aspiration, redline: 7500 });
  const frames = c.length / 3, e = new Float32Array(frames), d = new Float32Array(frames);
  let next = 0;
  for (let at = 0; at < frames; at += 128) {
    while (next < steps.length && steps[next][0] * 48000 <= at) js.set({ rpm: steps[next][1], throttle: steps[next++][2] });
    js.process(e.subarray(at, at + 128), d.subarray(at, at + 128));
  }
  const wet = convolve(e, makeResponse(response, 48000, l.pipe[0]));
  const compare = (a, channel) => {
    let error = 0, level = 0;
    for (let i = 0; i < frames; i++) { error += (a[i] - c[3 * i + channel]) ** 2; level += a[i] ** 2; }
    return 10 * Math.log10((level + 1e-20) / (error + 1e-20));
  };
  const match = [compare(e, 0), compare(d, 1), compare(wet, 2)];
  const ok = match.every((db) => db > 60);
  if (!ok) failed++;
  console.log(`${ok ? "ok  " : "FAIL"} ${name.padEnd(8)} ${aspiration.padEnd(5)} ${response.padEnd(6)} difference below the signal: exhaust ${match[0].toFixed(0)} dB, direct ${match[1].toFixed(0)} dB, with echo ${match[2].toFixed(0)} dB`);
}
try { console.log(execFileSync(tool, ["--doppler"]).toString().trim()); } catch (e) { console.log(e.stdout.toString().trim()); failed++; }
console.log(execFileSync(tool, ["--bench"]).toString().trim());
fs.rmSync(work, { recursive: true, force: true });
console.log(failed ? `${failed} engine types differ` : "the C++ synth matches the sandbox's");
process.exit(failed ? 1 : 0);
