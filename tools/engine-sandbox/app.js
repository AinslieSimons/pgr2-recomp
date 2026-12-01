import { LAYOUTS, ASPIRATION, CARS } from "./engines.js";
import { DEFAULTS } from "./synth.js";
import { RESPONSES, makeResponse, normalise } from "./ir.js";
import { BANDS, EQ_Q, interpolate, pitchAt, spectrum, tune, tuningAt, estimatePitch } from "./tune.js";

const $ = (id) => document.getElementById(id);
const GAME_GAIN = 0.35; // several loops add up: leave headroom
const silent = new URLSearchParams(location.search).has("mute"); // for automated tests
const SLIDERS = [
  ["redline", "Redline", 4000, 14000, 100], ["tone", "Brightness", 0, 1, 0.01], ["resonance", "Pipe ring", 0, 1, 0.01],
  ["growl", "Unevenness", 0, 1, 0.01], ["rough", "Roughness", 0, 1, 0.01], ["intake", "Intake noise", 0, 1, 0.01],
  ["pops", "Overrun pops", 0, 1, 0.01], ["boost", "Whine level", 0, 1, 0.01], ["transpose", "Pitch (semitones)", -24, 24, 0.5],
  ["jitter", "Jitter*", 0, 1, 0.01], ["air", "Pulsing air*", 0, 1, 0.01], ["sharp", "Edge*", 0, 1, 0.01],
];
const DETAILED_DEFAULTS = { ...DEFAULTS, jitter: 0.35, air: 0.35, sharp: 0.2 };
const GEARS = [3.2, 2.2, 1.65, 1.32, 1.1, 0.94];

const state = {
  car: null, slots: [], source: "game", synth: {}, rev: 0.13, throttle: 0, gear: 0, speed: 0,
  auto: null, sweep: null, keys: new Set(), tuning: null, custom: null, loading: 0,
};
let audio = null;

async function startAudio() {
  if (audio) return audio.context.resume();
  const context = new AudioContext();
  await context.audioWorklet.addModule("worklet.js");
  const node = (gain = 1) => new GainNode(context, { gain });
  const game = node(GAME_GAIN), gameOut = node(), synthTrim = node(), synthOut = node(0);
  const mix = node(), shaper = new WaveShaperNode(context, { oversample: "4x" });
  const analyser = new AnalyserNode(context, { fftSize: 8192, smoothingTimeConstant: 0.6 });
  const meters = [new AnalyserNode(context, { fftSize: 4096 }), new AnalyserNode(context, { fftSize: 4096 })];
  const master = node(silent ? 0 : +$("master").value);
  const engine = new AudioWorkletNode(context, "engine-synth", { numberOfInputs: 0, numberOfOutputs: 3, outputChannelCount: [1, 1, 1] });
  // detailed synth: exhaust -> (dry + impulse response), plus direct sounds -> equaliser -> level
  const dry = node(), wet = node(0), convolver = new ConvolverNode(context, { disableNormalization: true });
  const detailed = node();
  engine.connect(dry, 0); engine.connect(convolver, 0); convolver.connect(wet);
  dry.connect(detailed); wet.connect(detailed); engine.connect(detailed, 1);
  const eq = BANDS.map((hz) => new BiquadFilterNode(context, { type: "peaking", frequency: hz, Q: 1, gain: 0 }));
  eq.forEach((f) => (f.Q.value = EQ_Q));
  const level = node();
  eq.reduce((from, to) => from.connect(to), detailed).connect(level);
  // a soft limit, so that tuning cannot clip: straight below 0.6, rounding off towards 1
  const limit = new WaveShaperNode(context, { oversample: "2x" });
  limit.curve = Float32Array.from({ length: 4097 }, (_, i) => {
    const x = i / 2048 - 1, a = Math.abs(x) * 2;
    return Math.sign(x) * (a < 0.6 ? a : 0.6 + 0.38 * Math.tanh((a - 0.6) / 0.38));
  });
  const half = node(0.5);
  level.connect(half); engine.connect(half, 2); half.connect(limit).connect(synthTrim);
  game.connect(meters[0]); game.connect(gameOut).connect(mix);
  synthTrim.connect(meters[1]); synthTrim.connect(synthOut).connect(mix);
  mix.connect(shaper).connect(analyser).connect(master).connect(context.destination);
  audio = { context, game, gameOut, synthTrim, synthOut, shaper, analyser, meters, master, engine, dry, wet, convolver, eq, level, voices: [] };
  setResponse();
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
  scheduleTune(true);
}

function replaceBuffer(index, buffer) {
  state.slots[index].buffer = buffer;
  if (!audio?.voices[index]) return;
  audio.voices[index].source.stop();
  audio.voices[index] = makeVoice(state.slots[index]);
  scheduleTune();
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

function synthParams() {
  const layout = LAYOUTS[$("layout").value];
  return {
    ...state.synth, events: layout.events, pipe: layout.pipe, pulse: layout.pulse, lag: layout.lag || 0,
    aspiration: $("aspiration").value,
  };
}

function sendSynth() {
  if (!audio) return;
  audio.engine.port.postMessage({
    ...synthParams(), model: $("model").value, rpm: state.rev * state.synth.redline, throttle: state.throttle,
  });
}

const impulse = (rate) => {
  if ($("response").value === "own" && state.custom) return state.custom;
  return makeResponse($("response").value, rate, LAYOUTS[$("layout").value].pipe[0]);
};

function setResponse() {
  if (!audio) return;
  const h = impulse(audio.context.sampleRate), buffer = audio.context.createBuffer(1, h.length, audio.context.sampleRate);
  buffer.copyToChannel(h, 0);
  audio.convolver.buffer = buffer;
  const mix = $("response").value === "none" ? 0 : +$("wet").value;
  audio.dry.gain.value = 1 - mix; audio.wet.gain.value = mix;
}

// the car's loops with their spectra, as tuning wants them
function loopData() {
  return state.slots.filter((s) => s.buffer).map((s) => {
    if (s.analysed !== s.buffer) { s.spectrum = spectrum(s.buffer.getChannelData(0), s.buffer.sampleRate); s.analysed = s.buffer; }
    return s;
  });
}

let tuneTimer = 0;
function scheduleTune(newCar = false) {
  clearTimeout(tuneTimer);
  if (!audio) return;
  if (!newCar && !$("retune").checked) {
    if (state.tuning) $("tuneText").textContent = "The synth has changed since it was tuned. Press Tune now.";
    return;
  }
  $("tuneText").textContent = "Tuning…";
  tuneTimer = setTimeout(runTune, 120);
}

function runTune() {
  if (!audio) return;
  const loops = loopData();
  if (!loops.length || loops.length !== state.slots.length) {
    state.tuning = null;
    $("tuneText").textContent = state.slots.length ? "Waiting for the loops." : "This car has no game loops to tune to.";
    return;
  }
  const mix = $("response").value === "none" ? 0 : +$("wet").value;
  const points = tune(audio.context.sampleRate, loops, synthParams(), impulse(audio.context.sampleRate), mix);
  state.tuning = points.length ? points : null;
  const mean = (key) => (points.reduce((a, p) => a + p[key], 0) / points.length).toFixed(1);
  $("tuneText").textContent = points.length
    ? `Tuned at ${points.length} rev points. Difference in tone balance from the game loops: ${mean("before")} dB before, `
      + `${mean("after")} dB after at full strength (predicted). Lower is closer in tone only; it does not measure realism.`
    : "Tuning found nothing to compare.";
}

async function matchPitch() {
  await startAudio();
  const loops = loopData();
  if (!loops.length) return;
  const layout = LAYOUTS[$("layout").value];
  const found = estimatePitch(loops, layout.events.length * state.synth.redline / 120);
  if (Math.abs(found.semitones) >= 4.5) { // the best fit is at the edge of the search: not a real match
    $("pitchText").textContent = "No clear match for the pitch; left as it was. Set it by ear.";
    return;
  }
  state.synth.transpose = Math.round(found.semitones * 2) / 2;
  showSlider($("s_transpose"), state.synth.transpose);
  $("pitchText").textContent = `Pitch set to ${state.synth.transpose} semitones. A rough estimate: check it by ear.`;
  sendSynth(); scheduleTune();
}

function carPreset() {
  const [, layout, redline, aspiration] = CARS[state.car] ?? [state.car, "i4", 7000, "na"];
  $("layout").value = layout; $("aspiration").value = aspiration;
  state.synth = Object.fromEntries(SLIDERS.map(([key]) => [key, DETAILED_DEFAULTS[key]]));
  state.synth.redline = redline;
  for (const [key] of SLIDERS) showSlider($(`s_${key}`), state.synth[key]);
  if ($("response").value !== "own") $("response").value = aspiration === "na" ? "sports" : "road";
  setResponse(); sendSynth();
}

function showSlider(input, value) {
  if (value !== undefined) input.value = value;
  const out = input.parentElement.querySelector("output");
  if (out) out.textContent = (+input.value).toFixed(+input.step >= 1 ? 0 : +input.step >= 0.1 ? 1 : 2);
}

async function pickCar(name) {
  state.car = name;
  state.tuning = null;
  $("pitchText").textContent = "";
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
  const t = audio.context.currentTime;
  const use = $("tuned").checked && state.tuning && $("model").value === "detailed";
  const now_ = use ? tuningAt(state.tuning, state.rev) : null, strength = +$("strength").value;
  audio.eq.forEach((f, i) => f.gain.setTargetAtTime(now_ ? now_.gains[i] * strength : 0, t, 0.04));
  // the level follows the tuning whatever the strength, so that old and new compare at like loudness
  audio.level.gain.setTargetAtTime(now_ ? GAME_GAIN * 10 ** (now_.level / 20) : 1, t, 0.04);
  audio.synthTrim.gain.setTargetAtTime(+$("synthLevel").value, t, 0.03);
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
for (const [key] of SLIDERS) {
  $(`s_${key}`).oninput = (e) => { state.synth[key] = +e.target.value; showSlider(e.target); sendSynth(); };
  $(`s_${key}`).onchange = () => scheduleTune();
}
$("response").append(...Object.entries(RESPONSES).map(([key, r]) => new Option(r.label, key)), new Option("Own WAV", "own"));
$("layout").append(...Object.entries(LAYOUTS).map(([key, l]) => new Option(l.label, key)));
$("aspiration").append(...Object.entries(ASPIRATION).map(([key, label]) => new Option(label, key)));
$("layout").onchange = () => { setResponse(); sendSynth(); scheduleTune(); };
$("aspiration").onchange = () => { sendSynth(); scheduleTune(); };
$("model").onchange = sendSynth;
$("response").onchange = () => { setResponse(); scheduleTune(); };
$("wet").oninput = (e) => { showSlider(e.target); setResponse(); };
$("wet").onchange = () => scheduleTune();
$("responseFile").onchange = async (e) => {
  const file = e.target.files[0];
  if (!file) return;
  await startAudio();
  try {
    const buffer = await audio.context.decodeAudioData(await file.arrayBuffer());
    state.custom = normalise(buffer.getChannelData(0).slice(0, Math.round(buffer.sampleRate * 0.5)));
    $("response").value = "own"; setResponse(); scheduleTune();
  } catch (error) { alert(`Could not read that file: ${error.message}`); }
};
$("tune").onclick = async () => { await startAudio(); $("tuneText").textContent = "Tuning…"; setTimeout(runTune, 30); };
$("matchPitch").onclick = matchPitch;
$("strength").oninput = (e) => showSlider(e.target);
$("resetSynth").onclick = () => { carPreset(); scheduleTune(); };
$("copy").onclick = async () => {
  const text = JSON.stringify({ car: state.car, model: $("model").value, layout: $("layout").value, aspiration: $("aspiration").value,
    response: $("response").value, wet: +$("wet").value, tuned: $("tuned").checked, strength: +$("strength").value, ...state.synth });
  try { await navigator.clipboard.writeText(text); $("copied").textContent = "Copied."; }
  catch { $("copied").textContent = text; }
};
$("start").onclick = () => startAudio().catch((e) => alert(`Sound could not start: ${e.message}`));
document.querySelectorAll("[data-source]").forEach((b) => (b.onclick = () => setSource(b.dataset.source)));
const manual = () => { state.auto = state.sweep = null; state.gear = 0; state.speed = 0; marks(); };
const marks = () => {
  $("auto").classList.toggle("on", state.auto !== null); $("sweep").classList.toggle("on", state.sweep !== null);
  showSlider($("revs"), state.rev); showSlider($("throttle"), state.throttle);
};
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

["revs", "throttle", "master", "synthLevel", "clip", "wet", "strength"].forEach((id) => showSlider($(id)));
const names = await (await fetch("api/cars")).json();
$("car").append(...names.map((n) => new Option(`${CARS[n]?.[0] ?? n}  [${n}]`, n)).sort((a, b) => a.text.localeCompare(b.text)));
$("car").onchange = (e) => { e.target.blur(); pickCar(e.target.value); };
$("car").value = "F355";
await pickCar("F355");
setInterval(tick, 20);
draw();
window.sandbox = { state, audio: () => audio, startAudio, rms, runTune };
