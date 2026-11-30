// PERF AUDIT SCRATCH (measure2): an in-process sampling profiler for the main
// thread (nsys needs elevation on this machine). triPaSampleStart <hz> starts a
// thread that suspends the main thread at about hz, unwinds its stack with the
// x64 unwind tables into a preallocated buffer and resumes it.
// triPaSampleStop writes collapsed stacks ("root;...;leaf count") to
// <PA_SAMPLER_OUT>/<n>.txt, symbolised with dbghelp. Never committed.
#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace Poseidon::perf
{
namespace
{
constexpr int kMaxDepth = 64;
constexpr int kMaxSamples = 120000;
std::vector<DWORD64> s_buf;
std::vector<unsigned char> s_depth;
std::atomic<int> s_count{0};
std::atomic<bool> s_run{false};
std::thread s_thread;
HANDLE s_main = nullptr;
int s_files = 0;

void SampleLoop(int periodUs)
{
    LARGE_INTEGER freq, t0, t;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    long long next = 0;
    while (s_run.load(std::memory_order_relaxed))
    {
        // wait for the next tick (Sleep(0) spin keeps the period near periodUs)
        for (;;)
        {
            QueryPerformanceCounter(&t);
            long long us = (t.QuadPart - t0.QuadPart) * 1000000 / freq.QuadPart;
            if (us >= next)
            {
                next = us + periodUs;
                break;
            }
            if (next - us > 1500)
                Sleep(1);
            else
                Sleep(0);
        }
        const int i = s_count.load(std::memory_order_relaxed);
        if (i >= kMaxSamples)
            break;
        if (SuspendThread(s_main) == static_cast<DWORD>(-1))
            break;
        CONTEXT ctx = {};
        ctx.ContextFlags = CONTEXT_FULL;
        int d = 0;
        if (GetThreadContext(s_main, &ctx))
        {
            DWORD64* out = &s_buf[static_cast<size_t>(i) * kMaxDepth];
            while (d < kMaxDepth && ctx.Rip)
            {
                out[d++] = ctx.Rip;
                DWORD64 imageBase = 0;
                PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(ctx.Rip, &imageBase, nullptr);
                if (!f)
                {
                    // leaf function: return address on top of the stack
                    if (!ctx.Rsp)
                        break;
                    ctx.Rip = *reinterpret_cast<DWORD64*>(ctx.Rsp);
                    ctx.Rsp += 8;
                }
                else
                {
                    PVOID handlerData = nullptr;
                    DWORD64 establisher = 0;
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, ctx.Rip, f, &ctx, &handlerData, &establisher,
                                     nullptr);
                }
            }
        }
        ResumeThread(s_main);
        s_depth[static_cast<size_t>(i)] = static_cast<unsigned char>(d);
        s_count.store(i + 1, std::memory_order_relaxed);
    }
}
} // namespace

bool PaSamplerStart(int hz)
{
    if (s_run.load())
        return false;
    if (s_buf.empty())
    {
        s_buf.resize(static_cast<size_t>(kMaxSamples) * kMaxDepth);
        s_depth.resize(kMaxSamples);
    }
    if (!s_main)
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_main,
                        THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
    s_count = 0;
    s_run = true;
    const int periodUs = hz > 0 ? 1000000 / hz : 1000;
    s_thread = std::thread(SampleLoop, periodUs);
    return true;
}

std::string PaSamplerStop()
{
    if (!s_run.load())
        return "FAIL:not_running";
    s_run = false;
    s_thread.join();
    const int n = s_count.load();
    HANDLE proc = GetCurrentProcess();
    static bool symInit = false;
    if (!symInit)
    {
        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
        symInit = SymInitialize(proc, nullptr, TRUE) != FALSE;
    }
    std::unordered_map<DWORD64, std::string> names;
    alignas(SYMBOL_INFO) char symBuf[sizeof(SYMBOL_INFO) + 512];
    auto name = [&](DWORD64 a) -> const std::string&
    {
        auto it = names.find(a);
        if (it != names.end())
            return it->second;
        std::string s;
        auto* si = reinterpret_cast<SYMBOL_INFO*>(symBuf);
        memset(si, 0, sizeof(SYMBOL_INFO));
        si->SizeOfStruct = sizeof(SYMBOL_INFO);
        si->MaxNameLen = 500;
        DWORD64 disp = 0;
        if (SymFromAddr(proc, a, &disp, si))
            s = si->Name;
        else
        {
            IMAGEHLP_MODULE64 mi = {};
            mi.SizeOfStruct = sizeof(mi);
            char b[64];
            if (SymGetModuleInfo64(proc, a, &mi))
                s = std::string(mi.ModuleName) + "!?";
            else
            {
                snprintf(b, sizeof(b), "0x%llx", static_cast<unsigned long long>(a));
                s = b;
            }
        }
        for (char& c : s)
            if (c == ';' || c == ' ')
                c = '_';
        return names.emplace(a, s).first->second;
    };
    std::map<std::string, int> stacks;
    for (int i = 0; i < n; ++i)
    {
        const int d = s_depth[static_cast<size_t>(i)];
        std::string key;
        for (int k = d - 1; k >= 0; --k)
        {
            if (!key.empty())
                key += ';';
            key += name(s_buf[static_cast<size_t>(i) * kMaxDepth + k]);
        }
        ++stacks[key];
    }
    const char* dir = std::getenv("PA_SAMPLER_OUT");
    char path[600];
    snprintf(path, sizeof(path), "%s/sample-%d.txt", dir ? dir : ".", s_files++);
    if (FILE* f = fopen(path, "wb"))
    {
        for (const auto& kv : stacks)
            fprintf(f, "%s %d\n", kv.first.c_str(), kv.second);
        fclose(f);
    }
    char r[700];
    snprintf(r, sizeof(r), "OK:%d:%s", n, path);
    return r;
}

} // namespace Poseidon::perf
#else
#include <string>
namespace Poseidon::perf
{
bool PaSamplerStart(int)
{
    return false;
}
std::string PaSamplerStop()
{
    return "FAIL:unsupported";
}
} // namespace Poseidon::perf
#endif
