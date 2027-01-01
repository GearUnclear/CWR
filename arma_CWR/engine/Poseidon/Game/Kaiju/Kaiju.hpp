#pragma once

// Giant-creature support ("kaiju"): the small engine seams a 40 m Man-class
// creature needs. Everything here is off until a script command or a type's
// `class Kaiju` config block switches it on for one unit, so stock content
// takes the fast path (one integer test) and behaves exactly as before.
//
// This header is included from hot engine files, so it carries only plain
// data and inline guards. The service lives in KaijuService.cpp, the far
// draw pass in KaijuFarDraw.cpp, the script commands in KaijuCommands.cpp.
// Script-facing contract: experiments/kaiju/features/engine/API.md.

#include <Poseidon/Foundation/Math/Math3D.hpp>

namespace Poseidon
{
class Object;
class EntityAI;
class Man;
class Scene;
class ParamEntry;
class TLVertexTable;
class Shape;
class LightList;
class Skeleton;
class WeightInfo;
class LODShape;
class IAnimator;   // [glow-gpu]
struct TLMaterial; // [glow-gpu]
class AnimationRT; // [garagon round 3, MOTION] Kaiju::KeepLastKey

namespace Kaiju
{

// Per-unit switches. A zero or negative value means "stock behaviour".
struct Traits
{
    float farDraw = 0;          // draw out to this distance (m), past objectsZ and the view distance
    float farContrast = 0.5f;   // silhouette strength at the fog end (0..1)
    float wadeDepth = 0;        // water depth (m) the unit stands in without drowning
    bool obstacleBlind = false; // planner: houses, trees and dense cells cost like open ground
    bool noSpeedDamage = false; // no crash damage for moving faster than 10 m/s on the ground
    float damageCeiling = -1;   // total and zone damage never pass this (0..1); < 0 = no ceiling
    bool hitReport = false;     // every hit is queued for kjHits, without the 0.05 floor
    float stepShake = 0;        // tremor strength started by each footfall
    float gridRadius = 0;       // widen object-grid queries to this radius (m)
    bool nearMip = false;       // texture mip levels from the nearest point of the bounding sphere, not the origin
    float glow = -1;            // scale of the shining (fullbright) faces: 0 dark, 1 full, to 2 white hot; < 0 = stock
    float farGlow = 0;          // night: lowest fog visibility of a far-drawn unit (0..1), so a lit furnace carries
    bool plantBlend = false;    // blending from a stand into a walk keeps the standing foot planted
    float pace = 1;             // rate of every move that travels (0.2..2), 1 = stock
    float bodySink = 0;         // metres the dead body is set into the ground (a fall clip that leaves it hanging)
    bool lodPin = false;        // the drawn LOD follows distance alone, not the frame load
    int glowLook = 0;           // glow bands: 0 = look 2 (self-lit, white above 1), 1 = look 3 (shaded icy blue),
                                // 2 = look 5 (saturated emissive, hot above 1; kjVersion 5),
                                // 3 = look 6 (glowing rock; [garagon round 3, GLOW])
    float glowShade = 0.55f;    // look 3: share of the facet shading a lit band keeps (0..1)
    // look 5 (kjVersion 5): the saturated colour, the hot colour, the texture's share, the side-on darkening, the gain
    float glowCol[3] = {0.20f, 0.50f, 1.00f};
    float glowHot[3] = {0.60f, 0.85f, 1.00f};
    float glowTex = 0.45f;
    float glowFacet = 0.25f;
    float glowGain = 1.0f;
    float rimLight = 0;    // rim from a sun behind the unit (0 = off, to 2; kjVersion 5)
    float rimWidth = 0.5f; // 0 a thin line .. 1 a broad band
    float lightDay = 0; // floor of the night factor for kjLight lights on his own mesh (0 = stock, to 1; kjVersion 5)
    float lightAmb =
        1; // share of the kaiju lights' flat (ambient) term on his own mesh (1 = stock, 0 = none; kjVersion 5)
    // [garagon round 3, MOTION] the move switch does not pop his body (item M6): the non-looped clips of his
    // moves play their last key (the stock preload drops it, so the end of a travelling clip holds its second
    // last pose while the body moves on), and a blend never rests one frame where the pose code draws only
    // one of its two clips at less than full weight (the whole body shrinks by up to 1%, 0.4 m at 40 m)
    bool cleanSwitch = false;
    // [garagon round 3, MOTION] end
    // [garagon round 3, GLOW] look 6 (glowLook 3: glowing rock), the fin light on the hide, the light flares
    float glowCore = 0.6f;     // look 6: share of the strength range over which the glow retreats into the core
    float glowEdge = 0.35f;    // look 6: brightness of a fin's thin edge against its core, fully lit (0..1)
    float glowHotCore = 0.45f; // look 6: share of the way the core goes to the hot colour at strength 1 (0..1)
    float glowStone = 0.35f;   // look 6: share of the lit stone kept under a full glow, in the glow's hue (0..1)
    float finLight = 0;        // lit bands light the hide round them (0 = off, to 4; to 2 before glow 7)
    float finReach = 7.0f;     // reach of the fin light on the hide (m, 0.5..30)
    float lightFlare = 1;      // lens flare of his kjLights at night (1 = stock, 0 = none)
    float glowLight = 0;       // [garagon glow 7] look 6: the fins as a light (0 = round 3's look, to 4)
    float glowHaze = 1;        // [garagon haze] a glowLight glow's blue haze past the fins (0 = none, to 4)
    // [garagon round 3, GLOW] end
    // [garagon round 3, DEATH] the dead body (item D1, GitHub #218)
    float bodyTrace = 0; // diagnostic: log the dead body's simulation every frame for this many seconds after death
    float bodyRest = 0;  // > 0: the dead body stays where it fell (no push out of houses, no roof lift, no free fall)
    // [garagon round 3, DEATH] end
    // [garagon loco] feet on the ground under them (0 = off, to 1): the body drops to the lower foot and each
    // leg folds so its foot meets the ground where it is (two-bone leg IK, KaijuAim.cpp FootMoves)
    float footGround = 0;
    // [ai engage] hostile AI shoots at the unit with every weapon (0 = stock, to 1): a weapon the stock armor
    // gates refuse (rifles, MGs, grenades, light cannon) is credited a small damage per hit instead
    // (KaijuMath.hpp EngageCreditedChange, read by Target.cpp EntityAI::WhatShootResult)
    float aiEngage = 0;
};

// [garagon round 3, MOTION] cleanSwitch: Man's pose code draws the primary clip only above a blend factor of
// 0.01 and the secondary only below 0.99, each at its own weight, so a factor in (0, 0.01] or [0.99, 1) draws
// the pose at less than full weight: scaled toward the model origin by up to 1% for that frame. The blend
// factor is moved out of those two bands (to 0.0101, or to 1), so both clips are drawn and the weights sum to 1.
inline float WholeBlend(float factor)
{
    if (factor >= 0.99f && factor < 1.0f)
    {
        return 1.0f;
    }
    if (factor > 0.0f && factor < 0.0101f)
    {
        return 0.0101f;
    }
    return factor;
}
// [garagon round 3, MOTION] end

enum Gait
{
    GaitStop,
    GaitWalk,
    GaitSlow,
    GaitFast
};

struct SteerOrder
{
    float headChange = 0; // radians, + = turn right
    float speed = 0;      // > 0.1 = move forward
    Gait gait = GaitStop;
};

// Number of units carrying any trait, any far draw, any steer order, and
// the widest grid radius asked for. Plain globals so the guards inline.
extern int GTraitCount;
extern int GFarCount;
extern int GSteerCount;
extern float GGridRadius;

const Traits* FindTraits(const Object* obj);
inline const Traits* TraitsOf(const Object* obj)
{
    return GTraitCount ? FindTraits(obj) : nullptr;
}

// Reads the optional `class Kaiju` block of a unit's type (Man constructor).
void ApplyTypeConfig(Object* obj, const ParamEntry& typeCfg);

// ---- far draw (KaijuFarDraw.cpp)
// Classifies every far-drawn unit for this frame; call once per frame before
// objects are submitted for drawing.
void FarBeginFrame(Scene& scene);
// True when the far pass draws the object this frame, so the normal object
// pass must not.
bool FarOwnsDraw(const Object* obj);
// True when the object is exempt from the objectsZ cut in the normal pass.
bool FarExemptFromObjectsZ(const Object* obj);
// Fog visibility floor for the object in the normal pass (0 = none).
float FarFogFloorFor(const Object* obj);
// Reserves the far depth slice for the frame (before the sky).
void FarBeginScene(Scene& scene);
// Draws the far objects; call after the horizon, before the object passes.
void FarDrawPass(Scene& scene);
// Gives the full depth range back (after the 3D scene).
void FarEndScene();
// True when the unit must keep animating although it is past objectsZ.
bool FarKeepsSimulating(const Object* obj, float dist2);

// Notes the LOD chosen for a unit this frame (read back by kjFarState).
void NoteDrawLevel(const Object* obj, int level);

// ---- camera shake
// Adds the current tremor offset to the camera transform.
void ApplyCameraShake(Matrix4& camTransform);

// ---- steer
bool GetSteer(const Man* man, SteerOrder& out);
// Clip rate a steered unit asked for (kjSteer's optional rate; 1 = the clip's
// own speed). False when the unit is not steered.
bool GetSteerRate(const Man* man, float& rate);

// ---- glow
// Emissive scale (0..1) and white-hot share (0..1) of the unit's shining faces.
// False when the unit has no glow trait (stock material).
bool GetGlow(const Object* obj, float& scale, float& heat);
// The material indices a shining face can carry: MSShining (200, from the
// face flag or the point flag alone) and 220, which is what the model loader
// makes of a face flagged shining whose points are flagged shining too
// (ShapeSetup.cpp, "shining is offset +20"). The stock material table has no
// entry for 220 and lights it like any face; a unit with the glow trait
// treats both as shining.
inline bool IsShiningMaterial(int index)
{
    return index == 200 || index == 220;
}

// ---- glow bands (KaijuGlow.cpp)
// Lights the vertex range [from, to) of a unit whose model carries glow bands
// (kjGlowSel, or selections named kj_glow...): band vertices are lit as ordinary
// faces plus their band's emission, every other vertex through `stock` (the
// engine's own Object::DoLight body). False when the unit has no band on this
// shape, so the caller lights the range itself as before.
using StockLightFn = void (*)(const Object& obj, TLVertexTable& dst, const Shape& src, const Matrix4& worldToModel,
                              const LightList& lights, int spec, int material, int from, int to);
bool DoBandLight(const Object& obj, TLVertexTable& dst, const Shape& src, const Matrix4& worldToModel,
                 const LightList& lights, int spec, int material, int from, int to, StockLightFn stock);

// [glow-gpu] The same glow on the hardware path (a shape drawn from its vertex buffer, Shape::Draw).
// Before the sections: hands the backend the per-vertex glow of a unit with glow bands, a rim light,
// kaiju day light or glow heat (Engine::SetGlowStream). True when the draw has something of it (then
// call HardwareGlowMaterial for each section's material and EndHardwareGlow after the sections).
// `source` is the draw's animator (an Object for a unit).
bool BeginHardwareGlow(const IAnimator* source, const Shape& shape, const LightList& lights, int spec,
                       const Matrix4& worldToModel);
// A no-light section of band faces is lit as an ordinary face, as the software path lights it.
void HardwareGlowMaterial(const Shape& shape, int section, TLMaterial& mat);
// 1 for such a section, else 0 (sections of different classes are not drawn as one run).
int HardwareGlowSection(const Shape& shape, int section);
void EndHardwareGlow();

// ---- aim layer (KaijuAim.cpp, kjVersion 4)
// Units that carry an aim layer (kjAim or kjAimBones was called on them).
extern int GAimCount;
// Largest skeleton the aim layer handles (Man::Animate's matrix array).
constexpr int kAimMaxBones = 128;
// Matrix of skeleton bone `bone` in the current pose (rest model space to
// posed model space), for the caller's `ctx`.
using AimPosedFn = Matrix4 (*)(const void* ctx, int bone);
// The aim move of every bone of the unit's skeleton this moment: the final
// matrix of bone k is out[k] * posed(k); moved[k] false means identity (out[k]
// is then left as it was). False when the unit has no aim now (no record, no
// bones, or an angle of 0), so the caller does nothing.
bool AimMoves(const Object* obj, const Skeleton* skeleton, const WeightInfo& weights, LODShape* shape, AimPosedFn posed,
              const void* ctx, Matrix4* out, bool* moved, int nBones);
// True when any bone of the unit can be moved by its aim layer (cheap: no
// pose). For callers that want to skip the posed matrices.
bool AimMayMove(const Object* obj);

// ---- damage, footfalls
// Called at the end of Object::LocalDammage, before HitBy. May lower the
// total damage back under the unit's ceiling. `delta` is the total damage the
// hit added before any clamp.
void OnLocalDammage(Object* obj, EntityAI* owner, const char* ammo, Vector3Par modelPos, float delta);
void OnFootfall(Man* man, bool left);

// [garagon round 3, MOTION] cleanSwitch (SoldierOldMove.cpp): gives a non-looped clip that lost its last
// key at load (preloaded while its looped flag still had the loader's default) every key of its file
// again. True when it re-read the file. The clip is shared by every unit whose moves name its file.
bool KeepLastKey(AnimationRT* anim);
// [garagon round 3, MOTION] end

// ---- service lifetime
void Simulate(float deltaT);
void InitMission();
// Drops every record (and with it every light and emitter bound to a unit)
// while the world still exists. Called from World::~World: the static record
// list would otherwise be destroyed by the C runtime at exit, after the world
// its lights detach from is gone.
void Shutdown();

} // namespace Kaiju
} // namespace Poseidon
