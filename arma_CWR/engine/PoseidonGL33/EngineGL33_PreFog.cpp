// Remastered lighting: the fog before the translucent stage.
//
// The volumetric fog (EngineGL33_PostFog.cpp) and the air pass
// (EngineGL33_PostAir.cpp) fog a pixel by the depth of the opaque world under
// it. Run on the finished frame they fogged smoke, fire and glass 50 m out by
// the depth of the land 2 km behind them, and the land's outline showed
// through them (translucent draws write no depth). Here they run at
// BeginTranslucentObjects instead, on the opaque world alone:
//   1. the frame target resolved (colour into the post pass's colour target,
//      depth and stencil into its depth target), the far slice's depth put
//      back (FarSliceDepth) and the linear depth built;
//   2. the fog's or the air's build and apply stages, as at the end of the
//      frame, into their own output; each also fills the translucent fog
//      volume (_preFog.building): the fog grid's cells and slices, rgb the
//      light scattered toward the eye and a the transmittance up to each
//      slice's far face;
//   3. that output copied back into every sample of the frame target's
//      colour (PreFogCopyBack), alpha (the ambient share after the fog) too;
//   4. the volume bound on kTransFogUnit and litTransFog turned on, so every
//      draw after it (smoke, flames, sparks, glass, roads, rain, and an opaque
//      object drawn late) takes the fog in front of its own depth
//      (TransFogGLSL's transFogAt), never the land's.
// The Air stage at the end of the frame is then skipped (PostSceneTex,
// RunPostStage), and so is night vision's fog (EndWorldScene). The glow and
// the horizon ring read the opaque world only, so a fireball lights no far
// land. A vehicle interior, a screen overlay and the HUD turn litTransFog off
// (SetTransFogDraws).

#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>
#include <PoseidonGL33/EngineGL33_PostPass.hpp>
#include <PoseidonGL33/GL33BindCache.hpp>
#include <Poseidon/Graphics/Core/GLBlendState.hpp>
#include <Poseidon/Graphics/Core/GLDepthStencilState.hpp>
#include <Poseidon/Graphics/Core/GLPipelineState.hpp>
#include <Poseidon/Foundation/Framework/Log.hpp>
#include <Poseidon/Graphics/Remaster/VolumetricFog.hpp>
#include <algorithm>
#include <cmath>
#include <string>

namespace rm = Poseidon::remaster;
using namespace Poseidon::gl33post;
using namespace Poseidon::gl33lighting;

namespace
{

GLuint CompilePreFogShader(GLenum type, const char* src, const char* name)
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
        char log[2048];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOG_ERROR(Graphics, "GL33 pre-fog: shader compile error [{}]: {}", name ? name : "?", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint LinkPreFogProgram(GLuint vs, PostShader shader)
{
    const GLuint fs = CompilePreFogShader(GL_FRAGMENT_SHADER, PostShaderSource(shader), PostShaderName(shader));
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
        char log[2048];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        LOG_ERROR(Graphics, "GL33 pre-fog: program link error [{}]: {}", PostShaderName(shader), log);
        glDeleteProgram(p);
        return 0;
    }
    const GLuint lit = glGetUniformBlockIndex(p, "LitConstants");
    if (lit != GL_INVALID_INDEX)
        glUniformBlockBinding(p, lit, kLitBinding);
    return p;
}

// The world pass's GL state the post passes change, put back as it was.
struct WorldGlState
{
    GLint program = 0, vao = 0, arrayBuffer = 0, drawFbo = 0, readFbo = 0;
    GLint viewport[4] = {}, scissorBox[4] = {};
    GLfloat depthRange[2] = {0.0f, 1.0f};
    GLboolean scissor = GL_FALSE, cull = GL_FALSE, stencil = GL_FALSE, a2c = GL_FALSE, depthClamp = GL_FALSE;
    // Multisample state a cutout draw (SetAlphaTest) or a sample-masked draw
    // left on: off for the passes and the copy-back (with alpha-to-coverage
    // or a sample mask on, the copy-back's alpha, the ambient share, would
    // leave samples of the frame target unwritten; alpha-to-one would force
    // that alpha to 1), back as found after.
    GLboolean a2one = GL_FALSE, sampleMask = GL_FALSE;
    // The draw buffers' colour write masks (context state: the surface
    // target's, buffer 1, may be off at the boundary).
    Poseidon::gl33post::ColorWriteMasks masks;

    void Save()
    {
        masks.Save();
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &arrayBuffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_SCISSOR_BOX, scissorBox);
        glGetFloatv(GL_DEPTH_RANGE, depthRange);
        scissor = glIsEnabled(GL_SCISSOR_TEST);
        cull = glIsEnabled(GL_CULL_FACE);
        stencil = glIsEnabled(GL_STENCIL_TEST);
        a2c = glIsEnabled(GL_SAMPLE_ALPHA_TO_COVERAGE);
        depthClamp = glIsEnabled(GL_DEPTH_CLAMP);
        a2one = glIsEnabled(GL_SAMPLE_ALPHA_TO_ONE);
        sampleMask = glIsEnabled(GL_SAMPLE_MASK);
        glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
        glDisable(GL_SAMPLE_ALPHA_TO_ONE);
        glDisable(GL_SAMPLE_MASK);
        Poseidon::gl33post::ColorWriteMasks::EnableAll();
    }

    static void Enable(GLenum cap, GLboolean on)
    {
        if (on)
            glEnable(cap);
        else
            glDisable(cap);
    }

    void Restore() const
    {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        glScissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
        glDepthRange(depthRange[0], depthRange[1]);
        Poseidon::GL33Bind::Vao(static_cast<GLuint>(vao));
        glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(arrayBuffer));
        glUseProgram(static_cast<GLuint>(program));
        Enable(GL_SCISSOR_TEST, scissor);
        Enable(GL_CULL_FACE, cull);
        Enable(GL_STENCIL_TEST, stencil);
        Enable(GL_SAMPLE_ALPHA_TO_COVERAGE, a2c);
        Enable(GL_DEPTH_CLAMP, depthClamp);
        Enable(GL_SAMPLE_ALPHA_TO_ONE, a2one);
        Enable(GL_SAMPLE_MASK, sampleMask);
        masks.Restore();
    }
};

} // namespace

void EngineGL33::FogBeforeTranslucents()
{
    const std::uint32_t frame = GetFrameCounter();
    if (_preFog.frame == frame)
        return;
    _preFog.volume = false;
    if (!_glContext || !SSAAActive() || !_ssaaFbo || _portraitTargetSize || !_lightingActive ||
        !_lighting.postEffects || _post.unavailable)
        return;
    int w = 0, h = 0;
    RenderTargetSize(w, h);
    if (w <= 0 || h <= 0)
        return;
    // The post targets at this size, made here on the first frame and after a
    // resize (the world's state, its framebuffer and viewport included, put
    // back after the making). Left to the end of the frame, those frames took
    // the old order: the fog over the finished frame by the opaque depth, the
    // far land's outline through the smoke.
    if (_post.w != w || _post.h != h || !_post.colorFbo || !_post.depthFbo || !_post.vao)
    {
        FlushAndFreeAllQueues(_queueNo);
        WorldGlState saved;
        saved.Save();
        const bool made = EnsurePostResources(w, h);
        saved.Restore();
        BindLightingTextures();
        ApplyDepthMode(_currentDepthMode);
        ApplyBlendMode(_currentBlendMode);
        UpdateSurfaceMask(true);
        _pixelShaderSel = PSNone;
        InvalidatePipelineCache();
        GL33Bind::Invalidate();
        if (!made || _post.w != w || _post.h != h || !_post.colorFbo || !_post.depthFbo || !_post.vao)
            return;
    }

    // High up, with nothing solid in view, no draw has opened the world pass:
    // it opens here for the clouds under the camera, and the post pass keeps
    // running instead of flipping off.
    if (!_worldPassOpen && !IsIn3DPass() && CloudsOverWorldWanted())
        BeginPass(PassId::Opaque);

    // Night vision: the classic programs' world, with no world pass. Its fog
    // (the volume's transmittance only, toward the forward fog's colour)
    // goes on the opaque world now, straight into the frame target; the
    // classic programs' translucents keep their forward fog.
    if (!_worldPassOpen)
    {
        if (!NightVisionFogOpen())
            return;
        WorldGlState saved;
        saved.Save();
        PostFogNightVision();
        saved.Restore();
        ApplyDepthMode(_currentDepthMode);
        ApplyBlendMode(_currentBlendMode);
        InvalidatePipelineCache();
        GL33Bind::Invalidate();
        if (_fog.appliedFrame == frame)
        {
            _preFog.frame = frame;
            _preFog.fog = true;
        }
        return;
    }

    if (!_remasterPrograms)
        return;
    const bool fog = _fog.on && _fog.mediumFrame == frame && !_fog.unavailable;
    const bool air = !fog && _airFrame == frame && !_post.airUnavailable && _post.progAirApply &&
                     (_airParts.haze || _airParts.valleyMist || _airParts.beams);
    const bool clouds = CloudsOverWorldWanted();
    if (!fog && !air && !clouds)
        return;
    if (!_preFog.progCopyBack && !_preFog.failed)
    {
        const GLuint vs = CompilePreFogShader(GL_VERTEX_SHADER, PostShaderSource(PostShader::Vertex),
                                              PostShaderName(PostShader::Vertex));
        _preFog.progCopyBack = LinkPreFogProgram(vs, PostShader::FogCopyBack);
        _preFog.progFogTrans = LinkPreFogProgram(vs, PostShader::FogTrans);
        if (vs)
            glDeleteShader(vs);
        if (!_preFog.progCopyBack)
        {
            LOG_ERROR(Graphics, "GL33 pre-fog: the copy-back failed to build; the fog stays at the end of the frame");
            _preFog.failed = true;
        }
        else if (!_preFog.progFogTrans)
        {
            LOG_ERROR(Graphics, "GL33 pre-fog: the translucent fog volume failed to build; translucent draws take no "
                                "volumetric fog");
        }
    }
    if (!_preFog.progCopyBack)
        return;

    // The world's queued draws first: the fog is laid over the world as drawn.
    FlushAndFreeAllQueues(_queueNo);
    WorldGlState saved;
    saved.Save();

    // 1. The resolve: colour, depth and stencil (the blits honour the scissor).
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, _ssaaFbo);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, _post.colorFbo);
    glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, _post.depthFbo);
    glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);

    PostFrame f;
    PostFrameGeometry(f);
    f.w = w;
    f.h = h;
    f.hw = (w + 1) / 2;
    f.hh = (h + 1) / 2;
    f.frameColor = _post.colorTex;
    f.camera = _camera.frameOn && _camera.frame == frame;
    f.plan.fog = fog;
    if (_taa.frameOn && _taa.frame == frame)
        f.noiseShift = static_cast<float>(std::fmod(0.6180339887 * static_cast<double>(_taa.sequence), 1.0));
    // A unit drawn in the far slice: the depth back over [0, 1] (sets the
    // depth range; the world's comes back below).
    FarSliceDepth(f);

    // 2. The build and apply stages, and the translucent fog volume.
    BeginPostFullscreen();
    PostLinearDepth(f);
    _preFog.building = true;
    if (fog)
        PostFog(f);
    else if (air)
        PostAir(f);
    _preFog.building = false;
    const bool applied = !fog && !air ? false
                         : fog        ? _fog.appliedFrame == frame && _fog.outTex != 0
                                      : _post.airOutTex != 0;

    // 3. Back into the frame target, with the combat lights' scattering (and
    // into the volume, for the translucent draws in front of it).
    if (applied)
        PreFogCopyBack(fog ? _fog.outTex : _post.airOutTex, f);
    // The volumetric clouds over it, for a flying camera.
    if (clouds)
        CloudsOverWorld(!applied ? _post.colorTex : (fog ? _fog.outTex : _post.airOutTex), f);
    EndPostFullscreen();

    // The world pass's state back.
    saved.Restore();
    BindLightingTextures();
    ApplyDepthMode(_currentDepthMode);
    ApplyBlendMode(_currentBlendMode);
    UpdateSurfaceMask(true);
    // ApplyDepthMode sets the stencil test as the mode wants; the saved
    // enables win where the world set them by hand.
    WorldGlState::Enable(GL_STENCIL_TEST, saved.stencil);
    WorldGlState::Enable(GL_CULL_FACE, saved.cull);
    _pixelShaderSel = PSNone;
    InvalidatePipelineCache();
    GL33Bind::Invalidate();
    if (!applied)
        return;

    // 4. The volume for the draws after this.
    _preFog.frame = frame;
    _preFog.fog = fog;
    if (_preFog.volume)
    {
        glActiveTexture(GL_TEXTURE0 + kTransFogUnit);
        glBindTexture(GL_TEXTURE_3D, _preFog.transTex);
        glBindSampler(static_cast<GLuint>(kTransFogUnit), 0);
        glActiveTexture(GL_TEXTURE0);
        GL33Bind::Invalidate();
    }
    SetTransFogDraws(true);
}

void EngineGL33::SetTransFogDraws(bool on, bool afterWorld)
{
    // After EndWorldScene only for a post-pass draw that binds the volume
    // itself (the world-space rain: before, its guard here kept it on the
    // analytic fog).
    const bool want = on && _preFog.volume && PreFogFrame() && TransFogSamplerAvailable() && _preFog.slices > 0 &&
                      (!_worldSceneEnded || afterWorld);
    if (want == _preFog.draws)
        return;
    // Draws already queued were drawn under the old setting.
    if (_glContext)
        FlushAndFreeAllQueues(_queueNo);
    _preFog.draws = want;
    if (want)
    {
        int w = 0, h = 0;
        RenderTargetSize(w, h);
        PostFrame g;
        PostFrameGeometry(g);
        SetLitSlot(LitConst::TransFog, _preFog.zFar, _preFog.k, static_cast<float>(_preFog.slices), 1.0f);
        SetLitSlot(LitConst::TransFogScreen, w > 0 ? 1.0f / static_cast<float>(w) : 0.0f,
                   h > 0 ? 1.0f / static_cast<float>(h) : 0.0f, 0.0f, 0.0f);
        SetLitSlot(LitConst::TransFogRect, g.rect[0], g.rect[1], g.rect[2], g.rect[3]);
    }
    else
    {
        SetLitSlot(LitConst::TransFog, 0.0f, 0.0f, 0.0f, 0.0f);
    }
    if (_glContext)
        UploadLitSlots(LitConst::TransFog, 3);
}

void EngineGL33::SetTransFogScreenScale(float scale)
{
    if (!_preFog.draws || !_glContext)
        return;
    int w = 0, h = 0;
    RenderTargetSize(w, h);
    SetLitSlot(LitConst::TransFogScreen, w > 0 ? scale / static_cast<float>(w) : 0.0f,
               h > 0 ? scale / static_cast<float>(h) : 0.0f, 0.0f, 0.0f);
    UploadLitSlots(LitConst::TransFogScreen, 1);
}
bool EngineGL33::TransFogVolume(unsigned int& tex, float layout[3]) const
{
    tex = 0;
    layout[0] = layout[1] = layout[2] = 0.0f;
    if (!PreFogFrame() || !_preFog.volume || !_preFog.transTex || _preFog.slices <= 0)
        return false;
    tex = _preFog.transTex;
    layout[0] = _preFog.zFar;
    layout[1] = _preFog.k;
    layout[2] = static_cast<float>(_preFog.slices);
    return true;
}

bool EngineGL33::EnsureTransFog(int cellsX, int cellsY, int slices)
{
    if (cellsX <= 0 || cellsY <= 0 || slices <= 0)
        return false;
    PreFogState& s = _preFog;
    if (s.transTex && s.cellsX == cellsX && s.cellsY == cellsY && s.slices == slices)
        return !s.transFbos.empty();
    DestroyTransFog();
    GL33Bind::ActiveUnit(kUploadUnit - GL_TEXTURE0);
    glGenTextures(1, &s.transTex);
    glBindTexture(GL_TEXTURE_3D, s.transTex);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA16F, cellsX, cellsY, slices, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAX_LEVEL, 0);
    glBindTexture(GL_TEXTURE_3D, 0);
    GL33Bind::Invalidate();
    bool complete = true;
    s.transFbos.assign(static_cast<size_t>(slices), 0u);
    for (int i = 0; i < slices; ++i)
    {
        GLuint fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, s.transTex, 0, i);
        const GLenum buf = GL_COLOR_ATTACHMENT0;
        glDrawBuffers(1, &buf);
        complete = complete && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        s.transFbos[static_cast<size_t>(i)] = fbo;
    }
    s.cellsX = cellsX;
    s.cellsY = cellsY;
    s.slices = slices;
    if (!complete)
    {
        LOG_ERROR(Graphics, "GL33 pre-fog: the translucent fog volume {}x{}x{} is incomplete", cellsX, cellsY, slices);
        DestroyTransFog();
        return false;
    }
    return true;
}

void EngineGL33::DestroyTransFog()
{
    PreFogState& s = _preFog;
    for (unsigned int& fbo : s.transFbos)
        if (fbo)
            glDeleteFramebuffers(1, &fbo);
    s.transFbos.clear();
    if (s.transTex)
    {
        GL33Bind::OnTexDeleted(s.transTex);
        glDeleteTextures(1, &s.transTex);
    }
    s.transTex = 0;
    s.cellsX = s.cellsY = s.slices = 0;
    s.volume = false;
}

bool EngineGL33::PreFogCopyBack(unsigned int tex, const PostFrame& f)
{
    const GLuint prog = _preFog.progCopyBack;
    // The combat lights' scattering, as the composite adds it (it adds none
    // on this frame then). Under the camera the composite adds it at the
    // metered exposure over the frame's light times that exposure: into the
    // stored light divided by it (the eye's last adaptation; it moves slowly).
    const bool combat = _combat.active && _combat.scatterCount > 0 && _combat.exposure > 0.0f;
    float scale = 1.0f;
    if (f.camera)
        scale = 1.0f / std::max(std::exp2(_camera.exposureLog2 - _camera.preExposureLog2), 1e-6f);
    glBindFramebuffer(GL_FRAMEBUFFER, _ssaaFbo);
    // Colour attachment 0 only: the surface target (1) and the kaiju haze (3)
    // keep what the world wrote.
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
    SetInt(prog, "srcTex", 0);
    SetInt(prog, "depthTex", 5);
    BindTex(0, tex);
    glBindSampler(0, 0);
    BindTex(5, _post.depthTex);
    Set4(prog, "copyMode", combat ? 1.0f : 0.0f, f.camera ? 1.0f : 0.0f, scale, 0.0f);
    Set4(prog, "projInfo", f.projInfo[0], f.projInfo[1], f.projInfo[2], f.projInfo[3]);
    Set4(prog, "depthMap", f.depthScale, f.depthBias, 0.0f, 0.0f);
    Set4(prog, "worldRect", f.rect[0], f.rect[1], f.rect[2], f.rect[3]);
    SetCombatScatterUniforms(prog, combat ? _combat.exposure : 0.0f);
    DrawTo(_ssaaFbo, f.w, f.h);
    GLenum restore[4];
    for (int i = 0; i < 4; ++i)
        restore[i] = static_cast<GLenum>(bufs[i]);
    glDrawBuffers(4, restore);
    // The volume: each slice adds the scattering in front of its far face
    // (rgb only), so a translucent fragment takes the glow in front of it and
    // covers the glow behind it by its own alpha.
    if (combat && _preFog.volume && _preFog.slices > 0 &&
        _preFog.transFbos.size() == static_cast<size_t>(_preFog.slices))
    {
        Set4(prog, "copyMode", 2.0f, f.camera ? 1.0f : 0.0f, scale, 0.0f);
        Poseidon::render::blend::AdditiveKeepAlpha();
        const float k = _preFog.k;
        const float invEk = k < 1e-3f ? 0.0f : 1.0f / (std::exp(k) - 1.0f);
        for (int s = 0; s < _preFog.slices; ++s)
        {
            const float t = static_cast<float>(s + 1) / static_cast<float>(_preFog.slices);
            const float z = k < 1e-3f ? _preFog.zFar * t : _preFog.zFar * (std::exp(k * t) - 1.0f) * invEk;
            Set4(prog, "copyGrid", static_cast<float>(_preFog.cellsX), static_cast<float>(_preFog.cellsY), z, 0.0f);
            DrawTo(_preFog.transFbos[static_cast<size_t>(s)], _preFog.cellsX, _preFog.cellsY);
        }
        Poseidon::render::blend::Opaque();
    }
    BindTex(5, 0);
    BindTex(0, 0);
    if (combat)
        _preFog.combatFrame = GetFrameCounter();
    return combat;
}