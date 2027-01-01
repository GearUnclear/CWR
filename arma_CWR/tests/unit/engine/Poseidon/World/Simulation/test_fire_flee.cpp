// (flee2) People and the fire, the second pass (FireBurn.hpp section 3): the
// strategic planner's field cost, the summed field's danger near a long
// front, the walled in's least-dose way (the black, staying, the dose law),
// refuges he can reach, and the frightened man's bearing.
#include <Poseidon/World/Simulation/FireBurn.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
// A grass head 2 m deep along x at z = zf from x0 to x1, its rings and the
// flame due ahead (north) for 90 s at rate.
void StampFront(HotMask& m, float x0, float x1, float zf, float flameM, float rate)
{
    for (float x = x0; x <= x1 + 1e-3f; x += 2.0f)
    {
        float danger = 0.0f, caution = 0.0f;
        PanelHotRings(flameM, danger, caution);
        m.StampDisc(x, zf, caution, HotClass::Caution);
        m.StampDisc(x, zf, danger, HotClass::Danger);
        m.StampDisc(x, zf, 1.0f, HotClass::Flame);
        if (rate > 0.0f)
            for (float d = 4.0f; d <= rate * kHotLookSec; d += 4.0f)
                m.StampEta(x, zf + d, d / rate);
    }
}
} // namespace

TEST_CASE("Flee2: the strategic field cost is the mean of its cells' cost, flame dear", "[firespread][burn][flee2]")
{
    HotMask m;
    m.Reset(0.0f, 0.0f, 195.0f, 195.0f);
    std::vector<float> f;
    int fx0 = 0, fz0 = 0, nfx = 0, nfz = 0;
    HotFieldMeans(m, 50.0f, f, fx0, fz0, nfx, nfz);
    REQUIRE(nfx == 4);
    REQUIRE(nfz == 4);
    CHECK(fx0 == 0);
    for (float v : f)
        CHECK(v == 1.0f); // a cool mask costs nothing
    // field (1, 1) all aflame, one flame cell in field (2, 1)
    for (float z = 52.0f; z < 100.0f; z += 4.0f)
        for (float x = 52.0f; x < 100.0f; x += 4.0f)
            m.SetCell(x, z, HotClass::Flame, 255);
    m.SetCell(110.0f, 60.0f, HotClass::Flame, 255);
    HotFieldMeans(m, 50.0f, f, fx0, fz0, nfx, nfz);
    const float all = f[1 * 4 + 1], one = f[1 * 4 + 2];
    // 144 of its 12.5 x 12.5 cells' share
    CHECK(all > 0.8f * kStratFlameCost);
    CHECK(one == Catch::Approx(1.0f + (kStratFlameCost - 1.0f) / 156.25f).margin(1e-3));
    CHECK(f[0] == 1.0f);
    // a danger ring costs its cells' factor
    HotMask d;
    d.Reset(0.0f, 0.0f, 49.0f, 49.0f);
    d.StampDisc(25.0f, 25.0f, 100.0f, HotClass::Danger);
    HotFieldMeans(d, 50.0f, f, fx0, fz0, nfx, nfz);
    CHECK(f[0] == Catch::Approx(1.0f + (kHotDangerCost - 1.0f) * 144.0f / 156.25f).margin(1e-3));
    // an empty mask: no fields
    HotMask e;
    HotFieldMeans(e, 50.0f, f, fx0, fz0, nfx, nfz);
    CHECK(f.empty());
    CHECK(nfx == 0);
}

TEST_CASE("Flee2: near a long front the summed flux raises the mask past one source's rings",
          "[firespread][burn][flee2]")
{
    CHECK(ClassOfFlux(1.0f) == HotClass::Cool);
    CHECK(ClassOfFlux(kHotCautionKwM2) == HotClass::Caution);
    CHECK(ClassOfFlux(6.9f) == HotClass::Caution);
    CHECK(ClassOfFlux(kHotDangerKwM2) == HotClass::Danger);
    // a 200 m front of 1 m flames at z = 0: one panel's danger ring is 4 m
    HotMask m;
    m.Reset(-150.0f, -60.0f, 150.0f, 60.0f);
    StampFront(m, -100.0f, 100.0f, 0.0f, 1.0f, 0.0f);
    const float px = 0.0f, pz = -9.0f;
    CHECK(m.ClassAt(px, pz) == HotClass::Caution);
    // the heat field's sum there, many panels' at once (as HeatField gives
    // it near a long front): over the danger line
    const float sum = 9.0f;
    REQUIRE(sum >= kHotDangerKwM2);
    m.Raise(px, pz, ClassOfFlux(sum));
    CHECK(m.ClassAt(px, pz) == HotClass::Danger);
    // never lowered
    m.Raise(0.0f, 0.0f, HotClass::Cool);
    CHECK(m.ClassAt(0.0f, 0.0f) == HotClass::Flame);
    // the path cost follows
    CHECK(m.CostAt(px, pz) == kHotDangerCost);
}

TEST_CASE("Flee2: the dose of a way out follows the burn ledger", "[firespread][burn][flee2]")
{
    BurnLedger now;
    const WalkDose none = WalkDoseOf(now, nullptr, 0, 0.5f, 1.0f, kStaySec);
    CHECK(none.damage == 0.0f);
    CHECK(none.bareTdu == 0.0f);
    // a 2 m flank crossing at 4 m/s (half a second in flame) and the black after
    const float flank[3] = {20.0f, kWalkFlameKwM2, 15.0f};
    const WalkDose cross = WalkDoseOf(now, flank, 3, 0.5f, 3.0f, kBlackStaySec);
    CHECK(cross.damage > 0.0f);
    CHECK(cross.damage < 0.5f); // survivable
    // ten seconds of flame kills
    std::vector<float> head(20, kWalkFlameKwM2);
    CHECK(WalkDoseOf(now, head.data(), 20, 0.5f, 0.0f, 0.0f).damage == Catch::Approx(1.0f));
    // the ledger itself is not touched
    CHECK(now.bare == 0.0f);
}

TEST_CASE("Flee2: walled in, he takes the thin edge into the black, not the deep head", "[firespread][burn][flee2]")
{
    // he stands at the origin on unburnt grass. North: a 2 m flame edge at
    // z = 10, black beyond. South: a 14 m deep head from z = -6 to -20, black
    // beyond. East and west: fuel all the way (no black in reach).
    HotMask m;
    m.Reset(-60.0f, -60.0f, 60.0f, 60.0f);
    for (float x = -60.0f; x <= 60.0f; x += 2.0f)
    {
        m.StampDisc(x, 10.0f, 1.0f, HotClass::Flame);
        for (float z = -6.0f; z >= -20.0f; z -= 2.0f)
            m.StampDisc(x, z, 1.0f, HotClass::Flame);
    }
    const HotGround ground = [](float, float z)
    { return z > 12.0f || z < -22.0f ? GroundKind::Black : GroundKind::Fuel; };
    BurnLedger now;
    const EscapeOption o = BestThroughBlack(m, 0.0f, 0.0f, now, 3.0f, nullptr, ground);
    REQUIRE(o.kind == EscapeKind::Black);
    CHECK(o.z > 12.0f);
    CHECK(o.flameM <= 4.0f);
    CHECK(o.dose.damage < 0.5f);
    // the north edge out of his reach (a fence): the south head is all that is left, and it is dear
    const HotReach noNorth = [](float, float z) { return z < 0.0f; };
    const EscapeOption s = BestThroughBlack(m, 0.0f, 0.0f, now, 3.0f, nullptr, ground, kBlackFluxLooks, noNorth);
    REQUIRE(s.kind == EscapeKind::Black);
    CHECK(s.z < -22.0f);
    CHECK(s.dose.damage > o.dose.damage);
    // no black anywhere: none
    const HotGround fuel = [](float, float) { return GroundKind::Fuel; };
    CHECK(BestThroughBlack(m, 0.0f, 0.0f, now, 3.0f, nullptr, fuel).kind == EscapeKind::None);
    // the field's flux, where looked at, stands in for the class's
    const HotFlux low = [](float, float) { return 2.0f; };
    const EscapeOption f = BestThroughBlack(m, 0.0f, 0.0f, now, 3.0f, low, ground);
    REQUIRE(f.kind == EscapeKind::Black);
    CHECK(f.dose.damage <= o.dose.damage);
}

TEST_CASE("Flee2: the least dose decides, staying on the black beats a crossing", "[firespread][burn][flee2]")
{
    BurnLedger now;
    EscapeOption opts[3];
    opts[0].kind = EscapeKind::Black;
    const float edge[2] = {kWalkFlameKwM2, 10.0f};
    opts[0].dose = WalkDoseOf(now, edge, 2, 0.67f, 3.0f, kBlackStaySec);
    opts[0].distM = 12.0f;
    opts[1].kind = EscapeKind::Stay;
    opts[1].dose = WalkDoseOf(now, nullptr, 0, 0.67f, 3.0f, kStaySec);
    opts[2].kind = EscapeKind::None; // left out
    CHECK(LeastDose(opts, 3) == 1);
    // two harmless ways: the shorter
    EscapeOption two[2];
    two[0].kind = EscapeKind::House;
    two[0].distM = 30.0f;
    two[1].kind = EscapeKind::Wall;
    two[1].distM = 10.0f;
    CHECK(LeastDose(two, 2) == 1);
    CHECK(LeastDose(two, 0) == -1);
}

TEST_CASE("Flee2: a refuge he cannot reach is passed over", "[firespread][burn][flee2]")
{
    HotMask m;
    m.Reset(-150.0f, -150.0f, 150.0f, 150.0f);
    StampFront(m, -20.0f, 20.0f, 0.0f, 2.0f, 0.5f);
    const HotRefuge plain = FindRefuge(m, 0.0f, 12.0f, 0.0f, 6.0f, 80.0f, 3.0f);
    REQUIRE(plain.found);
    // with every place reachable: the same refuge
    const HotReach any = [](float, float) { return true; };
    const HotRefuge same = FindRefuge(m, 0.0f, 12.0f, 0.0f, 6.0f, 80.0f, 3.0f, nullptr, any);
    REQUIRE(same.found);
    CHECK(same.x == plain.x);
    CHECK(same.z == plain.z);
    // a fence on his side of the best: the other flank
    const float side = plain.x;
    const HotReach fence = [side](float x, float) { return x * side < 0.0f; };
    const HotRefuge other = FindRefuge(m, 0.0f, 12.0f, 0.0f, 6.0f, 80.0f, 3.0f, nullptr, fence);
    REQUIRE(other.found);
    CHECK(other.x * side < 0.0f);
    // walled in by fences all round: none
    const HotReach none = [](float, float) { return false; };
    CHECK_FALSE(FindRefuge(m, 0.0f, 12.0f, 0.0f, 6.0f, 80.0f, 3.0f, nullptr, none).found);
}

TEST_CASE("Flee2: a frightened man runs from the flame, across the wind ahead of a head", "[firespread][burn][flee2]")
{
    float dx = 0.0f, dz = 0.0f;
    // the flame east of him, no wind: west
    PanicBearing(0.0f, 0.0f, 50.0f, 0.0f, 0.0f, 0.0f, dx, dz);
    CHECK(dx == Catch::Approx(-1.0f));
    // the flame south of him and the wind from the south (a head coming): not
    // straight north ahead of it, across to his side with a little downwind
    PanicBearing(5.0f, 0.0f, 0.0f, -50.0f, 0.0f, 6.0f, dx, dz);
    CHECK(std::fabs(dx) > 0.9f);
    CHECK(dz > 0.0f);
    CHECK(dz < 0.4f);
    // the flame beside the wind's line: straight away
    PanicBearing(0.0f, 0.0f, -50.0f, 0.0f, 0.0f, 6.0f, dx, dz);
    CHECK(dx == Catch::Approx(1.0f));
    // the nearest flame cell
    HotMask m;
    m.Reset(-100.0f, -100.0f, 100.0f, 100.0f);
    float fx = 0.0f, fz = 0.0f;
    CHECK_FALSE(NearestFlame(m, 0.0f, 0.0f, kPanicSeeM, fx, fz));
    m.SetCell(60.0f, 0.0f, HotClass::Flame, 255);
    m.SetCell(-30.0f, 0.0f, HotClass::Flame, 255);
    REQUIRE(NearestFlame(m, 0.0f, 0.0f, kPanicSeeM, fx, fz));
    CHECK(fx == Catch::Approx(-30.0f).margin(2.5f));
    CHECK_FALSE(NearestFlame(m, 0.0f, 0.0f, 20.0f, fx, fz));
}

TEST_CASE("Flee2: a cook-off wreck's lethal ground from the blast law", "[firespread][burn][flee2]")
{
    // an ammunition truck's 3 kg (half fragments): lethal to 30 to 45 m, a
    // wound to about 50 m; a 30 kg cluster farther; armour's HE nearer
    const CookZone truck = CookZoneOf(100.0f, 100.0f, 3.0f, 0.5f);
    CHECK(truck.dangerM > 30.0f);
    CHECK(truck.dangerM < 45.0f);
    CHECK(truck.cautionM > truck.dangerM);
    CHECK(truck.cautionM < 60.0f);
    const CookZone cluster = CookZoneOf(0.0f, 0.0f, 30.0f, 0.5f);
    CHECK(cluster.dangerM > truck.dangerM + 15.0f);
    CHECK(cluster.dangerM < 100.0f);
    CHECK(CookZoneOf(0.0f, 0.0f, 3.0f, 0.2f).dangerM < truck.dangerM);
    // the mask: danger inside, caution round it, cool beyond; a refuge only outside
    HotMask m;
    m.Reset(-50.0f, -50.0f, 250.0f, 250.0f);
    StampCookZone(m, truck);
    CHECK(m.ClassAt(100.0f, 100.0f + 0.8f * truck.dangerM) == HotClass::Danger);
    CHECK(m.ClassAt(100.0f, 100.0f + 0.5f * (truck.dangerM + truck.cautionM) + 2.0f) == HotClass::Caution);
    CHECK(m.ClassAt(100.0f, 100.0f + truck.cautionM + 8.0f) == HotClass::Cool);
    const HotRefuge r = FindRefuge(m, 100.0f, 110.0f, 0.0f, 0.0f, 120.0f, 3.0f);
    REQUIRE(r.found);
    CHECK(std::hypot(r.x - 100.0f, r.z - 100.0f) > truck.cautionM);
    // a leg from outside into its danger is refused; from inside, his way out is not
    CHECK(InCookDanger(truck, 100.0f, 110.0f));
    CHECK_FALSE(InCookDanger(truck, 100.0f, 100.0f + truck.dangerM + 1.0f));
    CHECK(CookSegmentEnters(truck, 0.0f, 100.0f, 200.0f, 100.0f));
    CHECK_FALSE(CookSegmentEnters(truck, 0.0f, 0.0f, 200.0f, 0.0f));
    CHECK_FALSE(CookSegmentEnters(truck, 100.0f, 110.0f, 100.0f, 200.0f));
    // the strategic fields round it cost the detour
    std::vector<float> f;
    int fx0 = 0, fz0 = 0, nfx = 0, nfz = 0;
    HotFieldMeans(m, 50.0f, f, fx0, fz0, nfx, nfz);
    const int i = 100 / 50 - fx0, j = 100 / 50 - fz0;
    CHECK(f[static_cast<std::size_t>(j * nfx + i)] > 3.0f);
}
