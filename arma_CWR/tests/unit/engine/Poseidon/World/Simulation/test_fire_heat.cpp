// Object fire physics (fire physics phase 0, OBJECTS-DESIGN.md B to D and
// Vehicles): flame helpers, glass, the compartment model's outcomes over
// seeds, Torricelli tank leaks and vehicle components.
#include <Poseidon/World/Simulation/FireHeat.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
// Runs a house to its end (or tMax s) at 1 s steps.
void RunHouse(House& h, float tMax = 6.0f * 3600.0f)
{
    while (h.t < tMax)
    {
        StepHouse(h, 1.0f);
        if (h.outT >= 0.0f)
            break;
    }
}

// A one-room house with its hidden features pinned (no shutters, doors shut).
House OneRoom(std::uint32_t seed = 1)
{
    HouseSpec s;
    s.halfX = 2.5f;
    s.halfZ = 2.0f;
    s.wallM = 3.0f;
    House h = BuildHouse(s, seed);
    h.f.shutters = false;
    h.f.openWindow = false;
    h.f.frontDoorOpen = false;
    for (HouseZone& z : h.zones)
    {
        z.shutterGone = true;
        z.glass = GlassPane{};
    }
    h.zones[0].windows = 1; // the consult's check room: one 1.0 x 1.2 m window
    return h;
}

float Quantile(std::vector<float> v, float q)
{
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(q * static_cast<float>(v.size() - 1))];
}
} // namespace

TEST_CASE("Flame helpers: Heskestad, Mudan, window flames, flashover", "[firespread][heat]")
{
    // 20 MW over an 8 m roof opening: a flame of about 4 m.
    CHECK(HeskestadFlameHeight(20000.0f, 8.0f) == Catch::Approx(4.2f).margin(0.2f));
    CHECK(HeskestadFlameHeight(10.0f, 3.0f) == 0.0f);
    CHECK(PoolEmissive(0.0f) == Catch::Approx(140.0f));
    CHECK(PoolEmissive(3.7f) ==
          Catch::Approx(140.0f * std::exp(-0.444f) + 20.0f * (1.0f - std::exp(-0.444f))).margin(0.01));
    CHECK(PoolEmissive(100.0f) == Catch::Approx(20.0f).margin(0.1f));
    // A 1.0 x 1.2 m window: flashover at 750 A sqrt(H) = 986 kW, 2 MW after, a 1.9 m flame out of it.
    const float ah = 1.2f * std::sqrt(1.2f);
    CHECK(FlashoverKw(ah) == Catch::Approx(986.0f).margin(1.0f));
    CHECK(VentLimitedKw(ah) == Catch::Approx(1972.0f).margin(2.0f));
    CHECK(WindowFlameHeight(1.0f, 1.2f) == Catch::Approx(1.9f).margin(0.05f));
    // Grass flame at 1100 K, deep: sigma T^4 = 83 kW/m2.
    CHECK(FlameEmissive(1100.0f, 100.0f) == Catch::Approx(83.0f).margin(0.5f));
    // A sheet leaning toward a near element gives more (the design's
    // approximation: shorter, but closer); at 4 m it no longer does.
    CHECK(FlameSheetFlux(66.0f, 8.0f, 2.5f, 0.9f, 2.0f, 0.3f) >
          1.2f * FlameSheetFlux(66.0f, 8.0f, 2.5f, 0.0f, 2.0f, 0.3f));
    CHECK(ThickSustains(15.0f, false, false, 0.0f));
    CHECK(!ThickSustains(40.0f, false, false, 5.0f));
    CHECK(ThickSustains(40.0f, true, false, 5.0f));
}

TEST_CASE("Glass cracks and falls from outside flux, or from the room's heat", "[firespread][heat]")
{
    GlassPane a;
    int t = 0;
    for (; t < 600 && !a.out; ++t)
        StepGlass(a, 20.0f, 0.0f, 0.0f, 1.0f);
    CHECK(a.cracked); // cracks in 75 s at 20 kW/m2 ...
    CHECK(!a.out);    // ... but 20 is under fallout's 25
    GlassPane b;
    for (t = 0; t < 600 && !b.out; ++t)
        StepGlass(b, 50.0f, 0.0f, 0.0f, 1.0f);
    CHECK(t == 240); // 6000 / (50 - 25)
    GlassPane c;
    for (t = 0; t < 600 && !c.out; ++t)
        StepGlass(c, 0.0f, 620.0f, 1000.0f, 1.0f); // 0.62 of flashover
    CHECK(t == 30);
    GlassPane d;
    for (t = 0; t < 600 && !d.out; ++t)
        StepGlass(d, 0.0f, 500.0f, 1000.0f, 1.0f);
    CHECK(!d.out);
}

TEST_CASE("A room flashes over, spreads and burns out from its fuel", "[firespread][heat]")
{
    // Slow growth with one 1.0 x 1.2 m window: flashover at 9.6 min.
    House h = OneRoom();
    REQUIRE(h.zones.size() == 2u); // the room and the attic
    CHECK(h.zones[0].windows == 1);
    IgniteZone(h, 0, Growth::Slow, 0.0f);
    while (h.firstFlashT < 0.0f && h.t < 3600.0f)
        StepHouse(h, 1.0f);
    CHECK((h.firstFlashT - h.firstFlameT) / 60.0f == Catch::Approx(9.6f).margin(0.3f));
    // After it: about 2 MW through the window.
    for (int i = 0; i < 60; ++i)
        StepHouse(h, 1.0f);
    CHECK(h.zones[0].q == Catch::Approx(1972.0f).margin(30.0f));
    CHECK(ZoneWindowFlameM(h, 0) == Catch::Approx(1.9f).margin(0.05f));

    // A closed room with no opening is held at 0.7 of flashover and smoulders out.
    House c = OneRoom();
    c.zones[0].windows = 0;
    IgniteZone(c, 0, Growth::Medium, 0.0f);
    RunHouse(c);
    CHECK(c.zones[0].stalled);
    CHECK(c.firstFlashT < 0.0f);
    CHECK(c.zones[0].fuelMJ > 0.9f * c.zones[0].fuel0MJ);

    // Through an open door the next room's contents light in 10 to 25 s and it
    // flashes 3 to 5 min after the first.
    HouseSpec two;
    two.halfX = 5.0f;
    two.halfZ = 2.0f;
    two.wallM = 3.0f;
    House r = BuildHouse(two, 3);
    REQUIRE(r.roomsPerFloor == 2);
    r.f.innerDoorsOpen = true;
    for (HouseZone& z : r.zones)
        z.shutterGone = true;
    IgniteZone(r, 0, Growth::Medium, 0.0f);
    while (r.zones[1].flashT < 0.0f && r.t < 7200.0f)
        StepHouse(r, 1.0f);
    const float lit = r.zones[1].firstFlameT - r.zones[0].flashT;
    CHECK(lit >= 8.0f);
    CHECK(lit <= 30.0f);
    const float flash2 = (r.zones[1].flashT - r.zones[0].flashT) / 60.0f;
    CHECK(flash2 >= 3.0f);
    CHECK(flash2 <= 6.0f);
}

TEST_CASE("Stone houses collapse 40 to 75 min after the first flame inside", "[firespread][heat]")
{
    // Ember starts (smoulder, then slow growth) over 200 house positions of
    // one and two floors: hidden features fixed by position, draws by seed.
    for (float wall : {3.5f, 6.0f})
    {
        std::vector<float> collapse, out;
        float peakMax = 0.0f;
        for (int i = 0; i < 200; ++i)
        {
            HouseSpec s;
            s.wallM = wall;
            s.x = 13.7f * static_cast<float>(i);
            s.z = 7.1f * static_cast<float>(i % 17);
            House h = BuildHouse(s, 1000u + static_cast<std::uint32_t>(i));
            IgniteHouseFromEmber(h, 77u + static_cast<std::uint32_t>(i));
            float peak = 0.0f;
            while (h.t < 6.0f * 3600.0f && h.outT < 0.0f)
            {
                StepHouse(h, 1.0f);
                peak = std::max(peak, HouseHrrKw(h));
            }
            REQUIRE(h.collapseT >= 0.0f);
            REQUIRE(h.firstFlameT >= 300.0f); // the smoulder came first (5 to 40 min)
            collapse.push_back((h.collapseT - h.firstFlameT) / 60.0f);
            out.push_back((h.outT - h.firstFlameT) / 3600.0f);
            peakMax = std::max(peakMax, peak);
        }
        int inside = 0;
        for (float c : collapse)
            inside += (c >= 40.0f && c <= 75.0f) ? 1 : 0;
        UNSCOPED_INFO("walls " << wall << " m: collapse p10 " << Quantile(collapse, 0.1f) << " median "
                               << Quantile(collapse, 0.5f) << " p90 " << Quantile(collapse, 0.9f) << " min, in 40..75: "
                               << inside << " of 200; out median " << Quantile(out, 0.5f) << " h");
        CHECK(inside >= 150); // three in four; the long tail is lath and plaster and shutters
        CHECK(Quantile(collapse, 0.5f) >= 45.0f);
        CHECK(Quantile(collapse, 0.5f) <= 65.0f);
        CHECK(Quantile(collapse, 0.0f) >= 30.0f);
        CHECK(Quantile(collapse, 1.0f) <= 120.0f);
        // The house flames out at 1.5 to 3 h (median; a one-floor house a little
        // sooner), peaking at tens of MW.
        CHECK(Quantile(out, 0.5f) >= 1.25f);
        CHECK(Quantile(out, 0.5f) <= 3.0f);
        CHECK(peakMax > 15000.0f);
        CHECK(peakMax < 55000.0f);
    }
    // The same position gives the same house every game; another position may not.
    HouseSpec p;
    p.x = 1234.5f;
    p.z = 987.0f;
    const HouseFeatures f1 = HouseFeaturesAt(p), f2 = HouseFeaturesAt(p);
    CHECK(f1.ceiling == f2.ceiling);
    CHECK(f1.shutters == f2.shutters);
    CHECK(f1.boardMm == f2.boardMm);
    int differ = 0;
    for (int i = 0; i < 20; ++i)
    {
        HouseSpec q = p;
        q.x += 10.0f * static_cast<float>(i + 1);
        differ += HouseFeaturesAt(q).boardMm != f1.boardMm ? 1 : 0;
    }
    CHECK(differ > 15);
}

TEST_CASE("A shed is involved in minutes, falls in and burns out", "[firespread][heat]")
{
    HouseSpec s;
    s.kind = HouseKind::Shed;
    s.halfX = 2.0f;
    s.halfZ = 1.5f;
    s.wallM = 2.5f;
    House h = BuildHouse(s, 5);
    IgniteZone(h, 0, Growth::Fast, 0.0f);
    RunHouse(h);
    CHECK(h.firstFlashT / 60.0f >= 2.0f);
    CHECK(h.firstFlashT / 60.0f <= 5.0f);
    CHECK(h.collapseT / 60.0f >= 10.0f);
    CHECK(h.collapseT / 60.0f <= 20.0f);
    CHECK(h.outT / 60.0f >= 30.0f);
    CHECK(h.outT / 60.0f <= 42.0f);
}

TEST_CASE("Tankers leak by Torricelli: burn time by hole size", "[firespread][heat]")
{
    const FuelTankSpec atz; // 5 m3, 4.4 m2 plan, 1.15 m head
    // The consult's table: t = 3.5 / a s.
    CHECK(TankDrainS(atz, 0.020f) / 3600.0f == Catch::Approx(3.1f).margin(0.1f));
    CHECK(TankDrainS(atz, 0.025f) / 3600.0f == Catch::Approx(2.0f).margin(0.05f));
    CHECK(TankDrainS(atz, 0.030f) / 3600.0f == Catch::Approx(1.4f).margin(0.05f));
    CHECK(TankDrainS(atz, 0.040f) / 60.0f == Catch::Approx(46.0f).margin(2.0f));
    CHECK(TankDrainS(atz, 0.100f) / 60.0f == Catch::Approx(7.4f).margin(0.5f)); // a big gash: minutes
    // Every drawn fragment hole burns 1 to 2.5 h (the owner's range).
    for (int i = 0; i < 200; ++i)
    {
        const float u1 = (static_cast<float>(i) + 0.5f) / 200.0f;
        const float u2 = std::fmod(0.618f * static_cast<float>(i), 1.0f);
        const float hours = TankDrainS(atz, FragmentHoleDiameterM(u1, u2)) / 3600.0f;
        CHECK(hours >= 1.0f);
        CHECK(hours <= 2.5f);
    }
    CHECK(EquivalentHoleDiameterM(0.012f, 6) == Catch::Approx(0.0294f).margin(1e-4)); // six 12 mm holes: one 29 mm
    // A rupture's pool of 60 to 110 m2 burns out in 10 to 20 min at 100 to 300 MW.
    CHECK(RuptureBurnS(atz, 60.0f) / 60.0f == Catch::Approx(18.5f).margin(0.5f));
    CHECK(RuptureBurnS(atz, 110.0f) / 60.0f == Catch::Approx(10.1f).margin(0.5f));
    CHECK(PoolHrrKw(LiquidFuel::Petrol, 85.0f) / 1000.0f > 100.0f);
    CHECK(PoolHrrKw(LiquidFuel::Petrol, 85.0f) / 1000.0f < 300.0f);
    // A 20 mm hole's leak pool: 11 to 13 m2, 25 to 30 MW at first, shrinking as the head falls.
    const float a0 = LeakPoolAreaM2(atz, 0.020f, 0.0f);
    CHECK(a0 == Catch::Approx(12.0f).margin(1.0f));
    CHECK(PoolHrrKw(atz.fuel, a0) / 1000.0f == Catch::Approx(29.0f).margin(3.0f));
    CHECK(LeakPoolAreaM2(atz, 0.020f, 3600.0f) < a0);
    CHECK(TankHeadAt(atz, 0.020f, TankDrainS(atz, 0.020f)) == 0.0f);
    // Total flow over the drain equals the load.
    double v = 0.0;
    const float tEnd = TankDrainS(atz, 0.030f);
    for (float t = 0.5f; t < tEnd; t += 1.0f)
        v += TankFlowM3s(0.030f, TankHeadAt(atz, 0.030f, t));
    CHECK(v == Catch::Approx(5.0).epsilon(0.01));
    // A hole above the bottom drains only to its own height.
    CHECK(TankDrainS(atz, 0.030f, 0.5f) < tEnd);
    // Diesel burns slower and smaller.
    CHECK(PoolHrrKw(LiquidFuel::Diesel, 10.0f) < PoolHrrKw(LiquidFuel::Petrol, 10.0f));
}

TEST_CASE("Vehicles burn by component; tyres or canvas alone leave them drivable", "[firespread][heat]")
{
    const auto run = [](VehicleSpec spec, VehiclePart part, float q, float secs, float tMax = 3.0f * 3600.0f)
    {
        VehicleFire v = BuildVehicleFire(spec, 9);
        float f[kVehicleParts] = {};
        f[static_cast<int>(part)] = q;
        while (v.t < tMax)
            StepVehicleFire(v, 1.0f, v.t < secs ? f : nullptr, true);
        return v;
    };
    // Tyres alone (a wheel arch in a passing head): lit, not kept burning
    // (step 16: out within 10 s without 30 s of 20 kW/m2), damaged, drivable.
    const VehicleFire tyres = run(VehicleSpecOf(VehicleClass::Car), VehiclePart::Tyres, 50.0f, 80.0f);
    CHECK(tyres.parts[static_cast<int>(VehiclePart::Tyres)].burnt);
    CHECK(tyres.parts[static_cast<int>(VehiclePart::Tyres)].fuelMJ >
          0.9f * tyres.parts[static_cast<int>(VehiclePart::Tyres)].fuel0MJ);
    CHECK(VehicleDamaged(tyres));
    CHECK(!VehicleWrecked(tyres));
    // Kept burning (a sustained source on them): the hose joints fail and the
    // fuel joins (the p16 consult: about 90 s at 60 kW/m2): a wreck.
    const VehicleFire kept = run(VehicleSpecOf(VehicleClass::Car), VehiclePart::Tyres, 50.0f, 100.0f);
    CHECK(VehicleWrecked(kept));
    // A jeep's canvas flares; with little flux on the seats the cab holds.
    VehicleSpec jeep = VehicleSpecOf(VehicleClass::Jeep);
    REQUIRE(jeep.canvas);
    jeep.canvasOnCabKwM2 = 15.0f;
    const VehicleFire canvas = run(jeep, VehiclePart::Canvas, 40.0f, 20.0f);
    CHECK(canvas.parts[static_cast<int>(VehiclePart::Canvas)].burnt);
    CHECK(!VehicleWrecked(canvas));
    // With more the seats light and it is a wreck.
    jeep.canvasOnCabKwM2 = 35.0f;
    const VehicleFire cab = run(jeep, VehiclePart::Canvas, 40.0f, 20.0f);
    CHECK(VehicleWrecked(cab));
    CHECK(cab.parts[static_cast<int>(VehiclePart::Cab)].igniteT < 120.0f);
    // (step 16) A car parked on burning grass: its grass pad flames for its
    // length over the front's rate plus 7 s, its hose joints hold: scorched,
    // not a wreck.
    VehicleSpec field = VehicleSpecOf(VehicleClass::Car);
    field.litterUnder = true;
    const VehicleFire under = run(field, VehiclePart::Underbody, 90.0f, 10.0f);
    CHECK(under.parts[static_cast<int>(VehiclePart::Underbody)].burnt);
    CHECK(under.parts[static_cast<int>(VehiclePart::Underbody)].fuel0MJ == Catch::Approx(10.8f).epsilon(0.02));
    CHECK(under.underbodyFireS < 30.0f);
    CHECK(!VehicleWrecked(under));
    // With a debris pad under it (kDebrisPadShare of vehicles): minutes of
    // flame, the hose joints fail, the fuel joins: a wreck.
    field.debrisShare = 1.0f;
    const VehicleFire debris = run(field, VehiclePart::Underbody, 90.0f, 10.0f);
    REQUIRE(debris.debris);
    CHECK(VehicleWrecked(debris));
    const float fuelAt = debris.parts[static_cast<int>(VehiclePart::Fuel)].igniteT;
    CHECK(fuelAt >= 60.0f);
    CHECK(fuelAt <= 330.0f);
    // A burning car: peak 2 to 5 MW, flames down to 100 kW at 35 to 50 min.
    {
        VehicleFire v = BuildVehicleFire(VehicleSpecOf(VehicleClass::Car), 4);
        float f[kVehicleParts] = {};
        f[static_cast<int>(VehiclePart::Cab)] = 40.0f;
        float peak = 0.0f, end = -1.0f;
        while (v.t < 3.0f * 3600.0f)
        {
            StepVehicleFire(v, 1.0f, v.t < 60.0f ? f : nullptr, true);
            const float q = VehicleHrrKw(v);
            peak = std::max(peak, q);
            if (peak > 1000.0f && q < 100.0f && end < 0.0f)
                end = v.t;
        }
        CHECK(peak > 2000.0f);
        CHECK(peak < 5000.0f);
        CHECK(end / 60.0f >= 35.0f);
        CHECK(end / 60.0f <= 50.0f);
        const VehiclePartState& t = v.parts[static_cast<int>(VehiclePart::Tyres)];
        CHECK(t.igniteT / 60.0f >= 2.0f); // tyres catch at 2 to 8 min from the cab's flux (+ a little)
        CHECK(t.igniteT / 60.0f <= 10.0f);
    }
    // An Ural: flaming 60 to 90 min.
    {
        VehicleFire v = BuildVehicleFire(VehicleSpecOf(VehicleClass::Truck), 4);
        float f[kVehicleParts] = {};
        f[static_cast<int>(VehiclePart::Cab)] = 40.0f;
        float peak = 0.0f, end = -1.0f;
        while (v.t < 4.0f * 3600.0f)
        {
            StepVehicleFire(v, 1.0f, v.t < 60.0f ? f : nullptr, true);
            const float q = VehicleHrrKw(v);
            peak = std::max(peak, q);
            if (peak > 1000.0f && q < 100.0f && end < 0.0f)
                end = v.t;
        }
        CHECK(end / 60.0f >= 60.0f);
        CHECK(end / 60.0f <= 95.0f);
        CHECK(v.parts[static_cast<int>(VehiclePart::Bed)].burnt);
    }
    // Drawn canvas flux: deterministic per seed; (step 16) on about half the
    // tops (they fall in) 30 to 40, else 0.
    const VehicleFire a = BuildVehicleFire(VehicleSpecOf(VehicleClass::Jeep), 11);
    const VehicleFire b = BuildVehicleFire(VehicleSpecOf(VehicleClass::Jeep), 11);
    CHECK(a.spec.canvasOnCabKwM2 == b.spec.canvasOnCabKwM2);
    int fall = 0;
    for (std::uint32_t seed = 1; seed <= 200; ++seed)
    {
        const float c = BuildVehicleFire(VehicleSpecOf(VehicleClass::Jeep), seed).spec.canvasOnCabKwM2;
        CHECK((c == 0.0f || (c >= 30.0f && c <= 40.0f)));
        fall += c > 0.0f;
    }
    CHECK(fall > 70);
    CHECK(fall < 130);
}

TEST_CASE("Vehicles in a passing grass front (step 16, the p16 consult)", "[firespread][heat][vehicle]")
{
    const auto step = [](VehicleFire& v, int part, float q, bool contact, float secs)
    {
        float f[kVehicleParts] = {};
        bool pp[kVehicleParts] = {};
        f[part] = q;
        pp[part] = contact;
        for (float t = 0.0f; t < secs; t += 0.5f)
            StepVehicleFire(v, 0.5f, f, contact, pp);
    };
    const int cv = static_cast<int>(VehiclePart::Canvas), ty = static_cast<int>(VehiclePart::Tyres);
    // A jeep's untreated canvas: 25 kW/m2 of radiation for 20 s does not
    // light it (autoignition q_cr 28); 25 kW/m2 of flame touching it does.
    {
        VehicleFire v = BuildVehicleFire(VehicleSpecOf(VehicleClass::Jeep), 3);
        REQUIRE(!v.canvasTreated);
        step(v, cv, 25.0f, false, 20.0f);
        CHECK(!v.parts[cv].burning);
        VehicleFire w = BuildVehicleFire(VehicleSpecOf(VehicleClass::Jeep), 3);
        step(w, cv, 25.0f, true, 20.0f);
        CHECK(w.parts[cv].burning);
    }
    // A treated canvas (400 kJ/m2 over 20): 90 kW/m2 of flame for 5 s does
    // not light it, 7 s does (the consult: marginal on the worst day); it
    // goes out within 5 s once the flame has passed.
    {
        VehicleSpec s = VehicleSpecOf(VehicleClass::Jeep);
        s.canvasTreatedShare = 1.0f;
        s.canvasOnCabKwM2 = 0.0f;
        VehicleFire v = BuildVehicleFire(s, 3);
        REQUIRE(v.canvasTreated);
        step(v, cv, 90.0f, true, 5.0f);
        CHECK(!v.parts[cv].burning);
        step(v, cv, 90.0f, true, 2.0f);
        REQUIRE(v.parts[cv].burning);
        step(v, cv, 0.0f, false, 10.0f);
        CHECK(!v.parts[cv].burning);
        CHECK(v.parts[cv].burnt);
        CHECK(v.parts[cv].fuelMJ > 0.5f * v.parts[cv].fuel0MJ); // a hole, not the whole top
        CHECK(!VehicleWrecked(v));
    }
    // Tyres: 85 kW/m2 of grass flame for 7 s does not light them; lit, they
    // go out without a sustained source.
    {
        VehicleFire v = BuildVehicleFire(VehicleSpecOf(VehicleClass::Car), 3);
        step(v, ty, 85.0f, true, 7.0f);
        CHECK(!v.parts[ty].burning);
        CHECK(!v.parts[ty].burnt);
    }
    // The grass pad's hose dose stays far under the joints' 4000 kJ/m2.
    {
        VehicleSpec s = VehicleSpecOf(VehicleClass::Jeep);
        s.litterUnder = true;
        s.padRosMps = 0.28f;
        VehicleFire v = BuildVehicleFire(s, 3);
        REQUIRE(!v.debris);
        const int ub = static_cast<int>(VehiclePart::Underbody);
        step(v, ub, 70.0f, true, 10.0f);
        float f[kVehicleParts] = {};
        for (float t = 0.0f; t < 600.0f; t += 0.5f)
            StepVehicleFire(v, 0.5f, f, false, nullptr);
        CHECK(v.parts[ub].burnt);
        CHECK(v.hose.acc < 0.5f * kHoseThreshold);
        CHECK(!v.parts[static_cast<int>(VehiclePart::Fuel)].burning);
        CHECK(!VehicleWrecked(v));
    }
    // A truck's wooden bed lit by a passing flame (90 kW/m2 for 7 s) goes out
    // (solid wood under 30 kW/m2); it is not a wreck.
    {
        VehicleSpec s = VehicleSpecOf(VehicleClass::Truck);
        s.canvasOnCabKwM2 = 0.0f;
        VehicleFire v = BuildVehicleFire(s, 3);
        const int bd = static_cast<int>(VehiclePart::Bed);
        step(v, bd, 90.0f, true, 7.0f);
        REQUIRE((v.parts[bd].burning || v.parts[bd].burnt));
        step(v, bd, 0.0f, false, 60.0f);
        CHECK(!v.parts[bd].burning);
        CHECK(v.parts[bd].fuelMJ > 0.9f * v.parts[bd].fuel0MJ);
        CHECK(!VehicleWrecked(v));
    }
    // A diesel truck's joints take twice the dose.
    {
        VehicleSpec s = VehicleSpecOf(VehicleClass::Truck);
        s.fuel = LiquidFuel::Diesel;
        s.litterUnder = true;
        s.debrisShare = 1.0f;
        VehicleSpec p = s;
        p.fuel = LiquidFuel::Petrol;
        VehicleFire d = BuildVehicleFire(s, 3), g = BuildVehicleFire(p, 3);
        const int ub = static_cast<int>(VehiclePart::Underbody), fu = static_cast<int>(VehiclePart::Fuel);
        step(d, ub, 70.0f, true, 10.0f);
        step(g, ub, 70.0f, true, 10.0f);
        float f[kVehicleParts] = {};
        while (g.parts[fu].igniteT < 0.0f && g.t < 1200.0f)
            StepVehicleFire(g, 0.5f, f, false, nullptr);
        while (d.parts[fu].igniteT < 0.0f && d.t < 1200.0f)
            StepVehicleFire(d, 0.5f, f, false, nullptr);
        INFO("fuel joins: petrol " << g.parts[fu].igniteT << " s, diesel " << d.parts[fu].igniteT << " s");
        CHECK(g.parts[fu].igniteT > 0.0f);
        CHECK((d.parts[fu].igniteT < 0.0f || d.parts[fu].igniteT > g.parts[fu].igniteT));
    }
}
