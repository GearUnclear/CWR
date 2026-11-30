// Object fires and wrecks (fire-objects, 2026-11-18): the wrecks' timelines by
// class, their embers' schedule, the fireball's size and the build-to table's
// ignition chances on the two fire days (the wildfire consult's tenth answer),
// driven through the same pure draws the game runs (FireObjects.hpp).
#include <Poseidon/World/Simulation/FireObjects.hpp>
#include <Poseidon/World/Simulation/FirePlume.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
float Hash01Test(std::uint32_t s)
{
    ObjRand r(s * 2654435761U + 1U);
    return r.U();
}

WreckTimeline CarTimeline(std::uint32_t seed, bool fuel = true)
{
    WreckConfig c;
    c.cls = WreckClass::Car;
    c.fuelBurning = fuel;
    return WreckTimelineOf(c, seed);
}

// One wreck's first ignition (s; 1e9 none) on a synthetic ground: geometry 0
// the middle of an 8 m bare road (grass from 4 m off its centre line, the car
// along it), 1 a car on bare ground with cured grass all round from g off its
// sides (the nearest grass within 3 m of its middle: g 0 to 2.1 m), wind of
// `wind` m/s from a random direction; the draws are the game's
// (WreckFireballDraws, WreckBodyFire, WreckPoolFire, ObjectFireDraws).
float FirstIgnition(int geometry, float m1h, float wind, float tEnd, std::uint32_t seed)
{
    ObjRand r(seed * 7919U + 13U);
    const float g = 2.1f * r.U();
    const float wa = 6.2831853f * r.U();
    const float wx = wind * std::cos(wa), wz = wind * std::sin(wa);
    ObjectFire body;
    body.halfL = 2.1f;
    body.halfW = 0.9f;
    if (geometry != 0)
    {
        const float a = 6.2831853f * r.U();
        body.ux = std::cos(a);
        body.uz = std::sin(a);
    }
    auto burnable = [&](float x, float z)
    { return geometry == 0 ? std::fabs(z) >= 4.0f : ObjectOutside(body, x, z) >= g; };
    const WreckDay day = WreckDayOf(m1h);
    const WreckTimeline w = CarTimeline(seed * 31U + 5U);
    float first = 1e9f, now = 0.0f;
    auto light = [&](float x, float z, float chance, float delay, ObjectIgniteKind) -> bool
    {
        if (!burnable(x, z))
            return false;
        if (r.U() < chance)
            first = std::min(first, now + delay);
        return true;
    };
    const float kg = WreckFireballKg(WreckClass::Car, 0.0f, r.U(), 40.0f + 40.0f * r.U(), 0.0f);
    WreckFireballDraws(w, day, body, 0.5f * 5.8f * std::cbrt(kg), r, light);
    const float D = std::sqrt(16.0f * body.halfL * body.halfW / 3.14159265f);
    for (now = 0.0f; now < tEnd && now < first; now += 0.5f)
    {
        const WreckState s = WreckStateAt(w, now, D);
        ObjectFire b = body;
        WreckBodyFire(w, s, day, b);
        ObjectFireDraws(b, 0.5f, wx, wz, r, light);
        if (s.poolAreaM2 > 0.0f)
        {
            ObjectFire p = body;
            WreckPoolFire(w, s, day, body.halfL, body.halfW, p);
            ObjectFireDraws(p, 0.5f, wx, wz, r, light);
        }
    }
    return first;
}

struct Share
{
    float by = 0.0f, median = 0.0f;
};
Share Trials(int geometry, float m1h, float wind, float tEnd, float by, int n, std::uint32_t seed0)
{
    std::vector<float> lit;
    int hits = 0;
    for (int i = 0; i < n; ++i)
    {
        const float f = FirstIgnition(geometry, m1h, wind, tEnd, seed0 + static_cast<std::uint32_t>(i));
        if (f <= by)
            hits++;
        if (f < tEnd)
            lit.push_back(f);
    }
    std::sort(lit.begin(), lit.end());
    Share s;
    s.by = static_cast<float>(hits) / static_cast<float>(n);
    s.median = lit.empty() ? 0.0f : lit[lit.size() / 2];
    return s;
}
} // namespace

TEST_CASE("object fires: the two fire days as numbers", "[firespread]")
{
    // the build's pig on the tenth answer's two days
    CHECK(EmberPig(kDayTypicalM1h) == Catch::Approx(0.630f).margin(0.002f));
    CHECK(EmberPig(kDayWorstM1h) == Catch::Approx(0.956f).margin(0.002f));
    CHECK(DayChance(0.02f, 0.12f, kDayTypicalM1h) == Catch::Approx(0.02f).margin(1e-4f));
    CHECK(DayChance(0.02f, 0.12f, kDayWorstM1h) == Catch::Approx(0.12f).margin(1e-4f));
    CHECK(DayTime(55.0f, 4.0f, kDayTypicalM1h) == Catch::Approx(55.0f).margin(0.01f));
    CHECK(DayTime(55.0f, 4.0f, kDayWorstM1h) == Catch::Approx(4.0f).margin(0.01f));
    // a damper day lights less, never more; past the grass's extinction nothing
    CHECK(DayChance(0.02f, 0.12f, 0.10f) < 0.02f);
    const WreckDay wet = WreckDayOf(0.13f);
    CHECK(wet.pig == 0.0f);
    CHECK(wet.heatMeanSec == 0.0f);
    CHECK(wet.debris == 0.0f);
}

TEST_CASE("wrecks: a car or jeep burns on the tenth answer's timeline", "[firespread]")
{
    for (std::uint32_t seed = 1; seed < 200; ++seed)
    {
        const WreckTimeline w = CarTimeline(seed);
        const float D = 3.1f;
        // its fuel 2 to 5 min with 3 to 5 m flames (a slow wander of 8% on it)
        REQUIRE(w.fuelSec >= 120.0f);
        REQUIRE(w.fuelSec <= 300.0f);
        const float early = WreckStateAt(w, 60.0f, D).bodyFlameM;
        CHECK(early >= 3.0f * 0.9f);
        CHECK(early <= 5.0f * 1.1f);
        // then 2 to 3 m from every opening
        const float mid = WreckStateAt(w, 600.0f, D).bodyFlameM;
        CHECK(mid >= 2.0f * 0.9f * 0.6f);
        CHECK(mid <= 3.0f * 1.1f);
        // flaming 30 to 45 min, smoke 1 to 2 h, the shell hot 2 to 4 h
        CHECK(w.flameEndSec >= 1800.0f);
        CHECK(w.flameEndSec <= 2700.0f);
        CHECK(w.smokeEndSec >= 3600.0f);
        CHECK(w.smokeEndSec <= 7200.0f + 1e-3f);
        CHECK(w.hotEndSec >= 7200.0f);
        CHECK(w.hotEndSec <= 14400.0f);
        const WreckState after = WreckStateAt(w, w.flameEndSec + 1.0f, D);
        CHECK(after.bodyFlameM <= 0.31f);
        CHECK(after.emberRate == 0.0f);
        CHECK(WreckStateAt(w, w.flameEndSec + 600.0f, D).smoking);
        CHECK(WreckStateAt(w, w.smokeEndSec + 1.0f, D).smoke <= 0.0f);
        // its heat: 3 to 6 MW burning its fuel, 1.5 to 3 MW after (Heskestad)
        const float fuelMW = WreckStateAt(w, 60.0f, D).bodyMW;
        CHECK(fuelMW >= 2.5f);
        CHECK(fuelMW <= 7.0f);
    }
    // without its fuel, its peak comes 10 to 20 min on
    const WreckTimeline dry = CarTimeline(7, false);
    CHECK(dry.fuelSec == 0.0f);
    CHECK(dry.bodyPeakSec >= 600.0f);
    CHECK(dry.bodyPeakSec <= 1200.0f);
    CHECK(WreckStateAt(dry, 60.0f, 3.1f).bodyFlameM < WreckStateAt(dry, dry.bodyPeakSec, 3.1f).bodyFlameM);
}

TEST_CASE("wrecks: trucks, tankers and armour burn by their class", "[firespread]")
{
    for (std::uint32_t seed = 1; seed < 100; ++seed)
    {
        WreckConfig c;
        c.cls = WreckClass::Truck;
        const WreckTimeline t = WreckTimelineOf(c, seed);
        // 4 to 7 m flames for 1 to 1.5 h
        CHECK(t.flameEndSec >= 3600.0f);
        CHECK(t.flameEndSec <= 5400.0f);
        for (float at = 1200.0f; at < 0.5f * t.flameEndSec; at += 300.0f)
        {
            const float L = WreckStateAt(t, at, 5.0f).bodyFlameM;
            CHECK(L >= 4.0f * 0.92f);
            CHECK(L <= 7.0f * 1.1f);
        }
        CHECK(t.emberK == 2.0f);

        c.cls = WreckClass::Tanker;
        c.fuelCargoL = 5000.0f;
        const WreckTimeline k = WreckTimelineOf(c, seed);
        // (tanker fix) its tank holed: a leak-fed pool of 25 to 40 m2, flames 9 to 14 m, 10 to 20 min, then as a truck
        CHECK(k.poolAreaM2 >= kSpillPoolMinM2);
        CHECK(k.poolAreaM2 <= kSpillPoolMaxM2);
        CHECK(k.poolFlameM >= 9.0f * 0.95f);
        CHECK(k.poolFlameM <= 14.0f * 1.05f);
        CHECK(k.poolSec >= 600.0f);
        CHECK(k.poolSec <= 1200.0f);
        const WreckState ks = WreckStateAt(k, 60.0f, 5.0f);
        CHECK(ks.poolMW == Catch::Approx(2.4f * ks.poolAreaM2).margin(0.5f));
        CHECK(ks.black == 1.0f);
        CHECK(WreckStateAt(k, k.poolSec + 1.0f, 5.0f).poolFlameM == 0.0f);
        CHECK(k.flameEndSec >= 3600.0f);

        c.cls = WreckClass::Armour;
        c.ammo = true;
        const WreckTimeline a = WreckTimelineOf(c, seed);
        // 1 to 3 h, the hull hot 6 to 12 h, propellant jets 5 to 20 m for 2 to 10 s from 2 to 30 min
        CHECK(a.flameEndSec >= 3600.0f);
        CHECK(a.flameEndSec <= 10800.0f);
        CHECK(a.hotEndSec >= 21600.0f);
        CHECK(a.hotEndSec <= 43200.0f);
        CHECK(a.jets >= 3);
        CHECK(a.jets <= 6);
        for (int i = 0; i < a.jets; ++i)
        {
            CHECK(a.jetM[i] >= 5.0f);
            CHECK(a.jetM[i] <= 20.0f);
            CHECK(a.jetSec[i] >= 2.0f);
            CHECK(a.jetSec[i] <= 10.0f);
            CHECK(a.jetAt[i] >= 120.0f);
            const WreckState js = WreckStateAt(a, a.jetAt[i] + 0.5f * a.jetSec[i], 4.0f);
            CHECK(js.jet == i);
            CHECK(js.jetM > 0.5f * a.jetM[i]);
        }
        const float steady = WreckStateAt(a, 0.4f * a.flameEndSec, 4.0f).bodyFlameM;
        CHECK(steady >= 3.0f * 0.9f);
        CHECK(steady <= 6.0f * 1.1f);
    }
    // the classes from config
    CHECK(WreckClassOf(10000.0f, false, 40.0f, 7.5f, 7000.0f) == WreckClass::Tanker);
    CHECK(WreckClassOf(0.0f, true, 60.0f, 6.0f, 12000.0f) == WreckClass::Armour);
    CHECK(WreckClassOf(0.0f, false, 150.0f, 5.5f, 7000.0f) == WreckClass::Armour);
    CHECK(WreckClassOf(0.0f, false, 40.0f, 7.4f, 6000.0f) == WreckClass::Truck);
    CHECK(WreckClassOf(0.0f, false, 30.0f, 4.0f, 1500.0f) == WreckClass::Car);
}

TEST_CASE("wrecks: embers at the build's rate only through the fuel phase", "[firespread]")
{
    for (std::uint32_t seed = 1; seed < 100; ++seed)
    {
        const WreckTimeline w = CarTimeline(seed);
        CHECK(w.emberFuelSec >= 120.0f);
        CHECK(w.emberFuelSec <= 180.0f);
        CHECK(WreckStateAt(w, 0.5f * w.emberFuelSec, 3.0f).emberRate == Catch::Approx(kEmberFuelRate));
        CHECK(WreckStateAt(w, w.emberFuelSec + 1.0f, 3.0f).emberRate == Catch::Approx(kEmberAfterRate));
        CHECK(WreckStateAt(w, w.flameEndSec + 1.0f, 3.0f).emberRate == 0.0f);
    }
    CHECK(kEmberFuelRate == Catch::Approx(0.07f));
    CHECK(kEmberAfterRate == Catch::Approx(0.005f));
    // each lights with the build's pig
    const WreckDay typ = WreckDayOf(kDayTypicalM1h);
    ObjectFire f;
    WreckBodyFire(CarTimeline(3), WreckStateAt(CarTimeline(3), 30.0f, 3.0f), typ, f);
    CHECK(f.emberChance == Catch::Approx(0.630f).margin(0.002f));
    CHECK(f.emberRate == Catch::Approx(kEmberFuelRate));
}

TEST_CASE("wrecks: their fireballs' size and reach", "[firespread]")
{
    // a car's 5 to 10 kg: 10 to 12 m across for about 1 s (CCPS: 5.8 M^(1/3), 0.45 M^(1/3))
    for (float u : {0.0f, 0.5f, 1.0f})
    {
        const float kg = WreckFireballKg(WreckClass::Car, 0.0f, u, 60.0f, 0.0f);
        CHECK(kg >= 5.0f);
        CHECK(kg <= 10.0f);
        const float d = 5.8f * std::cbrt(kg);
        CHECK(d >= 9.9f);
        CHECK(d <= 12.6f);
        CHECK(0.45f * std::cbrt(kg) == Catch::Approx(1.0f).margin(0.25f));
        // a tanker's 500 to 1000 kg: 46 to 58 m, about 4 s
        const float tk = WreckFireballKg(WreckClass::Tanker, 0.0f, u, 0.0f, 5000.0f);
        CHECK(5.8f * std::cbrt(tk) >= 45.9f);
        CHECK(5.8f * std::cbrt(tk) <= 58.1f);
    }
    CHECK(WreckFireballKg(WreckClass::Car, 0.0f, 0.5f, 0.0f, 0.0f) == 0.0f); // an empty tank
    // a car fireball over cured grass lights it about half the time on the typical day, nearly always on the worst
    for (int day = 0; day < 2; ++day)
    {
        const WreckDay d = WreckDayOf(day == 0 ? kDayTypicalM1h : kDayWorstM1h);
        int lit = 0;
        const int n = 4000;
        for (int i = 0; i < n; ++i)
        {
            ObjRand r(static_cast<std::uint32_t>(i) * 2654435761U + 7U);
            bool any = false;
            FireballContact(0.0f, 0.0f, 5.0f, d.fireballFull, r,
                            [&](float, float, float, float, ObjectIgniteKind)
                            {
                                any = true;
                                return true;
                            });
            lit += any ? 1 : 0;
        }
        const float share = static_cast<float>(lit) / static_cast<float>(n);
        CHECK(share == Catch::Approx(day == 0 ? 0.5f : 0.97f).margin(0.03f));
    }
    // its debris: 3 to 10 pieces, 5 to 30 m
    const WreckDay d = WreckDayOf(kDayTypicalM1h);
    ObjRand r(99U);
    ObjectFire body;
    for (int i = 0; i < 50; ++i)
    {
        int pieces = 0;
        WreckFireballDraws(CarTimeline(static_cast<std::uint32_t>(i) + 1U), d, body, 5.5f, r,
                           [&](float x, float z, float, float, ObjectIgniteKind kind)
                           {
                               if (kind == ObjectIgniteKind::Debris)
                               {
                                   pieces++;
                                   const float dist = std::sqrt(x * x + z * z);
                                   CHECK(dist >= kDebrisMinM - 1e-3f);
                                   CHECK(dist <= kDebrisMaxM + 1e-3f);
                               }
                               return true;
                           });
        CHECK(pieces >= kDebrisMin);
        CHECK(pieces <= kDebrisMax);
    }
    // (tanker fix) a tanker's fireball lights nothing by itself: its burning fuel does (TankerSpillOf)
    WreckConfig tc;
    tc.cls = WreckClass::Tanker;
    tc.fuelCargoL = 5000.0f;
    const WreckTimeline tw = WreckTimelineOf(tc, 5U);
    for (int day = 0; day < 2; ++day)
    {
        int any = 0;
        WreckFireballDraws(tw, WreckDayOf(day == 0 ? kDayTypicalM1h : kDayWorstM1h), body, 26.0f, r,
                           [&](float, float, float, float, ObjectIgniteKind)
                           {
                               any++;
                               return true;
                           });
        CHECK(any == 0);
    }
}

TEST_CASE("wrecks: does the grass light (the build-to table, both days)", "[firespread]")
{
    const int n = 1500;
    // grass within 3 m of a wreck: 85 to 95% within 1 to 3 min (typical), for certain within seconds (worst)
    const Share nearTyp = Trials(1, kDayTypicalM1h, 4.5f, 180.0f, 180.0f, n, 1000U);
    CHECK(nearTyp.by >= 0.85f);
    CHECK(nearTyp.by <= 0.96f);
    const Share nearWorst = Trials(1, kDayWorstM1h, 12.5f, 60.0f, 30.0f, n, 2000U);
    CHECK(nearWorst.by >= 0.97f);
    CHECK(nearWorst.median <= 5.0f);
    // and the two days differ in how soon, not only how often: on the typical day a brand, the fireball's touch or
    // a spill smoulders before it flames (half a minute and more), on the worst it flames at once
    CHECK(nearTyp.median >= 20.0f);
    CHECK(nearTyp.median <= 90.0f);
    // the middle of an 8 m bare road: 20 to 40% within 2 to 15 min (typical), 80 to 95% within 10 to 60 s (worst)
    const Share roadTyp = Trials(0, kDayTypicalM1h, 4.5f, 2700.0f, 2700.0f, n, 3000U);
    CHECK(roadTyp.by >= 0.20f);
    CHECK(roadTyp.by <= 0.40f);
    CHECK(roadTyp.median >= 120.0f);
    CHECK(roadTyp.median <= 900.0f);
    const Share roadWorst60 = Trials(0, kDayWorstM1h, 12.5f, 300.0f, 60.0f, n, 4000U);
    const Share roadWorst300 = Trials(0, kDayWorstM1h, 12.5f, 300.0f, 300.0f, n, 4000U);
    CHECK(roadWorst60.by >= 0.75f);
    CHECK(roadWorst300.by <= 0.95f);
    CHECK(roadWorst300.median <= 60.0f);
}

TEST_CASE("object fires: the heat lights the nearest ground in reach", "[firespread]")
{
    // a thin strip of grass 1 m off one long side of a burning car, within its 2 m reach, at a 50 s mean
    ObjectFire f;
    f.halfL = 2.1f;
    f.halfW = 0.9f;
    f.heatReachM = 2.0f;
    f.heatMeanSec = 50.0f;
    ObjRand r(4242U);
    double sum = 0.0;
    int lit = 0;
    for (int trial = 0; trial < 400; ++trial)
    {
        float t = 0.0f, first = -1.0f;
        while (first < 0.0f && t < 2000.0f)
        {
            ObjectFireDraws(f, 0.5f, 0.0f, 0.0f, r,
                            [&](float, float z, float, float, ObjectIgniteKind)
                            {
                                if (z >= 1.9f && z <= 2.4f)
                                {
                                    first = t;
                                    return true;
                                }
                                return false;
                            });
            t += 0.5f;
        }
        if (first >= 0.0f)
        {
            sum += first;
            lit++;
        }
    }
    CHECK(lit >= 395);
    // the try finds the strip most times it fires: its mean within 1.5 times the heat's
    CHECK(sum / lit < 75.0);
    // nothing outside its reach
    f.heatReachM = 0.5f;
    bool far = false;
    for (int i = 0; i < 2000; ++i)
        ObjectFireDraws(f, 0.5f, 0.0f, 0.0f, r,
                        [&](float, float z, float, float, ObjectIgniteKind)
                        {
                            far = far || z > 1.41f;
                            return false;
                        });
    CHECK_FALSE(far);
}

TEST_CASE("object fires: wreck and building smoke is black", "[firespread]")
{
    const PlumeRgb soot = PlumeAlbedo(1.0f, 0.0f, 1.0f);
    CHECK(soot.r == Catch::Approx(kPlumeSootRgb.r).margin(1e-4f));
    const PlumeRgb grass = PlumeAlbedo(0.0f, 0.0f);
    const PlumeRgb woody = PlumeAlbedo(1.0f, 2000.0f);
    const PlumeRgb black2k = PlumeAlbedo(1.0f, 2000.0f, 1.0f);
    CHECK(black2k.r < woody.r);
    CHECK(black2k.r < 0.5f);
    CHECK(grass.r > 0.7f);
    // the stock's albedo is unchanged with no black share
    CHECK(PlumeAlbedo(0.3f, 500.0f, 0.0f).r == Catch::Approx(PlumeAlbedo(0.3f, 500.0f).r));
}

TEST_CASE("wrecks: the fireball drawn through the flame pass", "[firespread]")
{
    // a car's 5.7 m ball lasts about 0.9 s (CCPS 0.45 M^(1/3)), a tanker's 26 m about 4 s
    for (float R : {5.7f, 26.0f})
    {
        const float T = kBallSecPerM * R;
        CHECK(FireballAt(R, 0.05f * T).on);
        CHECK_FALSE(FireballAt(R, 1.01f * T).on);
        CHECK(FireballAt(R, 0.0f).radiusM == Catch::Approx(kBallStartShare * R));
        CHECK(FireballAt(R, 0.5f * T).radiusM == Catch::Approx(R));
        CHECK(FireballAt(R, 0.5f * T).heat == Catch::Approx(1.0f));
        CHECK(FireballAt(R, 0.95f * T).heat < 0.1f);
        CHECK(FireballAt(R, 0.9f * T).riseM > FireballAt(R, 0.1f * T).riseM);
        CHECK(FireballAt(R, 0.9f * T).soot > FireballAt(R, 0.1f * T).soot);
    }
    CHECK(kBallSecPerM * 5.7f == Catch::Approx(0.88f).margin(0.05f));
    CHECK(kBallSecPerM * 26.0f == Catch::Approx(4.0f).margin(0.1f));
}

TEST_CASE("wrecks: the game's 3000 l fuel truck feeds a leak-fed pool", "[firespread]")
{
    // (tanker fix) Truck5tRefuel's 3000 l, holed by fragments: a pool as big as its 2 to 5 l/s leak keeps alight
    for (std::uint32_t seed = 1; seed < 40; ++seed)
    {
        WreckConfig c;
        c.cls = WreckClass::Tanker;
        c.fuelCargoL = 3000.0f;
        const WreckTimeline k = WreckTimelineOf(c, seed);
        CHECK(k.poolAreaM2 >= 25.0f);
        CHECK(k.poolAreaM2 <= 40.0f);
        CHECK(k.poolFlameM >= 9.0f * 0.95f);
        CHECK(k.poolFlameM <= 14.0f * 1.05f);
        CHECK(k.poolSec >= 600.0f);
        CHECK(k.poolSec <= 1200.0f);
        CHECK(k.poolAspect >= kSpillAspectMin);
        CHECK(k.poolAspect <= kSpillAspectMax);
        // the consult's areas over time (as shares of its height): 10 s 5 to 10 of 30, 30 s 15 to 25, 60 s 25 to
        // 35, 3 min 20 to 30
        const float A = k.poolAreaM2;
        CHECK(TankerPoolAreaAt(k, 10.0f) / A >= 0.2f);
        CHECK(TankerPoolAreaAt(k, 10.0f) / A <= 0.35f);
        CHECK(TankerPoolAreaAt(k, 30.0f) / A >= 0.5f);
        CHECK(TankerPoolAreaAt(k, 30.0f) / A <= 0.75f);
        CHECK(TankerPoolAreaAt(k, 60.0f) / A >= 0.8f);
        CHECK(TankerPoolAreaAt(k, 180.0f) / A >= 0.6f);
        CHECK(TankerPoolAreaAt(k, 180.0f) / A <= 0.9f);
        CHECK(TankerPoolAreaAt(k, k.poolSec + 1.0f) == 0.0f);
        // its flames grow with it, alight within a couple of seconds
        CHECK(WreckStateAt(k, 2.0f, 5.0f).poolFlameM > 1.0f);
        CHECK(WreckStateAt(k, 60.0f, 5.0f).poolFlameM > WreckStateAt(k, 10.0f, 5.0f).poolFlameM);
        CHECK(WreckStateAt(k, k.poolSec + 1.0f, 5.0f).poolFlameM == 0.0f);
        // its top against the 3 m truck: about twice it in 4.5 m/s, barely over the cab in 12.5 (the consult: 5 to 7
        // m, 3 to 4 m)
        const WreckState st = WreckStateAt(k, 60.0f, 5.0f);
        const float D = std::sqrt(4.0f * st.poolAreaM2 / 3.14159265f);
        const float top45 = st.poolFlameM * std::cos(PoolFlameTiltRad(4.5f, D));
        const float top125 = st.poolFlameM * std::cos(PoolFlameTiltRad(12.5f, D));
        CHECK(top45 >= 4.0f);
        CHECK(top45 <= 8.0f);
        CHECK(top125 >= 2.3f);
        CHECK(top125 <= 5.0f);
        const float kg = WreckFireballKg(WreckClass::Tanker, 0.0f, Hash01Test(seed), 0.0f, 3000.0f);
        CHECK(5.8f * std::cbrt(kg) >= 38.0f);
        CHECK(5.8f * std::cbrt(kg) <= 50.0f);
    }
    // the pool-fire lean (AGA) for a 6.4 m pool: 50 to 56 degrees in 4.5 m/s, 65 to 72 in 12.5, upright in a calm
    CHECK(PoolFlameTiltRad(4.5f, 6.4f) * 57.29578f >= 50.0f);
    CHECK(PoolFlameTiltRad(4.5f, 6.4f) * 57.29578f <= 56.0f);
    CHECK(PoolFlameTiltRad(12.5f, 6.4f) * 57.29578f >= 65.0f);
    CHECK(PoolFlameTiltRad(12.5f, 6.4f) * 57.29578f <= 72.0f);
    CHECK(PoolFlameTiltRad(0.5f, 6.4f) == 0.0f);
    // Thomas: petrol about 1.8 diameters at 6 m
    CHECK(ThomasPoolFlameM(6.0f) / 6.0f == Catch::Approx(1.8f).margin(0.15f));
}

namespace
{
WreckTimeline TankerTimeline(std::uint32_t seed)
{
    WreckConfig c;
    c.cls = WreckClass::Tanker;
    c.fuelCargoL = 3000.0f;
    return WreckTimelineOf(c, seed);
}
// A truck on a track along z at the origin, the fall along +x (slope rise per run).
SpillGround TrackGround(float slope)
{
    SpillGround g;
    g.ux = 0.0f;
    g.uz = 1.0f;
    g.halfL = 4.35f;
    g.halfW = 1.25f;
    g.downX = slope > 0.0f ? 1.0f : 0.0f;
    g.slope = slope;
    return g;
}
// How far the spill's places lean one way: the length of the mean of their
// directions from the truck (0 even all round, 1 all one way).
float Lopsided(const TankerSpill& sp)
{
    float sx = 0.0f, sz = 0.0f;
    int n = 0;
    for (int i = 0; i < sp.events; ++i)
    {
        const float d = std::sqrt(sp.ev[i].x * sp.ev[i].x + sp.ev[i].z * sp.ev[i].z);
        if (d < 1e-3f)
            continue;
        sx += sp.ev[i].x / d;
        sz += sp.ev[i].z / d;
        n++;
    }
    return n > 0 ? std::sqrt(sx * sx + sz * sz) / static_cast<float>(n) : 0.0f;
}
// The 8 m cells its places would light at least once, weighted by their
// chance (the expected starts; the 4.9 m track lights nothing).
float ExpectedStarts(const TankerSpill& sp)
{
    std::vector<std::pair<int, int>> cells;
    std::vector<float> miss;
    for (int i = 0; i < sp.events; ++i)
    {
        if (std::fabs(sp.ev[i].x) < 2.45f)
            continue;
        const std::pair<int, int> c{static_cast<int>(std::floor(sp.ev[i].x / 8.0f)),
                                    static_cast<int>(std::floor(sp.ev[i].z / 8.0f))};
        const auto it = std::find(cells.begin(), cells.end(), c);
        if (it == cells.end())
        {
            cells.push_back(c);
            miss.push_back(1.0f - sp.ev[i].chance);
        }
        else
            miss[static_cast<std::size_t>(it - cells.begin())] *= 1.0f - sp.ev[i].chance;
    }
    float e = 0.0f;
    for (float m : miss)
        e += 1.0f - m;
    return e;
}
} // namespace

TEST_CASE("wrecks: a tanker's burning fuel lights a few clumped, lopsided places, not a ring", "[firespread]")
{
    for (int day = 0; day < 2; ++day)
    {
        const float m1h = day == 0 ? kDayTypicalM1h : kDayWorstM1h;
        float lop = 0.0f, starts = 0.0f, downShare = 0.0f, firstMean = 0.0f;
        int splashN = 0, splashFan = 0, pairs = 0, same = 0;
        const int n = 300;
        for (int i = 0; i < n; ++i)
        {
            const std::uint32_t seed = static_cast<std::uint32_t>(i) * 7919U + 3U;
            const WreckTimeline w = TankerTimeline(seed);
            const float slope = (i % 2) ? 0.03f : 0.0f;
            const float wa = 6.2831853f * Hash01Test(seed + 11U);
            const float wind = day == 0 ? 4.5f : 12.5f;
            const TankerSpill sp =
                TankerSpillOf(w, TrackGround(slope), wind * std::cos(wa), wind * std::sin(wa), m1h, seed);
            REQUIRE(sp.events > 0);
            REQUIRE(sp.events <= kSpillEventsMax);
            lop += Lopsided(sp);
            starts += ExpectedStarts(sp);
            float first = 1e9f, mx = 0.0f;
            for (int k = 0; k < sp.events; ++k)
            {
                const SpillEvent& e = sp.ev[k];
                const float d = std::sqrt(e.x * e.x + e.z * e.z);
                // all within reach of its fuel and pieces (no 30 to 50 m ring, no 100 to 200 m fragments)
                CHECK(d <= 32.0f);
                CHECK(e.chance > 0.0f);
                CHECK(e.chance <= 1.0f);
                first = std::min(first, e.atSec);
                mx += e.x;
                // (a splash gob thrown out: on its fan's side)
                if (e.kind == ObjectIgniteKind::Rain && e.atSec < 2.6f && d > 6.0f)
                {
                    splashN++;
                    splashFan += e.x * sp.fanX + e.z * sp.fanZ > 0.0f ? 1 : 0;
                }
            }
            firstMean += first;
            if (slope > 0.0f)
                downShare += mx > 0.0f ? 1.0f : 0.0f;
            // runs follow the fall on a slope
            CHECK(sp.runs <= kSpillRunsMax);
            if (slope > 0.0f)
            {
                CHECK(sp.runs >= 1);
                for (int k = 0; k < sp.runs; ++k)
                {
                    CHECK(sp.run[k].dx > -0.2f);
                    // (no two runs down one line: one rut at most)
                    for (int j = 0; j < k; ++j)
                    {
                        pairs++;
                        same += sp.run[k].dx * sp.run[j].dx + sp.run[k].dz * sp.run[j].dz > 0.9999f ? 1 : 0;
                    }
                }
            }
        }
        lop /= static_cast<float>(n);
        starts /= static_cast<float>(n);
        downShare /= static_cast<float>(n / 2);
        const float fanShare = splashN > 0 ? static_cast<float>(splashFan) / static_cast<float>(splashN) : 0.0f;
        firstMean /= static_cast<float>(n);
        // lopsided (an even ring is 0), mostly downslope on a slope, the splash on its fan's side
        CHECK(lop >= 0.35f);
        CHECK(downShare >= 0.8f);
        CHECK(fanShare >= 0.8f);
        CHECK(same <= std::max(2, pairs / 50));
        // few starts: 3 to 6 on the typical day, more on the worst; the first within seconds
        if (day == 0)
        {
            CHECK(starts >= 2.5f);
            CHECK(starts <= 7.0f);
        }
        else
            CHECK(starts >= 4.0f);
        CHECK(firstMean <= 3.0f);
    }
    // the two days stay distinct: the worst lights more
    float typ = 0.0f, worst = 0.0f;
    for (std::uint32_t seed = 1; seed < 200; ++seed)
    {
        const WreckTimeline w = TankerTimeline(seed);
        typ += ExpectedStarts(TankerSpillOf(w, TrackGround(0.02f), 0.0f, 4.5f, kDayTypicalM1h, seed));
        worst += ExpectedStarts(TankerSpillOf(w, TrackGround(0.02f), 0.0f, 4.5f, kDayWorstM1h, seed));
    }
    CHECK(worst > 1.3f * typ);
}

TEST_CASE("wrecks: two tanker spills with different seeds differ", "[firespread]")
{
    const WreckTimeline w = TankerTimeline(9U);
    int differ = 0;
    for (std::uint32_t seed = 1; seed < 50; ++seed)
    {
        const TankerSpill a = TankerSpillOf(w, TrackGround(0.03f), 0.0f, 4.5f, kDayTypicalM1h, seed);
        const TankerSpill b = TankerSpillOf(w, TrackGround(0.03f), 0.0f, 4.5f, kDayTypicalM1h, seed + 1000U);
        const TankerSpill a2 = TankerSpillOf(w, TrackGround(0.03f), 0.0f, 4.5f, kDayTypicalM1h, seed);
        // the same seed lays the same spill
        REQUIRE(a2.events == a.events);
        for (int k = 0; k < a.events; ++k)
        {
            CHECK(a2.ev[k].x == a.ev[k].x);
            CHECK(a2.ev[k].z == a.ev[k].z);
        }
        // another lays another: its places' middle metres away, or another count, side or run
        float ax = 0.0f, az = 0.0f, bx = 0.0f, bz = 0.0f;
        for (int k = 0; k < a.events; ++k)
        {
            ax += a.ev[k].x / static_cast<float>(a.events);
            az += a.ev[k].z / static_cast<float>(a.events);
        }
        for (int k = 0; k < b.events; ++k)
        {
            bx += b.ev[k].x / static_cast<float>(b.events);
            bz += b.ev[k].z / static_cast<float>(b.events);
        }
        const float moved = std::sqrt((ax - bx) * (ax - bx) + (az - bz) * (az - bz));
        if (moved > 1.5f || a.events != b.events || a.runs != b.runs || a.sideX != b.sideX)
            differ++;
    }
    CHECK(differ >= 45);
}

TEST_CASE("object fires: a fuel pool's heat reaches on downwind under its lying flames", "[firespread]")
{
    ObjectFire f;
    f.shape = ObjectFireShape::Pool;
    f.halfL = 4.0f;
    f.halfW = 2.0f;
    f.heatReachM = 2.0f;
    f.heatMeanSec = 0.01f;
    float sumLean = 0.0f, sumPlain = 0.0f;
    int nLean = 0, nPlain = 0;
    for (int pass = 0; pass < 2; ++pass)
    {
        f.heatLeanM = pass == 0 ? 0.0f : 6.0f;
        ObjRand r(77U);
        for (int i = 0; i < 2000; ++i)
            ObjectFireDraws(f, 1.0f, 4.5f, 0.0f, r,
                            [&](float x, float, float, float, ObjectIgniteKind)
                            {
                                (pass == 0 ? sumPlain : sumLean) += x;
                                (pass == 0 ? nPlain : nLean)++;
                                return true;
                            });
    }
    REQUIRE(nPlain > 0);
    REQUIRE(nLean > 0);
    // even about it with no lean; out downwind (+x) with it
    CHECK(std::fabs(sumPlain / static_cast<float>(nPlain)) < 0.5f);
    CHECK(sumLean / static_cast<float>(nLean) > 2.0f);
}
