#pragma once

// Engine diagnostics: the AI debug draws (paths, cost map, lock map, combat
// state) behind the diag_* script commands and the dev panel's AI Diag tab.
//
// _ENABLE_DIAGS compiles them in (CMake option POSEIDON_ENABLE_DIAGS). It is
// separate from _ENABLE_CHEATS on purpose: that one also enables the legacy
// immortality, difficulty and simulation hotkeys, which do not check --dev.
// Nothing here can be switched on unless the game runs with --dev.
#if _ENABLE_DIAGS

#include <Poseidon/Foundation/Enums/EnumNames.hpp>

// The enums sit in Poseidon, not Poseidon::Dev: DECLARE_ENUM specializes a
// Poseidon::Foundation template, which only an enclosing namespace may do.
namespace Poseidon
{

#define DIAG_ENABLE_ENUM(type,prefix,XX) \
	XX(type, prefix, CostMap) \
	XX(type, prefix, LockMap) \
	XX(type, prefix, Combat) \
	XX(type, prefix, Force) \
	XX(type, prefix, Animation) \
	XX(type, prefix, Dammage) \
	XX(type, prefix, Collision) \
	XX(type, prefix, Transparent) \
	XX(type, prefix, Sound) \
	XX(type, prefix, Path)

DECLARE_ENUM(DiagEnable,DE,DIAG_ENABLE_ENUM)

// Which level of detail Scene::AdjustComplexity draws.
#define DIAG_DRAW_MODE_ENUM(type,prefix,XX) \
	XX(type, prefix, Normal) \
	XX(type, prefix, Roadway) \
	XX(type, prefix, Geometry) \
	XX(type, prefix, ViewGeometry) \
	XX(type, prefix, FireGeometry) \
	XX(type, prefix, Paths)

DECLARE_ENUM(DiagDrawMode,DDM,DIAG_DRAW_MODE_ENUM)

} // namespace Poseidon

namespace Poseidon::Dev
{

// Read these anywhere; write them only through the setters below.
extern int DiagMode;
extern DiagDrawMode DiagDrawModeState;

// True in a --dev run that draws a scene (not a dedicated server).
bool DiagsAvailable();

// Turn the layers in `bits` (1 << DiagEnable) on or off. Returns false, and
// changes nothing, when DiagsAvailable() is false.
bool SetDiagBits(int bits, bool on);
bool SetDiagDrawMode(DiagDrawMode mode);

} // namespace Poseidon::Dev

#define CHECK_DIAG(x) ( ::Poseidon::Dev::DiagMode&(1<<(x)) )

#endif

