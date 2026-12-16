#include <Poseidon/Input/MouseState.hpp>
#include <cmath>
#include <Poseidon/Foundation/Common/FltOpts.hpp>
#include <Poseidon/Foundation/Time/Time.hpp>

namespace Poseidon
{

using Poseidon::Foundation::UITime;

void MouseState::BufferButton(int btn, bool down, DWORD timestampMs)
{
    if (btnCount_ >= kButtonBufferSize)
        return;
    btnBuffer_[btnCount_++] = {btn, down, timestampMs};
}

void MouseState::BufferMotion(float dx, float dy)
{
    bufDeltaX_ += dx;
    bufDeltaY_ += dy;
}

void MouseState::BufferWheel(float dy)
{
    bufWheel_ += dy * kWheelUnitsPerNotch;
}

void MouseState::DiscardBuffered()
{
    btnCount_ = 0;
    bufDeltaX_ = bufDeltaY_ = bufWheel_ = 0;
    smoothRateX_ = smoothRateY_ = 0;
}

bool MouseState::Update(CursorAccum& cursor, int gameFocusLost, bool lookAroundEnabled, UITime currentTime,
                        const CursorClamp* clamp, float dtSec, float cursorAspectRatio, float aimAspectRatio)
{
    // Reset per-frame edge state
    leftToDo = false;
    rightToDo = false;
    middleToDo = false;
    doubleClickToDo = false;

    for (int i = 0; i < N_MOUSE_BUTTONS; i++)
    {
        buttonsToDo[i] = false;
        buttonsDoubleToDo[i] = false;
        buttonsTapToDo[i] = false;
    }

    deltaX = 0;
    deltaY = 0;
    deltaZ = 0;
    rawDeltaX = 0;
    rawDeltaY = 0;

    // Process buffered button events
    for (int i = 0; i < btnCount_; i++)
    {
        int btn = btnBuffer_[i].btn;
        if (buttonsReversed && btn < 2)
            btn = 1 - btn;

        if (btn >= 0 && btn < N_MOUSE_BUTTONS)
        {
            if (btnBuffer_[i].down)
            {
                // A repeated down while held is not a new press. Keep the
                // original timestamp so a long hold cannot become a tap.
                if (buttons[btn] > 0.0f)
                    continue;
                buttons[btn] = true;
                buttonsToDo[btn] = true;
                const int nowMs = currentTime.toInt();
                if (buttonLastPressedMs_[btn] != 0 && nowMs - buttonLastPressedMs_[btn] <= kDoubleClickWindowMs)
                {
                    buttonsDoubleToDo[btn] = true;
                    buttonsDoubleActive[btn] = true;
                    doubleClickToDo = true;
                }
                buttonLastPressedMs_[btn] = nowMs;
                buttonPressTickMs_[btn] = btnBuffer_[i].timestampMs;
                buttonPressTracked_[btn] = true;
            }
            else
            {
                buttons[btn] = false;
                buttonsDoubleActive[btn] = false;
                if (buttonPressTracked_[btn])
                {
                    // Strict <, so tapWindowMs == 0 never taps.
                    const DWORD held = btnBuffer_[i].timestampMs - buttonPressTickMs_[btn];
                    if (tapWindowMs > 0 && held < static_cast<DWORD>(tapWindowMs))
                        buttonsTapToDo[btn] = true;
                    buttonPressTracked_[btn] = false;
                }
            }
        }
    }
    btnCount_ = 0;

    rawDeltaX = bufDeltaX_;
    rawDeltaY = bufDeltaY_;

    // Tuning pipeline, each stage a no-op at default tuning: smoothing → DPI → accel → sens·baseScale.
    float inX = bufDeltaX_;
    float inY = bufDeltaY_;

    // An out-of-band dt (first-frame/hitch sentinel) counts as one reference frame, which
    // also preserves the legacy per-frame contract for callers passing no dt.
    const float frameSec = (dtSec > 0.0f && dtSec <= kSmoothDtMax) ? dtSec : 1.0f / kSmoothingRefFps;
    if (tuning.smoothing > 0.0f)
    {
        // FPS-independent one-pole low-pass: the deadzone-0 jitter absorber.
        // tuning.smoothing is the fraction of the previous value RETAINED per reference
        // frame (kSmoothingRefFps).  Re-basing that retention onto the real frame dt keeps
        // the filter's time constant identical at any frame rate, so integer mouse-count
        // quantization (0/1/0/2 counts at high FPS) is smoothed the same at 60 or 240 FPS.
        //
        // It filters the RATE (counts per second), not the per-frame count sum.  The sum
        // grows with the frame time, so filtering it carries one frame's length into the
        // next: a steady pan wobbles when frame times vary, and the frames after a hitch
        // replay its large sum as a lurch.  At a constant frame time both forms are equal.
        const float alpha = 1.0f - std::pow(tuning.smoothing, frameSec * kSmoothingRefFps);
        smoothRateX_ += (inX / frameSec - smoothRateX_) * alpha;
        smoothRateY_ += (inY / frameSec - smoothRateY_) * alpha;
        inX = smoothRateX_ * frameSec;
        inY = smoothRateY_ * frameSec;
    }
    else
    {
        smoothRateX_ = inX / frameSec; // keep state coherent if smoothing is enabled later
        smoothRateY_ = inY / frameSec;
    }

    const float dpi = tuning.DpiFactor();

    if (tuning.acceleration && tuning.accelExponent > 1.0f)
    {
        const float speed = std::sqrt(inX * inX + inY * inY);
        const float mult = std::pow(1.0f + speed, tuning.accelExponent - 1.0f);
        inX *= mult;
        inY *= mult;
    }

    deltaX = inX * sensitivityX * tuning.baseScale * dpi;
    deltaY = inY * sensitivityY * tuning.baseScale * dpi;
    deltaZ = bufWheel_;
    bufDeltaX_ = bufDeltaY_ = bufWheel_ = 0;

    // Update convenience booleans
    left = buttons[0] > 0;
    right = buttons[1] > 0;
    middle = buttons[2] > 0;
    leftToDo = buttonsToDo[0];
    rightToDo = buttonsToDo[1];
    middleToDo = buttonsToDo[2];

    // Scale horizontal movement by aspect ratio so it feels consistent with
    // vertical. Aim and the cursor use different aspect ratios because they
    // measure width differently: aiming spans the full window, but the cursor's
    // coordinates are relative to the HUD region (even though it can move past
    // it), so it must use the HUD region's aspect ratio to stay uniform on both axes.
    float aimMoveX = deltaX * (kCursorScaleY / aimAspectRatio);
    float cursorMoveX = deltaX * (kCursorScaleY / cursorAspectRatio);
    float moveY = deltaY * kCursorScaleY;

    // Constant per-frame safety clamp (Bohemia 3.01 behavior).  This is a single-frame
    // spike guard, NOT a feel knob: everyday look is already frame-rate independent
    // because the move deltas are summed mouse counts (physical displacement, not a rate).
    // It must NOT scale with dt.  A per-second (dt-scaled) ceiling both breathes with
    // frame-time jitter (visible jitter) and lets one hitch frame release the whole
    // buffered backlog as a giant turn (over-spin); a fixed ceiling does neither and keeps
    // look 1:1.
    saturate(aimMoveX, -kCursorLimitX, +kCursorLimitX);
    saturate(cursorMoveX, -kCursorLimitX, +kCursorLimitX);
    saturate(moveY, -kCursorLimitY, +kCursorLimitY);

    if (gameFocusLost <= 0)
    {
        cursor.aimDeltaX += aimMoveX;
        if (reverseY)
            cursor.aimDeltaY -= moveY;
        else
            cursor.aimDeltaY += moveY;
    }
    // The menu cursor can be scaled independently of look (menuCursorScale 1.0
    // == classic: cursor and aim move together).
    cursor.cursorX += cursorMoveX * tuning.menuCursorScale;
    cursor.cursorY += moveY * tuning.menuCursorScale;

    cursor.aimDeltaZ += kWheelToCursorScale * deltaZ;

    if (clamp)
    {
        saturate(cursor.cursorX, clamp->minX, clamp->maxX);
        saturate(cursor.cursorY, clamp->minY, clamp->maxY);
    }

    // Activity detection
    bool turnActiveThisFrame = false;
    if ((left | right | middle) || deltaX != 0.0f || deltaY != 0.0f || deltaZ != 0.0f ||
        fabs(cursor.aimDeltaY) + fabs(cursor.aimDeltaX) > kActivityThreshold)
    {
        cursorLastActive = currentTime;
    }
    if (deltaX != 0.0f || deltaY != 0.0f || fabs(cursor.aimDeltaY) + fabs(cursor.aimDeltaX) > kActivityThreshold)
    {
        if (!lookAroundEnabled)
            turnLastActive = currentTime;
        else
            turnActiveThisFrame = true; // caller should mark keyboard turn active
    }

    return turnActiveThisFrame;
}

void MouseState::FlushAndReset()
{
    deltaX = 0;
    deltaY = 0;
    deltaZ = 0;
    rawDeltaX = 0;
    rawDeltaY = 0;
}
} // namespace Poseidon
