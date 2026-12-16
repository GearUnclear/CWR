#pragma once

// Guerrilla Mode town posts - where a town's garrison stands (issue #72).
// An administered town used to scatter its defenders at random around the
// map label, all in one group.  This planner splits the roster into fixed
// guards at the road approaches and a street patrol, from nothing but the
// town's own road links.  Pure and deterministic: the same roads and the
// same roster always give the same posts, so a town that is cached out and
// back in mans the same corners.  GarrisonCache owns the world side (the road
// survey, the group creation, the waypoints).

#include <Poseidon/Foundation/Containers/Array.hpp>
#include <Poseidon/Foundation/Math/Math3D.hpp>

namespace Poseidon::Guerrilla
{

// one usable road link of the town: dry, connected to the town's main road
struct TownRoadSample
{
    Vector3 road = VZero;     // the link centre, where a patrol walks
    Vector3 shoulder = VZero; // a standing spot beside the carriageway
    bool hasShoulder = false; // the spot is clear of road, water and objects
};

enum TownGroupRole
{
    TGRoleGuard,  // holds one approach, does not chase a suspicion
    TGRolePatrol, // walks the street circuit, answers a suspicion
};

struct TownGroupPlan
{
    TownGroupRole role = TGRoleGuard;
    int bodies = 0;
    int post = -1; // index into TownPostPlan::posts (guards only)
};

struct TownPostPlan
{
    AutoArray<Vector3> posts;   // guard anchors, one per manned approach
    AutoArray<Vector3> circuit; // patrol route; empty = the town has no circuit
    AutoArray<TownGroupPlan> groups;
};

class TownPosts
{
  public:
    // approaches are taken from the road links between these shares of the
    // presence radius (zoneArea): at the edge of the town, and still inside
    // the circle the support gate counts
    static constexpr float ApproachInner = 0.55f;
    static constexpr float ApproachOuter = 0.85f;
    // two guard posts closer than this share of the radius are one post
    static constexpr float ApproachSpacing = 0.8f;
    // patrol legs stay inside this share of the radius
    static constexpr float CircuitOuter = 0.7f;
    static constexpr int CircuitMaxPoints = 4;
    static constexpr float CircuitMinLeg = 25.0f; // m between circuit points
    // a second approach is manned only when each post still gets two men
    static constexpr int GuardsPerPost = 2;

    // Fill the plan.  False = the town has no usable approach (no roads, all
    // wet or built over) and the caller keeps its old placement.  The bodies
    // of plan.groups always add up to the roster, whatever the split.
    static bool Plan(const AutoArray<TownRoadSample>& roads, Vector3Par centre, float radius, int roster, int groupSize,
                     TownPostPlan& plan);

  private:
    static void PickPosts(const AutoArray<TownRoadSample>& roads, Vector3Par centre, float radius, int maxPosts,
                          AutoArray<Vector3>& posts);
    static void PickCircuit(const AutoArray<TownRoadSample>& roads, Vector3Par centre, float radius,
                            AutoArray<Vector3>& circuit);
};

} // namespace Poseidon::Guerrilla
