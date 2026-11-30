// kjBeamTouch: what a kaiju's drawn beam touches (kj\beam\fns.sqf KJ_beam_fnBurn).
// The maths is KaijuBeamMath.hpp; this file reads the world: the terrain the
// visible beam is cut at, and the objects whose boxes it passes through.
// Registered in KaijuCommands.cpp (kjBeamTouch, kjBeamTouchVersion).

#include <Poseidon/Game/Kaiju/KaijuBeam.hpp>
#include <Poseidon/Game/Kaiju/KaijuBeamMath.hpp>
#include <Poseidon/Game/Commands/GameStateExt.hpp>
#include <Poseidon/Game/Commands/GameStateExtCommon.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Graphics/Rendering/Shape/Shape.hpp>
#include <Poseidon/World/Entities/Vehicles/Air/Airplane.hpp>
#include <Poseidon/World/Entities/Vehicles/Air/Helicopter.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/Foundation/Logging/Logging.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Poseidon;

namespace Poseidon::Kaiju
{
namespace
{
bool ReadV3(GameValuePar v, BeamV3& out)
{
    if (v.GetType() != GameArray)
    {
        return false;
    }
    const GameArrayType& a = v;
    if (a.Size() != 3 || a[0].GetType() != GameScalar || a[1].GetType() != GameScalar ||
        a[2].GetType() != GameScalar)
    {
        return false;
    }
    // the script's [x, y north, z up] to the engine's (x, y up, z north)
    out.x = (float)a[0];
    out.y = (float)a[2];
    out.z = (float)a[1];
    return true;
}

GameValue V3Value(const GameState* state, const BeamV3& p)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    array.Resize(3);
    array[0] = p.x;
    array[1] = p.z;
    array[2] = p.y;
    return value;
}

bool ReadPose(GameValuePar mouth, GameValuePar dir, GameValuePar len, BeamPose& p)
{
    if (!ReadV3(mouth, p.mouth) || !ReadV3(dir, p.dir) || len.GetType() != GameScalar)
    {
        return false;
    }
    p.dir = BeamUnit(p.dir);
    p.drawnLen = (float)len;
    return true;
}

// the ground the visible beam is cut at: the terrain, or the sea's surface over it
float GroundY(float x, float z)
{
    const float t = GLandscape->SurfaceY(x, z);
    const float sea = GLandscape->GetSeaLevel();
    return t > sea ? t : sea;
}

// The object's box in its own frame, in metres (geometry level, else the
// first level, else the whole shape's), like FireSpreadWorld's WreckBounds.
bool ObjectBox(const Object* o, BeamV3& lo, BeamV3& hi)
{
    const LODShape* sh = o->GetShape();
    if (!sh)
    {
        return false;
    }
    Vector3 l, h;
    const Shape* lv = sh->GeometryLevel();
    if (!lv || lv->NVertex() < 4)
    {
        lv = sh->NLevels() > 0 ? sh->Level(0) : nullptr;
    }
    if (lv && lv->NVertex() >= 4)
    {
        l = lv->Min();
        h = lv->Max();
    }
    else
    {
        l = sh->Min();
        h = sh->Max();
    }
    if (!(h.X() > l.X()) || !(h.Y() > l.Y()) || !(h.Z() > l.Z()))
    {
        return false;
    }
    const float s = o->Scale();
    lo = {l.X() * s, l.Y() * s, l.Z() * s};
    hi = {h.X() * s, h.Y() * s, h.Z() * s};
    return true;
}

struct Sub
{
    BeamPose pose;
    BeamVisible vis;
};

float PointSegDist(const BeamV3& p, const BeamV3& a, const BeamV3& b)
{
    const BeamV3 d = BeamSub(b, a);
    const float dd = BeamDot(d, d);
    float t = dd > 1e-9f ? BeamDot(BeamSub(p, a), d) / dd : 0.0f;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return BeamLen(BeamSub(p, BeamAdd(a, BeamMul(d, t))));
}
} // namespace

GameValue BeamTouchVersion(const GameState*)
{
    return 1.0f;
}

// kjBeamTouch [owner, mouth, dir, drawnLen, coreR, splashR, prev, airOnly]
//   mouth [x, y, z above sea level], dir [x, y, z] (any length), drawnLen m:
//   the beam as KJ_beam_fnDraw laid it this frame; coreR: its core's radius;
//   splashR: the splash where the core meets the ground (0: none); prev: []
//   or [mouth, dir, drawnLen] of the last test, so the lines in between are
//   swept; airOnly: only aircraft are tested (the sky phase).
// -> [visible length, [x, y, z] where the core meets the ground or [],
//     [[object, [x, y, z] the point of it nearest the beam, gap m], ...]]
//   or [] on a malformed argument. The owner is never in the list.
GameValue BeamTouch(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& out = value;
    const GameArrayType& a = oper;
    if (!GLandscape || a.Size() < 8 || a[4].GetType() != GameScalar || a[5].GetType() != GameScalar ||
        a[6].GetType() != GameArray || a[7].GetType() != GameBool)
    {
        return value;
    }
    BeamPose cur;
    if (!ReadPose(a[1], a[2], a[3], cur))
    {
        return value;
    }
    Object* owner = a[0].GetType() == GameObject ? GetObject(a[0]) : nullptr;
    const float coreR = (float)a[4] > 0.0f ? (float)a[4] : 0.0f;
    const float splashR = (float)a[5] > 0.0f ? (float)a[5] : 0.0f;
    const bool airOnly = (bool)a[7];
    auto ground = [](float x, float z) { return GroundY(x, z); };

    std::vector<Sub> subs;
    const BeamVisible curVis = BeamVisibleOf(cur, ground);
    const GameArrayType& pv = a[6];
    BeamPose prev;
    if (pv.Size() == 3 && ReadPose(pv[0], pv[1], pv[2], prev))
    {
        const BeamVisible prevVis = BeamVisibleOf(prev, ground);
        const float move = std::max(BeamLen(BeamSub(curVis.hit, prevVis.hit)), BeamLen(BeamSub(cur.mouth, prev.mouth)));
        const int n = BeamSweepSteps(move, std::max(coreR, 0.25f));
        for (int k = 1; k < n; ++k)
        {
            Sub s;
            s.pose = BeamPoseLerp(prev, cur, (float)k / (float)n);
            s.vis = BeamVisibleOf(s.pose, ground);
            subs.push_back(s);
        }
        if (n >= 1)
        {
            subs.push_back({prev, prevVis});
        }
    }
    subs.push_back({cur, curVis});

    // the ground the swept beam covers, for the object grid
    BeamV3 mn = cur.mouth, mx = cur.mouth;
    for (const Sub& s : subs)
    {
        for (const BeamV3& p : {s.pose.mouth, s.vis.hit})
        {
            mn.x = std::min(mn.x, p.x);
            mn.z = std::min(mn.z, p.z);
            mx.x = std::max(mx.x, p.x);
            mx.z = std::max(mx.z, p.z);
        }
    }
    const float reach = coreR + splashR;
    int xMin, xMax, zMin, zMax;
    ObjRadiusRectangle(xMin, xMax, zMin, zMax, Vector3(mn.x, 0, mn.z), Vector3(mx.x, 0, mx.z), reach);

    GameValue listValue = state->CreateGameValue(GameArray);
    GameArrayType& list = listValue;
    int tested = 0;
    for (int x = xMin; x <= xMax; x++)
    {
        for (int z = zMin; z <= zMax; z++)
        {
            const ObjectList& objs = GLandscape->GetObjects(z, x);
            for (int i = 0; i < objs.Size(); i++)
            {
                Object* o = objs[i];
                if (!o || o == owner)
                {
                    continue;
                }
                if (airOnly && !dynamic_cast<Helicopter*>(o) && !dynamic_cast<Airplane*>(o))
                {
                    continue;
                }
                BeamV3 lo, hi;
                if (!ObjectBox(o, lo, hi))
                {
                    continue;
                }
                // a cheap sphere round the object's origin first
                const float rx = std::max(std::fabs(lo.x), std::fabs(hi.x));
                const float ry = std::max(std::fabs(lo.y), std::fabs(hi.y));
                const float rz = std::max(std::fabs(lo.z), std::fabs(hi.z));
                const float rad = std::sqrt(rx * rx + ry * ry + rz * rz);
                const Vector3 op = o->Position();
                const BeamV3 c{op.X(), op.Y(), op.Z()};
                bool nearAny = false;
                for (const Sub& s : subs)
                {
                    if ((s.vis.len > 0.0f && PointSegDist(c, s.pose.mouth, s.vis.hit) <= rad + coreR) ||
                        (s.vis.ground && splashR > 0.0f && BeamLen(BeamSub(c, s.vis.hit)) <= rad + splashR))
                    {
                        nearAny = true;
                        break;
                    }
                }
                if (!nearAny)
                {
                    continue;
                }
                ++tested;
                const float sc = o->Scale() > 1e-6f ? o->Scale() : 1.0f;
                const Matrix4 inv = o->WorldInvTransform();
                auto toLocal = [&](const BeamV3& w) {
                    const Vector3 m = inv.FastTransform(Vector3(w.x, w.y, w.z));
                    return BeamV3{m.X() * sc, m.Y() * sc, m.Z() * sc};
                };
                bool touched = false;
                BeamV3 bestQ;
                float bestGap = 1e9f;
                for (const Sub& s : subs)
                {
                    BeamPose lp;
                    lp.mouth = toLocal(s.pose.mouth);
                    BeamVisible lv = s.vis;
                    lv.hit = toLocal(s.vis.hit);
                    BeamV3 q;
                    float gap = 0.0f;
                    if (BeamTouchesBox(lp, lv, coreR, splashR, lo, hi, &q, &gap) && gap < bestGap)
                    {
                        touched = true;
                        bestGap = gap;
                        bestQ = q;
                    }
                }
                if (!touched)
                {
                    continue;
                }
                const Vector3 w = o->PositionModelToWorld(Vector3(bestQ.x / sc, bestQ.y / sc, bestQ.z / sc));
                GameValue entry = state->CreateGameValue(GameArray);
                GameArrayType& e = entry;
                e.Resize(3);
                e[0] = GameValueExt(o);
                e[1] = V3Value(state, BeamV3{w.X(), w.Y(), w.Z()});
                e[2] = bestGap;
                list.Add(entry);
            }
        }
    }
    out.Resize(3);
    out[0] = curVis.len;
    if (curVis.ground)
    {
        out[1] = V3Value(state, curVis.hit);
    }
    else
    {
        out[1] = state->CreateGameValue(GameArray);
    }
    out[2] = listValue;
    LOG_DEBUG(Script, "KJBEAM touch: subs={} tested={} touched={} vis={:.1f} drawn={:.1f}", (int)subs.size(), tested,
              list.Size(), curVis.len, cur.drawnLen);
    return value;
}

} // namespace Poseidon::Kaiju
