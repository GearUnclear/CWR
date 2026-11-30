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
    // (flee2) The cell at (x, z) raised to class c (never lowered).
    void Raise(float x, float z, HotClass c);
    // (flee2) The cell (i, j)'s class and due byte (255 none), unchecked.
    HotClass CellClass(int i, int j) const
    {
        return static_cast<HotClass>(_cls[static_cast<std::size_t>(j) * static_cast<std::size_t>(_nx) + i]);
    }
    std::uint8_t CellEta(int i, int j) const
    {
        return _eta[static_cast<std::size_t>(j) * static_cast<std::size_t>(_nx) + i];
    }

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
// (flee2) With reach given (whether he can walk there from where he stands:
// fences, walls and houses in the way; the fire left out), the bearings'
// refuges are tried best first, at most kRefugeReachChecks of them; none
// reachable is none found. Without it, as before.
using HotReach = std::function<bool(float x, float z)>;
constexpr int kRefugeReachChecks = 4;
HotRefuge FindRefuge(const HotMask& m, float x, float z, float windX, float windZ, float maxM, float speedMps,
                     const HotFlux& flux = nullptr, const HotReach& reach = nullptr);

// ---- 3. (flee2) long routes, the walled in, long fronts, frightened people ----

// The strategic planner (50 m fields) reads the mean of the operative cost
// factor (HotMask::CostAt) over a field's cells, flame counted at
// kStratFlameCost [J: a field all aflame is worth a detour of some 2 km; a
// strip of flame across a field costs it a few times]. Cells outside the mask
// count cool. A planned route ahead whose fields' extra cost rose by more than
// kStratReplanRise since it was last looked at (and with a field at
// kStratReplanField or more) is planned again, at most every kStratCheckSec.
constexpr float kStratFlameCost = 40.0f;
constexpr float kStratReplanRise = 1.0f;
constexpr float kStratReplanField = 2.0f;
constexpr float kStratCheckSec = 5.0f;
// The means over a window of fieldM fields: out[(fz - fz0) * nfx + (fx - fx0)],
// the fields that hold the mask's cells (field fx covers x in [fx, fx + 1) fieldM).
void HotFieldMeans(const HotMask& m, float fieldM, std::vector<float>& out, int& fx0, int& fz0, int& nfx, int& nfz);

// The class the summed field's flux gives a cell (the mask's rings are one
// source's each; near a long front the field sums many): over kHotDangerKwM2
// danger, over kHotCautionKwM2 caution.
HotClass ClassOfFlux(float qKwM2);
// The summed pass samples the field on an 8 m lattice (2 x 2 cells) within
// kSumNearM of each man near the fire, at most kSumMaxSamples a step, in
// chunks of kSumChunk (the heat step's parts).
constexpr float kSumLatticeM = 8.0f;
constexpr float kSumNearM = 40.0f;
constexpr int kSumMaxSamples = 1024;
constexpr int kSumChunk = 16;

// The dose of a way out, by the burn ledger's own law: a copy of the man's
// ledger stepped through the flux at each stride (q, kW/m2; stepSec each),
// then a stay at stayKw for staySec. What it adds to his damage, and to the
// bare skin's dose (the tie between two harmless ways).
struct WalkDose
{
    float damage = 0.0f;
    float bareTdu = 0.0f;
};
WalkDose WalkDoseOf(const BurnLedger& now, const float* q, int n, float stepSec, float stayKw, float staySec);
// The flux a stride takes without the field's own look, by the mask's class
// [the consult: grass flame contact 80 to 130 kW/m2 (Frankman et al. 2013);
// 7 and 2.5 kW/m2 the rings' lines; a cool cell under the gate]
constexpr float kWalkFlameKwM2 = 100.0f;
constexpr float kWalkDangerKwM2 = 10.0f;
constexpr float kWalkCautionKwM2 = 4.0f;
float ClassFlux(HotClass c);
// The ground under a point: fuel, bare (a road, a ploughed field, water's
// edge: nothing to burn) or black (burnt out, no flame left).
enum class GroundKind : std::uint8_t
{
    Fuel = 0,
    Bare = 1,
    Black = 2,
};
using HotGround = std::function<GroundKind(float x, float z)>;
// The walled in's ways (FindRefuge found no cool ground he can reach): each
// one's place and its estimated dose.
enum class EscapeKind : std::uint8_t
{
    None = 0,
    Black = 1,   // through the front's thinnest part onto the burnt ground behind it
    Stay = 2,    // stay on the burnt (or bare) ground he stands on
    House = 3,   // inside a stone house not burning
    Wall = 4,    // crouched behind a stone wall, on its far side from the fire
    Refuge = 5,  // (logs) FindRefuge's own
    Through = 6, // (logs) merge 36's 30 m upwind, nothing better known
};
struct EscapeOption
{
    EscapeKind kind = EscapeKind::None;
    float x = 0.0f, z = 0.0f;
    float distM = 0.0f;
    WalkDose dose;
    float flameM = 0.0f; // flame crossed on the way (m)
};
// Into the black [the consult (flee\consult.md): standard practice is to
// enter the black through a backing or flank edge, flames under 0.5 m and
// under 1 m deep; the flux falls under 1.5 kW/m2 5 to 15 s after the front
// leaves; 5 to 15 m behind a front it is 1 to 5 kW/m2]: along 16 bearings in
// 2 m strides out to kBlackMaxM, through flame and its rings, to the first
// ground black or bare and not in flame, then kBlackInM on into it (where
// that is black or bare too), and a stay of kBlackStaySec there at its flux.
// Each stride's flux is the field's (at most fluxLooks looks in all, flame
// and danger strides first) or ClassFlux. The least dose (with reach given,
// the least of those he can reach, at most kBlackReachChecks tried: a fence
// refuses a whole side's bearings); kind None when no bearing reaches the black.
constexpr int kBlackReachChecks = 8;
constexpr float kBlackMaxM = 40.0f;
constexpr float kBlackInM = 8.0f;
constexpr float kBlackStaySec = 15.0f;
constexpr int kBlackFluxLooks = 96;
EscapeOption BestThroughBlack(const HotMask& m, float x, float z, const BurnLedger& now, float speedMps,
                              const HotFlux& flux, const HotGround& ground, int fluxLooks = kBlackFluxLooks,
                              const HotReach& reach = nullptr);
// A leg's strides (2 m) from a to b: each one's flux as BestThroughBlack's,
// into q (at most maxN); the number written, the flame crossed in flameM.
int LegFlux(const HotMask& m, float ax, float az, float bx, float bz, const HotFlux& flux, int& looks, float* q,
            int maxN, float& flameM);
// Staying put on the burnt ground: his flux now for kStaySec [the consult:
// on the black the flux is under 1.5 kW/m2 5 to 15 s after the front leaves].
constexpr float kStaySec = 15.0f;
// Inside a stone house while a grass front passes outside: under 1 kW/m2 away
// from the windows, the air under 10 C warmer [the consult: J, Australian
// shelter studies]; it stays there kHouseStaySec (out onto the black 1 to 2
// min after the front passed).
constexpr float kHouseInsideKwM2 = 0.5f;
constexpr float kHouseStaySec = 60.0f;
// Behind a 1 to 2.5 m stone wall, crouched: the radiant dose cut 3 to 5 times
// [the consult, J]; held kWallStaySec; only where the lee ground will not
// burn under him while he waits (bare or black, or no flame due by then).
constexpr float kWallShield = 4.0f;
constexpr float kWallStaySec = 20.0f;
constexpr float kWallMinM = 0.9f, kWallMaxM = 3.0f;
constexpr float kShelterMaxM = 40.0f;
// The least-dose way among n (damage first, then the bare dose, then the
// shorter): its index, -1 for none.
int LeastDose(const EscapeOption* opts, int n);

// Frightened people (civilians; [the consult, J, Haynes et al. 2010]): they
// notice flame seen within kPanicSeeM (flames seen at 200 to 500 m start
// movement; the mask's window is smaller), the flame due within
// kPanicEtaSec, or heat felt over kPanicKwM2; they run, each his own way
// (families keep together, lone adults scatter: the game's civilians scatter),
// away from the flame and never straight downwind ahead of a head, out to
// kPanicFleeM (300 to 800 m in life, stopping at a road, village or bare
// field); they come back only once no flame is within kPanicCalmM of them
// nor of their leader and kPanicHoldSec has passed (general return 5 to 15
// min after the passage, flames 150 to 200 m away).
constexpr float kPanicSeeM = 150.0f;
constexpr float kPanicEtaSec = 120.0f;
constexpr float kPanicKwM2 = 1.5f;
constexpr float kPanicFleeM = 200.0f;
constexpr float kPanicCalmM = 150.0f;
constexpr float kPanicHoldSec = 60.0f;
// Soldiers caught in the open break formation and run each his own way when
// the flame is due within kBreakEtaSec or the heat felt is over kBreakKwM2
// [the consult, J: they break when arrival is under 20 to 30 s, and always
// when heat is felt, about 5 kW/m2].
constexpr float kBreakEtaSec = 25.0f;
constexpr float kBreakKwM2 = 5.0f;
// The way a frightened man runs from flame at (fx, fz) with the wind (m/s):
// straight away, or across the wind to his own side (and a little downwind)
// when running away would take him downwind ahead of the head.
void PanicBearing(float x, float z, float fx, float fz, float windX, float windZ, float& dx, float& dz);
// The nearest flame cell within r (its centre), false when none.
bool NearestFlame(const HotMask& m, float x, float z, float r, float& fx, float& fz);

// ---- 4. (flee2) a cook-off wreck's lethal ground ----

// A burning ammunition truck (or armour with HE rounds aboard) throws its
// remaining blasts over its cook-off (FireObjects.cpp: 20 to 30 min). Its
// ground is the blast law's own (FireBlastHurt.hpp ManWoundStrikes, an
// ammunition load's half fragments, kCookOffRoundKg rounds): danger where a
// standing man takes kCookDangerStrikes expected wounding strikes from its
// biggest blast still to come (about a 5% kill a blast: 39 m for an ammunition
// truck's 3 kg, 68 m for a 30 kg cluster, 28 m for armour's 3 kg HE), caution
// where he takes kCookCautionStrikes (a wound in about one blast in four: 49
// m for 3 kg). The hot mask takes them as its danger and caution classes (path
// costs in both planners, the flee trigger, a refuge only outside), a planned
// leg that would walk into the danger disc is planned again, and a soldier
// inside it breaks and runs. At most kCookZonesMax a step.
constexpr float kCookDangerStrikes = 0.65f;
constexpr float kCookCautionStrikes = 0.3f;
constexpr int kCookZonesMax = 8;
struct CookZone
{
    float x = 0.0f, z = 0.0f;
    float dangerM = 0.0f, cautionM = 0.0f;
    float kg = 0.0f; // its biggest blast still to come (TNT kg)
};
// The distance out to which a standing man in the open takes `strikes`
// expected wounding strikes from a cook-off blast of kg (fragK its fragment
// share, kCookOffRoundKg its rounds).
float CookOffStrikeReachM(float kg, float fragK, float strikes);
CookZone CookZoneOf(float x, float z, float maxKg, float fragK);
// Its caution and danger discs on the mask (never lowering a class).
void StampCookZone(HotMask& m, const CookZone& c);
bool InCookDanger(const CookZone& c, float x, float z);
// Whether the leg a to b, from outside the danger disc, enters it.
bool CookSegmentEnters(const CookZone& c, float ax, float az, float bx, float bz);

} // namespace Poseidon::firespread
