// The engine synth in the game (src/game/engine_synth.cpp): what the rest of the game's code tells it, and where the
// mixer calls it.
#pragma once
#include <cstdint>

namespace app {
struct FxSource;
}

namespace pgr2 {
// a car's engine sound was set up: its slot (the car's index, 0 to 7) and its definition's name (sound_banks.cpp)
void EngineSynthCar(int32_t slot, const char* definition);
// a moving source's Doppler factor, as the game is given it (doppler.cpp); only the cars' own sources are kept
void EngineSynthDoppler(uint32_t source, float factor, float distance = 100);
// slot's engine bin before the console's effect (app::GameInfo::fx_source): replaced by the synth when it is on, so the
// synth gets the distortion, the filters, the direct copy, the pan and the reverb that the loops get. Audio thread
void EngineSynthSource(app::FxSource& bin);
// whether the synth is in a slot's bin now (on, or still fading out)
bool EngineSynthPlaying(uint32_t slot);
// slot's bin after the console's effect: the player's own engine a little louder with the synth
void EngineSynthAfterEffect(uint32_t slot, float* samples, uint32_t frames);
// Full + Extras: the extras made for this block added to slot's bin after the console's effect; false if there are none
bool EngineSynthExtras(uint32_t slot, float* samples, uint32_t frames);
// the level for what the voices of a mix bin play beside it (app::GameInfo::sender_dry_level)
float EngineSynthDryLevel(uint32_t bin);
// Smooth engine distortion (dsp_effects.cpp): the levels (rms) of an effect's layers before their saturation since last
// asked, the loudest one's and all of theirs together, and the same saturation for one more layer
void SmoothLayerLevels(uint32_t effect, float& loudest, float& total);
void FxSend(uint32_t effect, int32_t* state, uint32_t words, uint32_t voice, float* samples, uint32_t frames);
}  // namespace pgr2
