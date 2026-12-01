#pragma once

#include <Poseidon/Graphics/Rendering/Lighting/CombatLights.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/FrameLights.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Film lights (video-production only, 2026-11-30): invisible lights a shoot
// script places to light a shot the way a film set does (key, fill, rim and
// kicker, a practical's boost, a large soft bounce). The owner's decision: any
// shot may use cinematic artificial light.
//
// A film light is a light source and nothing else: no flare, no glow sprite,
// no classic light behind it, no scatter in the air, no light on smoke or
// dust, no flash response. It shades surfaces through the combat light path
// of the remastered renderer (CombatLights.hpp, FrameLights.hpp): linear HDR,
// the ball falloff E = I * window / (1 + d^2 / size^2), the ball's horizon
// (a large size wraps round a face like a softbox), the combat shadow mask
// when it casts a shadow, and, for a spot, a soft cone. It is not scaled by
// the day or the twilight: the crew sets its level.
//
// Budget: film lights are a reserved class of the frame's combat lights. They
// lead the frame's list and every tile's, are never cut in favour of a fire,
// a flare or a burst (KeepFrameCombatLights), and a film light that casts a
// shadow takes a channel of the combat shadow mask ahead of every other light.
// At most kMaxFilmLights exist at once.
//
// Pure: no GL, no engine objects. The script commands (Game/Commands/
// GameStateExtFilmLights.cpp) parse their arguments here (FilmArg) and
// resolve the attachments once a frame through the resolver hook; the GL33
// backend turns each record into a frame light (FilmFrameLight).
//
// Works only where the combat lights do: remastered lighting with the tiled
// light list (both on by default). A film light within kGateCombatRange of the
// camera opens their gates (EngineGL33::UpdateFeatureGates).

namespace Poseidon::lighting
{

constexpr int kMaxFilmLights = 16;
static_assert(kMaxFilmLights < kMaxCombatFrameLights, "film lights leave room for the battle's lights");
// Film light ids in the shadow selection (ShadowCandidate::id) carry this bit,
// so they never meet a combat light's id.
constexpr std::uint32_t kFilmShadowIdBit = 0x80000000u;

// Limits (parsing clamps every value into them).
// (A daylight key 5 m off needs about 15; the cap keeps a surface at the core of the smallest source
// inside half precision before the exposure.)
constexpr float kFilmMaxIntensity = 1.0e4f;
constexpr float kFilmMinRange = 0.5f;
constexpr float kFilmMaxRange = 200.0f;
constexpr float kFilmMinSize = 0.05f;
constexpr float kFilmMaxSize = 10.0f;
constexpr float kFilmMinConeDeg = 1.0f;
constexpr float kFilmMaxConeDeg = 89.0f;
constexpr float kFilmMaxFadeSeconds = 600.0f;
constexpr float kFilmMinKelvin = 1667.0f; // the locus fit's floor
constexpr float kFilmMaxKelvin = 20000.0f;

// The crew's settings of one light.
struct FilmLightParams
{
    bool spot = false;
    float rgb[3] = {1.0f, 1.0f, 1.0f}; // linear colour, taken at luminance 1 (intensity sets the level)
    // Irradiance on a surface 1 m away that faces the light (linear rig units,
    // inside the cone for a spot): I at the core = intensity * (1 + size^2) / size^2.
    float intensity = 1.0f;
    float range = 30.0f;   // where the light ends (m), a smooth window
    float size = 0.25f;    // the source's radius (m): its wrap and the softness of its shadow
    float coneDeg = 25.0f; // a spot's half angle at the cone's edge
    float softness = 0.5f; // a spot's feathered share of the cone (0 hard edge, 1 from the axis)
    bool castShadow = false;
    bool on = true;
};

// Where a light is: a world position or a point on an object.
enum class FilmAnchorKind : std::uint8_t
{
    World,  // pos = [east, north, metres above the ground]
    Object, // pos = model offset [right, forward, up] from the memory point (or the model's origin)
};
struct FilmAnchor
{
    FilmAnchorKind kind = FilmAnchorKind::World;
    float pos[3] = {0.0f, 0.0f, 0.0f};
    int object = -1;   // Object: index into the call's object list (FilmArg::obj)
    std::string point; // Object: memory point name, "" = none
};

// Where a spot points: a direction, a world position or a point on an object.
enum class FilmAimKind : std::uint8_t
{
    Dir,    // v = world direction [east, north, up]
    Pos,    // v = [east, north, metres above the ground]
    Object, // v = model offset [right, forward, up]
};
struct FilmAim
{
    FilmAimKind kind = FilmAimKind::Dir;
    float v[3] = {0.0f, 1.0f, 0.0f};
    int object = -1;
    std::string point;
};

// A script value, as the commands hand it over (pure, so the parsing is unit
// tested without the script engine). An object is an index into the call's
// object list.
struct FilmArg
{
    enum class Type : std::uint8_t
    {
        Nil,
        Num,
        Str,
        Bool,
        Arr,
        Obj,
    };
    Type type = Type::Nil;
    float num = 0.0f;
    bool b = false;
    std::string str;
    int obj = -1;
    std::vector<FilmArg> arr;

    static FilmArg Num(float v);
    static FilmArg Str(const char* s);
    static FilmArg Bool(bool v);
    static FilmArg Obj(int index);
    static FilmArg Arr(std::vector<FilmArg> items);
};

// Everything a light is made of.
struct FilmLightSpec
{
    FilmLightParams params;
    FilmAnchor anchor;
    FilmAim aim;
};

// filmLightCreate [where, type, colour, intensity, range, spot, castShadow, size]; every argument after
// `where` is optional:
//   where:  [east, north, above ground] | object | [object] | [object, [right, forward, up]]
//           | [object, "memory point"] | [object, "memory point", [right, forward, up]]
//   type:   "point" | "spot"
//   colour: [r, g, b] (linear) | kelvin (1667 to 20000) | a name (FilmColourByName)
//   spot:   [aim, coneDeg, softness], aim = [east, north, up] direction | object | [object, offset or point]
// False with the reason in `why` on a malformed call; values out of range are clamped.
bool ParseFilmCreate(const FilmArg& args, FilmLightSpec& out, std::string& why);

// filmLightSet [handle, "key", value, "key", value, ...] from items[start]: applies the pairs in order onto
// `spec`, all or none. Keys: pos (a where), attach (a where), type, rgb, kelvin, colour, intensity, range, size,
// cone, softness, shadow, on, dir ([east, north, up]), aim (object, [object, offset or point]), aimPos ([east,
// north, above ground]), fade (seconds: this call's changes of intensity, colour and size ease in over it).
struct FilmSetResult
{
    float fade = 0.0f;
    bool anchorChanged = false;
    bool aimChanged = false;
};
bool ParseFilmSet(const FilmArg& args, int start, FilmLightSpec& spec, FilmSetResult& result, std::string& why);
bool ParseFilmWhere(const FilmArg& where, FilmAnchor& out, std::string& why);

// A colour temperature (kelvin) as a linear colour of luminance 1 (Planck's
// locus through the CIE 1931 observer, sRGB primaries, white at 6500 K).
void KelvinToLinearRgb(float kelvin, float out[3]);
// The named colours: "daylight" 5600 K, "noon" 5000 K, "overcast" 6500 K, "shade" 7500 K, "tungsten" 3200 K,
// "halogen" 3000 K, "fire" (a restrained fire practical: 2400 K half way to white), "candle" (1900 K a third of
// the way to white), "moonlight" (a cool blue, 9000 K with a little green taken out). False for an unknown name.
bool FilmColourByName(const char* name, float out[3]);

// The values a fade eases (intensity, colour, size).
constexpr int kFilmRampValues = 5;

struct FilmLightRecord
{
    std::uint32_t id = 0;
    FilmLightSpec spec;
    // The fade toward spec's values: from these at rampStart (seconds of
    // simulation), over rampSeconds (0: none).
    float rampFrom[kFilmRampValues] = {};
    double rampStart = 0.0;
    float rampSeconds = 0.0f;
    // This frame's place (engine world: x east, y up, z north), set by the
    // resolver; false while it has none (its object is gone).
    bool resolved = false;
    double pos[3] = {0.0, 0.0, 0.0};
    float dir[3] = {0.0f, -1.0f, 0.0f}; // a spot's unit beam
};

// The values a record lights with at `now` (the fade applied).
void FilmCurrentValues(const FilmLightRecord& r, double now, float& intensity, float rgb[3], float& size);

class FilmLightSet
{
  public:
    // A new light, or 0 when kMaxFilmLights exist.
    std::uint32_t Create(const FilmLightSpec& spec);
    // Replaces a light's settings; `fade` seconds of simulation from `now` ease its intensity, colour and
    // size from where they are now. Without a fade, a running fade goes on when its targets (intensity,
    // colour, size) did not change (a light moved each frame keeps fading); new targets apply at once.
    // False for an unknown id.
    bool Set(std::uint32_t id, const FilmLightSpec& spec, float fade, double now);
    bool Remove(std::uint32_t id);
    int Clear();
    const FilmLightRecord* Find(std::uint32_t id) const;
    FilmLightRecord* FindMutable(std::uint32_t id);
    std::vector<FilmLightRecord>& Records() { return _records; }
    const std::vector<FilmLightRecord>& Records() const { return _records; }
    bool Empty() const { return _records.empty(); }

  private:
    std::vector<FilmLightRecord> _records;
    std::uint32_t _nextId = 1;
};

// The game's set.
FilmLightSet& GFilmLights();

// The resolver: places every record (its object's position and memory point,
// its aim) once a frame, before the renderer reads them. The script commands
// install it; `now` is the simulation clock the fades run on.
using FilmResolveFn = void (*)(FilmLightSet& set);
void SetFilmResolver(FilmResolveFn fn);
// Runs the resolver when there are lights (nothing at all otherwise).
void ResolveFilmLights();
using FilmClockFn = double (*)();
void SetFilmClock(FilmClockFn fn);
double FilmClock();

// The light's sample at `now` as a combat light's (for the shadow score and the
// mask): core = size, intensity at the core, range. Intensity 0 when it is off
// or unplaced.
CombatLightSample FilmSample(const FilmLightRecord& r, double now);

// The record as a frame light, camera-relative to `cam` (engine world): an HDR
// entry of kind Combat with its cone. False when it lights nothing (off,
// unplaced, dark).
bool FilmFrameLight(const FilmLightRecord& r, double now, const double cam[3], FrameLight& out);

// The frame's combat list with film lights: `film[i]` marks a film light among
// `n` candidates (any order; `kinds` the others' kinds). Returns the indices
// kept, at most `cap`: every film light first (in their order), then the rest
// as KeepCombatLights keeps them in the slots left (all of them when they fit).
// With no film light it keeps what KeepCombatLights alone keeps.
std::vector<int> KeepFrameCombatLights(const bool* film, const CombatLightKind* kinds, int n, int cap);

// Film shadows first: before UpdateShadowSelection, every shadow-casting film
// light among `candidates` (an id with kFilmShadowIdBit and a score over 0)
// that holds no channel takes one at once. A free channel is left for it (the
// selection's empty channels take the strongest at once, and a film caster's
// score is FilmShadowScore); without one, the weakest channel held by a combat
// light is freed, with no hysteresis. Returns the channels freed. Nothing
// happens without a film caster.
int ReserveFilmShadowChannels(ShadowSelection& sel, const ShadowCandidate* candidates, int n,
                              int slots = kMaxShadowedCombatLights);
// A film caster's shadow score: above every combat light's, in the order of
// its own score (`score` its ShadowScore).
float FilmShadowScore(float score);

// The exposure meter the shoot scripts read (filmLightMeter): the factor that
// takes the rig's linear irradiance to the screen's linear value on a white
// surface this frame (the rig's exposure times the camera's), the sun or
// moon key's luminance and the sky fill's (rig units), and the night (0 day to
// 1). Published by the GL33 backend once a frame; zeros before the first.
struct FilmMeter
{
    float screenPerRig = 0.0f;
    float keyLum = 0.0f;
    float skyLum = 0.0f;
    float night = 0.0f;
    std::uint32_t frame = 0;
};
void PublishFilmMeter(const FilmMeter& m);
FilmMeter ReadFilmMeter();

} // namespace Poseidon::lighting
