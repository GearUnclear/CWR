#include <Evaluator/express.hpp>
// (before the headers that bring in <windows.h> and its `far` macro)
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>
using namespace Poseidon;
#include <Poseidon/World/World.hpp>
#include <Poseidon/Foundation/Logging/Logging.hpp>
#include <Poseidon/Core/Application.hpp>
#include <Poseidon/UI/UITestEngine.hpp>
#include <Poseidon/UI/UIActiveDisplay.hpp>
#include <Poseidon/UI/Controls/UIControls.hpp>
#include <Poseidon/Graphics/Core/Engine.hpp>
#include <Poseidon/Graphics/Rendering/Frame/WorldFrameObserver.hpp>
#include <Poseidon/Graphics/Shadow/ShadowMath.hpp>
#include <Poseidon/Graphics/Shared/PNGWriter.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/Network/Network.hpp>
#include <Poseidon/Input/KeyInput.hpp>
#include <Poseidon/Input/InputSubsystem.hpp>
#include <Poseidon/Audio/IAudioSystem.hpp>
#include <Poseidon/Audio/SoundScene.hpp>
#include <Poseidon/Audio/Voice/VonCapture.hpp>
#include <Poseidon/UI/Locale/Stringtable/Stringtable.hpp>
#include <Poseidon/UI/Settings/GameSettingsConfig.hpp>
#include <Poseidon/Foundation/Platform/AppConfig.hpp>
#include <Poseidon/World/Scene/Camera/Camera.hpp>
#include <Poseidon/Graphics/Cursor/ICursorOverlay.hpp>
#include <Poseidon/UI/Map/UIMap.hpp>
#include <Poseidon/Core/resincl.hpp>    // IDC_* used by DisplayUI.hpp (not self-contained)
#include <Poseidon/UI/DisplayUI.hpp>    // DisplayMultiplayer / DisplayMods for the seed verbs
#include <Poseidon/Core/ModSystem.hpp>  // GetModList for triAssertActiveMod
#include <Poseidon/IO/ParamFileExt.hpp> // global Pars for triAssertConfigClass
#include <sstream>
#include <Poseidon/Network/MasterServerServiceClient.hpp> // catalog entry for triSeedWorkshopMods
#include <Random/randomGen.hpp>                           // RandomDeterministicWorld for the capture hold
#include <Poseidon/Graphics/Rendering/Draw/FontMapping.hpp>
#include <Poseidon/Dev/Debug/DebugOverlay.hpp>
#include <Poseidon/Dev/Diag/FrameProfiler.hpp>
#include <Poseidon/Graphics/Core/PerfCounters.hpp>
#include <Poseidon/Dev/Diag/SceneSettle.hpp>
#include <Poseidon/Core/Game/GameLoop.hpp>
#include <Poseidon/Graphics/Textures/TextureBank.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/World/Terrain/TerrainLighting.hpp>
#include <Poseidon/Graphics/Remaster/FeatureGates.hpp>
#include <Poseidon/Graphics/Remaster/FeatureSwitches.hpp>
#include <Poseidon/Graphics/Remaster/TemporalDeterminism.hpp>
#include <Poseidon/Graphics/Remaster/VolumetricFog.hpp>
#include <Poseidon/AI/EntityAI.hpp>
namespace Poseidon
{
extern bool gPerfDumpShapesOnce;
}
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_scancode.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include <Poseidon/Foundation/Containers/Array.hpp>
#include <Poseidon/Foundation/Containers/StaticArray.hpp>
#include <Poseidon/Foundation/Framework/Log.hpp>
#include <Poseidon/Foundation/Math/Math3D.hpp>
#include <Poseidon/Foundation/Math/Math3DP.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Foundation/Time/Time.hpp>
#include <Poseidon/Foundation/Types/LLinks.hpp>
#include <Poseidon/Foundation/Types/Pointers.hpp>
#include <Poseidon/Foundation/platform.hpp>

namespace Poseidon
{
} // namespace Poseidon

using namespace Poseidon::Dev;
#include <Poseidon/Dev/Debug/DebugCheats.hpp>
#include <Poseidon/Dev/Debug/DebugCommands.hpp>
#include <Poseidon/UI/Settings/AspectRatio.hpp>
#include <Poseidon/Core/Config/EngineConfig.hpp>
#include <Poseidon/Foundation/Memory/CheckMem.hpp>
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/VehicleAI.hpp>
#include <Poseidon/AI/Path/ArcadeWaypoint.hpp>
#include <Poseidon/World/Entities/Vehicles/Transport.hpp>
#include <Poseidon/Game/Commands/GameStateExtCommon.hpp>
#include <Poseidon/Foundation/Strings/Mbcs.hpp>

// Visibility apply (global free fn, defined in GameStateExtUi.cpp) — externed like
// DebugOverlay does, so the tri visibility verbs re-derive objectsZ / shadowsZ
// after changing a distance, exactly as the dev-panel Game tab sliders do.
extern void SetVisibility(float distance);

// Save-directory helpers from optionsUICommon.hpp — forward-declared so we
// don't drag in the full options UI graph (which transitively requires
// rendering / UI types we don't link from this TU).
// Poseidon::GetTmpSaveDirectory() returns UserDir/Saved/Tmp/ and internally calls
// CreatePath — safe in both client and simulate-server modes.
// GInput is defined in InputSubsystem.cpp; used by triGpad* verbs to
// simulate gamepad input for harness tests.
namespace Poseidon
{
extern Input GInput;
}
// SceneToScreen projects a 3D scene point to screen UV [0,1]; defined in
// UIMapDisplayBriefing.cpp at global scope.  Used by triCursorMoveControl to
// aim the synthetic cursor at a 3D control's true projected quad centre.
extern DrawCoord SceneToScreen(Vector3Par pos);
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

using Poseidon::Foundation::LoggingSystem;
using Poseidon::Foundation::MemoryUsed;
using Poseidon::Foundation::Time;

extern void SDLInput_BufferControllerUiAction(Poseidon::ControllerUiAction action, bool menuFallback);
extern void SDLInput_BufferKeyEvent(SDL_Scancode sc, bool down, DWORD timestamp);

/// triGpadButton <index> — synthesize a gamepad button-press event
/// for harness tests. Also injects the matching controller UI action for
/// menu/editor navigation tests without a physical SDL pad.
/// Mapping:
/// 0=A, 1=B, 2=X, 3=Y, 4=LB, 5=RB, 8=Back, 9=Start, 10=LStick, 11=RStick.
GameValue TriGpadButton(const GameState* state, GameValuePar arg)
{
    int i = static_cast<int>(static_cast<GameScalarType>(arg));
    if (i < 0 || i >= N_JOYSTICK_BUTTONS)
    {
        LOG_ERROR(Core, "[tri] triGpadButton: index {} out of range", i);
        return GameValue(false);
    }
    // Write to the synthetic buffer — ProcessJoystick's per-frame clear
    // would otherwise wipe a direct GInput write before the consumer reads it.
    InputSubsystem::Instance().SetSyntheticStickButton(i, true);
    if (i == 0)
        SDLInput_BufferControllerUiAction(GWorld && GWorld->IsEditorControllerUiActive()
                                              ? ControllerUiAction::PrimaryClick
                                              : ControllerUiAction::Confirm,
                                          true); // A -> confirm in menus, primary click in editor
    else if (i == 1)
    {
        if (GWorld && GWorld->GetCameraEffect())
        {
            DWORD now = GlobalTickCount();
            SDLInput_BufferKeyEvent(SDL_SCANCODE_ESCAPE, true, now);
            SDLInput_BufferKeyEvent(SDL_SCANCODE_ESCAPE, false, now + 1);
        }
        SDLInput_BufferControllerUiAction(ControllerUiAction::Cancel, true); // B -> cancel/back in menus
    }
    else if (i == 2)
        SDLInput_BufferControllerUiAction(ControllerUiAction::Preview, false);
    else if (i == 3)
        SDLInput_BufferControllerUiAction(ControllerUiAction::Delete, false);
    else if (i == 4)
        SDLInput_BufferControllerUiAction(ControllerUiAction::PreviousTab, false);
    else if (i == 5)
        SDLInput_BufferControllerUiAction(ControllerUiAction::NextTab, false);
    else if (i == 6)
        SDLInput_BufferControllerUiAction(ControllerUiAction::PagePrevious, true);
    else if (i == 7)
        SDLInput_BufferControllerUiAction(ControllerUiAction::PageNext, true);
    else if (i == 9)
        SDLInput_BufferControllerUiAction(ControllerUiAction::Pause, false);
    return GameValue(true);
}

/// triGpadPov <index> — synthesize a D-pad press.  Index is 8-way
/// (0=N, 2=E, 4=S, 6=W; diagonals 1/3/5/7).  Cardinal directions also
/// inject the matching controller UI action for menu-navigation parity tests.
GameValue TriGpadPov(const GameState* state, GameValuePar arg)
{
    int i = static_cast<int>(static_cast<GameScalarType>(arg));
    if (i < 0 || i >= 8)
    {
        LOG_ERROR(Core, "[tri] triGpadPov: index {} out of range", i);
        return GameValue(false);
    }
    InputSubsystem::Instance().SetSyntheticStickPov(i, true);
    switch (i)
    {
        case 0:
            SDLInput_BufferControllerUiAction(ControllerUiAction::NavigateUp, true);
            break;
        case 2:
            SDLInput_BufferControllerUiAction(ControllerUiAction::NavigateRight, true);
            break;
        case 4:
            SDLInput_BufferControllerUiAction(ControllerUiAction::NavigateDown, true);
            break;
        case 6:
            SDLInput_BufferControllerUiAction(ControllerUiAction::NavigateLeft, true);
            break;
        default:
            break;
    }
    return GameValue(true);
}

/// triGpadLeft [x,y] — synthesize a held left-stick vector for controller UI tests.
GameValue TriGpadLeft(const GameState* state, GameValuePar arg)
{
    const GameArrayType& arr = arg;
    if (arr.Size() < 2)
    {
        LOG_ERROR(Core, "[tri] triGpadLeft: expected [x,y]");
        return GameValue(false);
    }
    const float x = static_cast<float>(static_cast<GameScalarType>(arr[0]));
    const float y = static_cast<float>(static_cast<GameScalarType>(arr[1]));
    InputSubsystem::Instance().SetSyntheticLeftStick(x, y);
    return GameValue(true);
}

/// triKeyUp <scancode> — push an SDL KEY_UP event (release a held key).
GameValue TriKeyUp(const GameState* state, GameValuePar arg)
{
    int sc = static_cast<int>(static_cast<GameScalarType>(arg));
    LOG_INFO(Core, "[tri] triKeyUp scancode=0x{:x}", sc);
    SDL_Event ev = {};
    ev.type = SDL_EVENT_KEY_UP;
    ev.key.scancode = static_cast<SDL_Scancode>(sc);
    ev.key.key = SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(sc), SDL_KMOD_NONE, false);
    ev.key.mod = SDL_KMOD_NONE;
    ev.key.down = false;
    SDL_PushEvent(&ev);
    return GameValue(true);
}

// Shared output dir and sequence counter for test capture commands.
std::string GetTriOutputDir()
{
    const char* envDir = getenv("TRI_OUTPUT_DIR");
    if (envDir && envDir[0] != '\0')
        return envDir;
    return "/tmp/ofpr/tri-screenshots";
}

int& TriSeqCounter()
{
    static int seq = 0;
    return seq;
}

// Capture mode for triScreenshot.  False (the default) keeps the historical
// behaviour every existing shoot and integration lane is calibrated on: a
// synchronous mid-frame readback of the default framebuffer at the moment the
// statement runs, which is BEFORE this frame's ApplyGammaPass and DebugOverlay,
// so the pixels are darker and more contrasty than what is presented.  True
// enqueues the path and lets BackToFront's CaptureScreenshotIfPending write it
// at the next swap, i.e. post-gamma, post-overlay: the exact pixels about to be
// presented.  Only opted into by the Guerrilla journal portrait shoot, which
// calibrates a tone recipe on the capture and therefore needs the presented
// image; flipping the default would change roughly forty existing lanes.
static bool& TriCaptureAtPresentFlag()
{
    static bool atPresent = false;
    return atPresent;
}

/// triCaptureAtPresent <bool> - choose the capture point used by triScreenshot.
/// Returns "OK".
GameValue TriCaptureAtPresent(const GameState* /*state*/, GameValuePar arg)
{
    const bool on = static_cast<bool>(static_cast<GameBoolType>(arg));
    TriCaptureAtPresentFlag() = on;
    LOG_INFO(Core, "[tri] triCaptureAtPresent {}", on ? "true (presented frame)" : "false (mid-frame)");
    return GameValue("OK");
}

/// triScreenshot "label" — capture screenshot to output dir (PNG + BMP). Returns "OK".
/// Uses no-extension path so ScreenshotWriter produces both formats.
/// Under the capture hold (deterministic mode, Graphics/Remaster/
/// TemporalDeterminism.hpp) the main loop runs no frame of its own, so a
/// capture at present renders its one frame here, the frame right after the
/// test's last triSimFrames frame; the hold ends with the shot, except with
/// POSEIDON_DETERMINISTIC_WORLD set (DET-3): there it lasts until the next
/// pin, triRecord, triDeterministic false or the idle limit, so no free loop
/// frame simulates fires, smoke or vehicles on between a shot and the next
/// mode or view.
GameValue TriScreenshot(const GameState* state, GameValuePar arg)
{
    GameStringType label = static_cast<GameStringType>(arg);
    const char* labelStr = (const char*)label;

    auto dir = GetTriOutputDir();
    std::filesystem::create_directories(dir);

    const bool atPresent = TriCaptureAtPresentFlag();
    int n = TriSeqCounter()++;
    char filename[512];
    snprintf(filename, sizeof(filename), "%s/%03d_%s", dir.c_str(), n, labelStr);
    LOG_INFO(Core, "[tri] triScreenshot ({}): {}", atPresent ? "at present" : "mid-frame", filename);
    if (GEngine)
    {
        GEngine->Screenshot(filename);
        // Mid-frame: flush now, reading whatever is in the default framebuffer.
        // At present: leave the path pending so BackToFront captures it after
        // the gamma pass and the overlay, just before SwapWindow.  Trident's
        // wait_for_screenshot_file already polls for the file after the
        // statement and gates the next statement on it, so two deferred
        // captures cannot race for the single pending path.
        if (!atPresent)
            GEngine->FlushPendingScreenshot();
        else if (Poseidon::remaster::CaptureHoldActive())
            Poseidon::AppIdle(); // the capture frame (see above)
    }
    if (!RandomDeterministicWorld())
        Poseidon::remaster::ReleaseCaptureHold();

    return GameValue("OK");
}

/// triShadowDepthProbe <res> — render a known cube caster from the sun into a GL
/// depth FBO and cross-check it against the CPU shadow-map oracle (ShadowMath).
/// Dumps the GL depth map to the tri output dir. Returns "OK iou=.. diff=.." or
/// "FAIL ..". Exercises the GL shadow-depth FBO in isolation, off the live path.
GameValue TriShadowDepthProbe(const GameState* /*state*/, GameValuePar arg)
{
    namespace sm = Poseidon::shadow;

    int res = static_cast<int>(static_cast<GameScalarType>(arg));
    if (res < 16)
        res = 256;
    if (res > 2048)
        res = 2048;

    if (!GEngine)
        return GameValue("FAIL:no engine");

    // A box caster floating above the origin (y in [1,5]).
    const sm::Vec3 c[8] = {{-2.0f, 1.0f, -2.0f}, {2.0f, 1.0f, -2.0f}, {2.0f, 1.0f, 2.0f}, {-2.0f, 1.0f, 2.0f},
                           {-2.0f, 5.0f, -2.0f}, {2.0f, 5.0f, -2.0f}, {2.0f, 5.0f, 2.0f}, {-2.0f, 5.0f, 2.0f}};
    const int faces[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    std::vector<sm::Tri> tris;
    for (const auto& f : faces)
    {
        tris.push_back({c[f[0]], c[f[1]], c[f[2]]});
        tris.push_back({c[f[0]], c[f[2]], c[f[3]]});
    }

    // Light fit over the box corners (same matrix feeds both GL and the oracle).
    sm::Vec3 sun = sm::Normalize({0.4f, -1.0f, 0.3f});
    sm::Vec3 up{0.0f, 1.0f, 0.0f};
    sm::Mat4 lightView = sm::LightView(sun, up);
    sm::OrthoFit fit = sm::FitOrtho(lightView, c, 8);
    fit = sm::SnapToTexelGrid(fit, res);
    sm::Mat4 lightVP = sm::Mul(fit.proj, lightView);

    std::vector<float> verts;
    verts.reserve(tris.size() * 9);
    for (const auto& t : tris)
    {
        const sm::Vec3 vv[3] = {t.a, t.b, t.c};
        for (const auto& v : vv)
        {
            verts.push_back(v.x);
            verts.push_back(v.y);
            verts.push_back(v.z);
        }
    }
    int vertCount = static_cast<int>(verts.size() / 3);

    std::vector<float> glDepth(static_cast<size_t>(res) * res, 1.0f);
    if (!GEngine->ShadowDepthProbe(lightVP.m.data(), verts.data(), vertCount, res, glDepth.data()))
        return GameValue("FAIL:ShadowDepthProbe unsupported");

    sm::DepthMap cpu = sm::CpuRasterDepth(tris.data(), static_cast<int>(tris.size()), lightVP, res);

    // Silhouette IoU + mean depth diff on the overlap.
    long inter = 0, uni = 0, both = 0;
    double sumDiff = 0.0;
    for (size_t i = 0; i < glDepth.size(); ++i)
    {
        bool og = glDepth[i] < 0.999f;
        bool oc = cpu.depth[i] < 0.999f;
        if (og || oc)
            uni++;
        if (og && oc)
        {
            inter++;
            both++;
            sumDiff += std::fabs(glDepth[i] - cpu.depth[i]);
        }
    }
    double iou = uni > 0 ? static_cast<double>(inter) / static_cast<double>(uni) : 0.0;
    double meanDiff = both > 0 ? sumDiff / static_cast<double>(both) : 1.0;
    double occ = static_cast<double>(uni) / static_cast<double>(glDepth.size());

    // Dump the GL depth map for eyeballing (top-down: readback is bottom-origin).
    auto dir = GetTriOutputDir();
    std::filesystem::create_directories(dir);
    std::vector<uint8_t> gray(static_cast<size_t>(res) * res);
    for (int y = 0; y < res; ++y)
    {
        const float* srcRow = glDepth.data() + static_cast<size_t>(res - 1 - y) * res;
        uint8_t* dstRow = gray.data() + static_cast<size_t>(y) * res;
        for (int x = 0; x < res; ++x)
        {
            float d = srcRow[x];
            dstRow[x] =
                (d >= 0.999f) ? static_cast<uint8_t>(35) : static_cast<uint8_t>((0.15f + (1.0f - d) * 0.85f) * 255.0f);
        }
    }
    std::string png = dir + "/shadow_depth_probe.png";
    ::PNGWriter::WritePNG(png.c_str(), res, res, 1, gray.data());

    bool ok = (iou > 0.90) && (meanDiff < 0.02) && (inter > 0);
    char buf[256];
    snprintf(buf, sizeof(buf), "%s:iou=%.3f diff=%.4f occ=%.3f res=%d", ok ? "OK" : "FAIL", iou, meanDiff, occ, res);
    LOG_INFO(Core, "[tri] triShadowDepthProbe: {} -> {}", buf, png.c_str());
    return GameValue(buf);
}

/// triSetAlphaToCoverage <0|1> — toggle MSAA alpha-to-coverage on cutout draws
/// (fence wire, foliage sparkle). On by default via GraphicsConfig; tests
/// toggle it to capture broken-vs-fixed pairs. Returns "OK".
GameValue TriSetAlphaToCoverage(const GameState* /*state*/, GameValuePar arg)
{
    const bool enable = static_cast<float>(arg) != 0.0f;
    if (GEngine)
        GEngine->SetAlphaToCoverage(enable);
    LOG_INFO(Core, "[tri] triSetAlphaToCoverage {}", enable ? 1 : 0);
    return GameValue("OK");
}

/// triSetFlatShading <0|1> — replace all object shading with solid red, keeping
/// the alpha-test silhouette + cutout holes.  Diagnostic for highlight bugs: a
/// bright pixel that vanishes under flat colour is a shading/texture artifact;
/// one that persists (background through a sub-pixel crack) is a geometry /
/// vertex-position artifact.  Returns "OK".
GameValue TriSetFlatShading(const GameState* /*state*/, GameValuePar arg)
{
    const bool enable = static_cast<float>(arg) != 0.0f;
    if (GEngine)
        GEngine->SetDebugFlatColor(enable);
    LOG_INFO(Core, "[tri] triSetFlatShading {}", enable ? 1 : 0);
    return GameValue("OK");
}

/// triPerfDumpShapes — log the shape histogram of the next Pass1 (top 20
/// repeated shapes = instancing candidates).
GameValue TriPerfDumpShapes(const GameState* /*state*/, GameValuePar /*arg*/)
{
    Poseidon::gPerfDumpShapesOnce = true;
    return GameValue("OK");
}

/// triSetVsync <0|1> — swap interval, for benchmarks (vsync off frees the
/// swap phase from the refresh-rate wait). Session-only.
GameValue TriSetVsync(const GameState* /*state*/, GameValuePar arg)
{
    const int v = toInt(static_cast<float>(arg));
    if (GEngine)
        GEngine->SetSwapInterval(v);
    LOG_INFO(Core, "[tri] triSetVsync {}", v);
    return GameValue("OK");
}
/// triTextInputActive - whether SDL's text-input/IME session is currently armed.
GameValue TriTextInputActive(const GameState* /*state*/)
{
    return GameValue((GEngine && GEngine->IsTextInputActive()) ? 1.0f : 0.0f);
}

/// triPerfStats — frame-phase profiler rolling stats as a machine-readable
/// string: "fps=F frame=avg/p95/max setup=avg/p95 draw=... calls=N frames=N",
/// then " || " and the frame-cost counters averaged over the same window
/// (Graphics/Core/PerfCounters.hpp: instanced runs, hill culling, the CPU of
/// LOD selection and occlusion, uniform-buffer uploads).
GameValue TriPerfStats(const GameState* /*state*/, GameValuePar /*arg*/)
{
    Dev::FrameProfiler& perf = Dev::GFrameProfiler();
    if (perf.FrameCount() == 0)
        return GameValue("FAIL:no_frames");
    const auto total = perf.TotalStats();
    const auto draw = perf.DrawStats();
    char buf[1400];
    int off = snprintf(buf, sizeof(buf), "fps=%.1f frame=%.2f/%.2f/%.2f setup=%.2f/%.2f draw=%.2f/%.2f", perf.AvgFps(),
                       total.avgMs, total.p95Ms, total.maxMs, perf.Stats(Dev::FrameProfiler::PhaseSetup).avgMs,
                       perf.Stats(Dev::FrameProfiler::PhaseSetup).p95Ms, draw.avgMs, draw.p95Ms);
    for (int p = Dev::FrameProfiler::PhaseHud; p < Dev::FrameProfiler::PhaseCount; p++)
    {
        const auto s = perf.Stats(static_cast<Dev::FrameProfiler::Phase>(p));
        off +=
            snprintf(buf + off, sizeof(buf) - off, " %s=%.2f/%.2f", Dev::FrameProfiler::PhaseName(p), s.avgMs, s.p95Ms);
    }
    off += snprintf(buf + off, sizeof(buf) - off, " calls=%.0f frames=%d", perf.AvgDrawCalls(), perf.FrameCount());
    for (int p = Dev::FrameProfiler::PhaseDrawFirst; p <= Dev::FrameProfiler::PhaseDrawLast; p++)
    {
        const auto s = perf.Stats(static_cast<Dev::FrameProfiler::Phase>(p));
        off +=
            snprintf(buf + off, sizeof(buf) - off, " %s=%.2f/%.2f", Dev::FrameProfiler::PhaseName(p), s.avgMs, s.p95Ms);
    }
    snprintf(buf + off, sizeof(buf) - off, " || %s", Poseidon::perf::GPerfCounters().Summary().c_str());
    LOG_INFO(Core, "[tri] triPerfStats {}", buf);
    return GameValue(buf);
}

/// triPerfReset: clear the frame-profiler ring (start a fresh measurement
/// window) and the frame-cost counters' window with it.
GameValue TriPerfReset(const GameState* /*state*/, GameValuePar /*arg*/)
{
    Dev::GFrameProfiler().Reset();
    Poseidon::perf::GPerfCounters().ResetWindow();
    return GameValue("OK");
}

/// triPinObjectDetail <factor>: hold the object detail (the Scene LOD width)
/// for A/B captures. 0 = adaptive, the stock choice from the measured frame
/// time, which refuses to refine for five seconds after it last coarsened
/// (Scene::AdjustComplexity), so two shots of one view can differ by
/// thousands of draws. >= 1 pins the width at that multiple of the finest the
/// quality setting allows (1 = finest, 16 = coarsest). Returns "OK:<factor>"
/// or "FAIL:no scene".
GameValue TriPinObjectDetail(const GameState* /*state*/, GameValuePar arg)
{
    if (!GScene)
        return GameValue("FAIL:no scene");
    GScene->PinObjectDetail(static_cast<float>(static_cast<GameScalarType>(arg)));
    char buf[32];
    snprintf(buf, sizeof(buf), "OK:%g", GScene->GetObjectDetailPin());
    LOG_INFO(Core, "[tri] triPinObjectDetail {}", buf + 3);
    return GameValue(buf);
}

// Draw calls of the last finished frame (the counter World::Simulate hands the
// frame profiler), or -1 before the first one.
static int LastFrameDrawCalls()
{
    const Dev::FrameProfiler& perf = Dev::GFrameProfiler();
    return perf.FrameCount() > 0 ? perf.Frame(0).drawCalls : -1;
}

static const char* HorizonMapState()
{
    if (!GEngine || !GEngine->WantsTerrainHorizonMap())
        return "off";
    return TerrainLightingPending() ? "pending" : "ready";
}

/// triSceneStats: the last frame's scene state for capture logs, as fields
/// that splice into a "key=value;..." line: "draws=<GL draw calls>;objects=<
/// objects with a visible LOD>;culled=<of those, hidden by the hill cull>;
/// lights=<light slots>;lod=<Scene LOD width>;pin=<triPinObjectDetail factor,
/// 0 = adaptive>;horizon=<off, pending or ready>" (horizon: the remastered
/// terrain horizon map build). The two lighting models can issue slightly
/// different draw calls for the same objects; the object count is the one to
/// compare across them, and it counts the objects the hill cull hid (so it
/// compares across the hillCull switch too). With drawGrouping off, any light
/// slot (a street lamp that has once been on keeps its slot) turns instancing
/// off for the whole scene (Pass1), which multiplies the draw calls for the
/// same objects. Then the last closed frame's geometry counters
/// (Graphics/Core/PerfCounters.hpp): ";tris=<triangles>;lodsw=<objects that
/// switched draw level>;lodhist=<draws at level 0>/.../<level 7 or coarser>"
/// (0 until the scene counts them).
GameValue TriSceneStats(const GameState* /*state*/)
{
    const Poseidon::perf::FrameCounters& c = Poseidon::perf::GPerfCounters().Last();
    char buf[400];
    snprintf(buf, sizeof(buf),
             "draws=%d;objects=%d;culled=%d;lights=%d;lod=%g;pin=%g;horizon=%s;tris=%d;lodsw=%d;"
             "lodhist=%d/%d/%d/%d/%d/%d/%d/%d",
             LastFrameDrawCalls(), GScene ? GScene->DrawnObjectCount() : -1,
             GScene ? GScene->HillHiddenObjectCount() : -1, GScene ? GScene->NLights() : -1,
             GScene ? GScene->GetLodInvWidth() : 0.0f, GScene ? GScene->GetObjectDetailPin() : 0.0f, HorizonMapState(),
             c.tris, c.lodSwitches, c.lodHist0, c.lodHist1, c.lodHist2, c.lodHist3, c.lodHist4, c.lodHist5, c.lodHist6,
             c.lodHist7);
    return GameValue(buf);
}

/// triSettleScene [maxFrames, stableFrames, tolerancePct]: run frames, as
/// triSimFrames does, until the view has finished loading: the last
/// stableFrames frames (default 30) drew draw-call counts within tolerancePct
/// percent of each other (default 2), at one object LOD width, with no terrain
/// horizon map build and no sky table build (the atmosphere tables) in flight.
/// The per-frame texture upload budget is lifted
/// on these frames, so textures in view are not held back at a coarser mip and
/// do not sharpen over the next second. At most maxFrames (default 300, up to 600).
/// Pin the object detail first (triPinObjectDetail): an adaptive detail can
/// hold a coarse LOD steady for five seconds. Returns "OK:<frames run>" or
/// "UNSETTLED:<frames run>" (never FAIL, so a busy view still gets its shot);
/// the details go to the log.
GameValue TriSettleScene(const GameState* /*state*/, GameValuePar arg)
{
    if (arg.GetType() != GameArray)
        return GameValue("FAIL:expected [maxFrames, stableFrames, tolerancePct]");
    if (!GEngine)
        return GameValue("FAIL:no engine");
    const GameArrayType& a = arg;
    auto num = [&a](int i, float fallback)
    { return a.Size() > i ? static_cast<float>(static_cast<GameScalarType>(a[i])) : fallback; };
    const int maxFrames = std::clamp(toInt(num(0, 300.0f)), 1, 600);
    const int window = std::clamp(toInt(num(1, 30.0f)), 1, maxFrames);
    Dev::SceneSettle settle(window, num(2, 2.0f) * 0.01f);
    while (settle.Frames() < maxFrames && !settle.Settled())
    {
        // 2: TextBank StartFrame spends one, leaving the lift on for this frame only.
        if (GEngine->TextBank())
            GEngine->TextBank()->BoostLoadBudget(2);
        const uint32_t frameBefore = GEngine->GetFrameCounter();
        Poseidon::AppIdle();
        if (!GEngine)
            return GameValue("FAIL:no engine");
        const bool rendered = GEngine->GetFrameCounter() != frameBefore;
        const int draws = LastFrameDrawCalls();
        settle.Add(draws, GScene ? GScene->GetLodInvWidth() : 0.0f,
                   !rendered || draws < 0 || TerrainLightingPending() || GEngine->RemasterSkyPending());
    }
    const bool ok = settle.Settled();
    LOG_INFO(Core,
             "[tri] triSettleScene: {} after {} frames (draws {}..{} over the last {}, lod {}, pin {}, horizon {})",
             ok ? "settled" : "NOT settled", settle.Frames(), settle.MinDraws(), settle.MaxDraws(), window,
             GScene ? GScene->GetLodInvWidth() : 0.0f, GScene ? GScene->GetObjectDetailPin() : 0.0f, HorizonMapState());
    char buf[48];
    snprintf(buf, sizeof(buf), "%s:%d", ok ? "OK" : "UNSETTLED", settle.Frames());
    return GameValue(buf);
}

/// triSetMsaa <0|2|4|8> — MSAA sample count on the frame target (0 = off).
/// Applied at the next frame boundary. Returns "OK".
GameValue TriSetMsaa(const GameState* /*state*/, GameValuePar arg)
{
    const int samples = toInt(static_cast<float>(arg));
    if (GEngine)
        GEngine->SetMsaaSamples(samples);
    LOG_INFO(Core, "[tri] triSetMsaa {}", samples);
    return GameValue("OK");
}

/// triSetRenderScale <1.0..2.0> — SSAA render scale (1 = off). Applied at the
/// next frame boundary. Returns "OK".
GameValue TriSetRenderScale(const GameState* /*state*/, GameValuePar arg)
{
    const float scale = static_cast<float>(arg);
    if (GEngine)
        GEngine->SetRenderScale(scale);
    LOG_INFO(Core, "[tri] triSetRenderScale {}", scale);
    return GameValue("OK");
}

/// triSetLighting "<setting>": remastered lighting for scripted A/B captures.
/// Mode words put the whole tuning back to a known state, so the knobs of one
/// variant never leak into the next: "classic" is the original look,
/// "remastered" the shipped defaults with every feature switch on, and
/// "baseline" the remastered look with every feature switch off (the look of
/// the graphics-remaster branch cut). Remastered and baseline also turn the
/// shadow maps on, classic off, as the Options row does. "key=value" sets one
/// key of the registry (Graphics/Remaster/FeatureSwitches.hpp): the knobs
/// exposure, sun, sky, bounce, warmth, saturation, specular, localLights,
/// moonlight, terrainShadows, terrainOcclusion, cloudShadows, shadowSoftness,
/// ao, bloom, shafts, post (0/1), debug (0..5), gates (0/1), every feature
/// switch (taa, combatLights, ...; 0 off, 1 on) and the sub-knobs of the
/// features that have landed (taaSharpen, taaMipBias, taaAlpha, atmoHue,
/// atmoSat, atmoHaze). Comma-separated items apply in order, all or none:
/// "remastered,taa=0" is the shipped look with one feature off. Returns "OK",
/// or "FAIL:<why>" with nothing applied.
GameValue TriSetLighting(const GameState* /*state*/, GameValuePar arg)
{
    GameStringType text = static_cast<GameStringType>(arg);
    const std::string setting = (const char*)text ? (const char*)text : "";
    if (!GEngine)
        return GameValue("FAIL:no engine");
    remaster::LightingTuning t = GEngine->GetLightingTuning();
    bool modeSet = false;
    const std::string why = remaster::ApplyLightingSetting(t, setting, modeSet);
    if (!why.empty())
        return GameValue(("FAIL:" + why).c_str());
    GEngine->SetLightingTuning(t);
    if (modeSet)
        GEngine->SetShadowMapsEnabled(GEngine->LightingRemasterActive());
    LOG_INFO(Core, "[tri] triSetLighting {}", setting);
    if (modeSet && t.remastered != GEngine->LightingRemasterActive())
        return GameValue("FAIL:remastered shaders unavailable");
    return GameValue("OK");
}

/// triFeatureState: the feature switches and their frame gates as one line for
/// capture logs (remaster::FeatureStateString): "mode=.. gates=.. computed=..
/// frame=.. sun=.. night=.. sky=.. rain=.. fog=.. lights=.. landed=n/26 |
/// <key>=<value>:<on|off>[@<scale>]:<reason>[:inert] ...". The gates are the
/// ones the backend computed at the last world pass; computed=0 means no world
/// pass has run (or the backend has no gates). Never contains ';'.
GameValue TriFeatureState(const GameState* /*state*/)
{
    if (!GEngine)
        return GameValue("FAIL:no engine");
    remaster::FeatureGates gates;
    GEngine->GetFeatureGates(gates);
    return GameValue(remaster::FeatureStateString(GEngine->GetLightingTuning(), gates).c_str());
}

/// triFogSight [[east, north, aboveGround], [east, north, aboveGround]]: AI
/// sight's air between two points (Graphics/Remaster/VolumetricFog.hpp, AI
/// sight) next to the air the renderer's fog drew this frame, for probes that
/// check the two agree part for part: "ai=<0|1, the medium replaces the
/// classic fog> Tai=<AI's transmittance, 1 when ai=0> drawn=<0|1>
/// Tdrawn=<the same line through the drawn medium> Tview=<the drawn view
/// from the first point> classic=<the classic tactical fog's visibility>
/// aiVis=<the fog share CalcVisibility takes: Tai, or classic when ai=0>",
/// then each part of AI's and of the drawn medium (haze, weather, dust,
/// ground, mist; 1/m) and map=<n>. Never contains ';'.
GameValue TriFogSight(const GameState* /*state*/, GameValuePar arg)
{
    if (arg.GetType() != GameArray)
        return GameValue("FAIL:expected [[e, n, agl], [e, n, agl]]");
    const GameArrayType& a = arg;
    if (a.Size() < 2 || a[0].GetType() != GameArray || a[1].GetType() != GameArray)
        return GameValue("FAIL:expected [[e, n, agl], [e, n, agl]]");
    float p[2][3];
    for (int k = 0; k < 2; ++k)
    {
        const GameArrayType& v = a[k];
        if (v.Size() < 3)
            return GameValue("FAIL:a point needs [e, n, agl]");
        const float e = static_cast<GameScalarType>(v[0]);
        const float n = static_cast<GameScalarType>(v[1]);
        const float agl = static_cast<GameScalarType>(v[2]);
        const float ground = GLandscape ? GLandscape->SurfaceY(e, n) : 0.0f;
        p[k][0] = e;
        p[k][1] = ground + agl;
        p[k][2] = n;
    }
    const std::shared_ptr<const remaster::FogSightSnapshot> sight = remaster::FogSightNow();
    const bool volumetric = sight && sight->volumetric;
    const float ai = sight ? remaster::FogSightTransmittance(*sight, p[0], p[1]) : 1.0f;
    if (sight)
        Poseidon::perf::CountFogSight(Poseidon::perf::GPerfCounters().Frame(), Poseidon::perf::FogSightCaller::Script);
    const std::shared_ptr<const remaster::FogSightMap> map = sight ? sight->map : nullptr;
    remaster::FogMedium drawnMedium;
    const bool drawn = remaster::GetDrawnFogMedium(drawnMedium);
    const float tDrawn = drawn && map ? remaster::FogSightTransmittanceThrough(drawnMedium, *map, p[0], p[1]) : 1.0f;
    const float tView = drawn && map ? remaster::FogSeenTransmittanceFrom(drawnMedium, *map, p[0], p[1]) : 1.0f;
    const float dx = p[1][0] - p[0][0], dy = p[1][1] - p[0][1], dz = p[1][2] - p[0][2];
    const float classic = GScene ? 1.0f - GScene->TacticalFog8(dx * dx + dy * dy + dz * dz) * (1.0f / 255.0f) : 1.0f;
    const remaster::FogMedium m = sight ? sight->medium : remaster::FogMedium{};
    const remaster::FogMedium d = drawn ? drawnMedium : remaster::FogMedium{};
    char buf[768];
    snprintf(buf, sizeof(buf),
             "ai=%d Tai=%.4f drawn=%d Tdrawn=%.4f Tview=%.4f classic=%.4f aiVis=%.4f hazeAi=%.3e weatherAi=%.3e "
             "dustAi=%.3e groundAi=%.3e mistAi=%.3e hazeDrawn=%.3e weatherDrawn=%.3e dustDrawn=%.3e "
             "groundDrawn=%.3e mistDrawn=%.3e map=%d",
             volumetric ? 1 : 0, ai, drawn ? 1 : 0, tDrawn, tView, classic, volumetric ? ai : classic, m.hazeSigma,
             m.weatherSigma, m.dustSigma, m.groundSigma, m.mistSigma, d.hazeSigma, d.weatherSigma, d.dustSigma,
             d.groundSigma, d.mistSigma, map ? map->size : 0);
    return GameValue(buf);
}

/// triAiSight [observer, target]: the observer's real AI visibility of the
/// target (EntityAI::CalcVisibility with line of sight assumed, the call
/// target tracking makes) next to its parts: the classic tactical fog's
/// visibility, the size term, AI sight's air between the observer's eye and
/// the target's aim (FogSightTransmittance; it replaces the classic fog when
/// ai=1) and the same line through the medium the renderer's fog drew this
/// frame. "vis=<CalcVisibility> ai=<0|1> classic=<..> size=<..> Tai=<..>
/// drawn=<0|1> Tdrawn=<..> dist=<m> fogAi=<vis / size, the fog share AI
/// took, the fire's smoke in it> smoke=<the fire's smoke transmittance on the
/// same line, firespread::SmokeSight>". Never contains ';'.
GameValue TriAiSight(const GameState* /*state*/, GameValuePar arg)
{
    if (arg.GetType() != GameArray)
        return GameValue("FAIL:expected [observer, target]");
    const GameArrayType& a = arg;
    if (a.Size() < 2)
        return GameValue("FAIL:expected [observer, target]");
    EntityAI* observer = dyn_cast<EntityAI>(GetObject(a[0]));
    EntityAI* target = dyn_cast<EntityAI>(GetObject(a[1]));
    if (!observer || !target)
        return GameValue("FAIL:both must be vehicles or men");
    const Vector3 eye = observer->CameraPosition();
    const Vector3 aim = target->AimingPosition();
    const float dist2 = (aim - eye).SquareSize();
    const float vis = observer->CalcVisibility(target, dist2, nullptr, true);
    const float classic = GScene ? 1.0f - GScene->TacticalFog8(dist2) * (1.0f / 255.0f) : 1.0f;
    float size = dist2 > 0.0f ? target->GetRadius() * 5000.0f / dist2 : 100.0f;
    size = std::min(size, 40.0f);
    const float from[3] = {eye.X(), eye.Y(), eye.Z()};
    const float to[3] = {aim.X(), aim.Y(), aim.Z()};
    const std::shared_ptr<const remaster::FogSightSnapshot> sight = remaster::FogSightNow();
    const bool volumetric = sight && sight->volumetric;
    const float tAi = sight ? remaster::FogSightTransmittance(*sight, from, to) : 1.0f;
    if (sight)
        Poseidon::perf::CountFogSight(Poseidon::perf::GPerfCounters().Frame(), Poseidon::perf::FogSightCaller::Script);
    const std::shared_ptr<const remaster::FogSightMap> map = sight ? sight->map : nullptr;
    remaster::FogMedium drawnMedium;
    const bool drawn = remaster::GetDrawnFogMedium(drawnMedium);
    const float tDrawn = drawn && map ? remaster::FogSightTransmittanceThrough(drawnMedium, *map, from, to) : 1.0f;
    const float smoke = firespread::SmokeSight(eye, aim);
    char buf[320];
    snprintf(buf, sizeof(buf),
             "vis=%.5f ai=%d classic=%.4f size=%.4f Tai=%.4f drawn=%d Tdrawn=%.4f dist=%.0f fogAi=%.4f smoke=%.4f", vis,
             volumetric ? 1 : 0, classic, size, tAi, drawn ? 1 : 0, tDrawn, std::sqrt(dist2),
             size > 0.0f ? vis / size : 0.0f, smoke);
    return GameValue(buf);
}

/// triSkyTableCheck <texels>: the remastered sky table (feature switch
/// atmosphere) read back from the GPU and compared with its CPU mirror
/// (Graphics/Remaster/Atmosphere.hpp): regions 0 and 1 against SkyViewTexel at
/// about <texels> texels each, region 2 against SkyViewRowMean of the GPU's
/// own regions 0 and 1 on every row. Returns "OK:..." or "FAIL:..." with the
/// largest relative error of each region and where it is; "FAIL:no sky-view
/// table ..." before the first build (the switch off, the gate off, or no sky
/// drawn yet).
GameValue TriSkyTableCheck(const GameState* /*state*/, GameValuePar arg)
{
    if (!GEngine)
        return GameValue("FAIL:no engine");
    const int texels = std::max(16, toInt(static_cast<float>(arg)));
    const std::string res = GEngine->RemasterSkyCheck(texels);
    LOG_INFO(Core, "[tri] triSkyTableCheck {}", res);
    return GameValue(res.c_str());
}

/// triCanopyCheck <texels>: the canopy's sun-visibility map (feature switch
/// canopyShadows, the long tree shadows) read back from the GPU and compared
/// with its CPU mirror (Graphics/Remaster/Canopy.hpp CanopySunAt) at about
/// <texels> texels spread over the map. Returns "OK:..." or "FAIL:..." with the
/// largest error of each stored channel and of what a receiver reads; "FAIL:no
/// sun-visibility map ..." before the first build (the switch or its gate off,
/// or no canopy yet).
GameValue TriCanopyCheck(const GameState* /*state*/, GameValuePar arg)
{
    if (!GEngine)
        return GameValue("FAIL:no engine");
    const int texels = std::max(16, toInt(static_cast<float>(arg)));
    const std::string res = GEngine->RemasterCanopyCheck(texels);
    LOG_INFO(Core, "[tri] triCanopyCheck {}", res);
    return GameValue(res.c_str());
}

/// triPinCloudDrift [x, z] or [x, z, sky]: hold the clouds still for captures
/// until released: the remastered cloud-shadow field at drift offset x, z
/// (metres) and the sky dome clouds at `sky` (Landscape::CloudsPosition; where
/// they are when left out). [] releases both, and they move on from where they
/// are. Both move by integration (the shadow field with the wind every frame,
/// the sky clouds with the simulation step), so re-pinning the sim clock
/// (triSetSimTime) alone does not put them back: A/B pairs and paired off
/// and on passes pin them to see the same clouds and cloud shadows. Returns
/// "OK:pinned <x> <z> sky <pos>", "OK:released <x> <z> sky <pos>" or
/// "FAIL:<why>".
GameValue TriPinCloudDrift(const GameState* /*state*/, GameValuePar arg)
{
    if (!GEngine)
        return GameValue("FAIL:no engine");
    if (arg.GetType() != GameArray)
        return GameValue("FAIL:expected [x, z], [x, z, sky] or []");
    const GameArrayType& a = arg;
    if (a.Size() != 0 && a.Size() != 2 && a.Size() != 3)
        return GameValue("FAIL:expected [x, z], [x, z, sky] or []");
    const bool pin = a.Size() >= 2;
    float x = 0.0f, z = 0.0f;
    if (pin)
    {
        x = static_cast<float>(static_cast<GameScalarType>(a[0]));
        z = static_cast<float>(static_cast<GameScalarType>(a[1]));
    }
    else
    {
        GEngine->GetCloudDrift(x, z);
    }
    float nowX = 0.0f, nowZ = 0.0f;
    if (!GEngine->GetCloudDrift(nowX, nowZ))
        return GameValue("FAIL:no cloud field in this backend");
    GEngine->PinCloudDrift(pin, x, z);
    GEngine->GetCloudDrift(nowX, nowZ);
    float sky = -1.0f;
    if (Landscape* land = GScene ? GScene->GetLandscape() : nullptr)
    {
        const float skyPos =
            a.Size() == 3 ? static_cast<float>(static_cast<GameScalarType>(a[2])) : land->CloudsPosition();
        land->HoldClouds(pin, skyPos);
        sky = land->CloudsPosition();
    }
    char buf[128];
    snprintf(buf, sizeof(buf), "OK:%s %.2f %.2f sky %.3f", pin ? "pinned" : "released", nowX, nowZ, sky);
    LOG_INFO(Core, "[tri] triPinCloudDrift {}", buf + 3);
    return GameValue(buf);
}

/// triGpuTimes <on>: GPU timestamp timing for cost checks. It returns the
/// summary of the window so far, e.g. "frame 6.12 ms | world 4.80 (shadow
/// 0.62) | post 0.71: ao 0.30 bloom 0.21 shafts 0.05 composite 0.15", then
/// applies <on>: true turns timing on, or, when it is already on, starts a new
/// window (the averages, the minimum and the triGpuRing records restart, and
/// the frames still in flight are dropped); false turns it off. So one call
/// both reads a window and starts the next, and "false then true" still
/// restarts it as before. Results trail the frame by a few frames: enable,
/// wait a second, then read (read triGpuRing before this call).
GameValue TriGpuTimes(const GameState* /*state*/, GameValuePar arg)
{
    if (!GEngine)
        return GameValue("FAIL:no engine");
    const bool on = static_cast<bool>(arg);
    const std::string summary = GEngine->GpuTimingSummary();
    GEngine->SetGpuTimingEnabled(on);
    return GameValue(summary.c_str());
}

/// triEnableShadowMaps — turn on the durable shadow-map (depth-buffer) path. Off
/// by default; tests / the player enable it so the new shadows supersede the
/// projected ones. Returns "OK".
GameValue TriEnableShadowMaps(const GameState* /*state*/)
{
    if (GEngine)
        GEngine->SetShadowMapsEnabled(true);
    LOG_INFO(Core, "[tri] triEnableShadowMaps");
    return GameValue("OK");
}

/// triShadowSceneDump "path" — write the current frame's shadow depth map (the
/// live scene rendered from the sun) to a PNG for eyeballing. "OK:path"/"FAIL:..".
GameValue TriShadowSceneDump(const GameState* /*state*/, GameValuePar arg)
{
    GameStringType label = static_cast<GameStringType>(arg);
    const char* lbl = (const char*)label;
    if (!GEngine || !lbl || !lbl[0])
        return GameValue("FAIL:bad args");
    auto dir = GetTriOutputDir();
    std::filesystem::create_directories(dir);
    std::string path = dir + "/" + lbl + ".png";
    if (!GEngine->DumpShadowMap(path.c_str()))
        return GameValue("FAIL:no shadow map (enabled? casters in view?)");
    LOG_INFO(Core, "[tri] triShadowSceneDump: {}", path.c_str());
    return GameValue((std::string("OK:") + path).c_str());
}
