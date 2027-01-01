#pragma once

#include <cstdint>
#include <vector>

// The cloud field: where the volumetric clouds stand in the world, and the
// noise that shapes them. Pure CPU, no GL (EngineGL33_CloudField.cpp uploads
// the textures and marches them).
//
// The field is a tiling map over the ground in world metres. Its values are
// histogram-equalised, so a threshold covers an exact share of the sky, and
// the share comes from the weather (1 - sky-through, the number the light rig
// dims the sun by). Two tiles of different size are mixed, so the 41 km repeat
// does not show and the clouds change slowly as they drift.

namespace Poseidon::remaster
{

// ---- The weather ------------------------------------------------------------
struct CloudWeather
{
    float cover = 0.0f; // the share of the sky the field covers
    float deck = 0.0f;  // 0 separate cumulus .. 1 a closed layer
    float storm = 0.0f; // 0 .. 1 the last of the sky-through gone: the rain deck
    float tall = 0.0f;  // the tallest cloud's height in the slab (0..1)
};
// The clouds of a sky-through (Landscape::SkyThrough, 1 clear .. 0 overcast).
// It moves with every 0.001 of overcast, so the clouds grow without steps.
CloudWeather CloudWeatherFor(float skyThrough);

// ---- The field --------------------------------------------------------------
constexpr int kCloudFieldSize = 512;
constexpr float kCloudFieldTile = 40960.0f;   // metres the first tile spans
constexpr float kCloudFieldTile2 = 15360.0f;  // ... and the second
constexpr float kCloudFieldShare2 = 0.3f;     // the second tile's share in the sum
constexpr float kCloudFieldDrift = 25.0f;     // metres per unit of Landscape::CloudsPosition (9 m/s in broken weather)
constexpr float kCloudFieldDrift2 = 19.0f;    // the second tile's, a little slower
constexpr float kCloudFieldDriftDirX = 0.83f; // the way the clouds go (unit vector, east and north)
constexpr float kCloudFieldDriftDirZ = 0.557f;
constexpr float kCloudFieldOriginX = 38000.0f; // where the tiles start in the world (m)
constexpr float kCloudFieldOriginZ = 25000.0f;

// RGBA16, size x size, tiling: r the cumulus cells (equalised), g the second
// tile's patches (equalised), b how tall the clouds grow here, a the fibres
// of the thin high cloud (equalised). size a power of two >= 64.
std::vector<std::uint16_t> BuildCloudField(int size, std::uint32_t seed);

// The value the mixed field exceeds over `cover` of the ground: the sum of two
// independent uniform values weighted 1 - kCloudFieldShare2 and
// kCloudFieldShare2 has a trapezoid for its distribution.
float CloudFieldThreshold(float cover);

// How far a tile has drifted at a clouds position, wrapped to [0, tile) in
// double precision (the position grows without end); origin is the tile's start (m).
float CloudFieldDriftWrapped(double cloudsPosition, float metresPerUnit, float direction, float tile,
                             float origin = 0.0f);

// Where the clouds of one mission stand: how far they have drifted, and how the
// two tiles lie over the island (m). Each island, mission and date has its own
// sky, the same one on every PC and at every start of it.
constexpr float kCloudFieldGameSpeed = 0.35f; // clouds position per second in a multiplayer game, whatever the weather
struct CloudPlace
{
    double position = 0.0; // as Landscape::CloudsPosition
    std::uint32_t seed = 0;
    float shift[4] = {}; // the first tile's x and z, the second's
};
// The seed of a mission's clouds, never 0 (0: the tiles lie where they always did).
std::uint32_t CloudPlaceSeed(const char* island, const char* mission, int year, int dayOfYear);
CloudPlace CloudPlaceFor(double position, std::uint32_t seed);

// The shadowed share of the ground for a sun this high: the clouds' sides
// throw shade too, the more the lower the sun.
constexpr float kCloudFieldThrough = 0.22f; // the light a cumulus lets through to its shadow
float CloudFieldShadowShare(const CloudWeather& weather, float sunElevationDeg);

// The shadow map is drawn a strip at a time, each strip again after
// kCloudShadowEvery seconds at the soonest: the wind takes the clouds less than
// a tenth of a texel on in that time. A faster frame rate draws fewer of them,
// not more. Two go at once where a round of single ones would take too long:
// while the weather changes (each round showed as a step in the light on the
// land), and at a slow frame rate or in fast time.
constexpr int kCloudShadowStrips = 16;
constexpr float kCloudShadowEvery = 0.25f; // s of simulation time
constexpr float kCloudShadowSlow = 0.5f;   // a round that takes longer than this goes by twos
constexpr float kCloudShadowGap = 3.0f;    // s without any: the whole map is drawn anew
struct CloudShadowTurn
{
    bool whole = false; // the whole map, not blended
    int strips = 0;     // how many of the next strips (with whole: all)
    float share = 0.0f; // ... and their share over what stood there
};
// now, stripAt, lastAt: the simulation time, that of the next strip's last draw
// and of the last draw of any (s). fresh: there is no map yet, or the weather,
// the sun or the camera has jumped. changing: the weather is on the move.
// seconds: how long a shade takes to come in.
CloudShadowTurn CloudShadowTurnFor(float now, float stripAt, float lastAt, bool fresh, bool changing, float seconds);

// ---- The shape noise ---------------------------------------------------------
constexpr int kCloudShapeSize = 128; // RG8: r billows (round bumps on a soft base), g soft lumps
constexpr int kCloudDetailSize = 64; // R8: small round bumps
std::vector<std::uint8_t> BuildCloudShapeNoise(int size, std::uint32_t seed);
std::vector<std::uint8_t> BuildCloudDetailNoise(int size, std::uint32_t seed);

} // namespace Poseidon::remaster
