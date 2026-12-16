#pragma once

#include <cmath>
#include <Poseidon/Foundation/Math/Math3D.hpp>
#include <Poseidon/Foundation/Math/MathDefs.hpp>

namespace Poseidon
{
// View direction for a heading / dive pair in radians: heading is clockwise
// from north (+Z), dive is elevation above the horizon.
inline Vector3 ViewDirectionFromAngles(float heading, float dive)
{
    const float cosDive = std::cos(dive);
    return Vector3(std::sin(heading) * cosDive, std::sin(dive), std::cos(heading) * cosDive);
}

// Direction part way (ipol 0..1) through a pan between two view directions.
// Heading and dive are interpolated as angles, the heading the shorter way
// round, so the pan turns at a constant rate. Blending the two vectors instead
// would collapse to zero in the middle of a half turn.
inline Vector3 InterpolateViewDirection(Vector3Par from, Vector3Par to, float ipol)
{
    const float fromHeading = std::atan2(from.X(), from.Z());
    const float fromDive = std::atan2(from.Y(), from.SizeXZ());
    const float toHeading = std::atan2(to.X(), to.Z());
    const float toDive = std::atan2(to.Y(), to.SizeXZ());

    float turn = std::remainder(toHeading - fromHeading, 2 * H_PI);
    // A half turn is equally short both ways: always take it clockwise rather
    // than let rounding pick the side.
    if (turn < -H_PI + 1e-3f)
    {
        turn += 2 * H_PI;
    }
    return ViewDirectionFromAngles(fromHeading + turn * ipol, fromDive + (toDive - fromDive) * ipol);
}
} // namespace Poseidon
