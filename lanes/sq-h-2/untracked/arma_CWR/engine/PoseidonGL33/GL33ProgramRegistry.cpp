#include "GL33ProgramRegistry.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace Poseidon::gl33programs
{

ParallelCompile ChooseParallelCompile(bool hasKhr, bool hasArb, const char* env)
{
    ParallelCompile p;
    p.ext = hasKhr ? ParallelExt::Khr : hasArb ? ParallelExt::Arb : ParallelExt::None;
    if (p.ext == ParallelExt::None)
        return p;
    p.threads = (env && std::strcmp(env, "0") == 0) ? 0u : 0xFFFFFFFFu;
    return p;
}

std::string DescribeParallelCompile(const ParallelCompile& p)
{
    if (p.ext == ParallelExt::None)
        return "serial (no parallel compile extension)";
    const char* ext = p.ext == ParallelExt::Khr ? "KHR" : "ARB";
    if (p.threads == 0)
        return std::string("serial (") + ext + ", POSEIDON_GL_PARALLEL_COMPILE=0)";
    return std::string("parallel (") + ext + ")";
}

int ProgramBatch::AddShader(ShaderStage stage, const char* source, std::string name)
{
    ShaderEntry e;
    e.name = _api.IssueCompile(stage, source);
    e.label = std::move(name);
    _shaders.push_back(std::move(e));
    return static_cast<int>(_shaders.size()) - 1;
}

int ProgramBatch::AddLink(unsigned vs, unsigned fs, std::string name, bool retrievable)
{
    ProgramEntry e;
    e.name = _api.IssueLink(vs, fs, retrievable);
    e.vs = vs;
    e.fs = fs;
    e.label = std::move(name);
    _programs.push_back(std::move(e));
    ++_links;
    return static_cast<int>(_programs.size()) - 1;
}

int ProgramBatch::AddBinary(unsigned format, const void* data, size_t size)
{
    ProgramEntry e;
    e.name = _api.IssueBinary(format, data, size);
    e.binary = true;
    _programs.push_back(std::move(e));
    ++_binaries;
    return static_cast<int>(_programs.size()) - 1;
}

bool ProgramBatch::Restored(int index) const
{
    const ProgramEntry& e = _programs[static_cast<size_t>(index)];
    return e.binary && e.name != 0;
}

bool ProgramBatch::InputFailed(unsigned shader) const
{
    return std::find(_failedShaders.begin(), _failedShaders.end(), shader) != _failedShaders.end();
}

void ProgramBatch::Finish()
{
    if (_finished)
        return;
    _finished = true;
    for (ShaderEntry& s : _shaders)
    {
        std::string log;
        if (_api.CompileStatus(s.name, &log))
            continue;
        _failures.push_back({BatchFailure::Kind::Compile, s.label, std::move(log)});
        _failedShaders.push_back(s.name);
        _api.DeleteShader(s.name);
        s.name = 0;
    }
    for (ProgramEntry& p : _programs)
    {
        if (p.binary)
        {
            if (!_api.LinkStatus(p.name, nullptr))
            {
                _api.DeleteProgram(p.name);
                p.name = 0;
                ++_refusedBinaries;
            }
            continue;
        }
        // The link of a shader that never compiled says nothing new.
        if (InputFailed(p.vs) || InputFailed(p.fs))
        {
            _api.DeleteProgram(p.name);
            p.name = 0;
            continue;
        }
        std::string log;
        if (_api.LinkStatus(p.name, &log))
            continue;
        _failures.push_back({BatchFailure::Kind::Link, p.label, std::move(log)});
        _api.DeleteProgram(p.name);
        p.name = 0;
    }
}

} // namespace Poseidon::gl33programs
