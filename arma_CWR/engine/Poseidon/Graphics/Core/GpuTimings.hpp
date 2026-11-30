#pragma once

#include <array>
#include <cstdint>
#include <string>

// GPU pass timings from timestamp queries: pure bookkeeping, no GL.
//
// The backend drops a timestamp at fixed points of a frame (GpuMark) and reads
// the results back a few frames later, when the GPU has finished them, so the
// CPU never waits. Each finished frame hands its stamps to Submit, which turns
// them into per-section durations and keeps a smoothed average per section.
// Marks a frame did not reach (a pass that was off) are skipped: a post stage's
// section starts at the latest stage mark before its own start that the frame
// did record, so the stage sections still add up to the post pass when a stage
// is off.

namespace Poseidon::gpu
{

enum class Mark : int
{
    FrameBegin,
    // The remastered sky dome (the sky table's pass before the world): from
    // the hook opening it, past the sky-view table build when one runs, to the
    // end of the dome's draws.
    SkyBegin,
    SkyTableEnd,
    SkyEnd,
    // The canopy's sun-visibility map (the long tree shadows), in the
    // frames that rebuild it, at the frame's first upload of the lit
    // constants: in the remastered sky's hook before SkyBegin when the sky
    // pass runs, otherwise at the world's first 3D pass just after
    // WorldBegin (the world and ground sections then include it too).
    CanopyBegin,
    CanopyEnd,
    // The combat shadow mask: its trace and blur, at the start of the
    // world's first pass of a frame that shadows a combat light.
    CombatMaskBegin,
    CombatMaskEnd,
    // The fire spread's flame sheets (POSEIDON_XP_FIRESPREAD), at the start
    // of the translucent objects in the frames that have flames.
    FlamesBegin,
    FlamesEnd,
    // ... and their merge into the frame in the post pass (the linear light
    // target onto the decoded frame, before the glow stages and the camera).
    FlameMergeBegin,
    FlameMergeEnd,
    WorldBegin, // first 3D pass of the world
    // Inside the world pass (Landscape::DrawRect, at its existing queue
    // flushes): the sky, terrain, water and horizon drawn; the opaque objects
    // (Scene::DrawObjectsAndShadowsPass1) drawn.
    GroundEnd,
    Pass1End,
    ShadowBegin, // shadow-map depth pass
    ShadowEnd,
    WorldEnd, // Engine::EndWorldScene, after the world's queued draws
    // The post pass: the end of each stage, in the order the stages run
    // (Poseidon::remaster::PostStage, Graphics/Remaster/PostStages.hpp, which
    // checks the order). A stage that does not run in a frame records none.
    ResolveEnd,       // resolve of the multisampled frame target
    LinearDepthEnd,   // half-resolution view depth
    TagReadoutEnd,    // SSR stencil tags
    AoEnd,            // ambient occlusion and its blur
    SsrEnd,           // screen-space reflections
    AirEnd,           // beams and haze
    BloomEnd,         // bloom chain
    ShaftsEnd,        // legacy sun shafts
    CombatScatterEnd, // combat light in smoke
    CompositeEnd,     // composite into the frame
    TemporalEnd,      // TAA resolve
    SharpenEnd,       // TAA sharpen or the luma sharpen
    DebugViewEnd,     // a diagnostic view of a post buffer
    PostEnd,          // after the last stage that ran
    FrameEnd,         // before the swap
    Count
};

enum class Section : int
{
    Frame,
    World, // includes the shadow pass
    Shadow,
    // The world pass in three parts: WorldBegin to GroundEnd (sky, terrain,
    // water, horizon), GroundEnd to Pass1End (the opaque objects), Pass1End to
    // WorldEnd (the shadow-map pass, the alpha objects, the rest).
    Ground,
    Pass1,
    Rest,
    Sky,        // the remastered sky dome, with the table build when it runs
    SkyTable,   // the sky-view table build (frames that rebuild it)
    Canopy,     // the canopy's sun-visibility map build (frames that rebuild it)
    CombatMask, // the combat shadow mask's trace and blur (frames that shadow a combat light)
    Flames,     // the fire spread's flame sheets (frames with flames; inside the world's rest)
    FlameMerge, // their merge into the frame (frames with flames; inside the post pass)
    // One per post stage, in Mark order: from the end of the latest stage that
    // ran before it (or WorldEnd) to its own end.
    Resolve,
    LinearDepth,
    TagReadout,
    Ao,
    Ssr,
    Air,
    Bloom,
    Shafts,
    CombatScatter,
    Composite,
    Temporal,
    Sharpen,
    DebugView,
    Post, // WorldEnd to PostEnd: every stage
    Count
};

constexpr int kMarkCount = static_cast<int>(Mark::Count);
constexpr int kSectionCount = static_cast<int>(Section::Count);
// The backend records a frame's marks in a 64-bit mask.
static_assert(kMarkCount <= 64, "GpuTimings records the marks of a frame in a 64-bit mask");
// One post stage section per post stage mark, in the same order.
constexpr int kPostStageMarks = static_cast<int>(Mark::DebugViewEnd) - static_cast<int>(Mark::ResolveEnd) + 1;
static_assert(static_cast<int>(Section::DebugView) - static_cast<int>(Section::Resolve) + 1 == kPostStageMarks,
              "one post stage section per post stage mark");

const char* SectionName(Section s);
// The post stage section that ends at `m`; Section::Count for any other mark.
Section PostStageSection(Mark m);

namespace detail
{
constexpr std::array<float, kSectionCount> Unmeasured()
{
    std::array<float, kSectionCount> a{};
    for (float& v : a)
        v = -1.0f;
    return a;
}
} // namespace detail

class GpuTimings
{
  public:
    // stamps[i] is valid when bit i of `recorded` is set (nanoseconds, any
    // common origin). Frames that never reached FrameEnd are still used.
    void Submit(const std::uint64_t stamps[kMarkCount], std::uint64_t recorded);
    void Reset();

    // Smoothed duration in milliseconds; false while the section has never
    // been measured.
    bool AverageMs(Section s, float& ms) const;
    // Last frame's duration, -1 when that frame did not measure it.
    float LastMs(Section s) const { return _last[static_cast<int>(s)]; }
    // The shortest frame since the last reset; false while never measured.
    // Other processes on the GPU only ever add time, so on a shared GPU the
    // minimum is closer to this program's own cost than the average.
    bool MinMs(Section s, float& ms) const;
    int Frames() const { return _frames; }

    // "frame 6.12 ms | world 4.80 (shadow 0.62) [ground 1.10 pass1 2.40 rest 1.30] | sky 0.05 (skytable
    // 0.02) | combatmask 0.40 | post 0.71: resolve 0.04 ao 0.27 bloom 0.21 shafts 0.05 composite 0.14 | min frame=5.80
    // world=4.55 ground=1.02 pass1=2.21 rest=1.21": the post stages in the order they run, each once it has
    // been measured; the minimum fields use '=' so a parser looking for "<section> <ms>" never reads them.
    std::string Summary() const;

  private:
    std::array<float, kSectionCount> _avg{};
    std::array<float, kSectionCount> _min{};
    std::array<float, kSectionCount> _last = detail::Unmeasured();
    std::array<int, kSectionCount> _count{};
    int _frames = 0;
};

// The last frames' GPU times, one record per frame the backend read back
// (triGpuRing): frame, world, pass1, ground, rest and post, in that order, -1
// where the frame did not measure the section. The records trail the CPU frame
// by the read-back delay (a few frames), so they cover the same span of frames
// as the CPU profiler's ring, not the same frames one for one. Reset with the
// averages (Engine::SetGpuTimingEnabled).
class GpuFrameRing
{
  public:
    static constexpr int kSize = 256;
    static constexpr int kSections = 6;
    // The sections of a record, in column order.
    static constexpr Section kColumns[kSections] = {Section::Frame,  Section::World, Section::Pass1,
                                                    Section::Ground, Section::Rest,  Section::Post};
    struct Record
    {
        std::array<float, kSections> ms{};
    };

    // Adds the last frame `t` measured (GpuTimings::LastMs of each column).
    void Push(const GpuTimings& t);
    void Reset();
    int Count() const { return _count; }
    // newest = Frame(0), oldest = Frame(Count() - 1)
    const Record& Frame(int back) const { return _ring[(_head - 1 - back + 2 * kSize) % kSize]; }
    // The last n records (n <= 0 or more than the ring holds: all), oldest
    // first. LogText: "frame,world,pass1,ground,rest,post;" per record; CsvText: the
    // header "i,frame,world,pass1,ground,rest,post", then one line per record
    // (i = 0 for the oldest). Times in ms with three decimals; a section the
    // frame did not measure is an empty field in both.
    std::string LogText(int n) const;
    std::string CsvText(int n) const;

  private:
    std::array<Record, kSize> _ring{};
    int _head = 0;
    int _count = 0;
};

GpuFrameRing& GGpuFrameRing();

// GL_ARB_pipeline_statistics_query around the world pass's ground span
// (WorldBegin to GroundEnd) and opaque-object span (GroundEnd to Pass1End),
// while GPU timing is on and this is set (triPipeStats). The backend adds the
// results to the frame-cost counters (PerfCounters.hpp, groundPrims ...
// pass1Fs) of the frame that reads them back, a few frames after the GPU ran
// them, and never waits for one. Off by default: no query is issued.
void SetPipelineStatsWanted(bool on);
bool PipelineStatsWanted();

// Experimental fine GPU marks (xp-gpuprofile lane, POSEIDON_XP_GPUPROF=1, off
// by default): call sites name finer points of the frame than the Marks above.
// The backend installs the hook while the switch and GPU timing are on; with no
// hook XpMark does nothing. `name` must be a string literal (kept as a pointer).
using XpMarkHook = void (*)(const char* name);
void SetXpMarkHook(XpMarkHook hook);
// True while a hook is installed (the call sites may then flush their queues so
// the mark follows their draws).
bool XpMarksActive();
void XpMark(const char* name);

} // namespace Poseidon::gpu
