# PGR2 recomp - progress log

Newest first. Each entry: date, what changed, what was learned, what's next.

## 2026-12-05 - audio: race-start "helicopter" and click fixed; heard clean by the user (Mac)
- The burst (every Chicago race start, about 0.5 s, low and chopping): Chicago's train, 4 cars of 5 sounds (18 looping
  voices of Chicago_train.xwb) started while the race loads with their fixed points and the listener both at the origin,
  so the pan law gave each a sound-at-the-head level; the game culls them 0.5 s later (0x124C40 -> Stop). Shown on the
  user's recorded race (replay "burst"): muting that data alone removed it. Fix (src/game/surround.cpp): a fixed point
  sound still at the origin is held silent until placed (PGR2_ORIGIN_SOUNDS=1 to compare). A/B on the long fp drive: no
  other change.
- The click left after it: the ambience stream got its first packets a frame before its volume (-10000), so one 20 ms
  piece played at full level (live recording). SDK: a starting stream waits 32 ms before it is heard.
- Ruled out on the way: 188 Hz floored wheel voices, volumes above 0 dB, the bird stream, engine extras, FX.
- The user: "Clean now". SMOKE can't run on the Mac (not run). Next: merge on the user's word.

## 2026-12-04 - audio: first-person mix heard on the user's 5.1; merged into main (Mac)
- The user, after the focus (floor 0) and the other cars 4 dB up: "better, but still not perfect ... overall things are
  sounding pretty good now and hopefully it's just tweaking". Documented in MACOS.md (5.1 sound).
- Open for tweaking: the other cars' gain (PGR2_OTHER_CARS_DB, 4 dB), the bay / exhaust share (kFront 0.65), the car's
  own centre emitter (always on, spread rear-weighted), the centre +2.9 dB hot in an earlier recording, distortion
  once after a mid-run stereo -> Dolby Digital switch, the Dock launcher stuck at a macOS file-access check.
  SMOKE can't run on the Mac (not run).

## 2026-12-04 - audio: first-person sounds focused toward their direction (Mac; replayed, not yet heard)
- The user, in the hood view of an F355 (mid engine) over Dolby Digital: the engine and a collision reversing into a
  wall came from the rear but also from the front speakers. The game's pan law spreads a close sound: straight behind
  is FL / FR / C 0.23 and BL / BR 0.77, only 10 dB down in front (the recorded drive's pan log).
- src/game/surround.cpp Focus: in view mode 4 each emitter's levels (+0x10, FL FR BL BR C LFE), right after its update,
  are weighted per speaker by 0.1 + 0.9 * max(0, cos(the angle from the sound to the speaker)) and put back to the
  game's power, no speaker above the game's loudest. Replay: behind 0.06 front / 0.82 rear (-23 dB), ahead 0.04 in the
  rear, corners unchanged, no traps. A front engine's bay blend and sounds within 0.25 m untouched; PGR2_FOCUS=0 off.
  (The pan law's output pointers are not the emitter's levels: changing them by offset did nothing.)
- The user: the engine now behind only, but reversing into a wall still in the centre too. The crash is panned at the
  impact point (flags 0x0B, e.g. 2.2 m behind: BL / BR 1.7, front three 0.13 with the 0.1 floor); the floor now 0, so
  nothing behind reaches the front three. The car's centre emitter (point 0,0,0, always sounding, heard 0.1 m behind:
  FL / FR / C 0.49, BL / BR 0.85) left as the game has it: no direction to go by.
- The user: other cars faint in the pack, not distinct behind or passing. The pan log of their race (F355, hood view):
  other cars' engines 0.5 - 0.6 in one speaker at 2 - 6 m, the player's sounds 0.8 - 1.0; and the focus's cap at the
  game's loudest level threw away the power taken from the far speakers. Now: the focus caps at 1 (or the game's
  loudest if more), and in view mode 4 the other cars' engines are 4 dB louder (PGR2_OTHER_CARS_DB, 0 off). Replay: no
  traps; only a few other-car samples within the log's 9 m (power 0.25 -> 0.38 on average, not the same moments).
- Next: the user listens in the hood view. SMOKE can't run on the Mac (not run).

## 2026-12-04 - audio: Dolby Digital 5.1 heard on the user's LG C8 and receiver; merged into main (Mac)
- First run on the TV: Dolby Digital opened, then macOS moved the default output to the built-in speakers (it does so
  for a device one process has taken) and the watcher followed it, so it went TV / speakers every 2 s. Fixed (sdk
  35f687d): the device is held while it is alive and Speakers is Dolby Digital; the default output put back on exit.
- Then heard by the user: "that worked", no appreciable lag. Log: one `audio: Dolby Digital 5.1 on "LG TV" ... 'cac3'
  little endian` line, no reswitch. SMOKE can't run on the Mac (not run); merged on the user's word.
- Open: the centre about +2.9 dB hot in an earlier 5.1 recording; the Dock launcher stuck at a macOS file-access check.

## 2026-12-04 - audio: Dolby Digital 5.1 output on the Mac, the default (built; not heard)
- The user's sound system hangs off an LG C8 by ARC / optical, which carries stereo or a bitstream, never 6 channel
  LPCM (research in the session notes); the user chose Dolby Digital.
- Speakers is now Stereo / Dolby Digital 5.1 / LPCM 5.1 (stored 1 / 0 / 2; "auto" read as Dolby Digital). Dolby
  Digital (sdk mac/audio_out.mm): the default output's AC-3 bitstream format at 48 kHz, hog mode, the stream switched,
  the mixer pulled 1536 frames at a time into audio/ac3.h (640 kbit/s, 1.7 ms a frame here) and IEC 61937 bursts;
  silence encoded while paused; a format listener silences the bursts at once if the stream leaves AC-3 (HDMI
  renegotiated) and the watcher switches it back; hog or format refused: stereo, the device given back, retried after
  10 s; given back at exit. LPCM 5.1 no longer picked by channel count alone (only when set).
- Checked here: the built-in speakers have no AC-3 format, so stereo with the reason logged; LPCM on 2 channels the
  same. The Dolby path itself not run: the TV was not connected. Not per device (one setting). SMOKE can't run on the Mac.
- Next: the user runs `build/audio_probe --ac3 95`, then the game with the TV as the output.

## 2026-12-04 - audio: 5.1 on the Mac, and a front engine ahead of the driver in the hood and bumper views (Mac; not heard in 5.1)
- 5.1 (Mac, SDK audio-surround-51): with 6+ output channels and a speaker setup naming a centre, the six mix bins go to the
  device's channels by that setup (the user's LG TV over HDMI: L1 R2 LFE3 C4 Ls5 Rs6); Recomp > Audio > Speakers
  Auto/Stereo. Heard on the user's receiver; HDMI drops the 8 channel LPCM link now and then (stereo fallback and back in
  about 3 s), being looked at apart.
- Measured from a recorded drive (PGR2_PAN_LOG=1, src/game/surround.cpp): in the hood and bumper views (view mode 4) the
  listener is at the car's centre facing forward and the game already plays each wheel at its corner (front FL / FR,
  rear BL / BR), and collisions and scrapes from where they are. The engine's emitter sits at the back bumper for every
  car (model z +1.9 to +2.3, +z back), so a front-engined car's engine played behind the driver.
- Fix: for a front-engined player car in view mode 4 the pan law (0x12F2F0) is run twice, at the engine bay (z -1.3) and
  where the game has it, and the six levels blended 65 / 35 by power. Mid and rear engines (by car name), other views and
  other sounds unchanged. Replay with every car taken as front engined (PGR2_ENGINE_AT=front): the engine went from
  FL/FR/C 0.10, BL/BR 0.35 to C 0.37, FL/FR 0.16, BL/BR 0.26; no traps. SMOKE can't run on the Mac (not run).
- Next: the user listens in 5.1 in a front-engined car; the centre ran +2.9 dB hot in an earlier 5.1 recording (open).

## 2026-12-03 - audio: Full + Extras audible again, added after the distortion (built; not heard)
- Reported: no extras heard after the crackle fix. The held peak (0.9) was added to the bin before the effect, where the
  saturated loops are about 1.0 rms with peaks near 2: buried.
- The extras are now added after the effect (`EngineSynthExtras`, from `DspEffect`), peak 4x the loops' rms there, at
  most 0.9, so they are neither buried nor clipped; their copy beside the bin raised with it.
- Muted five-demo replay, extras with Smooth: no traps; loops after the effect about 0.2 rms, extras' peaks to 0.9.
- Next: listen.

## 2026-12-02 - audio: crackle and metallic noise in Full + Extras fixed (built; not heard)
- Reported by ear after a race in Full + Extras with Smooth distortion. Cause, measured offline on the extras' path:
  the pops reached 11 to 21 times full scale and were squared off by the guard and the bin's saturation; and Smooth's
  saturation, which drives a block to the loops' layer level, drove the near-silent extras up to 20 times, flattening
  about 60% of the loud blocks.
- Extras now skip that saturation; their level and peak follow the loops (peak at most 0.9, held by turning down, not
  clipping); less impulse response (0.3) and equaliser (0.35) on them; the pops' noise low passed (2.4 kHz, with Synth
  Brightness) and slightly longer (`pop_tone`, off in the sandbox: parity holds); burble pops 1.6x, were 2.5x (also in
  Synth mode); their reverb send 1.4, was 2.
- Muted five-demo replay, extras with Smooth: no traps or non-numbers, engine bin after the effect peaks 0.54.
- Next: listen.

## 2026-12-01 - audio: Full + Extras, and an Audio page in the F1 menu (built; not heard)

- Engine Samples now Console / Full / Full + Extras / Synth (`engine_extras`, `PGR2_ENGINE_EXTRAS=1`). Full + Extras keeps the recorded loops as they are and adds the synth's extras over them: `Params::extras_only` in the core silences the steady engine (firing, intake, valve gear, gear whine, turbo and blower whine) and leaves the lift-off pops, burble bangs, limiter pops, throttle bark and the turbo blow off. In `EngineSynthSource` they are added to the bin (not mixed in place of it), the loops' direct copy stays, and the level is the loops' own (1.5 x clamp(rms / 0.4, 0.4, 1.6)). Standalone: steady rms 0 under power, 0.04 with peaks near 1.0 after lift-off. Level to tune by ear.
- The Game page had 14 rows and the menu shows ten (the rest are cut), so my added audio rows had pushed Reverb, Xbox Live DLC and Language off it. A new Audio page (Mac) holds Doppler, Engine Distortion, Engine Samples, Synth Pops, Pops Echo, Whine, Brightness, Your Engine and Reverb; Game is back to five rows. Elsewhere (landing page full) five of the audio rows follow the game's own on the Game page.
- Checked: a muted demo run with extras on. Not heard.

## 2026-12-01 - audio: lift-off pops and burble much stronger (built; not heard)

User heard no pops or crackles from the player's NSX or F355. Standalone lift-off from 7000 rpm: rms 0.017 plain against 0.0296 with pops, peaks 0.40 against 0.35: too weak and too rare to stand out. Lift-off pops now 2.5x the size and 2x as likely, burble bangs 2.6-4.0 (were 1.2-1.8) and 1.7x as likely, with the burble on (the limiter's pops unchanged). Now rms 0.045, peaks about 1.0. Plain path unchanged (parity). Not heard.

## 2026-12-01 - audio: four cars' engines decided by the game's 2003 date (built; not heard)

User's rule: the model nearest the game's 2003 release, top of its range. S4 the B6 4.2 L V8 (redline 6800); Mini the Cooper S, a supercharged 1.6 L i4 (6800, sc); Elise 111R and Exige S2, the Toyota 2ZZ-GE (8500). `engines.js`, retuned (`node pretune.mjs`), ENGINES.md updated. Spider, CC_VBS and Feroce still unknown.

## 2026-12-01 - audio: engines corrected and retuned; reverb ducking, tall-street tails, cabin sound, per-car grit (built; not heard)

- Engines: F40 and 288 GTO cross-plane, F512 M flat-12 (new layout), Iceni a turbo diesel V8 (new layout and style), KZ1 a two-stroke (new layout: fires every revolution), Clio V6 redline 7000 (`engines.js`); all 103 cars retuned (`node pretune.mjs`, the .inc rewritten; parity passes). ENGINES.md updated.
- Reverb: SDK `FxSource::reverb_scale` lets the synth duck the steady engine's own reverb under a pop (up to 0.6 x the Synth Pops Echo level); streets over 30 m high ring up to 2.4 s (was 1.6) and 4 dB louder at 70 m (`street_reverb.cpp`; shorter streets unchanged).
- Cabin sound: the synth is told the camera's distance from the car (`doppler.cpp`: listener to source), and inside it (under about 3 m; 0 over 5 m, glided) mutes the exhaust (one pole 1800 Hz, 35% quieter) and brings up the intake and machinery (x2.2). The level still follows the loops, so only balance and tone change. Distances not measured in a race: if a view is wrong, the 5 m and 2 m in `Render`.
- Per-car grit: each style's `sat` scales how hard Smooth distortion drives it (modern road 0.7 to kart 1.5); the Console hard clip is the game's own and is not changed.
- Checked: muted five demo run, parity. Not heard.

## 2026-12-01 - audio: effects grouped by style, pops echo in the street, engine reference (built; not heard)

- The style table (`StyleOf`) now also sets intake bark, harshness under load, gear whine, valve gear and whine (turbo or blower) per style; `Params::valve` is new. Supercharged cars' whine x1.3.
- The street answers pops: SDK `FxSource::beside_reverb` (reverb only, at the direct copy's send), and the synth finds its sudden sounds (fast level over 1.5x the slow level) and sends them there at 2x, so pops and barks echo off the facades more than the steady engine does. Setting Synth Pops Echo (Off, Half, Normal, Big; `synth_echo`). Not built: ducking the steady engine's reverb under a pop (needs a per-sound reverb gain), longer tails in tall streets (street_reverb.cpp constants).
- `tools/engine-sandbox/ENGINES.md`: the real engine of each car against the synth's layout, redline and induction, with confidence; the mismatches to fix (F40 and 288 GTO cross-plane, F512 M flat-12, Iceni diesel, KZ1 two-stroke, Clio V6 redline).
- Checked: a muted run of the five demos with the synth on: no traps or non-numbers, each car's style logged. Not heard.

## 2026-12-01 - audio: a more aggressive, more realistic synth (built; not heard)

Core (`engine_synth_core.h`, new `Params`, all off by default so `node parity.mjs` still passes): a fuel cut at the redline (random 30-70 ms cuts, each with a pop of random size, then 20-60 ms of fuel back; not a steady cut), an intake bark when the throttle is thrown open, harsher exhaust under load (`edge`), gear whine and more valve gear noise (`mech`), burble (unburnt fuel banging after lifting off, scaled by how hot the engine was) and a fluttering turbo blow off. Standalone check: finite output; limiter 20 ms level range 0.02-0.07 (plain 0.06-0.08); lift-off level 0.023 against 0.018; direct level at a throttle slam 0.012 against 0.010.
Game (`engine_synth.cpp`): each car's character from its layout, revs and a fixed difference from its name (roughness, growl, sharpness; more pops and burble for turbo and supercharged cars). New settings Synth Pops, Synth Whine, Synth Brightness (Recomp > Game; `synth_pops`, `synth_whine`, `synth_brightness`, percent, applied at once).
Limiter styles per car (`StyleOf` in `engine_synth.cpp`, all 103 cars named): racing, classic, sport, modern road (soft ignition cut, dull flutter), turbo (bangs, anti lag), kart, rotary, high revving four, exotic, V8 muscle, boxer; each sets the cut rate, the firing left in a cut, the pop size, pops and burble. The log line for each car names its style. The groupings are my judgement of how each car would sound, not data.
Not done: cabin perspective (no camera view reaches the audio code yet) and a per-car saturation level (the Smooth distortion's amount is still one value for all cars). Not heard by anyone; the cut-out fix (9d795c0) is also still unheard.

## 2026-12-01 - audio: synth level follows loud loops off the throttle (built; not heard, replay not usable)

User report: the engine sound cut out after unpausing. A muted replay with `PGR2_ENGINE_SYNTH_LOG=2` (per-block gain, mix, loops, synth) showed no mix drop to zero, but at about 247-249 s the game's loops stayed loud (0.65-0.83) while the synth's throttle read 0, so the synth fell to its lift-off level (post-effect about 0.012 against 0.2 before). The level followed the loops only with throttle over 0.7.
Fix (`engine_synth.cpp`): off the throttle, the level also follows the loops, quickly (tau 0.15 s), whenever they are over twice what the synth predicts. Under throttle it is as before (tau 0.5 s). Also seen: the first level after a restart is measured while the loops fade in (7.0 and 5.9 at idle, 1.1 under throttle), not changed.
Not verified: later replays ended after 8 s and 108 s (window closed), so the fix is untested in a replay. Next: the user listens, including after unpausing.

## 2026-12-01 - audio: the synth goes through the sample engines' effects (built; this version not heard)
- The user played an 8 car race on the first version (their saves and settings copied: Smooth distortion, Your Engine
  +9 dB, Street reverb): the other cars sounded good, their own a little quiet, the turbo whine a little synthetic;
  asked that the synth get the samples' distortion, reverb, echo and Doppler. Then: keep the whine, tune it later.
- That session's recordings: no crash or NaN; synth typically within 0.4 dB of the console's bin level on all 8 cars;
  no silent gap in the mix; 290 full-scale samples; one mixer lock hold of 14.7 ms (cause not established; the
  capture was writing on that thread); synth blocks at most 0.34 ms a car. Hitches of 20 and 31 s at loading and many
  of 0.4-3 s in the race were shader compiles (the copied metal cache was dropped by this build's generators).
- What the first version missed: each loop's own low pass (on in 4908 of 4909 listed engine voices), the distortion,
  the loops' direct copy to speakers and reverb (muted, nothing in its place), and Doppler on anything but pitch.
- Now the synth goes into the engine bin **before** the effect (sdk `GameInfo::fx_source`): loudest loop's low pass
  and EQ run on it, Console / Smooth / Off distortion as for the loops (Smooth: one more saturated layer, driven as
  the loudest loop), the direct copy at the senders' levels, and Doppler by playing the whole synth faster or slower.
  Level matched before the effect. The player's synth +3 dB after the effect. Whine kept; 103 cars tuned again.
- Fixed before commit: a dropped sample per block in the Doppler read; Smooth's boost counted twice in level; with
  Smooth, the direct copy taken from the saturated level (a whole run at full scale, -3 dBFS mix).
- Evidence (Mac, muted): parity.mjs passes, Doppler read within 0.0001 of an exact tone at 0.5 to 2x. In-car replay,
  last 100 s, synth against loops: bins before the effect within 0.8 dB; after it, Smooth -0.8..+1.4 dB (the player
  +2.3 with the boost), Console -4.5..-0.6 (player +1.2; the two quietest on bins 15, 16); whole mix within 0.3 dB
  both ways; full scale samples 28 / 25 (Smooth), 101 / 74 (Console). Switching every 5 s and all five demos
  (Smooth) to their ends, no crash or NaN, mixer lock held at most 1.2 ms of 5.33 in the demos.
- Not checked: heard; reverb and Street reverb only by their route (the same FX-in and direct sends), not measured;
  pause, split screen, Windows, smoke.sh. The game's own turbo sounds play beside the synth's whine.
- Next: the user listens; tune the whine.

## 2026-11-30 - audio: the engine synth in the game, every car pre-tuned (built; not heard)
- Asked: port the sandbox's synth to C++ and put it in the game, tuned beforehand for every car (Windows not needed).
  Recomp > Game > Engine Samples now Console / Full / **Synth** (setting engine_synth, off by default,
  `PGR2_ENGINE_SYNTH=1`; Synth changes at once, Console / Full from the next race). `src/game/engine_synth*`;
  main merged into the branch first (sdk c38f193), sdk change on branch engine-synth (sender_dry_level).
- Learned (muted in-car replay, probes and an FX-in capture): engine bin 11 + n is car n's; only that car's engine
  bank sends to it; some engine voices also play dry beside it; the RPM input (audio object +0x310, value +8) is the
  engine's rpm / 10,000. The sandbox had taken revs 1.0 as each car's redline: its synth was off pitch (F355 about 3
  semitones flat). Fixed; tone difference after tuning 3.7 -> 2.2 dB, and the pitch estimate's edge cases 41 -> 0.
- C++ = JavaScript: parity.mjs, 13 engine types, differences over 200 dB under the signal (echo over 130 dB).
  pretune.mjs tuned 103 cars (F360 and 966Turbo as their nearest) into engine_synth_cars.inc: balance numbers, no audio.
  "default" and DLC cars keep the game's sound.
- In game: synth after the console's effect (not through its clip), silent when the loops are, level followed from the
  console's while on throttle; the loops' dry copy faded out. Costs inside the mixer's callback: about 55-75 us a car
  a 256 frame block on this M4 Pro; DSOUND lock held up to 2.0 ms of 5.33 (0.4 without it, one run).
- Evidence (Mac, muted): in-car replay and all five demos with the synth to their ends, 17 car set-ups all tuned, no
  crash, fatal line or NaN; demos' synth level against the console's median -0.3 dB (10th-90th -2.6..+0.4). Capture:
  dry gain 0 while the synth plays. Switching every 5 s (FLIP test): 22 switches a bin, steps and peaks near them no
  larger than elsewhere, after fixing a loud start (level measured on empty pipes; now 150 ms unheard first). In-car
  mix, last 110 s: -16.2 dBFS against -14.4 with the loops; samples at full scale 15 against 110.
- Not checked: heard by anyone; the menu row on screen; pause, split screen, 8 cars, Smooth distortion with it, a
  live race (replays only), Windows, smoke.sh. Known: tuned to the clean loops, so brighter and peakier than the
  distorted engine heard before; the game's per loop low pass and EQ filters do not shape it; engine types are guesses.
- Next: the user listens; tune to the distorted sound if it is too bright.

## 2026-11-30 - Street reverb no longer crashes the game at start (branch audio-player-engine)
- With street_reverb = true in the settings file the game died 0.8 s after starting (SIGSEGV in R32(0x458964) on the
  reverb's thread, two macOS crash reports): the thread's first look, 250 ms in, came before the boot had mapped the
  image. It now waits for GameInfo::loaded (StreetReverbLoaded). A muted start with Street on ran normally.

## 2026-11-30 - audio: Your Engine, the player's engine level (branch audio-player-engine, sdk engine-level)
- The user asked for it (the player's engine a little quiet). Recomp > Game > Your Engine: Console / +3 dB (default) /
  +6 dB / +9 dB (setting player_engine, dB, `PGR2_PLAYER_ENGINE`; at once). Skip Intro moved to the Display page, as
  the Game page's 10 rows were taken.
- SDK: app `sender_level(bin)`, a level for every voice sending to a mix bin, applied to its speaker levels, effect
  sends and reverb send. `PlayerEngineLevel` (src/game/hooks.cpp) raises bin 11, the first car's effect bin, where all
  of the player's engine layers send; in split screen only the first player's.
- Evidence, the in-car recording muted at 0 and +6: bin 11 before its effect +6.0 dB, after it +2.1 (the distortion's
  clip); bins 12-16 within 1 dB; the whole mix +0.9 dB, samples at full scale 49 to 176 in the last 110 s.
  Not heard; scripts/smoke.sh cannot run on macOS.

## 2026-11-30 - audio: the engine cut-out was a NaN in our Doppler smoothing (fixed; branch audio-doppler-nan)
- The user's race with the cut-out logging caught it: from 65.7 s to about 82 s every engine voice sat at 188 Hz with
  curve(+0x6C) normal and every emitter's Doppler factor (+0xC4) NaN (7FC00000); the factors were 0.94-1.08 again after
  the camera changed. The user heard it as heavy distortion in the tunnel: the full PCM loops at 188 Hz grind rather
  than go silent as the ADPCM ones did.
- Cause, `src/game/doppler.cpp`: a closing speed that is not a number (a velocity, most likely the listener's for one
  frame) went into the per-source smoothing even though Measure marked it not ok; `s.v += (NaN - s.v) * ..` then kept
  every source NaN until the next camera cut reset it, and clamping a NaN leaves it NaN.
- Fix: such a reading is left out (logged, at most 20 lines, with both velocities), the smoothing runs only on good
  readings and restarts if it ever holds a NaN, and the factor handed back is always a positive number (1 otherwise).
- Player engine level (the user found it a little quiet): the in-car recording, muted, Engine Samples Console against
  Full, each car's engine bin (11-16) before and after its effect over the last 100 s: equal within 0.4 dB, the whole
  mix within 1 dB. Full samples did not change the levels; the player's bin is the game's own, about 4 dB over the next
  car. No cut-out in either run (no NaN reading logged). Not heard; scripts/smoke.sh cannot run on macOS.
- Next: the user listens; a player engine level setting if still wanted.

## 2026-11-30 - motion blur stage 2: the blur (branch motion-blur, main repo and sdk; merged into main 2026-11-30)
- sdk `MetalBackend::MotionBlur`, after the lens blur (or, with `depth_of_field` 0, after the console's blend), before
  the HUD: each pixel's blur from stage 1's motion (RGBA16F: x, y, view depth, length), the longest in each tile and its
  eight neighbours (tiles of 3% of the picture's height, also the longest blur each way), then McGuire et al's
  depth aware gather, 8 to 16 taps, half of them along the pixel's own motion, jittered by a still noise pattern. Pixels
  with nothing moving near are left as they are.
- Setting `motion_blur` (percent, 100: half of each frame's motion, a 180 degree shutter; 0 off), `PGR2_MOTION_BLUR`,
  Recomp > Display "Motion Blur" (Off / Subtle 50 / Film 100 / Strong 200). On by default.
- Seen in the first two demos, 1280x800, 30 fps lock (14 shots, blur off against on): backgrounds, kerbs and barriers
  smear along their motion; followed cars stay sharp or nearly (a little soft where they move against the camera); no
  bleed at the car silhouettes in the close crops; the logo and HUD untouched. One shot with the console's depth of
  field: blurred as well.
- A car in one shot had hard edged dark patches with the blur on; that moment run twice more each way showed it alike
  off and on, without them: a difference between runs.
- Cost, 2560x1600, MSAA 4x, 60 fps cap, first two demos, replay view frames: GPU mean 15.31 and 15.34 ms off, 18.53 and
  18.45 on with up to 24 taps, 17.89 with up to 16 (one run; kept, no difference seen in a crop). Frames over 18.5 ms:
  8.1% off, 14.0% on. The tap count is only a small part of it; the rest was not broken down (full size motion pass,
  tile passes, a copy, another multisampled resolve).
- Not checked: how it looks in motion (stills only: noise, tile edges, flicker at cuts), the other three demos, night,
  a replay of the user's, pause, the menu row on screen, Subtle and Strong, cost at other sizes, Windows, smoke.sh.
  As in stage 1, no blur in views without the depth of field; wheels, smoke, glass, reflections and shadows under cars
  take the motion of whatever their pixel's depth says (a car's shadow smears with the road).
- The user watched a demo with it on (2560x1600, 60 fps cap) and asked for the merge, optimising later. That launch
  first crashed once in the street reverb thread (`street_reverb` on: guest memory read at 0x458964 during startup);
  a second launch with it off ran. Not fixed here.
- Merged with main (Engine Samples): built, one muted demo run to pad read 3500 with the blur on. `scripts/smoke.sh`
  (the Linux harness) not run on the Mac.
- Next: cheaper passes; stage 3, the other replay views.

## 2026-11-30 - motion blur stage 1: each pixel's motion, shown (branch motion-blur, main repo and sdk; no blur yet; merged into main 2026-11-30)
- `src/game/motion.cpp`: at the camera's depth of field draw, the camera's view (+0xF0) and projection (+0x130, kept
  for the last frame too: the TV cameras zoom while standing still) and each car's rows (+0x14) give a view to view
  matrix for what stands still and one for each car (sdk `gpu::MotionSet`). A pixel is a car's where, taken from its
  depth into the car's frame, it lies within 1.15 m across, -0.6 to 1.25 up, 2.8 along, but not below 0 and facing up
  (the road under it; raising the box's floor alone left the road in). Over 8 m or 20 degrees in a frame is a cut:
  no motion (the 14 logged in a two demo run were all 87 m or more, or a turn well past it).
- `PGR2_MOTION_DEBUG` (in place of the lens blur): 1 colours (hue the way, strength the length), 2 cars tinted, 3 / 4
  the last picture carried over against this one. `PGR2_MOTION_BOX="half_x low high half_z road"`, `PGR2_MOTION_LOG=1`.
- Measured on 14 shots of the first two demos, 30 fps lock, mean luma difference of 255 (clipped at 64; HUD areas left
  out): standing scenery 3.88 carried over, 8.83 as it was. Car pixels 4.93 carried over, 13.33 by the camera's motion
  alone (8.04 as it was, in the other run): worse than not moving, since the cameras follow the cars.
- Seen: cars whole in the 14 shots (mirrors, spoilers, wheels), no road with them; thin slivers under some bumpers
  count as scenery. Followed cars come out nearly still, the scenery streaming past.
- Not covered or not checked: views without the depth of field (the sample hangs on its draw), the other three demos,
  night, a replay of the user's, cars close together or touching, walls or posts inside a box, wheel spin, smoke,
  glass, reflections, shadows under cars, 60 fps, cost. depth_of_field 0 still samples when a debug view is on.
- Next: stage 2, the blur (velocity, tile maximum, a depth aware gather; a shutter setting), after the depth of field.

## 2026-11-30 - tools: sandbox, silent "Mod loops" fixed
- Reported: mod loops don't work with Run through the gears. The user's open page had Mod loops selected and the run
  going with no mod loaded (a reload had cleared it), and nothing said so. With the bank loaded the run worked with
  real clicks (gears 1-6, sound throughout, no errors).
- Now Mod loops loads the listed bank itself, with a status line by the buttons. Also fixed: several asks for sound
  at once (a held Space) could make several audio engines. Muted checks only; not heard.

## 2026-11-30 - tools: sandbox plays a car mod's FMOD bank with its own mix (not heard)
- Asked: try a downloaded Assetto Corsa F355 pack. Its bank is unencrypted FSB5 PCM16 (89 sounds). The engine
  layers are named F458, so probably not 355 recordings. Its ui description says "Decrypted by ACTK" (apparently
  about the car data, which the reader does not touch); the audio's origin and licence are unknown. Local test only:
  nothing from it is in git, and the path is in the git-ignored `.local/engine-sandbox/mods.txt`.
- `fmodbank.py` reads placement, autopitch revs, fades and track volume curves for engine_ext / engine_int; the page
  plays them (11 layers / 93 loops outside, 10 / 80 inside), layers switchable. Curve combination assumed.
- Evidence: check-bank.mjs passes (steady fade power in the long layers); 61 of 64 loops fit their recorded revs
  better than 5 wrong values; muted browser run loads 66 sounds in 1.7 s, no console errors. Nobody has listened.

## 2026-11-30 - tools: sandbox car-mod loop importer; revs and throttle sliders fixed (not heard)
- Asked: an importer for car-mod engine sounds. `tools/engine-sandbox` takes a folder of already-extracted loops
  (no bank unpacking), reads revs / throttle / view from names, has a table to correct them, and blends them itself
  (`modbank.js`, check-mod.mjs). Revs guessing is a button only: 7 of 24 right on synth loops of known revs.
- Fixed: since 94f4015 the Revs and Throttle sliders snapped back on every drag (the slider was redrawn before its
  value was read). Found by this run's test; checked now with real mouse click and drag in the built-in browser.
- Evidence (muted): stand-in files rendered by the synth in the page: naming, view filter, on / off throttle, row
  buttons, remembered settings, remove, no console errors. Not tried with a real mod; nobody has listened.

## 2026-11-30 - tools: sandbox synth v2, per-car tuning, Engine Simulator audio stages (not heard)
- Asked: better synth (core, then tuning per car), and elements from Engine-Simulator/engine-sim-community-edition.
  That repo has no source and no licence (the Windows app only; says it is not open source): nothing taken. Taken
  from the original ange-yaghi/engine-sim (MIT, 85f7c3b, notice in `engine-sim-audio.js`): runner delay and 1/L^2,
  jitter, multiplicative air noise, derivative mix, impulse response. Not its solver, engines or WAVs (no origin
  for the WAVs found; none downloaded).
- New default `synth2.js` (per-cylinder blow-down and runners, two-way collectors, firing variation, 2x rate, no
  leveller), generated impulse responses or the user's WAV, `tune.js` (16-band EQ and level by revs against the
  game loops). The old synth stays selectable. Pitch estimate is a manual button (41 of 101 at its search edge).
- Evidence: check-detailed.mjs passes 13 engine types; tunecheck.mjs on 101 cars: tone difference 7.5 -> 3.7 dB
  measured (2.7 with estimated pitch), no car worse; muted browser run: controls work, no console errors, tuned
  level near the game loops'. Tone balance only; nobody has listened.

## 2026-11-30 - tools: engine sound sandbox (separate from the game; not heard)
- Asked: a sandbox to try engine sounds on the game's cars, apart from the game code. `tools/engine-sandbox`
  (README there): `python3 tools/engine-sandbox/server.py`, then http://127.0.0.1:8765/. Nothing in the build uses it.
- Per car it plays the disc's loops with their own pitch and volume curves (read from the ISO in memory; no game audio
  written), or a new sample-free synth with guessed engine type and redline, and takes the user's own WAV loops.
- Learned: an engine record in `_PCM.dat` is 0xBC bytes (bank name, wave id, 2-point pitch curve at +0x50, 8-point
  volume curve at +0x6C); wave = id - the bank's lowest id (+1 for GT40_2002 and Mustang, whose extra ADPCM wave comes
  first; judged by pitch). Disc-wide, 667 of 1,002 loops' strongest pitch fits their curve this way, 383 shuffled.
- Corrects the entry below, by that mapping: the single ADPCM wave in Mini, CC_VBS, GT40_2002, Mustang, SL55,
  SVT_Lightning and XKR is not one the engine records use. Of the records, only RX7's are ADPCM.
- Checked: `node tools/engine-sandbox/check.mjs` (13 engine types: level, firing pitch); in the built-in browser, muted,
  all 104 cars loaded (default, F360, 966Turbo have no records read: synth only), source switch, own-WAV replace and
  restore, drive keys. Not heard, and not compared with the in-game sound.

## 2026-11-30 - Engine Samples merged into main (not pushed)
- The user asked. Main (camera blur, engine cut-out watch; sdk 076344a) merged into the branch, both Display page rows
  kept; the in-car recording muted on the merged build ran to its end, every car's full bank loaded, no failed read,
  crash or fatal line. Main fast-forwarded and its Mac build made. The demos were not rerun after the merge.
  scripts/smoke.sh cannot run on macOS.

## 2026-11-30 - audio: uncompressed engines for every car (Engine Samples; built, not heard)
- Asked: before merging, uncompressed by default for all cars, with more memory if needed. Engine Samples: Full (the
  default) now covers every car in races, split screen, replays and demos; replaces the player-only rule below.
- `src/game/sound_banks.cpp`, in the race's car loop: a plain definition becomes `_PCM`. An `_AI` definition is kept
  and its bank name changed to the full bank's (0x1309C0, before the search by name, so cars share one copy) where the
  two banks hold the same loops in the same slots: 81 of the disc's 104 cars, 78 banks. The other 23 take `_PCM`, made
  for the full bank: 966Turbo BentleyGT Boxster Caterham7 Civic default E_Type F250 F550 F575 Feroce FocusRS GolfR32
  GT1 GT3 Integra KZ1 RS6 S2000 S7R Vanquish XLR Z4 (loops reordered or replaced in some; others only a weak match,
  8-18 dB). DLC cars also take `_PCM`.
- The match: every pair decoded and compared in memory, the stretch to whole ADPCM blocks undone; "same" is equal wave
  counts, every loop 20 dB or better and lengths within 64 samples.
- The disc has no uncompressed RX7: RX7.xwb is itself 10 ADPCM loops. Mini, CC_VBS, GT40_2002, Mustang, SL55,
  SVT_Lightning and XKR have one ADPCM loop each in the full bank.
- Memory: about 1.1 MB more for each car model; no allowance changed. The banks go on the title's heap (virtual
  memory), which the runtime does not hold to 64 MB. MmQueryStatistics' count read 29 MB free at boot and 0 KB at race
  load already before any car's bank, so the title sees the same 0 (the log now gives the count with each bank).
- Evidence (Mac, muted): the in-car recording (6 cars) and the five demos, each to its end, no crash, fatal line,
  failed bank read or mixer warning. Every engine bank loaded was the full one (RX7 aside); the demos had both rules
  (S2000 and Integra took _PCM, Supra_AI kept). The drive's racing minute: -14.6 dBFS RMS, as with Console.
- Not checked: heard by anyone; the 23 cars' sound as computer cars (the _PCM definition is the one the console uses
  for them only in small replays); DLC cars; split screen; an 8 car field; a long session's memory; the menu rows on
  screen; Console after this change; Windows. scripts/smoke.sh cannot run on macOS.
- Next: the user compares Console and Full by ear.

## 2026-11-30 - audio: the player's full engine bank in big races (Engine Samples; built, not heard)
- Recomp > Game > Engine Samples: Console / Full (setting full_engine_sound, `PGR2_FULL_ENGINE`; default Full; from
  the next race). Full: in single player (0x383814 = 1) the car loop's definition for the player is `_PCM` whatever the
  field, the game's own choice below 5 cars. `src/game/sound_banks.cpp` (was sound_bank_log.cpp) appends it to the
  object's copy of the name, for the car loop's call alone (return 0x12BB64). Split screen, replays, demos and the
  other cars unchanged. Pause in Background moved to the Display page (the Game page holds 10 rows).
- Evidence (Mac, the in-car recording muted, 6 cars, once each way, both to its end, no crash or fatal line): on, F246_PCM
  and F246.xwb (10 PCM, 1479322 bytes of wave data, no failed read); off, F246 and F246_AI.xwb (10 ADPCM, 416052).
  So 1.06 MB more. The recorded mix's racing minute: -14.6 dBFS RMS both ways, 5 s windows within 1 dB (radio and all
  sounds, so it only shows nothing went missing).
- How much differs (decoded in memory, F246, F355, Enzo, 30 loops): the ADPCM loops are the same recordings, stretched
  by up to 32 samples to fill whole 64 sample blocks; with the stretch undone, the difference is 27 to 50 dB under the
  loop. So expect a small difference by ear, perhaps none through the distortion.
- Not checked: heard by anyone; the menu rows on screen; a race of 4 cars or fewer; DLC cars; split screen; a replay;
  Windows. scripts/smoke.sh cannot run on macOS.
- Next: the user compares Engine Samples Console and Full by ear.

## 2026-11-30 - audio: which engine banks a race loads, logged (branch claude/engine-sound-study-adf84e)
- Asked after a study of replacing the engine sounds. `src/game/sound_bank_log.cpp`, logging only, always on: each sound
  definition (0x11D670) with its car slot, the slot's type and the two counts 0x12BA27 chooses by, and each wave bank
  read from disc with its PCM and ADPCM wave counts (0x130740). A bank still loaded is not logged again.
- Mac, muted, input recordings. A driven race (6 cars, 0x383814 = 1): **the player's F246 loaded the plain definition
  and F246_AI.xwb, all ADPCM**, as the other five did. So in a full race every engine is compressed. Demo replays
  (0x383814 = 0): 6 cars all _AI banks; Chicago (1 car) plain, ADPCM; Florence (2 cars) the player's slot plain, ADPCM,
  the other car Mini_PCM with Mini.xwb (9 PCM, 1 ADPCM). All match 0x12BA27 as read. 0x2973A0 matched the number of
  car definitions each time (6, 2, 1).
- The demos run stopped in the fourth replay (the log: "the window closed", exit 0; not by the script, cause not
  known), so Barcelona was not logged. The in-car recording ran to its end; no crash or fatal line in either log.
  scripts/smoke.sh cannot run on macOS. Windows not built.
- Not seen yet: a driven race of 4 cars or fewer (by the code the player gets _PCM and the full bank).
- Next: if wanted, give the player's car the full bank in bigger fields too (about 1.1 MB more for one car).

## 2026-11-30 - replay blur as a camera lens (branch camera-dof, main repo and sdk; Metal; merged into main 2026-11-30)
- The console's replay blur (0x17FF36 -> 0x8C160): the frame shrunk to 320x240 without looking at depth (0x8B7E0),
  blended back by the depth buffer. A sharp car's colour so gets into the background around it: a halo.
- `depth_of_field` (1 by default, 0 the console's; Recomp > Display "Replay Blur": Console / Camera Soft / Camera /
  Camera Strong; `dof_strength`). `src/game/lens_blur.cpp` marks 0x8C160's two draws by `gpu::State::pass_tag` bits
  16-20, only when it returns to 0x17FFFA (the camera's draw; the pause and menu blurs stay). The shrink is left out;
  the blend becomes sdk `DrawAdjust::lens` (`metal.mm` LensBlur): half size colour and blur size, a disc of up to 64
  taps that never takes a sharp colour into the background, an edge aware blend onto the frame.
- Its depths are 0x8C160's arguments, the W-buffer's own 0..1 of the far plane (checked with `PGR2_DOF_DEBUG=1`).
  In the first two demos the sharp range ran from about 1 m to about twice the target's distance. Blur size behind:
  2 (1 - far / z), the widest from twice far; in front near / z - 1; widest radius 1.2% of the height.
- Fixed on the way: after `RefreshMs`'s blit the pass stayed open with no resolve, and the logo and HUD drawn next
  never reached the frame (sdk: it ends its encoder).
- Checked: the first two demos, muted. At a 30 fps lock, 1280x800: no halo round the yellow car where the console's
  has one; HUD and logo as before. The last change (fewer taps where nothing is blurred in front) left shots 1 and 2
  alike (under 0.1% of pixels over 8 of 255); shots 3 and 4 caught the camera elsewhere and were compared by eye.
- GPU at 2560x1600, MSAA 4x, 60 fps, viewer mode 2, two pairs, console / camera: 15.62 / 15.50 and 15.44 / 15.27 ms
  mean (before that last change the camera blur cost 0.4 ms more). At 1280x800, before it: no difference seen.
- Not checked: the other three demos, a player's own replay, the pause and menu blur on screen, the menu row, the
  Soft and Strong strengths, a foreground blur in view, shimmer in motion (stills only), borderless at the display's
  size, Windows build, smoke.sh. Test files in `.local/replay` (short.pad: the first two demos).
- Next: the user's look at it in motion; then per pixel motion blur if wanted (camera and cars; not started).

## 2026-11-30 - audio: mixer lock (T9) and the engine cut-out caught (branch audio-cutout-t9, sdk audio-cutout-t9)
- T9 measured (sdk dsound, XBE_DSOUND_LOG every 5 s): in a full race a 1024 frame block held g_lock 2.2 ms; the
  title's calls (about 15000 a second) waited up to 2.5 ms, about 1 ms a block in all, though they hold it only
  microseconds themselves. Blocks are now mixed in 256 frame pieces (XBE_DSOUND_PIECE, 0 the old way) and a call
  waiting at a piece's end goes first (it lost the race for the lock otherwise): the longest wait 0.66 ms. The
  snapshot rework and the per-sample "cheap wins" are not needed (HostPtr is an add, assign does not allocate).
  Muted recorded race (race.pad) played through; not yet listened to on its own.
- The cut-out, caught by a new always-on watch (sdk dsound: an FX-in bin fed but unheard for 0.3 s logs why and the
  voices' state): in the user's chase cam race (two cut-outs, about 15 s and 28 s in) every car's engine voices, all
  six FX-in bins at once, were set by the game to 188 Hz (DSBFREQUENCY_MIN), for 2.5-9 s, back on a camera change.
  The voice update 0x123910 gives SetFrequency the wave's rate x a multiplier, raised to 188 when below (0x124178):
  the multiplier = curve(+0x6C, kept at +0x9C) x the emitter's Doppler factor (+0x54 -> +0xC4) x curve(+0x74), so
  one of these went to about 0 or not a number for every car together. src/game/engine_pitch.cpp (always on, a
  line only when a voice reaches or leaves the floor) logs the parts. The next race (with PGR2_DOPPLER_LOG) did not
  cut out, so not yet known which part; Doppler is suspected (it alone depends on the camera), not shown.
- Next: the logging stays in, so the next cut-out in normal play names the part; then fix it.

## 2026-11-29 - audio: the filter's parametric EQ (T4; branch reverb-trace, sdk street-reverb; built, not heard)
- 0x126F80 builds PGR2's DSFILTERDESC from a sound's own settings (copied at 0x122B80): flags bit 0 the DLS2 low
  pass (mode 1), bit 1 the EQ (mode 2), both mode 3; EQ centre in coefficient 2 (the FC form), gain in 3 (16383 g,
  or 0xC000 - 8192 g below 0), the Q coefficient int(Q). sdk dsound SetFilter now runs it: a state variable band pass
  added at 1 + G at the centre, G the gain word as a signed 2.14 fraction, gliding like the low pass, fading 5 ms.
  The APU's own curve is undocumented, so this is a stand-in. PGR2's one use (two sounds): +4.1 dB at 300 Hz, Q 1
  (checked offline: +2.8 dB at 200 and 450 Hz, flat by 3 kHz).
- Next: nothing unless it is heard wrong; XBE_DSOUND_NO_FILTER=1 still turns both sections off to compare.

## 2026-11-29 - audio: Street reverb tuned by ear (heard, good)
- Echoes 10 dB up (kReflGain 6), the near facade's first echo hard to its side and the far one 4 dB under it, the
  far ear 0.6 ms later (sdk reverb: a time between the ears per tap); tails 0.4-1.6 s in streets (quieter), 2.5-3.5 s
  under a ceiling; each bounce darker (a one pole high cut per tap) and the ceiling bounces off the even spacing (it
  rang metallic). The user: louder echoes and the side heard, the underpass good.
- A chase cam engine cut out once on a final lap, back on a view change; not caught in a logged run (bin 11's
  capture had no gap in the race). Open: a logged run that catches it.

## 2026-11-29 - audio: Street reverb (branch reverb-trace, sdk street-reverb; the first version)
- Two logged races (PGR2_REVERB_LOG, PGR2_STREET_LOG; the second with the user's save copied into this build's hdd):
  the game's zone byte (M+0xBE0) stayed 0x45 and t 0 throughout, presets 1/3, through an underpass too: PGR2's race
  reverb is one preset wherever the car is. The probe read narrow streets at 23-30 m with facades 17-66 m high,
  avenues 43-53 m, the waterfront open to one side, the underpass's ceiling 3.2 m with no sky; 96 us median, 0.5 ms
  at most. The CPU triangle store (sdk gpu/world_geometry) held 530-610k triangles by the race's end.
- Recomp > Game > Reverb: Console / Street (setting street_reverb; Race HUD moved to Display to make room).
  src/game/street_reverb.cpp: the probe 4 a second, smoothed, reset on a camera cut; the images of the sound between
  the facades (first reflections, then flutter, let out by open sky) and between road and ceiling, panned by the
  camera's right vector; a tail 0.4-1.6 s by how enclosed and tall the street is, 1.2-2.2 s under a ceiling. Into
  the host reverb's new street mode (sdk audio::Reverb::SetStreet, app reverb_street).
- Next: the user listens (Street against Console: narrow streets, the waterfront, the underpass). Tune kReflGain,
  kWallLoss, the tail mapping; check the pan side.

## 2026-11-28 - audio: the reverb blend traced (T7) and a street-shaped reverb designed (branch reverb-trace; docs only)
- Code only. The race reverb is the game's preset 1 (street) to 4 (enclosed) in eighths, from a 3 bit value per
  viewport at the audio manager +0xBE0 (bits 3-5), set somewhere from the track data, not from geometry. FINDINGS
  "Sound" has the chain.
- Design for a reverb shaped by the street (`.local/research/street-reverb.md`): a portable CPU store of the city's
  triangles (gpu::DrawTriangles and PGR2's city-draw test, as the Metal baked AO collects them), a probe from the
  listener (façade distances, heights, ceiling, sky view), early reflections and flutter echo placed by the façades, a
  late decay from the street's width and height, in a geometry mode of audio::Reverb behind a Reverb setting.
- Next: one logged run of M+0xBE0 and t (tunnel, street, open), then the geometry store.

## 2026-11-28 - audio: Smooth engine distortion (branch smooth-fx, sdk smooth-fx; heard, good)
- Recomp > Game > Engine Distortion is now Off / Console / Smooth (settings engine_distortion,
  engine_distortion_smooth; `PGR2_DSP_FX=2` Smooth). Smooth is not the console's: each engine layer alone (the new
  `app::GameInfo::fx_send`) gets biquad 1 and a soft, uneven saturation (tanh(12 u + 0.25) - tanh(0.25)) at twice the
  rate with a 15 tap half band down; the summed bin then g, biquad 2 and the half, as the console.
- Offline (`python`, three band-limited saw layers at the capture's pitches and drive): the console's clip leaves -9 dB
  of the output off the layers' harmonics (the tones between layers: the crackle), Smooth -51 dB; Smooth's level
  between drive 8 (-2.5 dB) and 16 (+1.6 dB) against Console, so 12.
- Heard (the user, 2026-11-28): Smooth liked. In a 6 car race the engines first went silent in Smooth only: its layer
  biquad 1 was unbounded, unlike the DSP's saturated stores (and Sat let NaN through). Saturated as the DSP does, NaN
  made 0, a runaway layer restarted and logged, and the SDK leaves a non-finite FX-in block out of the mix. Rerun: the
  6 engines carried signal all race (2-3 layers each, output peaks 0.06-0.41, 2-3% silent blocks), no runaway logged.

## 2026-11-28 - audio: the engine fuzz measured (branch resample; capture tools)
- The user heard a slight fuzz on the distorted engine, the same with Hermite and linear resampling, worse in external
  views. A capture (`XBE_DSOUND_FX_WAV`, `PGR2_DSP_LOG`, `XBE_AUDIO_WAV`; `.local/dsp/tools/fx_capture.py`) of a race,
  external view then bumper from 30 s: no step at the mixer's block edges (3 of 3180 large steps, the same share as
  anywhere), energy above 12 kHz -49 dB of all (not aliasing), the clip driven alike in both views (35-57% of samples,
  peak into it 0.15-0.19), the mix's peak -1.3 dBFS. What changes is the game's own level for the FX-in voice: 0.37-0.43
  in the external view, 0.20-0.26 in the bumper view, while the engine voices' clean copy stays at 0.06-0.11. So the
  fuzz is the DSP's hard clip itself, louder outside the car because the game makes the distorted voice louder there.
  Not checked against a console: the drive depends on reading SetMixBinHeadroom 2 as a quarter.
- The capture's camera field (manager +0xBA8) read 0 throughout: not the view; fix the address before using it.

## 2026-11-28 - audio: 4 point Hermite resampling (branch resample, sdk resample; built, not heard)
- T3. sdk dsound.cpp: every voice's sample between two frames is a Catmull-Rom cubic through the frames either side
  instead of a straight line, fetched across stream packets and loop ends by the same rules as the next frame (a
  stream keeps its finished packet's last sample). Offline, a tone pitched up 1.6x: interpolation error -36 to
  -60 dB at 3 kHz, -24 to -40 at 6 kHz. `XBE_DSOUND_LINEAR=1` the old line.
- Next: the user listens (engine at high revs, with Engine Distortion on: less fuzz expected), then merge.

## 2026-11-28 - audio: engines through their FX-in voices with the distortion (branch fx-in, sdk fx-in; merged into main)
- T6 stage C. sdk dsound.cpp: an FX-in buffer (flags 0x100000) plays its input bin; voices' sends to such a bin go
  into the bin's block (with its SetMixBinHeadroom) instead of the dry fallback; the image's in-place effect runs
  through the new `app::GameInfo::dsp_effect`; the FX-in voice mixes the block through its own levels (the game's
  per-car panning) and reverb send. The image's state and SetEffectData's words are kept. `src/game/dsp_effects.cpp`:
  effects 0-7 as the DSP code does them (filter, 16x hard clip, gain g, filter, half). `XBE_DSOUND_NO_FX=1` the old
  routing, `PGR2_DSP_FX=0` the new routing without the distortion.
- Evidence: the log lists effects 0-7 working bins 11-18 in place, and in a 3 car race one FX-in buffer (bin 11,
  most likely the player's car). The user listened on 2026-11-28: no more engine cut-outs in external views, the
  engine grittier with the distortion, a very slight fuzz that is likely the clip itself (linear resampling into a
  hard clip may add to it: T3). Recomp > Game > Engine Distortion (setting engine_distortion) switches it at once.
  SMOKE OK not run (the harness does not build on the Mac).
- Open: the race radio's route on the console; whether other cars get FX-in voices in a full field.
## 2026-11-28 - chicago-flag merged into main
- The user, after driving the test build: "yes this looks good, merge the changes". Main had moved (the audio entries
  below), so main was merged into the branch in both repositories first (SDK 508af19), then main fast-forwarded.
- On the merged build, the five demos muted with the flag's picture and Flag Animation on: played to the recording's
  end, no crash or fatal line, the picture loaded at the third area; the ten screenshots looked at small, nothing broken
  seen. Not compared pixel for pixel. scripts/smoke.sh cannot run on macOS. Not pushed.
- The Dock app's build has the picture in build/macapp/textures (tools/flags/chicago_flag.py, --scale 4).

## 2026-11-28 - Flag Animation setting: flags wave at any distance (branch chicago-flag)
- The user saw far flags stiff and level until the car came near, and asked for a setting after the cause was found
  (FINDINGS.md, "When the hanging flags wave"). `src/game/flags.cpp`: the draw (0x3DD90) leaves each flag's step byte set.
  The step calls rand(), so a step the console would not make runs on a seed of the flags' own and the game's is put back.
- Setting: Options > General Options > Recomp > Performance > Flag Animation (Console, Always; default Always),
  `flags_always_wave`, `PGR2_FLAGS_ALWAYS_WAVE`. On Performance because Detail's 10 rows are taken.
- Measured (temporary timing, muted demo input up to read 9900, one run each): the Chicago load's 41 flags all stepped
  every update with it on, 0 to 5 a window's average with it off; the step's time on the game thread 0.52 to 0.70 ms a
  update mean on (worst 0.86), 0.007 to 0.059 off. A load with 12 flags: about 0.12 to 0.22 ms on. A first version took a
  flag drawn twice a frame for the console's own and lent it no seed; fixed and the on run repeated.
- Not checked: the menu row on screen, the far flags by eye, that the game's rand() sequence is unchanged (by the code
  only), the full five demos, frame rate, other cities beyond these loads, Windows.

## 2026-11-28 - the Chicago flag's folds made stronger (branch chicago-flag)
- The user after driving past it: "the flags looked okay, they didn't have any folds or shadows on them". The script's two
  soft waves are now broad folds and six creases, each a shadow beside a lit ridge; blue toned down. In the script's own
  picture the white runs 0.86 to 1.11 of its median (the disc's Chicago flag 0.87 to 1.11). `--folds` sets the strength
  (0 flat, 1 default).
- Checked: the picture beside the disc's flags, and a muted Chicago demo run loaded it (read 9830). The replay's blur
  hides the creases there, so how they look in game is not checked.

## 2026-11-27 - Chicago flag in place of the American one, through a texture folder (branch chicago-flag; merged into main 2026-11-28)
- Asked: find Chicago's American flag textures and try the city flag instead. One texture (FINDINGS.md, "Textures on the
  disc and the hanging flags"); every Chicago city texture was looked at on contact sheets.
- SDK (branch chicago-flag): `textures/<hash>.tga` beside the executable (XBE_TEXTURE_DIR: elsewhere) replaces the 2D
  texture whose level 0 has that gpu::TextureHash, through the existing gpu::Replacement. Off without the folder. Metal
  only; the D3D backends do not call gpu::OfferPackPicture.
- `tools/flags/chicago_flag.py <folder> [--scale 4]` draws the flag (computed; no artwork, nothing from the game).
- Checked, muted, on the Chicago demo: the hash worked out from the disc matched at the Chicago load; at read 9830 the two
  flags beside the disc's Chicago flag are American without the folder and the new one with it (scale 4). The replay
  camera's depth of field blurs them there: stripes seen, stars not made out. The same input stopped after Chicago.
- Not checked: a sharp or close view, a race, night and overcast in game, the other four demos, frame time, Windows.
- Next: the user's look at it; then whether to merge.

## 2026-11-28 - audio: how the engines reach the speakers on the console (branch dsp-read; docs only)
- Code only. Each engine slot has an FX-in buffer (0x122CC0: flags 0x100000, input mix bin 11 + n) whose update
  (0x122F50) sets the car's panned speaker levels, volume and reverb send each tick. The console's engine sound is
  engine voices -> bin 11 + n -> distortion effect n -> that FX-in voice -> speakers. The HLE makes FX-in buffers
  silent voices with no data and plays the sends dry instead, so the engines lose the game's own panning and level,
  and the dry fallback switches as the source voices' own speaker bins move (a likely cause of engines cutting in
  and out in some views). Bins 27-30 are Xbox Live voice (8 kHz). The race radio's route is still open.
- Next (T6 stage C): an FX-in voice plays the processed block of its input bin through its own levels; effects 0-7
  in the host mixer from the SetEffectData words; the send fallback dropped for bins with an FX-in voice.

## 2026-11-28 - audio: the DSP effects image decrypted and read (branch dsp-read; docs only)
- T6 stages A and B of the audio plan, code only, no runs. `6WayDistortion.bin` decrypts with dsound's own scheme
  (a 64 bit LFSR from a fixed key, a per-effect seed table): every word then has a zero top byte and disassembles as
  DSP56300. The GP kernel (XBE 0x1F6FC0, plain) loads code to P:0x171 and state to X:0x80 and calls the chain.
  Local tools (`.local/dsp/tools`: an XISO reader, the decryptor, a fresh DSP56300 disassembler); no data committed.
- Read: effects 0-7 are filter, hard clip (16x, then gain g), filter, at a fixed level of about g/2; 8 is a level
  meter (not the radio); 10 the cross talk canceller; 11-14 capture bins 27-30 to host memory; 9 the I3DL2 reverb.
  FINDINGS "Sound" has the detail.
- Open, needed before porting (stage C): how the engines' processed bins (11-18) reach the speakers. Nothing in the
  image or kernel mixes them in; the kernel DMAs bins 11-30 to host memory every frame, so look for a buffer that
  plays that memory (FX-in) and its level.

## 2026-11-28 - audio: pitch glides across a mixer block (branch freq-glide, sdk freq-glide; merged into main)
- The game sets voice frequencies at 50 Hz; the mixer applied a new one at the next 1024 frame block, so engine
  revs and Doppler moved in ~21 ms steps (levels already glided). sdk `runtime/xdk/dsound.cpp`: `Voice::step_was`,
  and `Render` glides from it to the new step across the block. A fresh voice, a SetFormat / SetBufferData, or a
  jump past an octave starts at the new step. `XBE_DSOUND_NO_GLIDE=1` gives the old behaviour.
- Evidence: the Mac app builds; the user listened to a race on 2026-11-28 and it sounds good. SMOKE OK not run
  (the harness does not build on the Mac), as for the Doppler change.
- Still open: the race pad WAV check with and without the glide (smooth pitch line, click count unchanged).


## 2026-11-27 - object distance setting, 300% by default (branch object-distance, merged into main)
- The user saw small trackside objects (barrier supports, posts, signs) pop in close to the camera. Cause: each placed
  object model's own draw distance in the city pak (75 m for most small props), cut with no fade at 0x11A543; the
  original game's behaviour as far as its code and data go, not compared with console footage (FINDINGS.md, "Level of
  detail"). The Draw Distance option does not reach it.
- The user drove a 300% test build and reported: "i noticed no pop in or performance issues". Asked for it as a setting
  under Detail, default 300%, committed and merged.
- Setting: Options > General Options > Recomp > Detail > Object Distance (Console, 150%, 200%, 300%, 400%), `object_distance_percent`
  (100 to 400), `PGR2_OBJECT_DISTANCE`. `detail.cpp` multiplies the main view's cam +0x20 after the camera's set up
  (0x1859A0). The mirror's and cube's ranges are not changed.
- The in-game menu holds 10 rows a page and cuts the rest (kMaxRows). Detail already had 11, so Cone Lighting was not in
  it (the F1 window shows every row). Street Light Shadows and Cone Lighting moved to Picture: both pages now have 10
  at most (macOS; Windows fewer on Picture).
- Cost (night in-car race, Washington DC, 2560x1600 MSAA 4x, test build, one run each at 100% and 300%): main view
  draws 2096 -> 2409 mean, 3797 -> 4450 p95; draw CPU 6.78 -> 7.19 ms mean, 10.15 -> 10.83 p95; GPU 14.47 -> 14.43 ms.
- Checked on the final code, muted: that race at the default logs range x3 in the main view, the mirror x1, class 0
  queue at most 542 of 1000; with PGR2_OBJECT_DISTANCE=100, x1 (run stopped at its first in-car window). The five demos
  played to the recording's end, no crash or fatal line (two of ten screenshots looked at, nothing broken seen); their
  replay cameras (view mode 2) have no object limits, and queued up to 889 there. scripts/smoke.sh cannot run on macOS.
- Not checked: the menu row on screen, split screen, Yokohama and Stockholm's queue (the queue holds 1000 and drops
  the rest without a message; `PGR2_LOD_PROBE=1` logs its peak), 400%, Windows.

## 2026-11-26 - shader-hash-audit merged into main
- The user asked. Fast-forward 5907830 -> 544b7f3 (the four commits below); the SDK is unchanged (22176aa). Not pushed.
- On the merged build, the five demos muted (`demos`): played to the recording's end, no trap, crash or fatal line in the
  log, the baked AO's city programs logged; four of the ten screenshots looked at, nothing broken seen. No before/after
  pixel comparison. They have no cones. scripts/smoke.sh cannot run on macOS.
- Next: branch global-lighting changes the same code (baked_ao.cpp's hash match, and the notes), so expect conflicts there.

## 2026-11-26 - cone shadows follow the road's height (branch shader-hash-audit)
- The user saw short shadows with straight ends pointing back toward the chase camera. Not the headlights: the log gave
  them as street lamps ahead, 3.4 to 4 m long. AddBand drew each shadow level, at the cone's ground height. On the start
  straight of the night cone challenge the road is a steady slope of about 2.7 % there: up to 12 cm above the level
  shadow 4 m back (and as much below it forward), and kPullToEye clears only a few cm. The same black shadows pulled
  0.10 of the way to the eye (not 0.015) showed their full length (and painted over cones).
- Now each strip point takes the road's height from the collision mesh (0xC74D0 with no list, as the call at 0x18484);
  further than 0.15 m + 12 % of the way from the cone's height, or nothing found, keeps the cone's height. The shape is
  still worked out on the level (on this slope a long shadow's true length differs by a few percent; not corrected).
- Heights are cached by place: about 1,400 a frame at that start, 1.0 ms a frame looked up afresh, 0.04 ms cached
  (0 to 5 lookups a frame standing, 22 on average over the last 300 frames, driving; worst frame there 0.23 ms; the first
  300 had one of 1.1 ms). No fallbacks standing; 18 of 419,530 in the driving window (measured before the cache).
- Seen at normal shading in the same night run: the shadows toward the camera run back and taper. Not checked: replay
  cameras, bends, crests, banked or bumpy road, other tracks, Windows. The demos have no cones and were not rerun.
  Not played by the user yet.

## 2026-11-26 - cone shadow shape takes the tip in (branch shader-hash-audit)
- The user asked for it. cones.cpp's cone now reaches 1.376 m, 0.036 m in radius (was 0.976 m and a flat top of 0.109 m):
  the same straight taper carried on. This replaces the 2026-11-18 blunt-ended shadows, which rested on the first
  program's vertices alone. It also moves the height a cone is lit at (half its height) and what a cone blocks of a
  headlight.
- AddBand's level slices 24 -> 64: with the narrow top, at 34 a shadow's end broke off as a separate dot (seen).
- Night cone challenge, same input, shadows drawn black by a temporary edit (old, 34 slices, 64) and one normal run: the
  street lamps' shadows are longer and end in near-points, in one piece at 64 in the frames looked at (the start straight
  and one frame while driving); ordinary shading looked sound on the start straight.
- Not checked: the headlight blocking on its own, a replay's far cameras, frame time (64 slices is more CPU work a
  shadow; not measured), Windows. Not played by the user yet.

## 2026-11-26 - cone tips take the lamp lights too (branch shader-hash-audit)
- The user asked to check the cones' other two draws (program CC5ECCF3C367DACB). Their vertices: the tip, 0.976 to 1.376 m
  (radius 0.109 to 0.036), and a flat square at 0.097 m, the base's top. The runtime's translation of both programs has the
  same lighting maths (v0 place, v1 normal). ConeLightsDraw now takes both hashes (the lights' mark still gates it).
- Night cone challenge, same input, three runs: as before, the tips are dim and flat over lit bodies; with the draws left
  out, the cones end at the white band's top; lit, the tips match the bodies. Seen on the start straight only.
- Found, not changed: cones.cpp's shape (ConeRadius, kConeTop 0.976, "flat top") was measured from the first program's
  vertices alone and lacks the tip. The night shadows, the headlight blocking and the height a cone is lit at use it.
  The 2026-11-18 change to blunt-ended shadows rests on it.

## 2026-11-26 - shader handle checks audited: cones and baked AO matched by microcode hash (branch shader-hash-audit)
- Vertex shader handles are guest addresses; the programs now sit 0x400 below the ones written down (branch
  global-lighting found it). main had two literal program handle checks, both stale, both now by gpu::VertexShader::hash:
  - cones.cpp ConeLightsDraw (B1001AF1). The cone models draw with B10016F1, hash 3D0F215F5DF78DF5. Night cone challenge
    before: 0 of 1360801 draws carrying the lights' mark taken (both cone programs below; the last count logged). After:
    every marked draw of this program taken (539801 at the last count). Same scripted input: cones visibly lit after.
  - baked_ao.cpp CityDraw (nine handles): global-lighting's hunk (91cba06), unchanged. Demos before: no old handle drawn,
    the programs at 0x400 lower with its eight hashes, no "baked ao: city program" line. After: eight of the nine
    programs logged. B1001861 not: it and B1001781 (same microcode, so now eligible too) were blended when first logged,
    and blended draws are left out; whether all their draws are was not checked.
- The other handle tests are not stale (read in the code): draw_filter.cpp's 0x42 and (handle & 0xE) == 4 are FVF codes,
  not addresses (those two not logged); its other uses only log. car_self_shadow.cpp has no program IDs: it takes car
  draws by CarLensDraw (texture modes and the program's world rows, cached by hash). Five day demos: 1498929 car draws
  read their map, 308 found none (308 before too); night cone challenge: maps published and read.
- Seen, not changed: each cone is four draws, two of them with a second program (B10016D1, hash CC5ECCF3C367DACB, same
  vertex buffer and texture). It reads c31, c33 and c34 too, and draws other things in the demos. The old check named one
  program, so these parts get the dim night ambient without the per-lamp lights. Which parts they are, and whether they
  should take the lights, not checked.
- Test scene: Single Player > Arcade Racing > Cone Challenge 2 (Yokohama), by scripted pad input on a copy of the replay
  snapshot, PGR2_NIGHT=1 for night (forced: the unlocked cone events are day or rain). Logs, pad and screenshots in this
  worktree's .local/audit/ (not committed). Night street lamps and headlights only seen from the start straight.
- scripts/smoke.sh not run (it cannot run on macOS). Windows not built. SDK unchanged (22176aa).

## 2026-11-25 - car self shadows merged into main (Metal)
- The user played day and night, was happy, kept the new slot limits and asked for the merge. Fast-forward of main and of
  the SDK's main; nothing pushed. Day demos on the final build: the first 3.5 minutes of one run, no traps, the match
  counts as before; a second run's window closed after 2 s (nothing tested). The user said the demos are fine.
  scripts/smoke.sh not run (it cannot run on macOS). Windows not built.
- Next: branch street-shadow-perf also edits night_shadows.cpp (the slot constants among it): resolve when it merges,
  keeping the slots at 0x20000000.

## 2026-11-25 - more room for the night shadow maps (branch car-self-shadow)
- A pass with more lamp shadows than slots draws over its first maps: the road is fine (drawn in batches), the cars lose
  those lamps' self shadows. The user asked for more room: 128 slots of 512x512 (was 64, held by the count), or 65 of
  1024x1024 (was 23, held by the 96 MB). The slots moved from 0x78000000 to 0x20000000 (264 MB of addresses; a slot is
  committed when first used). New log line every 600 passes: the most maps in a pass, the slots, the passes over.
- Night replay (muted): the busiest pass took 59 maps, none over 64, so the old count was enough on this recording. At
  512, and with 1024 forced by a temporary edit, the car draws' match counts are the same as before the change, no error
  in the log; one screenshot of the two compared by eye, the same. The 9% of car draws with no map are not from slots here.
- Memory: only a pass past the old counts uses more; not measured.
- Not checked: a pass over 64 maps, Windows, smoke test. The slot lines will conflict with branch street-shadow-perf.

## 2026-11-25 - night car self shadows from the street lights' road maps (branch car-self-shadow, Metal)
- Each car shades itself from every lamp that casts its shadow on the road (the user's choice: as many as the road's). No
  map is drawn for it: it reads the road pass's own (night_shadows.cpp hands each one over with its matrix and darkness).
  Seen on the night replay: 5 to 10 a car mostly, 14 at most; 16 read at most (the darkest kept).
- Share of the paint per lamp: darkness / max(sum, 0.5) x 0.7 (PGR2_CAR_SELF_NIGHT="cap ref"), four comparisons a lamp
  (shader PixelKey::self 3, a texture array at slot 24, rows at buffer 5).
- Timing: much of the cars, their paint among it, is drawn before the night pass; some draws come after it (of the
  172 after it in the frame looked at, some were cars'). The earlier ones read the last frame's maps, carried by the car's world matrix (+0x14, rows to +0x44) and the
  camera's view; set at 0x117C40's entry. What is drawn after the pass reads the frame's own.
- Night paint reads texture modes 0x8001 (the cube, no depth map), as much of the city does: told apart by the car
  programs' world rows (B1001641, B1001681, B1001691, B0000631).
- CORRECTION to the 2026-11-24 night entry: B10017D1 (modes 0x8401) is very likely not body paint: in the draw looked at
  its vertices are in world space (c[118] to c[121] a plain view matrix) and it is drawn among the city's draws. Do not
  rely on that entry's account of how the paint is lit.
- Checked (muted, M4 Pro, 2560x1600, the night bumper replay, one run each way): shadow-only view shows whole cars reading
  their maps; picture darker on cars, soft, with no speckle in the zoomed crops. Race frames, off to on: GPU mean 14.66 to
  15.17 ms, p95 20.55 to 21.03; frame interval mean 17.40 to 17.55 ms. 469171 car draws read a map, 46713 (9.1%) found
  none: cause not looked into. First day demo: the same match counts as before.
- Not checked: the followed car in chase view beyond the start grid, cockpit, split screen, races with 1024 maps (23 slots:
  a pass with more lamps than slots loses its first maps, so those cars' lamps), Windows build, smoke test.
- night_shadows.cpp has a few added lines; branch street-shadow-perf edits the same file.

## Status
- Milestone: 4 - races run under pad control; Windows: boots, movies, menus, races, saves, audio, reflections
- XDK 5659: 191 of 250 functions, 13 of 13 data
- Object distance (Detail menu, 300% by default, 2026-11-27): trackside objects appear 3 times as far off as on the
  console; played by the user on macOS. Windows not built.
- Speed: paced by the game's present interval (menus 60, races 30); race_fps option (30 by default; 60 holds on Harry's PC, 120 dips in busy streets, replays dip at render scale 200%)
- Rendering, confirmed on Windows: car body, car shadow (sun and night), fences/posts/signs, car selection, street
  light glows behind buildings, night building flicker (Edinburgh) gone, ultrawide with HUD, draw distance, MSAA,
  render scale. To confirm: trees (point sprites, 2026-10-21)
- PC: F1 / Back+Start settings window, redone 2026-11-01, new look to confirm on Windows (display, monitor, graphics, FXAA, fps counter, pause on focus loss, game
  options: skip intro, hide HUD, field of view, draw distance, race_60fps, DLC cities; controls), keyboard play,
  remapping; confirmed on Windows except keyboard play and remapping across a restart
- Recomp in PGR2's menu (Options > General Options, replacing Screen Center; 2026-11-01, was PC Settings): Windows to confirm
- Achievements: draft set in ACHIEVEMENTS.md (64, 780 points); runtime built (RA-syntax conditions, pop-up, tab,
  achievements.toml); all 64 live (2026-10-21); the pop-up confirmed on Windows
- Engine synth (2026-11-30, branch claude/engine-sound-study-adf84e, not in main): Engine Samples > Synth, off by
  default; macOS muted replays only, not heard
- System link: works headless (scripts/linktest.sh); Windows to try
- CPU renderer: near-camera band fixed (2026-10-20)
- Checks: scripts/smoke.sh before main; scripts/linktest.sh, savetest.sh, soak.sh
- Docs: FINDINGS.md (what is established, by topic), WINDOWS.md (testing)
- Releases: PAL and NTSC (same code, one package; NTSC smoke OK from its disc image); 1.6.0 (2026-11-03) installs a prebuilt package
- Direct3D 11 renderer: done and confirmed on Windows (drawing, MSAA; F1 > Graphics > Renderer, next start). Not
  under D3D11: F3 captures, the 8 bit target swizzle (logged if PGR2 needs it)
- DLC cities (experimental, F1 > Game, `dlc`): Paris and Long Beach race on Windows (2026-10-21); a few objects left
  out, day sets at night; boats converted from the title update's pak layout (2026-10-21, Windows to confirm)
- DLC cars: the title update's 16 cars as a car pack built on first start (2026-10-21): load, count (118) and race
  headless; 34 of their 48 own colours (the table holds 600); confirmed on Windows (2026-10-22), DLC off clean
- Stutter (2026-10-22): wheel scan and the visibility report fence stalls fixed; slow frames 0-3 per 10 s on
  Harry's PC (was up to 272); render thread 10-14 ms a frame of 16.7
- Steering wheel (DirectInput, force feedback, F1 > Wheel): Harry's rig (Simucube, BU0836 pedals, shifter, button box)
  detected and bound on Windows (2026-10-22); pedals on Z/Rz/slider confirmed (2026-10-25)
- Ultrawide: menus, HUD, replays confirmed on 32:9; the rear view mirror confirmed (2026-10-25)
- Launcher (PGR2Launcher.exe, launcher.bat): builds and launches the game on Windows (2026-10-22)
- Release 1.0 (2026-10-22): the launcher built by .github/workflows/release.yml on a tag v*; 1.0.1 the same day; 1.0.2 on 2026-10-23 (radio, replays); 1.0.3 on 2026-10-25 (Paris, radio volume, pedals, mirror, profiles, media patched discs); 1.1.0 on 2026-10-26 (your music, sharp text and HUD, Nurburgring sky, shader cache, Quit game); 1.2.0 on 2026-10-29 (launcher updates, PC Settings page, wheels, mirror); 1.3.0 on 2026-10-31 (languages); 1.4.0 on 2026-10-31 (sharpening, MSAA and FXAA separate)
- Night street light shadows (2026-11-17): each lamp casts the car's shadow map (F1 > street_light_shadows, Recomp > Detail;
  1 default, 0 the console's); about 2 ms a frame over the console's with 6+ cars on Metal; Windows to confirm
- Cone lighting (2026-11-17, F1 > cone_lighting, Recomp > Detail; on by default, off the console's): cones sun shaded with
  city-dark shadows by day, lit and shadowed by street lights at night; confirmed on the Mac at night, Windows to confirm
- Car self shadows (2026-11-25, branch car-self-shadow, Metal, day and night; not in main): day checked on the Mac with the demos (liked in play), night with a bumper view replay (other cars only), not yet judged in play; in-car views by day not yet
- Doppler (2026-11-21, F1 > doppler, Recomp > Game; 100 real for the cars by default, 0 the console's own): heard on the
  Mac at Real and kept; Windows to confirm
- Upstream: draft PR description in .local/upstream-pr.md, not sent

## Log

### 2026-11-24 - night car self-shadows: how the cars are lit at night (no code yet; branch car-self-shadow)

From the user's night in-car recording (bumper view, other cars), values logged at the draws (temporary logging, removed).
- Body paint at night has its own vertex program (B10017D1, modes 8401): no single light. c[154]-c[157] form a quadratic in
  the normal (brightness), c[158]-c[160] linear terms (colour), times the paint: a spherical harmonic light sample a car.
  195 samples: a face looking up 0.31 to 0.99 (p10 to p90), down 0.08 to 0.35; brightest less dimmest side, median 0.54
  (relative figures: c[97]'s scale was not read). It changes through the race; that it carries the street lamps' light is
  likely but not shown.
- Glass at night: a fixed dim moonlight, c[128] the night's one direction, c[152] about (0.04, 0.04, 0.13).
- For the shadow: the night paint program is not recognised by car_reflections.cpp ReadProgram ("no world rows"), and its
  c[110]-c[112] translations read 0. Nothing calls 0x1892E0 at night, so the maps need their own call before the cars are
  drawn. The street lamps' own maps come after the cars' paint (0x32D10 follows the ground mesh pass).
- Open: which direction a night self-shadow comes from (a street lamp, the sample's brightest side, or from above).

### 2026-11-24 - cars shadow themselves in the sun, by day, Metal (branch car-self-shadow, SDK car-self-shadow)

Option B of the car self-shadow plan. Each car's sun map is drawn before the cars, kept in a slot, and read by each car draw
of the main view in the pixel shader.
- Maps: drawn right after the game's own call of the followed car's map (0x1892E0, or 0x188C20 in views that empty it). The
  followed car keeps the game's surface; the others go to slots 2048 across (0x75000000, a second fixed scale range; the
  game's maps are 512). The ground mesh pass reads the slots in place of drawing the maps again. The matrix is read back
  from c[143..146].
- Draws: matched to a map by the car's place in the camera's view (car_reflections.cpp CarLensDraw). The set of maps
  travels in gpu::State::pass_tag bits 8-13.
- Shader (PixelKey::self): in place of stage 1's comparison where there is one, else v0 times it. Normal and light
  offsets 1.5 and 1 map texels, 9 taps 0.6 texels apart. The map draws' polygon offset while on: 3, 64 (console 8, 128).
- Two faults found by running it, both fixed:
  1. Made at the ground mesh pass (0x21920), the set came too late: the cars' solid paint is drawn before it. Only glass,
     wheels and blended passes were shaded, and the log still counted every tagged draw as matched.
  2. A fade by distance from 60 to 90 m switched it off on the replays' long lenses (cars filling the frame 75 to 140 m
     off). Now by the metres a console pixel spans at the car (0.11 to 0.17).
- Evidence (five demos, muted, windowed 2560x1600, MSAA 4x, traced reflections on; .local/replay/results in this
  worktree): no shader errors. Final run (on4): 1,498,929 car draws matched a map, 308 none (0.02%). Debug view (dbg4,
  first two demos): all cars in view shaded, wheel arch, spoiler and underside shadows, no speckle seen at screenshot size.
  Against the feature off (off2), shot 3: small new shadows on spoiler struts, exhaust, under another car's tail, and the
  seats behind another car's rear window; the console's dotted pattern on the followed car's number plate turns into a
  smooth band. In shade nothing changes (the game fades the sun's term out), and most demo frames are in shade: the visible
  change is small.
- GPU, same resolution, first 7000 recorded frames, one run each: 15.67 ms off, 15.73 on (p95 26.0, 27.1); draw CPU 9.60
  both. The later part of on4 is not comparable: the window changed to 5120x3200 at 283 s.
- One run (on2) aborted at 210 s inside Apple's Metal while the pipeline archive was saved (std::out_of_range in
  -[_MTLBinaryArchive loadAirntBlocksForSlice:...]). A report of 2026-11-23, before this branch, has the same frames. The
  two later full runs finished. Whether the extra pipelines make it likelier is not known.
- Settings: car_self_shadows (on), car_self_shadow_strength (100). Other cars need cpu_car_shadows. The shader cache is
  dropped on the first run.
- Not run: the bumper and dash views (no demo uses them), night, split screen, scripts/smoke.sh (needed before main).
  Not done: night, mirror, reflection cubes, water, D3D11/D3D12 (inactive there; Windows not compiled).
- Played by the user (2026-11-24): "the shadows look great". Which views were looked at was not said.
- Fixed from that run's log: the slots kept the size they were first made at, but the game's map is 512 in some races (the
  demos) and 1024 in others (that run). Each slot's headers are now remade when the size changes, and the renderer sizes
  those targets by width (g_fixed_pixels2, 2048). The shader's offsets stay in map texels, so at 1024 they span half the
  distance: the look the user judged. A change of size within one run has not been exercised; after the fix the first demo
  (512) looks as before.

### 2026-11-24 - HUD and small passes on the full-size MSAA target: fewer encoders (SDK)

- **Cause:** at 2560x1600 MSAA 4x the HUD alternates draws with and without a depth target on the same colour; each change ended the encoder, so every one loaded, stored and resolved the full 4x colour again (about 4 encoders, 1.9-2.7 ms GPU).
- **Change 1, on by default (`XBE_NO_KEEP_DEPTH=1` off):** a draw with no depth target, on the colour the open encoder draws to with its depth attached, stays in that encoder: the pipeline has the depth format and the depth state neither tests, writes nor uses stencil (`metal.mm`, draw path before `OpenPass`). Not taken with a pending clear on the way or in a timing probe frame.
- **Change 2, experiment, off (`XBE_HUD_NO_MSAA=1`):** screen-space draws go onto the resolved target, not the twin (the existing non-MSAA path; the twin is refreshed from it if drawn on later).
- **Measured** (night in-car race, 2560x1600, MSAA 4x, one run each, GPU ms): baseline 15.48 (p95 23.78), hud_2d 2.70; change 1: 15.25 (p95 23.05), hud_2d 2.20, 2.1 fewer encoders a frame; change 2 (with 1): 14.99 (p95 22.17), hud_2d 0.71 (main and no_camera pass times rise, as the encoder time moves between them).
- **Pictures** (demos, `fps_cap = 30`, car cube budget, trace gate, draw cull and both raster_w off): change 1 matches a baseline to 0.0-0.5% (shots 1-8). Shots 9 and 10 (the title screen's moving camera) differ by a phase of the animation, and the HUD-off-MSAA run, which also has change 1, matches the baseline there to 0.04-0.4%: timing, not drawing. Change 2 differs from the baseline by 0.04-0.4% of pixels (>8/255), at HUD edges; crops are in the notes folder (`hud_*_msaa.png`, `hud_*_nomsaa.png`).
- **Note:** two runs of one build still fall into a few states per shot, even at lock30, so compare each shot against the baseline run it matches.
- **Not done:** resolving only at the last encoder (3b stays dropped), the mirror's two clear-only encoders, the main view's split at the street shadows.

### 2026-11-23 - in-car slowdowns at night: the mirror's trees at full detail
Heard in play: many slowdowns in the in-car view (night, 2560x1600 at scale 3.33, MSAA 4x, traced reflections). The log: every
slow frame about 50 ms with 40 ms waiting for a drawable (the GPU), from the moment the mirror is drawn. The user recorded a night
in-car race (`.local/replay/incar.pad`, its own snapshot `start-incar`; `.local/tools/incar.sh play TAG [ENV..]` in the main
worktree), replayed with one thing off at a time. At 1280x800 the mirror's light pool, street light shadows, traced reflections,
cone lighting and the whole first wave each changed little; `mirror_detail` off took slow frames 9% -> 0.3%, and of its parts
the far distance and object range nothing, the trees all of it.
- `src/game/detail.cpp`: with mirror detail, a mirror tree's size on screen times 8 instead of full detail (`PGR2_MIRROR_TREES`
  2 full, 0 the console's; `PGR2_MIRROR_TREE_SCALE`). At the user's 2560x1600 (snapshot windowed at width 2560, height 1600):
  full 38.8% slow, GPU 18.9 ms mean, p95 30.7; times 8 11.7%, 14.8, 21.3; times 3.2 (main view width over the mirror's) 9%,
  14.2, but some far tree lines gone; the console's 7.9%, 14.0, more gone. Times 8's mirror shows the far trees as full detail's.
- Also found: `state.h` is one of the shader cache's hashed sources, so the `pass_tag` field (2026-11-23) dropped every cached
  shader; the first race after it compiled each at about 0.5 s (hitches up to 21 s), once. Engine sound cut once in that run;
  not reproduced in demos (cold, warm, or with 0.5 s stalls every 1.5 s injected), nor in a logged play run.
- SDK: `XBE_MUTE` silences the speakers after the `XBE_AUDIO_WAV` recording, so muted test runs record the sound.
- Left: about 8-12% slow frames in that run at 2560x1600 with any mirror trees (GPU p95 about 20 ms); what the rest is, not
  yet looked at.

### 2026-11-23 - flicker and odd CPU car paint since the first wave: found and fixed
- Method: demo frame sequences locked at 30 fps (`SHOTS` at consecutive reads) repeat to the pixel when the timing features
  match (all first-wave changes off, twice: 0.000% of pixels differ), so each change compares pixel by pixel against all off
  (`.local/tools/` in the main worktree).
- Cause: `RasterW` (`src/game/draw_filter.cpp`, `raster_w_world`) chose the reflection passes from `g_extra_cube` and the game's
  camera, read on the render thread, which runs a frame behind the title: main view draws got the vertex depth now and then.
  Everything on against all off: 20% of pixels differed, at edges all over the main view. Fixed with SDK 64be211
  (`gpu::State::pass_tag`, set on the title's thread from `gpu::g_pass_tag`, which the cube pass hook sets); after it 0.03 to
  0.04%. The shader cache rebuilds once (state.h changed).
- rt-optimise's car depth from vertices: other cars only, beyond 25 m of the eye (`PGR2_CAR_RASTER_NEAR`, `PGR2_CAR_RASTER_W`),
  as its research advised; the followed car's spoiler and roof edges no longer differ.
- Left: single pixels at other cars' outlines from rt-optimise's draw cull and gate (intended). A CPU car's reflection changing
  frame to frame is the same with all first-wave changes off: not a regression. Not yet confirmed by play.
- Tried in other sessions and not merged: tyre smoke CPU (branch claude/smoke-cpu-c59f89: the smoke zone is 0.04 ms a frame in
  the demos) and a pacer without the spin (claude/pacing-2200f2: CPU −0.6 ms net but pacing slightly worse). docs/optimisations.md.

### 2026-11-21 - Doppler: Real by default
Heard on the Mac (a race and replays at Real, `.local/listen`): "that works", so `doppler` is 100 by default (0 the
console's own). That run: cars 0.865 to 1.209, 6 camera cuts held, no traps. Merged into main. Smoke not run (macOS);
Windows not built.

### 2026-11-21 - Doppler: the game's own confirmed; a stronger one as an option (`doppler`)
PGR2 does its own Doppler and the mixer has played it all along: the emitter update 0x12F740 stores a factor at
emitter+0xC4 that the voice updates multiply into SetFrequency (FINDINGS.md, Sound). Its curve is c / (c + sign
sqrt|v_r|), c = 343 m/s / k, and the cars' k is 3, so it about matches real Doppler at 10 m/s and is milder above:
+7% at 58 m/s closing where real Doppler is +20%. `src/game/doppler.cpp` overrides 0x11DAC0 (moving sources) and
0x12F020 (fixed points). `doppler` = 0, the default, calls the game's own; N is N% of real Doppler for the cars,
343 / (343 + a v_r), the game's k left out (with it real would be 3x too strong), clamped to 0.5..2. Fixed points
(k 1, 3 or 15, sounds not identified) keep the game's own curve. Both get the closing speed smoothed per source
(80 ms) and held for 100 ms over a camera cut (the listener's velocity is the camera's one-frame motion). Settings:
F1 "Doppler (%)", Recomp > Game > Doppler (Console, 50%, Real, 150%), `PGR2_DOPPLER=N`. `PGR2_DOPPLER_LOG=1` logs each
source once a second and the emitter counts every 5 s.
Evidence, the five demos muted (`.local/doppler/`): at 0, about 13,000 of 15,600 emitter updates in 5 s of racing
carry a factor other than 1, this file's reading of the game's maths matches its result exactly (difference
0.000000), factors 0.94 to 1.29 (cars 0.94 to 1.07); 8 camera cuts found in each run, at the same moments. At 100: the
cars 0.871 to 1.203 (58 m/s closing: 1.203, real Doppler 343/285), fixed points as before; the two zeroed lines are at
cuts. Demos played through both times, no traps. Not heard yet (muted runs). `scripts/smoke.sh` cannot run on macOS
(the harness needs `sys/prctl.h`), so not run; not built or run on Windows.
Next: Harry listens on the Mac at Console and Real (a replay with trackside cameras shows it best); if Real is liked,
make it the default. Then T2 of `.local/research/audio-fixes-plan.md` (frequency glide in the mixer, SDK).

### 2026-11-21 - CPU: state compare by marks, lighter recording (SDK); unretained command buffers tried and dropped
From `.local/research/cpu-architecture.md` steps 2 to 5; each measured on the muted demos (MSAA 4x, traced reflections,
race_fps 60), two A/B pairs interleaved, CPU from threads.csv.
- Unretained command buffers (C3, frame-held resources): no gain (drawing thread 6.1 either way, workers +0.2 ms). Not kept;
  the patch is in the session's scratchpad only.
- State marks (C4, SDK 3d4be51): the D3D layer marks the 64 byte blocks of State::simple and State::vsc it writes (gpu::g_state_marks,
  also ApplyPixelConstants), and the render thread compares only those (`XBE_STATE_MARKS=0` off). XBE_CHECK_STATE=1 over the
  demos: 3249 mismatching draws against 3252 with marks off (pre-existing; the first unmarked write found this way, the pixel
  shader constants, cost 1.1 million). Game thread 5.96 to 5.52 ms a frame, state send 1.20 to 0.70.
- Lighter recording (SDK 7761abb): recorded runs pooled, RecOp 120 to 72 bytes, repeated stencil reference, blend colour, cull,
  winding, fill and depth bias not set again in an encoder (`XBE_NO_STATESKIP=1` off). Drawing thread 6.12 to 6.04, workers 2.84
  to 2.71, all threads 17.04 to 16.85 ms a frame; slow frames 1.4 to 1.15%.
- Not done, from the measurements: decide work on the prep thread (under 0.9 ms movable), split constants (0.59 ms stage, shader
  layout change), kernel waits (other guest threads 0.1 ms each), the audio lock (mixer 0.4 ms).
- Pictures: two runs locked at 30 fps no longer match to the byte even unchanged (both pairs all 10 shots differ), so checked by eye.

### 2026-11-20 - Mac: no App Nap, game threads on performance cores, drawing threads named (SDK)
From `.local/research/cpu-architecture.md` step 1 (C1, C2, part of C13).
- `mac/main.mm`: an NSProcessInfo activity (user initiated, latency critical, idle sleep allowed) for the whole run, so macOS
  does not nap the game or coalesce its timers behind other windows.
- Guest threads start with QoS user-interactive (`kernel/threads.cpp` Spawn); the render, prep and record threads set it and
  are named (`render_thread.cpp`), so threads.csv and profilers show them.
- `render_thread.cpp`: a draw to the same target as the one before skips the written-surfaces set insert.
- Evidence: muted demos as the 2026-11-20 GPU runs, one run: plays to the end; threads.csv names render (6.1 ms a frame) and
  render prep (2.2); game thread 5.0 ms against 6.0, frame p95 17.0 against 17.3 ms, slow frames 1.0% against 1.4%. Main
  also gained the night-mirror merge since those runs, so not all of it is this change. Not measured: a run with the window
  behind others (what the App Nap change is for).

### 2026-11-20 - MetalFX in the game's Scaling Filter row (Mac)
- PGR2's own settings pages replace the SDK's in F1, so the SDK's MetalFX choice (overlay.cpp's Graphics page) never
  showed. settings_entry.cpp's Scaling Filter row now offers Bilinear, Sharp and MetalFX on the Mac (scale_filter 0-2;
  it read the value % 2 before, so MetalFX set in pgr2.toml showed as Bilinear); other platforms unchanged.
- Builds and links; not yet seen in the menus.

### 2026-11-20 - GPU savings: deferred clears, car cube budget, depth from vertices in reflections, MetalFX (Mac)
From `.local/research/perf-analysis.md` (items 2 to 5).
- SDK `metal.mm`, deferred clears: a whole-target clear waits and becomes the next draw's pass load action (a multisampled
  twin is no longer written out cleared, resolved and loaded back). Anything else touching the target first makes the clear as
  before. About 19 clears a frame folded in the demos. `XBE_NO_DEFER_CLEAR=1` off. Perf column `n_clears_folded`.
- `car_cube_budget` (on; F1, `PGR2_CAR_CUBE_BUDGET`): while frames run over budget (the water's rule, slow pairs) the other
  cars' cubes rest one at a time, the farthest from the followed car first, each then redrawn one frame in 4; cars come back
  nearest first after 2 s without slow frames, longer if slow again soon. The followed car's reflection (the game's cube pass)
  is never touched. Perf column `cubes_rested`; the log says each change.
- `raster_w_world` (1; F1, `PGR2_RASTER_W`): the cube, the cars' cubes and the water take W depth from their vertices
  (rt-optimise's `raster_w`), so hidden pixels are skipped; 2 adds the race view and mirror (experimental). Draws with a slope
  polygon offset (decals) keep the per-pixel depth.
- `scale_filter` 2 on the Mac (F1 Picture "Scaling filter": MetalFX): the frame enlarged by MetalFX's spatial scaler, then the
  final pass at 1:1. The last two scalers kept (menus 4:3 and race).
- Evidence (muted demos, render scale 1.667, MSAA 4x, traced reflections on, race_fps 60, warm cache, perf on; GPU mean / p95 ms,
  frames over 18.5 ms): all off 10.68 / 15.41 / 2.2%, 10.73 / 15.47 / 1.9%; all on 9.85 / 14.66 / 1.4%, 10.07 / 14.86 / 1.4%.
  Alone: deferred clears 10.02 and 9.96 (the separate clears' 0.3 ms gone, the passes now include them); depth from vertices
  10.58 and 10.61 (water 0.8 to 0.52). Budget: 0.11 cars resting on average at this load. `raster_w_world` 2: main pass 3.2 to
  3.0, GPU 9.87. MetalFX at 75%: GPU 9.83, against 8.83 bilinear at 75% (MetalFX itself about 1 ms at 2560x1600): no gain over
  100% at this size, so it stays an option, off. Screenshots by eye: unchanged; MetalFX sharp.
- Not checked: the user's own 2560x1600 render size (these runs are the snapshot's), night races, the post-race screens,
  Windows (no change there: D3D code untouched). Not pushed.

### 2026-11-20 - rt-optimise merged into main (cheaper ray traced reflections)
- Main repo: `rt-optimise` (2d466b8, 0cddfb1) merged. `hooks.cpp` `Same()` keeps main's fuller check (98e8b3c already tests
  `cam` and `cam + 0x38`); both branches' PROGRESS entries kept. SDK: 6a93042 merged into SDK main (59bfc7c), no conflicts.
- What it brings: traced car draws take their depth from w at the vertices (`DrawAdjust::raster_w`), draws with no other car
  in reach drawn untraced, and the ray shader only on pixels whose ray meets a box (the 2026-11-11 entry has the numbers:
  GPU 19.0-19.8 to 16.0-16.7 ms on the demos, measured on the older build).
- Evidence: builds for macOS. Not run: the demos on main with traced reflections, to re-measure the gain after the prep thread
  merge (`.local/research/perf-analysis.md`, item 1). Not pushed.

### 2026-11-19 - crash after 6.8 hours of night demos: guest thread stacks never freed (SDK, branch sleepy-agnesi-51412c)

- The Mac build died with SIGBUS after 6.8 hours of night attract demos (about 271 area loads), in `kernel::W32` under
  `CallGuest` as thread "guest 155C" started, at guest address 0xFFFFFF4C. Cause: every guest thread took 192 KB of
  the 256 MB stack range (64 KB minimum stack and TLS, rounded to 128 KB, and a 64 KB guard) and exited without giving
  it back. Ids start at 0x10 and step by 4, so 0x155C is about thread 1364, and the range holds 1365. `AllocStack`
  returned 0, nothing checked, so esp became `0 - TLS - 16` and the first push faulted. Not cone-lighting: no threads there.
- SDK `130a996`: at thread exit (return or PsTerminateSystemThread) the stack and KPCR are freed; the ETHREAD stays, as
  waiters reach it by handle or pointer afterwards (a few hundred KB of system pool over a day). A failed stack, KPCR or
  ETHREAD allocation now logs and aborts. Every 32nd thread start logs `threads: N guest threads started, M stacks in use`.
- Evidence, Mac night demos (PGR2_NIGHT=1): 32 started / 9 stacks in use at 404 s, 64 / 10 at 998 s; PGR2 starts a
  thread about every 18 s, as in the crashed run. `scripts/smoke.sh` cannot run on macOS (the harness needs
  `sys/prctl.h`); not run on Linux or Windows.
- Next: confirm a run past 7 hours; ETHREADs could be freed when the last handle closes if a longer session ever needs it.

### 2026-11-17 - night: the mirror's coronas reach as far as the main view's (branch claude/night-mirror-bbf691)

- The user: mirror coronas cut off at a distance. 0x415B0 draws a lamp's corona only while its size (the view's box width x its
  projection's x scale x the lamp's size / distance) is over 1.0 (0x41951); the mirror's box is 167 units wide at 16:10 (200 on the
  console) against the main view's 640, so its coronas went out at about a third of the main view's distance.
- The project's first `[[hook]]` (config/pgr2.toml, before 0x41951) calls `MirrorCoronaReach` in `src/common/mirror_coronas.cpp`
  (host side: on Windows the game code DLL imports hooks from the executable): a mirror corona the main view would still draw is
  kept at the least size that passes. `PGR2_MIRROR_CORONA_REACH=0` as the console, `=N` N times the main view's reach.
- Evidence (the user's recording, bumper view, night): of 8,862 mirror coronas under the size test, 4,853 kept; no traps. In the
  screenshots a far car's lamp is a faint dot either way: past the size test the corona is small and dim, so the change is best
  judged in play. Not checked: Windows (the hook's export), the console's 4:3 frame.

### 2026-11-17 - night: street light shadow maps in the mirror (branch claude/night-mirror-bbf691)

- The user saw no shadow map shadows in the mirror. night_shadows.cpp drew each car's ground mesh with cull mode 0x900 (as the
  map draw leaves it); the mirror's camera is mirrored (+0x14), for which the game culls with 0x901 (0x186A30), so every mesh
  triangle was culled there. The mesh now takes 0x901 on a mirrored camera.
- Evidence (the user's recording, bumper view, night, same read): a dark shadow on the lit road in front of the RX-7 in the mirror,
  none before. The main view is not mirrored and keeps 0x900.

### 2026-11-17 - night: the main view's light pool in the frame's shape (branch claude/night-mirror-bbf691)

- The game's pool camera kept the 4:3 aspect it was made with (0x1848D0, in the menus); hooks.cpp's ultrawide code reshapes only
  the views it sees set up. The road maps the pool with the main view's projection, so on a 16:10 frame the pool's light (street
  light glows, the beams of the cars ahead, the dark outline a car leaves in them) lay 1.2 times too far from the screen's centre.
  `src/game/mirror_pool.cpp`: each pass, the pool camera takes its source view's aspect (`PGR2_POOL_ASPECT=0` as before).
- Evidence (the user's recording, bumper view, 16:10): pool projection x scale 1.415 against the main view's 1.179 before, 1.179
  and 1.179 after ("light pool: projection x scale" in the log). Screenshots at eight moments: the road's light changes a little
  where the pool lights it, nothing else; the replays are a frame apart at some reads, so no pixel comparison.
- Not checked: 16:9 and ultrawide frames (same mechanism: the main view's aspect is the frame's), Windows.

### 2026-11-17 - night: the mirror's road lit by its own light pool (branch claude/night-mirror-bbf691)

- The road's night light is the light pool, a 256x256 screen space light buffer of the main view (0x180230: world, cars, street
  light glows; each car's headlight beam into its alpha, 0x1F1D0 for the other cars, 25 m). The road reads it only as material
  mode 8, which needs the pool camera [0x3CD808] to have the camera being drawn as its source (0x118E01): the mirror never did,
  so its road had no street light glow and no beams of the cars behind, and their shadows lay on unlit road.
- `src/game/mirror_pool.cpp`, setting `mirror_light_pool` (on; F1 "Mirror night lighting", Recomp > Detail "Mirror Night
  Lighting"; `PGR2_MIRROR_POOL=0` off): before the mirror's view the pool pass runs again on a copy of the pool camera (its own
  visibility tests: the game's run twice in a frame hung) with the mirror's viewer, aspect, view and place, into our own target;
  while the mirror draws, the road's pool camera and texture are ours and the mirror maps as a full frame (0x187B00).
- Evidence (the user's recording, bumper view, night, 16:10, MSAA 4x; same reads): the RX-7 behind lights the road ahead of it
  in the mirror (before: dark); no stray light where no car is; the main view below the mirror the same. Cost over 3200 frames:
  work 5.49 -> 5.69 ms mean, p95 7.22 -> 7.51; GPU 12.33 -> 12.42 ms; draws 4159 -> 4357; no traps.
- Found: the game's pool camera keeps a 4:3 projection (x scale 1.415) while the main view on a 16:10 frame is drawn at 1.6
  (1.179), so the main view's pool light (street light glows, beams) is spread sideways by 1.2 there (fixed in the entry above).
- Not checked: Windows (guest-level change, no renderer code), the hood view, split screen, other cities, the smoke test.

### 2026-11-17 - night: the rear view mirror's coronas on their lamps; its car shadows (branch claude/night-mirror-bbf691)

- Coronas in the mirror sat off their lamps. The light pass 0x42CE0 places each corona through the camera's projection 0x15D70,
  which maps to the box (+0x28 x, +0x30 width), not to the viewport; on a frame wider than the HUD's shape the mirror's viewport
  is narrowed about the centre (hooks.cpp Fit), so its coronas spread sideways by frame / HUD shape (1.2 at 16:10). Fixed:
  during the light pass a narrowed camera's box holds the narrowed viewport (`PGR2_MIRROR_CORONAS=0` as before).
  Evidence: the user's recording (`mirror.pad`, bumper view, night, 16:10, MSAA 4x), same frame: the RX-7's lamps at x 535 and
  690 of the mirror crop, coronas at 495 and 665 before, 535 and 688 after; the street lamp's corona on its lamp too. Main view
  untouched (only narrowed cameras).
- Car shadows in the mirror: the night pass runs for the mirror camera (kind 1, view mode 4) and asks for nearly as many
  shadows there as in the main view (17,961 against 20,039 over the run). Drawn black (test), each shows as a patch on the road
  in front of the following car, and with the depth test off it is the same; in the console's and the shadow map's shades the
  same place is only a little darker. They are drawn; they barely show because they multiply a road the light pool does not
  light there (only street lights near the followed car and its own beam are in the pool). Not changed; to discuss.

### 2026-11-19 - cone headlight shadows back: outside the 12-shadow cap, at the beam's measured strength, stacking (branch cone-lighting)

- Harry: no headlight shadows on cones in play or replay on 0d01319. A probe (headlight shadows counted a frame) showed cones in
  the beam, unblocked, but 0 headlight shadows drawn: headlights shared the 12 places with the street lights, and in their units
  (0.5 at full beam against 1.5 a lamp) lost to a dozen lamps every time. Those that got through were 1 - 0.5 b / total, with total
  summing every lamp, so 10-15 % dark; and darkest-wins kept a car's two overlapping lamp shadows from adding up.
- Now headlights cast on top of the street lights' 12 (never crowded out), each 1 - 0.25 b (kBeamShadow, the measured share of the
  lit road under the beam, as before 0d01319), drawn after the darkest-wins street light shadows with the stencil off, so a car's
  two stack (0.56 behind the cone) and lie over street light shadows. Street light shadows unchanged.
- Evidence: drawn black, headlight shadows show in play (cones.pad read 1700: off to the left behind the left cone) and in the
  replay (cones-replay.pad read 8200). At normal shading the read-1700 shadow is plain where 0d01319's was barely there. Frame
  pacing unchanged (1-2 frames of 600 over 25 ms a 10 s, the screenshots' read-backs).
- Why they are still hard to see: in the chase views the camera sits just behind the lamps, so a cone hides its own headlight
  shadow, as in life; the replay's TV cameras are low and far, so a 10 m shadow is a thin ribbon, and parts dip under the road's
  camber (the band is flat at the cone's ground height).
- Harry's play test (2026-11-19): good enough for now. Left for later: shadows following the road's height, soft headlight
  shadow edges, street lights blocked by other cones.

### 2026-11-18 - cone shadows: up to 12 a cone, each light's share of the light, the darkest where they overlap (branch cone-lighting)

The user asked for up to 12 shadows a cone, the darkest shadow taken where they overlap rather than all multiplied, and shadow
darkness worked out from all the lights, their distance and the headlights' brightness.
- Shade: each shadow takes away its light's share of all the light on the road at that point: 1 for the road's own, a street
  light kLampLight 1.5 x its strength there (by distance, as 0x409E0), a headlight kBeamLight 0.5 x its beam there. The units come
  from what was tuned before (a street light's shadow alone 0.4, a headlight's a quarter of the road's light with both lamps
  lit), so one light alone looks as it did. Inside a beam a street light's shadow is now lighter by itself (kBeamFill gone), and
  a headlight's shadow is faint under bright street lights. Worked out per vertex.
- Up to kConeShadows 12 a cone, the strongest at the cone first, street lights and headlights alike (was 3 street lights plus
  every headlight). Fallen cones keep the game's own shadow, 3 at most.
- Overlaps: the frame's shadows are gathered over the pass and drawn after it, darkest first, with a stencil mark per frame
  (StencilEnable 0x1C2180, StencilFail 0x1C2210, the rest through SetRenderState_Simple 0x1C0E00; func NOTEQUAL, pass REPLACE),
  so each pixel takes the darkest shadow over it. PGR2 uses no stencil in a race; stencil is turned off again after.
- Night replay at read 1700: shadows lighter overall, no stacked dark cores. Shadow pass 0.02 to 0.10 ms a frame on average
  (0.69 ms the worst frame), as before.

### 2026-11-18 - cone shadows in the game's replays (branch cone-lighting)

The user: the headlights' cone shadows did not show in the replay. Recorded by the user (`.local/replay/cones-replay.pad`, a night
cone challenge then its replay from about read 6700); played back with screenshots and logs.
- The headlights were read correctly in the replay: the player's lamps placed exactly where the game's own lamp table has them,
  and cones found in the beams. (A second car's lamps are lit too, parked at -20000, -20000; harmless.)
- Cause 1: the night shadows only drew for cones within 60 m of 0x3CD804's camera. The replay's TV cameras stand far off (the
  logs: 130-160 m from the car), and 0x3CD804 is not reliably the view's camera at that time anyway (sometimes the water
  reflection's, mirrored). Now a cone also qualifies within 60 m of the player's car.
- Cause 2: with that alone the shadows still did not show (drawn black to check: nothing). From a far, low camera the road is
  seen almost edge on, so a few centimetres of road above the cone's ground is more depth than the draw's polygon offset, and the
  road hid them. Each shadow point is now drawn 1.5% of the way toward the eye: it shows in the same place but clears the road.
  The eye is taken from D3D's view transform (device 0x1D09E0 + 0xC50, -t R^T), which matched the live camera exactly.
- Replay at read 8200 drawn black: thin shadows under the cones near the car, as flat as the camera sees the road; normally
  shaded, faint shadows behind them. Live play at read 1700 (cones.pad) unchanged.

### 2026-11-18 - cones lit by every light at once: up to 4 point and spot lights each (branch cone-lighting, SDK e285bc5)

The user asked for cones lit correctly by the street lights and the headlights together. Until now a cone had one light with a way
(the strongest, through the program's c31/c33) and every other light as flat ambient, so near the player's car the street lights
showed no way at all and a lit side was one flat colour.
- SDK (branch claude/cone-lighting-3ff5a2, e285bc5): `DrawAdjust::lights`. A draw filter can give a vertex program's draw up to 4
  point or spot lights, read from constants (4 a light: place and reach, colour and fade, spot way, spot cosines) in the space of
  an input place and normal, added to oD0 before it is clamped. In the vertex shader key; the HLSL is shared by Metal, D3D11
  and D3D12. Built and run on the Mac only (no Windows compiler here).
- Game: at night `LightCone` sorts the street lights in reach and the unblocked headlights by their strength at the cone and
  puts the strongest 4 in hardware registers 16..31 in the cone's own space (its rows at +0x1828, place +0x1858), with a mark in
  register 15; B1001AF1 reads none of 0..57 and the game sets none of them. Street lights are points (their reach and fade as
  0x409E0), headlights spots along the lamp's way (the beam strip's wedge: cosines 0.918 to 0.811, 12.5 m, fading from 65%).
  The rest spill into the ambient as before; the program's own light is off (c34.w 0). Draw filter `ConeLightsDraw` turns the
  mark into the draw's lights; the mark is cleared after each cone. Always 4 lights (unused ones dark), so one shader.
- Brightness: on screen a cone is about 4 x its vertex colour (ambient 0.22 alone gave its white 221 of 255), so the old
  levels blew every lit cone out to the texture's full colour. Night ambient now 0.3 of the road colour (was 0.5), lights 0.4
  (was 0.8), chosen from 3 tries on the night replay.
- Night replay at read 1700: the near cones were flat, saturated orange and white; now they are round, bright on the side to
  the light and darker at the sides and the top. By day the same as before (one light, no mark). Frame times and the hitches
  (screenshot read-backs, loading) as before; 81 shaders compiled in the loading window, as before.
- Not checked: Windows (D3D11/D3D12 changed by one line each, like Metal); live play.

### 2026-11-18 - cone shadows shaped by the cone model's real outline: a flat top, not a point (branch cone-lighting)

The user played it: good, but the street lights' cone shadows ended in sharp points, odd for cones with flat tops.
- Measured B1001AF1's vertices (stream 0 by the draw's indices; the cone's matrix rows are of length 1, so not scaled): a square
  base 0.1 m high (0.28 m to a side's middle), then a body from 0.268 m in radius at 0.097 m to a flat top 0.109 m in radius at 0.976 m.
  The 1.38 m point used so far is the game's shadow pyramid (0x354B0's vertices), not the model.
- `Bands::Draw` now takes the cone's profile (`ConeRadius`): the ground shadow is the union of each level slice's circle moved
  away from the light and grown by hl / (hl - y), 24 slices, sampled in rows across. From a street light it ends round, at the
  top's own circle; from a headlight (below the top) it spreads with distance, as a low lamp's shadow does. The occlusion test
  (`Blocked`) and the point a cone is lit at (half its height) use the same profile.
- Night replay at read 1700: the street light shadow in front of the near cone now ends square and blunt and is shorter (0.98 m
  cone, not 1.38). The frames are otherwise the same; one 1 s hitch in the run was the drawable wait, no CPU or shader work.
- Next: lighting cones from every light at once (each its own way), rather than the strongest plus spill into the ambient.

### 2026-11-18 - cone headlights: bumper and bonnet views; street light shadows filled in by the beams (branch cone-lighting)

The user played it: visible from the outside views, not from the bumper or bonnet view; and the street lights' cone shadows did
not change in the beam until the car was very close, then were clipped a little.
- In the bumper and bonnet views the player's car is not drawn (0x1C900 false), so its lamps were skipped, and a lamp's world place
  (+0x30) is not kept up then. Lamps are now placed from their car-space place (+0x48) by the car's rows (+0x14, x/y/z 0x10 apart:
  world = place + x r0 + y r1 + z r2, matching +0x30 to 0.01 m when drawn) and place (+0x44), facing -r2. The first car (the
  player's) always; others only when drawn (the race list holds cars a cone challenge never shows, with lamps lit: 8 lamps found).
- The street lights' cone shadows were the game's flattened hull, one shade a draw: no beam could fill part of one. Upright cones'
  street light shadows are now the same CPU band as the headlights' (it closes at d hl / (hl - h) for a light above the tip, at most
  4 m long), each vertex's shade filled in by the headlights' beams there (0.7 at full beam). Knocked over cones keep the game's.
- Night replay, read 1700: the near cone's two headlight bands kept, its street light shadow inside the beam mostly filled in where
  it was a hard dark wedge. 0.05-0.09 ms a frame, 7-28 strips. Bumper/bonnet view in live play: for the user to check.

### 2026-11-17 - cones lit and shadowed by each car's headlights (branch cone-lighting)

The user asked for cones lit by the cars' headlights, each lamp an independent shadow-casting light (research in the worktree's
`.local/research/cone-headlights.md`). src/game/cones.cpp:
- The lamps: each car's light table (car+0xB68, 11 entries of 0x60) holds a lamp's world place (+0x30), way (+0x3C), car-space
  place (+0x48: 7 and 8 at (±0.62, 0.24, -1.50) on the cone challenge's car), colour (+0x24) and whether it is lit (+0x5D, +0x5C,
  +0x58 as 0x1C850). Headlights are entries 7/8, or 0/1. Read once a frame at the view's 0x116690, for every drawn car.
- Each lamp a spotlight shaped as the road's beam strip (12.5 m, 0.72 m wider each side a metre ahead); a cone whose way to a lamp
  passes through another cone is not lit by it. Night lighting is now the strongest light in c31/c33 and the rest spilled into the
  ambient (0.4), where ways were averaged before; the console's 30 m wedge from the car's centre (0x16EF0) is gone.
- Shadows: per (lamp, cone within 60 m), the band the cone hides from the lamp (lamps at about 0.27 m are below a cone's tip, so no
  projection): at D from the lamp, half width r (1 - hl (1 - d / D) / h), to the beam's end, drawn as a strip with Begin/End in the
  night shadow pass, world at identity, cull off, each vertex's shade 1 - 0.25 x the lamp's beam there. Two lamps: a double shadow.
- Evidence: night replay, read 1700 (strips drawn black to check the shapes, then shaded): two bands behind the near cone running
  away from the car and fading, beside its street lamp shadow. Cost 0.07-0.15 ms a frame at night (unchanged), 0-1.4 strips a frame.
- Not done: street light shadows lifted inside a beam (research, section 3); car-on-car headlight shadows; Windows.

### 2026-11-17 - cones lit and shadowed as the city (branch cone-lighting)

The user: cones in the cone challenges cast no shadows and look unlit, day and night. Recorded a Sydney cone challenge
(`.local/replay/cones.pad` in the worktree). On Metal the port drew exactly what the game asks (FINDINGS.md, "Cones"):
- Shadows by day: 0x360E0 (from the view at 0x17FDB0, day only) flattens each cone onto the road along the sun
  (D3DXMatrixShadow in 0x354B0) and draws it with Begin/End, a multiply of ambient / (ambient + sun) blended halfway
  to white (0x1AF80): 0.80 of the road where the city's baked building shadows are about 0.5. Present, correct shape,
  just faint (measured against a run with the draws left out). None at night.
- Bodies: vertex program B1001AF1, oD0 = c34 + c34.w c33 max(N.-c31, 0). c34 is the road colour under the cone (0x1954,
  from the collision query 0xC74D0, sun already in it), c33 white: the shaded side is as bright as sunlit road, the lit
  side saturates, so they look flat. At night c31 is the headlights' way (0x16EF0) or the last one set, c33 white:
  every cone glows.
src/game/cones.cpp (setting cone_lighting, PGR2_CONE_LIGHTING): by day the road colour is split into sky and sun by
the game's own shade (c34 = G s, c33 = G (1 - s) / sin elevation) and the shadow shade is cubed (0.80 -> 0.54 of the
road, measured); cones in a building's shade (0x1950) keep the console's. At night cones are lit by the street lights
in reach (the light records, strengths as 0x409E0, street_light_reach) and the headlights, ambient half the road
colour, and the day pass runs again (from 0x116690's return in the view) with the sun turned to each cone's 3
strongest lamps, cones within 60 m. Constants are pushed through 0x1BFEF0 (count in dwords: 1 wrote nothing) before
the model draw (0x34780 from 0x34E0C), c33 put back after.
Cost (host time of the hooks): 0.013 ms a frame by day, 0.07-0.15 ms at night (6-26 lamp shadows). Screenshots in the
worktree's .local/shots/compare_*.png (off left, on right).
The user played a night cone challenge on the Mac: cones lit by the street lights and casting shadows, looks good.
Next: Windows; distant cones' lamp shadows show as thin dashes.

### 2026-11-17 - street light shadows: shadow maps only, cheaper; headlight shadows removed (branch headlight-shadows)

- `street_light_shadows` is now 0 (as the console) or 1 (default, shadow maps; an old 3 still means on). Removed: modes 1 and 2
  (soft, from the lamp), 4 (maps cached per car and direction: cheaper but its shadows switched shape), headlight shadows
  (the user was not happy with the look; may be revisited: commits a652f4f, 22e7b39) and the light pool debug view.
- Cheaper, measured on the recorded night race (tools/perf/shadow_report.py, idle machine): the night pass ran twice a frame,
  the second time inside planar_water.cpp's mirrored copy of the view, where the road under the cars is not seen: no street
  light shadows there now. The ground mesh's road gather (0xBF3F0, all of the mesh's time) runs once per car a batch, the
  car's other lights drawing the same list (0x376DE8). Street light zone 1.93 -> 0.86 ms a frame, work p95 11.9 -> 8.8 ms
  (console 6.9); with 6+ cars 13.6 -> 9.3. Screenshots at five moments unchanged. A map costs about 0.045 ms of game thread.
- Not checked: Windows (the fixed map scale is Metal only), other cities.

### 2026-11-16 - street light shadows from shadow maps, more lights (branch headlight-shadows)

- `street_light_shadows` 3, now the default: for each light the night car pass 0x32D10 keeps, the day's machinery is pointed at
  the lamp: the sun's direction (0x49EE8C) and colour (0x49EEA8) set to the lamp's, the car's depth map drawn (0x1892E0), its
  ground mesh drawn with it (0x21920), the sun put back. The car's true shape instead of the flattened hull's angular layers,
  and it reaches under the car. Shade per light: the mesh's base / (base + colour x -dir.y) solved for the light's shade to the
  power 4 (the console's hull overlaps itself; the mesh multiplies once).
- Several lights at once: draw_filter.cpp's one-shadow stencil (for the day's per-car shadows) is off at night, so each light's
  shadow compounds.
- `street_light_reach` (percent, default 200): each street light's radius scaled during the pass (records [0x2D97FC], count
  [0x2D9800], +0x28 and +0x2C; 0x409E0 cuts a light off at its radius), and the ground mesh's 4 m radius with it (12 m at most).
  On the recorded race: 21,300 shadows at 100, 64,000 at 200, 108,600 at 300.
- The user played it: "looks great"; multiple moving shadows from the lights. Cost: one depth map and mesh per car per light,
  300 to 800 a second: a clear frame rate dip (not measured). Ideas: the nearest N lights per car, a smaller map, every other frame.
- Not checked: Windows, other cities' light layouts, the perf recorder's numbers.

### 2026-11-16 - street light shadows: soft, and cast from the lamp (branch headlight-shadows)

- The game's own street light shadows are the night car pass 0x32D10: per car in view, the road plane under it, the lights within
  50 m (grid 0x2D9808), and per light the car's shadow mesh (0xC7C00) flattened by D3DXMatrixShadow (0x194C8C) toward the light
  as a direction (w 0), a multiply of one shade: hard edged. Found from a recording of a night race in the user's profile
  (`.local/shadowfix/rec`): skipping 0x32D10 removes the shape; the blob, light pool and sun mesh do not.
- `src/game/night_shadows.cpp`, setting `street_light_shadows` (F1; Recomp > Detail > Street Light Shadows; default 2):
  1 soft, each shadow drawn 9 times from points on a 0.6 m disc over the lamp, each pass's vertex colours to the power 1/9
  (caught in SetVertexDataColor, headlight_shadows.cpp); 2 also from the lamp as a point (w 1). Each matrix is built the XDK's
  way (sign opposite to the D3DX documentation) and scaled to the game's final w (0x30AE0 divides the game's by d): the draw is
  W-buffered, so a different w put the shadow behind the road or behind the camera. With one sample and no radius it equals the
  game's matrix (largest difference 0.0000).
- Evidence: replays of the recording, same frame (read 41 x 120): mode 2 keeps the shape with a graded edge where the console's
  is a hard line; no traps. Not checked: Windows, other cities, frame time with many lights.

### 2026-11-16 - headlight shadows in the light pool; pool debug view (branch headlight-shadows)

- `src/game/headlight_shadows.cpp`, setting `headlight_shadows` (F1, on): at night, cars inside the followed car's headlight
  beam cut their shadow out of it. The beam is one triangle strip per car in the light pool's alpha (0x32850 -> 0x1F2A0 ->
  0x1D4A0, blend ONE ONE, car space y -0.3, forward -z, 12.7 m long). Its vertex calls are caught (0x1C0C50, 0x1C0C10,
  0x1C0CF0), each occluder's footprint (+0x44, rows +0x14/+0x34, 0.9 x +0xA8 / +0xAC) is pushed away from a lamp into a
  hull, the hulls are subtracted from the strip on the CPU, and the rest is drawn as a triangle list with the game's own
  state and matrix, once per lamp (front corners) at half strength: a soft edge. No stencil: the pool's depth is LIN_D16.
- `src/game/pool_view.cpp` + hook on 0x178300: `PGR2_POOL_VIEW=1` draws the pool's alpha and colour top left.
- Evidence (Metal, muted night demos, `PGR2_NIGHT=1`): all five play to the end, no traps; cars are in the beam at
  22-50 s and 221-240 s; the cut takes 15-25% of the beam's area then (`PGR2_HL_LOG=1`: e.g. 21 of 141 m2) and shows in the
  pool view's alpha. Unbinding the pool from the road removes the light around the car (beside it 113 to 51 of 255), and
  removing the beam strip removes the beam ahead (79 to 45), so the road's headlight light is this strip.
- Limits: only the followed car's beam is in the pool (no other car's was drawn in any demo); a shadow lies behind its car
  as the lamp sees it, which a chase camera mostly sees the car itself cover; the pool is 256x256.
- Not done: Windows (D3D11/12) build, an in-race (non-demo) night check, a fade along the shadow, `scripts/smoke.sh`
  (headless Linux harness, not on this Mac).

### 2026-11-15 - demos and replays keep fixed game time above 30
- Races above 30 take game time from the clock (0x2919AD, since 2026-11-01), so a late frame takes more physics steps.
  Replays and demos are their inputs simulated again: with the clock's uneven steps the cars left the recorded line
  (the demos "out of time" again after the render thread merge made frames less even). Recorded pad runs never showed
  it, as XBE_PAD_PLAY already keeps fixed time.
- hooks.cpp (frame step 0xD90F0): fixed time while the attract demo (0x38384C, the PGR 2 Demos too) or a replay
  (0x383190's mode, bit 4 of its entry) plays; the log says "a replay: game time fixed" when it changes.
- Evidence: muted `demos` run, the switch logged at the first demo, all five played to the end, no camera parked
  except the last demo's end (as in older runs). Not run: the demos from the menu without a pad recording (the case
  that was wrong), Windows.

### 2026-11-15 - night: car headlight coronas back (Metal)
- Coronas were missing or reduced to a dot beside the lamp, with stray dots over car bodies. Three faults:
  the visibility ring (512 KB) passed Metal's 256 KB visibility offset limit, so every query in its upper half read 0
  (all 147,000 such reports in the demos); counts were reported in pixels while the game divides by its multisample
  count (2), halving every corona; and the corona quads (screen space, no depth test) were squeezed toward the centre
  as HUD, off their lamps and over the car's body.
- Fixed: SDK ring 1 << 15 and State::count_samples (all three renderers); hooks.cpp wraps the light pass 0x42CE0 with
  hud_aspect 100 so it is never squeezed.
- Evidence: the five night demos (PGR2_NIGHT=1): full coronas with streaks on the 350Z and MINI, on their lamps; the
  GTO's dots over its boot gone; the attract 2D still squeezed. Research notes: .local/research/night-races.md.
- Next: smoke run, an in-race night check (mirror too), D3D11/D3D12 build on Windows.

### 2026-11-10 - smoke: a tread temperature for each wheel decides how much smoke
- From the literature (FINDINGS: sliding drives what comes off a tyre, rubber smokes from about 200 to 400 C): the timed
  burnout build-up is replaced by a tread temperature per wheel, heating with its slip and cooling with the air and the
  car's speed; smoke from 0.35 (cold) to full between 200 and 400 C, a burnout's puffs and swirl with it. 7 tuning
  values (Tyre heat in the lab, which shows the rear tyres' temperatures), 68 in all, game and lab the same. Lab:
  burnout full at 4 s, race start light throughout, drift settling at 0.69. The game builds; not run.

### 2026-11-10 - smoke: burnouts build up; race starts in the lab; lighter in shade
- Harry: burnout smoke started too aggressively; a race start's slip should differ from an extended burnout; smoke too
  dark in shadow. A burnout now builds from 35% to full over 3 s (burn_ramp, burn_start, burn_cool), so a launch stays
  light; the lab has a race start mode (wait, launch with fading wheelspin, repeat); shade 0.8 (was 0.45). 64 tuning
  values, game and lab the same. The game builds; not run (checked in the lab).

### 2026-11-10 - smoke: burnouts off the tyre, as in Harry's reference photo
- A burning-out wheel's puffs come off the tyre's tread round its back, leave along it and spill out of its face,
  bigger, denser, thick at once, and more of them (7 new tuning values, 61 in all, game and lab the same). Lab close-up:
  the tyre shrouded, the smoke rolling off it and out behind. The game builds; not run (checked in the lab).

### 2026-11-10 - smoke: tight vortices at speed, burnout swirl, city wind
- Harry: tight vortices when a car goes through fast; wind across the track; burnouts with tight swirls round the
  wheels, unlike skids. Lab first, then smoke.cpp (built, not run; Harry checks in the lab): trailing vortex cores
  shrink with speed and smoke follows strong car air faster; a burnout (smoking at low car speed) puts a vortex round
  each tyre's axle; the wind is ours (the game has none, FINDINGS), per city from Cities.Ini's order. 11 new tuning
  values, 54 in all, the same in the game and the lab (checked by script).
- To check in the game: the car frame rows at +0x14 (logged once if they do not read as a rotation).

### 2026-11-10 - smoke: plumes rather than beads
- Harry: the trail looked like separate blobs on the road. Added (lab first, then smoke.cpp, every value in Tune and
  the lab): per-puff size and alpha variation, a 0.15 s fade-in, billowing eddies in all smoke growing with age,
  shading darker near the road, and more rise and growth (defaults in FINDINGS). In the lab the straight slide now makes
  one continuous plume that thickens and rises behind the car. The game builds; not run (Harry: check in the lab).
- The lab's car model is also written as local/car.js, so the lab opened straight from disk loads it (file:// pages
  cannot fetch car.json).

### 2026-11-10 - smoke lab: the game's own car models
- SDK (metal.mm): `XBE_TRACE_DUMP=frame` writes that frame's traced scene (the car draws in the world, their transforms
  and colours) to trace_scene_<frame>.txt. tools/smoke-lab/car_from_scene.py cuts a car out (`--list`, `--car N`,
  `--flip`), puts it in its own frame, wheels on the road, turned by where its windows are, into
  tools/smoke-lab/local/car.json and car.js (git-ignored: the game's model from your disc). The lab loads car.js at start,
  opened from disk or served (car.json needs a server), or by "Load car model", the passing car repainted; boxes when there is none. No textures (tyres drawn dark).
- Made from demo 2 frame 4000 (muted, traced reflections on): 4.86 m, 14302 triangles; drawn in the lab drifting.
  To make one of another car: run a race or replay with traced reflections and XBE_TRACE_DUMP set, then the script.

### 2026-11-10 - smoke: a car's own wake no longer throws its smoke about
- Harry: drifting or sliding, the smoke should not be sent shooting off by the car making it. Each particle now records
  its car (the emitting wheel's +0xD4, while 0xF8D70 runs) and AirAt scales that car's air by `own_wake` (0 by default;
  in smoke_tune.txt and the lab). Demo 2: the mapping matched all 2000 smoking wheels to race cars; lab: mean smoke
  speed 1.7 to 1.1 m/s in a drift. Other cars still stir it.

### 2026-11-10 - smoke lab, live tuning file, heavier smoke, no more smoke over the cars
- tools/smoke-lab/index.html: the wheel smoke (0xF87F0, 0xF8D70, 0xF8A50, 0xF8630, the draw) and smoke.cpp's
  additions in a browser (three.js, lil-gui), with a stand-in car (burnout, drift circle, straight slide; speed, slip
  angle, intensity), a second car driving through, every tuning value, the menu settings, air arrows and wake vortices;
  it copies, downloads or opens smoke_tune.txt. Open the file in a browser (no build); the smoke texture is a drawn puff.
- The game reads smoke_tune.txt beside the exe (or PGR2_SMOKE_TUNE) and again within a second of a change: demo 2 picked
  up a file written mid-run ("2 tuning values", the unknown key ignored). 0xF8A50 is now ours (the game's, rand() in the
  same order, with the tuning's numbers).
- Found with the lab: smoke over the cars was the turbulence ratcheting off the road clamp plus vortices not knowing the
  road (28% above roof height, 0% physics off); fixed with image vortices and turbulence damped near the road. The thin,
  quick look was the game's wave emission (only dead particles replaced) starving the wheels once lives grow; now a
  steady rate per wheel and a list as long as the life needs (up to 400, pool 10000).
- Heavier defaults (FINDINGS). Demo 2 (muted, 150 s): no crash, thick low smoke trailing the cars, live count back to a
  few between bursts. Maybe too thick for some shots; Harry to tune in the lab.

### 2026-11-10 - tyre smoke that never died; stronger vortices
- Harry: at 1x the smoke never dissipated. Our bug: the replaced particle update read rand()'s result from ctx.eax after
  CallGuest (which restores the caller's registers), so each particle's draw was fixed and about half at Console
  duration never finished their tail. Now it uses CallGuest's return value; demo 2 (PGR2_SMOKE_LOG now logs the pool's
  live count) falls to 1 to 5 particles between bursts. The earlier "lasts too long" was likely this, so smoke_duration's
  default is back to 100 (the console's 2.6 s; game smoke is typically 2 to 5 s, FINDINGS).
- Vortices stronger: circulation 1.2 x speed (was 0.6), core 0.5 m (0.3), wake kept 2.5 s (1.5) fading over 1 s (0.6),
  turbulence 60% (35%). Demo 2: smoke curls up in columns beside and behind the cars.

### 2026-11-10 - tyre smoke: more, smaller particles (the 50 a wheel lifted)
- Setting `smoke_density` (Recomp > Detail "Smoke Particles": Console, 2x, 3x, 4x; 300 by default, `PGR2_SMOKE_DENSITY`):
  each wheel holds 50 x the density (up to 200; 0xF87C0 hooked, 0xF8C00 replaced), grows that many times as fast
  (extra 0xF8D20 spawns after 0xF8D70, spread between the wheel's last and current place, the game's rand() state put
  back), each particle 1/sqrt(density) the size, growing to match. The draw 0xF8F50, whose stack holds 50, is called per
  48 of the list, each part's alphas scaled by the whole list's screen-coverage fade.
- Demo 2 at 3x (muted, 150 s, 29 shots): no crash; the smoke is finer and shows the wake: lifted into a plume behind a
  passing car, trailing and spread. To try on Windows/macOS in a race: the look at 2x/3x/4x and the frame rate (each
  long list costs a projection call per particle for the fade).

### 2026-11-10 - smoke physics: each car's own smoke no longer rides with it
- Harry: the physics showed even less than before. Not a missing path: with `PGR2_SMOKE_WIND="0 6 0"` (a test wind added
  to the air at every particle) the second demo's smoke rose in columns, so the air reaches what is drawn. The cause was
  the body term: potential flow round a 1.8 m sphere put the rear wheels inside it, where the formula carries the air
  forward at more than the car's speed, so each car's smoke was dragged along at its wheels rather than trailing.
- Now: the sphere is scaled to a 2.2 x 0.9 x 0.7 m half-size hull and applies only ahead of the rear axle (behind a car
  the flow separates into the wake, which the slipstream, vortex pair and turbulence model); the ground clamp
  (each particle's spawn height, from 0xF8A50) keeps the downwash's smoke on the road.
- Demo 2 (muted, shots 04/11): smoke now spreads out to the side and trails back over the wall where physics off
  leaves it bunched at the wheels. Finer swirls need more, smaller particles: each emitter is held to 50 by the
  0xF8F50 draw's stack array, so that draw would need replacing (or calling in batches of 50) first.

### 2026-11-10 - tyre smoke: the console's duration at any frame rate, longer if wanted, up to 5000 particles

Read from the code (FINDINGS.md, "Tyre smoke and other particles"): the smoke's faint tail lost one alpha step a frame, so
at 60 fps it lasted half the console's (about 1.6 s against 2.6 s for full smoke), and all wheels share 400 particles.
`src/game/smoke.cpp`: the particle update (0xF8630) times the tail in seconds; setting `smoke_duration` (Recomp > Detail
"Tyre Smoke": Console, 1.5x, 2x, 3x, 4x; `PGR2_SMOKE`) slows both fade stages; the pool gets 4600 more records (5000)
and each wheel's emitter holds 50 x the duration (at most 200) from the next race. Builds; not run (the user tests).
Then: cars stir the smoke they drive through (`smoke_physics`, Detail "Smoke Physics") and smoke made in shade is
darker (`smoke_lighting`, Detail "Smoke Lighting", from the car's brightness, the city's baked shade flags). Builds;
not run. Each particle keeps the light it was made in.
Then (the first stirring too weak to see: a car is within 4 m of a puff for a quarter of a second): smoke now eases
towards the air's velocity, and the air holds each car's wake for 1.5 s (slipstream, trailing vortices, flow round
the body, turbulence; FINDINGS.md). Duration choices 0.5x to 3x, 0.75x by default (4x had been found too long).
Builds; not run.
Crash soon after a race started (the user): the smoke draw copies each wheel's particles into a stack array with room
for about 50, and the raised per wheel limit overran it. The limit is back to the game's 50; the pool stays at 5000
(the game's 400 ran out with several cars smoking). A 150 s replay of the race recording: no crash, the extra records
in use from 48 s.

### 2026-11-14 - upstream performance work merged: prep thread, NEON state compare (branch upstream-perf; SDK upstream-perf)
SDK `upstream-perf` (from `macos-port` 44c0b8a): hk21x/XboxXBERecomp main (60fc186) merged. Conflicts kept ours for the aspect/16:10 settings code (`settings.cpp`, `app.h`), both for the rest. The render thread's prep thread assembles each draw one step ahead; `MetalBackend::DrawAssembled` takes its result in place of `Assemble` (on by default, `XBE_PRE_ASSEMBLE=0` off). The state compare in `render_thread.cpp` is NEON on arm64. Metal skips its 3 KB vertex constant compare when `State::vsc_gen` is unchanged. `msl.cpp` translates upstream's Wine-friendly `ilu_rsq`/`ilu_log` text back to infinities (without it every shader failed and the picture was black). `XBE_CHECK_PRE=1` compares each prep assembly with a second one in Metal's `DrawAssembled`.
Evidence (muted demos, M4 Pro, race_fps 120, fps_cap 120, perf recorder on, frames with 1500+ draws, warm cache, runs interleaved, two runs each): reflections build 74 and 84 fps / merge with prep thread off 89.7 and 90.2 / prep thread on 99.2 and 99.5. Frames over 12.5 ms 41.7% to 42.0 / 30.7 / 13.7. 1% low 36 / 47.5 / 56.6 fps; p99 27.5 / 21.0 / 17.7 ms. Assemble stage 2.9 / 2.2 / 0.01 ms, state send 4.2 / 1.6 / 1.8 ms, drawing-thread draw time 9.8 to 11.3 / 8.5 / 7.0 ms; GPU 8.1 / 8.1 / 7.6 ms. 40.4 million draws with `XBE_CHECK_PRE=1`: 0 assembled differently; `XBE_CHECK_STATE=1`: 0 stale vertex constant counts (606 draws "state differs", only in one scene, probably the title changing state after the check's copy).
Not shown: pixel identity. The demos do not repeat at the moment, baseline against baseline differs in 3 of 10 shots (65%, 45%, 56% of bytes), and shots 1 and 2 differ from the merged build every time (an attract camera at another time, cause not known). The merge also took upstream's kernel changes (DPC at dispatch level). Not merged: the main repo's origin/main (16:10 hooks, 1.6.2/1.6.3), D3D12 pipeline code is carried but not built or run here. Next: find why shots 1 and 2 differ, the main repo merge, then `XBE_MERGE_DRAWS` and cube face resting stay off.
### 2026-11-11 - cheaper ray traced reflections; a crash leaving a race

**Ray traced reflections, cheaper** (SDK Metal backend, `src/game/car_reflections.cpp`). Three changes, all on with traced reflections:

- **Rasterised W for traced draws.** Traced car draws take their W-buffer depth from the vertex shader: exact at each vertex and interpolated across the screen, never nearer than the pixel's own w. Their pixel shaders no longer write depth (`gpu::DrawAdjust::raster_w`, vertex `hud.w == 2`). A shader that writes depth runs before the depth test and outside Apple's hidden-surface removal, so every hidden car pixel used to trace its ray.
- **Per-draw cull.** A draw whose car has no other car within the ray's reach is drawn untraced. The others test only their nearby boxes, at most four, from constants (`DrawConstants::tbox`); `XBE_TRACE_DRAWCULL=0` turns this off.
- **Gate.** Each opaque traced draw is drawn three times:
  1. with the cube shader, which has no ray code;
  2. a gate draw (`PixelKey::trace_gate`, `kPsTracedGate`) that writes no colour and marks stencil bit 7 where the pixel's ray meets a box;
  3. the ray shader, at depth EQUAL and only on marked pixels, clearing the bit.

  Any `intersect` in a fragment shader cost about 1.1 ms a frame even when never reached, and the gate removes that for every pixel whose ray can't hit a car. `XBE_TRACE_GATE=0` turns it off.

**Evidence.** Measured on the PGR2 demos at 2560x1600, render scale 3.33, MSAA 4x, M4 Pro, with `XBE_PERF`, counting the Hong Kong, Washington and Florence racing (Chicago and Barcelona have one car each):

| | GPU ms a frame (mean) | p95 |
|---|---|---|
| traced, before | 19.0-19.8 | 33-35 |
| traced, now | 16.0-16.15 (three runs) | 23.4-24.0 |
| untraced | 14.6-14.85 | 20 |

So the tracing overhead falls from +4.7 to +1.3 ms over untraced. Washington goes from 24.1 to 18.1 ms. Checked again after the test switches were removed, the next day: traced 16.65 and 16.70 ms, untraced 14.94 ms that day (+1.7).

- **Visual checks.** The hit view (`XBE_TRACE_DEBUG=1`) puts its hits in the same places with and without the gate, and the normal shots show no artefacts.
- **Tried and dropped:**
  - one ray per 2x2 quad: slower;
  - the acceleration structure's build flags: no gain; the scene is about 14k triangles, built in 0.08 ms;
  - a 30 m ray: no gain.
- **Played by hand on this build:** races with no issues seen.

**Crash leaving a race** (`src/game/hooks.cpp`). `Reshape`, at the menus' change to 4:3, read a camera the game had freed and decommitted, which ended in SIGBUS in `Same`. `Same` now checks the camera's memory is committed (`mem::IsCommitted`).

**Open.** In the bumper, hood and cockpit views the player's car shows in no other car's reflection:

- **Ray tracing:** the game does not draw its body in those views, so it is not in the traced scene.
- **The cubes:** with "Cars in Reflections" off they hold no cars.
- **The tried fix:** treating the followed car as drawn in other cars' cube passes did not show it, even with Cars in Reflections on. It is not in this commit.

The full measurements are in `.local/research/rt-results.md` in the rt-optimise worktree.

### 2026-11-09 - mirror corruption, 16:10 full screen, frame pacing

- Coloured blocks in the mirror and a flickering HUD (Sydney at night, MSAA 4x, full screen): the Metal renderer's three
  frame rings were guarded by three permits taken after each commit, so a fourth frame wrote the first one's ring while
  the GPU still drew it. Four rings, three frames queued. Confirmed clean on the Mac. Two queued (the first fix) cost
  frames: race recording, MSAA 4x, 2560x1600: 1.7% of frames over 25 ms queued two, 0.9% three, 0.3% three with AO off.
- 16:10 full screen: the window opened 1280x720, so the TV shape latched at boot was 16:9; it now opens at the screen's
  shape and the game boots in its 4:3 mode widened to 16:10. Confirmed on the Mac.
- Hitches after these changes were shader compiles (the cache drops when the shader generators change); smooth once
  rebuilt.
- Open: a one pixel bright line beside each tachometer numeral with MSAA on or sharp 2D off (scale 3.0). Not the
  texture's edge (an inset of reads at straight 2D edges changed nothing) nor centroid sampling.

### 2026-11-09 - menus at 4:3, title 2D at 4:3, 16:10 filled, tachometer lines

- Menus: no menu code reads the widescreen flag 0x48614C (its readers: the 3D views, the race HUD 0xE5CF0, 0xD95B0,
  0xA7E20), so a console in widescreen sent the 4:3 menus out stretched. Outside a race (0x49E110 clear) the frame is
  now 4:3 with bars each side (SDK app::g_frame_aspect_cap; the menus' 3D views follow through ApplyAspect). Option
  menus_4x3 (on), F1 Display row "Menus at 4:3". The attract demo (title screen, PGR 2 Demos; 0x38384C) stays wide
  and its 2D is squeezed into the centred 4:3 (SDK gpu::State::hud_aspect).
- The race HUD at 16:9 is the game's own widescreen layout (0xE5CF0 moves and resizes elements when the flag is set;
  the gear dial's hub comes out round), so it is left as the console shows it.
- 16:10: Harry's aspect-16x10 work brought over by hand (SDK fills_narrow_screens, app::HudAspect, the latched TV
  mode; PGR2's 4:3 views widened from 0x2790FC). Mac run at 2560x1600: race filled at 1.6, HUD 4:3 in the middle,
  mirror narrowed, menus 4:3 with bars.
- Tachometer lines (sharp 2D): the numerals 0 2 4 ... are packed in a row of 2209006976's sheet and each quad ends at
  the centre of the gap's last texel; the enlarged copy moved the next numeral's edge half a texel into it. SDK
  UpscalePicture: the middle pixels of a texel under half covered keep at most its alpha. Lines gone in a race run.
- Muted runs on the Mac (race and demos recordings). Windows to confirm, notably the live frame shape switch at each
  menu and race change.

### 2026-11-09 - Metal: baked ambient occlusion for the city
New: `sdk/runtime/gpu/baked_ao.{h,mm}`, `src/game/baked_ao.cpp`, setting `baked_ao` (60%, F1 > Picture "Ambient Occlusion", `PGR2_BAKED_AO`). MACOS.md, "Baked ambient occlusion", has the method. The city's static draws are known by vertex data, index address and count (a census of the demos before the render thread's copy: 36,663 keys, triangles never changed under one); their triangles are baked in the background against everything the city has shown and kept in `metalcache/ao`. Pixel shaders read the value by `[[primitive_id]]` and barycentrics; Apple GPUs give a strip's odd triangles their barycentrics in the bake's own order (the other order drew diagonal seams).
Grey roads fixed: the city is wound either way (a probe of Hong Kong's road: normal straight down, one layer, 4 of 400 rays upward hit anything) and every face on screen reports front facing (`XBE_AO_DEBUG` views of front facing and of strips), so neither the winding nor the screen says which side is seen; a road read its underside. Now each triangle is baked on the side of the camera that first drew its mesh (c[126]; 16 to 20% of triangles are behind their winding), and hits on near-parallel layers within 25 cm are skipped. The road reads open, barriers and rails shaded only in their creases; one side halves the bake (Hong Kong 6.1 s).
Evidence, muted demos with the recorder (AO off / first run baking / second run from the cache): 59.8 / 59.6 / 59.8 fps, frames over 18.5 ms 2.90 / 3.06 / 3.08%, GPU mean 7.1 / 6.8 / 7.2 ms, drawing-thread draw time 5.57 / 5.74 / 5.65 ms. A city bakes in 7 to 14 s of background GPU time (Hong Kong: 33.6 million points against 649,386 triangles in 14.5 s). Screenshots 5 to 10% darker on average at 60%.
Open: the files are large until compacted (rebakes append); the second run rebakes most meshes, since the first run bakes early meshes against a partial city. The frame time numbers above are from the two-sided bake. Next: smaller files.

### 2026-11-09 - demos and replays out of sync: RSQRTSS and RCPSS as the Pentium III answers them
PGR2's replays are its inputs, not the cars' positions (the five demos, `data/Replays/Replay.*` on the disc, are 2.9 to
7.6 KB for a minute of six cars), so the race is simulated again from them and has to come out the same to the bit.
The recompiler translated RSQRTSS/RSQRTPS as an exact `1.0f / std::sqrt(b)` and RCPSS/RCPPS as `1.0f / b`. Intel's
processors, the Xbox's included, answer with a 12 bit approximation from a table, and PGR2 refines it with one Newton
step (0x1DFB8: rsqrtss, then y * (3 - x y y) / 2), so every one of the 270 RSQRTSS sites (none RCP) gave other last bits
than the console's, and the replayed cars slowly left the recorded line.
- SDK: `runtime/cpu/sse_approx.h` answers both as Intel does: the result depends on the top 11 mantissa bits (RCP), or
  the top 10 and the exponent's parity (RSQRT); two tables of 2048 taken under Rosetta 2, whose RSQRTSS(1.0f) and
  RCPSS(1.0f) give 0x3F7FF000 as Intel's processors do. The functions match Rosetta's instruction for all 2^32 inputs
  (special cases included). `codegen_fp.cpp` emits `sse_rsqrt(b)` / `sse_rcp(b)`; the header is shipped with the
  compiler files for the build on the player's PC. Generated code has to be made again (the build does it).
- Evidence (`demos`, Metal, muted, `SHOT_EVERY` 4 s). Before, at race_fps 60: Hong Kong's Camaro hits the barrier about
  20 s in and sits there (the camera stays at -460.2 7.4 -271.0 from pass 1801 to 2401), Washington's Skyline hits a
  barrier, Chicago's GTO stops against a pillar for its last 20 s, Florence's Leon stays at a barrier for its last 20 s,
  Barcelona's 350Z ends up sideways. The same at race_fps 30 (Hong Kong parked at the same camera, pass 901 to 1201).
  After, at 60 (two runs) and at 30: all five drive their laps to the end, no car parked on a barrier. Hong Kong's chase
  camera reads -330.3 6.7 42.5 at 30 (pass 1201) and at 60 (pass 2401): race_fps does not change the simulation. The
  log's camera at a given pass differs by up to a metre or a camera cut between two runs of one build (frames are not
  locked to game time in the intro), so it shows where the car is, not that two runs match to the bit.
- So race_fps was not the cause (MACOS.md's note of 2026-11-07); the demos were wrong at 30 too. The pad recording
  `demos.pad` is made at 60 and does not walk the menus right at 30 (the demo ends sooner, the cursor moves on).
- Not settled: whether the replays are now bit exact with the console. No reference to compare with; x87 FSIN, FCOS,
  FPATAN and F2XM1 are still the host's double results (the console keeps 64 bits in the register), a possible last bit
  difference left. Windows and Linux builds untested (same code path).

### 2026-11-09 - Metal: MSAA on the scene
`gpu/metal.mm`, the existing `msaa` setting (Picture page): full-screen targets and their depth draw into multisampled twins, and each pass resolves into the normal target as it ends (first sample for depth and stencil), so everything that reads a target is unchanged. Not the water's reflection or the cubes. Smooth Alpha Edges works with it. Builds; not yet run.

### 2026-11-09 - water reflection: half rate when frames run over budget
`src/game/planar_water.cpp`, `water_update` (default 1; Performance page, "Water Updates"; `PGR2_WATER_UPDATE`): 0 every frame, 1 every other frame while over budget, 2 always every other frame. A kept frame shows the reflection of the frame before. First trigger (one game-thread frame over budget, hold 45) stayed on for nearly the whole race (recording 20261109-015208: half of all frames skipped, frames over 18.5 ms 7.3% to 1.2%), since at half rate the game thread's own frames alternate long and short. The second rule (three of eight overlapping pairs, held while the reflection cost at least 80% of what it did at the start) stayed on too (recording 20261109-020408: one hitch at frame 241 started it, half rate to the end, at 7 ms of work): a reflection always costs about what it cost, so it measured nothing. Now pairs do not overlap, so one hitch is at most two; three slow of the last four start it; it lasts 2 seconds, then full rate is tried again, a return within 5 seconds doubling the wait up to 16 seconds. Replayed over that recording's frame times the trigger fires in 4 stretches, all real dips.

### 2026-11-09 - Metal: lighter constant uploads, all passes encoded on workers
`gpu/metal.mm`: the constant block is copied to the ring once, and draws that aren't fixed function skip wv to lt (only those vertex shaders read them). Comparing goes against a cached copy: comparing against the write-combined ring cost 1 ms more. `RunWanted` now takes every pass to a game target, not just the cubes (`XBE_PARALLEL_SMALL=1`: cubes only, `XBE_NO_PARALLEL=1`: none). Locked Hong Kong demo, fps cap 30, render 100, same 68 frames of 8,000+ draws: drawing thread 21.0 to 19.0 ms (constants 2.7 to 2.0, geometry 3.2 to 2.0), GPU unchanged at 14.6. Texture and state stages did not move: recording a call costs about what the call did. Against the old build, cubes-only runs are identical; with all passes about 28 pixels a screenshot differ, by at most 2 of 255 (cause not known). Next: Water Far Detail at Low, or lighter recording, for the rest of the 4.4 ms target.

### 2026-11-09 - macOS: render scale 100% is the screen's size in points
`app::RenderScale` divides by the window's pixel density unless a size is set by hand. A display that looks like 2560x1600 was rendering a 16:9 frame at 5120x2880 (its 5120x3200 backing pixels); 100% now gives 2560x1440, 200% the old size. Builds; not yet run. Recordings before this date are at the old size.

### 2026-11-09 - open: small trackside objects missing from the race view
Seen by eye in a Hong Kong race (recording `20261109-011422`), the first run with `water_far_detail` at its default. Cause unknown. Against the limit: it only rejects for the water camera while the reflection draws, and the main camera's kept boxes (498 before, 497 with it) and small nearby objects did not change. Not yet done: set Water Far Detail to Full at a spot with missing objects (at once, so it settles this). Other suspect, unconfirmed: the object queue at 0x436D90 drops entries past 1000 (0x116A20).

### 2026-11-09 - water reflection: far detail limit
`src/game/planar_water.cpp`: the water camera's box test now rejects far, small city blocks (`water_far_detail`, default 2: beyond 400 m with a radius under 50 m; `PGR2_WATER_FAR=0` turns it off; Performance page, "Water Far Detail"). From a whole Hong Kong race's objects.csv: estimated 34% of kept boxes and about 1,100 draws in the dips. Builds; not yet run. Next: a recapture of the race, and a look at the skyline in the water at each level.

### 2026-11-09 - water reflection: area culling and a size setting
`src/game/planar_water.cpp`: the mirrored camera's two culling tests (0x184AD0 spheres, 0x184F10 boxes) also reject what lies outside last frame's water on screen, widened for the ripple's bend (`water_area_cull`, on by default, `PGR2_WATER_AREA=0`). Water Reflections in Recomp > Reflections: Off, 50%, 75%, Full (`water_scale`, `PGR2_WATER_SCALE`), Full the default; the SDK draws that pair of targets smaller (`gpu::g_small_target`). Builds; the picture and draw counts are not yet checked.

### 2026-11-09 - render size from the visible picture (Mac)
SDK `app/settings.cpp` `RenderScale`: on the Mac the height is the picture's on screen, not the window's. A 16:9 frame in a 16:10 window was rendered at 5689x3200 in a 5120x3200 window (about 23% more pixels than shown); now 5120x2880. Note: macOS's backing size is what is rendered, 5120x3200 on a display that "looks like" 2560x1600.

### 2026-11-08 - wide reads capped at 5 taps a side
SDK `gpu/d3d_common.cpp`: a kTexWide read takes at most 5 taps a side over the same width (`XBE_WIDE_TAPS=n`, 0 no cap). The box is 3 host texels wide whatever the render scale, while its taps grew with the scale: 14 a side at 5689x3200. The replay and post-race blur draw: 27.9 to 4.2 ms there. Not pixel-identical to the full count; the user preferred the look. Two hand runs: one with a few visual glitches (not described or captured), one with none. Those screens remain GPU limited at that size (GPU busy 23 of 24 ms a frame).

### 2026-11-08 - post-race screens: reports waited for again
Not waiting for visibility reports garbled the post-race menu on Metal (user: fine with `XBE_REPORTS_BLOCK=1`, garbled without). `src/game/hooks.cpp` sets `gpu::g_reports_wait` while 0x383984 (results done; cleared by the next race's setup) is set, and the drawing thread then waits as before. Live races keep the gain. Builds; not yet seen on that screen. That screen is slow either way (frames of 67 to 110 ms), not looked into.

### 2026-11-08 - reflection passes encoded on worker threads (Metal)
SDK `gpu/metal.mm`: while a run of small square passes is made, a recorder (`RecEnc`, `RecBlit`) stands in for the encoders; a GCD worker replays the list into a command buffer enqueued when the run began. Visibility-tested draws and read-backs end a run. `XBE_NO_PARALLEL=1`: off. Evidence: demos, every-frame car cubes, frames 1000 to 4400, two runs each (M4 Pro), off / on: drawing thread 15.3 / 14.3 ms, frame 18.25 / 18.0 ms, slow frames 6.8% / 6.9%, GPU busy 13.1 / 14.3 ms, command buffers 1.9 / 4.2 a frame. Locked 30 fps picture against the earlier build: one shot identical, the other 99.99% (0.001% over 8 of 255, max 34), cause not known. Not checked: results screens and replays.

### 2026-11-08 - the drawing thread: first savings
SDK: Metal skips texture and sampler binds the encoder already has (18000 to 3800 texture binds a frame); `vertex.cpp` scans index ranges with NEON, writes index lists directly, converts float and colour elements in their own loops, and keeps one sequence vector. Evidence: demos at 200% and a locked 30 fps, frames 1000 to 3000: drawing thread 12.4 to 11.1 ms, vertex building 3.4 to 2.5 ms, texture binding 0.97 to 0.70 ms; both test screenshots identical to the pixel to the earlier build. One run.

### 2026-11-08 - the replay blur's cost: found, not yet fixed
The draw is PGR2's own 4 point downsample of the frame (FVF 0x404, four stages reading one 640x480 linear target a texel apart; 320x240 target). Each stage's kTexWide read is an n x n square of taps (n = 12 at a render scale of 200%), about 576 reads a pixel: 18 ms of GPU at 200%. Sdk `metal.mm` `WideAcross`: averaging across once per target leaves the draw a column of taps. Same to the pixel for one-texture quads (the glow chain) in the demos; the blur still differs (74 to 80% of pixels identical, 1 to 4% over 8 of 255) with any of the mappings tried, so it keeps the square. With it the blur took about 2.7 ms.
Test for picture changes: `fps_cap = 30` in the run's settings, `XBE_MUTE=1`, the demos, screenshots at fixed reads: two runs of one path are identical to the pixel. Without the lock, runs differ by a quarter of the pixels. `XBE_WIDE_FULL=1`: no averaging across.
Removed (user, 2026-11-08): with the route on for the glow, replays and the post-race menus broke. The code is gone; every wide read is the square of taps again.

### 2026-11-08 - performance recording, GPU detail
`encoders.csv`: every Metal encoder of one frame in ten (kind, pass, target and depth size and format, load and store actions, draws, first draw's shaders and texture, vertex and fragment time). Clears, the final pass to the screen and blits are now timed (columns gpu_clear_ms, gpu_present_ms, gpu_blit_ms); before they were in no pass. One frame in 120 gives each screen-space draw its own encoder, to time the replay's full-screen draws one by one. Report sections for all three. Builds; not yet run. The replay blur is to keep its quality: only cheaper ways to the same picture.

### 2026-11-08 - performance recording, more detail for optimisation
SDK `app/perf.{h,cpp}`: frames.csv gains the stages of a draw on the drawing thread (from the CPU's counter), the game thread's state comparison and hand-over, counts of encoders, command buffers, binds, bytes copied, constant uploads and state changes, the core each main thread was on, memory, live textures, ring use and thermal state. `src/game/perf_zones.h`: time and calls of the game's view, water view, cube pass, car cubes, flush, car queueing, world draw and shadows. New report sections. `XBE_MUTE=1` (Mac) silences a test run. Builds; not yet run.
Profile before this (`sample`, 15 s of a demo, every-frame car cubes): drawing thread 98% busy (vertex building 25%, geometry 17%, texture binds 12%, constants 10%, the Metal driver 26% across them); game thread 74% busy, of which about 45% the state comparison and 38% game code.

### 2026-11-08 - the report stall removed on Metal
SDK `gpu/metal.mm`, `render_thread.cpp`: when the title asks for a visibility report without waiting (`Kick`), the drawing thread commits and goes on rather than waiting for the GPU; each command buffer's completion delivers the reports it finishes, under a lock (`XBE_REPORTS_BLOCK=1` restores the wait). Other backends unchanged. The recorder also has the game thread's waits on the drawing thread.
Evidence: the demos with every-frame car cubes, frames 1000 to 4400, two recordings each (M4 Pro): blocking / not: frame 24.3 and 22.6 / 19.4 and 19.5 ms, slow frames 38.8% and 26.8% / 8.9% and 9.8%, report wait 5.3 and 3.4 / 0 ms. The game thread still waits 3.8 ms a frame on fences (was 7.5 to 9.5). No crashes.

### 2026-11-08 - the cars' cubes take turns
`car_cube_every` (3 by default, `PGR2_CAR_CUBE_EVERY`; Recomp > Reflections "Every Car's Own Reflection": Off, Every Frame, 1 in 2, 1 in 3, 1 in 4): each other car's cube is redrawn one frame in that many; every car's place is still updated each frame, as its draws are matched by it.
Evidence: the demos, frames 1000 to 4400, two recordings each (M4 Pro, 60 a second). Every frame / 1 in 3: frame 20.75 / 17.75 ms, slow frames 22% / 5.6%, draws 6852 / 4356, drawing thread 16.8 / 10.9 ms, game thread 12.0 / 8.5 ms, GPU 10.3 / 7.0 ms. Not compared by eye. Fix: the recorder's view mode read a stale pointer as a demo ended (bus error while recording); it now takes only an address in guest memory.

### 2026-11-08 - performance recording, stage 2
GPU busy time no longer counts overlapping command buffers twice. Each encoder's vertex and fragment time from Metal's stage boundary timestamps, credited to the pass of the draw that opened it. The presenting thread's waits for GPU reports (`Flush`) and in the kernel's waits and delays. New passes hud_2d and no_camera, draw kinds, and the city, replay flag, view mode and cars per frame; report sections for GPU by pass, kinds and scenes.
Evidence: 150 s of the demos (M4 Pro): GPU busy 9.4 ms a frame, the passes' stages adding to 6.3 ms; report waits 2.6 ms on average and 7.6 in slow frames; kernel waits 0. "other" is now empty: its draws were made with no camera active (no_camera, 1812 draws a frame, 290k triangles, the heaviest GPU pass). Not known what no_camera holds. The replay flag read 0 throughout the demos. The heavy GPU stretch of the hand recording (2026-11-08 18:23, from 120 s) was not reproduced.

### 2026-11-08 - performance recording, stage 1
SDK `runtime/app/perf.{h,cpp}`, called from the Metal backend and the Mac host; `tools/perf/analyze.py` makes `report.html`. F9 (or `XBE_PERF=1`) records to `perf/<date-time>` beside the executable, F10 marks: a row a frame (interval and target, pacer, drawable and in-flight waits, GPU time from each command buffer's start and end, wall time in draws, shader, pipeline, upload and read-back costs, draws and triangles by pass), each thread's CPU time a frame (mach thread info; the runtime's names, the presenting thread "drawing"), events, the settings. `src/game/draw_filter.cpp` labels passes by the camera being drawn: main, mirror, cube, car_cubes, light_pool, water, other. MACOS.md, "Performance recording".
Evidence: 107 s of the demos recorded and reported (M4 Pro, 60 a second, a new build so shaders compiled): GPU 8 ms a frame; the drawing thread 13 ms and the game thread (guest 14) 10 ms. The common slow frame (25 ms) is the two threads one after the other (17 + 11 ms), not either alone. Draws a frame: car_cubes 1892, other 1654, water 764, main 599, cube 323. "other" is still to be split (2D, shadows, post). Next: stage 2, GPU time per pass and the draw kinds.

### 2026-11-08 - a reflection cube for every car; the Reflections page
`src/game/car_reflections.cpp`: `car_cubes`, on by default (Recomp > Reflections "Every Car's Own Reflection", `PGR2_CAR_CUBES=0`). Step 4 of the car reflections plan. When the game makes its cube (0x1788F0 on the object 0x4862D0) eight more are made the same way, one for each car slot, and freed with it (0x1786C0). After the game's cube pass (0x180040, the cube camera's draw) the pass runs again for each other car with the camera's cube (+0xBEF4) and place (+0xBEF8) moved to that car, that car left out of it and the followed car put in; each other car's draws (matched by their world rows' place, c110 to c112, which is exactly the car's +0x44) read their own cube.
Recomp > Reflections (new): water, live, cars in reflections, every car's own, the cube's distance (camera +0x18, the console's 30 m from 0x291A0C) and object range (+0x20, 0.1 from 0x275BA4) up to the main view's 3000 m and x1, every face every frame (on by default), and on macOS ray tracing with its cars' range and ray length. The Detail page keeps car, mirror and tree detail.
Evidence: headless race, REF_TARGETS: the cube faces hold the road, rails, barriers, lamp posts, traffic lights, near buildings and trees, and the sky at any distance; with the cube at 3000 m and x1 a whole street to the distance. One car's own cube (the prototype): 12 faces drawn, two different places; on Metal 26% of other car draws read it, 352 slow frames of 14012 without and 410 of 13902 with (one pair of runs). Every car's: not measured by me; played on the Mac by hand, works, little cost seen.

### 2026-11-08 - ray traced car reflections (Metal)
`src/game/car_reflections.cpp` and the SDK's Metal backend: `traced_reflections`, off by default (Recomp > Detail "Ray Traced Reflections", `PGR2_TRACED_REFLECTIONS=1`, macOS only). Every car draw's triangles go into a scene built each Present (an acceleration structure); the next frame's car paint and glass trace the cube's direction against it first, shading a hit as the car's own programs do (texture, paint colour, light), and read the cube where nothing is hit. Step 5 of the car reflections plan. The scene is the last frame's, each pixel carried into it by its own car's move since.
Learned: the followed car's programs put it in a world centred on the eye and turned with the camera (c122 to c124), the other cars' in the city's (c110 to c112, eye c126, the model a tenth of a metre a unit); every draw is now taken into the camera's frame, its rotation read off the projection (screen after world, back). The demos' and replays' TV cameras sit 90 to 130 m from the pack, so the first cut-off (cars within 80 m of the camera) left every other car out; now 400 m.
Debug: `XBE_TRACE_DEBUG=` 1 hits, 2 distance, 3 shaded hit, 4 texture, 5 a chrome mirror of the traced cars alone (misses black), 6 alignment (a ray from the camera to each car pixel: green the scene agrees, red short, yellow past, blue nothing). `XBE_TRACE_LOG=frame`, `PGR2_TRACE_CHECK=frame` log one frame's scene.
Evidence: the demos (`scripts/replay-test.sh play demos PGR2_TRACED_REFLECTIONS=1 XBE_TRACE_DEBUG=5`): neighbouring cars' liveries and lights mirrored in the flanks; view 6 all green on every car, where before the fix only the followed car was. Seen by eye on the Mac. Cost not measured since the cut-off rose (before: about 558 slow frames in 70 s against 300 untraced).

### 2026-11-07 - repeatable test runs from a recording of controller 1
SDK `xdk/xapi.cpp`: `XBE_PAD_RECORD=file` records controller 1's changes keyed to the title's reads of it (XInputGetState on port 0), `XBE_PAD_PLAY=file` plays them back in place of the controller, `XBE_SHOT_READS="r .."` asks for a screenshot at those reads (the harness: a snap). `scripts/replay-test.sh` (snapshot, record, play): every run starts from a fresh copy of one snapshot of the saves, settings and shader cache. MACOS.md, "Repeatable test runs".
Evidence: PGR2 reads controller 1 once a frame (600 reads in 10 s of menus, 572 to 578 in a race at 60 that dipped), in loading screens too. A scripted Metal run recorded and played back with no keys: the same menus and race start, screenshots 600 frames apart differing by 0.0 to 0.1 (of 255) through the menus and 0.7 to 0.8 at the race start (animated details). The usual test is now `demos`, the five built-in demo replays reached through Start Player's Game > Options > PGR 2 Demos (recorded by hand once, 43 changes to read 19763): two playbacks, 10 screenshots at fixed reads, 8 identical to the pixel, Chicago's 2 differing only in tyre smoke (9.0% and 1.7% of pixels; random particles). The demos play a little wrong at race_fps 60 (seen on the Mac), used as they are for now.

### 2026-11-07 - cars in the reflection cube; a stack fix in the water hook
`src/game/car_reflections.cpp`: `cars_in_reflections`, on by default (Recomp > Picture "Cars in Reflections", `PGR2_CARS_IN_REFLECTIONS=0`). The cube pass never had the car manager queue its cars, so no car reflected any car; at its flush (0x186B20 with the cube camera active) the cars are queued (0x32010), the followed car refused by the visibility check (0x1C900), the cube being drawn from inside it. Step 1's swap no longer gives a draw the live cube while it is being drawn into. Step 2 of the car reflections plan. Details in FINDINGS.md.
Fix in passing: an override that returns early must do the guest's ret (`ctx.esp += 4` for a plain ret). The first try faulted at guest address 0xC in 0x32010 for want of it, and planar_water.cpp's early return from 0x188550 (the mirrored camera's view) had the same omission, leaving the rest of the camera's draw reading its stack 4 bytes off; fixed.
Evidence: headless race, draw lists: cube faces 5 to 17 car draws each (67 a frame), none before; no crash in 170 s. Metal, Sydney route 115: four 120 s runs with it on and off, no crash; frame times not compared (the machine was in use: 216 and 865 slow frames for the same setting). Cost by draws: about 67 more a frame against 1700 to 3400. Not yet seen by eye.

### 2026-11-07 - every car reflects the live cube
`src/game/car_reflections.cpp`, on by default (`car_reflections`, Recomp > Picture "Car Reflections", `PGR2_CAR_REFLECTIONS=0`): a car draw (texture modes 0x8401, 0x8421, 0x8021, 0x0421) whose stage 3 is a DXT1 cube, the city's FixedCubeMap, takes the live cube the followed car's draws bind (gpu::DrawAdjust::stage3). All other cars, at any distance: the cube is drawn at the followed car, and a cut-off would make a car's reflection jump between the two. Step 1 of the car reflections plan (report 2026-11-07: steps 2 cars in the cube, 3 a sharper and longer-reaching cube, 4 a cube per car, 5 self-reflections by screen space or ray tracing).
Evidence: headless race, the log's swap line in the attract demo and the race (live cube 0059C4B0 then 005DF180, a new one per race). Metal, Sydney route 115: a race with it runs; a CPU car beside the player seen, in shadow, so no clear before and after picture (Instant Action picks a random city headless, and the Metal runs do not repeat frame for frame). Seen in play on the Mac: looks good.

### 2026-11-07 - sound effects, phase 3 (engine distortion): stopped, routing unknown
Tried and taken out (nothing kept in code). The 11 parameters are a gain and two biquads (FINDINGS.md); the image's effect states route bins 11-18 into effects 0-7, whose outputs go to DSP buffers no effect reads. The DSP code is scrambled, so neither the drive curve nor the output level is known. Engine voices send 0 mB to their bin with speaker bins at -1000 mB and below, and the mixer had only played those sends for voices with no audible speaker bin. A host distortion (game's pre filter, tanh(d x) / d with d = 4 x gain, game's post filter) added at full level made the headless race 5-10x louder in RMS and clipped 190955 samples. Next, if wanted: how DownloadEffectsImage (0x1EB7DC) unscrambles the code, then reading the DSP56300 code for the drive stage and the output mix; or a mild drive on the engine's direct sound, set by ear.

### 2026-11-07 - sound effects, phase 2: I3DL2 reverb
`sdk/runtime/audio/reverb.cpp`: an I3DL2 reverb on the host. The room level and its high cut at the HF reference, six early reflection taps after the reflections delay, and an 8 line feedback delay network (Hadamard mixing, input diffusers) after the reverb delay, its lines decaying in the decay time and decay x HF ratio at the HF reference; levels glide when the title moves between presets. `dsound.cpp`: each voice's mix bin 10 level (with its volume, headroom and distance) sends its channels into the reverb, gliding like its other levels; IDirectSound_SetI3DL2Listener sets it (PGR2 sends it every frame; applied when it changes). A voice with no audible speaker bin no longer plays bin 10 dry. `XBE_DSOUND_NO_REVERB=1` turns it off; `XBE_DSOUND_LOG=1` logs the reverb's input and output levels every 5 s. Every platform.
Evidence: an impulse through it (scratch test): decay 0.40 s for 0.40 asked, 2.0 for 2.1, 1.2 for 1.49 with the race's HF ratio 0.54; late energy matches the reverb level without HF damping (0.87 for 1.0) and is about 4 dB under it with damping. Headless race pad (radio muted): the race preset 1 (decay 1.49 s, reflections at 0.162 s) after a blend in from 3, the menus 4; the reverb adds about -40 dBFS to a dry mix of about -21 dBFS (18-20 dB under), its input -32 to -38 dBFS. No clipping, clicks in the race 0-8 per 20 s. Live on Metal: 14-15 dB under the dry mix, block-edge steps 0.31% of block starts against 0.21% elsewhere, nothing at full scale. SMOKE OK. Heard on the Mac: sounds good.

### 2026-11-07 - crackle with many sound effects: level steps at the mixer's block edges
Heard on the Mac: fizzing and crackle when many effects play (rumble strips, skids, crashes), with or without the new filters and with the radio muted. Not clipping (no sample at full scale), not the mixer running late (about 1% of real time on an M4 Pro), not streams running dry (only the 8 kHz voice streams, which carry silence). A live recording (`XBE_AUDIO_WAV`, new on macOS) showed it: 3.4% of the 1024 frame blocks' first samples stepped by over 2000 (16 bit), against 0.06% of other samples. Voices start, stop and change level between blocks, all at once. Now a voice glides from its last block's levels across the block, a new one fades in over 64 frames and a stopped buffer fades out over 96 (`tail`). Live run with the fix: 0.08% of block starts against 0.05% elsewhere, none over 4000; clicks in the race 0-7 per 20 s against 32-121. Heard on the Mac afterwards: the crackle is gone. The harness takes `AUDIO_BLOCK=frames` (the Mac pulls 1024), though it did not show the steps, the live game's sound changes being denser. A tried level glide alone (headless, 480 frame blocks) had shown nothing, as those runs had few changes.

### 2026-11-07 - sound effects, phase 1: voice filters
`dsound.cpp`: IDirectSoundBuffer_SetFilter and CDirectSoundStream_SetFilter keep the DLS2 low pass (modes 1 and 3) and the mixer runs it on each voice channel before its levels, so the dry sound and the sends are both filtered, as on the APU. Cutoff from FC (2 sin(pi f / 48000) = 2^(FC / 4096)), damping K / 32768, as a trapezoidal state variable filter. The EQ section is left out and logged (PGR2 gave it a gain on two voices). `XBE_DSOUND_NO_FILTER=1` turns it off. Every platform.
Evidence, headless race pad, 240 s against the dry reference (`.local/audio/filters_race.wav`, `ref_dry_race.wav`): before the race identical; in the race the same loudness (RMS within 10%), energy below 500 Hz from 51-70% of the total to 80-87%, above 4 kHz down slightly; the mids (the engines) are cut. On the console the engines also pass through the distortion, which adds harmonics back, so they may sound duller than the console until phase 3. Clips: `.local/audio/clip_dry_140-160s.wav` and `clip_filters_140-160s.wav`.
Heard on the Mac: fizzing and crackle. No clipping (no sample at full scale); clicks (second difference spikes) in the race 2000-3200 per 20 s against 10-180 dry. Causes: the filter started from zero when turned on, stopped dead when turned off, jumped with each new cutoff, and paused while its voice was silent. Now a voice's filter keeps running once set, its cutoff and damping glide (about 2 ms) and it fades in and out over 5 ms. Re-run: 14-207 clicks per 20 s, a second dry run 3-79; loudness and balance within the dry runs' own spread (the race is not the same each run: two dry runs differ by 20-40% in RMS). SMOKE OK. The crackle left after this turned out to be the level steps (next entry); the filters sound right on the Mac.

### 2026-11-07 - sound effects, phase 0: what PGR2 asks for
Read-only (temporary logging, removed). Findings in FINDINGS.md, Sound. PGR2 uses three effects the mixer leaves out, on every platform: reverb (mix bin 10, the title's I3DL2 presets), per-voice low pass filters (DLS2, the title's own coefficient maths found), and a distortion effect on each car's engine (effects 0-7 of 6WayDistortion.bin, fed by mix bins 11-16). It never calls Doppler or velocity. Reference: the dry mixer output of the race pad, 240 s, `.local/audio/ref_dry_race.wav` (WAV= in the harness); its peak is 31249, so new effects need headroom.
Plan: 1 filters in the mixer (exact maths known), 2 a reverb on bin 10 driven by the listener presets, 3 the distortion (the DSP code not read; an approximation from its parameters, or a DSP56300 interpreter for the image), 4 optional 5.1 output. Next: filters.

### 2026-11-07 - macOS: no Direct3D renderer choice or Low Latency
On macOS the Renderer row (Direct3D 12 / Direct3D 11) is gone from F1 and Recomp > Performance, and the settings file names the renderer `metal`; a file from Windows naming d3d12 or d3d11 is read as Metal. Windows unchanged. Low Latency is hidden on the Mac too, where it did nothing (a D3D swap chain setting); its value stays in the file. Built on macOS; the Windows build not compiled.

### 2026-11-07 - Metal applies the sampler LOD bias
`metal.mm`: a sampler takes the title's bias through `MTLSamplerDescriptor.lodBias` (macOS 26 and later; earlier versions log once that it is left out), as D3D does. Step 1 of the 2026-11-06 visuals plan.
Evidence: the biases seen on Metal are -2 (menus), -3 (cars) and -1 (city), on linear and on 16x anisotropic samplers. A forced +4 blurred everything, so the field works. Route 115, 1920x1080, render 100%, 16x filtering, same frames with and without: menu frames identical, race frames 2 to 6% more edge contrast (distant buildings and signs). At render 300% no difference: the textures are already at their top level. Windows unchanged. Smoke not run (headless does not use Metal).

### 2026-11-07 - Enhanced World Textures removed
Removed as decided after the 2026-11-01 entries: it only smoothed texels (no detail) and gave 130-316 ms stalls on Harry's PC. Gone: the game's "World Textures" row, the SDK's F1 row, `Settings::world_textures` (an old `world_textures` key in a settings file is now ignored), `SharpenWorld` in all three renderers, and the sampled hash only it used. Kept: Sharp Text and HUD (`Sharpen2D`), the picture budget spread over frames (it serves every replacement), and `UpscaleEdgeDirected2x`, which only `sdk/tools/filter_preview` uses now. README's world comparison and its image removed. Next: none.

### 2026-11-06 - planar reflections on water
New: `src/game/planar_water.cpp`, on by default (`planar_water`, Recomp > Picture "Water Reflections", `PGR2_PLANAR_WATER=0`). Details and numbers in FINDINGS.md, "Water reflections". SDK: `DrawAdjust` carries the draw and a stage 3 texture for it; shader mode 0xC reads a 2D stage 3 as a planar reflection (D3D12, D3D11, Metal, reference); the render thread's header ring goes from 1 MB to 16 MB; `REF_FLAT` logs each draw's box, which is how the water was found. `PGR2_WATER_CAM="x y z yaw pitch"` stands the main camera somewhere for testing. Correction: "camera kind 3" is not a planar reflection, and FINDINGS and the probe now say so.

Evidence: Metal, Sydney, the Opera House and the shore mirrored in rippled water at 30 fps from a test camera at -560 12 -205. Route 115 in normal play holds 30 with the pass running. Reference renderer: the Opera House and the bridge mirrored, against a run with it off. Harness, final code: `SMOKE OK`; routes 115, 93, 11 and 98 for 480 s each, over 10,000 passes each, no crashes or traps (an earlier smoke run found the shared test slots, FINDINGS.md). Open: a test camera at -1000 12 -200 facing the city drops from 30 to 17.5 fps, cause unknown; whether a road reaches such a view is not known. Not run: Windows (D3D12 and D3D11 not even compiled), 60 fps, MSAA, night, replays, split screen, other cities on Metal. Ripple strength (0.15, 0.4) was picked by eye on one view. Next: Windows, then the 17.5 fps view.

### 2026-11-06 - freeze at a race's end and the replay screen, on Metal
No crash report, clean exit when the window closed. `sample` of a frozen Metal run: guest 14 at 100% in 0x114CC0, called for each of 4000 light tests from 0x187DC0, polling GetVisibilityTestResult (0x1C3610) for a report that never came. sdk `metal.mm`: Flush waited only for a buffer it committed itself, so a report on an earlier buffer stayed pending, and the game no longer presented to get another flush. It now waits for the newest committed buffer. Confirmed in a real race on Metal: replay works. Harness (no Metal, never froze): viewing a replay and pressing through Save ran, `Replay.193` written. D3D11 and D3D12 unchanged, untested.

### 2026-11-06 - stream slot stop and frame time queue, safe between cores

The two "any core" fixes from the audit below. `src/game/stream_slots.cpp`: `0x174CA0` no longer calls a slot's stream. It sets the flags at once as before and leaves the stream for `0x176BB0`, which calls it on `guest 18` under `0x485DB4`, only if the slot still holds that stream, so a sound ends up to one pass later (about 16 ms). `0x174A50` made the same unlocked call, so it now holds the lock throughout. `src/game/frame_times.cpp`: one host mutex around `0xD9010` and `0xD8FC0`.

Mac harness, private copy of the source. `SMOKE OK` (race 1090 draws a frame, no traps). Florence race and replay script, 480 s each: 15 stops queued, 15 applied, 0 skipped as stale, so the stale check never ran; no traps or fatal lines. ThreadSanitizer, Florence race, 480 s: no reports left at the stop (`0x176A2x`), in `0x176F4x`-`0x176F5x` or on the queue (`0xD8FC0`, `0xD9010`), against 6 queue pairs before. The play request (`0x176BB7`/`0x176988`) still shows, as expected. Not shown: the crash itself, which was never reproduced, so its absence proves little. Not run: Metal, Windows. Next: the race timing for `X86_MEM*` ordering.

### 2026-11-06 - audit of lock-free handoffs between guest threads on ARM

No source changed. Private copies only: a ThreadSanitizer harness whose generated code carries guest addresses as line numbers, so each report names both instructions; a spinning monitor; held-back data; and an acquire/release build. Mac harness, null renderer, render thread off. Florence race 7 minutes under ThreadSanitizer (268 pairs), replay and save scripts 8 minutes each. The audio ring showed up as a control: `0x129C36`/`0x129CB2`, and the monitor found 5 torn in 43,044 publishes. Its fix is already on this branch.

"x86 safe" means the data is written before the flag, so only ARM can show it out of order. "Any core" means the code is racy on Windows too, because the flag comes first or two threads write.

Can misbehave:
- **Stream slot stop**, slots at `0x484478` (12 of `0x1FC` bytes, serviced by `0x176BB0` on `guest 18`). Any core, and the only one found that can crash. `0x176A10` (`guest 14` or `34`, through `0x174CA0`) checks `+0x24`, loads `+0x10` and makes a virtual call with no lock. `0x176690` on `guest 18` releases `+0x10`, zeroes it at `0x1766C1`, and clears `+0x24` only at `0x1766D2`. That gives a null call or a call on a released stream. From reading the code; not seen happening or forced. Fix: override `0x176A10` so the stop runs on `guest 18`. Its lock `0x485DB4` is held across file opens, so taking it could stall the caller.
- **Frame time queue**, `0x381934`, count `0x381940`. Any core. `0xD9010` (registered at `0xD90CF`, not on a guest thread) pushes and `0xD8FC0` (`guest 14`, from `0xD931C`) pops, both read-modify-write with no lock. The monitor saw a new count before its value in 8 of 8,686 pushes. The count stays within 0 to 3, so the risk is a stale or repeated time entering `0xD90F0`; what that does to game time was not traced. Fix: one host mutex around both.
- **Stream slot play request**, `0x176900`. x86 safe. Writes `+0x34` and the name at `+0x38`, then flag `+0x13C` at `0x176988`; the reader is `0x176BB7`, then `0x176690`. Pairs `0x17697A`/`0x18C476` and `0x176957`/`0x17672F`. Held-back names: `guest 18` opened the stale name in 5 of 5, logged `missing`, and the race went on without that sound. Natural: 0 torn in 19, far too few given the control's rate. `guest 14` and `guest 34` can also pick one slot at once (any core). Fix: rewrite `0x176900` with a release store for the flag; the reader's lock already fences its side.
- **Stream slot settings**, `0x176B10` (`+0x144`, `+0x140`), `0x176B40` (`+0x14C`, `+0x148`), `0x176810` (`+0x1A8`, `+0x160` on), `0x176B90` (`+0x1B0`, `+0x1AC`). Any core: flag first. Monitor: 0 torn in about 70,000, though repeated values would hide tears. These rates (`+0x144` about 60 a second) suggest a stale value lasts one update. Fix: optional, write the value first.
- **Stream player mailbox**, pointers at `0x484468`, `0x48446C`, heap objects with a child at `[+0xE8]`. Any core. `0x1755E0` sets child `+0x34` at `0x175674`, then `+4` and `+8`; the name is before a kernel call, so it is fenced. `0x1758E0` sets `+0x53`, then `+0xE4`. Readers `0x176392`, `0x176395`, `0x175E84`. Monitor: 0 torn in 8 opens and 11,417 pauses. Holding the fields back had no visible effect in 3 tries. Worst case is a failed open (error path `0x17619F`) or a lost pause. Fix: optional, write the arguments first. Also, after its acknowledgement `guest 18` reads the player pointers at `0x174FB5` while `0x177338` clears them; that window is narrow and was not tested.
- **Packet status**, written by the host in `dsound.cpp` `Complete` with a plain `W32`, polled at `0x176E07` and `0x176403`. x86 safe. The decoder reuses the buffer after it (`0x1FF0C9` and others against `Sample`). Worst case is a few wrong samples. `X86_MEM*` does not reach this write. Fix: a release store in the SDK.

No action needed:
- Audio thread reading game state: cars at `0x29D6D4` on (`0x6990` a car), `0x298D50`, `0x3837D4`, `0x383814`, `0x4863C0`, `0x49E110`, read by `0x11F460`, `0x25340`, `0x25450`, `0x12CA38`. Racing reads are numbers or flags; the integer reads in `0x11F460` were listed and none is a pointer or index. One sound update may be off.
- Audio manager start: `0x12AA60` fills `+0x2CC`, `+0x338` and others, then sets running `+0x57C` at `0x12C516`. DirectSound's lock lies between them on the writer's side and `[+0xEFC]` on the reader's, so they act as fences.
- Stats `0x4573B0` on (`guest 30`, `34`); ramp values `0x556D74`; envelope `0x57CD4C` on (`0x126F80`, written by two threads); WMA info `0x5A562C` on; DirectSound stats `0x1F6F6C`; D3D device words `0x1D2784`, `0x1D27B8`, `0x1D2E48`. Numbers only.
- Loading only, any core: sprite batch `0x4864D0` (`0x13E1F0`; `guest 14` calls it unlocked at `0x18116F`, the loader under `0x485DD0`), pad state `0x457768`. The batch index cannot pass `0x7D0`, so garbled sprites at worst. Pad repeat counters can be off.
- Tool noise: `OwningThread` in critical sections (`0x485DE8`, `0x6C0F74`), and the achievements evaluator reading game memory at `Swap` (a bad read could in principle affect a condition).
- Clean: `guest 2C`'s file load (`0x457724` on) waits on events; the `0x28F5F0` queue of `guest 4C` is under `0x3F1798`.

Cost of acquire/release in `X86_MEM*`, every guest access including the stack: unpaced menus 200 s, 1,637,580 and 1,648,140 frames against 1,487,160 and 1,534,560, 8% fewer; paced CPU to 254 s, 43.3 s against 47.2 s, 9% more. The paced race window is not comparable (the two runs drew different numbers of draws), so the race cost is unknown. The build reached the race with no traps. Unaligned accesses use a fence.

Recommendation: both. Per-structure first for what ordering cannot help: the slot stop, then the frame queue. Ordering would not fix any "any core" item above. Then acquire/release in `X86_MEM*`, on arm64 only, if a proper race timing holds up, because it closes the x86 safe class in places this audit did not reach. If it is too slow, fall back to the `0x176900` store and the SDK status store.

Not covered: system link, other cities, Metal or the render thread on, anything no script reached. ThreadSanitizer only reports what ran. None of these has been seen to fail by itself. Smoke not run, as nothing changed. Pair lists, probe and logs are in the session's shared notes folder, `handoff-audit`, outside the repository.

### 2026-11-06 - trees at full detail at any distance
`src/game/detail.cpp`, on by default (`tree_detail`, Recomp > Picture "Tree Detail", `PGR2_TREE_DETAIL=0`): 0x49780's on screen size is reported past every threshold in the main view, and in the mirror with full mirror detail. Harness, Sydney route 119 at the same frame numbers, poses differ a little: points 6764 off, 26660 on; 3333 off, 39684 on; 6278 off, 9775 on. Object ranges at 100 times changed no points. Metal, 2 runs each way: slow frames 0.3% off, 0.4 and 0.9% on, longest 120 to 128 ms off, 132 ms on; another session's timing runs may have overlapped. Picture: `.local/ft/tree_detail_off_on.png`. Windows untested; other cities not measured.

### 2026-11-06 - audio queue crash at guest address 4: ARM shows a command's pointer before its data

The Metal crash of 01:00 (`EXC_BAD_ACCESS` at guest 4, `0x11D590` < `0x129C80` < `0x12C540` < `0x12E1A0`, thread `guest 34`) was not a null `[ecx+0x2A8]`:
that would fault at guest 8, on `[edi+8]` in `0x12E680`. The fault is `movzx eax, word [esi+4]` at `0x12E69D` (report's line 993), with `esi` a null table
slot. `0x12E1A0` is the audio manager's 50 Hz thread. `0x129C80` drains the manager's command ring (`[0x458964]+0x2BC`, 1024 dwords), and opcode 1 calls
`[+0x2DC]`'s `0x11D590` (play sound id). `0x129BE0` writes the ring on the game thread with no lock and then moves the write pointer, which is safe on the
console and under x86 store order, but not on ARM. Every id the game sends is 22 to 45 and no slot in those tables is null, but `0x12E680` does not reject ids below 22, which
index before the table; the race table's id 5 slot holds 0.

Evidence, Mac harness, Florence street race: one writer only (`guest 14`, no overlaps, about 500 commands a second). A thread spinning on the write pointer
saw published dwords change afterwards, in the opcode slot too (`00000000 then 0000000D`): 98 torn dwords and 11 bad first opcodes in about 194,000 publishes over 6 runs of 330 s.
Holding back a command's data for 40 ms after the publish crashed the reader on `guest 34` in `0x129C80` in 7 of 7 runs, with `0x11D590` seeing bad ids in 5 of them. Forcing opcode 1 with
id 5 gave the report's fault exactly: guest 4 at `__imp__sub_0011D590+164`. Not shown: the crash occurring by itself. Those 6 plain runs did not crash,
the reader polls far less often than the spinning thread, and the report does not hold the id, so the bad id that crashed it is inferred. Held-back runs faulted in `0x129C80`, not at guest 4.

Fix: `src/game/audio_queue.cpp`. `0x129BE0` keeps commands in host memory under a mutex and `0x129C80` copies them into the ring on the audio thread, so only
one thread touches the ring. Checked: Florence race 318 s with the fix, no crash or fatal lines, commands flowing; the final build, 198 s, the same. Not run: Metal, Windows, smoke.
A crash this rare cannot be shown gone by running it. Other lock-free guest structures may have the same problem (MACOS.md, Known risks).

### 2026-11-06 - every streamed texture at full size
`src/game/full_textures.cpp`, on by default (`full_textures`, a row in the Recomp menu, `PGR2_FULL_TEXTURES=0`): at the sync load 0x1078F0(0) each block with a stream part is read and inflated into guest memory at 0x40000000, past what the title allocates, and the swap and eviction are held off. No SDK change: renderers take such an address as it is.
Metal, Chicago, 2 runs each way: main view binds showing the small version 26 to 27% off, 0% on; slow frames 0.9% and 0.3% on, 0.3% and 0.4% off; longest frame 698 ms in one on run, 133 to 158 ms in the others. Load 0.46 s for 1186 textures, 59 MB. Screenshots rendered correctly; poses differ between runs, so no same-pose picture comparison. Harness Florence and Chicago race: no fatal error. Windows untested. Correction: the 305 MB total was wrong, see FINDINGS.md: Chicago is 55 MB.

### 2026-11-06 - CPU car shadows in the hood and bumper views
In the hood and bumper views the game leaves out the followed car's map (0x1D0C0 to 0x188C20) but still runs the pass, which `car_shadows.cpp` only extended after a map. It now draws the others there too and empties the map again. Harness: the pass count keeps rising in view mode 4 with the fix (3601 at 267 s) and stops without it. The harness samples had no car in view; the shadows were confirmed in a real race on Metal. Windows untested.

### 2026-11-06 - texture memory limits and the kinds of reflection
Read-only runs from a private build (nothing added to the source). A larger cache in the game's own memory failed at 16, 24 and 48 MB. Reflections: a live cube for the followed car, a fixed city cube for other cars and world objects, some bump-mapped; no planar pass seen. Numbers in FINDINGS.md. Open: water's draw not confirmed; next would be full textures supplied on the host side.

### 2026-11-06 - overlapping car shadows darken once
Each car's sun shadow is its own multiply, so where two met the road darkened twice. The shadow draw discards what its comparison
leaves out and no draw uses stencil in a race, so `draw_filter.cpp` now marks stencil on shadow draws only, and later ones skip marked
pixels. `car_shadows.cpp` draws the followed car first and the others nearest first, as the first drawn sets the shade. Nothing happens
with `cpu_car_shadows` off.
Metal, parked in Stockholm, the followed car's mesh drawn twice as a test: shadowed road green 27.0 without the mark, 41.5 with it, 41.5
for one pass with or without it; lit road 73.9 throughout. Picture: `.local/lodbase/shadow/one_shadow.png`. Not seen: two real cars' shadows
overlapping (the race start gave none, and moving a car's position for the pass did not land its shadow on another's). No backend
changed, but D3D11 and D3D12 are untried, as `wincheck` needs Linux. Smoke not run.

### 2026-11-06 - car and mirror detail on by default
`car_detail` now starts at 2 (highest) and `mirror_detail` on, for every platform: no cost measured on Metal on an M4 Pro. Windows and slower machines not tried. A
settings file that already holds a value keeps it.

### 2026-11-05 - car and mirror detail settings

`src/game/detail.cpp`, the settings `car_detail` (0 console, 1 high, 2 highest) and `mirror_detail`, in F1 and Recomp > Picture; both start at the
console's. Game page had no room: a tenth row ran into the help line. Headless Florence street race, 4 cars: main view draws at level 7 or more
53% console, 18% high, 0% highest; mirror 98%, 56%, 0%. Mirror reads far 3000 and range x1 with full detail, and its largest instance bucket
rose from 139 to 302 of 1000. Total draws over the run up about 3 to 4%. No fatal errors. On Metal, one parked pose switched mid run: Chicago's mirror
gains skyline past 500 m, Florence's changes little. Metal street race with highest car detail, mirror off and on, two runs each: slow frames (over
50 ms) 32, 20, 17, 8 off and 3, 1, 5, 2 on, longest 56 ms; no cost seen, though the `frames:` lines sample unevenly, so this is not a fine measure.
Not done: a close look at another car at each level on Metal; changing the rows by hand; smoke test. Next: try it by hand in a race.

### 2026-11-05 - wider texture requests on Metal: no visible gain at the poses tried

Isolated copies under `.local/metal` (the player's saves and settings untouched), render scale 200, 16x filtering, 2560x1440 shots.
`PGR2_TEX_AFTER` switches `PGR2_TEX_DIST=500` on mid run, so both settings share one parked pose. Florence: small versions 6.4% to 0%
of main view binds, pixel change 0.114 against 0.069 between two later frames of the same setting. Chicago: 14.4% to 14.1%, cache
full at 4.36 of 4.5 MB, change 0.027 against 0.012. No visible difference in either image pair (`.local/lodbase/metal`). Metal does not
apply the textures' LOD bias, which may hide some detail. Stalls while moving are unsettled: one comparable pair, 21.8% and 33.1% of
frames over 50 ms, longest 100 and 129 ms, and four more runs never reached a race. Only one parked pose per city. Not shipped as a setting.
Scripted Time Attack: `XBE_KEYS="8:27:0.4 12:13:0.4 16:13:0.4 20:39:0.3 22:39:0.3 24:13:0.4 28:13:0.4 ... 52:13:0.4"` (from a profile).
Next: Metal LOD bias, then car detail and the mirror.

### 2026-11-05 - full textures asked for farther out (experiment)

`PGR2_TEX_DIST=metres` in `src/game/lod_probe.cpp` widens the per-frame request. Same Florence race at 100 (the game's), 250, 500 and
1000 m, run together: small versions in main view binds while moving 14.6%, 5.3%, 4.1%, 3.4%; parked 14.5%, 0.9%, 0.7%, 0%. Bytes held
while moving averaged 2.4, 5.0, 5.6, 5.7 MB of 8; parked 2.4, 7.0, 7.8, 7.8. No fatal errors and the same frame count in each. Frames
(CPU renderer, 640x480) at the same parked pose show a mild sharpening on farther buildings, `.local/lodbase/tex`. The 1000 m car
ended up elsewhere, and 100 m differed from 250 and 500 for part of the race; no repeat at one setting was run, so whether the
setting or timing caused that is unknown. Not measured: a small cache city, Metal, higher render scale, stall time. Next: Chicago.

### 2026-11-05 - level of detail measured (visuals work, phase 0)

`src/game/lod_probe.cpp` (`PGR2_LOD_PROBE=1`) logs `lod:` lines every 5 s. Pad `scripts/pad/lodprobe.txt`: Florence street race,
4 cars, changing view. Run on the Mac harness with `-g assets/pgr2.iso` (`-g assets` fails: `D:\Cache\Intro1.Xmv` missing). Moving
from about 150 s to 240 s of the run, then against a barrier, so the moving sample is short. Logs and reference frames (CPU renderer,
640x480, not Metal) in `.local/lodbase`. Results are in FINDINGS.md, "Level of detail". Not measured: a city with a small texture
cache, and the look of any change. Next: ask for textures farther out and compare; car and mirror settings.
### 2026-11-07 - Cube face shrinks reuse textures, on fork main (branch shrink-pool, PGR2 and SDK)
The render-mt finding without its timers and experiments, on fork main 5bcd974 (render-mt sits on the all-games candidate):
D3D12's cube face shrinks reuse a finished frame's shrunk copies (a pool); D3D11 keeps one per size with its view (its
context orders the copy before the next shrink). Harry's D3D12 result on render-mt: busy seconds 84-91 to 108-113 fps.
Harry on Windows (bed8ba8): D3D12 busy seconds 108.9 fps (host 7.9 ms, 2545 draws/frame; baseline 84, 11.3), D3D11 clean,
reflections right in both. Six-game gate on 77b18eb (EoN and PGR1 with DropGarbage then RecycleShrinks): all smoke
OK, PGR1's repro.sh a live race. Fork main fast-forwarded to 77b18eb. The remaining dips
(about 5000 draws a frame) are next on render-mt: parallel command recording.

### 2026-11-07 - release-package.bat finds prebuilt-test.bat by its own folder
Making 1.6.1's package on the Windows VM, `call prebuilt-test.bat` failed in a shell with NoDefaultCurrentDirectoryInExePath
set (cmd then does not look in the current folder); now `call "%~dp0prebuilt-test.bat"`.

### 2026-11-07 - Release 1.6.1
Notes in docs/releases/v1.6.1.md: ultrawide by default and the live 16:9 / fill switch (issue 33), issues 26, 28, 30,
32, all confirmed on Harry's PC. SDK at the fork's main 5bcd974. A tag makes a draft: Harry builds PGR2-package.zip
(build.bat, release-package.bat), attaches it and its .json, and publishes. Next: render thread throughput (stutter at 120).

### 2026-11-07 - Issue 28: Washington's dome see-through, a likely cause (branch fixes-1.6.1; SDK pgr2-1.6.1)
- A player's screenshot: the Capitol dome's surface missing (sky through it), only its windows drawn. Headless, Time
  Attack on route 1 (Washington routes are 0 to 9 in Routes.Ini; PGR2_ROUTE takes in Time Attack, not Instant Action,
  which picks its own): the reference renderer draws the dome whole, DLC on or off (the error material filter leaves out
  nothing there). So the Windows renderers.
- Washington's alpha tested draws (logged headless): all greater-or-equal (0x206), 35 references, 0 among them.
  Smooth alpha edges (alpha to coverage, gpu shaders.cpp alphacover) discarded alpha 0 texels whatever the test, though
  greater-or-equal 0 passes them: SDK 1a68cd2 gives that test full coverage. Not proven to be the dome: Harry to look at
  Washington with Smooth Alpha Edges on and MSAA on, before and after.

### 2026-11-07 - Issue 32: the Recomp page from the pause menu keeps the pause frame (branch fixes-1.6.1)
- Player: Recomp from the pause menu does not dim the race, white text on bright sky. Headless, a race paused: the pause
  menu, its Options page and the Sound page (rows, as ours) keep the pause frame (the race dimmed with scan lines, PAUSE
  MENU and its red lines); Recomp lost it, and so does the game's own Restart Race? dialog.
- Each pause page makes an object of vtable 0x27953C with the page objects' allocator 0x4E5F0 on [0x2F4CC4], a row of the
  page at +0x30 (0x8F820, 0x8ED10, 0x8D660, 0x8DF70). The Recomp page from the pause menu now makes one: frame kept on the
  landing page and the sections; a setting changed, Back twice to the pause menu, B resumes; no errors.

### 2026-11-06 - Issues 30 and 26: speed camera photo, intro movies pillarboxed (branch fixes-1.6.1; SDK pgr2-1.6.1)
- 30, the speed camera photo grey: 0x16E960 locks the frame, aliases it as a texture and draws it shrunk into the photo
  (160x120, 32 bit) on the GPU; 0x16E670 locks the photo seconds later and copies it into the profile. The renderers'
  read-back skipped any target unused for 8 frames (TargetStale), so grey went into the profile and the result page.
  SDK 236e929: a long unused target is read back when its memory is as it last matched (not reused), up to 1 MB, logged.
  Headless cannot show it (the reference renderer draws into guest memory). Windows to confirm.
  Windows: still black. Logged (ca2a88e): the photo taken twice (both swap buffers), its guest memory zeros, no lock
  before the result page, then "sampled target 81F89000 160x120 reloaded from guest memory": zeros over the GPU's photo.
  Now 0x16E960 is followed by D3D_BlockOnResource (0x1C61C0) on the photo texture, the read-back a lock does, so guest
  memory holds the photo before anything reloads or saves it.
  Windows (8da2e96, 15f3054): the read-back now runs, but the photo is one flat colour (FF060404, then FF110B09; the
  second take's alpha BF, the quad's diffuse alpha). The draw (0x16EF07..0x16EFA6): Begin(8), a pretransformed quad
  0..640 x 0..480 (SetVertexShader 0x44: XYZRHW, diffuse) with pixel texture coordinates into the 160x120 photo target,
  stage 0 the XGSetTextureHeader texture laid over the locked frame (the frame's own format, from GetDesc). The new
  d3d12 "small target drawn from texture" log never fired: the draw's stage 0 never reached the target match, so the
  renderer likely rejects that header (Describe) or takes the stage memo before it. Also open: the quad is four times
  the photo's size; the console presumably scales it (a supersample or viewport setting not found yet).
  Stopped after two fixes (stale read-back, read-back at once), both kept: they are needed once the draw works.
  The d3d12 diagnostics used LOG_FIRST, info level, which a release build never writes: now LOGR_FIRST (report). Then
  (6faf89b): the photo draw is found and binds the frame (83D86000 / 83EB3000, 640x480 guest, host 3440x1440) as a
  target, and the read-back works, but the frame holds a flat near-black (070301). 0x16E960 sets the frame as target
  (0x177B70), clears it black (0x177B50: 0xF3, 0xFF000000), renders the camera's view ([0x3B59C4] vtable +8), then
  shrinks it: the camera view's draws do not reach that frame. Next: trace every draw and clear the function records
  (gpu::g_trace_draws, switched on by the 0x16E960 hook).
  Traced (a690bbb): clear F3 black into the frame, then 400 draws into it, all with viewport 0,0 160x120 (the camera's
  view in the frame's top left corner), then the 640x480 quad into the 160x120 photo: only its top left 160x120 lands
  there, the corner at 1:1, as designed. All in the right frame; the photo still near-black. Next: the frame's own
  pixels as its lock read them back, inside and outside that corner.
  Frame pixels (12fd0da): the corner holds the camera's (night) view, outside it black: the photo is one colour all
  over, so the photo draw sampled one place. Its texture coordinates come from 0x1C0CB0, SetVertexData2s (method
  0x1900 + register x 4, two shorts in one word), which the SDK's push reader (d3d8.cpp Walk) did not know: dropped,
  every pixel read texel 0,0. SDK 670e174: the 2 and 4 short forms read like the others. Harry on Windows (adf400b):
  "It's finally showing" (the car from behind, at night). Diagnostics taken out again (SDK da98c6d); kept: the read-back
  right after the photo is drawn, the read-back of an unused target whose memory is unchanged, SDK LOGR_FIRST.
- SDK pgr2-1.6.1 merged into fork main as 5bcd974 (with fork main 29bfd24) after the six-game gate from separate
  folders (gate-pgr2.sh, smoke-ui-pgr2: a first run collided with the SDK session's gate in the shared folders); PGR1
  on aspect-16x10 76dde10, EoN with eon-merge-main-1fd7e54; PGR1's repro.sh a live race.
- Stutter (Harry, 120 in races): his logs show 1 to 3% of frames over 12.5 ms and a 75 to 140 ms hitch now and then,
  as in v1.6.0. Headless at 120: the game locks only CPU-filled movie textures, about 25 a second, cheap; the hitches
  need XBE_PERF on Windows. No quick fix for this release.
- 26, intro movies stretched: the intros are 640x480 4:3 WMV drawn by the XMV player as one screen quad from a YUY2
  texture (format 0x24). SDK State::pillar_aspect / pillar_format: full screen draws from that format squeezed whole to
  4:3 on a wider frame; PGR2 sets 4:3 and YUY2 (hooks.cpp Pillarbox). Headless REF at 16:9 and 21:9: the intros
  pillarboxed, the title unchanged. The title's car (title_new3.xmv, a 480x320 panel) narrowed in place showed hard edges
  inside the vignette drawn over it at its old size, so it stays as the console's widescreen mode draws it. Upscaling:
  the movies are 640x480 low bitrate WMV2; nothing to recover beyond the sharpening already there.

### 2026-11-06 - Ultrawide by default (issue 33)
Issue 33: on 3440x1440 the picture is stretched 16:9, not widened. Not the 16:10 work (that is on branch aspect-16x10, not
in a release): reproduced by Harry on v1.6.0 built on the Windows VM (C:\Work\PGR2-v1.6.0). In 1.6.0 only "Fill the
screen" widens the view; the default "From the screen's shape" is 16:9. And the setting is read live by the renderers
(app::FrameAspect) and by ApplyAspect, while each camera keeps the aspect it was set up with (0x1857F0, +0x38): changed in
play, the frame is shown at the new shape over views of the old one, stretched, until a restart (Harry's log flips
2.389 and 1.778 with each change). PGR2 now sets GameInfo::auto_fills_screen: "From the screen's shape" widens to an
ultrawide screen too (HUD kept 16:9). Harness cannot show it (its FrameAspect ignores the setting). Windows to confirm.
SDK branch aspect-latch-1.6 (0da83f4, on the released 97b1654): the aspect choice kept from the start (as F1 says),
so a change in play waits for a restart instead of stretching; the screen size stays live (the same as the SDK session's
be36701 on aspect-16x10). Then Harry asked for live switching: SDK GameInfo::fill_follows_live (the current choice
between 16:9 and fill, in a widescreen boot; 4:3 still at the next start), and PGR2 keeps each view it sets up from 0x2790F8
(0x1857F0 boxes, the garage 0x88480, the full screen view 0x184530 with its save and restore) and reshapes them when the
shape changes, the mirror's narrowing with them. Headless, the shape flipped every 10 s in a race: "2 views reshaped"
each time, the mirror narrowed and back. Not covered: 0x16E960's small view. Harry on Windows (d83c7f3, 3440x1440):
"Works as expected": the default fills, 16:9 and Fill switch live without stretching; 4:3 waits for a restart, as the row
says. SDK: aspect-latch-1.6 merged into fork main as ad707e8 after the six-game gate (PGR1 with aspect-16x10, EoN with
eon-merge-main-1fd7e54; PGR1's repro.sh a live race).

### 2026-11-03 - Release 1.6.0: the prebuilt model
- Published by Harry from main 93de261 (SDK 97b1654): PGR2Launcher.exe 2.4 MB, PGR2-package.zip 73.3 MB (41 entries, PGR2.exe and the
  compiler; no game code), its .json matching size and SHA-256 as downloaded here. Harry re-tested the release: "Works great".
- Players on 1.5.x get it through the launcher's banner, then Update in place. The release's own banner path was its first real run.

### 2026-11-03 - Update from an install built the old way (branch prebuilt; SDK branch upgrade)
- The launcher updates a 1.5.0-or-earlier install in place: the new version is unpacked and built in play\.next and only then
  replaces the game; saves, music and settings stay; Manage offers to remove the old tools (FFmpeg stays). Mock test here, with a
  failed first compile: old game kept, second run completed. Harry on a copy of his real install: "All works" (save, music,
  F1 settings, wheel bindings, music import after removing the old tools).
- Docs for the prebuilt flow (README, WINDOWS.md), a v* tag now makes a draft (the package is attached by hand), notes for v1.6.0
  drafted. Not tagged. Next: the SDK's main after its gate, this branch into main with smoke, then Harry's release.

### 2026-11-02 - prebuilt model in the SDK's main, for a game to opt into
- Fork main 2933e64 holds XBE_GAME_DLL and the launcher's package flow; a game takes them with XBE_GAME_DLL and game.json package or
  packages. Smoke OK on PGR2, PGR1, Agent Under Fire, NightFire, True Crime; EoN and Forza as before. No game's main uses it yet.
- For Agent Under Fire: a package per disc by xbe SHA-1, XBE_GAME_CONFIGS, xbe names without case, scripts/release-package.bat. Its PAL
  bond compiled for Windows and linked against a stand-in here: 3 [[hook]]s and all 13 overrides bind. Its switch waits for its
  session's USA launch fix. PGR2's main moves in a later release, with its upgrade path.

### 2026-11-02 - prebuilt model: measured on Harry's PC (branch prebuilt)
- Launcher from a package beside it (no download), 16 logical processors: unpack 1.3 s, compile 19.4 s, 20.7 s in all, against 279 s
  for the whole build. PGR2-package.zip is 72 MB against 1.4 GB of tools. The progress lines come through the pipe from the real exe.
- Not yet: a real download, 4 processors, a PC without Visual Studio, play and music from this install reported.

### 2026-11-02 - prebuilt model: launcher flow (branch prebuilt)
- The launcher takes game.json's package: a zip beside it or the release's (with <zip>.json: size, sha256), unpacked into play
  leaving hdd, assets, logs and the settings alone, then PGR2.exe --prepare-code builds the code with progress on stdout. Steps
  list and Manage page in classic Steam's style; FFmpeg no longer needs Microsoft's manifests. release-package.bat makes the zip.
- PAL's own sha1 added to same_code: a package built from NTSC would have refused it.
- Tested here with a stand-in exe (launcher_cli prebuilt): unpack, progress, resume, a decoy save and settings in the zip left out.
  Not tested: on Windows, a real download, --prepare-code's output through the pipe.

### 2026-11-02 - prebuilt model: PGR2 runs from a game code DLL on Windows (branch prebuilt)
- SDK branch prebuilt: XBE_GAME_DLL, opt-in, from TGP482's XboxXBE-Recomp (MIT); without it a game links as before (smoke OK). The
  first start's config lookup reads through includes: game.toml holds path and partitions, pgr2.toml the hand entries.
- On Linux: all generated code compiled for Windows and linked as PGR2.dll against a stand-in runtime; its only externals are the
  24 runtime and maths symbols, all 40 real overrides bind to the runtime.
- Harry's PC: build.bat and prebuilt-test.bat's copy, including the first-start compile: "all works" (2026-11-02). First-start
  time, resume, frame rate and the play checklist not reported in detail. An extracted default.xbe in assets wins over an ISO.
- Next: Harry's two decisions (where releases build, launcher or zip), then the compile window's look, packaging, other games.
### 2026-11-03 - Release 1.5.1
Notes in docs/releases/v1.5.1.md: the manual shift fix (Harry confirmed on Windows) and the launcher's new look. Also in it,
off by default: world textures' new loading (not yet tried on Windows). To check: Update from a 1.5.0 launcher.

### 2026-11-03 - Manual shifts no longer lost above 60
Player report: with Race Frame Rate over 60 and a manual gearbox, about half the shifts are lost at 120, two thirds at 144,
with a steady frame rate. The pad is polled every frame, but the car's controls read the shift presses only in a physics
step (60 a second, counted headless: polls 120, controls 60 at 120), and the next poll replaces them (FINDINGS, The gearbox).
Fix (src/game/hooks.cpp, 0x1375D0, 0x18A40, 0x18740): from 60 up, a poll's presses are kept until the controls take the
shifts, for as many polls as can pass without a step. Headless, manual forced, 40 alternating shifts at 144: 14 taken
before, 40 after. At 120 the harness's pad changes in step with physics and lost none either way. Windows to confirm.

### 2026-11-02 - launcher in classic Steam's style (SDK)
- Same look and layout as F1: header, section list (Game, Your music, Log), the work in the footer on every page. One palette for
  both, runtime/app/classic_theme.h. Same steps and wording; "30 to 90 minutes" is still there. Harry on Windows: "UI works".
- Smoke OK on PGR2, PGR1, Agent Under Fire, NightFire, True Crime with these two commits on the SDK's main; EoN not run (its line
  needs reconciling with main), Forza gone. Note: the Windows look was tried from the prebuilt branch's build, same UI commits.
- The prebuilt model stays on branch prebuilt (both repos), unmerged, at Harry's request. Next there: release script, launcher flow.

### 2026-11-02 - launcher: where a build's time goes (SDK)
- Compared with TGP482/007Nightfire-XBERecomp: its release ships a prebuilt runtime and clang, lld and xbe_recomp, and its first
  start compiles only the generated code into a DLL; ours downloads 1.4 GB of tools, clones, configures and builds everything.
- Agent Under Fire's launcher.log from Harry's PC: 742 compiles of which SDL 265, runtime 205 (41 files, five xbes), generated
  141; configure 105.9 s, the one time it held. PGR2's generated code compiled in 67 s on this VM (8 jobs, Linux; 516 s of compile
  time; x86_recomp.25.cpp alone 54 s and 1.5 GB). No Windows timing yet.
- launcher.log now has the time on each line, each stage timed, a summary at the end, also when a build stops. Tested with
  launcher_cli timing. Next: a clean build of PGR2 and Agent Under Fire on Harry's PC, then decide on the prebuilt model.

### 2026-11-01 - Release 1.5.0
Notes in docs/releases/v1.5.0.md; tag v1.5.0 builds the launcher. Not checked: split-screen above 30 (said in the notes),
a settings file with the old race_60fps carrying over, the update prompt from an older launcher.
### 2026-11-01 - Enhanced world textures: loading spread over frames (SDK)
- Harry's PC: frames of 130-316 ms in two runs with it on, no shaders compiling, longest racing frame about 20 ms with it off.
  Likely cause, not measured: bursts of finished pictures loading on the render thread, as many as were ready in one frame, each
  building its mips there (2.65 ms for 1024 square on this VM); about eleven of them fill the 64 MB upload ring, which submits
  mid frame.
- As EoN's button pictures did (158 to 0.67 ms): mips made on the background thread; new pictures share about 6 MB a frame, the
  rest draw the game's texture until a later frame; world textures' bytes checked by a sample each frame. A picture over 4 ms to
  load is logged ("picture for ... took").
- Not measured: no GPU here. Smoke OK on PGR2, PGR1, Agent Under Fire, True Crime, NightFire (failed once in the gate: under
  load it reached vblank 1860 of the 2000 its START needs in the 45 s window; two solo runs passed). F1 help text keeps its
  hitch warning until Harry's run says otherwise. Next: the same run on Harry's PC, with the log's picture lines.

### 2026-11-01 - README: new wipe from PNGs, with the current recommended settings
Two more of Harry's F12 PNGs from one paused frame, cropped at full size around the car with no sky (clouds move while
paused). Recommended now also has Smooth Alpha Edges and Texture Filtering 16x. 800x520, 58 frames, 504 KB (was 178 KB).

### 2026-11-01 - README: each new graphics setting compared on and off
Harry's eight F12 PNGs from one paused frame (kept in .local/win), five panels in docs/images. Seen in the
crops: SMAA smooths the barrier; Smooth Alpha Edges smooths leaves against the sky with no dark outline there; 16x
filtering is the largest change, on the road and lane line; Sharp scaling is a small gain. World Textures only smooths
texels (number plate) with no new detail: with its 130-316 ms stalls it looks not worth keeping. Clouds keep moving
while paused, so whole-frame differences mean nothing and sky is not compared. Next: Harry decides on World Textures.

### 2026-11-01 - stutter traced: World Textures
- Harry's stutter with this build: 130-316 ms stalls in two runs with world_textures on, repeating on the second run, no
  shaders compiled; turned off, longest racing frame 20 ms and more frames a second at the same draws. The stalls fall where
  new textures come. The rows' and F1's help now warn of hitches; off by default. Whether the option earns a fix or
  removal: Harry's F12 comparison, on real textures (none yet).

### 2026-11-01 - F12 screenshots; no pointer over the game
- app/screenshot.cpp: F12 reads the back buffer before the interface (D3D12 and D3D11) and writes a PNG with WIC on a thread
  of its own, into screenshots beside the exe. The pointer hides over the game unless the settings window is open (it
  showed in Harry's comparison shots: hidden only with mouse look, and only when the mouse moved); a timer takes
  away one left standing. For every game (sdk). Windows syntax check only: not run, the harness has no window.

### 2026-11-01 - Recomp from the pause menu
- Harry: Recomp from the pause menu too. 0x8F820 builds its row (Continue, Retry, Quit, Settings; online and replays their
  own) and chains it along action 3 with 0x4D3A0; src/game now appends a Recomp button after the last, B on it resumes
  as the others (0x8CE10), and the landing page's B returns to 0x8F820. The page starts as the pause Settings page
  0x8ED10 does, without the frame setup of the front end's option pages.
  In that menu's mode each controller has its own focus (the manager's +0x34, the port a builder's second argument). Headless,
  a race: Recomp in the row, sections, a setting changed, Back to landing and to the pause menu, no traps. Open: the
  page does not dim the race or show the title as the game's pause pages do (the object 0x279574 on the first row did
  not do it); readable. Not tried: Display rows in a race, split screen (two controllers' focus).

### 2026-11-01 - Recomp replaces PC Settings in the game's menus
- Harry: the in-game page should be called RECOMP and hold all the settings. A landing page (Picture, Performance, Display,
  Game, Controls, Wheel, Bindings and More, Quit Game) with a section of the game's rows each: everything of F1 that left and
  right can set. One builder, 0xA2E60, tells the rows apart by the focus at the manager's +0x2C when A sends it there.
  Bindings by moving a control, remapping one input, readouts and achievements stay in F1, which a row opens. Rows hold 8
  choices: resolutions the widest 7 with Desktop, sliders in steps. Quit needs two presses to the right.
- Headless: every section drawn, rows set their settings, Back returns to the row it came from, Quit leaves (Exit 0). sdk:
  app::ListModes, and the harness's stubs. Not on Windows: Monitor, Display Mode and Resolution rows, which ApplyDisplay.
  Merged with the new graphics options (SMAA, scaling filter, alpha edges, world textures, low latency), rows for them too.
### 2026-11-01 - graphics options for every game (SDK)
- All off by default, F1 > Graphics: SMAA (upstream, runtime/gpu/smaa), a sharp scaling filter, smooth alpha edges with MSAA,
  enhanced world textures (doubled in the background), low latency (a waitable swap chain holding one frame, next start).
- Evidence, no GPU here: tools/filter_preview runs the final pass's real HLSL on PGR2 frames: unchanged at 1:1, about 28%
  larger steps between neighbours at 200%, 26% upscaling 2x. The first downscale kernel was softer than bilinear and was
  replaced. World textures: no measurable gain over cubic on frames, edges slightly cleaner; real textures not tried. SMAA and
  coverage shaders compile with DXC (3 real PGR2 shaders for coverage, early frames); SMAA has never made an image.
- Gate: smoke OK on PGR2, PGR1 and its repro frame, Agent Under Fire, NightFire, True Crime. Harry agreed to merge without EoN
  (its SDK line lacks main's final pass and split MSAA setting; needs reconciling) and without Forza (repo gone from the VM on
  2026-11-01, cause not found, accepted). Forza's one SDK commit off main kept as fork branch forza-last.
- Next: Harry's Windows test of all five, SMAA first; then HDR on its own branch.

### 2026-11-01 - race frame rate: 30, 60, 90, 120 or 144
- Harry on Windows at 120: no slow motion, same physics, ghosts and replays fine; 120 where draws are few, 62-100 in the
  night cone challenge, 55 at Hong Kong's worst turn, and it still felt better than 60. So race_fps replaces race_60fps
  (the old key carries over), in F1 > Game and PC Settings, 30 by default; a rate above fps_cap raises the cap. Locked
  120 would need about 1 us a draw (now about 2.7): multi-threaded drawing, a separate decision.

### 2026-11-01 - above 60: the slow motion
- Harry at PGR2_HZ=120 on Windows (100%, no MSAA): no jitter, so the game's own motion between steps holds, and 120 up to
  about 1400 draws, 82-90 at 2500-2900; but the whole game went in slow motion. The frame step adds a fixed dt a frame, so
  85 fps at 120 is 71% speed (and 44 fps in a race at 60 was 73%). The byte 0x2919AD, read only there, takes the frame
  step's clock branch, as system link does: more physics steps on a late frame, a gap over 0.15 s dropped. Set in races
  at 60 and above; PGR2_FIXED_TIME=1 goes back. Headless, 120 asked and paced at 60: lap time 35.42, 45.41, 55.39 at 10
  s apart with it, 16.87, 21.87, 26.87 without. Not known: replays, which may keep fixed time (0x14C80, 0x30CD9C and
  0x3B1EC7 choose it); handling on Windows.

### 2026-11-01 - above 60 in races: the first look (branch high-fps, an experiment)
- The frame step's dt comes from the display rate byte 0x48614B over the interval 0x4860F1, and physics is a fixed step
  accumulator, so writing the byte moves the frame rate alone. Headless: at 120 one step every other frame (300 of 600),
  at 144 250 of 600 (60/144), the clock right, no traps. Consecutive frames at 120 differ evenly (about 3980 each, no
  big and small), though half have no step: the view moves between steps, so the game seems to interpolate already. Not
  established for the car against the world: the measure was noisy.
- Prototype, PGR2_HZ=61..240: in races writes the byte and app::g_pace_hz (sdk branch high-fps; PaceRate counted from a
  fixed 60), each reflection face still about 30 times a second. Headless a steady 120 in a race. The draw budget is
  the real limit: 8.3 ms a frame at 120, against 6-11 ms in most of a race and about 17 at the worst turns.
- Next: Harry on Windows: motion of the car and traffic, lap times, replays, frame rate.
### 2026-11-01 - settings window redone, for every game (SDK)
- Harry's choices: dark style of the original Steam (taken as classic olive VGUI, colours in one place at the top of
  overlay.cpp), section list and full-width rows, controller first. LB/RB sections, d-pad or left stick rows and values, A
  presses, Y clears a binding, B or Start closes; what closes it stays from the game. Quit moved to its own section.
- The harness does not draw this window, so sdk/tools/ui_preview runs the real overlay.cpp on stubs with a software
  rasteriser: pad, mouse and keyboard checks (UI CHECKS OK at 1280x720, 1920x1080, 3840x1080), a PNG of each page. It found
  Y also pressing the item, the stick not moving rows, table headers as a stop, and lost selection on clearing a key.
- Gate, game trees' HEAD with the candidate in throwaway clones: smoke OK on PGR2, PGR1 (and its repro frame: live race),
  EoN, Agent Under Fire, NightFire, Forza, True Crime. EoN's SDK line conflicts with fork main in seven other files, so it was
  tested as the port on its own pin (fork branch ui-overhaul-eon), not merged with main.
- Not yet seen: the window on Windows (Tahoma, the renderers, real pads); wincheck syntax only. Next: Harry's play-test.

### 2026-10-31 - README: what an install takes
- Harry's built install: play 7.3 GB (mostly the game's copy), tools 1.83 GB, source 0.33 GB, downloads empty: about 9.5
  GB. Remove the build files frees 231 MB, not the "about 10 GB" the README said. README corrected. Harry then set the free space asked for to
  about 3 GB, game files excluded, in the README, Windows notes and the launcher window (peak not measured). Next for v1.5.0: mouse pointer, screenshot
  key, presets, collected logs, depth of field, as Harry chooses.

### 2026-10-31 - races at 60: no longer experimental
- Harry on Windows, 200%, MSAA 4x, sharpening 50: races hold 60 (one second at 54 at about 4470 draws, with XBE_PERF on),
  reflections fine; replays and ghosts tried, split screen not. Replays and the flyover are limited by the GPU, not the
  CPU: the same replay at 200% MSAA 4x 50-55 fps, 200% no MSAA 58-60, 100% with or without MSAA a steady 60; the title
  waits on a fence for the GPU, 16-18 ms a frame at 200% MSAA 4x. Depth of field the likely cost, not measured alone;
  its blur target could run at a lower scale (next). Off by default still: the limit is the CPU, and only Harry's has
  been measured. PC Settings has the row, the page at 20 between rows to fit eleven.

### 2026-10-31 - solid 60: the reflection cube at the console's rate
- Harry's runs at render scale 100 without MSAA and at 200 with MSAA 4x (draw distance 100): the same, 43-45 fps at about
  6350 draws, so on those turns only the render thread limits. The memo fix took full route binds from 4400 to 450 a
  frame but bind only from 4.8 to 3.9 ms.
- CAP: the car's reflection cube, drawn whole each frame, is 30-39% of a frame's draws, so at 60 twice the console's
  work. The pass (0x180064) asks 0x179290 (always yes) per face; src/game/hooks.cpp now answers yes to every other face
  at 60, so each face changes 30 times a second as on the console. PGR2_CUBE_ALL=1 draws them all. Headless: cube about
  226 draws a frame, no traps, race drawn. Windows to measure, and to look at the reflections on the car.

### 2026-10-31 - solid 60: the stage memo's misses
- Harry's second log: about 4400 of the stage binds a frame took the full route, with about 500 textures. PGR2 points
  one header (B007D1E0) at each material in turn, and the render thread copies a changed header to a new place in its
  ring (render_thread.cpp Header), so the memo's key, which held the address, missed each time. The key is now the
  header's contents, without the reference count; 2D draws apart for Sharpen2D. Windows to measure, with render scale
  100 and MSAA off as well, to part this from the GPU limit (Present 9-14 ms at 200%, MSAA 4x).

### 2026-10-31 - solid 60 in races: the turns
- Harry's XBE_PERF log (D3D12, 3440x1440, render scale 200, MSAA 4x, sharpening 50, draw distance 100, Windows): 43-45
  fps on turns, where draws go from 3000-4500 to 6100-6450 a frame and the render thread takes 20-21 ms (about 3.7 us
  a draw); GPU wait 0, so not the settings. Headless, the title thread alone runs a race at about 600 fps.
- CAP: draws are short triangle strips (avg 56 vertices at the spot); of 2586 draws in a frame, 85% share shaders and
  targets with the one before but only 19% match it entirely, as the material's texture changes (header B007D1E0
  rewritten). So merging neighbours would gain little without reordering.
- Round 1 (fork branch race60-solid, not main): the last draw's stage, view table and samplers reused without a lookup;
  XBE_PERF's third line counts stages by route, same samplers and views, and times BindTargets. Needed: about 2 us a
  draw. Next: Harry's log at the same spots, then the largest remaining step (or moving work off the render thread).
### 2026-10-31 - launcher: MinGit's busybox edition (a player's build stopped at git submodule)
- A player's every build stopped at `git submodule`: MinGit runs it as a script under MSYS2's sh, whose forks died on
  their PC (0xC0000142). CMake's FetchContent runs it too, so changing only the launcher's call would not do. The busybox
  edition of the same MinGit has a shell without that fork. The player swapped it into tools\git by hand and reports it
  fixed. launcher/toolchain.json now names it: launchers fetch that file at each build, so no new release is needed;
  a tool's download changing makes it download once more.
- 60 FPS paused meanwhile (branch race60-solid). Harry's second log: a GPU limit too (Present waits 9-14 ms at about
  1500 draws, render scale 200, MSAA 4x, draw distance 200), and about 4400 stage binds a frame by the full route with
  about 500 textures: not a palette (SetPalette is never called headless).

### 2026-10-31 - release 1.4.0: sharpening, MSAA and FXAA separate
- Harry asked for the release after checking the settings on Windows. Notes in docs/releases/v1.4.0.md, tag v1.4.0.

### 2026-10-31 - README: graphics settings compared
- Harry's Windows screenshots of one paused frame (3440x1440): MSAA 4x cleans edges, FXAA softens, render scale 200% is
  smoothest; sharpening 50% is crisp, 100% gritty on walls and roads, so the README recommends about 50%. A wipe and
  three panels in docs/images, from his captures in .local/win. This also confirms MSAA, FXAA and sharpening on a real GPU.

### 2026-10-31 - MSAA and FXAA separate, and sharpening (issue #25)
- A player found the image soft at the highest render scale. SDK (fork main): Settings::msaa, fxaa and sharpen replace
  antialiasing (the old key carries over); psfinal runs FXAA, then contrast adaptive sharpening, then gamma, in the one
  final pass on D3D12 and D3D11; both act on the finished frame, HUD included. Sharpening is off by default, its step
  a source or output pixel, whichever is larger, and its strength linear from zero (CAS's scale was grainy on the road
  at 50%, seen by running the formula on a capture).
- PC Settings: MSAA, FXAA and Sharpening rows; Race HUD and Frame Counter left for F1 (ten rows fit).
- Checked: DXC compiles psfinal, Windows syntax check, page headless, PGR2 and PGR1 smoke, EoN builds. Not seen on a
  GPU: the harness has no D3D.
- Next: Harry on Windows: sharpening at 25, 50, 100% at render scale 100 and 200, FXAA with MSAA, an old pgr2.toml.

### 2026-10-31 - release 1.3.0: the game's languages
- Harry confirmed the language setting on Windows ("Works"). Notes in docs/releases/v1.3.0.md, tag v1.3.0. Players on
  1.2.0 are offered it by the launcher, the first release to go out that way.

### 2026-10-30 - the game's languages
- The disc holds English, Japanese, German, French, Spanish, Italian, Korean and Chinese; on a console the dashboard's
  language chooses, and the host always answered English. SDK: Settings::language, GameInfo::languages, F1 > Game >
  Language, XC_LANGUAGE answers it (XBE_LANGUAGE to test); PGR2 lists the eight, and PC Settings has a Language row.
- Headless, each language to a race on a kept disk, no traps: the HUD in German, French, Spanish, Italian, Korean,
  Chinese (their own fonts); Japanese has its menus translated and the disc's own English HUD text ("Lap Time").
  Portuguese has text files but the game runs it as English (Z:\English.Ind), so is not offered. A switch finds
  no Z:\<language>.Ind, so the game formats the cache partition and copies again, about 100 s of movies; the same
  language again does not. Smoke OK for PGR2 and PGR1; EoN's eon-soak tree fails with or without this commit (a stale
  tree), and without a language list the host answers English as before.
- Next: Harry on Windows: switch language, restart, saves still there.

### 2026-10-29 - release 1.2.0: launcher updates, PC Settings page, wheels
- The shared launcher's updates (fork launcher-update 0b5ff49, from the EoN session): a release launcher offers a
  newer release's launcher at start (SHA-256 checked, swapped in, restarted) and builds the game from its own tag,
  offering a rebuild for another version. Fork main fast-forwarded to it: PGR2 and PGR1 smoke OK, PGR1 repro a live
  race, EoN smoke OK (run by the EoN session on the same launcher commit).
  game.toml rescan unchanged.
- Notes in docs/releases/v1.2.0.md: PC Settings page, wheels (no gamepad dead zone, d-pad from buttons), the
  ultrawide mirror, the launcher's long-path warning, shared fixes, Discord; this launcher downloaded by hand once.

### 2026-10-28 - wheels: the d-pad bound to buttons
- A player's wheel has no hat, so no d-pad. The Wheel tab's Buttons table listed Start to White only, though the
  wheel code reads a binding for every console input and the settings file keeps them all.
- SDK (fork main): the table also lists D-pad Up, Down, Left and Right; the steering device's hat still works beside
  them. Windows syntax check OK (the window is not built headless). SDK at the fork's main, which also brings the
  other sessions' xbe_recomp fix (an instruction ending in a section's zero filled tail): game.toml rescan unchanged,
  regenerated, smoke OK.
- Next: the player binds the d-pad on Windows.

### 2026-10-27 - PC Settings as a page of the game's own options
- Harry: the everyday picture settings in the game's menus rather than only the F1 window (the hybrid: F1 keeps
  display, controls, wheel and the rest).
- Options > General Options > PC Settings (Screen Center's slot, 0xA2E60) now builds a page of the game's option rows,
  copied from Game Options (0xA1710): render scale, anti-aliasing, texture filtering, sharp text and HUD, draw
  distance, field of view, race HUD, frame counter, and More Settings, which builds the page again and opens the
  window. Each row steps an int in guest memory; each frame a changed row sets its setting (and saves pgr2.toml), a
  setting changed in F1 moves its row. A and B go back to General Options. The page's widgets: FINDINGS.
- Headless: the page drawn as the game's own (heading, legend, help lines), Right changes render scale and
  anti-aliasing (logged), More Settings asks for the window, B returns to General Options. Smoke OK.
- Next: Harry on Windows (that each row's setting shows at once, the window from More Settings, gamepad and keyboard).

### 2026-10-27 - wheels: the game told controller 1 is a steering wheel
- A player (wheel, separate USB pedals and buttons): a huge dead zone, then a non-linear response, whatever the wheel
  software and the Wheel tab said. PGR2 reads each port's XInputGetCapabilities subtype (0x26D8E2 into +0xB96 of the
  port in 0x1375D0) and only for a wheel (0x10, test at 0x13787A) skips its gamepad stick handling: an adaptive dead
  zone and a learned stick gate (0x137460) on both sticks. The SDK never answered XInputGetCapabilities (the library
  code ran on the HLE's handle and failed), so a wheel was a pad.
- SDK: XInputGetCapabilities signed for 5659 (game.toml rescan reproduces it) and HLE'd: SubType 0x10 when a bound
  steering device steers the port (input::Pad::wheel, from WheelRead), else 0x01; a port whose wheel state changes is
  reported removed and inserted in one XGetDeviceChanges so the game reopens it. Harness PAD_WHEEL=N.
- Headless: PAD_WHEEL=8600 mid-race, `xapi: controller 1 is a steering wheel` and the race carries on (no
  disconnection pause). Smoke OK.
- Next: the player and Harry on Windows: the Wheel tab's dead zone and lock now the whole response.

### 2026-10-27 - the ultrawide mirror's picture wider than its frame
- Harry, 21:9 and 32:9 screenshots: the mirror's picture ran past its frame on both sides. Measured: the picture was
  the box narrowed once by 16:9 / aspect (k), as intended, the frame narrowed by k twice. The 2D frame is placed from
  the camera's box (+0x28..+0x34), which the 2026-10-23 fix narrowed, and the HUD squeeze narrowed it again.
- src/game/hooks.cpp: the box stays as the game set it; only the viewport 0x185640 sets from it is narrowed (the box
  swapped in for that call), the aspect at +0x38 as before. Headless 32:9 hood view (Black twice in a race): picture
  and frame both 270..370 of 640. Smoke OK.
- Next: Harry checks the mirror on 21:9 and 32:9.

### 2026-10-27 - launcher: too long a folder path stops the Windows SDK unpacking
- A player's launcher.log stopped after 7 of the Windows SDK's 10 MSIs with no error. Their launcher sat in
  `F:\Project Gotham Racing 2 (USA, Japan) (En,Ja,...)\Project Gotham Racing 2 (...)\PGR2\` (about 135
  characters); `msiexec /a` fails past 260 characters and the SDK's deepest files lie about 130 below `tools\`.
- SDK (fork main): Builder::PathTooLong (more than 80 characters, only before a first build) stops the build with
  what to do, the window shows it in red and disables Build; BuildAll logs "build stopped: <reason>" to
  launcher.log, so later failures are in the log too. README troubleshooting entry.
- Next: the player's confirmation from a short folder.

### 2026-10-26 - release 1.1.0

Harry confirmed Your music on Windows ("works perfectly"). Since 1.0.3: Your music (launcher section 4, FFmpeg), sharp
text and HUD (Sharpen2D), Nurburgring's sky (W-buffered draws not far-clipped), the shader cache on disk, Quit game
in the settings window, best-fit contiguous memory and the shared rendering fixes. Notes in docs/releases/v1.1.0.md,
tag v1.1.0; a new launcher is needed for the music.

### 2026-10-26 - your music as PGR2's custom soundtracks (launcher)

PGR2 plays Xbox custom soundtracks: XAPI (compiled into the game, 0x190014 to 0x19020C) reads
E:\TDATA\FFFE0000\MUSIC\ST.DB and the game opens MUSIC\<soundtrack>\<song>.WMA (0x190434) with its own WMA decoder.
The ST.DB layout was read from that code (sdk launcher/core/music.h). Headless: a database and two ffmpeg-made WMA 2
files appear under Options > Sound / Music > PGR 2 Custom Soundtrack after the game's own soundtracks, and Play
streams them: the recording holds 440 Hz on the left and 660 Hz on the right alone, as encoded. sdk launcher: a
"Your music" section (game.json "music": true) picks a folder, converts each MP3/FLAC/OGG/Opus/M4A/AAC/WAV/WMA/AIFF to
WMA 2 with FFmpeg 7.1.1 (Gyan's essentials build, an optional toolchain.json tool fetched the first time, 88 MB, its
wmav2 encoder checked), writes ST.DB, and on Update converts only what changed. launcher_cli music on a test library
(loose files, an album with a CD2 folder, tags and none, accents): 4 songs in 3 soundtracks, re-runs keep what is
unchanged; in the game the soundtracks and accented names show. The SDK now includes the other sessions' shader cache
on disk, multichannel DSOUND voices and best-fit contiguous memory: recompiled, smoke OK, Windows sources check.
Next: Harry tries Your music in the launcher (a new launcher build).

### 2026-10-25 - sharp text and HUD (the SDK's Sharpen2D, from Everything or Nothing)

GameInfo::sharpen_2d on: the textures 2D draws use are enlarged on a background thread (Catmull-Rom colour, mask-like
alpha rebuilt as a sharp anti-aliased edge, soft alpha interpolated; A8 text and pictures up to 128 texels 4x, larger
2x) and drawn as replacements; F1 > Graphics "Sharp text and HUD" turns it off. SDK moved to the fork's main for it
(697c30b). Headless with the reference renderer (XBE_SHARPEN_DUMP): 15 menu and HUD textures enlarged (the font sheet,
the speedometer, the gear digits): staircase edges become smooth curves; title and race frames otherwise unchanged.
Smoke OK, every Windows source checks. Next: Harry looks at the menus and HUD at 3440x1440.

### 2026-10-25 - Nurburgring's flashing sky: W-buffered draws no longer far-clipped

Harry: Time Attack > Car Challenge > Paris > TVR Cerbera Speed 12 goes to Nurburgring (the title update's cars.ini puts
its challenge on "Nurburgring 1", so that is right); the sky is black in the flyover and white with brown bars that
flash while driving, D3D12 and D3D11, MSAA on or off. Headless (PGR2_ROUTE=50, new PGR2_WEATHER=0) the reference
renderer draws a blue sky with clouds. Harry's captures (XBE_CAPTURE_DRAWS=vs:B0101C01): the frame clear is depth
only, the sky dome draw changes nothing on screen, and a hillside is missing as well: geometry past the far plane,
which the console's W-buffer keeps and D3D clips. sdk: for W-buffered draws the vertex shaders keep z within w (both
the programs' epilogue and fixed function), near clipping and the shader's depth unchanged. All 83 generated shaders
compile (shadercheck). Smoke OK. Next: Harry checks Nurburgring.

### 2026-10-25 - Quit game in the settings window (issue 16)

Issue 16 (rizaumami): no way to quit without Alt+Tab and the window's close button. The settings window has a Quit game
button at its top right (sdk), which asks first and then closes the window as its close button does; Alt+F4 already
did, now written down in README and WINDOWS.md. The SDK is now the fork's main with the PGR1 and EoN work (3948
present parameters, mouse look, MultiSampleMode): recompiled, smoke OK, every Windows source checks.

### 2026-10-25 - release 1.0.3

Harry confirmed on Windows 11: everything since 1.0.2 works (Paris races, its floor, the radio volume, pedals on any
axes, the ultrawide mirror, Xbox profiles). Notes in docs/releases/v1.0.3.md, tag v1.0.3. The licence (local branch
`licence`) is still not on main.

### 2026-10-24 - Paris's crash after the start line: the city slots kept aside completely

Harry: L'Arc de Triomphe crashes 2 s after the line, at 100% draw distance too, on PGR2's fatal "m_CompressionStream.
msg". Reproduced headless (PGR2_ROUTE=151 once the menus have registered Paris, scripts/pad/paris.txt): 52 s into the
race. A log of each streamed block unpacked (0x1003E0) showed the last asking for block 7742 of a table of 2000, its
entry garbage: an animated texture's frame (0x1075E0) read from 0x407754, where the city material object's kind bytes
for slots 100 to 112 had landed. The 2026-10-24 fix covered one loader and one reader; the object has two loaders, a
load-time and a per-frame constant pass that walk every slot, and two resets (FINDINGS). Now each loader runs with the
real count, the slots past 100 are copied out and what they overwrote restored (before 0x107820 writes the animated
textures), and the object's count stays at 100; the slots past 100 get their pixel constants from the game's own
passes run on a scratch copy of the object, and a draw naming one gets a stand-in slot with its colour and constant
for the call. Headless: route 151 five minutes, past the line and the Arc, no fault; "city slots: 113". Smoke OK.

### 2026-10-24 - Paris at 200% draw distance: m_CompressionStream after five minutes

Harry: Paris much better, then PGR2's fatal error "m_CompressionStream.msg" near the end of a race (draw distance
200%, 310 s in). The F3 stacks: a streamed city block (table 0x3F2D38) failing to unpack in 0x1003E0. The title
update's streaming code and constants are the disc build's, and the only arrays it enlarged besides the city ones are
paint colours, two car lists and 0x20 bytes of the audio manager (FINDINGS). Not reproduced: headless the car cannot
drive a lap (holding the throttle stops at the first corner; the auto start's flag not found among five candidates).
Suspected: 200% draw distance streams more of Paris than the streamer's buffers hold. Next: Harry's A/B at 100%.

### 2026-10-24 - Paris's missing floor; the radio at the music volume

Harry's video (Paris, Pont d'Iena): the road surface missing; the radio ignoring the Music volume. Only Paris.
- Floor: the draws the crash guard left out all used material type 5, whose table entry was zero: the city material
  arrays are 100 long on the disc build and Paris fills 113 of one, the extra 13 dwords overwriting material types 0
  to 6 (memory dumps: the base game's types 0 to 9 intact, Paris's not; the title update's XBE, imported into Ghidra
  as pgr2tu, has the same code with the arrays moved and 150 long). src/game/city_tables.cpp keeps entries past 100
  aside (the loader 0x16C450, the reader 0x118B90, the reset 0x1BEFE0). Headless Paris: "113 entries, 13 kept aside",
  the guard no longer fires, the road is drawn.
- Radio: Music volume is the float 0x367528 (found by diffing memory at half and full); the race radio's samples are
  full scale and its only send is at 0 mB at any setting, so the console's DSP applies it. sdk 97a51d2: GameInfo::
  send_level scales sends played into the speakers; PGR2 gives the music volume. Headless: radio gain 0.501 at full,
  0.251 at half (the player's profile), 0.351 in Instant Action (default 0.7).
- Also: a scripts/pad/paris.txt run fails when the harness disk has no DLC (smoke wipes it): copy the packs again.
Smoke OK. Next: Harry checks Paris and the radio volume.

### 2026-10-24 - Paris crash: draws with garbage strides left out; an uncompiled menu callback

Harry's log (Paris, draw distance 200%): every DLC file matches, and the game stops 1.3 s after Paris loads, with no
fatal error. Correction to the entry below: PGR2_ROUTE=147 is not Paris any more (the DLC cities get their routes in
the menus; 147 was empty, so Edinburgh loaded against it, and at 200% its stream read went to a garbage offset:
"BizFile::ReadDecompress"). scripts/pad/paris.txt now drives a Paris Time Attack headless. With the reference renderer
on, Paris draws a few meshes whose stream stride is garbage (about 0xFFFFFFFC): their vertices lie gigabytes outside
the guest's memory, and the GPU renderers' copy of them is the memcpy access violation in VCRUNTIME140 that Windows
reports. sdk: such draws are left out and logged; headless the guard fires in Paris 2 s after it loads and never in a
base game race (REF=60). XBE_FILES_LOG=1 also logs short reads. The SDK merge brought the recompiler's list of code
addresses never made functions: 0x7F9F0, a menu item's callback (0x80F70), is now in [functions]; the other three are
data. Smoke OK. Open: the other player's "m_CompressionStream.msg" (100% draw distance), not reproduced.

### 2026-10-24 - DLC packs' files checked against their ContentMeta.xbx

Report (Windows, a player's own DLC copy): Long Beach and the Paris cars work, Paris tracks stop: before drawing, at the
start, or with "dirty disc" and broken graphics; the log ends on PGR2's fatal error "m_CompressionStream.msg" (0x136E70:
zlib 1.1.4 inflate of a compressed chunk failed), Event Viewer an access violation in memcpy. Headless with Harry's DLC
copy, route 147 (Paris), three runs: no fault. A downloaded pack's ContentMeta.xbx holds each file's plain SHA-1 (every
Paris and Long Beach file matches), so with DLC on each pack's files are now hashed once at start and the log names
any that do not match ("... does not match its ContentMeta.xbx: a damaged or incomplete copy"); tested with one byte
of Paris.pak_stream changed. Smoke OK. Next: the player's log with this build, to know if their copy is damaged.

### 2026-10-24 - profiles from a real Xbox load

Report: an Action Replay profile (Jay "FNG") copied into hdd\E\UDATA\4d53004b was "damaged". The loader (0xA87B0)
compares the file's signature with one keyed by the title signature key, which the host leaves at zero (a real kernel
derives it from the certificate; Microsoft's keys are not shipped), so no real console's profile can match. An override
of XCalculateSignatureEnd (0x18BC16), for the loader's call alone (return 0xA8967), gives the comparison the stored
signature when it differs; the version and section-length checks still run. Headless: a profile with its signature
changed loads (log line "signature accepted"), Game Options show its KM/H. Smoke OK.
Also reported, next: Paris (DLC) stops on the game's fatal error "m_CompressionStream.msg" (a compressed file failed
to unpack); an Xbox controller adapter (XGUNNER, USB 1209:0001, a DirectInput gamepad) is not seen by SDL.

### 2026-10-23 - a media patched disc image

Harry's /home/harry/pgr2-variant.iso: a rebuilt XISO (volume at sector 0) of the PAL disc. Read in place (a read-only
XDVDFS lister, no extract): the same 11233 files, all byte for byte the same as the PAL disc's except the seven .xbe
files, each changed in one byte, 7D to EB: the jge after XapiVerifyMediaInDrive (0x193964 in default.xbe) became a
jmp, the usual media patch for running from a modded console's hard disk. The signature was not redone, so its SHA-1
differs (acd77633...), and the launcher refused it as unsupported. The patched code is XAPI start-up the host
replaces: both media patched default.xbe files (PAL, and NTSC computed with the same byte) are now in
GameInfo::same_code, launcher/game.json and the README. `GAME=/home/harry/pgr2-variant.iso scripts/smoke.sh`: SMOKE OK.
The released launcher (1.0.2) takes it from the next release.

### 2026-10-23 - the rear view mirror in ultrawide

Harry, 32:9: the mirror (hood and bumper views) stretched past its frame into the HUD. Headless with
FRAME_ASPECT_X100=356, Black (CAMERA_NEXT, from the controller layouts at 0x34CC1C) to the hood view, CAP draw lists
(the harness now lists each draw's viewport, sdk 6e84311): about 1000 draws in the viewport 220,38 200x70 on the frame,
their projection made for that box stretched to 32:9 (y/x 7.63), so the picture was right but the box too wide, while
the frame around it (2D) is squeezed. The box comes from the camera setup 0x1857F0, which src/game now narrows about the
centre for a box touching neither side, with the 16:9 aspect: 270,38 100x70, x scale 1.134 (2 x 0.566), clear of the
HUD in the capture. Smoke OK. Next: Harry checks the mirror and the pedals; release 1.0.3.

### 2026-10-23 - pedals on Z, Rz and a slider bind

Harry's Leo Bodnar BU0836-LC pedals report 3 axes, Z (clutch), Rz (gas) and a slider (brake) (joy.cpl), but only the
clutch moved in F1 > Wheel: Detect and Raw input looked at the first N of the eight axes (X Y Z for N = 3). sdk 9825bb8:
each device's axes are found by type (EnumObjects), Detect and Raw input look at those, and the log names them
(`3 axes (Z Rz slider 1)`). Smoke OK. Next: Harry binds the pedals; the mirror in 32:9 hood view.

### 2026-10-23 - release 1.0.2

Harry confirmed on Windows: the radio plays in races, and replays (the depth of field) are right. Since 1.0.1: the
radio, the real replay fix (1.0.1's never reached the GPU renderers), the PGR1 session's wheel review fixes. Notes in
docs/releases/v1.0.2.md, tag v1.0.2.

### 2026-10-23 - the radio was silent in races: sent to an effect alone

Harry: no radio while driving, in every build. Headless (XBE_DSOUND_LOG=2, new: every stream with packets): the radio
track opens (Radio\tracks\DJPerpetrator.wma) and its decoded PCM plays on stream B006E4F0 (2 ch, 44.1 kHz, packets
queued), mix bins 0 1 4 5 3 10 at -10000 and 24 (FXSEND 14) at 0: the DSP effects image is what plays it into the
speakers. The mixer dropped effect sends whenever a voice listed a speaker bin, audible or not: gain 0. sdk 6eb3947:
speaker bins count only when audible; with none, the sends play into the speakers (stereo kept). Now gain 0.50 per
side, as the menu music; voices with an audible speaker route (engine, ambience) unchanged. SMOKE OK. Windows to
confirm: the radio plays in races (dry: no in-car filtering, the effects still not modelled).

### 2026-10-22 - the replay depth of field fix never ran on Windows (corrected)

The PGR1 session's review of 48aa102: both renderers find a sampled texture's target by the read format's depth flag,
so the depth buffer read through LIN_A8B8G8R8 (a colour format) missed its target (kept under the depth key), fell
to guest memory (where the GPU renderers never write depth) and kTexDepthBytes never applied: 1.0.1 shipped with the
replay blur unchanged on Windows (its notes say fixed). sdk 34f1fd8: the lookup tries the depth key for the colour
formats DepthBytesOrder names; X8R8G8B8 read from depth gets alpha 1; the programmable path converts each stage right
after its fetch (a later texbem/texm3x stage reads the converted value); the reference renderer squeezes depth
tested 2D at the near plane as the renderers do. SMOKE OK, wincheck clean, shaders compile. Windows to confirm: a
replay or the attract demo with the car sharp; then 1.0.2.

### 2026-10-22 - release 1.0.1

Since 1.0: rigs of several DirectInput devices and H-pattern shifters, the ultrawide title menus at 16:9, the replay
depth of field, the MSAA render scale crash (sdk ab282ad), more diagnostics. Notes in docs/releases/v1.0.1.md; the tag
v1.0.1 builds and publishes the launcher (.github/workflows/release.yml). Harry confirmed the ultrawide menus.

### 2026-10-22 - replays blurred all over: the depth buffer read as colour

Reports (Harry's screenshot of the attract replay): the whole picture blurred, the car too. Headless (CPU renderer:
sharp) the frame ends with PGR2's depth of field: draw 10910 copies the back buffer 03D78000 (read as LIN_X8R8G8B8)
into 03595000, then draw 10917 blends over the frame with ONE / INVSRCALPHA reading the depth buffer 03B20000 as
LIN_A8B8G8R8 (0x3F). The harness draw lists now give each draw's depth target and each texture's data address,
which showed it. Both Windows renderers sampled any depth target as a shadow map (a depth comparison, alpha 1): the
blur saw every pixel as far. sdk: a depth target read through a 32 bit colour format (A8R8G8B8, X8R8G8B8, A8B8G8R8,
swizzled or linear) gives the console's bytes (depth's top byte in alpha, the stencil byte 0); depth formats still
compare. The HLSL checked with DXC (-HV 2018), wincheck clean, SMOKE OK. Windows to confirm: a replay or the attract
demo with the background soft and the car sharp.

### 2026-10-22 - ultrawide menus stretched: the title screens draw their 2D with depth on

Harry's log (the squeeze notes): every frame has 2D on the back buffers W-buffered (ZENABLE 2) with LESSEQUAL, which
the squeeze took for depth tested glows and left wide. Headless: the title screen and its menu draw all their 2D that
way (vs 144, z=2 zf=203), Kudos World Series and deeper with depth off: hence stretched at the start, right deeper in,
stretched again back at the start. Their vertices sit at rhw 0.5 to 1 (w 1 to 2), light glows at rhw about 0.01.
sdk: a depth tested pretransformed draw is squeezed where its vertices have rhw 0.25 or more (the vertex shader, hud.z);
the squeeze log says each target and outcome once. Generated vertex shaders checked with DXC, SMOKE OK. Windows to
confirm: the title and its menus at 16:9 in ultrawide, glows still on their lamps.

### 2026-10-22 - ultrawide menus stretched after going back (investigating)

Harry: in ultrawide the menus are stretched at first, kept at 16:9 deeper in, and stretched again after going back to
the start (the same Kudos World Series screen both ways). Headless, the screen's draws are the same both visits: 31
pretransformed draws, depth off, on the back buffers (03D78000 and 03EA4000 alternating), then PGR2's own two-draw copy
to 03C4C000; the squeeze's conditions (pretransformed, not depth tested, a 480 line target) hold both times. So the
difference is in the Windows renderers' targets. sdk: the release log notes each target's squeeze decision when it
changes (`ultrawide: 2D on target ...`: size, host width, stretch, depth state, squeezed or why not); the harness draw
lists give the depth comparison. Next: Harry's log from going in, back and in again.

### 2026-10-22 - wheels: any DirectInput devices, several at once; H-pattern shifters

Harry's rig was not found: a Simucube OSW base, Leo Bodnar BU0836-LC pedals, an SLI-PRO button box and a Thrustmaster
TH8A shifter, four USB devices, none a Logitech. The wheel code took the first "driving" device (or one named wheel or
racing) and read everything from it. sdk core/wheel.cpp now opens every DirectInput game controller but Xbox pads
(their device path names IG_; SDL keeps them), logs each, and reads each control from the device its binding names
(settings: { device, guid, axis or button, rest, full, invert }, older files still read); bindings are made in F1 >
Wheel by turning, pressing or moving the control on any device. The forces go to the steering's device and axis
(exclusive there, the others read in the background). The game threads never read the settings' strings: the
settings window hands the wheel thread a copy (WheelSetup). An H-pattern shifter (Reverse, 1 to 7) presses the game's
shift inputs until the car's gear matches, when the game reports the gear (GameInfo::wheel: WheelFeel.gear,
shift_up/shift_down). PGR2's gear and its manual shifts found headless (FINDINGS, the gearbox): the byte 0x29DACA +
car x 0x6990, B up and X down, only in manual. The harness pad scripts gained BLACK and WHITE.
wincheck clean, SMOKE OK; nothing of the wheel code runs headless: Harry's rig to try.

### 2026-10-22 - shared scripts in the SDK; the SDK on the fork's main

The fork's main fast-forwarded to pgr2-xdk5659 (now frozen) and the 11 merged task branches deleted; this repo's
submodule tracks main (.gitmodules branch). The generic scripts moved into sdk/scripts (harness, smoke, soak,
linktest, wincheck, shadercheck, recompile, linux-tools, Ghidra helpers, framelog, wavstats); scripts/ here are
one-line wrappers and scripts/game.env holds PGR2's values (log, target, Ghidra project, smoke's menu window, the
soak pad generator scripts/soak_pad.py, the link pads). savetest.sh and the pads stay here. The SDK's game template
gained the launcher files, launcher.bat, the release workflow, the scripts and CLAUDE/PROGRESS/FINDINGS skeletons.
Checks through the shared scripts: SMOKE OK, LINKTEST OK, SAVETEST OK, a one minute soak with no traps, wincheck clean.
Then all PGR1 material left this repository (PGR1.md, the plan, references): it is its own project.

### 2026-10-22 - release 1.0

The repository is hk21x/pgr2-recomp now (the old name redirects): game.json, README and WINDOWS.md use it. README:
Getting Started leads with the launcher (download from the release, choose the disc, Build, Play, Update, where its
files go), building from source second; the wheel, launcher and DLC lines moved to their sections; 64 achievements.
.github/workflows/release.yml builds PGR2Launcher.exe on GitHub's Windows machines (Visual Studio's clang): an
artifact on pushes to main that touch the launcher, and the release with the exe on a tag v*, its notes from
docs/releases/<tag>.md. Both runs green; release v1.0 published with PGR2Launcher.exe (2 MB):
https://github.com/hk21x/pgr2-recomp/releases/tag/v1.0

### 2026-10-22 - the launcher works end to end on Windows; the icon

Harry: the launcher built the game with the portable kit and launched it ("Launched and working"). An icon for both:
launcher/icon.ico (the launcher's CMake already embeds it); the game's CMakeLists now embeds it too as resource 1,
which the window class loads. Harry's drawing (.local/win/pgr2-launcher.icon, an SVG of his own) is launcher/icon.svg;
launcher/icon.ico is rendered from it with cairosvg at 256 (PNG), 128, 64, 48, 32, 24 and 16 px (ImageMagick's own
SVG renderer dropped its gradients and clipping).

### 2026-10-22 - launcher, first run on Windows: the kit works, two SDK header installers were missing

Harry's run: every tool downloaded, verified and unpacked, the SDK's 8 installers extracted, the source cloned,
CMake configured with the portable clang (19.1.7, the MSVC 14.44 libraries, SDK 10.0.26100), and the build ran to
step 153 of 425 before SDL's hidapi wanted devpropdef.h (and SDL's checks had not found d3d11.h, dinput.h, dsound.h).
The SDK's architecture neutral headers are in the "x86" installers (Desktop Headers x86: dinput.h, dsound.h; OnecoreUap
Headers x86: devpropdef.h; found by searching each installer's tables for the names), the x64 ones hold only the few
x64 specific files. Added both to toolchain.json (fetched by the launcher each build); the SDK's stamp now names its
installers, and the launcher rebuilds CMake's cache when the toolchain changes (SDL's failed header checks were
cached). Libraries were complete (Store Apps Libs: kernel32, d3d12, dxgi, xaudio2 ...; Desktop Libs x64: dinput8 ...).

### 2026-10-22 - a launcher for players: choose the disc, Build, Play

Harry asked for one exe a non-technical player runs: choose their ISO, it does the rest (portable tools, source from
GitHub). sdk launcher/ (generic, a game supplies launcher/game.json and toolchain.json; PGR2's are here):
- Tools into PGR2\tools beside the exe, nothing installed, no admin: LLVM 19.1.7's Windows release (tar.xz, the same
  clang as Visual Studio 17.14's; xz-embedded decodes it as it streams, only the compiler, linker and their DLLs kept,
  about 680 MB), CMake 3.31.12, Ninja 1.13.2, MinGit 2.56.0, Microsoft's C++ libraries 14.44 (four vsix packages from
  the Visual Studio manifest) and the Windows SDK 10.0.26100 (eight .msi files and the .cab files they name,
  extracted with msiexec /a). Every file checked by SHA-256 (pinned, or the manifest's). About 1.4 GB to download.
- The game: an .iso (read with the runtime's own disc reader) or a folder, accepted by the xbe's SHA-1 (PAL or US;
  the two differ only in the xbe header's first 0x370 bytes, the code is the same). play\assets is a junction to the
  folder or a hard link to the image (a copy across drives); the xbe goes into source\assets for the build.
- Source: git clone (MinGit) of this repo's main with the sdk; Update when origin moves on.
- Build: the developer prompt's INCLUDE/LIB/PATH set by hand, cmake --preset release -DCMAKE_LINKER_TYPE=LLD, ninja's
  [n/m] as the progress bar; the exe and DLLs copied to play\. "Remove the build files" deletes source\out.
- Window: Dear ImGui on Direct3D 11 (WARP without a GPU driver), three steps (game, build, play), a details log.
  Microsoft's license (Build Tools) must be accepted before the first build.
Tested on Linux with launcher_cli: the plan resolves from the live manifests (6 tools), ninja/cmake/git/msvc/llvm
download, verify and unpack (llvm 806 MB in 76 s, the MSVC libraries complete: msvcrt/libcmt/msvcprt/libcpmt), both
ISOs and the assets folder are recognised and linked, the source clones with the sdk and the xbe is put in place.
Windows sources syntax-checked against mingw headers. Not tested: anything only Windows runs (msiexec, WinHTTP, the
window, the compile with the portable kit). launcher.bat builds PGR2Launcher.exe with Visual Studio.
Next: Harry builds it with launcher.bat and runs it from an empty folder; launcher.log back.

### 2026-10-22 - "damaged content package" with DLC off

Harry: "The following additional content package(s) are damaged ... PGR2 Long Beach Booster Pack". The built car pack
(T:\$C\4d53004b0000FF01) had category 1 and a ContentMeta.xbx taken from the Long Beach pack (its name too). The
disc game lists category 1 packs whatever the setting, so with DLC off it checked the pack's signature (not
bypassed then) and called it damaged. Reproduced headless (category 1, DLC off, START: the screen); fixed: the pack
is category 0x20, which the car pack listing takes only with DLC on (mask 1 | 0x20), and is named "PGR2 DLC Cars
(title update)". The stamp changed, so the pack is made again at the next start with DLC on. Headless: DLC on, the
pack loads; DLC off, straight to the title menu. Smoke OK. Confirmed on Windows by Harry the same day.

### 2026-10-22 - stutter, second pass: the fence after a report no longer waits

Harry's log with the last-count answer: slow frames down from 75-272 to 1-7 per 10 s, but the title still waited
about 9 ms a frame in "flush" for 20 s spans. Headless, PGR2's reports walk a ring of 4096 slots (0x80FF0000 up, about
three a frame after the first second), so a cache by address missed until the ring wrapped (and then answered with
another test's count). And the flush came from Swap (0x1C55D0 calls D3D_SetFence every frame), not from a read:
the emulation flushed on any fence after a report was asked for. PGR2 reads its tests later. sdk 1d264f6: such a
fence kicks the render thread (Backend::Kick: its Flush op, the title not waiting; reports written once the GPU is
past them); the address cache is gone. XBE_REPORTS_EXACT=1 waits as before. Smoke OK. Next: Harry's XBE_PERF log:
"flush" near 0 throughout; the sun flare and light glows still hide behind buildings.
Result (Harry, XBE_PERF, same race): "flush" 0.00 ms in every second; slow frames 0-3 per 10 s (the race load, a
93 ms fence wait right after it, odd single frames). The render thread's host time is 10-14 ms of 16.7 (bind about
4 ms): the next limit, as steady "next frame" waits, if a heavier scene goes past it. Flares to confirm.

### 2026-10-22 - the remaining micro-stutter: a visibility report read waited for the render thread

Harry's XBE_PERF log (race, D3D12, 3440x1440, draw distance 200%): 60 fps on average, but in most 10 s spans 75-272
frames over 25 ms; the title thread waited 4-9 ms a frame on average in "flush" (0.5-0.9 waits a frame); host
renderer 9-12 ms a frame on the render thread, no shader or pipeline compiles. Headless (no render thread) PGR2 asks
for one visibility report a frame (0x80FFF000: it resets it to pending, time 0 count 0 status FFFFFFFF, then
EndVisibilityTest) and reads it straight after; the null backend writes it at once. On Windows the report sits
behind the render thread's queue, so the read's D3D_SetFence flushed: the title waited for the frame so far, about
9 ms, every other frame: 26-30 ms frames, then a short one. sdk: the backends note each report's count as they write
it (gpu::NoteReport) and xdk/d3d8.cpp answers a report at once with the last count for that address (one frame late:
the sun and light occlusion), the GPU's own value written over it later; the first report still waits.
XBE_REPORTS_EXACT=1 keeps the old wait. Smoke OK, wincheck OK. Next: Harry's XBE_PERF log again: flush waits near 0,
the slow-frame lines near 0; the sun flare and light glows still fade behind buildings.

### 2026-10-22 - micro-stutter since the wheel support: DirectInput off the game's threads

Harry: trees, DLC setting, DLC cars, boats and system link work on Windows; no flicker; but the game micro-stutters
badly since the 2026-10-21 changes. Of those, only the wheel support put new work on a path the game waits on:
controller 1's read (input::Poll, from the game's thread) called WheelRead, which with no wheel plugged in ran
DirectInput's EnumDevices every two seconds (tens to hundreds of milliseconds on a PC with many USB devices), and with
one re-acquired it and set its forces over USB (up to 60 calls a second). The point sprites only add constants (no new
pipelines). sdk 7c0bccd: a wheel thread does every DirectInput call (looking for a wheel, reading it every 2 ms,
forces); the game's read copies the last state. Also new: a release log line every 10 seconds that had slow frames
(over 1.5 frame periods), "frames: N of M in the last 10 s over X ms ..., the longest Y ms", to measure stutter.
wincheck OK, smoke OK (the harness has no wheel code). Next: Harry to rebuild and send pgr2.log after a race.

### 2026-10-21 - the title update's 16 cars, as a disc car pack

The disc game loads car packs (category 1, 0x157180: cars.ini, CarColours, Classes, Manufacturers from the pack).
src/game/dlc.cpp builds one, T:\$C\4d53004b0000FF01, from the title update's folder (uPAL or uNTSC copied into $C) on
the first start with DLC on: the 18 models converted from the update's pak layout to the disc's (ConvertPak: same
chunks, an INDX table instead of inline headers; byte-identical chunks checked), every car ShowroomFree, a city pack's
ContentMeta.xbx with offer 0xFF01 and category 1, a stamp so it is made once. After the loader, 0x157180's hook
copies the models into Z:\Cars and links the handling (D:\CarDynamics) and engine sounds (D:\data\audio).
The first load crashed in CarColours.ini: the colour table (0x32F1F0) holds 600, the disc has 566 and the update 48;
past the cap 0x14A8C0 returns null and 0x14E07C writes through it. The builder trims the update's own colours to the
free slots (34), taken in turn across the cars; colours a DLC car shares with the disc cost nothing (67 of 84 colour
choices kept). The other tables fit (classes 16 of 20, cars 118 of 200).
Evidence (headless, KEEP_HDD, PGR2_SKIP_INTRO=1): "car pack T:\$C\4d53004b0000FF01 loaded"; memory: 118 cars, 600
colours; Single Player shows "Car Challenges 0 / 118"; PGR2_CAR=102 (M3 CSL), 105 (356A), 111 (Atom 2), 117 (SR3)
each race Florence with the right model, no faults. The Paris boats are now converted too, not Stockholm's.
Time Attack > Car Challenge lists the classes "Paris Cars" and "Long Beach Cars" above Ultimate, 8 cars each, none
locked; the car screen opens for them (Subaru 22B STi on Hong Kong's Cotton Tree Drive). In the M3 CSL's race the
game opens DContentCar13.ini/.pak_hrd from the pack and M3CSL.xwb / M3CSL_PCM.dat through the D:\data\audio links.
New test switch PGR2_CAR=N (player 1's car, 0x39B318).
Next: Harry to try the cars on Windows (WINDOWS.md): the showroom, engine sounds, the colours.

### 2026-10-21 - steering wheel support with force feedback

Base: Logitech G920/G923, force feedback wanted. SDL could not do it as set up: its DirectInput force feedback needs
its DirectInput joysticks on, which (XInput being off) take the Xbox pads from Windows.Gaming.Input and merge their
triggers; its HIDAPI Logitech driver covers G29/G27/G25 but not the Xbox wheels. So sdk core/wheel.cpp opens the first
DirectInput driving device (or one named wheel/racing) itself: exclusive in front, axes -32768 to 32767, the wheel's
autocentre off; spring, damper, constant force and sine effects on X. input.cpp merges it into controller 1 (its own
button map; Back + Start works), leaves SDL wheels alone, and feeds it the game's rumble; GameInfo::wheel gives the
feel (src/game/wheel_feel.cpp: racing from 0x38384C, 0x383814 and the lap, speed from 0x298D50 + car x 0x6990).
Forces: spring 0.25 in menus, 0.15 + 0.65 x speed/40 m/s racing; damper 0.10-0.22; rumble as a sine (60 ms low motor,
25 ms high), x road; all x strength. Settings (pgr2.toml, F1 > Wheel): steering axis and invert, rotation 900,
lock 360, dead zone, pedals [axis, rest, full] with Detect, ffb_strength 70, ffb_road 50, wheel_buttons (G920 order:
A B X Y RB LB Menu View RSB LSB). Defaults: steering X, throttle Y, brake Rz, clutch slider 1, pedals released at the
top. wincheck OK, smoke OK; no wheel here, so untested: Harry to try (WINDOWS.md). Next: self-aligning torque from the
car's slip once its physics values are found.

### 2026-10-21 - display modes and race_60fps confirmed; wheel support next

Harry: display modes and resolution changes mid-race work; races at 60 work, replays and ghosts included. Trees and the
DLC setting to check tomorrow. Next: steering wheel support, the Logitech G920/G923 as the base, force feedback wanted.

### 2026-10-21 - trees: point sprites

Harry: every tree is bare (the DLC aside): Sydney's terrace street has leafy trees on the Xbox, none here. The foliage is
point sprites: headless, every point list draw had D3DRS_POINTSPRITEENABLE 1, a vertex program writing oPts
(438.7 / w + 8, console pixels), size min 2, max 64, a texture on stage 0 and no texture coordinates from the program;
both renderers drew each point as one console pixel. sdk: the vertex shaders pass oPts on (TEXCOORD7; 0 under the
fixed function, which takes D3DRS_POINTSIZE), DrawConstants::pts carries sprite on, min, max and the render state's
size, and PointHlsl makes a sprite a square of that size, every stage's coordinates 0 to 1 across it. The CPU renderer
does the same (two triangles a point, never culled). Generated HLSL checked with DXC (-HV 2018) for the geometry, fixed
function, program and pixel shaders. Headless Sydney route 119 (PGR2_ROUTE): leafy trees by the terraces. Smoke OK.
Windows to confirm (D3D12 and D3D11).

### 2026-10-21 - DLC cities work on Windows; a setting

Harry: Paris and Long Beach both race, the left out objects are hardly noticeable. The DLC switch is now a game option
(`dlc` in pgr2.toml, F1 > Game "Xbox Live DLC cities", next start; PGR2_DLC=1 still sets it). WINDOWS.md has the steps
and the differences from the console; README lists it. The headless Paris streaming crash (3 of ~12 runs, before the
boat and bucket fixes) was likely the same garbage meshes; not seen since. Next: steering wheel support.

### 2026-10-21 - DLC: Paris turn 1 crash, the draw list's material buckets

Harry: the magenta is gone (four error material draws left out, vertex shader B0101C91), then a crash at Paris turn 1:
a write to guest 0 on the game's main thread in 0x11B210, called from the city's render (0x117C40). 0x11B210 sorts the
city's draw list (8 byte entries from +0x7750, count +0x1EF24) into 106 material buckets whose write pointers are the
table 0x457188-0x457330; an entry's bucket is the byte at +2 of its material. A title update material's bucket past
the table read a null pointer from beyond it. With PGR2_DLC=1 such entries are now taken out of the list first
(logged with their bucket number). Not reproduced headless (the pad car never reaches turn 1). Smoke OK.

### 2026-10-21 - DLC: Paris runs on Windows; PGR2's error material left out

Harry: with the boats swapped Paris no longer crashes, but a big magenta triangle remains (race capture 214426). Draws
3655 and 3656 (vertex shader B0101B41, pixel shader B01020A0, texture 81B57000, as 3781-3784 in the flyover capture)
have pixel constant c0 = 0x00FF00FF: PGR2's error material, which the engine uses for an object it cannot set up (here
more title update meshes inside the city paks); the following fixed function draws only inherit the constant. With
PGR2_DLC=1 draw_filter.cpp leaves out a draw that has a pixel shader and c0 exactly 0x00FF00FF (logged, first four).
Not exercised headless (the pad race never draws one; a Hong Kong race draws none). Windows to confirm.
The packs that vanished from the harness disk twice: scripts/smoke.sh (and any run without KEEP_HDD) starts from an
empty disk; the game deletes nothing (deletions are logged now and none was).

### 2026-10-21 - DLC: the magenta sky and the Windows crash were the packs' boats

Harry's D3D12 capture of the Paris flyover (16:9): the sky draw (2847, vs B0101BE1, its 1024x512 DXT1 panorama) is
fine; draws 3781-3793 have garbage vertices (-2.6e14, 1.5e-33, 197554 ...) and pixel constant c0 = (1, 0, 1), huge
triangles over half the screen (magenta, white under the letterbox's tint). The CPU renderer drops non-finite and huge
triangles, so headless looked right. The packs' boat01.pak and boat02.pak are not in the disc's object pak layout
(an INDX chunk index, then WMSH, MAT, GPUD; theirs open with a zlib compressed WMSH chunk, the title update's layout):
the disc build reads them as garbage meshes, and on Windows the process died 2 to 4 s into the flyover with no log
line (the render thread reading those vertices, likely). dlc.cpp now puts the disc's river boats in their place
(StockholmBoat1.pak, boatBig.pak from D:\Cache\Objects) when a pack's object pak does not open with INDX.
Headless: both swapped, the Paris flyover and race clean. Smoke OK. Windows to confirm.

### 2026-10-21 - DLC on Windows: Paris in the menus; night races; fatal errors logged

Harry (Windows, PGR2_DLC=1 from PowerShell with $env:): Paris shows in Time Attack and Instant Action; the flyover
shows Paris with the right two thirds of the sky magenta (3440x1440, aspect screen, D3D11, MSAA 8x, render 64%,
draw distance 200%), then the game stops.
- PGR2's fatal error 0x1388F0 is now logged with its message and caller (`pgr2: fatal error "..." from ...`); it
  formats the cache partition and shows "There's a problem with the disc you're using" (seen headless).
- A night race in Paris stopped the game: the packs hold the day set only (Paris.pak_day, .pvs_Day) and the area
  loader (0x116D7B) asks for .pak_night: missing night and overcast sets are now linked to the day set (races run in
  daylight). PGR2_ROUTE no longer touches the attract demo (+0x6D4), which picks its own city (forcing it loaded
  Edinburgh's paks against a Paris route: "BizFile::SkipBytes SetFilePointer").
- File deletions are logged (`files: ... deleted`): the packs vanished from TDATA once headless, cause not seen again.
- Magenta sky: the CPU renderer draws the flyover's sky right at 4:3 and 2.39 with 200% draw distance; no magenta in
  our GPU code, so a draw the GPU renderers treat differently (alpha test or blend of a pink keyed texture is a guess).
  Needs Harry's A/B (D3D12, MSAA off, 16:9) and a D3D12 F3 capture.

### 2026-10-21 - DLC: Paris and Long Beach race on the disc build (PGR2_DLC=1)

With Harry's go-ahead to pass over the content signature checks, src/game/dlc.cpp (all behind PGR2_DLC=1):
- XFindFirstContent (0x192134): the city pack listing (mask 2) also takes category 0x10, the booster packs'.
- 0x191366 (XAPI: a content header's keyed signature) answers with the header's own, and PGR2's per-file check
  0x156F00 passes: the packs are unsigned until a console's installer signs them.
- After a city pack loads (0x1572F0): its plain .pak files (Paris's boat01/boat02, river boats the city loads as objects
  from Z:\Cars, where the disc's are copied from D:\Cache\Objects at boot) are copied to Z:\Cars; its .ini and .xwb
  files the disc has no file of that name for are linked into D:\data\audio (ParisRefs, ParisMono, Paris_dry...); its
  stereo.ini (the city's ambience lines) is added to the disc's in T:\$PGR2\stereo.ini, linked over
  D:\data\audio\stereo.ini (Audio::Manager::Setup stopped the game, 0x12C1DF, with no line for the city).
- sdk: symbolic links match the longest prefix (a link to one file wins over its drive's); kernel::GameFileExists;
  XBE_FILES_LOG=1 logs every open and miss; the harness logs a crash's address and backtrace (run.out).
- PGR2_ROUTE=N (test, hooks.cpp): every race on route N, written into the event (+0x10) before race setup 0xF14E0,
  with the route 0x383180 and its city 0x38317C. New routes: Paris 146-153 (city 17), Long Beach 154-162 (city 18).
Headless (second boot with the packs on the disk): 19 cities and 163 routes; Paris raced (snap: its boulevards, the
start gantry, the Paris radio stations and river ambience), the attract demo too; Long Beach raced twice, clean.
Paris crashed 3 times in about 12 runs, about 30 s into the race, always the same place: the streaming thread's
read completion (0x1362F0 -> 0x1004A0 -> 0x1003E0 -> zlib inflate 0x136E70 / 0x1D33C9) with a block source
far past physical memory; not seen in 4 runs with a diagnostic logging the slots, so timing dependent. Not found yet.
Not done: the cities in the game's menus (only reached here with PGR2_ROUTE), the DLC cars (title update).

### 2026-10-21 - DLC city packs on the disc build: why they are refused

Traced headless ([xbe] trace, not committed) with both packs in hdd/E/TDATA/4d53004b/$C:
- PGR2 lists packs with XAPI's XFindFirstContent (0x192134) three times: category 0x80000000, 1 (car packs, loaded by
  0x157180) and 2 (city packs, 0x1572F0: cities.ini and Routes.ini from the pack, 0x1574F0 lists both kinds). Its
  metadata reader 0x191F83 needs ContentMeta.xbx's XCSF magic, flag bit 0 and the category (header +0x30) in the mask:
  both booster packs are category 0x10, which the disc build never asks for, so it returns 0 for each.
- With the copies' category set to 2, both packs are listed and the city loader runs, but 0x191B03 (XAPI: open the
  pack's metadata, 0x19199B) returns null: 0x19144B compares a keyed signature of the header (0x191366) with the
  header's first 20 bytes, and these packs have zeros there (the community installer signs them on the console at
  install time). Past that, 0x156F00 checks every file's keyed signature (XCalculateSignature, 0x155510) against the
  metadata's file table (0x191BA2).
So the disc build would load the two cities only if the packs were signed as a console's installer signs them, or
those checks were passed over; stopped here for Harry to decide (the permission check refused a hook that passes over
the signature checks).

### 2026-10-21 - Xbox Live DLC: what Harry's packs are and what the disc game does with them

Harry's DLC is a community installer (a CDX menu XBE, not needed) around `content/`: two packs for T:\$C
(4d53004b00000001 Paris, 4d53004b00000002 Long Beach: city paks, Cities.Ini, Routes.Ini, CarKeys.Ini, ContentMeta.xbx)
and a title update for T:\$U in PAL and NTSC builds (uPAL, uNTSC): default.xbe version 0x202 (PAL; NTSC 0x205),
built 2004-05-21, 16 KB larger than the disc's version 2, with the 16 new cars (dcontentcar*.pak_*, .dat, .xwb), a
new cars.ini, races.ini, classes.ini, manufacturers.ini, credits and downloader.xbe. Nothing is committed; the files
stay in /home/harry/dlc.
- The disc XBE has content pack support (T:\$C\%08X%08X, each pack's Content.txt, cars.ini, CarColours.ini,
  Manufacturers.ini, Classes.ini, Routes.ini, cities.ini) and checks t:\$u\contentmeta.xbx at boot (on an Xbox a
  title update there is launched in place of the disc's XBE). Only the update reads T:\$U (cars, races, credits) and
  CarKeys.Ini.
- Headless with both packs in hdd/E/TDATA/4d53004b/$C: the disc game opens each pack's ContentMeta.xbx three times
  and reads nothing else from it (a failed signature check, or a pack that asks for the update).
- The update XBE: XDK 5659 for every library, but its D3D section is 0x50 bytes larger (a patched D3D8); the scan finds
  144 of 250 functions and 8 of 13 data (the disc: 191 and 13). Every game address moves.
Options for Harry: (a) the disc build with the city packs (why they are refused, then Paris and Long Beach without the
new cars); (b) the update recompiled as a second image, run as the Xbox runs it (the cars, the cities, the update's
fixes), which means mapping its XDK functions and moving every game hook and the achievement map to its addresses.

### 2026-10-21 - achievement pop-up confirmed on Windows

Harry: the pop-up shows (the test achievement at a race's start). So the earlier unseen pop-ups were unlocks already
in achievements.toml. Still to see in real play: the five new ones (Style Points the easiest).

### 2026-10-21 - achievements: the last five mapped, all 64 live

An agent traced them (Ghidra and headless races; ACHIEVEMENTS.md has the map): the race object from 0x383178 (type,
group, difficulty 0x383868), the race's Kudos 0x39D3DC (what the HUD shows), the result at a race's end (success
0x383A58, results done 0x383984, both from 0xF2650), the clean-race byte 0x39D550 (cleared by the contact handler
0xF0C50), the Overtake events (type 17) and the 92 Time Attack circuit records (0x3609C0 + route x 0x50). Added Style
Points, Showboat, Traffic Control, Untouchable, Lap of Honour. sdk harness: a `poke` file in the run folder writes
guest memory at the next frame (gdb cannot attach here, ptrace_scope 1). Headless: writing 2,500 Kudos, a Platinum
on Overtake event 8, ten route records, then an Expert Kudos World Series win with the clean byte, unlocked Style
Points, Traffic Control, Lap of Honour and Untouchable; Showboat stayed locked; the smoke race unlocks nothing.
wincheck OK, smoke OK. Not seen live: a real finish (the pad car cannot win), so Harry's play confirms them.

### 2026-10-21 - Windows: under-car flicker fixed, PC Settings entry confirmed; pop-up unseen

Harry: the flicker under the car is fixed (with the shadow nudge off since W-buffering), the PC Settings entry works.
The achievement pop-up has not been seen. The unlock path reads right (Frame after each Present, Recent read by
DrawHud, the same ImGui path as the fps counter, which shows); likely nothing new was unlocked: unlocks already in
achievements.toml never pop again. To check on Windows: achievements.toml and the F1 Achievements tab, and
PGR2_ACH_TEST=1 (a test achievement at a race's start). Mapping the last five achievements is under way.

### 2026-10-21 - Direct3D 11 complete; Renderer in the settings window

Harry: MSAA 2x/4x/8x under D3D11 works, with render scale changes too. The renderer is now a choice in F1 > Graphics
(Direct3D 12 or 11, next start) and in the README; WINDOWS.md lists it as confirmed. A PC whose GPU cannot start
Direct3D 12 could not reach F1 to switch: when the chosen renderer's Init fails, d3d8.cpp now drops it and starts
Direct3D 11 (`CreateFallbackBackend`; the log says so). Smoke OK.

### 2026-10-21 - Direct3D 11 step 3: MSAA

MSAA under D3D11 as under D3D12: an eligible colour target (at least 320x240) and the depth drawn with it get
multisampled twins that draws go to. Settle resolves a dirty twin before anything reads res (colour:
ResolveSubresource; depth: a pass writing each pixel's first sample from a Texture2DMS view), Refresh refills a stale
twin from res (colour: blit; depth: the depth copy pass), Wrote marks the twin behind when res is written by an
upload, a copy or a partial clear; whole clears clear both. Changing antialiasing settles and drops every twin; so does
a render scale or shape change. Occlusion counts divide by the samples. wincheck and -Wall clean, smoke OK. Next:
Harry tries MSAA 2x/4x/8x under D3D11, with a render scale change while it is on.

### 2026-10-21 - Direct3D 11 step 2 confirmed

Harry: every check matches D3D12 (night street lights, car selection, car shadow, mini map, ultrawide HUD bars,
render scale mid-race), the Hong Kong turn 3 spot is fine on D3D11, and D3D12 works as before after the d3d_common
move. Next: step 3, MSAA under D3D11.

### 2026-10-21 - Direct3D 11 draws on Windows

Harry's first step 2 run was black: build.bat never updated the SDK submodule, so `git pull` built the step 1
renderer. build.bat now runs `git submodule update --init sdk`, and the D3D11 renderer logs `d3d11: drawing renderer`.
After updating, Harry: "D3D11 working". Next: his checks (night lights, car selection, mini map, render scale,
ultrawide), D3D12 still the same after the d3d_common move, and the speed at Hong Kong turn 3 on both; then step 3
(MSAA, captures).

### 2026-10-21 - Direct3D 11 renderer, step 2: drawing

First the renderer-independent half of d3d12.cpp moved to `sdk/runtime/gpu/d3d_common.{h,cpp}` (a move: state
translation, PsoKey and BuildPipelineKey, shader classification and keys, every Fill*Constants, StageSampler, the
blit/depth HLSL, guest rect lists, XStretch, HudSqueeze; the D3D12 members that read backend state now pass it in and
stay as one-line wrappers). Every line removed from d3d12.cpp was checked to reappear unchanged apart from those
signatures. Then d3d11.cpp got the console path on top of it: targets (colour BGRA, depth R24G8 with DSV and SRV,
smaller depth targets, CPU write reloads), guest textures (2D, cube, volume, P8 palettes, BC padding, cube faces from
targets), the generated shaders with input layouts, blend/depth/rasterizer state per PsoKey, the two constant buffers
updated only on change, dynamic vertex and index rings, viewport and scissor, points through the geometry shader,
W-buffer depth, clears (whole: Clear*View; rects: a full screen pass per rect), CopyRects (region copy or drawn),
depth copies, Sync read-backs, NOOVERWRITE locks (staging copies collected without waiting, delivered from the CPU),
occlusion queries for visibility tests, gamma, FXAA, render scale and aspect changes, ultrawide stretch and HUD squeeze.
Not yet: MSAA (logged), F3 captures, the 8 bit target swizzle (logged when PGR2 samples one), the perf report.
wincheck clean, d3d11.cpp and d3d_common.cpp clean with -Wall -Wextra, smoke OK. Nothing here has drawn a pixel: Harry
tests on Windows (menus, a race, render scale, ultrawide), then compares speed at Hong Kong turn 3 with D3D12.

### 2026-10-21 - Direct3D 11 step 1 confirmed on Windows

Harry: F1 works, black screen, as expected. Log: `D3D11 adapter: AMD Radeon RX 7900 XT, feature level B100`,
settings window opened and closed, clean exit. Next: step 2, drawing.

### 2026-10-21 - North American release: same code; Windows build fix for D3D11

Harry's NTSC disc (PGR2_USA.iso, a whole disc dump: game partition at 0x18300000). A full extract-xiso filled /tmp
("write error: Success"), so only default.xbe was read out (to assets/us/). It is the PAL file's size and differs in
531 bytes, all in the signature and certificate (region 3 vs 4, version 5 vs 2, keys, time stamp): no code or data
byte differs, so no per-release address table is needed. `GameInfo::same_code` lists its SHA-1, which skips the
"different release" question; the harness now boots from a disc image (`GAME=path.iso scripts/harness.sh`), and
`GAME=/home/harry/PGR2_USA.iso scripts/smoke.sh` printed SMOKE OK (menu, Instant Action, race), as did the PAL smoke.
Open: saves are signed with the certificate's key, which differs, so a PAL save may not load in NTSC and vice versa.

Harry's Windows build of D3D11 step 1 failed: d3d11.cpp included windows.h without NOMINMAX and the Windows SDK's
min/max macros broke x86_ops.h. wincheck missed it (it defined NOMINMAX itself, and mingw's headers leave min/max
alone in C++); it now defines only what the real build does and fails any file that includes windows.h without
NOMINMAX before it (memory.cpp and threads.cpp got it too). Fixed, with the overlay's `100%` format warning.

### 2026-10-21 - Direct3D 11 renderer, step 1: plumbing

Harry asked for DX11. Plan in three steps: (1) the setting, the device, the swap chain, presenting and the F1 window;
(2) drawing: targets, textures, the generated shaders, input layouts, constants, blend/depth/stencil, render scale,
W-buffer; (3) read-backs, copies, cube reflections, visibility tests, gamma, ultrawide, MSAA. Step 1 done:
`renderer = "d3d11"` in pgr2.toml (settings file only until it draws; applies at the next start) makes
`CreateBackend` return `sdk/runtime/gpu/d3d11.cpp`: a D3D11 device on the high performance adapter (11_1 or 11_0),
a flip-model swap chain with tearing when vsync is off, resizing, and ImGui's DX11 backend for the counter and the
settings window. Draws and clears are dropped; copies run on guest memory and visibility tests answer at once with no
pixels, as the headless renderer does, so the game runs but the screen is black apart from the overlay. The log says
`D3D11 adapter: ...`. Syntax-checked against the Windows headers (wincheck), smoke OK (the headless path is
unchanged). Next: Harry checks it starts, F1 works and a race runs blind; then step 2, sharing the renderer-independent
parts of d3d12.cpp (constants, shader classes, HUD squeeze, stretch) rather than copying them.

### 2026-10-20 - repository public

Harry made hk21x/pgr2-decomp public. Checked the whole history: 56 paths ever committed, all code, configs, docs and
pad scripts; the only binaries are the two README images (screenshots); no blob over 500 KB; no game files, generated
code, captures or tokens. WINDOWS.md no longer says the repository is private.

### 2026-10-20 - ultrawide HUD bars: corners on the edge stay there

Harry: performance much better; in ultrawide a street race's text sits outside its grey bars. The bars are drawn in one
draw with the right hand bar, so the draw spanned the frame and was left unsqueezed as a full screen pass, while the
text (its own draws) was squeezed. Now each corner decides: one on the frame's left or right edge stays, the rest are
squeezed (D3D12 vertex shader, the CPU renderer the same), so bars reach from the edge to past their text and full
screen passes keep their width without a per draw extent check. Headless preview at 2.39: the POSITION / LAP TIME,
Kudos and LAP bars run from the edges to just past their text. Smoke OK.

### 2026-10-20 - race_60fps: trimming the render thread's per draw cost

Harry's step times at the spot (5800 draws): assemble 3.1, bind 4.0, consts 1.9, tables 1.6, geometry 1.8, shaders
1.0, pso 0.5, setup 0.2, untimed ~3.7 ms: spread, ~3 us a draw; 60 needs ~15 ms. Trimmed (sdk):
- the perf clock reads (about 8 a draw, always on) only with XBE_PERF;
- a guest texture's binding remembered per stage for the rest of the frame (keyed by its header words; palettised
  ones and an extension excluded), the colour and depth target lookup remembered for the same surfaces; both start
  over each frame and whenever a target is made, dropped or rescaled (targets_gen_);
- Assemble copied the whole State (tens of KB) per draw while SetVertexShaderInput is active; now only the four
  fields it reads.
Smoke OK; a Hong Kong race snap draws rails, posts and buildings. Windows to measure.

### 2026-10-20 - race_60fps slowdown: reuse helped uploads, not time; per step timers

Harry's second log at the spot: uploads 41 -> 21-23 MB a frame, reuse 77% of vertex constants, 37% of draw
constants, 88% of tables; but host time unchanged (draw ~16.7 ms at 5500-6000 draws: assemble 2.8, bind 4.0, ~10
unaccounted). Vertex data (about 20 MB a frame) is copied per draw; caching it on the GPU would need knowing when the
title rewrites a buffer (it is marked dirty only on Lock), so not done blind. sdk: the draw path skips setting the
pipeline, topology, viewport, scissor, blend factor and stencil reference when they equal the last draw's (every
other setter forgets them), and the first perf line times each step of a draw (shaders, pso, consts, tables, setup,
geometry). wincheck OK, smoke OK. Next: his log with the step times.

### 2026-10-20 - race_60fps slowdown: the render thread's per draw cost

Harry's perf lines (Hong Kong arcade race 1, races at 60, draw distance 200, scale 100, MSAA off): at the slow spot
5000-6000 draws a frame, host (render thread) 17-19 ms a frame (draw 16-18: assemble 3.0, bind 4.0, the rest ~10),
title thread recording 4 ms and waiting 14-17 ms for it; 41 MB uploaded a frame (each draw copied all 192 vertex
constants and a 2.1 KB constant block). Before the spot: 1850 draws, host 8 ms. So the render thread's per draw
cost (~3 us) caps it near 5500 draws at 60. sdk: a draw reuses the last vertex constant and draw constant uploads
when their bytes match (same ring generation), a descriptor table already made for the same four views, and sets
root arguments only when they change; the third perf line counts the reuses. wincheck OK, smoke OK.
Next: Harry's perf lines at the spot again.

### 2026-10-20 - race_60fps slowdown in Hong Kong (Arcade race 1, after turn 3)

Harry: drops to about 40 fps there with race_60fps on, fine without; MSAA, render scale and aspect make no
difference (so not GPU fill). His frame logs (F4 before and after turn 3): 3395 draws a frame before, 5703 after (world
geometry B0101B41 2367 -> 3906), at 60 a second 340k draws: CPU bound. His settings had draw distance 200%, which
likely adds much of it. XBE_PERF's lines were info level and dropped from release logs: now report lines (sdk).
Next: his perf lines at the spot (draw distance 100 and 200) to see whether the title thread or the draw recording
holds it up.

### 2026-10-20 - ultrawide

Aspect setting 3, "Fill the screen" (aspect = 'screen'): app::FrameAspect() is the screen's shape (at least 16:9).
- PGR2 (src/game/hooks.cpp): the widescreen 3D views (race cameras 0x1857F0; 0x88480, 0x16E960, 0x184530) take
  their aspect from 0x2790F8 (16:9) when 0x48614C is set; it is set to the frame's shape each frame. Headless at
  2.39: the car 0.76 as wide in the 640x480 frame, as (16/9)/2.39 predicts.
- sdk d3d12: the frame shown at that shape; screen shaped targets (the front buffer's height, wider than tall) get
  XStretch more pixels across (640x480 at 2.39 and scale 3: 3440x1440), so viewport, scissor, clear rects, copies
  (direct only at equal scales), slopes and point sizes take separate x and y scales; a shape change remakes the
  targets as a scale change does. 2D (pretransformed, no depth test, not spanning the frame) is squeezed by
  (16/9)/shape into the centred 16:9 part (DrawConstants::hud, HudSqueeze); light glows and full screen passes stay.
- Harness: FRAME_ASPECT_X100 forces a shape; the CPU renderer squeezes 2D the same way. Previews (stretched snaps):
  a Hong Kong race with a round speedometer and a centred HUD, the title screen centred with its line full width.
wincheck OK, smoke OK. Windows to check.

### 2026-10-20 - car shadow nudge off: it caused the sunlit patches

Harry's A/B at the Florence spot: XBE_DRAW_SKIP=B0101931 removes the car's shadow (so the patches came from that
pass), PGR2_NO_FILTER=1 shows the shadow right with no patches. The 4096-unit nudge was measured with a Z buffer; under
W-buffering it is about 0.24 m of w, enough to win against the car's lower body. The draw filter is now off by default
(PGR2_SHADOW_NEARER=1 turns it on). To watch: the under-car shadow flicker it was made for (likely gone with
W-buffering). The D16 W-depth fix of the previous entry stays (correct on its own).

### 2026-10-20 - sunlit shadow patches on the car (D3D12 W-buffer on D16); render scale with MSAA

Harry: patches of shadow on the player's car in sunlit daytime races, MSAA or not; and with MSAA on the render scale
cannot be changed (the game freezes).
- The CPU renderer draws the Florence grid car clean with and without the car shadow filter (PGR2_NO_FILTER), so
  neither the filter nor shared code. Daytime only points at the sun shadow map: a 1024x1024 LIN_D16 target the car
  draws with ZENABLE 2 (W-buffered) and polygon offset 128, which the car body's shader compares against. D3D12 wrote
  W depth as floor(w) / 2^24 whatever the format (D16 values 256 times too small) and added the offset converted to
  24 bit units (256 times too big for D16). sdk: both in the guest format's own steps (1 / (zscale + 1), offset x
  zscale / 2^24-1). The CPU renderer already kept depth in the format's units.
- Render scale: a new value now applies once it has held for half a second; dragging the slider remade every
  target, and with MSAA every twin, each frame.
wincheck OK, smoke OK. Windows to check.

### 2026-10-20 - MSAA (Windows to test)

sdk d3d12: antialiasing 2/3/4 is MSAA 2x/4x/8x. Colour targets at least 320x240 (the scene; not reflections, the
mini map or shadow maps) and the depth targets drawn with them get a multisampled twin (EnsureMs, checked against the
device's sample support). Draws go to the twins (pipelines keyed by sample count); res stays what everything else
reads: Settle resolves a twin into it before sampling, copies, read-backs, captures and presenting (ResolveSubresource
for colour, a pass loading sample 0 for depth), Refresh fills a twin from res after a CPU upload, a copy or a draw
without the twin, Clear clears both. Visibility counts divide by the samples. Changing the level or the render scale
settles and drops the twins. Off by default. wincheck OK, the depth resolve shader compiles with DXC, smoke OK; not
run on a GPU.

### 2026-10-20 - achievements: garage, speed and a win (59 live)

Harry's save owns exactly Cars.Ini's 29 ShowroomFree cars: the collection tiers became 40/60/80/102 and Token Gesture
any of the 68 token cars. Speed traced from the speedometer (0xE5CF0): |float 0x298D50 + car x 0x6990| m/s
(0x39B0D0 is the odometer, 0x29DAB0 the engine for the rev counter); checked at 73 mph against the HUD. The attract
demo drives car 0 too: player racing is 0x38384C = 0 and race type 0x383814 > 0 (dumps of the demo and a race).
Added Token Gesture, Collector, Curator, Museum Piece, Full House, Ton Up, Flat Out, First Past the Post. Headless:
a plain race and the demo unlock nothing; writing 50 m/s then a first-place finish mid-race unlocked Ton Up and First
Past the Post, not Flat Out. Smoke OK.

### 2026-10-20 - mini map lost when the render scale changes

Harry: changing the render scale makes the race's mini map transparent. The harness's CAP lists show the map drawn
once, at the race's start, into the 128x128 target 018EB000 (1864 translucent quads), then sampled by a HUD quad
(FVF 0x20144, alpha kill) every frame. D3D12's ApplySettings applied a new scale at once by dropping every target, so
a target drawn once came back empty. sdk: RescaleTargets keeps each colour target's picture, blitted (with alpha)
into a new resource at the new scale on the same view slot; depth targets start again; with a renderer extension
the old behaviour stays. The settings window now says render scale applies at once (it always did). wincheck OK,
smoke OK. Windows to check.

### 2026-10-20 - draw distance option (experimental)

Harry: street lights fixed, the new options work, the night building flicker is gone. Draw distance traced:
Frontend\Cities.Ini's DrawDistance (a UTF-16 key at 0x28099C, read into the city table: 0x68 bytes a city from
0x30D670, +0x48; every one of the 17 is 3000). Race setup 0x1808C0 copies the city's into 0x49DFDC (2000 in one
mode), and the race camera 0x1859A0 makes it its far plane, times 1, 0.75 or 0.25 by view; other cameras 0x1857F0
read the table (500, 0x291A08, for scratch ones). draw_distance_percent (25-400, from the next race; PGR2_DRAW
headless) scales both. Hong Kong (race.txt, same moment, HUD hidden): 25% cuts the street's far end; 400% adds
nothing over 100% (the pixel difference is edges from a sub-pixel position change): the city's own geometry ends
before 3000 and the skyline is painted on the sky. Kept as an experimental option. Smoke OK.
Next: whether objects also have their own cull or detail distances (more buildings, trees, traffic farther out).

### 2026-10-20 - achievements: race state and medals mapped, 47 live

- Race state from the HUD code (0xDB460, 0xE0840), checked against the HUD in a headless race: car records of 0x2498
  bytes (lap int16 at 0x39B334, position at 0x39B33C, both from 0), player 1's car at 0x49E258, laps 0x383830, cars
  0x383818, finished when lap >= laps.
- Medals from the Single Player screen's medal rows (0x627B5 -> 0xA6790 -> 0xA66E0): a dword per race from
  0x35DD88 (stride 0x1C), 1 Steel to 5 Platinum; the level and group tables give each class's and Arcade type's
  consecutive races (ACHIEVEMENTS.md).
- src/game/achievement_set.cpp: the Kudos World Series (5), class (28) and Arcade (7) achievements added to the ranks
  (47 in all). Headless: Steel written into races 1-7 mid-race unlocked Pocket Rocket alone. wincheck OK, smoke OK.
Then Geometry Wars (score 0x45A308, hi-score 0x45A314, from its text at 0x145990): 4 more, 51 live.
Next: Harry's saves to confirm medal values and the player index; garage (tokens spent), single-race feats.

### 2026-10-20 - CPU renderer: the black band near the camera fixed

The reference renderer left the road nearest the camera black (about the bottom third in a Hong Kong race, larger
with a wider field of view). A probe at 100,440 showed no road draw reaching the pixel; a new drawlog count
(`nonfinite`) found 141-154 draws a frame losing triangles: those crossing the near plane get a clipped corner whose
w, interpolated in float between -4139 and 32817, rounds to 0, so x / w is infinite. sdk: the corner keeps at least
the near plane's w, and triangle setup and edge functions run in double (corners near the plane land around 1e25).
Now 0 such draws and the road is whole to the camera. D3D12 clips on the GPU and never had this. Smoke OK.

### 2026-10-20 - sound effects: measured, not built

A race (Hong Kong, race.txt) traced: PGR2 sets the I3DL2 listener every frame (room 0 mB, room HF 0, decay 2.1 s, HF
ratio 1.0, reflections 0 mB after one call at +1000, reverb 0 mB after one at +2000, delays 0.02 / 0.012 s), never
calls SetI3DL2Source, and routes every voice to speaker bins 0-5 only (no FX sends, so nothing reaches the custom
effects image 6WayDistortion.bin's 15 effects). Filters: bypass on streams, mode 3 (multi) on some 3D buffers with
0x8000 coefficients. Whether the console's custom image runs an I3DL2 reverb at all is unknown, so a reverb here
could take PGR2 further from the console. Not built; wanted: a console recording of a street and a tunnel.

### 2026-10-20 - achievements: memory mapped in part, runtime built

- Tools: Ghidra helper scripts committed (scripts/ghidra, scripts/ghidra.sh); harness `memdump` file writes guest
  memory (sdk).
- Mapped (ACHIEVEMENTS.md): the live profile is static at 0x3665AC (Profile.Sav matches it but for the signature and
  runtime-filled records); Kudos Tokens 0x366EBC; Total Kudos the sum of 8 dwords at 0x35D090 (stride 16, the
  object 0x35BA78, 0xA66C0); cars owned by a bit per player at 0x35BAA4 + car x 0x1C (0xA63C0). Medals not yet: a
  fresh profile has none to find, and the status page reading them was not found yet.
- sdk core/achievements.cpp: RetroAchievements condition syntax (subset), checked each frame at Swap, armed only
  after being unmet once, unlocks in achievements.toml, pop-up and settings tab (Windows). Headless: the test
  achievement (PGR2_ACH_TEST=1, present interval at race start) unlocked at the race's start, not before; the rank
  conditions parse. wincheck OK, smoke OK.
Next: medals and race state (a saved profile with progress from Harry), then the rest of the set.

### 2026-10-20 - PC Settings in PGR2's own Options menu

src/game/settings_entry.cpp: Screen Center becomes PC Settings. Each frame the string table entries 965 (label), 1406
(help) and 1044 (page title) point at our UTF-16 texts (mem::AllocSystem; put back if the game reloads its strings).
The page builder 0xA2E60 builds its page as before, then opens the settings window; once the window closes and 0.7 s
have passed (a B pressed while the page slides in is lost: tried first, the page stayed), GameInfo::pad holds B on
port 0 for 0.2 s and the menu is back on General Options. Headless (no window there: it reports itself closed at
once): label, help and title read PC Settings, choosing it returns to General Options, which answers the D-pad.
wincheck OK, smoke OK. Next: Harry checks it with the real window.

### 2026-10-20 - scope: a PC Settings entry in PGR2's own Options menu

Traced headless (an experiment, not committed):
- Options > General Options is built by 0xA4100: each item is a button with a page builder (0x58970: x, y, ...,
  builder, type 2), a label (0x89200) and a help line (0x891E0), both pointers from the string table at 0x28A870
  (UTF-16, StringList.ini ids). Items: Game Options, Controller Options, Screen Center, Screen Brightness, ...
- Screen Center: label id 965 (pointer 0x28B784), help 1406 (0x28BE68), page title 1044 (0x28B8C0 by the same
  table), builder 0xA2E60 (no arguments, returns 1). Its page has arrows, Continue and Back; B returns.
- A builder that builds nothing leaves an empty page that B cannot leave (soft lock): the page must be built.
Plan: relabel Screen Center as "PC Settings" (pointers to our own UTF-16 strings), let 0xA2E60 build its page,
open the settings window over it, and on closing press B for the player (GameInfo::pad) to return. About half a day
with headless checks; Windows check for the window itself. A native page drawn with PGR2's own widgets: several
days (widget API, value selectors), not recommended.

### 2026-10-20 - PC options from the SCDA port's list; achievements draft

Harry asked for the graphics and settings options of TGP482's Splinter Cell Double Agent port (same SDK), the
settings window reachable in game, and an achievement set for RetroAchievements.
- Achievements: ACHIEVEMENTS.md, 64 achievements (780 points) built from the game's own data (Frontend\*.Ini: 14
  Kudos World Series classes, 75 series, 301 races, 5 medal levels, 60 Kudos ranks, 3 Arcade types x 5 stages,
  Geometry Wars), written as RA memory conditions to be mapped (profile in RAM, race state, context flags).
- SCDA's options are game code in its own repository, not in the SDK. Taken over, written here (sdk, generic): a
  monitor choice, FXAA (final blit, psfxaa; compiles with DXC), a frames-a-second counter, pause on focus loss
  (Pace waits, the XAudio2 thread stops pulling the mixer, so the title's sample clock stops too), option labels and
  help lines, controller navigation of the window through SDL (ImGui's XInput polling off) and Back + Start to open
  it. Not taken: shader model 3, shadow filter, AO (SCDA's engine); MSAA, SMAA, HDR output and shadow map
  resolution are candidates for later.
- PGR2 (src/game): Frontend\Frontend.ini and camera_settings.ini are developer switches the retail game never
  reads; their globals are live. skip_intro: the boot sequence 0x13DB90 plays Intro1, Intro2, the language movie
  and Intro3 through the movie player 0x13C810 (stdcall path, flag), which now reports those four played at once
  (IntroMovies, 0x291AB6, is dead). First boot reaches the title at 45 s (the cache copy waits stay), a normal boot
  in 14 s. hide_hud: HideOverlays (0x291A24, read by the HUD code 0xDA000-0xE8000) each frame; a race without HUD
  checked. fov_percent: the four race camera fields of view (0.975 rad at 0x49DCF0, 0x49DD10, 0x49DD28, 0x49DD3C),
  scaled each frame; 140% checked (wider view; the CPU renderer's black band near the camera grows with it, also
  there at 100%). PGR2_SKIP_INTRO, PGR2_HIDE_HUD and PGR2_FOV set them headless.
- An entry in PGR2's own Options menu would need its frontend menu code; Back + Start does the job for now.
- wincheck OK on every changed Windows file; smoke OK.
Next: Harry's Windows check of the options and the street lights; then the night building flicker.

### 2026-10-20 - documentation pass; PGR1 assessment

Harry asked for the docs to cover the last days' findings and for a view on Project Gotham Racing 1.
- FINDINGS.md (new): everything established so far by topic, each marked console (generic, SDK) or PGR2.
- PGR1.md (new): the SDK, PC features, harness and scripts carry over as they are. The main new work is PGR1's
  older XDK: a new xdk/<build>, its layout, and, the biggest risk, render state numbering that may differ from
  5659/5849. PGR2's addresses do not carry over; the methods that found them do. A first-session plan is included.
- README.md: features and status. WINDOWS.md: system link, game switches, the current test list. sdk README and
  harness README: the runtime features and switches added in this work.

### 2026-10-20 - street light glows through buildings: W-buffer scale of pretransformed w

Harry: under-car flicker much better, car selection fixed, F1 works; new: night street lights show through buildings.
The glows are tested for visibility: 0x114FA0 / 0x114D20 draw a small XYZRHW quad per light between Begin and
EndVisibilityTest (0x1C42F0), with rhw = 1 / (1/rhw - 0.1) and z = 1, so the console takes their depth from w.
The XDK's SetTransform (0x1C34A0) keeps 1 / the projection's far w (device +0x940); W-buffered, 0x1C0FC0 folds
ZScale / far w into the fixed function matrix and 0x1C0300 into the pass-through program's c0.w. SetTransform is HLE
here, so the probes and the glows had w ~6 against the buildings' ~200000 (vertex programs carry the scale in their
own matrices): always in front. sdk: State::inv_wfar from SetTransform (PGR2's far w 999.934); both renderers scale
fixed function and pretransformed w by zscale * inv_wfar. CPU renderer: hidden probes now fail the depth test
(zfail 196 of a 14x14 quad), before none did. Visibility tests are noted in the frame log. Smoke OK.

### 2026-10-20 - car selection: the wheel through the body was a depth buffer bigger than the target

Harry: the CPU renderer, like Windows, shows the MINI's front right wheel through the body. The drawlog showed the
showroom car rendered into a 500x200 texture (02DB7000, pasted onto the screen by a 2D quad) with the 640x480 depth
buffer 03B40000 bound; both renderers dropped depth when the sizes differ, so the car's 71 draws ran without a depth
test. The console uses the top left of the bigger buffer. sdk 0f1b57e: the CPU renderer keeps a depth buffer at least
as big as the target; D3D12 binds a depth target of the colour target's size for that surface (Clear too). The
CPU snap of the car selection is solid. Smoke OK. Next: Harry to confirm on Windows; night under-car and building
flicker.

### 2026-10-20 - overnight checks

- 20 minute soak with everything above: 9 races, no traps, frames to the end, RSS 102 -> 105 MB.
- Code review of the settings window and input: the keyboard's controller 1 now stays plugged in while keyboard
  play is on (alt-tabbing away would have unplugged it, and the game pauses on a removed controller).

### 2026-10-20 - W-buffer depth: perspective correct w

With w interpolated linearly on the screen (as xemu does) the CPU renderer drew long triangles that reach the camera
as streaks in front of everything (1 frame in 8 runs); the pixel's own w (1 / interpolated 1/w; in D3D12 a
perspective interpolated TEXCOORD6) has no streaks and keeps the car selection whole. The headless one-frame pop
count is too noisy to rank depth modes (the CPU renderer also leaves random spike patterns in single snaps).

### 2026-10-20 - car selection's missing panels: the Z buffer; W-buffering on by default

The CPU renderer shows the car selection MINI whole with W-buffering and broken with z / w (panels missing, the
background through the body), matching Harry's Windows report: the showroom's depth range leaves a Z buffer no
precision at the car. sdk: the D3D12 W-buffer is now on by default (XBE_WBUFFER=0 turns it off). Shaders of the
menus, car selection and a race compile with DXC (71). Smoke OK.

### 2026-10-20 - System link works: XNetGetConnectStatus

Fourth attempt, with new tools (XNET_TRACE, gdb watchpoints with the joiner started under gdb, guest stack logs).
Chain: the joiner showed "lost connection" (FUN_00099780 from FUN_00094FF0) because FUN_00160560 found no connected
player; the host's entry was added at the join and removed by FUN_001654D0 because its +0x74 "leaving" flag was set
by FUN_00160C70 when FUN_0025A4B1(the host's address) returned 3. FUN_0025A4B1 is XNetGetConnectStatus (XTLID
0x40032): the library's version answers XNET_CONNECT_STATUS_LOST when its network object is null.
- sdk: XNetGetConnectStatus returns CONNECTED; XNetUnregisterInAddr (0x40030) hosted; both signed by the round trip
  (game.toml +2, rescan stable). XNET_TRACE=1 logs every network call.
- Two instances: lobby with both players, the host starts, both race (positions 1/2, 2/2), VDP keepalives on port
  1000 throughout. scripts/linktest.sh (two instances, link_host.txt / link_join.txt) checks it: LINKTEST OK.
- src/game/hooks.cpp: XNET_TRACE also logs the link session teardown (0x165AF0) with the guest stack and player
  removals (0x1654D0).
Next (Windows): two PCs on a LAN, or two instances with --instance 1 / 2.

### 2026-10-19 - D3D12 W-buffer (opt-in), render target reload logging

- sdk 9f82dd1: XBE_WBUFFER=1: draws with ZENABLE 2 (D3DZB_USEW, nearly all of PGR2's) write SV_Depth = w
  interpolated linearly on the screen (noperspective TEXCOORD6 from the vertex shader) plus the polygon offset in its
  units and slope; the rasterizer bias is zeroed for them. Off by default until tried. Headless: AUDIT with
  XBE_WBUFFER=1 makes the same keys; all 80 shaders of a race (40 W-buffered) compile with DXC.
- Under the car at night the road (B0101BB1, B0101D01) samples a 256x256 light pool target in stage 3, redrawn each
  frame. A target whose guest memory looks CPU-written is reloaded from memory over what the GPU drew; such reloads
  are now logged in release builds (three per target) and XBE_NO_TARGET_UPLOAD=1 skips them for sampled targets.
Next (Windows): XBE_WBUFFER=1, XBE_NO_TARGET_UPLOAD=1, and the log's reload lines during a night race.

### 2026-10-19 - PC settings window (F1), keyboard controls, remapping; under-car A/B negative; car select

- sdk 1274a46: F1 settings window (ImGui): display mode, resolution (applied at once), vsync, aspect ratio (auto,
  4:3, 16:9: Widescreen() honours it; next start), render scale (next start), anisotropic filtering, frame rate cap,
  the game's options (race_60fps), and controls: two keys per console input (keyboard = controller 1 while the window
  has focus) and a physical-to-console map for controllers. Saved to pgr2.toml ([keys], [gamepad] by name, only
  what differs). Neutral input to the game while it is open. Not run yet: Windows only (wincheck passes; it now has
  SDL's headers, so input.cpp is checked too). Headless: PGR2's menus take the left stick, so arrows steer and
  navigate.
- Harry: XBE_DRAW_SKIP=B0101A61 and XBE_DRAW_TEST=B0101A61:depth do not stop the under-car flicker: not that pass.
- Car selection with missing panels (Harry): the CPU renderer draws the car complete; the audit finds no raw vs
  converted vertex difference on that screen; needs a Windows capture.

### 2026-10-19 - under-car flicker at night; PGR2 uses W-buffering

Harry's night clips (.local/win): the dark patch under the car is missing in single frames every 4-5 game frames
while moving. His 4 frame logs: no stage blips at all (so the flame leak was not the visible flicker). At night
there is no sun shadow pass (B0101931 absent); the patch is vs B0101A61 (n110/n59 pairs and n37 under the car,
blend src ONE dst CONSTANT_COLOR, depth test, no write, t0 16x16, t3 a 256x256 target), drawn every frame on
Windows with identical inputs.
- PGR2 renders with ZENABLE 2 (D3DZB_USEW, W-buffering) on nearly every draw; the runtime treats it as a Z buffer.
  xemu's rule (psh.c, Z_PERSPECTIVE): depth = vertex w interpolated linearly in screen space, plus the polygon
  offset units, plus factor x slope, clamped to the clip range (SetDepthClipPlanes, which the runtime ignores),
  stored as floor(value) in 24 bit units.
- sdk: the CPU reference renderer implements it (REF_NO_WBUFFER=1 for the old way). Day and night frames look
  right. But measured without the shadow patch (PGR2_NO_FILTER=1), the car shadow mesh still fails against the road
  by up to 4k-16k units in W mode as in Z mode: W-buffering is correct but not the fix for these ground passes.
  Not yet in D3D12 (needs SV_Depth from a noperspective w).
- Headless the under-car decal is steady frame to frame in both modes.
Next: Harry's A/B: XBE_DRAW_SKIP=B0101A61 and XBE_DRAW_TEST=B0101A61:depth.

### 2026-10-19 - flame leak may not be the visible flicker

Harry: flicker also without gear changes or visible flames; night windows are dim on the console; flicker under
the car throughout. All screen blips in his logs follow the flame code (0x216FD), but every vs B0101B21 draw in his
captures (and headless) has a pixel shader bound, which overrides the stage 0 combiner: the mode 5 leak only shows
if those draws run without one. The frame log now records the pixel shader per draw (sdk).
Next: Harry's log with pixel shaders; a clip of the under-car flicker at night.

### 2026-10-19 - night building flicker: caught; exhaust backfire flames leave combiner mode 5

Harry's repeated frame logs (PGR2_NIGHT, 5 x 30 frames, flickering throughout): framelog_2 blips every 3-4 frames
(5, 9, 12, 15, 18), framelog_3 at 10, 11, 16. In each blip frame the combiner notes show mode 5 (SELECTARG1(texture),
full bright) set from 0x216FD right before the flickering draws (vs B0101B21, t0 827D1400), which then draw with it.
- 0x216FD is in FUN_00021620, called by FUN_00021CD0 for a car when its byte +0x1508 is set; the positions it uses
  (+0x1484, +0x1490) are tagged 'EXHL'/'EXHR' (FUN_0001CC90): exhaust backfire flames. It draws a quad with
  Begin/End in mode 5 and leaves mode 5 set; the next draws inherit it.
- Headless: the flame pass (FUN_000314E0) is skipped in camera mode 12 unless 0x291A27 is -1 (PGR2_FLARES=1 forces
  it); with it, all cars' +0x1508 stay 0 (gdb watchpoint: only the init clear): the scripts hold the throttle on
  automatic, no backfire. Harry's driving backfires.
- src/game/hooks.cpp: PGR2_FLARE_LOG=1 logs the race view camera mode, the flame pass and gate inputs; flames noted
  in the frame log; PGR2_FLARES=1 experiment.
Open: why the console does not show it (same game code). Questions for Harry: does the flicker follow gear changes
(flames)? On the console at night, are those windows bright or dim?

### 2026-10-19 - night frame log with combiner notes: no blip caught

Harry's log (PGR2_NIGHT=1, Edinburgh, 90 frames, 5681 combiner notes): no on-screen draw changed stage states for
one frame; blips only in an off-screen target (034E8000, reflections). His two earlier logs caught blips (frames
3/29, 11-14). Recording slows the game (90 frames in 18 s), which may hide a timing dependent fault.
- sdk: F4 records again each press, into framelog.txt, framelog_2.txt, ...
Next: several recordings in one session at the building.

### 2026-10-19 - night flicker: not reproduced headless; combiner calls noted in the frame log

Harry: on the original Xbox lit windows never flicker (daytime clip in .local/win for reference).
- src/game/hooks.cpp: PGR2_NIGHT=1 forces every race to night (0x383188 after FUN_000F14E0) so night is
  reproducible headless; night Florence and Edinburgh render.
- Headless night Edinburgh frame logs (90 frames, plain and XBE_VISIBLE_ALL=1): no one-frame stage blips. Harry's
  Windows log had them (frames 11-14).
- sdk: d3d::FrameLogNote; the game hook on FUN_00105ED0 (stage 0 combiner modes, cache 0x3F29A4) notes each call,
  the cache, the caller and the resulting COLOROP/ARG1 in the frame log. Headless: ~47 calls a frame; mode 5
  (full bright) once a frame from 0x8C025.
Next: Harry's frame log at the flickering building with the notes, to see which caller sets the building's mode
in a blip frame.

### 2026-10-19 - night and rain are normal in Instant Action; the flicker is night lighting

Harry: night is possible in Instant Action on the original Xbox too. His log: a day race and a night race with the
same inputs to FUN_000F14E0 (slot 3, selection 0): a random roll, as on the console. The time of day search was a
detour; the earlier "night where the console shows day" comparisons were different rolls.
- src/game/hooks.cpp keeps "pgr2: area loads with time of day T, weather W" (0x116C20); the race-start, setup,
  0x116990, 0x59EC0 and conditions diagnostics are removed (the conditions result fields were never read right).
Open: night lighting. The Edinburgh building blip (stage 0 MODULATE(diffuse, texture) to SELECTARG1(texture) for a
frame, PGR2's combiner mode 1 vs 5 via FUN_00105ED0) is the game's own per frame choice; to compare with console
night footage of the same city.

### 2026-10-19 - who sets night: FUN_000F14E0 (gdb watchpoint)

Harry's log: Sydney loaded with time of day 1 (night), Hong Kong with weather 2 (rain); the race-start line said 0
both times: set in between. Under gdb (the harness started inside gdb: this VM refuses ptrace attach; handle all
nostop, hardware watchpoints on 0x100383188/0x100383184) the writes come from FUN_000F14E0, called by race setup
(FUN_000F4910, FUN_000F4B00). It picks the conditions from per-city tables (0x33BECC, 0x33BEE4, default 0x33BEE8,
0x68 bytes a city) by the game mode's flags (0x30CEFC.., 0x40 a mode) and an index 0x3667D4 = 0x34EB20 + 1 (a menu
selection 0 to 4, likely difficulty; 0x366E58 keeps the last). It also calls rand() first.
- src/game/hooks.cpp logs "pgr2: conditions: mode M city C slot S (selection, kept) -> ..." per race (the two result
  fields are not yet read right: headless says 3/0 where the area loads 0/0 or 0/2). Headless: slot 3, selection 0.
Next: Harry's log of a night race to compare the inputs.

### 2026-10-19 - the night cone challenge: the game loaded the night lighting set

Harry's capture 191837 (Florence cone challenge, night; the console shows it by day): the sky texture itself
(2048x512, vs B0101BE1) is a night sky, so the game loaded the night set: not the renderer. Cities have three sets
(Game\Areas\<city>.pak_day, pak_overcast, pak_night); FUN_00116990 and FUN_00116C20 (inline) choose "night" when
0x383188 is 1, else "overcast" when 0x383184 is 1 or 2, else "day". FUN_001808C0 (race init) copies both into the
race and picks sky and fog colours (night 0xFF101020). FUN_00059EC0 only resets them (garage).
The race-start log line comes too early: headless the values change before the area loads (weather 0 at race start,
2 at load). src/game/hooks.cpp now logs "pgr2: area loads with time of day N, weather W" (0x116C20) and writes to
0x383188 by 0x59EC0. Headless Instant Action: day, or overcast (weather 2).
Next: Harry's log of a night race with the area load line; then who sets 0x383188 to 1.

### 2026-10-19 - night races that are daytime on the console

Harry: every event we show at night (Edinburgh, Moscow) is daytime on the original Xbox (screenshot: Edinburgh, F40,
daylight). Much of the remaining flicker (lit windows, lamp glows, the building) is night-only lighting.
Traced: the race's time of day is 0x383188 (1 night; weather 0x383184), copied from the race request (+0x2D54 in the
setup, FUN_0015E280 / FUN_001648F0; the request's own +0xA24 is cycled 0/1 by a race-setup menu option at
0x976A0-0x97720 and 0x92EC0). Data: data\audio\<city>Night.ini picked when it is 1 (0x12B76F); Florence has no
night data. Not the clock: KeQuerySystemTime feeds date text and weekly counters only (FUN_00132780, FUN_00083A90);
the runtime's clock is right (UTC, time zone 0). Headless (fresh disk): attract and Instant Action start with time
of day 0. src/game/hooks.cpp now logs "pgr2: race starts: time of day N" at each race start.
Next: Harry's log; suspect a Day/Night option kept in his saved profile (a fresh disk would show day).

### 2026-10-19 - Edinburgh building flicker: the game picks a fullbright combiner for single frames

Third frame log (stage tables written out). One-frame blips in stage 0 for a block of draws, here the building's
draws (vs B0101B21, texture 827D1400) in frames 11 and 13: COLOROP and ALPHAOP 4 -> 2, COLORARG1 and ALPHAARG1 0 ->
2: MODULATE(diffuse, texture) becomes SELECTARG1(texture): unlit, full bright at night.
Traced: PGR2 sets stage 0 through its own mode switch FUN_00105ED0(mode) (cache 0x3F29A4, writes 0x1D0570.. and
dirty 0x800); mode 1 is MODULATE(diffuse, texture), mode 5 SELECTARG1(texture). FUN_0016E960/0016F050 write
stage 0 directly without updating that cache. The library applies stage 0's combiner on dirty 0x4000/0x800
(FUN_001C78E0: 0x100, 0x800, 0x4000, 0xF stage units, 0x2000 fog, 0x400, 0xFF1000 lighting, 0x200; it clears all
but 0xC0000070); the runtime copies the deferred tables at every draw instead. In the blip frames the draws before
the building are the same as in normal frames: the game itself chose mode 5 for that draw, at irregular intervals.
Open: a deliberate effect (a flickering sign or lamp, also on the console) or a decision fed by something emulated
differently. Asked Harry to compare that spot with console footage.

### 2026-10-19 - Edinburgh building: one-frame texture stage glitch found

Second frame log (split hashes). Vertex bytes, textures and render states of every static draw: identical in all
60 frames. Pixel constants change smoothly (lamps passing: c0 ramps up and down), no alternation. The texture stage
states of a block of draws late in the frame (vs B0101A21, A61, A71 and B21 pieces, about 50) are different in
frames 3 and 29 only, then back: once or twice a second a stage setting differs for part of the frame. No draw
exists only in those frames, so a state change, not a stray draw, carries it.
- sdk: the frame log writes each stage table the first time it appears (tssdef); scripts/framelog.py --tss A B
  names the stage states that differ.
Next: Harry's third log, to see which stage setting and value.

### 2026-10-19 - frame log of the Edinburgh building flicker (night)

Harry's 60 frame log (.local/win/framelog.txt; the building on the right flickers, only while moving). Every
static draw on screen read identical vertex bytes and texture contents in all 60 frames: the data is right. What
changed every frame for the night world draws (vs B0101B21, 538 a frame) was the state hash: within a frame all
538 share one of 9 values, and the set changes every frame: a frame-wide value (pixel constants or deferred render
states such as fog), not per object.
- sdk: the frame log now keeps stage states and render states apart, writes the 16 pixel constants as values and
  hashes the vertex constants per block of 16 registers; framelog.py reports each. Headless: only the car paint's
  light (pixel c0) and the camera blocks change. Logging 60 frames took Harry 11.5 s (slower than intended).
Next: Harry's second log at the same building.

### 2026-10-19 - flicker: A/B switches all unchanged; frame log at full speed

Harry: XBE_RENDER_THREAD=0, XBE_VISIBLE_ALL=1, XBE_RAW_VERTICES=0, XBE_STATE_WALK=0: no change, flicker on every
example. So not threading, visibility tests or the raw vertex path. The capture "kerb flip" in 141150 was the car
moving over white paint (65 mph is a metre a game frame); the night clip shows signs and rails changing from one
game frame to the next. Captures never caught a flicker frame.
- sdk: XBE_FRAMELOG=N, F4 (or a file named framelog) logs N frames of draws at full speed with hashes of the
  vertex bytes, indices, texture contents and states each reads. scripts/framelog.py groups draws by identity and
  shows which input changes and whether it returns to earlier values (A B A B: double buffered data read wrong).
  Headless baseline (KWS race, 30 frames): static scenery identical every frame, only the car body's states change.
Next: Harry's frame logs at the flickering spots (Moscow, Edinburgh).

### 2026-10-19 - flicker round 3: twelve 6-frame captures (Moscow, Edinburgh), nothing caught

Harry: fences and missing objects back; much less flicker; still: kerbs (red and white), signs, buildings and
lights flicker, best seen at full speed. 12 runs of 6 captured frames (.local/win/1409xx-1411xx) plus a night clip.
- Draw-list diff of consecutive frames (main screen, back buffers as one): only dynamic draws (cars, particles,
  shadow quads with changing counts) come and go; no static draw changes textures, blend, depth, cull or c0 for one
  frame in any run. In the captures the scenery is drawn the same way every frame; a capture flushes the GPU every
  frame, so a timing dependent fault would not show (none of the captures ever caught the flicker).
- Kerb overlay vs road headless: the overlay fails the road's depth by up to 4096 units (not rounding).
- Deferred fog states the game writes inline are synced each draw (checked). Headless REF black band with RAW=1 was
  a different moment, not the raw path (the CPU renderer never uses raw vertices).
- sdk: XBE_VISIBLE_ALL=1 (every visibility test visible at once). Headless (day) culls little by visibility.
Next: full speed A/B on Windows: XBE_RENDER_THREAD=0, XBE_RAW_VERTICES=0, XBE_VISIBLE_ALL=1, XBE_STATE_WALK=0.

### 2026-10-19 - missing fences, lamp posts and signs: SetVertexShaderInput

Harry's capture 124828 against the console (YouTube): the low railing along the street is missing. Its texture
(32x32 DXT1, dark rails and posts) is drawn as quads with the building shader, writing no pixels; headless the
same quads decoded positions like -1.5e38: the buffer holds packed shorts, read as float3. PGR2 calls
D3DDevice_SetVertexShaderInput (0x1C0560; SetVertexShaderInputDirect 0x1BFFD0 tail-calls it with a table at
0x1CF704): the library pushes its own vertex array addresses and formats (0x1720, 0x1760) and sets dirty bit 30 so
the draws skip theirs. The SDK did not know it, so those draws used SetStreamSource's streams and the shader's
declaration.
- sdk: both hosted; the attributes come from the shader's (or the given) layout plus each stream input's offset.
  Signatures by the round trip (game.toml +2 lines, rescan stable). Headless: street lamps, posts, a blue sign and
  the chevron barrier now appear at the KWS start (render thread on and off). Smoke OK, wincheck OK.
- Seen while testing, not new: with raw vertices headless sometimes leaves a black band where road near the camera
  should be (also in earlier runs). To look at next.
Next: Harry checks the fences and the car shadow (4096 offset).

### 2026-10-19 - car shadow: depth test kept, 4096 units nearer

Without the depth test the car shadow was steady but showed through the car's rear (Harry's screenshot). Measured
headless with the new REF_ZOWNER (for each pixel the pass failed: which shader wrote the depth that stopped it, and
by how much): road (B0001B11) and kerbs (B0001CC1) at most 4096 units of the 24 bit buffer, the car body (B00019E1)
4096 to 65536. The filter now keeps the test and draws the pass 4096 units nearer (gpu::DrawAdjust::depth_bias): the
road and kerb failures are gone, the car still hides it. Main depth buffer is LIN_D24S8 (0x2E), the shadow map
LIN_D16 (0x30): no float depth involved. Smoke OK.
Next: Harry checks the shadow under the car; the missing fence (capture 124828 against the YouTube frame).

### 2026-10-19 - car shadow flicker fixed on Windows

Harry: car shadow right and steady, cone shadows fine (08118bf). Still open, both older than this work: buildings
flicker, and some barriers do not show.
Next: a clip and a capture where a barrier is missing; bisect the building flicker with XBE_DRAW_SKIP (candidates:
B0101B41 blended with polygon offset -1, building decals).

### 2026-10-19 - car shadow fix did not run on Windows: static initializer

Harry's run of 56c3109: flicker as before, and no "car shadow pass" line in the log: the filter was never set. It
was registered by a static initializer in src/game/draw_filter.cpp, a file nothing else references; it ran in the
harness (it matched with and without the render thread) but not in the Windows exe. Now game_info.cpp's init calls
InstallDrawFilter(), which logs "pgr2: draw filter installed". Smoke OK.
Lesson: game code registers through an explicit call, never a static initializer.

### 2026-10-19 - flicker fixed (pending Windows): car shadow pass without the depth test

Harry's bisection: XBE_DRAW_SKIP=B0101931 (the car shadow projection) made the flicker almost vanish;
XBE_DRAW_TEST=B0101931:depth the same; :alphakill much worse. The pass draws a ground mesh around the car that the
game builds each frame (flat, about 10 x 11 m at road height, reaching behind the camera: negative w), with the
car's shadow map compared in stage 0, polygon offset, no depth writes, multiply blend. Headless, as many of its
pixels failed the depth test as passed, most by far more than any offset; with the test off one frame in three
drew a band across the screen in the CPU renderer (which clips differently from D3D12), not seen on Windows.
- sdk: gpu::g_draw_filter, a hook for a title's code to drop a draw's depth test or the draw (D3D12 and the CPU
  renderer).
- src/game/draw_filter.cpp: draws with a depth texture in stage 0, polygon offset, no depth writes and a multiply
  blend go without the depth test. Matches only that pass (logged once per shader). Smoke OK.
Next: Harry checks the flicker and that the car shadow is right (not drawn over the car or barriers).

### 2026-10-19 - flicker: the polygon offset scale was right; layer bisection switch

Harry: no flicker while stationary; less with XBE_ZBIAS=10; most visible in sunlit areas. Capture 105745 lists
the targets: every one is 3x (main depth 640x480 -> 1920x1440, D24S8 as on the console). The offsets match the
XDK at 3x exactly (ZBIAS n gives units -n, slope -n/4, times 3: -1/-0.75, -9/-6.75, the shadow map's 8 -> 24), so
the slope scale is not lost; the earlier reading was wrong. Sunlit, moving, helped by more offset: the layers on
the road that rely on a polygon offset (multiply passes 00000042 with -9 and B0101C41 with -1, the shadow map
projection B0101931, blended B0101B41 decals with -1) are the suspects.
- sdk: XBE_DRAW_SKIP="h1 h2": draws with those vertex shader handles left out, to find the flickering layer.
Next: Harry's runs skipping one layer at a time.

### 2026-10-19 - flicker: car shadow and road shadows; polygon offset experiment

Harry's clean run: car body right with the render thread on (the earlier break was the leftover XBE_DRAW_TEST),
flicker unchanged. Clip .local/win/flicker-example.mp4 and five 6-frame captures (102016-102051, none caught a
flicker frame). In the clip, at the green corner after the KWS start, the road's shadow pattern and a yellow kerb
wedge swap between states from one game frame to the next, the same spot where headless showed it.
Findings: the 256x256 target 83AA5000 is a light pool (sprite 83A2AB80 is a white blob), stable; the 1024x1024
D16 shadow map holds the car from the sun, identical in every frame; matched road draws keep their textures and
camera constants (only c54, a per piece shade flag, and c71-74, the light pool projection, change between them).
Headless REF_ZEPS (a depth tolerance) did not reduce pops, so it is not z-fighting between road and kerb there.
The shadow layers (car shadow multiply vs B0101931, building shadow decals vs B0101C41) rely on a polygon offset
(units -1, slope -0.75); on Windows the main depth buffer's offset slope printed unscaled (-0.75), which means its
host and guest sizes matched: either it is not upscaled, or the scale is lost. With a 3x render the slope should
be 3x. Added: XBE_ZBIAS=N (scales every polygon offset) and the target list (guest and host sizes) at the top of
each capture's frame.txt, to settle this on Windows. Harness: REF_DRAWLOG=2 logs constant changes, REF_ZEPS.
Next: Harry's run with XBE_ZBIAS=3 and 10, and one capture to read the target sizes.

### 2026-10-19 - Windows build fix: GetEnvironmentStringsA

Harry's build failed in system_info.cpp: the Windows SDK has no GetEnvironmentStringsA under UNICODE (its narrow
function is plain GetEnvironmentStrings), mingw has both, so wincheck passed. sdk: the wide block instead.
scripts/wincheck.sh now defines UNICODE, _UNICODE and _CRT_SECURE_NO_WARNINGS as the Windows build does (it then
reproduces the failure on the old code) and checks every runtime source that includes windows.h by default (13).

### 2026-10-19 - "car broken again" was a leftover XBE_DRAW_TEST

Harry's three 6-frame captures (.local/win/095552_*, 095709_*, 095805_*): in the first two the body draws (vs
B01019E1) ran with zen 0, zwrite 0, cull 0 and per-draw images were saved: XBE_DRAW_TEST and XBE_CAPTURE_DRAWS from
the 2026-10-17 experiments were still set in his environment. The body's shader handle is B01019E1 with the render
thread and B00019E1 without it (memory layout), so XBE_RENDER_THREAD=0 only seemed to fix the car: the experiment
stopped matching. No code fault. The captures caught no flicker event (a few hundred scattered pixels).
- sdk: the log lists every XBE_* and PGR2_* environment variable at startup.
Next: a clean run (no leftover variables) and a new clip of the flicker.

### 2026-10-19 - flicker: Harry's videos analysed; state order; multi-frame capture

Harry's 30 and 60 fps videos (.local/win/30fps.mp4, 60fps.mp4; car body right in both, also at 30). One-frame
pops in almost every frame; in the large ones the car's shadow on the road vanishes for a frame and a dark
translucent rectangle with a hard vertical edge darkens part of the screen (sky and far buildings, right half).
Headless (KWS Florence race, frame pairs and 6-frame runs with the new SNAP_FRAMES): similar one-frame artefacts
with and without the render thread, so not a threading race. The new REF_DRAWLOG lists each draw (pixels, box,
state, textures): the road's lightmap stage samples a 256x256 shadow texture (surface 03AA5000) filled each frame
by a full quad and two sprite quads; a 1024x1024 D16 shadow map is applied by a multiply pass (vs B0001931);
six 256x256 reflection faces are drawn each frame. Textures of matched draws do not swap between frames.
- sdk 72975c8: every state setter reads pending pushed commands first (XBE_STATE_WALK=0 to compare), as the
  constant setters did since the car body fix. Headless pops over 8 six-frame runs: 121,688 pixels with it,
  171,398 without (fewer, not gone). Smoke OK.
- XBE_CAPTURE_FRAMES=N: F3 captures N frames in a row, so a bad frame can be diffed with its neighbours on D3D12.
- XBE_RENDER_THREAD / XBE_RAW_VERTICES environment overrides for Windows A/B.
Next: Harry's 6-frame capture over a flicker; his A/B with XBE_STATE_WALK=0 and XBE_RENDER_THREAD=0.

### 2026-10-18 - checked: does a capture leave state that could whiten walls?

Read the D3D12 capture path: a capture's saves blit and then Flush (Submit + wait, command list reset, Begin).
Begin re-sets heaps and root signature and forgets the bound targets; every draw allocates its own descriptor
table and upload space and sets topology, blend factor and stencil ref, so nothing cached survives the reset.
No state leak found: the white walls Harry saw are probably not a capture artefact. To settle it on Windows:
look at the same spot with no XBE_CAPTURE_DIR set and no capture taken.

### 2026-10-18 - option: races at 60 frames a second (experimental, off)

`race_60fps = true` in pgr2.toml (or PGR2_RACE60=1 headless) runs races at 60. src/game/hooks.cpp overrides the
interval setter 0x177C70 (thiscall, interval 0/1/2; stores 0x80000000 + n in D3D's global and n in 0x4860F1):
asked for 2, it passes 1. The frame step 0xD90F0 then gives dt 1/60 and physics takes one 1/60 step a frame, so
the simulation is the one the console runs at 30, sampled twice as often.
- Evidence (headless): the race presents 60 a second, interval stays 0x80000001; the start countdown ran 19 s in
  22.2 s wall with two CPU snaps (the snaps cost more at 60). A replay recorded at 60 plays back (the result
  screen's background replay moves). Not checked: replay and ghost speed against a 30 fps recording (0x179F0
  compares a ghost sample step with dt), Kudos timing, system link with one side at 60.
- Smoke OK with the option off (the default).
Next: Windows checks (pacing, car body, stripes, race_60fps feel and replays).

### 2026-10-18 - frame pacing by the game's present interval

The runtime now paces each Swap by the presentation interval the game set: 60 / vblanks a second, within fps_cap.
PGR2 asks for one vblank (0x80000001) in the movies and menus and two (0x80000002) in races, so menus run at 60 and
races at 30, as on the console, and the forced fps_cap 30 default is gone (game_info.cpp has no init any more).
- sdk 3889abd: data key D3D_PresentInterval (5659 0x1D093C; the swap helper 0x1C5290 reads it at 0x1C534A),
  signed on an anchor; round trip reproduces game.toml. fps_cap 0 now means "only the interval". The log has
  `d3d: present interval XXXXXXXX` at each change.
- Harness pad scripts count vertical blanks (each presented frame adds the vblanks it asked for), not frames.
  All pad scripts remapped: unchanged before the movies (the first boot presents at most 30 a second there by
  itself, also unpaced), doubled after. The title now needs START twice (attract -> PRESS START -> menu); a second
  START 150 vblanks after the first. smoke.sh, savetest.sh and soak.sh read the vblank count.
- Evidence: smoke OK (menu 11 draws a frame, race 2009); savetest OK; race clock 18.7 s of lap time in 20.1 s wall
  with two snaps (0.93x, the snap cost, as 0.91x before). Not re-run: arcade, kws, timeattack, replay, soak.
- Windows: if pgr2.toml has `fps_cap = 30`, set it to 60 (or delete the line) or the menus stay at 30.
Next: an option for races at 60 (the interval clamped to 1; see the research entry for what to check).

### 2026-10-18 - player car body fixed: pushed constants applied out of order

The missing body (only wheels, driver and plate) reproduced headless with the car standing on the grid (earlier
headless frames had the car moving). The reference renderer's per draw counts showed the body draws' triangles
cover no pixel: off screen. An event trace before the first body draw: the game pushes c14-c25 as raw commands
(SET_TRANSFORM_CONSTANT_LOAD 110 and 118, the world view-projection), then sets the car's own matrices with
SetVertexShaderConstantNotInlineFast(110, 16). The HLE wrote those at once, the pushed packets were read by Walk at
the next draw and overwrote them: every body draw used the world matrix with object space vertices.
Fix (sdk 9688e51): the constant setters and SetVertexShader read pending pushed commands first, so order is as on
the console. The grid frame now shows the TVR Tamora in its dark teal paint, as Harry's console screenshot does,
without PGR2_LIGHT_CLEAR. The wheel shade logic was right; PGR2_LIGHT_CLEAR is no longer needed (kept as an
experiment switch).
Harness: RAW=1, RT_THREAD=1, GEN_OPT=-O2 build like the Windows exe (none of them reproduced it on their own).

### 2026-10-18 - car body on Windows: the body draws write no pixels

Capture 213135 (XBE_CAPTURE_DRAWS=vs:B01019E1, PGR2_LIGHT_CLEAR on): the 16 body draws (962-977, up to 5722
vertices) change no pixel of the target; the tyre draws right after (same vertex and pixel shaders) do. The body
texture's alpha (tex_81629000) looks right, the light constants are right. So on D3D12 the body is dropped by alpha
kill, culling or the depth test (headless it is drawn). XBE_DRAW_TEST=B01019E1:alphakill|cull|depth switches each
off for that shader to find which. The walls were white again in this capture.

### 2026-10-18 - car body: a second, Windows-only cause

With PGR2_LIGHT_CLEAR on Windows (capture 211350): the body's constants are right (c56 1 1 1 1, c54 0.698, paint
c51/c52 set, pc0 0.188) yet the body still does not appear; headless the same switch shows the body in its paint.
Back buffer snapshots: before the car draws (1572) the road, after (1902) wheels, driver and the white shadow quad
under the car, no body. The body draws are 1610-1617 (vs B01019E1, ps B0101D10, t1 the 1024 D16 shadow map,
t3 the environment cube). New: XBE_CAPTURE_DRAWS=a-b saves the colour target after each draw in that range, to see
whether the body draws land and what covers them.

### 2026-10-18 - black car: what the shade flag does, and an experiment switch

Harry's reference (a YouTube video of a 07-11-03 pre-release build, Instant Action in Florence): on the grid the
player car sits in building shade with its paint clearly visible (dimmer, reflection heavy); moving in sun it is
bright. Ours in shade shows no paint at all.
- The wheel flag means shade: FUN_00023620 gives a wheel's light as the triangle's baked colour when set, the sun
  colour times it when clear (used for the tyre smoke colour, FUN_00023670).
- Brightness eases (0.9/0.1) to 0.25 per unflagged wheel; c56 = sun x brightness; the paint (c51/c52) reaches the
  body only through c56, so at brightness 0 the body shows just its environment reflection (looks transparent:
  the street behind it is reflected) plus a tiny pc0 (the road's baked colour times a body tint).
- Headless A/B at the same frame (Florence Timed Run, Tamora): normal = no body visible; PGR2_LIGHT_CLEAR=1 (every
  wheel's flag forced 0) = body in its teal paint. The draw lists are identical; only the constants differ.
- Checked and ruled out: the track data (inflated by the game's zlib, 66% of triangles near the track flagged), the
  query's height (right triangle), the flag test sense, threads (one thread queries), 0x49E110 (race running).
So in the console's shade the sun term cannot be 0 the way it is here; where the difference comes from is open
(which triangle wins when several overlap, x87 precision in the hit test 0xC19F0/0xC11D0, or data per time of day).
PGR2_LIGHT_CLEAR=1 is an experiment switch only (src/game/hooks.cpp), not a fix.
Also: capture 194603 shows white walls and no body; 192449 (an earlier build, same spot) did not: needs a plain
screenshot to tell whether the capture changes (depth target saved mid-frame) affect that frame.

### 2026-10-18 - black car: the shade flag is real track data

Harry: on the original Xbox the car is lit (a normal car from the selection). Checked headless with more probes
(PGR2_LIGHT, src/game/hooks.cpp):
- Of 9633 distinct track triangles the ground query looked at in a Florence race, 6316 have bit 7 of the flag
  byte; the flag bytes are a small set of values (0..52 and 128..180).
- The triangle records are not stored raw in Florence.pak_*: a watchpoint on one shows it written once at load by
  0x1DC533, zlib's inflate window copy (D3DX section) with the final value; every other file goes through it too.
- The query finds the right triangle: a wheel at y 1.93 gets ground 1.59 (a wheel radius below) and that triangle's
  flag and baked colour.
- 0x24DE0 stores bit 7 of the hit byte as the wheel flag; 0x207CC skips the 0.25 for a set flag.
So data, query and test agree: in Florence the player's wheels mostly sit on flagged triangles, brightness eases to
0, c56 (sun) is 0 and the body keeps only pc0, which for the body draw is tiny (0, 0.02, 0.027): no paint shows. In
Edinburgh (Time Attack) the car takes the other branch (+0x19C8 == 5, c56 = +0x1520, 0.8) and is lit.
Next: what the console shows in a shaded Florence street (paint visible, how dark), and what the flag bit means;
whether pc0 for the body (paint times an ambient level) should be larger.

### 2026-10-18 - black player car: the game's own shadow logic, the same headless

Windows run with XBE_VSC and capture 194603 (Florence grid): c56 is written only as 0 0 0 0 by 0x1F036 and c54 as
0 0 0 0.4 by 0x1F15C, so the body has ambient light only (pc0 0.188); the car's shadow map renders properly
(1441_8327A000_z). The cause is the game's own state, not the renderer:
- 0x1F036 writes the sun colour (0x49EEA8, FFFFFFFF) scaled by the car's brightness (+0x150C).
- Each frame (0x20690) the brightness eases (x0.9 + 0.1 x target) to 0.25 x the wheels whose flag is 0
  (TEST/JNZ at 0x207CC: flag 1 = in shadow).
- A wheel's flag is bit 7 of the flag byte of the track triangle under it (FUN_00024de0 -> 0xC74D0 -> 0xC6210,
  byte +0xB of the 16 byte triangle record), and its baked colour comes back too.
- `PGR2_LIGHT=1` (src/game/hooks.cpp, game only) logs each car's flags, colours, brightness and the sun colour
  when they change. Headless, the Instant Action car's wheels are flagged most of the time as well, its brightness
  near 0, the same as Windows; early headless frames showed race cars as "wheels and driver" from the start.
Both renderers draw what the game asks for. Open: whether the console shows the same (the flag may mean shaded by
buildings, in which case a dark car in a shaded street is right), or a bit 7 the runtime gets wrong. Next:
compare with the console or xemu at the same spot (Florence, Duomo grid; Chicago).

### 2026-10-18 - Windows capture of the black car

Captures work from Harry's PC (PowerShell's `set` had not set the variables). Capture 192449 (Florence grid,
black car): the six environment faces now go to six targets on Windows (SetRenderTargetFast fix confirmed).
The body's constants were not listed (only small draws listed them) and the shadow pass's depth was not saved:
both now captured. XBE_VSC used its 200 lines on frontend writes (0x118BFA, 0x118CA2) before the race; it now logs
each distinct register, value and caller once (headless race: c56 from 0x1F036, the sun colour times the car's
brightness, c54 from 0x1F15C).

### 2026-10-18 - Windows: reflections confirmed, release logs

Harry confirms reflections on car paint and glass now work on Windows (SetRenderTargetFast plus the D3D12 cube
copy). F3 "did nothing": his log shows the F3 stack dump at 7 s of a 19 s run (during the movies), but release
builds keep only error and report lines, so XBE_VSC, the F3 note and the capture lines were never written. Those
are reports now. The release log is logs\pgr2.log, overwritten each start (WINDOWS.md said pgr2_*.log).

### 2026-10-18 - car bodies, environment map, Windows captures

Harry's Windows test: boots, movies, audio and saves (KM/H and Time Attack across a restart) work; the licence plate
screen is right on Windows (garbled headless only). The player's car in Instant Action is a black body with wheels
(other cars fine), and some walls show green/magenta stripes. F3 captures copied to .local/win (6 frames).

Environment map. PGR2 draws its car reflection cube's six faces with D3DDevice_SetRenderTargetFast (0x1C3C00),
which ran the library's code: it writes the surfaces to the hardware directly, so the host never switched targets
and all six faces were drawn into whatever was bound before (the Windows capture shows face 0 drawn six times).
Now on the host (sdk f6f4edd), signed into 5659 (187 of 246). Headless all six faces fill (AUDIT shows +0 to +A0000
drawn) and the dumped cube shows the street. With the D3D12 cube copy from the earlier entry, reflections should
now work on Windows.

Black player car, what is known:
- The car body's vertex shader (B01019E1) gives diffuse = c56 x (N.L - c1.w^2) x paint (c51/c52) and specular from
  c54. In Harry's capture (160442, the Camaro) paint is white but c56 is 0 and c54 is (0, 0, 0, 0.4): no light,
  so black. Headless the same constants are c56 0.8, c54 0.557 (set by SetVertexShaderConstant1Fast from 0x1F080
  and 0x1F15C, FUN_0001ef90).
- FUN_0001ef90 scales the sun colour (0x49EEA8) by the car's brightness (+0x150C); both zeros on Windows mean the
  brightness or the sun colour is 0 there. The brightness is 0.25 x the wheels whose ground query (FUN_00024de0 ->
  FUN_000c74d0, track collision) says the surface is not flagged (bit 7 of its surface byte): all four flagged
  gives a black car. Pure CPU code; why it differs on Windows is open. Visibility query counts do not matter
  (headless with a forced count: same picture).
- Headless also had a black body for another reason: the reference renderer ignored polygon offset, so the car's
  self-shadow map (drawn with offset 128, slope 24) shadowed the car itself. Fixed (sdk b5993fc); the MINI shows
  its paint now (dark green, c51 = 0 0.04 0).
- `XBE_VSC=56 54` (new) logs every write to those constants with the caller: one Windows run with it answers
  whether 0x1F080/0x1F15C write zeros there.

Stripes (capture 085551, car reversing into a wall): every 2D texture the frame bound decodes cleanly (montage of
397); the brown in that frame is the clear colour of the 256x256 reflection target 834CA000, which most of the
scene samples at stage 3; the striped wall uses bump-mapped reflection shaders (dot product reflect, normal map
82501200). Needs a capture of the target after each draw near the wall to go further.

### 2026-10-18 - coverage, soak, system link

Pad scripts (each from a first boot, making the profile as save1.txt does; checked with snaps at each step):
- `timeattack.txt`: Circuit Challenge, Edinburgh, Princes Street East, MINI Cooper S, Auto; rolling start, 60 s
  of throttle.
- `kws.txt`: Kudos World Series, Compact Sports Series, Street Race (Florence, Duomo 2), MINI, Auto, Novice;
  grid start, 60 s of throttle.
- `arcade.txt`: Arcade Racing, Timed Run 1 (Stockholm, Gamla Stan Loop, Vauxhall VX220), Novice; 60 s throttle.
- `replay.txt`: the same Timed Run left to time out (2:45), then View or Save Replay: the replay plays with its
  controls (Save, rewind, pause, fast forward, cameras).
No traps in any; quitting a race (pause > Quit > Yes) goes back to its menus or the title.

Soak (`scripts/soak.sh 60`): Instant Action races back to back for 60 minutes, each 60 s of throttle, then
pause, Quit, Instant Action again (a random city and car each time: Barcelona, Edinburgh, Florence, ...).
31 races scripted, 30 3D scenes drawn, 107,460 frames, 200 million draws; no traps, no errors, no hang (frames to
the end, 31 empty frames, one per load). Memory: RSS 100 MB at 5 minutes, 104 MB at 60 (+4.4 MB an hour), data
600 -> 619 MB: no leak worth chasing. 10 minute run before it: the same.

System link (two instances, `sdk/harness/run.sh -n 2`):
1. Binding failed: PGR2 binds ports 1000-1002, Linux keeps ports below 1024 for root (WSAEACCES). Fixed (sdk
   35f0f68): loopback instances on a non-Windows host shift those ports up 20000 and back. Both bind now.
2. Host: Multiplayer > System Link > Create New Game > Edinburgh > Princes Street East > options: the lobby
   ("Player (Host)", seven open, waiting). Joiner: System Link > Search for Games. Traced (not committed): the
   search broadcast (9 bytes) reaches the host, the host's 204 byte answer reaches the joiner, the joiner sends a
   186 byte join to the host's port 1002, the host answers 1183 bytes, the joiner acks 12 bytes. Then neither sends
   anything; the host lists no one and the joiner says "You have lost connection with the host".
3. A joiner with a different profile name: the same.
Three attempts, stopped. Ideas for next time: which XNet calls run after the ack (XNetRegisterKey with the host's
key, XNetXnAddrToInAddr on the host's XNADDR from the 1183 bytes; the runtime keeps one key), whether a socket
waits in select() or an overlapped receive that never completes, and whether the identical console identity of
two instances (same EEPROM, serial, profile id 12E9194916CD) matters. On Windows with two PCs the port shift does
not apply; worth trying there.

### 2026-10-18 - research: video settings, timing and 60 fps (no code)

Video settings (EEPROM). PGR2 reads them: XGetVideoFlags (0x191297) calls ExQueryNonVolatileSetting(8,
XC_VIDEO_FLAGS) and returns (value >> 16) & 0x5F (1 widescreen, 2 720p, 4 1080i, 8 480p, 0x10 letterbox, 0x40
PAL60), dropping 720p/1080i unless the AV pack (0x192f34) is HDTV. Its callers: the device setup 0x1783a0 and the
PAL60 check 0x143050. The device setup always asks for a 640x480 back buffer; widescreen sets
D3DPRESENTFLAG_WIDESCREEN and the flag at +0x37C, 480p sets D3DPRESENTFLAG_PROGRESSIVE. 720p and 1080i are never
used: PGR2 has no HD mode.
- The runtime already reports widescreen when the output is 3:2 or wider, plus 480p (Windows: always widescreen
  on Harry's 3440x1440). Headless A/B with the new `OUTPUT=WxH` (same Time Attack frame,
  captures/1018-ab43-race.png and 1018-ab169-race.png): widescreen renders anamorphic 16:9 into 640x480, a wider
  horizontal field of view (more of the street) and the HUD narrowed and moved out to the edges; the D3D12 backend
  shows it at 16:9, so the shapes come out right. The 2D menus are the same in both.
- So nothing to enable: widescreen is on, 480p changes nothing but a flag, and more pixels come from the runtime's
  render scale (render_percent), not from the game.

Timing. FUN_000d90f0 (from the main loop 0x179830) runs each frame:
- dt = interval / refresh, from the presentation interval byte 0x4860F1 and the refresh rate byte 0x48614B (60).
- game time += dt x timescale (timescale 1.0, set by FUN_000d9060); in some modes measured time is used instead:
  swap timestamps from the swap callback 0xD9010 (or the performance counter), capped at 0.15 s.
- Physics steps a fixed 1/60 s at a time (FUN_000f5d60) until it catches up with game time: two steps a frame at
  30 fps, one at 60.
The interval comes from FUN_00177c70(n), which sets the D3D presentation interval: n = 1 0x80000001 (every vblank),
2 0x80000002 (every second vblank), and stores it in D3D's interval global 0x1D093C and the byte 0x4860F1.
Measured headless: 1 through the movies and menus, 2 from the race on. So the console runs the frontend at 60 and
races at 30, by presentation interval; the runtime ignores the interval and paces only by fps_cap, which is why
races ran double speed at 60 and why the 30 fps default slows the menus to 30.

What 60 fps would take:
1. First, generic: the runtime honours the presentation interval in Swap (pace to refresh / interval; an XDK
   layout key for D3D's interval global, 0x1D093C in 5659). Menus at 60, races at 30 as on the console, and the
   fps_cap 30 default could go. Test that the game speed is right in both.
2. Then races at 60: keep the interval at 1 in races (an override of FUN_00177c70 clamping 2 to 1, in src/game, as
   an option). dt becomes 1/60 and physics takes one 1/60 step a frame: the same simulation, so handling is
   unchanged. To check: anything per frame outside the physics loop (FUN_000179f0 compares an interval-derived
   step in replay/ghost timing; ghosts saved at 30 replayed at 60; Kudos and HUD timers; particles; system link
   between a 30 and a 60 machine), and that 60 frames a second of the race fit the frame budget on PC.

### 2026-10-18 - saves

PGR2 saves profiles with XCreateSaveGame: E:\UDATA\4d53004b\<12 hex digits>\Profile.Sav (30100 bytes) and
SaveMeta.xbx; TitleMeta/TitleImage/SaveImage.xbx at the title's folder. A profile is saved when made, when leaving
Options, and when a race is quit (statistics and career fields). The first 20 bytes are a signature.
- Interactive (cmd presses and snaps), on one disk: Create New Profile (name, plate, plate text, helmet, all
  defaults) -> saved. Options > General > Game Options: Speedometer MPH -> KM/H; saved on backing out of Options;
  byte 0x844 of Profile.Sav is that option (1 MPH, 0 KM/H). Time Attack (Edinburgh, Princes Street East, MINI):
  started, quit, profile saved again. Kudos World Series: Compact Sports Series, Street Race Florence Duomo 2,
  Novice: started, quit; saved again (career fields at 0x8DC and 0xFEC..0x1002). Rebooted on the same disk: the
  title offers "Start Player's Game", Game Options shows KM/H, the race HUD shows KM/H.
- `scripts/savetest.sh` (pad scripts save1.txt, save2.txt, about 8 minutes): a first boot makes the profile and
  sets KM/H, checks the byte; a normal boot of that disk opens Game Options, checks the game read Profile.Sav and
  the byte is still KM/H, and snaps the screen (KM/H). Passes.
- Not done: a record. Every record PGR2 keeps (fastest lap, best Kudos) needs a finished lap, which needs
  steering; a fixed pad script drives blind, and steering by snapshots took a minute a step (a lap would take an
  hour). Time Attack laps start rolling on Princes Street; holding throttle hits the barrier at its end.
  The Time Attack attempt and the career start do save and reload.
- Headless only: licence plate pictures are garbled and some full screen blurs are dotted in the reference
  renderer; worth a look on Windows (plate select screen).

### 2026-10-18 - sound, checked headless

- sdk harness: `WAV=file` writes the mixed output (48 kHz 16 bit stereo, header kept current, the log's
  `audio: output started` is its first sample). The headless mixer is now pulled on a fixed 10 ms schedule (it
  slept 10 ms after each pull, so it ran slow). `scripts/wavstats.py` prints RMS, peak, clipped samples and the
  strongest frequency per interval.
- Race run (race.txt, 240 s, `.local/run/1/race.wav`): movies -18 to -25 dB RMS with silent gaps between logos;
  attract and title music -27 dB RMS, peak -17.8 dB; race -19 to -24 dB RMS, peaks to -2 dB. Clipped samples 0.
  Sample rate 48 kHz out; voices at 44.1 and 22.05 kHz resampled by their SetFrequency.
- Music in the menus: the title's music is a 44.1 kHz stream at gain 0.13 (-17.7 dB: stream headroom -6 dB and the
  game's volume); it fades to 0 once Instant Action is chosen and the race loads.
- Engine: a temporary per-voice trace (not committed) showed the engine buffer (44.1 kHz) driven by SetFrequency
  48 kHz -> 73 kHz -> 76 kHz under throttle, dropping at each gear change (to 55k, 47k, 44k) and climbing again.
  Eleven 8 kHz streams sit queued at full gain with silence (voice chat style); harmless.
- DirectSound exports still running the library's code (the runtime's .XTLID audit), named from their export ids
  (alphabetical within each interface) and Ghidra:
  - B003E IDirectSound_GetCaps (0x1ECB84): reads the library's never-initialised counters, reports 0 free voices;
    PGR2 calls it at audio init and never reads the result.
  - B00A3 XAudioCalculatePitch, B00A5 XAudioCreatePcmFormat: pure arithmetic.
  - B00AB (0x1ECFE5): a file media object for data/audio (XWaveFile style), plain file reads.
  - B0080 FlushEx, B0093 SetMaxDistance, B0094 SetMinDistance, B009A SetPosition, B008B SetDopplerFactor: the
    IDirectSoundStream thunks, each calling the CDirectSoundStream method.
  - CDirectSoundStream_SetDopplerFactor (0x1ED954) was unmatched and wrote through a null voice pointer near guest
    address 0 on each 3D stream update: now on the host (accepted), signed into 5659 (186 of 245).
- Called but only accepted, no effect in the mixer: DownloadEffectsImage and SetEffectData (PGR2 loads
  6WayDistortion.bin, 15 DSP effects), SetI3DL2Listener/Source (reverb), SetFilter (buffers and streams),
  SetVelocity and SetDopplerFactor (Doppler), SetMixBinHeadroom, EnableHeadphones. Sound is dry: no distortion,
  reverb, filters or Doppler. Not linked by PGR2: the other 26 DSOUND names the scan lists as missing.
- Needs Windows: whether it sounds right (XAudio2 path, same mixer), the music volume in menus, and the engine.

### 2026-10-18 - D3D12 groundwork without a capture

Tools (headless, nothing needs a GPU):
- `AUDIT=N` (sdk harness/audit.cpp): every Nth frame's draws as the D3D12 backend would get them. Writes each
  generated shader to `cap/hlsl/`, assembles each draw both ways (raw guest vertices as D3D12 reads them, and the
  CPU conversion the harness and reference renderer use, `XBE_RAW_VERTICES=0` in the harness build) and compares
  every corner, lists sampled textures with their mip levels checked against their parents, and the targets drawn
  to (`cap/textures.txt`, `cap/vertices.txt`). `AUDIT_TEX=<addr>` saves a texture as its guest memory decodes, which
  is what D3D12 reads (the null backend never draws into guest memory between REF frames).
- `scripts/shadercheck.sh`: compiles `cap/hlsl` with DXC (fetched into .local/dxc), HLSL 2018 rules as FXC.
- `scripts/wincheck.sh`: syntax-checks d3d12.cpp and xaudio2.cpp with clang against mingw-w64 headers (unpacked into
  .local/mingw, no root). D3D12 changes are now at least compiled before Harry gets them.

What the D3D12 path draws when something fails (read, d3d12.cpp): a shader that fails to compile logs
`d3d12: vs_5_0 compile failed` plus the source and the draw is skipped; a failed pipeline logs and skips; a missing
or uncreatable texture is a null view (samples 0, black); an unknown texture format decodes its first byte as grey.
No fallback is a flat colour, and Harry's logs have no compile or pipeline errors.

Findings, race (Instant Action, every 10th frame) and the menus plus attract races (every frame, 1.3M draws):
- Shaders: 77 vertex/pixel shaders in a race, 75 in menus and attract; all compile with DXC.
- Textures used: DXT5 (787), DXT1 (108), A8R8G8B8, YUY2 (movies), L8/AL8/LIN_L8, R5G6B5 cube, LIN_X8R8G8B8, LIN_D16.
  DXT goes to the GPU as BC1/BC3 unchanged; every mip level of every texture is within 0.04 of its parent shrunk
  (only 2x2 and 1x1 DXT levels differ more), so level offsets are right. Same decode code as the reference.
- Vertices: 334,600 raw draws, 11,646 differed from the CPU path. Cause: declarations longer than the stream stride
  (a 24 byte FLOAT3 D3DCOLOR NORMSHORT2 NORMPACKED3 layout on a 20 byte stride, decals and a second texture coordinate):
  the console reads the next vertex's bytes, D3D12 read zeros at the last vertex. Fixed (sdk a867407): the raw buffer
  includes the overhang. Now 0 of 1,303,670 differ. The two shaders involved never read the bad element, so this
  was not visible.
- Environment map: the game draws ~800 draws a frame into face 0 of a 256x256 R5G6B5 cube (0x83458000) and three
  pixel shaders add it as specular (t3.rgb * v1). D3D12 always read cubes from guest memory, which is all zeros
  (AUDIT_TEX dump): reflections were black on Windows. Fixed (sdk 8770388): faces drawn on the GPU are copied into
  the cube once a frame.
- An 8 bit L8 target (0x83AA5000, 256x256, 3 draws a frame) sampled at stage 3: the console's B8 surface keeps the
  blue byte, D3D12 keeps BGRA (alpha 0 from the clear). Now read as its blue byte. The shaders that read it use only
  rgb of grey content, so not visible. The reference renderer wrote 16 bit 565 texels into it (fixed).
- Sync/late copies wrote 32 bit linear rows over any surface: over the L8 or swizzled targets that would run past
  them. Only 32 bit linear surfaces are written back now.

Not found, needs Windows: the brown polygons and the green/magenta stripes. Every input D3D12 gets (vertices,
textures, mips, shaders) now matches the reference path headless, so what is left is the HLSL itself versus the
reference interpreter (same rules, separately written; only a GPU runs HLSL), the D3D12 state mapping (blend,
depth, stencil, samplers), upscaling, and timing (render thread). Wanted from Windows: an F3 capture with
`XBE_CAPTURE_DIR` while the fault is on screen; and whether reflections on cars and wet roads look right now.

### 2026-10-18 - smoke test, upstream draft

- `scripts/smoke.sh`: runs `scripts/pad/race.txt` headless (240 s) and fails on any trap, unimplemented export or
  guest trap in the log, when the title menu is not up before the menu choice (frames 3900-4200 under 100 draws a
  frame), when the last 300 frames average 100 draws a frame or fewer, or when frames stop. First boot: menu 11,
  race 1586 draws a frame; KEEP_HDD=1: race 2810; `PAD=scripts/pad/none.txt` fails as it should (11 draws a frame).
  CLAUDE.md: run it before every fast-forward of main.
- sdk: comments no longer name PGR2; harness README documents FPS. The branch (40e9c35..) is generic.
  `.local/upstream-pr.md` drafts the upstream PR; Harry decides when to send it.
- Rendering (brown polygons, green/magenta stripes): not started. `.local/win` has only pgr2.log, with F3 stack
  dumps and no capture: XBE_CAPTURE_DIR was not set, or its folder not copied. Every texture format used in a race
  (0x0, 0x1, 0x6, 0xC, 0xF, 0x1E, 0x24, 0x30) decodes in the headless renderer, so the fault is likely D3D12 only.
- Playtest: no notes and no CrashDumps folder; the log ends with Exit (0).

### 2026-10-18 - game speed: 30 frames a second

Harry finished a full Instant Action race on Windows; the game ran far too fast at fps_cap 60, and right at 30.
PGR2 steps races by a fixed time per frame (the frame time path at 0xD9317 takes measured swap times only in some
modes) and showed 30 frames a second on the console: it presents on the next vertical blank
(interval 0x80000001) and its frames took more than one. Measured headless: the race clock ran 1.84x at 60
(3:48 -> 3:07 in 22.3 s), 0.91x at 30 with snap overhead (4:35 -> 4:14 in 23 s).
- `src/common/game_info.cpp`: PGR2's init sets fps_cap 30 unless the settings file has an fps_cap line.
- sdk: the swap callback is called when a swap is shown (new layout key CDevice_SwapCallback, 5659 0x1DA4);
  PGR2 records frame timestamps there. Correct, but not what fixed the speed.
- harness: paces to the settings' fps_cap when FPS is unset, so it runs at 30 like Windows; pad scripts halved.
The settings file `pgr2.toml` only exists once written from the settings overlay; create it by hand to override.

Windows screenshots also show large flat brown polygons over track and sky, and green/magenta striped surfaces;
car bodies are fine on D3D12 (headless only). Needs F3 captures with XBE_CAPTURE_DIR set.

### 2026-10-18 - Windows prep, white quad, movies, menus, first race

**Windows build prep.** `.gitmodules` uses https://github.com/hk21x/XboxXBERecomp.git (SSH push URL only in the
VM's sdk config). PGR2 names: `PGR2.exe`, window "Project Gotham Racing 2", `pgr2.toml`, logs `pgr2_*.log`
(the harness log is now `.local/run/1/logs/pgr2_001.log`). `build.bat` keeps the committed config (it runs
xbe_symbols only when `config/game.toml` has no `[symbols]`). WINDOWS.md has the steps and checklist.
D3D12 review found one real gap: titles poll GetVisibilityTestResult in a loop (PGR2 0x114CC0) and D3D12 wrote
reports only at Present; D3D_SetFence now flushes when a report was asked for and Flush delivers reports.

**Harry's first Windows run**: builds, boots, takes the pad. White quad flickering over the menus, movies solid.

**White quad (shared code, D3D12 and headless).** PGR2 calls Swap(2) (copy, no finish), draws its own copy of
the supersampled back buffer to the front buffer (a white quad sampling texture 0 = back buffer, u 0..1280, plus
pillarbox bars; 0xD983D..0xD9B59), then Swap(4). The host presented on every Swap, so every other frame showed
the copy pass: an untextured white quad. Swap now honours COPY/BYPASSCOPY/FINISH: the copy draws go to a target
that is never shown, FINISH shows the back buffer, the swap count moves once a frame.

**Movies.** The decoder writes correct YUY2 (checked in memory) and YUY2 conversion existed. PGR2's movie player
gives texture coordinates in register 9 under FVF XYZRHW | DIFFUSE; my immediate-mode FVF path packed only the
FVF's fields, so every pixel sampled texel (0,0). The FVF is now widened by the slots written.
`captures/1018-0722-ref_00600.png` (Bizarre Creations), `1018-0722-ref_01200.png` (Microsoft Game Studios).

**Car bodies / direct constant uploads.** 0x1852D0, 0x185330, 0x185450 run thousands of times in the attract
demo (0x1853B0 never); their constants reach `g_state.vsc` (114..117 hold a matrix). Not the cause. Bodies are
still partly missing; left for the Windows report.

**Menus.** Three bugs stood between the title and the menus:
- XAPI init failed: MODE SENSE page 0x3E (DVD authentication) through IOCTL_SCSI_PASS_THROUGH_DIRECT was answered
  with zeros, then the signed security sector check (0x19372C). Now the page is answered and the check passes on
  the host (`XapiVerifyMediaInDrive`, our name). T: and U: are mounted, no reboot to the dashboard, no "not enough
  free blocks" dialog.
- The harness ran unpaced (thousands of frames a second): presses were milliseconds long. Paced to 60 (FPS=N).
- DirectSoundGetSampleTime (0x1EB88B, .XTLID 0xB0011) read the APU sample counter 0xFE80200C, which never moved:
  the frontend clock (0xAD280, delta at 0x2FEE14) stood still, so menu text stopped at its first letter and items
  were drawn at near zero size. Now a host function counting 48 kHz samples. Menus animate and respond.
`captures/1018-s01.png` (title, no white quad), `1018-t01.png` (title menu), `1018-t03.png` (Instant Action).

**Race.** Title -> RIGHT, RIGHT -> Instant Action -> "Welcome to Yokohama" (`1018-t04.png`) -> race start
(`1018-t05.png`) -> accelerating, lap 1 of 2 at 80 mph (`1018-t06.png`), lap 2 (`1018-t08.png`).
`scripts/pad/race.txt` does it from a clean start: `1018-0748-ref_10800.png` (in the race, lap 1).

**START during Intro2** no longer hangs: it skips to the title (`1018-0750-ref_02400.png`). The frozen sample
clock was the likely cause; not separately root-caused.

**Next.** Windows retest; the stale band under the HUD at race start (`1018-t05.png`); car bodies; dotted
textures once the Windows report says whether D3D12 shows them.

### 2026-10-17 - fork, config split, cache partition, first real drawing: attract demo and title screen

**Housekeeping.** Submodule URL fixed to git@github.com:hk21x/XboxXBERecomp.git (`.gitmodules` and the sdk's own
remote), `pgr2-xdk5659` pushed, a fresh clone of `xdk-5659-bringup` builds both tools and its scan reproduces
the config, `main` fast-forwarded. gdb is system wide now; `.local/tools` removed.

**Config split.** The build, `--sign` and xbe2pe read `config/pgr2.toml`, which includes `config/game.toml`
(xbe_symbols output, never edited) and holds every hand entry. A rescan reproduces game.toml byte for byte.
Documented in CLAUDE.md.

**Cache partition (SDK kernel, generic).**
- `InitialiseFileCache - !XFormatUtilityDrive`: XAPI's formatter (0x193A83) asks IOCTL_DISK_GET_PARTITION_INFO,
  which returned zeros, so the size check failed before any write. It does not call IoQueryVolumeInformation.
  Now a partition opened whole (`\Device\Harddisk0\PartitionN`) is a raw volume: the retail partition layout
  (Z: 750 MB), raw reads give zeros, raw writes are accepted, and a FATX header written at offset 0 empties the
  partition's host folder (`files: partition 5 formatted`).
- IoQueryVolumeInformation (76) implemented anyway: its caller is XGetFilePhysicalSortKey (0x18C31F), which the
  cache copy (0x13B770) uses to sort files. File objects get a FILE_OBJECT body with a zeroed FsContext.
- The cache copy then found nothing: FindFirstFile (0x191139) sends `*.*` as an empty name, which the runtime
  matched against nothing. An empty name now matches everything. `D:\Cache\Resource\*.*` is copied to Z:.
- NtUserIoApcDispatcher (232) trapped: the APC routine of ReadFileEx; it now calls the completion routine.
- `KEEP_HDD=1 scripts/harness.sh ...` keeps the hard disk between runs. Both paths tested: first boot formats Z:
  and copies the cache, a kept disk boots straight through; both reach the title screen.

**Movies (XMV).** Intro1 (audio), Intro2 (3 audio tracks), English (no audio, paced by the vertical blank count
via GetDisplayFieldStatus 0x1C4350), Intro3, then the attract demo. They play through without presses (about
100 s headless). **START during Intro2 hangs the player** (0x13C810 polls XMVDecoder_GetNextFrame 0x2113E8,
which keeps returning "no frame"); not root-caused, `scripts/pad/boot.txt` waits until the attract demo.
No skip hook was needed because nothing stalls unless a movie is skipped.
The movies themselves render black in the reference captures (YUY2 640x480 texture, format 0x24).

**Crashes fixed on the way (SDK, generic):**
- D3DDevice_SetDepthClipPlanes (0x1C2050, flags 3) ran library code over host-less device state and crashed in
  0x1C19D0: now a host function that accepts it (the renderer keeps the viewport depth range).
- IDirectSoundBuffer_PlayEx (0x1ECCD9) and IDirectSoundBuffer_Pause (0x1ECD15, switch 0/1/2 in 0x1F39F8) started
  or paused hardware voices in library code: now host functions.
- Headless only: the game polls GetVisibilityTestResult (0x1C3610) until the GPU report is written; the null
  backend never wrote reports. It now writes them at once with 0 pixels. D3D12 already delivered them.

**Title screen.** The frontend draws with Begin/End and FVF 0x144 (XYZRHW, diffuse, one texture). EndPrimitive
turned FVF handles into an empty program ("pretransformed immediate mode vertices are not supported"). It now packs
the slots in the FVF's layout and draws through the fixed pipeline. Captures:
- `captures/1017-2339-ref_06600.png`, `1017-2339-ref_07800.png`, `1017-2346-ref_12000.png`,
  `1017-2346-ref_72000.png`: attract demo races (Hong Kong and a European city); car bodies partly missing.
- `captures/1017-2355-ref_24000.png` (kept disk) and `captures/1017-2358-ref_24000.png` (first boot): the
  Project Gotham Racing 2 title screen.
- `captures/1017-2355-ref_40000.png`: the screen after pressing A on the title (blurred city, button glyphs).
The reference renderer shows dotted textures and white bands across UI panels; not checked against D3D12 here.

**Signatures:** 183 of 242 functions (D3DDevice_SetDepthClipPlanes, IDirectSoundBuffer_PlayEx and _Pause added;
5849 knows the names without signatures). Fallback ids: Reset FFFFFE04, SetDepthClipPlanes FFFFFE05, PlayEx
FFFFFF0D, Pause FFFFFF0E.

**Next.** The menu after the title (what the A press leads to), then a race. Look at the missing car bodies
(possibly the game's own vertex shader constant uploads, 0x1852D0 and friends, now decoded but unverified), the
START-in-Intro2 hang, and the reference renderer's YUY2 and dotted textures.

### 2026-10-17 - 5659 SDK bring-up, first presented frame

**Housekeeping.** Scaffold committed to `main` (d47ce51), `main` fast-forwarded over `xdk-5659-survey`, branch-per-task
rule added to CLAUDE.md. `sdk` submodule URL set to https://github.com/hk21x/XboxXBE-Recomp.git (`.gitmodules` and the
sdk's `origin`, with an SSH push URL because HTTPS has no credentials here). **The push of `pgr2-xdk5659` fails:
GitHub answers "Repository not found" for hk21x/XboxXBE-Recomp** (SSH authenticates as hk21x). The SDK commits stay
local until the fork exists; this branch's gitlink points at them.

**Weak matches (all 7 correct).** SelectVertexShader 0x1C0100 writes 0x1EA0 with the address; LineWidth 0x1C1320
writes 0x380 and render state 0x9D; TexCoordIndex 0x1C1670 writes texgen 0x3C0 + stage * 0x10; InitDefaultState
0x1C9280 loops SetTransform/SetRenderStateNotInline/SetTextureStageStateNotInline; SetVertexShader 0x1C03F0 stores
the shader at device + 0x790; SetTexture 0x1C3FE0 stores [stage] at + 0xF78; SetPixelShader 0x1C25C0 copies the
shader's 0x39 render states to D3D__RenderState 0x1D0740.

**D3D misses: 43 of 60 found** (my earlier "63" counted wrong; it was 60 functions + 4 data). Found by what each
writes to the push buffer, the device fields it touches and its ret size, e.g. Swap 0x1C55D0 (returns +0x2468),
Clear 0x1C2C50 (0x1D98/0x1D8C, ret 0x18), SetRenderTarget 0x1C3980, SetViewport 0x1C3DB0, SetTransform 0x1C34A0,
MakeSpace 0x1C6140, D3D_MakeRequestedSpace 0x1C6000, D3D_SetFence 0x1C5DE0, D3D_BlockOnTime 0x1C5E90,
CDevice_KickOff 0x1C5CC0 (fastcall), the render states by the D3D__RenderState index each stores (ZEnable 0x8F ...
DoNotCullUncompressed 0xA5). The other **17 are not in the image**: no caller in game code, nothing in the D3D
section's undefined gaps (the only sizeable one, 0x1C47C0, is the state query): BeginPush, EndPush, CopyRects,
DeletePixelShader, DeleteVertexShader, EnableOverlay, FlushVertexCache, GetVertexShaderFunction, IsFencePending,
LightEnable, PersistDisplay, D3DDevice_Release, SetLight, SetMaterial, SetPalette, SetTile, SetVertexShaderConstant4.
Data: D3D_DirtyFlags 0x1D0538, D3D_IndexData 0x1D0534, D3D_DeferredTextureState 0x1D0540, D3D_RenderState 0x1D0740.
Also IDirectSound_DownloadEffectsImage 0x1EBA16 (calls CDirectSound::DownloadEffectsImage 0x1EB7DC).

**layout.toml re-derived**, every value cited to a PGR2 instruction; "unverified" header removed. The CDevice tail
moved -0x10 from 5849 (miniport at +0x1C18, so the vertical blank and gamma fields too), ZScale and SuperSample
moved -4, the front fields -4 (PixelShader 0x780, VertexShader 0x790, IndexBuffer 0x79C). DSOUND and XPP offsets are
unchanged from 5849 (constructor 0x1EDE60, effects image reader 0x1EFA36, XGetDevices 0x26E033).

**Signatures.** `xbe_symbols --sign config/game.toml --out sdk/xdk/5659/signatures.toml`, then a fresh
`xbe_symbols` run reproduces the hand-filled config exactly. Two things needed for that: `[functions]` names the
CDirectSoundStream constructor so the two stream vtables get separate anchors (otherwise both anchor 0x1EC26F and
the scan drops both), and that `[functions]` line is the one thing the scan does not write back. **Note: a scan
run rewrites the whole config, so `[[hook]]`/`[[function]]` entries added later are lost if xbe_symbols runs again.**

**Walk.** `sdk/runtime/xdk/d3d8.cpp` `Walk` and `EndPush` now load vertex shader constants: 0x1EA4 sets the load
slot, 0x0B80-0x0BFC write dwords from it, each method group moves the slot on by its constants (the XDK's own
SetVertexShaderConstantNotInlineFast 0x1BFEF0 sends one load and several 16 dword groups, which needs exactly this).

**First boot.** Crashed at once in guest D3D code 0x1CB2C1: the game calls D3DDevice_Reset 0x1C38D0 (from
0x177BF0), the library's own Reset rebuilds the frame buffers through display hardware the host never set up.
Added a host `D3DDevice_Reset` (name added to the 5849 and 5659 signatures): frame buffers for the parameters
(kept when unchanged), set as the target with the device references moved, cleared. With that the game runs: CPU
threads up, ~3,100 presents a second in the harness, 0 draws. `captures/1017-2235-ref_00060.png` shows the Xbox
**dirty disc error** ("There's a problem with the disc you're using..."). A breakpoint on the error routine
0x1388F0 (called from 0x13DD77 in 0x13DCE0) gives the message `InitialiseFileCache - !XFormatUtilityDrive`: with
no `Z:\Version.12` the game formats its cache partition and XFormatUtilityDrive returns FALSE. No trapping stubs
were hit. Boot log also warns that kernel imports 76 IoQueryVolumeInformation, 232 NtUserIoApcDispatcher and
343 XcPKGetKeyLen are unimplemented.

**Tooling notes.** `sdk/harness/*.sh` are mode 644 upstream, so `scripts/harness.sh` runs them through `bash`.
No gdb on the VM and no sudo: `.local/tools/gdb.sh` is gdb 15.1 extracted from the Ubuntu packages. REF=60 at
3,100 frames a second wrote 5.6 GB of TGAs in 120 s; use a much larger REF (or `snap`) until frames are paced.

**Next.** Find why XFormatUtilityDrive fails (it is guest XAPI code: trace its kernel calls, starting with the
unimplemented IoQueryVolumeInformation), or give the harness hard disk a formatted cache partition. Then the boot
sequence onward to the menu.

### 2026-10-17 - XDK survey, 5659 seed, push buffer check

**Tools.** `scripts/linux-tools.sh` builds `xbe_symbols` and `xbe_recomp` cleanly.

**Library versions** (`xbe_symbols assets/default.xbe sdk/xdk`), title id 0x4D53004B:
XAPILIB, D3D8, D3DX8, XGRAPHC, DSOUND, XBOXKRNL, XMV, XONLINES, XVOICE, LIBCMT, LIBCPMT, all 1.0.5659.
There is no separate XNET library entry; XNet is linked as part of XONLINES (sections XONLINE and XNET).
The XBE has no BINK section and no Bink strings: movies are XMV (42 `.xmv` files).

Sections: `.text 11000-1BF7FC`, `D3D 1BF800-1D2EDC`, `D3DX`, `XGRPH`, `DSOUND`, `WMADEC`, `XMV`, `XONLINE`,
`XNET`, `XPP 26C740-2755E8`, `.rdata`, `.data`, `DOLBY`, `XON_RD`, `.data1`, `$$XTIMAGE`, `$$XSIMAGE`, `.XTLID` (352 ids).

**5659 seed.** The first run stopped (only 5849 signatures). Created `sdk/xdk/5659/` from copies of
`sdk/xdk/5849/{layout,signatures}.toml` and re-ran. Result: **135 of 238 functions, 8 of 12 data**.
- 24 found only by `.XTLID` id (Direct3D_CreateDevice, 4 IDirectSound*, all the XNet/Winsock and XOnlineStartup/Cleanup ones).
- 12 found by constants. Low scores to double check in Ghidra: D3DDevice_SelectVertexShader 0x1C0100 (0.60),
  SetRenderState_LineWidth 0x1C1320 (0.60), SetTextureState_TexCoordIndex 0x1C1670 (0.65), D3D_InitDefaultState
  0x1C9280 (0.67), SetVertexShader 0x1C03F0 (0.75), SetTexture 0x1C3FE0 (0.76), SetPixelShader 0x1C25C0 (0.78).
  1.00: DrawIndexedVertices 0x1C09B0, DrawVertices 0x1C0910, SetRenderState_StencilFail 0x1C2210; 0.88: SetPixelShaderConstant 0x1C27C0, SetShaderConstantMode 0x1C01A0.

Misses (left at 0 in `config/game.toml`):
- Not applicable (no Bink in this game): BinkDoFrame BinkGetSummary BinkNextFrame BinkWait
- D3D (60, first counted as 63 by mistake): CDevice_KickOff D3D_BlockOnResource D3D_BlockOnTime D3D_KickOffAndWaitForIdle D3D_MakeRequestedSpace D3D_SetFence
  D3DDevice_BeginPush BlockOnFence BlockUntilVerticalBlank Clear CopyRects DeletePixelShader DeleteVertexShader DrawVerticesUP
  EnableOverlay End EndPush FlushVertexCache GetBackBuffer2 GetDepthStencilSurface2 GetRenderTarget2 GetVertexShaderFunction
  InsertFence IsFencePending LightEnable LoadVertexShader MakeSpace PersistDisplay Release SetFlickerFilter SetGammaRamp
  SetIndices SetLight SetMaterial SetPalette SetRenderState_{DoNotCullUncompressed Dxt1NoiseEnable MultiSampleAntiAlias
  MultiSampleMode MultiSampleRenderTargetMode OcclusionCullEnable PSTextureModes RopZCmpAlwaysRead RopZRead StencilCullEnable
  StencilEnable TextureFactor YuvEnable ZEnable} SetRenderTarget SetScissors SetScreenSpaceOffset SetSoftDisplayFilter
  SetTextureStageStateNotInline SetTextureState_BumpEnv SetTile SetTransform SetVertexShaderConstant4 SetViewport Swap
- DSOUND (29): CDirectSoundStream_SetFormat CDirectSoundStream_SetVelocity DirectSoundUseFullHRTF DirectSoundUseLightHRTF
  IDirectSoundBuffer_{GetCurrentPosition Lock SetAllParameters SetI3DL2Source SetMaxDistance SetMinDistance SetOutputBuffer
  SetRolloffCurve StopEx Unlock} IDirectSoundStream_SetEG IDirectSound_{CommitEffectData CreateSoundBuffer DownloadEffectsImage
  GetOutputLevels GetSpeakerConfig SetDistanceFactor SetDopplerFactor SetOrientation SetPosition SetRolloffFactor SetVelocity}
- XNet/Winsock (6): WSARecvFrom accept getsockname getsockopt listen send (may simply not be linked)
- CRT (7): crt_atan crt_cos crt_log crt_log10 crt_sin crt_sqrt crt_tan
- Data (4): D3D_DeferredTextureState D3D_DirtyFlags D3D_IndexData D3D_RenderState
  (DirtyFlags/RenderState are read from SelectVertexShader/SetPixelShader, whose bytes did not match)
Found data: D3D_Device 0x1D09E0, D3D_pDevice 0x1D09D8, D3D_Streams 0x1CF630, D3D_SimpleRenderStateEncode 0x2759D0,
DSound_StreamVtable 0x283F70 / 2 0x283F60, XPP_GamepadType 0x26C7F8, XPP_MemoryUnitType 0x26C778.

Two misses identified on the way (not yet put in the config):
- 0x1C6140 is the push buffer space request (MakeSpace / D3D_MakeRequestedSpace): every inline push compares
  `[D3D_Device]` with `[D3D_Device+4]` and calls it, e.g. 0x1852E3 (game) and in D3D 0x1C5290, 0x1C7390.
- 0x1C34A0 is D3DDevice_SetTransform: copies 16 dwords to `pDevice + 0xC50 + type*64`, ors a dirty bit into
  0x1D0538 (likely D3D_DirtyFlags). **5849 has CDevice_Transforms = 0xC60**, so the CDevice layout has moved
  in 5659 and `sdk/xdk/5659/layout.toml` must be re-derived entry by entry (header comment added saying so).

**Ghidra.** `xbe2pe.py` -> `.local/game.exe` (135 exports), `analyzeHeadless ~/ghidra-projects pgr2 -import` OK (~3 min).
Helper scripts in `.local/ghidra_scripts/` (PushBufferScan, DeviceRefs, Decomp; git-ignored).

**Push buffers.**
- No `D3DDevice_CreatePushBuffer`/`CreateFixup`: nothing anywhere builds a resource header with type
  push buffer (0x20001) or fixup (0x60001). The only push buffer type tests in D3D are generic resource code:
  0x1C3360 (Register: keeps a push buffer's address unmasked, called from 10 game sites for XPR data),
  0x1C3090 (resource teardown).
- No `RunPushBuffer` found: no D3D function reads a push buffer object and emits an NV2A jump/call to it.
- The 30 XPR0 bundles in `assets/` hold 222 resources, all textures (type 4); no push buffer resources.
  The `.pak*` archives were not inspected.
- **The game does write hardware commands itself.** Four `.text` functions push straight into the device
  push buffer, inlining MakeSpace: 0x1852D0, 0x185330, 0x1853B0, 0x185450 (only `.text` code touching
  `[0x1D09E0]`/`[0x1D09E4]`). Each writes `0x41EA4, slot` (SET_TRANSFORM_CONSTANT_LOAD) then `0x400B80`/`0x800B80`
  (16 or 32 dwords of SET_TRANSFORM_CONSTANT), i.e. hand-rolled vertex shader constant uploads (16/32 floats,
  e.g. matrices), and clear bits in a game global 0x49DFD8. Callers not yet traced.
  The runtime's `Walk` (`sdk/runtime/xdk/d3d8.cpp`) only decodes immediate-mode vertex methods and
  begin/end; it **ignores 0x1EA4/0x0B80**, so these constants would be silently lost and geometry using them
  would draw with stale constants. Needs a decision (Walk support or X86_FUNC overrides of the 4 functions).
- Other `.text` hits for method-header-shaped immediates were checked and are colours/flags, not commands.

**Repo notes.** `sdk/xdk/5659/` is committed in the `sdk` submodule only locally: the submodule's remote is
upstream TGP482/XboxXBE-Recomp, so the superproject's gitlink was left at 40e9c35 to avoid pointing at an
unpushed commit. Harry needs to decide where SDK commits are pushed (fork of the SDK, or vendor it).

**Next.** Verify the low-score constant matches, find the remaining D3D misses (starting with MakeSpace
0x1C6140, SetTransform 0x1C34A0, Swap, Clear, SetRenderTarget, SetViewport) and re-derive each `layout.toml`
offset from 5659 code; then decide how to handle the 4 direct constant pushers; then recompile and first boot.
