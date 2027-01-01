// Fuel moisture from the world's clock and weather (fire physics phase 0,
// MOISTURE-DESIGN.md): the design's diurnal table, the diurnal ordering, the
// engine's sun, rain, dew, fog, sites, season, live fuel and Schroeder.
#include <Poseidon/World/Simulation/FuelMoisture.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <set>

using namespace Poseidon::firespread;

namespace
{
constexpr float kPi = 3.14159265f;

// 15 August (0-based day 226), the moisture sketch's sun at 40 N, wind 2 m/s.
MoistureEnv SketchEnv(const DayAir& air)
{
    MoistureEnv env;
    env.air = air;
    env.sun = SunDayAnalytic(40.0f, 226.0f);
    env.weather.windMs = 2.0f;
    return env;
}

// The 1 h moisture at hours after 15:00, spun up 48 h and stepped at 60 s.
struct Run
{
    FuelMoistureState s;
    MoistureSite site;
    MoistureEnv env;
    float hour = 15.0f;

    void Start(float startHour = 15.0f)
    {
        hour = startHour;
        SpinUpFuelMoisture(s, site, env, hour, 48.0f, 60.0f);
    }
    void Advance(float hours, float dtSec = 60.0f)
    {
        const int n = static_cast<int>(std::lround(hours * 3600.0f / dtSec));
        for (int i = 0; i < n; ++i)
        {
            hour += dtSec / 3600.0f;
            StepFuelMoisture(s, site, env, hour, dtSec);
        }
    }
};

struct TableRow
{
    float at15, at18, at22, at03, at10;
};

void CheckTable(const DayAir& air, const TableRow& want)
{
    Run r;
    r.env = SketchEnv(air);
    r.Start();
    CHECK(r.s.m1 == Catch::Approx(want.at15).margin(0.01));
    r.Advance(3.0f);
    CHECK(r.s.m1 == Catch::Approx(want.at18).margin(0.01));
    r.Advance(4.0f);
    CHECK(r.s.m1 == Catch::Approx(want.at22).margin(0.01));
    r.Advance(5.0f);
    CHECK(r.s.m1 == Catch::Approx(want.at03).margin(0.01));
    r.Advance(7.0f);
    CHECK(r.s.m1 == Catch::Approx(want.at10).margin(0.01));
}

float TimeInYear(int dayOfYear0, float hour)
{
    return (static_cast<float>(dayOfYear0) + hour / 24.0f + 0.5f / 86400.0f) / 365.0f;
}
} // namespace

TEST_CASE("Simard EMC, Schroeder ignition and Rothermel damping", "[firespread][moisture]")
{
    // Simard 1968 across its three branches (T 80 F = 26.7 C).
    CHECK(SimardEmc(26.67f, 5.0f) == Catch::Approx((0.03229f + 0.281073f * 5 - 0.000578f * 5 * 80) / 100).margin(1e-4));
    CHECK(SimardEmc(26.67f, 30.0f) == Catch::Approx((2.22749f + 0.160107f * 30 - 0.014784f * 80) / 100).margin(1e-4));
    CHECK(SimardEmc(26.67f, 80.0f) ==
          Catch::Approx((21.0606f + 0.005565f * 6400 - 0.00035f * 80 * 80 - 0.483199f * 80) / 100).margin(1e-4));
    // The design's Schroeder anchors on sun-heated fuel (40 C).
    CHECK(IgnitionProbability(0.06f, 40.0f) == Catch::Approx(0.52).margin(0.01));
    CHECK(IgnitionProbability(0.12f, 40.0f) == Catch::Approx(0.18).margin(0.01));
    float last = 1.0f;
    for (float m = 0.02f; m < 0.40f; m += 0.02f)
    {
        const float p = IgnitionProbability(m, 30.0f);
        CHECK(p <= last);
        CHECK(p >= 0.0f);
        last = p;
    }
    CHECK(IgnitionProbability(0.40f, 20.0f) == Catch::Approx(0.0).margin(0.005));
    // Damping: 1 dry, 0 at and past extinction; the grass default is Scott and Burgan's.
    CHECK(MoistureDamping(0.0f, 0.15f) == Catch::Approx(1.0f));
    CHECK(MoistureDamping(0.15f, 0.15f) == 0.0f);
    CHECK(kGrassExtinction == Catch::Approx(0.15f));
    CHECK(GrassPersistenceLimit(2.0f) == Catch::Approx(0.20f));
    CHECK(GrassPersistenceLimit(4.0f) == Catch::Approx(0.24f));
}

TEST_CASE("Fuel moisture reproduces the moisture design's diurnal table", "[firespread][moisture]")
{
    SECTION("Malden typical")
    {
        // (p6b) the night at the fuel and the 84% dawn RH: 0.137 at 22:00 and
        // 0.233 at 03:00 in this 2 m/s wind (was 0.087 and 0.105, on screen air)
        CheckTable(ClimateDayAir(Climate::Mediterranean, 226.0f), {0.065f, 0.074f, 0.137f, 0.233f, 0.080f});
    }
    SECTION("Malden worst day")
    {
        CheckTable(ClimateDayAir(Climate::Mediterranean, 226.0f, FireDay::Worst),
                   {0.0225f, 0.025f, 0.034f, 0.062f, 0.020f}); // (p6b: 0.047 at 03:00 on screen air)
    }
    SECTION("Everon typical")
    {
        // (p6b) dew on the grass by 03:00 (was 0.116 and 0.17 on screen air)
        CheckTable({25.0f, 13.0f, 45.0f, 95.0f}, {0.076f, 0.082f, 0.191f, 0.31f, 0.096f});
    }
}

TEST_CASE("A Malden August day orders the grass rate 18:00 > 22:00 > 03:00 < 10:00", "[firespread][moisture]")
{
    const auto rates = [](const SunDay& sun, Topo topo)
    {
        Run r;
        r.env.air = ClimateDayAir(ClimateOfWorld("Abel"), 226.0f);
        r.env.sun = sun;
        r.env.weather.windMs = 2.0f;
        r.site.topo = topo;
        r.Start();
        float out[4];
        r.Advance(3.0f);
        out[0] = GrassRateMoistureFactor(r.s.m1, kGrassExtinction);
        r.Advance(4.0f);
        out[1] = GrassRateMoistureFactor(r.s.m1, kGrassExtinction);
        r.Advance(5.0f);
        out[2] = GrassRateMoistureFactor(r.s.m1, kGrassExtinction);
        r.Advance(7.0f);
        out[3] = GrassRateMoistureFactor(r.s.m1, kGrassExtinction);
        CHECK(out[0] > out[1]);
        CHECK(out[1] > out[2]);
        CHECK(out[2] < out[3]);
        // (p6b) at 15% extinction a Malden night fire lies down on open flats
        // and creeps on along the ridges (the thermal belt)
        if (topo == Topo::Ridge)
            CHECK(out[2] > 0.0f);
        else
            CHECK(out[2] == 0.0f);
    };
    for (Topo topo : {Topo::Mid, Topo::Ridge})
    {
        rates(SunDayAnalytic(40.0f, 226.0f), topo);
        // The sun the player sees on Malden (CfgWorlds latitude -40: 40 N).
        rates(SunDayEngine(-40.0f * kPi / 180.0f, TimeInYear(226, 12.0f)), topo);
    }
}

TEST_CASE("The engine sun replica matches LightSun::Recalculate", "[firespread][moisture]")
{
    // Values from tests/rendering/captures/sunplan.py (the engine port).
    const float lat = -40.0f * kPi / 180.0f;
    CHECK(SunDayEngine(lat, TimeInYear(226, 12.0f)).ElevationDeg(12.0f) == Catch::Approx(66.40).margin(0.1));
    CHECK(SunDayEngine(lat, TimeInYear(226, 9.0f)).ElevationDeg(9.0f) == Catch::Approx(42.86).margin(0.1));
    CHECK(SunDayEngine(lat, TimeInYear(226, 15.0f)).ElevationDeg(15.0f) == Catch::Approx(46.27).margin(0.1));
    CHECK(SunDayEngine(lat, TimeInYear(79, 9.0f)).ElevationDeg(9.0f) == Catch::Approx(28.71).margin(0.1));
    CHECK(SunDayEngine(lat, TimeInYear(0, 12.0f)).ElevationDeg(12.0f) == Catch::Approx(27.00).margin(0.1));
    CHECK(SunDayEngine(lat, TimeInYear(171, 18.0f)).ElevationDeg(18.0f) == Catch::Approx(13.64).margin(0.1));
    // Within a day built for noon the morning is still within a quarter degree.
    const SunDay aug = SunDayEngine(lat, TimeInYear(226, 12.0f));
    CHECK(aug.ElevationDeg(9.0f) == Catch::Approx(42.86).margin(0.25));
    CHECK(aug.SunriseHour() < aug.NoonHour());
    CHECK(aug.SunsetHour() > aug.NoonHour());
    CHECK(aug.DayLengthH() == Catch::Approx(13.9).margin(0.5));
    // Morning sun in the east, afternoon in the west.
    CHECK(aug.AzimuthDeg(8.0f) > 45.0f);
    CHECK(aug.AzimuthDeg(8.0f) < 135.0f);
    CHECK(aug.AzimuthDeg(16.0f) > 225.0f);
    // The textbook sun agrees with its own closed form.
    const SunDay a = SunDayAnalytic(40.0f, 226.0f);
    const float dec = 23.0f * std::sin(2.0f * kPi * (227.0f - 81.0f) / 365.0f);
    CHECK(a.ElevationDeg(12.0f) == Catch::Approx(90.0f - 40.0f + dec).margin(0.05));
    CHECK(a.NoonHour() == Catch::Approx(12.0f).margin(0.01));
}

TEST_CASE("Rain wets after interception and the grass is burnable again next morning", "[firespread][moisture]")
{
    Run r;
    r.env = SketchEnv(ClimateDayAir(Climate::Mediterranean, 226.0f));
    r.Start();
    r.Advance(0.5f); // 15:30
    const float dry = r.s.m1;
    const float m10Before = r.s.m10;
    r.env.weather.rain = 0.63f; // about 6 mm/h
    CHECK(RainRateMmH(0.63f) == Catch::Approx(6.0f).margin(0.1));
    r.Advance(2.0f / 60.0f); // 0.2 mm: still filling the 0.5 mm store
    CHECK(r.s.m1 < dry + 0.02f);
    r.Advance(13.0f / 60.0f);
    CHECK(r.s.m1 > kGrassExtinction); // the front stops within minutes
    r.Advance(45.0f / 60.0f);         // one hour of rain
    CHECK(r.s.m1 > 0.5f);
    CHECK(r.s.m10 > m10Before + 0.05f);
    r.env.weather.rain = 0.0f;
    r.Advance(1.0f); // 17:30
    CHECK(r.s.m1 > kGrassExtinction);
    r.Advance(16.5f); // 10:00 next day
    CHECK(r.s.m1 < 0.12f);
    CHECK(r.s.m1 > dry);
}

TEST_CASE("Dew, fog, topography, aspect and canopy move the fuel moisture", "[firespread][moisture]")
{
    const DayAir everon = ClimateDayAir(Climate::Temperate, 226.0f);
    const auto at = [&](float hoursFrom15, MoistureSite site, MoistureWeather w)
    {
        Run r;
        r.env = SketchEnv(everon);
        r.env.weather = w;
        r.site = site;
        r.Start();
        r.Advance(hoursFrom15);
        return r.s;
    };
    MoistureWeather calm;
    calm.windMs = 1.0f;
    MoistureWeather breezy;
    breezy.windMs = 3.0f;
    // Calm clear night: dew on open grass by dawn (a damp Everon day, RH 100 at night).
    const auto damp = [&](MoistureWeather w)
    {
        Run r;
        r.env = SketchEnv(ClimateDayAir(Climate::Temperate, 226.0f, FireDay::Damp));
        r.env.weather = w;
        r.Start();
        r.Advance(13.5f); // 04:30, before sunrise
        return r.s;
    };
    const FuelMoistureState dewy = damp(calm);
    CHECK(dewy.dew);
    // (p6b) dew falls where the grass is at the dewpoint, held off by wind
    // (none from 6 m/s near the ground; a 9 m/s wind keeps 85% of itself at night)
    MoistureWeather gale;
    gale.windMs = 9.0f;
    const FuelMoistureState blown = damp(gale);
    CHECK(!blown.dew);
    CHECK(dewy.m1 > blown.m1 + 0.03f);
    const FuelMoistureState windy = at(15.0f, {}, breezy);
    // Fog is humid air: wetter at dawn than the same night without it.
    MoistureWeather fog = breezy;
    fog.fog = 0.9f;
    CHECK(at(15.0f, {}, fog).m1 > windy.m1 + 0.03f);
    CHECK(FogHumidShare(0.3f) == 0.0f); // haze does nothing
    // Hollows wetter than ridges at 03:00.
    MoistureSite hollow, ridge;
    hollow.topo = Topo::Hollow;
    ridge.topo = Topo::Ridge;
    CHECK(at(12.0f, hollow, breezy).m1 > at(12.0f, ridge, breezy).m1 + 0.01f);
    // A south face drier than a north face in the early afternoon (next day 14:00).
    MoistureSite south, north;
    south.slopeDeg = north.slopeDeg = 25.0f;
    south.aspectDeg = 180.0f;
    north.aspectDeg = 0.0f;
    const FuelMoistureState s = at(23.0f, south, breezy), n = at(23.0f, north, breezy);
    CHECK(s.m1 < n.m1 - 0.005f);
    CHECK(s.fuelTempC > n.fuelTempC);
    // Closed canopy shades the fuel by day.
    MoistureSite forest;
    forest.shade = Shade::Closed;
    CHECK(at(23.0f, forest, breezy).m1 > at(23.0f, {}, breezy).m1);
}

TEST_CASE("Season, climate presets and live fuel follow the date", "[firespread][moisture]")
{
    CHECK(ClimateOfWorld("Abel") == Climate::Mediterranean);
    CHECK(ClimateOfWorld("intro") == Climate::Mediterranean);
    CHECK(ClimateOfWorld("Eden") == Climate::Temperate);
    CHECK(ClimateOfWorld("Noe") == Climate::Temperate);
    CHECK(ClimateOfWorld("Cain") == Climate::CoolTemperate);
    CHECK(ClimateOfWorld("sinai") == Climate::Desert);
    CHECK(ClimateOfWorld("Lebanon80") == Climate::Levant);
    CHECK(ClimateOfWorld("nowhere") == Climate::Mediterranean);
    // July and August hold the summer preset; late January the winter anchor.
    const DayAir aug = ClimateDayAir(Climate::Mediterranean, 226.0f);
    CHECK(aug.tmaxC == Catch::Approx(31.0f));
    CHECK(aug.rhMinPct == Catch::Approx(38.0f));
    const DayAir jan = ClimateDayAir(Climate::Mediterranean, 29.0f);
    CHECK(jan.tmaxC == Catch::Approx(14.0f).margin(0.1));
    CHECK(jan.rhMaxPct == Catch::Approx(85.0f).margin(0.2));
    const DayAir apr = ClimateDayAir(Climate::Mediterranean, 105.0f);
    CHECK(apr.tmaxC > 14.0f);
    CHECK(apr.tmaxC < 31.0f);
    // A January Malden afternoon is far wetter than August's.
    Run winter;
    winter.env = SketchEnv(jan);
    winter.env.sun = SunDayAnalytic(40.0f, 29.0f);
    winter.Start();
    Run summer;
    summer.env = SketchEnv(aug);
    summer.Start();
    CHECK(winter.s.m1 > summer.s.m1 + 0.04f);
    // Live fuel: the design's August anchors, a wetter spring.
    const LiveFuel med = LiveFuelOf(Climate::Mediterranean, 227.5f);
    CHECK(med.woody == Catch::Approx(0.80f).margin(0.005));
    CHECK(med.curing == Catch::Approx(1.0f));
    CHECK(med.foliar == Catch::Approx(1.10f).margin(0.005));
    CHECK(LiveFuelOf(Climate::Levant, 227.5f).woody == Catch::Approx(0.75f).margin(0.005));
    const LiveFuel tem = LiveFuelOf(Climate::Temperate, 227.5f);
    CHECK(tem.curing == Catch::Approx(0.50f).margin(0.005));
    CHECK(tem.herb == Catch::Approx(1.2f).margin(0.01));
    CHECK(tem.foliar == Catch::Approx(1.20f).margin(0.005));
    const LiveFuel cool = LiveFuelOf(Climate::CoolTemperate, 227.5f);
    CHECK(cool.curing == Catch::Approx(0.40f).margin(0.005));
    CHECK(cool.herb == Catch::Approx(1.4f).margin(0.01));
    CHECK(LiveFuelOf(Climate::Desert, 227.5f).woody == Catch::Approx(0.60f).margin(0.005));
    CHECK(LiveFuelOf(Climate::Mediterranean, 105.0f).woody > 1.2f);
    // Wrapping across the year end stays continuous.
    CHECK(LiveFuelOf(Climate::Mediterranean, 364.9f).woody ==
          Catch::Approx(LiveFuelOf(Climate::Mediterranean, 0.0f).woody).margin(0.01));
}

TEST_CASE("Moisture classes, night wind, timber and spin-up", "[firespread][moisture]")
{
    std::set<int> seen;
    for (int c = 0; c < kMoistureClasses; ++c)
    {
        const MoistureSite s = SiteOfMoistureClass(c);
        CHECK(MoistureClassOf(s) == c);
        seen.insert(c);
    }
    CHECK(seen.size() == 153u);
    CHECK(TopoOf(100.0f, 120.0f) == Topo::Hollow);
    CHECK(TopoOf(100.0f, 90.0f) == Topo::Mid);
    CHECK(TopoOf(140.0f, 120.0f) == Topo::Ridge);

    const SunDay sun = SunDayAnalytic(40.0f, 226.0f);
    CHECK(NightWindFactor(sun, 14.0f, 0.0f, 4.5f) == Catch::Approx(1.0f));
    CHECK(NightWindFactor(sun, 2.0f, 0.0f, 2.0f) == Catch::Approx(0.37f).margin(0.01));
    CHECK(NightWindFactor(sun, 2.0f, 0.0f, 12.0f) == Catch::Approx(0.85f).margin(0.01));
    CHECK(NightWindFactor(sun, 2.0f, 1.0f, 2.0f) == Catch::Approx(0.85f).margin(0.01));
    CHECK(NightWindFactor(sun, 19.5f, 0.0f, 4.5f) < 1.0f); // falling from an hour before sunset

    // Building timber in the Wood Handbook's ranges.
    const float medOut = TimberMoisture(ClimateDayAir(Climate::Mediterranean, 226.0f), false);
    CHECK(medOut > 0.08f);
    CHECK(medOut < 0.115f); // (p6b: the 84% dawn RH, 0.106)
    const float medIn = TimberMoisture(ClimateDayAir(Climate::Mediterranean, 226.0f), true);
    CHECK(medIn > 0.07f);
    CHECK(medIn < 0.09f);
    const float desert = TimberMoisture(ClimateDayAir(Climate::Desert, 226.0f), false);
    CHECK(desert > 0.04f);
    CHECK(desert < 0.065f);
    const float temOut = TimberMoisture(ClimateDayAir(Climate::Temperate, 226.0f), false);
    CHECK(temOut > 0.12f);
    CHECK(temOut < 0.17f);

    // Spin-up: deterministic, and near enough the same at 15 s or 300 s steps.
    MoistureEnv env = SketchEnv(ClimateDayAir(Climate::Mediterranean, 226.0f));
    FuelMoistureState a, b, c;
    SpinUpFuelMoisture(a, {}, env, 15.0f);
    SpinUpFuelMoisture(b, {}, env, 15.0f);
    SpinUpFuelMoisture(c, {}, env, 15.0f, 48.0f, 15.0f);
    CHECK(a.m1 == b.m1);
    CHECK(a.m10 == b.m10);
    CHECK(a.m1 == Catch::Approx(c.m1).margin(0.003));
    CHECK(a.m10 == Catch::Approx(c.m10).margin(0.003));

    // The field: every class, and the samples carry Schroeder on the fuel's own temperature.
    MoistureField field;
    field.SpinUp(env, 15.0f);
    MoistureField again;
    again.SpinUp(env, 15.0f);
    field.Step(env, 15.25f, 15.0f);
    again.Step(env, 15.25f, 15.0f);
    for (int k = 0; k < kMoistureClasses; ++k)
        CHECK(field.Class(k).m1 == again.Class(k).m1);
    const MoistureSample open = field.Sample(MoistureClassOf({}), LiveFuelOf(Climate::Mediterranean, 226.0f));
    CHECK(open.pIgnition == Catch::Approx(IgnitionProbability(open.m1h, open.fuelTempC)));
    CHECK(open.fuelTempC > open.airTempC);
}
