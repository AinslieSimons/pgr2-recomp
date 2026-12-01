// The engine synth in the game (src/game/engine_synth.cpp): what the rest of the game's code tells it, and where the
// mixer calls it.
#pragma once
#include <cstdint>

namespace pgr2 {
// a car's engine sound was set up: its slot (the car's index, 0 to 7) and its definition's name (sound_banks.cpp)
void EngineSynthCar(int32_t slot, const char* definition);
// a moving source's Doppler factor, as the game is given it (doppler.cpp); only the cars' own sources are kept
void EngineSynthDoppler(uint32_t source, float factor);
// slot's engine bin after the console's effect (or as mixed, with the effect off), to be replaced by the synth when it
// is on; mixed is the same bin before the effect. Audio thread. True: samples were changed
bool EngineSynthProcess(uint32_t slot, const float* mixed, float* samples, uint32_t frames);
// whether it has anything to do for a slot now (on, or still fading out)
bool EngineSynthWants(uint32_t slot);
// the level for what the voices of a mix bin play beside it (app::GameInfo::sender_dry_level)
float EngineSynthDryLevel(uint32_t bin);
}  // namespace pgr2
