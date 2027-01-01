#pragma once

// The heat ledger (fire physics phase 0, HEAT-FIELD-DESIGN.md 2.4 and
// OBJECTS-DESIGN.md C): one go/no-go integrator for everything that is not a
// Rothermel front cell (a gap's far edge, a road, a wall, a spot landing, a
// window pane, a shutter, a tyre, a curtain, a bush's leaves). Pure, no engine
// state; nothing in the game calls it yet.
//
// Every receiver runs the same accumulator against its own law:
//   acc += max(0, a q - qCrit)^n dt   while a q > qCrit
//   acc relaxes toward 0 with coolTauS while a q <= qCrit (held once it is
//   at or above holdAbove: a leaf's lost water does not come back)
//   it ignites (or breaks, or browns) once acc >= threshold, and, for a law
//   that needs one, a pilot is present (a flame within 1 to 2 m, an ember).
//
// The laws in use:
//   - thin, n = 1: an energy against an ignition energy. Fine fuel edges use
//     K = w1h Qig(M) with Qig = 581 + 2596 M kJ/kg (Rothermel 1972 in SI) and
//     qCrit = 10 + 2 U kW/m2: t_ig = K / (q - qCrit), 12 s at 20, 4 s at 40,
//     1.3 s at 100 kW/m2, never at 10.
//   - Cohen 2004 wood (after Tran et al. 1992): (q - 13.1)^1.828 against
//     11501, 336 s at 20, 65 s at 30, 16 s at 50, 4 s at 90 kW/m2.
//   - thick solid, n = 2: (q - CHF)^2 against (pi / 4) TRP^2, the
//     semi-infinite solid's t_ig = (pi / 4) (TRP / (q - CHF))^2 (a tyre, CHF
//     18, TRP 300: 69 s at 50, 490 s at 30, never at 18).

#include <cstdint>

namespace Poseidon::firespread
{

struct LedgerLaw
{
    float qCritKwM2 = 10.0f;  // no gain at or below this absorbed flux
    float exponent = 1.0f;    // n
    float threshold = 100.0f; // acc at which it ignites (kJ/m2 for n = 1)
    float coolTauS = 30.0f;   // relaxation below qCrit (s; 0 = none)
    float absorptivity = 1.0f;
    float holdAbove = 1e30f; // acc at or above this no longer relaxes
    bool needsPilot = false;
};

struct LedgerState
{
    float acc = 0.0f;
    float exposedS = 0.0f; // time spent above qCrit (s)
    bool ignited = false;
};

// One step of dt seconds at incident flux q (kW/m2) and pilot. Returns true
// on the step it ignites (once; afterwards it stays ignited and returns false).
bool StepLedger(LedgerState& s, const LedgerLaw& law, float qKwM2, bool pilot, float dt);
// Time to ignite at a constant flux from a cold start (s; a negative value:
// never at this flux).
float LedgerTimeAt(const LedgerLaw& law, float qKwM2);
// Share of the way to ignition, 0..1 (what a debug overlay or a scorch look
// reads).
float LedgerShare(const LedgerState& s, const LedgerLaw& law);

// ---- Laws ----
constexpr float kQigBaseKjKg = 581.0f;     // heat of preignition, dry (Rothermel 1972, SI)
constexpr float kQigWaterKjKg = 2596.0f;   // ... per unit moisture fraction
constexpr float kGrassLoad1hKgM2 = 0.166f; // Anderson fm1, 0.74 t/acre

// Qig(M), kJ per kg of fuel.
float HeatOfPreignition(float moisture);
// A thin fine-fuel edge (grass, litter, a cell's margin): K = load Qig(M),
// qCrit = 10 + 2 U (U the midflame wind, m/s), cools with 30 s, needs a pilot.
LedgerLaw FineFuelLaw(float load1hKgM2, float moisture, float midflameWindMs);
// Cohen 2004 wood: a frame, door, fascia, rafter tail, shutter, cladding.
// surface: 1 sound and painted, 0.7 weathered (ignites sooner), 1.2 fresh
// paint (later): it scales the threshold.
LedgerLaw WoodLaw(float surface = 1.0f);
// A thick solid by its critical heat flux and thermal response parameter
// (kW s^0.5 / m2): t = (pi / 4) (TRP / (q - CHF))^2.
LedgerLaw ThickSolidLaw(float chfKwM2, float trp, float coolTauS = 300.0f);
LedgerLaw TyreLaw();        // CHF 18, TRP 300
LedgerLaw UpholsteryLaw();  // CHF 10, TRP 120: 28 s at 30
LedgerLaw CarPlasticsLaw(); // CHF 14, TRP 275
// n = 1 laws (kW s / m2 above qCrit):
LedgerLaw CurtainLaw();      // q_cr 12, 200: 11 s at 30
LedgerLaw CanvasLaw();       // as a curtain
LedgerLaw LitterLaw();       // cured grass pad, debris, hay under a vehicle: q_cr 8, 300
LedgerLaw GlassCrackLaw();   // q_cr 4, 1200: 3.3 min at 10, 75 s at 20, 26 s at 50
LedgerLaw GlassFalloutLaw(); // q_cr 25, 6000: 4 min at 50, 92 s in a flame at 90
// Leaf scorch (browning without flame): q_cr 2.5, 350 kJ/m2, 20 s cooling
// while under 60 kJ/m2 and held above it (a leaf's lost water stays lost):
// 47 s at 10, 16 s at 25, 9.3 s at 40 kW/m2. sclerophyll false: thin
// deciduous leaves, 250 kJ/m2.
LedgerLaw LeafScorchLaw(bool sclerophyll = true);

} // namespace Poseidon::firespread
