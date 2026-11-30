#pragma once

// Smoulder holdovers (fire physics step 14, RESOLVE-PLAN section 4 S8 with
// the F3 log keep; HEAT-FIELD-DESIGN.md 4), behind Params::heat. Pure, no
// engine state: the laws the grid's holdover list (FireGrid) runs on.
//
// A holdover is a burnt cell's heavy fuel still glowing after its flames:
// logs, stumps and duff on a forest floor, root crowns in maquis, the needle
// mound and trunk base under an open-grown tree. It is distinct from step 6's
// dormant edge (an unburnt front waiting beside fuel too damp to carry, on the
// front list): a holdover lives on a burnt cell off the front, smoulders for
// a real time by its fuel and the heavy fuel's moisture, gives off a little
// heat and a thread of smoke, and can relight the receptive unburnt fine fuel
// beside it once that fuel dries (the fire that was out and comes back the
// next afternoon). Heavy rain puts it out by real rates; light rain only
// slows it (what burns, burns out: the owner, 2026-11-22; a smoulder is not
// new spread).
//
// Values: the p14 consult (squad-1122\p14\consult.txt, one Fable wildfire
// consult, 2026-11-23), tags there: J judgement, M memory. Plain cured grass
// keeps no holdover here: the consult's 2 to 5% of grass cells with dung or a
// fence post need grazed land or posts the islands do not mark, and the grass
// edge's thatch and dung are already the dormant edge's (DormantLimitSec).

#include <cstdint>

namespace Poseidon::firespread
{

enum class HoldoverFuel : std::uint8_t
{
    None,
    ForestFloor,    // Anderson model 10: duff, down logs, stumps
    Litter,         // models 8 and 9: compact litter, thin duff, branches
    Brush,          // models 4 to 7: root crowns, dead stems, maquis stumps
    GrassPine,      // grass with an open-grown conifer: its needle mound, bark, cones
    GrassOlive,     // grass with an olive: its old hollow trunk
    GrassBroadleaf, // grass with a live broadleaf: its trunk base
};
const char* HoldoverFuelName(HoldoverFuel f);
// A burnt cell's holdover fuel from its fuel model and its tree (its standing
// tree's height, needles, olive).
HoldoverFuel HoldoverFuelOf(int fuelModel, float treeH, bool conifer, bool olive);

struct HoldoverLaw
{
    float share = 0.0f;    // the cells holding anything an hour after the front (dry summer)
    float medianH = 0.0f;  // how long it smoulders: lognormal median (h) ...
    float sigma = 0.0f;    // ... and sigma_ln
    float rainR0Mm = 0.0f; // rain survival exp(-R / R0), R the cumulative mm
    float kw = 0.0f;       // its heat release (kW): the smoke and the stats
    bool creeps = false;   // duff or litter: its smoulder creeps toward the unburnt edge
};
// The consult's table (p14 consult 1, 2 and 4):
//   forest floor 80% (70 to 90), 18 h, 1.0; R0 10 (logs: a cell holds as
//   long as its logs); 3 kW (a stump 1 to 5, log ends 0.3 to 1, duff 0.6/m);
//   litter 40% (30 to 50), 5 h, 0.9; R0 6 (duff); 1 kW;
//   brush 50% (40 to 60), 8 h, 1.0; R0 20 (stumps and roots); 2 kW;
//   grass and pine 60%, 6 h, 0.9; R0 6 (the needle mound as duff); 1 kW;
//   grass and olive 50%, 24 h, 1.2; R0 30 (hollow trunk); 3 kW;
//   grass and broadleaf 15%, 3 h, 0.8; R0 10 (a trunk base as a log); 1 kW.
HoldoverLaw HoldoverLawOf(HoldoverFuel f);

// The heavy fuel's moisture (the 1000 h fuel, a fraction): the share of cells
// that hold over, 1 / (1 + exp((M% - 22) / 3)) (J, after Brown et al. 1985,
// Sandberg 1980, Frandsen 1997: sound logs hold no smoulder past 25 to 30%),
// and the duration's factor 1 - 0.5 (M% - 13) / 17 within 0.3 to 1 (J).
float HoldoverShareFactor(float m1000);
float HoldoverDurationFactor(float m1000);

// Whether a burnt cell of this fuel holds over (u01 its own draw) and for how
// long (s; u1, u2 two more draws: the lognormal through Box and Muller,
// clamped to 3 sigma).
bool HoldoverForms(HoldoverFuel f, float m1000, float u01);
float HoldoverDurationSec(HoldoverFuel f, float m1000, float u1, float u2);
// The rain it takes (mm) before it goes out: -R0 ln(1 - u) for its own draw.
float HoldoverRainKillMm(HoldoverFuel f, float u01);
// The rain that counts on it (mm over dtSec at rateMmH): below 1 mm/h at half
// (the consult: light rain wets the ash cap, not the glowing core).
float HoldoverRainMm(float rateMmH, float dtSec);

// ---- Re-ignition of the receptive fine fuel beside it (p14 consult 3) ----
// Only when the fine dead fuel there is under kRelightMaxM1h (the consult:
// below 10 to 12%). The hazard of one holdover within reach (per hour):
// 0.15 Pig(m1h, Tfuel) W, W = clamp(u / 5, 0.2, 2), u the wind (m/s); Pig
// Schroeder 1969 (FuelMoisture.hpp IgnitionProbability). A typical afternoon
// about 0.1 an hour, a night under 0.01.
constexpr float kRelightMaxM1h = 0.12f;
constexpr float kRelightHazardK = 0.15f;
float HoldoverRelightPerHour(float m1h, float fuelTempC, float windMs);
// The share of an edge cell's holdovers that lie within reach (0.5 m) of the
// unburnt fuel (the consult: 10 to 15%; kHoldoverReachShare), grown by the
// smoulder's creep (1 to 5 cm/h, Rein 2013) about 1.5 times over 24 h in duff
// or litter (creeps).
constexpr float kHoldoverReachShare = 0.12f;
constexpr float kHoldoverCreepGrowth = 0.5f, kHoldoverCreepSec = 86400.0f;
float HoldoverReachShare(bool creeps, float ageSec);
// The chance it relights one neighbour in dtSec (1 - exp(-h reach dt)).
float HoldoverRelightChance(float m1h, float fuelTempC, float windMs, bool creeps, float ageSec, float dtSec);

// Its smoke: this share of its cell's flaming smoke (the consult: 0.1 to 0.5%).
constexpr float kHoldoverSmokeShare = 0.003f;
// A holdover checks its rain and its neighbours once in this long (each at
// its own phase within it), and a quenched one fades out over kHoldoverFadeSec.
constexpr float kHoldoverCheckSec = 30.0f;
constexpr float kHoldoverFadeSec = 60.0f;

} // namespace Poseidon::firespread
