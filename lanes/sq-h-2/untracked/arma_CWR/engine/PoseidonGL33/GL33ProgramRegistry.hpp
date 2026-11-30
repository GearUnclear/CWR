#pragma once

// Batched GL program building (H-2). A ProgramBatch hands every shader
// compile, program link and binary restore to the driver as it is added and
// asks for no status until Finish(), so a driver with parallel shader compile
// (GL_KHR_parallel_shader_compile / GL_ARB_parallel_shader_compile) works on
// all of them at once, and one without it still never stops between two
// issues. The GL calls go through ProgramApi, so the unit tests drive a batch
// with a recording fake; EngineGL33_Shaders.cpp supplies the GL one.
//
// The world program set (InitPixelShaders) is the first user. The batch knows
// nothing about which program draws what: callers keep their own tables.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Poseidon::gl33programs
{

enum class ShaderStage : uint8_t
{
    Vertex,
    Fragment
};

// Where the driver's compiler threads come from.
enum class ParallelExt : uint8_t
{
    None, // neither extension: the driver compiles and links on the calling thread
    Khr,
    Arb
};

struct ParallelCompile
{
    ParallelExt ext = ParallelExt::None;
    // The glMaxShaderCompilerThreads*() argument when ext != None: 0xFFFFFFFF
    // lets the driver choose, 0 asks it to stay serial.
    uint32_t threads = 0;

    bool Parallel() const { return ext != ParallelExt::None && threads != 0; }
};

// KHR first, then ARB (the same entry point under two names). `env` is
// POSEIDON_GL_PARALLEL_COMPILE: "0" keeps the driver serial (an A/B switch);
// unset or anything else lets it use every thread it wants.
ParallelCompile ChooseParallelCompile(bool hasKhr, bool hasArb, const char* env);

// "parallel (KHR)", "serial (ARB, POSEIDON_GL_PARALLEL_COMPILE=0)",
// "serial (no parallel compile extension)": for the build log line.
std::string DescribeParallelCompile(const ParallelCompile& p);

// The GL calls a batch makes. The Issue* calls hand work to the driver and
// must not wait for it; the status calls may wait for their one object.
class ProgramApi
{
  public:
    virtual ~ProgramApi() = default;
    virtual unsigned IssueCompile(ShaderStage stage, const char* source) = 0;
    // `vs` and `fs` may still be compiling (or have failed: the link fails).
    virtual unsigned IssueLink(unsigned vs, unsigned fs, bool retrievable) = 0;
    virtual unsigned IssueBinary(unsigned format, const void* data, size_t size) = 0;
    // `log` (may be null) receives the info log on failure.
    virtual bool CompileStatus(unsigned shader, std::string* log) = 0;
    virtual bool LinkStatus(unsigned program, std::string* log) = 0;
    virtual void DeleteShader(unsigned shader) = 0;
    virtual void DeleteProgram(unsigned program) = 0;
};

struct BatchFailure
{
    enum class Kind : uint8_t
    {
        Compile,
        Link
    };
    Kind kind = Kind::Compile;
    std::string name;
    std::string log;
};

class ProgramBatch
{
  public:
    explicit ProgramBatch(ProgramApi& api) : _api(api) {}
    ProgramBatch(const ProgramBatch&) = delete;
    ProgramBatch& operator=(const ProgramBatch&) = delete;

    // Each Add* issues its work at once and returns the entry's index.
    int AddShader(ShaderStage stage, const char* source, std::string name);
    // Links two shader names; either may be a shader of this batch that has
    // not been checked yet. A program whose input fails to compile is dropped
    // without a link error (its compile error is the failure).
    int AddLink(unsigned vs, unsigned fs, std::string name, bool retrievable = true);
    // Restores a program binary. A refused binary is not a failure: the
    // caller links that program from source instead.
    int AddBinary(unsigned format, const void* data, size_t size);

    // Checks every entry in issue order (shaders, then programs). Failed
    // objects are deleted and read 0 afterwards. Idempotent.
    void Finish();

    // Before Finish: the issued name. After: the name, or 0 when it failed.
    unsigned Shader(int index) const { return _shaders[static_cast<size_t>(index)].name; }
    unsigned Program(int index) const { return _programs[static_cast<size_t>(index)].name; }
    // The program at `index` is a restored binary the driver accepted.
    bool Restored(int index) const;

    bool Finished() const { return _finished; }
    bool Empty() const { return _shaders.empty() && _programs.empty(); }
    int Compiles() const { return static_cast<int>(_shaders.size()); }
    int Links() const { return _links; }
    int Binaries() const { return _binaries; }
    int RefusedBinaries() const { return _refusedBinaries; }
    const std::vector<BatchFailure>& Failures() const { return _failures; }

  private:
    struct ShaderEntry
    {
        unsigned name = 0;
        std::string label;
    };
    struct ProgramEntry
    {
        unsigned name = 0;
        bool binary = false;
        unsigned vs = 0, fs = 0;
        std::string label;
    };

    // The input `shader` is a shader of this batch that failed to compile.
    bool InputFailed(unsigned shader) const;

    ProgramApi& _api;
    std::vector<ShaderEntry> _shaders;
    std::vector<ProgramEntry> _programs;
    std::vector<unsigned> _failedShaders;
    std::vector<BatchFailure> _failures;
    int _links = 0;
    int _binaries = 0;
    int _refusedBinaries = 0;
    bool _finished = false;
};

} // namespace Poseidon::gl33programs
