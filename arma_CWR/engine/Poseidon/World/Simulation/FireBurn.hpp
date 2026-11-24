#pragma once

// People in the fire's heat (fire physics; the owner: "burn damage to people
// near flames: yes. AI avoids hot zones: yes."). Pure, no engine state;
// FireSpreadWorld.cpp feeds it from the heat field (HeatField.hpp) at the
// fixed heat step and turns its answers into damage and AI moves.
//
// 1. The burn ledger: one per person on foot. Each heat step the incident
//    flux q (kW/m2: radiation, flame contact, plume) and the gas temperature
//    at the head go in; the thermal dose D = sum q^(4/3) dt (TDU, (kW/m2)^(4/3)
//    s; Eisenberg 1975, Rew 1997 HSE CRR 129) builds on the bare skin (face,
//    neck, hands, 10% of the body) and, through the uniform, on the covered
//    skin; burned area (second and third degree) and a hot-gas airway dose
//    turn into the game's damage (0..1, 1 dead). Under the harmless flux the
//    dose that has done no harm yet decays (the skin cools); burns done are
//    kept. Every value and its source: people\consult.md beside the squad's
//    report (the consultant's answers; M measured, F fitted, J judgement).
//
// 2. The hot ground: a coarse mask (4 m cells) over the fire, rebuilt each
//    heat step from the field's sources (flame, the 7 kW/m2 danger ring, the
//    2.5 kW/m2 caution ring) and from the front's spread ahead (the seconds
//    until flame reaches a cell, along each front cell's ellipse). The path
//    planner reads a cost factor from it (flame blocked); a man in heat looks
//    for his way out on it (FindRefuge).

#include <cstdint>
#include <functional>
#include <vector>

namespace Poseidon::firespread
{

// ---- 1. The burn ledger ----

// The ammo name the fire's burns go through Object::DoDammage with (local,
// the owner's): val is the damage they add, no hit geometry.
constexpr const char* kBurnAmmo = "#udfireburn";

// Flux under the gate harms no one, ever (API 521 uses 1.58 kW/m2, Buettner
// 1951 1.7; strong sun is about 1.0) [M]; a linear ramp between [J]. The dose
// counts raw q (the thresholds were fitted to raw q), gated, not q - q0.
constexpr float kBurnGateLoKwM2 = 1.2f;
constexpr float kBurnGateHiKwM2 = 1.7f;
// Bare-skin thresholds (TDU; Rew 1997, O'Sullivan and Jagger 2004 HSE RR129):
// pain 85 to 125 (API 521's pain times all come to 110 to 125) [M/F]; first
// degree 80 to 130 [M/F]; second degree (blisters) 225 to 240 at 4.2 kW/m2 for
// 33 s and 16.8 for 5.6 s (Stoll and Greene 1959) and 240 to 350 (Rew) [M];
// third degree 870 to 2600 [F].
constexpr float kBurnPainTdu = 100.0f;
constexpr float kBurnFirstTdu = 105.0f;
constexpr float kBurnSecondTdu = 250.0f;
constexpr float kBurnThirdTdu = 1000.0f;
// The body is not evenly lit: the side facing the flame takes the full dose,
// the lee side down to this share of it [J]. A dose D burns the share
// (1 - th / D) / (1 - kBurnLeeShare) of a skin region past a threshold th.
constexpr float kBurnLeeShare = 0.2f;
// Skin regions (% of body surface): face, neck and hands bare [J, the consultant].
constexpr float kBurnBarePct = 10.0f;
constexpr float kBurnCoveredPct = 90.0f;
// A single layer of cotton or polycotton raises the dose to injury 2 to 3
// times while it does not burn [J; TNO Green Book CPR 16E: a clothed
// population's lethality about 0.14 of bare while the clothes do not ignite].
constexpr float kBurnClothFactor = 2.5f;
// Clothing ignites at q^2 t of 2.5e4 to 4.5e4 (kW/m2)^2 s (Green Book) [F,
// verify]: 25 to 45 s at 30 kW/m2, 2.5 to 4.5 s in flame.
constexpr float kClothIgniteQ2t = 3.5e4f;
// Burning clothing heats the skin under it [J]: it burns on this long (burnt
// away or beaten out), after which the skin it covered is bare.
constexpr float kClothBurnKwM2 = 25.0f;
constexpr float kClothBurnSec = 8.0f;
// Burned area to death: with field care the LD50 is about 45 to 60% of the
// body second degree or worse (Bull 1971, Lancet) [M]; third degree counts
// twice [J]. The game kills at its damage 1, so the LD50 is the line.
constexpr float kBurnLethalPct = 50.0f;
// First-degree burns (sunburn-like) on the bare skin sting: a little damage [J].
constexpr float kBurnFirstDamage = 0.03f;
// The airway: Purser (SFPE Handbook 2016), a lightly clothed person's
// tolerance to hot gas t(min) = 4.1e8 T(C)^-3.61 [F]: 5.7 min at 150 C, 28 s
// at 300 C, 2 s at 600 C. Counted over 120 C [J]; a person running through
// holds the breath the first seconds [J]; FED 1 incapacitates, which in the
// game (no unconscious state) is death; under 0.3 no harm [J].
constexpr float kAirwayFromC = 120.0f;
constexpr float kBreathHoldSec = 3.0f;
constexpr float kAirwayHarmFed = 0.3f;
// The gas round the head inside grass flames: 800 to 1000 C at the peaks,
// 500 to 800 C time-averaged (Frankman et al. 2013) [M]; the head is in it
// when the flame covers the upper body [J].
constexpr float kFlameGasC = 750.0f;
// Recovery: a dose that has burned nothing yet decays when the flux falls
// under the gate, with tau the length of the exposure before it (a heated
// semi-infinite solid's surface excess falls to about 40% one exposure-length
// after, 27% after three) [F], 10 to 60 s [J]. A region past the
// second-degree line keeps its dose (burns done are kept).
constexpr float kRecoverMinSec = 10.0f;
constexpr float kRecoverMaxSec = 60.0f;

struct BurnLedger
{
    float bare = 0.0f;    // dose on the bare skin (TDU)
    float covered = 0.0f; // on the covered skin (TDU, after the cloth)
    float clothQ2t = 0.0f;
    bool clothLit = false;
    float clothLeft = 0.0f; // seconds its clothing burns on
    bool clothGone = false; // burnt away: the skin under it is bare
    float hotGasSec = 0.0f; // the breath held so far in hot gas
    float airFed = 0.0f;
    float exposureSec = 0.0f; // the current exposure's length
    float coolSec = 0.0f;     // seconds since the flux fell under the gate
    float tbsa2 = 0.0f;       // % of the body burned second degree or worse (kept)
    float tbsa3 = 0.0f;       // third degree (kept)
    float damage = 0.0f;      // what its burns are worth in game damage (kept, 0..1)
    float peakQ = 0.0f;
    float doseTime = 0.0f; // seconds in heat over the gate, all told
    bool pain = false;     // pain reached (kept)
};

struct BurnStep
{
    float damage = 0.0f; // the ledger's damage after the step
    float delta = 0.0f;  // what the step added
    bool painNow = false;
    bool clothCaught = false; // its clothing caught this step
};

// The gate's weight on q (0 under kBurnGateLoKwM2, 1 from kBurnGateHiKwM2).
float BurnGate(float qKwM2);
// The share of a skin region burned past a threshold by a dose (0..1).
float BurnShare(float doseTdu, float thresholdTdu);
// The game damage of burned areas (%) and an airway dose (0..1).
float BurnDamageOf(float tbsa2, float tbsa3, float bareTdu, float airFed);
// Purser's tolerance time (s) at a gas temperature (C); large under 100 C.
float AirwayToleranceSec(float gasC);
// The gas temperature round the head (C) from a heat sample: the plume's,
// or the flame's when the flame covers the upper body (contactShare over a
// half; contact flux q against the field's 90 kW/m2).
float HeadGasC(float plumeGasK, float contactShare, float qContactKwM2);
// One step: flux q (kW/m2) on the person, gas at the head (C), dt (s).
BurnStep StepBurnLedger(BurnLedger& b, float qKwM2, float gasC, float dt);

// ---- 2. The hot ground ----

enum class HotClass : std::uint8_t
{
    Cool = 0,
    Caution = 1, // over 2.5 kW/m2 now: pain within half a minute
    Danger = 2,  // over 7 kW/m2 now: burns within 20 s
    Flame = 3,   // in or under flame now
};

constexpr float kHotCellM = 4.0f;
// How far ahead along the spread the mask looks (s) [J], and the spread
// marched at most this far from a front cell (m).
constexpr float kHotLookSec = 90.0f;
constexpr float kHotLookMaxM = 200.0f;
// The rings round a flame: 7 kW/m2 at 4 flame lengths (Butler and Cohen
// 1998, IJWF 8:73; radiation only, flat ground, no wind) [M]; 2.5 kW/m2 at
// about 11 to 12 (the consultant, the strip view factor scaled from 4H) [F];
// capped [J].
constexpr float kHotDangerPerFlameM = 4.0f;
constexpr float kHotCautionPerFlameM = 11.5f;
constexpr float kHotCautionMaxM = 30.0f;
constexpr float kHotDangerKwM2 = 7.0f;
constexpr float kHotCautionKwM2 = 2.5f;
// The path planner's cost factors [J]: flame blocked; danger and the flame due
// within kHotSoonSec dear; caution and the flame due within kHotLookSec a
// little dear.
constexpr float kHotBlocked = 1e6f;
constexpr float kHotDangerCost = 8.0f;
constexpr float kHotCautionCost = 2.0f;
constexpr float kHotSoonSec = 30.0f;
constexpr float kHotSoonCost = 8.0f;
constexpr float kHotLaterCost = 2.5f;
constexpr float kHotNoEta = 1e9f;

// The rings (m from the flame's edge) round a flame sheet of length L, and
// round a point of radiant power P (kW): r = sqrt(P / (4 pi q)).
void PanelHotRings(float flameM, float& dangerM, float& cautionM);
void PointHotRings(float radiantKw, float& dangerM, float& cautionM);
// The front's rate along a direction at angle theta off its head (cosine
// given), from an ellipse with the fire at its rear focus (Anderson 1983).
float SpreadRateAt(float headRate, float ecc, float cosTheta);

class HotMask
{
  public:
    // A window (world x, z), cleared to cool and no flame due.
    void Reset(float x0, float z0, float x1, float z1);
    void Clear();
    bool Empty() const { return _cls.empty(); }
    int Width() const { return _nx; }
    int Height() const { return _nz; }
    float X0() const { return _x0; }
    float Z0() const { return _z0; }
    // The class at least c over a disc (x, z, r).
    void StampDisc(float x, float z, float r, HotClass c);
    // The flame due at (x, z) in at most etaSec.
    void StampEta(float x, float z, float etaSec);
    HotClass ClassAt(float x, float z) const;
    float EtaAt(float x, float z) const; // kHotNoEta when none due
    // The path cost factor at (x, z): 1 cool, kHotBlocked in flame.
    float CostAt(float x, float z) const;
    bool BlockedAt(float x, float z) const { return ClassAt(x, z) == HotClass::Flame; }
    // Whether the segment crosses flame (sampled every 2 m; its first
    // skipM left out, where the walker stands).
    bool SegmentBlocked(float ax, float az, float bx, float bz, float skipM = 0.0f) const;
    // Cells hot now or flame due (the cost line).
    int HotCells() const;
    // Any cell within r of (x, z) hot now or with flame due.
    bool AnyHot(float x, float z, float r) const;
    // (step 15) A cell's class and due time as stored (255: none): the
    // multiplayer copy a client's AI paths read, cell by cell.
    void SetCell(float x, float z, HotClass c, std::uint8_t etaByte);
    std::uint8_t EtaByteAt(float x, float z) const;

  private:
    bool Index(float x, float z, int& i) const;
    float _x0 = 0.0f, _z0 = 0.0f;
    int _nx = 0, _nz = 0;
    std::vector<std::uint8_t> _cls;
    std::vector<std::uint8_t> _eta; // seconds, 255 none
};

// Where a man in heat makes for: the nearest ground cool now and with no
// flame due before he gets there and a margin, along 16 bearings out to
// maxM, never through flame (but his first stride out of it), dearer through
// danger, downwind (into the head's path) dear, upwind (toward the burnt
// ground) a little cheaper [J].
struct HotRefuge
{
    bool found = false;
    float x = 0.0f, z = 0.0f;
    float distM = 0.0f;
    int dangerCells = 0;
};
constexpr float kRefugeMarginSec = 30.0f;
constexpr float kRefugeFlameStrideM = 4.0f;
// its score: metres walked, plus 6 m a danger cell crossed, plus these times
// the walk's share along the wind (downwind dear, upwind a little cheaper) [J]
constexpr float kRefugeDownwindM = 60.0f;
constexpr float kRefugeUpwindM = 8.0f;
// With flux given (the heat field's flux on a man standing at a point,
// kW/m2), a refuge must also be under kRefugeFluxKwM2 there: the mask's rings
// are one source's each, while the field sums them (a long front, shrubs, a
// burning house); looked at every 4 m, at most kRefugeFluxSamples looks along
// each bearing.
using HotFlux = std::function<float(float x, float z)>;
constexpr float kRefugeFluxKwM2 = 1.5f;
constexpr int kRefugeFluxSamples = 12;
HotRefuge FindRefuge(const HotMask& m, float x, float z, float windX, float windZ, float maxM, float speedMps,
                     const HotFlux& flux = nullptr);

} // namespace Poseidon::firespread
