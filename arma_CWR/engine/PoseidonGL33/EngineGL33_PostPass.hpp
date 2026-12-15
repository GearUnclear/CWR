#pragma once

// Small GL helpers the post stages share (EngineGL33_PostFX.cpp and the stage
// files EngineGL33_Post<Name>.cpp). Every fullscreen stage binds its inputs to
// kPostUnits (EngineGL33_Lighting.hpp), draws the fullscreen triangle of the
// post vertex shader into one target and sets its uniforms by name.

#include <glad/gl.h>

namespace Poseidon::gl33post
{

inline void BindTex(int unit, GLuint tex)
{
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, tex);
}

// The colour write masks of the first kColorMaskBuffers draw buffers. They are
// context state, not framebuffer state: a world pass that turned off the
// surface target's (draw buffer 1) or the kaiju haze's (3) writes leaves them
// off for every FBO bound after it, and a post stage writing eight slices per
// draw (the fog's inject and integration) or a second output (the air march's
// mist, the fog apply's veil) would leave those outputs unwritten. The post
// passes turn them all on (EnableAll); the fog before the translucent stage
// saves the world's and puts them back (Save, Restore).
constexpr int kColorMaskBuffers = 8;
struct ColorWriteMasks
{
    GLboolean mask[kColorMaskBuffers][4] = {};
    void Save()
    {
        for (int i = 0; i < kColorMaskBuffers; ++i)
            glGetBooleani_v(GL_COLOR_WRITEMASK, static_cast<GLuint>(i), mask[i]);
    }
    void Restore() const
    {
        for (int i = 0; i < kColorMaskBuffers; ++i)
            glColorMaski(static_cast<GLuint>(i), mask[i][0], mask[i][1], mask[i][2], mask[i][3]);
    }
    static void EnableAll()
    {
        for (int i = 0; i < kColorMaskBuffers; ++i)
            glColorMaski(static_cast<GLuint>(i), GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
};

// A unit borrowed outside kPostUnits for one draw: its 2D texture and sampler
// object, put back by Restore (the air and fog applies' translucent cover).
struct BorrowedUnit
{
    int unit = -1;
    GLint tex = 0;
    GLint sampler = 0;
    void Bind(int u, GLuint t)
    {
        unit = u;
        glActiveTexture(GL_TEXTURE0 + u);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
        glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
        glBindSampler(static_cast<GLuint>(u), 0);
        glBindTexture(GL_TEXTURE_2D, t);
    }
    void Restore()
    {
        if (unit < 0)
            return;
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex));
        glBindSampler(static_cast<GLuint>(unit), static_cast<GLuint>(sampler));
        unit = -1;
    }
};

inline void DrawTo(GLuint fbo, int vw, int vh)
{
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, vw, vh);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

inline void SetInt(GLuint prog, const char* name, int v)
{
    const GLint loc = glGetUniformLocation(prog, name);
    if (loc >= 0)
        glUniform1i(loc, v);
}

inline void SetFloat(GLuint prog, const char* name, float v)
{
    const GLint loc = glGetUniformLocation(prog, name);
    if (loc >= 0)
        glUniform1f(loc, v);
}

inline void Set2(GLuint prog, const char* name, float a, float b)
{
    const GLint loc = glGetUniformLocation(prog, name);
    if (loc >= 0)
        glUniform2f(loc, a, b);
}

inline void Set4(GLuint prog, const char* name, float a, float b, float c, float d)
{
    const GLint loc = glGetUniformLocation(prog, name);
    if (loc >= 0)
        glUniform4f(loc, a, b, c, d);
}

// P0-6 deterministic mode only (Graphics/Remaster/TemporalDeterminism.hpp):
// waits for a readback's fence, flushing first, up to about 2 s; false when it
// failed or timed out (the caller then treats the readback as not arrived).
// Play never waits on a fence: every other read polls with a zero timeout.
inline bool WaitFenceDeterministic(GLsync sync)
{
    for (int tries = 0; tries < 20; ++tries)
    {
        const GLenum st = glClientWaitSync(sync, GL_SYNC_FLUSH_COMMANDS_BIT, 100000000ull); // 100 ms
        if (st == GL_ALREADY_SIGNALED || st == GL_CONDITION_SATISFIED)
            return true;
        if (st == GL_WAIT_FAILED)
            return false;
    }
    return false;
}

} // namespace Poseidon::gl33post
