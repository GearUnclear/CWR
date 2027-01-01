#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>

#include <Poseidon/Graphics/Remaster/VolumetricFog.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>
#include <PoseidonGL33/EngineGL33_PostPass.hpp>

#include <SDL3/SDL.h>
#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// The fog before the translucent stage (EngineGL33_PreFog.cpp): the volumetric
// fog and the air pass fog the opaque world by its own depth before anything
// translucent is drawn, and every draw after it (smoke, dust, fireballs, glass,
// roads, flames, sparks, rain) takes the fog in front of its own depth from the
// translucent fog volume through the shared TransFogGLSL() (transFogAt,
// transFogLight). Before, the fog was laid on the finished frame by the opaque
// depth, so smoke 50 m out took the fog of the land 2 km behind it and the
// land's outline showed through.
//
// The shader text tests check that every translucent family calls the shared
// fog, and the GL test draws a particle through the shared GLSL over two
// different fogged far backgrounds: its pixels must not depend on what lies
// behind it. The suite cannot run the real PostFog pipeline (it needs the
// whole engine and a world); the in-game proof covers the pipeline itself.

namespace
{

namespace gl = Poseidon::gl33lighting;
namespace rm = Poseidon::remaster;

std::string ReadTextFile(const std::filesystem::path& p)
{
    std::ifstream f(p);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::filesystem::path Gl33Dir()
{
    return std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "engine" / "PoseidonGL33";
}

int CountOf(const std::string& haystack, const std::string& needle)
{
    int n = 0;
    for (size_t at = haystack.find(needle); at != std::string::npos; at = haystack.find(needle, at + needle.size()))
        ++n;
    return n;
}

// A raw string constant's text in a source file (const char name[] = R"(...)").
std::string RawBlock(const std::string& src, const std::string& symbol)
{
    const std::string head = "const char " + symbol + "[] = R\"(";
    const size_t at = src.find(head);
    if (at == std::string::npos)
        return {};
    const size_t start = at + head.size();
    const size_t close = src.find(")\"", start);
    return close == std::string::npos ? std::string() : src.substr(start, close - start);
}

// The body of `signature { ... }` in a C++ source (to the closing brace at the
// start of a line).
std::string FunctionBody(const std::string& src, const std::string& signature)
{
    const size_t at = src.find(signature);
    if (at == std::string::npos)
        return {};
    const size_t end = src.find("\n}\n", at);
    return src.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

// Plain GLSL 3.30 core validation, as the driver takes it.
bool Compiles(const std::string& src, EShLanguage stage, std::string& log)
{
    glslang::TShader shader(stage);
    const char* strings[1] = {src.c_str()};
    shader.setStrings(strings, 1);
    shader.setEnvInput(glslang::EShSourceGlsl, stage, glslang::EShClientNone, 0);
    const bool ok = shader.parse(GetDefaultResources(), 330, false, EShMsgDefault);
    log = shader.getInfoLog();
    return ok;
}

struct GlslangInit
{
    GlslangInit() { glslang::InitializeProcess(); }
    ~GlslangInit() { glslang::FinalizeProcess(); }
};

// The shared fog's text without the sampler (a context under 17 fragment
// units). The flag is the process's: it goes back on whatever happens.
std::string TransFogWithoutSampler()
{
    struct Restore
    {
        ~Restore() { gl::SetTransFogSamplerAvailable(true); }
    } restore;
    gl::SetTransFogSamplerAvailable(false);
    return gl::TransFogGLSL();
}

// A particle's fragment shader made of the shared pieces only: its light
// through the fog in front of its own depth (the view depth from
// gl_FragCoord.w, as finishFragment takes it), its alpha kept.
const char kProbeMain[] = R"(
uniform vec4 particle;   // rgb the particle's light (linear), a its alpha
uniform float inscatter; // 1 alpha-blended, 0 additive
layout(location = 0) out vec4 fragColor;
void main() {
    vec4 fog = transFogAt(gl_FragCoord.xy, 1.0 / max(gl_FragCoord.w, 1e-6));
    fragColor = vec4(transFogLight(particle.rgb, fog, inscatter), particle.a);
}
)";

std::string ProbeFragment(bool sampler)
{
    return std::string("#version 330 core\n") + gl::LitConstantsBlock() +
           (sampler ? gl::TransFogGLSL() : TransFogWithoutSampler()) + kProbeMain;
}

} // namespace

TEST_CASE("Translucent fog: every translucent family takes the shared fog at its own depth",
          "[AirMedium][Graphics][Shaders]")
{
    REQUIRE(gl::TransFogSamplerAvailable());
    const std::string fogText = gl::TransFogGLSL();
    REQUIRE_FALSE(fogText.empty());
    // The shared fog: on only while litTransFog.w is 1 and the fragment lies
    // inside the volume; else no fog at all.
    CHECK(fogText.find("uniform sampler3D transFog;") != std::string::npos);
    CHECK(fogText.find("vec4 transFogAt(vec2 fragXY, float viewZ) {") != std::string::npos);
    // Past the volume's far end the last slice, as the apply fogs the land:
    // no cut-off at 0.999 of it (glass, smoke and sparks there popped clear).
    CHECK(fogText.find("if (litTransFog.w > 0.5 && viewZ > 0.0) {") != std::string::npos);
    CHECK(fogText.find("0.999 * litTransFog.x") == std::string::npos);
    CHECK(fogText.find("return vec4(0.0, 0.0, 0.0, 1.0);") != std::string::npos);
    CHECK(fogText.find("vec3 transFogLight(vec3 lin, vec4 fog, float inscatter) {") != std::string::npos);
    CHECK(fogText.find("return lin * fog.a + fog.rgb * inscatter;") != std::string::npos);

    // The remastered prelude (particles, cloudlets, glass, roads: every lit
    // world program) ends in finishFragment, which takes the fog at the
    // fragment's own depth. Additive draws (litFlags.x -1) only fade by the
    // transmittance; everything else adds the air's light in front of it.
    const char* finishText = gl::RemasterFragmentPiece(gl::FragmentPiece::Finish);
    REQUIRE(finishText != nullptr);
    const std::string finish = finishText;
    CHECK(finish.rfind(fogText, 0) == 0); // the shared text, pasted once at the piece's head
    const std::string common = gl::RemasterFragmentCommon();
    CHECK(CountOf(common, fogText) == 1);
    CHECK(common.find(gl::LitConstantsBlock()) < common.find(fogText));
    CHECK(CountOf(common, "transFogAt(gl_FragCoord.xy, 1.0 / max(gl_FragCoord.w, 1e-6))") == 1);
    CHECK(common.find("float tFogIn = litFlags.x < -0.5 ? 0.0 : 1.0;") != std::string::npos);
    CHECK(CountOf(common, "transFogLight(") == 3); // the definition and finishFragment's two (camera, classic)
    CHECK(CountOf(common, ", tFog, tFogIn)") == 2);
    const size_t finishFn = common.find("void finishFragment(");
    REQUIRE(finishFn != std::string::npos);
    CHECK(common.find("transFogAt(gl_FragCoord.xy", finishFn) != std::string::npos);
    for (int ps = 0; ps <= 3; ++ps) // PSNormal, PSDetail, PSGrass, PSWater
    {
        CAPTURE(ps);
        const char* main = gl::RemasterFragmentMain(ps);
        REQUIRE(main != nullptr);
        CHECK(std::string(main).find("finishFragment(") != std::string::npos);
    }

    // The fire spread's flames and sparks and the world-space rain paste the
    // same text and call it.
    for (const bool flipbook : {true, false})
    {
        CAPTURE(flipbook);
        const std::string flames = gl::FireFlameFragmentSource(flipbook);
        CHECK(CountOf(flames, fogText) == 1);
        CHECK(flames.find("transFogAt(") != std::string::npos);
        CHECK(flames.find("transFogLight(") != std::string::npos);
    }
    const std::string sparks = gl::FireSparkFragmentSource();
    CHECK(CountOf(sparks, fogText) == 1);
    CHECK(sparks.find("transFogAt(") != std::string::npos);
    // Sparks are additive: no air light added.
    CHECK(sparks.find("transFogLight(light, transFogAt(gl_FragCoord.xy, vStreak.w), 0.0)") != std::string::npos);
    const std::string rainSrc = ReadTextFile(Gl33Dir() / "EngineGL33_XpRain.cpp");
    const std::string rainFs = RawBlock(rainSrc, "kXpRainFS");
    REQUIRE_FALSE(rainFs.empty());
    CHECK(rainFs.find("transFogAt(") != std::string::npos);
    CHECK(rainFs.find("transFogLight(") != std::string::npos);
    CHECK(rainSrc.find("Poseidon::gl33lighting::TransFogGLSL() + kXpRainCameraGLSL + kXpRainFS") != std::string::npos);

    // The flame merge (the half-size flame target laid into the frame) reads
    // the same volume, from TransFogVolume.
    const std::string flamesSrc = ReadTextFile(Gl33Dir() / "EngineGL33_FireFlames.cpp");
    const std::string merge = FunctionBody(flamesSrc, "void EngineGL33::MergeFireFlames(PostFrame& f)");
    REQUIRE_FALSE(merge.empty());
    CHECK(merge.find("TransFogVolume(") != std::string::npos);
    CHECK(std::string(gl::FireFlameMergeSource()).find("uniform sampler3D fogVolume;") != std::string::npos);

    // The shared text compiles after the LitConstants block, with the sampler
    // and without it (UD_NO_TRANS_FOG: transFogAt then returns no fog).
    GlslangInit init;
    for (const bool sampler : {true, false})
    {
        CAPTURE(sampler);
        const std::string src = ProbeFragment(sampler);
        std::string log;
        const bool ok = Compiles(src, EShLangFragment, log);
        CAPTURE(log);
        CHECK(ok);
        CHECK((src.find("#define UD_NO_TRANS_FOG 1\n") != std::string::npos) == !sampler);
    }
    CHECK(gl::TransFogSamplerAvailable());
}

namespace
{

// A hidden window with an OpenGL 3.3 core context, torn down in reverse.
struct HiddenGlContext
{
    bool video = false;
    SDL_Window* window = nullptr;
    SDL_GLContext context = nullptr;
    std::string why;

    bool Open()
    {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            why = std::string("SDL video: ") + SDL_GetError();
            return false;
        }
        video = true;
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
        window = SDL_CreateWindow("UD translucent fog test", 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        if (!window)
        {
            why = std::string("SDL window: ") + SDL_GetError();
            return false;
        }
        context = SDL_GL_CreateContext(window);
        if (!context)
        {
            why = std::string("GL 3.3 context: ") + SDL_GetError();
            return false;
        }
        const int version = gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress));
        if (version == 0 || GLAD_VERSION_MAJOR(version) * 10 + GLAD_VERSION_MINOR(version) < 33)
        {
            why = "GL 3.3 entry points";
            return false;
        }
        GLint combined = 0;
        glGetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, &combined);
        if (combined <= gl::kTransFogUnit)
        {
            why = "too few texture units";
            return false;
        }
        return true;
    }

    ~HiddenGlContext()
    {
        if (context)
            SDL_GL_DestroyContext(context);
        if (window)
            SDL_DestroyWindow(window);
        if (video)
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
};

GLuint CompileGl(GLenum type, const std::string& src, std::string& log)
{
    const GLuint s = glCreateShader(type);
    const char* text = src.c_str();
    glShaderSource(s, 1, &text, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char buf[2048] = {};
        glGetShaderInfoLog(s, sizeof(buf), nullptr, buf);
        log = buf;
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint LinkGl(const std::string& vsSrc, const std::string& fsSrc, std::string& log)
{
    const GLuint vs = CompileGl(GL_VERTEX_SHADER, vsSrc, log);
    const GLuint fs = vs ? CompileGl(GL_FRAGMENT_SHADER, fsSrc, log) : 0;
    if (!vs || !fs)
    {
        if (vs)
            glDeleteShader(vs);
        return 0;
    }
    const GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char buf[2048] = {};
        glGetProgramInfoLog(p, sizeof(buf), nullptr, buf);
        log = buf;
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

// A quad centred on the screen, half extent quad.x in NDC, at clip w quad.y
// (so gl_FragCoord.w is 1 / quad.y: the view depth of a perspective draw).
const char kQuadVS[] = R"(#version 330 core
uniform vec2 quad;
void main() {
    vec2 p = vec2((gl_VertexID & 1) != 0 ? 1.0 : -1.0, (gl_VertexID & 2) != 0 ? 1.0 : -1.0) * quad.x;
    gl_Position = vec4(p * quad.y, 0.0, quad.y);
}
)";

const char kFlatFS[] = R"(#version 330 core
uniform vec4 colour;
layout(location = 0) out vec4 fragColor;
void main() { fragColor = colour; }
)";

constexpr int kSize = 64;
constexpr int kCells = 2;
constexpr int kSlices = 32;
constexpr float kFar = 3000.0f;
constexpr float kParticleZ = 50.0f;

// The volume's slice s (its far face): the transmittance falls and the
// light toward the eye rises with depth. The values are exact in half
// floats (multiples of 1/64 and 1/512), so the GPU holds what the CPU uses.
std::array<float, 4> SliceTexel(int s)
{
    const float n = static_cast<float>(s + 1);
    return {n * 2.0f / 512.0f, n * 3.0f / 512.0f, n * 4.0f / 512.0f, 1.0f - n / 64.0f};
}

// transFogAt on the CPU for this volume (uniform across the columns): the
// slice coordinate of the view depth, the linear filter between the two
// texels around it (clamped at the ends), and the first slice's fade in.
std::array<float, 4> FogAtOnCpu(float viewZ, float k)
{
    const float t = k < 1e-3f ? viewZ / kFar : std::log(1.0f + viewZ * (std::exp(k) - 1.0f) / kFar) / k;
    const float f = std::clamp(t, 0.0f, 1.0f) * static_cast<float>(kSlices);
    const float u = f - 1.0f; // texel space: (f - 0.5) / slices * slices - 0.5
    const float base = std::floor(u);
    const float frac = u - base;
    const int i0 = std::clamp(static_cast<int>(base), 0, kSlices - 1);
    const int i1 = std::clamp(static_cast<int>(base) + 1, 0, kSlices - 1);
    const auto a = SliceTexel(i0);
    const auto b = SliceTexel(i1);
    std::array<float, 4> v{};
    for (int c = 0; c < 4; ++c)
        v[c] = a[c] + (b[c] - a[c]) * frac;
    const float k0 = std::clamp(f, 0.0f, 1.0f);
    return {v[0] * k0, v[1] * k0, v[2] * k0, 1.0f + (v[3] - 1.0f) * k0};
}

struct Rgba
{
    float c[4] = {};
};

} // namespace

TEST_CASE("Translucent fog: a particle takes the fog at its own depth whatever land lies behind it",
          "[AirMedium][GL33][render]")
{
    REQUIRE(gl::TransFogSamplerAvailable());
    HiddenGlContext ctx;
    if (!ctx.Open())
        SKIP("no GL 3.3 context (" + ctx.why + ")");

    std::string log;
    const GLuint flat = LinkGl(kQuadVS, kFlatFS, log);
    CAPTURE(log);
    REQUIRE(flat != 0);
    const GLuint probe = LinkGl(kQuadVS, ProbeFragment(true), log);
    CAPTURE(log);
    REQUIRE(probe != 0);
    const GLuint probeNoSampler = LinkGl(kQuadVS, ProbeFragment(false), log);
    CAPTURE(log);
    REQUIRE(probeNoSampler != 0);
    CHECK(glGetUniformLocation(probe, "transFog") >= 0);
    CHECK(glGetUniformLocation(probeNoSampler, "transFog") < 0);

    // The rig's block, zero but for the translucent fog's three slots.
    const float k = rm::FogDepthK(kFar, kSlices);
    std::vector<float> lit(static_cast<size_t>(gl::LitConst::Count) * 4, 0.0f);
    auto setSlot = [&lit](int slot, float x, float y, float z, float w)
    {
        lit[static_cast<size_t>(slot) * 4 + 0] = x;
        lit[static_cast<size_t>(slot) * 4 + 1] = y;
        lit[static_cast<size_t>(slot) * 4 + 2] = z;
        lit[static_cast<size_t>(slot) * 4 + 3] = w;
    };
    setSlot(gl::LitConst::TransFogScreen, 1.0f / kSize, 1.0f / kSize, 0.0f, 0.0f);
    setSlot(gl::LitConst::TransFogRect, 0.0f, 0.0f, 1.0f, 1.0f);
    GLuint ubo = 0;
    glGenBuffers(1, &ubo);
    auto uploadLit = [&](bool on)
    {
        setSlot(gl::LitConst::TransFog, on ? kFar : 0.0f, on ? k : 0.0f, on ? static_cast<float>(kSlices) : 0.0f,
                on ? 1.0f : 0.0f);
        glBindBuffer(GL_UNIFORM_BUFFER, ubo);
        glBufferData(GL_UNIFORM_BUFFER, static_cast<GLsizeiptr>(lit.size() * sizeof(float)), lit.data(),
                     GL_DYNAMIC_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER, gl::kLitBinding, ubo);
    };
    {
        const GLuint block = glGetUniformBlockIndex(probe, "LitConstants");
        REQUIRE(block != GL_INVALID_INDEX);
        glUniformBlockBinding(probe, block, gl::kLitBinding);
        GLint blockSize = 0;
        glGetActiveUniformBlockiv(probe, block, GL_UNIFORM_BLOCK_DATA_SIZE, &blockSize);
        CHECK(blockSize == static_cast<GLint>(gl::LitConst::Count) * 16);
        // Without the sampler nothing may read the block (a driver may drop it).
        const GLuint other = glGetUniformBlockIndex(probeNoSampler, "LitConstants");
        if (other != GL_INVALID_INDEX)
            glUniformBlockBinding(probeNoSampler, other, gl::kLitBinding);
    }

    // The translucent fog volume on its unit.
    std::vector<float> volume(static_cast<size_t>(kCells * kCells * kSlices) * 4);
    for (int s = 0; s < kSlices; ++s)
        for (int i = 0; i < kCells * kCells; ++i)
        {
            const auto v = SliceTexel(s);
            for (int c = 0; c < 4; ++c)
                volume[(static_cast<size_t>(s) * kCells * kCells + static_cast<size_t>(i)) * 4 + c] = v[c];
        }
    GLuint fogTex = 0;
    glGenTextures(1, &fogTex);
    glActiveTexture(GL_TEXTURE0 + gl::kTransFogUnit);
    glBindTexture(GL_TEXTURE_3D, fogTex);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA16F, kCells, kCells, kSlices, 0, GL_RGBA, GL_FLOAT, volume.data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAX_LEVEL, 0);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(probe);
    glUniform1i(glGetUniformLocation(probe, "transFog"), gl::kTransFogUnit);

    // The frame target: half floats, as the world's.
    GLuint colorTex = 0, fbo = 0, vao = 0;
    glGenTextures(1, &colorTex);
    glBindTexture(GL_TEXTURE_2D, colorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, kSize, kSize, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);
    REQUIRE(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glViewport(0, 0, kSize, kSize);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);

    // The far land as the fog before the translucent stage leaves it: its own
    // colour through the volume's far slice (the apply's C T + S). Two of them,
    // a bright one and a dark one.
    const auto farFog = SliceTexel(kSlices - 1);
    auto foggedLand = [&farFog](float r, float g, float b)
    {
        Rgba out;
        const float c[3] = {r, g, b};
        for (int i = 0; i < 3; ++i)
            out.c[i] = c[i] * farFog[3] + farFog[i];
        out.c[3] = 1.0f;
        return out;
    };
    const Rgba bright = foggedLand(0.85f, 0.80f, 0.70f);
    const Rgba dark = foggedLand(0.04f, 0.05f, 0.03f);

    // One frame: the land, then the particle over it, alpha-blended (or added).
    auto drawFrame = [&](const Rgba& land, GLuint prog, const float particle[4], float inscatter, bool additive)
    {
        glDisable(GL_BLEND);
        glUseProgram(flat);
        glUniform2f(glGetUniformLocation(flat, "quad"), 1.0f, 1.0f);
        glUniform4f(glGetUniformLocation(flat, "colour"), land.c[0], land.c[1], land.c[2], land.c[3]);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glEnable(GL_BLEND);
        if (additive)
            glBlendFunc(GL_ONE, GL_ONE);
        else
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(prog);
        glUniform2f(glGetUniformLocation(prog, "quad"), 0.5f, kParticleZ);
        glUniform4f(glGetUniformLocation(prog, "particle"), particle[0], particle[1], particle[2], particle[3]);
        glUniform1f(glGetUniformLocation(prog, "inscatter"), inscatter);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glDisable(GL_BLEND);
        glFinish();
    };
    // Pixels well inside the particle (it covers 16 to 47) and one of the land.
    const int inside[3][2] = {{24, 24}, {32, 32}, {40, 44}};
    auto readAt = [](int x, int y)
    {
        Rgba out;
        glReadPixels(x, y, 1, 1, GL_RGBA, GL_FLOAT, out.c);
        return out;
    };
    const float tol = 1.0f / 255.0f;

    // A reddish puff, far from the air's own colour, so the fog shows on it.
    const float smoke[4] = {0.90f, 0.10f, 0.05f, 1.0f};
    const auto fog = FogAtOnCpu(kParticleZ, k);
    // The particle sits well inside the volume, in neither end slice.
    CHECK(fog[3] < 0.95f);
    CHECK(fog[3] > farFog[3]);

    SECTION("an opaque particle is the same over bright and dark land, its own C T + S")
    {
        uploadLit(true);
        drawFrame(bright, probe, smoke, 1.0f, false);
        const Rgba landBright = readAt(4, 4);
        std::vector<Rgba> overBright;
        for (const auto& p : inside)
            overBright.push_back(readAt(p[0], p[1]));
        drawFrame(dark, probe, smoke, 1.0f, false);
        const Rgba landDark = readAt(4, 4);
        // The two lands really differ behind the particle.
        CHECK(landBright.c[0] - landDark.c[0] > 0.2f);
        for (int c = 0; c < 3; ++c)
        {
            CHECK(std::fabs(landBright.c[c] - bright.c[c]) <= tol);
            CHECK(std::fabs(landDark.c[c] - dark.c[c]) <= tol);
        }
        for (size_t i = 0; i < std::size(inside); ++i)
        {
            const Rgba overDark = readAt(inside[i][0], inside[i][1]);
            for (int c = 0; c < 3; ++c)
            {
                CAPTURE(i, c, overBright[i].c[c], overDark.c[c], smoke[c], fog[c], fog[3]);
                const float expected = smoke[c] * fog[3] + fog[c];
                CHECK(std::fabs(overBright[i].c[c] - overDark.c[c]) <= tol);
                CHECK(std::fabs(overBright[i].c[c] - expected) <= 3.0f * tol);
                // And it is fogged: not the particle's own colour.
                CHECK(std::fabs(overBright[i].c[c] - smoke[c]) > 3.0f * tol);
            }
        }
    }

    SECTION("a half-transparent particle adds the same light over bright and dark land")
    {
        uploadLit(true);
        const float half[4] = {smoke[0], smoke[1], smoke[2], 0.5f};
        for (const Rgba* land : {&bright, &dark})
        {
            drawFrame(*land, probe, half, 1.0f, false);
            const Rgba px = readAt(32, 32);
            for (int c = 0; c < 3; ++c)
            {
                // What the particle laid over the land, the land's share taken out.
                const float own = (px.c[c] - land->c[c] * (1.0f - half[3])) / half[3];
                const float expected = smoke[c] * fog[3] + fog[c];
                CAPTURE(c, px.c[c], land->c[c], own, expected);
                CHECK(std::fabs(own - expected) <= 4.0f * tol);
            }
        }
    }

    SECTION("an additive particle only fades by the fog in front of it")
    {
        uploadLit(true);
        const float spark[4] = {0.30f, 0.20f, 0.10f, 1.0f};
        for (const Rgba* land : {&bright, &dark})
        {
            drawFrame(*land, probe, spark, 0.0f, true);
            const Rgba px = readAt(32, 32);
            for (int c = 0; c < 3; ++c)
            {
                const float expected = land->c[c] + spark[c] * fog[3];
                CAPTURE(c, px.c[c], expected);
                CHECK(std::fabs(px.c[c] - expected) <= 3.0f * tol);
            }
        }
    }

    SECTION("past the volume's far end a particle takes the last slice, as the land there")
    {
        uploadLit(true);
        for (const float z : {0.9995f * kFar, 1.2f * kFar})
        {
            glDisable(GL_BLEND);
            glUseProgram(flat);
            glUniform2f(glGetUniformLocation(flat, "quad"), 1.0f, 1.0f);
            glUniform4f(glGetUniformLocation(flat, "colour"), dark.c[0], dark.c[1], dark.c[2], 1.0f);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glUseProgram(probe);
            glUniform2f(glGetUniformLocation(probe, "quad"), 0.5f, z);
            glUniform4f(glGetUniformLocation(probe, "particle"), smoke[0], smoke[1], smoke[2], smoke[3]);
            glUniform1f(glGetUniformLocation(probe, "inscatter"), 1.0f);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glFinish();
            const Rgba px = readAt(32, 32);
            for (int c = 0; c < 3; ++c)
            {
                const float expected = smoke[c] * farFog[3] + farFog[c];
                CAPTURE(z, c, px.c[c], expected);
                CHECK(std::fabs(px.c[c] - expected) <= 3.0f * tol);
            }
        }
    }

    SECTION("with litTransFog.w off (the opaque stage, an interior, an overlay) the particle is its own colour")
    {
        uploadLit(false);
        for (const Rgba* land : {&bright, &dark})
        {
            drawFrame(*land, probe, smoke, 1.0f, false);
            const Rgba px = readAt(32, 32);
            for (int c = 0; c < 3; ++c)
            {
                CAPTURE(c, px.c[c]);
                CHECK(std::fabs(px.c[c] - smoke[c]) <= tol);
            }
        }
    }

    SECTION("built without the sampler (UD_NO_TRANS_FOG) the particle is its own colour")
    {
        uploadLit(true);
        drawFrame(dark, probeNoSampler, smoke, 1.0f, false);
        const Rgba px = readAt(32, 32);
        for (int c = 0; c < 3; ++c)
        {
            CAPTURE(c, px.c[c]);
            CHECK(std::fabs(px.c[c] - smoke[c]) <= tol);
        }
    }

    CHECK(glGetError() == GL_NO_ERROR);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    glDeleteVertexArrays(1, &vao);
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &colorTex);
    glDeleteTextures(1, &fogTex);
    glDeleteBuffers(1, &ubo);
    glDeleteProgram(flat);
    glDeleteProgram(probe);
    glDeleteProgram(probeNoSampler);
}

TEST_CASE("Fog before translucents: the post passes write every draw buffer whatever masks the world left",
          "[AirMedium][GL33][render]")
{
    HiddenGlContext ctx;
    if (!ctx.Open())
        SKIP("no GL 3.3 context (" + ctx.why + ")");
    GLint maxBuffers = 0;
    glGetIntegerv(GL_MAX_DRAW_BUFFERS, &maxBuffers);
    if (maxBuffers < Poseidon::gl33post::kColorMaskBuffers)
        SKIP("fewer than 8 draw buffers");

    // Eight targets, as the fog's inject and integration write per draw.
    constexpr int kN = Poseidon::gl33post::kColorMaskBuffers;
    GLuint tex[kN] = {}, fbo = 0, vao = 0;
    glGenTextures(kN, tex);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    GLenum bufs[kN];
    for (int i = 0; i < kN; ++i)
    {
        glBindTexture(GL_TEXTURE_2D, tex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, tex[i], 0);
        bufs[i] = GL_COLOR_ATTACHMENT0 + i;
    }
    glDrawBuffers(kN, bufs);
    REQUIRE(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < kN; ++i)
        glClearBufferfv(GL_COLOR, i, zero);
    std::string fs = "#version 330 core\n";
    for (int i = 0; i < kN; ++i)
        fs += "layout(location = " + std::to_string(i) + ") out vec4 o" + std::to_string(i) + ";\n";
    fs += "void main() {\n";
    for (int i = 0; i < kN; ++i)
        fs += "    o" + std::to_string(i) + " = vec4(1.0);\n";
    fs += "}\n";
    std::string log;
    const GLuint prog = LinkGl(kQuadVS, fs, log);
    CAPTURE(log);
    REQUIRE(prog != 0);
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glViewport(0, 0, 4, 4);
    glDisable(GL_DEPTH_TEST);

    // The world left the surface target's (1) and the haze's (3) writes off.
    glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glColorMaski(3, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    Poseidon::gl33post::ColorWriteMasks saved;
    saved.Save();
    Poseidon::gl33post::ColorWriteMasks::EnableAll();
    glUseProgram(prog);
    glUniform2f(glGetUniformLocation(prog, "quad"), 1.0f, 1.0f);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glFinish();
    for (int i = 0; i < kN; ++i)
    {
        glReadBuffer(GL_COLOR_ATTACHMENT0 + i);
        unsigned char px[4] = {};
        glReadPixels(1, 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        CAPTURE(i);
        CHECK(px[0] == 255);
        CHECK(px[3] == 255);
    }
    // And the world's masks back as they were.
    saved.Restore();
    for (int i = 0; i < kN; ++i)
    {
        GLboolean m[4] = {};
        glGetBooleani_v(GL_COLOR_WRITEMASK, static_cast<GLuint>(i), m);
        CAPTURE(i);
        CHECK((m[0] == GL_TRUE) == (i != 1 && i != 3));
    }
    CHECK(glGetError() == GL_NO_ERROR);
    glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glColorMaski(3, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    glDeleteVertexArrays(1, &vao);
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(kN, tex);
    glDeleteProgram(prog);
}

namespace
{

// The composite's closed form for one light (combatScatterAlong) on the CPU.
float ScatterAlongOnCpu(const float dir[3], float far, const float pos[4], float rgb, float window, float medium,
                        float perMetre)
{
    const float b = pos[0] * dir[0] + pos[1] * dir[1] + pos[2] * dir[2];
    const float h2 = std::max(pos[0] * pos[0] + pos[1] * pos[1] + pos[2] * pos[2] - b * b, 0.0f);
    const float med = std::min(medium, window);
    const float med2 = med * med;
    if (h2 >= med2)
        return 0.0f;
    const float chord = std::sqrt(med2 - h2);
    const float r0 = pos[3];
    const float H = std::sqrt(h2 + r0 * r0);
    const float t0 = std::max(b - chord, 0.0f);
    const float t1 = std::min(far, b + chord);
    if (t1 <= t0)
        return 0.0f;
    const float rim = 1.0f - h2 / med2;
    return rgb * (r0 * r0 * (std::atan((t1 - b) / H) - std::atan((t0 - b) / H)) / H * rim * rim * rim) * perMetre;
}

} // namespace

TEST_CASE("Fog before translucents: the combat lights' glow goes in before the translucents, at each one's depth",
          "[AirMedium][GL33][render]")
{
    // The composite added the combat scatter up to the opaque depth after
    // the translucents: a flash behind dense smoke glowed through it. The
    // copy-back adds it to the opaque world (mode 1) and into each slice of
    // the translucent fog volume (mode 2: the glow in front of the slice's
    // far face), so smoke covers the glow behind it and keeps the glow in
    // front of it; the composite then adds none.
    const std::string copy = gl::PostShaderSource(gl::PostShader::FogCopyBack);
    CHECK(copy.find("vec3 combatScatterAlong(vec3 dir, float far) {") != std::string::npos);
    CHECK(copy.find("o.rgb = camFold(camDecode(o.rgb) + s);") != std::string::npos);
    const std::string composite = gl::PostShaderSource(gl::PostShader::Composite);
    CHECK(CountOf(composite, "vec3 combatScatterAlong(vec3 dir, float far) {") == 1);
    CHECK(composite.find("return combatScatterAlong(dir, far);") != std::string::npos);
    const std::string postFx = ReadTextFile(Gl33Dir() / "EngineGL33_PostFX.cpp");
    CHECK(postFx.find("const bool scatterBaked = _preFog.combatFrame == GetFrameCounter();") != std::string::npos);
    CHECK(postFx.find("f.combatScatter && !scatterBaked ? _combat.exposure : 0.0f") != std::string::npos);
    const std::string pre = ReadTextFile(Gl33Dir() / "EngineGL33_PreFog.cpp");
    const std::string copyBack =
        FunctionBody(pre, "bool EngineGL33::PreFogCopyBack(unsigned int tex, const PostFrame& f)");
    REQUIRE_FALSE(copyBack.empty());
    CHECK(copyBack.find("SetCombatScatterUniforms(prog, combat ? _combat.exposure : 0.0f);") != std::string::npos);
    CHECK(copyBack.find("Poseidon::render::blend::AdditiveKeepAlpha();") != std::string::npos);
    CHECK(copyBack.find("DrawTo(_preFog.transFbos[static_cast<size_t>(s)], _preFog.cellsX, _preFog.cellsY);") !=
          std::string::npos);
    CHECK(copyBack.find("_preFog.combatFrame = GetFrameCounter();") != std::string::npos);

    GlslangInit init;
    for (const auto shader : {gl::PostShader::FogCopyBack, gl::PostShader::Composite})
    {
        std::string log;
        const bool ok = Compiles(gl::PostShaderSource(shader), EShLangFragment, log);
        CAPTURE(gl::PostShaderName(shader), log);
        CHECK(ok);
    }

    HiddenGlContext ctx;
    if (!ctx.Open())
        SKIP("no GL 3.3 context (" + ctx.why + ")");
    std::string log;
    const GLuint prog = LinkGl(gl::PostShaderSource(gl::PostShader::Vertex), copy, log);
    CAPTURE(log);
    REQUIRE(prog != 0);
    constexpr int kCells = 8;
    GLuint target = 0, src = 0, depth = 0, fbo = 0, vao = 0;
    glGenTextures(1, &target);
    glBindTexture(GL_TEXTURE_2D, target);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, kCells, kCells, 0, GL_RGBA, GL_FLOAT, nullptr);
    glGenTextures(1, &src);
    glBindTexture(GL_TEXTURE_2D, src);
    std::vector<float> srcPx(static_cast<size_t>(kCells * kCells) * 4, 0.25f);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, kCells, kCells, 0, GL_RGBA, GL_FLOAT, srcPx.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenTextures(1, &depth);
    glBindTexture(GL_TEXTURE_2D, depth);
    const std::vector<float> ones(static_cast<size_t>(kCells * kCells), 1.0f);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, kCells, kCells, 0, GL_RED, GL_FLOAT, ones.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    REQUIRE(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glViewport(0, 0, kCells, kCells);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, src);
    glActiveTexture(GL_TEXTURE0 + 5);
    glBindTexture(GL_TEXTURE_2D, depth);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(glGetUniformLocation(prog, "srcTex"), 0);
    glUniform1i(glGetUniformLocation(prog, "depthTex"), 5);
    // A 90 degree view (1/_11 = 1/_22 = 1), the whole target the 3D viewport.
    glUniform4f(glGetUniformLocation(prog, "projInfo"), 1.0f, -0.1f, 1.0f, 1.0f);
    glUniform4f(glGetUniformLocation(prog, "depthMap"), 1.0f, 0.0f, 0.0f, 0.0f);
    glUniform4f(glGetUniformLocation(prog, "worldRect"), 0.0f, 0.0f, 1.0f, 1.0f);
    // The centre cell's ray (cell 4 of 8: ndc 0.125 across and up).
    const float ndc = (static_cast<float>(kCells / 2) + 0.5f) / kCells * 2.0f - 1.0f;
    float dir[3] = {ndc, ndc, 1.0f};
    const float len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + 1.0f);
    for (float& d : dir)
        d /= len;
    // One flash 20 m along that ray: core 0.3 m, its lit air 1.5 m round it.
    const float light[4] = {20.0f * dir[0], 20.0f * dir[1], 20.0f * dir[2], 0.3f};
    const float perMetre = 0.5f;
    glUniform4f(glGetUniformLocation(prog, "scatterParams"), 1.0f, perMetre, 300.0f, 0.0f);
    glUniform4fv(glGetUniformLocation(prog, "scatterPos"), 1, light);
    const float rgb[4] = {4.0f, 2.0f, 1.0f, 100.0f};
    glUniform4fv(glGetUniformLocation(prog, "scatterRgb"), 1, rgb);
    const float med[4] = {1.5f, 0.0f, 0.0f, 0.0f};
    glUniform4fv(glGetUniformLocation(prog, "scatterMed"), 1, med);
    auto centre = [&]()
    {
        std::array<float, 4> px{};
        glReadPixels(kCells / 2, kCells / 2, 1, 1, GL_RGBA, GL_FLOAT, px.data());
        return px;
    };

    SECTION("mode 0 copies the frame")
    {
        glUniform4f(glGetUniformLocation(prog, "copyMode"), 0.0f, 0.0f, 1.0f, 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glFinish();
        const auto px = centre();
        for (int c = 0; c < 4; ++c)
            CHECK(px[c] == 0.25f);
    }

    SECTION("mode 2: a slice in front of the flash holds none of its glow, one behind it all of it")
    {
        glUniform4f(glGetUniformLocation(prog, "copyMode"), 2.0f, 0.0f, 1.0f, 0.0f);
        for (const float z : {10.0f, 19.0f, 20.0f, 40.0f})
        {
            glUniform4f(glGetUniformLocation(prog, "copyGrid"), static_cast<float>(kCells), static_cast<float>(kCells),
                        z, 0.0f);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glFinish();
            const auto px = centre();
            const float expected = ScatterAlongOnCpu(dir, z * len, light, rgb[0], rgb[3], med[0], perMetre);
            CAPTURE(z, px[0], expected);
            CHECK(std::fabs(px[0] - expected) <= 1e-4f + 1e-3f * expected);
            CHECK(px[3] == 1.0f);
            if (z < 18.0f)
                CHECK(px[0] == 0.0f);
            if (z > 30.0f)
                CHECK(px[0] > 0.01f);
        }
    }

    SECTION("mode 1 adds the glow up to the opaque depth (the sky here) like the composite, in the frame's coding")
    {
        glUniform4f(glGetUniformLocation(prog, "copyMode"), 1.0f, 0.0f, 1.0f, 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glFinish();
        const auto px = centre();
        const float s = ScatterAlongOnCpu(dir, 300.0f * len, light, rgb[0], rgb[3], med[0], perMetre);
        float lin = std::pow(0.25f, 2.2f);
        lin += (1.0f - lin) * (1.0f - std::exp(-s));
        CAPTURE(px[0], s);
        CHECK(s > 0.01f);
        CHECK(std::fabs(px[0] - std::pow(lin, 1.0f / 2.2f)) <= 1e-3f);
        CHECK(px[3] == 0.25f); // the ambient share kept
    }

    CHECK(glGetError() == GL_NO_ERROR);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    glDeleteVertexArrays(1, &vao);
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &target);
    glDeleteTextures(1, &src);
    glDeleteTextures(1, &depth);
    glDeleteProgram(prog);
}

TEST_CASE("Fog before translucents: masks, multisample state, first frame, flame cover, dither, rain, air columns",
          "[AirMedium][Graphics][Shaders]")
{
    const std::string pre = ReadTextFile(Gl33Dir() / "EngineGL33_PreFog.cpp");
    // The world's colour masks, alpha-to-coverage, alpha-to-one and sample
    // mask: off (all writes on) for the passes and the copy-back, back after.
    CHECK(pre.find("masks.Save();") != std::string::npos);
    CHECK(pre.find("glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);") != std::string::npos);
    CHECK(pre.find("glDisable(GL_SAMPLE_ALPHA_TO_ONE);") != std::string::npos);
    CHECK(pre.find("glDisable(GL_SAMPLE_MASK);") != std::string::npos);
    CHECK(pre.find("masks.Restore();") != std::string::npos);
    CHECK(pre.find("Enable(GL_SAMPLE_ALPHA_TO_ONE, a2one);") != std::string::npos);
    const std::string postFx = ReadTextFile(Gl33Dir() / "EngineGL33_PostFX.cpp");
    const std::string begin = FunctionBody(postFx, "void EngineGL33::BeginPostFullscreen()");
    CHECK(begin.find("Poseidon::gl33post::ColorWriteMasks::EnableAll();") != std::string::npos);
    // The first frame and a resize: the post targets made here, not the old
    // order at the end of the frame.
    const std::string fogBefore = FunctionBody(pre, "void EngineGL33::FogBeforeTranslucents()");
    REQUIRE_FALSE(fogBefore.empty());
    CHECK(fogBefore.find("const bool made = EnsurePostResources(w, h);") != std::string::npos);
    CHECK(
        fogBefore.find(
            "|| _post.w != w || _post.h != h || !_post.colorFbo || !_post.depthFbo || !_post.vao)\n        return;") ==
        std::string::npos);
    // The fog's apply dithers into the 8-bit frame when it runs before the
    // translucents (the copy-back quantises it).
    const std::string fog = ReadTextFile(Gl33Dir() / "EngineGL33_PostFog.cpp");
    CHECK(fog.find("Set4(apply, \"fogApply\", _preFog.building ? 1.0f : 0.0f,") != std::string::npos);
    // The smoke drawn again into the half-resolution flame cover maps its
    // fragments to the frame by the cover's pixels.
    const std::string flames = ReadTextFile(Gl33Dir() / "EngineGL33_FireFlames.cpp");
    const std::string coverOn = FunctionBody(flames, "bool EngineGL33::BeginFireFlameCover()");
    const std::string coverOff = FunctionBody(flames, "void EngineGL33::EndFireFlameCover()");
    CHECK(coverOn.find("SetTransFogScreenScale(static_cast<float>(FlameScale()));") != std::string::npos);
    CHECK(coverOff.find("SetTransFogScreenScale(1.0f);") != std::string::npos);
    const std::string scale = FunctionBody(pre, "void EngineGL33::SetTransFogScreenScale(float scale)");
    CHECK(scale.find("scale / static_cast<float>(w)") != std::string::npos);
    CHECK(scale.find("UploadLitSlots(LitConst::TransFogScreen, 1);") != std::string::npos);
    // The world-space rain takes the volume after EndWorldScene.
    const std::string draws = FunctionBody(pre, "void EngineGL33::SetTransFogDraws(bool on, bool afterWorld)");
    CHECK(draws.find("(!_worldSceneEnded || afterWorld)") != std::string::npos);
    // The air march: a sky column's haze visibility and mist to the far
    // plane (the volume's air does not switch at a ridge).
    const std::string march = gl::PostShaderSource(gl::PostShader::AirMarch);
    CHECK(march.find("float colLen = sky ? airColumn.x * lenPerZ : rayLen;") != std::string::npos);
    CHECK(march.find("if (nv > 0 && colLen > airSun.w) {") != std::string::npos);
    CHECK(march.find("!sky && rayLen > airSun.w") == std::string::npos);
    const std::string air = ReadTextFile(Gl33Dir() / "EngineGL33_PostAir.cpp");
    CHECK(air.find("Set4(prog, \"airColumn\", _preFog.building ? std::min(zFar, 6e4f) : 0.0f, 0.0f, 0.0f, 0.0f);") !=
          std::string::npos);
    GlslangInit init;
    std::string log;
    const bool ok = Compiles(march, EShLangFragment, log);
    CAPTURE(log);
    CHECK(ok);
}
TEST_CASE("Translucent fog: the sampler threshold covers every remastered program with the volume",
          "[AirMedium][Graphics][Shaders]")
{
    // A context with fewer fragment units than the busiest remastered program
    // reads (the volume's sampler included) must build the prelude without
    // it, or that program fails to link. Count the active samplers of each
    // main (glslang's reflection of the fragment stage).
    REQUIRE(gl::TransFogSamplerAvailable());
    GlslangInit init;
    int most = 0;
    for (int ps = 0; ps <= 3; ++ps) // PSNormal, PSDetail, PSGrass, PSWater
    {
        const std::string src = std::string(gl::RemasterFragmentCommon()) + gl::RemasterFragmentMain(ps);
        glslang::TShader shader(EShLangFragment);
        const char* strings[1] = {src.c_str()};
        shader.setStrings(strings, 1);
        shader.setEnvInput(glslang::EShSourceGlsl, EShLangFragment, glslang::EShClientNone, 0);
        const bool parsed = shader.parse(GetDefaultResources(), 330, false, EShMsgDefault);
        CAPTURE(ps, shader.getInfoLog());
        REQUIRE(parsed);
        glslang::TProgram program;
        program.addShader(&shader);
        REQUIRE(program.link(EShMsgDefault));
        REQUIRE(program.buildReflection());
        int samplers = 0;
        for (int i = 0; i < program.getNumUniformVariables(); ++i)
        {
            // The GL type enums of the sampler kinds (GL_SAMPLER_1D to
            // GL_SAMPLER_2D_RECT_SHADOW, the array, shadow, integer and
            // multisample ones).
            const int t = program.getUniform(i).glDefineType;
            if ((t >= GL_SAMPLER_1D && t <= GL_SAMPLER_2D_RECT_SHADOW) ||
                (t >= GL_SAMPLER_1D_ARRAY && t <= GL_SAMPLER_CUBE_SHADOW) ||
                (t >= GL_INT_SAMPLER_1D && t <= GL_UNSIGNED_INT_SAMPLER_BUFFER) ||
                (t >= GL_SAMPLER_2D_MULTISAMPLE && t <= GL_UNSIGNED_INT_SAMPLER_2D_MULTISAMPLE_ARRAY))
                ++samplers;
        }
        CAPTURE(ps, samplers);
        CHECK(samplers <= gl::kTransFogMinUnits);
        most = std::max(most, samplers);
    }
    // The threshold is the busiest program's count, not more (a context with
    // exactly that many units keeps the volume).
    CHECK(most == gl::kTransFogMinUnits);
}