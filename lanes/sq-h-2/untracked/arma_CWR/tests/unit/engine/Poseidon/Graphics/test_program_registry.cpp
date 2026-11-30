#include <catch2/catch_test_macros.hpp>

#include <PoseidonGL33/GL33ProgramRegistry.hpp>

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// The program batch (GL33ProgramRegistry.hpp, H-2) hands every compile, link
// and binary restore to the driver before it asks for any status, so a driver
// with parallel shader compile works on all of them at once. These tests drive
// it with a recording fake, pin the parallel compile choice and its serial
// fallback, and audit the world program build in EngineGL33_Shaders.cpp for a
// status query between two issues.

namespace gp = Poseidon::gl33programs;

namespace
{

// Records every call in order; the names it hands out start at 100 (shaders)
// and 500 (programs). Shaders and programs listed in `badCompile`,
// `badLink` and `badBinary` fail their status query.
class FakeApi final : public gp::ProgramApi
{
  public:
    std::vector<std::string> events;
    std::set<unsigned> badCompile, badLink, badBinary;
    std::set<unsigned> deletedShaders, deletedPrograms;
    std::set<unsigned> binaries;

    unsigned IssueCompile(gp::ShaderStage stage, const char* source) override
    {
        const unsigned name = _nextShader++;
        events.push_back(std::string("compile ") + (stage == gp::ShaderStage::Vertex ? "vs " : "fs ") + source);
        return name;
    }
    unsigned IssueLink(unsigned vs, unsigned fs, bool retrievable) override
    {
        const unsigned name = _nextProgram++;
        events.push_back("link " + std::to_string(vs) + "+" + std::to_string(fs) + (retrievable ? " r" : ""));
        return name;
    }
    unsigned IssueBinary(unsigned format, const void*, size_t size) override
    {
        const unsigned name = _nextProgram++;
        binaries.insert(name);
        events.push_back("binary " + std::to_string(format) + "/" + std::to_string(size));
        return name;
    }
    bool CompileStatus(unsigned shader, std::string* log) override
    {
        events.push_back("compile? " + std::to_string(shader));
        if (!badCompile.count(shader))
            return true;
        if (log)
            *log = "syntax error";
        return false;
    }
    bool LinkStatus(unsigned program, std::string* log) override
    {
        events.push_back("link? " + std::to_string(program));
        const bool bad = binaries.count(program) ? badBinary.count(program) != 0 : badLink.count(program) != 0;
        if (bad && log)
            *log = "undefined varying";
        return !bad;
    }
    void DeleteShader(unsigned shader) override
    {
        deletedShaders.insert(shader);
        events.push_back("delete shader " + std::to_string(shader));
    }
    void DeleteProgram(unsigned program) override
    {
        deletedPrograms.insert(program);
        events.push_back("delete program " + std::to_string(program));
    }

    // The index of the first event that asks for a status (or size() if none).
    size_t FirstQuery() const
    {
        for (size_t i = 0; i < events.size(); ++i)
            if (events[i].find('?') != std::string::npos)
                return i;
        return events.size();
    }
    // The index after the last event that issues work.
    size_t LastIssueEnd() const
    {
        size_t end = 0;
        for (size_t i = 0; i < events.size(); ++i)
            if (events[i].rfind("compile ", 0) == 0 || events[i].rfind("link ", 0) == 0 ||
                events[i].rfind("binary ", 0) == 0)
                end = i + 1;
        return end;
    }

  private:
    unsigned _nextShader = 100;
    unsigned _nextProgram = 500;
};

std::string ReadTextFile(const std::filesystem::path& p)
{
    std::ifstream f(p);
    if (!f.is_open())
        return {};
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::filesystem::path Gl33Dir()
{
    return std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "engine" / "PoseidonGL33";
}

// From `signature` to the first line that is a lone closing brace (a free
// function's end; `endMark` "\n};\n" for a class).
std::string Body(const std::string& source, const std::string& signature, const char* endMark = "\n}\n")
{
    const size_t start = source.find(signature);
    if (start == std::string::npos)
        return {};
    const size_t end = source.find(endMark, start);
    return source.substr(start, end == std::string::npos ? std::string::npos : end - start);
}

// The calls that wait for the driver (or read a finished object).
const char* const kStatusCalls[] = {"glGetShaderiv",       "glGetProgramiv",   "glGetShaderInfoLog",
                                    "glGetProgramInfoLog", "glGetUniform",     "glUseProgram",
                                    "CompileStatus(",      "LinkStatus(",      "CaptureProgramBinary(",
                                    ".Finish()",           "CompileGLShader(", "LinkGLProgram("};

} // namespace

TEST_CASE("Program batch: every compile, link and restore is issued before the first status query",
          "[Graphics][Shaders][ProgramRegistry]")
{
    FakeApi api;
    gp::ProgramBatch batch(api);
    const int vs = batch.AddShader(gp::ShaderStage::Vertex, "VS", "vs");
    const int fs1 = batch.AddShader(gp::ShaderStage::Fragment, "FS1", "fs1");
    const int fs2 = batch.AddShader(gp::ShaderStage::Fragment, "FS2", "fs2");
    const int bin = batch.AddBinary(7, "blob", 4);
    const int p1 = batch.AddLink(batch.Shader(vs), batch.Shader(fs1), "p1");
    const int p2 = batch.AddLink(batch.Shader(vs), batch.Shader(fs2), "p2", false);
    // Nothing has been asked yet: the names are the issued ones.
    CHECK(api.FirstQuery() == api.events.size());
    CHECK(batch.Shader(vs) == 100u);
    CHECK(batch.Program(bin) == 500u);
    CHECK_FALSE(batch.Finished());

    batch.Finish();
    CHECK(batch.Finished());
    CHECK(api.LastIssueEnd() <= api.FirstQuery());
    const std::vector<std::string> expected = {
        "compile vs VS", "compile fs FS1", "compile fs FS2", "binary 7/4", "link 100+101 r", "link 100+102",
        "compile? 100",  "compile? 101",   "compile? 102",   "link? 500",  "link? 501",      "link? 502",
    };
    CHECK(api.events == expected);
    CHECK(batch.Program(p1) == 501u);
    CHECK(batch.Program(p2) == 502u);
    CHECK(batch.Restored(bin));
    CHECK_FALSE(batch.Restored(p1));
    CHECK(batch.Compiles() == 3);
    CHECK(batch.Links() == 2);
    CHECK(batch.Binaries() == 1);
    CHECK(batch.RefusedBinaries() == 0);
    CHECK(batch.Failures().empty());
    CHECK(api.deletedShaders.empty());
    CHECK(api.deletedPrograms.empty());

    // Finish is idempotent: no second round of queries.
    const size_t calls = api.events.size();
    batch.Finish();
    CHECK(api.events.size() == calls);
}

TEST_CASE("Program batch: a failed compile drops its programs without a link error",
          "[Graphics][Shaders][ProgramRegistry]")
{
    FakeApi api;
    api.badCompile = {101};
    gp::ProgramBatch batch(api);
    const int vs = batch.AddShader(gp::ShaderStage::Vertex, "VS", "vsTransform");
    const int bad = batch.AddShader(gp::ShaderStage::Fragment, "FS", "psNormalRemaster");
    const int good = batch.AddShader(gp::ShaderStage::Fragment, "FS2", "psFlat");
    const int pBad = batch.AddLink(batch.Shader(vs), batch.Shader(bad), "prog_set1_v1_ps0");
    const int pGood = batch.AddLink(batch.Shader(vs), batch.Shader(good), "prog_set1_v1_ps4");
    batch.Finish();

    CHECK(batch.Shader(bad) == 0u);
    CHECK(batch.Shader(vs) == 100u);
    CHECK(api.deletedShaders == std::set<unsigned>{101});
    CHECK(batch.Program(pBad) == 0u);
    CHECK(api.deletedPrograms == std::set<unsigned>{500});
    CHECK(batch.Program(pGood) == 501u);
    // One failure, the compile, with its log; the dropped link is never asked.
    REQUIRE(batch.Failures().size() == 1);
    CHECK(batch.Failures()[0].kind == gp::BatchFailure::Kind::Compile);
    CHECK(batch.Failures()[0].name == "psNormalRemaster");
    CHECK(batch.Failures()[0].log == "syntax error");
    for (const std::string& e : api.events)
        CHECK(e != "link? 500");
}

TEST_CASE("Program batch: a failed link is reported and deleted", "[Graphics][Shaders][ProgramRegistry]")
{
    FakeApi api;
    api.badLink = {500};
    gp::ProgramBatch batch(api);
    const int vs = batch.AddShader(gp::ShaderStage::Vertex, "VS", "vs");
    const int fs = batch.AddShader(gp::ShaderStage::Fragment, "FS", "fs");
    const int p = batch.AddLink(batch.Shader(vs), batch.Shader(fs), "prog_set0_v1_ps0");
    batch.Finish();
    CHECK(batch.Program(p) == 0u);
    CHECK(api.deletedPrograms == std::set<unsigned>{500});
    REQUIRE(batch.Failures().size() == 1);
    CHECK(batch.Failures()[0].kind == gp::BatchFailure::Kind::Link);
    CHECK(batch.Failures()[0].name == "prog_set0_v1_ps0");
    CHECK(batch.Failures()[0].log == "undefined varying");
    // The shaders themselves compiled and stay.
    CHECK(batch.Shader(vs) == 100u);
    CHECK(batch.Shader(fs) == 101u);
}

TEST_CASE("Program batch: a refused binary is no failure, only a program to link again",
          "[Graphics][Shaders][ProgramRegistry]")
{
    FakeApi api;
    api.badBinary = {501};
    gp::ProgramBatch batch(api);
    const int a = batch.AddBinary(1, "a", 1);
    const int b = batch.AddBinary(1, "bb", 2);
    batch.Finish();
    CHECK(batch.Restored(a));
    CHECK(batch.Program(a) == 500u);
    CHECK_FALSE(batch.Restored(b));
    CHECK(batch.Program(b) == 0u);
    CHECK(api.deletedPrograms == std::set<unsigned>{501});
    CHECK(batch.RefusedBinaries() == 1);
    CHECK(batch.Failures().empty());
    CHECK(batch.Compiles() == 0);
    CHECK_FALSE(batch.Empty());
    gp::ProgramBatch none(api);
    CHECK(none.Empty());
}

TEST_CASE("Parallel compile: KHR before ARB, serial on request, serial without either extension",
          "[Graphics][Shaders][ProgramRegistry]")
{
    gp::ParallelCompile p = gp::ChooseParallelCompile(true, true, nullptr);
    CHECK(p.ext == gp::ParallelExt::Khr);
    CHECK(p.threads == 0xFFFFFFFFu);
    CHECK(p.Parallel());
    CHECK(gp::DescribeParallelCompile(p) == "parallel (KHR)");

    p = gp::ChooseParallelCompile(false, true, "1");
    CHECK(p.ext == gp::ParallelExt::Arb);
    CHECK(p.threads == 0xFFFFFFFFu);
    CHECK(gp::DescribeParallelCompile(p) == "parallel (ARB)");

    // The A/B switch: the extension is still told, with zero threads.
    p = gp::ChooseParallelCompile(true, false, "0");
    CHECK(p.ext == gp::ParallelExt::Khr);
    CHECK(p.threads == 0u);
    CHECK_FALSE(p.Parallel());
    CHECK(gp::DescribeParallelCompile(p) == "serial (KHR, POSEIDON_GL_PARALLEL_COMPILE=0)");

    // The fallback: no entry point to call, the batch works the same, serially.
    p = gp::ChooseParallelCompile(false, false, nullptr);
    CHECK(p.ext == gp::ParallelExt::None);
    CHECK_FALSE(p.Parallel());
    CHECK(gp::DescribeParallelCompile(p) == "serial (no parallel compile extension)");
    CHECK(gp::ChooseParallelCompile(false, false, "0").ext == gp::ParallelExt::None);
}

TEST_CASE("World programs: the build issues every compile, link and restore before any status query",
          "[Graphics][Shaders][ProgramRegistry]")
{
    const std::string shaders = ReadTextFile(Gl33Dir() / "EngineGL33_Shaders.cpp");
    REQUIRE_FALSE(shaders.empty());

    // The GL side's Issue* calls never wait.
    const std::string api = Body(shaders, "class GlProgramApi final", "\n};\n");
    REQUIRE_FALSE(api.empty());
    const size_t firstStatusMethod = api.find("bool CompileStatus(");
    REQUIRE(firstStatusMethod != std::string::npos);
    const std::string issues = api.substr(0, firstStatusMethod);
    CHECK(issues.find("glCompileShader(") != std::string::npos);
    CHECK(issues.find("glLinkProgram(") != std::string::npos);
    CHECK(issues.find("glProgramBinary(") != std::string::npos);
    for (const char* call : kStatusCalls)
    {
        CAPTURE(call);
        CHECK(issues.find(call) == std::string::npos);
    }

    // Nor do the compile helpers that feed the batch.
    for (const char* fn : {"static void IssueBatchCompile(", "static void IssueWorldVsCompiles("})
    {
        const std::string body = Body(shaders, fn);
        CAPTURE(fn);
        REQUIRE_FALSE(body.empty());
        for (const char* call : kStatusCalls)
        {
            CAPTURE(call);
            CHECK(body.find(call) == std::string::npos);
        }
    }

    // InitPixelShaders: threads on first, then every issue (restores, links and
    // the compiles they pull in), then the overlap work, then the first check.
    const std::string init = Body(shaders, "void EngineGL33::InitPixelShaders()");
    REQUIRE_FALSE(init.empty());
    const size_t threads = init.find("EnableParallelShaderCompile();");
    const size_t restore = init.find("first.AddBinary(");
    const size_t link = init.find("issueLink(first, set, v, i)");
    const size_t overlap = init.find("InitLightingResources();");
    const size_t check = init.find("finishBatch(first);");
    REQUIRE(threads != std::string::npos);
    REQUIRE(restore != std::string::npos);
    REQUIRE(link != std::string::npos);
    REQUIRE(overlap != std::string::npos);
    REQUIRE(check != std::string::npos);
    CHECK(threads < restore);
    CHECK(restore < overlap);
    CHECK(link < overlap);
    CHECK(overlap < check);
    // The lambdas the issue loop calls are defined above it; no status call
    // runs between the first issue and the first check outside Finish.
    const std::string issuePhase = init.substr(restore, check - restore);
    for (const char* call : kStatusCalls)
    {
        CAPTURE(call);
        CHECK(issuePhase.find(call) == std::string::npos);
    }
    const size_t issueShaders = init.find("auto issueShaders = [&](gp::ProgramBatch& batch)");
    const size_t finishLambda = init.find("auto finishBatch = [&](gp::ProgramBatch& batch)");
    const size_t linkLambda = init.find("auto issueLink = [&](gp::ProgramBatch& batch, int set, int v, int i)");
    REQUIRE(issueShaders != std::string::npos);
    REQUIRE(finishLambda != std::string::npos);
    REQUIRE(linkLambda != std::string::npos);
    const std::string compiles = init.substr(issueShaders, finishLambda - issueShaders);
    const size_t linkEnd = init.find("    };", linkLambda);
    REQUIRE(linkEnd != std::string::npos);
    const std::string links = init.substr(linkLambda, linkEnd - linkLambda);
    for (const char* call : kStatusCalls)
    {
        CAPTURE(call);
        CHECK(compiles.find(call) == std::string::npos);
        CHECK(links.find(call) == std::string::npos);
    }
    // A refused binary links in a second batch, finished on its own.
    CHECK(init.find("issueLink(second, set, v, i)") != std::string::npos);
    CHECK(init.find("finishBatch(second);") > init.find("issueLink(second, set, v, i)"));
    // The failures are logged with the messages the tip logged.
    CHECK(shaders.find("\"GL33: Shader compile error [{}]: {}\"") != std::string::npos);
    CHECK(shaders.find("\"GL33: Program link error [{}]: {}\"") != std::string::npos);
    // The bench (bench_report.py bootcache_report) reads this line.
    CHECK(init.find("\"GL33: world programs: {} restored, {} linked, {:.1f} ms (") != std::string::npos);

    // The parallel switch calls an entry point only when the driver has it.
    const std::string enable = Body(shaders, "Poseidon::gl33programs::ParallelCompile EnableParallelShaderCompile()");
    REQUIRE_FALSE(enable.empty());
    CHECK(enable.find("GLAD_GL_KHR_parallel_shader_compile && glMaxShaderCompilerThreadsKHR") != std::string::npos);
    CHECK(enable.find("GLAD_GL_ARB_parallel_shader_compile && glMaxShaderCompilerThreadsARB") != std::string::npos);
    CHECK(enable.find("if (p.ext == gp::ParallelExt::Khr)") < enable.find("glMaxShaderCompilerThreadsKHR(p.threads);"));
    CHECK(enable.find("else if (p.ext == gp::ParallelExt::Arb)") <
          enable.find("glMaxShaderCompilerThreadsARB(p.threads);"));

    // The cache file is written on a worker, through a temporary file, and
    // every reader and the deinit wait for that write.
    CHECK(Body(shaders, "bool LoadShaderCacheFile(").find("WaitForShaderCacheWrite();") != std::string::npos);
    CHECK(Body(shaders, "void EngineGL33::DeinitPixelShaders()").find("WaitForShaderCacheWrite();") !=
          std::string::npos);
    const std::string write = Body(shaders, "void WriteShaderCacheFile(");
    CHECK(write.find("path + \".tmp\"") != std::string::npos);
    CHECK(write.find("std::filesystem::rename(tmp, path, ec);") != std::string::npos);
    REQUIRE_FALSE(write.empty());
    for (const char* call : {"glGet", "glProgram", "glBind", "glCreate", "glDelete"}) // no GL on the worker
    {
        CAPTURE(call);
        CHECK(write.find(call) == std::string::npos);
    }
}
