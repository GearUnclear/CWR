// The heat field in shadow mode (fire physics phase 0, step 4: FireHeatWorld):
// a cell's flame read at a sim time, its flame panel, the object fires as
// sources, and the receptors (a house's walls, a jeep, a bush) stepping their
// ledgers and logging the moment they would ignite; order independence,
// determinism and cost.
#include <Poseidon/World/Simulation/FireHeatWorld.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
Cell BurningCell()
{
    Cell c;
    c.state = CellState::Burning;
    c.model = 1;
    c.entryTime = 9.8f;
    c.igniteTime = 10.0f;
    c.centreTime = 14.0f;
    c.flameSec = 30.0f;
    c.flameM = 2.0f;
    c.intensityKwM = 1000.0f;
    c.crossSec = 8.0f;
    c.frontX = 1.0f;
    c.frontZ = 0.0f;
    c.rateMps = 1.0f;
    return c;
}

// A straight line of grass panels along z at x, facing +x, leaning toward +x
// (a worst-day head coming at a west wall).
void AddPanelLine(HeatShadow& h, float x, float z0, float z1, float flameM, float tiltRad, bool reverse = false)
{
    std::vector<HeatSource> v;
    std::uint32_t id = 1;
    for (float z = z0; z <= z1; z += 8.0f)
    {
        HeatSource s;
        s.id = id++;
        s.kind = HeatSourceKind::Panel;
        s.x = x;
        s.z = z;
        s.widthM = 8.0f;
        s.flameM = flameM;
        s.depthM = 2.6f;
        s.faceX = 1.0f;
        LeanAxis(tiltRad, 1.0f, 0.0f, s.axisX, s.axisY, s.axisZ);
        s.emissiveKwM2 = 66.0f;
        s.hrrKw = 8000.0f;
        s.radiantFrac = 0.17f;
        v.push_back(s);
    }
    if (reverse)
        std::reverse(v.begin(), v.end());
    for (const HeatSource& s : v)
        h.AddSource(s);
}

BuildingReceptorSpec HouseAt(float cx, float cz, int index = 0)
{
    BuildingReceptorSpec s;
    s.index = index;
    s.kind = BuildingKind::StoneHouse;
    s.name = "test_house";
    s.cx = cx;
    s.cz = cz;
    s.hx = s.hz = 4.0f;
    s.walls.hx = s.walls.hz = 4.0f;
    s.walls.measured = true;
    s.wallM = 3.0f;
    s.h = 6.0f;
    s.seed = 12345u + static_cast<std::uint32_t>(index);
    return s;
}

// Runs n steps of a constant field; returns the event lines.
std::vector<std::string> RunHouse(float houseX, bool reverse, int steps, HeatShadow* keep = nullptr)
{
    HeatShadow h;
    std::vector<std::string> lines;
    h.SetSink([&](const std::string& l) { lines.push_back(l); });
    const int obj = h.AddBuilding(HouseAt(houseX, 0.0f));
    REQUIRE(obj == 0);
    for (int k = 0; k < steps; ++k)
    {
        const double t = 0.5 * (k + 1);
        h.Begin(static_cast<std::uint32_t>(k + 1), 77u, t, t + 100.0, 8.0f, 0.0f, 0.035f, 0.65f);
        AddPanelLine(h, -6.5f, -16.0f, 16.0f, 3.0f, 1.0f, reverse);
        h.Build();
        h.Step();
    }
    if (keep)
        *keep = h;
    return lines;
}

bool Has(const std::vector<std::string>& lines, const char* what)
{
    for (const std::string& l : lines)
        if (l.find(what) != std::string::npos)
            return true;
    return false;
}
} // namespace

TEST_CASE("heat shadow: a cell's flame read at a sim time", "[firespread][heat][shadow]")
{
    const Cell c = BurningCell();
    CHECK_FALSE(CellFlameAt(c, 9.5, 0.25f).on);
    const CellFlameNow f = CellFlameAt(c, 12.0, 0.25f);
    REQUIRE(f.on);
    // StrengthOf's envelope: 2.2 s into a 29.95 s window, rising over 3 s
    CHECK(f.strength == Catch::Approx(2.2f / 3.0f).margin(1e-4));
    CHECK(f.across == Catch::Approx(0.25f));
    CHECK(f.flameM == Catch::Approx(2.0f * (0.3f + 0.7f * f.strength)));
    CHECK(f.intensityKwM == Catch::Approx(1000.0f));
    // its window ends a step before it lies burnt
    CHECK_FALSE(CellFlameAt(c, 10.0 + 30.0 - 0.25, 0.25f).on);
    Cell b = c;
    b.state = CellState::Burnt;
    CHECK_FALSE(CellFlameAt(b, 12.0, 0.25f).on);
}

TEST_CASE("heat shadow: a cell's flame panel", "[firespread][heat][shadow]")
{
    const Cell c = BurningCell();
    const CellFlameNow f = CellFlameAt(c, 12.0, 0.25f);
    HeatSource s;
    REQUIRE(CellPanelSource(HeatCellId(3, 4), 100.0f, 200.0f, 5.0f, 8.0f, f, 2.6f, 3.0f, 6.0f, 0.0f, 0, s));
    CHECK(s.kind == HeatSourceKind::Panel);
    CHECK(s.id == HeatCellId(3, 4));
    // its strip R t_r = 2.6 m deep behind the front a quarter of the way across
    CHECK(s.depthM == Catch::Approx(2.6f));
    CHECK(s.x == Catch::Approx(100.0f - 2.0f - 1.3f));
    CHECK(s.z == Catch::Approx(200.0f));
    CHECK(s.y == Catch::Approx(5.0f));
    // the design's head panel: 66 kW/m2 through 2.6 m of flame at 1100 K
    CHECK(s.emissiveKwM2 == Catch::Approx(66.0f).margin(1.5f));
    CHECK(s.faceX == Catch::Approx(1.0f));
    CHECK(s.axisX > 0.3f); // leaning downwind (+x)
    CHECK(s.axisY > 0.0f);
    CHECK(s.emberRate > 0.0f);
    // past its far edge into a building's bare square (+x side): it runs on up to half a cell
    const CellFlameNow late = CellFlameAt(c, 20.0, 0.25f);
    HeatSource r;
    REQUIRE(CellPanelSource(HeatCellId(3, 4), 100.0f, 200.0f, 5.0f, 8.0f, late, 2.6f, 3.0f, 6.0f, 0.0f, 1u, r));
    HeatSource n;
    REQUIRE(CellPanelSource(HeatCellId(3, 4), 100.0f, 200.0f, 5.0f, 8.0f, late, 2.6f, 3.0f, 6.0f, 0.0f, 0u, n));
    CHECK(r.x > n.x + 1.0f);
    CHECK(r.x <= 100.0f + 8.0f);
    // ids never collide across kinds and are never 0
    CHECK(HeatCellId(0, 0) != 0u);
    CHECK((HeatCellId(3, 4) | kHeatIdTorch) != HeatCellId(3, 4));
    CHECK((HeatObjectId(5u) & kHeatIdObject) == kHeatIdObject);
    CHECK((HeatShrubId(1.0f, 2.0f) & kHeatIdShrub) == kHeatIdShrub);
}

TEST_CASE("heat shadow: object fires as sources", "[firespread][heat][shadow]")
{
    ObjectFire w;
    w.id = (1ULL << 63) | (8ULL << 8) | 0x11ULL;
    w.owner = kObjectOwnerBuilding;
    w.shape = ObjectFireShape::Face;
    w.x = 10.0f;
    w.y = 1.55f;
    w.z = 0.0f;
    w.halfL = 0.5f;
    w.halfW = 0.55f;
    w.faceX = 0.0f;
    w.faceZ = 1.0f;
    w.flameM = 1.5f;
    w.heat = 1.0f;
    w.heatMW = 1.0f;
    HeatSource s;
    REQUIRE(ObjectFireSource(w, 0.3f, 4.0f, 0.0f, s));
    CHECK(s.kind == HeatSourceKind::Opening);
    CHECK(s.faceZ == Catch::Approx(1.0f));
    CHECK(s.y == Catch::Approx(1.55f + 0.55f));
    CHECK(s.emissiveKwM2 == Catch::Approx(kOpeningEmissive));
    // a building's part keeps its building's index in the id (its own receptors leave it out)
    CHECK(((s.id >> 8) & 0x1FFFFFu) == 8u);
    ObjectFire p;
    p.id = 77;
    p.owner = kObjectOwnerWreck;
    p.shape = ObjectFireShape::Pool;
    p.halfL = 4.0f;
    p.halfW = 2.0f;
    p.flameM = 8.0f;
    p.heat = 1.0f;
    p.heatMW = 20.0f;
    REQUIRE(ObjectFireSource(p, 0.5f, 4.0f, 0.0f, s));
    CHECK(s.kind == HeatSourceKind::Pool);
    const float d = 2.0f * std::sqrt(8.0f);
    CHECK(s.widthM == Catch::Approx(d));
    CHECK(s.emissiveKwM2 == Catch::Approx(PoolEmissive(d)));
    CHECK(s.hrrKw == Catch::Approx(20000.0f));
    ObjectFire b = p;
    b.shape = ObjectFireShape::Ball;
    CHECK_FALSE(ObjectFireSource(b, 0.0f, 0.0f, 0.0f, s));
    ObjectFire smoke = p;
    smoke.shape = ObjectFireShape::Box;
    smoke.flameM = 0.0f;
    CHECK_FALSE(ObjectFireSource(smoke, 0.0f, 0.0f, 0.0f, s));
}

TEST_CASE("heat shadow: a worst-day head against a west wall, a house far off", "[firespread][heat][shadow]")
{
    // A 3 m flame leaning 57 degrees 2.5 m off the wall: contact on its frames and eaves.
    HeatShadow near;
    const std::vector<std::string> lines = RunHouse(0.0f, false, 240, &near);
    CHECK(Has(lines, "event=receptorreg;kind=building"));
    // (b911) its frames take the flame's touch; most only char (frame or
    // framechar), so whether the house lights is its features' (see
    // test_fire_heat_buildings.cpp for the shares over many houses)
    CHECK(Has(lines, "ev=frame"));
    // its west patches took the most, its east ones the least
    float west = 0.0f, east = 0.0f;
    for (const HeatPatch& p : near.Patches())
    {
        if (p.side == 3)
            west = std::max(west, p.qPeak);
        if (p.side == 2)
            east = std::max(east, p.qPeak);
    }
    CHECK(west > kOverlayRedKwM2);
    CHECK(east < kOverlayYellowKwM2);
    CHECK(Has(lines, "side=w"));
    // the same house 60 m off: never awake, nothing
    HeatShadow far;
    const std::vector<std::string> farLines = RunHouse(60.0f, false, 240, &far);
    CHECK_FALSE(Has(farLines, "ev=ignite"));
    CHECK(far.WouldIgniteClock(0) < 0.0);
    CHECK(far.Stats().awake == 0);
}

TEST_CASE("heat shadow: deterministic and independent of the sources' order", "[firespread][heat][shadow]")
{
    const std::vector<std::string> a = RunHouse(0.0f, false, 200);
    const std::vector<std::string> b = RunHouse(0.0f, true, 200);
    const std::vector<std::string> c = RunHouse(0.0f, false, 200);
    CHECK(a == b);
    CHECK(a == c);
}

TEST_CASE("heat shadow: today's catch logged beside the would-ignite", "[firespread][heat][shadow]")
{
    HeatShadow h;
    std::vector<std::string> lines;
    h.SetSink([&](const std::string& l) { lines.push_back(l); });
    const int obj = h.AddBuilding(HouseAt(0.0f, 0.0f));
    h.Begin(1, 1u, 0.5, 10.5, 0.0f, 0.0f, 0.06f, 0.9f);
    h.Build();
    h.Step();
    h.TodayBuilding(obj, 10.0, 610.0);
    h.TodayBuilding(obj, 10.0, 610.0); // (once)
    int today = 0;
    for (const std::string& l : lines)
        if (l.find("ev=today;route=caught") != std::string::npos)
        {
            ++today;
            CHECK(l.find("pass=610.0") != std::string::npos);
            CHECK(l.find("ign=-1.0") != std::string::npos);
        }
    CHECK(today == 1);
    CHECK(Has(lines, "ev=todayflame"));
    CHECK(h.Stats().bToday == 1);
    CHECK(h.Stats().bPassed == 1);
}

TEST_CASE("heat shadow: a jeep's canvas in a passing head, a bush in contact", "[firespread][heat][shadow]")
{
    HeatShadow h;
    std::vector<std::string> lines;
    h.SetSink([&](const std::string& l) { lines.push_back(l); });
    VehicleReceptorSpec v;
    v.index = 0;
    v.cls = VehicleClass::Jeep;
    v.name = "uaz";
    v.x = -4.5f;
    v.z = 30.0f;
    v.ux = 0.0f;
    v.uz = 1.0f;
    v.halfL = 1.9f;
    v.halfW = 0.9f;
    v.heightM = 2.0f;
    v.litterUnder = true;
    const int jeep = h.AddVehicle(v);
    PlantReceptorSpec p;
    p.index = 0;
    p.name = "krovi";
    p.x = -4.5f;
    p.z = -30.0f;
    p.h = 1.8f;
    p.r = 1.0f;
    const int bush = h.AddPlant(p);
    for (int k = 0; k < 120; ++k)
    {
        const double t = 0.5 * (k + 1);
        h.Begin(static_cast<std::uint32_t>(k + 1), 77u, t, t, 8.0f, 0.0f, 0.035f, 0.65f);
        // the head under them (the flame volume over the jeep and the bush)
        AddPanelLine(h, -6.5f, -40.0f, 40.0f, 3.0f, 1.0f);
        h.Build();
        h.Step();
    }
    CHECK(h.WouldIgniteClock(jeep) >= 0.0);
    CHECK(h.WouldIgniteClock(bush) >= 0.0);
    CHECK(Has(lines, "kind=vehicle"));
    CHECK(Has(lines, "kind=plant"));
    CHECK(h.Stats().vWould == 1);
    CHECK(h.Stats().pWould == 1);
    // a bush 30 m from any flame: never reached
    HeatShadow quiet;
    quiet.SetSink([](const std::string&) {});
    PlantReceptorSpec q = p;
    q.x = 40.0f;
    const int qb = quiet.AddPlant(q);
    for (int k = 0; k < 120; ++k)
    {
        quiet.Begin(static_cast<std::uint32_t>(k + 1), 77u, 0.5 * (k + 1), 0.0, 8.0f, 0.0f, 0.035f, 0.65f);
        AddPanelLine(quiet, -6.5f, -40.0f, 40.0f, 3.0f, 1.0f);
        quiet.Build();
        quiet.Step();
    }
    CHECK(quiet.WouldIgniteClock(qb) < 0.0);
}

TEST_CASE("heat shadow: the receptor line's step-4 fields", "[firespread][heat][shadow]")
{
    ReceptorEvent e;
    e.kind = "building";
    e.id = 4;
    e.patch = 7;
    e.x = 10.0f;
    e.z = 20.0f;
    e.fluxKwM2 = 31.0f;
    e.ftp = 100.0f;
    e.igniteSec = 300.0f;
    e.simTime = 250.0f;
    e.what = "ignite";
    e.route = "contact";
    e.side = "w";
    CHECK(ReceptorEventLine(e) == "UDFIRE;event=receptor;kind=building;id=4;patch=7;x=10.0;z=20.0;q=31.00;"
                                  "ftp=100.0;ign=300.0;pass=-1.0;simt=250.0;ev=ignite;route=contact;side=w");
}

TEST_CASE("heat shadow: cost of a busy village edge", "[firespread][heat][shadow]")
{
    // 600 m of front three cells deep (225 panels) beside a row of 40 houses
    // and 300 bushes: one step's build and samples.
    HeatShadow h;
    h.SetSink([](const std::string&) {});
    for (int k = 0; k < 40; ++k)
        h.AddBuilding(HouseAt(-300.0f + 15.0f * static_cast<float>(k), 12.0f, k));
    for (int k = 0; k < 300; ++k)
    {
        PlantReceptorSpec p;
        p.index = k;
        p.x = -300.0f + 2.0f * static_cast<float>(k);
        p.z = -5.0f + static_cast<float>(k % 7);
        h.AddPlant(p);
    }
    double worst = 0.0;
    for (int step = 1; step <= 10; ++step)
    {
        h.Begin(static_cast<std::uint32_t>(step), 3u, 0.5 * step, 0.5 * step, 6.0f, 0.0f, 0.035f, 0.65f);
        std::uint32_t id = 1;
        for (int r = 0; r < 3; ++r)
            for (float x = -300.0f; x < 300.0f; x += 8.0f)
            {
                HeatSource s;
                s.id = id++;
                s.kind = HeatSourceKind::Panel;
                s.x = x;
                s.z = -8.0f * static_cast<float>(r);
                s.widthM = 8.0f;
                s.flameM = 2.0f;
                s.depthM = 2.0f;
                s.faceZ = 1.0f;
                s.emissiveKwM2 = 60.0f;
                s.hrrKw = 4000.0f;
                s.radiantFrac = 0.17f;
                s.emberRate = 1.0f;
                h.AddSource(s);
            }
        const auto t0 = std::chrono::steady_clock::now();
        h.Build();
        h.Step();
        worst =
            std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    INFO("worst step " << worst << " ms, samples " << h.Stats().samples << ", sources " << h.Stats().sources);
    WARN("heat shadow cost: worst step " << worst << " ms for " << h.Stats().samples << " samples of "
                                         << h.Stats().sources << " sources (" << h.Stats().awake << " awake)");
    CHECK(h.Stats().samples > 300);
    // a step every 0.5 s of fire: at 60 frames a second this is worst / 30 ms a frame
    CHECK(worst < 60.0);
}
