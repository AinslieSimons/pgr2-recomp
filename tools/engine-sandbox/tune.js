// Per-car tuning: compare the synth's tone with the car's game loops at several revs and work out
// an equaliser and a level for each. It matches the balance of low to high and the loudness
// against revs, at full throttle. It cannot give the synth detail it does not make.
import { DetailedSynth } from "./synth2.js";

// The curves' revs scale is the engine's rpm / 10,000: read from the game's live RPM input (2026-11-30), and the
// loops' measured pitch agrees.
export const RPM_SCALE = 10000;
export const ANCHORS = [0.15, 0.35, 0.55, 0.75, 0.95]; // revs, on the curves' 0..1 scale
export const BANDS = Array.from({ length: 16 }, (_, i) => 55 * (11000 / 55) ** (i / 15)); // Hz
export const EQ_Q = 1.9;
const LIMIT = 18; // dB

export const interpolate = (points, x) => {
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
export const pitchAt = ([[x0, y0], [x1, y1]], x) => Math.max(0.1, y0 + (y1 - y0) * (x - x0) / (x1 - x0));

export function fft(re, im, inverse = false) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) {
    let bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; }
  }
  for (let len = 2; len <= n; len <<= 1) {
    const angle = (inverse ? 2 : -2) * Math.PI / len, wr = Math.cos(angle), wi = Math.sin(angle);
    for (let i = 0; i < n; i += len) {
      let cr = 1, ci = 0;
      for (let j = 0; j < len / 2; j++) {
        const a = i + j, b = a + len / 2;
        const vr = re[b] * cr - im[b] * ci, vi = re[b] * ci + im[b] * cr;
        re[b] = re[a] - vr; im[b] = im[a] - vi; re[a] += vr; im[a] += vi;
        [cr, ci] = [cr * wr - ci * wi, cr * wi + ci * wr];
      }
    }
  }
  if (inverse) for (let i = 0; i < n; i++) { re[i] /= n; im[i] /= n; }
}

export function convolve(x, h) {
  if (h.length === 1) return x.map((v) => v * h[0]);
  let n = 1;
  while (n < x.length + h.length) n <<= 1;
  const ar = new Float64Array(n), ai = new Float64Array(n), br = new Float64Array(n), bi = new Float64Array(n);
  ar.set(x); br.set(h); fft(ar, ai); fft(br, bi);
  for (let i = 0; i < n; i++) [ar[i], ai[i]] = [ar[i] * br[i] - ai[i] * bi[i], ar[i] * bi[i] + ai[i] * br[i]];
  fft(ar, ai, true);
  return Float32Array.from(ar.subarray(0, x.length));
}

// Average power spectrum, scaled so that its bins add up to the signal's mean square.
export function spectrum(x, rate, size = 16384) {
  const power = new Float64Array(size / 2), re = new Float64Array(size), im = new Float64Array(size);
  const window = Float64Array.from({ length: size }, (_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * i / size));
  let segments = 0;
  for (let start = 0; start === 0 || start + size <= x.length; start += size / 2, segments++) {
    for (let i = 0; i < size; i++) { re[i] = x[(start + i) % x.length] * window[i]; im[i] = 0; } // short loops wrap
    fft(re, im);
    for (let k = 1; k < size / 2; k++) power[k] += re[k] * re[k] + im[k] * im[k];
  }
  for (let k = 0; k < power.length; k++) power[k] *= 2 / (segments * size * size * 0.375);
  return { power, hz: rate / size };
}

const edges = (() => {
  const step = Math.sqrt(BANDS[1] / BANDS[0]);
  return [BANDS[0] / step / 1.4, ...BANDS.map((f) => f * step)];
})();

function addBands(bands, { power, hz }, ratio, gain) {
  let band = 0;
  for (let k = 1; k < power.length; k++) {
    const f = k * hz * ratio;
    if (f < edges[0]) continue;
    while (band < BANDS.length && f >= edges[band + 1]) band++;
    if (band >= BANDS.length) break;
    bands[band] += power[k] * gain;
  }
}

// The game loops' band powers at one revs value: each loop's spectrum, moved by its pitch curve.
export function gameBands(loops, rev) {
  const bands = new Float64Array(BANDS.length);
  for (const loop of loops) {
    const volume = interpolate(loop.volume, rev);
    if (volume > 0.001) addBands(bands, loop.spectrum, pitchAt(loop.pitch, rev), volume * volume);
  }
  return bands;
}

export function renderSynth(rate, params, response, mix, rev, seconds = 0.8) {
  const synth = new DetailedSynth(rate);
  synth.set({ ...params, rpm: rev * RPM_SCALE, throttle: 1 });
  synth.rpm = rev * RPM_SCALE; synth.throttle = 1;
  const warm = Math.round(rate * 0.3), length = warm + Math.round(rate * seconds);
  const exhaust = new Float32Array(length), direct = new Float32Array(length);
  synth.process(exhaust, direct);
  const wet = convolve(exhaust, response);
  return exhaust.map((v, i) => v * (1 - mix) + wet[i] * mix + direct[i]).subarray(warm);
}

// One peaking filter's response in dB (the Audio EQ Cookbook form that Web Audio uses).
export function peakResponse(centre, q, gain, hz, rate) {
  const a = 10 ** (gain / 40), w0 = 2 * Math.PI * centre / rate, alpha = Math.sin(w0) / (2 * q), c = Math.cos(w0);
  const w = 2 * Math.PI * hz / rate, c1 = Math.cos(w), s1 = Math.sin(w), c2 = Math.cos(2 * w), s2 = Math.sin(2 * w);
  const mag = (x0, x1, x2) => Math.hypot(x0 + x1 * c1 + x2 * c2, x1 * s1 + x2 * s2);
  return 20 * Math.log10(mag(1 + alpha * a, -2 * c, 1 - alpha * a) / mag(1 + alpha / a, -2 * c, 1 - alpha / a));
}
export const cascade = (gains, hz, rate) => gains.reduce((sum, g, i) => sum + peakResponse(BANDS[i], EQ_Q, g, hz, rate), 0);

const decibels = (x) => 10 * Math.log10(x + 1e-20);

// Band gains for the filter chain so that, together, they come close to the wanted curve.
function fitFilters(wanted, weight, rate) {
  const gains = wanted.map((w) => w * 0.5);
  for (let round = 0; round < 24; round++) {
    const got = BANDS.map((f) => cascade(gains, f, rate));
    for (let i = 0; i < gains.length; i++) {
      gains[i] = Math.max(-LIMIT, Math.min(LIMIT, gains[i] + 0.3 * weight[i] * (wanted[i] - got[i])));
    }
  }
  return gains;
}

// rms difference in band balance (dB), ignoring overall level and bands the game barely uses
function mismatch(game, synth, weight) {
  const d = game.map((g, i) => decibels(g) - decibels(synth[i]));
  const total = weight.reduce((a, w) => a + w, 0) || 1;
  const mean = d.reduce((a, x, i) => a + x * weight[i], 0) / total;
  return Math.sqrt(d.reduce((a, x, i) => a + weight[i] * (x - mean) ** 2, 0) / total);
}

// The pitch of the game loops: how many Hz of engine note one unit of revs stands for. A comb of
// harmonics is slid over every loop's spectrum, near where the engine's firing note should be.
export function estimatePitch(loops, expected) {
  const strength = (loop, hz) => {
    const { power, hz: bin } = loop.spectrum;
    const k = Math.round(hz / bin);
    return k < 2 || k + 1 >= power.length ? 0 : Math.sqrt(power[k - 1] + power[k] + power[k + 1]);
  };
  const totals = loops.map((loop) => Math.sqrt(loop.spectrum.power.reduce((a, x) => a + x, 0)) || 1);
  const score = (unit) => loops.reduce((sum, loop, i) => {
    const [x, y] = loop.pitch[1], root = unit * x / y; // the note's frequency in this loop as recorded
    let on = 0, off = 0;
    for (let h = 1; h <= 8; h++) { on += strength(loop, root * h) / Math.sqrt(h); off += strength(loop, root * (h + 0.5)) / Math.sqrt(h); }
    return sum + (on - off) / totals[i];
  }, 0);
  let best = null;
  // within five semitones of the expected note, or of the same note an octave away
  for (const octave of [-1, 0, 1]) {
    for (let cents = -500; cents <= 500; cents += 5) {
      const unit = expected * 2 ** (octave + cents / 1200);
      const value = score(unit) * (octave ? 0.93 : 1);
      if (!best || value > best.value) best = { value, semitones: cents / 100, unit };
    }
  }
  return best;
}

export function tune(rate, loops, params, response, mix) {
  const points = [];
  for (const rev of ANCHORS) {
    const game = gameBands(loops, rev);
    const loud = Math.max(...game);
    if (loud <= 0) continue;
    const made = new Float64Array(BANDS.length);
    addBands(made, spectrum(renderSynth(rate, params, response, mix, rev), rate), 1, 1);
    // trust bands less the further they are under the game's strongest band (nothing below -45 dB)
    const weight = Array.from(game, (g) => Math.max(0, Math.min(1, (decibels(g / loud) + 45) / 20)));
    let wanted = Array.from(game, (g, i) => decibels(g) - decibels(made[i]));
    const total = weight.reduce((a, w) => a + w, 0);
    const mean = wanted.reduce((a, x, i) => a + x * weight[i], 0) / total;
    wanted = wanted.map((x, i) => Math.max(-LIMIT, Math.min(LIMIT, (x - mean) * weight[i])));
    const gains = fitFilters(wanted, weight.map((w) => 0.25 + 0.75 * w), rate);
    const equalised = made.map((m, i) => m * 10 ** (cascade(gains, BANDS[i], rate) / 10));
    const sum = (a) => a.reduce((s, x) => s + x, 0);
    const level = Math.max(-30, Math.min(30, decibels(sum(game)) - decibels(sum(equalised))));
    points.push({ rev, gains, level, before: mismatch(game, made, weight), after: mismatch(game, equalised, weight) });
  }
  return points;
}

// the tuning at any revs, between the anchors
export function tuningAt(points, rev) {
  const along = (get) => interpolate(points.map((p) => [p.rev, get(p)]), rev);
  return { gains: BANDS.map((_, i) => along((p) => p.gains[i])), level: along((p) => p.level) };
}
