#include <catch2/catch_test_macros.hpp>

#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/VehicleAI.hpp>
#include <Poseidon/Foundation/Time/Time.hpp>

// Issue #105: knownTargets and the Guerrilla alert machine read the last
// reported position, which stays at the world origin until the first report.

using namespace Poseidon;

namespace
{
const Vector3 Seen(8151.0f, 3.0f, 3147.0f);
const Vector3 SeenLater(8400.0f, 5.0f, 3300.0f);

void CheckSame(Vector3Par a, Vector3Par b)
{
    CHECK(a.X() == b.X());
    CHECK(a.Y() == b.Y());
    CHECK(a.Z() == b.Z());
}
} // namespace

TEST_CASE("a target nobody reported is last known where the group remembers it", "[detection][target]")
{
    Target target(nullptr);
    target.position = Seen;
    target.isKnown = true;

    CHECK_FALSE(target.HasReport());
    CheckSame(target.LastKnownPosition(), Seen);
}

TEST_CASE("a reported target is last known where it was reported", "[detection][target]")
{
    Target target(nullptr);
    target.position = Seen;
    target.posReported = Seen;
    target.timeReported = Foundation::Time(1000);
    target.position = SeenLater; // tracked on, not reported again yet

    CHECK(target.HasReport());
    CheckSame(target.LastKnownPosition(), Seen);
}

TEST_CASE("dropping a report falls back to the remembered position", "[detection][target]")
{
    Target target(nullptr);
    target.position = SeenLater;
    target.posReported = Seen;
    target.timeReported = Foundation::Time(1000);

    // what the stealth re-report and target-destroyed paths do
    target.timeReported = TIME_MIN;
    target.posReported = VZero;

    CHECK_FALSE(target.HasReport());
    CheckSame(target.LastKnownPosition(), SeenLater);
}
