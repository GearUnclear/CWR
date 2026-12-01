#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/FilmLights.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/FrameLights.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// Film lights (Graphics/Rendering/Lighting/FilmLights.hpp, video-production):
// the script commands' argument parsing, the colours, the fades, the frame
// light a record becomes (cone packing included), and the budget: film lights
// are a reserved class that a battle's fires, flares and bursts never cut.

using namespace Poseidon::lighting;
using Catch::Approx;

namespace
{

FilmArg V3(float a, float b, float c)
{
    return FilmArg::Arr({FilmArg::Num(a), FilmArg::Num(b), FilmArg::Num(c)});
}

float Luma(const float c[3])
{
    return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2];
}

std::string ReadTextFile(const std::filesystem::path& p)
{
    std::ifstream f(p);
    if (!f.is_open())
        return {};
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::filesystem::path EngineDir()
{
    return std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "engine";
}

} // namespace

TEST_CASE("Film lights: create parses every place form and defaults the rest", "[Graphics][FilmLights]")
{
    std::string why;
    FilmLightSpec s;
    // a world position alone: a daylight point light at its defaults
    REQUIRE(ParseFilmCreate(FilmArg::Arr({V3(100.0f, 200.0f, 1.8f)}), s, why));
    CHECK(s.anchor.kind == FilmAnchorKind::World);
    CHECK(s.anchor.pos[0] == 100.0f);
    CHECK(s.anchor.pos[1] == 200.0f);
    CHECK(s.anchor.pos[2] == Approx(1.8f));
    CHECK_FALSE(s.params.spot);
    CHECK(Luma(s.params.rgb) == Approx(1.0f).margin(1e-4));
    CHECK(s.params.rgb[2] < s.params.rgb[0]); // 5600 K is a touch warmer than the sRGB white
    CHECK(s.params.intensity == 1.0f);
    CHECK_FALSE(s.params.castShadow);

    // an object, bare and in its array forms
    REQUIRE(ParseFilmCreate(FilmArg::Arr({FilmArg::Obj(0)}), s, why));
    CHECK(s.anchor.kind == FilmAnchorKind::Object);
    CHECK(s.anchor.object == 0);
    CHECK(s.anchor.point.empty());
    REQUIRE(ParseFilmCreate(FilmArg::Arr({FilmArg::Arr({FilmArg::Obj(2), V3(0.5f, 1.0f, 1.7f)})}), s, why));
    CHECK(s.anchor.object == 2);
    CHECK(s.anchor.pos[1] == 1.0f);
    REQUIRE(ParseFilmCreate(FilmArg::Arr({FilmArg::Arr({FilmArg::Obj(1), FilmArg::Str("head")})}), s, why));
    CHECK(s.anchor.point == "head");
    REQUIRE(ParseFilmCreate(FilmArg::Arr({FilmArg::Arr({FilmArg::Obj(1), FilmArg::Str("head"), V3(0.0f, 1.2f, 0.3f)})}),
                            s, why));
    CHECK(s.anchor.point == "head");
    CHECK(s.anchor.pos[2] == Approx(0.3f));
}

TEST_CASE("Film lights: create parses the whole positional form, spot and shadow", "[Graphics][FilmLights]")
{
    std::string why;
    FilmLightSpec s;
    const FilmArg args = FilmArg::Arr({
        V3(10.0f, 20.0f, 2.5f),
        FilmArg::Str("SPOT"),
        V3(1.0f, 0.5f, 0.25f),
        FilmArg::Num(3.0f),
        FilmArg::Num(18.0f),
        FilmArg::Arr({FilmArg::Arr({FilmArg::Obj(0), FilmArg::Str("head")}), FilmArg::Num(30.0f), FilmArg::Num(0.4f)}),
        FilmArg::Bool(true),
        FilmArg::Num(0.8f),
    });
    REQUIRE(ParseFilmCreate(args, s, why));
    CHECK(s.params.spot);
    CHECK(Luma(s.params.rgb) == Approx(1.0f).margin(1e-4)); // the colour is taken at luminance 1
    CHECK(s.params.rgb[0] / s.params.rgb[1] == Approx(2.0f));
    CHECK(s.params.intensity == 3.0f);
    CHECK(s.params.range == 18.0f);
    CHECK(s.aim.kind == FilmAimKind::Object);
    CHECK(s.aim.point == "head");
    CHECK(s.params.coneDeg == 30.0f);
    CHECK(s.params.softness == Approx(0.4f));
    CHECK(s.params.castShadow);
    CHECK(s.params.size == Approx(0.8f));

    // a direction aim is normalised
    const FilmArg dirArgs = FilmArg::Arr({V3(0, 0, 3), FilmArg::Str("spot"), FilmArg::Num(5600.0f), FilmArg::Num(1.0f),
                                          FilmArg::Num(10.0f), FilmArg::Arr({V3(0.0f, 3.0f, -4.0f)})});
    REQUIRE(ParseFilmCreate(dirArgs, s, why));
    CHECK(s.aim.kind == FilmAimKind::Dir);
    CHECK(s.aim.v[1] == Approx(0.6f));
    CHECK(s.aim.v[2] == Approx(-0.8f));
}

TEST_CASE("Film lights: malformed calls are refused with a reason, values clamped", "[Graphics][FilmLights]")
{
    std::string why;
    FilmLightSpec s;
    CHECK_FALSE(ParseFilmCreate(FilmArg::Num(3.0f), s, why));
    CHECK_FALSE(why.empty());
    why.clear();
    CHECK_FALSE(ParseFilmCreate(FilmArg::Arr({}), s, why));
    CHECK_FALSE(ParseFilmCreate(FilmArg::Arr({FilmArg::Arr({FilmArg::Num(1), FilmArg::Num(2)})}), s, why));
    CHECK_FALSE(ParseFilmCreate(FilmArg::Arr({V3(0, 0, 0), FilmArg::Str("cone")}), s, why));
    CHECK(why.find("type") != std::string::npos);
    CHECK_FALSE(ParseFilmCreate(FilmArg::Arr({V3(0, 0, 0), FilmArg::Str("point"), FilmArg::Str("orange")}), s, why));
    CHECK(why.find("orange") != std::string::npos);
    CHECK_FALSE(ParseFilmCreate(FilmArg::Arr({V3(0, 0, 0), FilmArg::Str("point"), V3(0, 0, 0)}), s, why));
    CHECK_FALSE(
        ParseFilmCreate(FilmArg::Arr({V3(0, 0, 0), FilmArg::Str("point"), V3(1, 1, 1), FilmArg::Str("x")}), s, why));
    CHECK_FALSE(ParseFilmCreate(FilmArg::Arr({V3(0, 0, 0), FilmArg::Str("spot"), V3(1, 1, 1), FilmArg::Num(1),
                                              FilmArg::Num(5), FilmArg::Arr({V3(0, 0, 0)})}),
                                s, why));
    CHECK(why.find("zero") != std::string::npos);
    CHECK_FALSE(ParseFilmCreate(FilmArg::Arr({V3(0, 0, 0), FilmArg::Str("point"), V3(1, 1, 1), FilmArg::Num(1),
                                              FilmArg::Num(5), FilmArg::Arr({V3(0, 0, -1)}), FilmArg::Num(1)}),
                                s, why));
    CHECK(why.find("castShadow") != std::string::npos);
    // an object index that the call did not carry (a null object) is refused
    CHECK_FALSE(ParseFilmCreate(FilmArg::Arr({FilmArg::Obj(-1)}), s, why));

    // clamping: a negative intensity, a huge range, a 120 degree cone, a tiny size
    REQUIRE(ParseFilmCreate(
        FilmArg::Arr({V3(0, 0, 0), FilmArg::Str("spot"), V3(1, 1, 1), FilmArg::Num(-5), FilmArg::Num(5000),
                      FilmArg::Arr({V3(0, 0, -1), FilmArg::Num(120), FilmArg::Num(3)}), FilmArg::Bool(false),
                      FilmArg::Num(0.0f)}),
        s, why));
    CHECK(s.params.intensity == 0.0f);
    CHECK(s.params.range == kFilmMaxRange);
    CHECK(s.params.coneDeg == kFilmMaxConeDeg);
    CHECK(s.params.softness == 1.0f);
    CHECK(s.params.size == kFilmMinSize);
}

TEST_CASE("Film lights: set applies key-value pairs all or none", "[Graphics][FilmLights]")
{
    std::string why;
    FilmLightSpec s;
    REQUIRE(ParseFilmCreate(FilmArg::Arr({V3(0, 0, 2)}), s, why));
    FilmSetResult r;
    const FilmArg ok =
        FilmArg::Arr({FilmArg::Num(1), FilmArg::Str("intensity"), FilmArg::Num(4.0f), FilmArg::Str("type"),
                      FilmArg::Str("spot"), FilmArg::Str("cone"), FilmArg::Num(20.0f), FilmArg::Str("aimPos"),
                      V3(5, 5, 1.6f), FilmArg::Str("fade"), FilmArg::Num(2.0f), FilmArg::Str("Kelvin"),
                      FilmArg::Num(3200.0f), FilmArg::Str("shadow"), FilmArg::Bool(true)});
    REQUIRE(ParseFilmSet(ok, 1, s, r, why));
    CHECK(s.params.intensity == 4.0f);
    CHECK(s.params.spot);
    CHECK(s.params.coneDeg == 20.0f);
    CHECK(s.aim.kind == FilmAimKind::Pos);
    CHECK(s.aim.v[2] == Approx(1.6f));
    CHECK(r.fade == 2.0f);
    CHECK(r.aimChanged);
    CHECK_FALSE(r.anchorChanged);
    CHECK(s.params.rgb[0] > s.params.rgb[2] * 2.0f); // tungsten
    CHECK(s.params.castShadow);

    // one bad pair: nothing changes
    const FilmLightSpec before = s;
    const FilmArg bad = FilmArg::Arr({FilmArg::Num(1), FilmArg::Str("intensity"), FilmArg::Num(9.0f),
                                      FilmArg::Str("wattage"), FilmArg::Num(2000.0f)});
    CHECK_FALSE(ParseFilmSet(bad, 1, s, r, why));
    CHECK(why.find("wattage") != std::string::npos);
    CHECK(s.params.intensity == before.params.intensity);
    // odd pairs, a non-string key, an aim that is a vector (dir and aimPos take those)
    CHECK_FALSE(ParseFilmSet(FilmArg::Arr({FilmArg::Num(1), FilmArg::Str("intensity")}), 1, s, r, why));
    CHECK_FALSE(ParseFilmSet(FilmArg::Arr({FilmArg::Num(1), FilmArg::Num(3), FilmArg::Num(3)}), 1, s, r, why));
    CHECK_FALSE(ParseFilmSet(FilmArg::Arr({FilmArg::Num(1), FilmArg::Str("aim"), V3(0, 1, 0)}), 1, s, r, why));
    // attach moves the anchor to an object
    REQUIRE(ParseFilmSet(
        FilmArg::Arr({FilmArg::Num(1), FilmArg::Str("attach"), FilmArg::Arr({FilmArg::Obj(0), V3(0.3f, 0.8f, 1.7f)})}),
        1, s, r, why));
    CHECK(r.anchorChanged);
    CHECK(s.anchor.kind == FilmAnchorKind::Object);
    CHECK(s.anchor.pos[2] == Approx(1.7f));
    // dir and on
    REQUIRE(ParseFilmSet(
        FilmArg::Arr({FilmArg::Num(1), FilmArg::Str("dir"), V3(0, 0, -2), FilmArg::Str("on"), FilmArg::Bool(false)}), 1,
        s, r, why));
    CHECK(s.aim.kind == FilmAimKind::Dir);
    CHECK(s.aim.v[2] == Approx(-1.0f));
    CHECK_FALSE(s.params.on);
}

TEST_CASE("Film lights: colour temperatures and the named colours", "[Graphics][FilmLights]")
{
    float warm[3], day[3], cool[3];
    KelvinToLinearRgb(3200.0f, warm);
    KelvinToLinearRgb(5600.0f, day);
    KelvinToLinearRgb(9000.0f, cool);
    for (const float* c : {warm, day, cool})
    {
        CHECK(Luma(c) == Approx(1.0f).margin(1e-4));
        for (int i = 0; i < 3; ++i)
            CHECK(c[i] >= 0.0f);
    }
    // warmer to cooler: blue over red climbs with the temperature
    CHECK(warm[2] / warm[0] < day[2] / day[0]);
    CHECK(day[2] / day[0] < cool[2] / cool[0]);
    CHECK(cool[2] > cool[0]);
    // 6500 K is close to the sRGB white
    float d65[3];
    KelvinToLinearRgb(6500.0f, d65);
    for (int i = 0; i < 3; ++i)
        CHECK(d65[i] == Approx(1.0f).margin(0.08));
    // out of range clamps rather than blowing up
    float lo[3], hi[3];
    KelvinToLinearRgb(100.0f, lo);
    KelvinToLinearRgb(1.0e6f, hi);
    CHECK(Luma(lo) == Approx(1.0f).margin(1e-4));
    CHECK(Luma(hi) == Approx(1.0f).margin(1e-4));

    // names: the fire practical is restrained (far from the deep orange of a raw 2400 K)
    float fire[3], raw[3], moon[3], dl[3];
    REQUIRE(FilmColourByName("fire", fire));
    KelvinToLinearRgb(2400.0f, raw);
    CHECK(fire[2] / fire[0] > 2.0f * raw[2] / raw[0]);
    CHECK(fire[2] > 0.3f * fire[0]);
    REQUIRE(FilmColourByName("Moonlight", moon));
    CHECK(moon[2] > moon[0]);
    REQUIRE(FilmColourByName("daylight", dl));
    for (int i = 0; i < 3; ++i)
        CHECK(dl[i] == Approx(day[i]));
    CHECK_FALSE(FilmColourByName("amber", dl));
    CHECK_FALSE(FilmColourByName("gold", dl));
}

TEST_CASE("Film lights: the set holds at most kMaxFilmLights and fades on the clock", "[Graphics][FilmLights]")
{
    FilmLightSet set;
    FilmLightSpec s;
    s.params.intensity = 2.0f;
    std::vector<std::uint32_t> ids;
    for (int i = 0; i < kMaxFilmLights; ++i)
    {
        const std::uint32_t id = set.Create(s);
        REQUIRE(id != 0);
        CHECK((id & kFilmShadowIdBit) == 0u);
        ids.push_back(id);
    }
    CHECK(set.Create(s) == 0u); // full
    CHECK(set.Remove(ids[3]));
    CHECK_FALSE(set.Remove(ids[3]));
    const std::uint32_t again = set.Create(s);
    CHECK(again != 0u);
    CHECK(again != ids[3]); // ids are not reused

    // a fade eases intensity, colour and size from where they are to the new values
    FilmLightSpec t = s;
    t.params.intensity = 10.0f;
    t.params.size = 1.0f;
    REQUIRE(set.Set(ids[0], t, 2.0f, 100.0));
    const FilmLightRecord* r = set.Find(ids[0]);
    REQUIRE(r);
    float i0, i1, i2, rgb[3], sz;
    FilmCurrentValues(*r, 100.0, i0, rgb, sz);
    CHECK(i0 == Approx(2.0f));
    CHECK(sz == Approx(0.25f));
    FilmCurrentValues(*r, 101.0, i1, rgb, sz);
    CHECK(i1 == Approx(6.0f)); // smoothstep's midpoint
    FilmCurrentValues(*r, 102.5, i2, rgb, sz);
    CHECK(i2 == Approx(10.0f));
    CHECK(sz == Approx(1.0f));
    // smooth: equal clock steps give small, steady changes (no jump at the start)
    float prev = 2.0f, maxStep = 0.0f;
    for (int k = 1; k <= 120; ++k)
    {
        float v;
        FilmCurrentValues(*r, 100.0 + k * (2.0 / 120.0), v, rgb, sz);
        CHECK(v >= prev - 1e-5f);
        maxStep = std::max(maxStep, v - prev);
        prev = v;
    }
    CHECK(maxStep < 0.13f); // 8 units over 120 steps, at most 1.5x the mean step
    // a new fade mid-way starts from the current value, not the old target
    FilmLightSpec u = t;
    u.params.intensity = 0.0f;
    REQUIRE(set.Set(ids[0], u, 1.0f, 101.0));
    float mid;
    FilmCurrentValues(*set.Find(ids[0]), 101.0, mid, rgb, sz);
    CHECK(mid == Approx(6.0f));
    CHECK(set.Clear() == kMaxFilmLights);
    CHECK(set.Empty());
}

TEST_CASE("Film lights: a record becomes an HDR frame light with its level at 1 m", "[Graphics][FilmLights]")
{
    FilmLightRecord r;
    r.id = 4;
    r.spec.params.intensity = 2.0f;
    r.spec.params.size = 0.5f;
    r.spec.params.range = 20.0f;
    const double cam[3] = {100.0, 10.0, 200.0};
    FrameLight f;
    // unplaced: nothing
    CHECK_FALSE(FilmFrameLight(r, 0.0, cam, f));
    r.resolved = true;
    r.pos[0] = 103.0;
    r.pos[1] = 12.0;
    r.pos[2] = 196.0;
    REQUIRE(FilmFrameLight(r, 0.0, cam, f));
    CHECK(f.hdr);
    CHECK(f.kind == FrameLightKind::Combat);
    CHECK(f.pos[0] == Approx(3.0f));
    CHECK(f.pos[1] == Approx(2.0f));
    CHECK(f.pos[2] == Approx(-4.0f));
    CHECK(f.start == Approx(0.5f));
    CHECK(f.range == Approx(20.0f));
    CHECK_FALSE(f.cone);
    // E(1 m) = I_core / (1 + 1 / size^2) = intensity (before the window)
    const float icore = Luma(f.diffuse);
    CHECK(icore / (1.0f + 1.0f / 0.25f) == Approx(2.0f));
    CombatLightSample s = FilmSample(r, 0.0);
    CHECK(CombatIrradiance(s, 1.0f) == Approx(2.0f).epsilon(0.01));
    // a spot carries its cone: outer cos(30), inner cos(30 * (1 - 0.5))
    r.spec.params.spot = true;
    r.spec.params.coneDeg = 30.0f;
    r.spec.params.softness = 0.5f;
    r.dir[0] = 0.0f;
    r.dir[1] = -2.0f;
    r.dir[2] = 0.0f;
    REQUIRE(FilmFrameLight(r, 0.0, cam, f));
    CHECK(f.cone);
    CHECK(f.coneOuterCos == Approx(std::cos(30.0f * 0.01745329252f)));
    CHECK(f.coneInnerCos == Approx(std::cos(15.0f * 0.01745329252f)));
    CHECK(f.dir[1] == Approx(-1.0f));
    // a hard edge still has two distinct cosines
    r.spec.params.softness = 0.0f;
    REQUIRE(FilmFrameLight(r, 0.0, cam, f));
    CHECK(f.coneInnerCos > f.coneOuterCos);
    // off or dark: nothing
    r.spec.params.on = false;
    CHECK_FALSE(FilmFrameLight(r, 0.0, cam, f));
    r.spec.params.on = true;
    r.spec.params.intensity = 0.0f;
    CHECK_FALSE(FilmFrameLight(r, 0.0, cam, f));
}

TEST_CASE("Film lights: the packed cone and the shaders agree", "[Graphics][FilmLights][Shaders]")
{
    FrameLight point;
    point.hdr = true;
    point.kind = FrameLightKind::Combat;
    point.diffuse[0] = 1.0f;
    FrameLight spot = point;
    spot.cone = true;
    spot.coneOuterCos = 0.8f;
    spot.coneInnerCos = 0.95f;
    spot.dir[0] = 0.0f;
    spot.dir[1] = -1.0f;
    spot.dir[2] = 0.0f;
    std::vector<float> t;
    PackFrameLights({point, spot}, t);
    // a combat light without a cone packs as before: w 0, kind in texel 3
    CHECK(t[11] == 0.0f);
    CHECK(t[15] == static_cast<float>(FrameLightKind::Combat));
    const float* b = t.data() + kTexelsPerLight * 4;
    CHECK(b[11] == Approx(2.8f));
    CHECK(b[15] == Approx(8.95f));
    CHECK(b[13] == -1.0f);
    // never a physical kind (lamps 1, headlights 2)
    CHECK(b[15] > 2.5f);
    CHECK(b[7] == 2.0f); // still an HDR entry

    namespace gl = Poseidon::gl33lighting;
    const std::string lights = gl::RemasterFragmentPiece(gl::FragmentPiece::Lights);
    CHECK(lights.find("cone = smoothstep(ext.w - 2.0, beam.w - 8.0, dot(-l, beam.xyz));") != std::string::npos);
    CHECK(lights.find("if (nl <= 0.0 || cone <= 0.0) continue;") != std::string::npos);
    CHECK(lights.find("if (ext.w > 0.5) eg *= smoothstep(ext.w - 2.0, beam.w - 8.0, dot(-toG * invG, beam.xyz));") !=
          std::string::npos);
    const std::string surface = gl::RemasterFragmentPiece(gl::FragmentPiece::Surface);
    CHECK(surface.find("win *= smoothstep(ext.w - 2.0, beam.w - 8.0, dot(-L, beam.xyz));") != std::string::npos);
}

TEST_CASE("Film lights: a battle's lights never take a film light's place", "[Graphics][FilmLights][CombatLights]")
{
    // 3 film lights among 80 combat candidates (fires, flares, bursts), cap 64
    const int n = 83;
    std::vector<CombatLightKind> kinds(n, CombatLightKind::Explosion);
    bool film[n] = {};
    for (int i = 0; i < 30; ++i)
        kinds[static_cast<size_t>(i)] = CombatLightKind::Wildfire;
    for (int i = 30; i < 66; ++i)
        kinds[static_cast<size_t>(i)] = CombatLightKind::Flare;
    film[5] = film[40] = film[82] = true; // anywhere in the score order
    const std::vector<int> keep = KeepFrameCombatLights(film, kinds.data(), n, kMaxCombatFrameLights);
    REQUIRE(static_cast<int>(keep.size()) == kMaxCombatFrameLights);
    // the film lights lead, in their order
    CHECK(keep[0] == 5);
    CHECK(keep[1] == 40);
    CHECK(keep[2] == 82);
    // then the steady lights (64 - 3 = 61 slots, 64 steady candidates: the strongest 61), no burst
    int steady = 0;
    for (size_t i = 3; i < keep.size(); ++i)
    {
        CHECK_FALSE(film[keep[i]]);
        CHECK(CombatLightIsSteady(kinds[static_cast<size_t>(keep[i])]));
        ++steady;
    }
    CHECK(steady == 61);

    // with no film light it keeps exactly what KeepCombatLights keeps
    bool none[n] = {};
    const std::vector<int> a = KeepFrameCombatLights(none, kinds.data(), n, kMaxCombatFrameLights);
    const std::vector<int> b = KeepCombatLights(kinds.data(), n, kMaxCombatFrameLights);
    CHECK(a == b);
    // and everything when everything fits
    const std::vector<int> all = KeepFrameCombatLights(none, kinds.data(), 10, kMaxCombatFrameLights);
    REQUIRE(all.size() == 10u);
    for (int i = 0; i < 10; ++i)
        CHECK(all[static_cast<size_t>(i)] == i);
    // the film class never exceeds the cap
    std::vector<CombatLightKind> k2(20, CombatLightKind::Fire);
    bool f2[20];
    for (bool& v : f2)
        v = true;
    CHECK(KeepFrameCombatLights(f2, k2.data(), 20, 8).size() == 8u);
    // and kMaxFilmLights leaves the battle most of the frame
    CHECK(kMaxFilmLights <= kMaxCombatFrameLights / 4);
}

TEST_CASE("Film lights: a shadow-casting film light takes a mask channel at once, paused too", "[Graphics][FilmLights]")
{
    // four strong fires hold the channels; a weak, far film light that casts a shadow arrives while the
    // capture is paused (dt 0: the hysteresis never runs)
    ShadowSelection sel;
    std::vector<ShadowCandidate> c = {{1, 5000.0f}, {2, 4000.0f}, {3, 3000.0f}, {4, 2000.0f}};
    UpdateShadowSelection(sel, c.data(), static_cast<int>(c.size()), 0.0f);
    const float tiny = 0.0005f;
    CHECK(FilmShadowScore(tiny) > 1.0e17f);
    CHECK(FilmShadowScore(2.0f * tiny) > FilmShadowScore(tiny));
    c.push_back({7u | kFilmShadowIdBit, FilmShadowScore(tiny)});
    int channel[5];
    CHECK(ReserveFilmShadowChannels(sel, c.data(), static_cast<int>(c.size())) == 1);
    UpdateShadowSelection(sel, c.data(), static_cast<int>(c.size()), 0.0f, kMaxShadowedCombatLights, channel);
    CHECK(channel[4] >= 0);
    CHECK(channel[3] == -1); // the weakest fire gave way
    CHECK(channel[0] >= 0);
    // next frame: held, nothing more is freed, and it keeps its channel
    CHECK(ReserveFilmShadowChannels(sel, c.data(), static_cast<int>(c.size())) == 0);
    int again[5];
    UpdateShadowSelection(sel, c.data(), static_cast<int>(c.size()), 0.0f, kMaxShadowedCombatLights, again);
    CHECK(again[4] == channel[4]);
    // a free channel: nothing is evicted, it takes the free one
    ShadowSelection fresh;
    std::vector<ShadowCandidate> d = {{1, 50.0f}, {7u | kFilmShadowIdBit, FilmShadowScore(tiny)}};
    UpdateShadowSelection(fresh, d.data(), 1, 0.0f, 2);
    CHECK(ReserveFilmShadowChannels(fresh, d.data(), 2, 2) == 0);
    int ch2[2];
    UpdateShadowSelection(fresh, d.data(), 2, 0.0f, 2, ch2);
    CHECK(ch2[1] >= 0);
    CHECK(ch2[0] >= 0);
    // with one slot (lamp shadows hold the rest) the film light still gets it
    ShadowSelection one;
    UpdateShadowSelection(one, d.data(), 1, 0.0f, 1);
    CHECK(ReserveFilmShadowChannels(one, d.data(), 2, 1) == 1);
    UpdateShadowSelection(one, d.data(), 2, 0.0f, 1, ch2);
    CHECK(ch2[1] == 0);
    CHECK(ch2[0] == -1);
    // a film light that casts no shadow (score 0) evicts nothing
    ShadowSelection keep;
    std::vector<ShadowCandidate> e = {{1, 50.0f}, {9u | kFilmShadowIdBit, 0.0f}};
    UpdateShadowSelection(keep, e.data(), 1, 0.0f, 1);
    CHECK(ReserveFilmShadowChannels(keep, e.data(), 2, 1) == 0);
}

TEST_CASE("Film lights: two film casters at once take two channels the same frame", "[Graphics][FilmLights]")
{
    // channels: A (its light is gone this frame), B, C, D live fires; F1 and F2 arrive together, paused
    ShadowSelection sel;
    std::vector<ShadowCandidate> start = {{1, 10.0f}, {2, 5000.0f}, {3, 4000.0f}, {4, 3000.0f}};
    UpdateShadowSelection(sel, start.data(), 4, 0.0f);
    std::vector<ShadowCandidate> c = {{2, 5000.0f},
                                      {3, 4000.0f},
                                      {4, 3000.0f},
                                      {11u | kFilmShadowIdBit, FilmShadowScore(0.01f)},
                                      {12u | kFilmShadowIdBit, FilmShadowScore(0.02f)}};
    CHECK(ReserveFilmShadowChannels(sel, c.data(), 5) == 1); // only one live fire gives way: A's channel is free
    int ch[5];
    UpdateShadowSelection(sel, c.data(), 5, 0.0f, kMaxShadowedCombatLights, ch);
    CHECK(ch[3] >= 0);
    CHECK(ch[4] >= 0);
    CHECK(ch[2] == -1); // the weakest live fire
    CHECK(ch[0] >= 0);
    CHECK(ch[1] >= 0);
}

TEST_CASE("Film lights: a running fade survives moves, new targets apply", "[Graphics][FilmLights]")
{
    FilmLightSet set;
    FilmLightSpec s;
    s.params.intensity = 0.0f;
    const std::uint32_t id = set.Create(s);
    FilmLightSpec t = s;
    t.params.intensity = 8.0f;
    REQUIRE(set.Set(id, t, 2.0f, 10.0));
    // moved each frame (same targets, no fade): the fade runs on
    FilmLightSpec moved = t;
    moved.anchor.pos[0] = 12.0f;
    REQUIRE(set.Set(id, moved, 0.0f, 10.5));
    float v, rgb[3], sz;
    FilmCurrentValues(*set.Find(id), 11.0, v, rgb, sz);
    CHECK(v == Approx(4.0f));
    CHECK(set.Find(id)->spec.anchor.pos[0] == 12.0f);
    // a new target without a fade applies at once
    FilmLightSpec cut = moved;
    cut.params.intensity = 1.0f;
    REQUIRE(set.Set(id, cut, 0.0f, 11.0));
    FilmCurrentValues(*set.Find(id), 11.0, v, rgb, sz);
    CHECK(v == Approx(1.0f));
}

TEST_CASE("Film lights: the backend and the commands keep the contracts", "[Graphics][FilmLights]")
{
    const std::string combat = ReadTextFile(EngineDir() / "PoseidonGL33" / "EngineGL33_PostCombat.cpp");
    REQUIRE(!combat.empty());
    // film lights are gathered only when there are some, never scatter in the air, lead the list
    CHECK(combat.find("if (!fl::GFilmLights().Empty())") != std::string::npos);
    CHECK(combat.find("        if (cd.film)\n            continue;") != std::string::npos);
    CHECK(combat.find("fl::KeepFrameCombatLights(") != std::string::npos);
    CHECK(combat.find("    if (filmCount > 0)\n        for (const Candidate& cd : cands)\n            if (cd.film)") !=
          std::string::npos);
    const std::string lighting = ReadTextFile(EngineDir() / "PoseidonGL33" / "EngineGL33_Lighting.cpp");
    REQUIRE(!lighting.empty());
    CHECK(lighting.find("fl::ResolveFilmLights();") != std::string::npos);
    const std::string cmds =
        ReadTextFile(EngineDir() / "Poseidon" / "Game" / "Commands" / "GameStateExtFilmLights.cpp");
    REQUIRE(!cmds.empty());
    for (const char* verb : {"\"filmLightCreate\"", "\"filmLightSet\"", "\"filmLightAttach\"", "\"filmLightDelete\"",
                             "\"filmLightClear\"", "\"filmLightCount\"", "\"filmLightInfo\"", "\"filmLightMeter\""})
        CHECK(cmds.find(verb) != std::string::npos);
    const std::string audio =
        ReadTextFile(EngineDir() / "Poseidon" / "Game" / "Commands" / "GameStateExtTestAudio.cpp");
    CHECK(audio.find("    EnsureGameStateExtFilmLightsLinked();") != std::string::npos);
    const std::string init = ReadTextFile(EngineDir() / "Poseidon" / "World" / "WorldInit.cpp");
    CHECK(init.find("lighting::GFilmLights().Clear();") != std::string::npos);
}
