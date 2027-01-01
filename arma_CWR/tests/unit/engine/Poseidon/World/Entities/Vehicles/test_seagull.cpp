#include <Poseidon/Foundation/PoseidonPCH.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Poseidon/IO/ParamFile/ParamFile.hpp>
#include <Poseidon/IO/ParamFileExt.hpp>
#include <Poseidon/IO/Streams/QStream.hpp>
#include <Poseidon/Input/InputSubsystem.hpp>
#include <Poseidon/World/Entities/Vehicles/SeaGull.hpp>
#include <Poseidon/World/World.hpp>

#include <cstring>

// The seagull is the between-lives camera. Since the mouse stopped steering it
// (3f83479f) mouse X has one job left, turning the view, and World only lets it
// do that when IsVirtualX() says so. Answering false outside freelook pinned
// the view heading to the bird, so the mouse could look up and down only (#149).

using namespace Poseidon;

namespace
{
// The smallest config SeaGull's constructor reads; no model, so no game data.
struct SeaGullConfig
{
    SeaGullConfig()
    {
        Clear();
        static const char text[] = "class CfgVehicles {};\n"
                                   "class CfgAmmo {};\n"
                                   "class CfgNonAIVehicles\n"
                                   "{\n"
                                   "    class SeaGull { scope = 2; simulation = \"seagull\"; model = \"\"; };\n"
                                   "};\n"
                                   "class CfgSFX { seagull[] = {\"\", 1, 1}; };\n";
        QIStream in(text, static_cast<int>(strlen(text)));
        Pars.Parse(in);
    }
    ~SeaGullConfig() { Clear(); }

    static void Clear()
    {
        VehicleTypes.Clear(); // types point into Pars
        Pars.Clear();
    }
};
} // namespace

TEST_CASE("Manual seagull camera turns its view with the mouse without freelook", "[Vehicles][camera][input]")
{
    SeaGullConfig config;
    auto& input = InputSubsystem::Instance();
    input.ResetLookAroundToggle();
    input.SetSeatFreelookLock(false);
    input.Update();
    REQUIRE_FALSE(input.IsLookAroundEnabled());

    Ref<SeaGullAuto> seagull = new SeaGullAuto(nullptr);

    SECTION("manual")
    {
        seagull->SetManual(true);
    }
    SECTION("scripted")
    {
        seagull->SetManual(false);
    }

    CHECK(seagull->IsVirtualX(CamInternal));
    CHECK(seagull->IsVirtualX(CamExternal));
}
