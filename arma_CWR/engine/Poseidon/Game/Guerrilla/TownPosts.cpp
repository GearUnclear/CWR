#include <Poseidon/Game/Guerrilla/TownPosts.hpp>

#include <float.h>
#include <math.h>

namespace Poseidon::Guerrilla
{

namespace
{

float FlatDistSq(Vector3Par a, Vector3Par b)
{
    const float dx = a.X() - b.X();
    const float dz = a.Z() - b.Z();
    return dx * dx + dz * dz;
}

float Sq(float v)
{
    return v * v;
}

float NearestSq(const AutoArray<Vector3>& picked, Vector3Par pos)
{
    float best = FLT_MAX;
    for (int i = 0; i < picked.Size(); i++)
    {
        const float d2 = FlatDistSq(picked[i], pos);
        best = d2 < best ? d2 : best;
    }
    return best;
}

void AddGroups(AutoArray<TownGroupPlan>& groups, TownGroupRole role, int bodies, int post, int groupSize)
{
    while (bodies > 0)
    {
        TownGroupPlan g;
        g.role = role;
        g.bodies = bodies < groupSize ? bodies : groupSize;
        g.post = post;
        groups.Add(g);
        bodies -= g.bodies;
    }
}

} // namespace

void TownPosts::PickPosts(const AutoArray<TownRoadSample>& roads, Vector3Par centre, float radius, int maxPosts,
                          AutoArray<Vector3>& posts)
{
    posts.Clear();
    // the first post: the approach farthest out inside the band
    int first = -1;
    float firstD2 = -1;
    for (int i = 0; i < roads.Size(); i++)
    {
        const float d2 = FlatDistSq(roads[i].shoulder, centre);
        if (roads[i].hasShoulder && d2 >= Sq(radius * ApproachInner) && d2 <= Sq(radius * ApproachOuter) &&
            d2 > firstD2)
        {
            first = i;
            firstD2 = d2;
        }
    }
    if (first < 0)
    {
        return;
    }
    posts.Add(roads[first].shoulder);
    // the next ones: each time the approach farthest from every post so far
    while (posts.Size() < maxPosts)
    {
        int next = -1;
        float nextD2 = Sq(radius * ApproachSpacing);
        for (int i = 0; i < roads.Size(); i++)
        {
            const float d2 = FlatDistSq(roads[i].shoulder, centre);
            if (!roads[i].hasShoulder || d2 < Sq(radius * ApproachInner) || d2 > Sq(radius * ApproachOuter))
            {
                continue;
            }
            const float apart = NearestSq(posts, roads[i].shoulder);
            if (apart >= nextD2)
            {
                next = i;
                nextD2 = apart;
            }
        }
        if (next < 0)
        {
            return;
        }
        posts.Add(roads[next].shoulder);
    }
}

void TownPosts::PickCircuit(const AutoArray<TownRoadSample>& roads, Vector3Par centre, float radius,
                            AutoArray<Vector3>& circuit)
{
    circuit.Clear();
    // farthest-point sampling from the link nearest the centre, then the
    // points are walked in order of bearing, so the legs do not cross town
    AutoArray<Vector3> picked;
    int start = -1;
    float startD2 = Sq(radius * CircuitOuter);
    for (int i = 0; i < roads.Size(); i++)
    {
        const float d2 = FlatDistSq(roads[i].road, centre);
        if (d2 <= startD2 && (start < 0 || d2 < startD2))
        {
            start = i;
            startD2 = d2;
        }
    }
    if (start < 0)
    {
        return;
    }
    picked.Add(roads[start].road);
    while (picked.Size() < CircuitMaxPoints)
    {
        int next = -1;
        float nextD2 = Sq(CircuitMinLeg);
        for (int i = 0; i < roads.Size(); i++)
        {
            if (FlatDistSq(roads[i].road, centre) > Sq(radius * CircuitOuter))
            {
                continue;
            }
            const float apart = NearestSq(picked, roads[i].road);
            if (apart > nextD2)
            {
                next = i;
                nextD2 = apart;
            }
        }
        if (next < 0)
        {
            break;
        }
        picked.Add(roads[next].road);
    }
    if (picked.Size() < 2)
    {
        return; // one point is a post, not a circuit
    }

    Vector3 mid = VZero;
    for (int i = 0; i < picked.Size(); i++)
    {
        mid += picked[i];
    }
    mid *= 1.0f / (float)picked.Size();
    while (picked.Size() > 0)
    {
        int best = 0;
        float bestAngle = FLT_MAX;
        for (int i = 0; i < picked.Size(); i++)
        {
            const float angle = atan2f(picked[i].X() - mid.X(), picked[i].Z() - mid.Z());
            if (angle < bestAngle)
            {
                best = i;
                bestAngle = angle;
            }
        }
        circuit.Add(picked[best]);
        picked.Delete(best);
    }
}

bool TownPosts::Plan(const AutoArray<TownRoadSample>& roads, Vector3Par centre, float radius, int roster, int groupSize,
                     TownPostPlan& plan)
{
    plan.posts.Clear();
    plan.circuit.Clear();
    plan.groups.Clear();
    if (roster < 1 || radius <= 0)
    {
        return false;
    }
    groupSize = groupSize < 1 ? 1 : groupSize;

    PickCircuit(roads, centre, radius, plan.circuit);
    // half the roster stands guard (the odd man with the patrol); a single
    // defender, or a town with nowhere to walk, is all guards
    const bool patrol = plan.circuit.Size() >= 2 && roster >= 2;
    const int guards = patrol ? roster / 2 : roster;
    PickPosts(roads, centre, radius, guards >= 2 * GuardsPerPost ? 2 : 1, plan.posts);
    if (plan.posts.Size() == 0)
    {
        plan.circuit.Clear();
        return false;
    }

    const int nPosts = plan.posts.Size();
    for (int p = 0; p < nPosts; p++)
    {
        const int bodies = guards / nPosts + (p < guards % nPosts ? 1 : 0);
        AddGroups(plan.groups, TGRoleGuard, bodies, p, groupSize);
    }
    AddGroups(plan.groups, TGRolePatrol, roster - guards, -1, groupSize);
    return true;
}

} // namespace Poseidon::Guerrilla
