#pragma once

// Parked vehicles and wrecks from their fuel (fire physics phase 3, steps 12
// and 13: RESOLVE-PLAN section 4, OBJECTS-DESIGN.md Vehicles and G5 to G7).
// Pure, no engine state; FireWorld drives it with Params::heat on.
//
//   - A parked vehicle's damage from its parts (FireHeat.hpp VehicleFire, as
//     the heat field's receptors step them): burning tyres and canvas, a
//     burning litter pad under it, a truck's bed damage it and leave it
//     drivable (the owner, 2026-11-22: tyres or canvas alone, damaged but
//     drivable); the cab or the fuel catching makes it a wreck.
//   - A wreck burns what it holds: its interior, canvas, wooden bed, tyres,
//     the litres in its own tank and a tanker's load, each part at its own
//     burning rate (VehicleFire), heating the others. Its flames, smoke,
//     heat, embers, char and the glow of its shell come from those parts
//     now, never from drawn durations. Killed by a weapon, its interior and
//     its torn tank's spill are alight at once (the spill a thin pool on the
//     ground, burning at kSpillRegK of a deep pool's rate); wrecked by the
//     fire, its parts carry on as the fire left them (no fireball: its tank
//     vents into the fire).
//   - A tanker's load burns by its tank's breach (the owner: by hole size):
//     fragment holes leak by Torricelli into a pool the leak keeps alight
//     (FireHeat.hpp FuelTankSpec, the effective hole FragmentHoleDiameterM:
//     1 to 2.5 h for a full 5 m3 ATZ-5; a part load, its head lower in the
//     same tank, sooner); a ripped tank pours its whole load into one wide pool that
//     burns out in minutes (RuptureBurnS); a shut tank heated by its truck's
//     own fire fails after kVentFail* and then leaks through a kVentHoleM
//     tear.
//   - After its flames its shell glows dull red and fades over glowSpanS
//     (F4: 10 to 15 min, armour about an hour), its smoke dying away with
//     smokeTauS; then it is done.
// Its ammunition's cook-off (propellant jets, blasts, crackle) stays on its
// own schedule (FireObjects.hpp WreckTimeline, the ex merge's keyed
// cook-off): those are the rounds', not the fuel's.

#include <Poseidon/World/Simulation/FireHeat.hpp>
#include <Poseidon/World/Simulation/FireObjects.hpp>

#include <cstdint>

namespace Poseidon::firespread
{

// ---- A parked vehicle's damage from its fire (step 12) ----
// The hit levels its parts' burning sets (raised to, never lowered): its
// wheels (burning tyres: never to the 0.9 that stops it), its body, its total
// damage (the `damage` a script reads), its glass (the cab's shield gone);
// whether it is a wreck (its cab or its fuel alight) and still drivable.
constexpr float kHeatWheelHitMax = 0.85f, kHeatBodyHitMax = 0.6f, kHeatTotalMax = 0.6f;
struct VehicleHeatDamage
{
    float wheels = 0.0f, body = 0.0f, total = 0.0f;
    bool glassOut = false;
    bool wreck = false;
    bool drivable = true;
    bool any = false; // anything burnt or burning
};
// A part's share of its fuel burnt (0..1; 0 absent or never lit).
float PartBurntShare(const VehiclePartState& s);
VehicleHeatDamage VehicleHeatDamageOf(const VehicleFire& v, bool cabOpen);

// ---- A wreck's fuel (step 13) ----
enum class TankBreach : std::uint8_t
{
    None,    // no load, or an empty tank
    Vent,    // shut; heated by its truck's own fire, its shell fails after kVentFail*
    Holes,   // fragment holes (one effective diameter): a leak-fed pool
    Rupture, // ripped open: the whole load in one pool at once
};
const char* TankBreachName(TankBreach b);
// What a wreck holds and how it died.
struct WreckFuelSpec
{
    WreckClass cls = WreckClass::Car;
    bool canvasTop = false; // a jeep's or a UAZ's soft top (by class)
    float sizeK = 1.0f;     // a motorcycle 0.5
    float fuelL = 50.0f;    // its own tank (l)
    bool killed = true;     // by a weapon: its interior and its torn tank's spill alight at once
    float loadL = 0.0f;     // a tanker's load (l)
    TankBreach breach = TankBreach::None;
    float holeM = 0.0f;         // Holes: the effective hole (m; 0: FragmentHoleDiameterM drawn)
    float leakedS = 0.0f;       // Holes: how long it leaked before it caught
    float rupturePoolM2 = 0.0f; // Rupture: its pool (m2; 0: drawn kRupture*)
};
// A thin spill on the ground burns at this share of a deep pool's rate (its
// heat lost into the ground); a torn car's tank spills over kCarSpillM2, a
// truck's kTruckSpillM2, alight to its full within about kSpillRiseSec.
constexpr float kSpillRegK = 0.35f, kCarSpillM2 = 8.0f, kTruckSpillM2 = 12.0f, kSpillRiseSec = 8.0f;
// Armour's diesel burns inside its hull (a pool of kHullPoolM2 at a deep
// pool's rate), its interior kArmourCabMJ at kArmourCabKw, its road wheels'
// and tracks' rubber kArmourRubberMJ at kArmourRubberKw. Killed by a weapon,
// its torn tank's diesel (sprayed into the hull by the hit) is alight to its
// pool's full within kHullRiseSec, as a car's spill within kSpillRiseSec (a
// fast t-squared growth from nothing kept it under half a metre for a minute
// and a half: no flame showed after the fireball).
constexpr float kHullPoolM2 = 2.0f, kArmourCabMJ = 4000.0f, kArmourCabKw = 3000.0f, kHullRiseSec = 15.0f;
constexpr float kArmourRubberMJ = 8000.0f, kArmourRubberKw = 2500.0f;
// A tanker's leak pool spreads no wider than kLoadPoolMaxM2, growing toward
// the leak's equilibrium with kLoadPoolGrowSec and shrinking with
// kLoadPoolShrinkSec; a rupture's pool is kRuptureMinM2 to kRuptureMaxM2,
// thinning out over its last kRuptureFilmM of depth.
constexpr float kLoadPoolMaxM2 = 60.0f, kLoadPoolGrowSec = 30.0f, kLoadPoolShrinkSec = 20.0f;
constexpr float kRuptureMinM2 = 60.0f, kRuptureMaxM2 = 110.0f, kRuptureFilmM = 0.003f;
// A shut tank fails after kVentFailMinS to kVentFailMaxS of its truck's fire
// over kVentHeatKw, through a tear of kVentHoleM.
constexpr float kVentFailMinS = 300.0f, kVentFailMaxS = 900.0f, kVentHeatKw = 500.0f, kVentHoleM = 0.05f;
// A load pool this hot (kW) is flame contact on the truck over it: its
// tyres and underbody kLoadOnTyresKwM2, its cab kLoadOnCabKwM2.
constexpr float kLoadContactKw = 1000.0f, kLoadOnTyresKwM2 = 60.0f, kLoadOnCabKwM2 = 30.0f;
// Its flames are out once everything burns under kWreckOutKw a size; its
// shell then glows and fades over its glow span (F4: a car's kGlowCarSec, a
// truck's kGlowTruckSec, armour's kGlowArmourSec), its smoke dying with
// kShellSmoke*Sec.
constexpr float kWreckOutKw = 30.0f;
constexpr float kGlowCarSec = 750.0f, kGlowTruckSec = 900.0f, kGlowArmourSec = 3600.0f;
constexpr float kShellSmokeCarSec = 900.0f, kShellSmokeTruckSec = 1800.0f, kShellSmokeArmourSec = 2700.0f;
// Its heat over these (kW, times its size) is its heat at its peak (its heat's reach and pace).
constexpr float kNominalCarKw = 4000.0f, kNominalTruckKw = 8000.0f, kNominalArmourKw = 6000.0f;
// The first kFuelEmberSec of a burning fuel spill throws its close embers.
constexpr float kFuelEmberSec = 180.0f;
// (fire grow-in) A load pool's flames rise from its feet to their full
// height over this long from its lighting (a fuel fire flashes up fast, but
// not in one frame), its tongues' brightness with them (WreckState poolGrow).
constexpr float kPoolFlameGrowSec = 1.2f;
// A tanker's char from its pool engulfing it: burnt through after kEngulfCharSec over kEngulfKw.
constexpr float kEngulfKw = 5000.0f, kEngulfCharSec = 900.0f;

struct WreckFuel
{
    WreckFuelSpec spec;
    VehicleFire v;
    // its load tank (a tanker's)
    FuelTankSpec tank;
    TankBreach breach = TankBreach::None;
    float holeM = 0.0f;
    float loadM3 = 0.0f, load0M3 = 0.0f; // in the tank
    float groundM3 = 0.0f;               // a rupture's on the ground, not yet burnt
    float ruptureM2 = 0.0f;
    float poolM2 = 0.0f, poolKw = 0.0f, poolPeakM2 = 0.0f;
    float poolLitT = -1.0f;
    float ventS = 0.0f, ventFailS = 600.0f;
    float spillM2 = 0.0f; // its own torn tank's spill (0: vented)
    // its clock and totals
    float t = 0.0f;
    float solid0MJ = 0.0f; // its parts' fuel but its tank's (its char)
    float engulfS = 0.0f;
    float nominalKw = kNominalCarKw;
    float tyrePeakKw = 0.0f;
    float flameEndT = -1.0f;
    float glowSpanS = kGlowCarSec, smokeTauS = kShellSmokeCarSec;
    float emberK = 1.0f;
};

WreckFuel BuildWreckFuel(const WreckFuelSpec& spec, std::uint32_t seed, const VehicleFire* carried = nullptr);
void StepWreckFuel(WreckFuel& w, float dt);
// Its heat now (kW): its parts and its load pool.
float WreckFuelKw(const WreckFuel& w);
// Anything alight (its parts, its pool, its load still to fail into its fire).
bool WreckFuelFlaming(const WreckFuel& w);
// Its state for the drawing, the field and the ground (WreckState's fields),
// from what burns now; the timeline gives only its ammunition's cook-off
// (jets; its blasts and crackle the caller keeps on the timeline's clock).
// done waits for that cook-off's end too.
WreckState WreckFuelState(const WreckFuel& w, const WreckTimeline& tl, float diameterM);
// (fire grow-in) Its state sinceStepS (0 to kWreckFuelStepSec) of its clock
// after its last fixed step: what burns stepped on from that step by the
// rest (one more step of that length; at a whole step exactly the next
// step's), so what is drawn moves on every frame instead of in a jump each
// step. Pure: the same step and the same remainder (both saved) draw the same.
WreckState WreckFuelStateAt(const WreckFuel& w, float sinceStepS, const WreckTimeline& tl, float diameterM);
// The load's burn time its breach gives (s: the tank's drain, or a rupture's
// pool; 0 none), and its pool's area at its start (m2).
float WreckLoadBurnS(const WreckFuel& w);
float WreckLoadPoolStartM2(const WreckFuel& w);
// A part's flame height over its own burning area (m): Heskestad's mean
// flame height on the part's HRR now (OBJECTS-DESIGN.md B).
float VehiclePartFlameM(const VehicleFire& v, VehiclePart p, bool truck);
// A part's burning area (m2) by class, for its flames and its fire's box.
float VehiclePartAreaM2(VehiclePart p, bool truck, float sizeK = 1.0f);

} // namespace Poseidon::firespread
