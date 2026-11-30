// EX9-WEAK (plan Q-5, POSEIDON_XP_GPUDETECT): the GPU probe of the first
// boot's autodetect (GameApplication LoadAndApplyGraphicsConfig,
// GraphicsConfig::PickPresetFromGpu).
//
// Two readings, both cheap and both at boot, before the world loads:
//   - dedicated video memory: GL_NVX_gpu_memory_info (NVIDIA, the card's
//     total) or GL_ATI_meminfo (AMD, the free texture memory at boot, close to
//     the total before anything is loaded); Intel and Mesa drivers expose
//     neither, so the memory stays unknown there;
//   - the GPU time of a fixed workload: kProbePasses fullscreen passes into a
//     1920 x 1080 RGBA16F target, each pixel 8 filtered taps of a 512 x 512
//     texture and 48 steps of scalar maths, timed with GL_TIME_ELAPSED; one
//     warm-up, then the best of kProbeTrials. It stands for the frame's
//     fill, texture and shading work, not for its draw calls (those are the
//     CPU's).
// Every GL object is made here and deleted here; the bind caches are
// dropped afterwards so the next draws re-apply their state.

#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/GL33BindCache.hpp>
#include <Poseidon/Graphics/Core/GLBlendState.hpp>
#include <Poseidon/Graphics/Core/GLClear.hpp>
#include <Poseidon/Graphics/Core/GLDepthStencilState.hpp>
#include <Poseidon/Graphics/Core/GLPipelineState.hpp>

#include <glad/gl.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace
{

constexpr int kProbeW = 1920;
constexpr int kProbeH = 1080;
constexpr int kProbeNoise = 512;
constexpr int kProbePasses = 6;
constexpr int kProbeTrials = 3;

const char* const kProbeVS = R"(#version 330 core
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

const char* const kProbeFS = R"(#version 330 core
uniform sampler2D noiseTex;
uniform float pass;
out vec4 fragColor;
void main() {
    vec2 uv = gl_FragCoord.xy / 512.0 + pass * 0.37;
    vec4 acc = vec4(0.0);
    for (int i = 0; i < 8; ++i)
        acc += texture(noiseTex, uv * (1.0 + 0.13 * float(i)) + vec2(0.071 * float(i), 0.0));
    float a = acc.x;
    for (int i = 0; i < 48; ++i)
        a = fract(sin(a * 12.9898 + float(i)) * 43758.5453);
    fragColor = vec4(acc.rgb * 0.125, a);
}
)";

GLuint CompileProbeShader(GLenum type, const char* src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOG_WARN(Graphics, "GL33: XP GPU probe shader failed: {}", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

} // namespace

bool EngineGL33::ProbeGpu(GpuProbeResult& out)
{
    out = GpuProbeResult{};
    if (!_glContext)
        return false;
    if (const char* r = reinterpret_cast<const char*>(glGetString(GL_RENDERER)))
        std::strncpy(out.renderer, r, sizeof(out.renderer) - 1);

    // Video memory.
    while (glGetError() != GL_NO_ERROR)
    {
    }
    if (GLAD_GL_NVX_gpu_memory_info)
    {
        GLint kb = 0;
        glGetIntegerv(GL_GPU_MEMORY_INFO_DEDICATED_VIDMEM_NVX, &kb);
        if (glGetError() == GL_NO_ERROR && kb > 0)
        {
            out.vramMB = kb / 1024;
            out.vramSource = 1;
        }
    }
    else if (GLAD_GL_ATI_meminfo)
    {
        GLint v[4] = {};
        glGetIntegerv(GL_TEXTURE_FREE_MEMORY_ATI, v);
        if (glGetError() == GL_NO_ERROR && v[0] > 0)
        {
            out.vramMB = v[0] / 1024;
            out.vramSource = 2;
        }
    }

    // The timed workload.
    const GLuint vs = CompileProbeShader(GL_VERTEX_SHADER, kProbeVS);
    const GLuint fs = CompileProbeShader(GL_FRAGMENT_SHADER, kProbeFS);
    GLuint prog = 0;
    if (vs && fs)
    {
        prog = glCreateProgram();
        glAttachShader(prog, vs);
        glAttachShader(prog, fs);
        glLinkProgram(prog);
        GLint ok = 0;
        glGetProgramiv(prog, GL_LINK_STATUS, &ok);
        if (!ok)
        {
            glDeleteProgram(prog);
            prog = 0;
        }
    }
    if (vs)
        glDeleteShader(vs);
    if (fs)
        glDeleteShader(fs);
    if (!prog)
        return true; // the memory reading stands alone

    // The state this touches, to hand back.
    GLint prevFbo = 0, prevViewport[4] = {}, prevProg = 0, prevTex0 = 0, prevSampler0 = 0, prevActive = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevFbo);
    glGetIntegerv(GL_VIEWPORT, prevViewport);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActive);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex0);
    glGetIntegerv(GL_SAMPLER_BINDING, &prevSampler0);
    // Depth, stencil and blend state go through the Core helpers and come back
    // through the pipeline cache's reset below; scissor and culling by hand.
    const bool scissor = glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE;
    const bool cull = glIsEnabled(GL_CULL_FACE) == GL_TRUE;

    // A deterministic noise texture (an LCG), and the target.
    std::vector<std::uint8_t> noise(static_cast<size_t>(kProbeNoise) * kProbeNoise * 4);
    std::uint32_t seed = 0x2545F491u;
    for (auto& b : noise)
    {
        seed = seed * 1664525u + 1013904223u;
        b = static_cast<std::uint8_t>(seed >> 24);
    }
    GLuint noiseTex = 0, target = 0, fbo = 0, vao = 0, query = 0;
    glGenTextures(1, &noiseTex);
    glBindTexture(GL_TEXTURE_2D, noiseTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kProbeNoise, kProbeNoise, 0, GL_RGBA, GL_UNSIGNED_BYTE, noise.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glGenTextures(1, &target);
    glBindTexture(GL_TEXTURE_2D, target);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, kProbeW, kProbeH, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glGenVertexArrays(1, &vao);
    glGenQueries(1, &query);

    if (complete)
    {
        Poseidon::render::depthstencil::Disabled(/*hasStencil*/ false);
        Poseidon::render::depthstencil::StencilOffFullMask();
        Poseidon::render::blend::Opaque();
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glViewport(0, 0, kProbeW, kProbeH);
        // A new target holds undefined pixels: cleared once before use.
        Poseidon::render::pipeline::SetClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        Poseidon::render::clear::WithMask(GL_COLOR_BUFFER_BIT);
        glUseProgram(prog);
        glUniform1i(glGetUniformLocation(prog, "noiseTex"), 0);
        const GLint passLoc = glGetUniformLocation(prog, "pass");
        glActiveTexture(GL_TEXTURE0);
        glBindSampler(0, 0);
        glBindTexture(GL_TEXTURE_2D, noiseTex);
        glBindVertexArray(vao);
        // Warm-up (driver compiles and uploads), then the trials.
        for (int i = 0; i < kProbePasses; ++i)
        {
            glUniform1f(passLoc, 0.0f);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        glFinish();
        double best = 0.0;
        for (int t = 0; t < kProbeTrials; ++t)
        {
            glBeginQuery(GL_TIME_ELAPSED, query);
            for (int i = 0; i < kProbePasses; ++i)
            {
                glUniform1f(passLoc, static_cast<float>(i + 1));
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }
            glEndQuery(GL_TIME_ELAPSED);
            GLuint64 ns = 0;
            glGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns);
            const double ms = static_cast<double>(ns) * 1e-6;
            if (ms > 0.0 && (best == 0.0 || ms < best))
                best = ms;
        }
        out.probeMs = static_cast<float>(best);
    }

    // Everything made here goes, the state goes back.
    glBindVertexArray(0);
    glDeleteQueries(1, &query);
    glDeleteVertexArrays(1, &vao);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
    glDeleteFramebuffers(1, &fbo);
    GL33Bind::OnTexDeleted(target);
    GL33Bind::OnTexDeleted(noiseTex);
    glDeleteTextures(1, &target);
    glDeleteTextures(1, &noiseTex);
    glDeleteProgram(prog);
    glUseProgram(static_cast<GLuint>(prevProg));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTex0));
    glBindSampler(0, static_cast<GLuint>(prevSampler0));
    glActiveTexture(static_cast<GLenum>(prevActive));
    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
    if (scissor)
        glEnable(GL_SCISSOR_TEST);
    if (cull)
        glEnable(GL_CULL_FACE);
    GL33Bind::Invalidate();
    InvalidatePipelineCache();
    return true;
}
