#pragma once

// Pure math of what a kaiju's beam touches (kjBeamTouch, KaijuBeam.cpp). No
// engine types, so the unit tests can pin it without a world.
//
// The beam the player sees is the core of the pieces kj\beam\fns.sqf
// KJ_beam_fnDraw lays from the mouth along one line, out to the drawn length.
// The ground hides whatever lies past the first place the core meets it, so
// the visible beam is that line cut at its first terrain contact. The beam may
// only touch what that visible core passes through (an object's box within the
// core radius of the line), and, where the core meets the ground, what lies
// within a small splash of that point. Between two tests the beam is swept:
// the lines in between are sampled closely enough that a thin core cannot skip
// an object.
//
// Axes are the engine's: y is up.

#include <cmath>

namespace Poseidon::Kaiju
{

struct BeamV3
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

inline BeamV3 BeamAdd(const BeamV3& a, const BeamV3& b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline BeamV3 BeamSub(const BeamV3& a, const BeamV3& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline BeamV3 BeamMul(const BeamV3& a, float s)
{
    return {a.x * s, a.y * s, a.z * s};
}
inline float BeamDot(const BeamV3& a, const BeamV3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float BeamLen(const BeamV3& a)
{
    return std::sqrt(BeamDot(a, a));
}
inline BeamV3 BeamLerp(const BeamV3& a, const BeamV3& b, float s)
{
    return {a.x + (b.x - a.x) * s, a.y + (b.y - a.y) * s, a.z + (b.z - a.z) * s};
}
// a unit vector, or (0, 0, 1) for one too short to have a direction
inline BeamV3 BeamUnit(const BeamV3& a)
{
    const float l = BeamLen(a);
    if (l < 1e-6f)
    {
        return {0.0f, 0.0f, 1.0f};
    }
    return BeamMul(a, 1.0f / l);
}

// The closest point of the box [lo, hi] to p, and the distance to it (0 inside).
inline float BeamPointBoxDist(const BeamV3& p, const BeamV3& lo, const BeamV3& hi, BeamV3* onBox = nullptr)
{
    BeamV3 q;
    q.x = p.x < lo.x ? lo.x : (p.x > hi.x ? hi.x : p.x);
    q.y = p.y < lo.y ? lo.y : (p.y > hi.y ? hi.y : p.y);
    q.z = p.z < lo.z ? lo.z : (p.z > hi.z ? hi.z : p.z);
    if (onBox)
    {
        *onBox = q;
    }
    return BeamLen(BeamSub(p, q));
}

// The least distance between the segment a..b and the box [lo, hi]; *tOut is
// where on the segment (0 at a, 1 at b) and *onBox the box's closest point.
// The distance from a convex box is convex along a line, so a golden-section
// search finds the minimum (to well under a millimetre on a 1 km segment).
inline float BeamSegmentBoxDist(const BeamV3& a, const BeamV3& b, const BeamV3& lo, const BeamV3& hi,
                                float* tOut = nullptr, BeamV3* onBox = nullptr)
{
    const BeamV3 d = BeamSub(b, a);
    auto f = [&](float t) { return BeamPointBoxDist(BeamAdd(a, BeamMul(d, t)), lo, hi); };
    const float g = 0.6180339887f;
    float l = 0.0f, h = 1.0f;
    float m1 = h - g * (h - l), m2 = l + g * (h - l);
    float f1 = f(m1), f2 = f(m2);
    for (int i = 0; i < 64 && (h - l) > 1e-7f; ++i)
    {
        if (f1 <= f2)
        {
            h = m2;
            m2 = m1;
            f2 = f1;
            m1 = h - g * (h - l);
            f1 = f(m1);
        }
        else
        {
            l = m1;
            m1 = m2;
            f1 = f2;
            m2 = l + g * (h - l);
            f2 = f(m2);
        }
    }
    float t = 0.5f * (l + h);
    float best = f(t);
    // the ends (a flat minimum at an end converges there anyway; this pins it)
    const float f0 = f(0.0f), fe = f(1.0f);
    if (f0 < best)
    {
        best = f0;
        t = 0.0f;
    }
    if (fe < best)
    {
        best = fe;
        t = 1.0f;
    }
    if (tOut)
    {
        *tOut = t;
    }
    if (onBox)
    {
        BeamPointBoxDist(BeamAdd(a, BeamMul(d, t)), lo, hi, onBox);
    }
    return best;
}

// One pose of the drawn beam: the mouth, the unit direction, the drawn length.
struct BeamPose
{
    BeamV3 mouth;
    BeamV3 dir{0.0f, 0.0f, 1.0f};
    float drawnLen = 0.0f;
};

// The visible beam: how far along it the core is seen (the first terrain
// contact, or the drawn length), and whether it ends on the ground there.
struct BeamVisible
{
    float len = 0.0f;
    bool ground = false;
    BeamV3 hit; // the end of the visible core (on the ground when ground)
};

// Steps of the terrain walk (m) and the bisections that follow a contact.
constexpr float kBeamGroundStepM = 2.0f;
constexpr int kBeamGroundBisect = 20;

// The visible part of a pose: the core walked out from the mouth in
// kBeamGroundStepM steps until it is at or under groundY(x, z), then narrowed.
// A mouth already under the ground sees nothing (length 0, ground).
template <class GroundY>
inline BeamVisible BeamVisibleOf(const BeamPose& p, GroundY groundY, float stepM = kBeamGroundStepM)
{
    BeamVisible v;
    const float total = p.drawnLen > 0.0f ? p.drawnLen : 0.0f;
    auto below = [&](float s) {
        const BeamV3 q = BeamAdd(p.mouth, BeamMul(p.dir, s));
        return q.y <= groundY(q.x, q.z);
    };
    if (below(0.0f))
    {
        v.len = 0.0f;
        v.ground = true;
        v.hit = p.mouth;
        return v;
    }
    float lo = 0.0f, hi = -1.0f;
    float s = stepM;
    while (lo < total)
    {
        if (s > total)
        {
            s = total;
        }
        if (below(s))
        {
            hi = s;
            break;
        }
        lo = s;
        s += stepM;
    }
    if (hi < 0.0f)
    {
        v.len = total;
        v.ground = false;
        v.hit = BeamAdd(p.mouth, BeamMul(p.dir, total));
        return v;
    }
    for (int i = 0; i < kBeamGroundBisect; ++i)
    {
        const float m = 0.5f * (lo + hi);
        if (below(m))
        {
            hi = m;
        }
        else
        {
            lo = m;
        }
    }
    v.len = hi;
    v.ground = true;
    v.hit = BeamAdd(p.mouth, BeamMul(p.dir, hi));
    return v;
}

// A pose between two (s = 0: a, 1: b): mouth and length blended, direction
// blended and renormalised (the beam turns about the mouth between two frames).
inline BeamPose BeamPoseLerp(const BeamPose& a, const BeamPose& b, float s)
{
    BeamPose p;
    p.mouth = BeamLerp(a.mouth, b.mouth, s);
    p.dir = BeamUnit(BeamLerp(a.dir, b.dir, s));
    p.drawnLen = a.drawnLen + (b.drawnLen - a.drawnLen) * s;
    return p;
}

// Sweep sampling: how many steps between two poses whose visible ends are
// moveM apart, so no two neighbouring lines are further apart than spacingM
// (at least 1, at most cap; a jump wider than cap * spacingM is not swept:
// the caller then tests the new pose alone).
constexpr int kBeamSweepCap = 96;
inline int BeamSweepSteps(float moveM, float spacingM, int cap = kBeamSweepCap)
{
    if (!(moveM > 0.0f))
    {
        return 1;
    }
    if (spacingM < 0.05f)
    {
        spacingM = 0.05f;
    }
    const float n = std::ceil(moveM / spacingM);
    if (n > (float)cap)
    {
        return 0;
    }
    return n < 1.0f ? 1 : (int)n;
}

// Does the visible beam of one pose touch the box [lo, hi]? The core (radius
// coreR about the visible line) or, when it ends on the ground, the splash
// (radius splashR about that point). *contact is the box's point nearest the
// beam, *gapM the distance from the core's axis (or the splash centre).
inline bool BeamTouchesBox(const BeamPose& p, const BeamVisible& v, float coreR, float splashR, const BeamV3& lo,
                           const BeamV3& hi, BeamV3* contact = nullptr, float* gapM = nullptr)
{
    if (v.len > 0.0f)
    {
        BeamV3 q;
        const float d = BeamSegmentBoxDist(p.mouth, v.hit, lo, hi, nullptr, &q);
        if (d <= coreR)
        {
            if (contact)
            {
                *contact = q;
            }
            if (gapM)
            {
                *gapM = d;
            }
            return true;
        }
    }
    if (v.ground && splashR > 0.0f)
    {
        BeamV3 q;
        const float d = BeamPointBoxDist(v.hit, lo, hi, &q);
        if (d <= splashR)
        {
            if (contact)
            {
                *contact = q;
            }
            if (gapM)
            {
                *gapM = d;
            }
            return true;
        }
    }
    return false;
}

} // namespace Poseidon::Kaiju
