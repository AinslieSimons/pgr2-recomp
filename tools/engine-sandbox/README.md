# Engine sound sandbox

A local web page for trying engine sounds car by car. It is **separate from the game**: nothing here is
compiled into it, and it changes no game files.

```bash
python3 tools/engine-sandbox/server.py
```

Then open <http://127.0.0.1:8765/> and press **Start sound**. Needs Python 3 and your disc image at
`assets/pgr2.iso` (or `--iso <path>`). Add `?mute=1` to the address for a silent test run.

## What you hear

- **Game loops:** your disc's engine loops, each repitched and faded by the car's own two curves
  (read from `<Car>_PCM.dat`). The game also applies engine distortion, filters, 3D position, Doppler and
  reverb, none of which is here. The files hold two sets of loops (A and B). How the game balances them
  (probably with load or exhaust / engine volume) has not been worked out, so you can solo each set.
  "A to B with throttle" is only a guess. Revs 0..1 is the curves' own scale, rpm / 10,000.
- **Synth, detailed (default):** `synth2.js`, using no recorded engine sound. For each cylinder, gas pressure
  escapes through the exhaust valve and the piston pushes out the rest; each has its own runner to a two-way
  collector pipe. Firing time and strength vary, more at idle and off the throttle; unburnt-fuel pops go through
  the pipes. It runs at twice the sample rate, with no automatic volume levelling. A generated impulse response
  (`ir.js`: sports, open, road, none, or a WAV you load) follows. It is not a gas-dynamics simulation.
- **Synth, basic:** the first version (`synth.js`), kept for comparison.

**Tune to this car** (`tune.js`) renders the detailed synth at five rev points, compares its balance of low to
high with the game loops there, and sets a 16-band equaliser and a level that follow the revs. Across the 101
cars with loops, `tunecheck.mjs` measured the average tone difference falling from 6.6 to 2.2 dB at full strength.
That measures tone balance only, **not realism**. It is matched at full throttle, with both loop sets, to the loops
as they are (not as the game's distortion leaves them).

## Taken from Engine Simulator

`engine-sim-audio.js` adapts audio-stage ideas from [engine-sim](https://github.com/ange-yaghi/engine-sim)
(MIT, Copyright 2022 AngeTheGreat; the notice is in the file): per-cylinder pipe delay and 1/length² loudness,
timing jitter, air noise that follows the pulses, a rate-of-change mix, then an impulse response. Its physics
simulation, engine definitions and sound files are **not** used.
[engine-sim-community-edition](https://github.com/Engine-Simulator/engine-sim-community-edition) is not used:
it has no source code or licence, only the Windows app, and says it is not open source.

Revs are the curves' own scale, **rpm / 10,000** (as the game feeds them), so the synth plays at the car's true
pitch. **Redline** sets where the gear run tops out and colours the synth.

**In the game:** the same synth is in the game as Engine Samples > Synth (`src/game/engine_synth*`), where it
gets the sample engines' distortion, filters, reverb and Doppler in place of the sandbox's clean playback. After changing
`synth2.js`, `ir.js` or `tune.js`, change `src/game/engine_synth_core.h` to match, check with `node parity.mjs`, and
with the server running write the cars' tuning again with `node pretune.mjs`.

Use **A** to switch between them at the same revs. The synth's firing pitch follows the engine type and the real rpm; if the engine type guess is
wrong, change it, or move **Pitch (semitones)**.
**Copy settings** gives you a line to keep for a synth sound you like (settings are not saved).

**A car mod's bank** (`fmodbank.py`) plays an Assetto Corsa style FMOD bank with its own engine mix. List the
`.bank` paths, one per line, in `.local/engine-sandbox/mods.txt` (git-ignored), or start the server with
`--mod <path>`; keep `GUIDs.txt` beside the bank. Then choose it under **Car mods** and press **Load bank with
its own mix**, or just press **Mod loops**, which loads the picked bank. It has to be loaded again after the page
is reloaded. Read from `engine_ext` / `engine_int`: the loops on the `rpms` parameter, their rev ranges,
autopitch revs and fades, and each track's volume by revs, throttle and listening angle; each layer can be
switched off. Only plain 16-bit PCM banks are read, in memory; nothing is decrypted or unpacked to disk.
Assumed, not confirmed against FMOD or the game: the volume curves add in dB with straight lines between
points, fades are equal-power, pitch is revs / recorded revs. Not applied: track faders without automation,
effects, distance, and one-shot or randomised sounds (pops, shifts, limiter). The layout was worked out from one
bank: others may not read. On that bank, 61 of 64 loops matched their recorded revs better than five wrong
values (V8 firing harmonics), and the long layers' crossfades keep a steady level.

**A folder of loops** (`modbank.js`) loads a folder of engine loops that have **already been extracted** to audio
files, for example from a car mod. It reads revs, on / off throttle and
inside / outside from each file's name where it can; you can type or change them. It blends neighbouring loops by
revs (equal power), and on and off throttle loops by throttle. This is the sandbox's own blend, not the mod's:
the mod's curves, effects and one-shot sounds aren't read. **Match overall
loudness** applies one gain to the whole set, from the game loops at full throttle. **Guess** estimates revs from
the sound and is often wrong: on detailed-synth loops with known revs it was within 4% for 7 of 24 (8 more were
out by an octave), so nothing is guessed unless you press it. Use **Hear** to check. Not yet tried with a real
mod. The browser remembers file names and your table settings, not audio.

A free download doesn't by itself allow reuse: check each mod's terms (and the game's, for its own files), and
don't commit or share the audio.

**Try your own loops** replaces any of the game's waves with a WAV file of yours, keeping the car's curves.
Loops rendered by another tool can be judged this way.

## Limits

- The engine type, redline and car names in `engines.js` come from general knowledge, not the disc.
  Cars marked "guess" on the page are especially uncertain.
- The wave each curve belongs to is inferred from the record's id. Across the disc, 667 of 1,002 loops'
  strongest pitch agrees with their curve this way, against 383 with the loops shuffled.
- `default`, `F360` and `966Turbo` have no loop records this reader understands: synth only.

## Game data

The server reads the disc image into memory and answers only this machine. It writes no game audio to
disk. Don't commit or share anything saved from it.

## Check

```bash
node tools/engine-sandbox/check.mjs            # basic synth
node tools/engine-sandbox/check-detailed.mjs   # detailed synth
node tools/engine-sandbox/check-mod.mjs        # car-mod importer: names, blend
node tools/engine-sandbox/check-bank.mjs       # listed mod banks; needs the server running
node tools/engine-sandbox/tunecheck.mjs        # tuning on every car; needs the server running
```

Give `check.mjs` a folder (outside the repository, or under `.local/`) to also write a rev-up WAV per engine type.
`PITCH=1` makes `tunecheck.mjs` apply the estimated pitch.
