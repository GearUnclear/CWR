#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

// The shore distance field for the shore water's surf (SURF-B): pure CPU math,
// no GL, no engine state.
//
// Built once per island from the terrain horizon map's heights (the grid the
// sea program reads its floor from), it holds, for each of kLevels sea levels,
// the signed horizontal distance from every texel to that level's waterline on
// the landscape's own triangles (each grid square split along its (x+1, z) to
// (x, z+1) diagonal, as LandscapeRender.cpp draws it): positive over the sea
// (the ground below the level), negative over the land. The tide moves the sea
// level between 0 and maxTide (Landscape::Simulate), so the layers step
// through that range and the shader mixes the two around the current tide: the
// waterline follows the tide with nothing rebuilt.
//
// Conventions (match the GLSL that samples it, shoreDistance in
// EngineGL33_LightingShadersSurface.cpp):
//   - Texel (x, z) of a layer sits at world (x * texel, z * texel); a layer is
//     row-major, distance[layer * size * size + z * size + x].
//   - Values are quantized to 16-bit signed normalized units of kRange metres
//     (GL_R16_SNORM uploads them 1:1) and clamped at kMaxDistance.
namespace Poseidon::remaster
{

struct ShoreField
{
    static constexpr int kLevels = 6;
    static constexpr float kLevelBase = 0.0f;     // m: layer 0's sea level
    static constexpr float kLevelStep = 1.0f;     // m between layers (the tide spans 0 to 5 m)
    static constexpr float kRange = 1024.0f;      // m at the snorm's full scale
    static constexpr float kMaxDistance = 600.0f; // m: farther is clamped (the surf ends long before)
    static constexpr float kTargetTexel = 25.0f;  // m: the texel the builder aims at (half a 50 m cell)

    int size = 0;       // texels per side
    float texel = 0.0f; // metres between texels
    std::vector<std::int16_t> distance;

    bool Valid() const
    {
        return size > 1 && texel > 0.0f && distance.size() == static_cast<size_t>(kLevels) * size * size;
    }
    // Decoded distance (m) of texel (x, z) in `layer`.
    float At(int layer, int x, int z) const;
    std::size_t Bytes() const { return distance.size() * sizeof(std::int16_t); }
};

// The ground's height at world (x, z) on the landscape's triangles of a heights
// grid (size x size vertices, cellSize metres apart, heights[z * size + x]),
// clamped to the grid; the sea program's xpFloorHeight.
float ShoreGroundHeight(const float* heights, int size, float cellSize, float x, float z);

// Builds the field from a heights grid. The texel is cellSize divided by a
// whole factor near cellSize / kTargetTexel (1 to 4), with at most maxSize
// texels a side. Returns false (and leaves `out` invalid) for an empty grid, a
// non-positive cell size or a cancelled build (checked once per layer).
bool BuildShoreField(const float* heights, int size, float cellSize, ShoreField& out, int maxSize = 1024,
                     const std::atomic<bool>* cancel = nullptr);

// The distance (m) at world (x, z) for sea level `level` as the shader reads it:
// bilinear in each layer, linear between the two layers around the level.
float SampleShoreField(const ShoreField& field, float x, float z, float level);

} // namespace Poseidon::remaster
