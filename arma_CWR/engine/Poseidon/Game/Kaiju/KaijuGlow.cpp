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
// the facets and stays below white; see LightBandRun3 and GlowLook3At. Look 5
// (glowLook 2, kjVersion 5) is a saturated emissive colour, hot above 1, that
// the texture only shades (LightBandRun5, GlowLook5At). The rim light (trait
// rimLight, kjVersion 5) is laid on every vertex of the unit after it is lit
// (ApplyRim), so a unit with a rim and no band is lit here too.

#include <Poseidon/Game/Kaiju/KaijuService.hpp>
#include <Poseidon/Game/Kaiju/KaijuMath.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Graphics/Core/Engine.hpp>
#include <Poseidon/Graphics/Core/TLVertex.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/Lights.hpp>
#include <Poseidon/Graphics/Rendering/Shape/Shape.hpp>
#include <Poseidon/Graphics/Rendering/Primitives/Poly.hpp>
#include <Poseidon/Graphics/Textures/TextureBank.hpp>
#include <Poseidon/World/Scene/Camera/Camera.hpp>
#include <Poseidon/World/Scene/Object.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/Foundation/platform.hpp>
#include <Poseidon/Foundation/Framework/Log.hpp> // [garagon round 3, GLOW]
#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map> // [garagon round 3, GLOW]
#include <vector>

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

// [garagon round 3, GLOW] look 6: the core weight of every band vertex (KaijuMath.hpp GlowCoreOfComponent),
// per connected piece of one band (a fin). Pieces are held together by the band's faces and by split copies
// of one point (texture or normal seams, the same position to a millimetre). Done once per shape.
int CoreRoot(std::vector<int>& parent, int x)
{
    while (parent[x] != x)
    {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

void ComputeCore(BandMap& map, const Shape& src, int nVertex)
{
    map.core.assign(nVertex, 1.0f);
    if (map.lo >= map.hi)
    {
        return;
    }
    std::vector<int> parent(nVertex);
    for (int i = 0; i < nVertex; i++)
    {
        parent[i] = i;
    }
    auto unite = [&parent](int a, int b) {
        a = CoreRoot(parent, a);
        b = CoreRoot(parent, b);
        if (a != b)
        {
            parent[b] = a;
        }
    };
    for (Offset f = src.BeginFaces(), e = src.EndFaces(); f < e; src.NextFace(f))
    {
        const Poly& face = src.Face(f);
        const int n = face.N();
        const int v0 = n > 0 ? face.GetVertex(0) : -1;
        if (v0 < 0 || v0 >= nVertex || !map.band[v0])
        {
            continue;
        }
        for (int k = 1; k < n; k++)
        {
            const int v = face.GetVertex(k);
            if (v >= 0 && v < nVertex && map.band[v] == map.band[v0])
            {
                unite(v0, v);
            }
        }
    }
    std::unordered_map<long long, int> at;
    for (int v = map.lo; v < map.hi; v++)
    {
        if (!map.band[v])
        {
            continue;
        }
        const Vector3 p = src.Pos(v);
        const long long kx = std::llround(p.X() * 1000.0f) + (1 << 20);
        const long long ky = std::llround(p.Y() * 1000.0f) + (1 << 20);
        const long long kz = std::llround(p.Z() * 1000.0f) + (1 << 20);
        const long long key = (kx & 0x1fffff) | ((ky & 0x1fffff) << 21) | ((kz & 0x1fffff) << 42);
        auto it = at.find(key);
        if (it == at.end())
        {
            at.emplace(key, v);
        }
        else if (map.band[it->second] == map.band[v])
        {
            unite(it->second, v);
        }
    }
    std::unordered_map<int, std::vector<int>> pieces;
    for (int v = map.lo; v < map.hi; v++)
    {
        if (map.band[v])
        {
            pieces[CoreRoot(parent, v)].push_back(v);
        }
    }
    std::vector<float> pos, out;
    for (const auto& kv : pieces)
    {
        const std::vector<int>& vs = kv.second;
        pos.resize(3 * vs.size());
        out.resize(vs.size());
        for (size_t k = 0; k < vs.size(); k++)
        {
            const Vector3 p = src.Pos(vs[k]);
            pos[3 * k + 0] = p.X();
            pos[3 * k + 1] = p.Y();
            pos[3 * k + 2] = p.Z();
        }
        GlowCoreOfComponent(pos.data(), (int)vs.size(), out.data());
        for (size_t k = 0; k < vs.size(); k++)
        {
            map.core[vs[k]] = out[k];
        }
    }
    // one line per shape: pieces and the spread of the core weights, per band
    for (int b = 1; b <= (int)map.counts.size(); b++)
    {
        std::vector<float> cs;
        int np = 0;
        for (const auto& kv : pieces)
        {
            np += (!kv.second.empty() && map.band[kv.second[0]] == b) ? 1 : 0;
        }
        for (int v = map.lo; v < map.hi; v++)
        {
            if (map.band[v] == b)
            {
                cs.push_back(map.core[v]);
            }
        }
        if (cs.empty())
        {
            continue;
        }
        std::sort(cs.begin(), cs.end());
        const size_t n = cs.size();
        LOG_INFO(World, "kaiju glow core: shape {} verts {} band {}: {} verts in {} pieces, core p10 {:.2f} p50 {:.2f} p90 {:.2f}",
                 (const void*)&src, nVertex, b, n, np, cs[n / 10], cs[n / 2], cs[(9 * n) / 10]);
    }
}

// [garagon round 3, GLOW] the fin light: for every vertex in no band, its nearest band vertex within 30 m
// (brute force over the band vertices, once per shape, the first time the fin light is on).
void BuildNear(BandMap& map, const Shape& src, int nVertex)
{
    map.nearBuilt = true;
    map.nearBand.assign(nVertex, 0);
    map.nearDist.assign(nVertex, 1e9f);
    map.nearVert.assign(nVertex, -1);
    if (map.lo >= map.hi)
    {
        return;
    }
    constexpr float kMaxReach = 30.0f;
    std::vector<int> bv;
    std::vector<float> bp;
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
    for (int v = map.lo; v < map.hi; v++)
    {
        if (!map.band[v])
        {
            continue;
        }
        const Vector3 p = src.Pos(v);
        const float c[3] = {p.X(), p.Y(), p.Z()};
        for (int i = 0; i < 3; i++)
        {
            bp.push_back(c[i]);
            lo[i] = std::min(lo[i], c[i] - kMaxReach);
            hi[i] = std::max(hi[i], c[i] + kMaxReach);
        }
        bv.push_back(v);
    }
    for (int v = 0; v < nVertex; v++)
    {
        if (map.band[v])
        {
            continue;
        }
        const Vector3 p = src.Pos(v);
        const float x = p.X(), y = p.Y(), z = p.Z();
        if (x < lo[0] || x > hi[0] || y < lo[1] || y > hi[1] || z < lo[2] || z > hi[2])
        {
            continue;
        }
        float best = kMaxReach * kMaxReach;
        int bi = -1;
        for (size_t k = 0; k < bv.size(); k++)
        {
            const float dx = bp[3 * k] - x, dy = bp[3 * k + 1] - y, dz = bp[3 * k + 2] - z;
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < best)
            {
                best = d2;
                bi = (int)k;
            }
        }
        if (bi >= 0)
        {
            map.nearBand[v] = map.band[bv[bi]];
            map.nearDist[v] = std::sqrt(best);
            map.nearVert[v] = bv[bi];
        }
    }
}
// [garagon round 3, GLOW] end

// The band map of one LOD shape, built (or rebuilt after a band was added)
// on first use. Selections named kj_glow... are made bands at strength 0, so
// they are drawn as ordinary faces from the start, whatever the face flags.
BandMap* MapFor(Unit& u, const Shape& src)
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
    // [garagon round 3, GLOW] look 6 core weights; the fin light's nearest bands are rebuilt on demand
    ComputeCore(*map, src, nVertex);
    map->nearBuilt = false;
    // look 5: the average colour of each band's textures, so the glow can divide the texel by it
    const int nb = (int)u.bands.size();
    std::vector<float> sum(3 * nb, 0.0f);
    std::vector<int> n(nb, 0);
    for (Offset f = src.BeginFaces(), e = src.EndFaces(); f < e; src.NextFace(f))
    {
        const Poly& face = src.Face(f);
        if (face.N() < 1)
        {
            continue;
        }
        const int v = face.GetVertex(0);
        const int b = (v >= 0 && v < nVertex) ? map->band[v] : 0;
        Texture* tex = face.GetTexture();
        if (!b || !tex)
        {
            continue;
        }
        const Color c = tex->GetColor();
        sum[3 * (b - 1) + 0] += c.R();
        sum[3 * (b - 1) + 1] += c.G();
        sum[3 * (b - 1) + 2] += c.B();
        n[b - 1]++;
    }
    map->texAvg.assign(3 * nb, kGlow5TexAvgFallback);
    for (int b = 0; b < nb; b++)
    {
        if (n[b] <= 0)
        {
            continue;
        }
        const float r = sum[3 * b] / n[b], g = sum[3 * b + 1] / n[b], bl = sum[3 * b + 2] / n[b];
        if (std::max(r, std::max(g, bl)) < 0.05f)
        {
            continue; // a texture that tells no colour (not loaded): keep the fallback
        }
        map->texAvg[3 * b + 0] = r;
        map->texAvg[3 * b + 1] = g;
        map->texAvg[3 * b + 2] = bl;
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
    bool look5 = false; // trait glowLook 2
    GlowLook5 l5;
    float texShare = kGlow5Tex;
    float facetShare = kGlow5Facet;
    float texAvg[3] = {kGlow5TexAvgFallback, kGlow5TexAvgFallback, kGlow5TexAvgFallback};
    bool look6 = false; // [garagon round 3, GLOW] trait glowLook 3
    GlowLook6 l6;
    const float* core = nullptr; // the shape's core weights (BandMap::core), indexed by vertex
};

// [garagon round 3, GLOW] Look 6 (glowLook 3): glowing rock (KaijuMath.hpp GlowLook6Vertex), per vertex by
// its core weight.
void LightBandRun6(TLVertexTable& dst, const Shape& src, const Matrix4& worldToModel, int spec, int from, int to,
                   const BandDraw& bd, float weight)
{
    const Vector3 cam =
        GScene && GScene->GetCamera() ? worldToModel.FastTransform(GScene->GetCamera()->Position()) : Vector3(0, 0, 0);
    const bool liftFog = (spec & IsAlphaFog) == 0;
    TLVertex* v = dst.VertexData();
    for (int i = from; i < to; i++)
    {
        const PackedColor pc = v[i].color;
        const PackedColor ps = v[i].specular;
        const float lit[3] = {pc.R8() / 255.0f, pc.G8() / 255.0f, pc.B8() / 255.0f};
        const float litSpec[3] = {ps.R8() / 255.0f, ps.G8() / 255.0f, ps.B8() / 255.0f};
        Vector3 toCam = cam - src.Pos(i);
        const float d2 = toCam.SquareSize();
        const float cosView = d2 > 1e-6f ? (src.Norm(i) * toCam) * InvSqrt(d2) : 1.0f;
        const float facet = Glow5Facet(cosView, bd.facetShare);
        const float core = bd.core ? bd.core[i] : 1.0f;
        float col[3], add[3];
        GlowLook6Vertex(bd.l6, lit, litSpec, bd.texAvg, bd.texShare, facet, core, weight, col, add);
        v[i].color = PackedColor(toInt(255.0f * col[0]), toInt(255.0f * col[1]), toInt(255.0f * col[2]), pc.A8());
        int a = ps.A8();
        if (liftFog)
        {
            a = toInt(255.0f * GlowLiftVisibility(a / 255.0f, bd.l6.fogLift * weight * Glow6Coverage(bd.l6, core)));
        }
        v[i].specular = PackedColor(toInt(255.0f * add[0]), toInt(255.0f * add[1]), toInt(255.0f * add[2]),
                                    std::min(255, std::max(0, a)));
    }
}

// [garagon round 3, GLOW] The fin light (traits finLight, finReach): every vertex in no band takes the colour
// of its nearest band (BuildNear) by that band's level this frame, the distance and its facing
// (KaijuMath.hpp FinLightTerm); kFinTop of it on top of the texture, the rest lighting the texture.
template <class Dst> // TLVertexTable, or the hardware path's scratch ([glow-gpu])
void ApplyFinLight(const Unit& u, const BandMap& map, const BandDraw* draw, int nBands, Dst& dst, const Shape& src,
                   int from, int to)
{
    float level[kMaxGlowBands];
    float col[kMaxGlowBands][3];
    bool any = false;
    for (int b = 0; b < nBands; b++)
    {
        const float s = std::min(std::max(draw[b].strength, 0.0f), 2.0f);
        const float e = std::min(s, 1.0f), h = Clamp01(s - 1.0f);
        level[b] = e * (1.0f + 0.3f * h);
        for (int c = 0; c < 3; c++)
        {
            if (draw[b].look5 || draw[b].look6)
            {
                col[b][c] = u.traits.glowGain * (Clamp01(u.traits.glowCol[c]) * (1.0f - h) + Clamp01(u.traits.glowHot[c]) * h);
            }
            else
            {
                const float k[3] = {draw[b].color.R(), draw[b].color.G(), draw[b].color.B()};
                col[b][c] = Clamp01(k[c]);
            }
        }
        any = any || level[b] > 0.01f;
    }
    if (!any || (int)map.nearBand.size() < to)
    {
        return;
    }
    const float strength = u.traits.finLight, reach = u.traits.finReach;
    TLVertex* v = dst.VertexData();
    for (int i = from; i < to; i++)
    {
        const int nb = map.nearBand[i];
        if (!nb || nb > nBands || level[nb - 1] <= 0.01f || map.nearDist[i] >= reach)
        {
            continue;
        }
        const int b = nb - 1;
        Vector3 toFin = src.Pos(map.nearVert[i]) - src.Pos(i);
        const float d2 = toFin.SquareSize();
        // the engine's normals face away from the light that lights them (normal * light travel > 0)
        const float facing = d2 > 1e-6f ? -(src.Norm(i) * toFin) * InvSqrt(d2) : 1.0f;
        const float t = FinLightTerm(strength * level[b], reach, map.nearDist[i], facing);
        if (t <= 1e-3f)
        {
            continue;
        }
        const PackedColor pc = v[i].color;
        const PackedColor ps = v[i].specular;
        const float lo = 1.0f - kFinTop;
        v[i].color = PackedColor(std::min(255, pc.R8() + toInt(255.0f * lo * t * col[b][0])),
                                 std::min(255, pc.G8() + toInt(255.0f * lo * t * col[b][1])),
                                 std::min(255, pc.B8() + toInt(255.0f * lo * t * col[b][2])), pc.A8());
        v[i].specular = PackedColor(std::min(255, ps.R8() + toInt(255.0f * kFinTop * t * col[b][0])),
                                    std::min(255, ps.G8() + toInt(255.0f * kFinTop * t * col[b][1])),
                                    std::min(255, ps.B8() + toInt(255.0f * kFinTop * t * col[b][2])), ps.A8());
    }
}
// [garagon round 3, GLOW] end

// Look 5 (glowLook 2): a saturated emissive colour, hot above 1, shaded only
// by the texture's relative light and dark and by the angle to the camera.
void LightBandRun5(TLVertexTable& dst, const Shape& src, const Matrix4& worldToModel, int spec, int from, int to,
                   const BandDraw& bd, float weight)
{
    const Vector3 cam =
        GScene && GScene->GetCamera() ? worldToModel.FastTransform(GScene->GetCamera()->Position()) : Vector3(0, 0, 0);
    const bool liftFog = (spec & IsAlphaFog) == 0;
    const float lift = bd.l5.fogLift * weight;
    TLVertex* v = dst.VertexData();
    for (int i = from; i < to; i++)
    {
        const PackedColor pc = v[i].color;
        const PackedColor ps = v[i].specular;
        const float lit[3] = {pc.R8() / 255.0f, pc.G8() / 255.0f, pc.B8() / 255.0f};
        const float litSpec[3] = {ps.R8() / 255.0f, ps.G8() / 255.0f, ps.B8() / 255.0f};
        Vector3 toCam = cam - src.Pos(i);
        const float d2 = toCam.SquareSize();
        const float cosView = d2 > 1e-6f ? (src.Norm(i) * toCam) * InvSqrt(d2) : 1.0f;
        const float facet = Glow5Facet(cosView, bd.facetShare);
        float col[3], add[3];
        GlowLook5Vertex(bd.l5, lit, litSpec, bd.texAvg, bd.texShare, facet, weight, col, add);
        v[i].color = PackedColor(toInt(255.0f * col[0]), toInt(255.0f * col[1]), toInt(255.0f * col[2]), pc.A8());
        int a = ps.A8();
        if (liftFog)
        {
            a = toInt(255.0f * GlowLiftVisibility(a / 255.0f, lift));
        }
        v[i].specular = PackedColor(toInt(255.0f * add[0]), toInt(255.0f * add[1]), toInt(255.0f * add[2]),
                                    std::min(255, std::max(0, a)));
    }
}

// The rim light (traits rimLight, rimWidth): the sun behind the unit puts a warm line on the edges it
// sees side-on. Added to the lit colour (it lights the texture) and a share on top of the texture.
// Band vertices whose band is lit are skipped (they carry their own light).
template <class Dst> // TLVertexTable, or the hardware path's scratch ([glow-gpu])
void ApplyRim(const Unit& u, const BandMap* map, const BandDraw* draw, int nBands, Dst& dst, const Shape& src,
              const Matrix4& worldToModel, int from, int to)
{
    LightSun* sun = GScene ? GScene->MainLight() : nullptr;
    if (!sun || !GScene->GetCamera())
    {
        return;
    }
    Vector3 lightDir = worldToModel.Rotate(sun->Direction());
    lightDir.Normalize();
    const Vector3 cam = worldToModel.FastTransform(GScene->GetCamera()->Position());
    // the sun's own colour, its strongest channel brought to 1, dimmed with the sun's strength
    const Color sd = sun->DiffusePrecalc();
    const float top = std::max(sd.R(), std::max(sd.G(), sd.B()));
    if (top <= 1e-3f)
    {
        return;
    }
    const float bright = Clamp01(top * 2.0f);
    const float rc[3] = {sd.R() / top * bright, sd.G() / top * bright, sd.B() / top * bright};
    const float strength = u.traits.rimLight, width = u.traits.rimWidth;
    TLVertex* v = dst.VertexData();
    for (int i = from; i < to; i++)
    {
        if (map && i >= map->lo && i < map->hi)
        {
            const int b = map->band[i];
            if (b && b <= nBands && draw[b - 1].strength > 0.02f)
            {
                continue;
            }
        }
        Vector3 toCam = cam - src.Pos(i);
        const float d2 = toCam.SquareSize();
        if (d2 < 1e-6f)
        {
            continue;
        }
        toCam = toCam * InvSqrt(d2);
        const Vector3 n = src.Norm(i);
        const float r = RimTerm(strength, width, n * lightDir, n * toCam, lightDir * toCam);
        if (r <= 1e-3f)
        {
            continue;
        }
        const PackedColor pc = v[i].color;
        const PackedColor ps = v[i].specular;
        v[i].color = PackedColor(std::min(255, pc.R8() + toInt(255.0f * r * rc[0])),
                                 std::min(255, pc.G8() + toInt(255.0f * r * rc[1])),
                                 std::min(255, pc.B8() + toInt(255.0f * r * rc[2])), pc.A8());
        v[i].specular = PackedColor(std::min(255, ps.R8() + toInt(255.0f * kRimTop * r * rc[0])),
                                    std::min(255, ps.G8() + toInt(255.0f * kRimTop * r * rc[1])),
                                    std::min(255, ps.B8() + toInt(255.0f * kRimTop * r * rc[2])), ps.A8());
    }
}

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

// Kaiju lights on the unit's own mesh (traits lightDay and lightAmb, kjVersion 5).
// - lightDay: the engine lights a face with its point lights only as far as the night has come (the main
//   light's NightEffect, 0 while the sun is over about 5 degrees), so by day a kjLight casts nothing. With
//   lightDay the kaiju lights (KaijuLight, the kjLight slots of any unit) are laid on this unit's vertices
//   again for the share the night left out: max(0, lightDay - night).
// - lightAmb (1 = stock): a kjLight carries a flat term (its ambient, 0.15 of its colour) that the engine
//   lays on every vertex it reaches whatever the facing. lightAmb scales that flat term on THIS unit: in the
//   lightDay share, and by night (what the engine's own pass laid on is taken off again for 1 - lightAmb).
// Terrain and other objects are not touched. Band vertices whose band is lit are left to the glow.
bool SkipBandVertex(const BandMap* map, const BandDraw* draw, int nBands, int i)
{
    if (map && i >= map->lo && i < map->hi)
    {
        const int b = map->band[i];
        return b && b <= nBands && draw[b - 1].strength > 0.02f;
    }
    return false;
}

// Adds (sign 1) or takes off (sign -1) the light of `own` with material `temp` on [from, to).
template <class Dst> // TLVertexTable, or the hardware path's scratch ([glow-gpu])
void LayLights(Light* const* own, int n, const TLMaterial& temp, float sign, const BandMap* map, const BandDraw* draw,
               int nBands, Dst& dst, const Shape& src, const Matrix4& worldToModel, int from, int to)
{
    for (int k = 0; k < n; k++)
    {
        own[k]->SetMaterial(temp);
        own[k]->Prepare(worldToModel);
    }
    TLVertex* v = dst.VertexData();
    for (int i = from; i < to; i++)
    {
        if (SkipBandVertex(map, draw, nBands, i))
        {
            continue;
        }
        Color c(HBlack);
        for (int k = 0; k < n; k++)
        {
            c += own[k]->Apply(src.Pos(i), src.Norm(i));
        }
        const PackedColor pc = v[i].color;
        v[i].color = PackedColor(std::min(255, std::max(0, pc.R8() + toInt(sign * 255.0f * c.R()))),
                                 std::min(255, std::max(0, pc.G8() + toInt(sign * 255.0f * c.G()))),
                                 std::min(255, std::max(0, pc.B8() + toInt(sign * 255.0f * c.B()))), pc.A8());
    }
}

template <class Dst> // TLVertexTable, or the hardware path's scratch ([glow-gpu])
void ApplyKaijuLights(const Object& obj, const Unit& u, const BandMap* map, const BandDraw* draw, int nBands,
                      Dst& dst, const Shape& src, const Matrix4& worldToModel, const LightList& lights,
                      int spec, int material, int from, int to)
{
    LightSun* sun = GScene ? GScene->MainLight() : nullptr;
    if (!sun)
    {
        return;
    }
    const float night = sun->NightEffect();
    const float amb = Clamp01(u.traits.lightAmb);
    TLMaterial mat;
    obj.GetMaterial(mat, IsShiningMaterial(material) ? 0 : material);
    Light* own[16];

    // by night: the engine's own pass laid the kaiju lights of `lights` on at `night`; take off the flat
    // share lightAmb leaves out
    const float cut = (night >= 0.01f && amb < 1.0f && (spec & DisableSun) == 0) ? night * (1.0f - amb) : 0.0f;
    if (cut > 0.001f)
    {
        int n = 0;
        for (int k = 0; k < lights.Size() && n < 16; k++)
        {
            Light* l = lights[k];
            if (l && dynamic_cast<KaijuLight*>(l))
            {
                own[n++] = l;
            }
        }
        if (n)
        {
            TLMaterial temp;
            temp.ambient = mat.ambient * cut;
            temp.diffuse = HBlack;
            temp.forcedDiffuse = mat.forcedDiffuse * cut;
            temp.emmisive = HBlack;
            temp.specFlags = spec;
            LayLights(own, n, temp, -1.0f, map, draw, nBands, dst, src, worldToModel, from, to);
        }
    }

    // by day: the share the night left out, up to lightDay
    const float f = u.traits.lightDay - night;
    if (f <= 0.01f)
    {
        return;
    }
    // the scene hands an object no point light at all by day (Scene::SelectLights), so the kaiju lights
    // are picked here: every kjLight slot of every unit that is on and reaches this one (the scene's rule)
    int n = 0;
    const Vector3 at = obj.Position();
    const float radius = obj.GetShape() ? obj.GetShape()->BoundingSphere() : 0.0f;
    for (const auto& other : Units())
    {
        for (const LightSlot& slot : other->lights)
        {
            Light* l = slot.light.GetRef();
            if (!l || !l->IsOn() || n >= 16)
            {
                continue;
            }
            const float d2 = l->SquareDistance(at);
            float dist = d2 * InvSqrt(std::max(d2, 1e-6f)) - radius;
            dist = std::max(dist, 0.0f);
            if (l->Brightness() > 0.02f * dist * dist)
            {
                own[n++] = l;
            }
        }
    }
    if (!n)
    {
        return;
    }
    TLMaterial temp;
    temp.ambient = mat.ambient * (f * amb);
    temp.diffuse = mat.diffuse * f;
    temp.forcedDiffuse = mat.forcedDiffuse * (f * amb);
    temp.emmisive = HBlack;
    temp.specFlags = spec;
    LayLights(own, n, temp, 1.0f, map, draw, nBands, dst, src, worldToModel, from, to);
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
    if (bd.look6) // [garagon round 3, GLOW]
    {
        LightBandRun6(dst, src, worldToModel, spec, from, to, bd, weight);
        return;
    }
    if (bd.look5)
    {
        LightBandRun5(dst, src, worldToModel, spec, from, to, bd, weight);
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

// Every band's look this frame (both paths draw from these). Returns the number of bands drawn.
int FillBandDraws(Unit& u, const BandMap* map, BandDraw* draw)
{
    const float night = GScene && GScene->MainLight() ? GScene->MainLight()->NightEffect() : 0.0f;
    const int nBands = std::min((int)u.bands.size(), kMaxGlowBands);
    for (int b = 0; b < nBands; b++)
    {
        float s = 0, rgb[3];
        BandNow(u.bands[b], s, rgb);
        draw[b].look = GlowBandLookAt(s, night);
        draw[b].color = Color(rgb[0], rgb[1], rgb[2], 1);
        draw[b].strength = s;
        draw[b].night = night;
        draw[b].look3 = u.traits.glowLook == 1;
        draw[b].shade = u.traits.glowShade;
        draw[b].look5 = u.traits.glowLook == 2;
        if (draw[b].look5)
        {
            draw[b].l5 = GlowLook5At(s, u.traits.glowCol, u.traits.glowHot, u.traits.glowGain, night);
            draw[b].texShare = u.traits.glowTex;
            draw[b].facetShare = u.traits.glowFacet;
            if ((int)map->texAvg.size() >= 3 * (b + 1))
            {
                for (int c = 0; c < 3; c++)
                {
                    draw[b].texAvg[c] = map->texAvg[3 * b + c];
                }
            }
        }
        // [garagon round 3, GLOW] look 6: glowing rock, per vertex by its core weight
        draw[b].look6 = u.traits.glowLook == 3;
        if (draw[b].look6)
        {
            draw[b].look5 = false;
            draw[b].l6 = GlowLook6At(s, u.traits.glowCol, u.traits.glowHot, u.traits.glowGain, night, u.traits.glowCore,
                                     u.traits.glowEdge, u.traits.glowHotCore, u.traits.glowStone, u.traits.glowLight);
            draw[b].texShare = u.traits.glowTex;
            draw[b].facetShare = u.traits.glowFacet;
            draw[b].core = (int)map->core.size() == map->nVertex ? map->core.data() : nullptr;
            if ((int)map->texAvg.size() >= 3 * (b + 1))
            {
                for (int c = 0; c < 3; c++)
                {
                    draw[b].texAvg[c] = map->texAvg[3 * b + c];
                }
            }
        }
    }
    return nBands;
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
    BandMap* map = MapFor(*u, src);
    if (!map)
    {
        return false;
    }
    for (int b = 0; b < (int)u->bands.size(); b++)
    {
        u->bands[b].lastVerts = b < (int)map->counts.size() ? map->counts[b] : 0;
    }
    for (GlowBand& b : u->bands)
    {
        b.lastPath = 1; // [glow-gpu] the software path drew it
    }
    const bool inBands = !(map->lo >= map->hi || to <= map->lo || from >= map->hi);
    const bool rim = u->traits.rimLight > 0;
    const bool day = u->traits.lightDay > 0 || u->traits.lightAmb < 1;
    // [garagon round 3, GLOW] the fin light on the hide round the bands
    const bool fin = u->traits.finLight > 0 && map->lo < map->hi;
    if (fin && !map->nearBuilt)
    {
        BuildNear(*map, src, src.NVertex());
    }
    if (!inBands && !rim && !day && !fin)
    {
        return false;
    }

    BandDraw draw[kMaxGlowBands];
    const int nBands = FillBandDraws(*u, map, draw);

    if (!inBands)
    {
        stock(obj, dst, src, worldToModel, lights, spec, material, from, to);
        if (day)
        {
            ApplyKaijuLights(obj, *u, nullptr, draw, nBands, dst, src, worldToModel, lights, spec, material, from, to);
        }
        if (fin) // [garagon round 3, GLOW]
        {
            ApplyFinLight(*u, *map, draw, nBands, dst, src, from, to);
        }
        if (rim)
        {
            ApplyRim(*u, nullptr, draw, nBands, dst, src, worldToModel, from, to);
        }
        return true;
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
    if (day)
    {
        ApplyKaijuLights(obj, *u, map, draw, nBands, dst, src, worldToModel, lights, spec, material, from, to);
    }
    if (fin) // [garagon round 3, GLOW]
    {
        ApplyFinLight(*u, *map, draw, nBands, dst, src, from, to);
    }
    if (rim)
    {
        ApplyRim(*u, map, draw, nBands, dst, src, worldToModel, from, to);
    }
    return true;
}

// ============================================================================
// [glow-gpu] The hardware path. Every shape a unit draws has a vertex buffer
// (graphics-remaster 747ffc86 gives one to shapes loaded at run time too), so
// a unit is drawn by the remastered object programs (per-pixel light, shadow
// maps) and never reaches Object::DoLight. Shape::Draw hands such a draw here
// instead: the bands, looks, rim, kaiju lights and glow heat of the software
// path above become one GlowStreamVertex per vertex, an affine map of the lit
// colour (KaijuMath.hpp GlowAffine) that the backend lays over its own light
// (Engine::SetGlowStream), and a no-light section of band faces is drawn with
// an ordinary material, as LightBandRun lights it. The looks come from the
// same BandDraw (FillBandDraws), the per-vertex looks 3, 5 and 6 through
// GlowLook3Vertex / GlowLook5Vertex / GlowLook6Vertex, and the rim, kaiju
// lights and fin light through the very ApplyRim / ApplyKaijuLights /
// ApplyFinLight above, run on a scratch vertex table.

namespace
{
// The scratch ApplyRim and ApplyKaijuLights write to: every colour starts at
// kScratchBase, so what they add (or take off) is read back as the difference.
constexpr int kScratchBase = 64;
struct GlowScratch
{
    std::vector<TLVertex> v;
    TLVertex* VertexData() { return v.data(); }
};

// The draw in progress (between BeginHardwareGlow and EndHardwareGlow).
struct HwDraw
{
    const Object* obj = nullptr;
    const Shape* shape = nullptr;
    const BandMap* map = nullptr;
    bool streamed = false;
};
HwDraw GHw;
std::vector<GlowAffine> GAffine;
std::vector<GlowStreamVertex> GStream;
GlowScratch GScratch;

// [garagon glow 7] The fin light straight into the hardware map when glowLight is on (round 3's way, through
// the 8-bit scratch below, clips every channel at 0.75 of white, so a strong blue light came out grey-white
// on his hide). Same term as ApplyFinLight; each part is scaled down as a whole when its brightest channel
// passes its ceiling, so the light keeps the glow's saturated hue however strong it is.
constexpr float kFinLitMax = 1.0f; // light added to the lit colour (under the texture), brightest channel
constexpr float kFinTopMax = 0.6f; // light added on top of the texture, brightest channel
constexpr float kFinTop7 = 0.2f;   // share added on top of the texture (round 3's 0.3 read as a blue fog on his hide)
void FinLightDirect(const Unit& u, const BandMap& map, const BandDraw* draw, int nBands, const Shape& src, int n,
                    std::vector<GlowAffine>& out, bool& any)
{
    float level[kMaxGlowBands];
    float col[kMaxGlowBands][3];
    bool lit = false;
    for (int b = 0; b < nBands; b++)
    {
        const float s = std::min(std::max(draw[b].strength, 0.0f), 2.0f);
        const float e = std::min(s, 1.0f), h = Clamp01(s - 1.0f);
        level[b] = e * (1.0f + 0.3f * h);
        for (int c = 0; c < 3; c++)
        {
            col[b][c] =
                u.traits.glowGain * (Clamp01(u.traits.glowCol[c]) * (1.0f - h) + Clamp01(u.traits.glowHot[c]) * h);
        }
        lit = lit || level[b] > 0.01f;
    }
    if (!lit || (int)map.nearBand.size() < n)
    {
        return;
    }
    const float strength = u.traits.finLight, reach = u.traits.finReach;
    for (int i = 0; i < n; i++)
    {
        const int nb = map.nearBand[i];
        if (!nb || nb > nBands || level[nb - 1] <= 0.01f || map.nearDist[i] >= reach)
        {
            continue;
        }
        const int b = nb - 1;
        Vector3 toFin = src.Pos(map.nearVert[i]) - src.Pos(i);
        const float d2 = toFin.SquareSize();
        const float facing = d2 > 1e-6f ? -(src.Norm(i) * toFin) * InvSqrt(d2) : 1.0f;
        const float t = FinLightTerm(strength * level[b], reach, map.nearDist[i], facing);
        if (t <= 1e-3f)
        {
            continue;
        }
        float lo[3], hi[3], mLo = 0.0f, mHi = 0.0f;
        for (int c = 0; c < 3; c++)
        {
            lo[c] = (1.0f - kFinTop7) * t * col[b][c];
            hi[c] = kFinTop7 * t * col[b][c];
            mLo = std::max(mLo, lo[c]);
            mHi = std::max(mHi, hi[c]);
        }
        const float sLo = mLo > kFinLitMax ? kFinLitMax / mLo : 1.0f;
        const float sHi = mHi > kFinTopMax ? kFinTopMax / mHi : 1.0f;
        for (int c = 0; c < 3; c++)
        {
            out[i].emit[c] += lo[c] * sLo;
            out[i].top[c] += hi[c] * sHi;
        }
        any = true;
    }
}

short PackRange(float value)
{
    const float s = value / kGlowStreamRange;
    return (short)toInt(32767.0f * (s < -1.0f ? -1.0f : (s > 1.0f ? 1.0f : s)));
}

unsigned char PackUnit(float value)
{
    return (unsigned char)toInt(255.0f * Clamp01(value));
}

bool IsIdentity(const GlowAffine& a)
{
    return a.fogLift <= 0.0f && a.mul[0] >= 1.0f && a.mul[1] >= 1.0f && a.mul[2] >= 1.0f && a.emit[0] == 0.0f &&
           a.emit[1] == 0.0f && a.emit[2] == 0.0f && a.top[0] == 0.0f && a.top[1] == 0.0f && a.top[2] == 0.0f;
}

// The hardware path's extras of a band map, built with it: which sections are
// no-light faces of bands (more than half of their faces touch a band), and
// which vertices lie on no-light faces (the whole-body glow's heat).
void HwExtras(BandMap& map, const Shape& src)
{
    if (map.hwShape == &src && map.hwVersion == map.version && (int)map.bandSection.size() == src.NSections() &&
        (int)map.shiningVertex.size() == map.nVertex)
    {
        return;
    }
    map.hwShape = &src;
    map.hwVersion = map.version;
    map.bandSection.assign(src.NSections(), 0);
    map.shiningVertex.assign(map.nVertex, 0);
    for (int s = 0; s < src.NSections(); s++)
    {
        const ShapeSection& sec = src.GetSection(s);
        if (!IsShiningMaterial(sec.material))
        {
            continue;
        }
        int faces = 0, banded = 0;
        for (Offset f = sec.beg; f < sec.end; src.NextFace(f))
        {
            const Poly& face = src.Face(f);
            bool inBand = false;
            for (int k = 0; k < face.N(); k++)
            {
                const int v = face.GetVertex(k);
                if (v >= 0 && v < map.nVertex)
                {
                    map.shiningVertex[v] = 1;
                    inBand = inBand || map.band[v] != 0;
                }
            }
            faces++;
            banded += inBand ? 1 : 0;
        }
        map.bandSection[s] = banded * 2 > faces ? 1 : 0;
    }
}
} // namespace

bool BeginHardwareGlow(const IAnimator* source, const Shape& shape, const LightList& lights, int spec,
                       const Matrix4& worldToModel)
{
    GHw = HwDraw{};
    const Object* obj = dynamic_cast<const Object*>(source);
    Unit* u = obj ? FindUnit(obj) : nullptr;
    const int n = shape.NVertex();
    if (!u || !GEngine || n <= 0)
    {
        return false;
    }
    // MapFor hands out the unit's own map (u->bandMaps)
    BandMap* map = const_cast<BandMap*>(MapFor(*u, shape));
    if (!map)
    {
        return false;
    }
    for (int b = 0; b < (int)u->bands.size(); b++)
    {
        u->bands[b].lastVerts = b < (int)map->counts.size() ? map->counts[b] : 0;
        u->bands[b].lastPath = 2;
    }
    const bool inBands = map->lo < map->hi;
    const bool rim = u->traits.rimLight > 0;
    const bool day = u->traits.lightDay > 0 || u->traits.lightAmb < 1;
    // [garagon round 3, GLOW] the fin light on the hide round the bands (ApplyFinLight)
    const bool fin = u->traits.finLight > 0 && inBands;
    if (fin && !map->nearBuilt)
    {
        BuildNear(*map, shape, n);
    }
    float glowScale = 1, heat = 0;
    const bool hot = GetGlow(obj, glowScale, heat) && heat > 0;
    if (!inBands && !rim && !day && !fin && !hot)
    {
        return false;
    }
    if (inBands || hot)
    {
        HwExtras(*map, shape);
    }
    // The main light's precalculated colours (GlowLook3At's litMax, ApplyRim's sun colour) are set by
    // LightSun::SetMaterial, which the software path calls for every face it lights just before the glow.
    // Nothing on the hardware path does, so they hold whatever the last software-lit draw left (0 under a
    // material without diffuse: the rim was dark). Set them for this unit's ordinary material, as
    // StockDoLight would.
    if (LightSun* sun = GScene ? GScene->MainLight() : nullptr)
    {
        TLMaterial mat;
        obj->GetMaterial(mat, 0);
        mat.specFlags = spec;
        sun->SetMaterial(mat);
    }
    BandDraw draw[kMaxGlowBands];
    const int nBands = FillBandDraws(*u, map, draw);
    GAffine.assign(n, GlowAffine());
    bool any = false;

    // the bands (LightBandRun, LightBandRun3, LightBandRun5, LightBandRun6)
    if (inBands)
    {
        LightSun* sun = GScene ? GScene->MainLight() : nullptr;
        Vector3 sunDir(0, -1, 0);
        float litMax = 1.0f;
        if (sun)
        {
            sunDir = worldToModel.Rotate(sun->Direction());
            sunDir.Normalize();
            const Color litTop = sun->AmbientPrecalc() + sun->DiffusePrecalc();
            litMax = std::max(litTop.R(), std::max(litTop.G(), litTop.B()));
        }
        const Vector3 cam = GScene && GScene->GetCamera() ? worldToModel.FastTransform(GScene->GetCamera()->Position())
                                                          : Vector3(0, 0, 0);
        GlowLook3 l3[kMaxGlowBands];
        for (int b = 0; b < nBands; b++)
        {
            if (draw[b].look3)
            {
                const float c[3] = {draw[b].color.R(), draw[b].color.G(), draw[b].color.B()};
                l3[b] = GlowLook3At(draw[b].strength, c, litMax, draw[b].shade, draw[b].night);
            }
        }
        const bool liftFog = (spec & IsAlphaFog) == 0;
        for (int i = map->lo; i < map->hi && i < n; i++)
        {
            const int b = map->band[i];
            if (!b || b > nBands)
            {
                continue;
            }
            const BandDraw& bd = draw[b - 1];
            if (bd.look.emit <= 0 && bd.look.heat <= 0)
            {
                continue; // an unlit band: an ordinary face (HardwareGlowMaterial)
            }
            const float w = map->weight[i] / 255.0f;
            GlowAffine a;
            if (bd.look6) // [garagon round 3, GLOW] look 6 through GlowLook6Vertex (GlowAffineLook6)
            {
                const Vector3 toCam = cam - shape.Pos(i);
                const float d2 = toCam.SquareSize();
                const float cosView = d2 > 1e-6f ? (shape.Norm(i) * toCam) * InvSqrt(d2) : 1.0f;
                const float core = bd.core ? bd.core[i] : 1.0f;
                a = GlowAffineLook6(bd.l6, bd.texAvg, bd.texShare, Glow5Facet(cosView, bd.facetShare), core, w);
            }
            else if (bd.look5)
            {
                const Vector3 toCam = cam - shape.Pos(i);
                const float d2 = toCam.SquareSize();
                const float cosView = d2 > 1e-6f ? (shape.Norm(i) * toCam) * InvSqrt(d2) : 1.0f;
                a = GlowAffineLook5(bd.l5, bd.texAvg, bd.texShare, Glow5Facet(cosView, bd.facetShare), w);
            }
            else if (bd.look3)
            {
                if (!sun)
                {
                    continue;
                }
                a = GlowAffineLook3(l3[b - 1], GlowFacet(shape.Norm(i) * sunDir), w);
            }
            else
            {
                const float c[3] = {bd.color.R(), bd.color.G(), bd.color.B()};
                a = GlowAffineLook2(bd.look, c, w);
            }
            if (!liftFog)
            {
                a.fogLift = 0;
            }
            GAffine[i] = a;
            any = true;
        }
    }

    // the whole-body glow's heat on the no-light faces of no band (StockDoLight)
    if (hot && (int)map->shiningVertex.size() == n)
    {
        const float h[3] = {190.0f / 255.0f * heat, 150.0f / 255.0f * heat, 95.0f / 255.0f * heat};
        for (int i = 0; i < n; i++)
        {
            if (map->shiningVertex[i] && !(i >= map->lo && i < map->hi && map->band[i]))
            {
                for (int c = 0; c < 3; c++)
                {
                    GAffine[i].top[c] += h[c];
                }
                any = true;
            }
        }
    }

    // the kaiju lights, the fin light and the rim, through the software path's own code
    if (day || rim || fin)
    {
        const PackedColor base(kScratchBase, kScratchBase, kScratchBase, 255);
        GScratch.v.resize(n);
        for (TLVertex& v : GScratch.v)
        {
            v.color = base;
            v.specular = base;
        }
        const BandMap* m = inBands ? map : nullptr;
        if (day)
        {
            ApplyKaijuLights(*obj, *u, m, draw, nBands, GScratch, shape, worldToModel, lights, spec, 0, 0, n);
        }
        if (fin && u->traits.glowLight <= 0.0f) // [garagon round 3, GLOW] (glow 7: FinLightDirect below)
        {
            ApplyFinLight(*u, *map, draw, nBands, GScratch, shape, 0, n);
        }
        if (rim)
        {
            ApplyRim(*u, m, draw, nBands, GScratch, shape, worldToModel, 0, n);
        }
        for (int i = 0; i < n; i++)
        {
            const PackedColor c = GScratch.v[i].color, s = GScratch.v[i].specular;
            const int dc[3] = {c.R8() - kScratchBase, c.G8() - kScratchBase, c.B8() - kScratchBase};
            const int ds[3] = {s.R8() - kScratchBase, s.G8() - kScratchBase, s.B8() - kScratchBase};
            for (int k = 0; k < 3; k++)
            {
                if (dc[k] || ds[k])
                {
                    GAffine[i].emit[k] += dc[k] / 255.0f;
                    GAffine[i].top[k] += ds[k] / 255.0f;
                    any = true;
                }
            }
        }
    }

    if (fin && u->traits.glowLight > 0.0f) // [garagon glow 7] the fin light in the glow's own hue
    {
        FinLightDirect(*u, *map, draw, nBands, shape, n, GAffine, any);
    }
    // [garagon glow 7] a lit glowLight fin is a light: the camera holds the glow's exposure anchor, so it
    // closes down on it as on any bright light instead of chasing a glow that never dims with it
    if (inBands && GEngine)
    {
        for (int b = 0; b < nBands; b++)
        {
            if (draw[b].look6 && draw[b].l6.light > 0.0f && draw[b].strength > 0.02f)
            {
                GEngine->HoldGlowExposure();
                break;
            }
        }
    }

    GHw.obj = obj;
    GHw.shape = &shape;
    GHw.map = inBands ? map : nullptr;
    if (!any)
    {
        // nothing to lay on (every band unlit): only the band sections' material
        return GHw.map != nullptr;
    }
    GStream.resize(n);
    for (int i = 0; i < n; i++)
    {
        const GlowAffine& a = GAffine[i];
        GlowStreamVertex& v = GStream[i];
        if (IsIdentity(a))
        {
            v = GlowStreamVertex{{255, 255, 255}, 0, {0, 0, 0}, 0, {0, 0}};
            continue;
        }
        for (int k = 0; k < 3; k++)
        {
            v.mul[k] = PackUnit(a.mul[k]);
            v.emit[k] = PackRange(a.emit[k]);
        }
        v.fogLift = PackUnit(a.fogLift);
        v.topR = PackRange(a.top[0]);
        v.topGB[0] = PackRange(a.top[1]);
        v.topGB[1] = PackRange(a.top[2]);
    }
    // [garagon haze] a glowLight glow (glow 7) spreads a blue haze past the fins (glowHaze, 0 = none)
    GEngine->SetGlowHaze(u->traits.glowLight > 0.0f ? u->traits.glowHaze : 0.0f);
    GHw.streamed = GEngine->SetGlowStream(shape, GStream.data(), n);
    return GHw.streamed || GHw.map != nullptr;
}

int HardwareGlowSection(const Shape& shape, int section)
{
    const BandMap* map = GHw.map;
    return map && GHw.shape == &shape && GHw.obj && section >= 0 && section < (int)map->bandSection.size() &&
                   map->bandSection[section]
               ? 1
               : 0;
}

void HardwareGlowMaterial(const Shape& shape, int section, TLMaterial& mat)
{
    if (!HardwareGlowSection(shape, section))
    {
        return;
    }
    // a no-light face of a band is lit as an ordinary one: the band is stone until it glows (LightBandRun)
    const Color accom = GEngine->GetAccomodateEye();
    Color col = GHw.obj->GetConstantColor();
    CreateMaterial(mat, col * accom, 0);
}

void EndHardwareGlow()
{
    if (GHw.streamed && GEngine)
    {
        GEngine->ClearGlowStream();
    }
    GHw = HwDraw{};
}

} // namespace Poseidon::Kaiju
