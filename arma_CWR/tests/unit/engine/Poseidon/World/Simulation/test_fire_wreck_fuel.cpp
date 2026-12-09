// Parked vehicles and wrecks from their fuel (fire physics steps 12 and 13:
// FireWreckFuel): a parked vehicle's damage from its parts (tyres or canvas
// alone leave it drivable, the cab or the fuel make it a wreck), a wreck's
// flames and their end from what it holds, a tanker's load by its tank's
// breach (fragment holes 1 to 2.5 h, a rupture minutes), the glow fading
// after the flames.
#include <Poseidon/World/Simulation/FireWreckFuel.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
VehicleFire RunVehicle(VehicleSpec spec, VehiclePart part, float q, float secs, float tMax = 3.0f * 3600.0f)
{
    VehicleFire v = BuildVehicleFire(spec, 9);
    float f[kVehicleParts] = {};
    f[static_cast<int>(part)] = q;
    while (v.t < tMax)
        StepVehicleFire(v, 1.0f, v.t < secs ? f : nullptr, true);
    return v;
}

struct Burn
{
    float flameEnd = -1.0f, done = -1.0f, peakFlameM = 0.0f, peakMW = 0.0f, earlyFlameM = 0.0f;
    float peakPoolMW = 0.0f, poolEnd = -1.0f, glowAt15 = 1.0f, shellAt15 = 1.0f, charAtEnd = 0.0f;
    float smokeMax = 0.0f;
};
Burn RunWreck(const WreckFuelSpec& spec, std::uint32_t seed, float tMax = 6.0f * 3600.0f,
              const VehicleFire* carried = nullptr)
{
    WreckFuel w = BuildWreckFuel(spec, seed, carried);
    const WreckTimeline tl; // no cook-off
    Burn b;
    while (w.t < tMax)
    {
        StepWreckFuel(w, 1.0f);
        const WreckState s = WreckFuelState(w, tl, 2.5f);
        b.peakFlameM = std::max(b.peakFlameM, s.bodyFlameM);
        b.peakMW = std::max(b.peakMW, s.bodyMW + s.poolMW);
        b.peakPoolMW = std::max(b.peakPoolMW, s.poolMW);
        b.smokeMax = std::max(b.smokeMax, s.smoke);
        if (w.t <= 300.0f)
            b.earlyFlameM = std::max(b.earlyFlameM, s.bodyFlameM);
        if (b.poolEnd < 0.0f && b.peakPoolMW > 0.0f && s.poolMW <= 0.0f)
            b.poolEnd = w.t;
        if (b.flameEnd < 0.0f && w.flameEndT >= 0.0f)
        {
            b.flameEnd = w.flameEndT;
            b.charAtEnd = s.charK;
        }
        if (b.flameEnd >= 0.0f && std::fabs(w.t - (b.flameEnd + 900.0f)) < 0.5f)
        {
            b.glowAt15 = s.glow;
            b.shellAt15 = s.shellGlow;
        }
        if (s.done)
        {
            b.done = w.t;
            break;
        }
    }
    return b;
}
} // namespace

TEST_CASE("Parked vehicle: tyres or canvas alone damage it and leave it drivable", "[firespread][heat][vehicle]")
{
    // untouched: nothing
    {
        const VehicleFire v = BuildVehicleFire(VehicleSpecOf(VehicleClass::Car), 3);
        const VehicleHeatDamage d = VehicleHeatDamageOf(v, false);
        CHECK(!d.any);
        CHECK(d.drivable);
        CHECK(d.wheels == 0.0f);
        CHECK(d.total == 0.0f);
    }
    // tyres lit and gone out (step 16: not kept at 20 kW/m2 for 30 s): the
    // wheels hit but under the 0.9 that stops it
    {
        const VehicleFire v = RunVehicle(VehicleSpecOf(VehicleClass::Car), VehiclePart::Tyres, 50.0f, 80.0f);
        REQUIRE(v.parts[static_cast<int>(VehiclePart::Tyres)].burnt);
        const VehicleHeatDamage d = VehicleHeatDamageOf(v, false);
        CHECK(d.any);
        CHECK(!d.wreck);
        CHECK(d.drivable);
        CHECK(d.wheels >= 0.35f); // scorched, holed: a third at once
        CHECK(d.wheels < 0.9f);
        CHECK(d.total > 0.05f);
        CHECK(d.total < 0.9f);
    }
    // a jeep's canvas flares, the seats hold: damaged, drivable
    {
        VehicleSpec jeep = VehicleSpecOf(VehicleClass::Jeep);
        jeep.canvasOnCabKwM2 = 15.0f;
        const VehicleFire v = RunVehicle(jeep, VehiclePart::Canvas, 40.0f, 20.0f);
        REQUIRE(v.parts[static_cast<int>(VehiclePart::Canvas)].burnt);
        const VehicleHeatDamage d = VehicleHeatDamageOf(v, false);
        CHECK(d.any);
        CHECK(d.drivable);
        CHECK(!d.wreck);
        CHECK(d.body > 0.2f);
        CHECK(d.wheels == 0.0f);
    }
    // the seats light: a wreck, not drivable
    {
        VehicleSpec jeep = VehicleSpecOf(VehicleClass::Jeep);
        jeep.canvasOnCabKwM2 = 35.0f;
        const VehicleFire v = RunVehicle(jeep, VehiclePart::Canvas, 40.0f, 20.0f);
        const VehicleHeatDamage d = VehicleHeatDamageOf(v, true);
        CHECK(d.wreck);
        CHECK(!d.drivable);
        CHECK(d.glassOut);
    }
    // the damage only grows as the part burns
    {
        VehicleFire v = BuildVehicleFire(VehicleSpecOf(VehicleClass::Car), 5);
        float f[kVehicleParts] = {};
        f[static_cast<int>(VehiclePart::Tyres)] = 50.0f;
        float last = 0.0f;
        bool grew = true;
        while (v.t < 1800.0f)
        {
            StepVehicleFire(v, 1.0f, v.t < 100.0f ? f : nullptr, true);
            const float w = VehicleHeatDamageOf(v, false).wheels;
            grew = grew && w >= last;
            last = w;
        }
        CHECK(grew);
    }
}

TEST_CASE("Wreck from its fuel: a car, a truck, armour", "[firespread][heat][vehicle]")
{
    // A car killed with 45 l in its tank: its spill's 3 to 6 m flames over the
    // first minutes, flaming over at 25 to 50 min, peak 3 to 9 MW.
    WreckFuelSpec car;
    car.cls = WreckClass::Car;
    car.fuelL = 45.0f;
    const Burn c = RunWreck(car, 7);
    CHECK(c.earlyFlameM >= 3.0f);
    CHECK(c.earlyFlameM <= 6.5f);
    CHECK(c.flameEnd / 60.0f >= 25.0f);
    CHECK(c.flameEnd / 60.0f <= 50.0f);
    CHECK(c.peakMW >= 3.0f);
    CHECK(c.peakMW <= 9.0f);
    CHECK(c.charAtEnd > 0.9f);
    CHECK(c.done > c.flameEnd);
    CHECK(c.done / 3600.0f <= 3.0f);
    // With its tank empty: no spill, a slow fire peaking later.
    WreckFuelSpec dry = car;
    dry.fuelL = 0.0f;
    const Burn d = RunWreck(dry, 7);
    CHECK(d.earlyFlameM < c.earlyFlameM);
    CHECK(d.flameEnd > 0.0f);
    // More fuel burns longer and higher at first; the inventory sets it.
    WreckFuelSpec full = car;
    full.fuelL = 70.0f;
    CHECK(RunWreck(full, 7).flameEnd >= c.flameEnd);
    // A truck (canvas, bed, six tyres, 200 l of diesel): 55 to 110 min.
    WreckFuelSpec truck;
    truck.cls = WreckClass::Truck;
    truck.fuelL = 200.0f;
    const Burn t = RunWreck(truck, 7);
    CHECK(t.flameEnd / 60.0f >= 55.0f);
    CHECK(t.flameEnd / 60.0f <= 110.0f);
    CHECK(t.earlyFlameM >= 3.0f);
    // Armour (700 l of diesel in its hull, its interior, its rubber): 1 to 3 h.
    WreckFuelSpec tank;
    tank.cls = WreckClass::Armour;
    tank.fuelL = 700.0f;
    const Burn a = RunWreck(tank, 7, 8.0f * 3600.0f);
    CHECK(a.flameEnd / 3600.0f >= 1.0f);
    CHECK(a.flameEnd / 3600.0f <= 3.0f);
    {
        // (faults fix05) killed by a weapon, its torn tank's diesel is alight
        // in its hull within kHullRiseSec: flames over its roof (2.5 to 3 m)
        // within 10 to 20 s, the 4 to 6 m its timeline gives by half a
        // minute (a fast t-squared growth kept it under 0.5 m for 90 s: no
        // flame after the M113's fireball in the final video)
        WreckFuel w = BuildWreckFuel(tank, 7);
        const WreckTimeline tl;
        float at10 = 0.0f, at30 = 0.0f;
        while (w.t < 30.0f)
        {
            StepWreckFuel(w, 0.5f);
            const float L = WreckFuelState(w, tl, 3.6f).bodyFlameM;
            if (std::fabs(w.t - 10.0f) < 0.25f)
                at10 = L;
            at30 = L;
        }
        INFO("armour flame at 10 s " << at10 << ", 30 s " << at30);
        CHECK(at10 >= 1.5f);
        CHECK(at30 >= 3.5f);
        CHECK(at30 <= 6.5f);
    }
    // A motorcycle: a small car's.
    WreckFuelSpec moto = car;
    moto.sizeK = 0.5f;
    moto.fuelL = 12.0f;
    const Burn m = RunWreck(moto, 7);
    CHECK(m.flameEnd < c.flameEnd);
    CHECK(m.peakFlameM < c.peakFlameM);
}

TEST_CASE("Wreck glow fades 10 to 15 min after its flames, armour's over an hour", "[firespread][heat][vehicle]")
{
    WreckFuelSpec car;
    car.fuelL = 40.0f;
    const Burn c = RunWreck(car, 3);
    CHECK(c.glowAt15 == Catch::Approx(0.0f).margin(1e-3));
    CHECK(c.shellAt15 == Catch::Approx(0.0f).margin(1e-3));
    WreckFuel w = BuildWreckFuel(car, 3);
    const WreckTimeline tl;
    while (w.flameEndT < 0.0f && w.t < 4.0f * 3600.0f)
        StepWreckFuel(w, 1.0f);
    REQUIRE(w.flameEndT > 0.0f);
    // just after its flames: a clear dull red
    StepWreckFuel(w, 30.0f);
    const WreckState s0 = WreckFuelState(w, tl, 2.5f);
    CHECK(s0.shellGlow > 0.3f);
    CHECK(s0.glow > 0.5f);
    CHECK(s0.bodyFlameM == 0.0f);
    CHECK(!s0.done);
    // armour holds its glow longer
    WreckFuelSpec arm;
    arm.cls = WreckClass::Armour;
    arm.fuelL = 300.0f;
    WreckFuel a = BuildWreckFuel(arm, 3);
    while (a.flameEndT < 0.0f && a.t < 8.0f * 3600.0f)
        StepWreckFuel(a, 2.0f);
    REQUIRE(a.flameEndT > 0.0f);
    for (int i = 0; i < 1800; ++i)
        StepWreckFuel(a, 1.0f);
    CHECK(WreckFuelState(a, tl, 4.0f).shellGlow > 0.02f);
}

TEST_CASE("Tanker: its load burns by its tank's breach", "[firespread][heat][vehicle]")
{
    // A fragment-holed ATZ-5 (5 m3): its load burns 1 to 2.5 h, a 20 to 100 MW leak pool
    // (a 22.5 mm hole 37 MW at first, a 35 mm one 90).
    WreckFuelSpec holed;
    holed.cls = WreckClass::Tanker;
    holed.fuelL = 150.0f;
    holed.loadL = 5000.0f;
    holed.breach = TankBreach::Holes;
    for (std::uint32_t seed = 1; seed <= 12; ++seed)
    {
        const WreckFuel w0 = BuildWreckFuel(holed, seed);
        CHECK(WreckLoadBurnS(w0) / 3600.0f >= 1.0f);
        CHECK(WreckLoadBurnS(w0) / 3600.0f <= 2.5f);
        const Burn b = RunWreck(holed, seed, 4.0f * 3600.0f);
        CHECK(b.poolEnd / 3600.0f >= 0.95f);
        CHECK(b.poolEnd / 3600.0f <= 2.6f);
        CHECK(b.peakPoolMW >= 20.0f);
        CHECK(b.peakPoolMW <= 100.0f);
        CHECK(b.flameEnd >= b.poolEnd);
    }
    // The hole decides: a bigger one drains sooner.
    WreckFuelSpec small = holed, big = holed;
    small.holeM = 0.0225f;
    big.holeM = 0.035f;
    CHECK(WreckLoadBurnS(BuildWreckFuel(small, 1)) > WreckLoadBurnS(BuildWreckFuel(big, 1)));
    // It leaked a while before it caught: less to burn.
    WreckFuelSpec late = holed;
    late.holeM = 0.027f;
    late.leakedS = 600.0f;
    WreckFuelSpec now = late;
    now.leakedS = 0.0f;
    CHECK(WreckLoadBurnS(BuildWreckFuel(late, 1)) < WreckLoadBurnS(BuildWreckFuel(now, 1)));
    // A part load (the game's 3000 l fuel truck) in the same tank: its head
    // lower, the same hole drains it sooner (27 mm: about 80 min, not 100).
    WreckFuelSpec part3 = now;
    part3.loadL = 3000.0f;
    const float t3 = WreckLoadBurnS(BuildWreckFuel(part3, 1)) / 60.0f;
    CHECK(t3 < WreckLoadBurnS(BuildWreckFuel(now, 1)) / 60.0f);
    CHECK(t3 >= 60.0f);
    CHECK(t3 <= 95.0f);
    // Ripped open: 100 to 300 MW, out in minutes (5 to 25).
    WreckFuelSpec ripped = holed;
    ripped.breach = TankBreach::Rupture;
    const Burn r = RunWreck(ripped, 4);
    CHECK(r.peakPoolMW >= 100.0f);
    CHECK(r.peakPoolMW <= 300.0f);
    CHECK(r.poolEnd / 60.0f >= 5.0f);
    CHECK(r.poolEnd / 60.0f <= 25.0f);
    // A smaller load burns out sooner.
    WreckFuelSpec part = ripped;
    part.loadL = 1000.0f;
    CHECK(RunWreck(part, 4).poolEnd < r.poolEnd);
    // A shut tank heated by its own truck's fire fails and burns its load.
    WreckFuelSpec shut = holed;
    shut.breach = TankBreach::Vent;
    WreckFuel v = BuildWreckFuel(shut, 2);
    while (v.t < 3600.0f)
        StepWreckFuel(v, 1.0f);
    CHECK(v.breach == TankBreach::Holes);
    CHECK(v.loadM3 < v.load0M3);
}

TEST_CASE("A wreck the fire made carries on from its parts", "[firespread][heat][vehicle]")
{
    // A jeep whose canvas lit its seats at about two minutes: no spill, no
    // fresh start; its vented tank joins later from its own clock.
    VehicleSpec jeep = VehicleSpecOf(VehicleClass::Jeep);
    jeep.canvasOnCabKwM2 = 35.0f;
    VehicleFire v = BuildVehicleFire(jeep, 9);
    float f[kVehicleParts] = {};
    f[static_cast<int>(VehiclePart::Canvas)] = 40.0f;
    while (!VehicleWrecked(v) && v.t < 600.0f)
        StepVehicleFire(v, 1.0f, f, true);
    REQUIRE(VehicleWrecked(v));
    WreckFuelSpec spec;
    spec.cls = WreckClass::Car;
    spec.canvasTop = true;
    spec.fuelL = 60.0f;
    spec.killed = false;
    WreckFuel w = BuildWreckFuel(spec, 9, &v);
    CHECK(w.spillM2 == 0.0f);
    CHECK(w.v.parts[static_cast<int>(VehiclePart::Canvas)].burnt ==
          v.parts[static_cast<int>(VehiclePart::Canvas)].burnt);
    CHECK(w.v.parts[static_cast<int>(VehiclePart::Cab)].burning);
    CHECK(w.v.t == v.t);
    const Burn b = RunWreck(spec, 9, 3.0f * 3600.0f, &v);
    CHECK(b.flameEnd / 60.0f >= 20.0f);
    CHECK(b.flameEnd / 60.0f <= 60.0f);
    // A weapon kill on a vehicle the fire already scorched lights its spill now.
    WreckFuelSpec shot = spec;
    shot.killed = true;
    WreckFuel ws = BuildWreckFuel(shot, 9, &v);
    CHECK(ws.v.parts[static_cast<int>(VehiclePart::Fuel)].burning);
}

TEST_CASE("Wreck fuel is deterministic", "[firespread][heat][vehicle]")
{
    WreckFuelSpec t;
    t.cls = WreckClass::Tanker;
    t.loadL = 4000.0f;
    t.fuelL = 100.0f;
    t.breach = TankBreach::Holes;
    WreckFuel a = BuildWreckFuel(t, 77), b = BuildWreckFuel(t, 77);
    CHECK(a.holeM == b.holeM);
    for (int i = 0; i < 600; ++i)
    {
        StepWreckFuel(a, 0.5f);
        StepWreckFuel(b, 0.5f);
    }
    CHECK(WreckFuelKw(a) == WreckFuelKw(b));
    CHECK(a.loadM3 == b.loadM3);
}

TEST_CASE("fire grow-in: a new tanker's pool flames grow in frame by frame, not in one frame",
          "[firespread][heat][vehicle]")
{
    // The world's loop (FireSpreadWorld.cpp UpdateWrecks): what it holds is
    // stepped every 0.5 s of its clock; between steps it is drawn stepped on
    // by the rest (WreckFuelStateAt). The X01 shot's call: a tanker ripped
    // open (its load on the ground at once), its own fuel burning, killed.
    constexpr float kStep = 0.5f, kFrame = 1.0f / 60.0f;
    for (const TankBreach breach : {TankBreach::Rupture, TankBreach::Holes})
        for (std::uint32_t seed = 1; seed <= 6; ++seed)
        {
            WreckFuelSpec spec;
            spec.cls = WreckClass::Tanker;
            spec.fuelL = 150.0f;
            spec.loadL = 5000.0f;
            spec.breach = breach;
            spec.killed = true;
            WreckFuel w = BuildWreckFuel(spec, seed);
            const WreckTimeline tl;
            float acc = 0.0f, prevPool = 0.0f, prevBody = 0.0f, maxJump = 0.0f, maxBodyJump = 0.0f, firstAt = -1.0f;
            float at05 = 0.0f, at15 = 0.0f, prevGrow = 0.0f;
            bool growMonotone = true;
            std::vector<float> pools;
            for (int f = 1; f <= static_cast<int>(4.0f / kFrame); ++f)
            {
                acc += kFrame;
                while (acc >= kStep)
                {
                    StepWreckFuel(w, kStep);
                    acc -= kStep;
                }
                const WreckState s = WreckFuelStateAt(w, acc, tl, 4.0f);
                const float tt = static_cast<float>(f) * kFrame;
                maxJump = std::max(maxJump, std::fabs(s.poolFlameM - prevPool));
                maxBodyJump = std::max(maxBodyJump, std::fabs(s.bodyFlameM - prevBody));
                if (firstAt < 0.0f && s.poolFlameM > 0.05f)
                    firstAt = tt;
                if (std::fabs(tt - 0.5f) < 0.5f * kFrame)
                    at05 = s.poolFlameM;
                if (std::fabs(tt - 1.5f) < 0.5f * kFrame)
                    at15 = s.poolFlameM;
                if (s.poolFlameM > 0.0f)
                {
                    growMonotone = growMonotone && s.poolGrow + 1e-6f >= prevGrow;
                    prevGrow = s.poolGrow;
                }
                prevPool = s.poolFlameM;
                prevBody = s.bodyFlameM;
                pools.push_back(s.poolFlameM);
            }
            const float full = ThomasPoolFlameM(std::sqrt(4.0f * std::max(w.poolPeakM2, 0.01f) / 3.14159265f));
            INFO("breach " << TankBreachName(breach) << " seed " << seed << " full " << full << " first " << firstAt
                           << " at0.5 " << at05 << " at1.5 " << at15 << " maxJump " << maxJump);
            CHECK(growMonotone);
            CHECK(maxBodyJump < 0.25f);
            if (breach == TankBreach::Rupture)
            {
                // ripped open: its flames show within the first quarter
                // second, small at first, rising to near full by 1.5 s; no
                // frame grows them more than 4 % of their full height (the old
                // 0.5 s steps jumped from nothing to a third, then most of it)
                CHECK(full >= 12.0f);
                CHECK(firstAt > 0.0f);
                CHECK(firstAt <= 0.25f);
                CHECK(at05 < 0.4f * full);
                CHECK(at15 >= 0.8f * full);
                CHECK(maxJump <= 0.04f * full);
            }
            else
                CHECK(maxJump <= 0.5f); // a leak pool grows over seconds: never a jump either
            // At a whole step the drawn state is that step's (no seam).
            WreckFuel a = BuildWreckFuel(spec, seed), b = a;
            StepWreckFuel(a, kStep);
            const WreckState sa = WreckFuelState(a, tl, 4.0f), sb = WreckFuelStateAt(b, kStep, tl, 4.0f);
            CHECK(sb.poolFlameM == Catch::Approx(sa.poolFlameM).margin(1e-4));
            CHECK(sb.bodyFlameM == Catch::Approx(sa.bodyFlameM).margin(1e-4));
            // The same clock draws the same (pause, saves, replays).
            WreckFuel c = BuildWreckFuel(spec, seed);
            StepWreckFuel(c, kStep);
            const WreckState s1 = WreckFuelStateAt(c, 0.3f, tl, 4.0f), s2 = WreckFuelStateAt(c, 0.3f, tl, 4.0f);
            CHECK(s1.poolFlameM == s2.poolFlameM);
            CHECK(s1.poolGrow == s2.poolGrow);
        }
}

TEST_CASE("fire grow-in: a growing pool's tongues brighten with it; the timeline's stay as they were",
          "[firespread][heat][vehicle]")
{
    WreckTimeline tl;
    tl.cls = WreckClass::Tanker;
    tl.poolFlameM = 16.0f;
    WreckDay day;
    WreckState s;
    s.poolFlameM = 16.0f;
    s.poolAreaM2 = 80.0f;
    ObjectFire full, young;
    WreckPoolFire(tl, s, day, 3.6f, 1.25f, full);
    s.poolGrow = 0.0f;
    s.poolFlameM = 0.5f;
    WreckPoolFire(tl, s, day, 3.6f, 1.25f, young);
    CHECK(full.heat == Catch::Approx(1.0f));
    CHECK(young.heat < 0.5f * full.heat);
    CHECK(young.heat > 0.0f);
    // the timeline's clock (heat off) never sets it: full brightness as before
    CHECK(WreckState{}.poolGrow == 1.0f);
}
