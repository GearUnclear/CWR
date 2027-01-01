#pragma once

// Spreading wildland fire (FIRE-SPREAD explore lane, behind
// POSEIDON_XP_FIRESPREAD, off by default).
//
// The pure core: no engine state, no GL, so unit tests can run it.
//
// Physics, all from the published fire behaviour literature:
//  * Surface rate of spread: Rothermel (1972) with Albini's (1976)
//    corrections, the model behind BEHAVE, BehavePlus, FARSITE and FlamMap.
//  * Fuels: Anderson's (1982) 13 standard fire behaviour fuel models (loads,
//    surface-to-volume ratios, depths, moisture of extinction).
//  * Wind and slope: Rothermel's wind and slope factors combined as vectors
//    (the BEHAVE method); midflame wind from the 10 m wind by a wind
//    adjustment factor per fuel model (Baughman and Albini 1980, sheltered
//    under a canopy).
//  * Fire shape: an ellipse with the ignition at its rear focus, length to
//    breadth from the 10 m wind (Alexander 1985; the effective midflame wind
//    taken back to 10 m by the fuel's wind adjustment factor), so flank and
//    backing rates follow from the head rate.
//  * Build-up: a fire from a point (an ignition, a spot fire) does not run
//    at its equilibrium rate at once: R(t) = R_eq (1 - exp(-a t)) with t the
//    fire's age (the Canadian FBP System, Forestry Canada Fire Danger Group
//    1992, ST-X-3; see kBuildUpPerMin). A line ignition kMatureLineM or
//    wider starts at its full rate (Cheney and Gould 1995).
//  * Intensity and flames: Byram's fireline intensity from Rothermel's
//    reaction intensity and Anderson's (1969) flame residence time
//    (384 / sigma minutes); flame length from Byram (1959).
//  * Crowns: Van Wagner's (1977) critical surface intensity for torching
//    from canopy base height and foliar moisture; active crown spread by
//    Rothermel's (1991) 3.34 x fuel model 10 rule with Van Wagner's
//    critical rate (3 / canopy bulk density). (Params::crown) A burning
//    conifer crown passes the crown fire on to the closed conifer canopy
//    round it at that rate while it burns; where the crown fire's own normal
//    speed beats the critical rate the cell it reaches is part of an active
//    crown fire (Cell::crownRun): its tree torches whatever its own surface
//    fire (Van Wagner's conditional crown fire) and it passes the run on.
//  * Torching only where a tree stands in the cell, and only a conifer (Van
//    Wagner's formula was fitted to conifer stands; summer broadleaf foliage
//    at 150 to 250% moisture scorches rather than torches); active crown fire
//    only in conifer forest.
//  * Spotting: embers only from a torching tree, while it torches; each
//    ember's distance a lognormal draw (Sardoy et al. 2008), most landing a
//    few tens of metres out, never past Albini's (1979) maximum spot distance
//    from a single torching tree (AlbiniTorchSpotMaxM); the ignition chance
//    from the fine fuel moisture.
//
// The grid: a sparse grid of square cells (8 m by default). Each cell holds a
// fuel model, a canopy flag, its ground height, its state and the fire's
// anchor that reached it. The front is Huygens' principle on the model's own
// ellipse, not a lattice (the realism audit's C3): the ellipse's travel time
// from a point is a gauge, g(p) = (|p| - e p.h) / (R (1 - e)) (Gauge), so
// every direction is exact. Each caught cell carries an anchor (Anchor: an
// ignition point, a spot fire's landing point, the ignition line itself, or
// a short piece of front) and each step every unburnt neighbour of the front
// (the 8 adjacent cells; no knight's moves) takes, over the front cells round
// it, the soonest arrival from their anchors: the travel time integrated
// along the straight ray through each cell's own ellipse (its own fuel,
// slope and noise), through its build-up. An anchor counts only if that ray
// crosses burnable cells and no road; otherwise the giver's own piece of
// front (a short segment through its centre, square to its front) does, so a
// fire entering a new fuel restarts there as a straight front. Past
// kAnchorMaxM from a cell a new anchor kAnchorSlideM behind it on the same
// ray takes over (its time from the old one), so the rays stay short and a
// wind shift turns the front where it is. In uniform fuel and a steady wind
// a point fire is the model's ellipse, a line fire the line and its ends'
// half ellipses: sides diverging atan(b / c) (9.6 deg for a length to
// breadth of 6), corners rounded over the run, the head at the model's rate.
//
// A cell catches when the front first enters its square (its centre a little
// later), flames until its far corner has burnt for the residence time, and
// its views carry the exact front (FrontAgeAt), so nothing is drawn in cell
// squares. Intensity follows the front's normal speed (FrontSpeed: the head's
// at the head, b / t on a flank). Spread and flames are separate: the front
// cells keep spreading for as long as they have unburnt neighbours.
//
// Roads are barriers between cells, not fuel-less margins (the fire science
// consult's ninth answer): only a cell whose centre lies on a road's bare
// running surface is bare; every cell near one keeps its line (Fuel::road*).
// A step across the bare surface needs flame contact (the gap along the wind
// within L sin(tilt) + 0.4 L), else the cell throws embers across once
// (RoadEmberChance), lighting a spot fire beyond the far edge.
//
// Positions are world metres, x east and z north. The core steps at a fixed
// rate and touches at most a fixed number of cells per step, so its cost has
// a ceiling whatever the fire does.
//
// What it hands the drawing code moves smoothly, not in cells and steps: a
// cell catches at the moment within its step its progress reached 1 (not at
// the step's end), remembers the direction the front came from and how long
// it takes to cross the cell, and the views run on a display clock one step
// behind the simulation, interpolated between steps. PartStrength says how
// hard any point inside a burning cell flames now, so a front sweeps across
// the cell instead of a whole 8 m square lighting at once.

#include <Poseidon/World/Simulation/FireHoldover.hpp>
#include <Poseidon/World/Simulation/HeatLedger.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace Poseidon::firespread
{
class SaveWriter;
class SaveReader;
class SyncSender;
class SyncReceiver;

// Anderson (1982) fuel model numbers 1 to 13; 0 = does not burn.
constexpr int kFuelModels = 14;

struct FuelModel
{
    const char* name;
    float w1h, w10h, w100h, wLive; // fuel loads, tons per acre
    float sav1h;                   // 1 h dead surface-to-volume ratio (1/ft); 10 h 109, 100 h 30, live 1500
    float depthFt;                 // fuel bed depth (ft)
    float mxDead;                  // dead fuel moisture of extinction (fraction)
    float waf;                     // wind adjustment factor, 10 m wind to midflame, unsheltered
};

const FuelModel& Model(int fm);

// Fuel moisture (fractions of dry weight).
struct Moisture
{
    float m1h = 0.06f; // fine dead fuel: dry summer afternoon 0.03 to 0.06, night 0.10 to 0.14, after rain 0.25+
    float m10h = 0.07f;
    float m100h = 0.09f;
    float mLive = 1.00f;  // live herbaceous and woody (cured grass 0.3, green 1.2 to 2.5)
    float foliar = 1.00f; // canopy foliar moisture (Van Wagner), typical 0.9 to 1.2
    // (dynamic moisture) fuel model 1's dead moisture of extinction instead
    // of Anderson's 0.12 (0: Anderson's): FuelMoisture.hpp kGrassExtinction,
    // Scott and Burgan's 0.15, so a grass fire lies down and creeps at night.
    float mxGrass = 0.0f;
    // (dynamic moisture, S6) grass curing (Scott and Burgan 2005's dynamic
    // load transfer, fuel models 1 and 3): the 1 h load times curing stays
    // dead, the rest is live herb at mHerb, with the grass's own surface to
    // volume ratio. 1: fully cured, Anderson's models as published.
    float curing = 1.0f;
    float mHerb = 0.30f;
};
// Anderson's dead moisture of extinction of a fuel model, or Moisture::mxGrass
// for fuel model 1 when that is set.
float DeadExtinction(int fm, const Moisture& m);

// (dynamic moisture) The moisture class of a cell's ground (FuelMoisture.hpp
// MoistureClassOf): its slope and aspect from the gradient (rise per run, x
// east, z north), its shade (0 open, 1 partial: trees over it, 2 closed: under
// a closed canopy) and its place against the ring 150 m round it (its height
// and the ring's mean). Defined in FuelMoisture.cpp.
int GroundMoistureClass(float gx, float gz, int shade, float heightM, float ringMeanM);
// The class of flat, open, mid-slope ground (a cell's before it is classed).
int OpenFlatMoistureClass();
// The ring's radius (m) and the number of classes (FuelMoisture.hpp kMoistureClasses).
constexpr float kMoistureRingM = 150.0f;
constexpr int kMoistureClassCount = 153;

// (Params::heat, physics step 8) A wall that does not burn (stone, brick):
// its footprint's centre line from (x0, z0) to (x1, z1) (world m), its top
// above the ground and its half thickness. An occluder: no flux below its
// top, flame contact on the far side only above it (GapFluxAt), so ground
// fuel behind it is reached only by embers.
struct WallPiece
{
    float x0 = 0.0f, z0 = 0.0f, x1 = 0.0f, z1 = 0.0f;
    float topM = 2.0f;
    float halfThickM = 0.3f;
};
// Walls lower than this are no occluders (a kerb: the flames lap over it).
constexpr float kWallMinTopM = 0.5f;

// What the caller says grows at a point.
struct Fuel
{
    std::uint8_t model = 0;   // Anderson model, 0 = none
    bool canopy = false;      // trees over it (crown fuel)
    bool sheltered = false;   // under a closed canopy: the midflame wind is sheltered (WAF 0.15)
    float canopyBaseM = 4.0f; // canopy base height (m)
    float canopyTopM = 14.0f; // canopy top (m)
    float canopyBulkKgM3 = 0.12f; // canopy bulk density (kg/m3): Van Wagner's critical crown rate, 3 / CBD m/min
    // The tallest tree standing in the cell (its top above the ground, m; 0
    // none) and where (m off the cell's centre): a torching crown's flame
    // stands on it. The tallest shrub's height (m; 0 none).
    float treeHeightM = 0.0f;
    float treeOffX = 0.0f, treeOffZ = 0.0f;
    float shrubHeightM = 0.0f;
    // That tree (or the forest block) is a conifer: only conifers torch and
    // carry a crown fire (TorchingIntensityKwM was fitted to conifers).
    bool conifer = true;
    // (Params::crown) The canopy over the cell is mostly conifer (most of the
    // trees within 9 m; a forest block's own kind): a sheltered cell with no
    // tree of its own still carries a crown fire through the crowns over it.
    bool canopyConifer = false;
    // It is an olive (partly torches: kOliveTorchKwM).
    bool olive = false;
    // The nearest road's bare running surface within reach (roadHalfM 0:
    // none): a point on its centre line (m off the query point), its
    // direction (unit) and the bare surface's half width (m).
    float roadOffX = 0.0f, roadOffZ = 0.0f, roadDirX = 0.0f, roadDirZ = 1.0f, roadHalfM = 0.0f;
    // (buildings builder) Bare because a building's footprint and apron
    // cover the query point: the burning cells beside it draw their ground on
    // up to that apron (BurningView::builtSides).
    bool built = false;
    // (Params::heat, physics step 7) The burnable share of the cell's ground
    // (0..1): its texture's grass share less its road surface and building
    // aprons, from sub-samples over the cell's square. Read only with the
    // heat switch on (its intensity and the bridging test: CrossingGapM).
    float cover = 1.0f;
    // (Params::heat, physics step 8) The walls whose footprint crosses the
    // cell's square (read only with the heat switch on).
    std::vector<WallPiece> walls;
};

// ---- Fuel cover and continuity (Params::heat; HEAT-FIELD-DESIGN.md 2.2) ----
// Under kCoverMin of a cell's ground burnable (the 8-neighbour percolation
// threshold, 0.407, Stauffer and Aharony 1994, rounded to the consult's
// "none under 30%") a front does not carry: the cell is bare. From
// kCoverFull up the fuel is continuous. Between, a front crosses into the
// cell only if its flames reach over the mean gap between the patches,
// kPatchLengthM (1 / sqrt(c) - 1) (l_p 1.5 m, the design's judgement): a
// wind-leaned head crosses, a flank's short upright flame fails (Fable: none
// under 30% cover, wind dependent from 30 to 60%, full above).
constexpr float kCoverMin = 0.3f, kCoverFull = 0.6f, kPatchLengthM = 1.5f;
// The mean bare gap between fuel patches at a cover (m; 0 at full cover).
inline float BridgeGapM(float cover)
{
    const float c = std::clamp(cover, 0.01f, 1.0f);
    return kPatchLengthM * (1.0f / std::sqrt(c) - 1.0f);
}
// The gap a diagonal offer crosses when both cells beside it are bare (the
// corner leak): a one-cell bare line along the diagonal is cellM / sqrt(2)
// wide on average (a square's area over its diagonal).
constexpr float kCornerGapShare = 0.70710678f;
// The gap (m) a front must bridge from one cell into a neighbour of cover
// cover (diagonal: a corner offer; sideFuel: a cell beside the corner holds
// burnable fuel): 0 when continuous, kNoCrossingM when it cannot cross.
constexpr float kNoCrossingM = 1e9f;
inline float CrossingGapM(float cover, bool diagonal, bool sideFuel, float cellM)
{
    if (cover < kCoverMin)
        return kNoCrossingM;
    float gap = cover < kCoverFull ? BridgeGapM(cover) : 0.0f;
    if (diagonal && !sideFuel)
        gap = std::max(gap, kCornerGapShare * cellM);
    return gap;
}

// The Rothermel no-wind, no-slope solution of a fuel model at a moisture,
// plus the coefficients for its wind and slope factors.
struct SurfaceFire
{
    bool burns = false;
    float r0Ftmin = 0.0f; // rate of spread with no wind and no slope (ft/min)
    float irBtu = 0.0f;   // reaction intensity (Btu/ft2/min)
    float sigma = 0.0f;   // characteristic surface-to-volume ratio (1/ft)
    float beta = 0.0f;    // packing ratio
    float betaOp = 0.0f;  // optimum packing ratio
    float windC = 0.0f, windB = 0.0f, windE = 0.0f;
    float slopeK = 0.0f; // phi_s = slopeK * tan^2(slope)
    float residenceSec = 0.0f;
    // (Params::heat, physics step 6) The heat budget's terms per unit area
    // of the front's plane: xi IR, the propagating flux the fuel delivers
    // with no wind and no slope (kW/m2), and the preheat zone's loss Lp
    // (PreheatLossKwM2). The weighted dead moisture and the dead extinction
    // moisture it was solved with (the dormant edge's test).
    float xiIrKwM2 = 0.0f;
    float lossKwM2 = 0.0f;
    float mDead = 0.0f;
    float mxDead = 0.0f;
};

SurfaceFire SolveSurface(int fm, const Moisture& m);

// ---- The front can fail (Params::heat, physics step 6; HEAT-FIELD-DESIGN.md 2.1) ----
// Rothermel's balance with an explicit loss per direction theta (from the
// head) of a ray leaving the fire:
//   rho_b eps Qig R(theta) = xi IR Phi(theta) - Lp
//   Phi(theta) = max((1 + phiE)(1 - e) / (1 - e cos theta), Phi_b)
// so R(theta) = r0 max(0, Phi(theta) - Lp / (xi IR)), with r0 the no-wind,
// no-slope rate: the ellipse's ray speed with a backing floor, less the loss
// as a speed. No offer at all where it is 0.
// Lp is the preheat zone's cooling, q_cool d_p / delta: radiation and
// convection off a bed top at about 150 C (1.3 + 1.2 kW/m2) over a preheat
// depth d_p of 0.3 m, per unit of the bed's depth delta (at most q_cool: a
// bed shallower than d_p loses over its own depth). Fuel model 1 (delta
// 0.30 m): 2.46 kW/m2, 12 to 15 kW/m of intensity, the consult's marginal
// band (10 to 20 kW/m; Quintiere 2006). The design's judgement.
constexpr float kPreheatCoolKwM2 = 2.5f;
constexpr float kPreheatDepthM = 0.3f;
float PreheatLossKwM2(float bedDepthM);
// Phi_b, the FBP System's backing wind function f(BW) = exp(-0.05039 U), U
// the 10 m wind in km/h (Forestry Canada Fire Danger Group 1992, ST-X-3):
// real backing runs near the no-wind rate times this (0.45 at 16 km/h), not
// the ellipse's (1 - e) / (1 + e) of the head (1.6% at a length to breadth of 4).
float BackingWindFactor(float wind10Mps);
// (step 16, the p16 consult, M) A backing fire in continuous cured grass runs
// at nearly its no-wind rate whatever the wind (Cheney, Gould and Catchpole
// 1993; Cheney and Sullivan 2008): it does not die back in a strong wind at
// 6% (it did: Phi_b 0.10 at 12.5 m/s against a loss share of about 0.2).
// The backing Phi is held at kBackFloorShare (0.6 of Rothermel's no-wind
// rate r0) in any wind; the loss is taken off as before, so a damp edge
// still fails by its moisture (Lp / (xi IR) over 0.6), never by the wind.
constexpr float kBackFloorShare = 0.6f;
float BackingFloorShare(float wind10Mps);
// The loss and the backing floor of a cell's fuel as ray speeds (m/s, at
// equilibrium, as its head rate): the backing floor r0 Phi_b and the loss
// r0 Lp / (xi IR). On() false (both 0): the plain ellipse, exactly the old
// arithmetic (the switch off).
struct LossCut
{
    float backMps = 0.0f;
    float lossMps = 0.0f;
    bool On() const { return backMps > 0.0f || lossMps > 0.0f; }
};
// The loss's share of the no-wind flux, Lp / (xi IR) (1 or more: no spread
// without wind or slope; a large number when the fuel delivers nothing).
float LossShare(const SurfaceFire& s);
// A gauge or a time this large means never (no ray reaches).
constexpr float kNeverSec = 1e9f;
// The ray speed (m/s) of an ellipse of head rate `rate` along (hx, hz),
// eccentricity ecc, toward the unit direction (dx, dz), with the backing
// floor and the loss (<= 0: the fire cannot travel that way).
float RaySpeed(float rate, float hx, float hz, float ecc, float dx, float dz, const LossCut& cut);
// The persistence limit (Cheney, Gould and Catchpole 1998; MOISTURE-DESIGN.md
// 1): up to this dead moisture a front edge whose fuel no longer carries
// stays dormant instead of going out. Grass (models 1 and 3) 0.20, 0.24 in a
// 10 m wind over 10 km/h (FuelMoisture.hpp GrassPersistenceLimit), and at
// least its extinction moisture + 0.05; litter, brush and slash their
// extinction moisture + 0.08 (kLitterPersistenceMargin).
float PersistenceLimit(int fm, float mxDead, float wind10Mps);
// (declared again from FuelMoisture.hpp, defined in FuelMoisture.cpp)
float GrassPersistenceLimit(float wind10Ms);
// How long a dormant edge waits at most (s): grass 3 h, litter and brush
// 12 h, slash 24 h (MOISTURE-DESIGN.md step S5). Grass itself does not
// smoulder; this is the thatch, dung and stems along the edge.
float DormantLimitSec(int fm);
// A dormant edge (it offers nothing for this long) re-runs from a new piece
// of front through its centre at the moment it offers again, its fire's age
// carried on, so its old anchor's rays never re-time the front into the
// past (the fire would jump at a cell a step); a shorter lull keeps its anchor.
constexpr float kDormantWakeSec = 10.0f;
// (p6b) A dormant edge that has burnt out tries its neighbours again only
// once in this long, each cell at its own phase within it (DormantRetryDue),
// not every step (one still burning keeps every step: its flames may heat a
// gap's far side, step 8): it wakes, or goes out past DormantLimitSec, at
// most this much later. Any front cell offers again to a neighbour its last
// offer found no ray reaching (Cell::refusedDirs) only on its retry steps. (p6's
// edges retried every 0.25 s step: 10 million refused offers by 07:00 and
// the grid's time per lapse frame up from 2.5 to 3.3 ms to 3.7 to 7.9 ms.)
constexpr float kDormantRetrySec = 1.0f;
// True on the step (its count `step`, of stepSec) that a dormant edge's cell
// (i, j) retries: one step in every round(retrySec / stepSec), at a phase
// hashed from the cell (retrySec 0: every step, as p6).
bool DormantRetryDue(std::int32_t i, std::int32_t j, long long step, float stepSec, float retrySec = kDormantRetrySec);
// A cell that has never been dormant (Cell::dormantSince, Cell::wakeT).
constexpr float kNotDormant = -1.0f;

// The head fire of a surface fire in a midflame wind (ft/min) on a slope (as
// a tan) with an angle between the upslope and the wind; the result.
struct HeadFire
{
    float rateMps = 0.0f;           // head rate of spread (m/s)
    float dirX = 1.0f, dirZ = 0.0f; // head direction (unit, world)
    float lengthToBreadth = 1.0f;
    float eccentricity = 0.0f;
    float intensityKwM = 0.0f; // Byram fireline intensity at the head
    float flameM = 0.0f;       // Byram flame length at the head
};

// windX/windZ: midflame wind (m/s, world). slopeX/slopeZ: the ground's
// gradient (rise per run, world). waf: the wind adjustment factor that made
// the midflame wind from the 10 m wind (the length to breadth reads the 10 m wind).
// grass: a grass fuel model (its length to breadth; its rate at most kGrassMaxRateMps).
HeadFire SolveHead(const SurfaceFire& s, float windX, float windZ, float slopeX, float slopeZ, float waf = 1.0f,
                   bool grass = false);
// Rate in a direction (unit) from the elliptical shape.
float RateToward(const HeadFire& h, float dirX, float dirZ);
// Byram intensity (kW/m) and flame length (m) of a front moving at rate (m/s).
float IntensityAt(const SurfaceFire& s, float rateMps);
float FlameLengthM(float intensityKwM);
// The fire ellipse's length-to-breadth ratio for a 10 m open wind (m/s), U
// in km/h: forest and shrub fuels the Canadian FBP System's (Forestry Canada
// Fire Danger Group 1992, ST-X-3, eq. 79, fitted to Alexander's 1985 data),
// LB = 1 + 8.729 (1 - exp(-0.030 U))^2.155 (4.99 at 40 km/h); grass the FBP
// grass form (eq. 80, as corrected by Wotton, Alexander and Taylor 2009),
// LB = 1.1 U^0.464 (6.06 at 40 km/h), at most kGrassMaxLB (the data end).
// A young fire's grows from 1 with its build-up (FBP eq. 81, Wotton et al.
// 2009): LB(t) = (LB - 1) BuildUp(t) + 1 (FireGrid::Step).
constexpr float kGrassMaxLB = 8.0f;
float LengthToBreadth(float wind10Mps, bool grass = false);
// A grass head never runs faster than this (m/s): the fastest grass fires
// measured ran 4.7 to 6.3 m/s (the fire science consult, 2026-11-16).
constexpr float kGrassMaxRateMps = 6.5f;
// Van Wagner (1977): the surface intensity (kW/m) that starts torching.
float TorchingIntensityKwM(float canopyBaseM, float foliarMoisture);
// Van Wagner (1977): the critical rate of an active crown fire, 3 / CBD
// m/min (the least mass flow of canopy fuel into the front that keeps the
// crown fire going, 0.05 kg/m2/s), in m/s, for a canopy bulk density in
// kg/m3 (0.12: 25 m/min, 0.42 m/s). A crown fire whose own spread rate is
// below it is passive: single trees torch, no crown run (Params::crown).
float CrownCriticalMps(float canopyBulkKgM3);
// (crown round 3, Params::crown) An active crown fire's spread rate (m/s):
// Cruz, Alexander and Wakimoto (2005), CROS_A = 11.02 U10^0.90 CBD^0.19
// exp(-0.17 EFFM) m/min, the open 10 m wind U10 in km/h, the canopy bulk
// density in kg/m3 and the fine dead fuel moisture EFFM in percent (here the
// 1 h fuel's). Fitted to 57 experimental and wildfire crown fires; Rothermel's
// 1991 3.34 x fuel model 10 runs about a third of it at a worst day's wind
// (Cruz and Alexander 2010). 12.5 m/s, 0.12 kg/m3, 3.5%: about 2 m/s.
float CruzActiveCrownMps(float wind10Mps, float canopyBulkKgM3, float m1h);
// (Params::crown) A juniper's crown base (m), open or in a stand: a class A
// flammable evergreen with foliage to the ground that flares once the
// surface flames at its foot pass about 0.5 m (the fire science consult,
// crown round: CBH about 0.5 m, I0 about 60 kW/m).
constexpr float kJuniperBaseM = 0.5f;
// (Params::crown) A tree's crown base as a share of its height at most (the
// consult: pine stands 4 to 6 m at 10 to 15 m tall; the flat 4 m of a closed
// canopy stood a 5 m juniper's crown 80% up its trunk).
constexpr float kStandBaseShare = 0.4f;
// (Params::crown) The crown base the world gives a tree whose base was
// baseM: a juniper's own, else no more than kStandBaseShare of its height
// (treeHeightM 0: baseM as it was).
float CrownBaseM(float baseM, float treeHeightM, bool juniper);

// ---- The flames' shape, for the drawing (all from the fire model) ----
// A flame's tilt from the vertical (radians) in a wind of windMps at
// midflame for a flame flameM long: the wind's push against the flame's
// buoyancy, tan(tilt) = kFlameTiltK U / sqrt(g L) (the tilt follows the
// square root of the flame Froude number U^2 / (g L), Weise and Biging 1996),
// at most kFlameTiltMax.
constexpr float kFlameTiltK = 1.4f;
constexpr float kFlameTiltMax = 1.31f; // 75 degrees
float FlameTiltRad(float windMps, float flameM);
// A torching tree (Van Wagner's crown ignition from below): its crown flames
// for kTorchSec, starting kTorchDelaySec after the surface front reaches it,
// building over kTorchRiseSec and dying down over the last kTorchFallSec.
// Its flame stands on the crown (its foot kTorchFootShare of the tree's
// height up) and reaches, in still air, kTorchRatio times the tree's height:
// Albini's (1979) steady flame of one 12 m pine is 11.4 m standing on the
// crown's middle, a tip at about 1.5 tree heights (the fire science consult,
// 2026-11-16, from BehavePlus's spot.cpp). Trees torching together flame
// higher, as N^0.4 of their number (Albini's steady flame height), at most
// kTorchRatioMax (a stand: 2 to 2.5 tree heights): TorchRatio.
constexpr float kTorchRatio = 1.5f;
constexpr float kTorchRatioMax = 2.5f;
constexpr float kTorchFootShare = 0.25f;
float TorchRatio(int treesTorching);
// The olive, the one broadleaf that can partly torch (sclerophyll, oily
// leaves): only from kOliveTorchKwM, about kOliveTorchShare of the trees, a
// shorter and briefer flame (kOliveTorchRatio, over kOliveTorchSec instead
// of kTorchSec). The consult's judgement.
constexpr float kOliveTorchKwM = 1000.0f;
constexpr float kOliveTorchShare = 0.5f;
constexpr float kOliveTorchRatio = 1.2f;
constexpr float kOliveTorchSec = 15.0f;
constexpr float kTorchDelaySec = 2.0f;
constexpr float kTorchSec = 30.0f;
constexpr float kTorchRiseSec = 5.0f;
constexpr float kTorchFallSec = 12.0f;
// How hard (0..1) a tree torches t seconds after the surface front reached it.
float TorchEnvelope(float t);
// The same over a torch of torchSec seconds (its rise and fall as above, its
// full flame held longer or shorter between them).
float TorchEnvelopeOver(float t, float torchSec);
// (Params::stand) A crown in a closed conifer stand (a sheltered cell under a
// mostly conifer canopy) flames for kStandTorchSec instead of kTorchSec: the
// stand's canopy fuel (about 1 to 1.5 kg/m2 of foliage and fine twigs, Cruz
// et al. 2003, against the 0.5 to 1 of an open-grown crown) and the crowns
// burning into each other keep its flaming zone deeper (a crown fire's flame
// depth is its spread rate times about 40 to 60 s of crown residence: Taylor
// et al. 2004 and Butler et al. 2004, the International Crown Fire Modelling
// Experiment). A closed stand's conifer whose neighbour's crown is alight
// (one cell, its crowns touching) torches with it whatever its own surface
// fire (crown to crown contact: the passive crown fire's group torching,
// Van Wagner 1977), its crown base low enough or not.
constexpr float kStandTorchSec = 50.0f;
// A forest block whose shape has no height torches as trees this tall (m).
constexpr float kTorchDefaultTreeM = 12.0f;

// ---- Build-up from a point (Forestry Canada Fire Danger Group 1992) ----
// The FBP System's acceleration for open fuels is 0.115 per minute (63% of
// the equilibrium rate after 8.7 min). McAlpine and Wakimoto (1991) measured
// faster build-up in small fires. This uses 0.33 per minute (63% after 3
// min), chosen to match the Cheney and Gould (1995) grass head-width law
// under a realistically swinging wind at 5 to 10 minutes (the fire science
// consult, 2026-11-16); FBP's 0.115 is a forest-litter value, about half as
// fast at 5 minutes in grass. Params::buildUpPerMin (0: none, every fire at
// its equilibrium rate at once).
constexpr float kBuildUpPerMin = 0.33f;
// A line ignition this long or longer starts at its equilibrium rate (Cheney
// and Gould 1995: heads over about 100 m wide run at the full rate).
constexpr float kMatureLineM = 100.0f;
// A mature fire's age (s): its build-up is complete.
constexpr float kMatureAgeSec = 1.0e5f;
// (Params::crown) A shorter line (or an area that many metres across)
// starts part grown, at the share LineStartShare of its equilibrium rate, not
// young: up to kLineLawM wide by Cheney and Gould's (1995) head-width law,
// R / R_wide = exp(-(0.859 + 2.036 U2) / W), with its exponent at the
// consult's worst-day 11 m/s 10 m wind (U2 about 8.5 m/s: kLineWidthK, 69%
// at 50 m, 10% at 8 m), then straight up to the full rate at kMatureLineM
// (the build's rule, Cheney et al. 1993: heads over 100 m run at the full
// rate). The fire science consult (2026-11-16): "A 50 m line should start
// at about 70%". Without the switch a line under kMatureLineM starts young.
constexpr float kLineWidthK = 18.0f, kLineLawM = 50.0f;
// The share (0..1) of the equilibrium rate a line widthM long starts at.
float LineStartShare(float widthM);
// The fire's starting age (s) that gives that share at perMin's build-up
// (kMatureAgeSec from kMatureLineM; 0 with no build-up below it).
float LineStartAge(float widthM, float perMin);
// The share (0..1) of the equilibrium rate a fire ageSec old runs at.
float BuildUp(float ageSec, float perMin);
// The distance a fire runs over elapsedSec from the age age0Sec, in seconds
// at its equilibrium rate (the integral of BuildUp).
float BuildUpRun(float age0Sec, float elapsedSec, float perMin);

// ---- Spotting from torching trees ----
// Albini's (1979, INT-56) maximum spot distance (m) from a single torching
// tree treeM tall in a 10 m wind of wind10Mps over flat, open ground (the
// downwind cover half the tree's height, as BehavePlus takes an open stand):
// the steady flame's height and duration from the tree's diameter, the
// firebrand's lofted height from them, and its drift down a logarithmic wind
// profile (BehavePlus's Spot module).
float AlbiniTorchSpotMaxM(float treeM, float wind10Mps);
// One ember's landing distance (m): a lognormal draw (Sardoy et al. 2008,
// Combustion and Flame 154: firebrand landing distances are close to
// lognormal) with its median kSpotMedianShare of the cap and log spread
// kSpotLogSigma, from two uniform numbers in (0, 1]; never past the cap.
// (sigma 0.8: one throw in ten past 2.8 medians, one in a hundred past 6.4;
// the consult's judgement, between 0.55 and FlamMap's exponential draw with
// its mean at 0.2 of the cap)
constexpr float kSpotMedianShare = 0.1f;
constexpr float kSpotLogSigma = 0.8f;
float SpotDistanceM(float capM, float u1, float u2);
// Embers each torching tree throws over its torch (each lights a spot fire
// with the fine fuel's ignition chance, about 0.95 at 4%): about 0.5 spot
// fires a tree in open grass in a strong wind. A judgement inside what the
// literature allows (the realism audit: 0.3 to 1), not a published figure;
// tunable.
constexpr float kSpotEmbersPerTree = 0.55f;
// No spotting below this 10 m wind (m/s).
constexpr float kSpotMinWindMps = 3.0f;
// (Params::heat, route; the route consult, squad-1122\route\consult.txt,
// judgement J unless tagged) A torching tree's brands as the field's: an 8 to
// 12 m pine's brands that land still glowing over its torch, kTorchBrandsLow
// in a kTorchBrandWindLowMps wind to kTorchBrandsHigh by kTorchBrandWindHighMps
// (Manzello 2007 and 2009 tree burns, scaled), times (L / kTorchBrandRefM)^2
// of its full crown flame L (a brief olive torch about a sixth of a pine's),
// held to kTorchBrandScaleMin..Max; landing lognormal with its median
// kTorchBrandMedianLowM to kTorchBrandMedianHighM and sigma_ln 0.7 to 0.8
// over the same winds (Albini 1979 loft and drift), never past Albini's cap;
// each lighting the cured grass it lands in with GlowingBrandChance times the
// cell's cover (the receptive fuel).
constexpr float kTorchBrandsLow = 3.0f, kTorchBrandsHigh = 10.0f;
constexpr float kTorchBrandWindLowMps = 5.0f, kTorchBrandWindHighMps = 12.5f;
constexpr float kTorchBrandRefM = 15.0f, kTorchBrandScaleMin = 0.1f, kTorchBrandScaleMax = 1.5f;
constexpr float kTorchBrandMedianLowM = 12.0f, kTorchBrandMedianHighM = 30.0f;
constexpr float kTorchBrandSigmaLow = 0.7f, kTorchBrandSigmaHigh = 0.8f;
// (step 16, the p16 consult, M/J) Group torching: a tree's brands come from
// its own crown's foliage, twigs and bark, so their count is its own crown
// flame's (the trees torching round it do not make more of them); the merged
// flame lofts them higher and farther (Albini 1979: the N^0.4 group factor is
// the flame's, and so the lofting's): the landing median times
// N^kTorchGroupLoftExp (0.2 to 0.4), N at most kTorchGroupLoftMaxN. (Was:
// the count by the merged flame, about N^0.8; the row test crossed in 9 of
// 20 typical runs against the consult's 35 to 40%, band 25 to 50%.)
constexpr float kTorchGroupLoftExp = 0.2f;
constexpr int kTorchGroupLoftMaxN = 8;
// The brands a torch throws (over the torch), their landing median (m) and
// log spread, in the 10 m wind, its crown flame at full (m).
float TorchBrandCount(float wind10Mps, float crownFlameM);
float TorchBrandMedianM(float wind10Mps);
float TorchBrandSigma(float wind10Mps);

// ---- The ember ignition chance (pig, after Schroeder 1969) ----
// The world's (buildings, wrecks, blasts, object embers; the two fire days'
// kDayPigTypical and kDayPigWorst are calibrated on it): none at 20% dead
// fine fuel moisture, all but certain at 3%.
inline float EmberIgnitionChance(float m1h)
{
    return std::pow(std::clamp((0.20f - m1h) / 0.17f, 0.0f, 1.0f), 1.5f);
}
// (Params::heat, route) A glowing brand (a torching tree's, a burning
// building's; not flaming debris, which takes EmberIgnitionChance) landing in
// full cured cover: kGlowBrandPMax x clamp((kGlowBrandDryM - m1h) /
// kGlowBrandSpanM, 0, 1)^1.5, none from 12% (FARSITE's default 5% spot
// ignition, Finney 1998; Ellis 2015; tag M): 0.053 at 7.5%, 0.14 at 3.5%.
// Schroeder's curve is a flaming brand's on a receptive bed.
constexpr float kGlowBrandPMax = 0.15f, kGlowBrandDryM = 0.12f, kGlowBrandSpanM = 0.09f;
inline float GlowingBrandChance(float m1h)
{
    return kGlowBrandPMax * std::pow(std::clamp((kGlowBrandDryM - m1h) / kGlowBrandSpanM, 0.0f, 1.0f), 1.5f);
}
// The grid's own (torch embers and road embers) until the heat physics:
// none at 30%, so it lights more than the world's at the same moisture (0.84
// against 0.75 at 6%). The physics plan's Bug C (MOISTURE-DESIGN.md).
inline float GridEmberChanceLegacy(float m1h)
{
    return std::pow(std::clamp((0.30f - m1h) / 0.27f, 0.0f, 1.0f), 1.5f);
}
// The grid's ember chance: with Params::heat on, the one formula the world
// uses (Bug C unified); off, the legacy grid formula (fs_probe unchanged).
inline float GridEmberChance(float m1h, bool heat)
{
    return heat ? EmberIgnitionChance(m1h) : GridEmberChanceLegacy(m1h);
}

// ---- The front: Huygens on the model's own ellipse (the audit's C3) ----
// Where a fire spreads from: a point, or a segment centred at (cx, cz) along
// (ux, uz), halfM to each side; the time it stood on the front and the
// fire's age then (its build-up).
struct Anchor
{
    float cx = 0.0f, cz = 0.0f;
    float ux = 1.0f, uz = 0.0f;
    float halfM = 0.0f;
    float t = 0.0f;
    float age = 0.0f;
    std::uint32_t id = 0;
    // A seed (an ignition, a spot fire): the cells near it draw its own field
    // (kSeedExactM). An area's radius (m): its edge burning at t.
    bool seed = false;
    // (its padding made a field: an anchor copied whole from a local carried
    // the stack's bytes into the cells and offers the save writes, so a
    // loaded grid's image drifted from the unbroken one's: crown round)
    std::uint8_t pad[3] = {};
    float radiusM = 0.0f;
    // The straight front it is a piece of (along u, off its centre: an
    // ignition line's whole length carried on), so a piece made from it keeps
    // the line's span however far the front has run.
    float spanLo = 0.0f, spanHi = 0.0f;
};

// The rear-focus ellipse's travel time (equilibrium seconds) to the
// displacement (px, pz) from where the fire stood: (|p| - e p.h) / (R (1 - e)),
// rate R (m/s) at the head along (hx, hz), eccentricity e. (Params::heat,
// physics step 6) With a cut that is On(): |p| / RaySpeed toward p
// (kNeverSec where that is 0 or less).
float Gauge(float px, float pz, float rate, float hx, float hz, float ecc, const LossCut* cut = nullptr);
// The same from a segment (a point when halfM is 0) centred at the origin
// along (ux, uz) (unit): its nearest point in travel time (the closed form of
// the minimum along it) and that time; (qx, qz) is the point. (With a cut:
// the least of the ellipse's closed-form point, the foot of the
// perpendicular and the point between them.)
float SegmentGauge(float wx, float wz, float ux, float uz, float halfM, float rate, float hx, float hz, float ecc,
                   float* qx = nullptr, float* qz = nullptr, const LossCut* cut = nullptr);
// From an anchor (its centre at the origin): its segment's, less an area's
// radius toward the point.
float AnchorGauge(const Anchor& a, float wx, float wz, float rate, float hx, float hz, float ecc, float* qx = nullptr,
                  float* qz = nullptr, const LossCut* cut = nullptr);
// (Params::heat, physics step 6) The front's normal (nx, nz) and normal
// speed (m/s, returned; 0 where no ray reaches) at the displacement (px, pz)
// from a point source: 1 / |grad g| of the gauge g = |p| / V(theta), so on
// the ellipse's part (p^ - e h) / (R (1 - e)) as before, and on the backing
// floor's circle radial.
float GaugeNormal(float px, float pz, float rate, float hx, float hz, float ecc, const LossCut& cut, float& nx,
                  float& nz);
// A cell draws its seed's own field within this of the seed (FrontAgeAt);
// elsewhere the arrival field between its and its neighbours' centres, and
// its own source's where that is narrower than kNarrowSourceM to each side (a
// narrow head the field between centres 8 m apart would blunt).
constexpr float kSeedExactM = 16.0f, kNarrowSourceM = 4.0f;
// The normal speed (m/s at equilibrium) of a front facing (nx, nz) (unit):
// the ellipse's support function, R at the head, b / t square to it, the
// backing rate at the back. (With a cut that is On(): the support of the ray
// speeds RaySpeed, the ellipse's with the backing floor and less the loss,
// found numerically; 0 when no ray goes that way.)
float FrontSpeed(float rate, float hx, float hz, float ecc, float nx, float nz, const LossCut* cut = nullptr);
// The eccentricity of an ellipse of this length to breadth.
inline float EccentricityOf(float lb)
{
    return lb > 1.0f ? std::sqrt(lb * lb - 1.0f) / lb : 0.0f;
}
// The time (s) a fire aged age0Sec takes to run runSec (equilibrium seconds):
// BuildUpRun's inverse.
float BuildUpTime(float age0Sec, float runSec, float perMin);
// Anchors: an anchor counts for a cell within kAnchorMaxM of it; past that a
// new one kAnchorSlideM behind the cell takes over, kAnchorSlideHalfM to each
// side square to the front (wide enough that a wind turned by up to about 20
// degrees still finds the front's head on it). A giver whose anchor does not
// count offers from its own piece of front, kLocalHalfM to each side.
constexpr float kAnchorMaxM = 40.0f, kAnchorSlideM = 20.0f, kAnchorSlideHalfM = 12.0f, kLocalHalfM = 4.0f;
// A new anchor is a piece of the front where it is made (FrontPiece): the
// old anchor carried on where the front is straight, else square to the
// front and only as wide as its curvature lets the piece stay within
// kAnchorBulgeM of the true front (a young fire's narrow head: a point).
constexpr float kAnchorBulgeM = 0.3f;
// When a front reaches a cell's square (equilibrium s from the source): the
// sooner of its corners from the whole source and of its edges from the
// source's point (qx, qz) (off the source's centre) nearest its centre
// (cx, cz), half wide; (ex, ez) the point of entry off the centre.
float SquareEntryGauge(const Anchor& src, float cx, float cz, float qx, float qz, float half, float rate, float hx,
                       float hz, float ecc, float& ex, float& ez, const LossCut* cut = nullptr);
// A cell catches this much before the front reaches its square at most, so
// the edge noise's points near its edge never pop in (the noise's reach over
// the front's speed there).
constexpr float kEntryNoiseMaxSec = 4.0f;
// The front's radius of curvature (m) at the displacement (px, pz) from a
// point source in an ellipse (h, e): the scaled ellipse through it.
float FrontRadiusM(float px, float pz, float hx, float hz, float ecc);

// The piece of front through (px, pz) (world) at time t (the fire aged age)
// made from the anchor old whose nearest point to it is (qx, qz) off old's
// centre: old carried on over its span when that point is inside it, else
// square to the normal (nx, nz), its width from the front's curvature in the
// ellipse (h, e); at most maxHalf to each side.
Anchor FrontPiece(const Anchor& old, float qx, float qz, float px, float pz, float nx, float nz, float hx, float hz,
                  float ecc, float t, float age, float maxHalf);
// The drawn front's edge noise (FrontAgeAt): each point read up to this far
// off (m), over features about kEdgeNoiseCellM across.
constexpr float kEdgeNoiseM = 1.6f, kEdgeNoiseCellM = 7.0f;
// The edge noise's offset (m) at a world point: smooth, deterministic.
void EdgeWarp(float x, float z, float& wx, float& wz);
// The wind's wander (the fire science consult's Q2: a real wind swings 10 to
// 15 degrees, standard deviation, over minutes; a frozen wind makes needle
// heads and ruler-straight flanks): the turn (radians) at time t, three slow
// swings of periods kWanderPeriodsSec with phases from seed, sigmaDeg their
// combined standard deviation.
constexpr float kWindWanderDeg = 12.0f;
constexpr float kWanderPeriodsSec[3] = {97.0f, 223.0f, 541.0f};
float WindWanderRad(double t, std::uint32_t seed, float sigmaDeg);
// Per-cell fuel noise (patchy load and continuity): a cell's rates times this
// factor, a smooth field over kFuelNoiseCells cells and a cell's own share,
// log standard deviation about 0.12 at scale 1 (Params::fuelNoise; 0 none).
constexpr float kFuelNoiseCells = 3.0f;
float FuelNoiseFactor(std::int32_t i, std::int32_t j, std::uint32_t seed, float scale);
// Roads (the fire science consult's ninth answer): an ember crossing's
// expected far-side ignitions per metre of front burning out against a bare
// gap of gapEffM along the wind, flames reaching reachM across, a front of
// intensityKwM, a 10 m wind of wind10Mps and the fine fuel's ignition chance
// pIgnite: 0.01 (I / 2000) (U10 / 11)^1.5 exp(-(g_eff - reach) / 3) p, none
// under kRoadEmberMinWindMps. A cell draws once: 1 - exp(-kRoadFrontM n).
constexpr float kRoadEmberK = 0.01f, kRoadEmberDecayM = 3.0f, kRoadEmberMinWindMps = 5.0f, kRoadFrontM = 8.0f;
float RoadEmberRate(float intensityKwM, float wind10Mps, float gapEffM, float reachM, float pIgnite);
// A gap is crossed by flame contact when its width along the wind is within
// the flame's reach: L sin(tilt) + 0.4 L.
inline float FlameReachM(float flameM, float tiltRad)
{
    return flameM * std::sin(tiltRad) + 0.4f * flameM;
}
// The gap along the wind: the bare width over the cosine between the wind
// and the road's normal, at most 1 / 0.3 times it.
inline float GapAlongWindM(float gapM, float cosWindNormal)
{
    return gapM / std::max(std::fabs(cosWindNormal), 0.3f);
}

// ---- Gaps crossed by heat (Params::heat, physics step 8; HEAT-FIELD-DESIGN.md 5 S6) ----
// With the heat switch on, a road's bare surface or a wall between a burning
// cell and the fuel beyond is no step. The far edge's fine fuel takes the
// near side's flame's heat on a thin-fuel ledger (HeatLedger.hpp
// FineFuelLaw: its 1 h load, its moisture now, the midflame wind) and lights
// when that reaches its ignition energy with a pilot (flame contact, or a
// flame within kGapPilotM); it then spreads from a new young line along the
// far edge. Else the gap is crossed only by embers (GapEmberPer100).
//
// The near side's flame facing the gap: its length now (Byram, from the
// front's normal speed toward the gap at its build-up now, its cover and its
// fuel's moisture now), standing at the near edge from when the front
// reaches it for the fuel's residence time (its length falling as I^0.46 of
// the fuel still burning), leaning by FlameTiltRad with the wind's share
// across the gap.
struct GapFlame
{
    float flameM = 0.0f;
    float tiltRad = 0.0f;
    float lean = 0.0f;      // the wind's share toward the far side (its cosine; negative: away)
    float leanAlong = 0.0f; // and along the gap's edge (signed)
    float depthM = 0.5f;    // the flaming strip's depth (R t_r)
    float widthM = 8.0f;    // its length along the edge
    float emissiveKwM2 = 60.0f;
};
struct GapFlux
{
    float qRad = 0.0f, qContact = 0.0f;
    bool pilot = false;
};
// Flame contact under the leaning flame's body (Frankman et al. 2013's 80 to
// 130 kW/m2, as HeatField), at the end of its reach (the forward bursts:
// intermittent), the receiving grass's height (m) and a pilot's reach (m).
constexpr float kGapContactKwM2 = 90.0f, kGapTipContactKwM2 = 30.0f, kGapRecvYM = 0.25f, kGapPilotM = 1.5f;
// The flux on a receiver distM (horizontal) ahead of the flame's leading edge
// and recvYM above the ground, square across the gap.
//   - No wall, ground fuel: contact within the flame's reach toward it, L sin(tilt)
//     lean + 0.4 L (FlameReachM's, leaned only by the wind's share across):
//     kGapContactKwM2 under the leaning body, falling to kGapTipContactKwM2
//     at the reach's end; radiation from the flame as a panel
//     (HeatSourceRadiation: an upright sheet L cos(tilt) high moved half its
//     lean downwind).
//   - A wall wallAtM ahead of the leading edge (< 0: none), wallTopM high:
//     nothing below its top (no flux, no contact). Above it, contact only if
//     the flame clears it (its axis reaches past the wall, its tip above the
//     top) and the receiver stands in the leaning flame (HeatField's
//     contact: full to its middle, none at its tip); the flame's part above
//     the top radiates.
GapFlux GapFluxAt(const GapFlame& f, float distM, float recvYM, float wallAtM = -1.0f, float wallTopM = 0.0f);

// Embers across a gap (the design's table, the consult's judgement; per 100
// m of head meeting the gap square on, as the consult's ninth answer): the
// chance of at least one spot fire beyond a 6 to 8 m bare gap with receptive
// fuel under 8% moisture is 5% at 1 MW/m, 25% at 5 MW/m, 60% at 10 MW/m
// (linear between and from 0; 90% from 20 MW/m: GapEmberTableP). It is
// halved for each kGapEmberHalvingM of the far fuel's moisture over
// kGapEmberDryM, tripled with trees within kGapTreesUpwindM upwind, none
// unless the wind blows onto the gap within 60 degrees of square
// (kGapEmberHeadCos: no embers across from a flank or a backing front), and
// scaled for the gap along the wind against kGapEmberRefM by exp(-(g -
// 7) / kRoadEmberDecayM), at most kGapEmberWidthMax (the consult: 15% at 8
// m, 35 to 45% at 5.5 m). A wall counts as kGapEmberRefM (embers only).
constexpr float kGapEmberRefM = 7.0f, kGapEmberDryM = 0.08f, kGapEmberHalvingM = 0.04f;
constexpr float kGapTreesUpwindM = 20.0f, kGapEmberHeadCos = 0.5f, kGapEmberWidthMax = 3.0f, kGapEmberMaxP = 0.95f;
float GapEmberTableP(float intensityKwM);
float GapEmberPer100(float intensityKwM, float m1h, bool treesUpwind, float gapAlongWindM, float cosHead);
// One cell's draw for its frontM metres of front against the gap.
inline float GapEmberCellChance(float per100, float frontM)
{
    return 1.0f - std::pow(1.0f - std::clamp(per100, 0.0f, kGapEmberMaxP), std::max(frontM, 0.0f) / 100.0f);
}
// How a gap was crossed (FireGrid::TakeGapEvents): the far edge's ledger
// lit by flame contact (most of its heat from contact) or by radiation (with
// a pilot), or a brand landed beyond it; and (Face, no crossing) a giver's
// one ember draw as its flames reached the near edge (its chance per 100 m,
// the wind's cosine onto the gap, whether a brand crossed).
enum class GapHow : std::uint8_t
{
    Contact,
    Radiation,
    Ember,
    Face,
};
struct GapEvent
{
    double t = 0.0; // sim s
    float x = 0.0f, z = 0.0f;
    GapHow how = GapHow::Contact;
    bool wall = false;     // across a wall (else a road's bare surface)
    float delaySec = 0.0f; // since the near side's flames reached the near edge
    float gapM = 0.0f;     // the gap across (m)
    float intensityKwM = 0.0f;
    float qPeakKwM2 = 0.0f;              // the far edge's peak flux (a ledger's)
    float per100 = 0.0f, cosHead = 0.0f; // (Face) its draw
    bool thrown = false;                 // (Face) a brand crossed
};

// (Params::heat, physics step 14) A holdover's event (FireGrid::TakeHoldoverEvents):
// it relit a neighbour (where it lay, the cell it lit, its fuel, how long it
// had smouldered, the fine fuel's moisture and the wind then), or rain put it
// out.
struct HoldoverEvent
{
    double t = 0.0; // sim s
    bool relight = true;
    float x = 0.0f, z = 0.0f;   // the holdover's cell centre
    float nx = 0.0f, nz = 0.0f; // the cell it relit (its centre)
    HoldoverFuel fuel = HoldoverFuel::None;
    float ageSec = 0.0f, m1h = 0.0f, windMs = 0.0f, chance = 0.0f, rainMm = 0.0f;
};
// A holdover as the drawing and the smoke read it.
struct HoldoverView
{
    float x = 0.0f, z = 0.0f;
    HoldoverFuel fuel = HoldoverFuel::None;
    float leftSec = 0.0f;      // until it is out (a quenched one: its fade)
    float ageSec = 0.0f;       // since its cell's flames went out
    float kw = 0.0f;           // its heat release
    float intensityKwM = 0.0f; // its cell's fire (its smoke's scale)
    std::uint8_t model = 0;
    bool quenched = false; // rain put it out: it fades over kHoldoverFadeSec
};

// (the dance fix) Cell::drawnArrival before any front was offered to it.
constexpr float kNoDrawnArrival = 1e30f;

enum class CellState : std::uint8_t
{
    Unknown, // not looked at yet
    Unburnt,
    Burning, // flaming (drawn, hurts)
    Burnt,   // flaming over; may still be on the spreading front
};

struct Cell
{
    // The planar front the views draw across the cell: igniteTime is when it
    // passes the cell's near edge (the edge square to it), so a point u of the
    // way across is reached u crossSec later (the cell catches a little
    // before, when the front first enters its square: entryTime).
    float igniteTime = 0.0f;
    float entryTime = 0.0f;
    float centreTime = 0.0f; // when the front reaches its centre
    // The fire's age when it reached this cell (s): its build-up (0 for an
    // ignition or a spot fire, kMatureAgeSec for a long line).
    float fireAge0 = 0.0f;
    float flameSec = 0.0f; // how long it flames, from igniteTime
    // (Params::stand) when its crown's torch starts (s from igniteTime) when
    // a neighbour's crown or the open fire at the stand's edge lit it (the
    // sooner of that and the front reaching its tree); -1: the front
    // reaching its tree (TorchAgeAt)
    float torchFromSec = -1.0f;
    float intensityKwM = 0.0f;
    float flameM = 0.0f;
    float heightM = 0.0f;       // ground height at its centre
    float gx = 0.0f, gz = 0.0f; // ground gradient (rise per run)
    // Cached head fire of this cell's fuel for the current wind (recomputed when the wind moves).
    float hRate = 0.0f, hDirX = 1.0f, hDirZ = 0.0f, hEcc = 0.0f, hCrown = 0.0f;
    float hLB = 1.0f; // its equilibrium length to breadth (a young fire's grows to it)
    // (Params::crown) its active crown fire's head direction (Rothermel 1991's
    // fuel model 10 at a 0.4 wind adjustment: the crown's own wind and slope)
    float hCrownDirX = 1.0f, hCrownDirZ = 0.0f;
    // (Params::heat, physics step 6) its fuel's backing floor and loss as
    // ray speeds (LossCut), with the head above; 0 with the switch off.
    float hBack = 0.0f, hLoss = 0.0f;
    // (Params::heat, physics step 6) On the front: since when it has offered
    // nothing while unburnt fuel under the persistence limit waits beside it
    // (a dormant edge; kNotDormant: offering), and when it last woke from a
    // dormancy of kDormantWakeSec or more (it offers from its own piece of
    // front at that time; kNotDormant: from its anchor as before).
    float dormantSince = kNotDormant;
    float wakeT = kNotDormant;
    // (Params::heat, p6b) the neighbours (bit d of the 8 directions) its
    // last offer to found no ray reaching: tried again only on its retry
    // steps (DormantRetryDue), as a dormant edge's are
    std::uint8_t refusedDirs = 0;
    // (the dance fix) The head its views draw the front with (FillFront): its
    // head as it caught. The head above follows the wind while it burns (the
    // spread from it); a drawn front that followed it ran back.
    float drawRate = 0.0f, drawDirX = 1.0f, drawDirZ = 0.0f, drawLB = 1.0f;
    std::uint32_t windStamp = 0;
    float canopyBaseM = 4.0f;
    float canopyBulk = 0.12f; // Fuel::canopyBulkKgM3 (Van Wagner's critical crown rate)
    float fuelK = 1.0f;       // FuelNoiseFactor: its rates' factor
    // The front's direction across the cell (unit, world: its normal at the
    // centre; 0 for a point ignition or a spot fire, which lights its cell
    // from a point) and the time it takes to cross it (s).
    float frontX = 0.0f, frontZ = 0.0f;
    float crossSec = 0.0f;
    float rateMps = 0.0f; // the front's normal speed through it (m/s), when it caught
    // Where its fire came from (FrontAgeAt draws from it; its neighbours
    // spread from it while it counts for them).
    Anchor anchor;
    // An ignition line's cell has a second, backing phase once its head
    // phase is over: the front backing from the line (its normal, crossing,
    // near-edge time and window from it, and its fire).
    bool hasBack = false;
    float backX = 0.0f, backZ = 0.0f, backCross = 0.0f, backIgnite = 0.0f, backFlameSec = 0.0f;
    float backRate = 0.0f, backIntensityKwM = 0.0f, backFlameM = 0.0f;
    // The nearest road (Fuel::road*): a point on its centre line (world), its
    // direction, the bare surface's half width (0: none).
    float roadX = 0.0f, roadZ = 0.0f, roadDX = 0.0f, roadDZ = 1.0f, roadHalfM = 0.0f;
    std::uint8_t roadSides = 0;  // its 4 sides (+x, -x, +z, -z) that border a bare road cell
    std::uint8_t bareSides = 0;  // and those that border other bare ground
    std::uint8_t builtSides = 0; // (buildings builder) and those that border a building's bare cell
    bool built = false;          // (buildings builder) Fuel::built
    bool gapDrawn = false;       // it has drawn its embers across a road
    // (the dance fix) Its centre's arrival as its neighbours' views draw it
    // (FillFront): offered, the sooner of each step's predicted arrival and
    // the last one run on by the step (the predictions move both ways as
    // offers come and go and the wind turns, and a front drawn through them
    // ran back); caught, the sooner of that and its centre's time, from
    // drawnCaughtT (sim s) on run on with the clock toward its centre's time.
    float drawnArrival = kNoDrawnArrival;
    float drawnCaughtT = 0.0f;
    float treeH = 0.0f, treeOX = 0.0f, treeOZ = 0.0f; // Fuel::treeHeightM, treeOffX, treeOffZ
    float shrubH = 0.0f;                              // Fuel::shrubHeightM
    std::int32_t offer = -1;                          // its slot in this step's offers, scratch
    float cover = 1.0f;                               // (Params::heat) Fuel::cover
    std::uint8_t walls = 0;                           // (Params::heat) its Fuel::walls (FireGrid::_walls)
    std::uint8_t model = 0;
    // (dynamic moisture) its moisture class (GroundMoistureClass: aspect,
    // slope, shade, topography), set when it is classed with Params::heat on
    // (else the open flat class); read only once FireGrid::SetMoistureClasses
    // has given the grid one moisture per class.
    std::uint8_t mclass = 0;
    bool canopy = false;
    bool sheltered = false;
    bool conifer = false;       // Fuel::conifer
    bool canopyConifer = false; // Fuel::canopyConifer
    bool olive = false;         // Fuel::olive
    bool torching = false;
    // (Params::crown) An active crown fire reached it (a burning crown's offer
    // won, its normal speed at or over CrownCriticalMps): its tree torches
    // whatever its surface fire, and it passes the crown fire on while its
    // crown (or, with no tree, the canopy over it) burns (FireGrid::CrownGives).
    bool crownRun = false;
    bool front = false; // (never set: the front list is FireGrid::_front; read offFront)
    // (physics step 14) it has left the front list (closed): its holdover may
    // relight, and a burning cell without it is a front cell (HotMaskBuild)
    bool offFront = false;
    bool offered = false; // on this step's offer list
    CellState state = CellState::Unknown;
};

struct Params
{
    float cellM = 8.0f;
    float stepSec = 0.25f;
    int maxStepsPerTick = 2;    // the most steps one Tick runs (a long frame drops time)
    int maxFront = 20000;       // front cells at most; cells that would join past it wait
    int maxFrontPerStep = 8000; // front cells processed per step (round robin past it, with the missed time)
    Moisture moisture;
    bool spotting = true;
    // (The struct is saved and compared as bytes: the gaps after its bools are
    // named, so that they hold zeros on every compiler.)
    std::uint8_t gapSpotting[3] = {};
    float buildUpPerMin = kBuildUpPerMin; // 0: every fire at its equilibrium rate at once
    // (Params::heat, p6b) how often a dormant edge retries (kDormantRetrySec;
    // 0: every step, p6's; a timing test aid: fireSpreadSet ["dormretry", s])
    float dormantRetrySec = kDormantRetrySec;
    float fuelNoise = 1.0f; // FuelNoiseFactor's scale (0: every cell its fuel model's own)
    std::uint32_t seed = 0x5eed1234u;
    // The wind's wander (WindWanderRad: deg standard deviation, 0 none; its
    // seed): each step turns the wind Tick is given by the wander at that
    // step's own sim time, so the spread never depends on the frame rate.
    float windWanderDeg = 0.0f;
    std::uint32_t windWanderSeed = 0x77a2d1c5u;
    // The physics plan's master switch (RESOLVE-PLAN section 4: the heat
    // budget, the heat field, dynamic moisture; each later step reads it).
    // Off, the fire runs exactly as before. In the grid: the ember chance
    // (GridEmberChance, Bug C), the moisture classes (step 5), the fuel cover
    // and bridging test (step 7), and the loss term, backing floor and
    // dormant edge (step 6: LossCut). Script: fireSpreadSet ["heat", true];
    // env POSEIDON_XP_FIRESPREAD_HEAT. The game turns it on by default
    // (FireWorld reads the env with default 1; "0" off); a bare grid, as the
    // unit tests build it, stays off unless set.
    bool heat = false;
    // (physics step 14) with heat on, burnt cells' heavy fuel holds over and
    // can relight the fine fuel beside it (FireHoldover.hpp). A test aid
    // (before and after takes): fireSpreadSet ["holdover", false].
    bool holdovers = true;
    std::uint8_t gapHoldovers[2] = {};
    // (TEST AID, p14 game takes) the holdovers' relight hazard times this
    // (1: the consult's; fireSpreadSet ["holdrate", k])
    float holdoverRelightK = 1.0f;
    // (crown round, 2026-12-08) The crown fire and line maturity switch. On:
    //  - a burning conifer crown passes an active crown fire on to the
    //    closed conifer canopy round it (Van Wagner 1977's active and
    //    conditional crown fire: Cell::crownRun, CrownCriticalMps), from a
    //    cell with no tree of its own too where the canopy over it is mostly
    //    conifer (Fuel::canopyConifer), each crown passing it on for its
    //    own torch (kTorchDelaySec + kTorchSec), along the crown's own head;
    //  - a line or an area shorter than kMatureLineM starts part grown
    //    (LineStartShare) instead of young;
    //  - (the world's fuel) a juniper's crown starts near the ground and no
    //    crown base stands above a share of its tree's height.
    // Off, the fire runs exactly as before. Script: fireSpreadSet ["crown",
    // true]; env POSEIDON_XP_FIRESPREAD_CROWN. The game turns it on by
    // default (FireWorld reads the env with default 1; "0" off); a bare grid,
    // as the unit tests build it, stays off unless set (as heat).
    bool crown = false;
    // (crown round 2, 2026-12-08) The closed stand switch. On (with crown
    // or without): a closed conifer stand's crowns flame kStandTorchSec and
    // a crown there torches by contact with a burning neighbour (kStandTorchSec
    // above); the world draws a stand's crowns that torch together merged
    // into one wall (FireSpreadWorld.cpp TorchColumnOf's merge). Off, as
    // before. Script: fireSpreadSet ["stand", true]; env
    // POSEIDON_XP_FIRESPREAD_STAND (the game's default 1). A bare grid stays
    // off unless set.
    bool stand = false;
    std::uint8_t gapStand[2] = {};
};

// A flaming cell as the drawing and gameplay code see it (on the display
// clock: FireGrid::DisplayTime).
struct BurningView
{
    float x = 0.0f, z = 0.0f, y = 0.0f; // cell centre (world m), y its ground
    float strength = 0.0f;              // 0..1 envelope over its flaming time
    float flameM = 0.0f;                // flame length now (m)
    float flameMaxM = 0.0f;             // its flame length at full strength (m)
    float intensityKwM = 0.0f;
    float age = 0.0f;      // display seconds since it caught, when its flames start across it (< 0: not yet)
    float life = 0.0f;     // display seconds the cell shows flames in all (its window ends at age = life)
    float crossSec = 0.0f; // seconds the front takes to cross the cell (0: all of it at once)
    float frontX = 0.0f, frontZ = 0.0f; // the front's direction across it (unit; 0 with crossSec 0)
    float rateMps = 0.0f;               // the front's rate of spread through it (m/s)
    float residenceSec = 0.0f;          // the fuel's flame residence time (s): each point flames this long
    // Its tree (treeH 0: none standing in it) and shrub, as Fuel gave them.
    float treeH = 0.0f, treeOX = 0.0f, treeOZ = 0.0f;
    float shrubH = 0.0f;
    float torchM = 0.0f;    // the torching crown's flame length now (m; 0 when not torching)
    float torchMaxM = 0.0f; // and at its peak
    float torchAge = 0.0f;  // seconds since the surface front reached the tree
    float torchSec = 0.0f;  // its torch's length (FireGrid::TorchSecOf; 0 when not torching)
    std::uint8_t model = 0;
    bool torching = false;
    bool crownRun = false; // an active crown fire reached it (Cell::crownRun): part of a crown wall
    bool sheltered = false;
    // The exact front (FrontAgeAt; exact false: the planar front above): the
    // cell's anchor (its centre off the cell's centre, its direction and half
    // length, 0 a point), the cell's ellipse (head rate at equilibrium and
    // direction as it caught, eccentricity now), the build-up's share behind
    // its centre (gGrown: when the front passed it) and ahead of it
    // (gGrownAhead: now; 0 the same as behind), and the anchor's run
    // (equilibrium seconds) to where the front stands now. (The dance fix:
    // a point's age never goes back.)
    bool exact = false;
    float ancX = 0.0f, ancZ = 0.0f, ancUX = 1.0f, ancUZ = 0.0f, ancHalf = 0.0f, ancRadius = 0.0f;
    // Elsewhere the arrival field between the cell's and its 8 neighbours'
    // centres (grid: nbAge the seconds since the front reached each, row by
    // row from the south-west, the cell's own in the middle; a neighbour
    // caught or offered its drawn arrival (Cell::drawnArrival), bare ground
    // the cell's own), so neighbouring cells draw one continuous front; else
    // the planar front through the centre (planar: ageC since it passed the
    // centre, square to frontX/Z at rateMps).
    bool grid = false;
    float nbAge[9] = {};
    bool planar = false;
    float ageC = 0.0f;
    float gRate = 0.0f, gDirX = 1.0f, gDirZ = 0.0f, gEcc = 0.0f, gGrown = 1.0f, gRun = 0.0f;
    float gGrownAhead = 0.0f;
    // The nearest road's bare surface (roadHalf 0: none): a point on its
    // centre line off the cell's centre, its direction, the half width, the
    // side of it the cell's centre is on (+1 or -1), and the cell's sides
    // that border a bare road cell (bits +x, -x, +z, -z: its ground runs on
    // up to the bare edge there).
    float roadX = 0.0f, roadZ = 0.0f, roadDX = 0.0f, roadDZ = 1.0f, roadHalf = 0.0f, roadSide = 1.0f;
    std::uint8_t roadSides = 0;
    std::uint8_t bareSides = 0; // its sides that border other bare ground (rock, water, a building)
    // (Params::heat, physics step 8) the walls across its square (Fuel::walls,
    // up to 2 after joining the pieces in line), each from (wallAX, wallAZ)
    // to (wallBX, wallBZ) off its centre: a point beyond one (seen from the
    // centre) never burns from this cell (BareAt)
    std::uint8_t walls = 0;
    float wallAX[2] = {}, wallAZ[2] = {}, wallBX[2] = {}, wallBZ[2] = {};
    // (buildings builder) its sides that border a building's bare cell (bits
    // as roadSides): its ground runs on into that cell's square, the quarter
    // of it on this side (BuiltRunOn), up to the building's apron.
    std::uint8_t builtSides = 0;
    bool backing = false; // an ignition line's cell in its backing phase
};

// (crown round 4) A BurningView as a crown round 2 save wrote it (before
// crownRun: 4 bytes shorter), widened to the current one (crownRun false).
constexpr std::size_t kBurningViewBytesR2 = sizeof(BurningView) - 4;
void BurningViewFromR2(const unsigned char* old, BurningView& v);
// (buildings builder) A point (ox, oz) metres off a cell's centre, outside
// its own square on a side that borders a building's bare cell (builtSides),
// is the cell's to draw only in the quarter of that square on its side (the
// square split by its diagonals, so each part of it is drawn by one
// neighbour); inside its own square every point is. False also beyond a side
// that borders no built cell, and in the corners.
inline bool BuiltRunOn(std::uint8_t builtSides, float ox, float oz, float cellM)
{
    const float half = 0.5f * cellM;
    const bool outX = ox > half || ox<-half, outZ = oz> half || oz < -half;
    if (!outX && !outZ)
        return true;
    if (outX && outZ)
        return false;
    if (outX)
    {
        const std::uint8_t bit = ox > half ? 1u : 2u;
        return (builtSides & bit) != 0 && std::fabs(oz) <= cellM - std::fabs(ox);
    }
    const std::uint8_t bit = oz > half ? 4u : 8u;
    return (builtSides & bit) != 0 && std::fabs(ox) <= cellM - std::fabs(oz);
}

// A point (ox, oz) metres off the cell's centre lies on its road's bare
// surface or beyond it (it never burns from this cell).
bool BareAt(const BurningView& v, float ox, float oz);
// Seconds since the front reached the point (ox, oz) metres off a cell's
// centre (negative: not yet; -1e9 on or beyond its road's bare surface), from
// its anchor through the cell's own ellipse with the edge noise (EdgeWarp),
// so a burn's edge is the true front's, ragged by metres, in no cell square;
// a view without the anchor (exact false) reads its planar front. speedMps:
// the front's normal speed there now (m/s).
float FrontAgeAt(const BurningView& v, float ox, float oz, float cellM, float* speedMps = nullptr);
// The same without the road's bare surface (the field a cell's tongues read
// off a lattice: CellSurfaceTongues).
float FrontAgeField(const BurningView& v, float ox, float oz, float cellM);
// How far (m) the point (ox, oz) off the cell's centre lies behind the
// drawn front (UpdateBurnMap's char ramp): ageSec x speedMps as FrontAgeAt
// gives them, but on a seed's own field (exact) no more than the distance to
// the nearest edge of its burnt area: the seed's ellipse grown to now
// (gRun) round the seed's segment or disc, through the same edge noise, its
// support taken over kFrontDepthDirs directions. Near an ignition line a
// point the head passed seconds ago has the head's speed but lies a metre or
// two from the backing front: ageSec x speedMps put it tens of metres in and
// charred it black up to the backing flames (follow-up 13, shot 06). The
// burnt area's support along each direction is the view's own
// (FrontDepthSupportOf, once per view: the burn map reads tens of texels a
// view).
constexpr int kFrontDepthDirs = 16;
struct FrontDepthSupport
{
    bool on = false; // an exact view (a seed's own field)
    float s[kFrontDepthDirs] = {};
};
FrontDepthSupport FrontDepthSupportOf(const BurningView& v);
float FrontDepthAt(const BurningView& v, const FrontDepthSupport& sup, float ox, float oz, float ageSec,
                   float speedMps);
float FrontDepthAt(const BurningView& v, float ox, float oz, float ageSec, float speedMps);
// A view aged to newAge seconds (its planar and its exact front together: a
// burnt-out cell's record drawn on).
void AgeView(BurningView& v, float newAge);

// How hard (0..1) the point (ox, oz) metres off a burning cell's centre
// flames now: it lights when the front reaches it (FrontAgeAt), grows over up
// to 3 s and dies down over the last 40% of its own share of the cell's
// window. The whole cell's parts together span the cell's window, so the
// flames move with the front instead of lighting a cell at once.
float PartStrength(const BurningView& v, float ox, float oz, float cellM);

// The surface flame at the point (ox, oz) off a burning cell's centre, from
// the fire model: the front reaches the point at its own moment, the fuel
// there then flames for the fuel's residence time (Anderson 1969), so the
// flaming strip is R t_r deep, the head's tallest flames at its leading edge.
// heat (0..1) is how hard it burns (its share of the fuel still burning,
// the flame forming over kAttachSec); length (0..1) is the flame's length as a
// share of the cell's Byram length: the fuel's burning rate falls as it burns
// out (taken as linear over the residence time), and L follows I^0.46.
struct PartFlame
{
    float heat = 0.0f;
    float length = 0.0f;
};
constexpr float kAttachSec = 0.6f;
PartFlame SurfacePart(const BurningView& v, float ox, float oz, float cellM);

struct Stats
{
    int burning = 0; // flaming cells
    int front = 0;   // spreading front cells
    int burnt = 0;
    int known = 0;
    int tiles = 0;
    int ignitions = 0;
    // Trees that have torched since the fire started (Clear): a RUNNING
    // TOTAL, never decremented (StatsLine torching=). Not how many burn now.
    int torching = 0;
    // (crown round) Crowns torching AT THIS MOMENT (their crown flame alight
    // now: TorchShape > 0, counted each step; StatsLine torchnow=) and the
    // most at once since Clear (torchpeak=).
    int torchingNow = 0;
    int torchingPeak = 0;
    // (Params::crown) Cells an active crown fire reached (Cell::crownRun,
    // with or without a tree) and the trees it torched (running totals;
    // StatsLine crownrun=cells/trees).
    int crownRuns = 0;
    int crownTorches = 0;
    // (Params::stand) Crowns a burning neighbour's crown torched in a closed
    // stand (a running total; StatsLine standtorch=).
    int standTorches = 0;
    // (Params::stand) A closed stand's edge crowns torched by the open
    // fire running into it (a running total; StatsLine edgetorch=).
    int edgeTorches = 0;
    int spots = 0;
    int embers = 0;        // embers thrown (each lands as a spot fire or not)
    float spotMaxM = 0.0f; // the farthest spot fire from its tree (m)
    // Roads: cells that met a bare gap and drew for embers, those whose embers
    // crossed (a spot fire waits beyond), and the spot fires lit there.
    int roadDraws = 0, roadEmbers = 0, roadSpots = 0;
    // The front: anchors slid forward, offers from a giver's own piece of
    // front (its anchor did not count), and rays walked.
    int slides = 0, localOffers = 0;
    long long rays = 0;
    int steps = 0;
    int deferred = 0;
    // Front failures (the physics plan's probes): front cells closed (left
    // the front list), those closed because no direction offered (no
    // unburnt burnable neighbour took an offer from them), and the moisture
    // crossings (Bug B: SetMoisture put a fuel model past its moisture of
    // extinction, so every front cell in it closes on its next visit) that
    // closed cells, with the cells they closed.
    int frontClosed = 0;
    int frontClosedNoOffer = 0;
    int moistureDeletes = 0;
    int moistureDeleteCells = 0;
    // (Params::heat, physics step 7) Offers refused because the giver's
    // flames did not bridge the gap into a patchy cell (CrossingGapM), and
    // those that were diagonal offers past two bare side cells (the corner leak).
    int bridgeFails = 0;
    int cornerFails = 0;
    // (Params::heat, physics step 6) Offers the loss refused (no ray from
    // the giver reaches the cell), front cells dormant now (offering nothing
    // with unburnt fuel under the persistence limit beside them), dormant
    // edges that woke (re-ran after kDormantWakeSec or more), and those that
    // went out after DormantLimitSec.
    int lossRefusals = 0;
    int dormant = 0;
    int wakes = 0;
    int dormantOut = 0;
    // (Params::heat, physics step 8) Gaps: cells whose flames faced a road's
    // bare surface or a wall, those that drew for embers across (a head onto
    // it), brands that crossed, the spot fires they lit, far edges lit by
    // their ledgers (most heat from contact, from radiation), and offers a
    // wall refused.
    int gapFaces = 0, gapDraws = 0, gapEmbers = 0, gapSpots = 0, gapContact = 0, gapRadiation = 0;
    int wallBlocks = 0;
    // (Params::heat, route) torch brands thrown and their spot fires, brands
    // a receptor took (a roof, a car, a bush: the brand hook), and the spot
    // fires queued from outside (QueueSpot: a house's brands and debris)
    int torchBrands = 0, torchSpots = 0, brandsTaken = 0, queuedSpots = 0, queuedLit = 0;
    // (Params::heat, physics step 14) Smoulder holdovers: alive now, made,
    // burnt out, put out by rain, and the neighbours they relit; their heat
    // release now (kW).
    int holdovers = 0, holdMade = 0, holdOut = 0, holdRainOut = 0, holdRelights = 0;
    float holdKw = 0.0f;
    double simTime = 0.0;
    // The burnt and burning cells' extent (their centres, world m; valid
    // once ignitions > 0).
    float extMinX = 1e9f, extMinZ = 1e9f, extMaxX = -1e9f, extMaxZ = -1e9f;
};

class FireGrid
{
  public:
    using FuelQuery = std::function<Fuel(float x, float z)>;
    using HeightQuery = std::function<float(float x, float z)>;

    FireGrid(const Params& params, FuelQuery fuel, HeightQuery height);
    ~FireGrid();
    FireGrid(const FireGrid&) = delete;
    FireGrid& operator=(const FireGrid&) = delete;

    // A point and an area start as young fires (their build-up ahead), an
    // area kMatureLineM or more across as a mature one ((Params::crown) a
    // smaller one part grown by its diameter: LineStartShare).
    bool Ignite(float x, float z);
    int IgniteArea(float x, float z, float radiusM);
    // The cells along a line; kMatureLineM or longer, a mature fire
    // ((Params::crown) a shorter one part grown: LineStartShare).
    int IgniteLine(float x0, float z0, float x1, float z1);
    // Advances by dt seconds with the 10 m wind (m/s, world x east, z north).
    void Tick(float dt, float wind10X, float wind10Z);

    // New fuel moisture: every fuel model's surface fire solved again, and
    // (Bug A) when it changed, every cached head fire goes stale, so a cell
    // that already cached one sees it on its next step even in a fixed wind.
    void SetMoisture(const Moisture& m);
    // (dynamic moisture, MOISTURE-DESIGN.md 5) One moisture per moisture
    // class instead of Params::moisture: n kMoistureClassCount (each cell
    // reads its own class, Cell::mclass) or 1 (one global class for every
    // cell). Each class whose moisture changed has its fuel models' surface
    // fires solved again, and then every cached head fire goes stale (Bug A).
    // A fuel model that burned in a class and no longer does flags the Bug B
    // probe as SetMoisture does. ClearMoistureClasses: back to Params::moisture.
    void SetMoistureClasses(const Moisture* m, int n);
    void ClearMoistureClasses();
    bool MoistureClassesOn() const { return _nCls > 0; }
    int MoistureClassesN() const { return _nCls; }
    // The moisture and the surface fires a cell burns with: its class's when
    // the classes are on, else Params::moisture's (step 6 reads these: the
    // loss term and the dormant edge between the extinction and persistence
    // moistures).
    const Moisture& MoistureOf(const Cell& c) const
    {
        return _nCls > 0 ? _clsMoist[static_cast<std::size_t>(_nCls > 1 ? c.mclass : 0)] : _p.moisture;
    }
    const SurfaceFire& SurfOf(const Cell& c, int fm) const
    {
        return _nCls > 0 ? _clsSurf[static_cast<std::size_t>((_nCls > 1 ? c.mclass : 0) * kFuelModels + fm)]
                         : _surface[fm];
    }
    const SurfaceFire& Surf(const Cell& c) const { return SurfOf(c, c.model); }
    // A class's moisture (cls 0..n-1; the classes off: Params::moisture).
    const Moisture& ClassMoisture(int cls) const
    {
        return _nCls > 0 ? _clsMoist[static_cast<std::size_t>(std::clamp(cls, 0, _nCls - 1))] : _p.moisture;
    }
    // (dynamic moisture, S7) Night stability: the share of the midflame wind
    // left (FuelMoisture.hpp NightWindFactor; 1 by day and with the switch
    // off). It scales only the wind the fuel's head fire sees (UpdateHead),
    // not the 10 m wind of the flames' tilt, the embers or the roads; a
    // change of it makes every cached head fire stale.
    void SetMidflameFactor(float k);
    float MidflameFactor() const { return _midflameK; }
    // The physics plan's master switch (Params::heat).
    void SetHeat(bool on) { _p.heat = on; }
    // (crown round) The crown fire and line maturity switch (Params::crown);
    // the cached head fires go stale (a cell with no tree may now carry a
    // crown fire). The world's fuel side (a juniper's crown base) takes it
    // for the cells classified after it (fireSpreadClear classifies anew).
    void SetCrown(bool on)
    {
        _p.crown = on;
        _windStamp++;
    }
    // (crown round 2) The closed stand switch (Params::stand): for the crowns
    // that torch from now on.
    void SetStand(bool on) { _p.stand = on; }
    void SetWander(float deg) { _p.windWanderDeg = deg > 0.0f ? deg : 0.0f; }
    // The wander's turn (rad) at sim time t (the model's own clock: a step's
    // simTime, or DisplayTime between steps for the drawing).
    float WanderRad(double t) const { return WindWanderRad(t, _p.windWanderSeed, _p.windWanderDeg); }
    void SetBuildUpPerMin(float perMin) { _p.buildUpPerMin = perMin; }
    void SetDormantRetrySec(float sec) { _p.dormantRetrySec = sec > 0.0f ? sec : 0.0f; }
    // (a test aid for stats runs at a high time acceleration) Params::maxStepsPerTick
    void SetMaxStepsPerTick(int n) { _p.maxStepsPerTick = std::clamp(n, 1, 64); }
    const Params& GetParams() const { return _p; }
    const Stats& GetStats() const { return _stats; }
    const SurfaceFire& Surface(int fm) const { return _surface[fm]; }
    // (Params::heat, physics step 8) The gap crossings since the last call
    // (appended to out; the grid's list emptied): the logs' and the probes'.
    void TakeGapEvents(std::vector<GapEvent>& out);
    // ---- (Params::heat, physics step 14) smoulder holdovers (FireHoldover.hpp) ----
    // A burnt cell whose heavy fuel holds over smoulders off the front for its
    // own time and, once the receptive fine fuel beside it dries, may relight
    // it as a young point fire (never while the cell is still on the front:
    // the dormant edge owns its neighbours then).
    void SetHoldovers(bool on) { _p.holdovers = on; }
    void SetHoldoverRelightK(float k) { _p.holdoverRelightK = k > 0.0f ? k : 0.0f; }
    // The heavy (1000 h) fuel's moisture and the fine fuel's temperature (C)
    // per moisture class (n of them, as SetMoistureClasses; 1 for every
    // cell; 0 or null: 0.13 and 30 C), and the rain now (mm/h).
    void SetHoldoverEnv(const float* m1000, const float* fuelTempC, int n, float rainMmH);
    // The relights and rain-outs since the last call (appended; the grid's list emptied).
    void TakeHoldoverEvents(std::vector<HoldoverEvent>& out);
    void CollectHoldovers(std::vector<HoldoverView>& out) const;
    // The holdover of the cell under a point: its seconds left (< 0 none).
    float HoldoverLeftAt(float x, float z) const;
    std::size_t HoldoverCount() const { return _holds.size(); }
    // The grid still steps: a front, flames, or a holdover smouldering.
    bool Ticking() const { return Active() || !_holds.empty(); }
    // (Params::heat, route) A brand landing (a torching tree's, a gap's) is
    // offered here first, with its sim time: true when a receptor under it (a
    // building, a parked vehicle, a bush) took it, so it lights no grass.
    using BrandHook = std::function<bool(float x, float z, double t)>;
    void SetBrandHook(BrandHook h) { _brandHook = std::move(h); }
    // (Params::heat, route) A spot fire from outside the grid at the first
    // step at or after t (sim s): it starts young, as a point, where the fuel
    // burns, if u (a uniform the caller drew) is under its chance there:
    // certain (a ledger lit it), a glowing brand's (GlowingBrandChance), a
    // flaming piece's (EmberIgnitionChance), each by the landing cell's
    // moisture and cover, times scale.
    enum class SpotChance : std::uint8_t
    {
        Certain,
        Glowing,
        Flaming,
    };
    void QueueSpot(float x, float z, double t, float u = 0.0f, SpotChance kind = SpotChance::Certain,
                   float scale = 1.0f);
    // (route) The cell at a point (classified from its fuel on first sight
    // when classify), nullptr off the grid's reach.
    const Cell* CellAtPoint(float x, float z, bool classify);

    void CollectBurning(std::vector<BurningView>& out) const;
    // The burnt-out cells on the burn's edge (a neighbour not caught), as
    // views (strength 0), for the char's edge.
    void CollectBurntEdges(std::vector<BurningView>& out) const;
    // The other burnt-out cells (their centres): char all over.
    void CollectBurntInterior(std::vector<std::pair<float, float>>& out) const;
    // Display seconds since the front reached the world point (x, z)
    // (FrontAgeAt from the cell holding it, or, if that is not caught, the
    // front of a burning neighbour coming into it); -1e9 when none has.
    float DrawnAgeAt(float x, float z) const;
    // The view of the cell under a point as CollectBurning gives it (a cell
    // not burning: its fuel and tree only, strength 0); false when unknown.
    bool ViewAt(float x, float z, BurningView& out, CellState* state = nullptr) const;
    CellState StateAt(float x, float z) const;
    // The cell at grid index (i, j) as the model has it (nullptr: never
    // known), for the probes and tests (the core probe's hash).
    const Cell* CellAtIndex(std::int32_t i, std::int32_t j) const { return CellAtConst(i, j); }
    // (the dance fix) Display seconds since the front reached the centre of
    // the cell under a point as the model has it (its centre's time, which
    // its burning out goes by; its neighbours' views may draw it sooner:
    // Cell::drawnArrival); -1e9 when it has not caught.
    float CentreAgeAt(float x, float z) const;
    // Flaming strength (0..1) and flame length (m) of the cell under a point.
    float StrengthAt(float x, float z, float* flameM = nullptr) const;
    void CollectBurnt(std::vector<std::pair<float, float>>& out) const;
    bool Bounds(float& minX, float& minZ, float& maxX, float& maxZ) const;
    // ((route) or a spot fire queued from outside waits: QueueSpot, heat on only)
    bool Active() const { return !_front.empty() || _stats.burning > 0 || _queuedWaiting > 0; }
    void Clear();

    float StrengthOf(const Cell& c) const;
    // Display seconds since the surface front reached a cell's tree.
    float TorchAgeOf(const Cell& c) const;
    // The clock the views run on: one step behind the simulation, moving
    // smoothly between steps (a cell that caught during the last step lights
    // at its own moment, never early, never in step-sized jumps).
    double DisplayTime() const { return _stats.simTime + static_cast<double>(_acc) - _p.stepSec; }

    // ---- (physics step 15) saving, and the multiplayer replica ----
    // Its whole state as a block (kGridSaveTag): every known cell (word
    // deltas, FireSave.hpp), the lists, the ledgers, the holdovers, the
    // pending brands and spots, the random stream and the clock. Load reads
    // a block's payload of that version; false (a version or layout it does
    // not read, or a damaged image) leaves it cleared. The callbacks (fuel,
    // height, brand hook) are the owner's and stay as they are.
    // 2: the crown fire's cell and params fields (Params::crown, ::stand;
    // a new bool can sit in a struct's padding, where the layout tag would
    // not see it, so an image of 1 is refused rather than read with the
    // switches out of an old image's padding bytes).
    // 3: (crown round 4) the same layout as 2, its cells' cached head fires
    // (hCrown, the crown rate) from the current crown model. An image of 2 is
    // read and every cached head made stale (worked out again at the next
    // step: the crown rate changed under it in rounds 3 and 4).
    static constexpr std::uint32_t kSaveVersion = 3;
    static constexpr std::uint32_t kSaveVersionStaleHeads = 2;
    static std::uint32_t SaveLayout();
    void Save(SaveWriter& w) const;
    bool Load(SaveReader& r, std::uint32_t version);
    // Its cleared count (Clear bumps it): a replica told of a new one clears.
    std::uint32_t Generation() const { return _gen; }
    // (multiplayer, the server) This sync's records: the params, the
    // moisture classes, the cells that may have changed (the front, the
    // flaming, their neighbours and the last sync's) and the holdovers, each
    // written through its channel when it changed since last sent (a cell's
    // head cache and scratch never count, its drawn arrival only by more
    // than kSyncArrivalSec), and the drops of holdovers gone. Returns the
    // records written.
    int SyncWrite(SaveWriter& w, SyncSender& tx);
    // (the client) A replica: a sync's header and records applied
    // (SyncWrite's), its clock set from the server's (eased when close), the
    // flaming list kept from the cells' states. ReplicaTick runs only the
    // clock and the burning out (no spread: the server decides every
    // catch). False: a damaged sync, or a delta against a record this side
    // never had (the caller asks for a snapshot).
    bool SyncApply(SaveReader& r, SyncReceiver& rx);
    void ReplicaTick(float dt);
    // (the server) A joining client's start: the header and every record as
    // last sent (SyncSender::Snapshot), read by SyncApply.
    int SyncSnapshot(SaveWriter& w, const SyncSender& tx) const;
    static constexpr float kSyncArrivalSec = 2.0f;
    // (step 15) A replica (a multiplayer client's grid): Tick runs ReplicaTick,
    // and no ignition, line, area or queued spot takes (the server decides).
    void SetReplica(bool on) { _replica = on; }
    bool Replica() const { return _replica; }

  private:
    static constexpr int kTile = 32;
    struct Tile
    {
        Cell cells[kTile * kTile];
    };
    struct Key
    {
        std::int32_t i, j;
    };
    // (Params::heat, physics step 14) a burnt cell's holdover: its cell, fuel,
    // when its flames went out and when it will be out (sim s), the rain on
    // it so far and the rain it takes, its heat, its cell's fire and fuel
    // model, quenched by rain (fading out), the neighbours it relit
    struct Holdover
    {
        Key key{0, 0};
        HoldoverFuel fuel = HoldoverFuel::None;
        float start = 0.0f, end = 0.0f, rainMm = 0.0f, rainKillMm = 0.0f, kw = 0.0f, intensityKwM = 0.0f;
        std::uint8_t model = 0;
        bool quenched = false;
        std::uint16_t relights = 0;
    };

    // This step's best offer to an unburnt cell: when the front enters its
    // square and reaches its centre (sim s), its normal there and normal
    // speed at equilibrium, the build-up's share and the fire's age now, and
    // where it spreads from (a slide: a new anchor slideRun equilibrium
    // seconds along the ray from src, at (slideX, slideZ), made if it wins).
    struct Offer
    {
        Key key;
        float eta = 1e30f, etaCentre = 0.0f, etaLast = 0.0f;
        float rank = 1e30f; // eta less a hair for a wider source (a near tie keeps a front straight)
        float nx = 0.0f, nz = 0.0f, vn = 0.0f;
        float grown = 1.0f, ageNow = 0.0f;
        Anchor src;
        float qx = 0.0f, qz = 0.0f;             // the source's nearest point (off its centre)
        float hx = 1.0f, hz = 0.0f, ecc = 0.0f; // the cell's ellipse then
        bool slide = false;
        // (Params::crown) an active crown fire's offer (a burning crown's, at
        // the cell's crown rate, its normal speed at or over the critical rate)
        bool crown = false;
        float slideRun = 0.0f, slideX = 0.0f, slideZ = 0.0f;
    };
    struct PendingSpot
    {
        float x = 0.0f, z = 0.0f, t = 0.0f;
        // (Params::heat, physics step 8) a brand across a gap: its event's
        // fields (when the near edge's flames came, the gap, the intensity)
        bool gap = false, wall = false;
        float edgeT = 0.0f, gapM = 0.0f, intensityKwM = 0.0f;
        bool queued = false; // (route) QueueSpot's: its uniform, chance and scale
        float u = 0.0f, scale = 1.0f;
        std::uint8_t chance = 0;
    };
    // (Params::heat, physics step 8) A gap a giver's flames face: a point on
    // its middle line nearest the giver's centre (world), the unit normal
    // toward the far side and along it, its half width (a road's bare
    // surface; a wall's half thickness), and a wall's top.
    struct GapGeom
    {
        float footX = 0.0f, footZ = 0.0f;
        float nX = 0.0f, nZ = 1.0f, uX = 1.0f, uZ = 0.0f;
        float halfM = 0.0f;
        bool wall = false;
        float topM = 0.0f;
    };
    // A far edge's ledger: its fine fuel's heat this step from every giver
    // (cap: radiation in random overlap, contact the most, the ledger taking
    // the larger of the two), its law, and the far edge's line
    // (a point on it and its direction) from the strongest giver.
    struct GapLedger
    {
        Key key{0, 0};
        LedgerLaw law;
        LedgerState st;
        float qRad = 0.0f, qCon = 0.0f, qBest = -1.0f, qPeak = 0.0f;
        bool pilot = false;
        std::uint32_t stepTouched = 0;
        std::uint64_t lastGiver = ~0ull;
        float eRad = 0.0f, eCon = 0.0f;
        float edgeX = 0.0f, edgeZ = 0.0f, uX = 1.0f, uZ = 0.0f;
        float edgeT = 0.0f, gapM = 0.0f, intensityKwM = 0.0f;
    };

    Cell* CellAt(std::int32_t i, std::int32_t j, bool create);
    void FillView(const Cell& c, std::int32_t i, std::int32_t j, BurningView& v) const;
    // The view's front only (the planar and exact fields, the road).
    void FillFront(const Cell& c, std::int32_t i, std::int32_t j, BurningView& v) const;
    const Cell* CellAtConst(std::int32_t i, std::int32_t j) const;
    void Classify(Cell& c, std::int32_t i, std::int32_t j);
    // A cell joins the fire (false: not burnable, or the front is full).
    bool Admit(Cell& c);
    // Its torching, the lists and the stats, once its fields are set.
    void Light(std::int32_t i, std::int32_t j, Cell& c);
    // A point ignition (Ignite, a spot fire, an area's cells): the cell
    // catches now from the point (px, pz), its fire aged ageSec.
    bool CatchPoint(std::int32_t i, std::int32_t j, Cell& c, float px, float pz, float ageSec, float radiusM = 0.0f);
    // A seed cell's front, window and fire from its anchor (a point or an
    // area, or the line), with the current wind.
    void SeedFields(std::int32_t i, std::int32_t j, Cell& c);
    // Its crown torches, if its tree and its fire say so.
    void DecideTorch(std::int32_t i, std::int32_t j, Cell& c);
    // A giver passes a crown fire on now: off, any torching cell (as before);
    // (Params::crown) a torching conifer or a crown run cell, while its crown
    // burns (its torch age under kTorchDelaySec + kTorchSec).
    bool CrownGives(const Cell& g, float now) const;
    // A cell catches from its best offer.
    bool CatchOffer(std::int32_t i, std::int32_t j, Cell& c, const Offer& o);
    // The giver's offers to an unburnt neighbour (Step): from its anchor
    // (when the ray counts) or from its own piece of front. (Params::heat)
    // False when the loss let no ray reach it (no offer made).
    bool OfferTo(const Cell& g, std::int32_t gi, std::int32_t gj, Cell& n, std::int32_t ni, std::int32_t nj,
                 float wind10X, float wind10Z, bool contact);
    // (crown round 4) A torching crown's own piece of front for its crown
    // offer: through its tree at the moment it flames (local: the giver's
    // LocalAnchor; an ignition's own cell uses its line or point).
    Anchor TorchPiece(const Cell& g, std::int32_t gi, std::int32_t gj, const Anchor& local, float flames);
    // OfferTo's surface fire offer (with the switch off, the crown's rate
    // rides on it as before: crown > 0).
    bool OfferSurface(const Cell& g, std::int32_t gi, std::int32_t gj, Cell& n, std::int32_t ni, std::int32_t nj,
                      bool contact, float crown = 0.0f);
    // The offer from a source to a cell (its centre at (x, z)), the time from
    // the ray (rayOk) or the cell's own ellipse alone; into the cell's slot.
    // (Params::heat) False when no ray reaches it.
    bool Consider(Cell& n, std::int32_t ni, std::int32_t nj, const Anchor& src, float gCentre, float qx, float qz,
                  bool slide, float slideRun, float slideX, float slideZ, float crownRate);
    // (Params::heat, physics step 6) A cell's loss and backing floor (none
    // with the switch off: the old arithmetic).
    LossCut CutOf(const Cell& c) const { return _p.heat ? LossCut{c.hBack, c.hLoss} : LossCut{}; }
    // The travel time (equilibrium s) along the straight ray from (x1, z1)
    // to (x0, z0) through each cell's own ellipse at the build-up share
    // grown (runNear: the part within nearM of (x0, z0)); false when it
    // meets a cell not known and burnable, or crosses a road.
    bool RayRun(float x0, float z0, float x1, float z1, float grown, float nearM, float& run, float& runNear);
    // The step between two cells' centres crosses a road's bare surface (the
    // cell whose road it is).
    const Cell* RoadBetween(const Cell& a, const Cell& b, float ax, float az, float bx, float bz) const;
    // A burning cell meets a road's bare gap: its one ember draw across it.
    void RoadEmbers(Cell& g, std::int32_t gi, std::int32_t gj, const Cell& road, float wind10X, float wind10Z);
    // Its flames' reach across a gap (m) and the gap along the wind (m).
    void GapReach(const Cell& g, const Cell& road, float wind10X, float wind10Z, float& gapEff, float& reach) const;
    // (Params::heat, physics step 7) A burnable cell for the continuity tests
    // (fuel that burns, at kCoverMin or more).
    bool Burnable(const Cell& c) const;
    // The giver's flame reach (m) toward a unit direction: its front's flame
    // that way (the normal speed of its ellipse there, its build-up and its
    // cover's share of the intensity), leaned by the midflame wind's push
    // along it: L sin(tilt) max(0, cos) + 0.4 L.
    float ReachToward(const Cell& g, float dirX, float dirZ, float wind10X, float wind10Z) const;
    // Whether the giver's fire crosses into a neighbour (d: its index in
    // Step's 8 directions): continuous fuel always; a patchy cell or a
    // corner past two bare side cells only if a flaming giver's flames reach
    // over the gap (CrossingGapM).
    bool Bridges(const Cell& g, std::int32_t gi, std::int32_t gj, const Cell& n, std::int32_t ni, std::int32_t nj,
                 int d, float wind10X, float wind10Z);
    // ---- (Params::heat, physics step 8) gaps crossed by heat ----
    // A cell's walls (Fuel::walls; nullptr none).
    const std::vector<WallPiece>* WallsOf(std::int32_t i, std::int32_t j) const;
    // The wall between two cells' centres (either cell's), or nullptr.
    const WallPiece* WallBetween(const Cell& a, std::int32_t ai, std::int32_t aj, const Cell& b, std::int32_t bi,
                                 std::int32_t bj) const;
    // The road's bare surface (a cell's road) and a wall as gaps seen from a
    // giver's centre (gx, gz).
    GapGeom RoadGap(const Cell& road, float gx, float gz) const;
    GapGeom WallGap(const WallPiece& w, float gx, float gz) const;
    // A burning giver's flames face a gap: the fine fuel at its far edge
    // (the first burnable cell across) takes their heat this step, and once its
    // front reaches the near edge it draws once for embers across. True while
    // its flames at the edge are still to come or burning (it stays on the front).
    bool GapFace(Cell& g, std::int32_t gi, std::int32_t gj, const GapGeom& gg, float wind10X, float wind10Z);
    // The giver's one ember draw across the gap (GapEmberPer100).
    void GapEmbers(Cell& g, std::int32_t gi, std::int32_t gj, const GapGeom& gg, const Cell* far, float vn, float edgeT,
                   float wind10X, float wind10Z);
    // Trees within kGapTreesUpwindM upwind of a cell (its own included).
    bool TreesUpwind(std::int32_t gi, std::int32_t gj, float wind10X, float wind10Z) const;
    // The far edges' ledgers step (those no giver heated this step cool);
    // one lit catches its cell as a young line along the far edge.
    void GapLedgers();
    // A cell catches from a line (a far edge): its anchor that line, now, young.
    bool CatchLine(std::int32_t i, std::int32_t j, Cell& c, const Anchor& line);
    // The giver's own piece of front (a point or line ignition: its anchor).
    // An inner cell (every neighbour caught or bare) whose square the drawn
    // front has crossed and whose residence is over (Step retires it).
    bool InteriorOut(const Cell& c, std::int32_t i, std::int32_t j, float now) const;
    // (Params::heat, physics step 14) a cell whose flames just went out holds
    // over (or not) by its fuel and draws; the holdovers due this step check
    // their rain and their neighbours
    void MakeHoldover(std::int32_t i, std::int32_t j, const Cell& c);
    void StepHoldovers(float wind10X, float wind10Z);
    float HoldoverM1000(const Cell& c) const;
    float HoldoverFuelTempC(const Cell& c) const;
    Anchor LocalAnchor(const Cell& g, std::int32_t gi, std::int32_t gj);
    void Torches(float wind10X, float wind10Z);
    void Pending();
    // Seconds since the surface front reached a cell's tree, on the simulation's clock.
    float TorchAgeAt(const Cell& c, double t) const;
    // How hard (0..1) a torching cell's crown flames at that torch age (an
    // olive's briefer torch on the same shape).
    float TorchShape(const Cell& c, float torchAge) const;
    // How long its crown flames (s, after kTorchDelaySec): an olive's
    // kOliveTorchSec, a closed stand's kStandTorchSec (Params::stand), else
    // kTorchSec.
    float TorchSecOf(const Cell& c) const;
    // (Params::stand) A closed conifer stand's cell: sheltered under a mostly
    // conifer canopy (no olive).
    static bool StandCell(const Cell& c) { return c.sheltered && c.canopyConifer && !c.olive; }
    // (Params::stand) A neighbour's conifer crown alight or about to be (its
    // torch not over at `now`), for crown to crown contact.
    bool NeighbourCrownBurning(std::int32_t i, std::int32_t j, double now) const;
    // (Params::stand) An open (not closed stand) neighbour burning whose head
    // runs into the cell (its head within kEdgeHeadCos of the way to the
    // cell) at an intensity of at least `kwM`: the fire coming out of the
    // open into a closed stand's edge.
    bool OpenFireRunsIn(std::int32_t i, std::int32_t j, float kwM) const;
    // Its crown flame's length (m) now: TorchRatio of the trees torching
    // round it (an olive's kOliveTorchRatio), less its foot's height, times
    // the tree's height and the envelope.
    // (step 16) groupN: the trees torching together round it, itself included.
    float TorchFlameM(const Cell& c, std::int32_t i, std::int32_t j, float* maxM = nullptr,
                      int* groupN = nullptr) const;
    void Step(float wind10X, float wind10Z);
    void UpdateHead(Cell& c, float wind10X, float wind10Z);
    float Rand();
    float CentreX(std::int32_t i) const { return (static_cast<float>(i) + 0.5f) * _p.cellM; }
    float CentreZ(std::int32_t j) const { return (static_cast<float>(j) + 0.5f) * _p.cellM; }
    std::int32_t IndexOf(float v) const;
    static std::uint64_t TileKey(std::int32_t ti, std::int32_t tj)
    {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ti)) << 32) | static_cast<std::uint32_t>(tj);
    }

    Params _p;
    FuelQuery _fuel;
    HeightQuery _height;
    SurfaceFire _surface[kFuelModels];
    // (dynamic moisture) SetMoistureClasses: _nCls classes (0 off), each its
    // moisture and its kFuelModels surface fires.
    int _nCls = 0;
    std::vector<Moisture> _clsMoist;
    std::vector<SurfaceFire> _clsSurf;
    float _midflameK = 1.0f;
    std::unordered_map<std::uint64_t, Tile*> _tiles;
    std::vector<Key> _front;           // cells that can still spread
    std::vector<Key> _flaming;         // cells flaming now
    std::vector<Offer> _offers;        // unburnt cells offered this step, their best offers
    std::vector<PendingSpot> _pending; // road embers waiting to light beyond the far edge
    BrandHook _brandHook;              // (route) the receptors' first refusal of a landing brand
    int _queuedWaiting = 0;            // (route) QueueSpot's entries still in _pending
    // (Params::heat, physics step 8) the cells' walls (by cell key), the far
    // edges' ledgers (in the order they were made; _gapIndex by cell key) and
    // the crossings not yet taken
    std::unordered_map<std::uint64_t, std::vector<WallPiece>> _walls;
    std::vector<GapLedger> _gaps;
    std::unordered_map<std::uint64_t, std::size_t> _gapIndex;
    std::vector<GapEvent> _gapEvents;
    // (Params::heat, physics step 14) the holdovers (by cell key in
    // _holdIndex), their events, and what they read
    std::vector<Holdover> _holds;
    std::unordered_map<std::uint64_t, std::size_t> _holdIndex;
    std::vector<HoldoverEvent> _holdEvents;
    std::vector<float> _holdM1000, _holdTempC;
    float _rainMmH = 0.0f;
    std::vector<Key> _seedFix; // cells lit since the last step (they take its wind)
    std::uint32_t _anchorIds = 0;
    float _windX = 0.0f, _windZ = 0.0f; // this step's 10 m wind
    std::vector<Key> _caught;
    std::vector<Key> _torches; // torching trees, until their torch is over (they throw the embers)
    std::vector<std::uint8_t> _keep;
    std::size_t _cursor = 0;
    float _acc = 0.0f;
    std::uint32_t _windStamp = 1;
    float _stampWindX = 1e9f, _stampWindZ = 1e9f;
    // (Bug B probe) SetMoisture put a fuel model that burned past its
    // moisture of extinction; the steps left until the front list has been
    // visited round once since (its closures counted as the crossing's), and
    // the cells closed in them so far.
    bool _moistureKill = false;
    int _killStepsLeft = 0;
    int _killCells = 0;
    std::uint32_t _rng;
    Stats _stats;
    bool _haveBounds = false;
    std::int32_t _minI = 0, _minJ = 0, _maxI = 0, _maxJ = 0;
    // (step 15) Clear's count, and (the server's sync) the cells looked at by
    // the last sync (their burning out is sent from there)
    std::uint32_t _gen = 0;
    std::vector<Key> _syncLast;
    bool _replica = false;
    void ApplyCell(std::int32_t i, std::int32_t j, const Cell& c);
};

} // namespace Poseidon::firespread
