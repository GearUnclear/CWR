// The kaiju beam as an extreme heat source (FireHeat.hpp DoseHouseExtreme,
// HeatShadow::DoseBuildingNow; the owner, 2026-11-30: "the beam should
// represent a 99999 degrees object ... a house must blow up and burn"). A
// house its core touches takes a black body's radiance over the core's cross
// section: past its blast energy every room and the attic are flashed over at
// once (fully involved within kBlastFlameSec); a smaller dose flashes the room
// it entered, a smaller one still lights its contents. Ordinary fires never
// take the at-once path.
#include <Poseidon/World/Simulation/FireHeatWorld.hpp>
#include <Poseidon/World/Simulation/FireHouseState.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
House TwoFloorHouse()
{
    HouseSpec hs;
    hs.halfX = 5.0f;
    hs.halfZ = 4.0f;
    hs.wallM = 6.0f;
    hs.x = 321.0f;
    hs.z = 654.0f;
    return BuildHouse(hs, 4242u);
}

// The beam's dose: a core of radius r (m) dwelling dwell s.
float BeamDoseKJ(float r, float dwell)
{
    return BeamFluxKwM2() * 3.14159265f * r * r * dwell;
}

BuildingPhase PhaseNow(const House& h, float footD)
{
    BuildingTimeline drawn;
    drawn.glowSec = 600.0f;
    drawn.smokeSec = 900.0f;
    const float tb = HouseTb(h);
    const BuildingTimeline live = HouseLiveTimeline(h, BuildingKind::StoneHouse, drawn, tb, footD);
    return HousePhaseOf(h, BuildingKind::StoneHouse, tb, footD, live);
}
} // namespace

TEST_CASE("beam heat: the beam is a 99999 degree black body", "[firespread][heat][beamheat]")
{
    // sigma T^4 at 100272 K: about 5.7e9 kW/m2
    CHECK(BeamFluxKwM2() == Catch::Approx(5.67e-11 * std::pow(99999.0 + 273.15, 4.0)).epsilon(1e-3));
    CHECK(BeamFluxKwM2() > 5.0e9f);
    // the thinnest core (Dedushka's 0.42 m) for one tick: far past any house's blast energy
    House h = TwoFloorHouse();
    CHECK(BeamDoseKJ(0.42f, 0.1f) > 1000.0f * (HouseBlastEnergyKJ(h) + ZoneFlashoverEnergyKJ(h, 0)));
    // a room's flashover energy and a house's blast energy are ordinary sizes (MJ)
    CHECK(ZoneFlashoverEnergyKJ(h, 0) > 1.0e4f);
    CHECK(ZoneFlashoverEnergyKJ(h, 0) < 1.0e6f);
    CHECK(HouseBlastEnergyKJ(h) > 1.0e4f);
    CHECK(HouseBlastEnergyKJ(h) < 1.0e5f);
}

TEST_CASE("beam heat: a touched house blows out and is fully involved within a second", "[firespread][heat][beamheat]")
{
    House h = TwoFloorHouse();
    const float footD = 2.0f * std::sqrt(5.0f * 4.0f);
    StepHouse(h, 1.0f); // it stood a moment before
    const ExtremeDose d = DoseHouseExtreme(h, 1, BeamDoseKJ(0.42f, 0.1f));
    REQUIRE(d.blast);
    CHECK(d.zone == 1);
    CHECK(d.flashed == static_cast<int>(h.zones.size()));
    CHECK(d.fireballKg > 10.0f);
    CHECK(d.fireballKg < 200.0f);
    for (const HouseZone& z : h.zones)
    {
        CHECK(z.phase == ZonePhase::Flashed);
        CHECK(ZoneFlashedAtOnce(z));
        if (!z.attic)
        {
            CHECK(z.glass.out);
            CHECK(z.shutterGone);
        }
    }
    CHECK(h.firstFlameT >= 0.0f);
    CHECK(h.firstFlashT == Catch::Approx(h.firstFlameT));
    CHECK(h.roofOpenT >= 0.0f); // the blast blew the roof off ...
    CHECK(d.overKpa > 1000.0f * kBlastCollapseKpa);
    CHECK(d.collapse); // ... and the house falls in now (the lane's gutted shell)
    CHECK(h.collapseT >= 0.0f);
    // within kBlastFlameSec: every window flaming at full height, flames over
    // the open roof, black smoke pouring out
    for (int k = 0; k < 3; ++k)
        StepHouse(h, 0.5f);
    const BuildingPhase ph = PhaseNow(h, footD);
    CHECK(ph.flaming);
    CHECK(ph.windows == Catch::Approx(1.0f));
    CHECK(ph.windowM == Catch::Approx(WindowFlameHeight(1.0f, 1.2f)).margin(0.05f));
    CHECK(ph.topM > 3.0f);
    CHECK(ph.smoke > 0.9f);
    CHECK(ph.black > 0.9f);
    CHECK(HouseHrrKw(h) > 0.5f * 1000.0f * HouseCapacityMW(h));
    for (int zi = 0; zi < static_cast<int>(h.zones.size()); ++zi)
        if (!h.zones[static_cast<std::size_t>(zi)].attic)
            CHECK(HouseRoomFireAt(h, zi, HouseTb(h)).fire > 0.95f);
    CHECK(ph.collapsed);
    // and it burns on by its own laws in its shell until it burns out
    while (h.t < 6.0f * 3600.0f && h.outT < 0.0f)
        StepHouse(h, 1.0f);
    CHECK(h.outT - h.firstFlameT > 10.0f * 60.0f);
}

TEST_CASE("beam heat: a touched shed falls in and burns as a heap at once", "[firespread][heat][beamheat]")
{
    HouseSpec hs;
    hs.kind = HouseKind::Shed;
    hs.halfX = 3.45f;
    hs.halfZ = 3.25f;
    hs.wallM = 3.9f;
    House h = BuildHouse(hs, 77u);
    const ExtremeDose d = DoseHouseExtreme(h, 0, BeamDoseKJ(0.42f, 0.1f));
    REQUIRE(d.blast);
    CHECK(h.collapseT >= 0.0f);
    for (int k = 0; k < 3; ++k)
        StepHouse(h, 0.5f);
    BuildingTimeline drawn;
    const float footD = 2.0f * std::sqrt(3.45f * 3.25f);
    const float tb = HouseTb(h);
    const BuildingTimeline live = HouseLiveTimeline(h, BuildingKind::Shed, drawn, tb, footD);
    const BuildingPhase ph = HousePhaseOf(h, BuildingKind::Shed, tb, footD, live);
    CHECK(ph.flaming);
    CHECK(ph.collapsed);
    CHECK(ph.bodyM >= 3.0f);
}

TEST_CASE("beam heat: smaller doses flash one room, or light its contents", "[firespread][heat][beamheat]")
{
    House h = TwoFloorHouse();
    const float flash = ZoneFlashoverEnergyKJ(h, 0);
    const float blast = HouseBlastEnergyKJ(h);
    // past the room's flashover but short of bursting the house: the room it
    // entered flashed at once, the rest by its own laws later
    ExtremeDose d = DoseHouseExtreme(h, 0, flash + 0.5f * blast);
    CHECK_FALSE(d.blast);
    CHECK_FALSE(d.collapse);
    CHECK(d.flashed == 1);
    CHECK(h.zones[0].phase == ZonePhase::Flashed);
    CHECK(ZoneFlashedAtOnce(h.zones[0]));
    CHECK(h.roofOpenT < 0.0f);
    for (std::size_t k = 1; k < h.zones.size(); ++k)
        CHECK(h.zones[k].phase != ZonePhase::Flashed);
    // under flashover: its contents alight (fast), its glass out
    House c = TwoFloorHouse();
    d = DoseHouseExtreme(c, 0, 0.5f * ZoneFlashoverEnergyKJ(c, 0));
    CHECK(d.caught);
    CHECK(d.flashed == 0);
    CHECK(c.zones[0].glass.out);
    StepHouse(c, 1.0f);
    CHECK(c.zones[0].phase == ZonePhase::Growing);
    CHECK(c.zones[0].alpha == Catch::Approx(GrowthAlpha(Growth::Fast)));
}

TEST_CASE("beam heat: an ordinary fire never flashes at once", "[firespread][heat][beamheat]")
{
    // An ember start and a script's medium start run to their end: every zone
    // that flashed over grew to it (the look's 45 s window ramp stays theirs).
    for (int start = 0; start < 2; ++start)
    {
        House h = TwoFloorHouse();
        if (start == 0)
            IgniteHouseFromEmberOn(h, 99u, EmberBed::Bedding, 0);
        else
            IgniteZone(h, 0, Growth::Medium, 0.0f);
        int flashed = 0;
        while (h.t < 6.0f * 3600.0f && h.outT < 0.0f)
        {
            StepHouse(h, 1.0f);
            for (const HouseZone& z : h.zones)
            {
                CHECK_FALSE(ZoneFlashedAtOnce(z));
                if (z.flashT >= 0.0f)
                    ++flashed;
            }
        }
        CHECK(flashed > 0);
    }
}

TEST_CASE("beam heat: the receptor takes the dose and is lit at once", "[firespread][heat][beamheat]")
{
    HeatShadow h;
    std::vector<std::string> lines;
    h.SetSink([&](const std::string& l) { lines.push_back(l); });
    BuildingReceptorSpec s;
    s.index = 0;
    s.kind = BuildingKind::StoneHouse;
    s.name = "test_house";
    s.hx = s.hz = 4.0f;
    s.walls.hx = s.walls.hz = 4.0f;
    s.walls.measured = true;
    s.wallM = 6.0f;
    s.h = 9.0f;
    s.seed = 77u;
    const int house = h.AddBuilding(s);
    BuildingReceptorSpec f = s;
    f.index = 1;
    f.cx = 50.0f;
    f.kind = BuildingKind::Fence;
    f.hz = f.walls.hz = 0.1f;
    const int fence = h.AddBuilding(f);
    const int other = h.AddBuilding(
        [&]
        {
            BuildingReceptorSpec o = s;
            o.index = 2;
            o.cx = 12.0f;
            return o;
        }());
    ExtremeDose d;
    REQUIRE(h.DoseBuildingNow(house, BeamDoseKJ(1.6f, 0.1f), 2, 0, "beam", &d));
    CHECK(d.blast);
    const char* route = nullptr;
    REQUIRE(h.BuildingLit(house, &route));
    CHECK(std::string(route) == "beam");
    REQUIRE(h.HouseOf(house));
    CHECK(h.HouseOf(house)->firstFlashT >= 0.0f);
    REQUIRE(h.DoseBuildingNow(fence, BeamDoseKJ(1.6f, 0.1f), 0, 0, "beam"));
    CHECK(h.BuildingLit(fence));
    // its neighbour 12 m off took nothing from it
    CHECK_FALSE(h.BuildingLit(other));
    REQUIRE(h.HouseOf(other));
    CHECK(h.HouseOf(other)->firstFlameT < 0.0f);
    CHECK_FALSE(h.DoseBuildingNow(-1, 1.0e9f, 0, 0, "beam"));
}
