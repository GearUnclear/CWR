#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>
#include <PoseidonGL33/GL33BindCache.hpp>
#include <PoseidonGL33/TextureGL33.hpp>
#include <Poseidon/Graphics/Core/GLBlendState.hpp>
#include <Poseidon/Graphics/Core/GLClear.hpp>
#include <Poseidon/Graphics/Core/GLCullState.hpp>
#include <Poseidon/Graphics/Core/GLDepthStencilState.hpp>
#include <Poseidon/Graphics/Core/GLPipelineState.hpp>
#include <Poseidon/Graphics/Core/GLSampler.hpp>
#include <Poseidon/Graphics/Shared/RenderDocCapture.hpp>
#include <Poseidon/Graphics/Rendering/ValidateRenderPassDescriptor.hpp>

#include <glad/gl.h>

#include <cmath>
#include <cstdlib>

void EngineGL33::ConfigureSampler(unsigned int sampler, int bits, float aniso, float bias)
{
    // Sampler objects override the per-texture filter state, so they must match
    // the trilinear + anisotropic setup from TextureGL33_Init — mip-nearest with
    // no anisotropy here made distant oblique textures (chain-link fences, fence
    // tops) shimmer with bright pixel highlights as mip selection flipped.
    const bool point = (bits & 4) != 0;
    const bool clampU = (bits & 1) != 0;
    const bool clampV = (bits & 2) != 0;

    GLenum minFilter = point ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR;
    GLenum magFilter = point ? GL_NEAREST : GL_LINEAR;

    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, minFilter);
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, magFilter);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, clampU ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, clampV ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    if (!point && aniso > 1.0f)
    {
        glSamplerParameterf(sampler, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso);
    }
    // The TAA texture LOD bias, only ever on the twin set (a new sampler's
    // bias is 0): UpdateTaaBiasedSamplers between frames.
    if (bias != 0.0f)
        glSamplerParameterf(sampler, GL_TEXTURE_LOD_BIAS, bias);
}

void EngineGL33::CreateSamplerStates()
{
    glGenSamplers(8, _samplerObjects);
    glGenSamplers(8, _samplerBiased);
    float maxAniso = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
    _samplerAniso = maxAniso < 16.0f ? maxAniso : 16.0f;
    // The twin set starts unbiased; the next InitDraw gives it the knob's bias.
    for (int i = 0; i < 8; i++)
    {
        ConfigureSampler(_samplerObjects[i], i, _samplerAniso, 0.0f);
        ConfigureSampler(_samplerBiased[i], i, _samplerAniso, 0.0f);
    }
    _samplerBiasedValue = 0.0f;
    _samplerBiasOn = false;
    // Bind default sampler (linear, wrap) to both texture units
    glBindSampler(0, _samplerObjects[0]);
    glBindSampler(1, _samplerObjects[0]);
    _samplerSlot0 = 0;
    _taa.mipBiasApplied = 0.0f; // new samplers carry no TAA texture LOD bias
}

void EngineGL33::DestroySamplerStates()
{
    glDeleteSamplers(8, _samplerObjects);
    memset(_samplerObjects, 0, sizeof(_samplerObjects));
    glDeleteSamplers(8, _samplerBiased);
    memset(_samplerBiased, 0, sizeof(_samplerBiased));
    _samplerBiasedValue = 0.0f;
    _samplerBiasOn = false;
}

void EngineGL33::UpdateTaaBiasedSamplers()
{
    // Between frames only (InitDraw, after the bias is off): a sampler the GPU
    // may still read is written only when the knob moves to a new non-zero
    // value, never per frame or mid-frame. A knob of 0 binds the plain set.
    float bias = _lighting.taaMipBias;
    // EX9-WEAK (Q-4): with the world below the window the textures are picked
    // for the window's pixels, as the upsampling resolve rebuilds them there
    // (log2 of the scale more detail).
    if (bias != 0.0f && XpUpscaleActive() && _xpUpScale < 1.0f)
        bias += std::log2(_xpUpScale);
    if (!_samplerBiased[0] || bias == 0.0f || bias == _samplerBiasedValue)
        return;
    for (int i = 0; i < 8; i++)
        ConfigureSampler(_samplerBiased[i], i, _samplerAniso, bias);
    _samplerBiasedValue = bias;
}

void EngineGL33::SetMaterialSamplerBias(bool on)
{
    // The world's passes of a TAA frame draw through the twin set, everything
    // else through the plain one. Swapping sets rebinds what holds a material
    // sampler now: unit 0 (its sampler index kept), unit 1 (the default
    // sampler) and the sea's next-frame unit while the sea is open.
    if (on == _samplerBiasOn || !_samplerObjects[0])
        return;
    _samplerBiasOn = on;
    if (_samplerSlot0 >= 0)
        Poseidon::render::sampler::BindSlot0(MaterialSampler(_samplerSlot0));
    glBindSampler(1, MaterialSampler(0));
    if (_seaOpen)
        glBindSampler(Poseidon::gl33lighting::kSeaNextFrameUnit, MaterialSampler(0));
}

void EngineGL33::BindMaterialSampler0(int i)
{
    _samplerSlot0 = i;
    Poseidon::render::sampler::BindSlot0(MaterialSampler(i));
}

void EngineGL33::ApplySamplerState()
{
    int bits = (_pointSampling ? 4 : 0) | (_lastClampU ? 1 : 0) | (_lastClampV ? 2 : 0);
    // Per-draw sampler routes through `BindSlot0` which physically
    // can only bind slot 0 — slot 1 (detail/grass/specular) keeps
    // the default linear-wrap sampler set during
    // CreateSamplerStates().  B-022's "leftover slot-1 sampler"
    // class is unrepresentable here: there is no `BindSlot1` helper.
    _samplerSlot0 = bits;
    Poseidon::render::sampler::BindSlot0(MaterialSampler(bits));
}

void EngineGL33::ApplyBlendMode(BlendMode mode)
{
    if (!_glContext)
        return;
    _currentBlendMode = mode;
    // Remastered lighting: opaque draws write their ambient share into the
    // frame alpha and blended draws keep it (see EngineGL33_PostFX.cpp).
    const bool keepAlpha = _lightingActive;
    SetLitOpaque(mode == BlendMode::Opaque, mode == BlendMode::Additive);
    // Each Poseidon::render::blend helper sets enable + func atomically; partial
    // state ("blend enabled but func not set") is unrepresentable.
    switch (mode)
    {
        case BlendMode::Opaque:
            Poseidon::render::blend::Opaque();
            break;
        case BlendMode::AlphaBlend:
            if (keepAlpha && _taa.coverTrack && _taa.frame == GetFrameCounter())
            {
                Poseidon::render::blend::AlphaBlendTrackCover();
                // The surface and haze targets keep their alpha (codes, shares).
                if (GLAD_GL_ARB_draw_buffers_blend && glad_glBlendFuncSeparateiARB)
                    for (GLuint b = 1; b < 4; ++b)
                        glBlendFuncSeparateiARB(b, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
            }
            else if (keepAlpha)
                Poseidon::render::blend::AlphaBlendKeepAlpha();
            else
                Poseidon::render::blend::AlphaBlend();
            break;
        case BlendMode::Additive:
            if (keepAlpha)
                Poseidon::render::blend::AdditiveKeepAlpha();
            else
                Poseidon::render::blend::Additive();
            break;
        case BlendMode::Shadow:
            if (keepAlpha)
                Poseidon::render::blend::ShadowKeepAlpha();
            else
                Poseidon::render::blend::Shadow();
            break;
    }
    // Surface light: opaque and alpha-blended lit draws write the surface
    // target (blended by their own alpha), additive glows and shadow quads not.
    UpdateSurfaceMask();
}

void EngineGL33::ApplyDepthMode(DepthMode mode)
{
    if (!_glContext)
        return;
    _currentDepthMode = mode;

    // Each `Poseidon::render::depthstencil` helper sets depth-test / depth-func /
    // depth-mask / stencil-state atomically for the named mode.
    // Partial-state desync (e.g. depth-mask set but stencil left over
    // from previous mode) is unrepresentable because no helper omits
    // the stencil leg.  Matches D3D11's `D3D11_DEPTH_STENCIL_DESC`
    // which bundles depth + stencil at the API level.
    namespace ds = Poseidon::render::depthstencil;
    // The stencil leg carries the draw's surface tag for the screen-space
    // reflections (ApplyPassState sets _ssrStencil; the default is REPLACE 0
    // into every bit, the state of before the tags).
    const ds::StencilTag tag{_ssrStencil.ref, _ssrStencil.writeMask, _ssrStencil.shadowCompareMask};
    switch (mode)
    {
        case DepthMode::Normal:
            ds::Normal(_hasStencilBuffer, tag);
            break;
        case DepthMode::ReadOnly:
            ds::ReadOnly(_hasStencilBuffer, tag);
            break;
        case DepthMode::Disabled:
            ds::Disabled(_hasStencilBuffer, tag);
            break;
        case DepthMode::Shadow:
            ds::Shadow(_hasStencilBuffer, tag);
            break;
    }
    _ssrStencilApplied = _ssrStencil;
    _ssrStencilValid = true;
}

void EngineGL33::SetDrawSampleMask(unsigned mask)
{
    FlushQueues();
    if (mask != 0)
    {
        glEnable(GL_SAMPLE_MASK);
        glSampleMaski(0, mask);
    }
    else
    {
        glDisable(GL_SAMPLE_MASK);
    }
}

void EngineGL33::SetAlphaTest(bool enable, DWORD ref, bool alphaToCoverage)
{
    _psConstants.alphaRef[0] = static_cast<float>(ref) / 255.0f;
    _psConstants.alphaRef[1] = enable ? 1.0f : 0.0f;
    _psConstants.alphaRef[2] = alphaToCoverage ? 1.0f : 0.0f;
    _psConstants.alphaRef[3] = _debugFlatColor ? 1.0f : 0.0f;
    UploadPSConstant(PSConstants::SlotAlphaRef, _psConstants.alphaRef);
    // Coverage comes from the fragment's output alpha (sharpened around the
    // cutout threshold in the shader); the multisample resolve then grades
    // sub-pixel cutout features instead of the alpha test keeping or killing
    // the whole pixel.
    if (alphaToCoverage != _a2cBound)
    {
        if (alphaToCoverage)
            glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
        else
            glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
        _a2cBound = alphaToCoverage;
    }
    // Remastered: the covered samples store alpha 1 (no sky-light share), so a
    // cutout's resolved edge does not read as extra share in the post pass's
    // occlusion. Classic never enables it.
    const bool alphaToOne = alphaToCoverage && _remasterPrograms;
    if (alphaToOne != _a2oneBound)
    {
        if (alphaToOne)
            glEnable(GL_SAMPLE_ALPHA_TO_ONE);
        else
            glDisable(GL_SAMPLE_ALPHA_TO_ONE);
        _a2oneBound = alphaToOne;
    }
}

// Atomic pipeline bind reading from `RenderPassDescriptor`.  Declares
// the full backend state every draw needs and forwards to the state-
// helper functions (`ApplyDepthMode`, `ApplyBlendMode`, etc.) which
// keep their own per-state caches (`_vertexShaderSel`,
// `_pixelShaderSel`, `_formatSet`, `_texGenMode`) to short-circuit
// redundant work.
//
// Single source of truth: each helper's own cache.  ApplyPipeline
// declares full state — partial state remains structurally impossible
// — and forwards.  No outer diff layer: a second cache here would risk
// falling out of sync with the helpers' caches.
//
// Cull mode + front face come from `d.cull` / `d.frontFace` so
// mirrored / shadow / double-sided draws bind the right winding
// without a force-bind defensive symptom-fix.
void EngineGL33::ApplyPipeline(const Poseidon::render::RenderPassDescriptor& d)
{
    if (!_glContext)
        return;

    // Pass-state dedup (perf effort 06): identical descriptor under the same
    // pass context means identical GL state — skip the re-apply. The A2C
    // inputs (3D pass + coverage toggle) are part of the key because the
    // alpha-test branch below derives from them, not just from d.
    const bool ctxIn3d = IsIn3DPass();
    const bool ctxA2c = GetAlphaToCoverage();
    const PipelineVertexInput vertexInput = _pipelineVertexInput;
    const bool meshVertexInput = vertexInput == PipelineVertexInput::Mesh ||
                                 (vertexInput == PipelineVertexInput::ActivePass && IsIn3DPass());
    if (_lastApplied.valid && ctxIn3d == _lastApplied.in3d && ctxA2c == _lastApplied.a2c &&
        vertexInput == _lastApplied.vertexInput && d == _lastApplied.d)
        return;

    // Validate the descriptor against the invariants listed in
    // `ValidateRenderPassDescriptor.hpp`.  Violations come from a
    // producer / translation bug (not from runtime data), so logging
    // once per draw is fine — the warning identifies which invariant
    // broke and the rest of the pipeline still binds.  In release
    // builds the check is effectively free (return-on-success in a
    // header-inlined linear scan).
    if (const char* invariant = Poseidon::render::ValidateRenderPassDescriptor(d))
    {
        LOG_DEBUG(Graphics, "GL33: descriptor invariant violated: {} (pass={}, blend={}, depth={}, fog={})", invariant,
                  static_cast<int>(d.pass), static_cast<int>(d.blend), static_cast<int>(d.depth),
                  static_cast<int>(d.fog));
    }

    // -- Sampler --------------------------------------------------------
    _pointSampling = (d.sampler.filter == Poseidon::render::SamplerFilter::Point);
    _lastClampU = d.sampler.clampU;
    _lastClampV = d.sampler.clampV;
    ApplySamplerState();

    // -- Depth + stencil ------------------------------------------------
    // Poseidon::render::DepthMode / BlendMode positions match the engine enums;
    // static_cast through the underlying type keeps the conversion
    // trivial.  A switch would be more defensive against future
    // reordering, but the static_asserts further down would catch that.
    ApplyDepthMode(static_cast<DepthMode>(static_cast<int>(d.depth)));

    // -- Blend ----------------------------------------------------------
    ApplyBlendMode(static_cast<BlendMode>(static_cast<int>(d.blend)));

    // -- Fog ------------------------------------------------------------
    SetShaderFogEnabled(d.fog == Poseidon::render::FogMode::Enabled);

    // -- Alpha test ----------------------------------------------------
    const bool alphaTest =
        (d.alpha == Poseidon::render::AlphaMode::Test || d.alpha == Poseidon::render::AlphaMode::TestAndBlend);
    // Alpha-to-coverage only on OPAQUE cutout draws in the 3D pass.  The
    // blend gate is load-bearing: AlphaMode::Test also rides on blended
    // descriptors (IsAlphaFog glass / IsLight flares / shadow quads use a
    // ref=1 discard as a reject-fully-transparent optimization), and the A2C
    // alpha-sharpening would snap their uniform partial alpha to 1 — vehicle
    // glass rendered opaque white.  Screen-space (UI/HUD/fade) quads keep
    // exact legacy alpha-test semantics, and A2C without MSAA samples just
    // dithers.
    const bool a2c = alphaTest && d.alpha == Poseidon::render::AlphaMode::Test &&
                     d.blend == Poseidon::render::BlendMode::Opaque && meshVertexInput && GetAlphaToCoverage();
    SetAlphaTest(alphaTest, d.alphaRef, a2c);

    // -- Stencil exclusion (shadow path) -------------------------------
    DoStencilExclusion(d.stencilExclusion, false);

    // -- TexGen --------------------------------------------------------
    // Engine's `TexGenMode` is an unscoped enum (TGNone / TGFixed / etc.)
    // with a different ordering than Poseidon::render::TexGenMode — switch
    // explicitly.
    TexGenMode tg = TGNone;
    switch (d.texGen)
    {
        case Poseidon::render::TexGenMode::None:
            tg = TGNone;
            break;
        case Poseidon::render::TexGenMode::Fixed:
            tg = TGFixed;
            break;
        case Poseidon::render::TexGenMode::Water:
            tg = TGWater;
            break;
        case Poseidon::render::TexGenMode::Detail:
            tg = TGDetail;
            break;
        case Poseidon::render::TexGenMode::Grass:
            tg = TGGrass;
            break;
    }
    EnableDetailTexGen(tg, true);

    // -- Shader family -> vs / ps / multitexturing format --------------
    // Backend-specific shader IDs are resolved here from the
    // backend-neutral `d.shader` + the current vertex input layout.
    VertexShaderID vs = VSNone;
    PixelShaderID ps = PSNone;
    VFormatSet fmt = SingleTex;
    switch (d.shader)
    {
        case Poseidon::render::ShaderFamily::Shadow:
            // 3D vs screen-space shadow: VSShadow expects mesh-vertex
            // layout; VSScreen reads TLVertex.  Picking the wrong VS
            // would let it reinterpret subsequent draws' vertex data
            if (meshVertexInput)
            {
                vs = VSShadow;
                ps = PSShadow;
            }
            else
            {
                vs = VSScreen;
                ps = PSShadow;
            }
            fmt = SingleTex;
            break;
        case Poseidon::render::ShaderFamily::Water:
            vs = meshVertexInput ? VSTransform : VSNone;
            ps = PSWater;
            // The landscape's sea (routed here in Remastered, BuildContext::
            // remasteredSea) keeps the detail texgen and its specular layer:
            // data\specular_dx.paa, whose alpha is the ripple pattern.
            fmt = d.texGen == Poseidon::render::TexGenMode::Detail ? SpecularTex : DetailTex;
            break;
        case Poseidon::render::ShaderFamily::Detail:
            vs = meshVertexInput ? VSTransform : VSNone;
            ps = PSDetail;
            fmt = DetailTex;
            break;
        case Poseidon::render::ShaderFamily::Grass:
            vs = meshVertexInput ? VSTransform : VSNone;
            ps = PSGrass;
            fmt = GrassTex;
            break;
        case Poseidon::render::ShaderFamily::Flat:
            // Used by the fullscreen darken quad and similar screen-
            // space overlays.  PSFlat is pure vertex-color passthrough;
            // VSScreen matches the TLVertex layout the quad-builder
            // uses.  Not selected by `BuildRenderPassDescriptor` —
            // producers set `shader = Flat` explicitly.
            vs = VSScreen;
            ps = PSFlat;
            fmt = SingleTex;
            break;
        case Poseidon::render::ShaderFamily::Normal:
        default:
            vs = meshVertexInput ? VSTransform : VSNone;
            ps = PSNormal;
            fmt = SingleTex;
            break;
    }
    if (vs != VSNone)
        SelectVertexShader(vs);
    if (ps != PSNone)
        SelectPixelShader(ps);
    SetMultiTexturing(fmt);

    // -- Surface attachment -> polygon offset (I-09 OnSurface decals) --
    // Ground-projected shadows are also OnSurface but need a stronger,
    // angle-independent constant bias (the decal slope term collapses at
    // steep / 3rd-person view angles, dropping the shadow's depth test).
    if (d.shader == Poseidon::render::ShaderFamily::Shadow)
        Poseidon::render::pipeline::SetPolygonOffsetForShadows(true);
    else
        Poseidon::render::pipeline::SetPolygonOffsetForDecals(d.surface == Poseidon::render::SurfaceMode::OnSurface);

    // -- Cull mode + winding (descriptor owns this; no force-bind) -----
    // Per-mode helpers in Poseidon::render::cull set both enable + face atomically.
    switch (d.cull)
    {
        case Poseidon::render::CullMode::Back:
            Poseidon::render::cull::Back();
            break;
        case Poseidon::render::CullMode::Front:
            Poseidon::render::cull::Front();
            break;
        case Poseidon::render::CullMode::None:
            Poseidon::render::cull::None();
            break;
    }
    if (d.frontFace == Poseidon::render::FrontFaceMode::CW)
        Poseidon::render::cull::FrontFaceCW();
    else
        Poseidon::render::cull::FrontFaceCCW();

    _lastApplied.d = d;
    _lastApplied.in3d = ctxIn3d;
    _lastApplied.a2c = ctxA2c;
    _lastApplied.vertexInput = vertexInput;
    _lastApplied.valid = true;
}

void EngineGL33::BeginDebugGroup(const char* name)
{
    if (glPushDebugGroup && name)
    {
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, -1, name);
    }
}

void EngineGL33::EndDebugGroup()
{
    if (glPopDebugGroup)
    {
        glPopDebugGroup();
    }
}

// The pass groups only serve a capture tool, and with the synchronous debug
// callback every push and pop is a callback round trip, several per frame. So
// they are emitted only with RenderDoc attached or POSEIDON_GL_DEBUG_GROUPS set
// (Nsight, apitrace); Init3DState decides (perf W1-6, S3-29a). No GL state a
// draw reads depends on them.
static bool s_passDebugGroups = false;

void EngineGL33::SwitchPassDebugGroup(const char* name)
{
    if (!s_passDebugGroups)
        return;
    if (_passDebugGroupOpen)
    {
        EndDebugGroup();
    }
    BeginDebugGroup(name);
    _passDebugGroupOpen = true;
}

void EngineGL33::ClosePassDebugGroup()
{
    if (_passDebugGroupOpen)
    {
        EndDebugGroup();
        _passDebugGroupOpen = false;
    }
}

bool EngineGL33::GetGLViewport(int outRect[4]) const
{
    if (!_glContext)
        return false;
    GLint vp[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, vp);
    outRect[0] = vp[0];
    outRect[1] = vp[1];
    outRect[2] = vp[2];
    outRect[3] = vp[3];
    return true;
}

void EngineGL33::DoStencilExclusion(bool enable, bool)
{
    if (!_hasStencilBuffer)
        return;
    _stencilExclusionEnabled = enable;
    // Stencil state is managed by ApplyDepthMode(), matching D3D11's baked
    // depth-stencil state objects. Shadow mode sets EQUAL/INCR; Normal mode
    // sets ALWAYS/REPLACE to reset stencil for subsequent shadow passes.
}

void EngineGL33::ChangeClipPlanes() {}

void EngineGL33::PrepareDetailTex(bool water, bool grass)
{
    LOG_DEBUG(Graphics, "GL33: PrepareDetailTex water={} grass={} multiTex={}", water, grass, IsMultitexturing());
    if (!IsMultitexturing())
    {
        PrepareSingleTexDiffuseA();
        return;
    }

    if (IsIn3DPass())
        EnableDetailTexGen(water ? TGWater : (grass ? TGGrass : TGDetail), true);
    else
        EnableDetailTexGen(TGFixed, true);

    if (water)
    {
        SelectPixelShader(PSWater);
        SetMultiTexturing(DetailTex);
    }
    else if (grass)
    {
        SelectPixelShader(PSGrass);
        SetMultiTexturing(GrassTex);
    }
    else
    {
        SelectPixelShader(PSDetail);
        SetMultiTexturing(DetailTex);
    }
}

void EngineGL33::PrepareSingleTexModulateA()
{
    EnableDetailTexGen(IsIn3DPass() ? TGNone : TGFixed, true);
    SelectPixelShader(PSNormal);
    SetMultiTexturing(SingleTex);
}

void EngineGL33::PrepareSingleTexDiffuseA()
{
    EnableDetailTexGen(IsIn3DPass() ? TGNone : TGFixed, true);
    SelectPixelShader(PSNormal);
    SetMultiTexturing(SingleTex);
}

void EngineGL33::DoEnableDetailTexGen(TexGenMode mode, bool)
{
    _texGenMode = mode;
    UploadVSTexGenConstants(mode);
}

void EngineGL33::Init3DState()
{
    if (!_glContext)
        return;

    _bias = 0;
    _clipANearEnabled = false;
    _clipAFarEnabled = false;
    _texLoc = TexLocalVidMem;
    // Capability bits (_can*, _dxtFormats, _hasStencilBuffer, _canDetailTex,
    // _canZBias) are static constexpr in EngineGL33.hpp — nothing to set here.

    // Guard band: OpenGL has no hardware guard band (unlike D3D9/D3D11).
    // Use a modest guard band — vertices outside NDC [-1,1] are clipped by OpenGL's
    // fixed-function pipeline, but small overflows are safe with depth clamping.
    float maxBand = 1024 * 4;
    _minGuardX = static_cast<int>(-maxBand);
    _maxGuardX = static_cast<int>(_w + maxBand);
    _minGuardY = static_cast<int>(-maxBand);
    _maxGuardY = static_cast<int>(_h + maxBand);

    _nightEye = 0;
    _pixelSize = 32;
    _depthBpp = 32;

    int viewportW, viewportH;
    RenderTargetSize(viewportW, viewportH);

    // Set viewport
    glViewport(0, 0, viewportW, viewportH);

    // Use D3D-compatible clip space: Z ∈ [0, 1] instead of OpenGL's default [-1, 1].
    // This matches the projection matrix convention used by D3D11 and avoids
    // halving the depth buffer precision.
    if (GLAD_GL_ARB_clip_control)
    {
        glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
        LOG_DEBUG(Graphics, "GL33: glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE) enabled");
    }
    else
    {
        LOG_WARN(Graphics, "GL33: GL_ARB_clip_control not available — depth precision will be reduced");
    }

    // Apply default state
    InvalidatePipelineCache();
    ApplyDepthMode(DepthMode::Normal);
    ApplyBlendMode(BlendMode::AlphaBlend);

    // Default rasterizer: backface cull
    // D3D convention: CW = front face. With glClipControl(GL_LOWER_LEFT),
    // no viewport Y-flip occurs, so mesh winding is preserved from NDC to window.
    Poseidon::render::cull::Back();
    Poseidon::render::cull::FrontFaceCW();

    _pointSampling = false;
    _lastClampU = false;
    _lastClampV = false;

    CreateSamplerStates();

    DoStencilExclusion(false, false);

    // Wire shader source override BEFORE compiling — first compile picks
    // up `<dir>/<name>.glsl` files if CWR_SHADER_OVERRIDE_DIR env var is
    // set.  Iteration: edit GLSL on disk, relaunch.  No-op otherwise.
    if (const char* envDir = std::getenv("CWR_SHADER_OVERRIDE_DIR"))
        SetShaderOverrideDir(envDir);

    InitVertexShaders();
    InitPixelShaders();

    // RenderDoc API attaches if `renderdoc.dll` is already in the
    // process (i.e. game was launched from RenderDoc's UI or with
    // its DLL preloaded).  No-op otherwise — capture entry points
    // become silent no-ops and the trigger CLI flag becomes inert.
    RdcCapture::Init();
    s_passDebugGroups = RdcCapture::Available() || std::getenv("POSEIDON_GL_DEBUG_GROUPS") != nullptr;

    DoEnableDetailTexGen(IsIn3DPass() ? TGNone : TGFixed, false);

    _prepSpec = 0;
    _lastQueueSource = nullptr;

    _sunEnabled = true;
    _activePassId = PassId::Opaque;
    BeginScreenPass();

    _materialSet.ambient = HBlack;
    _materialSet.diffuse = HBlack;
    _materialSet.forcedDiffuse = HBlack;
    _materialSet.emmisive = HBlack;
    _materialSet.specFlags = 0;
    _materialSetSpec = 0;

    // Create the offscreen frame target (carries MSAA + SSAA scale) and make
    // it the draw target.  The window framebuffer only ever receives the
    // resolved image.
    ApplyPendingRenderScale();
    BindFrameRenderTarget();
}

void EngineGL33::Init3D() {}

// Set the GL viewport to the AspectSettings world rect for the 3D scene
// pass.  Default (full) rect is a no-op (leaves the full-window viewport
// from Reset()).  A centered sub-rect crops the world (the FOV already
// matches the rect aspect, so no stretch); the leaked fog in the
// periphery is painted black by EndWorldViewport on the 3D->2D switch.
void EngineGL33::ApplyWorldViewport()
{
    const Poseidon::AspectSettings& a = _aspectSettings;
    const bool full = a.worldLeft <= 0.0f && a.worldTop <= 0.0f && a.worldRight >= 1.0f && a.worldBottom >= 1.0f;
    if (full)
    {
        _worldViewportActive = false;
        return;
    }
    int vpW, vpH;
    RenderTargetSize(vpW, vpH);
    const int x0 = static_cast<int>(a.worldLeft * vpW + 0.5f);
    const int y0 = static_cast<int>(a.worldTop * vpH + 0.5f);
    const int x1 = static_cast<int>(a.worldRight * vpW + 0.5f);
    const int y1 = static_cast<int>(a.worldBottom * vpH + 0.5f);
    const int w = x1 - x0;
    const int h = y1 - y0;
    if (w <= 0 || h <= 0)
    {
        _worldViewportActive = false;
        return;
    }
    // GL viewport origin is bottom-left; worldTop/Bottom are from the top.
    glViewport(x0, vpH - y1, w, h);
    _worldViewportActive = true;
}

// On the first 2D draw after a cropped 3D pass (and at frame end), restore
// the full-window viewport and paint the periphery black with scissored
// clears (covers the full-screen fog clear that leaked outside the rect).
void EngineGL33::EndWorldViewport()
{
    if (!_worldViewportActive)
        return;
    _worldViewportActive = false;

    int vpW, vpH;
    RenderTargetSize(vpW, vpH);
    glViewport(0, 0, vpW, vpH);

    const Poseidon::AspectSettings& a = _aspectSettings;
    const int x0 = static_cast<int>(a.worldLeft * vpW + 0.5f);
    const int x1 = static_cast<int>(a.worldRight * vpW + 0.5f);
    const int yTopGl = vpH - static_cast<int>(a.worldTop * vpH + 0.5f);    // GL y of rect top edge
    const int yBotGl = vpH - static_cast<int>(a.worldBottom * vpH + 0.5f); // GL y of rect bottom edge

    // Black-fill the cropped periphery.  Raw glClearColor/glClear are
    // forbidden in the backend (owned by render::pipeline / render::clear);
    // scissor is not state-cache managed so it stays a direct call.  The
    // black clear-colour persists harmlessly until the next frame's
    // SetClearColor(fog) at frame start.
    Poseidon::render::pipeline::SetClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glEnable(GL_SCISSOR_TEST);
    if (x0 > 0)
    {
        glScissor(0, 0, x0, vpH);
        Poseidon::render::clear::WithMask(GL_COLOR_BUFFER_BIT);
    }
    if (x1 < vpW)
    {
        glScissor(x1, 0, vpW - x1, vpH);
        Poseidon::render::clear::WithMask(GL_COLOR_BUFFER_BIT);
    }
    if (yBotGl > 0)
    {
        glScissor(0, 0, vpW, yBotGl);
        Poseidon::render::clear::WithMask(GL_COLOR_BUFFER_BIT);
    }
    if (yTopGl < vpH)
    {
        glScissor(0, yTopGl, vpW, vpH - yTopGl);
        Poseidon::render::clear::WithMask(GL_COLOR_BUFFER_BIT);
    }
    glDisable(GL_SCISSOR_TEST);
}

void EngineGL33::SetTexture(const TextureGL33* tex, const Poseidon::render::LegacySpec& spec)
{
    // P3D model faces may legitimately have no texture (the original D3D9
    // fixed-function pipeline rendered them via SELECTARG2(DIFFUSE) — vertex
    // color only).  GLSL has no fixed-function fallback: any sampler the
    // shader reads from must point at a texture with a defined base level,
    // or the driver returns undefined data (NVIDIA: garbage from previously
    // bound texture's residue, plus a LOW id=131204 warning).  Bind a 1x1
    // opaque-white sentinel instead — `tex.rgb * vertColor.rgb` with
    // tex=white yields vertColor, exactly matching the FF semantics.
    unsigned int handle = tex ? tex->GetHandle() : _fallbackWhiteTex;
    // Snapshot the GL handle into the next TL draw's record so
    // the frame layer's `EmitDraw` can rebind without crossing the GL33 layering.
    _currentDrawItem.backendTextureHandle = handle;

    GL33Bind::Tex2D(0, handle);

    const Poseidon::render::Backend backend = spec.backend;
    constexpr Poseidon::render::Backend mtMask = Poseidon::render::Backend::DetailTexture |
                                                 Poseidon::render::Backend::SpecularTexture |
                                                 Poseidon::render::Backend::GrassTexture;
    VFormatSet format = SingleTex;
    if (tex)
    {
        if ((backend & mtMask) != Poseidon::render::Backend::None)
        {
            if (Poseidon::render::Has(backend, Poseidon::render::Backend::GrassTexture))
                format = GrassTex;
            else if (Poseidon::render::Has(backend, Poseidon::render::Backend::DetailTexture))
                format = DetailTex;
            else
                format = SpecularTex;
        }
    }
    SetMultiTexturing(format);
}

bool EngineGL33::IsLandLayer(const Poseidon::render::LegacySpec& spec)
{
    // The multitexture stage of a PSDetail draw tells the land from the sea:
    // the land's faces carry DetailTexture (the detail texture on slot 1), the
    // sea's SpecularTexture (Landscape WaterFlags).
    return Poseidon::render::Has(spec.backend, Poseidon::render::Backend::DetailTexture);
}

void EngineGL33::SelectTerrainDetailLayer(const Poseidon::render::LegacySpec& spec)
{
    // The terrain detail runs on the land only.
    SetLitTerrainDraw(IsLandLayer(spec));
}

void EngineGL33::SetMultiTexturing(VFormatSet format)
{
    if (_formatSet == format)
        return;
    _formatSet = format;

    // Same FF-equivalence rationale as SetTexture: a SingleTex shader still
    // has sampler1 declared; even if it doesn't sample (or its result is
    // multiplied out), the driver validates the binding.  Bind the white
    // sentinel for SingleTex / for any null detail-spec-grass texture.
    unsigned int boundHandle = _fallbackWhiteTex;
    switch (format)
    {
        case SingleTex:
            boundHandle = _fallbackWhiteTex;
            break;
        case DetailTex:
        {
            TextureGL33* detail = _textBank ? _textBank->GetDetailTexture() : nullptr;
            if (_textBank && detail)
                _textBank->UseMipmap(detail, 0, 0);
            unsigned int dh = detail ? detail->GetHandle() : 0;
            LOG_DEBUG(Graphics, "GL33: SetMultiTex DetailTex handle={} detail={}", dh, (void*)detail);
            boundHandle = dh ? dh : _fallbackWhiteTex;
            break;
        }
        case GrassTex:
        {
            TextureGL33* grass = _textBank ? _textBank->GetGrassTexture() : nullptr;
            if (_textBank && grass)
                _textBank->UseMipmap(grass, 0, 0);
            unsigned int gh = grass ? grass->GetHandle() : 0;
            boundHandle = gh ? gh : _fallbackWhiteTex;
            break;
        }
        case SpecularTex:
        {
            TextureGL33* spec = _textBank ? _textBank->GetSpecularTexture() : nullptr;
            if (_textBank && spec)
                _textBank->UseMipmap(spec, 0, 0);
            unsigned int sh = spec ? spec->GetHandle() : 0;
            boundHandle = sh ? sh : _fallbackWhiteTex;
            break;
        }
    }
    GL33Bind::Tex2D(1, boundHandle);
    GL33Bind::ActiveUnit(0);
    // Snapshot for the frame capture: latch the resolved handle so the next TL
    // capture knows what's bound on TEXTURE1, even across the
    // early-out path above.
    _lastTexture1Handle = boundHandle;
}
