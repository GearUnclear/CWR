// FIRE-SPREAD physics step 15: the fire's saved state and its multiplayer
// sync (FireSave.hpp). The image's blocks and their word deltas; the grid
// saved and loaded mid fire continuing exactly as the unbroken one (heat on,
// a worst day: spotting, the wander, the fuel noise, the holdovers, a road
// and a wall); a version or layout it does not read refused, leaving no
// fire; and the replica: a client grid fed only the server's syncs (and a
// late joiner fed a snapshot) drawing what the server draws, with the bytes
// a second it takes.
#include <Poseidon/World/Simulation/FireHeatWorld.hpp>
#include <Poseidon/World/Simulation/FireMoisture.hpp>
#include <Poseidon/World/Simulation/FireSave.hpp>
#include <Poseidon/World/Simulation/FireSpread.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
// A worst day's ground: cured grass (model 1) and brush (model 5) in
// patches, conifers here and there, an olive grove, a 6 m road running
// east-west at z = 120 and a 2.5 m stone wall north-south at x = 150.
Fuel WorstGround(float x, float z)
{
    Fuel f;
    if (std::fabs(x) > 400.0f || std::fabs(z) > 400.0f)
        return f;
    const float roadZ = 120.0f, roadHalf = 3.0f;
    const float dz = z - roadZ;
    if (std::fabs(dz) < 12.0f)
    {
        f.roadOffX = 0.0f;
        f.roadOffZ = -dz;
        f.roadDirX = 1.0f;
        f.roadDirZ = 0.0f;
        f.roadHalfM = roadHalf;
        if (std::fabs(dz) < roadHalf)
            return f;
    }
    const int pi = static_cast<int>(std::floor(x / 24.0f)), pj = static_cast<int>(std::floor(z / 24.0f));
    const std::uint32_t h = (static_cast<std::uint32_t>(pi) * 73856093u) ^ (static_cast<std::uint32_t>(pj) * 19349663u);
    f.model = (h % 5u) == 0 ? 5 : 1;
    f.cover = 0.55f + 0.45f * static_cast<float>((h >> 8) % 100u) / 100.0f;
    if ((h % 7u) == 0)
    {
        f.treeHeightM = 9.0f;
        f.conifer = true;
        f.canopy = false;
    }
    if (x > 200.0f && z < 0.0f && (h % 3u) == 0)
    {
        f.treeHeightM = 5.0f;
        f.olive = true;
        f.conifer = false;
    }
    if (std::fabs(x - 150.0f) < 4.0f)
    {
        WallPiece w;
        w.x0 = 150.0f;
        w.z0 = z - 4.0f;
        w.x1 = 150.0f;
        w.z1 = z + 4.0f;
        w.topM = 2.5f;
        w.halfThickM = 0.3f;
        f.walls.push_back(w);
    }
    return f;
}

Params WorstParams()
{
    Params p;
    p.moisture.m1h = 0.04f;
    p.moisture.m10h = 0.05f;
    p.moisture.m100h = 0.06f;
    p.moisture.mLive = 0.7f;
    p.spotting = true;
    p.windWanderDeg = kWindWanderDeg;
    p.fuelNoise = 1.0f;
    p.heat = true;
    p.holdovers = true;
    p.seed = 0x15aa15u;
    return p;
}

std::unique_ptr<FireGrid> WorstGrid()
{
    auto g = std::make_unique<FireGrid>(WorstParams(), WorstGround,
                                        [](float x, float z) { return 0.02f * x + 3.0f * std::sin(z * 0.01f); });
    // the holdovers' heavy fuel dry (a worst day's 1000 h), warm fine fuel
    const float m1000 = 0.11f, temp = 38.0f;
    g->SetHoldoverEnv(&m1000, &temp, 1, 0.0f);
    return g;
}

constexpr float kWindX = 3.0f, kWindZ = 8.0f; // a worst day's 10 m wind (m/s)

void Run(FireGrid& g, float sec)
{
    for (float t = 0.0f; t < sec; t += 0.1f)
        g.Tick(0.1f, kWindX, kWindZ);
}

// Every known cell's bytes, the lists' and the counts: two grids hash the same
// only when their whole state is the same (the image of each, with the bytes
// of the cells' padding as they are: compared through a save).
std::vector<unsigned char> Image(const FireGrid& g)
{
    SaveWriter w;
    g.Save(w);
    return w.Data();
}

std::uint64_t ViewsHash(const FireGrid& g)
{
    std::vector<BurningView> v;
    g.CollectBurning(v);
    std::sort(v.begin(), v.end(),
              [](const BurningView& a, const BurningView& b) { return a.x != b.x ? a.x < b.x : a.z < b.z; });
    std::uint64_t h = 1469598103934665603ull;
    for (const BurningView& b : v)
    {
        h = FireHash64(&b.x, sizeof(float), h);
        h = FireHash64(&b.z, sizeof(float), h);
        h = FireHash64(&b.strength, sizeof(float), h);
        h = FireHash64(&b.flameM, sizeof(float), h);
    }
    return h;
}
} // namespace

TEST_CASE("the save image's blocks and word deltas round trip, an unknown block is skipped", "[firespread][save]")
{
    SaveWriter w;
    const std::size_t a = w.BeginBlock(FireTag('T', 'E', 'S', 'T'), 3);
    w.Var(300);
    w.SVar(-77);
    w.Str("roof");
    std::vector<float> fv = {1.5f, -2.0f, 3.25f};
    w.PodVec(fv);
    w.EndBlock(a);
    const std::size_t b = w.BeginBlock(FireTag('N', 'E', 'X', 'T'), 9);
    w.U32(0xdeadbeefu);
    w.EndBlock(b);
    // a word delta: only the words that differ
    struct Rec
    {
        float a, b, c, d;
        std::uint8_t e;
    };
    const Rec ref{1.0f, 2.0f, 3.0f, 4.0f, 5};
    const Rec cur{1.0f, 2.5f, 3.0f, 4.0f, 6};
    SaveWriter d;
    PutWordDelta(d, &cur, &ref, sizeof(Rec));
    CHECK(d.Size() == 1 + 2 * 4); // one mask byte, two words

    SaveReader r(w.Data());
    std::uint32_t tag = 0, ver = 0;
    SaveReader body;
    REQUIRE(r.NextBlock(tag, ver, body));
    CHECK(tag == FireTag('T', 'E', 'S', 'T'));
    CHECK(ver == 3);
    CHECK(body.Var() == 300);
    CHECK(body.SVar() == -77);
    std::string s;
    REQUIRE(body.Str(s));
    CHECK(s == "roof");
    std::vector<float> back;
    REQUIRE(body.PodVec(back));
    CHECK(back == fv);
    REQUIRE(r.NextBlock(tag, ver, body));
    CHECK(tag == FireTag('N', 'E', 'X', 'T'));
    CHECK(body.U32() == 0xdeadbeefu);
    CHECK_FALSE(r.NextBlock(tag, ver, body));
    CHECK(r.Ok());

    SaveReader dr(d.Data());
    Rec out{};
    REQUIRE(GetWordDelta(dr, &out, &ref, sizeof(Rec)));
    CHECK(std::memcmp(&out, &cur, sizeof(Rec)) == 0);

    // a damaged count fails instead of allocating
    SaveWriter bad;
    bad.Var(1ull << 40);
    SaveReader br(bad.Data());
    std::vector<double> big;
    CHECK_FALSE(br.PodVec(big));
    CHECK_FALSE(br.Ok());
}

TEST_CASE("a grid saved mid fire and loaded continues exactly as the unbroken one (heat on, worst day)",
          "[firespread][save]")
{
    auto a = WorstGrid();
    REQUIRE(a->Ignite(-120.0f, -150.0f));
    REQUIRE(a->IgniteLine(0.0f, -200.0f, 60.0f, -200.0f) > 0);
    a->QueueSpot(250.0f, -100.0f, 40.0, 0.0f, FireGrid::SpotChance::Certain);
    Run(*a, 240.0f);
    const Stats s0 = a->GetStats();
    REQUIRE(s0.ignitions > 200);
    REQUIRE(s0.front > 0);

    const std::vector<unsigned char> img = Image(*a);
    auto b = WorstGrid();
    {
        SaveReader r(img);
        REQUIRE(b->Load(r, FireGrid::kSaveVersion));
        CHECK(r.AtEnd());
    }
    // the loaded grid saves to the same image
    CHECK(Image(*b) == img);
    CHECK(ViewsHash(*b) == ViewsHash(*a));

    // both run on: the same every step (the random stream, the anchors, the
    // ledgers, the holdovers and the pending spots all came back)
    for (int k = 0; k < 6; ++k)
    {
        Run(*a, 30.0f);
        Run(*b, 30.0f);
        INFO("after " << (k + 1) * 30 << " s more");
        REQUIRE(Image(*b) == Image(*a));
    }
    CHECK(a->GetStats().ignitions > s0.ignitions);
    CHECK(a->GetStats().holdMade > 0);
    CHECK(b->GetStats().ignitions == a->GetStats().ignitions);
    CHECK(b->GetStats().spots == a->GetStats().spots);
    CHECK(b->GetStats().simTime == a->GetStats().simTime);

    // its size: the measure the report quotes
    int known = 0;
    for (std::int32_t j = -60; j < 60; ++j)
        for (std::int32_t i = -60; i < 60; ++i)
        {
            const Cell* c = a->CellAtIndex(i, j);
            known += c && c->state != CellState::Unknown ? 1 : 0;
        }
    const std::vector<unsigned char> end = Image(*a);
    std::printf("UDFIRE-TEST;save=grid;cells=%d;burnt=%d;bytes=%zu;perCell=%.1f;cellStruct=%zu\n", known,
                a->GetStats().burnt, end.size(), known > 0 ? static_cast<double>(end.size()) / known : 0.0,
                sizeof(Cell));
    CHECK(end.size() < static_cast<std::size_t>(known) * sizeof(Cell));
}

TEST_CASE("the crown fire's switches come back with a saved grid", "[firespread][save][crown]")
{
    for (int k = 0; k < 4; ++k)
    {
        const bool crown = (k & 1) != 0, stand = (k & 2) != 0;
        INFO("crown " << crown << " stand " << stand);
        auto a = WorstGrid();
        a->SetCrown(crown);
        a->SetStand(stand);
        REQUIRE(a->Ignite(0.0f, 0.0f));
        Run(*a, 20.0f);
        const std::vector<unsigned char> img = Image(*a);
        auto b = WorstGrid();
        b->SetCrown(!crown);
        b->SetStand(!stand);
        SaveReader r(img);
        REQUIRE(b->Load(r, FireGrid::kSaveVersion));
        CHECK(b->GetParams().crown == crown);
        CHECK(b->GetParams().stand == stand);
    }
}

TEST_CASE("a grid image of another version or layout is refused and leaves no fire", "[firespread][save]")
{
    auto a = WorstGrid();
    REQUIRE(a->Ignite(0.0f, 0.0f));
    Run(*a, 60.0f);
    std::vector<unsigned char> img = Image(*a);
    {
        auto b = WorstGrid();
        SaveReader r(img);
        CHECK_FALSE(b->Load(r, FireGrid::kSaveVersion + 1));
        CHECK_FALSE(b->Active());
        CHECK(b->GetStats().ignitions == 0);
    }
    {
        // an image from before the crown fire's fields (version 1) too
        STATIC_REQUIRE(FireGrid::kSaveVersion >= 2);
        auto b = WorstGrid();
        SaveReader r(img);
        CHECK_FALSE(b->Load(r, 1));
        CHECK_FALSE(b->Active());
    }
    {
        // another build's structs (its layout tag)
        std::vector<unsigned char> other = img;
        other[0] ^= 0x5a;
        auto b = WorstGrid();
        SaveReader r(other);
        CHECK_FALSE(b->Load(r, FireGrid::kSaveVersion));
        CHECK_FALSE(b->Active());
    }
    {
        // cut short
        std::vector<unsigned char> cut(img.begin(), img.begin() + static_cast<std::ptrdiff_t>(img.size() / 2));
        auto b = WorstGrid();
        SaveReader r(cut);
        CHECK_FALSE(b->Load(r, FireGrid::kSaveVersion));
        CHECK_FALSE(b->Active());
        // and it still burns a fire of its own afterwards
        REQUIRE(b->Ignite(0.0f, 0.0f));
        Run(*b, 10.0f);
        CHECK(b->GetStats().ignitions > 0);
    }
}

TEST_CASE("crown round 4: a version 2 grid image loads with its cached head fires made stale", "[firespread][save]")
{
    auto a = WorstGrid();
    REQUIRE(a->Ignite(0.0f, 0.0f));
    Run(*a, 60.0f);
    const std::vector<unsigned char> img = Image(*a);
    // the current version: exactly the saved grid
    {
        auto b = WorstGrid();
        SaveReader r(img);
        REQUIRE(b->Load(r, FireGrid::kSaveVersion));
        CHECK(Image(*b) == img);
    }
    // a crown round 2 or 3 save (version 2, the same layout): read whole, its
    // heads worked out again (the wind stamp moved on), and it burns on
    {
        STATIC_REQUIRE(FireGrid::kSaveVersionStaleHeads == 2);
        auto b = WorstGrid();
        SaveReader r(img);
        REQUIRE(b->Load(r, FireGrid::kSaveVersionStaleHeads));
        CHECK(r.AtEnd());
        CHECK(Image(*b) != img);
        CHECK(b->GetStats().ignitions == a->GetStats().ignitions);
        Run(*a, 30.0f);
        Run(*b, 30.0f);
        CHECK(b->GetStats().ignitions == a->GetStats().ignitions); // (a fixed wind: the same heads again)
    }
}

TEST_CASE("crown round 4: a grid image's tile index step past the tile is refused", "[firespread][save]")
{
    // A tile of one cell whose index step is a huge varint (it wrapped to a
    // negative index): refused, nothing written outside the tile.
    auto a = WorstGrid();
    REQUIRE(a->Ignite(0.0f, 0.0f));
    Run(*a, 5.0f);
    const std::vector<unsigned char> img = Image(*a);
    // every byte position's varint replaced in turn would be slow; instead a
    // hand-made image: the header of a real one up to its tile count, then
    // one tile with one cell at step 2^32 - 2
    SaveWriter w;
    {
        SaveReader r(img);
        // (the layout tag, the params, the fuel table, the classes, the midflame factor)
        w.U32(r.U32());
        Params p;
        r.Pod(p);
        w.Pod(p);
        for (int fm = 0; fm < kFuelModels; ++fm)
        {
            SurfaceFire sf;
            r.Pod(sf);
            w.Pod(sf);
        }
        w.I32(r.I32());
        std::vector<Moisture> cm;
        std::vector<SurfaceFire> cs;
        REQUIRE(r.PodVec(cm));
        REQUIRE(r.PodVec(cs));
        w.PodVec(cm);
        w.PodVec(cs);
        w.F32(r.F32());
        REQUIRE(r.Ok());
    }
    w.Var(1);
    w.U64(0);
    w.Var(1);
    w.Var(0xfffffffeull);
    for (int k = 0; k < 64; ++k)
        w.U32(0);
    auto b = WorstGrid();
    SaveReader r(w.Data());
    CHECK_FALSE(b->Load(r, FireGrid::kSaveVersion));
    CHECK_FALSE(b->Active());
}

TEST_CASE("crown round 4: a crown round 2 save's burnt-cell view widens to the current one", "[firespread][save]")
{
    BurningView v;
    v.x = 12.5f;
    v.z = -3.0f;
    v.model = 10;
    v.torching = true;
    v.crownRun = true;
    v.sheltered = true;
    v.exact = true;
    v.ancX = 1.25f;
    v.gRun = 7.0f;
    // its round 2 bytes: crownRun's byte and three of exact's padding out
    const unsigned char* n = reinterpret_cast<const unsigned char*>(&v);
    const std::size_t m = offsetof(BurningView, model);
    std::vector<unsigned char> old(n, n + m + 2);
    old.push_back(n[m + 3]);
    old.push_back(n[m + 4]);
    old.insert(old.end(), n + m + 8, n + sizeof(BurningView));
    REQUIRE(old.size() == kBurningViewBytesR2);
    BurningView w;
    BurningViewFromR2(old.data(), w);
    CHECK(w.x == v.x);
    CHECK(w.z == v.z);
    CHECK(w.model == 10);
    CHECK(w.torching);
    CHECK_FALSE(w.crownRun);
    CHECK(w.sheltered);
    CHECK(w.exact);
    CHECK(w.ancX == v.ancX);
    CHECK(w.gRun == v.gRun);
}

TEST_CASE("a replica fed the server's syncs draws what the server draws; a late joiner from a snapshot too",
          "[firespread][mp]")
{
    auto server = WorstGrid();
    auto client = WorstGrid(); // its fuel and height callbacks unused: it never steps
    auto late = WorstGrid();
    SyncSender tx;
    SyncReceiver rxClient, rxLate;
    REQUIRE(server->Ignite(-120.0f, -150.0f));
    REQUIRE(server->IgniteLine(0.0f, -200.0f, 60.0f, -200.0f) > 0);
    const float syncSec = 1.0f, frame = 0.1f;
    std::size_t bytes = 0, peak = 0, snapBytes = 0;
    long long frontSum = 0, flamingSum = 0;
    int syncs = 0;
    double maxDiff = 0.0;
    int compared = 0;
    for (float t = 0.0f; t < 420.0f; t += syncSec)
    {
        for (float f = 0.0f; f < syncSec - 1e-4f; f += frame)
        {
            server->Tick(frame, kWindX, kWindZ);
            client->ReplicaTick(frame);
            late->ReplicaTick(frame);
        }
        SaveWriter w;
        server->SyncWrite(w, tx);
        bytes += w.Size();
        frontSum += server->GetStats().front;
        flamingSum += server->GetStats().burning;
        peak = std::max(peak, w.Size());
        syncs++;
        {
            SaveReader r(w.Data());
            REQUIRE(client->SyncApply(r, rxClient));
        }
        if (t >= 200.0f)
        {
            if (t < 200.0f + syncSec)
            {
                // the late joiner's start: the records as last sent
                SaveWriter snap;
                server->SyncSnapshot(snap, tx);
                snapBytes = snap.Size();
                SaveReader r(snap.Data());
                REQUIRE(late->SyncApply(r, rxLate));
            }
            else
            {
                SaveReader r(w.Data());
                REQUIRE(late->SyncApply(r, rxLate));
            }
        }
        // what each draws, cell by cell: the same burning cells, the same flames
        if (static_cast<int>(t) % 30 == 0 && t > 0.0f)
        {
            std::vector<BurningView> sv, cv;
            server->CollectBurning(sv);
            client->CollectBurning(cv);
            auto key = [](const BurningView& v) { return std::make_pair(v.x, v.z); };
            std::sort(sv.begin(), sv.end(), [&](auto& p, auto& q) { return key(p) < key(q); });
            std::sort(cv.begin(), cv.end(), [&](auto& p, auto& q) { return key(p) < key(q); });
            // (cells that went out or caught within the last sync may differ)
            const int diff = std::abs(static_cast<int>(sv.size()) - static_cast<int>(cv.size()));
            CHECK(diff <= std::max(4, static_cast<int>(sv.size()) / 20));
            std::size_t ci = 0;
            for (const BurningView& v : sv)
            {
                while (ci < cv.size() && key(cv[ci]) < key(v))
                    ci++;
                if (ci < cv.size() && key(cv[ci]) == key(v))
                {
                    maxDiff = std::max(maxDiff, static_cast<double>(std::fabs(cv[ci].strength - v.strength)));
                    compared++;
                }
            }
            if (t >= 240.0f)
            {
                std::vector<BurningView> lv;
                late->CollectBurning(lv);
                CHECK(lv.size() == cv.size());
                CHECK(ViewsHash(*late) == ViewsHash(*client));
            }
        }
    }
    REQUIRE(compared > 100);
    // the clocks agree within the easing: the strengths within a few percent
    CHECK(maxDiff < 0.1);
    // every known burnt or burning cell of the server's is the client's
    int missing = 0, states = 0;
    for (std::int32_t j = -60; j < 60; ++j)
        for (std::int32_t i = -60; i < 60; ++i)
        {
            const Cell* s = server->CellAtIndex(i, j);
            if (!s || (s->state != CellState::Burnt && s->state != CellState::Burning))
                continue;
            states++;
            const Cell* c = client->CellAtIndex(i, j);
            if (!c || (c->state != CellState::Burnt && c->state != CellState::Burning) ||
                c->igniteTime != s->igniteTime)
                missing++;
        }
    CHECK(states > 500);
    CHECK(missing == 0);
    const double perSec = static_cast<double>(bytes) / (syncs * syncSec);
    const double frontAvg = static_cast<double>(frontSum) / syncs;
    std::printf("UDFIRE-TEST;mp=grid;syncs=%d;cells=%d;bytesPerSec=%.0f;peakSync=%zu;snapshot=%zu;kept=%zu;"
                "frontAvg=%.0f;flamingAvg=%.0f;bytesPerFrontCellSec=%.1f\n",
                syncs, states, perSec, peak, snapBytes, tx.Bytes(), frontAvg, static_cast<double>(flamingSum) / syncs,
                perSec / std::max(1.0, frontAvg));
    CHECK(perSec < 20000.0);
}

namespace
{
BuildingReceptorSpec SaveHouseSpec(float cx, float cz, int index)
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
    s.wallM = 3.5f;
    s.h = 6.5f;
    s.seed = HeatHash(static_cast<std::uint32_t>(static_cast<std::int32_t>(cx * 2.0f)),
                      static_cast<std::uint32_t>(static_cast<std::int32_t>(cz * 2.0f)), 0xB911u) |
             1u;
    return s;
}
// A worst-day head facing +x at x, along z0..z1 (3 m flames).
void SaveHead(HeatShadow& h, float x, float z0, float z1)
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
// A village edge: a house lit by a script, one beside it, a jeep, a bush, a
// head running past them.
void SaveVillage(HeatShadow& h)
{
    h.SetSink([](const std::string&) {});
    const int a = h.AddBuilding(SaveHouseSpec(0.0f, 0.0f, 0));
    h.AddBuilding(SaveHouseSpec(13.0f, 0.0f, 1));
    VehicleReceptorSpec v;
    v.index = 0;
    v.cls = VehicleClass::Jeep;
    v.name = "uaz";
    v.x = -4.5f;
    v.z = 30.0f;
    v.halfL = 1.9f;
    v.halfW = 0.9f;
    v.heightM = 2.0f;
    v.litterUnder = true;
    h.AddVehicle(v);
    PlantReceptorSpec p;
    p.index = 0;
    p.name = "krovi";
    p.x = -4.5f;
    p.z = -30.0f;
    p.h = 1.8f;
    p.r = 1.0f;
    h.AddPlant(p);
    REQUIRE(h.IgniteBuildingNow(a, Growth::Medium, false, true, "script"));
}
void StepVillage(HeatShadow& h, std::uint32_t& step, double& t)
{
    t += 0.5;
    h.Begin(++step, 77u, t, t, 8.0f, 0.0f, 0.035f, 0.65f);
    if (t < 90.0)
        SaveHead(h, -6.5f + static_cast<float>(t) * 0.1f, -40.0f, 40.0f);
    h.Build();
    h.Step();
}
// (its image less its stats at the end: their step timings are the clock's)
std::vector<unsigned char> HeatImage(const HeatShadow& h)
{
    SaveWriter w;
    h.Save(w);
    std::vector<unsigned char> d = w.Data();
    d.resize(d.size() - sizeof(HeatShadowStats));
    return d;
}
} // namespace

TEST_CASE("the receptors saved mid fire and loaded continue exactly: compartments, vehicle parts, ledgers",
          "[firespread][save]")
{
    HeatShadow a;
    SaveVillage(a);
    std::uint32_t step = 0;
    double t = 0.0;
    for (int k = 0; k < 240; ++k)
        StepVillage(a, step, t);
    REQUIRE(a.HouseOf(0));
    REQUIRE(a.HouseOf(0)->firstFlameT >= 0.0f);
    SaveWriter whole;
    a.Save(whole);
    const std::vector<unsigned char> img = whole.Data();
    HeatShadow b;
    b.SetSink([](const std::string&) {});
    {
        SaveReader r(img);
        REQUIRE(b.Load(r, HeatShadow::kSaveVersion));
        CHECK(r.AtEnd());
    }
    CHECK(HeatImage(b) == HeatImage(a));
    std::uint32_t stepB = step;
    double tB = t;
    for (int k = 0; k < 600; ++k)
    {
        StepVillage(a, step, t);
        StepVillage(b, stepB, tB);
    }
    CHECK(HeatImage(b) == HeatImage(a));
    REQUIRE(b.HouseOf(0));
    CHECK(b.HouseOf(0)->t == a.HouseOf(0)->t);
    CHECK(HouseHrrKw(*b.HouseOf(0)) == HouseHrrKw(*a.HouseOf(0)));
    const char* route = nullptr;
    REQUIRE(b.BuildingLit(0, &route));
    CHECK(std::string(route) == "script");
    std::printf("UDFIRE-TEST;save=heat;objects=%d;patches=%zu;bytes=%zu\n", a.ObjectCount(), a.Patches().size(),
                img.size());
    // another version: refused, nothing kept
    HeatShadow c;
    SaveReader r(img);
    CHECK_FALSE(c.Load(r, HeatShadow::kSaveVersion + 1));
    CHECK(c.ObjectCount() == 0);
}

TEST_CASE("the moisture driver saved and loaded continues exactly", "[firespread][save]")
{
    auto inputs = [](double hour)
    {
        MoistureInputs in;
        in.year = 1985;
        const int day = 192 + static_cast<int>(std::floor(hour / 24.0));
        const double hod = hour - 24.0 * std::floor(hour / 24.0);
        in.timeOfDay = static_cast<float>(hod / 24.0);
        in.timeInYear = static_cast<float>((static_cast<double>(day) + hod / 24.0) / 365.0);
        in.latitudeRad = -0.7f;
        in.weather.overcast = 0.1f;
        in.weather.windMs = 9.0f;
        return in;
    };
    MoistureDriver a;
    double h = 13.0;
    for (int k = 0; k < 400; ++k, h += 30.0 / 3600.0)
        a.Update(inputs(h));
    REQUIRE(a.Ready());
    SaveWriter w;
    a.Save(w);
    MoistureDriver b;
    {
        SaveReader r(w.Data());
        REQUIRE(b.Load(r, MoistureDriver::kSaveVersion));
    }
    for (int k = 0; k < 2000; ++k, h += 30.0 / 3600.0)
    {
        a.Update(inputs(h));
        b.Update(inputs(h));
    }
    SaveWriter wa, wb;
    a.Save(wa);
    b.Save(wb);
    CHECK(wa.Data() == wb.Data());
    CHECK(b.Sample(0).m1h == a.Sample(0).m1h);
    std::printf("UDFIRE-TEST;save=moisture;bytes=%zu\n", w.Size());
    MoistureDriver c;
    SaveReader r(w.Data());
    CHECK_FALSE(c.Load(r, MoistureDriver::kSaveVersion + 1));
    CHECK_FALSE(c.Ready());
}

TEST_CASE("the sync's record channels: deltas of changed words only, drops, a lost base found, a late snapshot",
          "[firespread][mp]")
{
    struct Rec
    {
        float a = 0.0f, b = 0.0f, noise = 0.0f;
        std::int32_t n = 0;
    };
    SyncSender tx;
    SyncReceiver early, late;
    std::vector<std::uint8_t> ignore(1, 0);
    ignore[0] = 1u << 2; // the third word (noise) never a reason to send
    auto send = [&](std::vector<Rec>& recs, std::vector<std::uint64_t> drops)
    {
        SaveWriter w;
        int n = 0;
        for (std::size_t k = 0; k < recs.size(); ++k)
            n += tx.Put(w, 100 + k, &recs[k], sizeof(Rec), false, &ignore) ? 1 : 0;
        for (std::uint64_t d : drops)
        {
            tx.Drop(w, d);
            n++;
        }
        SaveWriter out;
        out.Var(static_cast<std::uint64_t>(n));
        out.Bytes(w.Data().data(), w.Size());
        return out.Data();
    };
    auto apply = [](SyncReceiver& rx, const std::vector<unsigned char>& d, std::vector<Rec>& have, int& lost)
    {
        SaveReader r(d);
        const std::size_t n = r.Count(1);
        for (std::size_t m = 0; m < n; ++m)
        {
            std::uint64_t key = 0;
            bool drop = false;
            std::vector<unsigned char> rec;
            if (!rx.Take(r, key, rec, drop))
            {
                REQUIRE(r.Ok());
                lost++;
                continue;
            }
            const std::size_t k = static_cast<std::size_t>(key - 100);
            if (drop)
            {
                have[k] = Rec{-1.0f, -1.0f, -1.0f, -1};
                continue;
            }
            REQUIRE(rec.size() == sizeof(Rec));
            std::memcpy(&have[k], rec.data(), sizeof(Rec));
        }
        return r.Ok();
    };
    std::vector<Rec> recs(3), seenEarly(3), seenLate(3);
    recs[0] = {1.0f, 2.0f, 0.5f, 7};
    recs[1] = {3.0f, 4.0f, 0.5f, 8};
    recs[2] = {5.0f, 6.0f, 0.5f, 9};
    int lostEarly = 0, lostLate = 0;
    const auto d1 = send(recs, {});
    REQUIRE(apply(early, d1, seenEarly, lostEarly));
    // the noise word alone: nothing sent
    recs[1].noise = 0.9f;
    const auto d2 = send(recs, {});
    CHECK(d2.size() == 1);
    // one word of one record: a key, a size, a form, a mask byte, one word
    recs[2].b = 6.5f;
    const auto d3 = send(recs, {});
    CHECK(d3.size() == 1 + 8 + 1 + 1 + 1 + 4);
    REQUIRE(apply(early, d3, seenEarly, lostEarly));
    CHECK(seenEarly[2].b == 6.5f);
    CHECK(seenEarly[1].noise == 0.5f); // (as last sent: the noise rides with the next real change)
    // a late joiner: a delta against what it never had is lost (it asks for a
    // snapshot), the snapshot (the records as sent) brings it level
    recs[0].a = 1.5f;
    const auto d4 = send(recs, {});
    apply(late, d4, seenLate, lostLate);
    CHECK(lostLate == 1);
    SaveWriter snap;
    const int sn = tx.Snapshot(snap);
    SaveWriter snapOut;
    snapOut.Var(static_cast<std::uint64_t>(sn));
    snapOut.Bytes(snap.Data().data(), snap.Size());
    REQUIRE(apply(late, snapOut.Data(), seenLate, lostLate));
    REQUIRE(apply(early, d4, seenEarly, lostEarly));
    for (int k = 0; k < 3; ++k)
    {
        CHECK(seenLate[static_cast<std::size_t>(k)].a == seenEarly[static_cast<std::size_t>(k)].a);
        CHECK(seenLate[static_cast<std::size_t>(k)].b == seenEarly[static_cast<std::size_t>(k)].b);
        CHECK(seenLate[static_cast<std::size_t>(k)].n == seenEarly[static_cast<std::size_t>(k)].n);
    }
    // a drop: both forget it, the sender too (a new record of that key is whole)
    const auto d5 = send(recs, {101});
    REQUIRE(apply(early, d5, seenEarly, lostEarly));
    REQUIRE(apply(late, d5, seenLate, lostLate));
    CHECK(seenEarly[1].n == -1);
    CHECK(seenLate[1].n == -1);
    CHECK_FALSE(tx.Has(101));
    CHECK(lostEarly == 0);
}
