#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <Poseidon/Game/Guerrilla/GarrisonCache.hpp>
#include <Poseidon/Game/Guerrilla/TownPosts.hpp>
#include <Poseidon/IO/ParamFile/ParamFile.hpp>
#include <Poseidon/IO/Streams/QBStream.hpp>

#include <math.h>
#include <string.h>

using namespace Poseidon;
using namespace Poseidon::Guerrilla;
using Catch::Approx;

namespace
{

constexpr float kRadius = 150.0f; // the default zoneArea
const Vector3 kTown(5000.0f, 20.0f, 6000.0f);

float Flat(Vector3Par a, Vector3Par b)
{
    const float dx = a.X() - b.X();
    const float dz = a.Z() - b.Z();
    return sqrtf(dx * dx + dz * dz);
}

void AddRoad(AutoArray<TownRoadSample>& roads, float dx, float dz, bool shoulder = true)
{
    TownRoadSample s;
    s.road = Vector3(kTown.X() + dx, 20.0f, kTown.Z() + dz);
    // a post stands 7 m beside its road
    s.shoulder = Vector3(s.road.X() + (dz != 0 ? 7.0f : 0.0f), 20.0f, s.road.Z() + (dz != 0 ? 0.0f : 7.0f));
    s.hasShoulder = shoulder;
    roads.Add(s);
}

// a main street running west to east through the label, a link every 12.5 m
void MainStreet(AutoArray<TownRoadSample>& roads, bool shoulders = true)
{
    for (int i = -12; i <= 12; i++)
    {
        AddRoad(roads, 12.5f * (float)i, 0, shoulders);
    }
}

int Bodies(const TownPostPlan& plan, TownGroupRole role)
{
    int n = 0;
    for (int i = 0; i < plan.groups.Size(); i++)
    {
        n += plan.groups[i].role == role ? plan.groups[i].bodies : 0;
    }
    return n;
}

} // namespace

TEST_CASE("TownPosts - the default four man one approach and walk the street", "[game][guerrilla][townposts]")
{
    AutoArray<TownRoadSample> roads;
    MainStreet(roads);
    TownPostPlan plan;
    REQUIRE(TownPosts::Plan(roads, kTown, kRadius, 4, 12, plan));

    REQUIRE(plan.posts.Size() == 1);
    REQUIRE(plan.groups.Size() == 2);
    CHECK(plan.groups[0].role == TGRoleGuard); // guards first: the officer stands at the approach
    CHECK(plan.groups[0].post == 0);
    CHECK(plan.groups[0].bodies == 2);
    CHECK(plan.groups[1].role == TGRolePatrol);
    CHECK(plan.groups[1].bodies == 2);

    // at the edge of the town, inside the circle the support gate counts
    CHECK(Flat(plan.posts[0], kTown) >= kRadius * TownPosts::ApproachInner);
    CHECK(Flat(plan.posts[0], kTown) <= kRadius * TownPosts::ApproachOuter);

    REQUIRE(plan.circuit.Size() >= 2);
    REQUIRE(plan.circuit.Size() <= TownPosts::CircuitMaxPoints);
    for (int i = 0; i < plan.circuit.Size(); i++)
    {
        CHECK(Flat(plan.circuit[i], kTown) <= kRadius * TownPosts::CircuitOuter);
        CHECK(plan.circuit[i].Z() == Approx(kTown.Z())); // on the carriageway
        for (int j = i + 1; j < plan.circuit.Size(); j++)
        {
            CHECK(Flat(plan.circuit[i], plan.circuit[j]) >= TownPosts::CircuitMinLeg);
        }
    }
}

TEST_CASE("TownPosts - a larger garrison mans both ends of the street", "[game][guerrilla][townposts]")
{
    AutoArray<TownRoadSample> roads;
    MainStreet(roads);
    TownPostPlan plan;
    REQUIRE(TownPosts::Plan(roads, kTown, kRadius, 9, 12, plan));

    REQUIRE(plan.posts.Size() == 2);
    CHECK((plan.posts[0].X() - kTown.X()) * (plan.posts[1].X() - kTown.X()) < 0); // west and east
    CHECK(Bodies(plan, TGRoleGuard) == 4);
    CHECK(Bodies(plan, TGRolePatrol) == 5);
}

TEST_CASE("TownPosts - one road in gives one post", "[game][guerrilla][townposts]")
{
    AutoArray<TownRoadSample> roads;
    for (int i = 0; i <= 12; i++)
    {
        AddRoad(roads, 0, 12.5f * (float)i);
    }
    TownPostPlan plan;
    REQUIRE(TownPosts::Plan(roads, kTown, kRadius, 12, 12, plan));
    CHECK(plan.posts.Size() == 1);
    CHECK(Bodies(plan, TGRoleGuard) == 6);
    CHECK(Bodies(plan, TGRolePatrol) == 6);
}

TEST_CASE("TownPosts - the split never loses or invents a body", "[game][guerrilla][townposts]")
{
    AutoArray<TownRoadSample> roads;
    MainStreet(roads);
    for (int roster = 1; roster <= 24; roster++)
    {
        for (int groupSize = 1; groupSize <= 12; groupSize++)
        {
            CAPTURE(roster, groupSize);
            TownPostPlan plan;
            REQUIRE(TownPosts::Plan(roads, kTown, kRadius, roster, groupSize, plan));
            CHECK(Bodies(plan, TGRoleGuard) + Bodies(plan, TGRolePatrol) == roster);
            for (int g = 0; g < plan.groups.Size(); g++)
            {
                CHECK(plan.groups[g].bodies >= 1);
                CHECK(plan.groups[g].bodies <= groupSize);
                CHECK((plan.groups[g].role == TGRolePatrol || plan.groups[g].post < plan.posts.Size()));
            }
        }
    }
}

TEST_CASE("TownPosts - the same town always gives the same plan", "[game][guerrilla][townposts]")
{
    AutoArray<TownRoadSample> roads;
    MainStreet(roads);
    TownPostPlan a;
    TownPostPlan b;
    REQUIRE(TownPosts::Plan(roads, kTown, kRadius, 8, 12, a));
    REQUIRE(TownPosts::Plan(roads, kTown, kRadius, 8, 12, b));
    REQUIRE(a.posts.Size() == b.posts.Size());
    REQUIRE(a.circuit.Size() == b.circuit.Size());
    for (int i = 0; i < a.posts.Size(); i++)
    {
        CHECK(Flat(a.posts[i], b.posts[i]) == 0.0f);
    }
    for (int i = 0; i < a.circuit.Size(); i++)
    {
        CHECK(Flat(a.circuit[i], b.circuit[i]) == 0.0f);
    }
}

TEST_CASE("TownPosts - edge rosters and towns", "[game][guerrilla][townposts]")
{
    AutoArray<TownRoadSample> roads;
    TownPostPlan plan;

    SECTION("no roads: the caller keeps the old placement")
    {
        CHECK_FALSE(TownPosts::Plan(roads, kTown, kRadius, 4, 12, plan));
        CHECK(plan.groups.Size() == 0);
    }
    SECTION("roads, but nowhere to stand beside them")
    {
        MainStreet(roads, false);
        CHECK_FALSE(TownPosts::Plan(roads, kTown, kRadius, 4, 12, plan));
        CHECK(plan.groups.Size() == 0);
    }
    SECTION("no defenders left")
    {
        MainStreet(roads);
        CHECK_FALSE(TownPosts::Plan(roads, kTown, kRadius, 0, 12, plan));
    }
    SECTION("the last survivor holds the approach")
    {
        MainStreet(roads);
        REQUIRE(TownPosts::Plan(roads, kTown, kRadius, 1, 12, plan));
        REQUIRE(plan.groups.Size() == 1);
        CHECK(plan.groups[0].role == TGRoleGuard);
    }
    SECTION("a road only at the edge has no circuit: everyone stands guard")
    {
        AddRoad(roads, 115.0f, 0);
        REQUIRE(TownPosts::Plan(roads, kTown, kRadius, 4, 12, plan));
        CHECK(plan.circuit.Size() == 0);
        CHECK(Bodies(plan, TGRoleGuard) == 4);
    }
}

TEST_CASE("GarrisonCache - townPosts key", "[game][guerrilla][townposts]")
{
    auto load = [](const char* config, GarrisonCache& cache)
    {
        ParamFile file;
        QIStream in(config, strlen(config));
        file.Parse(in);
        cache.LoadFromParams(file.FindEntry("CfgGuerrillaZones"));
    };
    GarrisonCache cache;
    load("class CfgGuerrillaZones { tickInterval = 3; };\n", cache);
    CHECK(cache.Tuning().townPosts);
    load("class CfgGuerrillaZones { townPosts = 0; };\n", cache);
    CHECK_FALSE(cache.Tuning().townPosts);
    CHECK_FALSE(cache.IsGuardGroup(0, nullptr));
}
