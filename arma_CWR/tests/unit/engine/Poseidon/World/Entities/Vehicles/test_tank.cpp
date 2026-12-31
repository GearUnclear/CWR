#include <catch2/catch_test_macros.hpp>

#include <Poseidon/AI/AI.hpp>
#include <Poseidon/IO/ParamFile/ParamFile.hpp>
#include <Poseidon/IO/Streams/QStream.hpp>
#include <Poseidon/World/Entities/Vehicles/Ground/Tank.hpp>

#include <cstring>

TEST_CASE("tank.hpp compiles", "[vehicles][tank]")
{
    SUCCEED("header included successfully");
}

namespace
{
Poseidon::ParamFile ParseTurretConfig(const char* text)
{
    Poseidon::ParamFile pf;
    Poseidon::QIStream in(text, static_cast<int>(strlen(text)));
    pf.Parse(in);
    return pf;
}
} // namespace

// CfgUDTurretLimits (UD's vehicle MG arcs): exact class names, each key optional.
TEST_CASE("FindTurretLimitOverride reads CfgUDTurretLimits rows by exact class", "[vehicles][turret]")
{
    using Poseidon::FindTurretLimitOverride;
    Poseidon::ParamFile pf = ParseTurretConfig("class CfgUDTurretLimits\n"
                                               "{\n"
                                               "  class JeepMG { minElev = -20; };\n"
                                               "  class M113 { minElev = -20; maxElev = 50; };\n"
                                               "  class Empty {};\n"
                                               "};\n");
    float minDeg = -5;
    float maxDeg = 40;

    SECTION("minElev only leaves maxElev untouched")
    {
        REQUIRE(FindTurretLimitOverride(pf, "JeepMG", minDeg, maxDeg));
        CHECK(minDeg == -20.0f);
        CHECK(maxDeg == 40.0f);
    }
    SECTION("both keys")
    {
        REQUIRE(FindTurretLimitOverride(pf, "M113", minDeg, maxDeg));
        CHECK(minDeg == -20.0f);
        CHECK(maxDeg == 50.0f);
    }
    SECTION("unlisted class, empty row and null name change nothing")
    {
        CHECK_FALSE(FindTurretLimitOverride(pf, "JeepMGDerived", minDeg, maxDeg));
        CHECK_FALSE(FindTurretLimitOverride(pf, "Empty", minDeg, maxDeg));
        CHECK_FALSE(FindTurretLimitOverride(pf, nullptr, minDeg, maxDeg));
        CHECK(minDeg == -5.0f);
        CHECK(maxDeg == 40.0f);
    }
}

TEST_CASE("FindTurretLimitOverride without the table", "[vehicles][turret]")
{
    Poseidon::ParamFile pf = ParseTurretConfig("class CfgVehicles { class JeepMG {}; };\n");
    float minDeg = -5;
    float maxDeg = 40;
    CHECK_FALSE(Poseidon::FindTurretLimitOverride(pf, "JeepMG", minDeg, maxDeg));
    CHECK(minDeg == -5.0f);
}
