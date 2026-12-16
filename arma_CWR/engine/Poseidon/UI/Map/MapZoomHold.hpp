#pragma once

// Timing of the held map zoom actions (UAMapZoomIn / UAMapZoomOut).
//
// CStaticMap::OnDraw polls the actions and zooms by the UI time passed since
// its previous draw. UI time also runs while the map is not drawn, so a map
// that comes back with the action already held must not turn the whole gap into
// one zoom step: it starts the hold afresh instead.

#include <Poseidon/Foundation/Time/Time.hpp>

namespace Poseidon
{

class MapZoomHold
{
  public:
    // UI time advances by at most 0.3 s per frame (the game loop caps the frame
    // time), so a longer step means draws were skipped. The margin keeps zoom
    // working on a machine that runs at that cap.
    static constexpr float MaxDrawStep = 0.35f;
    // the zoom runs at half speed for this long after the action is pressed
    static constexpr float SoftStart = 0.5f;

    // call on every draw with no zoom action held
    void Release(const Foundation::UITime& now)
    {
        _start = now;
        _last = now;
    }

    // call on every draw with a zoom action held; returns the zoom time to
    // apply in this draw
    float Step(const Foundation::UITime& now)
    {
        float dt = now - _last;
        if (dt < 0 || dt > MaxDrawStep) // negative: UI time restarts at 0 with a new game state
        {
            Release(now);
            return 0;
        }
        _last = now;
        return now - _start < SoftStart ? 0.5f * dt : dt;
    }

  private:
    Foundation::UITime _start;
    Foundation::UITime _last;
};

} // namespace Poseidon
