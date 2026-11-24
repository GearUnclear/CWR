// Glow bands: named selections of a unit's model that light on their own, one
// strength and colour per band, ramped by the engine (kjGlowSel, kjGlowWave).
// Built for Garagon's dorsal fins (kj_glow1 at the tail .. kj_glow7 at the
// neck), which light in a wave from tail to head before his breath.
//
// Drawing: Object::DoLight hands a unit's vertex ranges to DoBandLight. Each
// range is cut into runs of vertices of one band (or of none). A run of no
// band is lit by the engine's own code, unchanged. A band run is lit as an
// ordinary face (also when the face is flagged no-light, and also when the
// unit has the whole-body glow trait), with the band colour added as emission;
// then a part of the colour, and white above strength 1, is added on top of
// the texture through the vertex specular colour, and the band's fog
// visibility is lifted with its strength. This is the software T&L path, the
// one a skinned Man takes in every pass (near, far, both).
//
// That is look 2, the default. Look 3 (trait glowLook 1, kjVersion 4) keeps
// the facets and stays below white; see LightBandRun3 and GlowLook3At.

#include <Poseidon/Game/Kaiju/KaijuService.hpp>
#include <Poseidon/Game/Kaiju/KaijuMath.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Graphics/Core/Engine.hpp>
#include <Poseidon/Graphics/Core/TLVertex.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/Lights.hpp>
#include <Poseidon/Graphics/Rendering/Shape/Shape.hpp>
#include <Poseidon/World/Scene/Object.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/Foundation/platform.hpp>
#include <algorithm>
#include <cstring>

namespace Poseidon::Kaiju
{

namespace
{
constexpr const char* kAutoPrefix = "kj_glow";

float Now()
{
    return Glob.time.toFloat();
}

bool HasAutoPrefix(const char* name)
{
    return name && strnicmp(name, kAutoPrefix, strlen(kAutoPrefix)) == 0;
}

GlowBand* AddBand(Unit& u, const char* name)
{
    if ((int)u.bands.size() >= kMaxGlowBands)
    {
        return nullptr;
    }
    GlowBand b;
    b.name = name;
    u.bands.push_back(b);
    u.bandVersion++;
    return &u.bands.back();
}

GlowBand* FindBandIn(Unit& u, const char* name)
{
    for (GlowBand& b : u.bands)
    {
        if (stricmp(b.name, name) == 0)
        {
            return &b;
        }
    }
    return nullptr;
}

// The band map of one LOD shape, built (or rebuilt after a band was added)
// on first use. Selections named kj_glow... are made bands at strength 0, so
// they are drawn as ordinary faces from the start, whatever the face flags.
const BandMap* MapFor(Unit& u, const Shape& src)
{
    const int nVertex = src.NVertex();
    BandMap* map = nullptr;
    for (BandMap& m : u.bandMaps)
    {
        if (m.shape == &src)
        {
            map = &m;
            break;
        }
    }
    if (map && map->nVertex == nVertex && map->version == u.bandVersion)
    {
        return map;
    }
    if (!map)
    {
        // a unit has a handful of LODs; a stale shape pointer is only rebuilt
        if (u.bandMaps.size() >= 32)
        {
            u.bandMaps.erase(u.bandMaps.begin());
        }
        u.bandMaps.emplace_back();
        map = &u.bandMaps.back();
    }
    for (int i = 0; i < src.NNamedSel(); i++)
    {
        const char* name = src.NamedSel(i).Name();
        if (HasAutoPrefix(name) && !FindBandIn(u, name))
        {
            AddBand(u, name);
        }
    }
    map->shape = &src;
    map->nVertex = nVertex;
    map->version = u.bandVersion;
    map->band.assign(nVertex, 0);
    map->weight.assign(nVertex, 0);
    map->counts.assign(u.bands.size(), 0);
    map->lo = nVertex;
    map->hi = 0;
    for (int b = 0; b < (int)u.bands.size(); b++)
    {
        const int sel = src.FindNamedSel(u.bands[b].name);
        if (sel < 0)
        {
            continue;
        }
        const NamedSelection& ns = src.NamedSel(sel);
        for (int k = 0; k < ns.Size(); k++)
        {
            const int v = ns[k];
            const int w = ns.Weight(k);
            if (v < 0 || v >= nVertex || w <= 0 || map->band[v])
            {
                continue; // a vertex in two bands keeps the first
            }
            map->band[v] = (uint8_t)(b + 1);
            map->weight[v] = (uint8_t)w;
            map->counts[b]++;
            map->lo = std::min(map->lo, v);
            map->hi = std::max(map->hi, v + 1);
        }
    }
    return map;
}

struct BandDraw
{
    GlowBandLook look;
    Color color;
    float strength = 0;
    float night = 0;
    bool look3 = false; // trait glowLook 1
    float shade = kGlow3Shade;
};

// Look 3 (glowLook 1): the band keeps a facet term from the main light, its
// colour saturates toward icy blue with the strength, and what is added on top
// of the texture is capped so the brightest facet stays under white.
void LightBandRun3(TLVertexTable& dst, const Shape& src, const Matrix4& worldToModel, int spec, int from, int to,
                   const BandDraw& bd, float weight)
{
    LightSun* sun = GScene ? GScene->MainLight() : nullptr;
    if (!sun)
    {
        return;
    }
    Vector3 sunDir = worldToModel.Rotate(sun->Direction());
    sunDir.Normalize();
    const Color litTop = sun->AmbientPrecalc() + sun->DiffusePrecalc();
    const float litMax = std::max(litTop.R(), std::max(litTop.G(), litTop.B()));
    const float c[3] = {bd.color.R(), bd.color.G(), bd.color.B()};
    const GlowLook3 l = GlowLook3At(bd.strength, c, litMax, bd.shade, bd.night);
    const bool liftFog = (spec & IsAlphaFog) == 0;
    const float lift = l.fogLift * weight;
    TLVertex* v = dst.VertexData();
    for (int i = from; i < to; i++)
    {
        const PackedColor pc = v[i].color;
        const float lit[3] = {pc.R8() / 255.0f, pc.G8() / 255.0f, pc.B8() / 255.0f};
        const float facet = GlowFacet(src.Norm(i) * sunDir);
        float col[3], add[3];
        GlowLook3Vertex(l, lit, facet, weight, col, add);
        v[i].color = PackedColor(toInt(255.0f * Clamp01(col[0])), toInt(255.0f * Clamp01(col[1])),
                                 toInt(255.0f * Clamp01(col[2])), pc.A8());
        const PackedColor ps = v[i].specular;
        int a = ps.A8();
        if (liftFog)
        {
            a = toInt(255.0f * GlowLiftVisibility(a / 255.0f, lift));
        }
        v[i].specular = PackedColor(std::min(255, ps.R8() + toInt(255.0f * add[0])),
                                    std::min(255, ps.G8() + toInt(255.0f * add[1])),
                                    std::min(255, ps.B8() + toInt(255.0f * add[2])), std::min(255, std::max(0, a)));
    }
}

void LightBandRun(const Object& obj, TLVertexTable& dst, const Shape& src, const Matrix4& worldToModel,
                  const LightList& lights, int spec, int material, int from, int to, const BandDraw& bd, float weight)
{
    TLMaterial mat;
    if (IsShiningMaterial(material))
    {
        // a no-light face is lit as an ordinary one: the band is stone until it glows
        const Color accom = GEngine->GetAccomodateEye();
        Color col = obj.GetConstantColor();
        CreateMaterial(mat, col * accom, 0);
    }
    else
    {
        obj.GetMaterial(mat, material);
    }
    mat.specFlags = spec;
#if USE_QUADS
    if (dst.UsingQuads())
    {
        dst.DoMaterialLightingQ(mat, worldToModel, lights, src, from, to);
    }
    else
#endif
    {
        dst.DoMaterialLightingP(mat, worldToModel, lights, src, from, to);
    }

    if (bd.look.emit <= 0 && bd.look.heat <= 0)
    {
        return;
    }
    if (bd.look3)
    {
        LightBandRun3(dst, src, worldToModel, spec, from, to, bd, weight);
        return;
    }
    GlowBandLook l = bd.look;
    l.sheen *= weight;
    l.heat *= weight;
    const int addR = toInt(255.0f * GlowBandTop(bd.color.R(), l));
    const int addG = toInt(255.0f * GlowBandTop(bd.color.G(), l));
    const int addB = toInt(255.0f * GlowBandTop(bd.color.B(), l));
    const bool liftFog = (spec & IsAlphaFog) == 0;
    const float lift = l.fogLift * weight;
    // the lit colour is drawn toward the band colour: self-lit, unshaded, and tinted by the band
    // (an added colour would wash a pale fin out to white and lose the hue)
    const int e = toInt(256.0f * Clamp01(bd.look.emit * weight));
    const int cr = toInt(255.0f * bd.color.R()), cg = toInt(255.0f * bd.color.G()), cb = toInt(255.0f * bd.color.B());
    TLVertex* v = dst.VertexData();
    for (int i = from; i < to; i++)
    {
        const PackedColor c = v[i].color;
        const int r = c.R8() + (((cr - c.R8()) * e) >> 8);
        const int g = c.G8() + (((cg - c.G8()) * e) >> 8);
        const int b = c.B8() + (((cb - c.B8()) * e) >> 8);
        v[i].color = PackedColor(std::min(255, std::max(0, r)), std::min(255, std::max(0, g)),
                                 std::min(255, std::max(0, b)), c.A8());
        PackedColor s = v[i].specular;
        int a = s.A8();
        if (liftFog)
        {
            a = toInt(255.0f * GlowLiftVisibility(a / 255.0f, lift));
        }
        v[i].specular = PackedColor(std::min(255, s.R8() + addR), std::min(255, s.G8() + addG),
                                    std::min(255, s.B8() + addB), std::min(255, std::max(0, a)));
    }
}
} // namespace

GlowBand* FindBand(Object* obj, const char* name, bool create)
{
    if (!obj || !name || !*name)
    {
        return nullptr;
    }
    if (!create)
    {
        Unit* u = FindUnit(obj);
        return u ? FindBandIn(*u, name) : nullptr;
    }
    Unit& u = EnsureUnit(obj);
    if (GlowBand* b = FindBandIn(u, name))
    {
        return b;
    }
    return AddBand(u, name);
}

bool SetBand(Object* obj, const char* name, float target, float seconds, const float rgb[3], float delay)
{
    if (!obj || !obj->GetShape())
    {
        return false;
    }
    GlowBand* b = FindBand(obj, name, true);
    if (!b)
    {
        return false;
    }
    GlowKey k;
    k.start = Now() + std::max(delay, 0.0f);
    k.dur = std::max(seconds, 0.0f);
    k.target = target;
    for (int i = 0; i < 3; i++)
    {
        k.rgb[i] = rgb[i];
    }
    if (delay > 0)
    {
        b->ramp.Queue(k);
    }
    else
    {
        b->ramp.SetNow(k);
    }
    return true;
}

void BandNow(GlowBand& band, float& strength, float rgb[3])
{
    const float now = Now();
    band.ramp.Advance(now);
    strength = band.ramp.ValueAt(now);
    band.ramp.ColorAt(now, rgb);
}

bool DoBandLight(const Object& obj, TLVertexTable& dst, const Shape& src, const Matrix4& worldToModel,
                 const LightList& lights, int spec, int material, int from, int to, StockLightFn stock)
{
    Unit* u = FindUnit(&obj);
    if (!u)
    {
        return false;
    }
    const BandMap* map = MapFor(*u, src);
    if (!map)
    {
        return false;
    }
    for (int b = 0; b < (int)u->bands.size(); b++)
    {
        u->bands[b].lastVerts = b < (int)map->counts.size() ? map->counts[b] : 0;
    }
    if (map->lo >= map->hi || to <= map->lo || from >= map->hi)
    {
        return false;
    }

    // every band's look this frame
    const float night = GScene && GScene->MainLight() ? GScene->MainLight()->NightEffect() : 0.0f;
    BandDraw draw[kMaxGlowBands];
    const int nBands = std::min((int)u->bands.size(), kMaxGlowBands);
    for (int b = 0; b < nBands; b++)
    {
        float s = 0, rgb[3];
        BandNow(u->bands[b], s, rgb);
        draw[b].look = GlowBandLookAt(s, night);
        draw[b].color = Color(rgb[0], rgb[1], rgb[2], 1);
        draw[b].strength = s;
        draw[b].night = night;
        draw[b].look3 = u->traits.glowLook == 1;
        draw[b].shade = u->traits.glowShade;
    }

    int i = from;
    while (i < to)
    {
        const int band = (i < map->hi && i >= map->lo) ? map->band[i] : 0;
        const int w = band ? map->weight[i] : 0;
        int j = i + 1;
        while (j < to && ((j < map->hi && j >= map->lo) ? map->band[j] : 0) == band && (!band || map->weight[j] == w))
        {
            j++;
        }
        if (band && band <= nBands)
        {
            LightBandRun(obj, dst, src, worldToModel, lights, spec, material, i, j, draw[band - 1], w / 255.0f);
        }
        else
        {
            stock(obj, dst, src, worldToModel, lights, spec, material, i, j);
        }
        i = j;
    }
    return true;
}

} // namespace Poseidon::Kaiju
