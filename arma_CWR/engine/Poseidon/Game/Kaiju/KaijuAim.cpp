// The aim layer of a giant (kjAim, kjAimBones, kjAimGet; kjVersion 4).
//
// A script gives a yaw and a pitch (ramped, eased, game time) and a chain of
// bones with a share each (default: zebra, hrudnik, krk, hlava). Every frame
// each aim bone turns by its share of the angle about its own joint, in the
// pose the clip has put it in, and carries every bone below it (arms with the
// chest, the jaw with the head). Man::Animate lays the moves over the bone
// matrices of every LOD (skin, geometry, memory), Man::AnimatePoint over a
// single memory point (kjPoint, lights, the beam origin), Man::AnimateMatrix
// over a proxy's bone. A unit that never called kjAim / kjAimBones has no aim
// state and the hooks cost one integer test.
//
// Pivots: given by the script (rest model space) or found from the skin of
// the finest LOD: the centre of the vertices weighted to both the bone and a
// bone above it (the joint ring), else the vertices of the bone nearest the
// centre of its parent's, else the centre of the bone.

#include <Poseidon/Game/Kaiju/KaijuService.hpp>
#include <Poseidon/Game/Kaiju/KaijuAim.hpp>
#include <Poseidon/Game/Kaiju/KaijuMath.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Graphics/Rendering/Shape/Shape.hpp>
#include <Poseidon/World/Entities/Infantry/SoldierOld.hpp>
#include <Poseidon/World/Simulation/Animation/RtAnimation.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/Foundation/platform.hpp>
#include <algorithm>
#include <cmath>

namespace Poseidon::Kaiju
{

namespace
{
constexpr float kDegToRad = 3.14159265f / 180.0f;

float Now()
{
    return Glob.time.toFloat();
}

AimState& EnsureAim(Object* obj)
{
    Unit& u = EnsureUnit(obj);
    if (!u.aim)
    {
        u.aim = std::make_unique<AimState>();
    }
    return *u.aim;
}

int FindSkeletonBone(const Skeleton* skeleton, const char* name)
{
    if (!skeleton || !name)
    {
        return -1;
    }
    for (int i = 0; i < skeleton->NBones(); i++)
    {
        if (AimNameIs(skeleton->GetBone(i), name))
        {
            return i;
        }
    }
    return -1;
}

// Parent name of a bone: the script's override (from kjAimBones), else the table.
const char* ParentOf(const AimState& aim, const char* bone)
{
    for (const AimBone& b : aim.bones)
    {
        if (b.parent.GetLength() > 0 && AimNameIs(b.name, bone))
        {
            return b.parent;
        }
    }
    return AimDefaultParent(bone);
}

int AimIndexOf(const AimState& aim, const char* bone)
{
    for (int a = 0; a < (int)aim.bones.size(); a++)
    {
        if (AimNameIs(aim.bones[a].name, bone))
        {
            return a;
        }
    }
    return -1;
}

// Skeleton indices of every bone above `bone` (parent first), by name.
std::vector<int> Ancestors(const AimState& aim, const Skeleton* skeleton, const char* bone)
{
    std::vector<int> out;
    const char* name = ParentOf(aim, bone);
    for (int depth = 0; name && depth < 24; depth++)
    {
        const int index = FindSkeletonBone(skeleton, name);
        if (index >= 0)
        {
            out.push_back(index);
        }
        name = ParentOf(aim, name);
    }
    return out;
}

// The joint of aim bone `a` in rest model space, from the skin of the finest LOD.
int AutoPivot(const AimState& aim, int a, const Skeleton* skeleton, const WeightInfo& weights, LODShape* lShape,
              Vector3& out)
{
    const int bone = aim.boneIndex[a];
    if (bone < 0 || !lShape || lShape->NLevels() <= 0)
    {
        return 0;
    }
    Shape* shape = lShape->Level(0);
    if (!shape || shape->NPos() <= 0)
    {
        return 0;
    }
    shape->SaveOriginalPos();
    const AnimationRTWeights& w = weights[0];
    const std::vector<int> above = Ancestors(aim, skeleton, aim.bones[a].name);
    const int parent = above.empty() ? -1 : above[0];
    const int n = shape->NPos();

    // 1. the joint ring: vertices weighted to the bone and to a bone above it
    Vector3 sum = VZero, own = VZero;
    int nShared = 0, nOwn = 0, nPar = 0;
    for (int v = 0; v < n; v++)
    {
        const AnimationRTWeight& wg = w[v];
        bool hasBone = false, hasAbove = false, hasParent = false;
        for (int k = 0; k < wg.Size(); k++)
        {
            const int sel = wg[k].GetSel();
            if (sel == bone)
            {
                hasBone = true;
            }
            else if (std::find(above.begin(), above.end(), sel) != above.end())
            {
                hasAbove = true;
                hasParent = hasParent || sel == parent;
            }
        }
        const Vector3 p = shape->OrigPos(v);
        if (hasBone)
        {
            own += p;
            nOwn++;
        }
        if (hasParent)
        {
            nPar++;
        }
        if (hasBone && hasAbove)
        {
            sum += p;
            nShared++;
        }
    }
    if (nShared >= 3)
    {
        out = sum / (float)nShared;
        return 2;
    }
    if (nOwn <= 0)
    {
        return 0;
    }
    own = own / (float)nOwn;
    if (nPar <= 0)
    {
        out = own;
        return 4;
    }
    // 2. a model weighted one bone a vertex: the seam, the bone's vertices that lie
    // closest to a vertex of its parent (the ring where the two meet)
    std::vector<Vector3> ownPts, parPts;
    for (int v = 0; v < n; v++)
    {
        const AnimationRTWeight& wg = w[v];
        for (int k = 0; k < wg.Size(); k++)
        {
            const int sel = wg[k].GetSel();
            if (sel == bone)
            {
                ownPts.push_back(shape->OrigPos(v));
                break;
            }
            if (sel == parent)
            {
                parPts.push_back(shape->OrigPos(v));
                break;
            }
        }
    }
    // bounded cost: at most about 3000 of each side
    const int ownStep = std::max(1, (int)ownPts.size() / 3000), parStep = std::max(1, (int)parPts.size() / 3000);
    std::vector<std::pair<float, int>> seam;
    for (int i = 0; i < (int)ownPts.size(); i += ownStep)
    {
        float best = 1e30f;
        for (int j = 0; j < (int)parPts.size(); j += parStep)
        {
            best = std::min(best, ownPts[i].Distance2(parPts[j]));
        }
        seam.emplace_back(best, i);
    }
    if (seam.empty())
    {
        out = own;
        return 4;
    }
    std::sort(seam.begin(), seam.end());
    // the ring: every vertex within a metre and a half of the closest gap (or twice it), at most a quarter
    const float gap = std::sqrt(seam[0].first);
    const float reach = std::max(gap + 1.5f, 2.0f * gap);
    const int most = std::max(3, (int)seam.size() / 4);
    Vector3 acc = VZero;
    int take = 0;
    for (int i = 0; i < (int)seam.size() && take < most; i++)
    {
        if (std::sqrt(seam[i].first) > reach && take >= 3)
        {
            break;
        }
        acc += ownPts[seam[i].second];
        take++;
    }
    out = acc / (float)take;
    return 3;
}

void Resolve(AimState& aim, const Skeleton* skeleton, const WeightInfo& weights, LODShape* shape)
{
    if (aim.skeleton == skeleton && aim.shape == shape && aim.resolvedVersion == aim.version)
    {
        return;
    }
    aim.skeleton = skeleton;
    aim.shape = shape;
    aim.resolvedVersion = aim.version;
    const int nAim = (int)aim.bones.size();
    aim.boneIndex.assign(nAim, -1);
    aim.restPivot.assign(nAim, VZero);
    aim.pivotFrom.assign(nAim, 0);
    const int nBones = skeleton ? std::min(skeleton->NBones(), kAimMaxBones) : 0;
    aim.chain.assign(nBones, {});
    for (int a = 0; a < nAim; a++)
    {
        aim.boneIndex[a] = FindSkeletonBone(skeleton, aim.bones[a].name);
    }
    for (int a = 0; a < nAim; a++)
    {
        if (aim.boneIndex[a] < 0)
        {
            continue;
        }
        if (aim.bones[a].hasPivot)
        {
            aim.restPivot[a] = aim.bones[a].pivot;
            aim.pivotFrom[a] = 1;
        }
        else
        {
            Vector3 p;
            const int from = AutoPivot(aim, a, skeleton, weights, shape, p);
            if (from > 0)
            {
                aim.restPivot[a] = p;
                aim.pivotFrom[a] = from;
            }
        }
    }
    // every skeleton bone: the aim bones on its way up, root first
    for (int k = 0; k < nBones; k++)
    {
        std::vector<int8_t>& chain = aim.chain[k];
        const char* name = skeleton->GetBone(k);
        for (int depth = 0; name && depth < 24; depth++)
        {
            const int a = AimIndexOf(aim, name);
            if (a >= 0 && aim.boneIndex[a] >= 0 && aim.pivotFrom[a] > 0)
            {
                chain.insert(chain.begin(), (int8_t)a);
            }
            name = ParentOf(aim, name);
        }
    }
}
} // namespace

AimState* FindAim(const Object* obj)
{
    Unit* u = FindUnit(obj);
    return u ? u->aim.get() : nullptr;
}

void AimNow(const AimState& aim, float out[2])
{
    aim.ramp.ValueAt(Now(), out);
}

int SetAimBones(Object* obj, const std::vector<AimBone>& bones)
{
    if (!obj)
    {
        return 0;
    }
    AimState& aim = EnsureAim(obj);
    aim.bones.clear();
    for (const AimBone& b : bones)
    {
        if (b.name.GetLength() <= 0 || (int)aim.bones.size() >= 16)
        {
            continue;
        }
        AimBone c = b;
        c.share = std::max(-2.0f, std::min(2.0f, c.share));
        aim.bones.push_back(c);
    }
    aim.version++;
    Recount();
    return (int)aim.bones.size();
}

bool SetAim(Object* obj, float yawDeg, float pitchDeg, float seconds)
{
    if (!dyn_cast<Man>(obj))
    {
        return false;
    }
    AimState& aim = EnsureAim(obj);
    if (aim.bones.empty())
    {
        std::vector<AimBone> bones;
        for (const AimShare& d : kAimDefaultBones)
        {
            AimBone b;
            b.name = d.bone;
            b.share = d.share;
            bones.push_back(b);
        }
        SetAimBones(obj, bones);
    }
    aim.ramp.Set(Now(), ClampAim(yawDeg, kAimMaxYaw), ClampAim(pitchDeg, kAimMaxPitch), seconds);
    return true;
}

void ResolveAimFor(Object* obj)
{
    Man* man = dyn_cast<Man>(obj);
    AimState* aim = FindAim(obj);
    if (!man || !aim || !man->GetShape())
    {
        return;
    }
    const ManType* type = man->Type();
    Resolve(*aim, type->GetSkeleton(), type->GetWeights(), man->GetShape());
}

bool AimMayMove(const Object* obj)
{
    // [garagon loco] a unit with footGround always lays its feet on the ground
    if (const Unit* u = FindUnit(obj); u && u->traits.footGround > 0)
    {
        return true;
    }
    const AimState* aim = FindAim(obj);
    if (!aim || aim->bones.empty())
    {
        return false;
    }
    float now[2];
    aim->ramp.ValueAt(Now(), now);
    return std::fabs(now[0]) > 1e-3f || std::fabs(now[1]) > 1e-3f;
}


// ---- [garagon loco] feet on the ground (trait footGround)
//
// The engine stands a man on the ground at his origin (Garagon's LandContact is one point between his feet), so on
// a slope across his 20 m stance one foot floats metres above the ground and the other sinks into it. Each frame,
// after the clip's pose: the ground under each ankle against his origin's height gives d (+ = the ground there is
// higher); the whole body drops by the lowest d (never rises), and each leg folds (hip and knee, two-bone IK in the
// plane of its own knee bend) so its ankle rises by d - drop. The foot keeps the clip's orientation, tilted toward
// the ground's slope while it is down. Model space: x right, y up, z forward; the unit stands upright.
namespace
{
bool AimPart(Unit* u, const Skeleton* skeleton, const WeightInfo& weights, LODShape* shape, AimPosedFn posed,
             const void* ctx, Matrix4* out, bool* moved, int nBones);

const char* const kLegBones[2][4] = {{"lstehno", "lholen", "lchodidlo", "lprsty"},
                                     {"pstehno", "pholen", "pchodidlo", "pprsty"}};

Vector3 Cross3(Vector3Par a, Vector3Par b)
{
    return Vector3(a.Y() * b.Z() - a.Z() * b.Y(), a.Z() * b.X() - a.X() * b.Z(), a.X() * b.Y() - a.Y() * b.X());
}

// the smallest turn that takes direction `from` onto direction `to` (Rodrigues; any handedness)
Matrix3 TurnBetween(Vector3Par from, Vector3Par to)
{
    Matrix3 r;
    const float la = from.Size(), lb = to.Size();
    float x = 0, y = 0, z = 0, s = 0, c = 1;
    if (la > 1e-6f && lb > 1e-6f)
    {
        const Vector3 a = from / la, b = to / lb;
        Vector3 k = Cross3(a, b);
        s = k.Size();
        c = a.X() * b.X() + a.Y() * b.Y() + a.Z() * b.Z();
        if (s > 1e-7f)
        {
            k = k / s;
            x = k.X(), y = k.Y(), z = k.Z();
        }
        else
        {
            s = 0, c = 1;
        }
    }
    const float t = 1 - c;
    r(0, 0) = t * x * x + c, r(0, 1) = t * x * y - s * z, r(0, 2) = t * x * z + s * y;
    r(1, 0) = t * x * y + s * z, r(1, 1) = t * y * y + c, r(1, 2) = t * y * z - s * x;
    r(2, 0) = t * x * z - s * y, r(2, 1) = t * y * z + s * x, r(2, 2) = t * z * z + c;
    return r;
}

Matrix4 TurnAbout(const Matrix3& r, Vector3Par pivot)
{
    Matrix4 m;
    m.SetOrientation(r);
    m.SetPosition(pivot - r * pivot);
    return m;
}

Matrix4 Shift(Vector3Par by)
{
    Matrix4 m = MIdentity;
    m.SetPosition(by);
    return m;
}

void Compose(Matrix4* out, bool* moved, int k, int nBones, const Matrix4& m)
{
    if (k < 0 || k >= nBones)
    {
        return;
    }
    out[k] = moved[k] ? m * out[k] : m;
    moved[k] = true;
}

bool FootMoves(const Object* obj, Unit& u, const Skeleton* skeleton, const WeightInfo& weights, LODShape* shape,
               AimPosedFn posed, const void* ctx, Matrix4* out, bool* moved, int nBones)
{
    const float w = std::min(u.traits.footGround, 1.0f);
    const Man* man = dyn_cast<const Man>(obj);
    if (w <= 0 || !GLandscape || !man || man->IsDead())
    {
        return false;
    }
    if (!u.feet)
    {
        u.feet = std::make_unique<AimState>();
        for (const auto& leg : kLegBones)
        {
            for (int j = 0; j < 3; j++)
            {
                AimBone b;
                b.name = leg[j];
                u.feet->bones.push_back(b);
            }
        }
        u.feet->version = 1;
    }
    AimState& f = *u.feet;
    Resolve(f, skeleton, weights, shape);
    const float originY = obj->Position().Y();
    // only while his origin stands on the terrain itself (not on a bridge deck or a roof, not in the air)
    if (std::fabs(originY - GLandscape->SurfaceY(obj->Position().X(), obj->Position().Z())) > 1.0f)
    {
        return false;
    }
    Vector3 H[2], K[2], A[2];
    float d[2] = {0, 0};
    bool ok[2] = {false, false};
    float drop = 0;
    for (int leg = 0; leg < 2; leg++)
    {
        const int a0 = leg * 3;
        if ((int)f.boneIndex.size() < a0 + 3 || f.boneIndex[a0] < 0 || f.boneIndex[a0 + 1] < 0 ||
            f.boneIndex[a0 + 2] < 0 || f.pivotFrom[a0] <= 0 || f.pivotFrom[a0 + 1] <= 0 || f.pivotFrom[a0 + 2] <= 0)
        {
            continue;
        }
        H[leg] = posed(ctx, f.boneIndex[a0]).FastTransform(f.restPivot[a0]);
        K[leg] = posed(ctx, f.boneIndex[a0 + 1]).FastTransform(f.restPivot[a0 + 1]);
        A[leg] = posed(ctx, f.boneIndex[a0 + 2]).FastTransform(f.restPivot[a0 + 2]);
        const Vector3 world = obj->PositionModelToWorld(A[leg]);
        const float reach = (K[leg] - H[leg]).Size() + (A[leg] - K[leg]).Size();
        float dd = (GLandscape->SurfaceY(world.X(), world.Z()) - originY) * w;
        dd = std::min(std::max(dd, -0.6f * reach), 0.6f * reach);
        d[leg] = dd;
        ok[leg] = true;
        drop = std::min(drop, dd);
    }
    if (!ok[0] && !ok[1])
    {
        return false;
    }
    // the body drops to the lower foot (every bone; the LandContact point carries no bone, so the engine's
    // placement of his origin is unchanged)
    const Matrix4 bodyDrop = Shift(Vector3(0, drop, 0));
    const int toesOf[2] = {FindSkeletonBone(skeleton, kLegBones[0][3]), FindSkeletonBone(skeleton, kLegBones[1][3])};
    for (int leg = 0; leg < 2; leg++)
    {
        if (!ok[leg])
        {
            continue;
        }
        const int a0 = leg * 3;
        const Vector3 h = H[leg], k = K[leg], a = A[leg];
        const float l1 = (k - h).Size(), l2 = (a - k).Size();
        Vector3 tgt = a + Vector3(0, d[leg] - drop, 0);
        Vector3 ht = tgt - h;
        float dist = ht.Size();
        if (l1 < 1e-3f || l2 < 1e-3f || dist < 1e-3f)
        {
            ok[leg] = false; // left uncorrected: it drops with the body below
            continue;
        }
        const Vector3 dir = ht / dist;
        dist = std::min(std::max(dist, std::fabs(l1 - l2) + 0.01f), l1 + l2);
        tgt = h + dir * dist;
        // the knee bends in the plane of the clip's own bend
        const Vector3 ha = a - h;
        const float haLen = ha.Size();
        Vector3 pole = k - h;
        if (haLen > 1e-3f)
        {
            const Vector3 haN = ha / haLen;
            pole = pole - haN * (pole.X() * haN.X() + pole.Y() * haN.Y() + pole.Z() * haN.Z());
        }
        pole = pole - dir * (pole.X() * dir.X() + pole.Y() * dir.Y() + pole.Z() * dir.Z());
        if (pole.Size() < 1e-3f)
        {
            pole = Vector3(0, 0, 1) - dir * dir.Z();
        }
        pole = pole / std::max(pole.Size(), 1e-6f);
        const float along = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist);
        const float out2 = std::sqrt(std::max(0.0f, l1 * l1 - along * along));
        const Vector3 knee = h + dir * along + pole * out2;
        const Matrix4 thigh = TurnAbout(TurnBetween(k - h, knee - h), h);
        const Vector3 a1 = thigh.FastTransform(a);
        const Matrix4 shin = TurnAbout(TurnBetween(a1 - knee, tgt - knee), knee) * thigh;
        // the foot: carried to the new ankle, tilted toward the ground's slope while it is down (fades out over the
        // first 2 m of lift above its rest height)
        Matrix4 foot = Shift(tgt - a);
        const Vector3 world = obj->PositionModelToWorld(a);
        float dx = 0, dz = 0;
        GLandscape->SurfaceY(world.X(), world.Z(), &dx, &dz);
        const float lift = a.Y() - f.restPivot[a0 + 2].Y();
        const float down = std::min(std::max(1.0f - lift / 2.0f, 0.0f), 1.0f) * w;
        if (down > 0)
        {
            Vector3 nWorld(-dx, 1, -dz);
            const Matrix3& rot = obj->DirModelToWorld();
            Vector3 nModel(rot(0, 0) * nWorld.X() + rot(1, 0) * nWorld.Y() + rot(2, 0) * nWorld.Z(),
                           rot(0, 1) * nWorld.X() + rot(1, 1) * nWorld.Y() + rot(2, 1) * nWorld.Z(),
                           rot(0, 2) * nWorld.X() + rot(1, 2) * nWorld.Y() + rot(2, 2) * nWorld.Z());
            nModel = nModel / std::max(nModel.Size(), 1e-6f);
            // at most about 25 degrees, scaled by how far down the foot is
            Vector3 up(0, 1, 0);
            Vector3 n = up + (nModel - up) * down;
            // at most 25 degrees of tilt
            const float ny = std::max(n.Y(), 0.1f);
            const float side = std::sqrt(n.X() * n.X() + n.Z() * n.Z());
            const float most = ny * 0.4663f; // tan 25 deg
            n = side > most ? Vector3(n.X() * most / side, ny, n.Z() * most / side) : Vector3(n.X(), ny, n.Z());
            foot = Shift(tgt - a) * TurnAbout(TurnBetween(up, n), a);
        }
        Compose(out, moved, f.boneIndex[a0], nBones, bodyDrop * thigh);
        Compose(out, moved, f.boneIndex[a0 + 1], nBones, bodyDrop * shin);
        Compose(out, moved, f.boneIndex[a0 + 2], nBones, bodyDrop * foot);
        const int toes = toesOf[leg];
        if (toes >= 0)
        {
            Compose(out, moved, toes, nBones, bodyDrop * foot);
        }
    }
    if (drop < -1e-4f)
    {
        // every other bone drops with the body
        for (int b = 0; b < nBones; b++)
        {
            bool leg = false;
            for (int l = 0; l < 2 && !leg; l++)
            {
                for (int j = 0; j < 3; j++)
                {
                    leg = leg || (ok[l] && b == f.boneIndex[l * 3 + j]);
                }
                leg = leg || (ok[l] && b == toesOf[l]);
            }
            if (!leg)
            {
                Compose(out, moved, b, nBones, bodyDrop);
            }
        }
    }
    return true;
}
} // namespace

bool AimMoves(const Object* obj, const Skeleton* skeleton, const WeightInfo& weights, LODShape* shape, AimPosedFn posed,
              const void* ctx, Matrix4* out, bool* moved, int nBones)
{
    Unit* u = FindUnit(obj);
    if (!u || !skeleton || !posed)
    {
        return false;
    }
    for (int k = 0; k < nBones; k++)
    {
        moved[k] = false;
    }
    // [garagon loco] the aim part only with an aim now; the feet after it
    const bool aimAny = AimPart(u, skeleton, weights, shape, posed, ctx, out, moved, nBones);
    const bool feetAny = u->traits.footGround > 0 && FootMoves(obj, *u, skeleton, weights, shape, posed, ctx, out, moved, nBones);
    return aimAny || feetAny;
}

namespace
{
bool AimPart(Unit* u, const Skeleton* skeleton, const WeightInfo& weights, LODShape* shape, AimPosedFn posed,
             const void* ctx, Matrix4* out, bool* moved, int nBones)
{
    if (!u->aim || u->aim->bones.empty())
    {
        return false;
    }
    AimState& aim = *u->aim;
    float now[2];
    aim.ramp.ValueAt(Now(), now);
    if (std::fabs(now[0]) <= 1e-3f && std::fabs(now[1]) <= 1e-3f)
    {
        return false;
    }
    Resolve(aim, skeleton, weights, shape);
    nBones = std::min(nBones, (int)aim.chain.size());
    // each aim bone's own move, about its joint where the clip has put it
    const int nAim = (int)aim.bones.size();
    Matrix4 own[16];
    bool has[16] = {};
    for (int a = 0; a < nAim && a < 16; a++)
    {
        const int bone = aim.boneIndex[a];
        if (bone < 0 || aim.pivotFrom[a] <= 0)
        {
            continue;
        }
        const Vector3 pivot = posed(ctx, bone).FastTransform(aim.restPivot[a]);
        const float share = aim.bones[a].share;
        own[a] = AimBoneMove(pivot, now[0] * share * kDegToRad, now[1] * share * kDegToRad);
        has[a] = true;
    }
    bool any = false;
    for (int k = 0; k < nBones; k++)
    {
        const std::vector<int8_t>& chain = aim.chain[k];
        if (chain.empty())
        {
            continue;
        }
        Matrix4 m = MIdentity;
        bool set = false;
        for (int8_t a : chain)
        {
            if (a >= 0 && a < 16 && has[a])
            {
                m = set ? m * own[a] : own[a];
                set = true;
            }
        }
        if (set)
        {
            out[k] = m;
            moved[k] = true;
            any = true;
        }
    }
    return any;
}
} // namespace

} // namespace Poseidon::Kaiju
