#pragma once

// What a terrain texture's ground burns as (FIRE-SPREAD): the pure
// classification behind FireWorld's TextureFuel, TextureShare and
// TextureCover, by the texture's name and its CfgSurfaces sound environment.
// No engine state, so the unit tests drive it.
//   - GroundModel: Anderson's fuel model of the ground (0 nothing to burn);
//   - GroundShare: (heat off) the burnable share of the square;
//   - GroundCover: (Params::heat) the same from every corner's material.
// Island textures are blends of four corner materials named by two-letter
// codes (abel/ttshtttt.pac: three corners grass "tt", one rock "sh"). The
// codes belong to an island's own texture set: b1 is cobbles in the base
// game's set and dry grass in Nogova's, so Nogova's set (folder o\) has its
// own table, read before the rest.

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace Poseidon::firespread
{

inline std::string GroundLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// A texture's lower case folder ("o" of "o\b1.paa") and bare name ("b1").
struct GroundName
{
    std::string folder, base;
};

inline GroundName SplitGroundName(const std::string& texture)
{
    GroundName out;
    const std::string name = GroundLower(texture);
    const std::size_t slash = name.find_last_of("\\/");
    if (slash != std::string::npos)
        out.folder = name.substr(0, slash);
    out.base = slash == std::string::npos ? name : name.substr(slash + 1);
    const std::size_t dot = out.base.find('.');
    if (dot != std::string::npos)
        out.base = out.base.substr(0, dot);
    return out;
}

inline bool IsGroundBlend(const std::string& base)
{
    return base.size() == 8 && std::all_of(base.begin(), base.end(), [](unsigned char c) { return std::isalnum(c); });
}

// The burnable share of one of Nogova's ground materials or plain textures
// (-1: not in the table), by the texture itself and Noe.pbo's CfgSurfaces
// class: t1 green grass, b1 dry grass, trava2, trava3, blita2 and blita3
// their variants (trava3, GrassDry, sounds like gravel), j1 and q1 the brown
// litter of the forest floors; pt and ps sand (SandDark: the south west
// desert and the beaches), s2, l1 and lom2 rock, n1 and snih snow, pole1 to
// pole3 ploughed earth (as Everon's "pol").
inline float NogovaGround(const std::string& code)
{
    static const std::pair<const char*, float> kGround[] = {
        {"t1", 1.0f},     {"b1", 1.0f},     {"j1", 1.0f},     {"q1", 1.0f},    {"trava2", 1.0f},
        {"trava3", 1.0f}, {"blita2", 1.0f}, {"blita3", 1.0f}, {"pt", 0.0f},    {"ps", 0.0f},
        {"s2", 0.0f},     {"l1", 0.0f},     {"lom2", 0.0f},   {"n1", 0.0f},    {"snih2", 0.0f},
        {"snih3", 0.0f},  {"snih4", 0.0f},  {"pole1", 0.0f},  {"pole2", 0.0f}, {"pole3", 0.0f}};
    for (const auto& kv : kGround)
        if (code == kv.first)
            return kv.second;
    return -1.0f;
}

// A Nogova texture's burnable share: a blend's is its corners' over four (-1:
// another island's texture, or one the table does not know, such as a runway).
inline float NogovaCover(const GroundName& n)
{
    if (n.folder != "o")
        return -1.0f;
    if (!IsGroundBlend(n.base))
        return NogovaGround(n.base);
    float sum = 0.0f;
    for (int k = 0; k < 4; ++k)
    {
        const float c = NogovaGround(n.base.substr(2 * k, 2));
        if (c < 0.0f)
            return -1.0f;
        sum += c;
    }
    return 0.25f * sum;
}

inline std::uint8_t GroundModel(const std::string& texture, const std::string& soundEnv)
{
    const float nogova = NogovaCover(SplitGroundName(texture));
    if (nogova >= 0.0f)
        return nogova > 0.0f ? 1 : 0;
    const std::string n = GroundLower(texture + "|" + soundEnv);
    auto has = [&](const char* s) { return n.find(s) != std::string::npos; };
    // Anderson models: cured summer grass is model 1 (short grass); crops and
    // tall meadow model 3; the forest floor model 9 or 10 (set later from the
    // forest objects); rock, sand, tarmac, concrete, mud and water nothing.
    if (has("rock") || has("sand") || has("asphalt") || has("tarmac") || has("concrete") || has("road") ||
        has("water") || has("mud") || has("beton") || has("stone") || has("gravel") || has("pisek") || has("skala") ||
        has("silnice") || has("cesta") || has("more") || has("hard"))
        return 0;
    if (has("pole") || has("field") || has("crop") || has("wheat"))
        return 3;
    if (has("forest") || has("les") || has("wood"))
        return 9;
    return 1;
}

// (heat off) The burnable share of a texture: a blend's grass corners over
// four, a plain texture all or nothing by its class (GroundModel).
inline float GroundShare(const std::string& texture, const std::string& soundEnv)
{
    const GroundName name = SplitGroundName(texture);
    const float nogova = NogovaCover(name);
    if (nogova >= 0.0f)
        return nogova;
    const bool fuel = GroundModel(texture, soundEnv) != 0;
    if (!IsGroundBlend(name.base))
        return fuel ? 1.0f : 0.0f;
    int grass = 0;
    for (int k = 0; k < 4; ++k)
    {
        const std::string code = name.base.substr(2 * k, 2);
        if (code == "tt" || code == "lt" || code == "ls")
            grass++;
    }
    // A blend the engine calls grass with no corner code known as grass: mostly grass.
    if (grass == 0 && fuel)
        return 0.75f;
    return grass / 4.0f;
}

// (Params::heat, physics step 7) The burnable share of one corner material
// by its two-letter code (-1: not known), after the game's own surface
// classes (CONFIG.BIN CfgSurfaces: GrassAbel tt, GrassHigh tv, Grass tn,
// Forest pl, SandAbel pi, Sand ps, RockAbel sh, Rock s?, BetonAbel bt,
// Runway rw) and, where the config has none, the texture's look: p4 and pb
// scrub and bush ground, s3 rock with grass and moss in its cracks, mt dark
// wet earth, hl bare grey ground, b1 cobbles. The old share counted only tt
// (and lt, ls) as fuel in a blend, so tall grass (tv) and scrub (p4, pb)
// corners counted as bare there while the same plain textures counted as
// full fuel.
inline float CodeCover(const std::string& code)
{
    static const std::pair<const char*, float> kCodes[] = {
        {"tt", 1.0f}, {"tv", 1.0f}, {"tn", 1.0f}, {"tr", 1.0f}, {"tc", 1.0f},  {"lt", 1.0f}, {"ls", 1.0f},
        {"pl", 1.0f}, {"p4", 1.0f}, {"pb", 1.0f}, {"s3", 0.5f}, {"mt", 0.25f}, {"sh", 0.0f}, {"bt", 0.0f},
        {"pi", 0.0f}, {"ps", 0.0f}, {"hl", 0.0f}, {"rw", 0.0f}, {"b1", 0.0f}};
    for (const auto& kv : kCodes)
        if (code == kv.first)
            return kv.second;
    // (CfgSurfaces Rock: s???????)
    if (code.size() == 2 && code[0] == 's')
        return 0.0f;
    return -1.0f;
}

// (Params::heat) A blend's share is its corners' covers over four (a corner
// whose code is not known counts as the texture's own class); a plain
// texture's its code's. The village ground ("bah": CfgSurfaces' Village
// class, the beaten and paved ground of the villages' streets and yards) and
// a ploughed field ("pol") carry no fuel: GroundModel, by name and sound,
// counts them as grass (N6, the paved street of Cancon burning).
inline float GroundCover(const std::string& texture, const std::string& soundEnv)
{
    const GroundName name = SplitGroundName(texture);
    const float nogova = NogovaCover(name);
    if (nogova >= 0.0f)
        return nogova;
    const float own = GroundModel(texture, soundEnv) != 0 ? 1.0f : 0.0f;
    const std::string& base = name.base;
    if (base == "bah" || base == "pol")
        return 0.0f;
    if (base.size() == 2 && CodeCover(base) >= 0.0f)
        return CodeCover(base);
    if (!IsGroundBlend(base))
        return own;
    float sum = 0.0f;
    for (int k = 0; k < 4; ++k)
    {
        const float c = CodeCover(base.substr(2 * k, 2));
        sum += c >= 0.0f ? c : own;
    }
    return 0.25f * sum;
}

} // namespace Poseidon::firespread
