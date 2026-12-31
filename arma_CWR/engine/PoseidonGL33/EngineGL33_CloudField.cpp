// The cloud field: volumetric clouds that stand in the world, over the whole
// sky and in every weather, in place of the first volumetric clouds' cover
// read from the painted sky (EngineGL33_XpClouds.cpp, which hands over to this
// file). POSEIDON_XP_CLOUDS_FIELD=0 gives those clouds back,
// POSEIDON_XP_CLOUDS=0 the painted sky.
//
// Where the clouds stand comes from a tiling map of the ground
// (Graphics/Remaster/CloudField.hpp) cut at the weather's cover: one minus the
// sky-through, the number the light rig dims the sun by. It drifts with the
// sky clouds' position (Landscape::CloudsPosition), so triPinCloudDrift holds
// it still. Each cloud is a dome over its patch of the map, pushed out and in
// by a billow noise, with fine bumps cut into its edge; as the sky closes the
// domes flatten into one layer with a sagging base.
//
// The light: the sun through five growing steps of cloud, in four shares (a
// sharp lobe round the sun, a soft one, the light scattered many times, the
// light diffused through the whole cloud); the sun's colour at the base and at
// the tops, each through its own air, so the tops stay gold while the bases
// turn red; the glow along the sun's horizon, which lights them from below at
// dusk; the sky from above through the cloud, the ground's light from below.
// The fine bumps light and shade themselves.
//
// Far above stands thin ice cloud, one sheet at 8 km: combed fibres here,
// fields of ripples there (POSEIDON_XP_CLOUDS_HIGH=0 clears it).
//
// At night, with the sky table gone, the moon takes the sun's place and the
// clouds stay: silver round the moon, dark against the stars, which they hide
// (POSEIDON_XP_CLOUDS_NIGHT=0 leaves the original night sky).
//
// Before the dome draws, for the part of the picture that shows sky only (none
// under the map or looking at the ground): the march of one pixel in nine, its
// rays going round the pixels of each 3x3 block from frame to frame (one in 16
// on the low quality; POSEIDON_XP_CLOUDS_BLOCK=2: one in four); each block's
// neighbourhood; and a resolve at the full size that puts those together over
// time (the history follows the cloud layer as the camera moves and is held to
// this frame's neighbourhood). Whatever the view, the shadow map the world
// reads (domeCloudCover) is drawn a strip at a time, from the same density.
// Past its reach the shadow is the field's mean cover.
//
// The settings choose the quality (the Low, Medium and High presets; kQuality)
// and whether these clouds are drawn at all or the painted sky
// (SetCloudOptions).

#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>
#include <PoseidonGL33/EngineGL33_PostPass.hpp>
#include <PoseidonGL33/GL33BindCache.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Foundation/Common/GamePaths.hpp>
#include <Poseidon/Graphics/Core/GLBlendState.hpp>
#include <Poseidon/Graphics/Core/GLDepthStencilState.hpp>
#include <Poseidon/Graphics/Core/GLPipelineState.hpp>
#include <Poseidon/Graphics/Remaster/Atmosphere.hpp>
#include <Poseidon/Graphics/Remaster/CloudField.hpp>
#include <Poseidon/World/Entities/Vehicles/Transport.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/World/Scene/Camera/Camera.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/World/World.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace Poseidon::gl33lighting;
namespace rm = Poseidon::remaster;

namespace
{

// The look's numbers (env overrides for look iterations; see Knobs).
constexpr float kBase = 1300.0f;   // cloud base (m ASL)
constexpr float kThick = 1700.0f;  // the slab the clouds stand in (m)
constexpr float kSigma = 0.045f;   // extinction at density 1 (1/m)
constexpr float kHaze = 32000.0f;  // m
constexpr float kBillow = 0.85f;   // how far the billows push the sides
constexpr float kDetail = 0.24f;   // how deep the fine bumps cut
constexpr float kHigh = 0.45f;     // the thin high cloud
constexpr float kSunGain = 0.9f;   // the sun on the clouds
constexpr float kSkyGain = 0.8f;   // the sky on the clouds
constexpr float kNightAir = 0.6f;  // the night sky's own light over the original's (skyNightField holds the same)
constexpr float kNightDusk = 9.0f; // the dusk's last band over the night sky's own light (skyNightField holds the same)
constexpr float kMoonGain = 4.5f;  // the moon on the clouds
constexpr float kNightSky = 1.7f;  // the night sky on the clouds
constexpr float kDeckEv = -0.9f;   // EV the camera takes off under a closed layer
constexpr float kStormEv = -0.4f;  // ... and in a storm on top
constexpr float kShadowSeconds = 0.7f;         // a shade on the ground comes in and goes over about this long
constexpr float kFresh[2] = {0.25f, 0.3f};     // a newly marched pixel's share in the resolve
constexpr float kBetween[2] = {0.04f, 0.025f}; // the others' (one pixel in 9 marched, in 16)
constexpr float kShadowSize = 14000.0f;        // m the shadow map covers (it wraps)
constexpr int kShadowSteps = 12;
// Where the last picture was flat (a spread under kFlat) only this share of the
// tiles is marched again a frame; and this share looks for new clouds all the
// way where the others start at the cloud they know (cfTakeOver, cfKnown).
constexpr float kAgain = 0.2f, kFlat = 0.08f, kLook = 0.125f;
constexpr float kAgainShut = 0.1f; // kAgain under a closed layer, which is flat nearly all over
// Lighter marches, where the eye does not see it. By night (from the sun at
// kDarkFrom degrees, when its light has left the clouds and the moon's has not
// come) the light is dim and flat; from the air the whole picture is marched,
// not only the sky, and a ray that starts beside a cloud needs its many small
// steps there and others for the clouds far behind it. {rush, fine bumps to (m), share marched again, how flat a block
// is let be}
constexpr float kDarkFrom = -6.5f;
constexpr int kNightSteps = 32, kAirSteps = 2; // the most steps on the ground by night; times the quality's in the air
// What the last march saw holds for this frame only while the nearest cloud there
// can be moved less than a block across the picture by the camera's way: from
// kNearFrom blocks a frame on more is marched again, from kNearFull on all of it.
constexpr float kNearFrom = 0.4f, kNearFull = 1.2f;
constexpr float kNearest = 30.0f; // m, in the clouds' own heights
struct LightMarch
{
    float rush, bumpsTo, again, flat;
};
constexpr LightMarch kNightMarch{0.7f, 6000.0f, 0.08f, 0.14f}, kAirMarch{0.6f, 8000.0f, 0.08f, 0.1f};
constexpr float kSkyMargin = 0.02f;    // rad under the dome's cut that are still marched (the sun's disc reads them)
constexpr float kMarchAngle = 0.0025f; // rad, a marched pixel's angle in a plain 1080p view (CloudQuality::bumpsTo)
constexpr float kBumpsEnd = 60.0f;     // m, the footprint whose mean the fine bumps are, whatever the quality
// A flying camera (CloudsOverWorld): from this height over the sea the sky under
// the horizon and the clouds over the land come in, full at the second, and
// only as high over the ground as no one stands.
constexpr float kFlyFrom = 700.0f, kFlyFull = 1100.0f;
constexpr float kFlyGroundFrom = 30.0f, kFlyGroundFull = 120.0f;
// The most of a cloud that lies over an aircraft or a vehicle: the AI sees
// through clouds (World/AI never asks them), so a player must too. 1 would hide
// them as it hides the land; then the AI's sight has to ask the clouds as well.
constexpr float kCloudOverCraft = 0.15f;
// The clouds' light in the goggles, in shares of their clear sky.
constexpr float kGogglesKey = 2.2f, kGogglesSky = 0.9f;
constexpr int kMostCraft = 32; // the nearest ones (kCloudAirHead)
// Past the bind cache's units: bound raw, for these passes only, and emptied after
// them. So on units nothing else holds a texture on: 17 to 26 are the resolve's,
// the flames', the burnt ground's, the soft particles', the impostors' and the
// translucent fog's (EngineGL33_Lighting.hpp, EngineGL33_Impostor.cpp).
constexpr int kDetailUnit = 27, kFieldUnit = 28, kMeanUnit = 29, kLastFarUnit = 30, kCellsUnit = 31, kPatchUnit = 32;
static_assert(kDetailUnit > kTransFogUnit && kPatchUnit < 48, "units of the world's programs, or past GL 3.3's");
constexpr GLsizeiptr kUploadBytes = 1 << 20; // of the noise a frame, at the first use

// What the quality preset sets (LookOptions::cloudQuality).
struct CloudQuality
{
    int block;       // one pixel of each block x block is marched a frame
    float size;      // the clouds' picture, a share of the window's width
    int steps, suns; // the march's most steps, its sun samples
    float rush;      // how fast a long walk's strides grow
    int shadowRes;   // the shadow map's texels per side
    float bumpsTo;   // m, how far off the fine bumps are drawn
};
constexpr CloudQuality kQuality[3] = {
    {4, 1.0f, 48, 3, 0.6f, 256, 4000.0f},
    {4, 1.0f, 48, 4, 0.4f, 512, 15000.0f},
    {3, 1.0f, 48, 5, 0.3f, 512, 1.0e6f},
};

float EnvFloat(const char* name, float fallback)
{
    const char* v = std::getenv(name);
    if (!v || !*v)
        return fallback;
    char* end = nullptr;
    const float f = std::strtof(v, &end);
    return end != v && std::isfinite(f) ? f : fallback;
}

// The environment's overrides, read once.
struct Knobs
{
    float base = EnvFloat("POSEIDON_XP_CLOUDS_BASE", kBase);
    float thick = EnvFloat("POSEIDON_XP_CLOUDS_THICK", kThick);
    float sigma = EnvFloat("POSEIDON_XP_CLOUDS_SIGMA", kSigma);
    float haze = EnvFloat("POSEIDON_XP_CLOUDS_HAZE", kHaze);
    float billow = EnvFloat("POSEIDON_XP_CLOUDS_BILLOW", kBillow);
    float detail = EnvFloat("POSEIDON_XP_CLOUDS_DETAIL", kDetail);
    float high = EnvFloat("POSEIDON_XP_CLOUDS_HIGH", kHigh);
    float sun = EnvFloat("POSEIDON_XP_CLOUDS_SUN", kSunGain);
    float sky = EnvFloat("POSEIDON_XP_CLOUDS_SKY", kSkyGain);
    float moon = EnvFloat("POSEIDON_XP_CLOUDS_MOON", kMoonGain);
    float nightSky = EnvFloat("POSEIDON_XP_CLOUDS_NIGHT_SKY", kNightSky);
    float ev = EnvFloat("POSEIDON_XP_CLOUDS_EV", kDeckEv);
    float shadowSeconds = EnvFloat("POSEIDON_XP_CLOUDS_SHADOW_SECONDS", kShadowSeconds);
    float fresh = EnvFloat("POSEIDON_XP_CLOUDS_FRESH", 0.0f);
    float between = EnvFloat("POSEIDON_XP_CLOUDS_BETWEEN", 0.0f);
    float block = EnvFloat("POSEIDON_XP_CLOUDS_BLOCK", 0.0f);      // 0: the quality's
    float quality = EnvFloat("POSEIDON_XP_CLOUDS_QUALITY", -1.0f); // below 0: the preset's
    float size = EnvFloat("POSEIDON_XP_CLOUDS_SIZE", 0.0f);        // 0: the quality's
    float again = EnvFloat("POSEIDON_XP_CLOUDS_AGAIN", 0.0f); // the share of the flat blocks marched anew (0: kAgain)
    float look = EnvFloat("POSEIDON_XP_CLOUDS_LOOK", 0.0f);   // ... and of the tiles that look all the way (0: kLook)
    bool night = EnvFloat("POSEIDON_XP_CLOUDS_NIGHT", 1.0f) > 0.0f;
};

const Knobs& Knob()
{
    static const Knobs knobs;
    return knobs;
}

// ---- The noise, built on a worker with its mip levels --------------------------
struct NoiseLevel
{
    int n = 0;
    std::vector<std::uint8_t> bytes;
};

struct NoiseImage
{
    GLenum target = 0;
    GLint internal = 0;
    GLenum format = 0, type = 0;
    int texel = 0; // bytes
    std::vector<NoiseLevel> levels;
};

enum NoiseId
{
    NoiseField,
    NoiseShape,
    NoiseDetail,
    NoiseCells, // the field's first and third channel
    NoisePatch, // ... its second
    NNoises
};

struct Noise
{
    NoiseImage image[NNoises];
};

// Some channels of a four-channel picture.
std::vector<std::uint16_t> Channels(const std::vector<std::uint16_t>& from, std::initializer_list<int> which)
{
    std::vector<std::uint16_t> to;
    to.reserve(from.size() / 4 * which.size());
    for (size_t i = 0; i + 3 < from.size(); i += 4)
        for (const int c : which)
            to.push_back(from[i + static_cast<size_t>(c)]);
    return to;
}

// Half the size each way, the mean of 4 or 8 texels (glGenerateMipmap's box).
template <class T>
std::vector<T> HalfSize(const std::vector<T>& from, int n, int channels, bool cube)
{
    const int m = n / 2, depth = cube ? m : 1, zs = cube ? 2 : 1;
    const std::uint32_t count = cube ? 8u : 4u;
    std::vector<T> to(static_cast<size_t>(m) * m * depth * channels);
    for (int z = 0; z < depth; ++z)
        for (int y = 0; y < m; ++y)
            for (int x = 0; x < m; ++x)
                for (int c = 0; c < channels; ++c)
                {
                    std::uint32_t sum = count / 2;
                    for (int k = 0; k < zs; ++k)
                        for (int j = 0; j < 2; ++j)
                            for (int i = 0; i < 2; ++i)
                                sum += from[((static_cast<size_t>(z * zs + k) * n + (y * 2 + j)) * n + (x * 2 + i)) *
                                                channels +
                                            c];
                    to[((static_cast<size_t>(z) * m + y) * m + x) * channels + c] = static_cast<T>(sum / count);
                }
    return to;
}

template <class T>
NoiseImage MakeImage(std::vector<T> data, int n, int channels, GLenum target, GLint internal, GLenum format,
                     GLenum type)
{
    NoiseImage image;
    image.target = target;
    image.internal = internal;
    image.format = format;
    image.type = type;
    image.texel = channels * static_cast<int>(sizeof(T));
    for (;;)
    {
        NoiseLevel level;
        level.n = n;
        level.bytes.resize(data.size() * sizeof(T));
        std::memcpy(level.bytes.data(), data.data(), level.bytes.size());
        image.levels.push_back(std::move(level));
        if (n == 1)
            return image;
        data = HalfSize(data, n, channels, target == GL_TEXTURE_3D);
        n /= 2;
    }
}

Noise BuildNoise()
{
    Noise noise;
    std::vector<std::uint16_t> field = rm::BuildCloudField(rm::kCloudFieldSize, 1985);
    noise.image[NoiseCells] =
        MakeImage(Channels(field, {0, 2}), rm::kCloudFieldSize, 2, GL_TEXTURE_2D, GL_RG16, GL_RG, GL_UNSIGNED_SHORT);
    noise.image[NoisePatch] =
        MakeImage(Channels(field, {1}), rm::kCloudFieldSize, 1, GL_TEXTURE_2D, GL_R16, GL_RED, GL_UNSIGNED_SHORT);
    noise.image[NoiseField] =
        MakeImage(std::move(field), rm::kCloudFieldSize, 4, GL_TEXTURE_2D, GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT);
    noise.image[NoiseShape] = MakeImage(rm::BuildCloudShapeNoise(rm::kCloudShapeSize, 7), rm::kCloudShapeSize, 2,
                                        GL_TEXTURE_3D, GL_RG8, GL_RG, GL_UNSIGNED_BYTE);
    noise.image[NoiseDetail] = MakeImage(rm::BuildCloudDetailNoise(rm::kCloudDetailSize, 19), rm::kCloudDetailSize, 1,
                                         GL_TEXTURE_3D, GL_R8, GL_RED, GL_UNSIGNED_BYTE);
    return noise;
}

// ---- The programs --------------------------------------------------------------
enum ProgramId
{
    ProgMarch,
    ProgResolve,
    ProgShadow,
    ProgStats,
    ProgAirMarch,
    ProgAir,
    ProgGoggles,
    NPrograms
};
const char* const kProgramNames[NPrograms] = {"psCloudFieldMarch",  "psCloudFieldResolve",  "psCloudFieldShadow",
                                              "psCloudFieldStats",  "psCloudFieldAirMarch", "psCloudFieldAir",
                                              "psCloudFieldGoggles"};

enum UniformId
{
    URight,
    UUp,
    UFwd,
    UGrid,
    ULayer,
    UWeather,
    UForm,
    UDrift,
    UBoil,
    USunLow,
    USunHigh,
    UKey,
    UNight,
    UCost,
    UShadow,
    UPrevRight,
    UPrevUp,
    UPrevFwd,
    UMove,
    UResolve,
    UAgain,
    UOld, // six: the cameras one and two rounds of the block's pixels ago
    NUniforms
};
const char* const kUniformNames[NUniforms] = {
    "cfRight",  "cfUp",      "cfFwd",     "cfGrid",    "cfLayer", "cfWeather", "cfForm",   "cfDrift",
    "cfBoil",   "cfSunLow",  "cfSunHigh", "cfKey",     "cfNight", "cfCost",    "cfShadow", "cfPrevRight",
    "cfPrevUp", "cfPrevFwd", "cfMove",    "cfResolve", "cfAgain", "cfOld"};

struct Program
{
    GLuint id = 0;
    GLint at[NUniforms] = {};
};

struct State
{
    std::future<Noise> building;              // on a worker, started with the sky table
    std::unique_ptr<Noise> noise;             // kept for a graphics reset
    int upImage = 0, upLevel = 0, upFrom = 0; // what of it is on the card
    int programsMs = 0;
    bool programsTried = false, ready = false, failed = false;
    Program prog[NPrograms];
    GLuint vao = 0;
    GLuint noiseTex[NNoises] = {}; // NoiseId
    // The march and how far off its clouds are (fragFar), this frame's and the last's.
    GLuint marchTex[2] = {0, 0}, farTex[2] = {0, 0}, marchFbo[2] = {0, 0};
    int marchCur = 0;
    GLuint statsTex[3] = {0, 0, 0}, statsFbo = 0;
    GLuint histTex[2] = {0, 0}, histFbo[2] = {0, 0};
    GLuint shadowTex = 0, shadowFbo = 0;
    int w = 0, h = 0, block = 0, shadowRes = 0, cur = 0;
    bool history = false, drawn = false, shadowDrawn = false;
    std::uint32_t drawnFrame = 0;
    unsigned marches = 0; // whole marches since the start (the turn through a block)
    float flying = 0.0f;  // how far this frame's camera flies (0 on foot .. 1)
    bool goggles = false; // the night-vision goggles' clouds are being made
    bool below = false;   // ... and the clouds reach under its horizon
    std::uint32_t airFrame = 0;
    float prev[3][3] = {};
    float prevCam[3] = {};
    float old[32][3][3] = {}; // the cameras of the last marches, a ring (two rounds of the largest block)
    unsigned olds = 0;        // how many of them the history goes back
    double prevPos = 0.0;
    std::uint32_t prevSeed = 0;
    float prevSunY = 0.0f, prevThrough = 0.0f, prevEye = 0.0f;
    float shadowShare = 0.0f;
    float shadowTime[rm::kCloudShadowStrips] = {}; // when each strip of the map was last drawn (simulation time, s)
    float shadowLast = 0.0f;                       // ... and the last of them
    bool shadowWhole = false;                      // the map holds a whole picture of this place
    int shadowNext = 0;
    float nightFog = 0.0f;   // the share of the night sky's colour in the fog
    float nightGlow[3] = {}; // ... and what that fog takes on toward the dusk (display)
};

State s_cf;

// What the settings ask for (SetCloudOptions); the environment wins.
bool s_wanted = true;
int s_quality = 2;

const CloudQuality& Quality()
{
    const int q = Knob().quality >= 0.0f ? static_cast<int>(Knob().quality) : s_quality;
    return kQuality[std::max(0, std::min(2, q))];
}

int Block()
{
    return Knob().block > 0.0f ? std::max(2, std::min(4, static_cast<int>(Knob().block + 0.5f))) : Quality().block;
}

const char* ProgramSource(int i, std::string& overridden)
{
    return LoadShaderOverride(kProgramNames[i], overridden) ? overridden.c_str() : CloudFieldShaderSource(i);
}

GLuint Compile(GLenum type, const char* src, const char* name)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOG_ERROR(Graphics, "GL33 cloud field: shader compile error [{}]: {}", name, log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

// The linked program (deleted, 0, when it is none).
GLuint Linked(GLuint p, const char* name)
{
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (ok)
        return p;
    if (name)
    {
        char log[2048];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        LOG_ERROR(Graphics, "GL33 cloud field: program link error [{}]: {}", name, log);
    }
    glDeleteProgram(p);
    return 0;
}

// Its samplers' units, its block and its uniforms' places.
void Prepare(Program& prog)
{
    const GLuint p = prog.id;
    if (!p)
        return;
    const GLuint lit = glGetUniformBlockIndex(p, "LitConstants");
    if (lit != GL_INVALID_INDEX)
        glUniformBlockBinding(p, lit, kLitBinding);
    glUseProgram(p);
    const std::pair<const char*, int> units[] = {{"cfShape", 0},
                                                 {"cfDetail", kDetailUnit},
                                                 {"cfField", kFieldUnit},
                                                 {"cfCells", kCellsUnit},
                                                 {"cfPatch", kPatchUnit},
                                                 {"skyLut", kSkyLutUnit},
                                                 {"cfCur", 0},
                                                 {"cfHist", kSeaNextFrameUnit},
                                                 {"cfSoft", kDetailUnit},
                                                 {"cfDev", kFieldUnit},
                                                 {"cfMean", kMeanUnit},
                                                 {"cfLast", kSeaNextFrameUnit},
                                                 {"cfSpread", kMeanUnit},
                                                 {"cfLastFar", kLastFarUnit},
                                                 {"colorTex", 0},
                                                 {"depthTex", 5},
                                                 {"xpClouds", kXpCloudsUnit},
                                                 {"cfFar", kDetailUnit}};
    for (const auto& u : units)
    {
        const GLint loc = glGetUniformLocation(p, u.first);
        if (loc >= 0)
            glUniform1i(loc, u.second);
    }
    for (int i = 0; i < NUniforms; ++i)
        prog.at[i] = glGetUniformLocation(p, kUniformNames[i]);
}

void Set(const Program& prog, UniformId u, float a, float b, float c, float d)
{
    if (prog.at[u] >= 0)
        glUniform4f(prog.at[u], a, b, c, d);
}

// ---- The programs' binaries between starts (as gl33_shaders.bin) ------------------
constexpr std::uint32_t kCacheMagic = 0x43444C43; // "CLDC"

std::string CachePath()
{
    return GamePaths::Instance().CacheDir() + "gl33_clouds.bin";
}

std::uint64_t SourcesHash()
{
    std::uint64_t h = 0xcbf29ce484222325ull;
    auto add = [&](const char* s)
    {
        for (; s && *s; ++s)
            h = (h ^ static_cast<std::uint8_t>(*s)) * 0x100000001b3ull;
        h = (h ^ 0xffu) * 0x100000001b3ull;
    };
    add(PostShaderSource(PostShader::Vertex));
    for (int i = 0; i < NPrograms; ++i)
    {
        std::string overridden;
        add(ProgramSource(i, overridden));
    }
    for (GLenum name : {GL_VENDOR, GL_RENDERER, GL_VERSION})
        add(reinterpret_cast<const char*>(glGetString(name)));
    return h;
}

bool LoadPrograms(std::uint64_t hash)
{
    std::ifstream f(CachePath(), std::ios::binary);
    std::uint32_t magic = 0;
    std::uint64_t had = 0;
    f.read(reinterpret_cast<char*>(&magic), 4);
    f.read(reinterpret_cast<char*>(&had), 8);
    if (!f || magic != kCacheMagic || had != hash)
        return false;
    for (Program& prog : s_cf.prog)
    {
        std::uint32_t head[2] = {0, 0}; // format, bytes
        f.read(reinterpret_cast<char*>(head), 8);
        if (!f || head[1] == 0 || head[1] > (16u << 20))
            return false;
        std::vector<char> blob(head[1]);
        f.read(blob.data(), head[1]);
        if (!f)
            return false;
        prog.id = glCreateProgram();
        glProgramBinary(prog.id, head[0], blob.data(), static_cast<GLsizei>(head[1]));
        prog.id = Linked(prog.id, nullptr); // (a new driver refuses it: built from the source again)
        if (!prog.id)
            return false;
    }
    return true;
}

void SavePrograms(std::uint64_t hash)
{
    std::vector<char> file(12);
    std::memcpy(file.data(), &kCacheMagic, 4);
    std::memcpy(file.data() + 4, &hash, 8);
    for (const Program& prog : s_cf.prog)
    {
        GLint length = 0;
        glGetProgramiv(prog.id, GL_PROGRAM_BINARY_LENGTH, &length);
        if (length <= 0)
            return;
        std::vector<char> blob(static_cast<size_t>(length));
        GLsizei written = 0;
        GLenum format = 0;
        glGetProgramBinary(prog.id, length, &written, &format, blob.data());
        if (written <= 0)
            return;
        const std::uint32_t head[2] = {format, static_cast<std::uint32_t>(written)};
        file.insert(file.end(), reinterpret_cast<const char*>(head), reinterpret_cast<const char*>(head) + 8);
        file.insert(file.end(), blob.begin(), blob.begin() + written);
    }
    std::error_code ec;
    std::filesystem::create_directories(GamePaths::Instance().CacheDir(), ec);
    std::ofstream f(CachePath(), std::ios::binary | std::ios::trunc);
    f.write(file.data(), static_cast<std::streamsize>(file.size()));
}

void DeletePrograms()
{
    for (Program& prog : s_cf.prog)
    {
        if (prog.id)
            glDeleteProgram(prog.id);
        prog.id = 0;
    }
}

int MsSince(std::chrono::steady_clock::time_point start)
{
    return static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
}

// Each program draws once, into a picture of a few pixels nobody sees: a driver
// finishes a program at its first draw, which otherwise falls into the frame
// that first flies, puts on goggles or sees a cloud.
void WarmPrograms()
{
    constexpr int kSide = 4, kPictures = 3;
    GLint fbo = 0, vao = 0, buffer = 0, active = 0, texture = 0, viewport[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_UNIFORM_BUFFER_BINDING, &buffer);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    glGetIntegerv(GL_VIEWPORT, viewport);
    const GLenum switches[] = {GL_BLEND, GL_CULL_FACE, GL_DEPTH_TEST, GL_SCISSOR_TEST, GL_STENCIL_TEST};
    bool on[std::size(switches)];
    for (size_t i = 0; i < std::size(switches); ++i)
    {
        on[i] = glIsEnabled(switches[i]) == GL_TRUE;
        glDisable(switches[i]);
    }
    glActiveTexture(EngineGL33::kUploadUnit);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
    GLuint tex[kPictures] = {}, target = 0, empty = 0;
    glGenTextures(kPictures, tex);
    glGenFramebuffers(1, &target);
    glGenVertexArrays(1, &empty);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target);
    const GLenum all[kPictures] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
    for (int i = 0; i < kPictures; ++i)
    {
        glBindTexture(GL_TEXTURE_2D, tex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, kSide, kSide, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, all[i], GL_TEXTURE_2D, tex[i], 0);
    }
    glDrawBuffers(kPictures, all);
    if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
    {
        glViewport(0, 0, kSide, kSide);
        glBindVertexArray(empty);
        for (const Program& prog : s_cf.prog)
        {
            if (!prog.id)
                continue;
            glUseProgram(prog.id);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glFlush();
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(fbo));
    glBindVertexArray(static_cast<GLuint>(vao));
    glBindBuffer(GL_UNIFORM_BUFFER, static_cast<GLuint>(buffer));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture));
    glActiveTexture(static_cast<GLenum>(active));
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    for (size_t i = 0; i < std::size(switches); ++i)
        if (on[i])
            glEnable(switches[i]);
    glDeleteFramebuffers(1, &target);
    glDeleteTextures(kPictures, tex);
    glDeleteVertexArrays(1, &empty);
}

// The programs, built with the engine's own (at start and after a reset), so
// that the first frame with a sky does not wait for the compiler.
void BuildPrograms()
{
    if (s_cf.programsTried)
        return;
    s_cf.programsTried = true;
    const auto start = std::chrono::steady_clock::now();
    // (Setting a new program's samplers binds it: the caller's goes back.)
    GLint program = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    const std::uint64_t hash = SourcesHash();
    const bool cached = LoadPrograms(hash);
    bool all = cached;
    if (!cached)
    {
        DeletePrograms();
        const GLuint vs = Compile(GL_VERTEX_SHADER, PostShaderSource(PostShader::Vertex), "vsPost");
        all = vs != 0;
        for (int i = 0; i < NPrograms && all; ++i)
        {
            std::string overridden;
            const GLuint fs = Compile(GL_FRAGMENT_SHADER, ProgramSource(i, overridden), kProgramNames[i]);
            if (fs)
            {
                const GLuint p = glCreateProgram();
                glProgramParameteri(p, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
                glAttachShader(p, vs);
                glAttachShader(p, fs);
                glLinkProgram(p);
                s_cf.prog[i].id = Linked(p, kProgramNames[i]);
                glDeleteShader(fs);
            }
            all = s_cf.prog[i].id != 0;
        }
        if (vs)
            glDeleteShader(vs);
        if (all)
            SavePrograms(hash);
    }
    for (Program& prog : s_cf.prog)
        Prepare(prog);
    if (all)
        WarmPrograms();
    glUseProgram(static_cast<GLuint>(program));
    s_cf.failed = !all;
    if (!all)
        LOG_ERROR(Graphics, "GL33 cloud field: programs failed; the painted clouds stay");
    else
        LOG_INFO(Graphics, "GL33 cloud field: programs {}, {} ms", cached ? "from the cache" : "built", MsSince(start));
}

// POSEIDON_XP_CLOUDS_WATCH=<ms>: logs every frame whose cloud code held the
// CPU for longer, and the mean of each 600 (a stall in here, or not in here).
struct CpuWatch
{
    std::chrono::steady_clock::time_point start, last;
    float longest = 0.0f;
    const char* where = "";
    CpuWatch()
    {
        if (FromMs() > 0.0f)
            start = last = std::chrono::steady_clock::now();
    }
    // The end of a part; the longest one is named in the log.
    void Mark(const char* part)
    {
        if (FromMs() <= 0.0f)
            return;
        const auto now = std::chrono::steady_clock::now();
        const float ms = std::chrono::duration<float, std::milli>(now - last).count();
        last = now;
        if (ms > longest)
        {
            longest = ms;
            where = part;
        }
    }
    ~CpuWatch()
    {
        if (FromMs() <= 0.0f)
            return;
        static double sum = 0.0;
        static int frames = 0;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        if (ms > FromMs())
            LOG_INFO(Graphics, "GL33 cloud field: {:.2f} ms of CPU in one frame, {:.2f} of it {}", ms, longest, where);
        sum += ms;
        if (++frames < 600)
            return;
        LOG_INFO(Graphics, "GL33 cloud field: mean {:.3f} ms of CPU a frame", sum / frames);
        sum = 0.0;
        frames = 0;
    }
    static float FromMs()
    {
        static const float ms = EnvFloat("POSEIDON_XP_CLOUDS_WATCH", 0.0f);
        return ms;
    }
};

// POSEIDON_XP_CLOUDS_PARTS=1: the graphics card's time for each of the clouds'
// passes in the log, of every 240 frames the median and the lowest tenth's end (a
// card that waits for the CPU between two passes counts that wait as theirs).
enum Part
{
    PartMarch,
    PartShadow,
    PartStats,
    PartResolve,
    PartAir,
    PartCount
};

struct GpuParts
{
    static constexpr int kSlots = 6;
    GLuint query[kSlots][PartCount * 2] = {};
    unsigned drawn[kSlots] = {}; // bit: the part was drawn in this slot's frame
    static constexpr int kFrames = 240;
    float ms[PartCount][kFrames] = {};
    int frames = 0, late = 0, slot = 0;

    static bool On()
    {
        static const bool on = EnvFloat("POSEIDON_XP_CLOUDS_PARTS", 0.0f) > 0.0f;
        return on;
    }
    // A new frame: the oldest slot's times are read (never waited for).
    void Frame(float sunDeg, float height)
    {
        if (!On())
            return;
        if (!query[0][0])
            glGenQueries(kSlots * PartCount * 2, &query[0][0]);
        slot = (slot + 1) % kSlots;
        GLuint64 times[PartCount * 2] = {};
        bool ready = true;
        for (int i = 0; i < PartCount * 2; ++i)
        {
            if (!((drawn[slot] >> (i / 2)) & 1u))
                continue;
            GLint there = 0;
            glGetQueryObjectiv(query[slot][i], GL_QUERY_RESULT_AVAILABLE, &there);
            ready = ready && there;
            if (there)
                glGetQueryObjectui64v(query[slot][i], GL_QUERY_RESULT, &times[i]);
        }
        drawn[slot] = 0;
        if (!ready)
        {
            ++late;
            return;
        }
        for (int i = 0; i < PartCount; ++i)
            ms[i][frames] = static_cast<float>(static_cast<double>(times[i * 2 + 1] - times[i * 2]) * 1e-6);
        if (++frames < kFrames)
            return;
        float mid[PartCount], low[PartCount];
        for (int i = 0; i < PartCount; ++i)
        {
            std::sort(std::begin(ms[i]), std::end(ms[i]));
            mid[i] = ms[i][kFrames / 2];
            low[i] = ms[i][kFrames / 10];
        }
        LOG_INFO(
            Graphics,
            "GL33 cloud field parts: march {:.3f} shadow {:.3f} stats {:.3f} resolve {:.3f} air {:.3f} ms, low {:.3f} "
            "{:.3f} {:.3f} {:.3f} {:.3f} (sun {:.1f} deg, eye {:.0f} m, {} late)",
            mid[PartMarch], mid[PartShadow], mid[PartStats], mid[PartResolve], mid[PartAir], low[PartMarch],
            low[PartShadow], low[PartStats], low[PartResolve], low[PartAir], sunDeg, height, late);
        frames = late = 0;
    }
    void Begin(Part part)
    {
        if (On() && query[0][0])
            glQueryCounter(query[slot][part * 2], GL_TIMESTAMP);
    }
    void End(Part part)
    {
        if (!On() || !query[0][0])
            return;
        glQueryCounter(query[slot][part * 2 + 1], GL_TIMESTAMP);
        drawn[slot] |= 1u << part;
    }
};
GpuParts s_parts;

void DeleteTex(GLuint& t)
{
    if (t)
    {
        Poseidon::GL33Bind::OnTexDeleted(t);
        glDeleteTextures(1, &t);
    }
    t = 0;
}

void DeleteFbo(GLuint& f)
{
    if (f)
        glDeleteFramebuffers(1, &f);
    f = 0;
}

void DestroyTargets()
{
    for (int i = 0; i < 2; ++i)
    {
        DeleteTex(s_cf.marchTex[i]);
        DeleteTex(s_cf.farTex[i]);
        DeleteFbo(s_cf.marchFbo[i]);
    }
    for (GLuint& t : s_cf.statsTex)
        DeleteTex(t);
    DeleteFbo(s_cf.statsFbo);
    for (int i = 0; i < 2; ++i)
    {
        DeleteTex(s_cf.histTex[i]);
        DeleteFbo(s_cf.histFbo[i]);
    }
    s_cf.w = s_cf.h = s_cf.block = 0;
    s_cf.history = false;
}

void DestroyShadow()
{
    DeleteTex(s_cf.shadowTex);
    DeleteFbo(s_cf.shadowFbo);
    s_cf.shadowRes = 0;
    s_cf.shadowWhole = s_cf.shadowDrawn = false;
}

// A half-float picture on the frame buffer (a new one when it is 0).
void AddPicture(GLuint& tex, GLuint& fbo, int attachment, int w, int h, GLint wrap)
{
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    if (!fbo)
        glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + attachment, GL_TEXTURE_2D, tex, 0);
}

// The bound frame buffer is whole; it starts as "no cloud" (nothing but the
// sky's part of it is drawn each frame).
bool Whole(int pictures)
{
    static const GLenum all[3] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
    glDrawBuffers(pictures, all);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        return false;
    const float clear[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    for (int i = 0; i < pictures; ++i)
        glClearBufferfv(GL_COLOR, i, clear);
    return true;
}

void StartNoise()
{
    if (!s_cf.noise && !s_cf.building.valid())
        s_cf.building = std::async(std::launch::async, BuildNoise);
}

// The next piece of the noise onto the card, at most kUploadBytes of it (or a
// texture's empty levels). True when all of it is there.
bool UploadNoise()
{
    const Noise& noise = *s_cf.noise;
    if (s_cf.upImage >= NNoises)
        return true;
    const NoiseImage& image = noise.image[s_cf.upImage];
    const bool cube = image.target == GL_TEXTURE_3D;
    GLuint& tex = s_cf.noiseTex[s_cf.upImage];
    Poseidon::GL33Bind::ActiveUnit(EngineGL33::kUploadUnit - GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    const int levels = static_cast<int>(image.levels.size());
    if (!tex)
    {
        glGenTextures(1, &tex);
        glBindTexture(image.target, tex);
        for (int i = 0; i < levels; ++i)
        {
            const int n = image.levels[i].n;
            if (cube)
                glTexImage3D(image.target, i, image.internal, n, n, n, 0, image.format, image.type, nullptr);
            else
                glTexImage2D(image.target, i, image.internal, n, n, 0, image.format, image.type, nullptr);
        }
        glTexParameteri(image.target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(image.target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(image.target, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(image.target, GL_TEXTURE_WRAP_T, GL_REPEAT);
        if (cube)
            glTexParameteri(image.target, GL_TEXTURE_WRAP_R, GL_REPEAT);
    }
    else
    {
        glBindTexture(image.target, tex);
        GLsizeiptr left = kUploadBytes;
        while (s_cf.upLevel < levels && left > 0)
        {
            // Whole slices of a cube, whole rows of a picture.
            const NoiseLevel& level = image.levels[s_cf.upLevel];
            const int n = level.n;
            const GLsizeiptr slice = static_cast<GLsizeiptr>(image.texel) * n * (cube ? n : 1);
            const int count =
                static_cast<int>(std::min<GLsizeiptr>(n - s_cf.upFrom, std::max<GLsizeiptr>(1, left / slice)));
            const void* data = level.bytes.data() + slice * s_cf.upFrom;
            if (cube)
                glTexSubImage3D(image.target, s_cf.upLevel, 0, 0, s_cf.upFrom, n, n, count, image.format, image.type,
                                data);
            else
                glTexSubImage2D(image.target, s_cf.upLevel, 0, s_cf.upFrom, n, count, image.format, image.type, data);
            left -= slice * count;
            s_cf.upFrom += count;
            if (s_cf.upFrom >= n)
            {
                s_cf.upFrom = 0;
                ++s_cf.upLevel;
            }
        }
        if (s_cf.upLevel >= levels)
        {
            ++s_cf.upImage;
            s_cf.upLevel = 0;
        }
    }
    glBindTexture(image.target, 0);
    Poseidon::GL33Bind::Invalidate();
    Poseidon::GL33Bind::ActiveUnit(0);
    return false;
}

// Everything but the targets: the noise goes to the card piece by piece, a
// piece a frame from the loading screen's frames on (PumpCloudField), and the
// painted sky stays until it is whole.
bool EnsureBuilt()
{
    if (s_cf.ready || s_cf.failed)
        return s_cf.ready && !s_cf.failed;
    BuildPrograms();
    if (s_cf.failed)
        return false;
    StartNoise();
    if (!s_cf.noise)
    {
        if (s_cf.building.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return false;
        s_cf.noise = std::make_unique<Noise>(s_cf.building.get());
    }
    if (!s_cf.vao)
        glGenVertexArrays(1, &s_cf.vao);
    if (!UploadNoise())
        return false;
    s_cf.ready = true;
    LOG_INFO(Graphics, "GL33 cloud field: on");
    return true;
}

void BindRaw(int unit, GLenum target, GLuint tex)
{
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(target, tex);
    glBindSampler(unit, 0);
}

struct Rect
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Empty() const { return x1 <= x0 || y1 <= y0; }
    // The same part of a picture `side` times smaller, grown by its neighbours.
    Rect Blocks(int side, int w, int h) const
    {
        return {std::max(0, x0 / side - 1), std::max(0, y0 / side - 1), std::min(w, (x1 + side - 1) / side + 1),
                std::min(h, (y1 + side - 1) / side + 1)};
    }
};

// The part of a w x h picture whose rays go up (or down by less than `margin`,
// rad): the box round the picture cut at the horizon. basis: the camera's
// right and up, scaled by the half angles' tangents, and forward.
Rect SkyPart(const float basis[3][3], int w, int h, float margin)
{
    const float a = basis[0][1], b = basis[1][1];
    const float c =
        basis[2][1] + margin * std::sqrt(1.0f + basis[0][0] * basis[0][0] + a * a + basis[0][2] * basis[0][2] +
                                         basis[1][0] * basis[1][0] + b * b + basis[1][2] * basis[1][2]);
    const float corner[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    float lo[2] = {2, 2}, hi[2] = {-2, -2};
    auto add = [&](float x, float y)
    {
        lo[0] = std::min(lo[0], x);
        hi[0] = std::max(hi[0], x);
        lo[1] = std::min(lo[1], y);
        hi[1] = std::max(hi[1], y);
    };
    for (int i = 0; i < 4; ++i)
    {
        const float *p = corner[i], *q = corner[(i + 1) & 3];
        const float fp = a * p[0] + b * p[1] + c, fq = a * q[0] + b * q[1] + c;
        if (fp >= 0.0f)
            add(p[0], p[1]);
        if ((fp >= 0.0f) != (fq >= 0.0f))
        {
            const float t = fp / (fp - fq);
            add(p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t);
        }
    }
    Rect r;
    if (hi[0] < lo[0] || hi[1] < lo[1])
        return r;
    r.x0 = std::max(0, static_cast<int>((lo[0] * 0.5f + 0.5f) * static_cast<float>(w)) - 1);
    r.y0 = std::max(0, static_cast<int>((lo[1] * 0.5f + 0.5f) * static_cast<float>(h)) - 1);
    r.x1 = std::min(w, static_cast<int>((hi[0] * 0.5f + 0.5f) * static_cast<float>(w)) + 2);
    r.y1 = std::min(h, static_cast<int>((hi[1] * 0.5f + 0.5f) * static_cast<float>(h)) + 2);
    return r;
}

// How far the march's dither steps on each frame, so that the visits of one
// pixel (every block x block frames) lie a golden section apart and the pixels
// of a block spread evenly between them.
double BlockStep(int block)
{
    return block == 4 ? (10.0 + 0.618034) / 16.0 : 0.618034;
}

// Which pixel of each block a frame's rays go through, far from the last ones.
void BlockTurn(int block, unsigned frame, int off[2])
{
    static const int k2[4][2] = {{0, 0}, {1, 1}, {1, 0}, {0, 1}};
    static const int k3[9][2] = {{1, 1}, {0, 0}, {2, 2}, {2, 0}, {0, 2}, {1, 0}, {1, 2}, {0, 1}, {2, 1}};
    static const int k4[16][2] = {{0, 0}, {2, 2}, {2, 0}, {0, 2}, {1, 1}, {3, 3}, {3, 1}, {1, 3},
                                  {1, 0}, {3, 2}, {3, 0}, {1, 2}, {0, 1}, {2, 3}, {2, 1}, {0, 3}};
    const unsigned i = frame % static_cast<unsigned>(block * block);
    const int* p = block == 2 ? k2[i] : (block == 3 ? k3[i] : k4[i]);
    off[0] = p[0];
    off[1] = p[1];
}

// The camera's axes, right and up scaled by the view's half width and height.
void CameraBasis(const Camera& camera, float to[3][3])
{
    Vector3 axes[3] = {camera.DirectionAside(), camera.DirectionUp(), camera.Direction()};
    const float scale[3] = {camera.Left(), camera.Top(), 1.0f};
    for (int i = 0; i < 3; ++i)
    {
        axes[i].Normalize();
        to[i][0] = axes[i].X() * scale[i];
        to[i][1] = axes[i].Y() * scale[i];
        to[i][2] = axes[i].Z() * scale[i];
    }
}

float FlyingShare(const Vector3& cam, const Landscape& land)
{
    if (cam.Y() <= kFlyFrom)
        return 0.0f;
    const float ground = cam.Y() - std::max(0.0f, land.SurfaceY(cam.X(), cam.Z()));
    return rm::SmoothStep(kFlyFrom, kFlyFull, cam.Y()) * rm::SmoothStep(kFlyGroundFrom, kFlyGroundFull, ground);
}

} // namespace

void EngineGL33::SetCloudOptions(bool wanted, int quality)
{
    s_quality = std::max(0, std::min(2, quality));
    if (s_wanted == wanted)
        return;
    s_wanted = wanted;
    if (!_glContext)
        return;
    if (wanted)
    {
        InitXpClouds();
        return;
    }
    // Off: the painted sky, and what the clouds held of the card goes back.
    DestroyTargets();
    DestroyShadow();
    s_cf.drawn = false;
}

bool EngineGL33::CloudsWanted()
{
    // The environment wins over the setting (POSEIDON_XP_CLOUDS 0: the painted
    // sky, for the identity gates; anything else: the clouds).
    static const int env = []
    {
        const char* v = std::getenv("POSEIDON_XP_CLOUDS");
        return v && *v ? (std::string(v) == "0" ? 0 : 1) : -1;
    }();
    return env >= 0 ? env == 1 : s_wanted;
}

bool EngineGL33::CloudFieldOn()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_CLOUDS_FIELD");
        return !(v && *v && std::string(v) == "0");
    }();
    return on && CloudsWanted();
}

bool EngineGL33::CloudFieldNightOn() const
{
    // (CameraWanted: the camera's last frame stays on record after a switch to
    // the original look, whose night keeps its own sky and fog.)
    return Knob().night && CloudFieldOn() && !s_cf.failed && _camera.frameOn && CameraWanted() &&
           rm::FeatureOn(_lighting.features, rm::Feature::Atmosphere);
}

void EngineGL33::NightFogColor()
{
    // The original night's fog keeps a dusk red that the sky over it has not
    // (skyNightField): its brightness stays, its hue becomes that sky's at the
    // horizon, as the sky table fades out. (The camera's state is the last
    // frame's here.)
    s_cf.nightFog = 0.0f;
    LightSun* sun = GScene ? GScene->MainLight() : nullptr;
    if (!sun || !s_cf.ready || !CloudFieldNightOn())
        return;
    const float sinSun = std::max(-1.0f, std::min(1.0f, -sun->Direction().Y()));
    const float sunDeg = std::asin(sinSun) * 57.29578f;
    const float night = 1.0f - rm::SkyDayFade(sunDeg);
    if (night <= 0.0f)
        return;
    const rm::Rgb lin = rm::ToLinear(rm::Rgb(_fogColor.R(), _fogColor.G(), _fogColor.B()));
    const float air = kNightAir * rm::Luminance(rm::Rgb(_lightRigSky.R(), _lightRigSky.G(), _lightRigSky.B()));
    const float lum = std::max(rm::Luminance(lin), air);
    const float blue[3] = {0.80f, 0.98f, 1.45f}; // skyNightField's horizon
    // ... and its last band of dusk: what is left of it away from the sun for
    // the whole picture, so that it does not change as the player turns, and the
    // rest toward the sun pixel by pixel (NightFogGlow). In a thick fog, which
    // the dusk reaches from everywhere, the band's mean round the horizon.
    const float band[3] = {4.69f, 1.94f, 0.48f};
    const Landscape* land = GScene->GetLandscape();
    const float clear = 1.0f - 0.85f * rm::SmoothStep(0.35f, 0.8f, land ? land->GetFog() : 0.0f);
    const float dusk = kNightDusk * rm::SmoothStep(-15.0f, -8.0f, sunDeg) * (0.6f * air / kNightAir);
    const float all = 0.395f - 0.275f * clear, toward = all + 0.88f * clear;
    const float from[3] = {lin.r, lin.g, lin.b};
    float to[3];
    auto display = [&](int i, float share)
    {
        const float v = from[i] + (lum * blue[i] + dusk * share * band[i] - from[i]) * night;
        return std::pow(std::max(0.0f, std::min(v, 1.0f)), 1.0f / 2.2f);
    };
    for (int i = 0; i < 3; ++i)
    {
        to[i] = display(i, all);
        s_cf.nightGlow[i] = display(i, toward) - to[i];
    }
    s_cf.nightFog = night;
    _fogColor = Color(to[0], to[1], to[2], _fogColor.A());
}

// (Returns the share of the night in it.)
float EngineGL33::NightFogGlow(float rgb[3], float cap[3]) const
{
    const float fog[3] = {_fogColor.R(), _fogColor.G(), _fogColor.B()};
    for (int i = 0; i < 3; ++i)
    {
        rgb[i] += (s_cf.nightGlow[i] - rgb[i]) * s_cf.nightFog;
        cap[i] = std::max(cap[i], (fog[i] + s_cf.nightGlow[i]) * s_cf.nightFog); // the classic cap would cut it
    }
    return s_cf.nightFog;
}

// What the fog's air gets on top toward the sun, linear (0 without the field).
void EngineGL33::NightAirGlow(float rgb[3]) const
{
    const float fog[3] = {_fogColor.R(), _fogColor.G(), _fogColor.B()};
    for (int i = 0; i < 3; ++i)
        rgb[i] = s_cf.nightFog * (rm::ToLinear(fog[i] + s_cf.nightGlow[i]) - rm::ToLinear(fog[i]));
}

void EngineGL33::InitCloudField()
{
    if (!CloudFieldOn())
        return;
    StartNoise();
    BuildPrograms();
}

void EngineGL33::PumpCloudField()
{
    if (s_cf.ready || s_cf.failed || !s_cf.programsTried || !_glContext || !CloudFieldOn())
        return;
    EnsureBuilt();
}

bool EngineGL33::CloudFieldDrawn() const
{
    return s_cf.drawn && s_cf.drawnFrame == GetFrameCounter();
}

float EngineGL33::CloudFieldShadowShareAt(float skyThrough, float sunElevationDeg) const
{
    // The frame's light rig is worked out before its clouds are: the last frame's count.
    if (!s_cf.drawn || s_cf.drawnFrame + 1 < GetFrameCounter())
        return -1.0f;
    return rm::CloudFieldShadowShare(rm::CloudWeatherFor(skyThrough), sunElevationDeg);
}

float EngineGL33::CloudFieldEv(float skyThrough) const
{
    // The field's closed layer is a mid grey where the painted one was near
    // white, so the meter would lift the ground under it to a fine day's.
    // Night vision, the painted night and a sky without the sky table keep the
    // camera they had.
    if (!CloudFieldOn() || !s_cf.ready || s_cf.failed || _nightVision ||
        !rm::FeatureOn(_lighting.features, rm::Feature::Atmosphere))
        return 0.0f;
    LightSun* sun = GScene ? GScene->MainLight() : nullptr;
    const float sunY = sun ? std::max(-1.0f, std::min(1.0f, -sun->Direction().Y())) : 1.0f;
    if (rm::SkyDayFade(std::asin(sunY) * 57.29578f) <= 0.0f && !CloudFieldNightOn())
        return 0.0f;
    const rm::CloudWeather w = rm::CloudWeatherFor(skyThrough);
    return Knob().ev * (w.deck + kStormEv / kDeckEv * w.storm);
}

void EngineGL33::DeinitCloudField()
{
    DestroyTargets();
    DestroyShadow();
    for (GLuint& t : s_cf.noiseTex)
        DeleteTex(t);
    DeletePrograms();
    if (s_parts.query[0][0])
        glDeleteQueries(GpuParts::kSlots * PartCount * 2, &s_parts.query[0][0]);
    s_parts = GpuParts{};
    if (s_cf.vao)
    {
        GL33Bind::OnVaoDeleted(s_cf.vao);
        glDeleteVertexArrays(1, &s_cf.vao);
    }
    s_cf.vao = 0;
    s_cf.upImage = s_cf.upLevel = s_cf.upFrom = 0;
    s_cf.programsTried = s_cf.ready = s_cf.failed = s_cf.drawn = false;
}

void EngineGL33::BindCloudField(bool on)
{
    // Unit kXpCloudsUnit, as the first volumetric clouds' (BindXpClouds):
    // during the dome's and the sun's draws the resolve, after them the shadow
    // map. The slot's x is 2 for the field's clouds in the sky; outside the
    // sky pass w is 1 plus the field's mean shadow, which the world takes past
    // the map's reach (0 w: the painted sky's shadows).
    const bool frame = s_cf.drawn && s_cf.drawnFrame == GetFrameCounter();
    const bool use = on && frame;
    const bool shadow = frame && s_cf.shadowDrawn;
    glActiveTexture(GL_TEXTURE0 + kXpCloudsUnit);
    glBindTexture(GL_TEXTURE_2D, use ? s_cf.histTex[s_cf.cur] : (shadow ? s_cf.shadowTex : _post.whiteTex));
    glBindSampler(kXpCloudsUnit, 0);
    glActiveTexture(GL_TEXTURE0);
    GL33Bind::Invalidate();
    GL33Bind::ActiveUnit(0);
    if (use)
        SetLitSlot(LitConst::XpClouds, 2.0f, 0.0f, 0.0f, 0.0f);
    else
        SetLitSlot(LitConst::XpClouds, 0.0f, shadow ? 1.0f / kShadowSize : 0.0f, shadow ? Knob().base : 0.0f,
                   shadow ? 1.0f + s_cf.shadowShare : 0.0f);
}

bool EngineGL33::CloudsOverWorldWanted(bool thisSky) const
{
    // (thisSky: asked by the sky pass, before the clouds are drawn.)
    if (!_lighting.postEffects || _post.unavailable || !SSAAActive() || _nightVision || !(s_cf.flying > 0.0f))
        return false;
    return thisSky || (s_cf.drawn && s_cf.drawnFrame == GetFrameCounter() && s_cf.airFrame != GetFrameCounter());
}

void EngineGL33::CloudsOverWorld(unsigned int src, const PostFrame& f)
{
    s_cf.airFrame = GetFrameCounter();
    Camera* camera = GScene ? GScene->GetCamera() : nullptr;
    if (!camera || !src)
        return;
    // Aircraft and vehicles, the nearest first.
    struct Craft
    {
        float at[4];
        float far2;
    };
    std::vector<Craft> craft;
    const Vector3 cam = camera->Position();
    const int n = GWorld ? GWorld->NVehicles() : 0;
    for (int i = 0; i < n; ++i)
    {
        const Entity* e = GWorld->GetVehicle(i);
        if (!e || e->GetRadius() < 1.5f || !dyn_cast<const Transport>(e))
            continue;
        const Vector3 at = e->Position() - cam;
        craft.push_back({{at.X(), at.Y(), at.Z(), e->GetRadius() * 1.05f}, at.SquareSize()});
    }
    const size_t most = std::min(craft.size(), static_cast<size_t>(kMostCraft));
    std::partial_sort(craft.begin(), craft.begin() + static_cast<std::ptrdiff_t>(most), craft.end(),
                      [](const Craft& a, const Craft& b) { return a.far2 < b.far2; });

    BindCloudField(true);
    FlushLitConstants();
    const GLuint prog = s_cf.prog[ProgAir].id;
    glBindFramebuffer(GL_FRAMEBUFFER, _ssaaFbo);
    // Colour attachment 0 only, as PreFogCopyBack.
    GLint bufs[4] = {GL_NONE, GL_NONE, GL_NONE, GL_NONE};
    for (int i = 0; i < 4; ++i)
        glGetIntegerv(GL_DRAW_BUFFER0 + i, &bufs[i]);
    const GLenum one = GL_COLOR_ATTACHMENT0;
    glDrawBuffers(1, &one);
    glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    Poseidon::render::blend::Opaque();
    Poseidon::render::depthstencil::Disabled(/*hasStencil*/ false);
    glDisable(GL_STENCIL_TEST);
    glUseProgram(prog);
    Poseidon::gl33post::BindTex(0, src);
    Poseidon::gl33post::BindTex(5, _post.depthTex);
    glBindSampler(0, 0);
    BindRaw(kDetailUnit, GL_TEXTURE_2D, s_cf.farTex[s_cf.marchCur]);
    GL33Bind::Invalidate();
    BindSkyTable();
    Poseidon::gl33post::Set4(prog, "fogColor", _fogColor.R(), _fogColor.G(), _fogColor.B(), 1.0f);
    Poseidon::gl33post::Set4(prog, "projInfo", f.projInfo[0], f.projInfo[1], f.projInfo[2], f.projInfo[3]);
    Poseidon::gl33post::Set4(prog, "depthMap", f.depthScale, f.depthBias, 0.0f, 0.0f);
    Poseidon::gl33post::Set4(prog, "worldRect", f.rect[0], f.rect[1], f.rect[2], f.rect[3]);
    Vector3 r = camera->DirectionAside(), u = camera->DirectionUp(), d = camera->Direction();
    r.Normalize();
    u.Normalize();
    d.Normalize();
    const float viewToWorld[9] = {r.X(), r.Y(), r.Z(), u.X(), u.Y(), u.Z(), d.X(), d.Y(), d.Z()};
    glUniformMatrix3fv(glGetUniformLocation(prog, "viewToWorld"), 1, GL_FALSE, viewToWorld);
    Poseidon::gl33post::Set4(prog, "airCtl", s_cf.flying, std::max(GScene->GetFogMaxRange(), 1.0f),
                             s_cf.below ? 1.0f : 0.0f, static_cast<float>(most));
    Poseidon::gl33post::Set4(prog, "airCraftHide", kCloudOverCraft, 0.0f, 0.0f, 0.0f);
    if (most > 0)
    {
        float list[kMostCraft * 4];
        for (size_t i = 0; i < most; ++i)
            std::copy(std::begin(craft[i].at), std::end(craft[i].at), list + i * 4);
        glUniform4fv(glGetUniformLocation(prog, "airCraft"), static_cast<GLsizei>(most), list);
    }
    s_parts.Begin(PartAir);
    Poseidon::gl33post::DrawTo(_ssaaFbo, f.w, f.h);
    s_parts.End(PartAir);
    GLenum restore[4];
    for (int i = 0; i < 4; ++i)
        restore[i] = static_cast<GLenum>(bufs[i]);
    glDrawBuffers(4, restore);
    Poseidon::gl33post::BindTex(5, 0);
    Poseidon::gl33post::BindTex(0, 0);
    BindRaw(kDetailUnit, GL_TEXTURE_2D, 0);
    BindCloudField(false);
    FlushLitConstants();
}

bool EngineGL33::DrawGogglesClouds()
{
    if (!_nightVision || !_glContext || !_lightingActive || !SkyCloudsWanted() || !CloudFieldOn() || _worldSceneEnded ||
        _portraitTargetSize || !GScene || !GScene->GetCamera())
        return false;
    FlushAndFreeAllQueues(_queueNo);
    s_cf.goggles = true;
    RunCloudField(false);
    s_cf.goggles = false;
    if (!s_cf.drawn || s_cf.drawnFrame != GetFrameCounter())
        return false;   // (the painted ones until the first picture)
    s_cf.drawn = false; // none of the world's programs reads them
    int view[4] = {0, 0, 0, 0};
    WorldViewport(view);
    const bool cull = glIsEnabled(GL_CULL_FACE) == GL_TRUE;
    const bool stencil = glIsEnabled(GL_STENCIL_TEST) == GL_TRUE;
    const bool depthClamp = glIsEnabled(GL_DEPTH_CLAMP) == GL_TRUE;
    Poseidon::render::depthstencil::Disabled(/*hasStencil*/ false);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    Poseidon::render::pipeline::DisableDepthClamp();
    Poseidon::render::blend::AlphaBlend();
    glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    GL33Bind::Vao(s_cf.vao);
    glBindSampler(0, 0);
    _samplerSlot0 = -1;
    const Program& p = s_cf.prog[ProgGoggles];
    glUseProgram(p.id);
    float now[3][3];
    CameraBasis(*GScene->GetCamera(), now);
    Set(p, URight, now[0][0], now[0][1], now[0][2], static_cast<float>(view[2]));
    Set(p, UUp, now[1][0], now[1][1], now[1][2], static_cast<float>(view[3]));
    Set(p, UFwd, now[2][0], now[2][1], now[2][2], 0.0f);
    Set(p, UPrevRight, s_cf.prev[0][0], s_cf.prev[0][1], s_cf.prev[0][2], 0.0f);
    Set(p, UPrevUp, s_cf.prev[1][0], s_cf.prev[1][1], s_cf.prev[1][2], 0.0f);
    Set(p, UPrevFwd, s_cf.prev[2][0], s_cf.prev[2][1], s_cf.prev[2][2], 0.0f);
    Set(p, UKey, static_cast<float>(view[0]), static_cast<float>(view[1]), 0.0f, 0.0f);
    Set(p, UNight, _fogColor.R(), _fogColor.G(), _fogColor.B(), 0.0f);
    GL33Bind::Tex2D(0, s_cf.histTex[s_cf.cur]);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    GL33Bind::Tex2D(0, 0);
    glUseProgram(0);
    Poseidon::render::blend::Opaque();
    glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (cull)
        glEnable(GL_CULL_FACE);
    if (stencil)
        glEnable(GL_STENCIL_TEST);
    if (depthClamp)
        Poseidon::render::pipeline::EnableDepthClamp();
    ApplyDepthMode(_currentDepthMode);
    ApplyBlendMode(_currentBlendMode);
    _pixelShaderSel = PSNone;
    GL33Bind::Invalidate();
    InvalidatePipelineCache();
    GL33Bind::ActiveUnit(0);
    return true;
}

void EngineGL33::WorldViewport(int rect[4]) const
{
    RenderTargetSize(rect[2], rect[3]);
    rect[0] = rect[1] = 0;
    if (!_worldViewportActive)
        return;
    // (As ApplyWorldViewport sets it.)
    const Poseidon::AspectSettings& a = _aspectSettings;
    const int w = rect[2], h = rect[3];
    rect[0] = static_cast<int>(a.worldLeft * w + 0.5f);
    rect[2] = static_cast<int>(a.worldRight * w + 0.5f) - rect[0];
    rect[1] = h - static_cast<int>(a.worldBottom * h + 0.5f);
    rect[3] = h - rect[1] - static_cast<int>(a.worldTop * h + 0.5f);
}

void EngineGL33::RunCloudField(bool domeTable)
{
    CpuWatch watch;
    s_cf.drawn = false;
    s_cf.shadowDrawn = false;
    Camera* camera = GScene ? GScene->GetCamera() : nullptr;
    Landscape* land = GScene ? GScene->GetLandscape() : nullptr;
    // The sky table goes out when the sun is 9 degrees down. Under the
    // photoreal camera the clouds stay on, lit by the moon and the night sky
    // (POSEIDON_XP_CLOUDS_NIGHT=0: the painted night sky takes over there).
    const bool photo = _camera.frameOn && _camera.frame == GetFrameCounter();
    // By day without the table (its worker still running, the atmosphere
    // switched off) the painted sky stays: these are no night's clouds.
    LightSun* sun = GScene ? GScene->MainLight() : nullptr;
    const float sunY = sun ? -sun->Direction().Y() : 1.0f;
    const float sunDeg = std::asin(std::max(-1.0f, std::min(1.0f, sunY))) * 57.29578f;
    const bool night = photo && CloudFieldNightOn() && rm::SkyDayFade(sunDeg) <= 0.0f;
    const bool goggles = s_cf.goggles;
    if ((!domeTable && !night && !goggles) || !camera || !land || !EnsureBuilt())
    {
        s_cf.history = false;
        return;
    }
    watch.Mark("building");
    const Knobs& knob = Knob();
    CloudQuality quality = Quality();

    // The clouds' picture is the 3D viewport's, at the window's size where the
    // world draws above it (Render Scale over 1: clouds have no hard edges).
    int viewport[4] = {0, 0, 0, 0};
    WorldViewport(viewport);
    const float shrink =
        _ssaaW > _w && _w > 0 && SSAAActive() ? static_cast<float>(_w) / static_cast<float>(_ssaaW) : 1.0f;
    const float size = shrink * (knob.size > 0.0f ? std::min(knob.size, 1.0f) : quality.size);
    const int w = std::max(2, static_cast<int>(static_cast<float>(viewport[2]) * size + 0.5f));
    const int h = std::max(2, static_cast<int>(static_cast<float>(viewport[3]) * size + 0.5f));
    const int block = Block();
    const int mw = (w + block - 1) / block, mh = (h + block - 1) / block;
    if (w != s_cf.w || h != s_cf.h || block != s_cf.block || quality.shadowRes != s_cf.shadowRes)
    {
        DestroyTargets();
        GL33Bind::ActiveUnit(kUploadUnit - GL_TEXTURE0);
        bool ok = true;
        for (int i = 0; i < 2; ++i)
        {
            AddPicture(s_cf.marchTex[i], s_cf.marchFbo[i], 0, mw, mh, GL_CLAMP_TO_EDGE);
            AddPicture(s_cf.farTex[i], s_cf.marchFbo[i], 1, mw, mh, GL_CLAMP_TO_EDGE);
            ok = Whole(2) && ok;
        }
        for (int i = 0; i < 3; ++i)
            AddPicture(s_cf.statsTex[i], s_cf.statsFbo, i, mw, mh, GL_CLAMP_TO_EDGE);
        ok = Whole(3) && ok;
        for (int i = 0; i < 2; ++i)
        {
            AddPicture(s_cf.histTex[i], s_cf.histFbo[i], 0, w, h, GL_CLAMP_TO_EDGE);
            ok = Whole(1) && ok;
        }
        if (quality.shadowRes != s_cf.shadowRes)
        {
            DestroyShadow();
            s_cf.shadowRes = quality.shadowRes;
            AddPicture(s_cf.shadowTex, s_cf.shadowFbo, 0, s_cf.shadowRes, s_cf.shadowRes, GL_REPEAT);
            ok = Whole(1) && ok;
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        GL33Bind::Invalidate();
        GL33Bind::ActiveUnit(0);
        BindFrameRenderTarget();
        if (!ok)
        {
            LOG_ERROR(Graphics, "GL33 cloud field: targets incomplete; the painted clouds stay");
            DestroyTargets();
            s_cf.failed = true;
            return;
        }
        s_cf.w = w;
        s_cf.h = h;
        s_cf.block = block;
        LOG_INFO(Graphics, "GL33 cloud field: march {}x{}, resolve {}x{}", mw, mh, w, h);
    }

    // The camera basis, unjittered (as UploadLitSky's for the dome).
    float cur[3][3];
    CameraBasis(*camera, cur);
    const Vector3 cam = camera->Position();

    // The weather, the sun and the drift.
    const float through = land->SkyThrough();
    const rm::CloudWeather weather = rm::CloudWeatherFor(through);
    const rm::CloudPlace place = land->CloudFieldPlace();
    const double pos = place.position + XpCloudsTimelapse();
    const float base = knob.base, thick = knob.thick;
    s_cf.shadowShare = rm::CloudFieldShadowShare(weather, sunDeg);
    const unsigned frame = GetFrameCounter();

    // A jump of the weather, the sun or the clouds (a new mission, a skipped
    // hour) starts the histories afresh.
    const double moved = (pos - s_cf.prevPos) * rm::kCloudFieldDrift;
    const bool steady = std::fabs(moved) < 100.0 && std::fabs(sunY - s_cf.prevSunY) < 0.02f &&
                        std::fabs(through - s_cf.prevThrough) < 0.05f && place.seed == s_cf.prevSeed;
    // (A cut to another place takes the whole shadow map new: it wraps round the
    // camera, so its old shades would stand in the wrong fields there.)
    const bool cut = std::fabs(cam.X() - s_cf.prevCam[0]) + std::fabs(cam.Z() - s_cf.prevCam[2]) > 150.0f;
    const bool keep = s_cf.history && steady;

    // Only the sky's part of the picture is marched and put together; with the
    // map over the world, or no ray going up, none of it.
    const bool covered = GWorld && GWorld->HasMap();
    // (From over the clouds' base the rays go down through them too.)
    s_cf.flying = covered || goggles ? 0.0f : FlyingShare(cam, *land);
    s_cf.below = s_cf.flying > 0.0f && cam.Y() > base && CloudsOverWorldWanted(true);
    const Rect part = covered ? Rect{} : (s_cf.below ? Rect{0, 0, w, h} : SkyPart(cur, w, h, kSkyMargin));
    const bool march = !part.Empty();
    float again = knob.again > 0.0f ? std::min(knob.again, 1.0f) : kAgain + (kAgainShut - kAgain) * weather.deck;
    float look = knob.look > 0.0f ? std::min(knob.look, 1.0f) : kLook, flat = kFlat;
    const auto lighten = [&](const LightMarch& m)
    {
        quality.rush = std::max(quality.rush, m.rush);
        quality.bumpsTo = std::min(quality.bumpsTo, m.bumpsTo);
        again = std::min(again, m.again);
        flat = std::max(flat, m.flat);
    };
    if (s_cf.below)
    {
        lighten(kAirMarch);
        quality.steps *= kAirSteps;
    }
    if (goggles || (photo && sunDeg < kDarkFrom))
    {
        // (As many sun samples as by day: three flattened the moonlit heaps.)
        lighten(kNightMarch);
        if (!s_cf.below)
            quality.steps = std::min(quality.steps, kNightSteps);
    }
    s_parts.Frame(sunDeg, cam.Y());
    const float now = Glob.time.toFloat();
    const rm::CloudShadowTurn shadow = rm::CloudShadowTurnFor(
        now, s_cf.shadowTime[s_cf.shadowNext], s_cf.shadowLast, !s_cf.shadowWhole || !steady || cut,
        std::fabs(through - s_cf.prevThrough) > 1e-6f, knob.shadowSeconds);
    const bool shade = !covered && !goggles && shadow.strips > 0;

    {
        const float dx = cam.X() - s_cf.prevCam[0] - static_cast<float>(moved) * rm::kCloudFieldDriftDirX;
        const float dy = cam.Y() - s_cf.prevCam[1];
        const float dz = cam.Z() - s_cf.prevCam[2] - static_cast<float>(moved) * rm::kCloudFieldDriftDirZ;
        const float nearest = std::max({base - cam.Y(), cam.Y() - base - thick, kNearest});
        const float blockAngle =
            static_cast<float>(s_cf.block) * std::fabs(camera->Left()) * 2.0f / static_cast<float>(w);
        const float shift = std::sqrt(dx * dx + dy * dy + dz * dz) / (nearest * std::max(blockAngle, 1e-6f));
        // The roll-off of the bright clouds follows the exposure: after a jump of
        // the eye the rays from before it stood as squares among the new ones.
        const float eye = std::fabs(_camera.preExposureLog2 - s_cf.prevEye);
        const float anew = std::max(rm::SmoothStep(kNearFrom, kNearFull, shift), rm::SmoothStep(0.01f, 0.03f, eye));
        again += (1.0f - again) * anew;
        look += (1.0f - look) * anew;
    }

    // State the passes change that the next draw does not set again (as the
    // sky table's GPU build saves it).
    const bool cull = glIsEnabled(GL_CULL_FACE) == GL_TRUE;
    const bool scissor = glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE;
    const bool stencil = glIsEnabled(GL_STENCIL_TEST) == GL_TRUE;
    const bool depthClamp = glIsEnabled(GL_DEPTH_CLAMP) == GL_TRUE;
    watch.Mark("asking the state");
    Poseidon::render::depthstencil::Disabled(/*hasStencil*/ false);
    glDisable(GL_STENCIL_TEST);
    Poseidon::render::blend::Opaque();
    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    Poseidon::render::pipeline::DisableDepthClamp();
    GL33Bind::Vao(s_cf.vao);
    // Unit 0's sampler object belongs to the pipeline (restored by the next draw).
    glBindSampler(0, 0);
    _samplerSlot0 = -1;

    auto fieldUniforms = [&](const Program& p)
    {
        Set(p, ULayer, base, thick, knob.sigma, knob.haze);
        Set(p, UWeather, rm::CloudFieldThreshold(weather.cover), weather.cover, weather.deck, weather.storm);
        Set(p, UForm, weather.tall, knob.billow, knob.detail, knob.high);
        // The pattern goes the drift's way, so it is read the other way.
        Set(p, UDrift,
            rm::CloudFieldDriftWrapped(pos, rm::kCloudFieldDrift, -rm::kCloudFieldDriftDirX, rm::kCloudFieldTile,
                                       rm::kCloudFieldOriginX + place.shift[0]),
            rm::CloudFieldDriftWrapped(pos, rm::kCloudFieldDrift, -rm::kCloudFieldDriftDirZ, rm::kCloudFieldTile,
                                       rm::kCloudFieldOriginZ + place.shift[1]),
            rm::CloudFieldDriftWrapped(pos, rm::kCloudFieldDrift2, -rm::kCloudFieldDriftDirX, rm::kCloudFieldTile2,
                                       rm::kCloudFieldOriginX + place.shift[2]),
            rm::CloudFieldDriftWrapped(pos, rm::kCloudFieldDrift2, -rm::kCloudFieldDriftDirZ, rm::kCloudFieldTile2,
                                       rm::kCloudFieldOriginZ + place.shift[3]));
        const float angle = static_cast<float>(block) * std::fabs(camera->Left()) * 2.0f / static_cast<float>(w);
        Set(p, UBoil, rm::CloudFieldDriftWrapped(pos, 2.0f, -1.0f, 2560.0f), angle, quality.rush, 0.0f);
        Set(p, UCost, static_cast<float>(quality.steps), static_cast<float>(quality.suns),
            std::min(kBumpsEnd, quality.bumpsTo * kMarchAngle), s_cf.below ? -2.0f : -kSkyMargin);
    };
    // The last march's camera and how far the clouds went against it since.
    auto previousCamera = [&](const Program& p)
    {
        Set(p, UPrevRight, s_cf.prev[0][0], s_cf.prev[0][1], s_cf.prev[0][2], 0.0f);
        Set(p, UPrevUp, s_cf.prev[1][0], s_cf.prev[1][1], s_cf.prev[1][2], 0.0f);
        Set(p, UPrevFwd, s_cf.prev[2][0], s_cf.prev[2][1], s_cf.prev[2][2], keep ? 1.0f : 0.0f);
        Set(p, UMove, cam.X() - s_cf.prevCam[0] - static_cast<float>(moved) * rm::kCloudFieldDriftDirX,
            cam.Y() - s_cf.prevCam[1], cam.Z() - s_cf.prevCam[2] - static_cast<float>(moved) * rm::kCloudFieldDriftDirZ,
            base + 0.2f * thick - cam.Y());
    };
    auto draw = [&](GLuint fbo, int vw, int vh, const Rect& only)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, vw, vh);
        glScissor(only.x0, only.y0, only.x1 - only.x0, only.y1 - only.y0);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    };

    if (march || shade)
    {
        BindRaw(kDetailUnit, GL_TEXTURE_3D, s_cf.noiseTex[NoiseDetail]);
        BindRaw(kFieldUnit, GL_TEXTURE_2D, s_cf.noiseTex[NoiseField]);
        BindRaw(kCellsUnit, GL_TEXTURE_2D, s_cf.noiseTex[NoiseCells]);
        BindRaw(kPatchUnit, GL_TEXTURE_2D, s_cf.noiseTex[NoisePatch]);
        BindRaw(0, GL_TEXTURE_3D, s_cf.noiseTex[NoiseShape]);
    }

    // The march: each frame the rays go through another pixel of the block.
    int off[2];
    const unsigned turn = s_cf.marches;
    BlockTurn(block, turn, off);
    const Rect blocks = part.Blocks(block, mw, mh);
    if (march)
    {
        float low[3], high[3];
        XpCloudSunAt(base + 200.0f, low);
        XpCloudSunAt(base + thick * 0.8f, high);
        // The light of the hour: the sun and, after it, the glow it leaves along
        // the horizon; then the moon. Each has faded out before the next comes in,
        // as the direction changes at once (sun 6 degrees down).
        const Vector3 key = !sun ? Vector3(0, 1, 0) : (sunDeg > -6.0f ? -sun->Direction() : -sun->MoonDirection());
        const float nightShare = photo ? 1.0f - rm::SkyDayFade(sunDeg) : 0.0f;
        const float glow = photo ? rm::SmoothStep(-6.0f, -3.0f, sunDeg) : 1.0f;
        const float ambient = 1.6f * rm::Luminance(rm::Rgb(_lightRigSky.R(), _lightRigSky.G(), _lightRigSky.B()));
        if (photo && sunDeg <= -6.0f)
        {
            const float moon = 1.6f * 1.3f * (1.0f - rm::SmoothStep(-9.0f, -6.0f, sunDeg)) * knob.moon;
            low[0] = high[0] = moon * _lightRigMoon.R();
            low[1] = high[1] = moon * _lightRigMoon.G();
            low[2] = high[2] = moon * _lightRigMoon.B();
        }
        const float up = key.Y();
        if (goggles)
        {
            // Their own light, in shares of the clear sky's: the moon or the
            // sun and the sky's glow, no colour.
            for (int i = 0; i < 3; ++i)
                low[i] = high[i] = kGogglesKey * rm::SmoothStep(-0.02f, 0.15f, up);
        }
        const Program& p = s_cf.prog[s_cf.below ? ProgAirMarch : ProgMarch];
        glUseProgram(p.id);
        fieldUniforms(p);
        Set(p, UGrid, static_cast<float>(off[0]), static_cast<float>(off[1]), static_cast<float>(block),
            static_cast<float>(std::fmod(static_cast<double>(turn) * BlockStep(block), 1.0)));
        Set(p, URight, cur[0][0], cur[0][1], cur[0][2], 2.0f / static_cast<float>(w));
        Set(p, UUp, cur[1][0], cur[1][1], cur[1][2], 2.0f / static_cast<float>(h));
        Set(p, UFwd, cur[2][0], cur[2][1], cur[2][2], 0.0f);
        Set(p, USunLow, low[0], low[1], low[2], knob.sun);
        Set(p, USunHigh, high[0], high[1], high[2], knob.sky);
        Set(p, UKey, key.X(), key.Y(), key.Z(), glow);
        const float nightSky = goggles ? kGogglesSky : ambient * knob.nightSky;
        if (goggles)
            Set(p, UNight, nightSky, nightSky, nightSky, 1.0f);
        else
            Set(p, UNight, nightSky * 0.82f, nightSky * 1.0f, nightSky * 1.45f, nightShare);
        // What the last march knows (kAgain), where there is one.
        const bool known = keep && !cut && knob.again < 1.0f;
        const int last = s_cf.marchCur;
        s_cf.marchCur ^= 1;
        previousCamera(p);
        Set(p, UAgain, known ? again : 1.0f, static_cast<float>(std::fmod(static_cast<double>(turn) * 0.61803399, 1.0)),
            flat, known ? look : 1.0f);
        BindRaw(kSeaNextFrameUnit, GL_TEXTURE_2D, s_cf.marchTex[last]);
        BindRaw(kMeanUnit, GL_TEXTURE_2D, s_cf.statsTex[2]);
        BindRaw(kLastFarUnit, GL_TEXTURE_2D, s_cf.farTex[last]);
        s_parts.Begin(PartMarch);
        draw(s_cf.marchFbo[s_cf.marchCur], mw, mh, blocks);
        s_parts.End(PartMarch);
        BindRaw(kSeaNextFrameUnit, GL_TEXTURE_2D, _post.whiteTex);
        BindRaw(kMeanUnit, GL_TEXTURE_2D, 0);
        BindRaw(kLastFarUnit, GL_TEXTURE_2D, 0);
        GL33Bind::Invalidate();
    }

    watch.Mark("the march");

    // The cloud shadows, from the same density: a strip of the map at a time,
    // the whole of it after a jump.
    if (shade)
    {
        const int n = s_cf.shadowRes;
        const int strip = s_cf.shadowNext, end = std::min(strip + shadow.strips, rm::kCloudShadowStrips);
        const Program& p = s_cf.prog[ProgShadow];
        glUseProgram(p.id);
        fieldUniforms(p);
        Set(p, UShadow, kShadowSize, static_cast<float>(kShadowSteps), kShadowSize / static_cast<float>(n),
            shadow.share);
        if (!shadow.whole) // (a whole new map is not blended)
            Poseidon::render::blend::AlphaBlend();
        s_parts.Begin(PartShadow);
        draw(s_cf.shadowFbo, n, n,
             shadow.whole ? Rect{0, 0, n, n}
                          : Rect{0, n * strip / rm::kCloudShadowStrips, n, n * end / rm::kCloudShadowStrips});
        s_parts.End(PartShadow);
        Poseidon::render::blend::Opaque();
        if (shadow.whole)
            std::fill(std::begin(s_cf.shadowTime), std::end(s_cf.shadowTime), now);
        std::fill(s_cf.shadowTime + strip, s_cf.shadowTime + end, now);
        s_cf.shadowLast = now;
        s_cf.shadowNext = end % rm::kCloudShadowStrips;
        s_cf.shadowWhole = true;
    }
    if (march || shade)
    {
        BindRaw(kDetailUnit, GL_TEXTURE_3D, 0);
        BindRaw(kFieldUnit, GL_TEXTURE_2D, 0);
        BindRaw(kCellsUnit, GL_TEXTURE_2D, 0);
        BindRaw(kPatchUnit, GL_TEXTURE_2D, 0);
        BindRaw(0, GL_TEXTURE_3D, 0);
        GL33Bind::Invalidate();
    }
    s_cf.shadowDrawn = s_cf.shadowWhole;

    watch.Mark("the shadows");

    // The blocks' neighbourhoods, and the resolve into the other history target.
    if (march)
    {
        const int next = s_cf.cur ^ 1;
        glUseProgram(s_cf.prog[ProgStats].id);
        GL33Bind::Tex2D(0, s_cf.marchTex[s_cf.marchCur]);
        s_parts.Begin(PartStats);
        draw(s_cf.statsFbo, mw, mh, blocks);
        s_parts.End(PartStats);
        const Program& p = s_cf.prog[ProgResolve];
        glUseProgram(p.id);
        Set(p, URight, cur[0][0], cur[0][1], cur[0][2], 0.0f);
        Set(p, UUp, cur[1][0], cur[1][1], cur[1][2], 0.0f);
        Set(p, UFwd, cur[2][0], cur[2][1], cur[2][2], 0.0f);
        previousCamera(p);
        Set(p, UGrid, static_cast<float>(off[0]), static_cast<float>(off[1]), static_cast<float>(block), 0.0f);
        const int coarse = block > 3 ? 1 : 0;
        Set(p, UResolve, knob.fresh > 0.0f ? knob.fresh : kFresh[coarse],
            knob.between > 0.0f ? knob.between : kBetween[coarse], 0.0f, 0.0f);
        // The cameras one and two rounds ago: what came into the picture since
        // takes the new march more quickly.
        float old[6][4] = {};
        for (unsigned r = 0; r < 2; ++r)
        {
            const unsigned back = (r + 1) * static_cast<unsigned>(block * block);
            if (!keep || s_cf.olds < back)
                continue;
            const auto& was = s_cf.old[(s_cf.marches - back) % 32];
            for (int i = 0; i < 3; ++i)
            {
                for (int j = 0; j < 3; ++j)
                    old[r * 3 + i][j] = was[i][j];
                old[r * 3 + i][3] = 1.0f;
            }
        }
        if (p.at[UOld] >= 0)
            glUniform4fv(p.at[UOld], 6, &old[0][0]);
        BindRaw(kDetailUnit, GL_TEXTURE_2D, s_cf.statsTex[0]);
        BindRaw(kMeanUnit, GL_TEXTURE_2D, s_cf.statsTex[1]);
        BindRaw(kFieldUnit, GL_TEXTURE_2D, s_cf.statsTex[2]);
        BindRaw(kLastFarUnit, GL_TEXTURE_2D, s_cf.farTex[s_cf.marchCur]); // (how far off each cloud is)
        GL33Bind::Invalidate();
        GL33Bind::Tex2D(0, s_cf.marchTex[s_cf.marchCur]);
        GL33Bind::Tex2D(kSeaNextFrameUnit, s_cf.histTex[s_cf.cur]);
        s_parts.Begin(PartResolve);
        draw(s_cf.histFbo[next], w, h, part);
        s_parts.End(PartResolve);
        GL33Bind::Tex2D(0, 0);
        GL33Bind::Tex2D(kSeaNextFrameUnit, _post.whiteTex);
        for (int unit : {kDetailUnit, kMeanUnit, kFieldUnit, kLastFarUnit})
            BindRaw(unit, GL_TEXTURE_2D, 0);
        s_cf.cur = next;
    }

    watch.Mark("the resolve");
    glUseProgram(0);
    BindFrameRenderTarget();
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    if (cull)
        glEnable(GL_CULL_FACE);
    if (!scissor)
        glDisable(GL_SCISSOR_TEST);
    if (stencil)
        glEnable(GL_STENCIL_TEST);
    if (depthClamp)
        Poseidon::render::pipeline::EnableDepthClamp();
    _pixelShaderSel = PSNone;
    GL33Bind::Invalidate();
    InvalidatePipelineCache();
    GL33Bind::ActiveUnit(0);

    watch.Mark("the state back");
    s_cf.drawn = true;
    s_cf.drawnFrame = frame;
    s_cf.history = march;
    s_cf.olds = march ? std::min(keep ? s_cf.olds + 1u : 1u, 32u) : 0u;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            s_cf.prev[i][j] = s_cf.old[s_cf.marches % 32][i][j] = cur[i][j];
    ++s_cf.marches;
    s_cf.prevCam[0] = cam.X();
    s_cf.prevCam[1] = cam.Y();
    s_cf.prevCam[2] = cam.Z();
    s_cf.prevPos = pos;
    s_cf.prevSeed = place.seed;
    s_cf.prevSunY = sunY;
    s_cf.prevThrough = through;
    s_cf.prevEye = _camera.preExposureLog2;
}
