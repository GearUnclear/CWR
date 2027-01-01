#pragma once

// The shared heat field (fire physics phase 0, HEAT-FIELD-DESIGN.md 3). Pure,
// no engine state; nothing in the game calls it yet.
//
// Everything that burns publishes heat sources each fixed step (grass flame
// panels, shrubs, torching crowns, windows, roofs, pools, cars, embers);
// everything that can burn samples the field as a receiver and runs its own
// heat ledger (HeatLedger.hpp) on what it gets:
//   - incident radiation: tau E F with F the element-to-rectangle view factor
//     of the flame (a tilted sheet as an upright one of height L cos(tilt)
//     moved L sin(tilt) / 2 downwind), a point source chi_r Q cos / (4 pi r^2)
//     for points and for the far tiles' aggregates; (cap) overlapping flames
//     combined as grey emitters in random overlap (CombineRadiation below),
//     so the sum never passes the emissive power of the flames seen;
//   - flame contact inside the tilted flame volume (90 kW/m2 in its
//     continuous lower half, falling to 0 at the tip) and the pilot it gives;
//   - the plume above the flame tip (Heskestad's centreline excess, bent by
//     the wind, Gaussian across, h = 30 W/m2K on the receiver);
//   - ember flux: each source's brands land on a lognormal in distance
//     downwind with a normal crosswind spread (the consult: sigma_ln 0.7 for
//     fronts, 0.9 for houses; the cone narrows with wind).
//
// Determinism: a fixed step (the caller's), sources sorted by (tile, stable
// id) and summed in that order, draws from HeatHash01(id, step, seed); nothing
// depends on view, LOD or frame rate.
//
// Cost: sources live in 32 m tiles (a sorted key array, binary-searched); a
// sample reads the exact sources of its own and the 8 surrounding tiles and
// one aggregate point per farther tile whose radiant power reaches it at over
// qMinFarKwM2. Rebuild is a sort of the sources.

#include <Poseidon/World/Simulation/FireHeat.hpp>

#include <cstdint>
#include <vector>

namespace Poseidon::firespread
{

enum class HeatSourceKind : std::uint8_t
{
    Panel,   // a flame sheet: a grass cell's front piece, a burning wall
    Column,  // a round flame: a shrub, a torching crown, a car, a roof
    Opening, // a flame out of a window or door: radiates out of its face only
    Point,   // a far or small source: chi_r Q / (4 pi r^2)
    Pool,    // a liquid pool: a column of its diameter, Mudan's E
};

struct HeatSource
{
    std::uint32_t id = 0; // stable: cell key or object id; never 0
    HeatSourceKind kind = HeatSourceKind::Panel;
    float x = 0.0f, y = 0.0f, z = 0.0f;             // the flame's base centre (world m, y up)
    float axisX = 0.0f, axisY = 1.0f, axisZ = 0.0f; // unit flame axis (leans with the wind)
    float widthM = 1.0f;              // across (a panel's length along the front; a column's or pool's diameter)
    float flameM = 1.0f;              // flame length along its axis
    float depthM = 0.5f;              // a panel's flame depth (its thickness)
    float faceX = 0.0f, faceZ = 0.0f; // a panel's or opening's horizontal normal (0, 0: a panel faces each receiver)
    float emissiveKwM2 = 60.0f;
    float hrrKw = 0.0f;
    float radiantFrac = 0.3f;
    float contactKwM2 = 90.0f; // flame contact in its continuous part
    float emberRate = 0.0f;    // brands per second
    float emberMedianM = 10.0f;
    float emberSigmaLn = 0.7f;
    float emberCapM = 50.0f;
    // (route) its brands land as discrete events (HeatShadow::Brands), not as
    // a flux on the receivers round it (a burning building's: they reach
    // past the 3 x 3 tiles a sample reads)
    bool discreteEmbers = false;
};

struct HeatReceiver
{
    float x = 0.0f, y = 0.0f, z = 0.0f;    // the patch's centre
    float nx = 0.0f, ny = 0.0f, nz = 0.0f; // its outward normal (all 0: omnidirectional)
    float bottomM = 0.0f, topM = 0.5f;     // its vertical extent (world y)
    float sizeM = 0.5f;                    // its half size across
    std::uint32_t excludeId = 0;           // its own source (0 none)
    // (step 4) the bits of a source's id excludeId is matched on (all: one
    // source; a building's mask leaves out its parts' low bits: all its own)
    std::uint32_t excludeMask = 0xFFFFFFFFu;
};

struct HeatSample
{
    float qRad = 0.0f;                 // incident radiation (kW/m2)
    float qContact = 0.0f;             // flame contact (kW/m2)
    float contactShare = 0.0f;         // share of the patch inside a flame, 0..1
    float qConv = 0.0f;                // plume convection (kW/m2)
    float gasTempK = 293.0f;           // the hottest gas on it
    float emberFluxM2s = 0.0f;         // brands per m2 per s landing on it
    bool pilot = false;                // a flame within the pilot reach, or contact
    std::uint32_t top3[3] = {0, 0, 0}; // its strongest sources by id
    float top3Kw[3] = {0.0f, 0.0f, 0.0f};
    // (step 14) the way its heat comes from (horizontal, world): each
    // source's share (kW/m2) times the unit vector from the receiver to it,
    // summed (not unit; 0 with no heat)
    float fromX = 0.0f, fromZ = 0.0f;

    float Total() const { return qRad + qContact + qConv; }
};

class HeatField
{
  public:
    struct Params
    {
        float tileM = 32.0f;
        float ambientK = 293.0f;
        float qMinFarKwM2 = 1.0f; // a far tile's aggregate counts out to where it falls under this
        float pilotReachM = 1.5f; // a flame this close pilots a receiver
        float plumeHwM2K = 30.0f;
        float maxReachM = 120.0f;
        // (cap) combine overlapping flames' radiation (false: the plain sum,
        // the field before the cap; kept for the unit tests' comparisons)
        bool radiantOverlap = true;
    };

    HeatField() = default;
    explicit HeatField(const Params& p) : _p(p) {}

    // A step: clear the sources, set the step index, run seed and the wind
    // (m/s, world) the plumes and embers follow.
    void Begin(std::uint32_t step, std::uint32_t seed, float windX, float windZ);
    void Add(const HeatSource& s);
    // Sort and index; call after the last Add and before Sample.
    void Build();
    HeatSample Sample(const HeatReceiver& r) const;

    // Embers as discrete events: register the receivers' footprints (a box
    // along (ux, uz) with half sizes), then route a landing to the receiver
    // under it (its id, or 0 when it lands on none).
    void ClearFootprints();
    void AddFootprint(std::uint32_t id, float x, float z, float halfAlong, float halfAcross, float ux = 1.0f,
                      float uz = 0.0f);
    std::uint32_t RouteEmber(float x, float z) const;

    std::uint32_t StepIndex() const { return _step; }
    std::uint32_t Seed() const { return _seed; }
    std::size_t SourceCount() const { return _src.size(); }
    // (people) the step's sources, after Build (the hot ground, FireBurn.hpp)
    const std::vector<HeatSource>& Sources() const { return _src; }
    std::size_t TileCount() const { return _tiles.size(); }
    // A deterministic draw for this step (an ember's fate, a flicker).
    float Draw01(std::uint32_t id, std::uint32_t salt = 0) const { return HeatHash01(id, _step * 16u + salt, _seed); }
    const Params& GetParams() const { return _p; }

  private:
    struct Tile
    {
        std::uint32_t key = 0;
        std::uint32_t first = 0, count = 0;
        float powerKw = 0.0f;                  // radiant power, sum chi_r Q (kW)
        float cx = 0.0f, cy = 0.0f, cz = 0.0f; // its power-weighted centre
        float reachM = 0.0f;
        float blackKw = 0.0f; // (cap) its power-weighted RadiantBlackKwM2
    };
    struct RadAcc; // (cap) a sample's radiation per sector (HeatField.cpp)
    struct Footprint
    {
        std::uint32_t id;
        float x, z, ha, hc, ux, uz;
    };
    std::uint32_t KeyOf(float x, float z) const;
    const Tile* FindTile(std::uint32_t key) const;
    void AddSource(const HeatSource& s, const HeatReceiver& r, HeatSample& out, RadAcc& rad) const;

    Params _p;
    std::uint32_t _step = 0, _seed = 0;
    float _windX = 0.0f, _windZ = 0.0f;
    std::vector<HeatSource> _src;
    std::vector<Tile> _tiles;
    // (route) the tiles as a flat array over their extent (index + 1; 0 none)
    // when it is small enough, so a sample's ring finds them without a search
    std::vector<std::uint32_t> _flat;
    std::int32_t _flatX0 = 0, _flatZ0 = 0, _flatW = 0, _flatH = 0;
    float _maxTileReach = 0.0f;
    std::vector<Footprint> _feet;
};

// The radiation from one source on one receiver (kW/m2), as Sample sums it;
// (cap) viewF, when given, gets its view factor (times the receiver's
// orientation; a point source's q / (tau E)).
float HeatSourceRadiation(const HeatSource& s, const HeatReceiver& r, float* viewF = nullptr);

// (cap) Overlapping flames (squad-1122 cap consult, Fable 2026-11-23; the
// view-factor summation rule and grey-body bound, Siegel and Howell, Modest):
// the view factors from one facet sum to at most 1 (its hemisphere), and the
// flux on it cannot pass the black-body emissive power sigma Tf^4 of the
// hottest flame it sees. Two flames in the same line of sight do not add:
// their opacities do, 1 - (1 - eps1)(1 - eps2). So each source is a grey
// emitter of opacity a = eps F (eps = E / sigma Tf^4, Tf kRadiantFlameK,
// at most 1) and the sources overlap at random:
//   q = (1 - prod(1 - a_i)) * sum(tau_i E_i F_i) / sum(a_i)
// (order-free; the plain sum for small F; at most the largest tau E / eps).
// Random overlap under-reads flames that stand side by side (two at F 0.4:
// 0.64 for 0.8), so it runs per horizontal sector (kRadiantSectors round the
// receiver, the consult's 8 azimuth bins) and the sectors add, the total
// opacity held to the hemisphere (sum of the sectors' over 1: scaled to 1).
// Contact stays apart (the receptors take max(contact, radiation): the
// flame's own radiation is in Frankman's 80 to 130 kW/m2).
constexpr float kRadiantFlameK = 1100.0f; // a grass and brush flame (HEAT-FIELD-DESIGN 3)
constexpr int kRadiantSectors = 8;
// sigma Tf^4 at kRadiantFlameK (83 kW/m2), or a hotter source's own E
float RadiantBlackKwM2(float emissiveKwM2);
// Two fluxes from flames of black-body power blackKwM2 in random overlap: a
// + b - a b / black (order-free, at most black); the gap ledgers' rule.
float CombineRadiation(float aKwM2, float bKwM2, float blackKwM2);

} // namespace Poseidon::firespread
