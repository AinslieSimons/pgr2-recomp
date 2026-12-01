import { LAYOUTS, ASPIRATION, CARS } from "./engines.js";
import { DEFAULTS } from "./synth.js";

const $ = (id) => document.getElementById(id);
const silent = new URLSearchParams(location.search).has("mute"); // for automated tests
const SLIDERS = [
  ["redline", "Redline", 4000, 14000, 100], ["tone", "Brightness", 0, 1, 0.01], ["resonance", "Pipe ring", 0, 1, 0.01],
  ["growl", "Unevenness", 0, 1, 0.01], ["rough", "Roughness", 0, 1, 0.01], ["intake", "Intake noise", 0, 1, 0.01],
  ["pops", "Overrun pops", 0, 1, 0.01], ["boost", "Whine level", 0, 1, 0.01], ["transpose", "Pitch (semitones)", -24, 24, 0.5],
];
const GEARS = [3.2, 2.2, 1.65, 1.32, 1.1, 0.94];

const state = {
  car: null, slots: [], source: "game", synth: {}, rev: 0.13, throttle: 0, gear: 0, speed: 0,
  auto: null, sweep: null, keys: new Set(), matched: 1,
};
let audio = null;

const interpolate = (points, x) => {
  if (x <= points[0][0]) return points[0][1];
  for (let i = 1; i < points.length; i++) {
    const [x1, y1] = points[i];
    if (x <= x1) {
      const [x0, y0] = points[i - 1];
      return x1 === x0 ? y1 : y0 + (y1 - y0) * (x - x0) / (x1 - x0);
    }
  }
  return points[points.length - 1][1];
};
// The pitch curve carries on past its two points, as a straight line (never below a tenth).
const pitchAt = ([[x0, y0], [x1, y1]], x) => Math.max(0.1, y0 + (y1 - y0) * (x - x0) / (x1 - x0));

async function startAudio() {
  if (audio) return audio.context.resume();
  const context = new AudioContext();
  await context.audioWorklet.addModule("worklet.js");
  const node = (gain = 1) => new GainNode(context, { gain });
  const game = node(0.35), gameOut = node(), synthTrim = node(), synthOut = node(0);
  const mix = node(), shaper = new WaveShaperNode(context, { oversample: "4x" });
  const analyser = new AnalyserNode(context, { fftSize: 8192, smoothingTimeConstant: 0.6 });
  const meters = [new AnalyserNode(context, { fftSize: 4096 }), new AnalyserNode(context, { fftSize: 4096 })];
  const master = node(silent ? 0 : 0.5);
  const engine = new AudioWorkletNode(context, "engine-synth", { numberOfInputs: 0, outputChannelCount: [1] });
  game.connect(meters[0]); game.connect(gameOut).connect(mix);
  engine.connect(synthTrim); synthTrim.connect(meters[1]); synthTrim.connect(synthOut).connect(mix);
  mix.connect(shaper).connect(analyser).connect(master).connect(context.destination);
  audio = { context, game, gameOut, synthTrim, synthOut, shaper, analyser, meters, master, engine, voices: [] };
  setClip(); setSource(state.source); sendSynth();
  await buildVoices();
  $("start").textContent = "Sound on";
  $("start").classList.add("on");
}

function makeVoice(slot) {
  const gain = new GainNode(audio.context, { gain: 0 });
  const source = new AudioBufferSourceNode(audio.context, { buffer: slot.buffer, loop: true });
  source.connect(gain).connect(audio.game);
  source.start(0, Math.random() * slot.buffer.duration);
  return { source, gain };
}

async function buildVoices() {
  if (!audio) return;
  const car = state.car, slots = state.slots;
  await Promise.all(slots.map(async (slot) => {
    if (slot.original) return;
    const response = await fetch(`api/wave?bank=${encodeURIComponent(slot.bank)}&wave=${slot.wave}`);
    if (!response.ok) throw new Error(await response.text());
    slot.original = await audio.context.decodeAudioData(await response.arrayBuffer());
    slot.buffer ??= slot.original;
  }));
  if (car !== state.car) return; // another car was picked while loading
  audio.voices.forEach((v) => v.source.stop());
  audio.voices = slots.map(makeVoice);
}

function replaceBuffer(index, buffer) {
  state.slots[index].buffer = buffer;
  if (!audio?.voices[index]) return;
  audio.voices[index].source.stop();
  audio.voices[index] = makeVoice(state.slots[index]);
}

function setClip() {
  const drive = +$("clip").value;
  if (!audio) return;
  if (drive <= 1) { audio.shaper.curve = null; return; }
  const curve = new Float32Array(4097);
  for (let i = 0; i < curve.length; i++) {
    const x = i / 2048 - 1;
    curve[i] = Math.max(-0.5, Math.min(0.5, x * drive)) / Math.sqrt(drive);
  }
  audio.shaper.curve = curve;
}

function setSource(source) {
  state.source = source;
  document.querySelectorAll("[data-source]").forEach((b) => b.classList.toggle("on", b.dataset.source === source));
  if (!audio) return;
  const t = audio.context.currentTime;
  audio.gameOut.gain.setTargetAtTime(source === "synth" ? 0 : 1, t, 0.02);
  audio.synthOut.gain.setTargetAtTime(source === "game" ? 0 : 1, t, 0.02);
}

function sendSynth() {
  if (!audio) return;
  const layout = LAYOUTS[$("layout").value];
  audio.engine.port.postMessage({
    ...state.synth, events: layout.events, pipe: layout.pipe, pulse: layout.pulse, lag: layout.lag || 0,
    aspiration: $("aspiration").value, rpm: state.rev * state.synth.redline, throttle: state.throttle,
  });
}

function carPreset() {
  const [, layout, redline, aspiration] = CARS[state.car] ?? [state.car, "i4", 7000, "na"];
  $("layout").value = layout; $("aspiration").value = aspiration;
  state.synth = Object.fromEntries(SLIDERS.map(([key]) => [key, DEFAULTS[key]]));
  state.synth.redline = redline;
  for (const [key] of SLIDERS) showSlider($(`s_${key}`), state.synth[key]);
  sendSynth();
}

function showSlider(input, value) {
  if (value !== undefined) input.value = value;
  const out = input.parentElement.querySelector("output");
  if (out) out.textContent = (+input.value).toFixed(+input.step >= 1 ? 0 : +input.step >= 0.1 ? 1 : 2);
}

async function pickCar(name) {
  state.car = name;
  const car = await (await fetch(`api/car?name=${encodeURIComponent(name)}`)).json();
  if (name !== state.car) return;
  state.slots = car.slots.map((s) => ({ ...s, solo: false, custom: null, original: null, buffer: null }));
  const info = CARS[name];
  $("carInfo").textContent = (info?.[4] ? "Engine details are a guess. " : "")
    + (state.slots.length ? `${state.slots.length} game loops` + (state.slots.some((s) => s.adpcm) ? " (compressed on the disc)" : "")
                          : "No game loops found: synth only.");
  drawSlots(); carPreset();
  await buildVoices();
}

function drawSlots() {
  $("slots").replaceChildren(...state.slots.map((slot, i) => {
    const row = document.createElement("tr");
    const [x1, y1] = slot.pitch[1];
    const heard = slot.volume.filter(([, v]) => v > 0);
    const from = Math.min(...slot.volume.map(([x]) => x)), to = Math.max(...slot.volume.map(([x]) => x));
    const holds = slot.volume[slot.volume.length - 1][1] > 0;
    row.innerHTML = `<td>${slot.wave}</td><td>${slot.set}</td><td>${(x1 / y1).toFixed(2)} of revs</td>
      <td>${heard.length ? `${from.toFixed(2)} – ${holds ? "top" : to.toFixed(2)}` : "silent"}</td><td data-now="${i}"></td>
      <td><input type="checkbox" aria-label="Solo wave ${slot.wave}"></td><td><input type="file" accept=".wav,audio/wav" aria-label="Replace wave ${slot.wave}"></td>`;
    const [solo, file] = row.querySelectorAll("input");
    solo.onchange = () => { slot.solo = solo.checked; };
    file.onchange = async () => {
      if (!file.files[0]) return;
      await startAudio();
      try { replaceBuffer(i, await audio.context.decodeAudioData(await file.files[0].arrayBuffer())); }
      catch (error) { alert(`Could not read that file: ${error.message}`); }
    };
    return row;
  }));
}

// revs, gears and the two automatic demos
function drive(dt) {
  const key = (...k) => k.some((x) => state.keys.has(x));
  if (state.sweep !== null) {
    state.sweep += dt;
    const t = state.sweep % 24;
    state.rev = 0.12 + 0.86 * (t < 14 ? t / 14 : Math.max(0, 1 - (t - 14) / 10));
    state.throttle = t < 14 ? 1 : 0;
    state.gear = 0;
  } else if (state.auto !== null || key("Space", "ArrowUp", "KeyB") || state.gear > 0) {
    let gas = key("Space", "ArrowUp") ? 1 : 0, brake = key("KeyB") ? 1 : 0;
    if (state.auto !== null) {
      state.auto += dt;
      const t = state.auto % 26;
      gas = t < 17 ? 1 : 0; brake = t > 19 && t < 25 ? 1 : 0;
    }
    if (state.gear === 0) {
      if (!gas) return false;
      state.gear = 1; state.speed = 0.04;
    }
    const ratio = GEARS[state.gear - 1];
    state.speed = Math.max(0, state.speed + dt * (gas * 0.045 * ratio - 0.012 - brake * 0.22 - (gas ? 0 : 0.015)));
    const target = Math.max(gas && state.gear === 1 ? 0.32 : 0.13, state.speed * ratio);
    state.rev += (Math.min(1, target) - state.rev) * Math.min(1, dt * 12);
    state.throttle = state.shift > 0 ? 0 : gas;
    state.shift = Math.max(0, (state.shift || 0) - dt);
    if (state.speed * ratio > 0.96 && state.gear < GEARS.length) { state.gear++; state.shift = 0.18; }
    else if (state.gear > 1 && state.speed * GEARS[state.gear - 2] < (gas ? 0.55 : 0.7)) state.gear--;
    if (state.gear === 1 && state.speed <= 0.001 && !gas) {
      state.gear = 0; state.rev = 0.13; state.throttle = 0;
    }
  } else return false;
  showSlider($("revs"), state.rev); showSlider($("throttle"), state.throttle);
  return true;
}

const rms = (analyser) => {
  const data = new Float32Array(analyser.fftSize);
  analyser.getFloatTimeDomainData(data);
  return Math.sqrt(data.reduce((a, x) => a + x * x, 0) / data.length);
};

let previous = performance.now();
function tick() {
  const now = performance.now(), dt = Math.min(0.1, (now - previous) / 1000);
  previous = now;
  const moved = drive(dt);
  $("rpmText").textContent = Math.round(state.rev * (state.synth.redline || 7000));
  $("gearText").textContent = state.gear || "N";
  const solo = state.slots.some((s) => s.solo);
  state.slots.forEach((slot, i) => {
    let volume = interpolate(slot.volume, state.rev);
    const sets = $("sets").value;
    if (sets === "A" || sets === "B") volume *= slot.set === sets ? 1 : 0;
    if (sets === "throttle") volume *= Math.sqrt(slot.set === "A" ? state.throttle : 1 - state.throttle);
    if (solo && !slot.solo) volume = 0;
    const cell = document.querySelector(`[data-now="${i}"]`);
    if (cell) cell.textContent = volume > 0.005 ? `${Math.round(volume * 100)}% ×${pitchAt(slot.pitch, state.rev).toFixed(2)}` : "";
    const voice = audio?.voices[i];
    if (!voice) return;
    const t = audio.context.currentTime;
    voice.gain.gain.setTargetAtTime(volume, t, 0.015);
    voice.source.playbackRate.setTargetAtTime(pitchAt(slot.pitch, state.rev), t, 0.015);
  });
  if (!audio) return;
  if (moved) sendSynth();
  let trim = +$("synthLevel").value;
  if ($("match").checked) {
    const g = rms(audio.meters[0]), s = rms(audio.meters[1]) / Math.max(1e-6, audio.synthTrim.gain.value);
    if (g > 0.003 && s > 0.003) state.matched += (Math.min(4, Math.max(0.1, g / s)) - state.matched) * Math.min(1, dt * 1.5);
    trim *= state.matched;
  }
  audio.synthTrim.gain.setTargetAtTime(trim, audio.context.currentTime, 0.03);
}

function draw() {
  const canvas = $("scope"), g = canvas.getContext("2d");
  g.clearRect(0, 0, canvas.width, canvas.height);
  if (audio) {
    const data = new Uint8Array(audio.analyser.frequencyBinCount);
    audio.analyser.getByteFrequencyData(data);
    const nyquist = audio.context.sampleRate / 2;
    g.fillStyle = "#d9480f";
    for (let x = 0; x < canvas.width; x += 2) { // 30 Hz to 12 kHz, log scale
      const hz = 30 * Math.pow(400, x / canvas.width);
      const h = data[Math.min(data.length - 1, Math.round(hz / nyquist * data.length))] / 255 * canvas.height;
      g.fillRect(x, canvas.height - h, 2, h);
    }
    g.fillStyle = "#888";
    for (const hz of [100, 1000, 10000]) g.fillText(`${hz} Hz`, Math.log(hz / 30) / Math.log(400) * canvas.width, 12);
  }
  requestAnimationFrame(draw);
}

// wiring
$("synthSliders").innerHTML = SLIDERS.map(([key, label, min, max, step]) =>
  `<label class="row">${label}<input type="range" id="s_${key}" min="${min}" max="${max}" step="${step}"><output></output></label>`).join("");
for (const [key] of SLIDERS) $(`s_${key}`).oninput = (e) => { state.synth[key] = +e.target.value; showSlider(e.target); sendSynth(); };
$("layout").append(...Object.entries(LAYOUTS).map(([key, l]) => new Option(l.label, key)));
$("aspiration").append(...Object.entries(ASPIRATION).map(([key, label]) => new Option(label, key)));
$("layout").onchange = $("aspiration").onchange = sendSynth;
$("resetSynth").onclick = carPreset;
$("copy").onclick = async () => {
  const text = JSON.stringify({ car: state.car, layout: $("layout").value, aspiration: $("aspiration").value, ...state.synth });
  try { await navigator.clipboard.writeText(text); $("copied").textContent = "Copied."; }
  catch { $("copied").textContent = text; }
};
$("start").onclick = () => startAudio().catch((e) => alert(`Sound could not start: ${e.message}`));
document.querySelectorAll("[data-source]").forEach((b) => (b.onclick = () => setSource(b.dataset.source)));
const manual = () => { state.auto = state.sweep = null; state.gear = 0; state.speed = 0; marks(); };
const marks = () => { $("auto").classList.toggle("on", state.auto !== null); $("sweep").classList.toggle("on", state.sweep !== null); };
$("revs").oninput = (e) => { manual(); state.rev = +e.target.value; showSlider(e.target); sendSynth(); };
$("throttle").oninput = (e) => { manual(); state.throttle = +e.target.value; showSlider(e.target); sendSynth(); };
$("auto").onclick = async () => { const on = state.auto === null; manual(); await startAudio(); if (on) state.auto = 0; else { state.rev = 0.13; state.throttle = 0; sendSynth(); } marks(); };
$("sweep").onclick = async () => { const on = state.sweep === null; manual(); await startAudio(); if (on) state.sweep = 0; else { state.rev = 0.13; state.throttle = 0; sendSynth(); } marks(); };
$("master").oninput = (e) => { showSlider(e.target); if (audio && !silent) audio.master.gain.value = +e.target.value; };
$("synthLevel").oninput = (e) => showSlider(e.target);
$("clip").oninput = (e) => { showSlider(e.target); setClip(); };
$("restore").onclick = () => { state.slots.forEach((s, i) => s.original && replaceBuffer(i, s.original)); document.querySelectorAll("#slots input[type=file]").forEach((f) => (f.value = "")); };
addEventListener("keydown", (e) => {
  if (e.metaKey || e.ctrlKey || e.target.matches?.("select, input[type=file]")) return;
  if (["Space", "ArrowUp", "KeyB"].includes(e.code)) {
    e.preventDefault();
    if (state.auto !== null || state.sweep !== null) manual();
    state.keys.add(e.code);
    if (!audio) startAudio();
  }
  if (e.code === "KeyA" && !e.repeat) setSource(state.source === "game" ? "synth" : "game");
});
addEventListener("keyup", (e) => { state.keys.delete(e.code); if (e.code === "Space") e.preventDefault(); });
addEventListener("blur", () => state.keys.clear());

["revs", "throttle", "master", "synthLevel", "clip"].forEach((id) => showSlider($(id)));
const names = await (await fetch("api/cars")).json();
$("car").append(...names.map((n) => new Option(`${CARS[n]?.[0] ?? n}  [${n}]`, n)).sort((a, b) => a.text.localeCompare(b.text)));
$("car").onchange = (e) => { e.target.blur(); pickCar(e.target.value); };
$("car").value = "F355";
await pickCar("F355");
setInterval(tick, 20);
draw();
window.sandbox = { state, audio: () => audio, startAudio, rms };
