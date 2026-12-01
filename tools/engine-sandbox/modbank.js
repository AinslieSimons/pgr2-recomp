// A set of engine loops from elsewhere (for example WAVs already extracted from a car mod), each
// with its own revs: what a file's name says about it, a rough revs guess from its sound, and the
// blend between loops. This is the sandbox's own blend, not the mod's.

const ONE_SHOT = /^(shift|gearshift|gear|backfire|bang|pops?|crackle|horn|skid|squeal|tyre|tire|wind|kerb|curb|road|crash|collision|impact|scrape|brakes?|limiter|starter|ignition|startup|shutdown|turbo|bov|blowoff|wastegate|transmission|gearbox|diff|whine|door|wiper|indicator|beep)\d*$/;

export function parseName(path) {
  const name = path.split("/").pop().replace(/\.[^.]*$/, "");
  const words = name.replace(/([a-z])([A-Z])/g, "$1 $2").toLowerCase().split(/[^a-z0-9]+/).filter(Boolean);
  const text = words.join(" ");
  let rpm = null;
  const named = text.match(/(\d{3,5}) ?rpm/) ?? text.match(/rpm ?(\d{3,5})/);
  if (named) rpm = +named[1];
  else {
    // otherwise the last number that could be engine revs (not a sample rate)
    const numbers = (text.match(/\d+/g) ?? []).map(Number).filter((n) => n >= 500 && n <= 20000 && ![11025, 16000, 22050].includes(n));
    if (numbers.length) rpm = numbers[numbers.length - 1];
  }
  const has = (pattern) => words.some((w) => pattern.test(w));
  const level = "(very)?(low|lo|mid|med|high|hi)?\\d*";
  const load = has(new RegExp(`^(off|offload|offthrottle|coast|coasting|decel|decelerate|overrun)${level}$`)) ? "off"
    : has(new RegExp(`^(on|onload|onthrottle|accel|accelerate|acceleration|power)${level}$`)) ? "on" : "any";
  const view = has(/^(int|interior|inside|cockpit)\d*$/) ? "int" : has(/^(ext|exterior|outside)\d*$/) ? "ext" : "any";
  const idle = has(/^idle\d*$/);
  return { name, rpm, load, view, idle, oneShot: has(ONE_SHOT) };
}

// A rough guess at a loop's revs from its sound, given the engine's cylinder count: slide a comb of
// firing harmonics over the spectrum. It can be an octave or more out, so the page says "guess".
export function guessRpm({ power, hz }, cylinders, redline) {
  const at = (f) => {
    const k = Math.round(f / hz);
    return k < 2 || k + 1 >= power.length ? 0 : Math.sqrt(power[k - 1] + power[k] + power[k + 1]);
  };
  let best = null;
  for (let rpm = 600; rpm <= redline * 1.05; rpm *= 1.004) {
    const firing = rpm * cylinders / 120;
    if (firing < 3 * hz) continue;
    let score = 0;
    for (let h = 1; h <= 8; h++) score += (at(firing * h) - at(firing * (h - 0.5))) / Math.sqrt(h);
    if (!best || score > best.score) best = { score, rpm };
  }
  return best ? Math.round(best.rpm / 50) * 50 : null;
}

// A mod bank's own mix (read by fmodbank.py) at some revs and throttle: which loops sound, how
// loud and how fast. Assumptions, not confirmed against the game or FMOD: the revs, throttle and
// listening-angle volume curves add up in dB; points join in straight lines (FMOD's curve shapes
// are not read); an instrument's fades are equal-power; autopitch is revs / recorded revs.
export function trackDb(track, rpm, throttle, angle = 0) {
  const v = track.volume;
  return (v.rpms ? line(v.rpms, rpm) : 0) + (v.throttle ? line(v.throttle, throttle) : 0)
    + (v["Event Cone Angle"] ? line(v["Event Cone Angle"], angle) : 0);
}

export function bankMix(tracks, rpm, throttle, angle = 0, muted = new Set()) {
  const out = new Map();
  for (const track of tracks) {
    if (muted.has(track.label)) continue;
    const level = 10 ** (trackDb(track, rpm, throttle, angle) / 20);
    for (const loop of track.loops) {
      if (rpm < loop.start || rpm >= loop.end) continue;
      const fade = loop.fades.reduce((a, curve) => a * Math.sqrt(Math.max(0, line(curve, rpm))), 1);
      if (fade * level > 0.002) out.set(loop, { volume: fade * level, fade, rate: loop.recorded ? rpm / loop.recorded : 1 });
    }
  }
  return out;
}

const line = (points, x) => {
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

// The entries that play for a view: those of that view, plus those whose view is unknown.
export const usable = (entries, view) => entries.filter((e) => e.use && e.rpm > 0 && (view === "any" || e.view === "any" || e.view === view));

// One load group's blend at some revs: the two loops either side, cross-faded at equal power on a
// log scale of revs. Loops with the same revs share their place.
function across(group, rpm, out, share) {
  if (!group.length || share <= 0) return;
  const places = [...new Set(group.map((e) => e.rpm))].sort((a, b) => a - b);
  let lower = 0;
  while (lower + 1 < places.length && places[lower + 1] <= rpm) lower++;
  const upper = Math.min(places.length - 1, lower + 1);
  const t = upper === lower ? 0 : Math.max(0, Math.min(1, Math.log(rpm / places[lower]) / Math.log(places[upper] / places[lower])));
  for (const e of group) {
    let w = 0;
    if (e.rpm === places[lower]) w = upper === lower ? 1 : Math.cos(t * Math.PI / 2);
    else if (e.rpm === places[upper]) w = Math.sin(t * Math.PI / 2);
    if (w > 0) out.set(e, { volume: w * share / Math.sqrt(group.filter((o) => o.rpm === e.rpm).length), rate: rpm / e.rpm });
  }
}

// Map of entry -> {volume, rate}. "any" loops serve both on and off throttle. With only one kind,
// it plays throughout, quieter off the throttle.
export function blend(entries, rpm, throttle) {
  const out = new Map();
  const on = entries.filter((e) => e.load !== "off"), off = entries.filter((e) => e.load !== "on");
  const separate = entries.some((e) => e.load === "off") && entries.some((e) => e.load !== "off");
  if (!separate) across(entries, rpm, out, 0.55 + 0.45 * throttle);
  else if (!on.length || !off.length) across(entries, rpm, out, 1);
  else {
    const both = new Map(), quiet = new Map();
    across(on, rpm, both, Math.sin(throttle * Math.PI / 2));
    across(off, rpm, quiet, Math.cos(throttle * Math.PI / 2));
    for (const [e, v] of quiet) {
      const o = both.get(e);
      both.set(e, o ? { volume: Math.hypot(o.volume, v.volume), rate: v.rate } : v);
    }
    return both;
  }
  return out;
}
