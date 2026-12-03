// Generated exhaust impulse responses (the sound of a short click through an exhaust). They are
// made from numbers, not recorded or downloaded: echoes along the pipe, a few ringing modes and a
// short, darkening noise tail. A WAV of your own can be used instead.
export const RESPONSES = {
  sports: { label: "Sports exhaust (generated)", ms: 90, echo: 0.55, tail: 0.35, decay: 14, dark: 5200, modes: [[105, 28, 0.5], [235, 16, 0.4], [610, 8, 0.25], [1350, 4, 0.2]] },
  open:   { label: "Open pipe (generated)", ms: 70, echo: 0.8, tail: 0.25, decay: 10, dark: 9000, modes: [[160, 14, 0.25], [880, 5, 0.3], [2400, 2.5, 0.25]] },
  road:   { label: "Road muffler (generated)", ms: 130, echo: 0.35, tail: 0.4, decay: 20, dark: 2200, modes: [[72, 45, 0.8], [150, 30, 0.55], [330, 14, 0.25]] },
  none:   { label: "None" },
};

export function makeResponse(kind, rate, metres) {
  const r = RESPONSES[kind];
  if (!r || !r.ms) return Float32Array.of(1);
  const h = new Float32Array(Math.round(r.ms / 1000 * rate));
  let seed = 12345;
  const random = () => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return (seed >>> 0) / 4294967296 * 2 - 1; };
  h[0] = 1;
  // echoes up and down the pipe, upside down each time and duller
  const step = Math.round(2 * metres * 0.37 / 500 * rate);
  for (let k = 1, a = -r.echo; k * step < h.length && Math.abs(a) > 0.02; k++, a *= -r.echo) {
    for (let j = 0; j < 4 * k && k * step + j < h.length; j++) h[k * step + j] += a * Math.exp(-j / (1.3 * k)) * (1 - Math.exp(-1 / (1.3 * k)));
  }
  for (const [hz, ms, level] of r.modes) {
    const w = 2 * Math.PI * hz / rate, d = ms / 1000 * rate;
    for (let i = 0; i < h.length; i++) h[i] += level * 4 / d * Math.sin(w * i) * Math.exp(-i / d) * 3;
  }
  let lp = 0;
  const gap = Math.round(0.0015 * rate);
  for (let i = gap; i < h.length; i++) {
    const t = i / rate, hz = r.dark * Math.exp(-t / 0.05) + 300;
    lp += (1 - Math.exp(-2 * Math.PI * hz / rate)) * (random() - lp);
    h[i] += lp * r.tail * 0.12 * Math.exp(-(i - gap) / (r.decay / 1000 * rate));
  }
  for (let i = 0, fade = Math.round(h.length / 5); i < fade; i++) h[h.length - 1 - i] *= i / fade;
  return normalise(h);
}

// scale so that a noise-like signal keeps its level
export function normalise(h) {
  const norm = Math.sqrt(h.reduce((a, x) => a + x * x, 0)) || 1;
  return h.map((x) => x / norm);
}
