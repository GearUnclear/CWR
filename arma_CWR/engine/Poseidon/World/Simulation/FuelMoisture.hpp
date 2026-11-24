#pragma once

// Fuel moisture from the world's own clock and weather (fire physics phase 0,
// MOISTURE-DESIGN.md 1 to 5). Pure, no engine state, in the style of
// Remaster/Wetness.hpp; nothing in the game calls it yet. Its inputs are what
// the engine already has: the mission date and time (Glob.clock), the
// island's latitude (World::GetLatitude) and name (Glob.header.worldname), and
// the weather (overcast, fog, rain density, wind).
//
// The model:
//   - the island's climate (a preset by world name, never by the latitude's
//     sign) gives a day's Tmax / Tmin and RHmin / RHmax for the date: the
//     summer values hold through July and August and run on a cosine to the
//     winter values in late January; a typical, worst or damp day shifts them;
//   - the Parton and Logan 1981 diurnal curve (a = 1.86 h, b = 2.2) gives the
//     air temperature through the day from the sun's own sunrise and sunset,
//     and the humidity from a dewpoint taken between the night's and the
//     afternoon's (Magnus); overcast flattens it, wet soil raises the dewpoint,
//     fog is humid air;
//   - the sun at the fuel (Kasten and Czeplak 1980, on the site's slope and
//     aspect, under its canopy) heats the fuel and dries the air at its
//     surface (the NFDRS 1978 sky table as a continuous form);
//   - Simard 1968 equilibrium moisture with explicit first-order timelags for
//     1 h (0.75 h drying, 1.5 h wetting, 0.5 h above 0.35), 10 h, 100 h and
//     1000 h fuel, one point of hysteresis on the 1 h fuel, a 0.02 floor;
//   - the night at the fuel (p6b): the grass radiates below the screen air
//     under a clear sky and takes its EMC at its own temperature and RH;
//     dew where it falls to the dewpoint (Monteith 1957), rain after its
//     interception store fills (Van Wagner 1987) with its own targets and
//     lags, and a soil bucket;
//   - night: hollows 3 C colder, ridges 2 C warmer (with the sky and the
//     wind), a closed canopy 1.5 C warmer and dewless;
//   - Schroeder 1969 ignition probability on the fuel's own temperature;
//   - live fuel (woody, herb, foliar) and grass curing by climate and month.
//
// Moisture is a fraction of dry weight throughout (0.06 = 6%).

#include <array>
#include <cstddef>
#include <cstdint>

namespace Poseidon::firespread
{

// ---- Climate ----
enum class Climate : std::uint8_t
{
    Mediterranean, // Malden (Abel), Desert Island (Intro)
    Temperate,     // Everon (Eden), Nogova (Noe)
    CoolTemperate, // Kolgujev (Cain)
    Desert,        // Sinai
    Levant,        // Lebanon80
};
enum class FireDay : std::uint8_t
{
    Typical,
    Worst, // Tmax +7 C, Tmin +5 C, RH at most 12 / 35%: no night recovery
    Damp,  // RH +20 points
};
// The climate of a world by its CfgWorlds class name (Glob.header.worldname),
// case-insensitive; an unknown world is Mediterranean.
Climate ClimateOfWorld(const char* worldName);

struct DayAir
{
    float tmaxC = 31.0f, tminC = 22.0f;
    float rhMinPct = 38.0f, rhMaxPct = 72.0f;
};
// The day's air for a 0-based day of the year (0 = 1 January; the engine's
// Glob.clock.GetTimeInYear() * 365).
DayAir ClimateDayAir(Climate c, float dayOfYear, FireDay day = FireDay::Typical);

// ---- The sun ----
// One day's sun as the unit vector toward it (x east, y up, z north):
// base + cosv cos(theta) + sinv sin(theta), theta = 2 pi hour / 24. Exact for
// the analytic sun, and for the engine's sun at the date it was built for.
struct SunDay
{
    float base[3] = {0.0f, 0.0f, 0.0f};
    float cosv[3] = {0.0f, 0.0f, 0.0f};
    float sinv[3] = {0.0f, 0.0f, 0.0f};

    void Toward(float hour, float out[3]) const;
    float ElevationDeg(float hour) const;
    float AzimuthDeg(float hour) const; // 0 north, 90 east
    float NoonHour() const;
    float DayLengthH() const; // 0 polar night .. 24 polar day
    float SunriseHour() const;
    float SunsetHour() const;
};
// A textbook sun: declination 23 deg sin(2 pi (doy + 1 - 81) / 365), noon at
// 12:00 (the moisture design's sketch, model.py).
SunDay SunDayAnalytic(float latitudeNorthDeg, float dayOfYear);
// The sun the player sees: a replica of LightSun::Recalculate (Lights.cpp)
// for the engine's latitude (World::GetLatitude(), radians, negative = north)
// and Glob.clock.GetTimeInYear().
SunDay SunDayEngine(float engineLatitudeRad, float timeInYear);

// ---- Air ----
float SaturationVapourHpa(float tempC); // Magnus: 6.112 exp(17.62 T / (243.12 + T))
float DewpointC(float tempC, float rhPct);
struct AirNow
{
    float tempC = 20.0f;
    float rhPct = 50.0f;
    float dayShape = 0.0f; // the diurnal curve's share of the day's range, 0 at sunrise .. about 1 mid-afternoon
};
// Parton and Logan air at `hour` (0..24) for the day and the sun, under
// overcast 0..1.
AirNow DiurnalAir(const DayAir& day, const SunDay& sun, float hour, float overcast);

// Simard 1968 equilibrium moisture content (fraction) at T (C) and RH (%).
float SimardEmc(float tempC, float rhPct);
// Clear-sky horizontal irradiance (W/m2) at a sun elevation under overcast
// 0..1 (Kasten and Czeplak 1980): max(0, 910 sin e - 30) (1 - 0.75 N^3.4).
float SolarIrradiance(float elevationDeg, float overcast);

// ---- Sites ----
enum class Shade : std::uint8_t
{
    Open,
    Partial,
    Closed,
};
enum class Topo : std::uint8_t
{
    Hollow, // more than 15 m below the 150 m ring's mean
    Mid,
    Ridge, // more than 15 m above it
};
struct MoistureSite
{
    float slopeDeg = 0.0f;
    float aspectDeg = 0.0f; // the way the slope faces (downhill), 0 north, 90 east
    Shade shade = Shade::Open;
    Topo topo = Topo::Mid;
};
// 17 aspect bins (flat under 5 deg, then 8 directions x slopes of about 10
// and 25 deg) x 3 shades x 3 topo positions.
constexpr int kMoistureAspectBins = 17;
constexpr int kMoistureClasses = kMoistureAspectBins * 3 * 3; // 153
int MoistureClassOf(const MoistureSite& site);
MoistureSite SiteOfMoistureClass(int cls); // the class's representative site
Topo TopoOf(float heightM, float ringMeanHeightM);

// ---- Weather and state ----
struct MoistureWeather
{
    float overcast = 0.0f; // Landscape::GetOvercast(), 0..1
    float fog = 0.0f;      // Landscape::GetFog(), 0..1 (below 0.4 haze: no effect)
    float rain = 0.0f;     // Landscape::GetRainDensity(), 0..1
    float windMs = 2.0f;   // the 10 m wind (m/s)
};
struct MoistureEnv
{
    DayAir air;
    SunDay sun;
    MoistureWeather weather;
};

struct FuelMoistureState
{
    float m1 = 0.0f, m10 = 0.0f, m100 = 0.0f, m1000 = 0.0f;
    float interceptMm = 0.0f; // water in the interception store (rain wets the fuel once it is full)
    float soilMm = 0.0f;      // the soil bucket (18 h decay); seeded from the world's wetness at load
    // Last step's conditions:
    float airTempC = 20.0f, rhPct = 50.0f, fuelTempC = 20.0f, emc = 0.1f;
    bool dew = false;
    bool init = false; // false: the next step starts every fuel at its EMC
};

// ---- The night at the fuel (p6b) ----
// Cured grass radiates to a clear night sky and runs colder than the 2 m
// screen air: the grass minimum is 4 to 6 C under the screen minimum on a
// clear calm night (up to 8), 1.5 to 3 C in a 10 m wind of 2 to 4 m/s, under
// 1 C above 6 m/s, 0 to 1 C under low overcast (Oke 1987, Boundary Layer
// Climates; Geiger, Aron and Todhunter, The Climate Near the Ground; Met
// Office grass minimum statistics). The fit (the consult, 2026-11-23):
// dT = kGrassNightDepressionC (1 - 0.85 c^2) / (1 + U10 / 2), with the
// cloud term the Bolz form for low cloud (Oke 1987) and fog as cloud at the
// ground. The fuel then sits at that temperature in the screen air's vapour
// (its own RH from the dewpoint), which is where its EMC and dew come from.
constexpr float kGrassNightDepressionC = 6.0f;
float NightFuelDepressionC(float overcast, float wind10Ms);
// How much of the night's radiative loss is on at a sun elevation (deg): net
// radiation turns negative about an hour before sunset and the depression is
// mostly there 1 to 2 h after it; it is gone 0.5 to 1 h after sunrise (Oke
// 1987; Stull 1988): 0 from 6 deg up, 1 from 10 deg below the horizon.
float NightSkyShare(float sunElevationDeg);
// Cold-air pooling and the thermal belt on a clear calm night (Hayes 1941,
// USDA Circular 591; Schroeder and Buck 1970, AH-360): hollows 3 C colder
// than open flats (2 to 6), ridges and the belt 2 C warmer (the consult:
// +3 was a little high), both at a 10 m wind of 2 m/s under a clear sky, and
// scaled with the same cloud and wind term as the depression (gone in a
// strong wind or under overcast): TopoNightShare.
constexpr float kHollowNightC = -3.0f, kRidgeNightC = 2.0f;
float TopoNightShare(float overcast, float wind10Ms);
// Dew: the fuel at or below the dewpoint gains water at up to kDewRatePerH
// (Monteith 1957, QJRMS 83:322: 0.01 to 0.04 mm/h, 0.1 to 0.3 mm a night;
// on 0.4 kg/m2 of cured grass +0.04 to 0.08 an hour), full from 1 C below
// the dewpoint, half under a partial canopy, none under a closed one; held
// off by wind (DewWindShare: full to a 10 m wind of 4 m/s, none from 6:
// Monteith 1957), up to kDewCapM (the bound water's saturation; a heavy dew
// lifts cured grass past it, Viney and Hatton 1990; Cheney and Sullivan 2008:
// over 20% overnight with dew).
constexpr float kDewRatePerH = 0.05f;
constexpr float kDewCapM = 0.35f;
float DewWindShare(float wind10Ms);

// Rain rate from the engine's density (mm/h): 12 density^1.5 (judgement; the
// engine has no rain amount).
float RainRateMmH(float density);
// Fog's humid share 0..1 from the engine's fog value.
float FogHumidShare(float fog);

// One step of dtSec at `hour` (any real; taken mod 24).
void StepFuelMoisture(FuelMoistureState& s, const MoistureSite& site, const MoistureEnv& env, float hour, float dtSec);
// Spin-up: start every fuel at its EMC `hours` before `hourNow` and integrate
// to `hourNow` with the same weather (load, skipTime catch-up). 48 h at 300 s
// steps is the default; the result is deterministic for the same inputs.
void SpinUpFuelMoisture(FuelMoistureState& s, const MoistureSite& site, const MoistureEnv& env, float hourNow,
                        float hours = 48.0f, float dtSec = 300.0f);

// ---- Live fuel ----
struct LiveFuel
{
    float woody = 0.9f;  // shrub, maquis, olive (fraction)
    float herb = 0.3f;   // live herb (0.30 where fully cured or dormant)
    float foliar = 1.1f; // conifer foliage (Van Wagner torching)
    float curing = 1.0f; // grass curing 0..1 (Scott and Burgan load transfer)
};
// Monthly table by climate (the consult's 2026-11-22 answer, August as the
// moisture design), linear between mid-months.
LiveFuel LiveFuelOf(Climate c, float dayOfYear);

// ---- What the fire reads ----
struct MoistureSample
{
    float m1h = 0.06f, m10h = 0.07f, m100h = 0.08f, m1000h = 0.10f;
    float liveHerb = 0.3f, liveWoody = 0.9f, foliar = 1.1f, curing = 1.0f;
    float fuelTempC = 30.0f, airTempC = 25.0f, rhPct = 40.0f;
    float pIgnition = 0.5f; // Schroeder, on m1h and the fuel temperature
};
MoistureSample SampleMoisture(const FuelMoistureState& s, const LiveFuel& live);

// Schroeder 1969 as coded in NFDRS: the chance a firebrand lights fine dead
// fuel at moisture m (fraction) and fuel temperature (C), 0..1. About 0.52 at
// 6% and 0.18 at 12% on sun-heated fuel at 40 C.
float IgnitionProbability(float m1h, float fuelTempC);

// Rothermel's moisture damping eta_M (m / mx; 0 at or above mx).
float MoistureDamping(float m, float mx);
// The moisture part of a grass rate of spread, eta_M / Qig, normalised to 1
// at m = 0 (the design's "rate" column is this against 15:00).
float GrassRateMoistureFactor(float m, float mx);
// Grass moisture of extinction for the spread rate: Scott and Burgan 2005's
// 0.15 (the owner's choice: grass fires lie down and creep into the night).
constexpr float kGrassExtinction = 0.15f;
// Where a grass front edge can stay dormant up to (Cheney, Gould and
// Catchpole 1998): 0.20 in light wind, 0.24 above 10 km/h at 10 m.
float GrassPersistenceLimit(float wind10Ms);
// Litter and brush: their Mx plus 0.08.
constexpr float kLitterPersistenceMargin = 0.08f;

// Night stability on the fire's wind (the consult's rule): the share of the
// afternoon wind left, 1 by day, falling from an hour before sunset to its
// least 2.5 h after it and back from 1 h to 4 h after sunrise (p1m: the
// owner's mid-morning pick-up; was over 1.5 h after sunrise); on a clear night
// clamp(0.25 + 0.06 U, 0.30, 0.85), 0.85 overcast, blended by overcast.
float NightWindFactor(const SunDay& sun, float hour, float overcast, float dayWind10Ms);

// Building timber's equilibrium (the target of its 1000 h lag): the Simard
// EMC of the day's mean air, indoors at 0.8 of its humidity (Wood Handbook
// ranges: Mediterranean 0.08 to 0.10 out, 0.07 to 0.09 in; desert 0.04 to
// 0.06; temperate 0.13 to 0.17 out, 0.09 to 0.12 in).
float TimberMoisture(const DayAir& day, bool indoor);

// ---- The field: one state per class ----
class MoistureField
{
  public:
    void Reset();
    void SpinUp(const MoistureEnv& env, float hourNow, float hours = 48.0f, float dtSec = 300.0f);
    void Step(const MoistureEnv& env, float hour, float dtSec);
    const FuelMoistureState& Class(int cls) const { return _s[static_cast<std::size_t>(cls)]; }
    FuelMoistureState& Class(int cls) { return _s[static_cast<std::size_t>(cls)]; }
    MoistureSample Sample(int cls, const LiveFuel& live) const { return SampleMoisture(Class(cls), live); }

  private:
    std::array<FuelMoistureState, kMoistureClasses> _s{};
};

} // namespace Poseidon::firespread
