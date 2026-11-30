// Buildings by heat (fire physics steps 9 to 11, b911): ignition from the
// receptors' ledgers (flame contact on frames and shutters, embers through
// open windows, eaves and roof debris), the compartment model driving the
// building's state and its rooms' look (FireHouseState.hpp), and buildings as
// heat sources (house to house through the field, never a distance rule).
// Values from the b911 consult (squad-1122\b911\consult.txt).
#include <Poseidon/World/Simulation/FireHeatWorld.hpp>
#include <Poseidon/World/Simulation/FireHouseState.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
BuildingReceptorSpec HouseSpecAt(float cx, float cz, int index, float wallM = 3.0f)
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
    s.wallM = wallM;
    s.h = wallM + 3.0f;
    // its seed is its position's (FireWorld: PointSeed): its features follow it
    s.seed = HeatHash(static_cast<std::uint32_t>(static_cast<std::int32_t>(cx * 2.0f)),
                      static_cast<std::uint32_t>(static_cast<std::int32_t>(cz * 2.0f)), 0xB911u) |
             1u;
    return s;
}

// A worst-day grass head along z at x (facing +x, leaning +x): 3 m flames,
// as test_fire_heat_world.cpp's.
void AddHead(HeatShadow& h, float x, float z0, float z1)
{
    std::uint32_t id = 1;
    for (float z = z0; z <= z1; z += 8.0f)
    {
        HeatSource s;
        s.id = id++;
        s.kind = HeatSourceKind::Panel;
        s.x = x;
        s.z = z;
        s.widthM = 8.0f;
        s.flameM = 3.0f;
        s.depthM = 2.6f;
        s.faceX = 1.0f;
        LeanAxis(1.0f, 1.0f, 0.0f, s.axisX, s.axisY, s.axisZ);
        s.emissiveKwM2 = 66.0f;
        s.hrrKw = 8000.0f;
        s.radiantFrac = 0.17f;
        h.AddSource(s);
    }
}

// Steps a shadow with no source for `sec` (4 s steps: the houses burn on).
void Quiet(HeatShadow& h, std::uint32_t& step, double& t, double sec)
{
    for (double end = t + sec; t < end;)
    {
        t += 4.0;
        h.Begin(++step, 7u, t, t, 12.5f, 0.0f, 0.035f, 0.65f);
        h.Build();
        h.Step();
    }
}

float Quantile(std::vector<float> v, float q)
{
    std::sort(v.begin(), v.end());
    return v[static_cast<std::size_t>(q * static_cast<float>(v.size() - 1))];
}
} // namespace

TEST_CASE("heat buildings: grass makes few viable brands (b911 consult)", "[firespread][heat][b911]")
{
    CellFlameNow f;
    f.on = true;
    f.strength = 1.0f;
    f.flameM = 2.5f;
    f.flameMaxM = 2.5f;
    f.rateMps = 0.7f;
    f.crossSec = 10.0f;
    f.frontX = 1.0f;
    f.across = 0.5f;
    f.intensityKwM = 5000.0f;
    HeatSource s;
    REQUIRE(CellPanelSource(HeatCellId(1, 1), 0.0f, 0.0f, 0.0f, 8.0f, f, 2.6f, 5.0f, 12.5f, 0.0f, 0, s));
    // 0.05 a second per MW/m of an 8 m cell, full from 3 MW/m: 0.25 a second
    CHECK(s.emberRate == Catch::Approx(0.25f).margin(1e-4));
    CHECK(s.emberMedianM == Catch::Approx(13.0f));
    CHECK(s.emberSigmaLn == Catch::Approx(0.6f));
    CHECK(s.emberCapM == Catch::Approx(40.0f));
    // a typical day's weak head lofts nothing
    f.intensityKwM = 450.0f;
    REQUIRE(CellPanelSource(HeatCellId(1, 1), 0.0f, 0.0f, 0.0f, 8.0f, f, 2.6f, 2.0f, 4.5f, 0.0f, 0, s));
    CHECK(s.emberRate == 0.0f);
}

TEST_CASE("heat buildings: a worst-day head touching the walls lights few houses", "[firespread][heat][b911]")
{
    // 120 houses (features by position), each with a worst-day head 1 m off
    // its west wall for 20 s (grass to its walls: its flames touch its
    // windows; 2.5 m off they only radiate, and wood takes no flame from
    // that without a pilot), then an hour of nothing:
    // frames and shutters mostly char; a burning shutter or a frame that keeps
    // flaming lights the room behind now and then (the b911 consult: about
    // 2.5% an opening for frames, 6% for shutters; 10 to 15% a house with
    // grass to its walls through three openings).
    int lit = 0, frames = 0, chars = 0, shutters = 0;
    std::vector<std::string> routes;
    for (int i = 0; i < 120; ++i)
    {
        HeatShadow h;
        std::vector<std::string> lines;
        h.SetSink([&](const std::string& l) { lines.push_back(l); });
        const float cx = 100.0f * static_cast<float>(i % 12), cz = 70.0f * static_cast<float>(i / 12);
        const int obj = h.AddBuilding(HouseSpecAt(cx, cz, 0));
        shutters += h.HouseOf(obj)->f.shutters ? 1 : 0;
        std::uint32_t step = 0;
        double t = 0.0;
        for (int k = 0; k < 40; ++k)
        {
            t += 0.5;
            h.Begin(++step, 7u, t, t, 12.5f, 0.0f, 0.035f, 0.65f);
            AddHead(h, cx - 5.0f, cz - 16.0f, cz + 16.0f);
            h.Build();
            h.Step();
        }
        Quiet(h, step, t, 3600.0);
        const char* route = nullptr;
        if (h.BuildingLit(obj, &route))
        {
            ++lit;
            routes.push_back(route);
        }
        for (const std::string& l : lines)
        {
            frames += l.find("ev=frame;") != std::string::npos ? 1 : 0;
            chars += l.find("ev=framechar") != std::string::npos ? 1 : 0;
        }
    }
    std::string rs;
    for (const std::string& r : routes)
        rs += r + " ";
    UNSCOPED_INFO("worst-day contact: " << lit << " of 120 houses lit (" << rs << "); frames kept flaming " << frames
                                        << ", charred " << chars << "; houses with shutters " << shutters);
    CHECK(chars > frames); // most frames only char
    CHECK(chars > 50);     // every house's west frames took the touch
    CHECK(lit <= 24);      // at most one house in five
}

TEST_CASE("heat buildings: embers light houses by their receptive surfaces", "[firespread][heat][b911]")
{
    // A burning neighbour's brands upwind (worst day: 12.5 m/s) on 200 houses
    // (features by position): its landed density on the roof, and how many
    // houses light within two hours (the smoulders take 3 to 90 min). The
    // b911 consult: about 0.017 ignitions a house per landed brand a square
    // metre (a burning neighbour 20 m upwind lands about 3.6: 6 to 10%); a
    // worst-day grass head ending 10 m short lands about 0.03 (0.05%).
    auto run = [](float rate, float& density) -> int
    {
        int lit = 0;
        density = 0.0f;
        for (int i = 0; i < 200; ++i)
        {
            HeatShadow h;
            h.SetSink([](const std::string&) {});
            const float cx = 90.0f * static_cast<float>(i % 20), cz = 90.0f * static_cast<float>(i / 20);
            const int obj = h.AddBuilding(HouseSpecAt(cx, cz, 0));
            std::uint32_t step = 0;
            double t = 0.0;
            float landed = 0.0f;
            for (int k = 0; k < 600; ++k) // 5 min of brands
            {
                t += 0.5;
                h.Begin(++step, 11u + static_cast<std::uint32_t>(i), t, t, 12.5f, 0.0f, 0.035f, 0.65f);
                HeatSource s;
                s.id = 99;
                s.kind = HeatSourceKind::Column;
                s.x = cx - 24.0f;
                s.z = cz;
                s.y = 6.0f;
                s.widthM = 1.0f;
                s.flameM = 0.2f;
                s.depthM = 1.0f;
                s.emissiveKwM2 = 1.0f;
                s.hrrKw = 1.0f;
                s.emberRate = rate;
                s.emberMedianM = 20.0f;
                s.emberSigmaLn = 0.9f;
                s.emberCapM = 150.0f;
                h.AddSource(s);
                h.Build();
                h.Step();
                const std::vector<HeatPatch>& ps = h.Patches();
                landed += ps.back().ember * 0.5f; // its roof
            }
            Quiet(h, step, t, 7200.0);
            density += landed / 200.0f;
            lit += h.BuildingLit(obj) ? 1 : 0;
        }
        return lit;
    };
    float dNeighbour = 0.0f, dGrass = 0.0f;
    // 0.5 brands a second for 5 min: a sixth of a roof-open house's 30 min
    const int litNeighbour = run(3.0f, dNeighbour);
    const int litGrass = run(0.03f, dGrass);
    UNSCOPED_INFO("embers: " << dNeighbour << " brands/m2 landed lit " << litNeighbour << " of 200; " << dGrass
                             << " brands/m2 lit " << litGrass << " of 200");
    CHECK(dNeighbour > 1.0f);
    CHECK(litNeighbour >= 2);  // a few in a hundred
    CHECK(litNeighbour <= 40); // never most
    CHECK(litGrass <= 2);      // grass embers almost never
}

TEST_CASE("heat buildings: the compartment model drives the building's state", "[firespread][heat][b911]")
{
    // A two-floor stone house lit by an ember (its smoulder, then slow
    // growth), its state read off the House each second.
    HouseSpec hs;
    hs.halfX = 5.0f;
    hs.halfZ = 4.0f;
    hs.wallM = 6.0f;
    hs.x = 321.0f;
    hs.z = 654.0f;
    House h = BuildHouse(hs, 4242u);
    IgniteHouseFromEmberOn(h, 99u, EmberBed::Bedding, 0);
    CHECK(HouseTb(h) < 0.0f);
    BuildingTimeline drawn;
    drawn.glowSec = 600.0f;
    drawn.smokeSec = 900.0f;
    const float footD = 2.0f * std::sqrt(hs.halfX * hs.halfZ);
    float lastCollapseEst = 0.0f, smokeFull = 0.0f, windowMax = 0.0f, flashFire = 0.0f;
    bool sawFlashedWindowOnlyAfterFlash = true, collapsedSeen = false, over = false, layerGone = false;
    int steps = 0;
    while (h.t < 6.0f * 3600.0f && !over)
    {
        StepHouse(h, 1.0f);
        ++steps;
        const float tb = HouseTb(h);
        if (tb < 0.0f)
            continue;
        const BuildingTimeline live = HouseLiveTimeline(h, BuildingKind::StoneHouse, drawn, tb, footD);
        const BuildingPhase ph = HousePhaseOf(h, BuildingKind::StoneHouse, tb, footD, live);
        const HouseEvents e = HouseEventsOf(h);
        // an estimate only moves later until the event is known
        if (e.collapse < 0.0f)
        {
            CHECK(live.collapseSec >= tb);
            CHECK(live.collapseSec + 1e-3f >= lastCollapseEst);
            lastCollapseEst = live.collapseSec;
        }
        else
        {
            CHECK(live.collapseSec == Catch::Approx(e.collapse));
            CHECK(live.floorSec >= live.collapseSec);
            CHECK(live.downSec >= live.floorSec - 1e-3f);
        }
        if (e.flash < 0.0f && ph.windows > 0.0f)
            sawFlashedWindowOnlyAfterFlash = false;
        if (e.flash >= 0.0f && tb > e.flash + 60.0f && e.collapse < 0.0f)
        {
            windowMax = std::max(windowMax, ph.windowM);
            for (int zi = 0; zi < static_cast<int>(h.zones.size()); ++zi)
                if (h.zones[static_cast<std::size_t>(zi)].phase == ZonePhase::Flashed)
                    flashFire = std::max(flashFire, HouseRoomFireAt(h, zi, tb).fire);
        }
        if (e.spread >= 0.0f && e.collapse < 0.0f)
            smokeFull = std::max(smokeFull, ph.smoke);
        if (ph.collapsed)
        {
            collapsedSeen = true;
            CHECK(e.collapse >= 0.0f);
            if (tb > e.collapse + kRoomRoofOpenSec + 1.0f)
            {
                bool any = false;
                for (int zi = 0; zi < static_cast<int>(h.zones.size()); ++zi)
                    any = any || HouseRoomFireAt(h, zi, tb).layer > 0.01f;
                layerGone = !any;
            }
        }
        over = ph.over;
    }
    const HouseEvents e = HouseEventsOf(h);
    UNSCOPED_INFO("ember start: flash " << e.flash / 60.0f << " spread " << e.spread / 60.0f << " roof open "
                                        << e.roofOpen / 60.0f << " collapse " << e.collapse / 60.0f << " out "
                                        << e.out / 60.0f << " min; window " << windowMax << " m; smoke at full "
                                        << smokeFull);
    CHECK(sawFlashedWindowOnlyAfterFlash);
    CHECK(windowMax == Catch::Approx(WindowFlameHeight(1.0f, 1.2f)).margin(0.05f));
    CHECK(flashFire > 0.95f);
    CHECK(smokeFull > 0.9f); // a fully involved house is smoked out
    CHECK(collapsedSeen);
    CHECK(layerGone); // the roof open: the openings draw air in
    CHECK(e.collapse / 60.0f >= 30.0f);
    CHECK(e.collapse / 60.0f <= 90.0f);
    CHECK(over);

    // A fire in a closed room with no broken window dies: it never collapses
    // and is over after its thin smoke.
    HouseSpec cs;
    cs.halfX = 2.5f;
    cs.halfZ = 2.0f;
    cs.wallM = 3.0f;
    House c = BuildHouse(cs, 5u);
    for (HouseZone& z : c.zones)
        z.windows = 0;
    c.f.frontDoorOpen = false;
    IgniteZone(c, 0, Growth::Medium, 0.0f);
    bool cOver = false, cCollapsed = false;
    while (c.t < 3.0f * 3600.0f && !cOver)
    {
        StepHouse(c, 1.0f);
        const float tb = HouseTb(c);
        if (tb < 0.0f)
            continue;
        const BuildingTimeline live = HouseLiveTimeline(c, BuildingKind::StoneHouse, drawn, tb, 4.0f);
        const BuildingPhase ph = HousePhaseOf(c, BuildingKind::StoneHouse, tb, 4.0f, live);
        cCollapsed = cCollapsed || ph.collapsed;
        cOver = ph.over;
    }
    CHECK(c.zones[0].stalled);
    CHECK(cOver);
    CHECK_FALSE(cCollapsed);
}

TEST_CASE("heat buildings: first flame to flashover to collapse over many houses", "[firespread][heat][b911]")
{
    // Each ember bed and a script's start, two-floor and one-floor houses at
    // 150 positions: the owner's 40 to 75 min from the first flame inside to
    // the roof's fall for most.
    for (int mode = 0; mode < 2; ++mode)
    {
        std::vector<float> flash, collapse;
        int stalled = 0;
        for (int i = 0; i < 150; ++i)
        {
            HouseSpec s;
            s.wallM = (i & 1) ? 3.5f : 6.0f;
            s.x = 17.3f * static_cast<float>(i);
            s.z = 5.9f * static_cast<float>(i % 13);
            House h = BuildHouse(s, 2000u + static_cast<std::uint32_t>(i));
            if (mode == 0)
                IgniteHouseFromEmberOn(h, 31u + static_cast<std::uint32_t>(i),
                                       (i % 3) == 0 ? EmberBed::Attic : EmberBed::Bedding, 0);
            else
                IgniteZone(h, 0, Growth::Medium, 0.0f);
            while (h.t < 8.0f * 3600.0f && h.outT < 0.0f)
                StepHouse(h, 1.0f);
            const HouseEvents e = HouseEventsOf(h);
            if (e.collapse < 0.0f)
            {
                ++stalled;
                continue;
            }
            flash.push_back(e.flash / 60.0f);
            collapse.push_back(e.collapse / 60.0f);
        }
        REQUIRE(collapse.size() > 100u);
        int inside = 0;
        for (float c : collapse)
            inside += (c >= 40.0f && c <= 75.0f) ? 1 : 0;
        UNSCOPED_INFO((mode == 0 ? "ember" : "script")
                      << " starts: flashover median " << Quantile(flash, 0.5f) << " min; collapse p10 "
                      << Quantile(collapse, 0.1f) << " median " << Quantile(collapse, 0.5f) << " p90 "
                      << Quantile(collapse, 0.9f) << " min; in 40..75 " << inside << " of " << collapse.size()
                      << "; never collapsed " << stalled);
        CHECK(Quantile(collapse, 0.5f) >= 40.0f);
        CHECK(Quantile(collapse, 0.5f) <= 75.0f);
        CHECK(inside * 2 >= static_cast<int>(collapse.size())); // most
    }
}

TEST_CASE("heat buildings: a burning house throws brands once its roof is open", "[firespread][heat][b911]")
{
    HouseSpec hs;
    hs.halfX = 5.0f;
    hs.halfZ = 4.0f;
    hs.wallM = 3.5f;
    House h = BuildHouse(hs, 77u);
    h.f.ceiling = Ceiling::OpenHatch;
    IgniteZone(h, 0, Growth::Medium, 0.0f);
    float before = 0.0f, open = 0.0f, burst = 0.0f;
    while (h.t < 4.0f * 3600.0f && h.outT < 0.0f)
    {
        StepHouse(h, 1.0f);
        const float tb = HouseTb(h);
        const HouseEvents e = HouseEventsOf(h);
        const HouseEmbers worst = HouseEmbersAt(h, false, tb, 1.0f);
        if (e.roofOpen < 0.0f)
            before = std::max(before, worst.rate);
        else if (e.collapse < 0.0f)
            open = std::max(open, worst.rate);
        else if (tb < e.collapse + kHouseBurstSec)
            burst = std::max(burst, worst.rate);
    }
    CHECK(before == 0.0f);                              // the tiles hold its brands in
    CHECK(open == Catch::Approx(kHouseEmberRateWorst)); // (route consult: 0.3 a second)
    CHECK(burst == Catch::Approx(kHouseBurstWorst / kHouseBurstSec));
    // a typical day's
    House t = BuildHouse(hs, 77u);
    t.roofOpenT = 100.0f;
    t.firstFlameT = 0.0f;
    t.t = 200.0f;
    const HouseEmbers typical = HouseEmbersAt(t, false, 200.0f, 0.0f);
    CHECK(typical.rate == Catch::Approx(0.05f));
    CHECK(typical.medianM == Catch::Approx(15.0f));
    CHECK(typical.capM == Catch::Approx(100.0f));
}

TEST_CASE("heat buildings: house to house through the field, never its own", "[firespread][heat][b911]")
{
    // House 0 burns fully with its roof open (its parts as FireWorld's
    // BuildingFires puts them: a column over the walls, windows out of its
    // faces); a neighbour 4 m off and another 12 m off take its heat through
    // the same receptors; its own receptors never see it (excludeMask).
    auto flux = [](float gap, float& own) -> float
    {
        HeatShadow h;
        h.SetSink([](const std::string&) {});
        const int a = h.AddBuilding(HouseSpecAt(0.0f, 0.0f, 0, 3.5f));
        const int b = h.AddBuilding(HouseSpecAt(8.0f + gap, 0.0f, 1, 3.5f));
        (void)a;
        (void)b;
        h.Begin(1, 3u, 0.5, 0.5, 0.0f, 0.0f, 0.06f, 0.9f);
        ObjectFire roof;
        roof.id = (1ULL << 63) | (1ULL << 8) | 0x01ULL; // building index 0's part
        roof.owner = kObjectOwnerBuilding;
        roof.shape = ObjectFireShape::Box;
        roof.x = 0.0f;
        roof.z = 0.0f;
        roof.y = 3.5f;
        roof.halfL = roof.halfW = 3.4f;
        roof.flameM = 5.0f;
        roof.heat = 1.0f;
        roof.heatMW = 20.0f;
        HeatSource s;
        REQUIRE(ObjectFireSource(roof, 0.0f, 0.0f, 0.0f, s));
        h.AddSource(s);
        ObjectFire win = roof;
        win.id = (1ULL << 63) | (1ULL << 8) | 0x12ULL;
        win.shape = ObjectFireShape::Face;
        win.x = 4.0f;
        win.y = 1.55f;
        win.halfL = 0.5f;
        win.halfW = 0.55f;
        win.faceX = 1.0f;
        win.faceZ = 0.0f;
        win.flameM = 1.9f;
        win.heatMW = 2.0f;
        REQUIRE(ObjectFireSource(win, 0.0f, 0.0f, 0.0f, s));
        h.AddSource(s);
        h.Build();
        h.Step();
        float q = 0.0f;
        own = 0.0f;
        const std::vector<HeatPatch>& ps = h.Patches();
        for (std::size_t k = 0; k < ps.size(); ++k)
        {
            if (ps[k].r.excludeId == ps[0].r.excludeId)
                own = std::max(own, ps[k].q);
            else if (ps[k].side == 3 || ps[k].kind == PatchKind::Roof)
                q = std::max(q, ps[k].q);
        }
        return q;
    };
    float ownNear = 0.0f, ownFar = 0.0f;
    const float near = flux(4.0f, ownNear), far = flux(12.0f, ownFar);
    UNSCOPED_INFO("neighbour's facing wall: " << near << " kW/m2 at 4 m, " << far << " at 12 m");
    CHECK(near > 12.5f); // piloted wood lights within minutes (Cohen)
    CHECK(far < 8.0f);   // past about 8 m only its embers carry it
    CHECK(ownNear == 0.0f);
    CHECK(ownFar == 0.0f);
}

TEST_CASE("heat buildings: a script's start lights a house and a fence at once", "[firespread][heat][b911]")
{
    HeatShadow h;
    std::vector<std::string> lines;
    h.SetSink([&](const std::string& l) { lines.push_back(l); });
    const int house = h.AddBuilding(HouseSpecAt(0.0f, 0.0f, 0));
    BuildingReceptorSpec f = HouseSpecAt(50.0f, 0.0f, 1);
    f.kind = BuildingKind::Fence;
    f.hz = f.walls.hz = 0.1f;
    const int fence = h.AddBuilding(f);
    CHECK_FALSE(h.BuildingLit(house));
    REQUIRE(h.IgniteBuildingNow(house, Growth::Medium, false, false, "script"));
    CHECK_FALSE(h.IgniteBuildingNow(house, Growth::Medium, false, false, "script")); // (smouldering: once)
    REQUIRE(h.IgniteBuildingNow(fence, Growth::Fast, false, false, "script"));
    const char* route = nullptr;
    CHECK(h.BuildingLit(fence, &route));
    CHECK(std::string(route) == "script");
    std::uint32_t step = 0;
    double t = 0.0;
    Quiet(h, step, t, 8.0);
    REQUIRE(h.BuildingLit(house, &route));
    CHECK(std::string(route) == "script");
    REQUIRE(h.HouseOf(house));
    CHECK(h.HouseOf(house)->firstFlameT >= 0.0f);
    CHECK(h.HouseOf(fence) == nullptr);
}
