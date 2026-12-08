#pragma once

// Internal state of the giant-creature support, shared by the service, the
// far draw pass and the script commands. Engine files include Kaiju.hpp, not
// this header.

#include <Poseidon/Game/Kaiju/Kaiju.hpp>
#include <Poseidon/Game/Kaiju/KaijuMath.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Foundation/Types/LLinks.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/Lights.hpp>
#include <Poseidon/World/Entities/Vehicles/Vehicle.hpp>
#include <Evaluator/express.hpp>
#include <cstdint>
#include <memory>
#include <vector>

namespace Poseidon::Kaiju
{

enum FarMode
{
    FarOff,     // no far draw asked for
    FarNormal,  // inside the camera far plane: normal object pass, exempt from objectsZ, fog floor
    FarOwnPass, // reaches past the far plane: drawn by the far pass
    FarHidden   // beyond the far limit or off screen: not drawn
};

struct HitRecord
{
    OLink<Object> attacker;
    RString ammo;
    Vector3 modelPos;
    Vector3 worldPos;
    float delta = 0;
    float time = 0;
};

// A point light that rides on a unit. LightPointOnVehicle wants a flare shape
// and a config class; this one is only the light.
#pragma warning(disable : 4250)
class KaijuLight : public LightPoint, public AttachedOnVehicle
{
  public:
    KaijuLight(Object* vehicle, Vector3Par pos);
    // [garagon round 3, GLOW] the night lens flare (Scene::DrawFlares) times its unit's lightFlare
    float flare = 1.0f;
    float FlareIntensity(Vector3Par camPos, Vector3Par camDir) const override;
    // [garagon round 3, GLOW] end
};
#pragma warning(default : 4250)

struct LightSlot
{
    RString name;
    Ref<KaijuLight> light;
    int pointIndex = -1; // animated memory point, or -1 for a fixed model offset
    Vector3 offset;
};

struct EmitterSlot
{
    RString name;
    GameValue drop; // a 19 element `drop` array, object last
    float rate = 0; // particles per second
    float carry = 0;
};

// One glow band: a named selection of the unit's model that lights on its own
// (kjGlowSel, kjGlowWave). KaijuGlow.cpp.
struct GlowBand
{
    RString name;
    GlowRamp ramp;
    int lastVerts = -1; // vertices of the selection in the LOD last drawn, -1 before the first draw
    int lastPath = 0;   // [glow-gpu] path of the last draw: 0 none yet, 1 software T&L, 2 hardware (vertex buffer)
};

// Which band each vertex of one LOD shape belongs to, built from the shape's
// named selections the first time the unit is drawn with that shape.
struct BandMap
{
    const void* shape = nullptr;
    int nVertex = 0;
    int version = -1;            // the unit's bandVersion it was built for
    std::vector<uint8_t> band;   // per vertex: 0 = none, else band index + 1
    std::vector<uint8_t> weight; // per vertex: selection weight (255 = full)
    std::vector<int> counts;     // per band: vertices in this shape
    std::vector<float> texAvg;   // per band: 3 floats, the average colour of its faces' textures (look 5)
    int lo = 0, hi = 0;          // vertex range holding any band vertex (empty when lo >= hi)
    // [glow-gpu] the hardware path's extras (KaijuGlow.cpp HwExtras), built for `hwShape` at `hwVersion`
    const void* hwShape = nullptr;
    int hwVersion = -1;
    std::vector<uint8_t> bandSection;   // per section: 1 = no-light faces of a band (drawn as ordinary faces)
    std::vector<uint8_t> shiningVertex; // per vertex: 1 = on a no-light face
    // [garagon round 3, GLOW] look 6 and the fin light, computed once per shape (KaijuGlow.cpp MapFor)
    std::vector<float> core;     // per vertex: core weight of a band vertex (0 thin edge .. 1 thick middle)
    bool nearBuilt = false;      // the three below are built the first time the fin light is on
    std::vector<uint8_t> nearBand; // per vertex not in a band: nearest band index + 1 (0 = none within reach)
    std::vector<float> nearDist;   // its distance to the nearest band vertex (m)
    std::vector<int> nearVert;     // that band vertex
    // [garagon round 3, GLOW] end
};

constexpr int kMaxGlowBands = 16;

// One bone of a unit's aim layer (kjAimBones). KaijuAim.cpp.
struct AimBone
{
    RString name;
    float share = 0;       // share of the yaw and pitch this bone turns by (about its own pivot)
    bool hasPivot = false; // pivot given by the script (rest model space), else found from the skin
    Vector3 pivot;
    RString parent; // parent given by the script, else the skeleton table's
};

// A unit's aim layer: the bones and the ramp, plus what was resolved against
// one skeleton and model (bone indices, the chain above every bone, pivots).
struct AimState
{
    std::vector<AimBone> bones;
    AimRamp ramp;
    int version = 0; // bumped when the bones change

    const void* skeleton = nullptr; // resolved for
    const void* shape = nullptr;
    int resolvedVersion = -1;
    std::vector<int> boneIndex;     // per aim bone: skeleton bone index or -1
    std::vector<Vector3> restPivot; // per aim bone: pivot in rest model space
    std::vector<int> pivotFrom;     // per aim bone: 0 none, 1 given, 2 shared skin, 3 nearest skin, 4 bone centre
    std::vector<std::vector<int8_t>> chain; // per skeleton bone: aim bones above it and itself, root first
};

struct Unit
{
    OLink<Object> obj;
    Traits traits;

    // glow bands (KaijuGlow.cpp)
    std::vector<GlowBand> bands;
    int bandVersion = 0;
    std::vector<BandMap> bandMaps;

    // aim layer (KaijuAim.cpp)
    std::unique_ptr<AimState> aim;
    std::unique_ptr<AimState> feet; // [garagon loco] the leg joints of footGround (KaijuAim.cpp)

    // steer
    bool steer = false;
    bool steerToPos = false;
    Vector3 steerPos;
    float steerHeading = 0;
    Gait gait = GaitStop;
    float arriveRadius = 0;
    bool arrived = false;
    float steerRate = 1; // clip rate while steered, 1 = the clip's own speed

    // far draw, refreshed by FarBeginFrame
    FarMode farMode = FarOff;
    float farDist = 0;
    float farPlanarZ = 0;
    float farFloor = 0;
    int farFramesNormal = 0;
    int farFramesOwnPass = 0;
    int lastLevel = -1; // the LOD last chosen for drawing (normal pass or far pass)

    std::vector<HitRecord> hits;
    int hitsDropped = 0;

    int stepCount = 0;
    bool stepLeft = false;
    Vector3 stepPos;

    std::vector<LightSlot> lights;
    std::vector<EmitterSlot> emitters;
};

struct Tremor
{
    Vector3 pos;
    float strength = 0;
    float fullRadius = 0;
    float zeroRadius = 0;
    float start = 0;
    float duration = 0;
    float freq = 7.0f;
};

extern int GFarDebug; // KaijuFarDraw.cpp, development switch

std::vector<std::unique_ptr<Unit>>& Units();
Unit* FindUnit(const Object* obj);
Unit& EnsureUnit(Object* obj);
void RemoveUnit(const Object* obj);
// Recomputes the inline guard globals after any change.
void Recount();

bool SetTrait(Object* obj, const char* name, float value);
bool GetTrait(const Object* obj, const char* name, float& value);

void AddTremor(Vector3Par pos, float strength, float fullRadius, float zeroRadius, float duration, float freq);
// Total tremor gain felt at a position now, and the rate of the strongest.
float ShakeGainAt(Vector3Par pos, float* freq = nullptr);
int TremorCount();

bool SetLight(Object* obj, const char* slot, const char* point, Vector3Par offset, ColorVal color, float brightness);
int LightCount(const Object* obj);
bool SetEmitter(Object* obj, const char* slot, const GameValue& drop, float rate);

bool SetSteerPos(Object* obj, Vector3Par pos, Gait gait, float arriveRadius, float rate = 1.0f);
bool SetSteerHeading(Object* obj, float heading, Gait gait, float rate = 1.0f);
void StopSteer(Object* obj);

bool Knockback(Object* obj, Vector3Par deltaV);

// World position of a memory point of the object in its current pose.
bool PointWorld(const Object* obj, const char* point, Vector3& out);

// ---- glow bands (KaijuGlow.cpp)
// The band of that name, made when `create` (at most kMaxGlowBands a unit).
GlowBand* FindBand(Object* obj, const char* name, bool create);
// Ramp to `target` over `seconds`, starting `delay` seconds from now (0: at once, dropping
// what is queued for the band).
bool SetBand(Object* obj, const char* name, float target, float seconds, const float rgb[3], float delay);
// Current strength and colour of a band (its queue advanced to now).
void BandNow(GlowBand& band, float& strength, float rgb[3]);

// ---- aim layer (KaijuAim.cpp)
// Sets the bones of the unit's aim layer (an empty list removes the layer).
// Returns the number of bones kept.
int SetAimBones(Object* obj, const std::vector<AimBone>& bones);
// Ramps the aim to (yaw, pitch) degrees over seconds; uses the default bones
// when none were set. False for an object that is not a Man.
bool SetAim(Object* obj, float yawDeg, float pitchDeg, float seconds);
// The aim state of the unit, or nullptr.
AimState* FindAim(const Object* obj);
// Current yaw and pitch in degrees (the ramp at now).
void AimNow(const AimState& aim, float out[2]);
// Resolves the aim bones of a unit against its skeleton and model now
// (normally done at the first draw), so a script can read them back.
void ResolveAimFor(Object* obj);

bool Roar(Object* obj, const char* sound, float revealRadius, float fearRadius, float fearSeconds, int& revealed,
          int& fled);

} // namespace Poseidon::Kaiju
