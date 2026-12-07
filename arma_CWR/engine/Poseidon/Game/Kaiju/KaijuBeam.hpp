#pragma once

// kjBeamTouch and kjBeamTouchVersion (KaijuBeam.cpp), registered with the other
// kaiju commands in KaijuCommands.cpp.

#include <Poseidon/Game/Commands/GameStateExt.hpp>

namespace Poseidon::Kaiju
{
GameValue BeamTouchVersion(const GameState* state);
GameValue BeamTouch(const GameState* state, GameValuePar oper);
} // namespace Poseidon::Kaiju
