// RoadNet: joining road pieces into a net, and the route search behind the
// gmRoadPath script command (issue #221).

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <Poseidon/World/Scene/Object.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/World/Terrain/Roads.hpp>

#include <memory>
#include <vector>

using namespace Poseidon;

namespace
{
constexpr float LinkLength = 25.0f;

// a chain of straight 25 m road pieces along +X, joined end to end
struct RoadChain
{
    std::vector<Ref<ObjectPlain>> objects;
    std::vector<std::unique_ptr<RoadLink>> links;

    explicit RoadChain(int count, float z = 0)
    {
        for (int i = 0; i < count; i++)
        {
            objects.push_back(new ObjectPlain(nullptr, i));
            Vector3 ends[2] = {Vector3(i * LinkLength, 0, z), Vector3((i + 1) * LinkLength, 0, z)};
            links.push_back(std::make_unique<RoadLink>(objects.back(), ends, 2));
        }
        for (int i = 0; i + 1 < count; i++)
        {
            links[i]->SetConnection(1, links[i + 1].get());
            links[i + 1]->SetConnection(0, links[i].get());
        }
    }
};

class GlobalLandscapeScope
{
  public:
    explicit GlobalLandscapeScope(Landscape* landscape) : _previous(GLandscape) { GLandscape = landscape; }
    ~GlobalLandscapeScope() { GLandscape = _previous; }

  private:
    Landscape* _previous;
};
} // namespace

TEST_CASE("Road net joins pieces longer than a land square", "[World][Roads]")
{
    Landscape landscape(nullptr, nullptr);
    GlobalLandscapeScope globalLandscape(&landscape);
    const float piece = 1.25f * LandGrid; // LoBo asf50_125: 62.5 m on a 50 m grid
    const int count = 9;
    REQUIRE(count * piece < LandRange * LandGrid);

    RoadNet net;
    net.Scan(&landscape); // an empty landscape: sizes the net
    std::vector<Ref<ObjectPlain>> objects;
    std::vector<RoadLink*> links;
    for (int i = 0; i < count; i++)
    {
        objects.push_back(new ObjectPlain(nullptr, i));
        const Vector3 centre((i + 0.5f) * piece, 0, 1);
        objects.back()->SetPosition(centre);
        Vector3 ends[2] = {Vector3(i * piece, 0, 1), Vector3((i + 1) * piece, 0, 1)};
        links.push_back(new RoadLink(objects.back(), ends, 2));
        net.GetRoadList(toIntFloor(centre.X() * InvLandGrid), 0).Add(links.back());
    }

    net.Connect();

    for (int i = 0; i + 1 < count; i++)
    {
        INFO("piece " << i);
        CHECK(links[i]->Connections()[1] == links[i + 1]);
        CHECK(links[i + 1]->Connections()[0] == links[i]);
    }
    AutoArray<Vector3> route;
    CHECK(net.FindRoute(Vector3(1, 0, 1), Vector3(count * piece - 1, 0, 1), route));
    CHECK(route.Size() == count + 1);
}

TEST_CASE("Road route follows a road far past the AI's 100-link hop", "[World][Roads]")
{
    RoadChain road(400);
    const Vector3 from(5, 0, 0);
    const Vector3 to(399 * LinkLength + 20, 0, 0);

    AutoArray<Vector3> route;
    REQUIRE(FindRoadRoute(road.links.front().get(), from, road.links.back().get(), to, route));

    // both ends and the 399 crossings, in travel order
    REQUIRE(route.Size() == 401);
    CHECK(route[0].X() == Catch::Approx(from.X()));
    CHECK(route[1].X() == Catch::Approx(LinkLength));
    CHECK(route[400].X() == Catch::Approx(to.X()));
    for (int i = 1; i < route.Size(); i++)
    {
        REQUIRE(route[i].X() > route[i - 1].X());
    }
}

TEST_CASE("Road route within one link is its two end points", "[World][Roads]")
{
    RoadChain road(1);
    AutoArray<Vector3> route;
    REQUIRE(FindRoadRoute(road.links[0].get(), Vector3(2, 0, 0), road.links[0].get(), Vector3(20, 0, 0), route));
    REQUIRE(route.Size() == 2);
}

TEST_CASE("Road route takes the shorter way round", "[World][Roads]")
{
    // link 0 forks to link 1 (straight on) and to a detour that also ends at link 2
    RoadChain road(3);
    Ref<ObjectPlain> object = new ObjectPlain(nullptr, 100);
    Vector3 ends[2] = {Vector3(LinkLength, 0, 0), Vector3(2 * LinkLength, 0, 0)};
    RoadLink detour(object, ends, 2);
    Vector3 far(1.5f * LinkLength, 0, 300);
    Ref<ObjectPlain> farObject = new ObjectPlain(nullptr, 101);
    Vector3 farEnds[2] = {far, ends[1]};
    RoadLink farLink(farObject, farEnds, 2);
    road.links[0]->AddConnection(ends[0], &detour);
    detour.SetConnection(0, road.links[0].get());
    detour.AddConnection(far, &farLink);
    farLink.SetConnection(0, &detour);
    farLink.SetConnection(1, road.links[2].get());

    AutoArray<Vector3> route;
    REQUIRE(FindRoadRoute(road.links[0].get(), Vector3(0, 0, 0), road.links[2].get(), Vector3(3 * LinkLength, 0, 0),
                          route));
    for (int i = 0; i < route.Size(); i++)
    {
        CHECK(route[i].Z() == Catch::Approx(0.0f));
    }
}

TEST_CASE("Road route passes a parked vehicle's lock but not a missing road", "[World][Roads]")
{
    RoadChain road(5);
    const Vector3 from(1, 0, 0);
    const Vector3 to(5 * LinkLength - 1, 0, 0);
    AutoArray<Vector3> route;

    road.links[0]->Lock(); // the vehicle asking stands here
    road.links[2]->Lock();
    REQUIRE(FindRoadRoute(road.links[0].get(), from, road.links[4].get(), to, route));
    REQUIRE(route.Size() == 6);

    road.objects[2] = nullptr; // the piece of road is gone
    REQUIRE(road.links[2]->IsDestroyed());
    REQUIRE_FALSE(FindRoadRoute(road.links[0].get(), from, road.links[4].get(), to, route));
    REQUIRE(route.Size() == 0);
}

TEST_CASE("Road route fails between unconnected roads and off the road", "[World][Roads]")
{
    RoadChain a(3);
    RoadChain b(3, 500);
    AutoArray<Vector3> route;
    REQUIRE_FALSE(FindRoadRoute(a.links[0].get(), Vector3(0, 0, 0), b.links[0].get(), Vector3(0, 0, 500), route));
    REQUIRE_FALSE(FindRoadRoute(nullptr, Vector3(0, 0, 0), b.links[0].get(), Vector3(0, 0, 500), route));
    REQUIRE(route.Size() == 0);
}
