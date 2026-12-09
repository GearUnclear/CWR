// Remastered lighting: post pass at the world/HUD boundary.
//
// World::Draw calls Engine::EndWorldScene() after the 3D scene and before the
// map, HUD and dialogs. When the remastered lighting and its post effects are
// on, it runs a fixed list of stages (Poseidon::remaster::PostStage,
// Graphics/Remaster/PostStages.hpp) on one PostFrame. PlanPostStages decides
// from the knobs and the frame which stages run; each stage that runs ends
// with its own GPU mark. The stages with a pass today, in order:
//   - Resolve: the multisampled frame target (colour with the ambient share
//     in alpha, depth and stencil) into single-sample textures;
//   - LinearDepth: half-resolution view depth in metres, for the stages that
//     trace or upsample at half resolution: the reflections, the air pass
//     and the linear depth debug view (debug=5), so it runs only with them;
//   - TagReadout and Ssr (EngineGL33_PostSsr.cpp): the screen-space
//     reflections' surface tags out of the resolved stencil, and the
//     reflections traced at half resolution and laid on the frame; the
//     stages after them read that frame (PostFrame::frameColor);
//   - Ao: ambient occlusion (Alchemy/SAO style) at half resolution from the
//     depth buffer, blurred with a depth-aware separable filter;
//   - Air (EngineGL33_PostAir.cpp): sun beams, headlight cones, the aerial
//     haze and the valley mist, marched at half resolution on the linear depth
//     and applied at full resolution over the frame the stages before it
//     left (PostFrame::frameColor) into airOutTex, which the bloom and the
//     composite then read in place of that frame. Its beams replace the
//     shafts;
//   - Bloom: a five-level bloom chain from the bright parts of the image;
//   - Shafts: a radial blur of the visible sky toward the sun;
//   - Composite: back into the frame target. Occlusion darkens only the sky
//     light: the remastered shaders store one minus each opaque pixel's sky
//     light share in the colour alpha (blended draws keep the destination
//     alpha), so a sunlit wall next to a corner keeps its sunlight and pre-lit
//     or alpha-to-coverage pixels (alpha 1) are left alone. Bloom and shafts
//     add in linear light with a soft screen-style add that can never clip,
//     and leave the frame exactly as it was where they are zero (the frame is
//     already tonemapped: no second curve). The shafts are light scattered
//     by the air in front of each pixel, so they grow with its distance
//     (LightRig ShaftInscatter): a nearby vehicle is not veiled. A dither
//     hides banding;
//   - Temporal and Sharpen (EngineGL33_PostTemporal.cpp): the TAA resolve of
//     the jittered frame with its history, then a bounded sharpen back into
//     the frame target; with TAA off, Sharpen alone is the luma sharpen
//     (contrast-adaptive, brightness only). When Sharpen runs the
//     composite draws into the TAA input instead of the frame target;
//   - DebugView: a diagnostic view of a post buffer over the frame.
// The other stage of the list (combat scatter) lands with its feature. The
// HUD then draws on top, untouched.
//
// The shaders live in EngineGL33_PostShaders.cpp, which has no GL code, so the
// unit tests compile the sources the engine builds (PostShaderSource in
// EngineGL33_Lighting.hpp).
//
// All GL state the stages touch is restored or the bind caches invalidated;
// the stages bind their inputs to kPostUnits (EngineGL33_Lighting.hpp), never
// to texture unit 1 (its sampler object belongs to ApplyPipeline).

#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>
#include <PoseidonGL33/EngineGL33_PostPass.hpp>
#include <PoseidonGL33/EngineGL33_XpPost.hpp>
#include <PoseidonGL33/GL33BindCache.hpp>
#include <Poseidon/Graphics/Core/GLBlendState.hpp>
#include <Poseidon/Graphics/Core/GLDepthStencilState.hpp>
#include <Poseidon/Graphics/Core/GLPipelineState.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/World/Scene/Camera/Camera.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace
{

// Post constants shared with the lab (tests/rendering/lighting_lab/postfx.py).
constexpr float kAoRadius = 1.2f;      // metres
constexpr float kAoFadeStart = 120.0f; // metres: AO fades out with distance
constexpr float kAoFadeEnd = 250.0f;
constexpr float kBloomThreshold = 0.82f; // linear peak where bloom starts
constexpr float kBloomKnee = 0.12f;

// Experiment switches of the occlusion lane (graphics-experimental, xp-ambientocc), read once
// from the environment, all off by default (the frame then is the tip's):
//   POSEIDON_XP_AO_FAR=1   the horizon occlusion reaches past 300 m: it fades out from
//                          farFadeStart to farFadeEnd, and its world radius grows with the
//                          depth (farRadiusPerM), so a house's foot, a tree's base and a
//                          hedge at 300 to 900 m keep their contact darkening;
//   POSEIDON_XP_CONTACT=1  the contact shadows march farther (a near-constant length on screen,
//                          up to contactLenCap metres) with more steps, out to
//                          contactMaxZ, so small casters the far cascades miss (a wheel, a
//                          bush, a fence post, a soldier at 60 to 150 m) keep a sun shadow;
//   POSEIDON_XP_AO_VIEW=1  diagnostic: the composite shows the occlusion times the contact
//                          shadow (the surfaces path's debug view 4) whatever the knob says.
// The numbers below are the defaults; POSEIDON_XP_AO_FAR_FADE0, _FADE1, _RPM and
// POSEIDON_XP_CONTACT_MAXZ, _FADE0, _CAP override them (metres; for tuning runs without a rebuild).
struct XpAoSwitches
{
    bool aoFar = false;
    bool contact = false;
    bool aoView = false;
    float farFadeStart = 450.0f;    // metres of view depth
    float farFadeEnd = 900.0f;      // metres
    float farRadiusPerM = 0.012f;   // world radius per metre of depth (4 m from 333 m on)
    float contactMaxZ = 150.0f;     // metres: no contact march past this ...
    float contactFadeStart = 90.0f; // ... faded out from here
    float contactLenCap = 4.0f;     // metres: the march's longest reach
};

bool XpEnvOn(const char* name)
{
    const char* v = std::getenv(name);
    return v && v[0] != '\0' && !(v[0] == '0' && v[1] == '\0');
}

void XpEnvFloat(const char* name, float& value, float lo, float hi)
{
    const char* v = std::getenv(name);
    if (!v || !v[0])
        return;
    char* end = nullptr;
    const float f = std::strtof(v, &end);
    if (end != v && std::isfinite(f))
        value = std::clamp(f, lo, hi);
}

const XpAoSwitches& XpAo()
{
    static const XpAoSwitches s = []
    {
        XpAoSwitches r;
        r.aoFar = XpEnvOn("POSEIDON_XP_AO_FAR");
        r.contact = XpEnvOn("POSEIDON_XP_CONTACT");
        r.aoView = XpEnvOn("POSEIDON_XP_AO_VIEW");
        XpEnvFloat("POSEIDON_XP_AO_FAR_FADE0", r.farFadeStart, 50.0f, 5000.0f);
        XpEnvFloat("POSEIDON_XP_AO_FAR_FADE1", r.farFadeEnd, 60.0f, 6000.0f);
        r.farFadeEnd = std::max(r.farFadeEnd, r.farFadeStart + 10.0f);
        XpEnvFloat("POSEIDON_XP_AO_FAR_RPM", r.farRadiusPerM, 0.0f, 0.1f);
        XpEnvFloat("POSEIDON_XP_CONTACT_MAXZ", r.contactMaxZ, 10.0f, 1000.0f);
        XpEnvFloat("POSEIDON_XP_CONTACT_FADE0", r.contactFadeStart, 5.0f, 1000.0f);
        r.contactFadeStart = std::min(r.contactFadeStart, r.contactMaxZ - 1.0f);
        XpEnvFloat("POSEIDON_XP_CONTACT_CAP", r.contactLenCap, 0.12f, 20.0f);
        LOG_INFO(Graphics,
                 "GL33 post: xp occlusion switches ao_far={} ({}..{} m, {} m/m) contact={} ({}..{} m, cap {} m) "
                 "ao_view={}",
                 r.aoFar ? 1 : 0, r.farFadeStart, r.farFadeEnd, r.farRadiusPerM, r.contact ? 1 : 0, r.contactFadeStart,
                 r.contactMaxZ, r.contactLenCap, r.aoView ? 1 : 0);
        return r;
    }();
    return s;
}

GLuint CompilePostShader(GLenum type, const char* src, const char* name)
{
    std::string overrideSource;
    if (LoadShaderOverride(name, overrideSource))
        src = overrideSource.c_str();
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOG_ERROR(Graphics, "GL33 post: shader compile error [{}]: {}", name, log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint LinkPostProgram(GLuint vs, const char* fsSrc, const char* name)
{
    GLuint fs = CompilePostShader(GL_FRAGMENT_SHADER, fsSrc, name);
    if (!vs || !fs)
    {
        if (fs)
            glDeleteShader(fs);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[1024];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        LOG_ERROR(Graphics, "GL33 post: program link error [{}]: {}", name, log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

GLuint MakeTexture(GLenum internalFormat, GLenum format, GLenum type, int w, int h, bool linear)
{
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    return t;
}

GLuint MakeFbo(GLenum attachment, GLuint tex)
{
    GLuint f = 0;
    glGenFramebuffers(1, &f);
    glBindFramebuffer(GL_FRAMEBUFFER, f);
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, tex, 0);
    return f;
}

} // namespace

namespace rm = Poseidon::remaster;
// The helpers of the fullscreen stages (EngineGL33_PostPass.hpp).
using namespace Poseidon::gl33post;

void EngineGL33::DestroyPostTargets()
{
    auto delTex = [](unsigned int& t)
    {
        if (t)
        {
            GL33Bind::OnTexDeleted(t);
            glDeleteTextures(1, &t);
        }
        t = 0;
    };
    auto delFbo = [](unsigned int& f)
    {
        if (f)
            glDeleteFramebuffers(1, &f);
        f = 0;
    };
    PostTargets& p = _post;
    delFbo(p.colorFbo);
    delFbo(p.depthFbo);
    delFbo(p.aoFbo[0]);
    delFbo(p.aoFbo[1]);
    delFbo(p.shaftFbo);
    delFbo(p.linDepthFbo);
    delFbo(p.taaInFbo);
    delFbo(p.histFbo[0]);
    delFbo(p.histFbo[1]);
    delFbo(p.opaqueFbo);
    delFbo(p.airMarchFbo);
    delFbo(p.airFbo[0]);
    delFbo(p.airFbo[1]);
    delFbo(p.airMeanFbo);
    delFbo(p.airOutFbo);
    delFbo(p.surfFbo);
    delTex(p.surfTex);
    for (int i = 0; i < 2; ++i)
    {
        delFbo(p.gtaoHistFbo[i]);
        delTex(p.gtaoHistTex[i]);
    }
    delFbo(p.meterFbo);
    delTex(p.meterTex);
    DestroyCamera();
    for (int i = 0; i < PostTargets::kBloomMaxLevels; ++i)
    {
        delFbo(p.bloomFbo[i]);
        delTex(p.bloomTex[i]);
    }
    delTex(p.colorTex);
    delTex(p.depthTex);
    delTex(p.aoTex[0]);
    delTex(p.aoTex[1]);
    delTex(p.shaftTex);
    delTex(p.linDepthTex);
    delTex(p.taaInTex);
    delTex(p.histTex[0]);
    delTex(p.histTex[1]);
    delTex(p.opaqueTex);
    delTex(p.airTex[0]);
    delTex(p.airTex[1]);
    delTex(p.airMistTex);
    delTex(p.airMeanTex);
    delTex(p.airOutTex);
    p.w = p.h = 0;
    p.histW = p.histH = 0;
    _taa.history.exists = false; // the TAA history went with its targets
    DestroySsrTargets();
    DestroyFarSlice(); // its put-back target holds the resolved depth
    DestroyHazePost(); // [garagon haze]
}

void EngineGL33::DestroyPostPrograms()
{
    PostTargets& p = _post;
    // One list: every program PostTargets owns.
    for (unsigned int* prog :
         {&p.progAo, &p.progAoBlur, &p.progBloomDown, &p.progBloomUp, &p.progShafts, &p.progComposite,
          &p.progLinearDepth, &p.progDebugDepth, &p.progTaa, &p.progTaaSharpen, &p.progLumaSharpen, &p.progAirMarch,
          &p.progAirBlur, &p.progAirMean, &p.progAirApply, &p.progGtao, &p.progGtaoAccum, &p.progMeter,
          &p.progTaaUp, &_farSlice.prog})
    {
        if (*prog)
            glDeleteProgram(*prog);
        *prog = 0;
    }
    // The experimental switches' programs (EngineGL33_XpPost.hpp).
    for (unsigned int* prog : {&p.progXpCas, &p.progXpBloomDown, &p.progXpBloomUp})
    {
        if (*prog)
            glDeleteProgram(*prog);
        *prog = 0;
    }
    if (p.vao)
    {
        GL33Bind::OnVaoDeleted(p.vao);
        glDeleteVertexArrays(1, &p.vao);
    }
    p.vao = 0;
    p.programsTried = false;
    p.programsFailed = false;
    p.failedW = p.failedH = 0;
    p.airUnavailable = false;
    DestroySsrPrograms();
    DestroyXpSunGlare();
    if (_haze.progMask) // [garagon haze]
        glDeleteProgram(_haze.progMask);
    _haze.progMask = 0;
    _haze.progTried = false;
    DestroyXpRain();
}

bool EngineGL33::EnsurePostResources(int w, int h)
{
    PostTargets& p = _post;
    if (!p.programsTried)
    {
        p.programsTried = true;
        using Poseidon::gl33lighting::PostShader;
        using Poseidon::gl33lighting::PostShaderName;
        using Poseidon::gl33lighting::PostShaderSource;
        GLuint vs = CompilePostShader(GL_VERTEX_SHADER, PostShaderSource(PostShader::Vertex),
                                      PostShaderName(PostShader::Vertex));
        auto link = [vs](PostShader s) { return LinkPostProgram(vs, PostShaderSource(s), PostShaderName(s)); };
        p.progAo = link(PostShader::Ao);
        p.progAoBlur = link(PostShader::AoBlur);
        p.progBloomDown = link(PostShader::BloomDown);
        p.progBloomUp = link(PostShader::BloomUp);
        p.progShafts = link(PostShader::Shafts);
        p.progComposite = link(PostShader::Composite);
        p.progLinearDepth = link(PostShader::LinearDepth);
        p.progDebugDepth = link(PostShader::DebugDepth);
        p.progTaa = link(PostShader::Taa);
        p.progTaaSharpen = link(PostShader::TaaSharpen);
        p.progLumaSharpen = link(PostShader::LumaSharpen);
        // The air pass is optional: if its programs fail, it never runs and
        // the rest of the post pass does.
        p.progAirMarch = link(PostShader::AirMarch);
        p.progAirBlur = link(PostShader::AirBlur);
        p.progAirMean = link(PostShader::AirMean);
        p.progAirApply = link(PostShader::AirApply);
        // The surfaces switch's horizon occlusion; without it the Ao stage keeps
        // the stock occlusion.
        p.progGtao = link(PostShader::Gtao);
        p.progGtaoAccum = link(PostShader::GtaoAccum);
        p.progMeter = link(PostShader::Meter);
        // The far slice's put-back (FarSliceDepth): without it a far-drawn
        // unit's frames keep the squeezed depth, as before it existed.
        _farSlice.prog = link(PostShader::FarDepth);
        if (!_farSlice.prog)
            LOG_ERROR(Graphics, "GL33 post: the far slice's depth put-back failed to build; it is off");
        // EX9-WEAK (Q-4): the upsampling resolve, used while the world draws
        // below the window (Render Scale under 100%); built always, so the row
        // can change in a running game. Without it the history stays at the
        // frame target's size.
        p.progTaaUp = link(PostShader::TaaUp);
        if (!p.progTaaUp)
            LOG_ERROR(Graphics, "GL33 post: the TAA upsample failed to build; the window blit stretches the frame");
        // The experimental switches' programs, only when a switch asks for
        // them (EngineGL33_XpPost.hpp); a failed one leaves its switch off.
        const Poseidon::gl33xp::PostXp& xp = Poseidon::gl33xp::PostXpSwitches();
        if (xp.cas)
            p.progXpCas = link(PostShader::XpCas);
        if (xp.bloomTail > 0.0f)
        {
            p.progXpBloomDown = link(PostShader::XpBloomDown);
            p.progXpBloomUp = link(PostShader::XpBloomUp);
        }
        if (xp.cas || xp.bloomTail > 0.0f)
            LOG_INFO(Graphics, "GL33 post: experimental switches cas {} (program {}), bloom tail {} (programs {} {})",
                     xp.cas ? 1 : 0, p.progXpCas, xp.bloomTail, p.progXpBloomDown, p.progXpBloomUp);
        if (vs)
            glDeleteShader(vs);
        // The march and the apply read the rig (LitConstants, binding 3).
        for (GLuint prog : {p.progAirMarch, p.progAirApply})
        {
            const GLuint block = prog ? glGetUniformBlockIndex(prog, "LitConstants") : GL_INVALID_INDEX;
            if (block != GL_INVALID_INDEX)
                glUniformBlockBinding(prog, block, Poseidon::gl33lighting::kLitBinding);
        }
        if (!p.progAirMarch || !p.progAirBlur || !p.progAirMean || !p.progAirApply)
        {
            LOG_ERROR(Graphics, "GL33 post: air pass programs failed to build; the air pass is off");
            p.airUnavailable = true;
        }
        glGenVertexArrays(1, &p.vao);
        if (!p.progAo || !p.progAoBlur || !p.progBloomDown || !p.progBloomUp || !p.progShafts || !p.progComposite ||
            !p.progLinearDepth || !p.progDebugDepth || !p.progTaa || !p.progTaaSharpen || !p.progLumaSharpen ||
            !p.progMeter)
        {
            LOG_ERROR(Graphics, "GL33 post: programs failed to build; remastered post effects disabled");
            p.programsFailed = true;
            p.unavailable = true;
        }
        if (!p.progGtao)
            LOG_ERROR(Graphics, "GL33 post: the horizon occlusion failed to build; the stock occlusion stands in");
        if (!p.progGtaoAccum)
            LOG_ERROR(Graphics, "GL33 post: the occlusion accumulation failed to build; each frame's stands alone");
    }
    if (p.programsFailed)
        return false;
    // EX9-WEAK (Q-4): the TAA history at the display's size when the world
    // draws below it and the upsampling resolve built.
    const bool up = XpUpscaleActive() && p.progTaaUp;
    const int histW = up ? _xpDispW : w;
    const int histH = up ? _xpDispH : h;
    if (p.w == w && p.h == h && p.histW == histW && p.histH == histH && p.colorTex)
        return true;
    // Targets that came back incomplete are tried again only at another size
    // (a resize, a render scale change) or after a reset, not every frame.
    if (p.unavailable && w == p.failedW && h == p.failedH)
        return false;

    DestroyPostTargets();
    const int hw = (w + 1) / 2;
    const int hh = (h + 1) / 2;
    GL33Bind::ActiveUnit(kUploadUnit - GL_TEXTURE0);
    p.colorTex = MakeTexture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h, true);
    p.depthTex = MakeTexture(GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, w, h, false);
    p.aoTex[0] = MakeTexture(GL_RG16F, GL_RG, GL_HALF_FLOAT, hw, hh, true);
    p.aoTex[1] = MakeTexture(GL_RG16F, GL_RG, GL_HALF_FLOAT, hw, hh, true);
    p.shaftTex = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, hw, hh, true);
    p.linDepthTex = MakeTexture(GL_R32F, GL_RED, GL_FLOAT, hw, hh, false);
    // TAA: the composite's output and the opaque world copy are read texel by
    // texel; the history is read through bilinear taps (Catmull-Rom).
    p.taaInTex = MakeTexture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h, false);
    p.histTex[0] = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, histW, histH, true);
    p.histTex[1] = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, histW, histH, true);
    p.opaqueTex = MakeTexture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h, false);
    // The air pass: the march's two targets and the blur's ping-pong (filtered:
    // the blur and the mean tap between texels, the second target holds the
    // view depth they match), the mean, and the frame with the air applied
    // (filtered as colorTex is, for the bloom's taps).
    p.airTex[0] = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, hw, hh, true);
    p.airTex[1] = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, hw, hh, true);
    p.airMistTex = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, hw, hh, true);
    p.airMeanTex = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, hw, hh, false);
    p.airOutTex = MakeTexture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h, true);
    // The surfaces switch's target, resolved (read texel by texel).
    p.surfTex = MakeTexture(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, w, h, false);
    // Its occlusion accumulated over frames (ping-pong, half res: r the
    // occlusion, g the view depth it was found at).
    p.gtaoHistTex[0] = MakeTexture(GL_RG16F, GL_RG, GL_HALF_FLOAT, hw, hh, true);
    p.gtaoHistTex[1] = MakeTexture(GL_RG16F, GL_RG, GL_HALF_FLOAT, hw, hh, true);
    _surfAoHist = SurfAoHistory{};
    p.meterTex = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, rm::kMeterWidth, rm::kMeterHeight, false);
    int bw = hw, bh = hh;
    for (int i = 0; i < PostTargets::kBloomMaxLevels; ++i)
    {
        p.bloomW[i] = bw = bw > 1 ? bw : 1;
        p.bloomH[i] = bh = bh > 1 ? bh : 1;
        p.bloomTex[i] = MakeTexture(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, bw, bh, true);
        bw = (bw + 1) / 2;
        bh = (bh + 1) / 2;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    GL33Bind::Invalidate();

    bool complete = true;
    auto check = [&complete]()
    {
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            complete = false;
    };
    p.colorFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.colorTex);
    check();
    p.depthFbo = MakeFbo(GL_DEPTH_STENCIL_ATTACHMENT, p.depthTex);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    check();
    for (int i = 0; i < 2; ++i)
    {
        p.aoFbo[i] = MakeFbo(GL_COLOR_ATTACHMENT0, p.aoTex[i]);
        check();
    }
    p.shaftFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.shaftTex);
    check();
    p.linDepthFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.linDepthTex);
    check();
    p.taaInFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.taaInTex);
    check();
    for (int i = 0; i < 2; ++i)
    {
        p.histFbo[i] = MakeFbo(GL_COLOR_ATTACHMENT0, p.histTex[i]);
        check();
    }
    p.opaqueFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.opaqueTex);
    check();
    p.airMarchFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.airTex[0]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, p.airMistTex, 0);
    const GLenum airBuffers[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, airBuffers);
    check();
    for (int i = 0; i < 2; ++i)
    {
        p.airFbo[i] = MakeFbo(GL_COLOR_ATTACHMENT0, p.airTex[i]);
        check();
    }
    p.airMeanFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.airMeanTex);
    check();
    p.airOutFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.airOutTex);
    check();
    p.surfFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.surfTex);
    check();
    for (int i = 0; i < 2; ++i)
    {
        p.gtaoHistFbo[i] = MakeFbo(GL_COLOR_ATTACHMENT0, p.gtaoHistTex[i]);
        check();
    }
    p.meterFbo = MakeFbo(GL_COLOR_ATTACHMENT0, p.meterTex);
    check();
    for (int i = 0; i < PostTargets::kBloomMaxLevels; ++i)
    {
        p.bloomFbo[i] = MakeFbo(GL_COLOR_ATTACHMENT0, p.bloomTex[i]);
        check();
    }
    BindFrameRenderTarget();
    if (!complete)
    {
        LOG_WARN(Graphics, "GL33 post: targets {}x{} incomplete; remastered post effects off until the size changes", w,
                 h);
        DestroyPostTargets();
        p.unavailable = true;
        p.failedW = w;
        p.failedH = h;
        return false;
    }
    p.unavailable = false;
    p.failedW = p.failedH = 0;
    p.w = w;
    p.h = h;
    p.histW = histW;
    p.histH = histH;
    LOG_INFO(Graphics, "GL33 post: targets {}x{} (AO, shafts, air and linear depth {}x{}; TAA history half float)", w,
             h, hw, hh);
    return true;
}

void EngineGL33::PostFrameGeometry(PostFrame& f) const
{
    const GfxMatrix& proj = _frameState.projection;
    f.projInfo[0] = proj._33;
    f.projInfo[1] = proj._43;
    f.projInfo[2] = 1.0f / proj._11;
    f.projInfo[3] = 1.0f / proj._22;
    // The 3D scene may fill only a sub-rectangle (aspect pillarbox); uv <-> NDC
    // goes through that rectangle.
    const Poseidon::AspectSettings& as = _aspectSettings;
    const bool fullRect =
        as.worldLeft <= 0.0f && as.worldTop <= 0.0f && as.worldRight >= 1.0f && as.worldBottom >= 1.0f;
    f.rect[0] = fullRect ? 0.0f : as.worldLeft;
    f.rect[1] = fullRect ? 0.0f : 1.0f - as.worldBottom;
    f.rect[2] = fullRect ? 1.0f : as.worldRight - as.worldLeft;
    f.rect[3] = fullRect ? 1.0f : as.worldBottom - as.worldTop;
    f.depthScale = GLAD_GL_ARB_clip_control ? 1.0f : 2.0f;
    f.depthBias = GLAD_GL_ARB_clip_control ? 0.0f : -1.0f;
}

void EngineGL33::PostFrameSun(PostFrame& f) const
{
    // The sun's place and weight on screen for the shafts, when it is in front
    // of the camera and above the horizon.
    LightSun* sun = GScene->MainLight();
    Camera* cam = GScene->GetCamera();
    const Vector3 toSun = -sun->SunDirection();
    // Camera space: InverseScaled maps world directions into view space.
    const Vector3 v = cam->InverseScaled().Rotate(toSun);
    if (v.Z() > 0.05f && toSun.Y() > -0.02f)
    {
        const GfxMatrix& proj = _frameState.projection;
        const float ndcX = proj._11 * v.X() / v.Z();
        const float ndcY = proj._22 * v.Y() / v.Z();
        f.sunU = f.rect[0] + (ndcX * 0.5f + 0.5f) * f.rect[2];
        f.sunV = f.rect[1] + (ndcY * 0.5f + 0.5f) * f.rect[3];
        f.sunInFront = true;
        const float offX = std::fabs(ndcX) > 1.0f ? std::fabs(ndcX) - 1.0f : 0.0f;
        const float offY = std::fabs(ndcY) > 1.0f ? std::fabs(ndcY) - 1.0f : 0.0f;
        const float onScreen = std::exp(-3.0f * (offX + offY));
        const float lowSun = 0.55f + 0.45f * (1.0f - std::min(1.0f, toSun.Y() / 0.6f));
        Landscape* land = GScene->GetLandscape();
        const float clear = land ? land->SkyThrough() : 1.0f;
        f.shaftWeight = onScreen * lowSun * clear * (1.0f - sun->NightEffect());
        f.shaftTint = _lightRigSun;
    }
}

void EngineGL33::EndWorldScene()
{
    ApplyTemporalReset(); // P0-6: a triResetTemporal request, once (no-op in play)
    // Only the frame that actually drew the world through the remastered
    // shaders has a sky light share in its alpha and a world depth buffer.
    const bool worldDrawn = _worldPassOpen;
    // Queued world draws commit with the remastered programs before the HUD
    // and dialogs switch back to the classic set (and before the world's GPU
    // timestamp, so the world section holds all of them).
    if (_remasterPrograms || (_gpuTiming && worldDrawn))
        FlushAndFreeAllQueues(_queueNo);
    // The world's draws are in: nothing after them takes the translucent fog
    // volume (EngineGL33_PreFog.cpp).
    SetTransFogDraws(false);
    // Surface light: the world's draws are in; the HUD and the post pass
    // draw buffer 0 only.
    HazeEnd(); // [garagon haze] (a glow stream is never left bound past the world; a guard)
    EndSurfaceTarget();
    const bool surfWritten = _surfFrameWritten;
    _surfFrameWritten = false;
    if (worldDrawn)
        GpuMark(Poseidon::gpu::Mark::WorldEnd);
    _worldPassOpen = false;
    _worldEffectsOn = false;
    _worldSceneEnded = true;
    // Passes after the world (portraits, 3D previews) light each draw from its
    // own list, by the classic model, combat sources with their classic
    // lights. The composite still scatters this frame's combat lights
    // (combatWasActive).
    // (POSEIDON_XP_RAIN=world: the drops take the physical lamps and low beams
    // that lit this world pass.)
    const bool rainNightLights = _nightLightsActive && _lightTiles.frame == GetFrameCounter();
    _lightTilesActive = false;
    _nightLightsActive = false;
    const bool combatWasActive = _combat.active;
    _combat.active = false;
    UpdateRemasterPrograms();
    if (_lightingActive)
        UpdateShadowMapLitState(); // disarms the shadow test for the HUD and dialogs
    // The HUD, dialogs and everything else after the world draw without the
    // TAA jitter and texture LOD bias (EngineGL33_PostTemporal.cpp).
    const bool taaFrame = _taa.frameOn && _taa.frame == GetFrameCounter();
    _taa.frameOn = false;
    SetTaaJitterState({}, 0.0f);
    // ... and without the reflections' surface tags: the stencil state of
    // before (every bit written), also for the resolve below.
    _ssrStencil = {};
    if (_glContext && _ssrStencilValid && _ssrStencilApplied != _ssrStencil)
        ApplyDepthMode(_currentDepthMode);
    // Night vision draws the world through the classic programs, with no
    // world pass to end: the fog is laid over its frame on its own.
    if (!worldDrawn && _fog.nvg && !PreFogFrame())
        PostFogNightVision();
    if (!worldDrawn || !_glContext || !_lightingActive || !_lighting.postEffects || !SSAAActive() ||
        _portraitTargetSize)
        return;

    // This frame's stages. A vehicle interior clears the world's depth and
    // draws itself with its own near plane (Transport::Draw): no world depth to
    // reconstruct from, so no occlusion and no depth-tested shafts this frame.
    // A screen overlay drawn inside the world pass (gunner optics mask) is in
    // the frame already: glow would grey its black surround.
    PostFrame f;
    PostFrameGeometry(f);
    rm::PostFrameInputs in;
    in.ambientOcclusion = _lighting.ambientOcclusion;
    // The surfaces switch's debug views show the forward terms alone.
    if (rm::SurfaceDebugView(_lighting.debugView) > 0.0f)
        in.ambientOcclusion = 0.0f;
    in.bloom = _lighting.bloom;
    in.sunShafts = _lighting.sunShafts;
    in.debugView = _lighting.debugView;
    in.worldDepth = !_worldDepthCleared;
    // The world's depth saved before the interior cleared it: the fog's own.
    in.fogWorldDepth = _worldDepthCleared && PostFogDepthTex() != _post.depthTex;
    in.glow = !_worldOverlayDrawn;
    // The sun's place is also the photoreal camera's (its guard on the sky by
    // a low sun in frame).
    const bool cameraFrame = _camera.frameOn && _camera.frame == GetFrameCounter();
    if (in.worldDepth && in.glow && (in.sunShafts > 0.0f || cameraFrame) && GScene)
        PostFrameSun(f);
    if (!(in.sunShafts > 0.0f))
        f.shaftWeight = 0.0f;
    in.shaftWeight = f.shaftWeight;
    // The world's passes were drawn with the TAA jitter (TaaWantedThisFrame).
    in.temporal = taaFrame;
    // With TAA off this frame, the luma sharpen when its switch and gate are on.
    in.lumaSharpen = !taaFrame && _featureGates.computed && _featureGates.frame == GetFrameCounter() &&
                     _featureGates[rm::Feature::Sharpen].on && _lighting.sharpenStrength > 0.0f;
    // The air pass, when one of its parts is on this frame (UpdateAirMedium,
    // with the gates).
    const bool airFrame = _airFrame == GetFrameCounter() && !_post.airUnavailable;
    in.air = airFrame && (_airParts.haze || _airParts.valleyMist || _airParts.beams);
    in.airBeams = airFrame && _airParts.beams;
    // The reflections: this frame's world passes wrote the surface tags, and
    // the gate (water or wet ground on screen) is on. With the gate off the
    // tags are read out only every few frames, to keep the gate's screen
    // shares fresh (the reflections' diagnostic views read them every frame).
    in.ssrTags = _ssrTagFrame == GetFrameCounter() && rm::FeatureOn(_lighting.features, rm::Feature::Ssr);
    in.ssr = in.ssrTags && _featureGates.computed && _featureGates.frame == GetFrameCounter() &&
             _featureGates[rm::Feature::Ssr].on;
    in.ssrTags = in.ssrTags && (in.ssr ||
                                rm::SsrShareProbeDue(GetFrameCounter(), _temporalDet.frameBase,
                                                     rm::kSsrShareProbeFrames, rm::TemporalDeterministic()) ||
                                in.debugView == rm::kDebugViewSsrTags || in.debugView == rm::kDebugViewSsrReflection);
    // The combat shadow mask of the next frame traces through this frame's
    // linear depth.
    in.combatMask = combatWasActive && _featureGates.computed && _featureGates.frame == GetFrameCounter() &&
                    _featureGates[rm::Feature::CombatShadows].on;
    f.combatScatter = combatWasActive;
    // Surface light: a vehicle interior drawn with the surface target on
    // gets its own occlusion (its depth is all the frame has).
    const bool surfReady = surfWritten && _surfRb && _post.progGtao;
    in.surfaceInterior = surfReady && !in.worldDepth;
    // The photoreal camera: this frame's world passes wrote scene light.
    in.camera = _camera.frameOn && _camera.frame == GetFrameCounter();
    f.camera = in.camera;
    // The volumetric fog: its switch and gate (UpdateFogMedium, this frame).
    in.fog = _fog.on && _fog.mediumFrame == GetFrameCounter();
    f.plan = rm::PlanPostStages(in);
    if (f.plan.Empty())
    {
        // Nothing to add: leave the frame as drawn, but for the fire
        // spread's flames, if this frame drew them into their linear target.
        if (FireFlamesPending())
        {
            BeginPostFullscreen();
            BlendFireFlamesIntoFrame(in.camera);
            EndPostFullscreen();
        }
        return;
    }
    // Surface light: the shares the world wrote replace the frame alpha's,
    // and the Ao stage runs the horizon occlusion (when it runs at all).
    f.surfaces = surfReady;
    f.surfaceInterior = in.surfaceInterior;
    // Under TAA the AO and shaft patterns turn every frame (golden-ratio
    // steps) and the history averages them; without it they stay fixed.
    if (f.plan.Runs(rm::PostStage::Temporal))
        f.noiseShift = static_cast<float>(std::fmod(0.6180339887 * static_cast<double>(_taa.sequence), 1.0));

    FlushAndFreeAllQueues(_queueNo);
    RenderTargetSize(f.w, f.h);
    if (f.w <= 0 || f.h <= 0 || !EnsurePostResources(f.w, f.h))
        return;
    f.hw = (f.w + 1) / 2;
    f.hh = (f.h + 1) / 2;
    f.frameColor = _post.colorTex;
    // The camera's exposure for this frame: the meters read back so far,
    // and the eye's adaptation toward them. The world stored its light at the
    // frame's pre-exposure: the post pass applies the rest.
    if (f.camera)
    {
        CameraAdapt();
        f.exposure = std::exp2(_camera.exposureLog2 - _camera.preExposureLog2);
    }

    // The stages in list order, each followed by its GPU mark. The resolve
    // blits under the state the world left, as it always has; the fullscreen
    // stages after it share one state.
    for (int i = 0; i < rm::kPostStageCount; ++i)
    {
        const auto stage = static_cast<rm::PostStage>(i);
        if (!f.plan.Runs(stage))
            continue;
        // The fire spread's flames (their linear target, when this frame drew
        // them) merge into the frame after the fog and the air, before the
        // glow stages and the camera (a no-op without them).
        if (i > static_cast<int>(rm::PostStage::Air) && !f.flameScene)
            MergeFireFlames(f);
        RunPostStage(stage, f);
        GpuMark(rm::GetPostStageInfo(stage).endMark);
        if (stage == rm::PostStage::Resolve)
            BeginPostFullscreen();
    }
    // Flames this frame drew that no stage after the Air stage took in.
    if (FireFlamesPending())
        BlendFireFlamesIntoFrame(f.camera);
    // POSEIDON_XP_RAIN=world: the rain's streaks over the finished frame,
    // after any flames the stages left over (rain falls in front of them).
    if (_xpRain.scene.frame == GetFrameCounter())
        PostXpRain(f, rainNightLights);
    GpuMark(Poseidon::gpu::Mark::PostEnd);
    EndPostFullscreen();
    // The linear depth the next frame's combat shadow mask traces through,
    // and the camera it was drawn from.
    if (f.plan.Runs(rm::PostStage::LinearDepth))
        SaveCombatMaskCamera(f.w, f.h, f.rect);
}

void EngineGL33::RunPostStage(rm::PostStage stage, PostFrame& f)
{
    switch (stage)
    {
        case rm::PostStage::Resolve:
            PostResolve(f);
            break;
        case rm::PostStage::LinearDepth:
            PostLinearDepth(PostFogFrame(f)); // the fog's depth, PostFogDepthTex
            break;
        case rm::PostStage::TagReadout:
            PostTagReadout(f);
            break;
        case rm::PostStage::Ao:
            PostAo(f);
            break;
        case rm::PostStage::Ssr:
            PostSsr(f);
            break;
        case rm::PostStage::Air:
            // Already run on the opaque world before the translucent stage
            // (EngineGL33_PreFog.cpp): the frame holds the fog.
            if (PreFogFrame())
                break;
            if (f.plan.fog)
                PostFog(PostFogFrame(f)); // the volumetric fog in place of the air pass, EngineGL33_PostFog.cpp
            else
                PostAir(f);
            break;
        case rm::PostStage::Bloom:
            PostBloom(f);
            break;
        case rm::PostStage::Shafts:
            PostShafts(f);
            break;
        case rm::PostStage::Composite:
            PostComposite(f);
            break;
        case rm::PostStage::Temporal:
            PostTemporal(f);
            break;
        case rm::PostStage::Sharpen:
            PostSharpen(f);
            break;
        case rm::PostStage::DebugView:
            PostDebugView(f);
            break;
        default:
            break; // a stage that has not landed is never planned
    }
}

void EngineGL33::PostResolve(const PostFrame& f)
{
    // The multisampled frame target: colour (with the ambient share in alpha),
    // depth and stencil.
    const PostTargets& p = _post;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, _ssaaFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, p.colorFbo);
    glBlitFramebuffer(0, 0, f.w, f.h, 0, 0, f.w, f.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, p.depthFbo);
    glBlitFramebuffer(0, 0, f.w, f.h, 0, 0, f.w, f.h, GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);
    if (f.surfaces)
    {
        // The surfaces switch's target (attachment 1): its samples averaged, as
        // the colour's.
        glReadBuffer(GL_COLOR_ATTACHMENT1);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, p.surfFbo);
        glBlitFramebuffer(0, 0, f.w, f.h, 0, 0, f.w, f.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
    }
    // A unit drawn past the far plane into the depth range's far slice: the
    // depth back to the world's projection over [0, 1] (no-op otherwise).
    FarSliceDepth(f);
    // A vehicle interior's glass: the world seen through it is fogged.
    FarInteriorGlass(f);
    // [garagon haze] the kaiju glow's haze target (attachment 3), when a hazing glow drew this frame.
    HazeResolve(f);
}

void EngineGL33::BeginPostFullscreen()
{
    Poseidon::render::depthstencil::Disabled(/*hasStencil*/ false);
    glDisable(GL_STENCIL_TEST);
    Poseidon::render::blend::Opaque();
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    Poseidon::render::pipeline::DisableDepthClamp();
    // Every draw buffer's writes on: the world's masks are context state
    // (ColorWriteMasks; the fog before the translucent stage puts them back).
    Poseidon::gl33post::ColorWriteMasks::EnableAll();
    glBindVertexArray(_post.vao);
    for (int unit : Poseidon::gl33lighting::kPostUnits)
        glBindSampler(static_cast<GLuint>(unit), 0);
    _samplerSlot0 = -1; // no material sampler on unit 0 until EndPostFullscreen
}

void EngineGL33::PostLinearDepth(const PostFrame& f)
{
    // Half-resolution view depth (psPostLinearDepth), for the stages that trace
    // or upsample at half resolution.
    const PostTargets& p = _post;
    glUseProgram(p.progLinearDepth);
    SetInt(p.progLinearDepth, "depthTex", 0);
    Set4(p.progLinearDepth, "projInfo", f.projInfo[0], f.projInfo[1], f.projInfo[2], f.projInfo[3]);
    Set4(p.progLinearDepth, "depthMap", f.depthScale, f.depthBias, 0.0f, 0.0f);
    Set4(p.progLinearDepth, "screen", static_cast<float>(f.w), static_cast<float>(f.h), 1.0f / f.w, 1.0f / f.h);
    Set4(p.progLinearDepth, "worldRect", f.rect[0], f.rect[1], f.rect[2], f.rect[3]);
    // The world's depth: in a vehicle interior the one saved before it
    // cleared it (only the fog and its near field read this then).
    BindTex(0, PostFogDepthTex());
    DrawTo(p.linDepthFbo, f.hw, f.hh);
}

void EngineGL33::PostAo(const PostFrame& f)
{
    // Ambient occlusion at half resolution, then the depth-aware blur across
    // and down.
    const PostTargets& p = _post;
    if (f.surfaces)
    {
        // Surface light: the horizon-based occlusion (psPostGtao,
        // SurfaceLight.hpp), into the same target as the stock one.
        const GLuint prog = p.progGtao;
        glUseProgram(prog);
        SetInt(prog, "depthTex", 0);
        Set4(prog, "projInfo", f.projInfo[0], f.projInfo[1], f.projInfo[2], f.projInfo[3]);
        Set4(prog, "depthMap", f.depthScale, f.depthBias, 0.0f, 0.0f);
        // A vehicle interior: a crew compartment's reach, not the world's.
        const float radius = f.surfaceInterior ? rm::kGtaoInteriorRadius : std::max(_lighting.surfAoRadius, 0.1f);
        // XP (POSEIDON_XP_AO_FAR): farther fade, radius growing with the depth.
        const bool xpFar = XpAo().aoFar && !f.surfaceInterior;
        Set4(prog, "aoParams", radius, f.surfaceInterior ? 1.0f : rm::kGtaoStaticRadiusScale,
             xpFar ? XpAo().farFadeStart : rm::kGtaoFadeStart, xpFar ? XpAo().farFadeEnd : rm::kGtaoFadeEnd);
        Set4(prog, "xpAo", xpFar ? XpAo().farRadiusPerM : 0.0f, 0.0f, 0.0f, 0.0f);
        SetInt(prog, "surfTex", 1);
        BindTex(1, p.surfTex);
        Set4(prog, "screen", static_cast<float>(f.w), static_cast<float>(f.h), 1.0f / f.w, 1.0f / f.h);
        Set4(prog, "worldRect", f.rect[0], f.rect[1], f.rect[2], f.rect[3]);
        Set4(prog, "gtaoParams", rm::kGtaoMaxScreenRadius, 6.0f, rm::kGtaoOneSliceRadiusPx, f.noiseShift);
        // Under TAA the frames are accumulated (PostSurfaceAccumulate): fewer
        // slices a frame.
        const bool accumulate = f.plan.Runs(rm::PostStage::Temporal) && p.progGtaoAccum;
        // At night under the camera one slice a frame (the night's fill is dim, and the
        // TAA turn covers the directions).
        const bool nightAo = f.camera && _camera.nightEffect > 0.5f;
        const int slices = accumulate ? (nightAo ? 1 : rm::kGtaoTemporalSlices) : rm::kGtaoSlices;
        Set4(prog, "gtaoSlices", static_cast<float>(slices), 0.0f, 0.0f, 0.0f);
        // World up in view space: an occluder below the receiver is the
        // ground, which bounces the light it hides (kGtaoBelowWeight).
        float up[3] = {0.0f, 1.0f, 0.0f};
        if (GScene && GScene->GetCamera())
        {
            const Vector3 u = GScene->GetCamera()->InverseScaled().Rotate(Vector3(0.0f, 1.0f, 0.0f));
            const float len = u.Size();
            if (len > 1e-6f)
            {
                up[0] = u.X() / len;
                up[1] = u.Y() / len;
                up[2] = u.Z() / len;
            }
        }
        Set4(prog, "upView", up[0], up[1], up[2], rm::kGtaoBelowWeight);
        BindTex(0, p.depthTex);
        DrawTo(p.aoFbo[0], f.hw, f.hh);
    }
    else
    {
        glUseProgram(p.progAo);
        SetInt(p.progAo, "depthTex", 0);
        Set4(p.progAo, "projInfo", f.projInfo[0], f.projInfo[1], f.projInfo[2], f.projInfo[3]);
        Set4(p.progAo, "depthMap", f.depthScale, f.depthBias, 0.0f, 0.0f);
        Set4(p.progAo, "aoParams", kAoRadius, 1.0f, kAoFadeStart, kAoFadeEnd);
        Set4(p.progAo, "screen", static_cast<float>(f.w), static_cast<float>(f.h), 1.0f / f.w, 1.0f / f.h);
        Set4(p.progAo, "worldRect", f.rect[0], f.rect[1], f.rect[2], f.rect[3]);
        SetFloat(p.progAo, "noiseShift", f.noiseShift);
        BindTex(0, p.depthTex);
        DrawTo(p.aoFbo[0], f.hw, f.hh);
    }
    glUseProgram(p.progAoBlur);
    SetInt(p.progAoBlur, "aoTex", 0);
    BindTex(0, p.aoTex[0]);
    Set2(p.progAoBlur, "stepUV", 1.0f / f.hw, 0.0f);
    DrawTo(p.aoFbo[1], f.hw, f.hh);
    BindTex(0, p.aoTex[1]);
    Set2(p.progAoBlur, "stepUV", 0.0f, 1.0f / f.hh);
    DrawTo(p.aoFbo[0], f.hw, f.hh);
    _surfAoOut = 0;
    if (f.surfaces)
        PostSurfaceAccumulate(f);
}

void EngineGL33::PostSurfaceAccumulate(const PostFrame& f)
{
    // The surfaces switch's occlusion over frames: this frame's (blurred) laid
    // over the last frames' as reprojected by its depth (the TAA resolve's
    // camera mapping), kGtaoHistoryWeight of the history kept where it held
    // the same surface. Under TAA only (the pattern turns only there); a frame
    // without it, a cut or a resize starts the history again.
    const PostTargets& p = _post;
    if (!p.progGtaoAccum || !f.plan.Runs(rm::PostStage::Temporal))
    {
        _surfAoHist.exists = false;
        return;
    }
    const std::uint32_t frame = GetFrameCounter();
    const rm::TaaReprojection reproj = rm::BuildTaaReprojection(_taa.prevCamera, _taa.camera);
    const bool usable = _surfAoHist.exists && _surfAoHist.frame + 1 == frame && _surfAoHist.w == f.hw &&
                        _surfAoHist.h == f.hh && reproj.valid;
    const int dst = 1 - _surfAoHist.idx;
    const GLuint prog = p.progGtaoAccum;
    glUseProgram(prog);
    SetInt(prog, "curTex", 0);
    SetInt(prog, "histTex", 1);
    BindTex(0, p.aoTex[0]);
    BindTex(1, p.gtaoHistTex[_surfAoHist.idx]);
    Set4(prog, "projInfo", f.projInfo[0], f.projInfo[1], f.projInfo[2], f.projInfo[3]);
    Set4(prog, "worldRect", f.rect[0], f.rect[1], f.rect[2], f.rect[3]);
    const char* rows[3] = {"reproj0", "reproj1", "reproj2"};
    for (int r = 0; r < 3; ++r)
        Set4(prog, rows[r], reproj.rows[r][0], reproj.rows[r][1], reproj.rows[r][2], reproj.rows[r][3]);
    Set4(prog, "prevProj", reproj.prevP11, reproj.prevP22, 0.0f, 0.0f);
    Set4(prog, "accum", usable ? rm::kGtaoHistoryWeight : 0.0f, 0.0f, 0.0f, 0.0f);
    DrawTo(p.gtaoHistFbo[dst], f.hw, f.hh);
    _surfAoHist.idx = dst;
    _surfAoHist.exists = true;
    _surfAoHist.frame = frame;
    _surfAoHist.w = f.hw;
    _surfAoHist.h = f.hh;
    _surfAoOut = p.gtaoHistTex[dst];
}

void EngineGL33::PostBloom(const PostFrame& f)
{
    const PostTargets& p = _post;
    // The experimental bloom chain (EngineGL33_XpPost.hpp), when its switch
    // is set.
    const float xpTail = Poseidon::gl33xp::PostXpSwitches().bloomTail;
    if (xpTail > 0.0f && p.progXpBloomDown && p.progXpBloomUp)
    {
        PostXpBloomChain(f, xpTail);
        return;
    }
    glUseProgram(p.progBloomDown);
    SetInt(p.progBloomDown, "srcTex", 0);
    for (int i = 0; i < PostTargets::kBloomLevels; ++i)
    {
        const bool first = i == 0;
        // The first level reads the frame with the fog or the air applied when
        // the Air stage ran (PostSceneTex), so the glow toward the sun blooms.
        const GLuint src = first ? PostSceneTex(f) : p.bloomTex[i - 1];
        const int sw = first ? f.w : p.bloomW[i - 1];
        const int sh = first ? f.h : p.bloomH[i - 1];
        BindTex(0, src);
        Set2(p.progBloomDown, "srcTexel", 1.0f / sw, 1.0f / sh);
        if (f.camera)
            Set4(p.progBloomDown, "bloomParams", rm::kCameraBloomThreshold, rm::kCameraBloomKnee, first ? 1.0f : 0.0f,
                 0.0f);
        else
            Set4(p.progBloomDown, "bloomParams", kBloomThreshold, kBloomKnee, first ? 1.0f : 0.0f, 0.0f);
        Set4(p.progBloomDown, "camParams", f.camera ? 1.0f : 0.0f, f.exposure, 0.0f, 0.0f);
        DrawTo(p.bloomFbo[i], p.bloomW[i], p.bloomH[i]);
    }
    glUseProgram(p.progBloomUp);
    SetInt(p.progBloomUp, "srcTex", 0);
    Poseidon::render::blend::Additive(); // (SRC_ALPHA, ONE) with alpha 1 = add
    for (int i = PostTargets::kBloomLevels - 1; i > 0; --i)
    {
        BindTex(0, p.bloomTex[i]);
        Set2(p.progBloomUp, "srcTexel", 1.0f / p.bloomW[i], 1.0f / p.bloomH[i]);
        DrawTo(p.bloomFbo[i - 1], p.bloomW[i - 1], p.bloomH[i - 1]);
    }
    Poseidon::render::blend::Opaque();
}

void EngineGL33::PostXpBloomChain(const PostFrame& f, float tail)
{
    // POSEIDON_XP_BLOOM: the 13-tap downsample at every level (Karis average
    // on the first), and two more levels whose glow is added onto level 4 at
    // the switch's weight.
    const PostTargets& p = _post;
    const int levels = PostTargets::kBloomMaxLevels;
    glUseProgram(p.progXpBloomDown);
    SetInt(p.progXpBloomDown, "srcTex", 0);
    for (int i = 0; i < levels; ++i)
    {
        const bool first = i == 0;
        const GLuint src = first ? PostSceneTex(f) : p.bloomTex[i - 1];
        const int sw = first ? f.w : p.bloomW[i - 1];
        const int sh = first ? f.h : p.bloomH[i - 1];
        BindTex(0, src);
        Set2(p.progXpBloomDown, "srcTexel", 1.0f / sw, 1.0f / sh);
        if (f.camera)
            Set4(p.progXpBloomDown, "bloomParams", rm::kCameraBloomThreshold, rm::kCameraBloomKnee, first ? 1.0f : 0.0f,
                 0.0f);
        else
            Set4(p.progXpBloomDown, "bloomParams", kBloomThreshold, kBloomKnee, first ? 1.0f : 0.0f, 0.0f);
        Set4(p.progXpBloomDown, "camParams", f.camera ? 1.0f : 0.0f, f.exposure, 0.0f, 0.0f);
        DrawTo(p.bloomFbo[i], p.bloomW[i], p.bloomH[i]);
    }
    glUseProgram(p.progXpBloomUp);
    SetInt(p.progXpBloomUp, "srcTex", 0);
    Poseidon::render::blend::Additive(); // (SRC_ALPHA, ONE) with alpha 1 = add
    for (int i = levels - 1; i > 0; --i)
    {
        // The tail (levels 5 and 6) reaches level 4 at the switch's weight.
        const float weight = i == PostTargets::kBloomLevels ? tail : 1.0f;
        BindTex(0, p.bloomTex[i]);
        Set4(p.progXpBloomUp, "upParams", 1.0f / p.bloomW[i], 1.0f / p.bloomH[i], weight, 0.0f);
        DrawTo(p.bloomFbo[i - 1], p.bloomW[i - 1], p.bloomH[i - 1]);
    }
    Poseidon::render::blend::Opaque();
}

void EngineGL33::PostShafts(const PostFrame& f)
{
    const PostTargets& p = _post;
    glUseProgram(p.progShafts);
    SetInt(p.progShafts, "depthTex", 0);
    SetInt(p.progShafts, "colorTex", 2);
    BindTex(0, p.depthTex);
    BindTex(2, f.frameColor);
    Set4(p.progShafts, "sunScreen", f.sunU, f.sunV, f.shaftWeight, static_cast<float>(f.w) / static_cast<float>(f.h));
    SetFloat(p.progShafts, "noiseShift", f.noiseShift);
    Set4(p.progShafts, "camParams", f.camera ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
    DrawTo(p.shaftFbo, f.hw, f.hh);
}

void EngineGL33::PostComposite(const PostFrame& f)
{
    // Into the frame target (every sample gets the resolved value), or into
    // the TAA input when the Sharpen stage runs (after the resolve, or alone as
    // the luma sharpen), which then writes the frame target. A stage that did
    // not run this frame reads as its 1x1 stand-in.
    const PostTargets& p = _post;
    const rm::PostStagePlan& plan = f.plan;
    // The camera meters this frame for the frames to come.
    if (f.camera)
        PostCameraMeter(f);
    // [garagon haze] the kaiju glow's haze chain (none in a frame without a hazing kaiju).
    const bool haze = PostKaijuHaze(f);
    // Sun glare (the Sun Glare option): its visibility pass, then the
    // composite's glare terms (a zero gain skips them).
    const XpSunGlareFrame glare = PostXpSunGlare(f);
    glUseProgram(p.progComposite);
    HazeCompositeBind(p.progComposite, haze); // [garagon haze] hazeParams.x 0 without it
    Set4(p.progComposite, "xpGlare", glare.sunX, glare.sunY, glare.on ? glare.gain : 0.0f, 0.0f);
    Set4(p.progComposite, "xpGlareShape", glare.coreRad, glare.coreLevel, glare.haloRad, glare.haloLevel);
    Set4(p.progComposite, "xpGlareColor", glare.r, glare.g, glare.b, 0.0f);
    SetInt(p.progComposite, "xpGlareVis", Poseidon::gl33lighting::kCombatMaskUnit);
    GLint glarePrevTex = 0, glarePrevSampler = 0;
    if (glare.on)
    {
        // Unit 14 holds the combat mask (whose free channels the lamp
        // shadows take). The mask is built at the start of the world and read
        // only by the world's draws, all before the post pass; the composite
        // does not read it. Borrowed for the draw and handed back as it was.
        glActiveTexture(GL_TEXTURE0 + Poseidon::gl33lighting::kCombatMaskUnit);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &glarePrevTex);
        glGetIntegerv(GL_SAMPLER_BINDING, &glarePrevSampler);
        glBindSampler(Poseidon::gl33lighting::kCombatMaskUnit, 0);
        glBindTexture(GL_TEXTURE_2D, glare.tex);
        glActiveTexture(GL_TEXTURE0);
    }
    SetInt(p.progComposite, "colorTex", 0);
    SetInt(p.progComposite, "aoTex", 2);
    SetInt(p.progComposite, "bloomTex", 3);
    SetInt(p.progComposite, "shaftTex", 4);
    BindTex(0, PostSceneTex(f)); // the fogged (or aired) frame when the Air stage ran
    BindTex(2, plan.Runs(rm::PostStage::Ao) ? (_surfAoOut ? _surfAoOut : p.aoTex[0]) : p.whiteTex);
    BindTex(3, plan.Runs(rm::PostStage::Bloom) ? p.bloomTex[0] : p.blackTex);
    BindTex(4, plan.Runs(rm::PostStage::Shafts) ? p.shaftTex : p.blackTex);
    Set4(p.progComposite, "compParams", plan.aoStrength, plan.bloomStrength * 0.25f, _lighting.sunShafts * 0.6f, 1.0f);
    const Color& tint = f.shaftTint;
    const float lum = std::max(1e-4f, 0.2126f * tint.R() + 0.7152f * tint.G() + 0.0722f * tint.B());
    Set4(p.progComposite, "shaftColor", tint.R() / lum, tint.G() / lum, tint.B() / lum, 1.0f);
    // The shafts keep only what the air in front of each pixel scatters; the
    // depth is read only where there is a shaft term.
    SetInt(p.progComposite, "depthTex", 5);
    BindTex(5, p.depthTex);
    Set4(p.progComposite, "projInfo", f.projInfo[0], f.projInfo[1], f.projInfo[2], f.projInfo[3]);
    const float scatterLength = Poseidon::remaster::ShaftScatterLength(GScene ? GScene->GetFogMaxRange() : 0.0f);
    Set4(p.progComposite, "depthMap", f.depthScale, f.depthBias, 1.0f / scatterLength, 0.0f);
    Set4(p.progComposite, "worldRect", f.rect[0], f.rect[1], f.rect[2], f.rect[3]);
    Set4(p.progComposite, "debugView", (_lighting.debugView == 4 || XpAo().aoView) ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
    // XP (POSEIDON_XP_CONTACT): the longer contact march (0 = the shipped one).
    Set4(p.progComposite, "xpContact", XpAo().contact ? 1.0f : 0.0f, XpAo().contactMaxZ, XpAo().contactFadeStart,
         XpAo().contactLenCap);
    // The combat lights' scattering in the air (none without them; none when
    // the fog before the translucent stage put it in already, PreFogCopyBack).
    const bool scatterBaked = _preFog.combatFrame == GetFrameCounter();
    SetCombatScatterUniforms(p.progComposite, f.combatScatter && !scatterBaked ? _combat.exposure : 0.0f);
    // Surface light: the resolved surface target on unit 6's 2D target
    // (the world programs read unit 6's array target, which stays bound; the
    // unit's sampler object is nearest, clamped, which is what this read
    // wants), the occlusion's power and the multi-bounce correction.
    const bool surf = f.surfaces && plan.Runs(rm::PostStage::Ao);
    // The contact shadows march toward the sun in view space; none with the
    // sun under the horizon.
    float sunView[3] = {0.0f, 0.0f, 1.0f};
    bool sunUp = false;
    if (surf && GScene && GScene->GetCamera() && GScene->MainLight())
    {
        const Vector3 toSun = -GScene->MainLight()->SunDirection();
        Vector3 v = GScene->GetCamera()->InverseScaled().Rotate(toSun);
        const float len = v.Size();
        if (toSun.Y() > 0.02f && len > 1e-6f)
        {
            sunView[0] = v.X() / len;
            sunView[1] = v.Y() / len;
            sunView[2] = v.Z() / len;
            sunUp = true;
        }
    }
    SetInt(p.progComposite, "surfTex", 6);
    Set4(p.progComposite, "surfParams", surf ? 1.0f : 0.0f, std::max(_lighting.surfAo, 0.0f),
         sunUp && !f.surfaceInterior ? std::max(_lighting.surfContact, 0.0f) : 0.0f, 1.0f);
    // The surface's share of each pixel's light after the volumetric fog,
    // when it ran: the occlusion and the contact shadows act on that share.
    const unsigned int fogVeil = surf ? PostFogVeilTex(f) : 0u;
    SetInt(p.progComposite, "fogVeilTex", Poseidon::gl33lighting::kFogVeilUnit);
    Set4(p.progComposite, "surfParams2", rm::kSurfaceStaticAoBoost, fogVeil ? 1.0f : 0.0f, 0.0f, 0.0f);
    Set4(p.progComposite, "sunView", sunView[0], sunView[1], sunView[2], f.noiseShift);
    Set4(p.progComposite, "aoSize", static_cast<float>(f.hw), static_cast<float>(f.hh), 1.0f / f.hw, 1.0f / f.hh);
    if (surf)
    {
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, p.surfTex);
        if (fogVeil)
        {
            glActiveTexture(GL_TEXTURE0 + Poseidon::gl33lighting::kFogVeilUnit);
            glBindTexture(GL_TEXTURE_2D, fogVeil);
        }
        glActiveTexture(GL_TEXTURE0);
    }
    // The photoreal camera: exposure, curve, colour, glare and vignette.
    if (f.camera)
    {
        const rm::ToneCurve curve = rm::MakeToneCurve(_lighting.camContrast, _lighting.camShoulder, _lighting.camWhite);
        Set4(p.progComposite, "camParams", 1.0f, f.exposure, _lighting.camCurve, _lighting.camVignette);
        Set4(p.progComposite, "camCurve", curve.a, curve.d, curve.b, curve.c);
        const float* m = _camera.color.m;
        Set4(p.progComposite, "camColor0", m[0], m[1], m[2], 0.0f);
        Set4(p.progComposite, "camColor1", m[3], m[4], m[5], 0.0f);
        Set4(p.progComposite, "camColor2", m[6], m[7], m[8], 0.0f);
        // The golden hour's warm gain, on the light that is not blue
        // (PhotoCamera.hpp GoldenWarmShare).
        Set4(p.progComposite, "camGolden", _camera.goldenGain.r, _camera.goldenGain.g, _camera.goldenGain.b, 0.0f);
        // No screen-space shafts under the camera: their 40-step radial march
        // drew a fan of streaks and a hatch round a low sun, in the frame's
        // focal point; the air pass's beams are the camera's sun beams.
        // w: the width of the rods' warmth fade (camRod.w its start).
        Set4(p.progComposite, "camGlow", plan.bloomStrength * _lighting.camBloom * 0.1f, 0.0f,
             static_cast<float>(f.w) / static_cast<float>(std::max(f.h, 1)),
             rm::kScotopicWarmTo - rm::kScotopicWarmFrom);
        // The night's rod shift and the curve's white (the light past it goes
        // to white).
        const float night = std::min(std::max(_camera.nightEffect, 0.0f), 1.0f);
        Set4(p.progComposite, "camNight", rm::kScotopicShift * _lighting.camScotopic * night, rm::kScotopicLum,
             curve.white, rm::kWhiteExcessStops);
        Set4(p.progComposite, "camRod", rm::kScotopicTint.r, rm::kScotopicTint.g, rm::kScotopicTint.b,
             rm::kScotopicWarmFrom);
        const rm::Rgb shade = rm::kCameraShadeTint * (1.0f / rm::Luminance(rm::kCameraShadeTint));
        Set4(p.progComposite, "camShade", shade.r, shade.g, shade.b, _camera.shadeCool);
        // By day only: at night the warm smoke and the lamp pools are the dark tones.
        // w: a vehicle interior this frame (the composite's interior grade).
        Set4(p.progComposite, "camDark", 1.0f - (1.0f - rm::kCameraDarkSaturation) * (1.0f - night),
             rm::kCameraDarkFrom, rm::kCameraDarkTo, f.surfaceInterior ? 1.0f : 0.0f);
    }
    else
    {
        Set4(p.progComposite, "camParams", 0.0f, 1.0f, 0.0f, 0.0f);
    }
    DrawTo(plan.Runs(rm::PostStage::Sharpen) ? p.taaInFbo : _ssaaFbo, f.w, f.h);
    HazeCompositeUnbind(); // [garagon haze]
    if (glare.on)
    {
        glActiveTexture(GL_TEXTURE0 + Poseidon::gl33lighting::kCombatMaskUnit);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(glarePrevTex));
        glBindSampler(Poseidon::gl33lighting::kCombatMaskUnit, static_cast<GLuint>(glarePrevSampler));
        glActiveTexture(GL_TEXTURE0);
        GL33Bind::Invalidate();
    }
    if (surf)
    {
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (fogVeil)
        {
            glActiveTexture(GL_TEXTURE0 + Poseidon::gl33lighting::kFogVeilUnit);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        glActiveTexture(GL_TEXTURE0);
        GL33Bind::Invalidate();
    }
}

void EngineGL33::PostDebugView(const PostFrame& f)
{
    // Debug view 5: the linear depth over the whole frame target.
    const PostTargets& p = _post;
    glUseProgram(p.progDebugDepth);
    SetInt(p.progDebugDepth, "linDepthTex", 0);
    BindTex(0, p.linDepthTex);
    DrawTo(_ssaaFbo, f.w, f.h);
}

void EngineGL33::EndPostFullscreen()
{
    // Hand the GL state back: frame target bound with its full viewport, unit 0
    // sampler restored, caches invalidated so the next draw re-applies state.
    for (int unit : Poseidon::gl33lighting::kPostUnits)
    {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    BindMaterialSampler0(0);
    glBindVertexArray(0);
    glUseProgram(0);
    BindFrameRenderTarget();
    _pixelShaderSel = PSNone;
    GL33Bind::Invalidate();
    InvalidatePipelineCache();
}
