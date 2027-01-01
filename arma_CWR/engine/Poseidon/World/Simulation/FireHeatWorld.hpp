#pragma once

// The heat field in shadow mode (fire physics phase 0, step 4: RESOLVE-PLAN
// section 4, HEAT-FIELD-DESIGN.md 5 S5, OBJECTS-DESIGN.md G1). With
// Params::heat on, FireWorld builds one HeatField each fixed heat step from
// what burns (the grid's flaming cells as flame panels along their front,
// torching crowns, flaring shrubs, the object fires: wrecks, building windows
// and roofs, the tanker's pool, their embers) and runs a receptor inventory
// against it (each registered building's walls, windows, eaves and roof, each
// parked vehicle near the front, each bush near the front). The receptors
// step their own HeatLedger and FireHeat states and log the moment they would
// ignite (UDFIRE;event=receptor) beside what today's model did. Nothing here
// changes any behaviour: today's coin flips, delays and spread stay in charge.
//
// Determinism: the heat step is fixed on the grid's own clock (kHeatStepSec),
// the cells' flames are read off their state at that step's sim time (never
// the display clock), sources are sorted by stable id (HeatField::Build),
// every draw is HeatHash01(receptor id, step, run seed), and nothing reads
// the view, a level of detail or the frame rate. The object fires come from
// their owners' own clocks (today's, frame based).
//
// Cost: 16 m heat tiles (a sample reads its own 3 x 3 tiles exactly, at most
// 36 cells' panels, the rest as one point a tile), objects asleep unless a
// source can reach them (HeatShadow::Near), at most kHeatMaxSamplesPerStep
// samples a step (the rest wait, round robin), every kHeatStepSec of fire
// time, never every frame.

#include <Poseidon/World/Simulation/FireHeat.hpp>
#include <Poseidon/World/Simulation/FireObjects.hpp>
#include <Poseidon/World/Simulation/FireShell.hpp>
#include <Poseidon/World/Simulation/FireSpread.hpp>
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>
#include <Poseidon/World/Simulation/HeatField.hpp>
#include <Poseidon/World/Simulation/HeatLedger.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace Poseidon::firespread
{

// ---- Tunables ----
constexpr float kHeatStepSec = 0.5f; // the receptors' fixed step on the grid's clock (two grid steps)
constexpr int kHeatStepsPerFrameMax = 4;
constexpr float kHeatTileM = 16.0f; // the field's tiles: a sample reads 48 m square exactly
// (b911) about 2.3 us a sample (the cost test): 400 keep a step near 1 ms;
// the rest wait their turn (round robin, at most a few steps), a burning
// building's compartments stepping on unsampled meanwhile. A frame starts no
// second step once kHeatFrameBudgetMs is spent (FireWorld::HeatShadowFrame).
constexpr int kHeatMaxSamplesPerStep = 400;
constexpr double kHeatFrameBudgetMs = 1.0;
// (route) A step's next part starts only while this much of the budget is left.
constexpr double kHeatPartStartMs = 0.3;
// The debug overlay's bands (kW/m2 on a patch): blue under 5, yellow to 13,
// red over (13: about where wood takes a pilot within minutes).
constexpr float kOverlayYellowKwM2 = 5.0f, kOverlayRedKwM2 = 13.0f;
// A patch takes at most this (kW/m2): overlapping flame sheets each see it
// with a view factor near 1 at contact range, and their sum is no flame's.
constexpr float kPatchMaxKwM2 = 150.0f;
// A grass panel's flame temperature (K) and its embers (brands a second per
// MW/m of a cell's front, 8 m wide; median distance m at 0 and per MW/m).
constexpr float kPanelFlameK = 1100.0f;
// (b911, the b911 consult, squad-1122\b911\consult.txt) grass makes almost no
// viable brands (Cheney and Sullivan 2008; Wilson 1988: firebreaks of 5 to 10
// m hold most grass heads without trees): 0.05 a second per MW/m of an 8 m
// cell's front, nothing under kPanelEmberMinMWm rising to full by
// kPanelEmberFullMWm, landing at a median of 3 m plus 2 m per MW/m, sigma_ln
// 0.6, at most 40 m (judgement, tag J). Was 2.0, 5 + 5 per MW/m, 0.7, 50 m
// (p0c's guess: about 40 times too many, which lit 7 of 10 edge houses).
constexpr float kPanelEmbersPerMWm = 0.05f, kPanelEmberMedianM = 3.0f, kPanelEmberMedianPerMWm = 2.0f;
constexpr float kPanelEmberMinMWm = 0.5f, kPanelEmberFullMWm = 3.0f, kPanelEmberSigma = 0.6f, kPanelEmberCapM = 40.0f;
// (step 16, the p16 consult: rate, ramp, median and sigma kept, J; Cheney and
// Sullivan 2008: rare grass spots to about 100 m in a strong wind) above
// kPanelEmberCapHighMWm the cap is kPanelEmberCapHighM.
constexpr float kPanelEmberCapHighMWm = 10.0f, kPanelEmberCapHighM = 100.0f;
// Emissive powers (kW/m2, OBJECTS-DESIGN.md B): a torching crown, a shrub,
// a window, a burning building's roof or body, a car.
constexpr float kTorchEmissive = 120.0f, kShrubEmissive = 80.0f, kOpeningEmissive = 84.0f;
constexpr float kBuildingEmissive = 100.0f, kCarEmissive = 65.0f;
// Ember chances per brand landing on a receptive patch (OBJECTS-DESIGN.md C),
// scaled by the fine fuel's ember chance against its 5% value. (b911, the
// b911 consult, all judgement J unless tagged) bedding or curtains through
// an open or broken window 0.05 (Manzello 2006, M), times the 60% of bedding
// smoulders that ever flame (Babrauskas and Krasny 1985, M); open eaves,
// pantile ends and vents 0.02 (Quarles 2011, M); a clean tile roof 0.00005
// over its whole plan (Blanchi and Leonard 2005); debris in a gutter or
// valley 0.02 (Ganteaume 2009, Ellis 2015, M/J); a shed's cladding gaps 0.03;
// its stored hay behind the door 0.1.
constexpr float kEmberPBedding = 0.05f * 0.6f, kEmberPEave = 0.02f, kEmberPRoof = 0.00005f, kEmberPDebris = 0.02f;
constexpr float kEmberPCladding = 0.03f, kEmberPHay = 0.1f;
// The receptive areas (m2): a window's opening (windward; none on the lee
// side), an open eave's gaps a metre of eave, a debris house's gutters and
// valleys, cladding's gaps a metre of wall, a shed's hay store. A barn always
// keeps hay, kShedHayShare of sheds do (fixed by position).
constexpr float kEmberAreaWindow = 0.3f, kEmberAreaEavePerM = 0.01f, kEmberAreaDebris = 0.6f;
constexpr float kEmberAreaCladdingPerM = 0.05f, kEmberAreaHay = 1.0f, kShedHayShare = 0.3f;
// (b911) A timber part lit by a grass flame's touch keeps flaming (the b911
// consult, after Babrauskas 2002 and Bartlett 2019: 40 mm and thicker go out
// once the flame passes): a window frame kFrameSustainShare, a fascia and
// its rafter tails (the eave; a fascia board about 22 mm over rafters of 50
// mm and more: the frame's share, judgement J) kEaveSustainShare, and then
// the attic behind it lights; otherwise it chars. A frame that keeps flaming burns kFrameBurnSec, cracks
// its glass out kFrameGlassShare of the time kFrameGlassMinSec to
// kFrameGlassMaxSec on (Skelly 1991, Mowrer 1998, M) and lights the room
// behind kFrameRoomShare of the time (a curtain within 0.2 m), fast growth.
constexpr float kFrameSustainShare = 0.10f, kEaveSustainShare = 0.10f, kFrameBurnSec = 900.0f;
constexpr float kFrameGlassShare = 0.7f, kFrameGlassMinSec = 300.0f, kFrameGlassMaxSec = 600.0f;
constexpr float kFrameRoomShare = 0.25f;

// ---- (route) Brands as discrete landings, the grass round a burning house ----
// The route consult (squad-1122\route\consult.txt; judgement J unless
// tagged), blended between the two days by the fine fuel's moisture
// (BrandDayShare: 0 at kDayTypicalM1h, 1 at kDayWorstM1h).
// A glowing brand on cured grass loses its chance with its flight,
// exp(-d / kBrandFlightDecayM) (Tarifa 1965 burning lifetimes).
constexpr float kBrandFlightDecayM = 300.0f;
// Per brand landing on a parked vehicle: a weathered canvas top (most roll
// off; a smoulder of kCanvasSmoulderMinSec..Max, one in kCanvasFlameShare
// going to flame, the rest a hole), an open cab's seats and floor (a
// smoulder of kCabSmoulderMinSec..Max, M/J), a wooden bed's debris or straw
// (on kBedDebrisShare of its area, flames in kBedDebrisMinSec..Max), its
// clean planks (Manzello deck tests, M). The share of a landing that meets
// each (by class; judgement): a jeep's top kJeepCanvasShare, the rest its
// open cab; a truck's cargo cover kTruckCoverShare (its bed beneath once the
// cover is gone); a car's open windows kCarCabShare.
constexpr float kBrandPCanvasTyp = 0.02f, kBrandPCanvasWorst = 0.05f;
constexpr float kCanvasSmoulderMinSec = 120.0f, kCanvasSmoulderMaxSec = 600.0f, kCanvasFlameShare = 1.0f / 3.0f;
constexpr float kBrandPCabTyp = 0.03f, kBrandPCabWorst = 0.08f;
constexpr float kCabSmoulderMinSec = 300.0f, kCabSmoulderMaxSec = 1800.0f;
constexpr float kBrandPBedDebrisTyp = 0.05f, kBrandPBedDebrisWorst = 0.15f, kBedDebrisShare = 0.15f;
constexpr float kBedDebrisMinSec = 60.0f, kBedDebrisMaxSec = 120.0f;
constexpr float kBrandPBedPlankTyp = 0.002f, kBrandPBedPlankWorst = 0.005f;
constexpr float kJeepCanvasShare = 0.7f, kTruckCoverShare = 0.6f, kCarCabShare = 0.1f;
// Per brand in a bush's crown: live foliage with little dead in it (a
// leafy bush, an olive), over 30% dead twigs or litter (a thicket, a reed
// clump).
constexpr float kBrandPBushLiveTyp = 0.003f, kBrandPBushLiveWorst = 0.02f;
constexpr float kBrandPBushDeadTyp = 0.015f, kBrandPBushDeadWorst = 0.08f;
// Burning debris from a house's eaves once its roof opens (kEaveDebrisPerM
// pieces a metre of eave over kEaveDebrisSec, kEaveDebrisOutShare past the
// 2 m apron, landing to kEaveDebrisOutM off the wall) and from its roof's
// collapse (kCollapseDebrisPerM over kHouseBurstSec, kCollapseDebrisOutShare
// past the apron, to kCollapseDebrisOutM); flaming, each lights the grass it
// lands in with EmberIgnitionChance times its cover.
constexpr float kEaveDebrisPerM = 2.0f, kEaveDebrisSec = 300.0f, kEaveDebrisOutShare = 0.15f, kEaveDebrisOutM = 3.0f;
constexpr float kCollapseDebrisPerM = 5.0f, kCollapseDebrisOutShare = 0.30f, kCollapseDebrisOutM = 4.5f;
constexpr float kDebrisApronM = 2.0f;
// The grass round a burning building as receptors (its windows', roof's and
// collapse's heat on a fine fuel ledger): kGroundPerSide points along each
// wall at each of kGroundOffM off it.
constexpr int kGroundPerSide = 2, kGroundRows = 2;
constexpr float kGroundOffM[kGroundRows] = {2.5f, 4.5f};
float BrandDayShare(float m1h);

enum class BrandKind : std::uint8_t
{
    Glowing, // a lofted brand (a building's)
    Debris,  // a burning piece off the eaves or the fallen roof
};
// One landing (HeatShadow::Brands): where and when (sim s), how far it flew,
// its source, its kind and a uniform for its chance on the ground.
struct BrandDrop
{
    double t = 0.0;
    float x = 0.0f, z = 0.0f, d = 0.0f, u = 0.0f;
    std::uint32_t source = 0;
    BrandKind kind = BrandKind::Glowing;
};
// A point of grass round a burning building (FireWorld finds its fuel).
struct GroundPoint
{
    float x = 0.0f, y = 0.0f, z = 0.0f, load1hKgM2 = 0.166f;
};
struct GroundReceptorSpec
{
    int index = -1; // its building's in FireWorld's list
    float x = 0.0f, z = 0.0f, reachM = 10.0f;
    std::vector<GroundPoint> pts;
};
// A ground patch whose ledger lit (HeatShadow::TakeGroundLit).
struct GroundLit
{
    int obj = -1, building = -1, patch = -1;
    float x = 0.0f, z = 0.0f;
    double t = 0.0;
    const char* route = "-";
};

// ---- Sources ----
// Stable source ids (never 0): a cell's panel is its index pair, its torch,
// an object fire and a shrub carry their own top bits.
constexpr std::uint32_t kHeatIdTorch = 1u << 30, kHeatIdObject = 2u << 30, kHeatIdShrub = 3u << 30;
std::uint32_t HeatCellId(std::int32_t i, std::int32_t j);
// (steps 12 and 13) A parked vehicle's burning parts as object fires: their
// ids carry this bit, the vehicle's receptor index and the part
// (VehiclePartFireId), so its own patches leave them out (they heat it
// through VehicleFire's own coupling).
constexpr std::uint64_t kVehiclePartFireBit = 1ull << 62;
std::uint64_t VehiclePartFireId(int vehicleIndex, int part);
std::uint32_t HeatObjectId(std::uint64_t objectFireId);
std::uint32_t HeatShrubId(float x, float z);

// A flaming cell's flame at sim time t, read off its state as the grid's own
// StrengthOf and FillView do on the display clock: on, its envelope (0..1),
// its flame length now and at full strength (m), its fireline intensity
// (kW/m), the front's rate (m/s), direction (unit; 0 a point start) and
// crossing time (s), how far across the cell its front stands (0..1), and
// whether it is an ignition line's backing phase.
struct CellFlameNow
{
    bool on = false;
    float strength = 0.0f, flameM = 0.0f, flameMaxM = 0.0f, intensityKwM = 0.0f, rateMps = 0.0f;
    float frontX = 0.0f, frontZ = 0.0f, crossSec = 0.0f, across = 0.5f;
    float past = 0.0f; // s since the front crossed its far edge (0 not yet)
    bool backing = false;
};
CellFlameNow CellFlameAt(const Cell& c, double t, float stepSec);
// The lean of a flame (rad) along the wind: a unit axis.
void LeanAxis(float tiltRad, float windX, float windZ, float& ax, float& ay, float& az);
// A cell's flame panel (HEAT-FIELD-DESIGN.md 3): its flaming strip, R t_r
// deep (FlameEmissive at kPanelFlameK through that depth), along its front
// across the cell's width, at the front's place across the cell, leaning
// with the midflame wind (FlameTiltRad), its embers by its intensity; past
// its far edge on a side that borders a building's bare cell (builtSides,
// Cell::builtSides' bits) its strip runs on into that square, half a cell at
// most (BuiltRunOn: up to the apron). False: no flame.
bool CellPanelSource(std::uint32_t id, float cx, float cz, float groundY, float cellM, const CellFlameNow& f,
                     float residenceSec, float midflameMs, float windX, float windZ, std::uint8_t builtSides,
                     HeatSource& out);
// A torching crown: a column of the crown's width from its base up, its
// torch's flame now.
bool TorchSource(std::uint32_t id, float x, float z, float groundY, float treeH, float torchM, float windMs,
                 float windX, float windZ, HeatSource& out);
// A flaring shrub: a column of its crown's width, its flare's flame now.
bool ShrubSource(std::uint32_t id, float x, float y, float z, float radiusM, float flameM, float midflameMs,
                 float windX, float windZ, HeatSource& out);
// An object fire (its owner's heat: a wreck's body, a building's window,
// roof or body, a tanker's pool) as a source: a window an opening out of its
// face, a pool Mudan's, a box a column; its embers as it throws them. tilt
// its lean along the wind (the drawing's: ObjectFlameTilt, PoolFlameTiltRad).
// False for a fireball, a jet, smoke with no flame.
bool ObjectFireSource(const ObjectFire& of, float tiltRad, float windX, float windZ, HeatSource& out);

// ---- Receptors ----
enum class ReceptorKind : std::uint8_t
{
    Building,
    Vehicle,
    Plant,
    Ground, // (route) the grass round a burning building
};
enum class PatchKind : std::uint8_t
{
    Window,   // a wall's windows on a floor: frame (Cohen wood), shutters, glass, the room behind
    Eave,     // a side's eaves: fascia and rafter tails (weathered wood), its vents (embers)
    Roof,     // the tiles (embers on debris)
    Cladding, // a shed's or barn's timber wall
    Fence,    // a fence's face
    Underbody,
    Canvas,
    Cab,
    Tyres,
    Bed,
    Plant,  // a bush's crown
    Ground, // (route) a point of grass round a burning building
};
const char* PatchKindName(PatchKind k);

struct BuildingReceptorSpec
{
    int index = -1; // in FireWorld's building list
    BuildingKind kind = BuildingKind::StoneHouse;
    std::string name;
    float cx = 0.0f, cz = 0.0f, y = 0.0f;
    float ax = 1.0f, az = 0.0f, bx = 0.0f, bz = 1.0f;
    float hx = 1.0f, hz = 1.0f, h = 3.0f, wallM = 2.0f;
    WallFrame walls;
    std::uint32_t seed = 0;
    // its windows' rows (FireSpreadWorld.cpp's: sill and head heights, the
    // upper floor's lift and from what wall height it has one)
    float sillM = 1.0f, headM = 2.1f, upperM = 2.9f, upperFromM = 5.0f;
};
struct VehicleReceptorSpec
{
    int index = -1; // FireWorld's own count
    VehicleClass cls = VehicleClass::Car;
    std::string name;
    float x = 0.0f, z = 0.0f, y = 0.0f;
    float ux = 0.0f, uz = 1.0f; // its long axis (unit)
    float halfL = 2.0f, halfW = 0.9f, heightM = 1.8f;
    float fuelL = 50.0f;
    bool litterUnder = true;
    std::uint32_t seed = 0;
};
struct PlantReceptorSpec
{
    int index = -1; // in FireWorld's plant fire list
    std::string name;
    float x = 0.0f, z = 0.0f, y = 0.0f, h = 1.0f, r = 0.5f;
    bool deadRich = false; // (route) a thicket's or reed clump's dead twigs and litter
};

// One receptor patch: its receiver, its kind, its place on the object (the
// side: 0 +z, 1 -z, 2 +x, 3 -x of a building's own frame; a floor; the
// compartment zone it opens on), its ember route, its ledgers and what it
// took at the last step.
struct HeatPatch
{
    HeatReceiver r;
    PatchKind kind = PatchKind::Window;
    std::int8_t side = -1, floor = 0, zone = -1;
    float emberAreaM2 = 0.0f, emberP = 0.0f;
    LedgerLaw law;
    LedgerState ledger;
    LedgerState scorch; // a plant's leaf scorch
    float q = 0.0f, qPeak = 0.0f, ember = 0.0f;
    bool contact = false, pilot = false;
    bool ignited = false, scorched = false;
    std::uint32_t id = 0;
    // (b911) a frame that keeps flaming: when its glass goes (sim s; < 0 none)
    double frameAt = -1.0;
    // (b911) a second ember route on the patch (a roof's debris, a shed's
    // hay): its area and chance, the share of successes that took there
    float ember2AreaM2 = 0.0f, ember2P = 0.0f;
    // (route) a ground patch: its fine fuel's load, its grass gone (burnt,
    // burning, bare: never sampled again)
    float load = 0.0f;
    bool dead = false;
    // (step 14) a plant's heat by the side it came from (HeatSample::fromX,
    // fromZ summed over its steps: kW/m2 x steps), and the fire clock its
    // leaves began to brown (its scorch ledger at the law's threshold) and
    // its foliage lit (< 0 not yet)
    float heatDirX = 0.0f, heatDirZ = 0.0f;
    double scorchClock = -1.0, igniteClock = -1.0;
    // (step 16) a vehicle patch's flame contact: seconds in this touch, and
    // seconds since the flame last touched it (VehicleContactCut)
    float contactS = 0.0f, contactGapS = 0.0f;
};
// (step 16, the p16 consult: Anderson 1969 tr = 384 / sigma, about 7 s for
// fuel model 1, M) A point of a parked vehicle sees a passing grass flame for
// the flame's residence time, not for the whole time the cell's flaming strip
// (its depth and the patch's own size) overlaps the patch: a vehicle patch's
// contact flux counts for its residence time (the pad's, the cell's under it)
// in each touch, then only its radiation; a touch ends after
// kVehicleContactGapS without flame.
constexpr float kVehicleContactGapS = 2.0f;

// (step 14) A plant's scorch and flare from its ledgers (HeatShadow::PlantHeat):
// its scorch level (its leaf scorch ledger against the law's threshold,
// unclamped: 1 the leaves at the lethal dose), when it began (fire clock;
// < 0 not yet), the unit way its heat came from (0, 0: none yet), whether and
// when its foliage lit (fire clock), its peak flux.
struct PlantHeatState
{
    float level = 0.0f;
    double scorchClock = -1.0;
    float fromX = 0.0f, fromZ = 0.0f;
    bool ignited = false;
    double igniteClock = -1.0;
    float qPeak = 0.0f;
};
// (step 14) A plant's patch, once its heat's side is known, is its crown's
// face toward it: its centre this share of the crown's radius out, its half
// size the rest.
constexpr float kPlantFaceOffset = 0.6f;
// (step 14, heat on) A bush's, reed clump's or olive's scorch from its leaf
// scorch ledger (HeatShadow::PlantHeat): none under the law's lethal dose
// (level 1: 47 s at 10 kW/m2, 16 s at 25; Van Wagner 1973, Michaletz and
// Johnson 2007, M), then browning from the ground up, higher on the side its
// heat came from (the shader's 20% side tilt). (step 16, the p16 consult, J
// for the look) no jump at level 1 (it was 25% of its height at once): the
// brown share is smoothstep((level - 1) / (kHeatScorchFull - 1)), full at
// level 3.5 (3 to 4: the earlier consult's 1 to 3 min at 10 kW/m2 is levels
// 1.3 to 3.9), and the drawn top follows it with a kHeatScorchLagSec time
// constant (30 to 90 s) so it grows over a minute or more, never snaps;
// kHeatScorchRiseSec stays the shader's own rise of each new top.
constexpr float kHeatScorchFull = 3.5f, kHeatScorchRiseSec = 2.0f, kHeatScorchLagSec = 45.0f;
inline float HeatScorchTopM(float level, float h)
{
    if (level < 1.0f)
        return 0.0f;
    const float x = std::clamp((level - 1.0f) / (kHeatScorchFull - 1.0f), 0.0f, 1.0f);
    return h * x * x * (3.0f - 2.0f * x);
}
// The drawn top after dtSec, following the ledger's top (first order).
inline float HeatScorchLagTopM(float drawnM, float targetM, float dtSec)
{
    const float d = std::max(drawnM, 0.0f); // (< 0: none drawn yet)
    if (targetM <= d)
        return d; // leaves do not green again
    return d + (targetM - d) * (1.0f - std::exp(-std::max(dtSec, 0.0f) / kHeatScorchLagSec));
}

struct HeatShadowStats
{
    int sources = 0, tiles = 0, objects = 0, awake = 0, samples = 0, deferred = 0;
    double msBuild = 0.0, msSample = 0.0;
    long long steps = 0;
    // would-ignite and today's catches so far
    int bWould = 0, bToday = 0, bPassed = 0, vWould = 0, vWreck = 0, pWould = 0, pScorch = 0, pToday = 0;
    // (route) brands and debris thrown, brands that landed on a receptor,
    // their catches (a building's zone, a vehicle's part, a bush), grass
    // patches round burning buildings lit by their ledgers
    long long brands = 0, debris = 0, landed = 0;
    int landLit = 0, groundLit = 0;
};

struct HeatOverlayPoint
{
    float x = 0.0f, y = 0.0f, z = 0.0f, q = 0.0f, sizeM = 0.3f;
};

class SaveWriter;
class SaveReader;

// (step 15) A house's compartments as bytes (the save, the multiplayer sync).
void SaveHouse(SaveWriter& w, const House& h);
bool LoadHouse(SaveReader& r, House& h);
// A route or side name read back (the receptors keep their names as string
// literals): the same text at a fixed address for the run.
const char* InternFireName(const std::string& s);

class HeatShadow
{
  public:
    using Sink = std::function<void(const std::string&)>;
    HeatShadow();

    void Clear();
    // Where its event lines go (default the log, UDFIRE lines).
    void SetSink(Sink s) { _sink = std::move(s); }

    // ---- A step ----
    // step its index on the grid's clock, simT its sim time (s), fireClock
    // the fire's own clock at it (the logs' times, as today's passes), the
    // wind (10 m, world), the fine and live fuel moisture.
    void Begin(std::uint32_t step, std::uint32_t seed, double simT, double fireClock, float windX, float windZ,
               float m1h, float mLive);
    void AddSource(const HeatSource& s);
    // Sorts, indexes, and marks where the sources reach.
    void Build();
    // Samples the awake receptors, steps their ledgers and compartments, logs.
    void Step();
    // (route) The same step in parts (any split, the same results): begin,
    // then at most maxObjects objects at a time; true once it is done.
    void StepBegin();
    bool StepSome(std::size_t maxObjects);
    bool Stepping() const { return _stepOn; }
    // (route) The discrete brands this step (the building sources' embers,
    // their eaves' and collapse's debris), appended to out: deterministic
    // draws of (source, step, seed). Call after Step.
    void Brands(std::vector<BrandDrop>& out);
    // (route) A brand landed on a receptor (a building, a parked vehicle, a
    // bush) at sim time t: the first step at or after t takes it.
    void LandOn(int obj, double t);
    // (route) The grass round a burning building: its points as one object
    // (-1: none); a point gone (burnt, burning); the points whose ledgers lit
    // since the last call.
    int AddGround(const GroundReceptorSpec& s);
    void SetGroundDead(int obj, int patch);
    // Its m-th point's index in Patches() (-1 past its last).
    int GroundPatchIndex(int obj, int m) const;
    void TakeGroundLit(std::vector<GroundLit>& out);
    // A source can reach a circle (x, z, r) now.
    bool Near(float x, float z, float r) const;
    // The field's total flux (kW/m2) on an upright patch at (x, y, z) (omni):
    // the overlay's ground probes.
    float ProbeKwM2(float x, float y, float z, float halfH) const;

    // ---- Receptors (each once; returns its object index) ----
    int AddBuilding(const BuildingReceptorSpec& s);
    int AddVehicle(const VehicleReceptorSpec& s);
    int AddPlant(const PlantReceptorSpec& s);
    // A vehicle's ground under it (once known: cured grass or not), its end
    // (destroyed, gone: it stops being a receptor).
    void SetVehicleLitter(int obj, bool litter);
    // (step 16) its grass pad from the burning cell under it: the cured fine
    // load (kg/m2), the front's rate (m/s) and the residence time (s); kept
    // until its pad catches.
    void SetVehiclePad(int obj, float loadKgM2, float rosMps, float residenceS);
    void SetVehicleGone(int obj);
    // (step 12) A vehicle's parts as they burn now, whether its cab's shield
    // (steel and glass) is through, whether it stopped being a receptor
    // (nullptr / false: not a vehicle).
    const VehicleFire* VehicleFireOf(int obj) const;
    bool VehicleCabOpen(int obj) const;
    bool VehicleGone(int obj) const;
    // Today's model: a building passed (the front at its apron; caught or
    // not) and its first flame inside (fire clock; < 0 not caught); a plant
    // reached (contact, fire clock) and whether it flared.
    void TodayBuilding(int obj, double passClock, double firstFlameClock);
    void TodayPlant(int obj, double contactClock, bool flared);

    const HeatShadowStats& Stats() const { return _stats; }
    const HeatField& Field() const { return _field; }
    // The patches of the awake objects (their last flux): the overlay.
    void OverlayPoints(std::vector<HeatOverlayPoint>& out) const;
    // A building's (vehicle's, plant's) would-ignite fire clock (< 0 not).
    double WouldIgniteClock(int obj) const;
    int ObjectCount() const { return static_cast<int>(_obj.size()); }
    // ---- (b911, steps 9 and 10) the heat in charge of buildings ----
    // A building's compartments (nullptr: none, a fence, not a building).
    const House* HouseOf(int obj) const;
    // Its first flame by heat (a house's first zone alight, a fence's face):
    // true once, with what lit it (route: contact, radiant, ember, glass,
    // frame, script, fireball) and the side the heat came from (n, s, e, w, -).
    bool BuildingLit(int obj, const char** route = nullptr, const char** side = nullptr) const;
    // A direct start (a script's arson, a fireball over it): a ground room
    // (its windows blown out when breakGlass) or the attic alight now at g; a
    // fence's faces alight. False: none, or it already burns.
    bool IgniteBuildingNow(int obj, Growth g, bool attic, bool breakGlass, const char* why);
    // (kaiju beam heat) An extreme source's heat (energyKJ) into it through
    // its side's wall (0 +z, 1 -z, 2 +x, 3 -x of its own frame) on a floor
    // (its floors' count or more: its attic): its compartments answer by
    // DoseHouseExtreme (a room flashed at once, or the structural blast and
    // every zone flashed); a fence's faces alight. It is lit (BuildingLit)
    // at once. False: not a building receptor, gone, or nothing took.
    bool DoseBuildingNow(int obj, float energyKJ, int side, int floor, const char* why, ExtremeDose* out = nullptr);
    const std::vector<HeatPatch>& Patches() const { return _patches; }
    // (step 14) a plant receptor's ledgers as its look reads them (false:
    // not a plant)
    bool PlantHeat(int obj, PlantHeatState& out) const;
    // ---- (step 15) saving ----
    // Its whole state: the receptors (their patches, ledgers, compartments,
    // vehicles' parts), the last step's sources (the field rebuilt from them
    // at a load, so the hot mask and Near read as before), the landings and
    // the clocks. Load false: a version or layout it does not read (left clear).
    static constexpr std::uint32_t kSaveVersion = 1;
    static std::uint32_t SaveLayout();
    void Save(SaveWriter& w) const;
    bool Load(SaveReader& r, std::uint32_t version);

  private:
    struct Obj
    {
        ReceptorKind kind = ReceptorKind::Building;
        int index = -1;
        std::uint32_t seed = 0;
        std::string name;
        float x = 0.0f, z = 0.0f, y = 0.0f, reachM = 5.0f;
        int firstPatch = 0, patches = 0;
        // a building's compartments (none for a fence) and its kind
        bool hasHouse = false, fence = false;
        BuildingKind bkind = BuildingKind::StoneHouse;
        House house;
        bool houseOn = false; // stepping (touched once)
        double houseSimT0 = 0.0;
        // a vehicle's parts
        VehicleFire veh;
        bool vehOn = false, gone = false, litterKnown = false;
        bool partLogged[kVehicleParts] = {};
        bool wreckLogged = false;
        LedgerState cabShield; // its cab's steel and glass (CabShieldLaw)
        bool cabOpen = false;
        // the first would-ignite (fire clock, sim) and how
        double ignClock = -1.0, ignSim = -1.0;
        // today's
        double todayPass = -1.0, todayFlame = -1.0;
        bool todayPassLogged = false, todayFlameLogged = false;
        // its exposure now
        bool awake = false;
        double lastSim = -1.0;
        float epPeak = 0.0f;
        int epPeakPatch = -1;
        // what lit each compartment zone: its patch (-1 none) and route
        std::vector<int> zoneCause;
        std::vector<const char*> zoneRoute;
        // (b911) its first flame by heat: lit, by what, from which side; a
        // shed's hay store (fixed by position)
        bool lit = false;
        const char* litRoute = "-";
        const char* litSide = "-";
        bool hay = false;
        // (route) brands landed on it for this step; a building's frame (its
        // walls' centre, axes and half sizes) and plan area for them and its
        // debris; the debris clock (tb at the last draw); a vehicle's class,
        // its part a brand's smoulder will light and when (sim s); a bush's
        // dead material; a ground object's building
        int landed = 0;
        float cx = 0.0f, cz = 0.0f, ax = 1.0f, az = 0.0f, bx = 0.0f, bz = 1.0f, whx = 1.0f, whz = 1.0f;
        float planM2 = 1.0f, debrisTb = -1.0f;
        VehicleClass vcls = VehicleClass::Car;
        int vehPendPart = -1;
        double vehPendAt = -1.0;
        bool deadRich = false;
        int building = -1;
    };
    void StepBuilding(Obj& o, float dt, bool sampled);
    void StepVehicle(Obj& o, float dt, bool sampled);
    void StepPlant(Obj& o, float dt, bool sampled);
    void StepGround(Obj& o, float dt, bool sampled);
    // (route) its landed brands this step: a building's as a flux on its
    // patches, a vehicle's onto its canvas, cab or bed, a bush's crown
    void TakeLandings(Obj& o, float dt);
    void StepObject(std::size_t idx);
    void Emit(const Obj& o, int patch, const char* what, const char* route, float q, float ftp, double ign,
              double pass);
    void ClosePeak(Obj& o);
    bool EmberSuccess(const HeatPatch& p, float dt) const;
    // (b911) its two routes: 0 none, 1 its first, 2 its second (emberScale
    // the windward share of a window's)
    int EmberRoute(const HeatPatch& p, float dt, float emberScale) const;
    float WindwardShare(const HeatPatch& p) const;
    float EmberScale() const;
    int AddObj(Obj&& o);

    HeatField _field;
    std::vector<Obj> _obj;
    std::vector<HeatPatch> _patches;
    // Where the sources reach: by 32 m tile, the farthest reach from it (m).
    std::unordered_map<std::uint32_t, float> _reach;
    float _maxReach = 0.0f;
    std::uint32_t _step = 0, _seed = 0;
    double _simT = 0.0, _clock = 0.0;
    float _windX = 0.0f, _windZ = 0.0f, _m1h = 0.06f, _mLive = 0.9f;
    std::size_t _cursor = 0;
    // (route) a step in parts: its place, budget, first deferred, start
    bool _stepOn = false;
    std::size_t _stepK = 0, _stepN = 0, _stepFirstDeferred = 0;
    int _stepBudget = 0;
    double _stepMs = 0.0;
    // (route) brands on receptors waiting for their step (object, sim s), the
    // ground patches lit
    std::vector<std::pair<int, double>> _landings;
    std::vector<GroundLit> _groundLit;
    HeatShadowStats _stats;
    Sink _sink;
};

} // namespace Poseidon::firespread
