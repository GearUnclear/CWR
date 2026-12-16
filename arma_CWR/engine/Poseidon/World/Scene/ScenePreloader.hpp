#pragma once

#include <string>
#include <vector>


namespace Poseidon
{
class Scene;

// ScenePreloader populates Scene's preloaded-shape slots from the
// `CfgScenePreload` config tree.  Apps that render terrain / particles
// / decals call `Initialize(scene)` once after the engine + scene are
// constructed.  Apps that don't (utility tools) skip it; Scene's slots
// stay null and every consumer's `if (Preloaded(X))` guard short-
// circuits the feature.
//
// If a `CfgScenePreload.<class>.model` string names a file that can't be
// loaded, the offending path is logged as an error.  Under --strict that
// aborts the boot; under --no-strict the slot stays null and the boot
// carries on.  Empty `model` strings are honoured as "feature
// disabled" (the slot stays null) — that's how a mod opts out without
// shipping a placeholder shape.
class ScenePreloader
{
public:
    static ScenePreloader& Instance();

    void Initialize(Scene& scene);
    void Shutdown();
    bool IsAvailable() const { return _initialized; }

    // Slot class names ScenePreloader reads from `CfgScenePreload`.
    // Exposed for unit tests + diagnostics.  Stays in lockstep with
    // the loader in ScenePreloader.cpp.
    static std::vector<std::string> SlotClassNames();

private:
    ScenePreloader() = default;
    bool _initialized = false;
};

}  // namespace Poseidon
