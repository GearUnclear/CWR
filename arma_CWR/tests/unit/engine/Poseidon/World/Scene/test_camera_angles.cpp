#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <Poseidon/World/Scene/Camera/CameraAngles.hpp>

using namespace Poseidon;

namespace
{
Vector3 View(float headingDeg, float diveDeg)
{
    return ViewDirectionFromAngles(headingDeg * H_PI / 180, diveDeg * H_PI / 180);
}

void RequireSame(Vector3Par a, Vector3Par b)
{
    REQUIRE(a.X() == Catch::Approx(b.X()).margin(1e-3));
    REQUIRE(a.Y() == Catch::Approx(b.Y()).margin(1e-3));
    REQUIRE(a.Z() == Catch::Approx(b.Z()).margin(1e-3));
}
} // namespace

TEST_CASE("View direction angles follow the getDir convention", "[scene][camera]")
{
    RequireSame(View(0, 0), Vector3(0, 0, 1));
    RequireSame(View(90, 0), Vector3(1, 0, 0));
    RequireSame(View(0, 90), Vector3(0, 1, 0));
}

TEST_CASE("A camera pan starts and ends on its two views", "[scene][camera]")
{
    const Vector3 from = View(20, -15);
    const Vector3 to = View(110, 30);
    RequireSame(InterpolateViewDirection(from, to, 0), from);
    RequireSame(InterpolateViewDirection(from, to, 1), to);
}

TEST_CASE("A camera pan turns at a constant rate", "[scene][camera]")
{
    const Vector3 from = View(0, 0);
    const Vector3 to = View(120, -40);
    RequireSame(InterpolateViewDirection(from, to, 0.25f), View(30, -10));
    RequireSame(InterpolateViewDirection(from, to, 0.5f), View(60, -20));
    RequireSame(InterpolateViewDirection(from, to, 0.75f), View(90, -30));
}

TEST_CASE("A camera pan takes the shorter way across north", "[scene][camera]")
{
    RequireSame(InterpolateViewDirection(View(350, 0), View(30, 0), 0.5f), View(10, 0));
    RequireSame(InterpolateViewDirection(View(30, 0), View(350, 0), 0.5f), View(10, 0));
}

TEST_CASE("A half turn pans clockwise instead of collapsing", "[scene][camera]")
{
    RequireSame(InterpolateViewDirection(View(0, 0), View(180, 0), 0.5f), View(90, 0));
    RequireSame(InterpolateViewDirection(View(90, 0), View(270, 0), 0.5f), View(180, 0));
    RequireSame(InterpolateViewDirection(View(180, 0), View(0, 0), 0.5f), View(270, 0));
    RequireSame(InterpolateViewDirection(View(270, 0), View(90, 0), 0.25f), View(315, 0));
}
