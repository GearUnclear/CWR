#pragma once

namespace Poseidon
{

// The depth a billboard particle is tested at (Object::DrawDecal).
//
// A billboard is drawn at its centre but depth-tested as if it stood one full
// size nearer the camera, so a dust or smoke puff is not cut by the ground or
// the object it rises from. On a very large sprite that pull reaches past the
// thing in front of it: a 70 m flash 3 m ahead of a giant's mouth is tested
// 70 m nearer the lens and paints over his whole body from behind
// (GearUnclear/CWR#247). A particle made by kjDrop caps its pull.

// Any negative cap: the stock pull, the sprite's whole size.
constexpr float kDecalStockPull = -1.0f;

// Metres the sprite comes toward the camera.
inline float DecalDepthPull(float size, float maxPull)
{
    return maxPull >= 0.0f && maxPull < size ? maxPull : size;
}

// The camera-space depth it is tested at, never nearer than `nearest`.
inline float DecalTestDepth(float centreZ, float pull, float nearest)
{
    const float z = centreZ - pull;
    return z > nearest ? z : nearest;
}

} // namespace Poseidon
