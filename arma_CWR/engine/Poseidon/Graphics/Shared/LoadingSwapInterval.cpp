#include <Poseidon/Graphics/Shared/LoadingSwapInterval.hpp>

#include <Poseidon/Foundation/Framework/Log.hpp>
#include <Poseidon/Graphics/IGraphicsEngine.hpp>

namespace Poseidon
{

LoadingSwapInterval::LoadingSwapInterval(IGraphicsEngine* engine, const char* what) : _engine(engine), _what(what)
{
    if (!_engine)
        return;

    _previous = _engine->GetSwapInterval();
    const bool changed = _previous != 0 && _engine->SetSwapInterval(0);

    // Log what the engine reports, not what was asked for: if a load still
    // stalls with interval 0 on this line, vsync was not the cause (#30).
    LOG_INFO(Graphics, "Swap interval during {}: {} (was {})", _what, _engine->GetSwapInterval(), _previous);

    if (!changed)
        _engine = nullptr;
}

LoadingSwapInterval::~LoadingSwapInterval()
{
    // A value other than 0 means somebody set the interval during the load.
    // That choice is newer than ours, so leave it.
    if (!_engine || _engine->GetSwapInterval() != 0)
        return;

    _engine->SetSwapInterval(_previous);
    LOG_INFO(Graphics, "Swap interval after {}: {}", _what, _engine->GetSwapInterval());
}

} // namespace Poseidon
