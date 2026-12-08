// [garagon haze, 2026-12-07] The kaiju glow's haze.
//
// Garagon's glow 7 fins are a blue light, but by day and at dusk the light stopped dead at the fin's edge:
// the camera's bloom takes only light past the curve's shoulder, capped, and a saturated blue fin never gets
// there. The owner asked for a haze, blue throughout ("blue blue blue": no white core, no white bloom).
//
// Only the kaiju glow feeds it, so nothing else in the game changes look:
//   - World pass: while the glow stream of a kaiju whose glow hazes is bound (Engine::SetGlowHaze, from
//     Game/Kaiju/KaijuGlow.cpp: a glowLight glow, its trait glowHaze) the frame target's draw buffers take
//     attachment 3, an RGBA16F target of the frame's samples, cleared on the first such draw of a frame. The
//     remastered lit programs write the band's own glow there (fragHaze: rgb the glow before the camera, through
//     the fog; a its view depth times its brightest channel). Its colour mask follows the program and the blend
//     mode as the surface target's does (opaque draws of the remastered lit programs). Between those draws
//     attachment 3 is out of the draw buffers, so no other draw ever writes it.
//   - Post pass: the resolve copies it out (HazeResolve); the composite (PostKaijuHaze) takes it to half
//     resolution, each texel kept only where the frame still shows the glow (a tree drawn after him in front of
//     a fin leaves the target as it was: its depth is held against the frame's), down a seven-level chain and
//     back up (the bloom's own programs), and lays the result on the finished, tone-mapped frame like light on
//     a screen, never above 1, its red and green held back so it stays blue.
//   - A frame with no hazing kaiju runs none of it: the composite's hazeParams.x is 0 and the frame is as before.
//
// The haze is display light: the glow 7 exposure anchor (HoldGlowExposure) and the camera's meter never see it.

#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>
#include <PoseidonGL33/EngineGL33_PostPass.hpp>
#include <PoseidonGL33/GL33BindCache.hpp>
#include <Poseidon/Graphics/Core/GLBlendState.hpp>
#include <Poseidon/Core/Global.hpp>

#include <algorithm>

using namespace Poseidon::gl33post;

namespace
{
// The haze's strength on the frame per unit of glow weight (display-linear light of the summed chain).
constexpr float kHazeGain = 0.5f;
// Each wider level of the chain added onto the narrower one at this weight (below 1: the haze falls off with
// distance from the fin instead of lying as an even band).
constexpr float kHazeUpWeight = 0.85f;
// Red and green kept in the haze past the fin (its hue a little bluer than the glow's own; "blue blue blue"); on
// the fin itself the haze is blue alone, so it fills the fin's darker facets without paling it.
constexpr float kHazeRedGreen = 0.85f;
// The haze taken off the glowing fin itself (1 = all): the fin keeps glow 7's saturated blue, the haze lies past it.
constexpr float kHazeOffFin = 0.5f;
// The composite reads the haze on the decal batch's unit, which only a batched decal draw binds (with its own
// sampler); the composite binds it with no sampler object and hands it back as it was.
constexpr int kHazeUnit = Poseidon::gl33lighting::kDecalLayerUnit;

GLuint CompileHaze(GLenum type, const char* src)
{
    if (!src)
        return 0;
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[1024] = {};
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOG_ERROR(Graphics, "GL33 kaiju haze: shader compile error: {}", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}
} // namespace

// ---- World pass: the haze target -----------------------------------------------------------------------

void EngineGL33::SetGlowHaze(float weight)
{
    _haze.drawWeight = weight > 0.0f ? weight : 0.0f;
}

bool EngineGL33::HazeThisFrame() const
{
    return _haze.rb && _haze.frameValid && _haze.frame == GetFrameCounter() && _haze.frameWeight > 0.0f;
}

void EngineGL33::DestroyHazeTarget()
{
    if (_haze.rb)
        glDeleteRenderbuffers(1, &_haze.rb);
    _haze.rb = 0;
    _haze.fbo = 0;
    _haze.w = _haze.h = _haze.samples = 0;
    _haze.open = false;
    _haze.maskOn = true;
    _haze.frameValid = false;
    _haze.frameWeight = 0.0f;
}

void EngineGL33::HazeBegin()
{
    const float weight = _haze.drawWeight;
    if (_haze.open || weight <= 0.0f || _haze.failed || !_worldPassOpen || !_remasterPrograms || !_lightingActive ||
        !_lighting.postEffects || !_ssaaFbo || _portraitTargetSize)
        return;
    GLint drawFbo = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    if (static_cast<unsigned int>(drawFbo) != _ssaaFbo)
        return;
    const int samples = _msaaSamples > 1 ? _msaaSamples : 0;
    if (_haze.rb && (_haze.w != _ssaaW || _haze.h != _ssaaH || _haze.samples != samples))
    {
        if (_haze.fbo == _ssaaFbo)
            glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_RENDERBUFFER, 0);
        DestroyHazeTarget();
    }
    if (!_haze.rb)
    {
        glGenRenderbuffers(1, &_haze.rb);
        glBindRenderbuffer(GL_RENDERBUFFER, _haze.rb);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA16F, _ssaaW, _ssaaH);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        _haze.w = _ssaaW;
        _haze.h = _ssaaH;
        _haze.samples = samples;
        _haze.fbo = 0;
        _haze.frameValid = false;
    }
    if (_haze.fbo != _ssaaFbo)
    {
        // Attached for the frame target's life (DestroySSAATarget drops it with the frame target).
        glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_RENDERBUFFER, _haze.rb);
        if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            LOG_WARN(Graphics, "GL33: kaiju haze target {}x{} ({} samples) incomplete; the glow has no haze", _ssaaW,
                     _ssaaH, samples);
            glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_RENDERBUFFER, 0);
            DestroyHazeTarget();
            _haze.failed = true;
            return;
        }
        _haze.fbo = _ssaaFbo;
        _haze.frameValid = false;
        LOG_INFO(Graphics, "GL33: kaiju haze target {}x{} ({} samples)", _ssaaW, _ssaaH, samples);
    }
    const GLenum surfBuf = _surfTargetOn ? static_cast<GLenum>(GL_COLOR_ATTACHMENT1) : static_cast<GLenum>(GL_NONE);
    const GLenum bufs[4] = {GL_COLOR_ATTACHMENT0, surfBuf, GL_NONE, GL_COLOR_ATTACHMENT3};
    glDrawBuffers(4, bufs);
    if (!_haze.frameValid || _haze.frame != GetFrameCounter())
    {
        // The first hazing draw of the frame: nothing glows yet.
        const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
        if (scissor)
            glDisable(GL_SCISSOR_TEST);
        glColorMaski(3, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        glClearBufferfv(GL_COLOR, 3, zero);
        if (scissor)
            glEnable(GL_SCISSOR_TEST);
        _haze.frame = GetFrameCounter();
        _haze.frameValid = true;
        _haze.frameWeight = 0.0f;
    }
    _haze.frameWeight = std::max(_haze.frameWeight, weight);
    _haze.open = true;
    UpdateHazeMask(true);
}

void EngineGL33::HazeEnd()
{
    _haze.drawWeight = 0.0f;
    if (!_haze.open)
        return;
    _haze.open = false;
    GLint drawFbo = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, _ssaaFbo);
    const GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(_surfTargetOn ? 2 : 1, bufs);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
    glColorMaski(3, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    _haze.maskOn = true;
}

void EngineGL33::UpdateHazeMask(bool force)
{
    if (!_haze.open)
        return;
    // The remastered lit programs write fragHaze (the object main its glow, the others nothing); an opaque draw
    // only: a blended one would lay its own glow over the target's.
    const bool want = _surfProgram && _currentBlendMode == BlendMode::Opaque;
    if (!force && want == _haze.maskOn)
        return;
    _haze.maskOn = want;
    const GLboolean m = want ? GL_TRUE : GL_FALSE;
    glColorMaski(3, m, m, m, m);
}

// ---- Post pass: the haze chain -------------------------------------------------------------------------

void EngineGL33::DestroyHazePost()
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
    delFbo(_haze.srcFbo);
    delTex(_haze.srcTex);
    for (int i = 0; i < KaijuHaze::kLevels; ++i)
    {
        delFbo(_haze.levelFbo[i]);
        delTex(_haze.tex[i]);
        _haze.lw[i] = _haze.lh[i] = 0;
    }
    _haze.postW = _haze.postH = 0;
    _haze.resolved = false;
}

void EngineGL33::HazeResolve(const PostFrame& f)
{
    _haze.resolved = false;
    if (!HazeThisFrame() || _haze.fbo != _ssaaFbo || _haze.w != f.w || _haze.h != f.h)
        return;
    if (_haze.postW != f.w || _haze.postH != f.h || !_haze.srcTex)
    {
        DestroyHazePost();
        auto make = [](int w, int h, bool linear)
        {
            GLuint t = 0;
            glGenTextures(1, &t);
            glBindTexture(GL_TEXTURE_2D, t);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
            return t;
        };
        auto fbo = [](GLuint tex)
        {
            GLuint fb = 0;
            glGenFramebuffers(1, &fb);
            glBindFramebuffer(GL_FRAMEBUFFER, fb);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
            return fb;
        };
        // Made on the upload unit, which any pass may use (no world texture lives there).
        GL33Bind::ActiveUnit(kUploadUnit - GL_TEXTURE0);
        bool complete = true;
        _haze.srcTex = make(f.w, f.h, false);
        _haze.srcFbo = fbo(_haze.srcTex);
        complete = complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        int w = (f.w + 1) / 2, h = (f.h + 1) / 2;
        for (int i = 0; i < KaijuHaze::kLevels; ++i)
        {
            _haze.lw[i] = w = std::max(w, 1);
            _haze.lh[i] = h = std::max(h, 1);
            _haze.tex[i] = make(w, h, true);
            _haze.levelFbo[i] = fbo(_haze.tex[i]);
            complete = complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            w = (w + 1) / 2;
            h = (h + 1) / 2;
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        GL33Bind::Invalidate();
        if (!complete)
        {
            LOG_WARN(Graphics, "GL33 kaiju haze: post targets {}x{} incomplete; the glow has no haze", f.w, f.h);
            DestroyHazePost();
            _haze.failed = true;
            return;
        }
        _haze.postW = f.w;
        _haze.postH = f.h;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, _ssaaFbo);
    glReadBuffer(GL_COLOR_ATTACHMENT3);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, _haze.srcFbo);
    glBlitFramebuffer(0, 0, f.w, f.h, 0, 0, f.w, f.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    _haze.resolved = true;
}

bool EngineGL33::PostKaijuHaze(const PostFrame& f)
{
    if (!_haze.resolved || !_post.progBloomDown || !_post.progBloomUp)
        return false;
    if (!_haze.progTried)
    {
        _haze.progTried = true;
        using Poseidon::gl33lighting::PostShader;
        using Poseidon::gl33lighting::PostShaderSource;
        GLuint vs = CompileHaze(GL_VERTEX_SHADER, PostShaderSource(PostShader::Vertex));
        GLuint fs = CompileHaze(GL_FRAGMENT_SHADER, PostShaderSource(PostShader::HazeMask));
        if (vs && fs)
        {
            GLuint prog = glCreateProgram();
            glAttachShader(prog, vs);
            glAttachShader(prog, fs);
            glLinkProgram(prog);
            GLint ok = 0;
            glGetProgramiv(prog, GL_LINK_STATUS, &ok);
            if (ok)
                _haze.progMask = prog;
            else
            {
                char log[1024] = {};
                glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
                LOG_ERROR(Graphics, "GL33 kaiju haze: program link error: {}", log);
                glDeleteProgram(prog);
            }
        }
        if (vs)
            glDeleteShader(vs);
        if (fs)
            glDeleteShader(fs);
    }
    if (!_haze.progMask)
        return false;
    const PostTargets& p = _post;
    // The first level: the glow where the frame shows it, half resolution.
    glUseProgram(_haze.progMask);
    SetInt(_haze.progMask, "hazeSrc", 0);
    SetInt(_haze.progMask, "depthTex", 2);
    Set4(_haze.progMask, "projInfo", f.projInfo[0], f.projInfo[1], f.projInfo[2], f.projInfo[3]);
    Set4(_haze.progMask, "depthMap", f.depthScale, f.depthBias, 0.0f, 0.0f);
    Set4(_haze.progMask, "screen", static_cast<float>(f.w), static_cast<float>(f.h), 1.0f / f.w, 1.0f / f.h);
    BindTex(0, _haze.srcTex);
    BindTex(2, p.depthTex);
    DrawTo(_haze.levelFbo[0], _haze.lw[0], _haze.lh[0]);
    // Down the chain (the bloom's plain 4 x 4 box past its first level) ...
    glUseProgram(p.progBloomDown);
    SetInt(p.progBloomDown, "srcTex", 0);
    Set4(p.progBloomDown, "bloomParams", 0.0f, 0.0f, 0.0f, 0.0f);
    Set4(p.progBloomDown, "camParams", 0.0f, 1.0f, 0.0f, 0.0f);
    for (int i = 1; i < KaijuHaze::kLevels; ++i)
    {
        BindTex(0, _haze.tex[i - 1]);
        Set2(p.progBloomDown, "srcTexel", 1.0f / _haze.lw[i - 1], 1.0f / _haze.lh[i - 1]);
        DrawTo(_haze.levelFbo[i], _haze.lw[i], _haze.lh[i]);
    }
    // ... and back up, each level added onto the larger one (the bloom's tent) at kHazeUpWeight, so the haze is
    // strongest at the fin and falls off with distance (an even weight drew a flat band); alpha is kept, so the
    // first level keeps its share of glowing texels for the composite.
    glUseProgram(p.progBloomUp);
    SetInt(p.progBloomUp, "srcTex", 0);
    glEnable(GL_BLEND);
    glBlendColor(0.0f, 0.0f, 0.0f, kHazeUpWeight);
    glBlendFuncSeparate(GL_CONSTANT_ALPHA, GL_ONE, GL_ZERO, GL_ONE);
    for (int i = KaijuHaze::kLevels - 1; i > 0; --i)
    {
        BindTex(0, _haze.tex[i]);
        Set2(p.progBloomUp, "srcTexel", 1.0f / _haze.lw[i], 1.0f / _haze.lh[i]);
        DrawTo(_haze.levelFbo[i - 1], _haze.lw[i - 1], _haze.lh[i - 1]);
    }
    glBlendColor(0.0f, 0.0f, 0.0f, 0.0f);
    Poseidon::render::blend::Opaque();
    return true;
}

// The composite's haze: its uniforms on the bound composite program, and this frame's haze on kHazeUnit with no
// sampler object (the unit's own binding and sampler kept and handed back by HazeCompositeUnbind). hazeParams.x
// 0 leaves the frame exactly as before.
void EngineGL33::HazeCompositeBind(unsigned int prog, bool on)
{
    SetInt(prog, "hazeTex", kHazeUnit);
    Set4(prog, "hazeParams", on ? kHazeGain * _haze.frameWeight : 0.0f, kHazeRedGreen, kHazeOffFin, 0.0f);
    _haze.bound = false;
    if (!on)
        return;
    GLint tex = 0, sampler = 0;
    glActiveTexture(GL_TEXTURE0 + kHazeUnit);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
    glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
    _haze.prevTex = static_cast<unsigned int>(tex);
    _haze.prevSampler = static_cast<unsigned int>(sampler);
    glBindSampler(kHazeUnit, 0);
    glBindTexture(GL_TEXTURE_2D, _haze.tex[0]);
    glActiveTexture(GL_TEXTURE0);
    _haze.bound = true;
}

void EngineGL33::HazeCompositeUnbind()
{
    if (!_haze.bound)
        return;
    _haze.bound = false;
    glActiveTexture(GL_TEXTURE0 + kHazeUnit);
    glBindTexture(GL_TEXTURE_2D, _haze.prevTex);
    glBindSampler(kHazeUnit, _haze.prevSampler);
    glActiveTexture(GL_TEXTURE0);
    GL33Bind::Invalidate();
}
