// (crown round 2, cost) The work the calling thread has done (Windows: its
// cycles, in millions; elsewhere its CPU time, ms), for the fire's worst
// frame: a frame whose wall time is far over its work (scaled by the
// interval's own wall time per unit of work) was the thread waiting (the
// machine busy, a page fault, a lock), not the fire's work. Kept out of
// FireSpreadWorld.cpp so windows.h stays out of it.
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <time.h>
#endif

namespace Poseidon::firespread
{
double FireThreadWork()
{
#if defined(_WIN32)
    // (the cycles the thread ran: exact, unlike GetThreadTimes' scheduler ticks)
    ULONG64 cycles = 0;
    if (!QueryThreadCycleTime(GetCurrentThread(), &cycles))
        return 0.0;
    return static_cast<double>(cycles) * 1e-6;
#else
    timespec ts{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0)
        return 0.0;
    return static_cast<double>(ts.tv_sec) * 1e3 + static_cast<double>(ts.tv_nsec) * 1e-6;
#endif
}
} // namespace Poseidon::firespread
