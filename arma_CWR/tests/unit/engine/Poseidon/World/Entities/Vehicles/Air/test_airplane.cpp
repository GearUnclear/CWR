#include <catch2/catch_test_macros.hpp>

#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/AIUnit.hpp>
#include <Poseidon/World/Entities/Vehicles/Air/Airplane.hpp>

using namespace Poseidon;

TEST_CASE("airplane.hpp compiles", "[vehicles][airplane]")
{
    SUCCEED("header included successfully");
}

// Issue #250: a parked AI plane with disableAI "MOVE" on its pilot taxied off
// anyway, because the plane's own ground state machine (TaxiIn -> Takeoff,
// TaxiOff) never looked at the disabled-AI mask.
TEST_CASE("disableAI MOVE holds an AI plane on the ground", "[vehicles][airplane]")
{
    const int move = AIUnit::DAMove;

    SECTION("held in every ground state the AI drives itself")
    {
        CHECK(AirplaneAuto::HoldsOnGround(move, false, true, TaxiIn));
        CHECK(AirplaneAuto::HoldsOnGround(move, false, true, TaxiOff));
        CHECK(AirplaneAuto::HoldsOnGround(move, false, true, Takeoff));
    }

    SECTION("other disabled bits keep MOVE's effect")
    {
        const int mask = move | AIUnit::DATarget | AIUnit::DAAutoTarget;
        CHECK(AirplaneAuto::HoldsOnGround(mask, false, true, TaxiIn));
    }

    SECTION("not held without the MOVE bit")
    {
        CHECK_FALSE(AirplaneAuto::HoldsOnGround(0, false, true, TaxiIn));
        CHECK_FALSE(AirplaneAuto::HoldsOnGround(AIUnit::DATarget, false, true, TaxiIn));
    }

    SECTION("a player pilot is never held")
    {
        CHECK_FALSE(AirplaneAuto::HoldsOnGround(move, true, true, TaxiIn));
    }

    SECTION("a plane still settling after createVehicle is held")
    {
        CHECK(AirplaneAuto::HoldsOnGround(move, false, false, TaxiIn));
    }

    SECTION("a plane that has lifted off is never held")
    {
        CHECK_FALSE(AirplaneAuto::HoldsOnGround(move, false, false, Takeoff));
        CHECK_FALSE(AirplaneAuto::HoldsOnGround(move, false, false, Flight));
    }

    SECTION("flight and landing states are left alone")
    {
        CHECK_FALSE(AirplaneAuto::HoldsOnGround(move, false, true, Flight));
        CHECK_FALSE(AirplaneAuto::HoldsOnGround(move, false, true, Landing));
        CHECK_FALSE(AirplaneAuto::HoldsOnGround(move, false, true, Touchdown));
    }
}
