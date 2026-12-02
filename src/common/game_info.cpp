#include <cstdlib>

#if __has_include(<toml++/toml.hpp>)  // not in the headless harness, which has no settings file
#include <toml++/toml.hpp>
#define PGR2_HAS_TOML 1
#endif

#include "app/app.h"
#include "core/input.h"

void InstallDrawFilter();  // src/game/draw_filter.cpp

namespace pgr2 {
extern bool skip_intro, hide_hud, dlc, cpu_car_shadows, menus_4x3, smoke_physics, smoke_lighting, cone_lighting,
    flags_always_wave, engine_distortion, engine_distortion_smooth, street_reverb,
    full_engine_sound, engine_synth, engine_extras;
extern uint32_t fov_percent, draw_distance_percent, car_detail, object_distance_percent;
extern bool mirror_light_pool, mirror_detail, full_textures, tree_detail, planar_water, car_reflections, cars_in_reflections, traced_reflections;
extern uint32_t reflection_far, reflection_range, traced_range, traced_ray;
extern bool reflection_every_frame, car_cubes, car_cube_budget;
extern uint32_t car_cube_every, water_scale, water_far_detail, water_update, raster_w_world;
extern uint32_t depth_of_field, dof_strength, motion_blur;
extern bool water_area_cull;
extern uint32_t baked_ao, smoke_duration, smoke_density, street_light_shadows, street_light_reach, doppler, player_engine;
void InstallBakedAo();  // src/game/baked_ao.cpp
void InstallStreetReverb();  // src/game/street_reverb.cpp
void StreetReverbLoaded();   // src/game/street_reverb.cpp
bool StreetReverbPoll(audio::Street& out);  // src/game/street_reverb.cpp
const std::vector<app::MenuSection>* Menu();  // src/game/settings_entry.cpp
std::vector<achievements::Def> AchievementSet();    // src/game/achievement_set.cpp
void WheelFeel(input::WheelFeel& feel);             // src/game/wheel_feel.cpp
float MusicLevel();                                 // src/game/hooks.cpp
float PlayerEngineLevel(uint32_t bin);              // src/game/hooks.cpp
float EngineSynthDryLevel(uint32_t bin);            // src/game/engine_synth.cpp
void EngineSynthSource(app::FxSource& bin);         // src/game/engine_synth.cpp
bool DspEffect(uint32_t effect, int32_t* state, uint32_t words, float* samples, uint32_t frames);  // src/game/dsp_effects.cpp
void FxSend(uint32_t effect, int32_t* state, uint32_t words, uint32_t voice, float* samples, uint32_t frames);
}

namespace pgr2 {
extern uint32_t race_fps;
// the frame rate cap, 60 unless changed, must not hold races under the rate chosen for them
void RaiseFrameCap() {
    app::Settings& s = app::Get();
    if (race_fps > 60 && s.fps_cap && s.fps_cap < race_fps) s.fps_cap = race_fps;
}
}  // namespace pgr2

namespace {
#ifdef PGR2_HAS_TOML
// a settings file from when this was the switch race_60fps
void LoadOld(const void* table) {
    const toml::table& t = *static_cast<const toml::table*>(table);
    if (!t.contains("race_fps") && t["race_60fps"].value_or(false)) pgr2::race_fps = 60;
}
#else
constexpr void (*LoadOld)(const void*) = nullptr;
#endif

// PGR2_SKIP_INTRO=1, PGR2_HIDE_HUD=1 and PGR2_FOV=percent set those options without a settings file (the headless harness has none)
void Init() {
    // always: no intro movies at start, whatever the settings file says (PGR2_SKIP_INTRO=0: the pad scripts' timing has them)
    const char* intro = std::getenv("PGR2_SKIP_INTRO");
    pgr2::skip_intro = !(intro && *intro == '0');
    if (const char* e = std::getenv("PGR2_DLC"); e && *e == '1') pgr2::dlc = true;
    if (const char* e = std::getenv("PGR2_HIDE_HUD"); e && *e == '1') pgr2::hide_hud = true;
    if (const char* e = std::getenv("PGR2_FOV")) pgr2::fov_percent = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_DRAW")) pgr2::draw_distance_percent = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_OBJECT_DISTANCE")) pgr2::object_distance_percent = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_CAR_DETAIL")) pgr2::car_detail = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_MIRROR_DETAIL"); e) pgr2::mirror_detail = *e == '1';
    if (const char* e = std::getenv("PGR2_FULL_TEXTURES"); e) pgr2::full_textures = *e == '1';
    if (const char* e = std::getenv("PGR2_TREE_DETAIL"); e) pgr2::tree_detail = *e == '1';
    if (const char* e = std::getenv("PGR2_PLANAR_WATER"); e) pgr2::planar_water = *e == '1';
    if (const char* e = std::getenv("PGR2_WATER_AREA"); e) pgr2::water_area_cull = *e == '1';
    if (const char* e = std::getenv("PGR2_WATER_SCALE"); e) pgr2::water_scale = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_WATER_UPDATE"); e) pgr2::water_update = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_WATER_FAR"); e) pgr2::water_far_detail = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_CAR_REFLECTIONS"); e) pgr2::car_reflections = *e == '1';
    if (const char* e = std::getenv("PGR2_CARS_IN_REFLECTIONS"); e) pgr2::cars_in_reflections = *e == '1';
    if (const char* e = std::getenv("PGR2_TRACED_REFLECTIONS"); e) pgr2::traced_reflections = *e == '1';
    if (const char* e = std::getenv("PGR2_REFLECTION_FAR"); e) pgr2::reflection_far = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_REFLECTION_RANGE"); e) pgr2::reflection_range = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_CUBE_ALL"); e) pgr2::reflection_every_frame = *e == '1';
    if (const char* e = std::getenv("PGR2_DOF"); e) pgr2::depth_of_field = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_DOF_STRENGTH"); e) pgr2::dof_strength = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_MOTION_BLUR"); e) pgr2::motion_blur = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_CAR_CUBES"); e) pgr2::car_cubes = *e == '1';
    if (const char* e = std::getenv("PGR2_CAR_CUBE_EVERY"); e) pgr2::car_cube_every = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_CAR_CUBE_BUDGET"); e) pgr2::car_cube_budget = *e == '1';
    if (const char* e = std::getenv("PGR2_RASTER_W"); e) pgr2::raster_w_world = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_TRACED_RANGE"); e) pgr2::traced_range = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_TRACED_RAY"); e) pgr2::traced_ray = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_BAKED_AO"); e) pgr2::baked_ao = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_STREET_SHADOWS"); e) pgr2::street_light_shadows = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_STREET_REACH"); e) pgr2::street_light_reach = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_CONE_LIGHTING"); e) pgr2::cone_lighting = *e == '1';
    if (const char* e = std::getenv("PGR2_FLAGS_ALWAYS_WAVE"); e) pgr2::flags_always_wave = *e == '1';
    if (const char* e = std::getenv("PGR2_SMOKE"); e) pgr2::smoke_duration = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_SMOKE_DENSITY"); e) pgr2::smoke_density = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_DOPPLER"); e) pgr2::doppler = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_DSP_FX"); e) pgr2::engine_distortion = *e != '0', pgr2::engine_distortion_smooth = *e == '2';
    if (const char* e = std::getenv("PGR2_FULL_ENGINE"); e) pgr2::full_engine_sound = *e != '0';
    if (const char* e = std::getenv("PGR2_ENGINE_SYNTH"); e) pgr2::engine_synth = *e != '0';
    if (const char* e = std::getenv("PGR2_ENGINE_EXTRAS"); e) pgr2::engine_extras = *e != '0';
    if (const char* e = std::getenv("PGR2_PLAYER_ENGINE"); e) pgr2::player_engine = uint32_t(std::atoi(e));
    if (const char* e = std::getenv("PGR2_SMOKE_PHYSICS"); e) pgr2::smoke_physics = *e == '1';
    InstallDrawFilter();  // after the options: the DLC setting picks its part
    pgr2::InstallBakedAo();
    pgr2::InstallStreetReverb();
    pgr2::RaiseFrameCap();
}
}  // namespace

namespace pgr2 {
uint32_t race_fps = 30;  // the frame rate of races, 30 as on the console (src/game/hooks.cpp)
bool cpu_car_shadows = true;  // every car with the followed car's sun shadow (src/game/car_shadows.cpp)
bool car_self_shadows = true;  // every car shades itself, from its sun shadow map by day and its street light maps by night, Metal (src/game/car_self_shadow.cpp)
uint32_t car_self_shadow_strength = 100;  // percent of the self shadow's full effect
uint32_t street_light_reach = 200;  // street lights' shadow reach, percent of each light's radius (src/game/night_shadows.cpp)
uint32_t street_light_shadows = 1;  // the street lights' car shadows: 0 as the console, 1 (default) shadow maps (src/game/night_shadows.cpp)
bool cone_lighting = true;  // cones lit and shaded as the city around them, by day and by the street lights at night (src/game/cones.cpp)
bool menus_4x3 = true;   // the menus at 4:3 with bars each side on a widescreen frame (src/game/hooks.cpp)
bool skip_intro = false;  // no intro movies at start (src/game/hooks.cpp)
bool hide_hud = false;    // no race HUD, for screenshots (src/game/hooks.cpp)
uint32_t fov_percent = 100;  // the race cameras' field of view, percent of the console's (src/game/hooks.cpp)
uint32_t draw_distance_percent = 100;  // how far the race cameras see, percent of the console's (src/game/hooks.cpp)
uint32_t object_distance_percent = 300;  // how far small trackside objects are drawn, percent of the console's (src/game/detail.cpp)
uint32_t car_detail = 2;  // 0 the console's, 1 high, 2 highest (src/game/detail.cpp)
bool mirror_detail = true;  // the mirror sees and draws as the main view does (src/game/detail.cpp)
bool mirror_light_pool = true;  // at night the mirror's road lit from its own view (src/game/mirror_pool.cpp)
bool tree_detail = true;  // trees at full detail at any distance (src/game/detail.cpp)
bool flags_always_wave = true;  // the hanging flags keep waving however small they are on screen (src/game/flags.cpp)
bool planar_water = true;  // water reflects the world in its plane (src/game/planar_water.cpp)
bool water_area_cull = true;  // the reflection draws only what the visible water can show
uint32_t water_scale = 100;  // the reflection's size, percent of the frame's
uint32_t water_update = 1;  // the reflection redrawn: 0 every frame, 1 every other frame while frames run over budget, 2 always every other frame
uint32_t water_far_detail = 2;  // which far, small city blocks the reflection leaves out: 0 none, 1 few, 2 some, 3 most
bool car_reflections = true;  // every car reflects the live cube, not only the followed one (src/game/car_reflections.cpp)
bool cars_in_reflections = true;  // the reflection cube shows the other cars (src/game/car_reflections.cpp)
bool traced_reflections = false;  // cars reflect each other by rays traced on the GPU, Metal (src/game/car_reflections.cpp)
uint32_t reflection_far = 0;      // the reflection cube's far plane in metres, 0 the console's 30 (src/game/car_reflections.cpp)
uint32_t reflection_range = 0;    // its object range: 0 the console's (a tenth), 1 three times, 2 ten times (the main view's)
bool reflection_every_frame = true;   // every cube face every frame above 30, not each at 30 a second (src/game/hooks.cpp)
bool car_cubes = true;            // a reflection cube of its own for every other car
uint32_t baked_ao = 60;           // the city's baked ambient occlusion, percent as baked, 0 off; Metal (src/game/baked_ao.cpp)
uint32_t smoke_duration = 100;    // tyre smoke and dust, percent of the console's time (100: about 2.6 s); its tail timed at any frame rate (src/game/smoke.cpp)
uint32_t smoke_density = 300;     // tyre smoke particles a wheel, percent of the console's 50, each smaller (src/game/smoke.cpp)
uint32_t doppler = 100;           // Doppler, percent of real Doppler for the cars; 0 the game's own, milder (src/game/doppler.cpp)
bool engine_distortion = true;    // the DSP image's engine distortion on the FX-in engines (src/game/dsp_effects.cpp)
bool full_engine_sound = true;    // every car's engine from its uncompressed samples, whatever the field (src/game/sound_banks.cpp)
uint32_t synth_pops = 100, synth_whine = 100, synth_brightness = 100, synth_echo = 100;  // the synth's character, percent (src/game/engine_synth.cpp)
bool engine_extras = false;       // the recorded loops with the synth's pops, burble, limiter, bark and blow off over them
bool engine_synth = false;        // every car's engine made by the synth, tuned to that car (src/game/engine_synth.cpp)
uint32_t player_engine = 3;       // the player's engine, dB over the console's level, 0 to 12 (src/game/hooks.cpp PlayerEngineLevel)
bool street_reverb = false;       // the reverb shaped by the street around the listener (src/game/street_reverb.cpp)
bool engine_distortion_smooth = false;  // that distortion gentler, each engine layer softly saturated (dsp_effects.cpp)
bool smoke_physics = true;         // smoke stirred by the cars driving through it (src/game/smoke.cpp)
bool smoke_lighting = true;        // smoke darker where it is made in shade (src/game/smoke.cpp)
uint32_t depth_of_field = 1;      // the replay blur: 1 as a lens would (src/game/lens_blur.cpp), 0 the console's; Metal
uint32_t dof_strength = 100;      // the lens blur's widest radius, percent (100: 1.2% of the picture's height)
uint32_t motion_blur = 100;       // replays' motion blur, percent of a film camera's (0 off; src/game/motion.cpp); Metal
uint32_t car_cube_every = 1;      // each car's cube is redrawn one frame in this many (1: every frame)
uint32_t raster_w_world = 1;      // W-buffered draws' depth from their vertices: 0 cars only, 1 also the reflections, 2 also the race view (src/game/draw_filter.cpp)
bool car_cube_budget = true;      // while frames run over budget the farthest cars' cubes rest first (src/game/car_reflections.cpp)
uint32_t traced_range = 400;      // ray tracing: cars within this many metres of the camera go into the scene
uint32_t traced_ray = 60;         // ray tracing: the longest ray, metres
bool full_textures = true;  // every streamed texture at its full size from the city load (src/game/full_textures.cpp)
bool dlc = false;  // the Xbox Live city packs in T:\$C, on the disc's game (src/game/dlc.cpp)
}

// PGR2 asks for one vertical blank a frame in its menus and two in its races (D3D_PresentInterval), and steps its
// races by a fixed 1/30 s a frame; the runtime paces by that, so the default fps_cap of 60 runs both at console speed.

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Project Gotham Racing 2",  // window and splash
    .short_title = L"PGR2",               // message boxes
    .name = L"PGR2",                      // window classes, crash dumps, handover event
    .log = "pgr2",                        // log file prefix
    .settings = "pgr2.toml",              // settings file beside the exe
    .splash = L"splash",                  // optional splash.png or splash.bmp beside the exe
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe with its folders beside it.",
    .images = {{"default.xbe", "PGR2"}},  // each recompiled xbe and its exe, for title launches
    // game settings kept in the settings file
    .options = {{"skip_intro", &pgr2::skip_intro, nullptr, "Skip intro movies", "At the next start."},
                {"cpu_car_shadows", &pgr2::cpu_car_shadows, nullptr, "Sun shadows on every car", "Not on the console, where only the followed car has one; at once."},
                {"car_self_shadows", &pgr2::car_self_shadows, nullptr, "Cars shadow themselves",
                 "On by default: every car's mirrors, spoiler, arches and body shade it, other cars as well as yours: from the sun by day (other cars need \"Sun shadows on every car\"), and from each street light that casts its shadow on the road by night (needs the street light shadow maps); macOS (Metal) only; at once."},
                {"car_self_shadow_strength", nullptr, &pgr2::car_self_shadow_strength, "Cars' own shadow strength (%)",
                 "100 by default, 0 to 100: how much of their full effect the cars' own shadows have; at once."},
                {"menus_4x3", &pgr2::menus_4x3, nullptr, "Menus at 4:3",
                 "On by default: the menus, laid out for 4:3, keep their shape with bars each side on a wide screen; races stay wide. Off, they stretch as on a console set to widescreen; at once."},
                {"hide_hud", &pgr2::hide_hud, nullptr, "Hide the race HUD", "For screenshots and replays; at once."},
                {"fov_percent", nullptr, &pgr2::fov_percent, "Race camera field of view (%)",
                 "100 is the console's; 50 to 200, at once."},
                {"draw_distance_percent", nullptr, &pgr2::draw_distance_percent, "Draw distance (%)",
                 "100 is the console's; 25 to 400, from the next race. Experimental: most streets end before it."},
                {"object_distance_percent", nullptr, &pgr2::object_distance_percent, "Object distance (%)",
                 "300 by default, 100 (the console's) to 400: how far away posts, signs and other trackside objects are first drawn; may cost frame rate where there are many; at once."},
                {"car_detail", nullptr, &pgr2::car_detail, "Car detail",
                 "0 the console's, 1 high, 2 highest (the default): how far other cars keep their full shape; at once."},
                {"mirror_detail", &pgr2::mirror_detail, nullptr, "Full mirror detail",
                 "On by default: the mirror sees as far and draws as much as the main view; may cost frame rate on slower machines in the views with a mirror; at once."},
                {"mirror_light_pool", &pgr2::mirror_light_pool, nullptr, "Mirror night lighting",
                 "On by default: at night the road in the rear view mirror is lit by the street lights and the headlights of the cars behind, as the main view's road is (the console lights it from the main view); draws the night light pass a second time in the views with a mirror; at once."},
                {"tree_detail", &pgr2::tree_detail, nullptr, "Full tree detail",
                 "On by default: trees keep all their leaves and their fullest shape at any distance; may cost frame rate where there are many; at once."},
                {"flags_always_wave", &pgr2::flags_always_wave, nullptr, "Flags wave at any distance",
                 "On by default: the hanging flags keep waving however far away they are; off, as on the console, a flag small on screen stops in its last shape; at once."},
                {"planar_water", &pgr2::planar_water, nullptr, "Water reflections",
                 "On by default: water mirrors the city and cars around it, rather than a fixed picture of the city; draws the scene a second time where water is in view, so may cost frame rate there; at once."},
                {"water_area_cull", &pgr2::water_area_cull, nullptr, "Water reflection area culling",
                 "On by default: the water's reflection draws only what the visible water can show; at once."},
                {"water_scale", nullptr, &pgr2::water_scale, "Water reflection size (%)",
                 "100 by default: the reflection's size against the frame's, 25 to 100; lower costs less, slightly softer; at once."},
                {"water_far_detail", nullptr, &pgr2::water_far_detail, "Water reflection far detail",
                 "2 by default: which far, small city blocks the water's reflection leaves out. 0 none, 1 beyond 800 m with a radius under 20 m, 2 beyond 400 m under 50 m, 3 beyond 400 m under 100 m; higher costs less; at once."},
                {"water_update", nullptr, &pgr2::water_update, "Water reflection updates",
                 "1 by default: 0 every frame, 1 every other frame while frames run over budget, 2 always every other frame; at once."},
                {"car_reflections", &pgr2::car_reflections, nullptr, "Live reflections on every car",
                 "On by default: other cars reflect the street as yours does, rather than a fixed picture of the city; at once."},
                {"cars_in_reflections", &pgr2::cars_in_reflections, nullptr, "Cars in reflections",
                 "On by default: your car reflects the cars around it, which the console's reflections leave out; draws them into each reflection face, so may cost frame rate; at once."},
                {"traced_reflections", &pgr2::traced_reflections, nullptr, "Ray traced car reflections",
                 "Off by default: cars reflect each other and their own mirrors and spoilers by rays traced on the GPU, the city still from its reflection cube; macOS (Metal) only; may cost frame rate; at once."},
                {"reflection_far", nullptr, &pgr2::reflection_far, "Reflection cube distance (m)",
                 "0 the console's (30 m): how far the reflection cube sees; more may cost frame rate; at once."},
                {"reflection_range", nullptr, &pgr2::reflection_range, "Reflection cube object range",
                 "0 the console's (a tenth of each object's own), 1 three times that, 2 ten times (the main view's); at once."},
                {"reflection_every_frame", &pgr2::reflection_every_frame, nullptr, "Reflection cube every frame",
                 "On by default: above 30 fps every face is redrawn every frame; off, each face 30 times a second as on the console (cheaper); at once."},
                {"car_cubes", &pgr2::car_cubes, nullptr, "Every car reflects from where it is",
                 "On by default: every other car gets a reflection cube of its own, drawn from where it is, rather than reading yours; may cost frame rate; from the next race."},
                {"depth_of_field", nullptr, &pgr2::depth_of_field, "Replay blur (0-1)",
                 "1 by default: replays and demos blur out of focus things as a camera lens would; 0 the console's soft copy blended by depth; macOS (Metal) only; at once."},
                {"dof_strength", nullptr, &pgr2::dof_strength, "Replay blur strength (%)",
                 "100 by default, 25 to 300: how wide the camera blur gets; at once."},
                {"motion_blur", nullptr, &pgr2::motion_blur, "Replay motion blur (%)",
                 "100 by default, a film camera's: in replays and demos, moving things smear along their motion; 0 off, up to 200; macOS (Metal) only; at once."},
                {"car_cube_every", nullptr, &pgr2::car_cube_every, "Each car's reflection redrawn one frame in",
                 "1 (every frame) by default, up to 8: a higher number costs less frame rate, the cars' reflections update less often; at once."},
                {"raster_w_world", nullptr, &pgr2::raster_w_world, "Depth from vertices (0-2)",
                 "1 by default: the reflections' scenery takes its depth from its vertices, so the GPU skips hidden pixels; 2 the race view too (experimental: surfaces just behind others may show through); 0 off; at once."},
                {"car_cube_budget", &pgr2::car_cube_budget, nullptr, "Cars' reflections rest when slow",
                 "On by default: while frames run over budget the other cars' reflections are redrawn less often, the farthest car first; yours never; at once."},
                {"street_light_shadows", nullptr, &pgr2::street_light_shadows, "Street light shadows (0-1)",
                 "At night: 1 (default) the day's shadow map from each street lamp, the car's true shape, costs some frame rate; 0 as the console (hard edged); at once."},
                {"street_light_reach", nullptr, &pgr2::street_light_reach, "Street light shadow reach (%)",
                 "200 by default (100 the console's): each street light's radius for its car shadows, 50 to 400; more lights cast, and farther; at once."},
                {"cone_lighting", &pgr2::cone_lighting, nullptr, "Cone lighting",
                 "On by default: cones are shaded by the sun with shadows as dark as the buildings', and at night lit by the street lights and your headlights and cast shadows from the lamps; off, as the console (flat, faint shadows by day, none at night); at once."},
                {"baked_ao", nullptr, &pgr2::baked_ao, "Baked ambient occlusion (%)",
                 "60 by default, 0 off: the city's ambient occlusion, ray traced in the background as streets are first seen and kept in metalcache/ao; macOS (Metal) only; at once."},
                {"smoke_duration", nullptr, &pgr2::smoke_duration, "Tyre smoke duration (%)",
                 "100 by default (the console's, about 2.6 s): how long tyre smoke and dust last, 50 to 300; its fade the same at any frame rate; more particles from the next race."},
                {"smoke_density", nullptr, &pgr2::smoke_density, "Tyre smoke particles (%)",
                 "300 by default (100 the console's 50 a wheel): more, smaller puffs of the same smoke, 100 to 400; from the next race."},
                {"doppler", nullptr, &pgr2::doppler, "Doppler (%)",
                 "100 (real) by default: a car passing the camera drops in pitch as it would in the street; 0 the console's own, milder at speed; 50 or 150 for less or more; at once."},
                {"engine_distortion", &pgr2::engine_distortion, nullptr, "Engine distortion",
                 "On by default: the engine's console distortion (the DSP's filter, hard clip and filter); off plays the engine clean through the same route; at once."},
                {"full_engine_sound", &pgr2::full_engine_sound, nullptr, "Full engine sound",
                 "On by default: every car's engine from its uncompressed sounds (the console only yours, in races of up to 4 cars; about 1.1 MB more memory a car); off as the console; from the next race."},
                {"engine_synth", &pgr2::engine_synth, nullptr, "Synth engines",
                 "Off by default: on, every car's engine is made live by a synthesiser tuned to that car, in place of its recorded loops; experimental; at once."},
                {"engine_extras", &pgr2::engine_extras, nullptr, "Synth extras over the samples",
                 "Off by default: on (with the synth off), the engine stays the recorded loops, with the synth's pops, burble, limiter, bark and turbo blow off over them; at once."},
                {"synth_pops", nullptr, &pgr2::synth_pops, "Synth pops and burble (%)",
                 "100 by default: how much the synth crackles and bangs off the throttle, 0 none, up to 200; at once."},
                {"synth_whine", nullptr, &pgr2::synth_whine, "Synth turbo and blower whine (%)",
                 "100 by default: the synth's turbo whine and supercharger, 0 none, up to 200; at once."},
                {"synth_echo", nullptr, &pgr2::synth_echo, "Synth pops echo (%)",
                 "100 by default: how much more the street's echo answers the synth's pops and barks than its steady engine; 0 none, up to 300; at once."},
                {"synth_brightness", nullptr, &pgr2::synth_brightness, "Synth brightness (%)",
                 "100 by default: how bright the synth's exhaust is, 50 to 150; at once."},
                {"player_engine", nullptr, &pgr2::player_engine, "Your engine (+dB)",
                 "3 by default, 0 the console's level: your car's engine louder against the other cars and the rest of the mix, up to 12 dB; at once."},
                {"street_reverb", &pgr2::street_reverb, nullptr, "Street reverb",
                 "Off by default (the game's one reverb): on, echoes and a tail shaped by the street around the camera, its width, its buildings' height and any ceiling; at once."},
                {"engine_distortion_smooth", &pgr2::engine_distortion_smooth, nullptr, "Smooth engine distortion",
                 "Off by default (the console's hard clip): on, each engine layer is saturated softly and apart, a gentler grit without the crackle; at once."},
                {"smoke_physics", &pgr2::smoke_physics, nullptr, "Smoke stirred by cars",
                 "On by default: cars driving through tyre smoke drag it along, push it aside and swirl it; at once."},
                {"smoke_lighting", &pgr2::smoke_lighting, nullptr, "Smoke lit by the sun",
                 "On by default: tyre smoke made in a building's shade is darker than smoke made in the sun, as the cars are lit; at once."},
                {"traced_range", nullptr, &pgr2::traced_range, "Ray traced cars range (m)",
                 "400 by default: cars this close to the camera are in the ray traced scene; at once."},
                {"traced_ray", nullptr, &pgr2::traced_ray, "Ray traced reflection length (m)",
                 "60 by default: how far a traced reflection reaches; at once."},
                {"full_textures", &pgr2::full_textures, nullptr, "Full size textures",
                 "On by default: every city texture at full size from the start of a race, rather than the small version until you are near; uses up to 60 MB more memory; from the next race."},
                {"race_fps", nullptr, &pgr2::race_fps, "Race frame rate",
                 "30 (the console's), 60, 90, 120 or 144; at the next start. Same physics. Above 60 busy streets dip on most CPUs."},
                {"dlc", &pgr2::dlc, nullptr, "Xbox Live DLC cities (experimental)",
                 "Paris and Long Beach from your packs in hdd\\E\\TDATA\\4d53004b\\$C (WINDOWS.md); at the next start."}},
    .load = LoadOld,                      // reads more from the settings file's toml::table
    .save = nullptr,                      // writes more into it
    .init = Init,                         // after the settings load, before the window and boot
    .loaded = pgr2::StreetReverbLoaded,   // image in memory, before its entry point runs: the street reverb may read it
    .window = nullptr,                    // the game window is up
    .message = nullptr,                   // window messages first; true takes one
    .ui = nullptr,                        // ImGui drawing each frame
    .pad = nullptr,                       // changes a polled pad
    .rumble = nullptr,                    // changes a rumble before it is set
    .achievements = pgr2::AchievementSet(),  // conditions on guest memory, checked each frame
    // the North American release (region NA+Japan, version 5): its default.xbe differs from the PAL one (version 2)
    // only in the signature and certificate, every section byte for byte the same. Media patched copies of either (run
    // from a modded console's hard disk): one byte, 0x193964 jge to jmp after XapiVerifyMediaInDrive in the XAPI start,
    // code the host replaces
    .same_code = {"676895b86f01938804c5f1cdcad8b44044295cb4", "ec6e902fc167de349f1dc1838a7441dfff932c62",
                  "acd776330a9b903fd567b544cf7ece0f612f6c7d", "702b79fd3bc844a413cbc26404718b1bf7e44e87"},  // a package is built from one of them
    .wheel = pgr2::WheelFeel,  // a steering wheel's force feedback follows the player's car
    .send_level = pgr2::MusicLevel,  // the radio, heard through the effect sends, at the music volume
    .dsp_effect = pgr2::DspEffect,  // the engines' distortion, for their FX-in voices
    .fx_send = pgr2::FxSend,        // its Smooth form saturates each engine layer apart
    .reverb_street = pgr2::StreetReverbPoll,  // Reverb: Street, the reverb shaped by the street around the listener
    .sharpen_2d = true,
    .languages = {1, 2, 3, 4, 5, 6, 7, 8},  // the disc's; Portuguese has text files but the game runs it as English              // menus, HUD and text drawn from enlarged, sharpened copies of their textures
    .auto_fills_screen = true,  // "From Screen" on an ultrawide: the 3D views widened to it, the HUD 16:9 (hooks.cpp ApplyAspect)
    .fills_narrow_screens = true,  // a 16:10 screen: the 4:3 mode, its 3D views widened (src/game/hooks.cpp ApplyAspect)
    .menu = pgr2::Menu,  // the Recomp page's sections, shown by the settings window too (src/game/settings_entry.cpp)
    .fill_follows_live = true,  // its views are reshaped when that changes in play (hooks.cpp Reshape)
    .sender_level = pgr2::PlayerEngineLevel,  // Your Engine: the player's engine louder
    .sender_dry_level = pgr2::EngineSynthDryLevel,  // Engine Samples: Synth also takes the loops' direct copy out
    .fx_source = pgr2::EngineSynthSource,  // and goes into the engine bins before their effect
};
