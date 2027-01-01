// What a terrain texture's ground burns as (FireGroundFuel.hpp), by its name
// and its CfgSurfaces sound environment as the Remaster's configs give them.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Poseidon/World/Simulation/FireGroundFuel.hpp>

#include <string>

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
void CheckGround(const std::string& texture, const std::string& env, int model, float share)
{
    INFO(texture << " (" << env << ")");
    CHECK(static_cast<int>(GroundModel(texture, env)) == model);
    CHECK(GroundShare(texture, env) == Approx(share));
    CHECK(GroundCover(texture, env) == Approx(share));
}
} // namespace

TEST_CASE("Nogova's grass and forest floor burn", "[firespread][ground]")
{
    CheckGround("o\\t1.paa", "grass", 1, 1.0f);
    // dry grass: b1 is cobbles in the base game's set only
    CheckGround("o\\b1.paa", "grass", 1, 1.0f);
    CheckGround("O\\B1.PAA", "grass", 1, 1.0f);
    CheckGround("o\\blita2.paa", "grass", 1, 1.0f);
    CheckGround("o\\trava2.paa", "grass", 1, 1.0f);
    // a dry grass variant whose footsteps sound like gravel
    CheckGround("o\\trava3.paa", "gravel", 1, 1.0f);
    CheckGround("o\\j1.paa", "", 1, 1.0f);
}

TEST_CASE("Nogova's sand, rock, snow and ploughed earth do not burn", "[firespread][ground]")
{
    CheckGround("o\\pt.paa", "sand", 0, 0.0f);
    CheckGround("o\\ps.paa", "sand", 0, 0.0f);
    CheckGround("o\\ptptpsps.pac", "sand", 0, 0.0f);
    CheckGround("o\\s2.paa", "rock", 0, 0.0f);
    CheckGround("o\\lom2.paa", "rock", 0, 0.0f);
    CheckGround("o\\n1.paa", "snow", 0, 0.0f);
    CheckGround("o\\snih3.paa", "snow", 0, 0.0f);
    CheckGround("o\\pole2.paa", "", 0, 0.0f);
    CheckGround("o\\runpi_d.paa", "gravel", 0, 0.0f);
    CheckGround("o\\beton.pac", "", 0, 0.0f);
}

TEST_CASE("A Nogova blend burns by its corners, not by its first corner's sound", "[firespread][ground]")
{
    // three corners grass, one sand, whichever comes first
    CheckGround("o\\ptt1t1t1.pac", "sand", 1, 0.75f);
    CheckGround("o\\t1t1t1pt.pac", "grass", 1, 0.75f);
    CheckGround("o\\t1ptptps.pac", "grass", 1, 0.25f);
    CheckGround("o\\b1b1t1t1.pac", "grass", 1, 1.0f);
    CheckGround("o\\s2b1j1j1.pac", "rock", 1, 0.75f);
    CheckGround("o\\s2s2n1n1.pac", "rock", 0, 0.0f);
}

TEST_CASE("The other islands' ground keeps its classes", "[firespread][ground]")
{
    CheckGround("abel\\tt.paa", "grass", 1, 1.0f);
    CheckGround("abel\\pi.paa", "sand", 0, 0.0f);
    CheckGround("abel\\ttshtttt.pac", "grass", 1, 0.75f);
    CheckGround("eden\\tn.paa", "normalExt", 1, 1.0f);
    CheckGround("eden\\pl.paa", "forest", 9, 1.0f);
    // cobbles, the village ground and Everon's ploughed field: bare with the heat physics on
    CHECK(GroundCover("landtext\\b1.paa", "") == Approx(0.0f));
    CHECK(GroundCover("abel\\bah.paa", "normalExt") == Approx(0.0f));
    CHECK(GroundCover("eden\\pol.paa", "dirt") == Approx(0.0f));
    // the old share knows only tt, lt and ls as grass corners, the cover tall grass and scrub too
    CHECK(GroundShare("abel\\pbpbtttv.paa", "grass") == Approx(0.25f));
    CHECK(GroundCover("abel\\pbpbtttv.paa", "grass") == Approx(1.0f));
}
