#pragma once

// Turns vsync off for the lifetime of the object, then puts the previous swap
// interval back.  Used around a blocking load: the loading screen presents
// frames from inside the load, so a vsync wait that the driver does not finish
// (display asleep, window hidden) would hold the whole load, not just one frame.
//
// Only the live engine state is touched.  graphics.cfg keeps the user's choice.

namespace Poseidon
{
class IGraphicsEngine;

class LoadingSwapInterval
{
  public:
    // what: short name of the load, for the log.  A null engine is allowed.
    LoadingSwapInterval(IGraphicsEngine* engine, const char* what);
    ~LoadingSwapInterval();

    LoadingSwapInterval(const LoadingSwapInterval&) = delete;
    LoadingSwapInterval& operator=(const LoadingSwapInterval&) = delete;

  private:
    IGraphicsEngine* _engine; // null when there is nothing to restore
    const char* _what;
    int _previous = 0;
};

} // namespace Poseidon
