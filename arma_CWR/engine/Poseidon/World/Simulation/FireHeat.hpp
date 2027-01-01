#pragma once

// Object fire physics (fire physics phase 0, OBJECTS-DESIGN.md B to D and
// Vehicles): radiation helpers, window glass, the compartment model of a
// building, a tank's Torricelli leak and a vehicle's components. Pure, no
// engine state, fixed steps; nothing in the game calls it yet (the receptor,
// source and compartment steps of RESOLVE-PLAN section 4 plug in here).
//
//   - Radiation: the differential-element-to-rectangle view factor (four
//     corner rectangles), a tilted flame sheet as an upright one of height
//     L cos(tilt) moved 0.5 L sin(tilt) toward the receiver, the point source
//     chi_r Q / (4 pi r^2), transmissivity 1 - 0.058 ln d (at least 0.7),
//     Mudan's pool emissive power and Heskestad's flame height.
//   - Glass: crack and fallout as heat ledgers from outside; from inside it
//     falls once the room has burnt at 0.6 of its flashover HRR for 30 s.
//   - Buildings: rooms (about 20 m2, a floor each), upper rooms and an attic
//     as zones holding fuel and openings. A zone grows as alpha t^2 (slow,
//     medium, fast, ultra-fast), is held at 0.7 of flashover while its
//     windows are shut (and smoulders out if it never gets an opening),
//     flashes over at 750 A sqrt(H) kW (Babrauskas), then burns at
//     min(1500 A sqrt(H), fuel surface) until its fuel is spent. A flashed
//     room lights the next one through its doorway (open or burnt through),
//     the room above through the window plume, a stair or the floor, and the
//     attic through the hatch or the ceiling; an involved attic drops its
//     battens (the roof opens) and then its rafters (the roof collapses).
//     The house's own features (shutters, open windows, doors, stair, ceiling,
//     timber sizes) are fixed by its position, the same every game.
//   - Tanks: Q = Cd a sqrt(2 g h) with the head falling as the tank drains,
//     a pool that settles at Q / regression, a rupture's pool by its area.
//   - Vehicles: canvas, cab interior, tyres, the fuel tank, an underbody
//     litter pad and a wooden bed, each with its own ledger, fuel and HRR,
//     heating each other; a vehicle is wrecked only once the cab or the fuel
//     burns (the owner: tyres or canvas alone leave it drivable).

#include <Poseidon/World/Simulation/HeatLedger.hpp>

#include <cstdint>
#include <vector>

namespace Poseidon::firespread
{

// ---- Draws ----
// Every random draw of the fire physics is a hash of (object or cell id, step,
// run seed): the same inputs give the same fire on every machine and run.
std::uint32_t HeatHash(std::uint32_t id, std::uint32_t step, std::uint32_t seed);
float HeatHash01(std::uint32_t id, std::uint32_t step, std::uint32_t seed); // [0, 1)

// ---- Radiation ----
constexpr float kStefanBoltzmannKw = 5.670e-11f; // kW / (m2 K^4)
// Element to a parallel rectangle with one corner on the element's normal:
// sides a and b, distance d (all m).
float ViewFactorCorner(float a, float b, float d);
// Element to a parallel rectangle spanning [u0, u1] x [v0, v1] in its plane,
// measured from the foot of the element's normal (signed; any placement).
float ViewFactorRect(float u0, float u1, float v0, float v1, float d);
// Element on the axis of a W x H rectangle at distance d.
float ViewFactorCentred(float w, float h, float d);
// Element level with the bottom edge of a W x H rectangle, centred across it
// (a patch on the ground before a flame sheet): half of the centred W x 2H.
float ViewFactorGroundPatch(float w, float h, float d);
// Atmospheric transmissivity over d metres: 1 - 0.058 ln d, in [0.7, 1].
float Transmissivity(float d);
// A point source's flux at r (kW/m2): tau chi_r Q cos / (4 pi r^2).
float PointSourceFlux(float hrrKw, float radiantFrac, float r, float cosine = 1.0f);
// A flame sheet's flux on an element facing it at distance d across from its
// foot, the element at height yM above the foot (kW/m2). Width W, length L,
// tilt toward the element (rad; negative leans away).
float FlameSheetFlux(float emissiveKwM2, float widthM, float lengthM, float tiltRad, float d, float yM = 0.0f);
// Pool emissive power (Mudan 1984): 140 exp(-0.12 D) + 20 (1 - exp(-0.12 D)).
float PoolEmissive(float diameterM);
// Heskestad mean flame height: 0.235 Q^0.4 - 1.02 D (Q kW, m; at least 0).
float HeskestadFlameHeight(float hrrKw, float diameterM);
// A flame's emissive power: (1 - exp(-k D)) sigma T^4.
float FlameEmissive(float tempK, float depthM, float absorptionPerM = 0.6f);

// ---- Glass ----
constexpr float kGlassTransmit = 0.3f;     // intact glass passes this share of radiation (20 to 40%)
constexpr float kGlassInsideShare = 0.6f;  // falls from inside at this share of flashover ...
constexpr float kGlassInsideHoldS = 30.0f; // ... held this long
struct GlassPane
{
    LedgerState crack, fallout;
    float insideHotS = 0.0f;
    bool cracked = false, out = false;
};
// One step: outside flux (kW/m2) on the pane, and the room's HRR against its
// flashover HRR (kW; 0 and 0 when the room is not burning). True on the
// step it falls out.
bool StepGlass(GlassPane& g, float outsideKwM2, float roomKw, float roomFlashoverKw, float dt);

// An ignited thick timber part keeps flaming only if it is thin (under 20
// mm), sits in a reveal or corner, has litter at its base or keeps receiving
// over 10 kW/m2; otherwise it goes out and only chars (scorch).
bool ThickSustains(float thicknessMm, bool inCorner, bool litterAtBase, float qKwM2);

// ---- Compartments ----
enum class Growth : std::uint8_t
{
    Slow,      // 0.00293 kW/s2: an ember start, a burning frame
    Medium,    // 0.01172: furnished rooms, spread from a neighbour
    Fast,      // 0.0469: curtains
    UltraFast, // 0.1876: hay
};
float GrowthAlpha(Growth g);
// Flashover HRR for an opening factor sum(A sqrt(H)) (kW): 750 A sqrt(H).
float FlashoverKw(float aSqrtH);
// Ventilation-limited HRR after flashover (kW): 1500 A sqrt(H).
float VentLimitedKw(float aSqrtH);
// Flame height out of a window (Eurocode 1 Annex B): 12.8 (m / W)^(2/3) - H,
// m = 0.092 A sqrt(H) kg/s (Kawagoe), at least 0.
float WindowFlameHeight(float widthM, float heightM);

enum class HouseKind : std::uint8_t
{
    StoneHouse,
    Masonry,
    Church,
    Shed,
    Barn,
    FuelStation,
};
enum class Ceiling : std::uint8_t
{
    OpenHatch,    // no ceiling or an open hatch: the attic lights 1 to 3 min after flashover below
    Boards,       // butt-jointed: flame through the gaps in 8 to 15 min
    TongueGroove, // burnt through: (board - 4 mm) / char rate
    LathPlaster,  // tongue and groove plus 15 to 20 min
};
enum class ZonePhase : std::uint8_t
{
    Idle,
    Smoulder,
    Growing,
    Flashed, // flashed over (an attic: fully involved)
    Decaying,
    Out,
};

struct HouseSpec
{
    HouseKind kind = HouseKind::StoneHouse;
    float halfX = 5.0f, halfZ = 4.0f; // footprint half sizes (m)
    float wallM = 6.0f;               // wall height: two floors from 5 m
    float x = 0.0f, z = 0.0f;         // its position: fixes its features
};
// Hidden features, fixed by position (the owner: the same house every game).
struct HouseFeatures
{
    bool shutters = false;   // closed timber shutters on every window
    bool openWindow = false; // one ground window stands open (no glass)
    bool frontDoorOpen = false;
    bool innerDoorsOpen = true;
    bool stair = false; // an open internal timber stair (two floors)
    Ceiling ceiling = Ceiling::Boards;
    float boardMm = 20.0f;      // floor and ceiling boards
    float charMmMin = 0.9f;     // post-flashover char rate
    float rafterFailMm = 15.0f; // char a side at which rafters fail
    float rafterCharMmMin = 0.75f;
    float battenFailMin = 9.0f; // after the attic is involved
    float atticInvolveKw = 2500.0f;
    float doorFluxKwM2 = 38.0f;  // a flashed room on the next room's contents
    float plumeFluxKwM2 = 70.0f; // a window plume on the pane above
    float stallMin = 12.0f;      // a closed room smoulders out after this at its cap
    // (b911, step 9; the b911 consult, squad-1122\b911\consult.txt) drawn after
    // the above, so those stay as they were: leaves and dust in its gutters,
    // valleys or under lifted tiles (30% of rural houses), unstopped pantile
    // ends and open eaves (60%), an upper window standing open (25%: with
    // openWindow about 40% of houses have one open on a summer afternoon).
    bool debris = false;
    bool openEaves = false;
    bool openUpper = false;
};
HouseFeatures HouseFeaturesAt(const HouseSpec& spec);

struct HouseZone
{
    int floor = 0; // 0 ground, 1 upper; the attic is floor `floors`
    bool attic = false;
    int left = -1, right = -1, above = -1, below = -1;
    float areaM2 = 20.0f;
    float fuel0MJ = 0.0f, fuelMJ = 0.0f;
    int windows = 1;
    float winW = 1.0f, winH = 1.2f;
    bool frontDoor = false;
    GlassPane glass;     // its windows (one pane stands for all)
    LedgerState shutter; // the outside shutters' wood
    LedgerState curtain; // the contents behind the glass
    bool shutterGone = false;
    float shutterGoneAt = -1.0f;
    ZonePhase phase = ZonePhase::Idle;
    float alpha = 0.0f;
    float growS = 0.0f;     // s of growth
    float q = 0.0f;         // HRR now (kW)
    float capS = 0.0f;      // s held at the cap with no opening
    float igniteAt = -1.0f; // scheduled ignition (house s; -1 none)
    Growth igniteGrowth = Growth::Medium;
    float firstFlameT = -1.0f, flashT = -1.0f, outT = -1.0f;
    bool stalled = false;
    // (b911) fixed by its position: a curtain hangs within 0.2 m of its glass
    // (kCurtainAtGlassShare; otherwise its contents stand back in the room
    // and see a third of what comes through), its shutters keep flaming once
    // lit (kShutterSustainShare; otherwise they only char and stay shut).
    bool curtainAtGlass = true;
    bool shutterSustains = true;
    bool shutterCharred = false;
};

struct House
{
    HouseSpec spec;
    HouseFeatures f;
    int floors = 1;
    int roomsPerFloor = 1;
    int atticZone = -1;
    std::vector<HouseZone> zones;
    float t = 0.0f; // its clock (s)
    // Events (house s; -1 not yet):
    float firstFlameT = -1.0f, firstFlashT = -1.0f, atticInvolvedT = -1.0f;
    float roofOpenT = -1.0f, collapseT = -1.0f, floorFailT = -1.0f, outT = -1.0f;
    // Scheduled (house s; -1 none):
    float roofOpenAt = -1.0f, collapseAt = -1.0f, floorFailAt = -1.0f;
    std::uint32_t seed = 0;
};

House BuildHouse(const HouseSpec& spec, std::uint32_t seed);
// Lights a zone: flame after smoulderS (an ember's smoulder), growing at g.
void IgniteZone(House& h, int zone, Growth g, float smoulderS = 0.0f);
// Lights the house from embers: one ground room (by the seed), a smoulder of
// median 15 min (lognormal, 5 to 40) and then slow growth. Returns the zone.
int IgniteHouseFromEmber(House& h, std::uint32_t drawSeed, bool atticFirst = false);
// (b911, step 9) Where an ember took (the b911 consult): roof debris (a gutter,
// a valley, under lifted tiles: its smoulder lognormal median 3 min, sigma
// 0.7, 0.5 to 15 min, then the battens and the attic), the attic itself
// through open eaves, vents or under the tiles (median 20 min, 0.7, 5 to 90),
// bedding or curtains through an open or broken window (median 30 min, 0.6,
// 10 to 120; the 60% of them that ever flame is in its ember chance), a
// shed's stored hay or its contents through its cladding (debris' smoulder).
enum class EmberBed : std::uint8_t
{
    Debris,
    Attic,
    Bedding,
    Hay,
};
constexpr float kCurtainAtGlassShare = 0.3f, kShutterSustainShare = 0.25f;
// (b911) A flame touching a window: the share of its flux that is radiation
// (the rest convection, which glass stops; Frankman et al. 2013 measured
// contact flux as radiation plus convection, judgement J for the split), and
// what contents a metre back in the room see of what a curtain at the glass
// takes (a window-sized flame's view factor, judgement J).
constexpr float kContactRadiantShare = 0.6f, kContentsShare = 0.15f;
float EmberSmoulderS(EmberBed bed, std::uint32_t drawSeed);
// Lights `zone` (the attic for Debris and Attic) after its bed's smoulder;
// slow growth (a shed's or a fuel station's fast, a barn's ultra-fast).
// Returns the zone lit (-1: none, it already burns).
int IgniteHouseFromEmberOn(House& h, std::uint32_t drawSeed, EmberBed bed, int zone);
// The flashover HRR a zone's heat is measured against (kW): its windows as if
// open (and its open front door), or a shut room's leakage.
float ZoneFlashoverRefKw(const House& h, int zone);
// Its windows' opening factor sum(A sqrt(H)).
float ZoneWindowASqrtH(const HouseZone& z);
// One step (1 s is the design's). windowFluxKwM2: the outside flux on each
// zone's windows (kW/m2; nullptr none), flameContact: whether that flux is
// flame contact (a pilot for the shutters and frames).
void StepHouse(House& h, float dt, const float* windowFluxKwM2 = nullptr, const bool* flameContact = nullptr);
float HouseHrrKw(const House& h);

// ---- (kaiju beam heat) An extreme heat source on one building ----
// The owner (2026-11-30): a kaiju's beam is an object at about 99999
// degrees; what it touches burning at once is only the effect of that heat.
// Its core touching a thing gives it a black body's radiance over the core's
// cross section for as long as the core dwells on it (kBeamTempK; sigma T^4 is
// about 5.7e9 kW/m2, a few hundred million kJ in a tenth of a second). Only
// what the drawn core touches takes it (the beam-contact rule): nothing here
// radiates it out to neighbours. The compartments answer by their own laws:
//   - a room flashes over once the heat put into it reaches what its own fire
//     releases growing to flashover at fast growth (ZoneFlashoverEnergyKJ:
//     Q_fo^1.5 / (3 sqrt(alpha)), Q_fo = 750 A sqrt(H)); below that its
//     contents catch (fast growth, its glass out);
//   - what is left past that room's flashover energy, once it reaches what
//     bursts the building's gas volume to kBlastStructKpa over the outside
//     (HouseBlastEnergyKJ: dP V / (gamma - 1), severe structural damage),
//     is a structural blast: every pane and
//     shutter blown out, the roof's covering lifted (the roof open now), and
//     the blast's flame front through every room and the attic: every zone
//     flashed over at once, the fully involved house; past kBlastCollapseKpa
//     (residential buildings destroyed) its roof is blown off and it falls
//     in now (the lane's gutted shell), and a timber shed or barn falls in at
//     once at any blast and burns as an open heap. kBlastFuelShare of its
//     fuel flashes off as the burst's fireball (its kg returned).
// A zone flashed at once is marked by its flash with no growth behind it
// (ZoneFlashedAtOnce: flashT set, growS 0; an ordinary zone has grown at
// least one step), so the look shows its window flames over kBlastFlameSec
// instead of kWindowGrowSec. No ordinary fire takes this path.
constexpr float kBeamTempK = 99999.0f + 273.15f; // the owner's 99999 degrees (C)
constexpr float kBlastStructKpa = 20.0f;         // severe structural damage to houses (Glasstone and Dolan 1977) [M]
constexpr float kBlastCollapseKpa = 70.0f; // 10 psi: residential buildings destroyed (Glasstone and Dolan 1977) [M]
constexpr float kBlastGamma = 1.4f;
constexpr float kBlastStoreyM = 2.6f;    // a storey's height for its gas volume
constexpr float kBlastFuelShare = 0.01f; // of its fuel flashed off in the burst's fireball [J]
constexpr float kBlastFlameSec = 1.0f;   // its window flames out to full height after a blast's flashover [J]
constexpr float kBlastTimberMJkg = 17.0f;
// A black body's radiance at tempK (kW/m2).
float BeamFluxKwM2(float tempK = kBeamTempK);
float ZoneFlashoverEnergyKJ(const House& h, int zone);
float HouseBlastEnergyKJ(const House& h);
bool ZoneFlashedAtOnce(const HouseZone& z);
struct ExtremeDose
{
    int zone = -1;         // the zone the heat entered
    int flashed = 0;       // zones flashed over by it
    bool blast = false;    // a structural blast
    bool caught = false;   // (under flashover) its contents alight
    bool collapse = false; // the blast brought its roof down (it falls in now)
    float overKpa = 0.0f;  // the burst's overpressure (kPa)
    float fireballKg = 0.0f;
    float energyKJ = 0.0f, flashKJ = 0.0f, blastKJ = 0.0f;
};
// energyKJ into `zone` (any zone; out of range: the first ground room).
ExtremeDose DoseHouseExtreme(House& h, int zone, float energyKJ);
// The opening factor sum(A sqrt(H)) a zone vents through now.
float ZoneVentAsqrtH(const House& h, int zone);
// A zone's window flame height now (m; 0 none).
float ZoneWindowFlameM(const House& h, int zone);
bool HouseBurning(const House& h);

// ---- Tanks ----
enum class LiquidFuel : std::uint8_t
{
    Petrol,
    Diesel,
};
struct LiquidProps
{
    float regressionMmMin; // pool regression
    float densityKgM3;
    float heatMJkg;
};
LiquidProps LiquidPropsOf(LiquidFuel f); // petrol 4.5 mm/min, 740, 43.7; diesel 3, 840, 44.4
constexpr float kOrificeCd = 0.61f;
struct FuelTankSpec
{
    float volumeM3 = 5.0f;   // the load
    float planAreaM2 = 4.4f; // the tank's mean plan area: head = volume / plan area (an ATZ-5 class tank: 1.15 m)
    LiquidFuel fuel = LiquidFuel::Petrol;
};
// Torricelli: the flow at head h (m^3/s), the time to drain from h0 to the
// hole (s), the head after t s.
float TankFlowM3s(float holeDiameterM, float headM);
float TankDrainS(const FuelTankSpec& tank, float holeDiameterM, float holeHeightM = 0.0f);
float TankHeadAt(const FuelTankSpec& tank, float holeDiameterM, float tS, float holeHeightM = 0.0f);
// The steady leak pool now: area = Q / regression (m2) and its HRR (kW).
float LeakPoolAreaM2(const FuelTankSpec& tank, float holeDiameterM, float tS, float holeHeightM = 0.0f);
float PoolHrrKw(LiquidFuel f, float areaM2);
// A rupture's pool: the whole load over areaM2 (60 to 110 m2: a ditch, a rut,
// the wreck), its burn time (s).
float RuptureBurnS(const FuelTankSpec& tank, float poolAreaM2);
// An effective fragment hole (m) from two uniforms: lognormal, median 27 mm,
// sigma_ln 0.2, held to 22.5 .. 35 mm (the owner's 1 to 2.5 h on an ATZ-5).
float FragmentHoleDiameterM(float u1, float u2);
// N holes of diameter d drain as one of d sqrt(N).
float EquivalentHoleDiameterM(float d, int n);

// ---- Vehicles ----
enum class VehicleClass : std::uint8_t
{
    Car,
    Jeep,  // canvas top (UAZ)
    Truck, // canvas cargo cover, wooden bed (Ural)
    Tanker,
};
enum class VehiclePart : std::uint8_t
{
    Underbody, // cured grass, debris under it
    Canvas,
    Cab, // the interior
    Tyres,
    Fuel, // the tank's fuel as a pool
    Bed,  // a truck's wooden bed and cargo
    Count,
};
constexpr int kVehicleParts = static_cast<int>(VehiclePart::Count);

// ---- (physics step 16) the vehicle retune (squad-1122\p16\consult.txt, one
// Fable consult, tags S solid, M measured, J judgement) ----
// The grass pad under it is the cell's own cured grass: its load times the
// footprint times kPadLoadShare (wheel tracks crushed, low clearance, less
// air; J), heat of combustion kPadHeatMJkg (18.6 MJ/kg, S), burning for its
// length over the front's rate plus the grass's flame residence time
// (Anderson 1969 tr = 384 / sigma, about 7 s for fuel model 1, M), at once
// (no t^2 growth): 15 to 25 s on a typical day, 8 to 12 s on the worst.
// (Was: 40 MJ a car, 60 a truck at 300 kW, fast growth: 2 to 4 min.)
constexpr float kPadLoadShare = 0.7f;
constexpr float kPadHeatMJkg = 18.6f;
constexpr float kPadDefaultRosMps = 0.28f; // fuel model 1's 17 m/min (the owner's kept rate) until the cell is seen
constexpr float kPadDefaultResidenceS = 7.0f;
// kDebrisPadShare of parked vehicles (5 to 20%, J) hold litter or oily
// debris under them besides the grass: the old pad (40 MJ a car, 60 a truck,
// 300 kW, fast growth, 2 to 4 min; the consult: 20 to 60 MJ, 100 to 300 kW,
// 2 to 5 min, J). Only it, a burning tyre, the cab or the bed feed the fuel
// line's hose joints for long.
constexpr float kDebrisPadShare = 0.1f;
// The fuel line's rubber hose joints (no timer: ordinary hose fails in 1 to
// 3 min of direct flame; SAE J1527's 2.5 min marine test; Santrock 2002;
// Digges et al. 2008; M): a ledger q_cr kHoseQcrKwM2 (12 to 20, M),
// kHoseThreshold kJ/m2 above it (3000 to 6000, J; about 90 s at 60 kW/m2),
// doubled on a diesel truck (J). Its flux: kHosePadKwM2 under a flaming pad
// (Frankman et al. 2013; Morandini and Silvani 2010, M), kHoseSustainedKwM2
// from a burning tyre, cab or bed (J), each times its share of its peak. A
// grass pad alone gives at most (70 - 15) x 20 s = 1100: never enough.
constexpr float kHoseQcrKwM2 = 15.0f, kHoseThreshold = 4000.0f, kHoseDieselK = 2.0f;
constexpr float kHosePadKwM2 = 70.0f, kHoseSustainedKwM2 = 60.0f, kHoseCoolS = 300.0f;
// Canvas tops: untreated cotton duck, piloted, keeps CanvasLaw (q_cr 12, 200;
// Babrauskas 2003 Ignition Handbook, M); with no flame touching it the
// autoignition q_cr kCanvasAutoQcrKwM2 (25 to 33, M, Babrauskas 2003), the
// same 200: radiation of 25 kW/m2 does not light it. Treated duck (US fire,
// water and mildew resistant; Soviet fire-resistant grades): q_cr 20, 400
// kJ/m2, going out within kCanvasTreatedOutS unless the flux on it stays at
// or above kCanvasTreatedHoldKwM2 (J); treated on kCanvasTreatedShareUS of
// US tops, kCanvasTreatedShareSU of Soviet ones (J).
constexpr float kCanvasAutoQcrKwM2 = 28.0f;
constexpr float kCanvasTreatedQcrKwM2 = 20.0f, kCanvasTreatedThreshold = 400.0f;
constexpr float kCanvasTreatedOutS = 5.0f, kCanvasTreatedHoldKwM2 = 10.0f;
constexpr float kCanvasTreatedShareUS = 0.7f, kCanvasTreatedShareSU = 0.3f;
// A burning canvas falls in on the seats on kCanvasFallShare of tops (30 to
// 70%, J), lying burning on them at 30 to 40 kW/m2 (20 to 40, J); otherwise
// it burns away above them.
constexpr float kCanvasFallShare = 0.5f;
// The seats: vinyl and fabric over padding, CHF 12, TRP 220 (180 to 300, M,
// Tewarson 2002; the old TRP 120 is bare foam): 30 kW/m2 from a fallen canvas
// takes about 2 min, 7 s of 90 kW/m2 is marginal.
LedgerLaw SeatLaw();
// Tyres keep CHF 18, TRP 300 (Tewarson 2002; Lonnermark and Blomqvist 2005,
// M) and go out within kTyreOutS of lighting unless a flux of at least
// kTyreHoldKwM2 reaches them for kTyreHoldS after it (J): a passing grass
// front's few seconds do not keep a tyre burning, a debris pad or a burning
// cab does.
constexpr float kTyreHoldKwM2 = 20.0f, kTyreHoldS = 30.0f, kTyreOutS = 10.0f;
// A truck's wooden bed lit by a passing flame: solid sections self-extinguish
// once the flux on them drops under about 30 kW/m2 (Drysdale 2011; Bartlett
// 2019, S; the b911 consult): it goes out within kTyreOutS unless
// kBedHoldKwM2 reaches it (a burning canvas over it, the cab, a debris pad)
// for kBedHoldS after it lit (J); then its planks burn on.
constexpr float kBedHoldKwM2 = 30.0f, kBedHoldS = 60.0f;
// An M151's tank sits under the driver's seat: a cab fire reaches the fuel in
// 2 to 4 min (J; was 5 to 10 min for every class).
constexpr float kSeatTankMinS = 120.0f, kSeatTankMaxS = 240.0f;

struct VehicleSpec
{
    VehicleClass cls = VehicleClass::Car;
    float fuelLitres = 50.0f;
    LiquidFuel fuel = LiquidFuel::Petrol;
    int tyres = 4;
    bool canvas = false;           // by class default (VehicleSpecOf)
    bool litterUnder = false;      // cured grass or debris under it (parked in a field)
    float canvasOnCabKwM2 = -1.0f; // a burning canvas on the seats below (kW/m2; below 0: drawn per vehicle)
    // (step 16) its grass pad (the cell's), its debris and its make
    float padFootprintM2 = 0.0f; // 0: by class (5 m2 a car or jeep, 17 a truck)
    float padLengthM = 0.0f;     // along the front (0: by class, 4 m or 7 m)
    float padLoadKgM2 = 0.166f;  // the cell's cured grass (fuel model 1's 0.74 t/acre)
    float padRosMps = kPadDefaultRosMps;
    float padResidenceS = kPadDefaultResidenceS;
    float debrisShare = 0.0f;        // the chance it has a debris pad (kDebrisPadShare in the game)
    float canvasTreatedShare = 0.0f; // the chance its canvas is treated (by maker)
    bool tankUnderSeat = false;      // an M151
    bool openSide = false;           // no doors (an M151)
    bool canvasDoors = false;        // a UAZ: open sided once its canvas burnt
};
VehicleSpec VehicleSpecOf(VehicleClass cls);
struct VehiclePartState
{
    bool present = false;
    LedgerLaw law;
    LedgerState ledger;
    bool burning = false, burnt = false;
    float fuel0MJ = 0.0f, fuelMJ = 0.0f;
    float peakKw = 0.0f;
    float alpha = 0.0f;
    float growS = 0.0f;
    float q = 0.0f;
    float igniteT = -1.0f;
};
struct VehicleFire
{
    VehicleSpec spec;
    VehiclePartState parts[kVehicleParts];
    float t = 0.0f;
    float underbodyFireS = 0.0f; // seconds of its underbody fire (the fuel line's timer before step 16)
    float fuelLineS = 180.0f;    // (unused since step 16: the hose ledger)
    float cabFireS = 0.0f;
    float tankAfterCabS = 420.0f; // the tank vents into the fire 5 to 10 min into a cab fire
    float wreckT = -1.0f;
    // (step 16) the fuel line's hose joints, its debris pad, its canvas grade,
    // a lit tyre's sustaining and low-flux seconds, a treated canvas's
    LedgerState hose;
    bool debris = false, canvasTreated = false;
    float tyreHoldS = 0.0f, tyreLowS = 0.0f, canvasLowS = 0.0f, bedHoldS = 0.0f, bedLowS = 0.0f;
};
VehicleFire BuildVehicleFire(const VehicleSpec& spec, std::uint32_t seed);
// One step: outside flux per part (kW/m2; nullptr none) and whether it is
// flame contact (a pilot); partPilot (optional, per part): whether a flame
// touches that part (without one a canvas takes its autoignition q_cr).
void StepVehicleFire(VehicleFire& v, float dt, const float* partFluxKwM2 = nullptr, bool pilot = false,
                     const bool* partPilot = nullptr);
// (route) A part lit now from outside its ledgers (a brand's smoulder gone
// to flame on the canvas, the seats, the bed). False: none, or it burns.
bool IgniteVehiclePart(VehicleFire& v, VehiclePart p);
inline bool VehicleWrecked(const VehicleFire& v)
{
    return v.wreckT >= 0.0f;
}
bool VehicleDamaged(const VehicleFire& v); // anything burnt or burning
float VehicleHrrKw(const VehicleFire& v);

} // namespace Poseidon::firespread
