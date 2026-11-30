#pragma once

// Dynamic fuel moisture for the fire (physics step 5, MOISTURE-DESIGN.md
// sections 5 and 7, steps S2 to S7), behind Params::heat. Pure: FireWorld
// samples the engine's own inputs each frame (Glob.clock, World::GetLatitude,
// Glob.header.worldname through ClimateOfWorld, the weather's overcast, fog
// and rain, its wetness, the fire's 10 m wind) and hands them to the driver,
// which keeps the FuelMoisture field and the per-class moisture the grid burns
// with (FireGrid::SetMoistureClasses).
//
//  - The field steps on a fixed 15 s lattice of the game clock, each step
//    from the inputs as they are then, so the same weather gives the same
//    moisture whatever the frame rate or the time acceleration. A first
//    update, a jump back (a load, a new date) or forward by more than 2 h
//    (skipTime) spins it up again (48 h at the date, the last hour with the
//    weather as it is).
//  - The day's air is the island's climate on the date, shifted toward the
//    worst day by a clear sky with a strong wind and toward the damp day by
//    a heavy overcast (both over an hour's running mean): the worst day comes
//    from the weather (hot, dry, clear, windy), and since the engine's wind
//    grows with its overcast, a truly dry windy day is rare under its own
//    weather. fireSpreadSet ["day", ...] pins a day for the tests.
//  - Rain wets the fuel after its interception store fills and it dries with
//    its own lags (FuelMoisture.cpp): it stops new spread; what is already
//    burning burns on (no knockdown: the owner's 2026-11-22 answer).
//  - Grass (fuel model 1) has Scott and Burgan's extinction moisture 0.15
//    (kGrassExtinction); the dormant edge between it and the persistence
//    limit (GrassPersistenceLimit) is step 6's.
//  - Live fuel, curing and foliar moisture by climate and month (S6).
//  - Night stability on the fire's midflame wind (S7, NightWindFactor).
//  - One class for the whole map (the open flat class) or the 153 aspect,
//    slope, shade and topography classes (the default).

#include <Poseidon/World/Simulation/FireSpread.hpp>
#include <Poseidon/World/Simulation/FuelMoisture.hpp>

#include <cstdint>
#include <vector>

namespace Poseidon::firespread
{
class SaveWriter;
class SaveReader;

// What the engine gives the driver at a moment.
struct MoistureInputs
{
    int year = 1985;
    float timeInYear = 0.5f;   // Glob.clock.GetTimeInYear() (1 a year)
    float timeOfDay = 0.5f;    // Glob.clock.GetTimeOfDay() (0..1)
    float latitudeRad = -0.7f; // World::GetLatitude() (radians, negative = north)
    Climate climate = Climate::Mediterranean;
    MoistureWeather weather; // overcast, fog, rain density, the fire's 10 m wind
    float wetSurface = 0.0f; // the remastered wetness's surface share (0..1): seeds the soil bucket at a spin-up
};

// The lattice and the spin-up.
constexpr double kMoistureStepSec = 15.0;
constexpr int kMoistureCatchSteps = 480; // 2 h of steps at most; past that a spin-up
constexpr float kMoistureSpinUpH = 48.0f, kMoistureSpinUpStepSec = 600.0f;
// A class's table entry follows its fuel when it has moved by more than this
// (the design's re-solve threshold), so the grid re-solves a class about once
// every half hour of game time.
constexpr float kMoistureResolveStep = 0.002f;
// The day's weather anomaly: the worst day's share is clear x windy, clear
// from an overcast of kWorstClearFull (1) to kWorstClearNone (0), windy from a
// 10 m wind of kWorstWindFrom (0) to kWorstWindFull (1) m/s; the damp day's
// from an overcast of kDampFrom (0) to kDampFull (1). Running means over
// kDayMeanTauSec. (Judgement: the engine's wind is (4, 2) m/s x overcast plus
// a walk of +/-(4 overcast + 1) m/s, so a clear sky is calm.)
constexpr float kWorstClearFull = 0.10f, kWorstClearNone = 0.40f;
constexpr float kWorstWindFrom = 6.0f, kWorstWindFull = 11.0f;
constexpr float kDampFrom = 0.50f, kDampFull = 0.90f;
constexpr float kDayMeanTauSec = 3600.0f;

// The absolute game time (s) of a clock reading (days since year 0 of 365 days).
double MoistureClockSec(int year, float timeInYear, float timeOfDay);
// The worst and damp shares (0..1) of a day under this mean weather.
float WorstDayShare(float overcast, float wind10Ms);
float DampDayShare(float overcast);
// The day's air for the climate on the day of the year under those shares
// (between the typical, worst and damp presets).
DayAir BlendDayAir(Climate c, float dayOfYear, float worst, float damp);

class MoistureDriver
{
  public:
    // Brings the field to the inputs' moment (steps, or a spin-up); true when
    // the grid's table or its midflame factor changed since the last call.
    bool Update(const MoistureInputs& in);
    // The next Update spins up (a load, another world, the switch turned on).
    void Reset() { _ready = false; }
    bool Ready() const { return _ready; }
    // -1: the day from the weather; else a FireDay (a test override).
    void SetDayOverride(int day);
    int DayOverride() const { return _dayOverride; }
    // 153 classes (true, the default) or one for the whole map.
    void SetPerClass(bool on);
    bool PerClass() const { return _perClass; }

    // The table the grid burns with (FireGrid::SetMoistureClasses).
    const Moisture* Table() const { return _table.data(); }
    int TableN() const { return _perClass ? kMoistureClasses : 1; }
    // The share of the midflame wind left at night (1 by day; 0.01 steps).
    float MidflameFactor() const { return _midflame; }

    // A class's fuel now (its fine fuel's temperature, Schroeder's chance).
    MoistureSample Sample(int cls) const;
    const FuelMoistureState& State(int cls) const { return _field.Class(cls); }
    // Building timber's equilibrium moisture today (TimberMoisture).
    float Timber(bool indoor) const { return TimberMoisture(_air, indoor); }
    const DayAir& Air() const { return _air; }
    const LiveFuel& Live() const { return _live; }
    float WorstShare() const { return _worst; }
    float DampShare() const { return _damp; }
    float Hour() const { return _hour; }
    int Spinups() const { return _spinups; }
    long long Steps() const { return _steps; }
    // (step 15) its whole state (the lattice's classes, the day's air, the
    // means, the table) saved and loaded; Load false: another version or
    // layout (left as it was not ready: the next Update spins up).
    static constexpr std::uint32_t kSaveVersion = 1;
    void Save(SaveWriter& w) const;
    bool Load(SaveReader& r, std::uint32_t version);

  private:
    MoistureEnv EnvAt(const MoistureInputs& in, std::int64_t k, float& hour, float& doy);
    void StepLattice(const MoistureInputs& in, std::int64_t k);
    void SpinUp(const MoistureInputs& in, std::int64_t k);
    bool BuildTable();

    MoistureField _field;
    bool _ready = false;
    std::int64_t _k = 0;
    int _dayOverride = -1;
    bool _perClass = true;
    bool _tableInit = false;
    float _ovcMean = 0.0f, _windMean = 0.0f;
    float _worst = 0.0f, _damp = 0.0f, _hour = 0.0f;
    DayAir _air;
    SunDay _sun;
    LiveFuel _live;
    std::int64_t _liveDay = -1;
    float _midflame = 1.0f;
    std::vector<Moisture> _table = std::vector<Moisture>(kMoistureClasses);
    int _spinups = 0;
    long long _steps = 0;
};

} // namespace Poseidon::firespread
