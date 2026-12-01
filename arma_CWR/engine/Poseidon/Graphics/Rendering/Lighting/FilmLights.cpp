#include <Poseidon/Graphics/Rendering/Lighting/FilmLights.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/FrameLights.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>

namespace Poseidon::lighting
{

namespace
{

constexpr float kDegToRad = 0.01745329252f;

float Clamp(float v, float lo, float hi)
{
    if (!(v == v))
        return lo;
    return std::min(std::max(v, lo), hi);
}

float Luma(const float c[3])
{
    return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2];
}

bool NormaliseLuma(float c[3])
{
    for (int i = 0; i < 3; ++i)
        c[i] = std::max(c[i], 0.0f);
    const float l = Luma(c);
    if (!(l > 1e-6f) || !std::isfinite(l))
        return false;
    for (int i = 0; i < 3; ++i)
        c[i] /= l;
    return true;
}

bool SameText(const std::string& a, const char* b)
{
    size_t i = 0;
    for (; i < a.size() && b[i]; ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return i == a.size() && b[i] == 0;
}

bool IsNum(const FilmArg& a)
{
    return a.type == FilmArg::Type::Num && std::isfinite(a.num);
}

bool Vec3(const FilmArg& a, float v[3])
{
    if (a.type != FilmArg::Type::Arr || a.arr.size() != 3)
        return false;
    for (int i = 0; i < 3; ++i)
    {
        if (!IsNum(a.arr[static_cast<size_t>(i)]))
            return false;
        v[i] = a.arr[static_cast<size_t>(i)].num;
    }
    return true;
}

bool ParseColour(const FilmArg& a, float rgb[3], std::string& why)
{
    float c[3];
    if (IsNum(a))
    {
        KelvinToLinearRgb(a.num, c);
    }
    else if (a.type == FilmArg::Type::Str)
    {
        if (!FilmColourByName(a.str.c_str(), c))
        {
            why = "unknown colour name '" + a.str + "'";
            return false;
        }
    }
    else if (!Vec3(a, c) || !NormaliseLuma(c))
    {
        why = "colour must be [r, g, b] (not black), a kelvin number or a colour name";
        return false;
    }
    for (int i = 0; i < 3; ++i)
        rgb[i] = c[i];
    return true;
}

// [object, ...] tail: offset or memory point (+ offset).
bool ParseObjectTail(const FilmArg& a, int& object, std::string& point, float off[3], std::string& why)
{
    if (a.type == FilmArg::Type::Obj)
    {
        object = a.obj;
        point.clear();
        off[0] = off[1] = off[2] = 0.0f;
        return object >= 0;
    }
    if (a.type != FilmArg::Type::Arr || a.arr.empty() || a.arr[0].type != FilmArg::Type::Obj || a.arr[0].obj < 0)
        return false;
    const size_t n = a.arr.size();
    object = a.arr[0].obj;
    point.clear();
    off[0] = off[1] = off[2] = 0.0f;
    if (n == 1)
        return true;
    if (n == 2 && Vec3(a.arr[1], off))
        return true;
    if ((n == 2 || n == 3) && a.arr[1].type == FilmArg::Type::Str)
    {
        point = a.arr[1].str;
        if (n == 3 && !Vec3(a.arr[2], off))
        {
            why = "the offset after a memory point must be [right, forward, up]";
            return false;
        }
        return true;
    }
    why = "an object place is [object], [object, [right, forward, up]] or [object, \"point\"(, offset)]";
    return false;
}

bool ParseAim(const FilmArg& a, FilmAim& out, std::string& why)
{
    FilmAim aim;
    if (Vec3(a, aim.v))
    {
        const float l = std::sqrt(aim.v[0] * aim.v[0] + aim.v[1] * aim.v[1] + aim.v[2] * aim.v[2]);
        if (!(l > 1e-6f))
        {
            why = "a spot's direction must not be zero";
            return false;
        }
        for (float& v : aim.v)
            v /= l;
        aim.kind = FilmAimKind::Dir;
        out = aim;
        return true;
    }
    std::string w;
    if (ParseObjectTail(a, aim.object, aim.point, aim.v, w))
    {
        aim.kind = FilmAimKind::Object;
        out = aim;
        return true;
    }
    why = w.empty() ? "a spot aims along [east, north, up], at an object or at [object, offset or point]" : w;
    return false;
}

bool ParseType(const FilmArg& a, bool& spot, std::string& why)
{
    if (a.type == FilmArg::Type::Str && SameText(a.str, "spot"))
        spot = true;
    else if (a.type == FilmArg::Type::Str && SameText(a.str, "point"))
        spot = false;
    else
    {
        why = "type must be \"point\" or \"spot\"";
        return false;
    }
    return true;
}

bool ParseNum(const FilmArg& a, float& v, const char* what, std::string& why)
{
    if (!IsNum(a))
    {
        why = std::string(what) + " must be a number";
        return false;
    }
    v = a.num;
    return true;
}

void ClampParams(FilmLightParams& p)
{
    p.intensity = Clamp(p.intensity, 0.0f, kFilmMaxIntensity);
    p.range = Clamp(p.range, kFilmMinRange, kFilmMaxRange);
    p.size = Clamp(p.size, kFilmMinSize, kFilmMaxSize);
    p.coneDeg = Clamp(p.coneDeg, kFilmMinConeDeg, kFilmMaxConeDeg);
    p.softness = Clamp(p.softness, 0.0f, 1.0f);
}

float Smooth01(float t)
{
    t = Clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

FilmResolveFn gResolver = nullptr;
FilmClockFn gClock = nullptr;
FilmMeter gMeter;

} // namespace

FilmArg FilmArg::Num(float v)
{
    FilmArg a;
    a.type = Type::Num;
    a.num = v;
    return a;
}
FilmArg FilmArg::Str(const char* s)
{
    FilmArg a;
    a.type = Type::Str;
    a.str = s ? s : "";
    return a;
}
FilmArg FilmArg::Bool(bool v)
{
    FilmArg a;
    a.type = Type::Bool;
    a.b = v;
    return a;
}
FilmArg FilmArg::Obj(int index)
{
    FilmArg a;
    a.type = Type::Obj;
    a.obj = index;
    return a;
}
FilmArg FilmArg::Arr(std::vector<FilmArg> items)
{
    FilmArg a;
    a.type = Type::Arr;
    a.arr = std::move(items);
    return a;
}

void KelvinToLinearRgb(float kelvin, float out[3])
{
    // Planck's locus in CIE 1931 xy (Kim et al. 2002 cubic fit, 1667 to
    // 25000 K), Y = 1, to linear sRGB (D65 white).
    const double t = Clamp(kelvin, std::max(kFilmMinKelvin, 1667.0f), kFilmMaxKelvin);
    const double t2 = t * t, t3 = t2 * t;
    const double x = t <= 4000.0 ? -0.2661239e9 / t3 - 0.2343589e6 / t2 + 0.8776956e3 / t + 0.179910
                                 : -3.0258469e9 / t3 + 2.1070379e6 / t2 + 0.2226347e3 / t + 0.240390;
    const double x2 = x * x, x3 = x2 * x;
    double y;
    if (t <= 2222.0)
        y = -1.1063814 * x3 - 1.34811020 * x2 + 2.18555832 * x - 0.20219683;
    else if (t <= 4000.0)
        y = -0.9549476 * x3 - 1.37418593 * x2 + 2.09137015 * x - 0.16748867;
    else
        y = 3.0817580 * x3 - 5.87338670 * x2 + 3.75112997 * x - 0.37001483;
    const double X = x / y, Y = 1.0, Z = (1.0 - x - y) / y;
    float c[3] = {static_cast<float>(3.2406 * X - 1.5372 * Y - 0.4986 * Z),
                  static_cast<float>(-0.9689 * X + 1.8758 * Y + 0.0415 * Z),
                  static_cast<float>(0.0557 * X - 0.2040 * Y + 1.0570 * Z)};
    if (!NormaliseLuma(c))
        c[0] = c[1] = c[2] = 1.0f;
    for (int i = 0; i < 3; ++i)
        out[i] = c[i];
}

bool FilmColourByName(const char* name, float out[3])
{
    if (!name)
        return false;
    const std::string n = name;
    struct Named
    {
        const char* name;
        float kelvin;
        float toWhite; // share of the way to white (a restrained warm source)
        float green;   // green channel factor (moonlight's touch of magenta-blue)
    };
    static const Named kNamed[] = {
        {"daylight", 5600.0f, 0.0f, 1.0f}, {"noon", 5000.0f, 0.0f, 1.0f},     {"overcast", 6500.0f, 0.0f, 1.0f},
        {"shade", 7500.0f, 0.0f, 1.0f},    {"tungsten", 3200.0f, 0.0f, 1.0f}, {"halogen", 3000.0f, 0.0f, 1.0f},
        {"fire", 2400.0f, 0.5f, 1.0f},     {"candle", 1900.0f, 0.33f, 1.0f},  {"moonlight", 9000.0f, 0.0f, 0.95f},
        {"white", 6500.0f, 1.0f, 1.0f},
    };
    for (const Named& c : kNamed)
    {
        if (!SameText(n, c.name))
            continue;
        float rgb[3];
        KelvinToLinearRgb(c.kelvin, rgb);
        for (int i = 0; i < 3; ++i)
            rgb[i] += (1.0f - rgb[i]) * c.toWhite;
        rgb[1] *= c.green;
        NormaliseLuma(rgb);
        for (int i = 0; i < 3; ++i)
            out[i] = rgb[i];
        return true;
    }
    return false;
}

bool ParseFilmWhere(const FilmArg& where, FilmAnchor& out, std::string& why)
{
    FilmAnchor a;
    if (Vec3(where, a.pos))
    {
        a.kind = FilmAnchorKind::World;
        out = a;
        return true;
    }
    std::string w;
    if (ParseObjectTail(where, a.object, a.point, a.pos, w))
    {
        a.kind = FilmAnchorKind::Object;
        out = a;
        return true;
    }
    why = w.empty() ? "where must be [east, north, above ground], an object or [object, offset or point]" : w;
    return false;
}

bool ParseFilmCreate(const FilmArg& args, FilmLightSpec& out, std::string& why)
{
    if (args.type != FilmArg::Type::Arr || args.arr.empty())
    {
        why = "filmLightCreate takes [where, type, colour, intensity, range, spot, castShadow, size]";
        return false;
    }
    if (args.arr.size() > 8)
    {
        why = "filmLightCreate takes at most 8 arguments";
        return false;
    }
    FilmLightSpec s;
    KelvinToLinearRgb(5600.0f, s.params.rgb);
    const std::vector<FilmArg>& a = args.arr;
    if (!ParseFilmWhere(a[0], s.anchor, why))
        return false;
    if (a.size() > 1 && !ParseType(a[1], s.params.spot, why))
        return false;
    if (a.size() > 2 && !ParseColour(a[2], s.params.rgb, why))
        return false;
    if (a.size() > 3 && !ParseNum(a[3], s.params.intensity, "intensity", why))
        return false;
    if (a.size() > 4 && !ParseNum(a[4], s.params.range, "range", why))
        return false;
    if (a.size() > 5)
    {
        const FilmArg& sp = a[5];
        if (sp.type != FilmArg::Type::Arr || sp.arr.empty() || sp.arr.size() > 3)
        {
            why = "spot must be [aim, coneDeg, softness]";
            return false;
        }
        if (!ParseAim(sp.arr[0], s.aim, why))
            return false;
        if (sp.arr.size() > 1 && !ParseNum(sp.arr[1], s.params.coneDeg, "cone", why))
            return false;
        if (sp.arr.size() > 2 && !ParseNum(sp.arr[2], s.params.softness, "softness", why))
            return false;
    }
    if (a.size() > 6)
    {
        if (a[6].type != FilmArg::Type::Bool)
        {
            why = "castShadow must be true or false";
            return false;
        }
        s.params.castShadow = a[6].b;
    }
    if (a.size() > 7 && !ParseNum(a[7], s.params.size, "size", why))
        return false;
    ClampParams(s.params);
    out = s;
    return true;
}

bool ParseFilmSet(const FilmArg& args, int start, FilmLightSpec& spec, FilmSetResult& result, std::string& why)
{
    if (args.type != FilmArg::Type::Arr || start < 0 || static_cast<size_t>(start) > args.arr.size())
    {
        why = "filmLightSet takes [handle, \"key\", value, ...]";
        return false;
    }
    const size_t n = args.arr.size() - static_cast<size_t>(start);
    if (n == 0 || n % 2 != 0)
    {
        why = "filmLightSet needs \"key\", value pairs after the handle";
        return false;
    }
    FilmLightSpec s = spec;
    FilmSetResult r;
    for (size_t i = static_cast<size_t>(start); i < args.arr.size(); i += 2)
    {
        const FilmArg& k = args.arr[i];
        const FilmArg& v = args.arr[i + 1];
        if (k.type != FilmArg::Type::Str)
        {
            why = "filmLightSet keys are strings";
            return false;
        }
        const std::string& key = k.str;
        bool ok = true;
        if (SameText(key, "pos") || SameText(key, "attach"))
        {
            ok = ParseFilmWhere(v, s.anchor, why);
            r.anchorChanged = true;
        }
        else if (SameText(key, "type"))
            ok = ParseType(v, s.params.spot, why);
        else if (SameText(key, "rgb") || SameText(key, "colour") || SameText(key, "color"))
            ok = ParseColour(v, s.params.rgb, why);
        else if (SameText(key, "kelvin"))
        {
            ok = IsNum(v);
            if (ok)
                KelvinToLinearRgb(v.num, s.params.rgb);
            else
                why = "kelvin must be a number";
        }
        else if (SameText(key, "intensity"))
            ok = ParseNum(v, s.params.intensity, "intensity", why);
        else if (SameText(key, "range"))
            ok = ParseNum(v, s.params.range, "range", why);
        else if (SameText(key, "size"))
            ok = ParseNum(v, s.params.size, "size", why);
        else if (SameText(key, "cone"))
            ok = ParseNum(v, s.params.coneDeg, "cone", why);
        else if (SameText(key, "softness"))
            ok = ParseNum(v, s.params.softness, "softness", why);
        else if (SameText(key, "shadow") || SameText(key, "on"))
        {
            ok = v.type == FilmArg::Type::Bool;
            if (!ok)
                why = key + " must be true or false";
            else if (SameText(key, "shadow"))
                s.params.castShadow = v.b;
            else
                s.params.on = v.b;
        }
        else if (SameText(key, "dir"))
        {
            FilmAim aim;
            ok = Vec3(v, aim.v) && ParseAim(v, aim, why);
            if (!ok && why.empty())
                why = "dir must be [east, north, up]";
            if (ok)
                s.aim = aim;
            r.aimChanged = true;
        }
        else if (SameText(key, "aim"))
        {
            FilmAim aim;
            ok = v.type != FilmArg::Type::Arr || v.arr.empty() || v.arr[0].type == FilmArg::Type::Obj;
            ok = ok && ParseAim(v, aim, why);
            if (!ok && why.empty())
                why = "aim takes an object or [object, offset or point] (dir and aimPos take vectors)";
            if (ok)
                s.aim = aim;
            r.aimChanged = true;
        }
        else if (SameText(key, "aimPos"))
        {
            FilmAim aim;
            aim.kind = FilmAimKind::Pos;
            ok = Vec3(v, aim.v);
            if (!ok)
                why = "aimPos must be [east, north, above ground]";
            else
                s.aim = aim;
            r.aimChanged = true;
        }
        else if (SameText(key, "fade"))
        {
            ok = ParseNum(v, r.fade, "fade", why);
            r.fade = Clamp(r.fade, 0.0f, kFilmMaxFadeSeconds);
        }
        else
        {
            why = "unknown key '" + key + "'";
            ok = false;
        }
        if (!ok)
            return false;
    }
    ClampParams(s.params);
    spec = s;
    result = r;
    return true;
}

void FilmCurrentValues(const FilmLightRecord& r, double now, float& intensity, float rgb[3], float& size)
{
    const FilmLightParams& p = r.spec.params;
    float target[kFilmRampValues] = {p.intensity, p.rgb[0], p.rgb[1], p.rgb[2], p.size};
    float v[kFilmRampValues];
    if (r.rampSeconds > 0.0f)
    {
        const float t = Smooth01(static_cast<float>((now - r.rampStart) / r.rampSeconds));
        for (int i = 0; i < kFilmRampValues; ++i)
            v[i] = r.rampFrom[i] + (target[i] - r.rampFrom[i]) * t;
    }
    else
    {
        for (int i = 0; i < kFilmRampValues; ++i)
            v[i] = target[i];
    }
    intensity = std::max(v[0], 0.0f);
    rgb[0] = v[1];
    rgb[1] = v[2];
    rgb[2] = v[3];
    size = Clamp(v[4], kFilmMinSize, kFilmMaxSize);
}

std::uint32_t FilmLightSet::Create(const FilmLightSpec& spec)
{
    if (static_cast<int>(_records.size()) >= kMaxFilmLights)
        return 0;
    FilmLightRecord r;
    r.id = _nextId++;
    if (_nextId >= kFilmShadowIdBit)
        _nextId = 1;
    r.spec = spec;
    ClampParams(r.spec.params);
    _records.push_back(r);
    return r.id;
}

bool FilmLightSet::Set(std::uint32_t id, const FilmLightSpec& spec, float fade, double now)
{
    FilmLightRecord* r = FindMutable(id);
    if (!r)
        return false;
    float from[kFilmRampValues];
    FilmCurrentValues(*r, now, from[0], from + 1, from[4]);
    const FilmLightParams& o = r->spec.params;
    FilmLightSpec next = spec;
    ClampParams(next.params);
    const FilmLightParams& p = next.params;
    const bool sameTargets = o.intensity == p.intensity && o.rgb[0] == p.rgb[0] && o.rgb[1] == p.rgb[1] &&
                             o.rgb[2] == p.rgb[2] && o.size == p.size;
    r->spec = next;
    if (fade > 0.0f)
    {
        for (int i = 0; i < kFilmRampValues; ++i)
            r->rampFrom[i] = from[i];
        r->rampStart = now;
        r->rampSeconds = std::min(fade, kFilmMaxFadeSeconds);
    }
    else if (!sameTargets)
        r->rampSeconds = 0.0f;
    return true;
}

bool FilmLightSet::Remove(std::uint32_t id)
{
    const size_t before = _records.size();
    _records.erase(
        std::remove_if(_records.begin(), _records.end(), [id](const FilmLightRecord& r) { return r.id == id; }),
        _records.end());
    return _records.size() != before;
}

int FilmLightSet::Clear()
{
    const int n = static_cast<int>(_records.size());
    _records.clear();
    return n;
}

const FilmLightRecord* FilmLightSet::Find(std::uint32_t id) const
{
    for (const FilmLightRecord& r : _records)
        if (r.id == id)
            return &r;
    return nullptr;
}

FilmLightRecord* FilmLightSet::FindMutable(std::uint32_t id)
{
    for (FilmLightRecord& r : _records)
        if (r.id == id)
            return &r;
    return nullptr;
}

FilmLightSet& GFilmLights()
{
    static FilmLightSet set;
    return set;
}

void SetFilmResolver(FilmResolveFn fn)
{
    gResolver = fn;
}

void ResolveFilmLights()
{
    FilmLightSet& set = GFilmLights();
    if (set.Empty() || !gResolver)
        return;
    gResolver(set);
}

void SetFilmClock(FilmClockFn fn)
{
    gClock = fn;
}

double FilmClock()
{
    return gClock ? gClock() : 0.0;
}

CombatLightSample FilmSample(const FilmLightRecord& r, double now)
{
    CombatLightSample s;
    float intensity = 0.0f, rgb[3], size = 0.25f;
    FilmCurrentValues(r, now, intensity, rgb, size);
    s.core = size;
    s.range = std::max(r.spec.params.range, size);
    for (int i = 0; i < 3; ++i)
        s.rgb[i] = rgb[i];
    if (r.resolved && r.spec.params.on)
        s.intensity = intensity * (1.0f + size * size) / (size * size);
    return s;
}

bool FilmFrameLight(const FilmLightRecord& r, double now, const double cam[3], FrameLight& out)
{
    const CombatLightSample s = FilmSample(r, now);
    if (s.intensity <= 1e-5f)
        return false;
    FrameLight f;
    f.kind = FrameLightKind::Combat;
    f.hdr = true;
    for (int i = 0; i < 3; ++i)
    {
        f.pos[i] = static_cast<float>(r.pos[i] - cam[i]);
        f.diffuse[i] = s.rgb[i] * s.intensity;
    }
    if (Luma(f.diffuse) <= 1e-6f)
        return false;
    f.start = s.core;
    f.range = s.range;
    f.spread = 0.0f;
    const FilmLightParams& p = r.spec.params;
    if (p.spot)
    {
        const float outerDeg = Clamp(p.coneDeg, kFilmMinConeDeg, kFilmMaxConeDeg);
        const float innerDeg = outerDeg * (1.0f - Clamp(p.softness, 0.0f, 1.0f));
        f.cone = true;
        f.coneOuterCos = std::cos(outerDeg * kDegToRad);
        // A hard edge still blends over a hair, so the shader's smoothstep has two distinct edges.
        f.coneInnerCos = std::min(std::max(std::cos(innerDeg * kDegToRad), f.coneOuterCos + 1e-3f), 1.0f);
        if (f.coneInnerCos <= f.coneOuterCos)
            f.coneOuterCos = f.coneInnerCos - 1e-3f;
        float d[3] = {r.dir[0], r.dir[1], r.dir[2]};
        const float l = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        if (!(l > 1e-6f))
            return false;
        for (int i = 0; i < 3; ++i)
            f.dir[i] = d[i] / l;
    }
    out = f;
    return true;
}

std::vector<int> KeepFrameCombatLights(const bool* film, const CombatLightKind* kinds, int n, int cap)
{
    n = std::max(n, 0);
    cap = std::max(cap, 0);
    std::vector<int> keep;
    std::vector<int> rest;
    std::vector<CombatLightKind> restKinds;
    for (int i = 0; i < n; ++i)
    {
        if (film && film[i])
        {
            if (static_cast<int>(keep.size()) < cap)
                keep.push_back(i);
        }
        else
        {
            rest.push_back(i);
            restKinds.push_back(kinds[i]);
        }
    }
    const int left = cap - static_cast<int>(keep.size());
    if (static_cast<int>(rest.size()) <= left)
    {
        keep.insert(keep.end(), rest.begin(), rest.end());
        return keep;
    }
    const std::vector<int> kept = KeepCombatLights(restKinds.data(), static_cast<int>(restKinds.size()), left);
    for (int k : kept)
        keep.push_back(rest[static_cast<size_t>(k)]);
    return keep;
}

float FilmShadowScore(float score)
{
    return 1.0e18f * (1.0f + std::max(score, 0.0f) / (1.0f + std::max(score, 0.0f)));
}

int ReserveFilmShadowChannels(ShadowSelection& sel, const ShadowCandidate* candidates, int n, int slots)
{
    slots = std::min(std::max(slots, 1), kMaxShadowedCombatLights);
    auto held = [&](std::uint32_t id)
    {
        for (int c = 0; c < slots; ++c)
            if (sel.ids[c] == id)
                return true;
        return false;
    };
    auto scoreOf = [&](std::uint32_t id) -> float
    {
        for (int i = 0; i < n; ++i)
            if (candidates[i].id == id)
                return candidates[i].score;
        return -1.0f;
    };
    int freed = 0;
    int waiting = 0;
    for (int i = 0; i < n; ++i)
    {
        const ShadowCandidate& c = candidates[i];
        if ((c.id & kFilmShadowIdBit) == 0 || c.score <= 0.0f || held(c.id))
            continue;
        ++waiting;
        // channels already free (or holding a light that is gone) for the waiting casters
        int open = 0;
        for (int ch = 0; ch < slots; ++ch)
            if (sel.ids[ch] == 0 || scoreOf(sel.ids[ch]) <= 0.0f)
                ++open;
        if (open >= waiting)
            continue;
        int weakest = -1;
        for (int ch = 0; ch < slots; ++ch)
        {
            const std::uint32_t id = sel.ids[ch];
            // (a free channel, or one whose light is gone, is already counted as open)
            if (id == 0 || (id & kFilmShadowIdBit) != 0 || scoreOf(id) <= 0.0f)
                continue;
            if (weakest < 0 || scoreOf(id) < scoreOf(sel.ids[weakest]))
                weakest = ch;
        }
        if (weakest < 0)
            break; // every channel holds a film caster
        sel.ids[weakest] = 0;
        ++freed;
    }
    if (freed > 0)
    {
        sel.challenger = 0;
        sel.challengeTime = 0.0f;
    }
    return freed;
}

void PublishFilmMeter(const FilmMeter& m)
{
    gMeter = m;
}

FilmMeter ReadFilmMeter()
{
    return gMeter;
}

} // namespace Poseidon::lighting
