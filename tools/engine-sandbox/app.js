import { LAYOUTS, ASPIRATION, CARS } from "./engines.js";
import { DEFAULTS } from "./synth.js";
import { parseName, guessRpm, blend, usable, bankMix, trackDb } from "./modbank.js";
import { gameBands } from "./tune.js";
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
  auto: null, sweep: null, keys: new Set(), tuning: null, custom: null, loading: 0, mod: [], modSolo: null, modGain: GAME_GAIN, bank: null,
};
let audio = null;

let starting = null;
// Several controls can ask for sound at once (a held key repeats): only ever make one audio engine.
function startAudio() {
  if (starting) { audio?.context.resume(); return starting; }
  starting = createAudio().catch((error) => { starting = null; audio?.context.close(); audio = null; throw error; });
  return starting;
}

async function createAudio() {
  const context = new AudioContext();
  await context.audioWorklet.addModule("worklet.js");
  const node = (gain = 1) => new GainNode(context, { gain });
  const game = node(GAME_GAIN), gameOut = node(), synthTrim = node(), synthOut = node(0);
  const mix = node(), shaper = new WaveShaperNode(context, { oversample: "4x" });
  const analyser = new AnalyserNode(context, { fftSize: 8192, smoothingTimeConstant: 0.6 });
  const meters = [new AnalyserNode(context, { fftSize: 4096 }), new AnalyserNode(context, { fftSize: 4096 })];
  const master = node(silent ? 0 : +$("master").value);
  const modBus = node(GAME_GAIN), modOut = node(0), modMeter = new AnalyserNode(context, { fftSize: 4096 });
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
  modBus.connect(modMeter); modBus.connect(modOut).connect(mix);
  synthTrim.connect(meters[1]); synthTrim.connect(synthOut).connect(mix);
  mix.connect(shaper).connect(analyser).connect(master).connect(context.destination);
  audio = { context, game, gameOut, synthTrim, synthOut, shaper, analyser, meters, master, engine, dry, wet, convolver, eq, level, modBus, modOut, modMeter, voices: [] };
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
  matchMod();
}

function replaceBuffer(index, buffer) {
  state.slots[index].buffer = buffer;
  if (!audio?.voices[index]) return;
  audio.voices[index].source.stop();
  audio.voices[index] = makeVoice(state.slots[index]);
  scheduleTune();
  matchMod();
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
  audio.gameOut.gain.setTargetAtTime(source === "game" || source === "both" ? 1 : 0, t, 0.02);
  audio.synthOut.gain.setTargetAtTime(source === "synth" || source === "both" ? 1 : 0, t, 0.02);
  audio.modOut.gain.setTargetAtTime(source === "mod" ? 1 : 0, t, 0.02);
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
  if (state.bank) drawLayers(); else if (state.mod.length) $("modText").textContent = modSummary();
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

// car-mod loops: the user's own folder, with its own table and blend
const remembered = () => { try { return JSON.parse(localStorage.getItem("modLoops")) ?? {}; } catch { return {}; } };
function remember() {
  const all = remembered();
  for (const e of state.mod) all[e.key] = { rpm: e.rpm, from: e.from, load: e.load, view: e.view, use: e.use };
  try { localStorage.setItem("modLoops", JSON.stringify(all)); } catch { /* storage full or off: not essential */ }
}

function stopMod() {
  for (const e of state.mod) { e.voice?.source.stop(); e.voice?.gain.disconnect(); }
  state.mod = []; state.modSolo = null;
}

// a mod bank with its own mix
function stopBank() {
  if (!state.bank) return;
  for (const voice of state.bank.voices.values()) voice.source.stop();
  state.bank = null;
  $("bankControls").hidden = true;
}

// Picking "Mod loops" with nothing loaded would be silent: load the listed bank, or say what to do.
let bankLoading = null;
async function ensureMod() {
  if (state.bank || state.mod.length) return;
  if (!$("bankPick").options.length) {
    $("sourceNote").textContent = "No mod is loaded, so this is silent. Choose files under Car mods below.";
    return;
  }
  await requestBank().catch((e) => { $("sourceNote").textContent = `Could not load the mod: ${e.message}`; });
}

function requestBank() {
  bankLoading ??= loadBank().finally(() => { bankLoading = null; });
  return bankLoading;
}

async function loadBank() {
  await startAudio();
  const number = +$("bankPick").value;
  $("modText").textContent = "Reading the bank…";
  $("sourceNote").textContent = "Loading the mod…";
  const response = await fetch(`api/mod?bank=${number}`);
  if (!response.ok) {
    $("modText").textContent = $("sourceNote").textContent = `Could not read that bank. ${await response.text()}`;
    return;
  }
  const mix = await response.json(), sounds = new Map();
  await Promise.all(Object.keys(mix.sounds).map(async (key) => {
    const wave = await fetch(`api/modwave?bank=${number}&wave=${key}`);
    if (!wave.ok) throw new Error(await wave.text());
    const buffer = await audio.context.decodeAudioData(await wave.arrayBuffer());
    const data = buffer.getChannelData(0);
    sounds.set(+key, { buffer, square: data.reduce((s, x) => s + x * x, 0) / data.length, name: mix.sounds[key] });
  }));
  stopMod(); stopBank(); drawMod();
  state.bank = { name: mix.name, views: mix.views, sounds, voices: new Map(), muted: new Set() };
  if (!mix.views[$("modView").value]) $("modView").value = mix.views.ext ? "ext" : "int";
  $("bankControls").hidden = false;
  drawLayers(); matchMod();
  $("sourceNote").textContent = `Mod loaded: ${mix.name}`;
}

const bankTracks = () => state.bank.views[$("modView").value] ?? state.bank.views.ext ?? state.bank.views.int;

function drawLayers() {
  if (!state.bank) return;
  const tracks = bankTracks();
  $("layers").replaceChildren(...tracks.map((track, i) => {
    const label = document.createElement("label"), box = document.createElement("input"), name = document.createElement("span"), now = document.createElement("span");
    box.type = "checkbox"; box.checked = !state.bank.muted.has(track.label);
    box.onchange = () => { if (box.checked) state.bank.muted.delete(track.label); else state.bank.muted.add(track.label); matchMod(); };
    name.textContent = `${track.label} · ${track.loops.length} loop${track.loops.length > 1 ? "s" : ""}`; // names come from the file: text only
    now.dataset.layer = i;
    label.append(box, name, now);
    return label;
  }));
  const top = Math.max(...tracks.flatMap((t) => t.loops.map((l) => l.end)));
  $("modText").textContent = `${state.bank.name}: ${tracks.length} layers, ${tracks.reduce((a, t) => a + t.loops.length, 0)} placed loops, `
    + `up to ${Math.round(top)} rpm. Revs follow the Redline slider (now ${state.synth.redline}). Pops, gear and other one-shot sounds are not played.`;
}

// loops start when they become audible and stop shortly after they fall silent
function tickBank() {
  const bank = state.bank, rpm = state.rev * state.synth.redline, t = audio.context.currentTime;
  const angle = $("modView").value === "int" ? 0 : +$("angle").value;
  const tracks = bankTracks(), mix = bankMix(tracks, rpm, state.throttle, angle, bank.muted);
  audio.modBus.gain.setTargetAtTime(state.modGain, t, 0.05);
  for (const [loop, v] of mix) {
    let voice = bank.voices.get(loop);
    if (!voice) {
      const { buffer } = bank.sounds.get(loop.wave);
      const gain = new GainNode(audio.context, { gain: 0 }), source = new AudioBufferSourceNode(audio.context, { buffer, loop: true });
      source.playbackRate.value = Math.max(0.1, Math.min(8, v.rate));
      source.connect(gain).connect(audio.modBus);
      source.start(0, Math.random() * buffer.duration);
      voice = { source, gain };
      bank.voices.set(loop, voice);
    }
    voice.quiet = null;
    voice.gain.gain.setTargetAtTime(v.volume, t, 0.015);
    voice.source.playbackRate.setTargetAtTime(Math.max(0.1, Math.min(8, v.rate)), t, 0.015);
  }
  for (const [loop, voice] of bank.voices) {
    if (mix.has(loop)) continue;
    voice.gain.gain.setTargetAtTime(0, t, 0.015);
    voice.quiet ??= t;
    if (t - voice.quiet > 0.3) { voice.source.stop(); voice.gain.disconnect(); bank.voices.delete(loop); }
  }
  tracks.forEach((track, i) => {
    const cell = document.querySelector(`[data-layer="${i}"]`);
    if (!cell) return;
    const playing = track.loops.filter((l) => mix.has(l)).length;
    cell.textContent = playing ? `${trackDb(track, rpm, state.throttle, angle).toFixed(0)} dB · ${playing} playing` : "";
  });
}

function matchBank() {
  const loops = loopData();
  if (!loops.length || loops.length !== state.slots.length) return;
  const angle = $("modView").value === "int" ? 0 : +$("angle").value;
  const ratios = [0.2, 0.35, 0.5, 0.65, 0.8, 0.95].map((rev) => {
    const game = gameBands(loops, rev).reduce((a, x) => a + x, 0);
    const mod = [...bankMix(bankTracks(), rev * state.synth.redline, 1, angle, state.bank.muted)]
      .reduce((a, [loop, v]) => a + v.volume ** 2 * state.bank.sounds.get(loop.wave).square, 0);
    return mod > 0 && game > 0 ? Math.sqrt(game / mod) : 0;
  }).filter(Boolean).sort((a, b) => a - b);
  if (ratios.length) state.modGain = GAME_GAIN * Math.max(0.02, Math.min(8, ratios[ratios.length >> 1]));
}

async function loadMod(fileList) {
  const files = [...fileList].filter((f) => /\.(wav|ogg|flac|mp3|aiff?)$/i.test(f.name))
    .sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
  if (!files.length) { $("modText").textContent = "No audio files there. Sound banks (.bank) have to be extracted first, by you."; return; }
  await startAudio();
  stopMod(); stopBank();
  $("modText").textContent = `Reading ${files.length} files…`;
  const saved = remembered(), failed = [], entries = [];
  for (const file of files.slice(0, 200)) {
    let buffer;
    try { buffer = await audio.context.decodeAudioData(await file.arrayBuffer()); }
    catch { failed.push(file.name); continue; }
    const path = file.webkitRelativePath || file.name, found = parseName(path), key = `${path}|${file.size}`;
    const short = buffer.duration < 0.25;
    const entry = {
      key, name: path.split("/").pop(), buffer, rpm: found.rpm, load: found.load, view: found.view,
      from: found.rpm ? "file name" : "", why: found.oneShot ? "not an engine loop, by its name" : short ? "very short" : "",
      use: !!found.rpm && !found.oneShot && !short,
    };
    if (saved[key]) { // say where remembered revs first came from, so a guess stays marked as one
      Object.assign(entry, saved[key]);
      entry.from = entry.rpm ? `remembered (${(saved[key].from ?? "").replace(/^remembered \((.*)\)$/, "$1")})` : "";
    }
    const gain = new GainNode(audio.context, { gain: 0 }), source = new AudioBufferSourceNode(audio.context, { buffer, loop: true });
    source.connect(gain).connect(audio.modBus);
    source.start(0, Math.random() * buffer.duration);
    entry.voice = { source, gain };
    entries.push(entry);
  }
  state.mod = entries;
  const views = new Set(entries.filter((e) => e.use).map((e) => e.view));
  if (!views.has("ext") && views.has("int")) $("modView").value = "int";
  drawMod(failed, files.length > 200);
  matchMod();
  if (entries.some((e) => e.use)) setSource("mod");
}

function modSummary(failed = [], cut = false) {
  if (!state.mod.length) return "Nothing loaded.";
  const playing = usable(state.mod, $("modView").value), missing = state.mod.filter((e) => !e.rpm && !e.why).length;
  return `${state.mod.length} files; ${playing.length} play in this view`
    + (missing ? `; ${missing} need revs (type them, or try Guess)` : "")
    + `. Set the Redline slider (now ${state.synth.redline}) to this engine's.`
    + (failed.length ? ` Could not read: ${failed.slice(0, 5).join(", ")}.` : "") + (cut ? " Only the first 200 files were read." : "");
}

function changedMod() { remember(); $("modText").textContent = modSummary(); matchMod(); }

function drawMod(failed, cut) {
  $("modTable").hidden = !state.mod.length;
  $("modRows").replaceChildren(...state.mod.map((e, i) => {
    const row = document.createElement("tr");
    // file names are text from outside: never put them into markup
    row.innerHTML = `<td><input type="checkbox" aria-label="Use"></td><td class="file"></td>
      <td><input type="number" min="100" max="25000" step="50" aria-label="Revs"></td>
      <td><button data-do="guess">Guess</button> <button data-do="half">½</button> <button data-do="double">×2</button></td>
      <td><select data-k="load" aria-label="Throttle"><option value="on">On</option><option value="off">Off</option><option value="any">Both</option></select></td>
      <td><select data-k="view" aria-label="Heard from"><option value="ext">Outside</option><option value="int">Inside</option><option value="any">Either</option></select></td>
      <td data-mod="${i}"></td><td><button data-do="hear">Hear</button></td>`;
    const use = row.querySelector("input[type=checkbox]"), rpm = row.querySelector("input[type=number]"), file = row.querySelector(".file");
    const show = () => {
      use.checked = e.use; rpm.value = e.rpm ?? "";
      file.textContent = e.name;
      const note = document.createElement("div");
      note.className = "note"; note.style.margin = "0";
      note.textContent = [e.from && `revs: ${e.from}`, e.why].filter(Boolean).join(" · ");
      file.append(note);
    };
    const setRpm = (value, from) => {
      const first = !e.rpm;
      e.rpm = value > 0 ? Math.round(value) : null; e.from = e.rpm ? from : "";
      if (!e.rpm) e.use = false; else if (first && !e.why) e.use = true;
      show(); changedMod();
    };
    use.onchange = () => { e.use = use.checked && !!e.rpm; show(); changedMod(); };
    rpm.onchange = () => setRpm(+rpm.value, "typed");
    for (const select of row.querySelectorAll("select")) {
      select.value = e[select.dataset.k];
      select.onchange = () => { e[select.dataset.k] = select.value; changedMod(); };
    }
    row.querySelector("[data-do=guess]").onclick = () => {
      const guess = guessRpm(spectrum(e.buffer.getChannelData(0), e.buffer.sampleRate), LAYOUTS[$("layout").value].events.length, state.synth.redline);
      if (guess) setRpm(guess, "a guess, often wrong: check by ear");
    };
    row.querySelector("[data-do=half]").onclick = () => e.rpm && setRpm(e.rpm / 2, "changed by you");
    row.querySelector("[data-do=double]").onclick = () => e.rpm && setRpm(e.rpm * 2, "changed by you");
    const hear = row.querySelector("[data-do=hear]");
    hear.onclick = () => {
      const on = state.modSolo !== e;
      state.modSolo = on ? e : null;
      document.querySelectorAll("#modRows [data-do=hear]").forEach((b) => b.classList.toggle("on", on && b === hear));
      if (!on) return;
      setSource("mod");
      if (e.rpm) { // put the revs where this loop is at its own pitch, so A compares like with like
        manual(); state.rev = Math.max(0.1, Math.min(1, e.rpm / state.synth.redline)); state.throttle = e.load === "off" ? 0 : 1;
        marks(); sendSynth();
      }
    };
    show();
    return row;
  }));
  $("modText").textContent = modSummary(failed, cut);
}

// One fixed gain for the whole set, so that the loops keep their own loudness against each other.
function matchMod() {
  state.modGain = GAME_GAIN;
  if (audio && state.bank) {
    if ($("modMatch").checked) matchBank(); else state.modGain = GAME_GAIN * 0.5;
    return;
  }
  if (!audio || !$("modMatch").checked || !state.mod.length) return;
  const loops = loopData(), playing = usable(state.mod, $("modView").value);
  if (!playing.length || !loops.length || loops.length !== state.slots.length) return;
  for (const e of playing) e.square ??= e.buffer.getChannelData(0).reduce((a, x) => a + x * x, 0) / e.buffer.length;
  const ratios = [0.2, 0.35, 0.5, 0.65, 0.8, 0.95].map((rev) => {
    const game = gameBands(loops, rev).reduce((a, x) => a + x, 0);
    const mod = [...blend(playing, rev * state.synth.redline, 1)].reduce((a, [e, v]) => a + v.volume ** 2 * e.square, 0);
    return mod > 0 && game > 0 ? Math.sqrt(game / mod) : 0;
  }).filter(Boolean).sort((a, b) => a - b);
  if (ratios.length) state.modGain = GAME_GAIN * Math.max(0.05, Math.min(8, ratios[ratios.length >> 1]));
}

function tickMod() {
  if (audio && state.bank) return tickBank();
  if (!audio || !state.mod.length) return;
  const rpm = state.rev * state.synth.redline, t = audio.context.currentTime;
  const mix = state.modSolo
    ? new Map([[state.modSolo, { volume: 1, rate: state.modSolo.rpm ? rpm / state.modSolo.rpm : 1 }]])
    : blend(usable(state.mod, $("modView").value), rpm, state.throttle);
  audio.modBus.gain.setTargetAtTime(state.modGain, t, 0.05);
  state.mod.forEach((e, i) => {
    const v = mix.get(e), rate = v ? Math.max(0.1, Math.min(8, v.rate)) : null;
    e.voice.gain.gain.setTargetAtTime(v ? v.volume : 0, t, 0.015);
    if (rate) e.voice.source.playbackRate.setTargetAtTime(rate, t, 0.015);
    const cell = document.querySelector(`[data-mod="${i}"]`);
    if (cell) cell.textContent = v && v.volume > 0.005 ? `${Math.round(v.volume * 100)}% ×${rate.toFixed(2)}` : "";
  });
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
  tickMod();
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
  $(`s_${key}`).onchange = () => { if (key === "redline") { matchMod(); if (state.bank) drawLayers(); else $("modText").textContent = modSummary(); } scheduleTune(); };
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
document.querySelectorAll("[data-source]").forEach((b) => (b.onclick = () => {
  setSource(b.dataset.source);
  if (b.dataset.source === "mod") ensureMod(); else $("sourceNote").textContent = "";
}));
const manual = () => { state.auto = state.sweep = null; state.gear = 0; state.speed = 0; marks(); };
const marks = () => {
  $("auto").classList.toggle("on", state.auto !== null); $("sweep").classList.toggle("on", state.sweep !== null);
  showSlider($("revs"), state.rev); showSlider($("throttle"), state.throttle);
};
$("revs").oninput = (e) => { const value = +e.target.value; manual(); state.rev = value; showSlider(e.target, value); sendSynth(); };
$("throttle").oninput = (e) => { const value = +e.target.value; manual(); state.throttle = value; showSlider(e.target, value); sendSynth(); };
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
  if (e.code === "KeyA" && !e.repeat) {
    const order = state.mod.length || state.bank ? ["game", "mod", "synth"] : ["game", "synth"];
    setSource(order[(order.indexOf(state.source) + 1) % order.length]);
    $("sourceNote").textContent = "";
  }
});
addEventListener("keyup", (e) => { state.keys.delete(e.code); if (e.code === "Space") e.preventDefault(); });
addEventListener("blur", () => state.keys.clear());

$("modFolder").onchange = $("modFiles").onchange = (e) => { if (e.target.files.length) loadMod(e.target.files); };
$("modView").onchange = () => { if (state.bank) { drawLayers(); matchMod(); } else changedMod(); };
$("angle").oninput = (e) => { showSlider(e.target); matchMod(); };
$("bankLoad").onclick = () => requestBank().then(() => state.bank && setSource("mod"))
  .catch((e) => { $("modText").textContent = $("sourceNote").textContent = `Could not load the bank: ${e.message}`; });
$("modMatch").onchange = () => matchMod();
$("modClear").onclick = () => {
  $("sourceNote").textContent = "";
  stopBank(); stopMod(); drawMod(); $("modFolder").value = $("modFiles").value = "";
  if (state.source === "mod") setSource("game");
};
["revs", "throttle", "master", "synthLevel", "clip", "wet", "strength", "angle"].forEach((id) => showSlider($(id)));
const bankNames = await (await fetch("api/mods")).json();
$("bankBar").hidden = !bankNames.length;
$("bankPick").append(...bankNames.map((n, i) => new Option(n, i)));
const names = await (await fetch("api/cars")).json();
$("car").append(...names.map((n) => new Option(`${CARS[n]?.[0] ?? n}  [${n}]`, n)).sort((a, b) => a.text.localeCompare(b.text)));
$("car").onchange = (e) => { e.target.blur(); pickCar(e.target.value); };
$("car").value = "F355";
await pickCar("F355");
setInterval(tick, 20);
draw();
window.sandbox = { state, audio: () => audio, startAudio, rms, runTune };
