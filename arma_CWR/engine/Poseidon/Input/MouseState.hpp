#pragma once

#include <Poseidon/Input/InputDeviceConstants.hpp>
#include <Poseidon/Input/MouseTuning.hpp>
#include <Poseidon/Foundation/Common/Win.h>
#include <Poseidon/Foundation/Time/Time.hpp>

namespace Poseidon
{

// Per-device mouse state — owns all mouse fields, buffer, and processing.
// Cursor position and aim delta are NOT owned here — they're shared across
// mouse and gamepad (both contribute). Passed to Update() as CursorAccum&.
struct MouseState
{
    // Button state (analog pressure 0..1 for each button)
    float buttons[N_MOUSE_BUTTONS] = {};
    bool buttonsToDo[N_MOUSE_BUTTONS] = {};
    bool buttonsDoubleToDo[N_MOUSE_BUTTONS] = {};
    bool buttonsDoubleActive[N_MOUSE_BUTTONS] = {};
    // Tap edge: true on the frame a button is RELEASED after a press shorter
    // than tapWindowMs (strict <; 0 disables taps).  Cleared every Update().
    bool buttonsTapToDo[N_MOUSE_BUTTONS] = {};
    int tapWindowMs = kDefaultTapWindowMs;

    // Per-frame motion delta (sensitivity pre-applied)
    float deltaX = 0, deltaY = 0, deltaZ = 0;

    // Raw delta before sensitivity scaling (useful for mode-specific sensitivity)
    float rawDeltaX = 0, rawDeltaY = 0;

    // Convenience button booleans
    bool left = false, right = false, middle = false;
    bool leftToDo = false, rightToDo = false, middleToDo = false;
    bool doubleClickToDo = false;

    // Sensitivity
    float sensitivityX = 1.0f;
    float sensitivityY = 1.0f;

    // Reference aspect ratio (4:3) the cursor scales were tuned for
    static constexpr float kBaseAspectRatio = 4.0f / 3.0f;

    // Config
    bool reverseY = false;
    bool buttonsReversed = false;

    // Live feel tuning (DPI normalize, smoothing, accel, menu cursor scale,
    // master baseScale).  Defaults reproduce classic behavior exactly.
    MouseTuning tuning;

    // Activity timestamps
    Foundation::UITime cursorLastActive = UITIME_MIN;
    Foundation::UITime turnLastActive = UITIME_MIN;

    // Buffering (called from the SDL event thread)

    // timestampMs is the SDL event time in ms (SDL_GetTicks epoch), so a slow
    // frame cannot change how long a press lasted.  It only feeds the tap
    // window and is not comparable to GlobalTickCount() or Glob.uiTime.
    void BufferButton(int btn, bool down, DWORD timestampMs = 0);
    void BufferMotion(float dx, float dy);
    void BufferWheel(float dy);
    void DiscardBuffered();

    // Cursor clamping rectangle (aspect-corrected screen bounds)
    struct CursorClamp
    {
        float minX, maxX, minY, maxY;
    };

    // Shared cursor + aim accumulator — both mouse and gamepad write here.
    struct CursorAccum
    {
        float cursorX = 0, cursorY = 0;
        float aimDeltaX = 0, aimDeltaY = 0, aimDeltaZ = 0;
    };

    // Process buffered input into state. Writes cursor/aim to shared accumulator.
    // Returns true if mouse turn was active AND lookAround was enabled
    // (caller should mark keyboard turn active in that case — cross-device concern).
    // `currentTime` (uiTime epoch) is only used for double-click windows and the
    // activity timestamps.  `dtSec` is the real wall-clock frame delta (from a monotonic
    // clock) that meters the FPS-independent smoothing low-pass; pass a monotonic-clock
    // measurement.  Out-of-band values (<= 0 first-frame sentinel, or > kSmoothDtMax after
    // a hitch) fall back to the raw per-frame retention.  The per-frame crosshair-travel
    // safety clamp is dt-free and always applied.
    // cursorAspectRatio scales the 2D cursor (its coordinates are relative to
    // the HUD region); aimAspectRatio scales the 3D aim (uses the full window).
    // These aspect ratios differ only when the HUD width limit shrinks the UI on
    // a wide screen.
    bool Update(CursorAccum& cursor, int gameFocusLost, bool lookAroundEnabled, Foundation::UITime currentTime,
                const CursorClamp* clamp, float dtSec = -1.0f, float cursorAspectRatio = kBaseAspectRatio,
                float aimAspectRatio = kBaseAspectRatio);

    // Flush buffered input and reset per-frame deltas.
    void FlushAndReset();

    // Test-only: inject relative motion into the per-frame buffer.
    // Update() then reads it like any other SDL motion event would.
    // Production code does not call this; the tri integration tests
    // use it to drive viewer controls without an SDL window.
    void TestInjectMotion(float dx, float dy)
    {
        bufDeltaX_ += dx;
        bufDeltaY_ += dy;
    }

    // Test-only: hold a mouse button down (or release) without going
    // through the SDL event buffer.  Writes both `buttons[btn]` (the
    // backing state Update() reads) and the `left/right/middle`
    // convenience flags so triMouseLeft / triMouseRight / triMouseMid
    // survive the next frame's Update() copy-back.
    void TestSetButton(int btn, bool down)
    {
        if (btn >= 0 && btn < N_MOUSE_BUTTONS)
            buttons[btn] = down ? 1.0f : 0.0f;
        if (btn == 0)
            left = down;
        else if (btn == 1)
            right = down;
        else if (btn == 2)
            middle = down;
    }

  private:
    static constexpr int kButtonBufferSize = 16;
    static constexpr int kDoubleClickWindowMs = 400;
    // The original game assumes a 4:3 aspect ratio for mouse input, with default scales of X / 200 and Y / 150.
    // To maintain roughly the same speed while adjusting for the actual aspect ratio, we keep the Y scale fixed
    // and derive the X scale from it and the aspect ratios passed to Update() (see Update for the cursor/aim split).
    static constexpr float kCursorScaleY = 1.0f / 150.0f;
    // Constant per-frame safety clamp on crosshair travel (Bohemia 3.01 baseline).
    // A FIXED per-frame bound, not scaled by dt, so a hitch cannot release the buffered
    // backlog as one turn and the ceiling never breathes with frame time.
    static constexpr float kCursorLimitX = 0.6f;
    static constexpr float kCursorLimitY = 0.4f;
    // FPS-independent input smoothing (the deadzone-0 jitter absorber).  tuning.smoothing
    // is the fraction retained per reference frame; kSmoothingRefFps re-bases it onto the
    // real frame dt so the filter time constant is identical at 60 or 240 FPS.  An
    // out-of-band dt (a hitch, or the first-frame sentinel) uses the raw per-frame retain.
    static constexpr float kSmoothingRefFps = 60.0f;
    static constexpr float kSmoothDtMax = 0.25f;
    static constexpr float kWheelToCursorScale = 0.01f;
    // Downstream game logic was written expecting mouse-wheel deltas in 120-units-per-notch
    // steps (the Windows WHEEL_DELTA convention). SDL3 reports 1.0 per notch; scale to match.
    static constexpr float kWheelUnitsPerNotch = 120.0f;
    static constexpr float kActivityThreshold = 0.001f;
    struct ButtonEvent
    {
        int btn;
        bool down;
        DWORD timestampMs;
    };
    ButtonEvent btnBuffer_[kButtonBufferSize] = {};
    int btnCount_ = 0;
    int buttonLastPressedMs_[N_MOUSE_BUTTONS] = {};
    // Tap tracking: press tick (SDL event time) plus an explicit "press
    // seen through the event buffer" flag.  The flag, not a magic timestamp,
    // marks the press because 0 is a legitimate timestamp.  TestSetButton never
    // sets it, so an injected hold cannot tap.
    DWORD buttonPressTickMs_[N_MOUSE_BUTTONS] = {};
    bool buttonPressTracked_[N_MOUSE_BUTTONS] = {};
    float bufDeltaX_ = 0, bufDeltaY_ = 0;
    float bufWheel_ = 0;
    // Smoothing low-pass state (only used when tuning.smoothing > 0).
    float smoothX_ = 0, smoothY_ = 0;
};
} // namespace Poseidon
