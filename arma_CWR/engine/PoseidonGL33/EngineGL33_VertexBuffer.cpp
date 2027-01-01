#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/GL33BindCache.hpp>
#include <PoseidonGL33/TextureGL33.hpp>
#include <Poseidon/Graphics/Rendering/Shape/Shape.hpp>
#include <Poseidon/Graphics/Rendering/Primitives/Poly.hpp>
#include <Poseidon/Graphics/Core/GLBufferMap.hpp>
#include <Poseidon/Graphics/Core/GLClear.hpp>
#include <Poseidon/Graphics/Core/GLDepthStencilState.hpp>
#include <Poseidon/Graphics/Core/GLIndexBuffer.hpp>
#include <Poseidon/Graphics/Core/GLPipelineState.hpp>
#include <PoseidonGL33/GLVertexAttribLayouts.hpp>
#include <Poseidon/Graphics/Rendering/Frame/Frame.hpp>
#include <Poseidon/Graphics/Rendering/Frame/WorldFrameObserver.hpp>
#include <Poseidon/Graphics/Shared/ScreenshotWriter.hpp>
#include <Poseidon/Dev/Debug/DebugOverlay.hpp>
#include <Poseidon/World/Scene/LandFitCache.hpp>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

using namespace Poseidon::Dev;

#include <glad/gl.h>


// Index range per mesh section.
struct VBSectionInfo
{
    int beg, end;
    int begVertex, endVertex;
};

// Self-contained VBO/IBO/VAO per shape.
class VertexBufferGL33 : public VertexBuffer
{
    friend class EngineGL33;

  private:
    GLuint _vao = 0;
    GLuint _vbo = 0;
    GLuint _ibo = 0;
    bool _dynamic = false;
    int _vertexCount = 0;
    int _indexCount = 0;
    AutoArray<VBSectionInfo> _sections;
    // W1-9: a dynamic buffer keeps a CPU copy of what it last uploaded and
    // uploads again only when the shape's vertices differ from it. The first
    // Update always uploads (`_uploaded`): skipping it drew empty buffers in
    // the measure2 stand-in (p1-dynonly-invalid).
    bool _uploaded = false;
    std::vector<SVertex> _shadow;
    // [glow-gpu] a kaiju's glow stream (EngineGL33::SetGlowStream): made on the first one, on this
    // buffer's own VAO (attributes 3 to 5), filled before each glowing draw.
    GLuint _glowVbo = 0;

  public:
    VertexBufferGL33() = default;
    ~VertexBufferGL33() override;

    bool Init(const Shape& src, VBType type);
    void Update(const Shape& src, bool dynamic) override;

  private:
    void CopyVertices(const Shape& src);
    bool UploadIfChanged(const Shape& src);
    int UploadCount(const Shape& src) const { return std::min(src.NVertex(), _vertexCount); }
    static void FillVertices(const Shape& src, SVertex* dst, int count);
    void SetupVertexAttribs();
};

VertexBufferGL33::~VertexBufferGL33()
{
    if (_vao)
        GL33Bind::OnVaoDeleted(_vao);
        glDeleteVertexArrays(1, &_vao);
    if (_vbo)
        glDeleteBuffers(1, &_vbo);
    if (_ibo)
        glDeleteBuffers(1, &_ibo);
    if (_glowVbo)
        glDeleteBuffers(1, &_glowVbo);
}

void VertexBufferGL33::SetupVertexAttribs()
{
    // Caller must have _vao bound and _vbo bound to GL_ARRAY_BUFFER.
    // Layout shared with the engine's `_vaoMesh` setup — see
    // `GLVertexAttribLayouts.hpp` for the single source of truth.
    Poseidon::render::vao::SetupSVertexLayout();
}

// The vertex stream of a shape as the buffer holds it.
void VertexBufferGL33::FillVertices(const Shape& src, SVertex* sData, int count)
{
    const UVPair* uv = &src.UV(0);
    const Vector3* pos = &src.Pos(0);
    const Vector3* norm = &src.Norm(0);
    for (int i = count; --i >= 0;)
    {
        sData->pos = Vector3P(pos->X(), pos->Y(), pos->Z());
        // Normals are negated (matches D3D11 convention)
        sData->norm = Vector3P(-norm->X(), -norm->Y(), -norm->Z());
        pos++;
        norm++;
        sData->t0 = *uv;
        uv++;
        sData++;
    }
}

// W1-9: a dynamic buffer (a shape that may animate) used to upload on every
// draw, whether or not its vertices had changed: 3,100 uploads a frame at the
// valley, each serialising the GPU behind it (measurements-2 1b). Its vertices
// are compared with the copy last uploaded instead, and uploaded only when
// they differ. Byte-equal vertices draw the same pixels, so this needs no
// dirty mark to be right: shapes that move their vertices without one
// (ForestPlain::Animate, flag cloth, AnimationUV) still upload when they change.
bool VertexBufferGL33::UploadIfChanged(const Shape& src)
{
    const int count = UploadCount(src);
    if (count <= 0)
        return false;
    static std::vector<SVertex> s_scratch;
    s_scratch.resize(static_cast<size_t>(count));
    FillVertices(src, s_scratch.data(), count);
    const size_t bytes = static_cast<size_t>(count) * sizeof(SVertex);
    if (_uploaded && _shadow.size() == static_cast<size_t>(count) &&
        std::memcmp(_shadow.data(), s_scratch.data(), bytes) == 0)
    {
        Poseidon::LandFit::Stats().dynSkipped++;
        return false;
    }
    glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    void* mapped = Poseidon::render::buf::MapDynamicWriteInvalidate(GL_ARRAY_BUFFER, 0, _vertexCount * sizeof(SVertex));
    if (!mapped)
    {
        LOG_ERROR(Graphics, "GL33: VBO map failed");
        return false;
    }
    std::memcpy(mapped, s_scratch.data(), bytes);
    glUnmapBuffer(GL_ARRAY_BUFFER);
    _shadow.swap(s_scratch);
    _uploaded = true;
    Poseidon::LandFit::FrameStats& stats = Poseidon::LandFit::Stats();
    stats.dynUploads++;
    stats.dynUploadKB += static_cast<int>(bytes / 1024);
    return true;
}

void VertexBufferGL33::CopyVertices(const Shape& src)
{
    if (_vertexCount <= 0)
        return;

    glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    // The map-flag combination is selected by the named helper.  There
    // is no API exposed by `Poseidon::render::buf` that maps a static buffer with
    // INVALIDATE (B-028) or a dynamic buffer without it — picking the
    // wrong helper is the only way to land in the bug class, and the
    // helper name makes the mistake glaring.  See
    // `engine/Poseidon/Graphics/Core/GLBufferMap.hpp`.
    void* mapped = _dynamic ? Poseidon::render::buf::MapDynamicWriteInvalidate(GL_ARRAY_BUFFER, 0, _vertexCount * sizeof(SVertex))
                            : Poseidon::render::buf::MapStaticWriteOnce(GL_ARRAY_BUFFER);
    SVertex* sData = static_cast<SVertex*>(mapped);
    if (!sData)
    {
        LOG_ERROR(Graphics, "GL33: VBO map failed");
        return;
    }

    // Never past the mapped range, should a level's vertex count change.
    FillVertices(src, sData, UploadCount(src));

    glUnmapBuffer(GL_ARRAY_BUFFER);
}

bool VertexBufferGL33::Init(const Shape& src, VBType type)
{
    if (src.NVertex() <= 0)
    {
        LOG_DEBUG(Graphics, "GL33: Empty vertices.");
        return false;
    }

    _dynamic = (type == VBDynamic || type == VBSmallDiscardable);
    _vertexCount = src.NVertex();

    // Core profile requires a non-zero VAO bound before any
    // GL_ELEMENT_ARRAY_BUFFER bind (the IBO binding is part of VAO state).
    // Create + bind the VAO first, then bind buffers inside it.
    glGenVertexArrays(1, &_vao);
    GL33Bind::Vao(_vao);

    // Create and fill VBO
    GLenum vbUsage = _dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW;
    glGenBuffers(1, &_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    glBufferData(GL_ARRAY_BUFFER, _vertexCount * sizeof(SVertex), nullptr, vbUsage);
    CopyVertices(src);

    // Count total indices (fan triangulation: N-gon → N-2 triangles)
    int indices = 0;
    for (Offset o = src.BeginFaces(); o < src.EndFaces(); src.NextFace(o))
    {
        const Poly& poly = src.Face(o);
        PoseidonAssert(poly.N() >= 3);
        indices += (poly.N() - 2) * 3;
    }
    _indexCount = indices;

    if (indices > 0)
    {
        // IBO bind goes into the VAO state we just bound above.
        glGenBuffers(1, &_ibo);
        Poseidon::render::ibo::BindOnActiveVao(_ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices * sizeof(VertexIndex), nullptr, GL_STATIC_DRAW);
        // IBO is GL_STATIC_DRAW — `MapStaticWriteOnce` is the only
        // legal map helper for it.  Using `MapDynamicWriteInvalidate`
        // here would re-introduce B-028; the helper API doesn't expose
        // that combination.
        VertexIndex* iData = static_cast<VertexIndex*>(Poseidon::render::buf::MapStaticWriteOnce(GL_ELEMENT_ARRAY_BUFFER));
        if (!iData)
        {
            LOG_ERROR(Graphics, "GL33: IBO map failed");
            return false;
        }

        for (Offset o = src.BeginFaces(); o < src.EndFaces(); src.NextFace(o))
        {
            const Poly& poly = src.Face(o);
            for (int i = 2; i < poly.N(); i++)
            {
                *iData++ = poly.GetVertex(0);
                *iData++ = poly.GetVertex(i - 1);
                *iData++ = poly.GetVertex(i);
            }
        }
        glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);

        // Build per-section index ranges
        _sections.Realloc(src.NSections());
        _sections.Resize(src.NSections());
        int start = 0;
        for (int i = 0; i < src.NSections(); i++)
        {
            const ShapeSection& sec = src.GetSection(i);
            int size = 0;
            int minV = INT_MAX;
            int maxV = 0;
            for (Offset o = sec.beg; o < sec.end; src.NextFace(o))
            {
                const Poly& face = src.Face(o);
                PoseidonAssert(face.N() >= 3);
                size += (face.N() - 2) * 3;
                for (int vv = 0; vv < face.N(); vv++)
                {
                    int vi = face.GetVertex(vv);
                    saturateMin(minV, vi);
                    saturateMax(maxV, vi);
                }
            }
            _sections[i].beg = start;
            _sections[i].end = start + size;
            _sections[i].begVertex = minV;
            _sections[i].endVertex = maxV + 1;
            start += size;
        }
    }

    SetupVertexAttribs();
    GL33Bind::Vao(0);
    return true;
}

void VertexBufferGL33::Update(const Shape& src, bool dynamic)
{
    if (_dynamic)
    {
        // Compared, not trusted: a dirty mark or an animating material
        // (`dynamic`) uploads only if the vertices really changed.
        UploadIfChanged(src);
        bufferDirty = false;
        return;
    }
    if (dynamic || bufferDirty)
    {
        CopyVertices(src);
        bufferDirty = false;
        Poseidon::LandFit::Stats().staticUploads++;
    }
}

VertexBuffer* EngineGL33::CreateVertexBuffer(const Shape& src, VBType type)
{
    auto* buf = new VertexBufferGL33;
    if (buf->Init(src, type))
        return buf;
    delete buf;
    return nullptr;
}

// [glow-gpu] A kaiju's glow for the following draws of `sMesh` (Game/Kaiju/KaijuGlow.cpp): the stream
// goes into a second buffer on the shape's VAO, and the object vertex shaders read it while
// VSConst::SlotGlow is on (until ClearGlowStream). Draws are emitted inline (DrawSectionTL), so a
// stream filled here is the one this shape's sections read; the next unit drawing the same shape
// fills it again. The buffer is orphaned first: a draw still in flight keeps the old contents.
bool EngineGL33::SetGlowStream(const Shape& sMesh, const Poseidon::GlowStreamVertex* data, int count)
{
    if (!_glContext || !data || count <= 0)
        return false;
    auto* buf = static_cast<VertexBufferGL33*>(sMesh.GetVertexBuffer());
    if (!buf || !buf->_vao || buf->_vertexCount <= 0)
        return false;
    const GLsizeiptr bytes = static_cast<GLsizeiptr>(buf->_vertexCount) * sizeof(Poseidon::GlowStreamVertex);
    if (!buf->_glowVbo)
    {
        GLint previous = 0;
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previous);
        glGenBuffers(1, &buf->_glowVbo);
        GL33Bind::Vao(buf->_vao);
        glBindBuffer(GL_ARRAY_BUFFER, buf->_glowVbo);
        glBufferData(GL_ARRAY_BUFFER, bytes, nullptr, GL_STREAM_DRAW);
        Poseidon::render::vao::SetupGlowStreamLayout();
        GL33Bind::Vao(static_cast<unsigned int>(previous));
    }
    const int n = std::min(count, buf->_vertexCount);
    glBindBuffer(GL_ARRAY_BUFFER, buf->_glowVbo);
    glBufferData(GL_ARRAY_BUFFER, bytes, nullptr, GL_STREAM_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(n) * sizeof(Poseidon::GlowStreamVertex), data);
    UploadVSGlow(true);
    HazeBegin(); // [garagon haze] a hazing glow writes the haze target while its stream is bound
    return true;
}

void EngineGL33::ClearGlowStream()
{
    if (_glContext)
    {
        UploadVSGlow(false);
        HazeEnd(); // [garagon haze]
    }
}

int EngineGL33::CompareBuffers(const Shape&, const Shape&)
{
    return 0;
}

void EngineGL33::DrawSectionTL(const Shape& sMesh, int beg, int end)
{
    auto* buf = static_cast<VertexBufferGL33*>(sMesh.GetVertexBuffer());
    if (!buf || buf->_sections.Size() == 0)
        return;

    PoseidonAssert(end > beg);
    PoseidonAssert(end <= buf->_sections.Size());

    const VBSectionInfo& siBeg = buf->_sections[beg];
    const VBSectionInfo& siEnd = buf->_sections[end - 1];

    int indexCount = siEnd.end - siBeg.beg;
    if (indexCount <= 0)
        return;

    // `EmitDraw` owns the GL emission for the TL path — VAO bind,
    // world-matrix upload, TEXTURE0+TEXTURE1 binds, `glDrawElements`.
    // Called inline here (never deferred) so emission lands between
    // `PrepareMeshTL`'s state setup and the next queue flush / shadow
    // pass.  Deferring to end of frame would push TL draws past the
    // shadow darken quad, leaving objects undarkened and the horizon
    // trees depth-occluded behind the sky's far-plane write (I-33).

    _dbgMeshDrawCalls++;
    _dbgMeshTotalIndices += indexCount;
    LOG_DEBUG(Graphics, "GL33: DrawSectionTL #{} indices={} worldXYZ=({},{},{})", _dbgMeshDrawCalls, indexCount,
              _currentDrawItem.worldMatrix._41, _currentDrawItem.worldMatrix._42, _currentDrawItem.worldMatrix._43);

    // Record DrawItem for the frame validator (it walks these at
    // end-of-frame; the actual GL draw happens inline below), only on
    // frames it observes (S3-28).
    if (Poseidon::render::frame::ObserverRecordsThisFrame())
    {
        DrawItem item = _currentDrawItem;
        item.isTLDraw = true;
        item.sectionBegin = beg;
        item.sectionEnd = end;
        item.firstIndex = siBeg.beg;
        item.indexCount = indexCount;
        item.vertexBuffer = buf;
        item.backendMeshHandle = buf->_vao;
        item.backendTexture1Handle = _lastTexture1Handle;
        item.passId = SpecToPassId(item.specFlags);
        _drawItems.push_back(item);
    }

    // Build the typed `Poseidon::render::frame::Draw` value from
    // current state and dispatch through `EmitDraw`.  State
    // (descriptor / shader / sampler) was applied by the
    // `PrepareTL` -> `ApplyPassState` chain before this call, so
    // `EmitDraw` just needs to bind the mesh-specific VAO + textures,
    // upload the per-draw world matrix, and issue the indexed draw.
    Poseidon::render::frame::Draw d;
    d.world = _currentDrawItem.worldMatrix;
    d.mesh.vao = buf->_vao;
    d.indexBegin = siBeg.beg;
    d.indexCount = indexCount;
    d.textures[0].id = _currentDrawItem.backendTextureHandle;
    d.textures[1].id = _lastTexture1Handle;
    EmitDraw(d);
}

// The emission seam — issues the indexed draw call from a typed
// `Poseidon::render::frame::Draw` value: bind the mesh VAO, rebind
// TEXTURE0/TEXTURE1, upload the per-draw world matrix, flush PS
// constants, issue glDrawElements with the index byte offset computed
// from `d.indexBegin`.  Pass-level state (descriptor, shader, sampler)
// was bound by `ApplyPassState` before the `DrawSectionTL` call.
//
// Bails on a zero VAO or zero indexCount so a misformed Draw can't
// crash the GL driver — the I-22 runtime check fires the warning,
// this path just stays defensive.
void EngineGL33::EmitDraw(const Poseidon::render::frame::Draw& d)
{
    if (!_glContext)
        return;
    if (d.mesh.vao == 0 || d.indexCount <= 0)
        return;

    GL33Bind::Vao(d.mesh.vao);

    // TEXTURE0 + TEXTURE1 binds.  Both handles were captured from the
    // `SetTexture` / `SetMultiTexturing` callsites, so this rebinds
    // the same multi-tex configuration regardless of what's currently
    // bound.  Handle 0 is skipped (sentinel).  The TEXTURE1 bind ends
    // with the active unit back on TEXTURE0 — every subsequent call
    // assumes that.
    if (d.textures[1].id != 0)
        GL33Bind::Tex2D(1, d.textures[1].id);
    if (d.textures[0].id != 0)
        GL33Bind::Tex2D(0, d.textures[0].id);
    else
        GL33Bind::ActiveUnit(0);

    // Per-draw world-matrix upload from the typed `Draw.world` —
    // never inherited from whatever was last in `_currentDrawItem`.
    // `UploadVSWorldMatrix` flushes VS constants internally;
    // FlushPSConstants is explicit because PS-side state (material,
    // sampler, texture-color routing) is bound by the descriptor /
    // `ApplyPipeline` path.
    UploadVSWorldMatrix(reinterpret_cast<const float*>(&d.world));
    FlushPSConstants();

    const std::intptr_t offsetBytes = Poseidon::render::frame::ComputeIndexByteOffset(d.indexBegin, sizeof(VertexIndex));
    XpEarlyZBeforeDraw();
    if (_instCount > 1)
    {
        // Instanced run: the WorldInstances UBO already holds the matrices;
        // the per-draw upload above wrote slot 0 (= matrices[0]) again,
        // which is harmless. gl_InstanceID selects the rest.
        glDrawElementsInstanced(GL_TRIANGLES, d.indexCount, GL_UNSIGNED_SHORT, reinterpret_cast<void*>(offsetBytes),
                                _instCount);
    }
    else
    {
        glDrawElements(GL_TRIANGLES, d.indexCount, GL_UNSIGNED_SHORT, reinterpret_cast<void*>(offsetBytes));
    }
    ++Poseidon::gPerfDrawCalls;
    // Smoke in front of the fire spread's flames dims them too (a no-op
    // unless this frame drew flames into their linear target).
    if (FlameCoverWanted() && BeginFireFlameCover())
    {
        if (_instCount > 1)
            glDrawElementsInstanced(GL_TRIANGLES, d.indexCount, GL_UNSIGNED_SHORT, reinterpret_cast<void*>(offsetBytes),
                                    _instCount);
        else
            glDrawElements(GL_TRIANGLES, d.indexCount, GL_UNSIGNED_SHORT, reinterpret_cast<void*>(offsetBytes));
        EndFireFlameCover();
    }
}

void EngineGL33::Clear(bool clearZ, bool clear, PackedColor color)
{
    if (!_glContext)
        return;
    GLbitfield mask = 0;
    if (clear)
    {
        float r = ((color >> 16) & 0xFF) / 255.0f;
        float g = ((color >> 8) & 0xFF) / 255.0f;
        float b = (color & 0xFF) / 255.0f;
        float a = ((color >> 24) & 0xFF) / 255.0f;
        Poseidon::render::pipeline::SetClearColor(r, g, b, a);
        mask |= GL_COLOR_BUFFER_BIT;
    }
    if (clearZ)
    {
        // A depth clear inside the world's passes is a vehicle interior
        // (Transport::Draw). While the fog draws this frame, the world's depth
        // and colour are saved first: the fog is applied to the world seen
        // out of the cockpit as anywhere else, so no view shows less air than
        // AI sight is cut by (EngineGL33_PostFog.cpp).
        if (_worldPassOpen || NightVisionFogOpen())
        {
            // The interior is near: it takes no translucent fog volume
            // (the world before it was fogged before its translucents).
            SetTransFogDraws(false);
            SaveWorldBeforeInterior();
        }
        if (_worldPassOpen)
        {
            _worldDepthCleared = true; // the post pass's other stages have no world depth this frame
            // A vehicle interior follows: no sky above it to take light from
            // or reflect (the surfaces switch).
            SurfaceEnterInterior();
        }
        mask |= GL_DEPTH_BUFFER_BIT;
        if (_hasStencilBuffer)
        {
            mask |= GL_STENCIL_BUFFER_BIT;
            // A stencil clear honours the write mask, which a draw that keeps
            // the reflections' surface tags narrows: clear every bit, and let
            // the next draw set its own stencil state again.
            Poseidon::render::depthstencil::StencilFullWriteMask();
            _ssrStencilValid = false;
        }
    }
    Poseidon::render::clear::WithMask(mask);
}

void EngineGL33::ReportGRAM(const char*) {}

AbstractTextBank* EngineGL33::TextBank()
{
    return _textBank;
}

void EngineGL33::SetRenderScale(float scale)
{
    // Below 1: the world draws at that share of the window and the TAA resolve
    // upsamples it (EX9-WEAK); 1 to 2: supersampling, as before.
    if (!(scale >= 0.5f))
        scale = 0.5f;
    if (scale > 2.0f)
        scale = 2.0f;
    _pendingRenderScale = scale;
}

void EngineGL33::SetMsaaSamples(int samples)
{
    // Round to the supported steps; 0/1 = single-sampled target (no AA).
    if (samples >= 8)
        samples = 8;
    else if (samples >= 4)
        samples = 4;
    else if (samples >= 2)
        samples = 2;
    else
        samples = 0;
    _pendingMsaaSamples = samples;
}

void EngineGL33::RenderTargetSize(int& w, int& h) const
{
    if (_portraitTargetSize) { w = h = _portraitTargetSize; return; }
    if (SSAAActive())
    {
        w = _ssaaW;
        h = _ssaaH;
        return;
    }
    w = _w;
    h = _h;
    if (_sdlWindow)
        SDL_GetWindowSizeInPixels(_sdlWindow, &w, &h);
}

namespace
{
// EX9-WEAK (Q-4): the world's share of the window, 0.5 to 1 (1: the world
// draws at the window's size, or above it when supersampling).
float RenderShare(float value)
{
    if (!(value > 0.0f) || value >= 0.995f)
        return 1.0f;
    return value < 0.5f ? 0.5f : value;
}

// POSEIDON_XP_RENDERSCALE=<0.5..1>, a test override of the Render Scale row's
// share (read once); -1 when unset or empty (the row decides).
float RenderShareOverride()
{
    static const float scale = []
    {
        const char* v = std::getenv("POSEIDON_XP_RENDERSCALE");
        if (!v || !*v)
            return -1.0f;
        return RenderShare(static_cast<float>(std::atof(v)));
    }();
    return scale;
}
} // namespace

void EngineGL33::XpSwapFrameTargets()
{
    // The display set and the world's set trade names (see EngineGL33.hpp).
    std::swap(_ssaaFbo, _xpDispFbo);
    std::swap(_ssaaColorRb, _xpDispColorRb);
    std::swap(_ssaaDepthRb, _xpDispDepthRb);
    std::swap(_ssaaResolveFbo, _xpDispResolveFbo);
    std::swap(_ssaaResolveRb, _xpDispResolveRb);
    std::swap(_ssaaW, _xpDispW);
    std::swap(_ssaaH, _xpDispH);
    _xpOnDisplay = !_xpOnDisplay;
}

void EngineGL33::XpDestroyDisplayTarget()
{
    if (_xpOnDisplay)
        XpSwapFrameTargets();
    if (_xpDispFbo)
        glDeleteFramebuffers(1, &_xpDispFbo);
    if (_xpDispResolveFbo)
        glDeleteFramebuffers(1, &_xpDispResolveFbo);
    if (_xpDispColorRb)
        glDeleteRenderbuffers(1, &_xpDispColorRb);
    if (_xpDispDepthRb)
        glDeleteRenderbuffers(1, &_xpDispDepthRb);
    if (_xpDispResolveRb)
        glDeleteRenderbuffers(1, &_xpDispResolveRb);
    _xpDispFbo = _xpDispResolveFbo = _xpDispColorRb = _xpDispDepthRb = _xpDispResolveRb = 0;
    _xpDispW = _xpDispH = 0;
}

void EngineGL33::DestroySSAATarget()
{
    // The world's set first in the frame target's names, then the display set.
    XpDestroyDisplayTarget();
    if (_ssaaFbo)
        glDeleteFramebuffers(1, &_ssaaFbo);
    if (_ssaaResolveFbo)
        glDeleteFramebuffers(1, &_ssaaResolveFbo);
    if (_ssaaColorRb)
        glDeleteRenderbuffers(1, &_ssaaColorRb);
    if (_ssaaDepthRb)
        glDeleteRenderbuffers(1, &_ssaaDepthRb);
    if (_ssaaResolveRb)
        glDeleteRenderbuffers(1, &_ssaaResolveRb);
    // The surfaces switch's target was attachment 1 of the frame target.
    DestroySurfaceTarget();
    DestroySeaWaveTarget(); // XP sea mirror: attachment 2
    DestroyHazeTarget();    // [garagon haze] the kaiju glow's haze: attachment 3
    _ssaaFbo = _ssaaResolveFbo = _ssaaColorRb = _ssaaDepthRb = _ssaaResolveRb = 0;
    _ssaaW = _ssaaH = 0;
}

void EngineGL33::ApplyPendingRenderScale()
{
    // A frame that ended on the display set hands the names back first.
    if (_xpOnDisplay)
        XpSwapFrameTargets();
    int winW = _w, winH = _h;
    if (_sdlWindow)
        SDL_GetWindowSizeInPixels(_sdlWindow, &winW, &winH);

    // Every frame renders into this offscreen target — the window framebuffer
    // is single-sampled (scaling blits into a multisampled target are
    // illegal), so the frame target carries whatever AA is configured: the
    // MSAA sample count and the SSAA scale are both live knobs (dev panel
    // Render tab / GraphicsConfig).  The engine starts with both off until
    // GraphicsConfig applies the user's values at boot (4x MSAA, scale 1 by
    // default).
    const float cfgScale = _pendingRenderScale < 1.001f ? 1.0f : _pendingRenderScale;
    float want = cfgScale;
    // EX9-WEAK (Q-4): a Render Scale below 100% (or POSEIDON_XP_RENDERSCALE,
    // which wins) draws the world at that share of the configured target; the
    // TAA resolve upsamples to the configured target's size (the window at
    // scale 1; with the override at an SSAA scale above 1 the scaled target,
    // which the window blit then takes down as before: the bench's scale-2
    // rows, a GPU-bound stand-in for a larger display).
    const int dispW = static_cast<int>(winW * cfgScale + 0.5f);
    const int dispH = static_cast<int>(winH * cfgScale + 0.5f);
    const float share = RenderShareOverride() > 0.0f ? RenderShareOverride() : RenderShare(_pendingRenderScale);
    if (share < 1.0f)
        want = cfgScale * share;
    const int sw = static_cast<int>(winW * want + 0.5f);
    const int sh = static_cast<int>(winH * want + 0.5f);
    const bool displaySetReady = want >= cfgScale || (_xpDispFbo && _xpDispW == dispW && _xpDispH == dispH) ||
                                 (_xpDispFailW == dispW && _xpDispFailH == dispH);
    if (SSAAActive() && sw == _ssaaW && sh == _ssaaH && want == _renderScale && _pendingMsaaSamples == _msaaSamples &&
        displaySetReady)
        return;
    DestroySSAATarget();

    GLint maxSamples = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    const GLsizei samples = maxSamples < _pendingMsaaSamples ? maxSamples : _pendingMsaaSamples;

    glGenRenderbuffers(1, &_ssaaColorRb);
    glBindRenderbuffer(GL_RENDERBUFFER, _ssaaColorRb);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, sw, sh);
    glGenRenderbuffers(1, &_ssaaDepthRb);
    glBindRenderbuffer(GL_RENDERBUFFER, _ssaaDepthRb);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH24_STENCIL8, sw, sh);
    glGenFramebuffers(1, &_ssaaFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, _ssaaFbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, _ssaaColorRb);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, _ssaaDepthRb);
    const GLenum scaledStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);

    glGenRenderbuffers(1, &_ssaaResolveRb);
    glBindRenderbuffer(GL_RENDERBUFFER, _ssaaResolveRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, sw, sh);
    glGenFramebuffers(1, &_ssaaResolveFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, _ssaaResolveFbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, _ssaaResolveRb);
    const GLenum resolveStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    if (scaledStatus != GL_FRAMEBUFFER_COMPLETE || resolveStatus != GL_FRAMEBUFFER_COMPLETE)
    {
        LOG_WARN(Graphics,
                 "GL33: frame target {}x{} incomplete (0x{:x}/0x{:x}) — rendering directly to the window (no MSAA/SSAA)",
                 sw, sh, scaledStatus, resolveStatus);
        DestroySSAATarget();
        _renderScale = 1.0f;
        _pendingRenderScale = 1.0f;
        _msaaActive = false;
        return;
    }

    _ssaaW = sw;
    _ssaaH = sh;
    _renderScale = want;
    _msaaSamples = static_cast<int>(samples);
    // Alpha-to-coverage gate: the frame target carries the samples now.
    _msaaActive = samples > 1;
    LOG_INFO(Graphics, "GL33: frame target {}x{} ({}x MSAA, render scale {}), window {}x{}", sw, sh,
             static_cast<int>(samples), want, winW, winH);

    // EX9-WEAK (Q-4): the display set, window-sized, with the same samples as
    // the frame target (the HUD draws on it as it draws on the frame target
    // at scale 1), and its single-sample resolve stage. Cleared once here;
    // the sharpen writes every colour sample each frame it is used.
    _xpUpScale = want < cfgScale ? want / cfgScale : 1.0f;
    if (want < cfgScale)
    {
        glGenRenderbuffers(1, &_xpDispColorRb);
        glBindRenderbuffer(GL_RENDERBUFFER, _xpDispColorRb);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, dispW, dispH);
        glGenRenderbuffers(1, &_xpDispDepthRb);
        glBindRenderbuffer(GL_RENDERBUFFER, _xpDispDepthRb);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH24_STENCIL8, dispW, dispH);
        glGenFramebuffers(1, &_xpDispFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, _xpDispFbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, _xpDispColorRb);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, _xpDispDepthRb);
        const GLenum dispStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glGenRenderbuffers(1, &_xpDispResolveRb);
        glBindRenderbuffer(GL_RENDERBUFFER, _xpDispResolveRb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, dispW, dispH);
        glGenFramebuffers(1, &_xpDispResolveFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, _xpDispResolveFbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, _xpDispResolveRb);
        const GLenum dispResolveStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        if (dispStatus != GL_FRAMEBUFFER_COMPLETE || dispResolveStatus != GL_FRAMEBUFFER_COMPLETE)
        {
            LOG_WARN(Graphics,
                     "GL33: XP render scale display target {}x{} incomplete (0x{:x}/0x{:x}); the TAA "
                     "resolve does not upsample (the window blit stretches the frame)",
                     dispW, dispH, dispStatus, dispResolveStatus);
            XpDestroyDisplayTarget();
            _xpDispFailW = dispW; // not retried every frame at this size
            _xpDispFailH = dispH;
        }
        else
        {
            _xpDispW = dispW;
            _xpDispH = dispH;
            // A new target holds undefined pixels: clear both once.
            const bool scissor = glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE;
            if (scissor)
                glDisable(GL_SCISSOR_TEST);
            for (const GLuint fbo : {_xpDispFbo, _xpDispResolveFbo})
            {
                glBindFramebuffer(GL_FRAMEBUFFER, fbo);
                Poseidon::render::pipeline::SetClearColor(0.0f, 0.0f, 0.0f, 1.0f);
                Poseidon::render::depthstencil::StencilFullWriteMask();
                Poseidon::render::clear::WithMask(
                    GL_COLOR_BUFFER_BIT | (fbo == _xpDispFbo ? GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT : 0));
            }
            if (scissor)
                glEnable(GL_SCISSOR_TEST);
            _ssrStencilValid = false;
            InvalidatePipelineCache();
            LOG_INFO(
                Graphics,
                "GL33: XP render scale {} of {}: world {}x{}, TAA upsample to {}x{} (display target {}x MSAA, HUD on "
                "it), window {}x{}",
                _xpUpScale, cfgScale, sw, sh, dispW, dispH, static_cast<int>(samples), winW, winH);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
}

void EngineGL33::ResolveSSAAToDefault()
{
    if (!SSAAActive())
        return;
    int winW = _w, winH = _h;
    if (_sdlWindow)
        SDL_GetWindowSizeInPixels(_sdlWindow, &winW, &winH);
    // Two blits: a multisample resolve needs equal dimensions, the
    // downsample needs LINEAR filtering — one glBlitFramebuffer can't do both.
    glBindFramebuffer(GL_READ_FRAMEBUFFER, _ssaaFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, _ssaaResolveFbo);
    glBlitFramebuffer(0, 0, _ssaaW, _ssaaH, 0, 0, _ssaaW, _ssaaH, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, _ssaaResolveFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, 0, _ssaaW, _ssaaH, 0, 0, winW, winH, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glViewport(0, 0, winW, winH);
}

void EngineGL33::BindFrameRenderTarget()
{
    glBindFramebuffer(GL_FRAMEBUFFER, SSAAActive() ? _ssaaFbo : 0);
    int w, h;
    RenderTargetSize(w, h);
    glViewport(0, 0, w, h);
}
void EngineGL33::WorkToBack() {}

void EngineGL33::CaptureScreenshotIfPending()
{
    if (_pendingScreenshotPath.GetLength() == 0)
        return;

    RString path = _pendingScreenshotPath;
    _pendingScreenshotPath = "";

    // glReadPixels rejects a multisampled read buffer, so the scaled frame
    // target is never the source.  BackToFront resolves into the default
    // framebuffer and draws gamma + overlay on top before calling this, and
    // resolving a second time would overwrite that composite; only a mid-frame
    // flush still has the scaled target bound.
    GLint drawFbo = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    const bool onScaledTarget = SSAAActive() && drawFbo != 0;
    if (onScaledTarget)
        ResolveSSAAToDefault();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);

    int w = _w, h = _h;
    if (_sdlWindow)
        SDL_GetWindowSizeInPixels(_sdlWindow, &w, &h);
    if (w <= 0 || h <= 0)
        return;

    std::vector<uint8_t> pixels(w * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    // GL_LOWER_LEFT: glReadPixels Y=0 = bottom, need to flip rows.
    // Convert RGBA → RGB with Y flip.
    std::vector<uint8_t> rgb(w * h * 3);
    for (int y = 0; y < h; y++)
    {
        const uint8_t* src = pixels.data() + (h - 1 - y) * w * 4;
        uint8_t* dst = rgb.data() + y * w * 3;
        for (int x = 0; x < w; x++)
        {
            dst[x * 3 + 0] = src[x * 4 + 0];
            dst[x * 3 + 1] = src[x * 4 + 1];
            dst[x * 3 + 2] = src[x * 4 + 2];
        }
    }
    ScreenshotWriter::WriteRGB(path, w, h, rgb.data());

    // Hand the scaled target back so the rest of the frame keeps drawing into it.
    if (onScaledTarget)
        BindFrameRenderTarget();
}

// P0-10 recorder (EngineGL33_Recorder.cpp): reads the presented frame into its
// pixel-pack ring while a triRecord is armed; returns at once otherwise.
void GL33RecordPresentedFrame(SDL_Window* window, int fallbackW, int fallbackH, bool screenshotFrame);

void EngineGL33::BackToFront()
{
    // SSAA: the game frame (3D + HUD) is complete on the scaled target —
    // resolve + downsample it into the default framebuffer first, so the
    // overlay renders at native size and the screenshot reads the final
    // pixels the user sees.
    ResolveSSAAToDefault();

    // Before the overlay and the capture: corrects game + HUD, not the overlay.
    ApplyGammaPass();

    // ImGui composites on top of game + HUD.  Render BEFORE the screenshot
    // capture so trident captures include the overlay (same pixels the user
    // sees after SwapWindow).  Both calls are safe no-ops when disabled.
    DebugOverlay::NewFrame();
    DebugOverlay::Render();
    // ImGui's GL backend binds its own VAO/textures — drop the bind cache
    // so the next cached bind re-applies real state (B-007).
    GL33Bind::Invalidate();
    InvalidatePipelineCache();

    // Trident's `triScreenshot` enqueues a path; we capture here so the
    // readback samples the same back buffer that's about to swap.
    // Readback after SwapWindow on a double-buffered context is
    // undefined, so the capture has to happen pre-swap.
    const bool screenshotFrame = _pendingScreenshotPath.GetLength() > 0;
    CaptureScreenshotIfPending();
    // The triRecord recorder reads the same pixels at the same point.
    GL33RecordPresentedFrame(_sdlWindow, _w, _h, screenshotFrame);

    if (_glContext && _sdlWindow)
        SDL_GL_SwapWindow(_sdlWindow);

    // Frame boundary: apply a pending render-scale change and (re)bind the
    // frame render target for the next frame's draws.
    ApplyPendingRenderScale();
    BindFrameRenderTarget();
}

int EngineGL33::SampleBackBufferNonBlack()
{
    if (!_glContext)
        return -1;

    // Post-paint sample: with SSAA the frame is on the scaled target —
    // resolve to the default framebuffer (idempotent; BackToFront resolves
    // again before swap) and read the final window-sized image.
    ResolveSSAAToDefault();

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    int w = viewport[2], h = viewport[3];
    if (w <= 0 || h <= 0)
        return -1;

    int nonBlack = 0;
    // Sample a grid of 16x16 = 256 pixels across the framebuffer
    for (int sy = 0; sy < 16; sy++)
    {
        int y = h * sy / 16;
        for (int sx = 0; sx < 16; sx++)
        {
            int x = w * sx / 16;
            uint8_t pixel[4];
            glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            if (pixel[0] > 2 || pixel[1] > 2 || pixel[2] > 2)
                nonBlack++;
        }
    }
    if (SSAAActive())
        BindFrameRenderTarget();
    return nonBlack;
}

bool EngineGL33::SamplePixel(int x, int y, uint8_t* outRGB)
{
    if (!_glContext || !outRGB)
        return false;

    // Post-paint sample: see SampleBackBufferNonBlack.
    ResolveSSAAToDefault();

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    int w = viewport[2], h = viewport[3];
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x >= w || y >= h)
        return false;

    // glReadPixels uses bottom-left origin; tri verbs use top-left.
    int glY = h - 1 - y;
    uint8_t pixel[4];
    glReadPixels(x, glY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    if (SSAAActive())
        BindFrameRenderTarget();
    outRGB[0] = pixel[0];
    outRGB[1] = pixel[1];
    outRGB[2] = pixel[2];
    return true;
}

// W1-2: the frame observer's centre-pixel probe without a GPU wait. SamplePixel
// above resolves and downsamples the whole frame into the window and reads it
// at once, so the CPU waits for the GPU to finish the frame. Here one pixel of
// the frame target is resolved into a 1x1 target and read into a pixel-pack
// buffer behind a fence; PollWorldProbes copies it out once the fence has
// passed (the exposure meter's pattern, EngineGL33_Camera.cpp). A slot still in
// flight drops the sample: the caller polls before it queues, so a busy slot
// means the GPU is more than three probes behind.
bool EngineGL33::QueueWorldProbe(int x, int y)
{
    WorldProbeState& p = _worldProbe;
    if (!_glContext || _portraitTargetSize || p.broken)
        return false;
    const int i = p.next;
    if (p.fence[i])
        return false;

    // Window coords, top-left origin, the range SamplePixel accepts.
    int winW = _w, winH = _h;
    if (_sdlWindow)
        SDL_GetWindowSizeInPixels(_sdlWindow, &winW, &winH);
    if (winW <= 0 || winH <= 0 || x < 0 || y < 0 || x >= winW || y >= winH)
        return false;

    if (!p.fbo)
    {
        glGenRenderbuffers(1, &p.rb);
        glBindRenderbuffer(GL_RENDERBUFFER, p.rb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 1, 1);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glGenFramebuffers(1, &p.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, p.fbo);
        glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, p.rb);
        const GLenum status = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
        glGenBuffers(WorldProbeState::kRing, p.pbo);
        for (GLuint pbo : p.pbo)
        {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pbo);
            glBufferData(GL_PIXEL_PACK_BUFFER, 4, nullptr, GL_STREAM_READ);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, SSAAActive() ? _ssaaFbo : 0);
        if (status != GL_FRAMEBUFFER_COMPLETE)
        {
            // Never retried: the near-black check then gets no samples, as on
            // a backend without probes.
            LOG_WARN(Graphics, "GL33: world probe target incomplete (0x{:x}); near-black check off", status);
            p.broken = true;
            return false;
        }
    }

    const int glY = winH - 1 - y; // glReadPixels uses bottom-left origin
    int readX = x, readY = glY;
    if (SSAAActive())
    {
        // The frame-target pixel nearest to where the window downsample samples
        // this window pixel's centre. At render scale 1 that is the pixel itself,
        // so the value is the one the full resolve gave. One pixel in, one out:
        // a legal multisample resolve.
        const int tx = ((2 * x + 1) * _ssaaW) / (2 * winW);
        const int ty = ((2 * glY + 1) * _ssaaH) / (2 * winH);
        readX = tx < _ssaaW ? tx : _ssaaW - 1;
        readY = ty < _ssaaH ? ty : _ssaaH - 1;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, _ssaaFbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, p.fbo);
        glBlitFramebuffer(readX, readY, readX + 1, readY + 1, 0, 0, 1, 1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, p.fbo);
        readX = readY = 0;
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, p.pbo[i]);
    glReadPixels(readX, readY, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    p.fence[i] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    p.frame[i] = GetFrameCounter();
    p.next = (i + 1) % WorldProbeState::kRing;

    // The frame target stays bound for the rest of the frame, as SamplePixel
    // leaves it; the viewport is not touched.
    if (SSAAActive())
        glBindFramebuffer(GL_FRAMEBUFFER, _ssaaFbo);
    return true;
}

int EngineGL33::PollWorldProbes(WorldProbe* out, int max)
{
    if (!_glContext || !out || max <= 0)
        return 0;
    WorldProbeState& p = _worldProbe;
    // Fences pass in submission order: walk from the oldest slot and stop at
    // the first one still in flight. Never waits (zero timeout).
    int n = 0;
    for (int k = 0; k < WorldProbeState::kRing && n < max; ++k)
    {
        const int i = (p.next + k) % WorldProbeState::kRing;
        if (!p.fence[i])
            continue;
        GLsync sync = static_cast<GLsync>(p.fence[i]);
        const GLenum st = glClientWaitSync(sync, 0, 0);
        if (st != GL_ALREADY_SIGNALED && st != GL_CONDITION_SATISFIED)
            break;
        glDeleteSync(sync);
        p.fence[i] = nullptr;
        // The fence has passed: the copy out does not wait.
        std::uint8_t px[4] = {0, 0, 0, 0};
        glBindBuffer(GL_PIXEL_PACK_BUFFER, p.pbo[i]);
        glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, 4, px);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        out[n].frame = p.frame[i];
        out[n].rgb[0] = px[0];
        out[n].rgb[1] = px[1];
        out[n].rgb[2] = px[2];
        ++n;
    }
    return n;
}
