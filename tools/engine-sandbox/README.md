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
  "A to B with throttle" is only a guess. Revs 0..1 is the curves' own scale; that 1.0 equals the redline
  shown is an assumption.
- **Synth:** `synth.js`, a small procedural engine written for this sandbox, using no samples: firing
  pulses, one exhaust pipe per bank, a muffler, intake noise, turbo or supercharger whine, overrun pops.
  It is not a physics simulation, and it is not the `enginesound` or `engine-sim` projects.

Use **A** to switch between them at the same revs. The synth's pitch comes from the engine type and
redline, so it may not match the game loops' pitch; move **Pitch (semitones)** to line them up.
**Copy settings** gives you a line to keep for a synth sound you like (settings are not saved).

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
node tools/engine-sandbox/check.mjs
```

Renders every engine type without a browser and checks level and firing pitch. Give it a folder (outside
the repository, or under `.local/`) to also write a rev-up WAV per engine type.
