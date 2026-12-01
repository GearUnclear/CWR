// Film lights (video-production only): the script commands a shoot lights a
// shot with, the way a film set does. Invisible key, fill, rim, kicker,
// practical boosts and soft bounce, placed and animated from the take's
// script; nothing of them shows in frame. The lights themselves, their limits
// and their budget: Graphics/Rendering/Lighting/FilmLights.hpp. The crews'
// guide: tmp\trailer-bonfire\production\kit\FILM-LIGHTS.md.
//
//   filmLightCreate [where, type, colour, intensity, range, spot, castShadow, size] -> handle (-1: refused)
//   filmLightSet [handle, "key", value, ...]                                        -> true / false
//   filmLightAttach [handle, where]                                                 -> true / false
//   filmLightDelete handle                                                          -> true / false
//   filmLightClear                                                                  -> lights removed
//   filmLightCount                                                                  -> lights
//   filmLightInfo handle                                                            -> one line ("" unknown)
//   filmLightError                                                                  -> the last refusal's reason
//   filmLightMeter                                     -> [screenPerRig, keyLum, skyLum, night, frame]
//   filmLightVersion                                                                -> 1
//
// A refused call logs "FILMLIGHT refused: <why>" and changes nothing. Positions
// are getPos order [east, north, metres above the ground]; object offsets are
// model space [right, forward, up]. Fades run on the simulation clock, so a
// paused or fixed-step capture eases exactly.

#include <Evaluator/express.hpp>
#include <Poseidon/Game/Commands/GameStateExt.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Game/Commands/GameStateExtCommon.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/FilmLights.hpp>
#include <Poseidon/World/Scene/Object.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/Foundation/Logging/Logging.hpp>
#include <Poseidon/Foundation/Modules/Modules.hpp>

#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using namespace Poseidon;
namespace fl = Poseidon::lighting;

namespace
{

constexpr float kFilmApiVersion = 1.0f;

// The engine side of a light's places: the objects its anchor and aim name.
struct FilmLinks
{
    OLink<Object> anchor;
    OLink<Object> aim;
};
std::map<std::uint32_t, FilmLinks> s_links;
std::string s_lastError;

double SimClock()
{
    return Glob.time.toFloat();
}

bool Refuse(const std::string& why)
{
    // (A script refusing every frame logs each new reason once.)
    if (why != s_lastError)
        LOG_WARN(Script, "FILMLIGHT refused: {}", why);
    s_lastError = why;
    return false;
}

// A script value as the pure parser's FilmArg; objects go to `objects`.
fl::FilmArg ToFilmArg(GameValuePar v, std::vector<Object*>& objects, int depth = 0)
{
    fl::FilmArg a;
    if (depth > 4)
        return a;
    const GameType t = v.GetType();
    if (t == GameScalar)
        return fl::FilmArg::Num(static_cast<float>(v));
    if (t == GameBool)
        return fl::FilmArg::Bool(static_cast<bool>(v));
    if (t == GameString)
    {
        GameStringType s = v;
        return fl::FilmArg::Str((const char*)s);
    }
    if (t == GameObject)
    {
        Object* obj = GetObject(v);
        if (!obj)
            return a;
        objects.push_back(obj);
        return fl::FilmArg::Obj(static_cast<int>(objects.size()) - 1);
    }
    if (t == GameArray)
    {
        const GameArrayType& arr = v;
        std::vector<fl::FilmArg> items;
        items.reserve(static_cast<size_t>(arr.Size()));
        for (int i = 0; i < arr.Size(); ++i)
            items.push_back(ToFilmArg(arr[i], objects, depth + 1));
        return fl::FilmArg::Arr(std::move(items));
    }
    return a;
}

Object* ObjectAt(const std::vector<Object*>& objects, int index)
{
    return index >= 0 && index < static_cast<int>(objects.size()) ? objects[static_cast<size_t>(index)] : nullptr;
}

// Model space from the script's [right, forward, up].
Vector3 ModelOffset(const float v[3])
{
    return Vector3(v[0], v[2], v[1]);
}

// World from the script's [east, north, above ground].
Vector3 WorldAboveGround(const float v[3])
{
    const float ground = GLandscape ? GLandscape->SurfaceYAboveWater(v[0], v[1]) : 0.0f;
    return Vector3(v[0], ground + v[2], v[1]);
}

// A point on an object: its memory point (animated) or its origin, plus the
// model offset.
bool ObjectPoint(const Object* obj, const std::string& point, const float off[3], Vector3& out)
{
    if (!obj)
        return false;
    Vector3 model = ModelOffset(off);
    if (!point.empty())
    {
        LODShape* shape = obj->GetShape();
        const int level = shape ? shape->FindMemoryLevel() : -1;
        Shape* memory = level >= 0 ? shape->Level(level) : nullptr;
        const int index = memory ? memory->PointIndex(point.c_str()) : -1;
        if (index < 0)
            return false;
        model = obj->AnimatePoint(level, index) + model;
    }
    out = obj->PositionModelToWorld(model);
    return true;
}

// Places every light for this frame (FilmLights.hpp resolver).
void ResolveAll(fl::FilmLightSet& set)
{
    for (auto it = s_links.begin(); it != s_links.end();)
    {
        if (!set.Find(it->first))
            it = s_links.erase(it);
        else
            ++it;
    }
    for (fl::FilmLightRecord& r : set.Records())
    {
        const fl::FilmLightSpec& s = r.spec;
        FilmLinks& links = s_links[r.id];
        Vector3 pos;
        bool placed = false;
        if (s.anchor.kind == fl::FilmAnchorKind::World)
        {
            pos = WorldAboveGround(s.anchor.pos);
            placed = true;
        }
        else
            placed = ObjectPoint(links.anchor.GetLink(), s.anchor.point, s.anchor.pos, pos);
        r.resolved = placed;
        if (!placed)
            continue;
        r.pos[0] = pos.X();
        r.pos[1] = pos.Y();
        r.pos[2] = pos.Z();
        if (!s.params.spot)
            continue;
        Vector3 dir;
        bool aimed = false;
        if (s.aim.kind == fl::FilmAimKind::Dir)
        {
            dir = Vector3(s.aim.v[0], s.aim.v[2], s.aim.v[1]);
            aimed = true;
        }
        else
        {
            Vector3 target;
            if (s.aim.kind == fl::FilmAimKind::Pos)
            {
                target = WorldAboveGround(s.aim.v);
                aimed = true;
            }
            else
                aimed = ObjectPoint(links.aim.GetLink(), s.aim.point, s.aim.v, target);
            dir = target - pos;
        }
        const float len = dir.Size();
        // (An aim that is gone, or on the light itself, keeps the last beam.)
        if (aimed && len > 1e-4f)
        {
            r.dir[0] = dir.X() / len;
            r.dir[1] = dir.Y() / len;
            r.dir[2] = dir.Z() / len;
        }
    }
}

void EnsureHooks()
{
    fl::SetFilmResolver(ResolveAll);
    fl::SetFilmClock(SimClock);
}

// Checks the objects a spec names and links them to light `id`.
bool LinkObjects(std::uint32_t id, const fl::FilmLightSpec& spec, const std::vector<Object*>& objects, bool anchor,
                 bool aim)
{
    FilmLinks& links = s_links[id];
    if (anchor)
        links.anchor = spec.anchor.kind == fl::FilmAnchorKind::Object ? ObjectAt(objects, spec.anchor.object) : nullptr;
    if (aim)
        links.aim = spec.aim.kind == fl::FilmAimKind::Object ? ObjectAt(objects, spec.aim.object) : nullptr;
    return true;
}

bool CheckObjects(const fl::FilmLightSpec& spec, const std::vector<Object*>& objects, bool anchor, bool aim)
{
    if (anchor && spec.anchor.kind == fl::FilmAnchorKind::Object)
    {
        Object* obj = ObjectAt(objects, spec.anchor.object);
        if (!obj)
            return Refuse("the light's object is null");
        Vector3 p;
        if (!spec.anchor.point.empty() && !ObjectPoint(obj, spec.anchor.point, spec.anchor.pos, p))
            return Refuse("no memory point '" + spec.anchor.point + "' on the light's object");
    }
    if (aim && spec.aim.kind == fl::FilmAimKind::Object)
    {
        Object* obj = ObjectAt(objects, spec.aim.object);
        if (!obj)
            return Refuse("the aim's object is null");
        Vector3 p;
        if (!spec.aim.point.empty() && !ObjectPoint(obj, spec.aim.point, spec.aim.v, p))
            return Refuse("no memory point '" + spec.aim.point + "' on the aim's object");
    }
    return true;
}

std::uint32_t HandleOf(GameValuePar v)
{
    if (v.GetType() != GameScalar)
        return 0;
    const float f = static_cast<float>(v);
    // whole handles only, under the shadow id bit
    if (!(f >= 1.0f) || f >= static_cast<float>(fl::kFilmShadowIdBit) || f != std::floor(f))
        return 0;
    return static_cast<std::uint32_t>(f);
}

GameValue Create(const GameState*, GameValuePar oper)
{
    EnsureHooks();
    std::vector<Object*> objects;
    const fl::FilmArg args = ToFilmArg(oper, objects);
    fl::FilmLightSpec spec;
    std::string why;
    if (!fl::ParseFilmCreate(args, spec, why))
    {
        Refuse(why);
        return -1.0f;
    }
    if (!CheckObjects(spec, objects, true, spec.params.spot))
        return -1.0f;
    const std::uint32_t id = fl::GFilmLights().Create(spec);
    if (id == 0)
    {
        Refuse("all " + std::to_string(fl::kMaxFilmLights) + " film lights are in use");
        return -1.0f;
    }
    // (links of lights a mission reset or filmLightClear removed)
    for (auto it = s_links.begin(); it != s_links.end();)
        it = fl::GFilmLights().Find(it->first) ? std::next(it) : s_links.erase(it);
    LinkObjects(id, spec, objects, true, true);
    LOG_INFO(Script, "FILMLIGHT create {} {} I={:.3f} range={:.1f} size={:.2f} shadow={}", id,
             spec.params.spot ? "spot" : "point", spec.params.intensity, spec.params.range, spec.params.size,
             spec.params.castShadow ? 1 : 0);
    return static_cast<float>(id);
}

GameValue Set(const GameState*, GameValuePar oper)
{
    EnsureHooks();
    if (oper.GetType() != GameArray)
        return Refuse("filmLightSet takes [handle, \"key\", value, ...]");
    const GameArrayType& a = oper;
    const std::uint32_t id = a.Size() > 0 ? HandleOf(a[0]) : 0;
    fl::FilmLightRecord* r = id ? fl::GFilmLights().FindMutable(id) : nullptr;
    if (!r)
        return Refuse("unknown film light handle");
    std::vector<Object*> objects;
    const fl::FilmArg args = ToFilmArg(oper, objects);
    fl::FilmLightSpec spec = r->spec;
    fl::FilmSetResult res;
    std::string why;
    if (!fl::ParseFilmSet(args, 1, spec, res, why))
        return Refuse(why);
    if (!CheckObjects(spec, objects, res.anchorChanged, res.aimChanged))
        return false;
    fl::GFilmLights().Set(id, spec, res.fade, SimClock());
    LinkObjects(id, spec, objects, res.anchorChanged, res.aimChanged);
    return true;
}

GameValue Attach(const GameState*, GameValuePar oper)
{
    EnsureHooks();
    if (oper.GetType() != GameArray)
        return Refuse("filmLightAttach takes [handle, where]");
    const GameArrayType& a = oper;
    const std::uint32_t id = a.Size() == 2 ? HandleOf(a[0]) : 0;
    fl::FilmLightRecord* r = id ? fl::GFilmLights().FindMutable(id) : nullptr;
    if (!r)
        return Refuse("filmLightAttach takes [handle, where] with a known handle");
    std::vector<Object*> objects;
    const fl::FilmArg where = ToFilmArg(a[1], objects);
    fl::FilmLightSpec spec = r->spec;
    std::string why;
    if (!fl::ParseFilmWhere(where, spec.anchor, why))
        return Refuse(why);
    if (!CheckObjects(spec, objects, true, false))
        return false;
    fl::GFilmLights().Set(id, spec, 0.0f, SimClock());
    LinkObjects(id, spec, objects, true, false);
    return true;
}

GameValue Delete(const GameState*, GameValuePar oper)
{
    const std::uint32_t id = HandleOf(oper);
    if (!id || !fl::GFilmLights().Remove(id))
        return Refuse("unknown film light handle");
    s_links.erase(id);
    return true;
}

GameValue ClearAll(const GameState*)
{
    s_links.clear();
    return static_cast<float>(fl::GFilmLights().Clear());
}

GameValue Count(const GameState*)
{
    return static_cast<float>(fl::GFilmLights().Records().size());
}

GameValue Info(const GameState*, GameValuePar oper)
{
    const std::uint32_t id = HandleOf(oper);
    const fl::FilmLightRecord* r = id ? fl::GFilmLights().Find(id) : nullptr;
    if (!r)
        return GameValue("");
    float intensity = 0.0f, rgb[3] = {0.0f, 0.0f, 0.0f}, size = 0.0f;
    fl::FilmCurrentValues(*r, SimClock(), intensity, rgb, size);
    const fl::FilmLightParams& p = r->spec.params;
    char buf[512];
    // (Positions in getPos order: east, north, height above sea.)
    std::snprintf(buf, sizeof(buf),
                  "id=%u %s on=%d placed=%d pos=[%.2f,%.2f,%.2f] dir=[%.3f,%.3f,%.3f] I=%.4f (target %.4f) "
                  "rgb=[%.3f,%.3f,%.3f] size=%.2f range=%.1f cone=%.1f soft=%.2f shadow=%d fade=%.2f",
                  r->id, p.spot ? "spot" : "point", p.on ? 1 : 0, r->resolved ? 1 : 0, r->pos[0], r->pos[2], r->pos[1],
                  r->dir[0], r->dir[2], r->dir[1], static_cast<double>(intensity), static_cast<double>(p.intensity),
                  static_cast<double>(rgb[0]), static_cast<double>(rgb[1]), static_cast<double>(rgb[2]),
                  static_cast<double>(size), static_cast<double>(p.range), static_cast<double>(p.coneDeg),
                  static_cast<double>(p.softness), p.castShadow ? 1 : 0, static_cast<double>(r->rampSeconds));
    return GameValue(buf);
}

GameValue LastError(const GameState*)
{
    return GameValue(s_lastError.c_str());
}

GameValue Meter(const GameState* state)
{
    const fl::FilmMeter m = fl::ReadFilmMeter();
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    array.Resize(5);
    array[0] = m.screenPerRig;
    array[1] = m.keyLum;
    array[2] = m.skyLum;
    array[3] = m.night;
    array[4] = static_cast<float>(m.frame);
    return value;
}

GameValue Version(const GameState*)
{
    return kFilmApiVersion;
}

} // namespace

// Called from GameStateExtTestAudio.cpp's INIT_MODULE to keep this TU in the
// link (no other code references these verbs).
void EnsureGameStateExtFilmLightsLinked() {}

INIT_MODULE(GameStateExtFilmLights, 3)
{
    GGameState.NewFunction(GameFunction(GameScalar, "filmLightCreate", Create, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "filmLightSet", Set, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "filmLightAttach", Attach, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "filmLightDelete", Delete, GameScalar));
    GGameState.NewNularOp(GameNular(GameScalar, "filmLightClear", ClearAll));
    GGameState.NewNularOp(GameNular(GameScalar, "filmLightCount", Count));
    GGameState.NewFunction(GameFunction(GameString, "filmLightInfo", Info, GameScalar));
    GGameState.NewNularOp(GameNular(GameString, "filmLightError", LastError));
    GGameState.NewNularOp(GameNular(GameArray, "filmLightMeter", Meter));
    GGameState.NewNularOp(GameNular(GameScalar, "filmLightVersion", Version));
    EnsureHooks();
};
