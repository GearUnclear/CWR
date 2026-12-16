#pragma once

namespace Poseidon
{
// Turns the held Move up / Move down actions into one stance change per press.
// Those actions toggle (crouch <-> stand, prone <-> stand), so acting on the
// held level would flip the stance again after every finished transition.
//
// A press stays requested until the caller reports it as taken. A key pressed
// while the soldier cannot change stance yet is therefore not lost.
struct StanceKeyState
{
    enum Request
    {
        None,
        Up,
        Down
    };

    bool upNeedsRelease = false;
    bool downNeedsRelease = false;
    unsigned inputEpoch = 0;

    // `epoch` changes with the input context and the game focus. A key that is
    // already down at that moment has to be released before it counts again.
    Request Advance(float up, float down, unsigned epoch)
    {
        const bool upHeld = up > 0.1f;
        const bool downHeld = down > 0.1f;
        if (inputEpoch != epoch)
        {
            inputEpoch = epoch;
            upNeedsRelease = downNeedsRelease = true;
        }
        if (!upHeld)
            upNeedsRelease = false;
        if (!downHeld)
            downNeedsRelease = false;
        if (upHeld && !upNeedsRelease)
            return Up;
        if (downHeld && !downNeedsRelease)
            return Down;
        return None;
    }

    void Taken(Request request)
    {
        if (request == Up)
            upNeedsRelease = true;
        else if (request == Down)
            downNeedsRelease = true;
    }
};
} // namespace Poseidon
