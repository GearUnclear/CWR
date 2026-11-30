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
    const AimState* aim = FindAim(obj);
    if (!aim || aim->bones.empty())
    {
        return false;
    }
    float now[2];
    aim->ramp.ValueAt(Now(), now);
    return std::fabs(now[0]) > 1e-3f || std::fabs(now[1]) > 1e-3f;
}

bool AimMoves(const Object* obj, const Skeleton* skeleton, const WeightInfo& weights, LODShape* shape, AimPosedFn posed,
              const void* ctx, Matrix4* out, bool* moved, int nBones)
{
    Unit* u = FindUnit(obj);
    if (!u || !u->aim || u->aim->bones.empty() || !skeleton || !posed)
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
    for (int k = 0; k < nBones; k++)
    {
        moved[k] = false;
    }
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

} // namespace Poseidon::Kaiju
