#include <catch2/catch_test_macros.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>

#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

// The fog in front of the draws that do not go through the remastered prelude
// (EngineGL33_PreFog.cpp, TransFogGLSL): after the fog before the translucent
// stage the frame behind them is fogged by its own depth, so the fire
// spread's flames and sparks drawn straight into the frame, the flame merge
// and the world-space rain each take the fog in front of them at their own
// depth from the translucent fog volume, by the rule of their blend (alpha:
// light T + S; additive: light T; premultiplied: light T + S coverage).

namespace
{

namespace gl = Poseidon::gl33lighting;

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

// The body of a function in a source file, from its signature to the next
// function at column 0 (enough for the checks below).
std::string FunctionText(const std::string& src, const std::string& signature)
{
    const size_t at = src.find(signature);
    if (at == std::string::npos)
        return {};
    const size_t end = src.find("\n}\n", at);
    return src.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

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

} // namespace

TEST_CASE("Translucent fog: the flames drawn straight into the frame take the fog at their depth",
          "[AirMedium][Graphics][Shaders][firespread]")
{
    const std::string fogText = gl::TransFogGLSL();
    REQUIRE_FALSE(fogText.empty());
    for (const bool flipbook : {true, false})
    {
        CAPTURE(flipbook);
        const std::string fs = gl::FireFlameFragmentSource(flipbook);
        // The shared fog once, after the LitConstants block it reads.
        CHECK(CountOf(fs, fogText) == 1);
        const size_t lit = fs.find(gl::LitConstantsBlock());
        const size_t fog = fs.find(fogText);
        REQUIRE(lit != std::string::npos);
        REQUIRE(fog != std::string::npos);
        CHECK(fog > lit);
        CHECK(fs.find("transFogAt(") != std::string::npos);
        // Straight into the frame (flameOut.x): premultiplied, so the light
        // through the fog plus the air's light as far as the flame covers.
        const size_t frame = fs.find("if (flameOut.x > 0.5) {");
        const size_t linear = fs.find("fragColor = vec4(lit, trans);");
        const size_t at = fs.find("vec4 tFog = transFogAt(gl_FragCoord.xy, fogZ);");
        REQUIRE(frame != std::string::npos);
        REQUIRE(linear != std::string::npos);
        REQUIRE(at != std::string::npos);
        CHECK(at > frame);
        CHECK(at < linear); // the linear (half-size) target leaves the fog to the merge
        CHECK(fs.find("float fogZ = gFlameViewZ >= 0.0 ? gFlameViewZ : 1.0 / max(gl_FragCoord.w, 1e-6);") !=
              std::string::npos);
        CHECK(fs.find("camFold(transFogLight(lit * kFlameCamGain, tFog, occ))") != std::string::npos);
        CHECK(fs.find("pow(transFogLight(flameTonemap(lit), tFog, occ), vec3(1.0 / 2.2))") != std::string::npos);
        // The classic fog's far edge stays.
        CHECK(fs.find("float fogKeep = clamp(min(vFogKeep * (1.0 + litHaze.x), 1.0), 0.0, 1.0);") != std::string::npos);
    }
    // The program points the volume's sampler at its unit.
    const std::string draw = ReadTextFile(Gl33Dir() / "EngineGL33_FireFlames.cpp");
    CHECK(draw.find("glUniform1i(transFog, kTransFogUnit);") != std::string::npos);
}

TEST_CASE("Translucent fog: the sparks drawn straight into the frame only dim by it",
          "[AirMedium][Graphics][Shaders][firespread]")
{
    const std::string fs = gl::FireSparkFragmentSource();
    const std::string fogText = gl::TransFogGLSL();
    CHECK(CountOf(fs, fogText) == 1);
    const size_t lit = fs.find(gl::LitConstantsBlock());
    const size_t fog = fs.find(fogText);
    REQUIRE(lit != std::string::npos);
    REQUIRE(fog != std::string::npos);
    CHECK(fog > lit);
    // Additive: light T, at the streak's own depth (its quad is drawn flat on
    // the screen, so gl_FragCoord.w says nothing of it).
    CHECK(fs.find("light = transFogLight(light, transFogAt(gl_FragCoord.xy, vStreak.w), 0.0);") != std::string::npos);
    const size_t frame = fs.find("if (sparkOut.x > 0.5) {");
    const size_t at = fs.find("transFogAt(gl_FragCoord.xy, vStreak.w)");
    const size_t linear = fs.find("fragColor = vec4(light, 1.0);");
    REQUIRE(frame != std::string::npos);
    REQUIRE(linear != std::string::npos);
    CHECK(at > frame);
    CHECK(at < linear);
    // The classic fog's far edge stays.
    CHECK(fs.find("float fog = clamp(min(vFogKeep * (1.0 + litHaze.x), 1.0), 0.0, 1.0);") != std::string::npos);
    const std::string draw = ReadTextFile(Gl33Dir() / "EngineGL33_FireSparks.cpp");
    CHECK(draw.find("glUniform1i(transFog, kTransFogUnit);") != std::string::npos);
}

TEST_CASE("Translucent fog: the flame merge reads the translucent fog volume",
          "[AirMedium][Graphics][Shaders][firespread]")
{
    const std::string merge = gl::FireFlameMergeSource();
    CHECK(merge.find("uniform sampler3D fogVolume;") != std::string::npos);
    CHECK(merge.find("textureLod(fogVolume, vec3(cuv, (f - 0.5) / flameFogDepth.z), 0.0)") != std::string::npos);
    CHECK(merge.find("if (flameMerge.z > 0.5 && zw.y > 1e-5) {") != std::string::npos);
    // The merge's driver takes the volume and its layout from TransFogVolume
    // (the volumetric fog's or the air pass's), no longer the fog's own.
    const std::string draw = ReadTextFile(Gl33Dir() / "EngineGL33_FireFlames.cpp");
    const std::string mergeFn = FunctionText(draw, "void EngineGL33::MergeFireFlames(PostFrame& f)");
    REQUIRE_FALSE(mergeFn.empty());
    CHECK(mergeFn.find("TransFogVolume(") != std::string::npos);
    CHECK(mergeFn.find("Set4(fl.mergeProg, \"flameFogDepth\", fogLayout[0], fogLayout[1], fogLayout[2], 0.0f);") !=
          std::string::npos);
    CHECK(mergeFn.find("glBindTexture(GL_TEXTURE_3D, fogTex);") != std::string::npos);
    CHECK(mergeFn.find("_fog.integTex") == std::string::npos);
}

TEST_CASE("Translucent fog: the world-space rain takes it in place of the analytic fog",
          "[AirMedium][Graphics][Shaders][firespread]")
{
    const std::string body = ReadTextFile(Gl33Dir() / "EngineGL33_XpRain.cpp");
    const std::string camera = RawBlock(body, "kXpRainCameraGLSL");
    const std::string vsBody = RawBlock(body, "kXpRainVS");
    const std::string fsBody = RawBlock(body, "kXpRainFS");
    REQUIRE_FALSE(camera.empty());
    REQUIRE_FALSE(vsBody.empty());
    REQUIRE_FALSE(fsBody.empty());
    // The sources as CompileXpRain joins them.
    CHECK(body.find("std::string(\"#version 330 core\\n\") + kXpRainCameraGLSL + kXpRainVS") != std::string::npos);
    CHECK(body.find("Poseidon::gl33lighting::LitConstantsBlock() +") != std::string::npos);
    CHECK(body.find("Poseidon::gl33lighting::TransFogGLSL() + kXpRainCameraGLSL + kXpRainFS") != std::string::npos);
    const std::string vs = std::string("#version 330 core\n") + camera + vsBody;
    const std::string fs =
        std::string("#version 330 core\n") + gl::LitConstantsBlock() + gl::TransFogGLSL() + camera + fsBody;
    // The drop's fog: through the volume at its own depth while litTransFog.w
    // is 1 (the alpha rule, the volume's light taken to the drop's exposure),
    // else the analytic fog exactly as before.
    CHECK(fs.find("transFogAt(") != std::string::npos);
    CHECK(fsBody.find("if (litTransFog.w < 0.5) return vColor;") != std::string::npos);
    CHECK(fsBody.find("vec4 tFog = transFogAt(fogXY, vViewZ);") != std::string::npos);
    CHECK(fsBody.find("transFogLight(vLight.rgb, vec4(tFog.rgb * rnFog.x, tFog.a), 1.0)") != std::string::npos);
    CHECK(vsBody.find("float T = exp(-dist * rnMisc.y);") != std::string::npos);
    CHECK(vsBody.find("vec3 col = cameraDisplay(mix(rnSky.rgb, L, T));") != std::string::npos);
    CHECK(vsBody.find("vColor = vec4(col, a0 * T);") != std::string::npos);
    // Both compile as GLSL 330.
    glslang::InitializeProcess();
    std::string log;
    const bool okV = Compiles(vs, EShLangVertex, log);
    CAPTURE(log);
    CHECK(okV);
    const bool okF = Compiles(fs, EShLangFragment, log);
    CAPTURE(log);
    CHECK(okF);
    glslang::FinalizeProcess();
    // The draw: the rig's block on its binding, the volume's sampler on its
    // unit, litTransFog.w on around the draw only after the fog before the
    // translucent stage, the volume bound and the unit put back.
    const std::string draw = FunctionText(body, "void EngineGL33::PostXpRain(const PostFrame& f, bool nightLights)");
    REQUIRE_FALSE(draw.empty());
    CHECK(body.find("glUniformBlockBinding(prog, block, Poseidon::gl33lighting::kLitBinding);") != std::string::npos);
    CHECK(body.find("SetInt(prog, \"transFog\", Poseidon::gl33lighting::kTransFogUnit);") != std::string::npos);
    CHECK(draw.find("PreFogFrame()") != std::string::npos);
    CHECK(draw.find("TransFogVolume(") != std::string::npos);
    const size_t on = draw.find("SetTransFogDraws(true, /*afterWorld*/ true);");
    const size_t drawCall = draw.find("glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, drops);");
    const size_t off = draw.find("SetTransFogDraws(false);");
    REQUIRE(on != std::string::npos);
    REQUIRE(drawCall != std::string::npos);
    REQUIRE(off != std::string::npos);
    CHECK(on < drawCall);
    CHECK(drawCall < off);
    CHECK(draw.find("glBindTexture(GL_TEXTURE_3D, static_cast<GLuint>(prevTransFogTex));") != std::string::npos);
}
