#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <Poseidon/AI/AI.hpp>            // AIGroup / AISubgroup (ForeignGroupLinks)
#include <Poseidon/Core/SaveVersion.hpp> // WorldSerializeVersion
#include <Poseidon/Game/Guerrilla/FactionTwins.hpp>
#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>
#include <Poseidon/IO/ParamFile/ParamFile.hpp>
#include <Poseidon/IO/ParamFileExt.hpp> // ExtParsMission (load-pass config rebuild)
#include <Poseidon/IO/Serialization/ParamArchive.hpp>
#include <Poseidon/IO/Streams/QBStream.hpp>
#include <Poseidon/Game/Commands/GameStateExt.hpp> // GGameState (gmSeededBases, issue #76)
#include <Poseidon/Foundation/Modules/Modules.hpp> // InitModules (command registration)
#include <Evaluator/express.hpp>

#include <algorithm>
#include <filesystem>
#include <string.h>
#include <string>
#include <vector>

using namespace Poseidon;
using namespace Poseidon::Guerrilla;
using Catch::Approx;

namespace
{

// Mirrors the Phase-1 GM_ZONES seed (guerrilla-mode/.../init.sqs) plus a far
// zone for reveal-radius coverage.  position[] is authored in getPos order
// [easting, northing, elevation].
const char* kDemoConfig = "class CfgGuerrillaZones\n"
                          "{\n"
                          "    tickInterval = 3; zoneArea = 150; revealRadius = 1500; cacheRadius = 800;\n"
                          "    supportRate = 5; supportFlip = 60; heatCapSpike = 40; defaultIncome = 25;\n"
                          "    holdCount = 3;\n"
                          "    class Zones\n"
                          "    {\n"
                          "        class Camp    { name=\"Camp\";    type=\"CAMP\";    owner=\"GUER\";    "
                          "garrison=0; support=100; income=0;  heat=0; marker=\"gmZoneMarker_0\"; "
                          "position[]={6519.04, 6473.68, 149.66}; };\n"
                          "        class Village { name=\"Village\"; type=\"CITY\";    owner=\"NEUTRAL\"; "
                          "garrison=0; support=20;  income=0;  heat=0; marker=\"gmZoneMarker_1\"; "
                          "position[]={6300.0, 6600.0, 150.0}; };\n"
                          "        class Outpost { name=\"Outpost\"; type=\"OUTPOST\"; owner=\"EAST\";    "
                          "garrison=8; support=0;   income=0;  heat=0; marker=\"gmZoneMarker_2\"; "
                          "position[]={6750.0, 6300.0, 150.0}; };\n"
                          "        class FarPost { name=\"FarPost\"; type=\"OUTPOST\"; owner=\"EAST\";    "
                          "garrison=4; support=0;   income=25; heat=0; marker=\"gmZoneMarker_3\"; "
                          "position[]={20000.0, 20000.0, 0.0}; };\n"
                          "    };\n"
                          "};\n"
                          "class CfgGuerrillaFactions\n"
                          "{\n"
                          "    class East\n"
                          "    {\n"
                          "        side=\"EAST\";\n"
                          "        tiers[]={\"SoldierEB\",\"SoldierESoldier\",\"SoldierECrew\"};\n"
                          "        tierThresholds[]={3,5};\n"
                          "        officer=\"OfficerE\";\n"
                          "        vehicles[]={\"Ural\",\"BMP\"};\n"
                          "        vehicleThreshold=3;\n"
                          "    };\n"
                          "    class Guer\n"
                          "    {\n"
                          "        side=\"GUER\";\n"
                          "        holdClass=\"SoldierGB\";\n"
                          "        recruitFighter=\"SoldierGB\";\n"
                          "        recruitSpecialist=\"SoldierGMG\";\n"
                          "        companionClass=\"SoldierGB\";\n"
                          "        baseWeapon=\"AK47\";\n"
                          "        baseMagazine=\"AK47Mag\";\n"
                          "    };\n"
                          "};\n";

// Faction-agnostic campaign: OCCUPIER/RESISTANCE owner tokens plus a WEST
// occupier and a CIV resistance selectable by side or by class name.  The
// Legacy zone keeps a literal side string for backward compatibility.
const char* kSwappableConfig =
    "class CfgGuerrillaZones\n"
    "{\n"
    "    class Zones\n"
    "    {\n"
    "        class Base   { name=\"Base\";   type=\"CAMP\";    owner=\"RESISTANCE\"; "
    "position[]={1000.0, 1000.0, 0.0}; };\n"
    "        class Depot  { name=\"Depot\";  type=\"OUTPOST\"; owner=\"OCCUPIER\";   garrison=0; "
    "position[]={1200.0, 1000.0, 0.0}; };\n"
    "        class Town   { name=\"Town\";   type=\"CITY\";    owner=\"NEUTRAL\";    support=55; "
    "position[]={1000.0, 1200.0, 0.0}; };\n"
    "        class Legacy { name=\"Legacy\"; type=\"OUTPOST\"; owner=\"EAST\";       garrison=0; "
    "position[]={1400.0, 1000.0, 0.0}; };\n"
    "    };\n"
    "};\n"
    "class CfgGuerrillaFactions\n"
    "{\n"
    "    class NATO      { side=\"WEST\"; tiers[]={\"SoldierWB\"}; officer=\"OfficerW\"; };\n"
    "    class Partisans { side=\"CIV\";  holdClass=\"Civilian\"; };\n"
    "};\n";

// keeps the parsed ParamFile alive for the duration of a test
struct RegistryFixture
{
    ParamFile file;
    ZoneRegistry registry;

    void Load(const char* config, const char* selOccupier = nullptr, const char* selResistance = nullptr,
              const char* namesClass = nullptr, const ClassProbe* probe = nullptr)
    {
        QIStream in(config, strlen(config));
        file.Parse(in);
        registry.LoadFromParams(file.FindEntry("CfgGuerrillaZones"), file.FindEntry("CfgGuerrillaFactions"),
                                selOccupier, selResistance, namesClass ? file.FindEntry(namesClass) : nullptr, probe);
    }
};

// fake data package for the plan-15 resolution pass: a class exists when its
// name is on the list for the bank
struct FakeProbe final : ClassProbe
{
    std::vector<std::string> vehicles;
    std::vector<std::string> weapons;
    // classes whose config is present but whose .p3d the package never ships
    // (issue #46 seam 4b): Exists says yes, Spawnable says no
    std::vector<std::string> shapeless;

    static bool Has(const std::vector<std::string>& list, const char* className)
    {
        for (const std::string& name : list)
        {
            if (stricmp(name.c_str(), className) == 0)
            {
                return true;
            }
        }
        return false;
    }

    bool Exists(const char* bank, const char* className) const override
    {
        return Has(stricmp(bank, "CfgWeapons") == 0 ? weapons : vehicles, className);
    }

    bool Spawnable(const char* className) const override
    {
        return Has(vehicles, className) && !Has(shapeless, className);
    }
};

ZoneTickInputs MakeInputs(const ZoneRegistry& registry, int playerAtZone, int guerAtZone, int guerCount = 1)
{
    ZoneTickInputs in;
    in.guerCount.Resize(registry.NZones());
    in.occCount.Resize(registry.NZones());
    for (int i = 0; i < in.guerCount.Size(); i++)
    {
        in.guerCount[i] = 0;
        in.occCount[i] = 0;
    }
    if (playerAtZone >= 0)
    {
        const ZoneRecord* z = registry.GetZone(playerAtZone);
        REQUIRE(z != nullptr);
        in.playerValid = true;
        in.playerX = z->pos.X();
        in.playerZ = z->pos.Z();
    }
    if (guerAtZone >= 0)
    {
        in.guerCount[guerAtZone] = guerCount;
    }
    return in;
}

// run EvaluateTick n times with the same inputs, accumulating events
void Ticks(ZoneRegistry& registry, const ZoneTickInputs& in, AutoArray<ZoneEventRecord>& fired, int n)
{
    for (int tick = 0; tick < n; tick++)
    {
        registry.EvaluateTick(in, fired);
    }
}

int CountEvents(const AutoArray<ZoneEventRecord>& fired, ZoneEventType type, int zoneIndex)
{
    int count = 0;
    for (int i = 0; i < fired.Size(); i++)
    {
        if (fired[i].type == type && fired[i].zoneIndex == zoneIndex)
        {
            count++;
        }
    }
    return count;
}

std::string Str(const RString& s)
{
    return std::string((const char*)s);
}

} // namespace

TEST_CASE("ZoneRegistry - absent config leaves the registry inactive", "[game][guerrilla]")
{
    ZoneRegistry registry;
    registry.LoadFromParams(nullptr, nullptr);

    REQUIRE(registry.NZones() == 0);
    REQUIRE_FALSE(registry.IsActive());
    REQUIRE(registry.GetZone(0) == nullptr);
    REQUIRE(registry.FindZoneIndex("Camp") == -1);
    REQUIRE(Str(registry.FactionTierClass("EAST", 5)).empty());
    REQUIRE(Str(registry.FactionValue("GUER", "holdClass")).empty());
    REQUIRE(Str(registry.FactionVehicle("EAST", 5)).empty());

    // Simulate is a no-op when inactive (must not touch the world)
    registry.Simulate(100.0f);

    ZoneTickInputs in;
    AutoArray<ZoneEventRecord> fired;
    registry.EvaluateTick(in, fired);
    REQUIRE(fired.Size() == 0);
}

TEST_CASE("ZoneRegistry - parses zones, tuning and position mapping", "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kDemoConfig);

    REQUIRE(f.registry.NZones() == 4);
    REQUIRE(f.registry.IsActive());

    SECTION("zone fields")
    {
        const ZoneRecord* camp = f.registry.GetZone(0);
        REQUIRE(camp != nullptr);
        REQUIRE(Str(camp->name) == "Camp");
        REQUIRE(Str(camp->type) == "CAMP");
        REQUIRE(Str(camp->owner) == "GUER");
        REQUIRE(camp->garrison == Approx(0.0f));
        REQUIRE(camp->support == Approx(100.0f));
        REQUIRE(camp->income == Approx(0.0f));
        REQUIRE(camp->heat == Approx(0.0f));
        REQUIRE(Str(camp->marker) == "gmZoneMarker_0");

        const ZoneRecord* outpost = f.registry.GetZone(2);
        REQUIRE(outpost != nullptr);
        REQUIRE(Str(outpost->owner) == "EAST");
        REQUIRE(outpost->garrison == Approx(8.0f));
    }

    SECTION("position[] getPos order maps to engine X/Z/Y")
    {
        const ZoneRecord* camp = f.registry.GetZone(0);
        REQUIRE(camp != nullptr);
        REQUIRE(camp->pos.X() == Approx(6519.04f)); // easting
        REQUIRE(camp->pos.Z() == Approx(6473.68f)); // northing
        REQUIRE(camp->pos.Y() == Approx(149.66f));  // elevation
    }

    SECTION("tuning")
    {
        const ZoneTuning& t = f.registry.Tuning();
        REQUIRE(t.tickInterval == Approx(3.0f));
        REQUIRE(t.zoneArea == Approx(150.0f));
        REQUIRE(t.revealRadius == Approx(1500.0f));
        REQUIRE(t.cacheRadius == Approx(800.0f));
        REQUIRE(t.supportRate == Approx(5.0f));
        REQUIRE(t.supportFlip == Approx(60.0f));
        REQUIRE(t.heatCapSpike == Approx(40.0f));
        REQUIRE(t.defaultIncome == Approx(25.0f));
        REQUIRE(t.holdCount == Approx(3.0f));
    }

    SECTION("missing tuning entries keep defaults")
    {
        const char* minimalConfig = "class CfgGuerrillaZones\n"
                                    "{\n"
                                    "    zoneArea = 200;\n"
                                    "    class Zones { class A { name=\"A\"; }; };\n"
                                    "};\n";
        RegistryFixture minimal;
        minimal.Load(minimalConfig);
        REQUIRE(minimal.registry.NZones() == 1);
        REQUIRE(minimal.registry.Tuning().zoneArea == Approx(200.0f));
        REQUIRE(minimal.registry.Tuning().revealRadius == Approx(1500.0f)); // default
    }

    SECTION("name lookup")
    {
        REQUIRE(f.registry.FindZoneIndex("Camp") == 0);
        REQUIRE(f.registry.FindZoneIndex("Village") == 1);
        REQUIRE(f.registry.FindZoneIndex("outpost") == 2); // case-insensitive
        REQUIRE(f.registry.FindZoneIndex("NoSuchZone") == -1);
    }
}

TEST_CASE("ZoneRegistry - faction queries", "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kDemoConfig);

    SECTION("tier selection by war level")
    {
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 1)) == "SoldierEB");
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 2)) == "SoldierEB");
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 3)) == "SoldierESoldier");
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 4)) == "SoldierESoldier");
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 5)) == "SoldierECrew");
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 10)) == "SoldierECrew");
        REQUIRE(Str(f.registry.FactionTierClass("WEST", 1)).empty()); // unknown side
    }

    SECTION("vehicle threshold")
    {
        REQUIRE(Str(f.registry.FactionVehicle("EAST", 1)) == "Ural");
        REQUIRE(Str(f.registry.FactionVehicle("EAST", 2)) == "Ural");
        REQUIRE(Str(f.registry.FactionVehicle("EAST", 3)) == "BMP");
        REQUIRE(Str(f.registry.FactionVehicle("EAST", 8)) == "BMP");
    }

    SECTION("vehicleThresholds[] ladder reaches vehicles past index 1")
    {
        const char* config = "class CfgGuerrillaZones { class Zones { class A { name=\"A\"; }; }; };\n"
                             "class CfgGuerrillaFactions\n"
                             "{\n"
                             "    class East\n"
                             "    {\n"
                             "        side=\"EAST\";\n"
                             "        vehicles[]={\"UAZ\",\"Ural\",\"BMP\",\"T80\"};\n"
                             "        vehicleThresholds[]={3,5,7};\n"
                             "        vehicleThreshold=5;\n" // ignored when the array is present
                             "    };\n"
                             "};\n";
        RegistryFixture g;
        g.Load(config);
        REQUIRE(Str(g.registry.FactionVehicle("EAST", 1)) == "UAZ");
        REQUIRE(Str(g.registry.FactionVehicle("EAST", 3)) == "Ural");
        REQUIRE(Str(g.registry.FactionVehicle("EAST", 5)) == "BMP");
        REQUIRE(Str(g.registry.FactionVehicle("EAST", 7)) == "T80");
        REQUIRE(Str(g.registry.FactionVehicle("EAST", 10)) == "T80"); // clamped
    }

    SECTION("named values")
    {
        REQUIRE(Str(f.registry.FactionValue("EAST", "officer")) == "OfficerE");
        REQUIRE(Str(f.registry.FactionValue("GUER", "holdClass")) == "SoldierGB");
        REQUIRE(Str(f.registry.FactionValue("GUER", "recruitFighter")) == "SoldierGB");
        REQUIRE(Str(f.registry.FactionValue("GUER", "recruitSpecialist")) == "SoldierGMG");
        REQUIRE(Str(f.registry.FactionValue("GUER", "companionClass")) == "SoldierGB");
        REQUIRE(Str(f.registry.FactionValue("GUER", "baseWeapon")) == "AK47");
        REQUIRE(Str(f.registry.FactionValue("GUER", "baseMagazine")) == "AK47Mag");
        REQUIRE(Str(f.registry.FactionValue("GUER", "noSuchKey")).empty());
        REQUIRE(Str(f.registry.FactionValue("WEST", "officer")).empty());
    }
}

TEST_CASE("ZoneRegistry - fog-of-war reveal", "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kDemoConfig);

    AutoArray<ZoneEventRecord> fired;
    ZoneTickInputs in = MakeInputs(f.registry, -1, -1);
    f.registry.EvaluateTick(in, fired);

    // Camp is GUER-owned; Village and Outpost sit within revealRadius of it
    REQUIRE(f.registry.GetZone(0)->revealed);
    REQUIRE(f.registry.GetZone(1)->revealed);
    REQUIRE(f.registry.GetZone(2)->revealed);
    REQUIRE_FALSE(f.registry.GetZone(3)->revealed); // FarPost is out of range

    REQUIRE(CountEvents(fired, ZERevealed, 0) == 1);
    REQUIRE(CountEvents(fired, ZERevealed, 1) == 1);
    REQUIRE(CountEvents(fired, ZERevealed, 2) == 1);
    REQUIRE(CountEvents(fired, ZERevealed, 3) == 0);

    // the revealed event fires only on the first transition
    fired.Clear();
    f.registry.EvaluateTick(in, fired);
    REQUIRE(CountEvents(fired, ZERevealed, 0) == 0);
    REQUIRE(CountEvents(fired, ZERevealed, 1) == 0);

    // a zone flipping to GUER reveals itself on the next tick
    f.registry.GetZoneMutable(3)->owner = "GUER";
    fired.Clear();
    f.registry.EvaluateTick(in, fired);
    REQUIRE(f.registry.GetZone(3)->revealed);
    REQUIRE(CountEvents(fired, ZERevealed, 3) == 1);
}

TEST_CASE("ZoneRegistry - military capture rules", "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kDemoConfig);
    const int outpost = 2;

    SECTION("no progress while the occupier reserve remains")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, outpost, outpost);
        f.registry.EvaluateTick(in, fired); // garrison == 8
        REQUIRE(Str(f.registry.GetZone(outpost)->owner) == "EAST");
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(0.0f));
        REQUIRE(CountEvents(fired, ZECaptured, outpost) == 0);
    }

    SECTION("the liveOccupiers bookkeeping mirror decides nothing")
    {
        // stale GarrisonCache membership counts must neither block a clear
        // zone (occCount 0) nor stand in for positional presence
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        f.registry.GetZoneMutable(outpost)->liveOccupiers = 5;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, outpost, outpost);
        f.registry.EvaluateTick(in, fired);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(6.0f)); // accrues
    }

    SECTION("a live occupier unit in the zone blocks progress at 0")
    {
        // the QRF fix: positional presence blocks even with counters clear
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, outpost, outpost);
        in.occCount[outpost] = 1;
        Ticks(f.registry, in, fired, 5);
        REQUIRE(Str(f.registry.GetZone(outpost)->owner) == "EAST");
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(0.0f));
        REQUIRE(CountEvents(fired, ZECaptureStarted, outpost) == 0);
    }

    SECTION("no progress without a GUER unit in the zone area")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, outpost, -1);
        f.registry.EvaluateTick(in, fired);
        REQUIRE(Str(f.registry.GetZone(outpost)->owner) == "EAST");
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(0.0f));
    }

    SECTION("U4: a live body of the post's own garrison within 800 m still defends it")
    {
        // the reserve is all materialized and nobody is inside the 150 m
        // circle, but one of the post's own garrison stepped 200 m out to
        // fight (GarrisonCache::LiveCountWithin, cacheRadius)
        ZoneRecord* z = f.registry.GetZoneMutable(outpost);
        z->garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, outpost, outpost);
        in.garrisonNear.Resize(f.registry.NZones());
        for (int i = 0; i < in.garrisonNear.Size(); i++)
        {
            in.garrisonNear[i] = 0;
        }
        in.garrisonNear[outpost] = 1;
        Ticks(f.registry, in, fired, 5);
        REQUIRE(Str(z->owner) == "EAST");
        REQUIRE(z->capture == Approx(0.0f));
        REQUIRE(z->contestedLastTick);
        REQUIRE(z->lastGarrisonNear == 1);
        REQUIRE(CountEvents(fired, ZECaptureStarted, outpost) == 0);

        // the decay choice reads it too: a half capture with only that
        // defender re-secures at captureDecayDefended (10), not the
        // abandoned fade (2)
        z->capture = 50;
        ZoneTickInputs noGuer = MakeInputs(f.registry, outpost, -1);
        noGuer.garrisonNear = in.garrisonNear;
        f.registry.EvaluateTick(noGuer, fired);
        REQUIRE(z->capture == Approx(40.0f));
        noGuer.garrisonNear[outpost] = 0;
        f.registry.EvaluateTick(noGuer, fired);
        REQUIRE(z->capture == Approx(38.0f));

        // the body killed (or beyond 800 m): the meter climbs again
        in.garrisonNear[outpost] = 0;
        f.registry.EvaluateTick(in, fired);
        REQUIRE(z->capture == Approx(44.0f));
    }

    SECTION("U4 does not touch towns: garrisonNear is read by the military branch only")
    {
        // a town's support gate keeps its own inputs (occ, reserve,
        // garrisonLive); a stray garrisonNear value changes nothing there
        const int village = f.registry.FindZoneIndex("Village");
        REQUIRE(village >= 0);
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, village, village);
        in.garrisonNear.Resize(f.registry.NZones());
        for (int i = 0; i < in.garrisonNear.Size(); i++)
        {
            in.garrisonNear[i] = 0;
        }
        in.garrisonNear[village] = 3;
        const float before = f.registry.GetZone(village)->support;
        f.registry.EvaluateTick(in, fired);
        REQUIRE(f.registry.GetZone(village)->support == Approx(before + 5.0f));
    }

    // Off-screen contract D1 (issue #71): outside cacheRadius a zone keeps
    // ticking while live resistance units hold it or its meter is above 0.
    // The player is parked at FarPost (20 km away) in every remote section.
    SECTION("remote: troops left at an empty post keep securing it and flip it")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, 3, outpost, 3);
        f.registry.EvaluateTick(in, fired);
        const ZoneRecord* z = f.registry.GetZone(outpost);
        REQUIRE(z->capture == Approx(18.0f)); // 6 x 3 crew, same as in the bubble
        REQUIRE(z->lastRemote);
        REQUIRE_FALSE(z->lastInBubble);
        REQUIRE(f.registry.LastTickRemote() == 1);
        REQUIRE(CountEvents(fired, ZECaptureStarted, outpost) == 1);
        Ticks(f.registry, in, fired, 5); // 18 x 6 = 108 -> flips on the 6th tick
        REQUIRE(Str(z->owner) == "GUER");
        REQUIRE(z->heat == Approx(40.0f));
        REQUIRE(z->income == Approx(25.0f));
        REQUIRE(CountEvents(fired, ZECaptured, outpost) == 1);
    }

    SECTION("remote: troops against a stored reserve are a frozen standoff")
    {
        f.registry.GetZoneMutable(outpost)->capture = 30; // garrison stays 8
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, 3, outpost, 3);
        Ticks(f.registry, in, fired, 5);
        const ZoneRecord* z = f.registry.GetZone(outpost);
        REQUIRE(Str(z->owner) == "EAST");
        REQUIRE(z->capture == Approx(30.0f)); // no gain, no decay
        REQUIRE(z->contestedLastTick);
        REQUIRE(CountEvents(fired, ZEContested, outpost) == 1);
        REQUIRE(z->garrison == Approx(8.0f)); // no remote combat
    }

    SECTION("remote: an unheld half-capture decays (abandoned 2/tick, defended 10/tick)")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        f.registry.GetZoneMutable(outpost)->capture = 50;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, 3, -1);
        Ticks(f.registry, in, fired, 5);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(40.0f));
        f.registry.GetZoneMutable(outpost)->garrison = 2; // reserve defends
        Ticks(f.registry, in, fired, 4);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(0.0f));
        REQUIRE(CountEvents(fired, ZECaptureLost, outpost) == 1);
        // at 0 with nobody there the zone drops out of the remote tick
        fired.Clear();
        f.registry.EvaluateTick(in, fired);
        REQUIRE_FALSE(f.registry.GetZone(outpost)->lastRemote);
        REQUIRE(f.registry.LastTickRemote() == 0);
    }

    SECTION("remoteTick = 0 restores the freeze - no gain, no decay")
    {
        RegistryFixture off;
        std::string cfg = kDemoConfig;
        cfg.replace(cfg.find("holdCount = 3;"), strlen("holdCount = 3;"), "holdCount = 3; remoteTick = 0;");
        off.Load(cfg.c_str());
        REQUIRE_FALSE(off.registry.Tuning().remoteTick);
        off.registry.GetZoneMutable(outpost)->garrison = 0;
        off.registry.GetZoneMutable(outpost)->capture = 50;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(off.registry, 3, outpost);
        Ticks(off.registry, in, fired, 3);
        REQUIRE(Str(off.registry.GetZone(outpost)->owner) == "EAST");
        REQUIRE(off.registry.GetZone(outpost)->capture == Approx(50.0f));
        REQUIRE_FALSE(off.registry.GetZone(outpost)->lastRemote);
    }

    SECTION("a dead player freezes every zone, near or far")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        f.registry.GetZoneMutable(outpost)->capture = 50;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, -1, outpost); // playerValid false
        Ticks(f.registry, in, fired, 3);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(50.0f));
        // the presence census still runs (gmZoneSim, D2 eligibility)
        REQUIRE(f.registry.GetZone(outpost)->lastGuer == 1);
    }

    SECTION("consolidation: solo capture accrues 6/tick and flips on the 17th")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, outpost, outpost);
        Ticks(f.registry, in, fired, 16);
        const ZoneRecord* z = f.registry.GetZone(outpost);
        REQUIRE(z->capture == Approx(96.0f));
        REQUIRE(Str(z->owner) == "EAST"); // still holding, not yet flipped
        REQUIRE(CountEvents(fired, ZECaptured, outpost) == 0);
        REQUIRE(CountEvents(fired, ZECaptureStarted, outpost) == 1); // 0 -> 6 edge only

        // 17th tick: flip with the full legacy side effects, meter reset
        fired.Clear();
        f.registry.EvaluateTick(in, fired);
        REQUIRE(Str(z->owner) == "GUER");
        REQUIRE(z->heat == Approx(40.0f));   // heatCapSpike
        REQUIRE(z->income == Approx(25.0f)); // defaultIncome opened (was 0)
        REQUIRE(z->garrison == Approx(0.0f));
        REQUIRE(z->capture == Approx(0.0f));
        REQUIRE(CountEvents(fired, ZECaptured, outpost) == 1);
        REQUIRE(CountEvents(fired, ZESupportThreshold, outpost) == 0);
    }

    SECTION("crew scaling: rate multiplies by attacker count up to captureCrewCap")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs three = MakeInputs(f.registry, outpost, outpost, 3);
        f.registry.EvaluateTick(three, fired);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(18.0f)); // 6 * 3

        ZoneTickInputs five = MakeInputs(f.registry, outpost, outpost, 5);
        f.registry.EvaluateTick(five, fired);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(36.0f)); // capped at 3
    }

    SECTION("contested: both sides present freeze the meter, one edge event")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs securing = MakeInputs(f.registry, outpost, outpost);
        Ticks(f.registry, securing, fired, 8); // capture 48
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(48.0f));

        fired.Clear();
        ZoneTickInputs contested = MakeInputs(f.registry, outpost, outpost);
        contested.occCount[outpost] = 2;
        Ticks(f.registry, contested, fired, 4);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(48.0f)); // frozen, no decay
        REQUIRE(CountEvents(fired, ZEContested, outpost) == 1); // edge only, no repeat

        // defenders die -> securing resumes where it left off
        fired.Clear();
        f.registry.EvaluateTick(securing, fired);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(54.0f));
    }

    SECTION("defended: occupiers alone re-secure at 10/tick, captureLost at 0")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        f.registry.GetZoneMutable(outpost)->capture = 25;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs defended = MakeInputs(f.registry, outpost, -1);
        defended.occCount[outpost] = 1;
        Ticks(f.registry, defended, fired, 2);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(5.0f));
        REQUIRE(CountEvents(fired, ZECaptureLost, outpost) == 0);

        Ticks(f.registry, defended, fired, 2);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(0.0f));
        REQUIRE(CountEvents(fired, ZECaptureLost, outpost) == 1); // floor edge only
    }

    SECTION("abandoned: unheld progress fades at 2/tick")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        f.registry.GetZoneMutable(outpost)->capture = 10;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs abandoned = MakeInputs(f.registry, outpost, -1);
        Ticks(f.registry, abandoned, fired, 3);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(4.0f));
        Ticks(f.registry, abandoned, fired, 2);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(0.0f));
        REQUIRE(CountEvents(fired, ZECaptureLost, outpost) == 1);
    }

    SECTION("outnumber override: overwhelming defenders re-secure past a straggler")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        f.registry.GetZoneMutable(outpost)->capture = 40;
        AutoArray<ZoneEventRecord> fired;
        // 4 defenders vs 1 attacker >= contestOutnumberRatio (4) -> DEFENDED
        ZoneTickInputs swarmed = MakeInputs(f.registry, outpost, outpost);
        swarmed.occCount[outpost] = 4;
        f.registry.EvaluateTick(swarmed, fired);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(30.0f));

        // 3 vs 1 stays under the ratio -> CONTESTED, frozen
        ZoneTickInputs held = MakeInputs(f.registry, outpost, outpost);
        held.occCount[outpost] = 3;
        f.registry.EvaluateTick(held, fired);
        REQUIRE(f.registry.GetZone(outpost)->capture == Approx(30.0f));
    }

    SECTION("an already-open income tap is preserved on capture")
    {
        f.registry.GetZoneMutable(outpost)->garrison = 0;
        f.registry.GetZoneMutable(outpost)->income = 55;
        f.registry.GetZoneMutable(outpost)->capture = 96;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, outpost, outpost);
        f.registry.EvaluateTick(in, fired);
        REQUIRE(Str(f.registry.GetZone(outpost)->owner) == "GUER");
        REQUIRE(f.registry.GetZone(outpost)->income == Approx(55.0f));
    }
}

TEST_CASE("ZoneRegistry - capture pacing tunables", "[game][guerrilla]")
{
    SECTION("new tuning keys parse with sane defaults")
    {
        RegistryFixture f;
        f.Load(kDemoConfig); // sets none of the new keys
        const ZoneTuning& t = f.registry.Tuning();
        REQUIRE(t.captureRate == Approx(6.0f));
        REQUIRE(t.captureCrewCap == Approx(3.0f));
        REQUIRE(t.captureDecayDefended == Approx(10.0f));
        REQUIRE(t.captureDecayAbandoned == Approx(2.0f));
        REQUIRE(t.supportDecayOccupied == Approx(0.5f));
        REQUIRE(t.supportDecayFloor == Approx(20.0f));
        REQUIRE(t.contestOutnumberRatio == Approx(4.0f));
    }

    SECTION("tuning keys override the defaults")
    {
        const char* config = "class CfgGuerrillaZones\n"
                             "{\n"
                             "    captureRate = 12; captureCrewCap = 2; captureDecayDefended = 20;\n"
                             "    captureDecayAbandoned = 1; supportDecayOccupied = 2;\n"
                             "    supportDecayFloor = 10; contestOutnumberRatio = 0;\n"
                             "    class Zones { class A { name=\"A\"; }; };\n"
                             "};\n";
        RegistryFixture f;
        f.Load(config);
        const ZoneTuning& t = f.registry.Tuning();
        REQUIRE(t.captureRate == Approx(12.0f));
        REQUIRE(t.captureCrewCap == Approx(2.0f));
        REQUIRE(t.captureDecayDefended == Approx(20.0f));
        REQUIRE(t.captureDecayAbandoned == Approx(1.0f));
        REQUIRE(t.supportDecayOccupied == Approx(2.0f));
        REQUIRE(t.supportDecayFloor == Approx(10.0f));
        REQUIRE(t.contestOutnumberRatio == Approx(0.0f));
    }

    SECTION("contestOutnumberRatio 0 disables the override")
    {
        const char* config = "class CfgGuerrillaZones\n"
                             "{\n"
                             "    contestOutnumberRatio = 0;\n"
                             "    class Zones { class Post { name=\"Post\"; type=\"OUTPOST\"; owner=\"EAST\"; "
                             "garrison=0; position[]={1000.0, 1000.0, 0.0}; }; };\n"
                             "};\n";
        RegistryFixture f;
        f.Load(config);
        f.registry.GetZoneMutable(0)->capture = 40;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, 0, 0);
        in.occCount[0] = 10; // any superiority: still CONTESTED, frozen
        f.registry.EvaluateTick(in, fired);
        REQUIRE(f.registry.GetZone(0)->capture == Approx(40.0f));
    }

    SECTION("per-zone captureRate override beats the tuning rate")
    {
        const char* config = "class CfgGuerrillaZones\n"
                             "{\n"
                             "    class Zones { class Airfield { name=\"Airfield\"; type=\"AIRFIELD\"; "
                             "owner=\"EAST\"; garrison=0; captureRate=3; position[]={1000.0, 1000.0, 0.0}; }; };\n"
                             "};\n";
        RegistryFixture f;
        f.Load(config);
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, 0, 0);
        f.registry.EvaluateTick(in, fired);
        REQUIRE(f.registry.GetZone(0)->capture == Approx(3.0f));
    }

    SECTION("captureRate 100 restores the legacy instant flip")
    {
        const char* config = "class CfgGuerrillaZones\n"
                             "{\n"
                             "    captureRate = 100;\n"
                             "    class Zones { class Post { name=\"Post\"; type=\"OUTPOST\"; owner=\"EAST\"; "
                             "garrison=0; position[]={1000.0, 1000.0, 0.0}; }; };\n"
                             "};\n";
        RegistryFixture f;
        f.Load(config);
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, 0, 0);
        f.registry.EvaluateTick(in, fired);
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "GUER");
        REQUIRE(CountEvents(fired, ZECaptured, 0) == 1);
    }
}

TEST_CASE("ZoneRegistry - city support and threshold flip", "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kDemoConfig);
    const int village = 1;

    SECTION("presence-gated accrual, ready threshold, flip on arrival")
    {
        ZoneTickInputs present = MakeInputs(f.registry, village, village);
        AutoArray<ZoneEventRecord> fired;

        // support 20 -> 55 over 7 ticks, no flip yet (threshold 60)
        Ticks(f.registry, present, fired, 7);
        REQUIRE(f.registry.GetZone(village)->support == Approx(55.0f));
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "NEUTRAL");
        REQUIRE(CountEvents(fired, ZECaptured, village) == 0);

        // support does not accrue without a GUER unit present
        ZoneTickInputs absent = MakeInputs(f.registry, village, -1);
        fired.Clear();
        f.registry.EvaluateTick(absent, fired);
        REQUIRE(f.registry.GetZone(village)->support == Approx(55.0f));

        // the 8th accruing tick crosses the threshold; fighters are standing
        // in an occupier-free town, so it also flips on the same tick
        fired.Clear();
        f.registry.EvaluateTick(present, fired);
        const ZoneRecord* z = f.registry.GetZone(village);
        REQUIRE(z->support == Approx(60.0f));
        REQUIRE(Str(z->owner) == "GUER");
        REQUIRE(z->heat == Approx(40.0f));
        REQUIRE(z->income == Approx(0.0f)); // CITY income stays with the economy script
        REQUIRE(CountEvents(fired, ZECaptured, village) == 1);
        REQUIRE(CountEvents(fired, ZESupportThreshold, village) == 1);

        // once owned, unopposed fighters consolidate the town (the town
        // retake's mirror, issue #79; townRetake = 0 keeps it at 60, pinned
        // in the retake test case)
        fired.Clear();
        f.registry.EvaluateTick(present, fired);
        REQUIRE(f.registry.GetZone(village)->support == Approx(65.0f));
        REQUIRE(CountEvents(fired, ZECaptured, village) == 0);
    }

    SECTION("no accrual while an occupier unit is in the town")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs contested = MakeInputs(f.registry, village, village);
        contested.occCount[village] = 1;
        Ticks(f.registry, contested, fired, 4);
        REQUIRE(f.registry.GetZone(village)->support == Approx(20.0f)); // frozen
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "NEUTRAL");
    }

    SECTION("intimidation: occupier-only presence bleeds support to the floor")
    {
        f.registry.GetZoneMutable(village)->support = 22;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs occupied = MakeInputs(f.registry, village, -1);
        occupied.occCount[village] = 2;
        Ticks(f.registry, occupied, fired, 3);
        REQUIRE(f.registry.GetZone(village)->support == Approx(20.5f)); // 0.5/tick
        Ticks(f.registry, occupied, fired, 5);
        REQUIRE(f.registry.GetZone(village)->support == Approx(20.0f)); // supportDecayFloor
    }

    SECTION("the native floor never raises support left below it by scripts")
    {
        f.registry.GetZoneMutable(village)->support = 5; // atrocity aftermath
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs occupied = MakeInputs(f.registry, village, -1);
        occupied.occCount[village] = 1;
        f.registry.EvaluateTick(occupied, fired);
        REQUIRE(f.registry.GetZone(village)->support == Approx(5.0f));
    }

    SECTION("ready without fighters: threshold event fires once, no flip")
    {
        f.registry.GetZoneMutable(village)->support = 60;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs absent = MakeInputs(f.registry, village, -1);
        Ticks(f.registry, absent, fired, 3);
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "NEUTRAL"); // no spontaneous flip
        REQUIRE(CountEvents(fired, ZESupportThreshold, village) == 1); // announced once

        // fighters arrive in the occupier-free town -> the flip, captured only
        fired.Clear();
        ZoneTickInputs present = MakeInputs(f.registry, village, village);
        f.registry.EvaluateTick(present, fired);
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "GUER");
        REQUIRE(CountEvents(fired, ZECaptured, village) == 1);
        REQUIRE(CountEvents(fired, ZESupportThreshold, village) == 0);
    }

    SECTION("ready but occupied: fighters present with occupiers do not flip")
    {
        f.registry.GetZoneMutable(village)->support = 80;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs contested = MakeInputs(f.registry, village, village);
        contested.occCount[village] = 1;
        Ticks(f.registry, contested, fired, 3);
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "NEUTRAL");
        REQUIRE(CountEvents(fired, ZECaptured, village) == 0);
    }

    SECTION("an occupier-administered town accrues underground support and flips")
    {
        f.registry.GetZoneMutable(village)->owner = "EAST";
        f.registry.GetZoneMutable(village)->support = 55;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs present = MakeInputs(f.registry, village, village);
        f.registry.EvaluateTick(present, fired);
        REQUIRE(f.registry.GetZone(village)->support == Approx(60.0f));
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "GUER");
        REQUIRE(CountEvents(fired, ZECaptured, village) == 1);
    }

    SECTION("an unspawned garrison reserve occupies a town like live units do")
    {
        // mirrors the military predicate: the zone tick runs before
        // GarrisonCache materializes the reserve inside the bubble
        f.registry.GetZoneMutable(village)->owner = "EAST";
        f.registry.GetZoneMutable(village)->garrison = 3;
        f.registry.GetZoneMutable(village)->support = 80;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs present = MakeInputs(f.registry, village, village);
        Ticks(f.registry, present, fired, 3);
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "EAST"); // no flip past the reserve
        REQUIRE(f.registry.GetZone(village)->support == Approx(80.0f)); // contested: frozen
        REQUIRE(CountEvents(fired, ZECaptured, village) == 0);

        // reserve cleared -> the flip lands and clears the counters
        f.registry.GetZoneMutable(village)->garrison = 0;
        fired.Clear();
        f.registry.EvaluateTick(present, fired);
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "GUER");
        REQUIRE(f.registry.GetZone(village)->garrison == Approx(0.0f));
        REQUIRE(CountEvents(fired, ZECaptured, village) == 1);
    }

    SECTION("a third-side-owned town never accrues or flips")
    {
        f.registry.GetZoneMutable(village)->owner = "WEST"; // not the EAST occupier
        f.registry.GetZoneMutable(village)->support = 90;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs present = MakeInputs(f.registry, village, village);
        Ticks(f.registry, present, fired, 3);
        REQUIRE(f.registry.GetZone(village)->support == Approx(90.0f));
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "WEST");
        REQUIRE(CountEvents(fired, ZECaptured, village) == 0);
        REQUIRE(CountEvents(fired, ZESupportThreshold, village) == 0);
    }
}

TEST_CASE("ZoneRegistry - remote towns gain support but never lose it to intimidation (issue #71 D1)",
          "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kDemoConfig);
    const int village = 1;
    const int farPost = 3; // the player stands here, 20 km from the town

    SECTION("organizers left in a town keep organizing and flip it")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, farPost, village);
        Ticks(f.registry, in, fired, 7);
        const ZoneRecord* z = f.registry.GetZone(village);
        REQUIRE(z->support == Approx(55.0f));
        REQUIRE(z->lastRemote);
        f.registry.EvaluateTick(in, fired);
        REQUIRE(Str(z->owner) == "GUER");
        REQUIRE(CountEvents(fired, ZECaptured, village) == 1);
    }

    SECTION("occupier-only presence far away leaves support alone")
    {
        f.registry.GetZoneMutable(village)->support = 50;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, farPost, -1);
        in.occCount[village] = 3;
        Ticks(f.registry, in, fired, 10);
        REQUIRE(f.registry.GetZone(village)->support == Approx(50.0f));
        REQUIRE_FALSE(f.registry.GetZone(village)->lastRemote); // not even ticked
    }

    SECTION("fighters and occupiers together far away: frozen, no flip")
    {
        f.registry.GetZoneMutable(village)->support = 80;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, farPost, village);
        in.occCount[village] = 1;
        Ticks(f.registry, in, fired, 4);
        REQUIRE(f.registry.GetZone(village)->support == Approx(80.0f));
        REQUIRE(Str(f.registry.GetZone(village)->owner) == "NEUTRAL");
    }

    SECTION("the same intimidation still applies inside the bubble")
    {
        f.registry.GetZoneMutable(village)->support = 50;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, village, -1);
        in.occCount[village] = 3;
        Ticks(f.registry, in, fired, 4);
        REQUIRE(f.registry.GetZone(village)->support == Approx(48.0f));
        REQUIRE(f.registry.GetZone(village)->lastInBubble);
    }
}

// ---------------------------------------------------------------------------
// Town defenders, the town retake and the D1 player-presence rule (issue #79)
// ---------------------------------------------------------------------------
namespace
{

// Camp + an administered town on the cityGarrison default, a town with a
// per-zone override, a town authored as the resistance's own, a third-side
// town, an occupier post and a far post (the "player is away" anchor).
const char* kTownConfig =
    "class CfgGuerrillaZones\n"
    "{\n"
    "    class Zones\n"
    "    {\n"
    "        class Camp    { name=\"Camp\";    type=\"CAMP\";    owner=\"RESISTANCE\"; support=100; "
    "position[]={1000.0, 1000.0, 0.0}; };\n"
    "        class Town    { name=\"Town\";    type=\"CITY\";    owner=\"NEUTRAL\";    support=20; "
    "position[]={1000.0, 1300.0, 0.0}; };\n"
    "        class Hamlet  { name=\"Hamlet\";  type=\"CITY\";    owner=\"NEUTRAL\";    support=20; garrison=2; "
    "position[]={1400.0, 1300.0, 0.0}; };\n"
    "        class Held    { name=\"Held\";    type=\"CITY\";    owner=\"RESISTANCE\"; support=70; "
    "position[]={1300.0, 1000.0, 0.0}; };\n"
    "        class Foreign { name=\"Foreign\"; type=\"CITY\";    owner=\"WEST\";       support=20; "
    "position[]={1600.0, 1000.0, 0.0}; };\n"
    "        class Post    { name=\"Post\";    type=\"OUTPOST\"; owner=\"OCCUPIER\";   garrison=6; "
    "position[]={1600.0, 1600.0, 0.0}; };\n"
    "        class FarPost { name=\"FarPost\"; type=\"OUTPOST\"; owner=\"OCCUPIER\";   garrison=4; "
    "position[]={20000.0, 20000.0, 0.0}; };\n"
    "    };\n"
    "};\n"
    "class CfgGuerrillaFactions\n"
    "{\n"
    "    class East { side=\"EAST\"; tiers[]={\"SoldierEB\"}; officer=\"OfficerE\"; };\n"
    "    class Guer\n"
    "    {\n"
    "        side=\"GUER\";\n"
    "        holdClass=\"SoldierGB\";\n"
    "        playerClassWarrior=\"SoldierGB\";\n"
    "        playerClassCiv=\"SoldierGFakeC\";\n"
    "        recruitSpecialistCiv=\"SoldierGFakeC2\";\n"
    "        civTier[]={\"SoldierGFakeC\", \"MilitiaCiv3\"};\n"
    "    };\n"
    "};\n";

// kTownConfig with extra CfgGuerrillaZones keys spliced in
std::string TownConfigWith(const char* keys)
{
    std::string cfg = kTownConfig;
    const std::string anchor = "class CfgGuerrillaZones\n{\n";
    cfg.insert(anchor.size(), std::string("    ") + keys + "\n");
    return cfg;
}

struct TownFixture
{
    std::string text;
    RegistryFixture f;
    int camp = -1, town = -1, hamlet = -1, held = -1, foreign = -1, post = -1, farPost = -1;

    void Load(const std::string& config)
    {
        text = config;
        f.Load(text.c_str());
        camp = f.registry.FindZoneIndex("Camp");
        town = f.registry.FindZoneIndex("Town");
        hamlet = f.registry.FindZoneIndex("Hamlet");
        held = f.registry.FindZoneIndex("Held");
        foreign = f.registry.FindZoneIndex("Foreign");
        post = f.registry.FindZoneIndex("Post");
        farPost = f.registry.FindZoneIndex("FarPost");
        REQUIRE(farPost >= 0);
    }
    ZoneRecord& Z(int i) { return *f.registry.GetZoneMutable(i); }
};

} // namespace

TEST_CASE("ZoneRegistry - town defenders: config, predicates and range checks (issue #79 B2)", "[game][guerrilla]")
{
    SECTION("defaults: cityGarrison 4, townRetake on; administered towns carry the garrison")
    {
        TownFixture t;
        t.Load(kTownConfig);
        REQUIRE(t.f.registry.Tuning().cityGarrison == 4);
        REQUIRE(t.f.registry.Tuning().townRetake);
        REQUIRE(t.Z(t.town).garrison == Approx(4.0f));
        REQUIRE(t.Z(t.town).garrisonMax == Approx(4.0f));
        REQUIRE(t.Z(t.hamlet).garrison == Approx(2.0f)); // per-zone override
        REQUIRE(t.Z(t.hamlet).garrisonMax == Approx(2.0f));
        // a resistance-held town starts empty but remembers its strength
        REQUIRE(t.Z(t.held).garrison == Approx(0.0f));
        REQUIRE(t.Z(t.held).garrisonMax == Approx(4.0f));
        // ownership tokens are untouched by the model
        REQUIRE(Str(t.Z(t.town).owner) == "NEUTRAL");
        REQUIRE(Str(t.Z(t.held).owner) == "GUER");
        // a third-side town is not administered: no garrison
        REQUIRE(t.Z(t.foreign).garrison == Approx(0.0f));
    }

    SECTION("predicates: administered towns and occupier posts are garrisonable")
    {
        TownFixture t;
        t.Load(kTownConfig);
        const ZoneRegistry& r = t.f.registry;
        REQUIRE(r.IsAdministeredTown(t.Z(t.town)));
        REQUIRE(r.IsGarrisonable(t.Z(t.town)));
        REQUIRE(r.IsGarrisonable(t.Z(t.post)));
        REQUIRE_FALSE(r.IsAdministeredTown(t.Z(t.held)));
        REQUIRE_FALSE(r.IsGarrisonable(t.Z(t.held)));
        REQUIRE_FALSE(r.IsAdministeredTown(t.Z(t.foreign)));
        REQUIRE_FALSE(r.IsGarrisonable(t.Z(t.foreign)));
        REQUIRE_FALSE(r.IsGarrisonable(t.Z(t.camp)));
        // an occupier-owned town is administered too
        t.Z(t.town).owner = "EAST";
        REQUIRE(r.IsAdministeredTown(t.Z(t.town)));
        REQUIRE(r.IsGarrisonable(t.Z(t.town)));
    }

    SECTION("an exempt town (the start-town HQ) is administered but never garrisoned")
    {
        TownFixture t;
        t.Load(kTownConfig);
        t.f.registry.ExemptTownGarrison(t.town);
        REQUIRE(t.Z(t.town).garrisonExempt);
        REQUIRE(t.Z(t.town).garrison == Approx(0.0f));
        REQUIRE(t.f.registry.IsAdministeredTown(t.Z(t.town)));
        REQUIRE_FALSE(t.f.registry.IsGarrisonable(t.Z(t.town)));
        // only a CITY can be exempted
        t.f.registry.ExemptTownGarrison(t.post);
        REQUIRE_FALSE(t.Z(t.post).garrisonExempt);
        REQUIRE(t.Z(t.post).garrison == Approx(6.0f));
    }

    SECTION("no occupier roster: nothing is garrisonable")
    {
        const char* config = "class CfgGuerrillaZones { class Zones { class T { name=\"T\"; type=\"CITY\"; "
                             "position[]={0.0, 0.0, 0.0}; }; }; };\n";
        RegistryFixture f;
        f.Load(config);
        REQUIRE(f.registry.GetZone(0)->garrison == Approx(4.0f));
        REQUIRE_FALSE(f.registry.IsGarrisonable(*f.registry.GetZone(0)));
    }

    SECTION("cityGarrison and townRetake keys")
    {
        TownFixture t;
        t.Load(TownConfigWith("cityGarrison = 6; townRetake = 0;"));
        REQUIRE(t.f.registry.Tuning().cityGarrison == 6);
        REQUIRE_FALSE(t.f.registry.Tuning().townRetake);
        REQUIRE(t.Z(t.town).garrison == Approx(6.0f));
        REQUIRE(t.Z(t.hamlet).garrison == Approx(2.0f)); // the override still wins
    }

    SECTION("range checks repair impossible sizes")
    {
        TownFixture neg;
        neg.Load(TownConfigWith("cityGarrison = -3;"));
        REQUIRE(neg.f.registry.Tuning().cityGarrison == 0);
        TownFixture frac;
        frac.Load(TownConfigWith("cityGarrison = 2.5;"));
        REQUIRE(frac.f.registry.Tuning().cityGarrison == 2);
        TownFixture big;
        big.Load(TownConfigWith("cityGarrison = 99;"));
        REQUIRE(big.f.registry.Tuning().cityGarrison == ZoneTuning::MaxCityGarrison);

        const char* config = "class CfgGuerrillaZones { class Zones { class T { name=\"T\"; type=\"CITY\"; "
                             "garrison=-1; position[]={0.0, 0.0, 0.0}; }; }; };\n";
        RegistryFixture f;
        f.Load(config);
        REQUIRE(f.registry.GetZone(0)->garrison == Approx(0.0f));
    }

    SECTION("seeded towns are administered and garrisoned")
    {
        const char* config = "class CfgGuerrillaZones\n"
                             "{\n"
                             "    seedCities = 1; cityGarrison = 3;\n"
                             "    class Zones { class Camp { name=\"Camp\"; type=\"CAMP\"; owner=\"GUER\"; "
                             "position[]={0.0, 0.0, 0.0}; }; };\n"
                             "};\n"
                             "class Names\n"
                             "{\n"
                             "    class Brod { name=\"Brod\"; position[]={5000.0, 5000.0}; };\n"
                             "};\n";
        RegistryFixture f;
        f.Load(config, nullptr, nullptr, "Names");
        int brod = f.registry.FindZoneIndex("Brod");
        REQUIRE(brod >= 0);
        REQUIRE(Str(f.registry.GetZone(brod)->owner) == "NEUTRAL");
        REQUIRE(f.registry.GetZone(brod)->garrison == Approx(3.0f));
        REQUIRE(f.registry.GetZone(brod)->garrisonMax == Approx(3.0f));
    }
}

TEST_CASE("ZoneRegistry - the town support gate (issue #79 B2)", "[game][guerrilla]")
{
    TownFixture t;
    t.Load(kTownConfig);

    SECTION("one fighter in a garrisoned town raises no support")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.town, t.town);
        Ticks(t.f.registry, in, fired, 10);
        REQUIRE(t.Z(t.town).support == Approx(20.0f));
        REQUIRE(Str(t.Z(t.town).owner) == "NEUTRAL");
        REQUIRE(t.Z(t.town).contestedLastTick);
        REQUIRE(CountEvents(fired, ZECaptured, t.town) == 0);
    }

    SECTION("live garrison bodies hold the town wherever they stand")
    {
        // reserve materialized (0), nobody inside zoneArea, but two of the
        // town's own garrison are alive somewhere
        t.Z(t.town).garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.town, t.town);
        in.garrisonLive.Resize(t.f.registry.NZones());
        for (int i = 0; i < in.garrisonLive.Size(); i++)
        {
            in.garrisonLive[i] = 0;
        }
        in.garrisonLive[t.town] = 2;
        Ticks(t.f.registry, in, fired, 10);
        REQUIRE(t.Z(t.town).support == Approx(20.0f));
        REQUIRE(t.Z(t.town).lastGarrisonLive == 2);
        REQUIRE(Str(t.Z(t.town).owner) == "NEUTRAL");
    }

    SECTION("garrison wiped (reserve 0, no bodies): support rises and the town flips")
    {
        t.Z(t.town).garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.town, t.town);
        Ticks(t.f.registry, in, fired, 7);
        REQUIRE(t.Z(t.town).support == Approx(55.0f));
        REQUIRE(Str(t.Z(t.town).owner) == "NEUTRAL");
        t.f.registry.EvaluateTick(in, fired);
        REQUIRE(Str(t.Z(t.town).owner) == "GUER");
        REQUIRE(CountEvents(fired, ZECaptured, t.town) == 1);
        REQUIRE(t.f.registry.LiberatedTownCount() == 2); // Held + Town
    }

    SECTION("cityGarrison = 0 reproduces the legacy free town")
    {
        TownFixture legacy;
        legacy.Load(TownConfigWith("cityGarrison = 0;"));
        REQUIRE(legacy.Z(legacy.town).garrison == Approx(0.0f));
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(legacy.f.registry, legacy.town, legacy.town);
        Ticks(legacy.f.registry, in, fired, 8); // 20 -> 60 in 8 ticks, ~24 s
        REQUIRE(Str(legacy.Z(legacy.town).owner) == "GUER");
        REQUIRE(CountEvents(fired, ZECaptured, legacy.town) == 1);
    }

    SECTION("remote: a town with a stored reserve and a resistance squad is a frozen standoff")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.farPost, t.town);
        Ticks(t.f.registry, in, fired, 10);
        REQUIRE(t.Z(t.town).lastRemote);
        REQUIRE(t.Z(t.town).support == Approx(20.0f));
        REQUIRE(t.Z(t.town).garrison == Approx(4.0f)); // no remote attrition
        REQUIRE(Str(t.Z(t.town).owner) == "NEUTRAL");
        REQUIRE(t.Z(t.town).contestedLastTick);

        // the reserve gone (fought down before the player left): it rises
        t.Z(t.town).garrison = 0;
        Ticks(t.f.registry, in, fired, 8);
        REQUIRE(Str(t.Z(t.town).owner) == "GUER");
    }

    SECTION("an exempt town has no defenders: fighters raise it")
    {
        t.f.registry.ExemptTownGarrison(t.town);
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.town, t.town);
        Ticks(t.f.registry, in, fired, 8);
        REQUIRE(Str(t.Z(t.town).owner) == "GUER");
    }
}

TEST_CASE("ZoneRegistry - the town retake (issue #79 scope addition)", "[game][guerrilla]")
{
    TownFixture t;
    t.Load(kTownConfig);

    SECTION("occupiers alone drain a held town at supportRate and it reverts below townRevertSupport")
    {
        REQUIRE(t.f.registry.Tuning().townRevertSupport == Approx(30.0f));
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.held, -1);
        in.occCount[t.held] = 2;
        Ticks(t.f.registry, in, fired, 3); // 70 -> 55: under the flip line, still held (hysteresis)
        REQUIRE(t.Z(t.held).support == Approx(55.0f));
        REQUIRE(Str(t.Z(t.held).owner) == "GUER");
        Ticks(t.f.registry, in, fired, 5); // -> 30: on the revert line, still held
        REQUIRE(t.Z(t.held).support == Approx(30.0f));
        REQUIRE(Str(t.Z(t.held).owner) == "GUER");
        REQUIRE(CountEvents(fired, ZETownLost, t.held) == 0);
        t.f.registry.EvaluateTick(in, fired); // 25 < 30: retaken
        const ZoneRecord& z = t.Z(t.held);
        REQUIRE(z.support == Approx(25.0f));
        // authored RESISTANCE falls to plain NEUTRAL administration
        REQUIRE(Str(z.owner) == "NEUTRAL");
        // refilled to the town's strength; the player stands in the town, so
        // the refill is a PENDING deposit (S5), not bodies at his feet
        REQUIRE(z.garrison == Approx(0.0f));
        REQUIRE(z.pending == 4);
        REQUIRE(z.pendingOrigin == -1); // from nothing (no pool in phase 1)
        REQUIRE(z.revertRefill == 4);
        REQUIRE(t.f.registry.IsGarrisonable(z));
        REQUIRE(CountEvents(fired, ZETownLost, t.held) == 1);
        REQUIRE(CountEvents(fired, ZECaptured, t.held) == 0);
        REQUIRE(t.f.registry.LiberatedTownCount() == 0);

        // administered again: the occupiers still standing in it block the
        // rise (the pending refill itself never defends)
        fired.Clear();
        ZoneTickInputs back = MakeInputs(t.f.registry, t.held, t.held);
        back.occCount[t.held] = 2;
        Ticks(t.f.registry, back, fired, 5);
        REQUIRE(Str(t.Z(t.held).owner) == "NEUTRAL");
        REQUIRE(t.Z(t.held).support == Approx(25.0f));
        REQUIRE(t.Z(t.held).revertRefill == 0); // the adoption's window was the revert tick
    }

    SECTION("S5: a pending refill does not defend; a direct one off-screen does")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.held, -1);
        in.occCount[t.held] = 2;
        Ticks(t.f.registry, in, fired, 9);
        REQUIRE(Str(t.Z(t.held).owner) == "NEUTRAL");
        REQUIRE(t.Z(t.held).pending == 4);
        // the occupiers gone, one fighter: support rises past the pending
        // deposit (it is not a defender) - the gate sees no reserve
        ZoneTickInputs rise = MakeInputs(t.f.registry, t.held, t.held);
        t.f.registry.EvaluateTick(rise, fired);
        REQUIRE(t.Z(t.held).support == Approx(30.0f));

        // the same retake with the player far away: the refill is a direct
        // reserve write, which defends as before
        TownFixture far;
        far.Load(kTownConfig);
        AutoArray<ZoneEventRecord> fired2;
        ZoneTickInputs remote = MakeInputs(far.f.registry, far.farPost, -1);
        remote.occCount[far.held] = 2;
        Ticks(far.f.registry, remote, fired2, 9);
        REQUIRE(Str(far.Z(far.held).owner) == "NEUTRAL");
        REQUIRE(far.Z(far.held).garrison == Approx(4.0f));
        REQUIRE(far.Z(far.held).pending == 0);
    }

    SECTION("a town that rose reverts to its authored owner with its garrison back")
    {
        t.Z(t.town).garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs rise = MakeInputs(t.f.registry, t.town, t.town);
        Ticks(t.f.registry, rise, fired, 8);
        REQUIRE(Str(t.Z(t.town).owner) == "GUER");
        ZoneTickInputs occ = MakeInputs(t.f.registry, t.town, -1);
        occ.occCount[t.town] = 1;
        fired.Clear();
        Ticks(t.f.registry, occ, fired, 6); // 60 -> 30: still held
        REQUIRE(Str(t.Z(t.town).owner) == "GUER");
        t.f.registry.EvaluateTick(occ, fired); // 25
        REQUIRE(Str(t.Z(t.town).owner) == "NEUTRAL");
        // the player in the town: the refill is pending (S5)
        REQUIRE(t.Z(t.town).garrison + (float)t.Z(t.town).pending == Approx(4.0f));
        REQUIRE(t.Z(t.town).pending == 4);
        REQUIRE(CountEvents(fired, ZETownLost, t.town) == 1);
    }

    SECTION("resistance presence blocks the drain; unopposed it consolidates to 100")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs contested = MakeInputs(t.f.registry, t.held, t.held);
        contested.occCount[t.held] = 3;
        Ticks(t.f.registry, contested, fired, 10);
        REQUIRE(t.Z(t.held).support == Approx(70.0f));
        REQUIRE(Str(t.Z(t.held).owner) == "GUER");
        REQUIRE(t.Z(t.held).contestedLastTick);

        ZoneTickInputs held = MakeInputs(t.f.registry, t.held, t.held);
        Ticks(t.f.registry, held, fired, 10);
        REQUIRE(t.Z(t.held).support == Approx(100.0f));
        REQUIRE(CountEvents(fired, ZETownLost, t.held) == 0);
    }

    SECTION("nobody there: support holds")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.held, -1);
        Ticks(t.f.registry, in, fired, 10);
        REQUIRE(t.Z(t.held).support == Approx(70.0f));
    }

    SECTION("off-screen: occupiers standing in a remote held town drain it too")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.farPost, -1);
        in.occCount[t.held] = 4;
        t.f.registry.EvaluateTick(in, fired);
        REQUIRE(t.Z(t.held).lastRemote);
        REQUIRE(t.Z(t.held).support == Approx(65.0f));
        Ticks(t.f.registry, in, fired, 7); // -> 30: still held
        REQUIRE(Str(t.Z(t.held).owner) == "GUER");
        Ticks(t.f.registry, in, fired, 1);
        REQUIRE(Str(t.Z(t.held).owner) == "NEUTRAL");
        REQUIRE(CountEvents(fired, ZETownLost, t.held) == 1);

        // remote with fighters there as well: a standoff
        TownFixture s;
        s.Load(kTownConfig);
        AutoArray<ZoneEventRecord> fired2;
        ZoneTickInputs both = MakeInputs(s.f.registry, s.farPost, s.held);
        both.occCount[s.held] = 4;
        Ticks(s.f.registry, both, fired2, 10);
        REQUIRE(s.Z(s.held).support == Approx(70.0f));
        REQUIRE(Str(s.Z(s.held).owner) == "GUER");
    }

    SECTION("an exempt town reverts without a garrison")
    {
        t.Z(t.held).garrisonExempt = true;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.held, -1);
        in.occCount[t.held] = 1;
        Ticks(t.f.registry, in, fired, 9);
        REQUIRE(Str(t.Z(t.held).owner) == "NEUTRAL");
        REQUIRE(t.Z(t.held).garrison == Approx(0.0f));
        REQUIRE(t.Z(t.held).pending == 0);
    }

    SECTION("RevertTown is a no-op on anything but a resistance-held CITY")
    {
        AutoArray<ZoneEventRecord> fired;
        REQUIRE_FALSE(t.f.registry.RevertTown(t.town, fired)); // administered
        REQUIRE_FALSE(t.f.registry.RevertTown(t.camp, fired)); // not a CITY
        REQUIRE_FALSE(t.f.registry.RevertTown(t.post, fired)); // military
        REQUIRE_FALSE(t.f.registry.RevertTown(99, fired));     // out of range
        REQUIRE(fired.Size() == 0);
        REQUIRE(t.f.registry.RevertTown(t.held, fired));
        REQUIRE(CountEvents(fired, ZETownLost, t.held) == 1);
    }

    SECTION("occupier forces: a holding force settles first, the rest is the refill (OCCUPIER-FORCES.md 5.4)")
    {
        // the pool is inactive here, so the refill comes from nothing as
        // before; only its split changes
        AutoArray<ZoneEventRecord> fired;
        const int room = (int)t.Z(t.held).garrisonMax;
        REQUIRE(room >= 2);
        t.Z(t.held).garrison = 0;
        t.Z(t.held).pending = 0;
        t.f.registry.NoteTickPlayer(true, 99999.0f, 99999.0f); // a zone tick saw the player far away
        // more settled bodies than room: the town is full, nothing is refilled
        REQUIRE(t.f.registry.RevertTown(t.held, fired, room + 2));
        CHECK(t.Z(t.held).garrison == Approx((float)room));
        CHECK(t.Z(t.held).revertRefill == 0);
        // one settled body: the refill tops up the rest
        t.Z(t.held).owner = "GUER";
        t.Z(t.held).garrison = 0;
        REQUIRE(t.f.registry.RevertTown(t.held, fired, 1));
        CHECK(t.Z(t.held).garrison == Approx((float)room));
        CHECK(t.Z(t.held).revertRefill == room - 1);
    }

    SECTION("townRetake = 0: liberated towns are permanent and inert (pre-#79)")
    {
        TownFixture legacy;
        legacy.Load(TownConfigWith("townRetake = 0;"));
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs occ = MakeInputs(legacy.f.registry, legacy.held, -1);
        occ.occCount[legacy.held] = 3;
        Ticks(legacy.f.registry, occ, fired, 20);
        REQUIRE(Str(legacy.Z(legacy.held).owner) == "GUER");
        REQUIRE(legacy.Z(legacy.held).support == Approx(70.0f));
        ZoneTickInputs res = MakeInputs(legacy.f.registry, legacy.held, legacy.held);
        Ticks(legacy.f.registry, res, fired, 5);
        REQUIRE(legacy.Z(legacy.held).support == Approx(70.0f)); // no consolidation either
        REQUIRE(CountEvents(fired, ZETownLost, legacy.held) == 0);
    }

    SECTION("townRevertSupport = supportFlip restores the pre-hysteresis rule")
    {
        TownFixture old;
        old.Load(TownConfigWith("townRevertSupport = 60;"));
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(old.f.registry, old.held, -1);
        in.occCount[old.held] = 1;
        Ticks(old.f.registry, in, fired, 3); // 55 < 60
        REQUIRE(Str(old.Z(old.held).owner) == "NEUTRAL");
    }

    SECTION("townRevertSupport is range-checked to 0..supportFlip")
    {
        TownFixture high;
        high.Load(TownConfigWith("townRevertSupport = 90;"));
        REQUIRE(high.f.registry.Tuning().townRevertSupport == Approx(60.0f));
        TownFixture low;
        low.Load(TownConfigWith("townRevertSupport = -5;"));
        REQUIRE(low.f.registry.Tuning().townRevertSupport == Approx(0.0f));
    }

    SECTION("event name mapping")
    {
        REQUIRE(ZoneRegistry::EventTypeFromName("townLost") == ZETownLost);
        REQUIRE(ZoneRegistry::EventTypeFromName("TOWNLOST") == ZETownLost);
        REQUIRE(ZoneRegistry::EventTypeFromName("counterAttack") == ZECounterAttack);
        REQUIRE(ZoneRegistry::EventTypeFromName("counterRepelled") == ZECounterRepelled);
    }
}

TEST_CASE("Player presence - the HOLD and CAPTURE predicates (OCCUPIER-FORCES 8.1, D11, D23, #86)",
          "[game][guerrilla]")
{
    // gmUndercover is true for the whole campaign, so the matrix is drawn
    // undercover; "not undercover" is the last row
    PlayerPresenceInput in;
    in.undercover = true;
    SECTION("uniformed, rifle slung, unseen: holds, does not capture")
    {
        in.warriorOutfit = true;
        REQUIRE(PlayerHoldsPresence(in));
        REQUIRE_FALSE(PlayerCapturesPresence(in));
    }
    SECTION("uniformed, weapon in hands: both")
    {
        in.warriorOutfit = true;
        in.weaponInHands = true;
        REQUIRE(PlayerHoldsPresence(in));
        REQUIRE(PlayerCapturesPresence(in));
    }
    SECTION("disguised, rifle slung, unseen: neither")
    {
        REQUIRE_FALSE(PlayerHoldsPresence(in));
        REQUIRE_FALSE(PlayerCapturesPresence(in));
    }
    SECTION("disguised, weapon seen by an occupier observer: holds, does not capture")
    {
        in.weaponSeen = true;
        REQUIRE(PlayerHoldsPresence(in));
        REQUIRE_FALSE(PlayerCapturesPresence(in));
    }
    SECTION("disguised, exposed: both")
    {
        in.exposed = true;
        REQUIRE(PlayerHoldsPresence(in));
        REQUIRE(PlayerCapturesPresence(in));
    }
    SECTION("disguised, weapon in hands: both")
    {
        in.weaponInHands = true;
        REQUIRE(PlayerHoldsPresence(in));
        REQUIRE(PlayerCapturesPresence(in));
    }
    SECTION("not undercover: both, whatever else")
    {
        in.undercover = false;
        REQUIRE(PlayerHoldsPresence(in));
        REQUIRE(PlayerCapturesPresence(in));
    }
}

TEST_CASE("ZoneRegistry - HOLD presence freezes a held town's drain; only CAPTURE raises support",
          "[game][guerrilla]")
{
    TownFixture t;
    t.Load(kTownConfig);
    const int n = t.f.registry.NZones();
    auto zeroHold = [n](ZoneTickInputs& in)
    {
        in.guerHold.Resize(n);
        for (int i = 0; i < n; i++)
        {
            in.guerHold[i] = 0;
        }
    };

    SECTION("a uniformed player with his rifle slung (HOLD, not CAPTURE) freezes the drain; gone, it drains")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.held, -1);
        in.occCount[t.held] = 1;
        zeroHold(in);
        in.guerHold[t.held] = 1; // the player holds; the capture count stays 0
        Ticks(t.f.registry, in, fired, 10);
        REQUIRE(t.Z(t.held).support == Approx(70.0f)); // no drain, no rise
        REQUIRE(Str(t.Z(t.held).owner) == "GUER");
        REQUIRE(t.Z(t.held).contestedLastTick);
        REQUIRE(t.Z(t.held).lastGuer == 0);
        REQUIRE(t.Z(t.held).lastGuerHold == 1);

        // the player walks away: the occupier drains the town
        ZoneTickInputs gone = MakeInputs(t.f.registry, t.farPost, -1);
        gone.occCount[t.held] = 1;
        t.f.registry.EvaluateTick(gone, fired);
        REQUIRE(t.Z(t.held).support == Approx(65.0f));
    }

    SECTION("HOLD alone never raises an administered town; CAPTURE does")
    {
        t.Z(t.town).garrison = 0; // its defenders are dead
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.town, -1);
        zeroHold(in);
        in.guerHold[t.town] = 1;
        Ticks(t.f.registry, in, fired, 10);
        REQUIRE(t.Z(t.town).support == Approx(20.0f));
        REQUIRE(Str(t.Z(t.town).owner) == "NEUTRAL");
        // weapon in hands: he captures
        in.guerCount[t.town] = 1;
        t.f.registry.EvaluateTick(in, fired);
        REQUIRE(t.Z(t.town).support == Approx(25.0f));
    }

    SECTION("HOLD consolidates an unopposed held town (D18)")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.held, -1);
        zeroHold(in);
        in.guerHold[t.held] = 1;
        Ticks(t.f.registry, in, fired, 2);
        REQUIRE(t.Z(t.held).support == Approx(80.0f));
    }

    SECTION("HOLD alone never raises a post's capture meter")
    {
        t.Z(t.post).garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(t.f.registry, t.post, -1);
        zeroHold(in);
        in.guerHold[t.post] = 1;
        Ticks(t.f.registry, in, fired, 3);
        REQUIRE(t.Z(t.post).capture == Approx(0.0f));
    }
}

TEST_CASE("ZoneRegistry - U3: authored reserves are whole bodies", "[game][guerrilla]")
{
    const char* config = "class CfgGuerrillaZones\n"
                         "{\n"
                         "    class Zones\n"
                         "    {\n"
                         "        class Half  { name=\"Half\";  type=\"OUTPOST\"; owner=\"EAST\"; garrison=5.5; "
                         "garrisonMax=7.9; position[]={1000.0, 1000.0, 0.0}; };\n"
                         "        class Neg   { name=\"Neg\";   type=\"OUTPOST\"; owner=\"EAST\"; garrison=-2; "
                         "position[]={2000.0, 1000.0, 0.0}; };\n"
                         "        class Burg  { name=\"Burg\";  type=\"CITY\";    owner=\"NEUTRAL\"; "
                         "garrisonMax=4.5; position[]={3000.0, 1000.0, 0.0}; };\n"
                         "    };\n"
                         "};\n"
                         "class CfgGuerrillaFactions { class East { side=\"EAST\"; tiers[]={\"SoldierEB\"}; }; };\n";
    RegistryFixture f;
    f.Load(config);
    const ZoneRecord* half = f.registry.GetZone(f.registry.FindZoneIndex("Half"));
    const ZoneRecord* neg = f.registry.GetZone(f.registry.FindZoneIndex("Neg"));
    const ZoneRecord* burg = f.registry.GetZone(f.registry.FindZoneIndex("Burg"));
    REQUIRE(half != nullptr);
    REQUIRE(neg != nullptr);
    REQUIRE(burg != nullptr);
    CHECK(half->garrison == 5.0f); // floored, exactly
    CHECK(half->garrisonMax == 7.0f);
    CHECK(neg->garrison == 0.0f);
    CHECK(neg->garrisonMax == 0.0f);
    CHECK(burg->garrisonMax == 4.0f);
    CHECK(burg->garrison == 4.0f); // cityGarrison, whole already
}

TEST_CASE("ZoneRegistry - IsCivilianOutfitClass reads the resistance Civ-family keys (issue #79 D1)",
          "[game][guerrilla]")
{
    TownFixture t;
    t.Load(kTownConfig);
    const ZoneRegistry& r = t.f.registry;
    REQUIRE(r.IsCivilianOutfitClass("SoldierGFakeC"));   // playerClassCiv
    REQUIRE(r.IsCivilianOutfitClass("soldiergfakec2"));  // recruitSpecialistCiv, any case
    REQUIRE(r.IsCivilianOutfitClass("MilitiaCiv3"));     // civTier[]
    REQUIRE_FALSE(r.IsCivilianOutfitClass("SoldierGB")); // the warrior body
    REQUIRE_FALSE(r.IsCivilianOutfitClass(""));
    REQUIRE_FALSE(r.IsCivilianOutfitClass(nullptr));
}

TEST_CASE("ZoneRegistry - town defender state survives save/load (issue #79)", "[game][guerrilla][save][load]")
{
    const std::filesystem::path dir = std::filesystem::current_path() / "tmp";
    std::filesystem::create_directories(dir);
    const std::filesystem::path archivePath = dir / "zone-registry-towns.bin";
    {
        QIStream in(kTownConfig, strlen(kTownConfig));
        ExtParsMission.Parse(in);
    }
    {
        TownFixture t;
        t.Load(kTownConfig);
        t.Z(t.town).garrison = 1;            // a bled town garrison
        t.Z(t.hamlet).garrisonExempt = true; // the start-town exemption
        t.Z(t.hamlet).garrison = 0;
        t.Z(t.held).flipDay = 3; // the counter-attack seam
        t.Z(t.held).flipMinute = 615;
        t.Z(t.town).pending = 3; // an S5 deposit on its way into the reserve
        t.Z(t.town).pendingOrigin = t.post;
        t.Z(t.post).garrison = 2.5f; // a fractional reserve, as an older save may carry
        t.f.registry.SetEventHandler(ZETownLost, "hTownLost");
        ParamArchiveSave ar(WorldSerializeVersion);
        REQUIRE(t.f.registry.Serialize(ar) == LSOK);
        REQUIRE(ar.SaveBin(archivePath.string().c_str()));
    }
    ZoneRegistry loaded;
    {
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        ar.SecondPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
    }
    const ZoneRecord* town = loaded.GetZone(loaded.FindZoneIndex("Town"));
    const ZoneRecord* hamlet = loaded.GetZone(loaded.FindZoneIndex("Hamlet"));
    const ZoneRecord* held = loaded.GetZone(loaded.FindZoneIndex("Held"));
    REQUIRE(town != nullptr);
    REQUIRE(hamlet != nullptr);
    REQUIRE(held != nullptr);
    CHECK(town->garrison == Approx(1.0f)); // the saved reserve, not the config 4
    CHECK(town->garrisonMax == Approx(4.0f));
    CHECK(hamlet->garrisonExempt);
    CHECK(hamlet->garrison == Approx(0.0f));
    CHECK_FALSE(loaded.IsGarrisonable(*hamlet));
    CHECK(held->flipDay == 3);
    CHECK(held->flipMinute == 615);
    CHECK(Str(held->owner) == "GUER");
    CHECK(held->garrison == Approx(0.0f));
    // the pending deposit survives with its origin (saved by name)
    CHECK(town->pending == 3);
    CHECK(town->pendingOrigin == loaded.FindZoneIndex("Post"));
    CHECK(held->pending == 0);
    CHECK(held->pendingOrigin == -1);
    // U3: the reserve loads as whole bodies
    CHECK(loaded.GetZone(loaded.FindZoneIndex("Post"))->garrison == 2.0f);
    CHECK(Str(loaded.GetEventHandler(ZETownLost)) == "hTownLost");
    ExtParsMission.Clear();
    std::filesystem::remove(archivePath);
}

TEST_CASE("ZoneRegistry - off-screen contract config keys (issue #71)", "[game][guerrilla]")
{
    SECTION("defaults: remoteTick on, garrisonMax = authored garrison, budgets 130/40")
    {
        RegistryFixture f;
        f.Load(kDemoConfig);
        REQUIRE(f.registry.Tuning().remoteTick);
        REQUIRE(f.registry.Tuning().simDiagInterval == Approx(60.0f));
        REQUIRE(f.registry.Tuning().budgetLiveBodies == 130);
        REQUIRE(f.registry.Tuning().budgetSideGroups == 40);
        REQUIRE(f.registry.GetZone(2)->garrisonMax == Approx(8.0f));
        REQUIRE(f.registry.GetZone(3)->garrisonMax == Approx(4.0f));
        REQUIRE(f.registry.GetZone(2)->recoverClock == Approx(0.0f));
    }

    SECTION("explicit keys")
    {
        const char* config = "class CfgGuerrillaZones\n"
                             "{\n"
                             "    remoteTick = 0; simDiagInterval = 15; budgetLiveBodies = 90; budgetSideGroups = 20;\n"
                             "    class Zones { class Post { name=\"Post\"; type=\"OUTPOST\"; owner=\"EAST\"; "
                             "garrison=4; garrisonMax=10; position[]={1000.0, 1000.0, 0.0}; }; };\n"
                             "};\n";
        RegistryFixture f;
        f.Load(config);
        REQUIRE_FALSE(f.registry.Tuning().remoteTick);
        REQUIRE(f.registry.Tuning().simDiagInterval == Approx(15.0f));
        REQUIRE(f.registry.Tuning().budgetLiveBodies == 90);
        REQUIRE(f.registry.Tuning().budgetSideGroups == 20);
        REQUIRE(f.registry.GetZone(0)->garrison == Approx(4.0f));
        REQUIRE(f.registry.GetZone(0)->garrisonMax == Approx(10.0f));
    }
}

TEST_CASE("SimBudgetBreaches - live bodies and per-side groups (issue #71)", "[game][guerrilla]")
{
    ZoneTuning t;
    SimDiag d;
    d.liveTotal = 130;
    d.grpMaxSide = 40;
    REQUIRE(SimBudgetBreaches(d, t) == 0); // at the cap is within budget
    d.liveTotal = 131;
    REQUIRE(SimBudgetBreaches(d, t) == SBLiveBodies);
    d.grpMaxSide = 41;
    REQUIRE(SimBudgetBreaches(d, t) == (SBLiveBodies | SBSideGroups));
    t.budgetLiveBodies = 0; // off
    t.budgetSideGroups = 0;
    REQUIRE(SimBudgetBreaches(d, t) == 0);
}

TEST_CASE("SimBudgetAdmit - a spawn checked against the census before it lands (round 3 A)",
          "[game][guerrilla][traffic]")
{
    ZoneTuning t; // budgetLiveBodies 130, budgetSideGroups 40
    LiveCensus c;
    c.liveTotal = 128;
    c.sideGroups = 39;
    REQUIRE(SimBudgetAdmit(c, 2, 1, t) == 0); // 130 of 130 and 40 of 40: at the cap is within budget
    REQUIRE(SimBudgetAdmit(c, 3, 1, t) == SBLiveBodies);
    REQUIRE(SimBudgetAdmit(c, 2, 2, t) == SBSideGroups);
    REQUIRE(SimBudgetAdmit(c, 3, 2, t) == (SBLiveBodies | SBSideGroups));
    c.liveTotal = 140; // already over: nothing more fits, not even an empty group
    REQUIRE(SimBudgetAdmit(c, 0, 0, t) == SBLiveBodies);
    t.budgetLiveBodies = 0; // a budget <= 0 is off
    t.budgetSideGroups = 0;
    REQUIRE(SimBudgetAdmit(c, 50, 50, t) == 0);
}

// Video 4 (2026-10-16): a scenario that deleteVehicle'd its squads but not
// their groups ran the resistance group census from 1 to 14 with 11 bodies.
// The budget counts groups with a living member; the empty ones are reported.
TEST_CASE("Census - an empty group is reported, not counted against the group budget", "[game][guerrilla]")
{
    CenterCensus tally;
    CensusTallyGroup(0, tally); // deleteVehicle'd squad: no members left
    CensusTallyGroup(0, tally); // a wiped squad: dead bodies only
    REQUIRE(tally.groups == 0);
    REQUIRE(tally.emptyGroups == 2);
    REQUIRE(tally.bodies == 0);

    SECTION("a group with one living member is counted")
    {
        CensusTallyGroup(1, tally);
        REQUIRE(tally.groups == 1);
        REQUIRE(tally.emptyGroups == 2);
        REQUIRE(tally.bodies == 1);
    }
    SECTION("empty groups leave the budget's room to a real spawn")
    {
        ZoneTuning t; // budgetSideGroups 40
        for (int i = 0; i < 39; i++)
        {
            CensusTallyGroup(3, tally);
        }
        for (int i = 0; i < 20; i++)
        {
            CensusTallyGroup(0, tally);
        }
        REQUIRE(tally.groups == 39);
        REQUIRE(tally.emptyGroups == 22);
        LiveCensus c;
        c.liveTotal = tally.bodies;
        c.sideGroups = tally.groups;
        REQUIRE(SimBudgetAdmit(c, 3, 1, t) == 0); // 40 of 40 counting the living only
        REQUIRE(SimBudgetAdmit(c, 3, 2, t) == SBSideGroups);
        SimDiag d;
        d.grpMaxSide = tally.groups;
        d.grpEmpty = tally.emptyGroups;
        REQUIRE(SimBudgetBreaches(d, t) == 0); // 61 allocated, 39 within budget
    }
}

TEST_CASE("EmptyGroupReleaseVerdict - only an unlinked group with no members, after the hold", "[game][guerrilla]")
{
    const float hold = 60.0f;
    EmptyGroupFacts f; // no members, local, nobody's, unlinked
    REQUIRE(EmptyGroupReleaseVerdict(f, 0.0f, hold) == EGVWait);
    REQUIRE(EmptyGroupReleaseVerdict(f, 60.0f, hold) == EGVWait); // more than the hold, not at it
    REQUIRE(EmptyGroupReleaseVerdict(f, 60.5f, hold) == EGVRelease);

    SECTION("a dead body keeps its group")
    {
        f.members = 1;
        REQUIRE(EmptyGroupReleaseVerdict(f, 600.0f, hold) == EGVKeep);
    }
    SECTION("never the player's group")
    {
        f.playerGroup = true;
        REQUIRE(EmptyGroupReleaseVerdict(f, 600.0f, hold) == EGVKeep);
    }
    SECTION("never a remote group or in a network session")
    {
        f.local = false;
        REQUIRE(EmptyGroupReleaseVerdict(f, 600.0f, hold) == EGVKeep);
        f.local = true;
        f.networkSession = true;
        REQUIRE(EmptyGroupReleaseVerdict(f, 600.0f, hold) == EGVKeep);
    }
    SECTION("never a group a script or a service still links (a pending spawn)")
    {
        f.foreignLinks = 1;
        REQUIRE(EmptyGroupReleaseVerdict(f, 600.0f, hold) == EGVKeep);
    }
    SECTION("a hold of 0 turns the release off")
    {
        REQUIRE(EmptyGroupReleaseVerdict(f, 600.0f, 0.0f) == EGVKeep);
    }
}

TEST_CASE("ForeignGroupLinks - a group's own radio and subgroup links do not count", "[game][guerrilla]")
{
    Ref<AIGroup> grp = new AIGroup(); // stands in for the center's ref
    REQUIRE(ForeignGroupLinks(grp, 1) == 0);

    SECTION("its own subgroups' back links are its own")
    {
        Ref<AISubgroup> sub = new AISubgroup();
        grp->AddSubgroup(sub);
        REQUIRE(ForeignGroupLinks(grp, 1) == 0);
    }
    SECTION("a script handle or a service record is foreign")
    {
        LLink<AIGroup> handle = grp.GetRef();
        REQUIRE(ForeignGroupLinks(grp, 1) == 1);
        LLink<AIGroup> record = grp.GetRef();
        REQUIRE(ForeignGroupLinks(grp, 1) == 2);
    }
    SECTION("a second strong ref is foreign")
    {
        Ref<AIGroup> other = grp;
        REQUIRE(ForeignGroupLinks(grp, 1) == 1);
    }
    SECTION("a Target naming the group outside its own target list is foreign")
    {
        // the group's own list entries are its own (the tri test's emptied
        // squads kept 45 of them); one held anywhere else is not
        Ref<Target> held = new Target(grp);
        REQUIRE(ForeignGroupLinks(grp, 1) == 1);
    }
    SECTION("dropped links stop counting")
    {
        {
            LLink<AIGroup> handle = grp.GetRef();
            REQUIRE(ForeignGroupLinks(grp, 1) == 1);
        }
        REQUIRE(ForeignGroupLinks(grp, 1) == 0);
    }
}

TEST_CASE("ZoneRegistry - heat clamps", "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kDemoConfig);

    f.registry.HeatRaise(0, 500.0f);
    REQUIRE(f.registry.GetZone(0)->heat == Approx(100.0f));

    f.registry.HeatDecay(0, 30.0f);
    REQUIRE(f.registry.GetZone(0)->heat == Approx(70.0f));

    f.registry.HeatDecay(0, 500.0f);
    REQUIRE(f.registry.GetZone(0)->heat == Approx(0.0f));

    // out-of-range indices are ignored
    f.registry.HeatRaise(99, 10.0f);
    f.registry.HeatDecay(-1, 10.0f);
}

TEST_CASE("ZoneRegistry - event handler bookkeeping", "[game][guerrilla]")
{
    ZoneRegistry registry;

    REQUIRE(ZoneRegistry::EventTypeFromName("captured") == ZECaptured);
    REQUIRE(ZoneRegistry::EventTypeFromName("SUPPORTTHRESHOLD") == ZESupportThreshold);
    REQUIRE(ZoneRegistry::EventTypeFromName("revealed") == ZERevealed);
    REQUIRE(ZoneRegistry::EventTypeFromName("captureStarted") == ZECaptureStarted);
    REQUIRE(ZoneRegistry::EventTypeFromName("CONTESTED") == ZEContested);
    REQUIRE(ZoneRegistry::EventTypeFromName("captureLost") == ZECaptureLost);
    REQUIRE(ZoneRegistry::EventTypeFromName("noSuchEvent") == -1);

    registry.SetEventHandler(ZECaptured, "hint \"flip\"");
    REQUIRE(Str(registry.GetEventHandler(ZECaptured)) == "hint \"flip\"");

    // registration REPLACES the previous handler - campaign.sqs re-registers
    // on campaignLoaded and must not stack duplicates
    registry.SetEventHandler(ZECaptured, "hint \"flip2\"");
    REQUIRE(Str(registry.GetEventHandler(ZECaptured)) == "hint \"flip2\"");

    // Clear drops handlers together with the zone tables
    registry.Clear();
    REQUIRE(Str(registry.GetEventHandler(ZECaptured)).empty());
}

TEST_CASE("ZoneRegistry - campaignLoaded notification", "[game][guerrilla]")
{
    ZoneRegistry registry;

    REQUIRE(ZoneRegistry::EventTypeFromName("campaignLoaded") == ZECampaignLoaded);
    REQUIRE(ZoneRegistry::EventTypeFromName("CAMPAIGNLOADED") == ZECampaignLoaded);

    // nothing pending on a fresh registry
    int version = -1;
    REQUIRE_FALSE(registry.ConsumeCampaignLoaded(version));

    // queued by Serialize at the end of a load; consumed exactly once
    registry.MarkCampaignLoaded(1);
    REQUIRE(registry.ConsumeCampaignLoaded(version));
    REQUIRE(version == 1);
    REQUIRE_FALSE(registry.ConsumeCampaignLoaded(version));

    // Clear drops both the handler and any queued notification (the handler
    // survives save/load only through serialization)
    registry.SetEventHandler(ZECampaignLoaded, "call gmOnLoad");
    registry.MarkCampaignLoaded(2);
    registry.Clear();
    REQUIRE(Str(registry.GetEventHandler(ZECampaignLoaded)).empty());
    REQUIRE_FALSE(registry.ConsumeCampaignLoaded(version));
}

TEST_CASE("ZoneRegistry - OCCUPIER/RESISTANCE owner tokens resolve to the campaign sides", "[game][guerrilla]")
{
    SECTION("defaults when nothing is selected")
    {
        RegistryFixture f;
        f.Load(kSwappableConfig);
        REQUIRE(Str(f.registry.OccupierSide()) == "EAST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "GUER"); // RESISTANCE token
        REQUIRE(Str(f.registry.GetZone(1)->owner) == "EAST"); // OCCUPIER token
        REQUIRE(Str(f.registry.GetZone(2)->owner) == "NEUTRAL");
        REQUIRE(Str(f.registry.GetZone(3)->owner) == "EAST"); // literal passthrough
        // raw config value survives for re-resolution on savegame load
        REQUIRE(Str(f.registry.GetZone(0)->ownerConfig) == "RESISTANCE");
        REQUIRE(Str(f.registry.GetZone(1)->ownerConfig) == "OCCUPIER");
    }

    SECTION("tokens follow the selected sides, literals stay put")
    {
        RegistryFixture f;
        f.Load(kSwappableConfig, "WEST", "CIV");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "CIV");
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "CIV");
        REQUIRE(Str(f.registry.GetZone(1)->owner) == "WEST");
        REQUIRE(Str(f.registry.GetZone(3)->owner) == "EAST"); // literal passthrough
    }

    SECTION("tokens are case-insensitive")
    {
        RegistryFixture f;
        const char* cfg = "class CfgGuerrillaZones\n"
                          "{\n"
                          "    class Zones { class A { name=\"A\"; owner=\"occupier\"; }; };\n"
                          "};\n";
        f.Load(cfg);
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "EAST");
    }
}

TEST_CASE("ZoneRegistry - faction selection resolves occupier/resistance sides", "[game][guerrilla]")
{
    SECTION("selection by side string")
    {
        RegistryFixture f;
        f.Load(kSwappableConfig, "WEST", "CIV");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "CIV");
    }

    SECTION("selection by faction class name")
    {
        RegistryFixture f;
        f.Load(kSwappableConfig, "NATO", "Partisans");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "CIV");
    }

    SECTION("unmatched or empty selections keep the defaults")
    {
        RegistryFixture f;
        f.Load(kSwappableConfig, "Martians", "");
        REQUIRE(Str(f.registry.OccupierSide()) == "EAST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
    }

    SECTION("faction queries accept the class name as well as the side")
    {
        RegistryFixture f;
        f.Load(kSwappableConfig);
        REQUIRE(Str(f.registry.FactionTierClass("WEST", 1)) == "SoldierWB");
        REQUIRE(Str(f.registry.FactionTierClass("nato", 1)) == "SoldierWB");
        REQUIRE(Str(f.registry.FactionValue("Partisans", "holdClass")) == "Civilian");
        REQUIRE(Str(f.registry.FactionValue("CIV", "holdClass")) == "Civilian");
        REQUIRE(Str(f.registry.FactionValue("NoSuchFaction", "holdClass")).empty());
    }
}

TEST_CASE("ZoneRegistry - defaultOccupier/defaultResistance config keys", "[game][guerrilla]")
{
    // Sinai-style direct-launch mission: sides picked by the mission config
    // (no new-game UI, so no gmSel* selections), plus a second faction pair
    // so the selection-beats-config precedence is observable.
    const char* config = "class CfgGuerrillaZones\n"
                         "{\n"
                         "    defaultOccupier = \"IDF\"; defaultResistance = \"EgyptFrontier\";\n"
                         "    class Zones\n"
                         "    {\n"
                         "        class Base  { name=\"Base\";  type=\"CAMP\";    owner=\"RESISTANCE\"; "
                         "position[]={1000.0, 1000.0, 0.0}; };\n"
                         "        class Depot { name=\"Depot\"; type=\"OUTPOST\"; owner=\"OCCUPIER\"; "
                         "position[]={1200.0, 1000.0, 0.0}; };\n"
                         "    };\n"
                         "};\n"
                         "class CfgGuerrillaFactions\n"
                         "{\n"
                         "    class IDF           { side=\"WEST\"; };\n"
                         "    class EgyptFrontier { side=\"EAST\"; };\n"
                         "    class NATO          { side=\"WEST\"; };\n"
                         "    class Partisans     { side=\"CIV\";  };\n"
                         "};\n";

    SECTION("config keys beat the built-in defaults")
    {
        RegistryFixture f;
        f.Load(config);
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "EAST");
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "EAST"); // RESISTANCE token
        REQUIRE(Str(f.registry.GetZone(1)->owner) == "WEST"); // OCCUPIER token
    }

    SECTION("gmSel selections beat the config keys")
    {
        RegistryFixture f;
        f.Load(config, "NATO", "Partisans");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "CIV"); // Partisans, not EgyptFrontier
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "CIV");
    }

    SECTION("unmatched selections fall back to the config keys")
    {
        RegistryFixture f;
        f.Load(config, "Martians", "Martians");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "EAST");
    }

    SECTION("empty selections fall through to the config keys")
    {
        // The new-game UI publishes EMPTY selections when it had no real
        // CfgGuerrillaFactions to offer (built-in fallback cyclers) - the
        // mission's defaultOccupier/defaultResistance must win, exactly as
        // if no selection variables existed at all.
        RegistryFixture f;
        f.Load(config, "", "");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "EAST");
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "EAST"); // RESISTANCE token
        REQUIRE(Str(f.registry.GetZone(1)->owner) == "WEST"); // OCCUPIER token
    }

    SECTION("unmatched config keys keep the built-in defaults")
    {
        const char* badKeys = "class CfgGuerrillaZones\n"
                              "{\n"
                              "    defaultOccupier = \"NoSuchFaction\"; defaultResistance = \"AlsoMissing\";\n"
                              "    class Zones { class A { name=\"A\"; owner=\"OCCUPIER\"; }; };\n"
                              "};\n"
                              "class CfgGuerrillaFactions\n"
                              "{\n"
                              "    class NATO { side=\"WEST\"; };\n"
                              "};\n";
        RegistryFixture f;
        f.Load(badKeys);
        REQUIRE(Str(f.registry.OccupierSide()) == "EAST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "EAST");
    }
}

// ---------------------------------------------------------------------------
// sideTwin resolution (FactionTwins) - the shared half of the rebase, used by
// ZoneRegistry below and by the new-game UI's launch guard.
// ---------------------------------------------------------------------------

namespace
{
// parse a bare CfgGuerrillaFactions and hand back the entry (kept alive by the
// caller's ParamFile)
const ParamEntry* ParseFactions(ParamFile& file, const char* text)
{
    QIStream in(text, strlen(text));
    file.Parse(in);
    return file.FindEntry("CfgGuerrillaFactions");
}

const char* kTwinConfig = "class CfgGuerrillaFactions\n"
                          "{\n"
                          "    class PLO      { side=\"GUER\"; sideTwin=\"PLO_East\"; };\n"
                          "    class PLO_East { side=\"EAST\"; sideTwin=\"PLO\"; };\n"
                          "    class Lonely   { side=\"EAST\"; };\n"
                          "    class Dangling { side=\"EAST\"; sideTwin=\"NoSuchClass\"; };\n"
                          "    class Plain    { };\n"
                          "};\n";
} // namespace

TEST_CASE("FactionTwins - FactionSideOf reads the side key, defaulting to the class name", "[game][guerrilla]")
{
    ParamFile file;
    const ParamEntry* cfg = ParseFactions(file, kTwinConfig);

    REQUIRE(Str(FactionSideOf(cfg, "PLO")) == "GUER");
    REQUIRE(Str(FactionSideOf(cfg, "Plain")) == "Plain"); // no side key: the class name IS the side
    REQUIRE(Str(FactionSideOf(cfg, "NoSuchFaction")).empty());
    REQUIRE(Str(FactionSideOf(cfg, "")).empty());
    REQUIRE(Str(FactionSideOf(nullptr, "PLO")).empty());
}

TEST_CASE("FactionTwins - TwinOnSide / TwinOffSide walk the chain", "[game][guerrilla]")
{
    ParamFile file;
    const ParamEntry* cfg = ParseFactions(file, kTwinConfig);

    SECTION("the faction itself counts as a hit")
    {
        REQUIRE(Str(TwinOnSide(cfg, "PLO", "GUER")) == "PLO");
        REQUIRE(Str(TwinOffSide(cfg, "PLO", "EAST")) == "PLO");
    }

    SECTION("one hop finds the re-authored roster")
    {
        REQUIRE(Str(TwinOnSide(cfg, "PLO", "EAST")) == "PLO_East"); // the Sinai case
        REQUIRE(Str(TwinOnSide(cfg, "PLO_East", "guer")) == "PLO"); // case-insensitive
        REQUIRE(Str(TwinOffSide(cfg, "PLO", "GUER")) == "PLO_East");
    }

    SECTION("no twin on the wanted side")
    {
        REQUIRE(Str(TwinOnSide(cfg, "Lonely", "WEST")).empty());
        REQUIRE(Str(TwinOffSide(cfg, "Lonely", "EAST")).empty());
    }

    SECTION("a sideTwin naming a class the config lacks ends the walk, it does not abort")
    {
        // plan-15: unknown incoming descriptor data degrades, never fatal
        REQUIRE(Str(TwinOnSide(cfg, "Dangling", "WEST")).empty());
        REQUIRE(Str(TwinOffSide(cfg, "Dangling", "EAST")).empty());
    }

    SECTION("null config / empty selection / empty side")
    {
        REQUIRE(Str(TwinOnSide(nullptr, "PLO", "EAST")).empty());
        REQUIRE(Str(TwinOnSide(cfg, "", "EAST")).empty());
        REQUIRE(Str(TwinOnSide(cfg, "PLO", "")).empty());
        REQUIRE(Str(TwinOffSide(cfg, "PLO", nullptr)).empty());
    }
}

TEST_CASE("FactionTwins - a cyclic or over-long chain terminates", "[game][guerrilla]")
{
    SECTION("A -> B -> A with no match must not hang")
    {
        // PLO <-> PLO_East is already a cycle; asking for a side neither
        // declares walks it until the hop budget runs out
        ParamFile file;
        const ParamEntry* cfg = ParseFactions(file, kTwinConfig);
        REQUIRE(Str(TwinOnSide(cfg, "PLO", "WEST")).empty());
    }

    SECTION("a chain longer than kMaxTwinHops gives up rather than resolving")
    {
        std::string text = "class CfgGuerrillaFactions\n{\n";
        const int chain = kMaxTwinHops + 3;
        for (int i = 0; i < chain; i++)
        {
            // every rung is EAST except the last, which is out of reach
            text += "    class F" + std::to_string(i) + " { side=\"" + (i == chain - 1 ? "WEST" : "EAST") +
                    "\"; sideTwin=\"F" + std::to_string(i + 1) + "\"; };\n";
        }
        text += "};\n";
        ParamFile file;
        const ParamEntry* cfg = ParseFactions(file, text.c_str());
        REQUIRE(Str(TwinOnSide(cfg, "F0", "WEST")).empty());
        REQUIRE(Str(TwinOffSide(cfg, "F0", "EAST")).empty());
    }
}

TEST_CASE("FactionTwins - FirstFreeWarSide never offers CIV", "[game][guerrilla]")
{
    // CIV is not a war side: its center is friendly to everyone
    // (AICenterImpl::BeginArcade), so an occupier rebased onto it never fights.
    REQUIRE(Str(FirstFreeWarSide("GUER")) == "WEST");
    REQUIRE(Str(FirstFreeWarSide("WEST")) == "GUER");
    REQUIRE(Str(FirstFreeWarSide("EAST")) == "GUER");
    REQUIRE(Str(FirstFreeWarSide("CIV")) == "GUER"); // pinning CIV frees all three war sides
}

// ---------------------------------------------------------------------------
// playerSide: the resistance pin and the occupier collision rebase.
// ---------------------------------------------------------------------------

namespace
{
// Abel-shaped: the template welds the player to GUER, so the resistance side
// is fixed there and a resistance PICK only chooses which roster fills it.
// PLO/PLO_Guer are the twinned pair (the Sinai case).
const char* kPinnedConfig = "class CfgGuerrillaZones\n"
                            "{\n"
                            "    playerSide = \"GUER\";\n"
                            "    class Zones\n"
                            "    {\n"
                            "        class Base  { name=\"Base\";  owner=\"RESISTANCE\"; "
                            "position[]={1000.0, 1000.0, 0.0}; };\n"
                            "        class Depot { name=\"Depot\"; owner=\"OCCUPIER\";   "
                            "position[]={1200.0, 1000.0, 0.0}; };\n"
                            "    };\n"
                            "};\n"
                            "class CfgGuerrillaFactions\n"
                            "{\n"
                            "    class Soviets   { side=\"EAST\"; tiers[]={\"SoldierEB\"}; flag=\"east.pac\"; };\n"
                            "    class NATO      { side=\"WEST\"; tiers[]={\"SoldierWB\"}; flag=\"west.pac\"; };\n"
                            "    class Partisans { side=\"GUER\"; tiers[]={\"SoldierGB\"}; flag=\"guer.pac\"; };\n"
                            "    class PLO       { side=\"EAST\"; sideTwin=\"PLO_Guer\"; tiers[]={\"SoldierEB\"}; };\n"
                            "    class PLO_Guer  { side=\"GUER\"; sideTwin=\"PLO\";      tiers[]={\"SoldierGB\"}; };\n"
                            "};\n";

// the same rosters with no playerSide - the legacy shape every pre-existing
// test uses, where the pass must not run at all
const char* kUnpinnedConfig = "class CfgGuerrillaZones\n"
                              "{\n"
                              "    class Zones { class A { name=\"A\"; owner=\"OCCUPIER\"; }; };\n"
                              "};\n"
                              "class CfgGuerrillaFactions\n"
                              "{\n"
                              "    class Soviets   { side=\"EAST\"; };\n"
                              "    class Partisans { side=\"GUER\"; };\n"
                              "};\n";
} // namespace

TEST_CASE("ZoneRegistry - playerSide pins the resistance side (roster pick, not side pick)", "[game][guerrilla]")
{
    SECTION("no playerSide: the pass is a strict no-op")
    {
        RegistryFixture f;
        f.Load(kUnpinnedConfig, "Soviets", "Soviets");
        // Two picks on one side WOULD deadlock - but a legacy template gets no
        // rebase, exactly as before this pass existed. The new-game UI blocks
        // the pair instead. This section is what the whole playerSide guard
        // buys: every pre-existing side test stays green untouched.
        REQUIRE(Str(f.registry.OccupierSide()) == "EAST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "EAST");
        REQUIRE(Str(f.registry.FindFactionForSide("EAST")->side) == "EAST");
    }

    SECTION("resistance already on playerSide: no-op")
    {
        RegistryFixture f;
        f.Load(kPinnedConfig, "Soviets", "Partisans");
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        REQUIRE(Str(f.registry.ResistanceFaction()) == "Partisans");
        REQUIRE(Str(f.registry.OccupierSide()) == "EAST");
        REQUIRE(Str(f.registry.OccupierFaction()) == "Soviets");
    }

    SECTION("a sideTwin on playerSide is substituted, and overrides nothing")
    {
        RegistryFixture f;
        f.Load(kPinnedConfig, "Soviets", "PLO"); // PLO is EAST; its twin is GUER
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        REQUIRE(Str(f.registry.ResistanceFaction()) == "PLO_Guer");
        // the twin already DECLARES GUER: the config-clean path
        const FactionRecord* res = f.registry.FindFactionForSide("GUER");
        REQUIRE(res != nullptr);
        REQUIRE(Str(res->className) == "PLO_Guer");
        REQUIRE(Str(res->side) == "GUER");
    }

    SECTION("no twin: the picked roster is rebased onto playerSide")
    {
        RegistryFixture f;
        f.Load(kPinnedConfig, "NATO", "Soviets"); // Soviets are EAST and have no twin
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        REQUIRE(Str(f.registry.ResistanceFaction()) == "Soviets");
        // the RECORD moved with the side: FindFaction matches side first, so a
        // record left on EAST would still be handed to anyone asking for EAST
        // while GUER found nothing at all
        const FactionRecord* res = f.registry.FindFactionForSide("GUER");
        REQUIRE(res != nullptr);
        REQUIRE(Str(res->className) == "Soviets");
        REQUIRE(Str(res->side) == "GUER");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST"); // no collision: untouched
    }

    SECTION("occupier collides and steps onto its twin")
    {
        RegistryFixture f;
        f.Load(kPinnedConfig, "PLO_Guer", "Partisans"); // both GUER
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        REQUIRE(Str(f.registry.OccupierFaction()) == "PLO"); // the EAST twin of the pick
        REQUIRE(Str(f.registry.OccupierSide()) == "EAST");
    }

    SECTION("occupier collides with no twin: rebased to the first free war side, never CIV")
    {
        RegistryFixture f;
        f.Load(kPinnedConfig, "Partisans", "Partisans"); // one roster, both slots
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST"); // {GUER,WEST,EAST} minus GUER
        REQUIRE(Str(f.registry.OccupierSide()) != "CIV");
    }

    SECTION("a mirror match gets TWO records: one roster cannot sit on two sides")
    {
        // Both slots on one descriptor. Rebasing the occupier to WEST leaves
        // both picks naming the single Partisans record, so writing each pick's
        // side onto "its" record wrote both onto the same one and the occupier's
        // WEST lost to the resistance's GUER. Symptoms: the WEST occupier's
        // roster resolved against the EAST/Soviet fallback list, and
        // FindFaction("WEST") found nothing at all.
        RegistryFixture f;
        f.Load(kPinnedConfig, "Partisans", "Partisans");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        // the resistance keeps the authored descriptor...
        REQUIRE(Str(f.registry.ResistanceFaction()) == "Partisans");
        // ...and the occupier gets its own copy of it, on its own side
        REQUIRE(Str(f.registry.OccupierFaction()) != Str(f.registry.ResistanceFaction()));

        const FactionRecord* occ = f.registry.FindFactionForSide("WEST");
        const FactionRecord* res = f.registry.FindFactionForSide("GUER");
        REQUIRE(occ != nullptr);
        REQUIRE(res != nullptr);
        REQUIRE(occ != res); // two records, not one aliased twice
        REQUIRE(Str(occ->side) == "WEST");
        REQUIRE(Str(res->side) == "GUER");
        // same order of battle on both sides: that IS what a mirror match is
        REQUIRE(Str(occ->tiers[0]) == "SoldierGB");
        REQUIRE(Str(res->tiers[0]) == "SoldierGB");
        REQUIRE(Str(f.registry.FactionValue("WEST", "flag")) == "guer.pac");
        REQUIRE(Str(f.registry.FactionValue("GUER", "flag")) == "guer.pac");
    }

    SECTION("a mirror match is idempotent: the clone is not re-cloned per load")
    {
        RegistryFixture first;
        first.Load(kPinnedConfig, "Partisans", "Partisans");
        RegistryFixture second;
        second.Load(kPinnedConfig, "Partisans", "Partisans");
        // the clone's name is a pure function of (class, side), which is what
        // lets Serialize restore _occupierFaction by name across a save/load
        REQUIRE(Str(first.registry.OccupierFaction()) == Str(second.registry.OccupierFaction()));
        REQUIRE(first.registry.NFactions() == second.registry.NFactions());
    }

    SECTION("a mirror match with no playerSide is left alone: one side, one record")
    {
        // Legacy: ResolveSideCollisions is a strict no-op, so the two picks
        // really are one side and splitting the record would invent a side
        // nobody resolved. The UI blocks this pair instead.
        RegistryFixture f;
        f.Load(kUnpinnedConfig, "Soviets", "Soviets");
        REQUIRE(Str(f.registry.OccupierFaction()) == Str(f.registry.ResistanceFaction()));
        REQUIRE(Str(f.registry.OccupierSide()) == Str(f.registry.ResistanceSide()));
    }

    SECTION("owner tokens resolve against the REBASED sides")
    {
        RegistryFixture f;
        f.Load(kPinnedConfig, "NATO", "Soviets");
        // LoadZones runs after the pass, so RESISTANCE resolves to the pinned
        // side rather than the descriptor's authored EAST
        REQUIRE(Str(f.registry.GetZone(0)->owner) == "GUER");
        REQUIRE(Str(f.registry.GetZone(1)->owner) == "WEST");
    }

    SECTION("the pass is idempotent: the same inputs resolve the same way twice")
    {
        // LoadFromParams re-runs on every savegame load pass, so the pass has
        // to be a pure function of (playerSide, selections, faction table) or
        // a campaign drifts a side further on each reload
        RegistryFixture first;
        first.Load(kPinnedConfig, "Partisans", "Soviets");
        RegistryFixture second;
        second.Load(kPinnedConfig, "Partisans", "Soviets");
        REQUIRE(Str(first.registry.OccupierSide()) == Str(second.registry.OccupierSide()));
        REQUIRE(Str(first.registry.ResistanceSide()) == Str(second.registry.ResistanceSide()));
        REQUIRE(Str(first.registry.OccupierFaction()) == Str(second.registry.OccupierFaction()));
        REQUIRE(Str(first.registry.ResistanceFaction()) == Str(second.registry.ResistanceFaction()));
    }
}

TEST_CASE("ZoneRegistry - FindFactionForSide binds the selected descriptor, not the first on that side",
          "[game][guerrilla]")
{
    // Sinai ships five EAST rosters. FindFaction scans by side FIRST and
    // returns whichever was DECLARED first, so picking Syria would silently
    // field EgyptArmy's roster - the pick would appear to work and quietly do
    // nothing.
    const char* config = "class CfgGuerrillaZones\n"
                         "{\n"
                         "    class Zones { class A { name=\"A\"; owner=\"OCCUPIER\"; }; };\n"
                         "};\n"
                         "class CfgGuerrillaFactions\n"
                         "{\n"
                         "    class EgyptArmy { side=\"EAST\"; tiers[]={\"SoldierEB\"};   vehicles[]={\"BMP\"}; "
                         "holdClass=\"SoldierEB\"; };\n"
                         "    class Hizballah { side=\"EAST\"; tiers[]={\"SoldierEHiz\"}; vehicles[]={\"UAZ\"}; "
                         "holdClass=\"SoldierEHiz\"; };\n"
                         "    class Syria     { side=\"EAST\"; tiers[]={\"SoldierESyr\"}; vehicles[]={\"T72\"}; "
                         "holdClass=\"SoldierESyr\"; };\n"
                         "    class IDF       { side=\"WEST\"; tiers[]={\"SoldierWB\"}; };\n"
                         "};\n";
    RegistryFixture f;
    f.Load(config, "Syria", "IDF");

    REQUIRE(Str(f.registry.OccupierSide()) == "EAST");
    REQUIRE(Str(f.registry.OccupierFaction()) == "Syria");
    const FactionRecord* occ = f.registry.FindFactionForSide("EAST");
    REQUIRE(occ != nullptr);
    REQUIRE(Str(occ->className) == "Syria"); // NOT EgyptArmy, the first declared

    // every side-keyed query must agree, or a zone's infantry and its armour
    // come from two different armies
    REQUIRE(Str(f.registry.FactionTierClass("EAST", 1)) == "SoldierESyr");
    REQUIRE(Str(f.registry.FactionVehicle("EAST", 1)) == "T72");
    REQUIRE(Str(f.registry.FactionValue("EAST", "holdClass")) == "SoldierESyr");
    AutoArray<RString> squad;
    f.registry.FactionSquad("EAST", 1, 3, squad);
    REQUIRE(squad.Size() == 3);
    REQUIRE(Str(squad[0]) == "SoldierESyr");

    // an unselected third party still resolves through the plain scan
    REQUIRE(Str(f.registry.FactionTierClass("Hizballah", 1)) == "SoldierEHiz");
    REQUIRE(Str(f.registry.FactionTierClass("WEST", 1)) == "SoldierWB");
}

TEST_CASE("ZoneRegistry - capture and reveal follow the swapped sides", "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kSwappableConfig, "NATO", "Partisans"); // WEST occupier, CIV resistance
    const int base = 0;
    const int depot = 1;
    const int town = 2;
    const int legacy = 3;

    SECTION("fog-of-war keys on the resistance side")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, -1, -1);
        f.registry.EvaluateTick(in, fired);
        REQUIRE(f.registry.GetZone(base)->revealed); // CIV == resistance
        REQUIRE(f.registry.GetZone(depot)->revealed);
    }

    SECTION("military capture flips occupier-owned zones to the resistance")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, depot, depot);
        Ticks(f.registry, in, fired, 17); // consolidation hold at 6/tick
        const ZoneRecord* z = f.registry.GetZone(depot);
        REQUIRE(Str(z->owner) == "CIV");
        REQUIRE(z->income == Approx(25.0f)); // defaultIncome tap opened
        REQUIRE(CountEvents(fired, ZECaptured, depot) == 1);
    }

    SECTION("a zone owned by a third side is not capturable")
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, legacy, legacy);
        Ticks(f.registry, in, fired, 20);
        REQUIRE(Str(f.registry.GetZone(legacy)->owner) == "EAST"); // not the WEST occupier
        REQUIRE(f.registry.GetZone(legacy)->capture == Approx(0.0f));
        REQUIRE(CountEvents(fired, ZECaptured, legacy) == 0);
    }

    SECTION("city support flip targets the resistance side")
    {
        // the town's defenders (cityGarrison 4, issue #79) are already wiped
        REQUIRE(f.registry.GetZone(town)->garrison == Approx(4.0f));
        f.registry.GetZoneMutable(town)->garrison = 0;
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(f.registry, town, town);
        f.registry.EvaluateTick(in, fired); // support 55 -> 60 >= supportFlip
        REQUIRE(Str(f.registry.GetZone(town)->owner) == "CIV");
        REQUIRE(CountEvents(fired, ZESupportThreshold, town) == 1);
    }
}

TEST_CASE("ZoneRegistry - occupier/resistance sides survive save/load", "[game][guerrilla][save][load]")
{
    const std::filesystem::path dir = std::filesystem::current_path() / "tmp";
    std::filesystem::create_directories(dir);
    const std::filesystem::path archivePath = dir / "zone-registry-sides.bin";

    {
        RegistryFixture f;
        f.Load(kSwappableConfig, "NATO", "Partisans");
        REQUIRE(Str(f.registry.OccupierSide()) == "WEST");
        REQUIRE(Str(f.registry.ResistanceSide()) == "CIV");

        ParamArchiveSave ar(WorldSerializeVersion);
        REQUIRE(f.registry.Serialize(ar) == LSOK);
        REQUIRE(ar.SaveBin(archivePath.string().c_str()));
    }

    // fresh registry; on load the second pass rebuilds from config (empty in
    // this process) and then applies the saved sides on top
    ZoneRegistry loaded;
    {
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        ar.SecondPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
    }
    CHECK(Str(loaded.OccupierSide()) == "WEST");
    CHECK(Str(loaded.ResistanceSide()) == "CIV");

    std::filesystem::remove(archivePath);
}

TEST_CASE("ZoneRegistry - the side rebase is idempotent across save/load", "[game][guerrilla][save][load]")
{
    // LoadFromConfig re-runs on the load's second pass and the saved sides are
    // applied on top of it, so a rebase that is not a pure function of its
    // inputs drifts a little further on every reload. A single round-trip
    // would miss a drift that needs two hops to show - do three.
    {
        QIStream in(kPinnedConfig, strlen(kPinnedConfig));
        ExtParsMission.Parse(in);
    }
    const std::filesystem::path dir = std::filesystem::current_path() / "tmp";
    std::filesystem::create_directories(dir);
    const std::filesystem::path archivePath = dir / "zone-registry-rebase.bin";

    RegistryFixture f;
    // the occupier is rebased off GUER and the resistance onto it: both halves
    // of the pass are in flight
    f.Load(kPinnedConfig, "Partisans", "Soviets");
    const std::string occSide = Str(f.registry.OccupierSide());
    const std::string resSide = Str(f.registry.ResistanceSide());
    const std::string occFaction = Str(f.registry.OccupierFaction());
    const std::string resFaction = Str(f.registry.ResistanceFaction());
    REQUIRE(occSide != resSide);
    REQUIRE(occFaction == "Partisans");
    REQUIRE(resFaction == "Soviets");

    ZoneRegistry* current = &f.registry;
    ZoneRegistry loaded[3];
    for (int pass = 0; pass < 3; pass++)
    {
        {
            ParamArchiveSave ar(WorldSerializeVersion);
            REQUIRE(current->Serialize(ar) == LSOK);
            REQUIRE(ar.SaveBin(archivePath.string().c_str()));
        }
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded[pass].Serialize(ar) == LSOK);
        ar.SecondPass();
        REQUIRE(loaded[pass].Serialize(ar) == LSOK);

        INFO("round-trip " << pass);
        CHECK(Str(loaded[pass].OccupierSide()) == occSide);
        CHECK(Str(loaded[pass].ResistanceSide()) == resSide);
        CHECK(Str(loaded[pass].OccupierFaction()) == occFaction);
        CHECK(Str(loaded[pass].ResistanceFaction()) == resFaction);
        // RebindFactionSides ran on the load: the roster a side fields is the
        // roster that was picked, not whatever the config declared there
        const FactionRecord* res = loaded[pass].FindFactionForSide(resSide.c_str());
        REQUIRE(res != nullptr);
        CHECK(Str(res->className) == resFaction);
        current = &loaded[pass];
    }

    std::filesystem::remove(archivePath);
}

TEST_CASE("ZoneRegistry - a pre-rebase save without the faction keys still loads", "[game][guerrilla][save][load]")
{
    // occupierFaction/resistanceFaction are additive and presence-tolerant, so
    // no GuerrillaSaveVersion bump: a campaign saved before they existed
    // carries the two sides only and must keep whatever the config resolves.
    // (The archive writer omits any value equal to its default, so a registry
    // with no matched selections produces exactly that byte layout.)
    const char* defaultsConfig = "class CfgGuerrillaZones\n"
                                 "{\n"
                                 "    defaultOccupier = \"Soviets\"; defaultResistance = \"Partisans\";\n"
                                 "    class Zones { class A { name=\"A\"; owner=\"OCCUPIER\"; }; };\n"
                                 "};\n"
                                 "class CfgGuerrillaFactions\n"
                                 "{\n"
                                 "    class Soviets   { side=\"EAST\"; };\n"
                                 "    class Partisans { side=\"GUER\"; };\n"
                                 "};\n";
    {
        QIStream in(defaultsConfig, strlen(defaultsConfig));
        ExtParsMission.Parse(in);
    }
    const std::filesystem::path dir = std::filesystem::current_path() / "tmp";
    std::filesystem::create_directories(dir);
    const std::filesystem::path archivePath = dir / "zone-registry-no-faction-keys.bin";

    {
        // no CfgGuerrillaFactions at all -> both faction names stay empty ->
        // neither key is written
        const char* factionlessConfig = "class CfgGuerrillaZones\n"
                                        "{\n"
                                        "    class Zones { class A { name=\"A\"; owner=\"OCCUPIER\"; }; };\n"
                                        "};\n";
        RegistryFixture f;
        f.Load(factionlessConfig);
        REQUIRE(Str(f.registry.OccupierFaction()).empty());
        REQUIRE(Str(f.registry.ResistanceFaction()).empty());

        ParamArchiveSave ar(WorldSerializeVersion);
        REQUIRE(f.registry.Serialize(ar) == LSOK);
        REQUIRE(ar.SaveBin(archivePath.string().c_str()));
    }

    ZoneRegistry loaded;
    {
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded.Serialize(ar) == LSOK); // no error on the absent keys
        ar.SecondPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
    }
    CHECK(Str(loaded.OccupierSide()) == "EAST");
    CHECK(Str(loaded.ResistanceSide()) == "GUER");
    // absent keys leave the config-resolved picks in place rather than
    // blanking them
    CHECK(Str(loaded.OccupierFaction()) == "Soviets");
    CHECK(Str(loaded.ResistanceFaction()) == "Partisans");
    REQUIRE(loaded.FindFactionForSide("EAST") != nullptr);
    CHECK(Str(loaded.FindFactionForSide("EAST")->className) == "Soviets");

    std::filesystem::remove(archivePath);
}

TEST_CASE("ZoneRegistry - zone rows, handlers and the load notification survive save/load",
          "[game][guerrilla][save][load]")
{
    const std::filesystem::path dir = std::filesystem::current_path() / "tmp";
    std::filesystem::create_directories(dir);
    const std::filesystem::path archivePath = dir / "zone-registry-rows.bin";

    // The load's second pass rebuilds the static table via LoadFromConfig(),
    // which reads the global ExtParsMission - park the config there exactly
    // as SetMission's description.ext reparse would during a real load.
    {
        QIStream in(kDemoConfig, strlen(kDemoConfig));
        ExtParsMission.Parse(in);
    }

    {
        RegistryFixture f;
        f.Load(kDemoConfig);
        const int outpost = f.registry.FindZoneIndex("Outpost");
        const int village = f.registry.FindZoneIndex("Village");
        REQUIRE(outpost >= 0);
        REQUIRE(village >= 0);

        // mutate every serialized dynamic field away from its config value
        ZoneRecord* z = f.registry.GetZoneMutable(outpost);
        REQUIRE(z != nullptr);
        z->owner = "GUER";
        z->garrison = 3;
        z->income = 40;
        z->liveOccupiers = 2;
        z->capture = 33; // mid-consolidation progress must survive a reload
        z->revealed = true;
        z->recoverClock = 420; // D2 recovery clock (issue #71)
        // 70 >= supportFlip: the town is saved in the READY-waiting state
        f.registry.GetZoneMutable(village)->support = 70;
        f.registry.HeatRaise(outpost, 55);

        f.registry.SetEventHandler(ZECaptured, "gmEvtCaptured = gmEvtCaptured + [_this]");
        f.registry.SetEventHandler(ZESupportThreshold, "hSupport");
        f.registry.SetEventHandler(ZERevealed, "hRevealed");
        f.registry.SetEventHandler(ZECampaignLoaded, "hLoaded");
        f.registry.SetEventHandler(ZECaptureStarted, "hCapStart");
        f.registry.SetEventHandler(ZEContested, "hContested");
        f.registry.SetEventHandler(ZECaptureLost, "hCapLost");

        ParamArchiveSave ar(WorldSerializeVersion);
        REQUIRE(f.registry.Serialize(ar) == LSOK);
        REQUIRE(ar.SaveBin(archivePath.string().c_str()));
    }

    ZoneRegistry loaded;
    {
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        ar.SecondPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
    }

    // the static table came back from ExtParsMission, the dynamic rows from
    // the archive (matched by zone name)
    REQUIRE(loaded.NZones() == 4);
    const int outpost = loaded.FindZoneIndex("Outpost");
    const int village = loaded.FindZoneIndex("Village");
    REQUIRE(outpost >= 0);
    REQUIRE(village >= 0);

    const ZoneRecord* z = loaded.GetZone(outpost);
    CHECK(Str(z->owner) == "GUER");
    CHECK(z->garrison == Approx(3.0f));
    CHECK(z->income == Approx(40.0f));
    CHECK(z->heat == Approx(55.0f));
    CHECK(z->liveOccupiers == Approx(2.0f));
    CHECK(z->capture == Approx(33.0f));
    CHECK(z->revealed);
    CHECK(z->recoverClock == Approx(420.0f));
    CHECK(z->garrisonMax == Approx(8.0f)); // static, rebuilt from config
    CHECK(loaded.GetZone(village)->recoverClock == Approx(0.0f));
    CHECK(loaded.GetZone(village)->support == Approx(70.0f));
    // village had no capture in progress; the row default is 0
    CHECK(loaded.GetZone(village)->capture == Approx(0.0f));

    // the READY one-shot edge is reconstructed from the loaded support: a
    // town saved at/past supportFlip must NOT re-announce after the load
    {
        AutoArray<ZoneEventRecord> fired;
        ZoneTickInputs in = MakeInputs(loaded, village, -1);
        loaded.EvaluateTick(in, fired);
        CHECK(CountEvents(fired, ZESupportThreshold, village) == 0);
        CHECK(Str(loaded.GetZone(village)->owner) == "NEUTRAL"); // and no flip
    }

    CHECK(Str(loaded.GetEventHandler(ZECaptured)) == "gmEvtCaptured = gmEvtCaptured + [_this]");
    CHECK(Str(loaded.GetEventHandler(ZESupportThreshold)) == "hSupport");
    CHECK(Str(loaded.GetEventHandler(ZERevealed)) == "hRevealed");
    CHECK(Str(loaded.GetEventHandler(ZECampaignLoaded)) == "hLoaded");
    CHECK(Str(loaded.GetEventHandler(ZECaptureStarted)) == "hCapStart");
    CHECK(Str(loaded.GetEventHandler(ZEContested)) == "hContested");
    CHECK(Str(loaded.GetEventHandler(ZECaptureLost)) == "hCapLost");

    // the campaignLoaded notification is queued exactly once, carrying the
    // archive's save-format version
    int version = -1;
    CHECK(loaded.ConsumeCampaignLoaded(version));
    CHECK(version == GuerrillaSaveVersion);
    CHECK_FALSE(loaded.ConsumeCampaignLoaded(version));

    // scrub the process-wide mission config other tests expect to be empty
    ExtParsMission.Clear();
    std::filesystem::remove(archivePath);
}

TEST_CASE("ZoneRegistry - CollectTownNames lists the campaign's CITY zones: authored first, then seeded",
          "[game][guerrilla]")
{
    // The START TOWN cycler's list rule. Village is an authored CITY sitting on
    // top of the Houdan Names entry (deduped by distance), NearCamp is ~141 m
    // from the explicit Camp, Sainte 50 m from the authored OUTPOST (every
    // authored zone counts for the dedup, as in SeedCityZones), LeVille is an
    // Arma-style typed city, Rocher a typed non-town, Arudy a plain town.
    const char* config = "class CfgGuerrillaZones\n"
                         "{\n"
                         "    seedCities = 1;\n"
                         "    class Zones\n"
                         "    {\n"
                         "        class Camp    { name=\"Camp\";    type=\"CAMP\"; owner=\"GUER\"; "
                         "position[]={6500.0, 6500.0, 100.0}; };\n"
                         "        class Village { name=\"Village\"; type=\"CITY\"; owner=\"NEUTRAL\"; "
                         "position[]={3500.0, 4200.0, 35.0}; };\n"
                         "        class Post    { type=\"OUTPOST\"; owner=\"EAST\"; "
                         "position[]={9000.0, 9050.0, 10.0}; };\n"
                         "    };\n"
                         "};\n"
                         "class Names\n"
                         "{\n"
                         "    class Houdan   { name=\"Houdan\";   position[]={3500.0, 4200.0}; };\n"
                         "    class NearCamp { name=\"NearCamp\"; position[]={6600.0, 6400.0}; };\n"
                         "    class Sainte   { name=\"\";         position[]={9000.0, 9000.0}; };\n"
                         "    class LeVille  { name=\"Le Ville\"; type=\"NameCity\"; "
                         "position[]={12000.0, 12000.0}; };\n"
                         "    class Rocher   { name=\"Rocher\";   type=\"RockArea\"; "
                         "position[]={15000.0, 15000.0}; };\n"
                         "    class Arudy    { name=\"Arudy\";    position[]={2000.0, 9000.0}; };\n"
                         "};\n";

    SECTION("authored CITY zones first, then the seeded Names towns in Names order")
    {
        ParamFile file;
        QIStream in(config, strlen(config));
        file.Parse(in);
        AutoArray<RString> names;
        ZoneRegistry::CollectTownNames(file.FindEntry("CfgGuerrillaZones"), file.FindEntry("Names"), names);
        REQUIRE(names.Size() == 3);
        CHECK(Str(names[0]) == "Village");
        CHECK(Str(names[1]) == "Le Ville");
        CHECK(Str(names[2]) == "Arudy");
    }

    SECTION("the list IS the registry's CITY zone table, in its order")
    {
        RegistryFixture f;
        f.Load(config, nullptr, nullptr, "Names");
        AutoArray<RString> names;
        ZoneRegistry::CollectTownNames(f.file.FindEntry("CfgGuerrillaZones"), f.file.FindEntry("Names"), names);
        int cities = 0;
        for (int i = 0; i < f.registry.NZones(); i++)
        {
            const ZoneRecord* z = f.registry.GetZone(i);
            if (stricmp(z->type, "CITY") != 0)
            {
                continue;
            }
            REQUIRE(cities < names.Size());
            CHECK(Str(names[cities]) == Str(z->name));
            cities++;
        }
        CHECK(cities == names.Size());
    }

    SECTION("seedCities off: the authored CITY zones only")
    {
        std::string off(config);
        off.replace(off.find("seedCities = 1"), strlen("seedCities = 1"), "seedCities = 0");
        ParamFile file;
        QIStream in(off.c_str(), off.size());
        file.Parse(in);
        AutoArray<RString> names;
        ZoneRegistry::CollectTownNames(file.FindEntry("CfgGuerrillaZones"), file.FindEntry("Names"), names);
        REQUIRE(names.Size() == 1);
        CHECK(Str(names[0]) == "Village");
    }

    SECTION("null configs")
    {
        ParamFile file;
        QIStream in(config, strlen(config));
        file.Parse(in);
        AutoArray<RString> names;
        ZoneRegistry::CollectTownNames(nullptr, nullptr, names);
        CHECK(names.Size() == 0);
        ZoneRegistry::CollectTownNames(file.FindEntry("CfgGuerrillaZones"), nullptr, names);
        REQUIRE(names.Size() == 1);
        CHECK(Str(names[0]) == "Village");
        ZoneRegistry::CollectTownNames(nullptr, file.FindEntry("Names"), names);
        // no zones config = no seedCities key = Auto (issue #54 C3): the
        // Names towns are listed (the mission-time classifier may seed fewer)
        CHECK(names.Size() >= 1);
    }
}

TEST_CASE("ZoneRegistry - seedCities appends CITY zones from the world's Names", "[game][guerrilla]")
{
    // Houdan/Sainte are OFP-style entries (no type; Sainte with the common
    // empty name), LeVille is an Arma-style typed city, Rocher a typed
    // non-town, NearCamp sits ~141 m from the explicit Camp zone.
    const char* config = "class CfgGuerrillaZones\n"
                         "{\n"
                         "    seedCities = 1; seedCitySupport = 35;\n"
                         "    class Zones\n"
                         "    {\n"
                         "        class Camp { name=\"Camp\"; type=\"CAMP\"; owner=\"GUER\"; "
                         "position[]={6500.0, 6500.0, 100.0}; };\n"
                         "    };\n"
                         "};\n"
                         "class Names\n"
                         "{\n"
                         "    class Houdan   { name=\"Houdan\";   position[]={3500.0, 4200.0}; };\n"
                         "    class NearCamp { name=\"NearCamp\"; position[]={6600.0, 6400.0}; };\n"
                         "    class Sainte   { name=\"\";         position[]={9000.0, 9000.0}; };\n"
                         "    class LeVille  { name=\"Le Ville\"; type=\"NameCity\"; "
                         "position[]={12000.0, 12000.0}; };\n"
                         "    class Rocher   { name=\"Rocher\";   type=\"RockArea\"; "
                         "position[]={15000.0, 15000.0}; };\n"
                         "};\n";

    SECTION("seeded zone fields, type filter and dedup")
    {
        RegistryFixture f;
        f.Load(config, nullptr, nullptr, "Names");

        // Camp + Houdan + Sainte + LeVille; NearCamp deduped, Rocher filtered
        REQUIRE(f.registry.NZones() == 4);
        REQUIRE(f.registry.FindZoneIndex("NearCamp") == -1);
        REQUIRE(f.registry.FindZoneIndex("Rocher") == -1);

        const ZoneRecord* houdan = f.registry.GetZone(f.registry.FindZoneIndex("Houdan"));
        REQUIRE(houdan != nullptr);
        REQUIRE(Str(houdan->type) == "CITY");
        REQUIRE(Str(houdan->owner) == "NEUTRAL");
        REQUIRE(houdan->support == Approx(35.0f)); // seedCitySupport
        REQUIRE(houdan->income == Approx(0.0f));
        REQUIRE(houdan->heat == Approx(0.0f));
        REQUIRE(Str(houdan->marker) == "gmZoneCity_0");
        // the static seeded flag (OCCUPIER-FORCES.md 5.1): seeded towns only
        REQUIRE(houdan->seeded);
        REQUIRE_FALSE(f.registry.GetZone(f.registry.FindZoneIndex("Camp"))->seeded);
        // Names position[] is 2D map coords [x, z]; elevation 0
        REQUIRE(houdan->pos.X() == Approx(3500.0f));
        REQUIRE(houdan->pos.Z() == Approx(4200.0f));
        REQUIRE(houdan->pos.Y() == Approx(0.0f));

        // empty name falls back to the class name; markers keep counting
        const ZoneRecord* sainte = f.registry.GetZone(f.registry.FindZoneIndex("Sainte"));
        REQUIRE(sainte != nullptr);
        REQUIRE(Str(sainte->marker) == "gmZoneCity_1");

        // typed city-like locations pass the filter
        const ZoneRecord* leVille = f.registry.GetZone(f.registry.FindZoneIndex("Le Ville"));
        REQUIRE(leVille != nullptr);
        REQUIRE(Str(leVille->marker) == "gmZoneCity_2");
    }

    SECTION("seeding is Auto by default: with no landscape to classify against every town seeds")
    {
        // issue #54 C3: an absent seedCities key means Auto; the engine's
        // settlement probe (dry land + buildings) does the filtering, and
        // without one (these config-only tests) the pre-C3 answer stands
        const char* noSeedConfig = "class CfgGuerrillaZones\n"
                                   "{\n"
                                   "    class Zones\n"
                                   "    {\n"
                                   "        class Camp { name=\"Camp\"; position[]={6500.0, 6500.0, 100.0}; };\n"
                                   "    };\n"
                                   "};\n"
                                   "class Names\n"
                                   "{\n"
                                   "    class Houdan { name=\"Houdan\"; position[]={3500.0, 4200.0}; };\n"
                                   "};\n";
        RegistryFixture f;
        f.Load(noSeedConfig, nullptr, nullptr, "Names");
        REQUIRE(f.registry.Tuning().seedCities == ZoneTuning::SeedCities::Auto);
        REQUIRE(f.registry.NZones() == 2);
    }

    SECTION("total zone count is capped at MaxZones")
    {
        std::string bigConfig = "class CfgGuerrillaZones\n"
                                "{\n"
                                "    seedCities = 1;\n"
                                "    class Zones\n"
                                "    {\n"
                                "        class Camp { name=\"Camp\"; position[]={100.0, 100.0, 0.0}; };\n"
                                "    };\n"
                                "};\n"
                                "class Names\n"
                                "{\n";
        for (int i = 0; i < ZoneRegistry::MaxZones + 10; i++)
        {
            // 1 km apart on a row far from Camp - clear of the 300 m dedup
            bigConfig += "    class N" + std::to_string(i) + " { name=\"N" + std::to_string(i) + "\"; position[]={" +
                         std::to_string(5000 + i * 1000) + ".0, 50000.0}; };\n";
        }
        bigConfig += "};\n";

        RegistryFixture f;
        f.Load(bigConfig.c_str(), nullptr, nullptr, "Names");
        REQUIRE(f.registry.NZones() == ZoneRegistry::MaxZones);
    }
}

// ---------------------------------------------------------------------------
// plan 15: descriptor class resolution + role-diverse squad composition
// ---------------------------------------------------------------------------

namespace
{

// occupier with a full role kit and a 4-rung vehicle ladder; resistance with
// tiers only; civilians with two classes.  Deliberately references classes a
// FakeProbe can selectively "unship".
const char* kPlan15Config = "class CfgGuerrillaZones { class Zones { class A { name=\"A\"; }; }; };\n"
                            "class CfgGuerrillaFactions\n"
                            "{\n"
                            "    class East\n"
                            "    {\n"
                            "        side=\"EAST\";\n"
                            "        tiers[]={\"SoldierEB\",\"SoldierEG\",\"SoldierECrew\"};\n"
                            "        tierThresholds[]={3,5};\n"
                            "        tiersMG[]={\"SoldierEMG\",\"SoldierEMG\",\"SoldierEMG\"};\n"
                            "        tiersAT[]={\"SoldierELAW\",\"SoldierELAW\",\"SoldierELAW\"};\n"
                            "        tiersMedic[]={\"SoldierEMedic\",\"SoldierEMedic\",\"SoldierEMedic\"};\n"
                            "        tiersSniper[]={\"\",\"\",\"SoldierESniper\"};\n"
                            "        vehicles[]={\"UAZ\",\"Ural\",\"BMP\",\"T72\"};\n"
                            "        vehicleThresholds[]={3,6,8};\n"
                            "        officer=\"OfficerE\";\n"
                            "        baseWeapon=\"AK74\";\n"
                            "        baseMagazine=\"AK74\";\n"
                            "        lootSniperWeapon=\"SVDDragunov\";\n"
                            "        lootSniperMag=\"SVDDragunov\";\n"
                            "    };\n"
                            "    class Guer\n"
                            "    {\n"
                            "        side=\"GUER\";\n"
                            "        tiers[]={\"SoldierGB\"};\n"
                            "        officer=\"SoldierGB\";\n"
                            "        holdClass=\"SoldierGB\";\n"
                            "    };\n"
                            "    class Civ\n"
                            "    {\n"
                            "        side=\"CIV\";\n"
                            "        civClassCount=2;\n"
                            "        civClass1=\"Civilian\";\n"
                            "        civClass2=\"Civilian2\";\n"
                            "    };\n"
                            "};\n";

FakeProbe FullClassicProbe()
{
    FakeProbe probe;
    probe.vehicles = {"SoldierEB", "SoldierEG",      "SoldierECrew", "SoldierEMG", "SoldierELAW", "SoldierEMedic",
                      "OfficerE",  "SoldierESniper", "UAZ",          "Ural",       "BMP",         "T72",
                      "SoldierGB", "SoldierGFakeE",  "SoldierWB",    "Civilian",   "Civilian2",   "SoldierWCaptive"};
    probe.weapons = {"AK74", "SVDDragunov"};
    return probe;
}

void Unship(FakeProbe& probe, const char* className)
{
    probe.vehicles.erase(std::remove(probe.vehicles.begin(), probe.vehicles.end(), std::string(className)),
                         probe.vehicles.end());
}

// a settlement probe that rejects the listed names and counts its calls
struct CountingSettlement final : SettlementProbe
{
    std::vector<std::string> labels;
    mutable int calls = 0;
    bool IsSettlement(const char* name, const Vector3&) const override
    {
        calls++;
        for (const std::string& l : labels)
        {
            if (stricmp(l.c_str(), name) == 0)
            {
                return false;
            }
        }
        return true;
    }
};

} // namespace

TEST_CASE("ZoneRegistry - the occupier pool's settlement pass stores a verdict on each seeded town once",
          "[game][guerrilla][occupierforces]")
{
    // seedCities = 1 seeds every Names town without the probe; the pool's
    // pass (OCCUPIER-FORCES.md 5.1) then probes the seeded rows only
    const char* config = "class CfgGuerrillaZones\n"
                         "{\n"
                         "    seedCities = 1;\n"
                         "    class Zones\n"
                         "    {\n"
                         "        class Camp { name=\"Camp\"; type=\"CAMP\"; owner=\"GUER\"; "
                         "position[]={6500.0, 6500.0, 100.0}; };\n"
                         "        class Village { name=\"Village\"; type=\"CITY\"; owner=\"NEUTRAL\"; "
                         "position[]={1000.0, 1000.0, 0.0}; };\n"
                         "    };\n"
                         "};\n"
                         "class Names\n"
                         "{\n"
                         "    class Houdan { name=\"Houdan\"; position[]={3500.0, 4200.0}; };\n"
                         "    class Hamlet { name=\"Hamlet\"; position[]={9000.0, 9000.0}; };\n"
                         "};\n";
    RegistryFixture f;
    f.Load(config, nullptr, nullptr, "Names");
    const ZoneRecord* houdan = f.registry.GetZone(f.registry.FindZoneIndex("Houdan"));
    const ZoneRecord* hamlet = f.registry.GetZone(f.registry.FindZoneIndex("Hamlet"));
    const ZoneRecord* village = f.registry.GetZone(f.registry.FindZoneIndex("Village"));
    REQUIRE(houdan != nullptr);
    REQUIRE(hamlet != nullptr);
    REQUIRE(village != nullptr);
    CHECK(houdan->settlement == 0); // seeding (All) never probes
    CHECK(hamlet->settlement == 0);

    CountingSettlement probe;
    probe.labels = {"Hamlet", "Village"};
    CHECK(f.registry.ProbeSeededSettlements(probe) == 2);
    CHECK(probe.calls == 2); // the authored Village and the Camp are never probed
    CHECK(houdan->settlement == 1);
    CHECK(hamlet->settlement == -1);
    CHECK(village->settlement == 0);

    // a second pass finds every seeded row decided and probes nothing
    probe.labels = {"Houdan"};
    CHECK(f.registry.ProbeSeededSettlements(probe) == 0);
    CHECK(probe.calls == 2);
    CHECK(houdan->settlement == 1);
}

TEST_CASE("ZoneRegistry - plan-15 resolution keeps a fully-shipped descriptor verbatim", "[game][guerrilla]")
{
    FakeProbe probe = FullClassicProbe();
    RegistryFixture f;
    f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);

    REQUIRE(Str(f.registry.FactionTierClass("EAST", 1)) == "SoldierEB");
    REQUIRE(Str(f.registry.FactionTierClass("EAST", 10)) == "SoldierECrew");
    REQUIRE(Str(f.registry.FactionValue("EAST", "officer")) == "OfficerE");
    REQUIRE(Str(f.registry.FactionVehicle("EAST", 10)) == "T72");
    REQUIRE(Str(f.registry.FactionValue("CIV", "civClassCount")) == "2");
}

TEST_CASE("ZoneRegistry - plan-15 resolution substitutes unknown incoming faction data", "[game][guerrilla]")
{
    SECTION("missing tier falls back to the nearest resolved tier")
    {
        FakeProbe probe = FullClassicProbe();
        // the elite tier is not shipped by this package
        Unship(probe, "SoldierECrew");
        RegistryFixture f;
        f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 10)) == "SoldierEG"); // nearest lower rung
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 1)) == "SoldierEB");  // untouched
    }

    SECTION("missing officer falls back to tier 0")
    {
        FakeProbe probe = FullClassicProbe();
        Unship(probe, "OfficerE");
        RegistryFixture f;
        f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);
        REQUIRE(Str(f.registry.FactionValue("EAST", "officer")) == "SoldierEB");
    }

    SECTION("missing vehicle rung is dropped and the ladder compacts")
    {
        FakeProbe probe = FullClassicProbe();
        Unship(probe, "BMP");
        RegistryFixture f;
        f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);
        REQUIRE(Str(f.registry.FactionVehicle("EAST", 1)) == "UAZ");
        REQUIRE(Str(f.registry.FactionVehicle("EAST", 3)) == "Ural");
        REQUIRE(Str(f.registry.FactionVehicle("EAST", 6)) == "T72"); // BMP's WL6 rung inherited by T72
        REQUIRE(Str(f.registry.FactionVehicle("EAST", 10)) == "T72");
    }

    SECTION("GUER faction on a GUER-less package degrades along the built-in fallback list")
    {
        FakeProbe probe = FullClassicProbe();
        Unship(probe, "SoldierGB");
        RegistryFixture f;
        f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);
        // SoldierGFakeE is next on the GUER fallback list and "shipped"
        REQUIRE(Str(f.registry.FactionTierClass("GUER", 1)) == "SoldierGFakeE");
        REQUIRE(Str(f.registry.FactionValue("GUER", "officer")) == "SoldierGFakeE");
        REQUIRE(Str(f.registry.FactionValue("GUER", "holdClass")) == "SoldierGFakeE");
    }

    SECTION("unresolvable weapon and magazine keys fall back to baseWeapon / the weapon sibling")
    {
        FakeProbe probe = FullClassicProbe();
        probe.weapons = {"AK74"}; // no SVDDragunov in this package
        RegistryFixture f;
        f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);
        REQUIRE(Str(f.registry.FactionValue("EAST", "lootSniperWeapon")) == "AK74"); // baseWeapon
        REQUIRE(Str(f.registry.FactionValue("EAST", "lootSniperMag")) == "AK74");
    }

    SECTION("fully unresolvable CIV roster soft-disables the ambience layer")
    {
        FakeProbe probe = FullClassicProbe();
        Unship(probe, "Civilian");
        Unship(probe, "Civilian2");
        Unship(probe, "SoldierWCaptive");
        RegistryFixture f;
        f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);
        REQUIRE(Str(f.registry.FactionValue("CIV", "civClassCount")) == "0");
    }

    SECTION("a class with a config but no shape file is substituted like an absent one (issue #46 seam 4b)")
    {
        // The existence probe alone would keep these: the config carries the
        // class, only its .p3d is missing (the CoC_Diverdes shape in @LoBo).
        // Spawning such a class access-violates in Man::Init, so the
        // resolution pass must treat it exactly as a class the package lacks.
        FakeProbe probe = FullClassicProbe();
        probe.shapeless = {"SoldierECrew", "OfficerE"};
        RegistryFixture f;
        f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);
        REQUIRE(probe.Exists("CfgVehicles", "SoldierECrew"));                    // the config has it...
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 10)) == "SoldierEG");    // ...the ladder still skips it
        REQUIRE(Str(f.registry.FactionValue("EAST", "officer")) == "SoldierEB"); // and so does the plain key
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 1)) == "SoldierEB");     // shipped rungs untouched
    }
    SECTION("an existence-only probe keeps the old answer (Spawnable defaults to Exists)")
    {
        struct ExistsOnlyProbe final : ClassProbe
        {
            const FakeProbe& inner;
            explicit ExistsOnlyProbe(const FakeProbe& p) : inner(p) {}
            bool Exists(const char* bank, const char* className) const override
            {
                return inner.Exists(bank, className);
            }
        };
        FakeProbe full = FullClassicProbe();
        ExistsOnlyProbe probe(full);
        RegistryFixture f;
        f.Load(kPlan15Config, nullptr, nullptr, nullptr, &probe);
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 10)) == "SoldierECrew");
    }
    SECTION("no probe = no resolution (config-less unit-test path unchanged)")
    {
        RegistryFixture f;
        f.Load(kPlan15Config);
        REQUIRE(Str(f.registry.FactionTierClass("EAST", 10)) == "SoldierECrew");
        REQUIRE(Str(f.registry.FactionValue("EAST", "officer")) == "OfficerE");
    }

    SECTION("a rebased faction takes its fallbacks from the NEW side")
    {
        // Pins the LoadFromParams ordering the whole rebase depends on:
        // ResolveSideCollisions must run BEFORE ResolveFactionClasses, because
        // the resolution pass keys its candidate list off FactionRecord::side.
        // Reject is a WEST roster with an unshippable tier, picked as the
        // resistance on a GUER-pinned template - so it rebases to GUER, and
        // its fallback must come off the GUER list (SoldierGB), not the WEST
        // one (SoldierWB, deliberately unshipped by this package).
        const char* config = "class CfgGuerrillaZones\n"
                             "{\n"
                             "    playerSide = \"GUER\";\n"
                             "    class Zones { class A { name=\"A\"; owner=\"RESISTANCE\"; }; };\n"
                             "};\n"
                             "class CfgGuerrillaFactions\n"
                             "{\n"
                             "    class Reject  { side=\"WEST\"; tiers[]={\"NoSuchClass\"}; };\n"
                             "    class Soviets { side=\"EAST\"; tiers[]={\"SoldierEB\"}; };\n"
                             "};\n";
        FakeProbe probe = FullClassicProbe();
        Unship(probe, "SoldierWB");
        RegistryFixture f;
        f.Load(config, "Soviets", "Reject", nullptr, &probe);

        REQUIRE(Str(f.registry.ResistanceSide()) == "GUER");
        REQUIRE(Str(f.registry.ResistanceFaction()) == "Reject");
        REQUIRE(Str(f.registry.FactionTierClass("GUER", 1)) == "SoldierGB"); // the GUER fallback list
    }
}

TEST_CASE("ZoneRegistry - plan-15 resolution checks the forces* hull keys and clears a missing one",
          "[game][guerrilla][packages]")
{
    // the occupier force package overrides (OCCUPIER-FORCES.md 6.5) name
    // vehicle classes: a missing one is never substituted with a soldier, it
    // is cleared so the package falls back to the vehicles[] ladder
    std::string cfg = kPlan15Config;
    const std::string anchor = "        officer=\"OfficerE\";\n";
    const size_t at = cfg.find(anchor);
    REQUIRE(at != std::string::npos);
    cfg.insert(at, "        forcesTruck=\"Ural\";\n        forcesJet=\"Su25\";\n");
    SECTION("a shipped hull is kept verbatim")
    {
        FakeProbe probe = FullClassicProbe();
        probe.vehicles.push_back("Su25");
        RegistryFixture f;
        f.Load(cfg.c_str(), nullptr, nullptr, nullptr, &probe);
        CHECK(Str(f.registry.FactionValue("EAST", "forcesTruck")) == "Ural");
        CHECK(Str(f.registry.FactionValue("EAST", "forcesJet")) == "Su25");
    }
    SECTION("a missing hull is cleared, never replaced by tier 0")
    {
        FakeProbe probe = FullClassicProbe(); // no Su25 in this package
        RegistryFixture f;
        f.Load(cfg.c_str(), nullptr, nullptr, nullptr, &probe);
        CHECK(Str(f.registry.FactionValue("EAST", "forcesTruck")) == "Ural");
        CHECK(Str(f.registry.FactionValue("EAST", "forcesJet")) == "");
    }
}

TEST_CASE("ZoneRegistry - plan-15 squad composition", "[game][guerrilla]")
{
    RegistryFixture f;
    f.Load(kPlan15Config);

    SECTION("12-man garrison group composes the full template")
    {
        AutoArray<RString> squad;
        f.registry.FactionSquad("EAST", 1, 12, squad);
        REQUIRE(squad.Size() == 12);
        REQUIRE(Str(squad[0]) == "SoldierEB"); // leader slot (caller substitutes the officer)
        int mg = 0, at = 0, medic = 0, rifle = 0;
        for (int i = 0; i < squad.Size(); i++)
        {
            if (Str(squad[i]) == "SoldierEMG")
            {
                mg++;
            }
            else if (Str(squad[i]) == "SoldierELAW")
            {
                at++;
            }
            else if (Str(squad[i]) == "SoldierEMedic")
            {
                medic++;
            }
            else if (Str(squad[i]) == "SoldierEB")
            {
                rifle++;
            }
        }
        REQUIRE(mg == 2);
        REQUIRE(at == 2);
        REQUIRE(medic == 1);
        REQUIRE(rifle == 7); // tier 0 fields no sniper -> that slot stays a rifleman
    }

    SECTION("sniper slot only where the tier authors one")
    {
        AutoArray<RString> low, elite;
        f.registry.FactionSquad("EAST", 1, 12, low);
        f.registry.FactionSquad("EAST", 10, 12, elite);
        for (int i = 0; i < low.Size(); i++)
        {
            REQUIRE(Str(low[i]) != "SoldierESniper");
        }
        int sniper = 0;
        for (int i = 0; i < elite.Size(); i++)
        {
            if (Str(elite[i]) == "SoldierESniper")
            {
                sniper++;
            }
        }
        REQUIRE(sniper == 1);
    }

    SECTION("every size from 9 to 12 fields all the specialists its gates select")
    {
        struct Expected
        {
            int count, mg, at, medic, sniper;
        };
        // 11 is the tight one: 6 specialists leave fewer slots than the
        // riflemen that would otherwise space them out
        const Expected table[] = {{9, 2, 1, 1, 0}, {10, 2, 1, 1, 1}, {11, 2, 2, 1, 1}, {12, 2, 2, 1, 1}};
        for (const Expected& want : table)
        {
            AutoArray<RString> squad;
            f.registry.FactionSquad("EAST", 10, want.count, squad);
            int mg = 0, at = 0, medic = 0, sniper = 0;
            for (int i = 0; i < squad.Size(); i++)
            {
                const std::string cls = Str(squad[i]);
                mg += cls == "SoldierEMG";
                at += cls == "SoldierELAW";
                medic += cls == "SoldierEMedic";
                sniper += cls == "SoldierESniper";
            }
            INFO("squad size " << want.count);
            REQUIRE(squad.Size() == want.count);
            REQUIRE(Str(squad[0]) == "SoldierECrew"); // leader slot is never given to a specialist
            REQUIRE(mg == want.mg);
            REQUIRE(at == want.at);
            REQUIRE(medic == want.medic);
            REQUIRE(sniper == want.sniper);
        }
    }

    SECTION("small groups stay mixed but gated")
    {
        AutoArray<RString> three;
        f.registry.FactionSquad("EAST", 1, 3, three);
        REQUIRE(three.Size() == 3);
        REQUIRE(Str(three[0]) == "SoldierEB");
        REQUIRE(Str(three[1]) == "SoldierEMG"); // MG unlocks from 3 men
        REQUIRE(Str(three[2]) == "SoldierEB");  // AT gates at 5, medic at 6
    }

    SECTION("descriptor without role arrays composes the pre-plan-15 monoculture")
    {
        AutoArray<RString> squad;
        f.registry.FactionSquad("GUER", 1, 6, squad);
        REQUIRE(squad.Size() == 6);
        for (int i = 0; i < squad.Size(); i++)
        {
            REQUIRE(Str(squad[i]) == "SoldierGB");
        }
    }

    SECTION("unknown side / zero count come back empty")
    {
        AutoArray<RString> squad;
        f.registry.FactionSquad("WEST", 1, 6, squad);
        REQUIRE(squad.Size() == 0);
        f.registry.FactionSquad("EAST", 1, 0, squad);
        REQUIRE(squad.Size() == 0);
    }

    SECTION("deterministic: same inputs, same squad")
    {
        AutoArray<RString> a, b;
        f.registry.FactionSquad("EAST", 4, 9, a);
        f.registry.FactionSquad("EAST", 4, 9, b);
        REQUIRE(a.Size() == b.Size());
        for (int i = 0; i < a.Size(); i++)
        {
            REQUIRE(Str(a[i]) == Str(b[i]));
        }
    }
}

// ===========================================================================
// Occupier forces phase 4 (OCCUPIER-FORCES.md 7.2, 7.3, 11): the base
// recapture (occCapture, the remote tick, RevertBase, baseLost), the new
// zone events, standing and the phase-4 save fields.
// ===========================================================================

namespace
{

// a Camp, a town with an authored standing, a plain town, a post that the
// fixture hands to the resistance (Rebel, garrison 6), an occupier post and a
// far post (the "away" anchor)
const char* kBaseConfig = "class CfgGuerrillaZones\n"
                          "{\n"
                          "    class Zones\n"
                          "    {\n"
                          "        class Camp    { name=\"Camp\";    type=\"CAMP\";    owner=\"RESISTANCE\"; "
                          "position[]={1000.0, 1000.0, 0.0}; };\n"
                          "        class Town    { name=\"Town\";    type=\"CITY\";    owner=\"NEUTRAL\"; support=20; "
                          "standing=20; position[]={1000.0, 1300.0, 0.0}; };\n"
                          "        class Plain   { name=\"Plain\";   type=\"CITY\";    owner=\"NEUTRAL\"; support=20; "
                          "position[]={1300.0, 1300.0, 0.0}; };\n"
                          "        class Rebel   { name=\"Rebel\";   type=\"OUTPOST\"; owner=\"OCCUPIER\"; garrison=6; "
                          "position[]={2000.0, 2000.0, 0.0}; };\n"
                          "        class Post    { name=\"Post\";    type=\"OUTPOST\"; owner=\"OCCUPIER\"; garrison=4; "
                          "position[]={3000.0, 3000.0, 0.0}; };\n"
                          "        class FarPost { name=\"FarPost\"; type=\"OUTPOST\"; owner=\"OCCUPIER\"; garrison=4; "
                          "position[]={20000.0, 20000.0, 0.0}; };\n"
                          "    };\n"
                          "};\n";

std::string BaseConfigWith(const char* keys)
{
    std::string cfg = kBaseConfig;
    const std::string anchor = "class CfgGuerrillaZones\n{\n";
    cfg.insert(anchor.size(), std::string("    ") + keys + "\n");
    return cfg;
}

struct BaseFixture
{
    std::string text;
    RegistryFixture f;
    int camp = -1, town = -1, plain = -1, rebel = -1, post = -1, farPost = -1;

    // Rebel is authored OCCUPIER and handed to the resistance here, as a
    // capture leaves it (income tap open, no reserve)
    void Load(const std::string& config)
    {
        text = config;
        f.Load(text.c_str());
        camp = f.registry.FindZoneIndex("Camp");
        town = f.registry.FindZoneIndex("Town");
        plain = f.registry.FindZoneIndex("Plain");
        rebel = f.registry.FindZoneIndex("Rebel");
        post = f.registry.FindZoneIndex("Post");
        farPost = f.registry.FindZoneIndex("FarPost");
        REQUIRE(farPost >= 0);
        Z(rebel).owner = f.registry.ResistanceSide();
        Z(rebel).garrison = 0;
        Z(rebel).income = 25;
    }
    ZoneRecord& Z(int i) { return *f.registry.GetZoneMutable(i); }
    // the player at zone `at` (-1: far away); occ occupiers / hold fighters,
    // an abstract holding force and its settled bodies, all at Rebel
    ZoneTickInputs Inputs(int at, int occ, int hold, int abstractOcc = 0, int settle = 0)
    {
        ZoneTickInputs in = MakeInputs(f.registry, at >= 0 ? at : farPost, -1);
        const int n = f.registry.NZones();
        in.guerHold.Resize(n);
        in.abstractOcc.Resize(n);
        in.settleOcc.Resize(n);
        for (int i = 0; i < n; i++)
        {
            in.guerHold[i] = 0;
            in.abstractOcc[i] = 0;
            in.settleOcc[i] = 0;
        }
        in.occCount[rebel] = occ;
        in.guerHold[rebel] = hold;
        in.abstractOcc[rebel] = abstractOcc;
        in.settleOcc[rebel] = settle;
        return in;
    }
};

} // namespace

TEST_CASE("ZoneRegistry - base recapture: the key follows occupierForces unless authored", "[game][guerrilla]")
{
    BaseFixture dflt;
    dflt.Load(kBaseConfig);
    CHECK(dflt.f.registry.Tuning().baseRetake); // phase 7: occupierForces defaults on
    BaseFixture off;
    off.Load(BaseConfigWith("occupierForces = 0;"));
    CHECK_FALSE(off.f.registry.Tuning().baseRetake);
    AutoArray<ZoneEventRecord> fired;
    // with the key off a liberated post is permanent (the old decision R)
    Ticks(off.f.registry, off.Inputs(off.rebel, 3, 0), fired, 20);
    CHECK(off.Z(off.rebel).occCapture == Approx(0.0f));
    CHECK(Str(off.Z(off.rebel).owner) == "GUER");

    BaseFixture on;
    on.Load(BaseConfigWith("occupierForces = 1;"));
    CHECK(on.f.registry.Tuning().baseRetake);
    BaseFixture own;
    own.Load(BaseConfigWith("occupierForces = 1; baseRetake = 0;"));
    CHECK_FALSE(own.f.registry.Tuning().baseRetake);
    BaseFixture solo;
    solo.Load(BaseConfigWith("baseRetake = 1;"));
    CHECK(solo.f.registry.Tuning().baseRetake);
}

TEST_CASE("ZoneRegistry - base recapture: occCapture rises in its own field, freezes, decays", "[game][guerrilla]")
{
    BaseFixture b;
    b.Load(BaseConfigWith("baseRetake = 1;"));
    ZoneRecord& z = b.Z(b.rebel);
    AutoArray<ZoneEventRecord> fired;

    // one occupier, no hold presence: captureRate (6) x 1 per tick; the
    // player's meter and his events stay untouched
    b.f.registry.EvaluateTick(b.Inputs(b.rebel, 1, 0), fired);
    CHECK(z.occCapture == Approx(6.0f));
    CHECK(z.capture == Approx(0.0f));
    CHECK(CountEvents(fired, ZECaptureStarted, b.rebel) == 0);
    // three or more: the crew cap (x3)
    b.f.registry.EvaluateTick(b.Inputs(b.rebel, 5, 0), fired);
    CHECK(z.occCapture == Approx(24.0f));
    // a hold squad freezes it (both present)
    Ticks(b.f.registry, b.Inputs(b.rebel, 5, 3), fired, 5);
    CHECK(z.occCapture == Approx(24.0f));
    CHECK(z.contestedLastTick);
    CHECK(CountEvents(fired, ZEContested, b.rebel) == 0);
    // the resistance alone re-secures fast (captureDecayDefended 10)
    b.f.registry.EvaluateTick(b.Inputs(b.rebel, 0, 3), fired);
    CHECK(z.occCapture == Approx(14.0f));
    // nobody: the slow fade (captureDecayAbandoned 2), off-screen too
    b.f.registry.EvaluateTick(b.Inputs(-1, 0, 0), fired);
    CHECK(z.occCapture == Approx(12.0f));
    CHECK(z.lastRemote);
    Ticks(b.f.registry, b.Inputs(-1, 0, 0), fired, 10);
    CHECK(z.occCapture == Approx(0.0f));
    CHECK(Str(z.owner) == "GUER");
    CHECK(CountEvents(fired, ZEBaseLost, b.rebel) == 0);
    CHECK(CountEvents(fired, ZECaptureLost, b.rebel) == 0);
    // a held base with only its hold squad is not ticked (no remote count)
    b.f.registry.EvaluateTick(b.Inputs(-1, 0, 3), fired);
    CHECK_FALSE(z.lastRemote);
    CHECK_FALSE(z.contestedLastTick);
}

TEST_CASE("ZoneRegistry - base recapture: an abstract force ticks it off-screen; at 100 the base reverts",
          "[game][guerrilla]")
{
    BaseFixture b;
    b.Load(BaseConfigWith("baseRetake = 1;"));
    ZoneRecord& z = b.Z(b.rebel);
    AutoArray<ZoneEventRecord> fired;
    // a holding BASE force of 4 (abstractOcc) with the player far away: the
    // remote tick opens and the meter runs at the crew cap
    ZoneTickInputs in = b.Inputs(-1, 0, 0, 4, 4);
    b.f.registry.EvaluateTick(in, fired);
    CHECK(z.lastRemote);
    CHECK(z.occCapture == Approx(18.0f));
    Ticks(b.f.registry, in, fired, 5); // 18 per tick: 100 on the sixth tick
    CHECK(CountEvents(fired, ZEBaseLost, b.rebel) == 1);
    CHECK(Str(z.owner) == "EAST"); // the authored OCCUPIER token
    CHECK(z.income == Approx(0.0f)); // the tap closes
    CHECK(z.occCapture == Approx(0.0f));
    CHECK(z.capture == Approx(0.0f));
    CHECK(z.lostCount == 1);
    // the holding force's 4 bodies settle first, the rest of the room is a
    // pool deposit (the pool is inert here: it passes through)
    CHECK(z.garrison == Approx(6.0f));
    CHECK(z.revertRefill == 2);
    // the occupier's post again: no more base ticks
    Ticks(b.f.registry, in, fired, 3);
    CHECK(CountEvents(fired, ZEBaseLost, b.rebel) == 1);

    // the player re-captures it: ZECaptured again, lostCount kept ("Retaken")
    z.garrison = 0;
    ZoneTickInputs take = MakeInputs(b.f.registry, b.rebel, b.rebel, 3);
    Ticks(b.f.registry, take, fired, 10);
    CHECK(Str(z.owner) == "GUER");
    CHECK(CountEvents(fired, ZECaptured, b.rebel) == 1);
    CHECK(z.lostCount == 1);
    CHECK(z.income == Approx(25.0f)); // the defensive income < 1 rule reopens the tap
}

TEST_CASE("ZoneRegistry - L10: a revert before the first zone tick since a load goes pending", "[game][guerrilla]")
{
    BaseFixture b;
    b.Load(BaseConfigWith("baseRetake = 1;"));
    AutoArray<ZoneEventRecord> fired;
    // no tick yet (a load clears the tick's player): nobody knows where the
    // player stands, so the refill never lands as reserve beside him
    REQUIRE_FALSE(b.f.registry.TickSeen());
    REQUIRE(b.f.registry.RevertBase(b.rebel, fired, 9));
    CHECK(b.Z(b.rebel).garrison == Approx(0.0f));
    CHECK(b.Z(b.rebel).pending == 6);
    // after a tick that saw him far away the same write is reserve
    b.Z(b.rebel).owner = "GUER";
    b.Z(b.rebel).pending = 0;
    b.Z(b.rebel).pendingOrigin = -1;
    b.f.registry.NoteTickPlayer(true, 99999.0f, 99999.0f);
    REQUIRE(b.f.registry.RevertBase(b.rebel, fired, 9));
    CHECK(b.Z(b.rebel).garrison == Approx(6.0f));
    CHECK(b.Z(b.rebel).pending == 0);
    // and beside him it is pending again
    b.Z(b.rebel).owner = "GUER";
    b.Z(b.rebel).garrison = 0;
    b.f.registry.NoteTickPlayer(true, b.Z(b.rebel).pos.X(), b.Z(b.rebel).pos.Z());
    REQUIRE(b.f.registry.RevertBase(b.rebel, fired, 9));
    CHECK(b.Z(b.rebel).pending == 6);
    // a Clear (as at a load) forgets the tick
    b.f.registry.Clear();
    CHECK_FALSE(b.f.registry.TickSeen());
}

TEST_CASE("ZoneRegistry - RevertBase refuses towns, occupier posts and the camp; settled surplus", "[game][guerrilla]")
{
    BaseFixture b;
    b.Load(BaseConfigWith("baseRetake = 1;"));
    AutoArray<ZoneEventRecord> fired;
    CHECK_FALSE(b.f.registry.RevertBase(b.post, fired));
    CHECK_FALSE(b.f.registry.RevertBase(b.camp, fired)); // a CAMP is not a base (CampaignEnd::IsMilitaryType)
    b.Z(b.town).owner = "GUER";
    CHECK_FALSE(b.f.registry.RevertBase(b.town, fired));
    CHECK(fired.Size() == 0);
    CHECK(b.f.registry.IsHeldBase(b.Z(b.rebel)));
    CHECK_FALSE(b.f.registry.IsHeldBase(b.Z(b.camp)));
    // 9 settled bodies into a room of 6: 6 stay (the surplus goes to the pool)
    b.f.registry.NoteTickPlayer(true, 99999.0f, 99999.0f); // a zone tick saw the player far away
    REQUIRE(b.f.registry.RevertBase(b.rebel, fired, 9));
    CHECK(b.Z(b.rebel).garrison == Approx(6.0f));
    CHECK(b.Z(b.rebel).revertRefill == 0);
    CHECK(CountEvents(fired, ZEBaseLost, b.rebel) == 1);
}

TEST_CASE("ZoneRegistry - the phase-4 zone events and the authored standing", "[game][guerrilla]")
{
    CHECK(ZoneRegistry::EventTypeFromName("baseLost") == ZEBaseLost);
    CHECK(ZoneRegistry::EventTypeFromName("hqLost") == ZEHqLost);
    CHECK(ZoneRegistry::EventTypeFromName("BASELOST") == ZEBaseLost);
    BaseFixture b;
    b.Load(kBaseConfig);
    // standing: authored per CITY, default 50, clamped to 0..100
    CHECK(b.Z(b.town).standing == Approx(20.0f));
    CHECK(b.Z(b.plain).standing == Approx(50.0f));
    CHECK(b.Z(b.rebel).struckUntil == Approx(0.0f));
    std::string high = kBaseConfig;
    high.replace(high.find("standing=20"), 11, "standing=900");
    BaseFixture c;
    c.Load(high);
    CHECK(c.Z(c.town).standing == Approx(100.0f));
}

TEST_CASE("ZoneRegistry - occCapture, standing, struckUntil, lostCount and the new handlers survive save/load",
          "[game][guerrilla][save][load]")
{
    const std::filesystem::path dir = std::filesystem::current_path() / "tmp";
    std::filesystem::create_directories(dir);
    const std::filesystem::path archivePath = dir / "zone-registry-phase4.bin";
    {
        QIStream in(kBaseConfig, strlen(kBaseConfig));
        ExtParsMission.Parse(in);
    }
    {
        BaseFixture b;
        b.Load(kBaseConfig);
        b.Z(b.rebel).occCapture = 42.0f;
        b.Z(b.rebel).lostCount = 2;
        b.Z(b.town).standing = 12.5f;
        b.Z(b.plain).struckUntil = 4321.0f;
        // the settlement verdict rides on the row (OCCUPIER-FORCES.md 5.1)
        b.Z(b.town).settlement = -1;
        b.Z(b.plain).settlement = 1;
        b.f.registry.SetEventHandler(ZEBaseLost, "hBase");
        b.f.registry.SetEventHandler(ZEHqLost, "hHq");
        ParamArchiveSave ar(WorldSerializeVersion);
        REQUIRE(b.f.registry.Serialize(ar) == LSOK);
        REQUIRE(ar.SaveBin(archivePath.string().c_str()));
    }
    ZoneRegistry loaded;
    {
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        ar.SecondPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
    }
    const ZoneRecord* rebel = loaded.GetZone(loaded.FindZoneIndex("Rebel"));
    const ZoneRecord* town = loaded.GetZone(loaded.FindZoneIndex("Town"));
    const ZoneRecord* plain = loaded.GetZone(loaded.FindZoneIndex("Plain"));
    REQUIRE(rebel != nullptr);
    REQUIRE(town != nullptr);
    REQUIRE(plain != nullptr);
    CHECK(rebel->occCapture == Approx(42.0f));
    CHECK(rebel->lostCount == 2);
    CHECK(town->standing == Approx(12.5f));
    CHECK(plain->standing == Approx(50.0f));
    CHECK(plain->struckUntil == Approx(4321.0f));
    CHECK(town->settlement == -1);
    CHECK(plain->settlement == 1);
    CHECK(rebel->settlement == 0); // never probed: absent from the row, the default stays
    CHECK(Str(loaded.GetEventHandler(ZEBaseLost)) == "hBase");
    CHECK(Str(loaded.GetEventHandler(ZEHqLost)) == "hHq");
    ExtParsMission.Clear();
    std::filesystem::remove(archivePath);
}

// ===========================================================================
// Occupier forces phase 6 (OCCUPIER-FORCES.md 7.3, D17, D18, D21): the town
// strike's effects, the strike window and the townStruck event.
// ===========================================================================

namespace
{

// a struck town (held), a town 1.5 km away, one exactly 2 km away, one
// 2.1 km away, a town already near the floor 1 km away, and an occupier post
// beside the struck town (not a CITY: the ring never touches it)
const char* kStrikeConfig = "class CfgGuerrillaZones\n"
                            "{\n"
                            "    class Zones\n"
                            "    {\n"
                            "        class Camp   { name=\"Camp\";   type=\"CAMP\";    owner=\"RESISTANCE\"; "
                            "position[]={9000.0, 9000.0, 0.0}; };\n"
                            "        class Struck { name=\"Struck\"; type=\"CITY\";    owner=\"RESISTANCE\"; support=80; "
                            "standing=80; position[]={1000.0, 1000.0, 0.0}; };\n"
                            "        class Near   { name=\"Near\";   type=\"CITY\";    owner=\"NEUTRAL\"; support=60; "
                            "standing=60; position[]={2500.0, 1000.0, 0.0}; };\n"
                            "        class Edge   { name=\"Edge\";   type=\"CITY\";    owner=\"NEUTRAL\"; support=60; "
                            "standing=60; position[]={3000.0, 1000.0, 0.0}; };\n"
                            "        class Far    { name=\"Far\";    type=\"CITY\";    owner=\"NEUTRAL\"; support=60; "
                            "standing=60; position[]={3100.0, 1000.0, 0.0}; };\n"
                            "        class Low    { name=\"Low\";    type=\"CITY\";    owner=\"NEUTRAL\"; support=5; "
                            "standing=5; position[]={1000.0, 2000.0, 0.0}; };\n"
                            "        class Post   { name=\"Post\";   type=\"OUTPOST\"; owner=\"OCCUPIER\"; garrison=4; "
                            "position[]={1200.0, 1000.0, 0.0}; };\n"
                            "    };\n"
                            "};\n";

} // namespace

TEST_CASE("ZoneRegistry - a town strike: -40 / -40 there, -10 / -10 within 2 km, floors, stamp and event",
          "[game][guerrilla][occupierforces]")
{
    RegistryFixture f;
    f.Load(kStrikeConfig);
    REQUIRE(f.registry.IsActive());
    ZoneRegistry& r = f.registry;
    const int struck = r.FindZoneIndex("Struck");
    auto Z = [&r](const char* name) -> ZoneRecord& { return *r.GetZoneMutable(r.FindZoneIndex(name)); };
    Z("Struck").heat = 20;
    const float heatPost = Z("Post").heat;
    CHECK(ZoneRegistry::EventTypeFromName("townStruck") == ZETownStruck);
    CHECK_FALSE(r.IsStruck(struck, 100.0f));

    AutoArray<ZoneEventRecord> fired;
    const int ring = r.ApplyStrike(struck, VZero, 100.0f, fired);
    CHECK(ring == 3); // Near, Edge (exactly 2 km) and Low; not Far
    CHECK(Z("Struck").support == Approx(40.0f));
    CHECK(Z("Struck").standing == Approx(40.0f));
    CHECK(Z("Struck").heat == Approx(35.0f));
    CHECK(Z("Struck").struckUntil == Approx(1300.0f));
    CHECK(Z("Near").support == Approx(50.0f));
    CHECK(Z("Near").standing == Approx(50.0f));
    CHECK(Z("Edge").support == Approx(50.0f));
    CHECK(Z("Far").support == Approx(60.0f)); // 2.1 km: untouched
    CHECK(Z("Far").standing == Approx(60.0f));
    CHECK(Z("Low").support == Approx(0.0f)); // floors at 0
    CHECK(Z("Low").standing == Approx(0.0f));
    CHECK(Z("Near").struckUntil == Approx(0.0f)); // the ring is not stamped
    CHECK(Z("Post").heat == Approx(heatPost));
    REQUIRE(fired.Size() == 1);
    CHECK(fired[0].type == ZETownStruck);
    CHECK(fired[0].zoneIndex == struck);
    // the strike window
    CHECK(r.IsStruck(struck, 100.0f));
    CHECK(r.IsStruck(struck, 1299.0f));
    CHECK_FALSE(r.IsStruck(struck, 1300.0f));
    CHECK_FALSE(r.IsStruck(r.FindZoneIndex("Near"), 200.0f));
    // a second strike floors the town and restamps it
    r.ApplyStrike(struck, VZero, 500.0f, fired);
    CHECK(Z("Struck").support == Approx(0.0f));
    CHECK(Z("Struck").standing == Approx(0.0f));
    CHECK(Z("Struck").struckUntil == Approx(1700.0f));
    CHECK(Z("Near").support == Approx(40.0f));
}

TEST_CASE("ZoneRegistry - a strike on a base or a reported position cuts the ring only",
          "[game][guerrilla][occupierforces]")
{
    RegistryFixture f;
    f.Load(kStrikeConfig);
    ZoneRegistry& r = f.registry;
    auto Z = [&r](const char* name) -> ZoneRecord& { return *r.GetZoneMutable(r.FindZoneIndex(name)); };
    AutoArray<ZoneEventRecord> fired;
    // the base opener: Post is no CITY; the ring is centred on it (Struck at
    // 200 m, Near 1.3 km, Edge 1.8 km, Far 1.9 km, Low 1.02 km)
    CHECK(r.ApplyStrike(r.FindZoneIndex("Post"), VZero, 10.0f, fired) == 5);
    CHECK(fired.Size() == 0); // no townStruck, no stamp
    CHECK(Z("Struck").support == Approx(70.0f));
    CHECK(Z("Struck").struckUntil == Approx(0.0f));
    CHECK(Z("Far").support == Approx(50.0f));
    // a reported position outside every zone (index -1): the ring around it
    CHECK(r.ApplyStrike(-1, Vector3(5200.0f, 0.0f, 1000.0f), 10.0f, fired) == 0);
    CHECK(r.ApplyStrike(-1, Vector3(4500.0f, 0.0f, 1000.0f), 10.0f, fired) == 3); // Near, Edge, Far
    CHECK(Z("Far").support == Approx(40.0f));
    // nowhere at all: nothing
    CHECK(r.ApplyStrike(-1, VZero, 10.0f, fired) == 0);
}

TEST_CASE("ZoneRegistry - D18: a struck held town does not recover without presence",
          "[game][guerrilla][occupierforces]")
{
    RegistryFixture f;
    f.Load(kStrikeConfig);
    ZoneRegistry& r = f.registry;
    const int struck = r.FindZoneIndex("Struck");
    AutoArray<ZoneEventRecord> fired;
    r.ApplyStrike(struck, VZero, 0.0f, fired);
    const float after = r.GetZone(struck)->support;
    // nobody there: the town stays weakened
    ZoneTickInputs empty = MakeInputs(r, -1, -1);
    Ticks(r, empty, fired, 20);
    CHECK(r.GetZone(struck)->support <= after + 1e-3f);
    CHECK(r.GetZone(struck)->standing == Approx(40.0f));
}

TEST_CASE("ZoneRegistry - the townStruck handler survives save/load", "[game][guerrilla][save][load]")
{
    const std::filesystem::path dir = std::filesystem::current_path() / "tmp";
    std::filesystem::create_directories(dir);
    const std::filesystem::path archivePath = dir / "zone-registry-phase6.bin";
    {
        QIStream in(kStrikeConfig, strlen(kStrikeConfig));
        ExtParsMission.Parse(in);
    }
    {
        RegistryFixture f;
        f.Load(kStrikeConfig);
        f.registry.SetEventHandler(ZETownStruck, "hStruck");
        AutoArray<ZoneEventRecord> fired;
        f.registry.ApplyStrike(f.registry.FindZoneIndex("Struck"), VZero, 50.0f, fired);
        ParamArchiveSave ar(WorldSerializeVersion);
        REQUIRE(f.registry.Serialize(ar) == LSOK);
        REQUIRE(ar.SaveBin(archivePath.string().c_str()));
    }
    ZoneRegistry loaded;
    {
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        ar.SecondPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
    }
    const ZoneRecord* z = loaded.GetZone(loaded.FindZoneIndex("Struck"));
    REQUIRE(z != nullptr);
    CHECK(z->struckUntil == Approx(1250.0f));
    CHECK(z->support == Approx(40.0f));
    CHECK(z->standing == Approx(40.0f));
    CHECK(loaded.IsStruck(loaded.FindZoneIndex("Struck"), 1000.0f));
    CHECK(Str(loaded.GetEventHandler(ZETownStruck)) == "hStruck");
    ExtParsMission.Clear();
    std::filesystem::remove(archivePath);
}

// ---------------------------------------------------------------------------
// issue #76: the AIRFIELD / SEAPORT seed (BaseWorldProbe + BaseDetect)
// ---------------------------------------------------------------------------

namespace
{

// land west of x = 9000 (20 m up), sea east of it (5 m down)
struct CoastHeight final : HeightField
{
    float Height(float x, float /*z*/) const override { return x < 9000.0f ? 20.0f : -5.0f; }
};

// a synthetic world: one ILS strip (touchdown [4000, 4000], runway west to
// [3200, 4000], apron [3500, 4100]) and a concrete quay pair on the coast
// at [9000, 6025].  enabled = false stands in for a headless run.
struct FakeBaseWorld final : BaseWorldProbe
{
    CoastHeight height;
    bool enabled = true;
    mutable int calls = 0;
    bool Gather(BaseDetectInputs& in) const override
    {
        calls++;
        if (!enabled)
        {
            return false;
        }
        in.worldClass = "Testland";
        in.worldDisplay = "Testland";
        in.worldSize = 12800.0f;
        in.height = &height;
        IlsEntry e;
        e.x = 4000.0f;
        e.z = 4000.0f;
        e.dirX = 1.0f;
        e.dirZ = 0.0f;
        e.taxiOff.push_back(ScaffoldPoint{3200.0f, 4000.0f});
        e.taxiIn.push_back(ScaffoldPoint{3500.0f, 4100.0f});
        e.taxiIn.push_back(ScaffoldPoint{3600.0f, 4100.0f});
        e.source = "CfgWorlds >> Testland";
        in.ils.push_back(e);
        DetectObject pier;
        pier.x = 9010.0f;
        pier.z = 6000.0f;
        pier.model = "data3d\\molo_beton.p3d";
        in.objects.push_back(pier);
        DetectObject quay;
        quay.x = 8990.0f;
        quay.z = 6050.0f;
        quay.model = "data3d\\molo_krychle.p3d";
        in.objects.push_back(quay);
        // houses: Portville is a settlement, so it may name the harbour
        // (BaseDetect names bases after settlements only, never a bare label)
        for (int i = 0; i < 3; i++)
        {
            DetectObject house;
            house.x = 8000.0f + 30.0f * (float)i;
            house.z = 6000.0f;
            house.model = "data3d\\dum01.p3d";
            house.radius = 9.0f;
            in.objects.push_back(house);
        }
        return true;
    }
};

// defaultIncome 30 so the seeded income is visibly the tuning's; no authored
// AIRFIELD / SEAPORT, so seedBases resolves on by default
const char* kBaseSeedConfig = "class CfgGuerrillaZones\n"
                              "{\n"
                              "    defaultIncome = 30;\n"
                              "    class Zones\n"
                              "    {\n"
                              "        class Camp { name=\"Camp\"; type=\"CAMP\"; owner=\"RESISTANCE\"; "
                              "position[]={1000.0, 1000.0, 20.0}; };\n"
                              "        class Post { name=\"Post\"; type=\"OUTPOST\"; owner=\"OCCUPIER\"; garrison=4; "
                              "position[]={6000.0, 6000.0, 20.0}; };\n"
                              "    };\n"
                              "};\n"
                              "class Names\n"
                              "{\n"
                              "    class Hilltop     { name=\"Hilltop\"; position[]={3550.0, 4150.0}; };\n"
                              "    class Portville   { name=\"Portville\";    position[]={8000.0, 6000.0}; };\n"
                              "    class Eastend     { name=\"Eastend\";      position[]={7000.0, 2000.0}; };\n"
                              "};\n"
                              "class CfgGuerrillaFactions\n"
                              "{\n"
                              "    class East { side=\"EAST\"; tiers[]={\"SoldierEB\"}; };\n"
                              "    class Guer { side=\"GUER\"; holdClass=\"SoldierGB\"; };\n"
                              "};\n";

struct SeedBaseFixture
{
    ParamFile file;
    ZoneRegistry registry;
    FakeBaseWorld world;

    void Load(const std::string& config, bool names = true)
    {
        QIStream in(config.c_str(), config.size());
        file.Parse(in);
        registry.LoadFromParams(file.FindEntry("CfgGuerrillaZones"), file.FindEntry("CfgGuerrillaFactions"), nullptr,
                                nullptr, names ? file.FindEntry("Names") : nullptr, nullptr, nullptr, &world);
    }
    const ZoneRecord* Z(const char* name) const { return registry.GetZone(registry.FindZoneIndex(name)); }
};

std::string WithKey(const std::string& config, const char* key)
{
    std::string s(config);
    const std::string anchor = "defaultIncome = 30;";
    s.replace(s.find(anchor), anchor.size(), anchor + " " + key);
    return s;
}

std::string WithZone(const std::string& config, const char* zoneLine)
{
    std::string s(config);
    const std::string anchor = "    };\n};\nclass Names";
    s.insert(s.find(anchor), zoneLine);
    return s;
}

std::string ArrStr(const GameValue& v)
{
    return Str((RString)(GameStringType)v);
}

} // namespace

TEST_CASE("ZoneRegistry - seedBases resolves on without an authored AIRFIELD / SEAPORT (issue #76)",
          "[game][guerrilla][zones][bases]")
{
    auto read = [](const std::string& config) {
        ParamFile file;
        QIStream in(config.c_str(), config.size());
        file.Parse(in);
        return ZoneRegistry::ReadSeedBases(file.FindEntry("CfgGuerrillaZones"));
    };
    CHECK(read(kBaseSeedConfig));
    CHECK_FALSE(ZoneRegistry::ReadSeedBases(nullptr));
    const char* airfield = "        class AF { name=\"AF\"; type=\"AIRFIELD\"; owner=\"OCCUPIER\"; "
                           "position[]={100.0, 100.0, 0.0}; };\n";
    const char* seaport = "        class SP { name=\"SP\"; type=\"SEAPORT\"; owner=\"OCCUPIER\"; "
                          "position[]={100.0, 100.0, 0.0}; };\n";
    CHECK_FALSE(read(WithZone(kBaseSeedConfig, airfield)));
    CHECK_FALSE(read(WithZone(kBaseSeedConfig, seaport)));
    // the explicit key wins both ways
    CHECK_FALSE(read(WithKey(kBaseSeedConfig, "seedBases = 0;")));
    CHECK(read(WithKey(WithZone(kBaseSeedConfig, airfield), "seedBases = 1;")));
    // a template without AIRFIELD / SEAPORT (kDemoConfig) resolves on
    RegistryFixture f;
    f.Load(kDemoConfig);
    CHECK(f.registry.Tuning().seedBases);
}

TEST_CASE("ZoneRegistry - detected AIRFIELD and SEAPORT seed as occupier zones (issue #76)",
          "[game][guerrilla][zones][bases]")
{
    SeedBaseFixture f;
    f.Load(kBaseSeedConfig);
    REQUIRE(f.registry.BaseDetectionRan());
    REQUIRE(f.world.calls == 1);
    REQUIRE(f.registry.NSeededBases() == 2);

    const ZoneRecord* air = f.Z("Testland Airfield");
    REQUIRE(air != nullptr);
    CHECK(Str(air->type) == "AIRFIELD");
    CHECK(Str(air->ownerConfig) == "OCCUPIER");
    CHECK(Str(air->owner) == Str(f.registry.OccupierSide()));
    CHECK(air->seeded);
    CHECK(air->garrison == Approx(12.0f));
    CHECK(air->garrisonMax == Approx(12.0f));
    CHECK(air->income == Approx(30.0f)); // ZoneTuning::defaultIncome
    CHECK(Str(air->marker) == "gmZoneBase_0");
    // the apron (first ilsTaxiIn point) is dry, so it is the centre; pos is
    // engine axes (X easting, Y height, Z northing)
    CHECK(air->pos.X() == Approx(3500.0f));
    CHECK(air->pos.Z() == Approx(4100.0f));
    CHECK(air->pos.Y() == Approx(20.0f));

    const ZoneRecord* port = f.Z("Portville Harbour");
    REQUIRE(port != nullptr);
    CHECK(Str(port->type) == "SEAPORT");
    CHECK(Str(port->owner) == Str(f.registry.OccupierSide()));
    CHECK(port->seeded);
    CHECK(port->garrison == Approx(8.0f));
    CHECK(port->garrisonMax == Approx(8.0f));
    CHECK(port->income == Approx(30.0f));
    CHECK(Str(port->marker) == "gmZoneBase_1");
    CHECK(port->pos.X() < 9000.0f - 25.0f); // walked inland to a dry spawn square

    // seeded bases are garrisonable occupier posts, never seeded towns
    CHECK(f.registry.IsGarrisonable(*air));
    CHECK_FALSE(f.registry.IsAdministeredTown(*air));
    CountingSettlement probe;
    f.registry.ProbeSeededSettlements(probe);
    CHECK(air->settlement == 0);
    CHECK(port->settlement == 0);

    // seeding order: AIRFIELDs, then SEAPORTs
    REQUIRE(f.registry.SeededBase(0) != nullptr);
    CHECK(Str(f.registry.SeededBase(0)->name) == "Testland Airfield");
    CHECK(Str(f.registry.SeededBase(1)->name) == "Portville Harbour");
    CHECK(f.registry.SeededBase(2) == nullptr);
    CHECK(f.registry.SeededBase(0)->confidence >= 0.5f);
    CHECK_FALSE(f.registry.SeededBase(0)->evidence.empty());

    // the base seed runs before the city seed: the Names label 71 m from the
    // airfield is absorbed by the 300 m dedup instead of becoming a CITY
    CHECK(f.registry.FindZoneIndex("Hilltop") == -1);
    REQUIRE(f.Z("Portville") != nullptr);
    CHECK(Str(f.Z("Portville")->type) == "CITY");
    CHECK(f.Z("Portville")->seeded);
    // authored zones are untouched
    CHECK_FALSE(f.Z("Camp")->seeded);
    CHECK_FALSE(f.Z("Post")->seeded);
}

TEST_CASE("ZoneRegistry - seedBases = 0 detects but seeds nothing (issue #76)", "[game][guerrilla][zones][bases]")
{
    SeedBaseFixture f;
    f.Load(WithKey(kBaseSeedConfig, "seedBases = 0;"));
    CHECK_FALSE(f.registry.Tuning().seedBases);
    CHECK(f.registry.BaseDetectionRan());
    CHECK(f.registry.DetectedBases().size() == 2);
    CHECK(f.registry.NSeededBases() == 0);
    CHECK(f.registry.FindZoneIndex("Testland Airfield") == -1);
    // with no airfield zone, the Names label near the strip seeds as a CITY
    CHECK(f.registry.FindZoneIndex("Hilltop") >= 0);
}

TEST_CASE("ZoneRegistry - an authored AIRFIELD covers the detected one (issue #76)", "[game][guerrilla][zones][bases]")
{
    // seedBases forced on: the authored AIRFIELD alone would turn it off
    const char* authored = "        class Field { name=\"Field\"; type=\"AIRFIELD\"; owner=\"OCCUPIER\"; garrison=10; "
                           "position[]={3400.0, 4100.0, 20.0}; };\n";
    SeedBaseFixture f;
    f.Load(WithKey(WithZone(kBaseSeedConfig, authored), "seedBases = 1;"));
    REQUIRE(f.registry.Tuning().seedBases);
    REQUIRE(f.registry.DetectedBases().size() == 2);
    const BaseCandidate& air = f.registry.DetectedBases()[0];
    CHECK(Str(air.type) == "AIRFIELD");
    CHECK(air.status == BaseStatus::Covered);
    CHECK(Str(air.coveredBy) == "Field");
    // only the harbour seeds
    REQUIRE(f.registry.NSeededBases() == 1);
    CHECK(Str(f.registry.SeededBase(0)->type) == "SEAPORT");
    CHECK(f.Z("Testland Airfield") == nullptr);
    CHECK_FALSE(f.Z("Field")->seeded);
    CHECK(f.Z("Field")->garrison == Approx(10.0f));
}

TEST_CASE("ZoneRegistry - no world, no detection (issue #76)", "[game][guerrilla][zones][bases]")
{
    SeedBaseFixture f;
    f.world.enabled = false;
    f.Load(kBaseSeedConfig);
    CHECK_FALSE(f.registry.BaseDetectionRan());
    CHECK(f.registry.DetectedBases().empty());
    CHECK(f.registry.NSeededBases() == 0);
    // the default LoadFromParams (no probe) never detects either
    RegistryFixture plain;
    plain.Load(kBaseSeedConfig);
    CHECK_FALSE(plain.registry.BaseDetectionRan());
    // nor does a mission without a zones config
    FakeBaseWorld world;
    ZoneRegistry none;
    none.LoadFromParams(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &world);
    CHECK(world.calls == 0);
    CHECK_FALSE(none.IsActive());
}

TEST_CASE("ZoneRegistry - playRegion keeps towns and bases off the unplayed map (issue #76)",
          "[game][guerrilla][zones][bases]")
{
    SECTION("the west of the map only")
    {
        // Eastend [7000, 2000], Portville [8000, 6000] and the harbour
        // [~8970, ~6000] lie outside
        SeedBaseFixture f;
        f.Load(WithKey(kBaseSeedConfig, "playRegion[] = {0, 0, 6000, 12800};"));
        REQUIRE(f.registry.Tuning().playRegion.valid);
        CHECK(f.Z("Testland Airfield") != nullptr);
        CHECK(f.registry.FindZoneIndex("Eastend") == -1);
        CHECK(f.registry.FindZoneIndex("Portville") == -1);
        REQUIRE(f.registry.NSeededBases() == 1);
        REQUIRE(f.registry.DetectedBases().size() == 2);
        CHECK(f.registry.DetectedBases()[1].status == BaseStatus::OutsideRegion);

        // the START TOWN list honours the same bounds
        AutoArray<RString> towns;
        ZoneRegistry::CollectTownNames(f.file.FindEntry("CfgGuerrillaZones"), f.file.FindEntry("Names"), towns);
        REQUIRE(towns.Size() == 1);
        // menu time cannot see the airfield that absorbs this one at runtime
        CHECK(Str(towns[0]) == "Hilltop");
    }

    SECTION("not authored: the authored zones' box + 5 km, which here holds everything")
    {
        // Camp [1000, 1000] and Post [6000, 6000]: -4000..11000 both ways
        SeedBaseFixture f;
        f.Load(kBaseSeedConfig);
        const ZoneTuning::PlayRegion& r = f.registry.Tuning().playRegion;
        REQUIRE(r.valid);
        CHECK_FALSE(r.authored);
        CHECK(r.minX == Approx(-4000.0f));
        CHECK(r.minZ == Approx(-4000.0f));
        CHECK(r.maxX == Approx(11000.0f));
        CHECK(r.maxZ == Approx(11000.0f));
        CHECK(f.registry.NSeededBases() == 2);
        AutoArray<RString> towns;
        ZoneRegistry::CollectTownNames(f.file.FindEntry("CfgGuerrillaZones"), f.file.FindEntry("Names"), towns);
        CHECK(towns.Size() == 3);
        CHECK(Str(ZoneRegistry::PlayRegionInfo(r)) == "default box for bases only [-4000, -4000, 11000, 11000]");
    }

    SECTION("the default box keeps a far base out but never a far town")
    {
        // only the Camp at [1000, 1000]: the box is -4000..6000, so the
        // airfield apron [3500, 4100] is in and the harbour [~8970, ~6000]
        // is out; Eastend [7000, 2000] and Portville [8000, 6000] lie outside
        // the box too, but the default bounds bases only: the city seed and
        // the START TOWN list stay unbounded
        std::string config = kBaseSeedConfig;
        const std::string post = "        class Post { name=\"Post\"; type=\"OUTPOST\"; owner=\"OCCUPIER\"; "
                                 "garrison=4; position[]={6000.0, 6000.0, 20.0}; };\n";
        REQUIRE(config.find(post) != std::string::npos);
        config.erase(config.find(post), post.size());
        SeedBaseFixture f;
        f.Load(config);
        REQUIRE(f.registry.Tuning().playRegion.valid);
        CHECK_FALSE(f.registry.Tuning().playRegion.authored);
        CHECK(f.registry.Tuning().playRegion.maxX == Approx(6000.0f));
        CHECK(f.Z("Testland Airfield") != nullptr);
        // the far towns still seed as CITY zones
        REQUIRE(f.Z("Eastend") != nullptr);
        CHECK(Str(f.Z("Eastend")->type) == "CITY");
        REQUIRE(f.Z("Portville") != nullptr);
        CHECK(Str(f.Z("Portville")->type) == "CITY");
        // the far harbour does not
        REQUIRE(f.registry.NSeededBases() == 1);
        REQUIRE(f.registry.DetectedBases().size() == 2);
        CHECK(Str(f.registry.DetectedBases()[1].type) == "SEAPORT");
        CHECK(f.registry.DetectedBases()[1].status == BaseStatus::OutsideRegion);
        AutoArray<RString> towns;
        ZoneRegistry::CollectTownNames(f.file.FindEntry("CfgGuerrillaZones"), f.file.FindEntry("Names"), towns);
        CHECK(towns.Size() == 3);
        CHECK(Str(ZoneRegistry::PlayRegionInfo(f.registry.Tuning().playRegion)) ==
              "default box for bases only [-4000, -4000, 6000, 6000]");

        // an authored region overrides the default box
        SeedBaseFixture g;
        g.Load(WithKey(config, "playRegion[] = {0, 0, 12800, 12800};"));
        CHECK(g.registry.Tuning().playRegion.authored);
        CHECK(g.registry.NSeededBases() == 2);
        CHECK(g.registry.FindZoneIndex("Eastend") >= 0);
        CHECK(g.registry.FindZoneIndex("Portville") >= 0);
    }

    SECTION("an authored region bounds the far town and the far base alike")
    {
        // the same Camp-only config, with an authored region of the default
        // box's size: Eastend, Portville and the harbour all stay out
        std::string config = kBaseSeedConfig;
        const std::string post = "        class Post { name=\"Post\"; type=\"OUTPOST\"; owner=\"OCCUPIER\"; "
                                 "garrison=4; position[]={6000.0, 6000.0, 20.0}; };\n";
        REQUIRE(config.find(post) != std::string::npos);
        config.erase(config.find(post), post.size());
        SeedBaseFixture f;
        f.Load(WithKey(config, "playRegion[] = {-4000, -4000, 6000, 6000};"));
        REQUIRE(f.registry.Tuning().playRegion.authored);
        CHECK(f.Z("Testland Airfield") != nullptr);
        CHECK(f.registry.FindZoneIndex("Eastend") == -1);
        CHECK(f.registry.FindZoneIndex("Portville") == -1);
        REQUIRE(f.registry.NSeededBases() == 1);
        REQUIRE(f.registry.DetectedBases().size() == 2);
        CHECK(f.registry.DetectedBases()[1].status == BaseStatus::OutsideRegion);
        AutoArray<RString> towns;
        ZoneRegistry::CollectTownNames(f.file.FindEntry("CfgGuerrillaZones"), f.file.FindEntry("Names"), towns);
        REQUIRE(towns.Size() == 1);
        CHECK(Str(towns[0]) == "Hilltop");
        CHECK(Str(ZoneRegistry::PlayRegionInfo(f.registry.Tuning().playRegion)) ==
              "playRegion authored [-4000, -4000, 6000, 6000]");
    }

    SECTION("the INFO clause without any region")
    {
        ZoneTuning::PlayRegion none;
        CHECK(Str(ZoneRegistry::PlayRegionInfo(none)) == "no playRegion (whole map)");
    }

    SECTION("a malformed region falls back to the default box")
    {
        for (const char* bad :
             {"playRegion[] = {0, 0, 6000};", "playRegion[] = {6000, 0, 0, 12800};", "playRegion = 5;"})
        {
            SeedBaseFixture g;
            g.Load(WithKey(kBaseSeedConfig, bad));
            CHECK(g.registry.Tuning().playRegion.valid);
            CHECK_FALSE(g.registry.Tuning().playRegion.authored);
            CHECK(g.registry.NSeededBases() == 2);
            CHECK(g.registry.FindZoneIndex("Eastend") >= 0);
        }
    }
}

TEST_CASE("ZoneRegistry - a seeded base survives save/load by name (issue #76)",
          "[game][guerrilla][zones][bases][save][load]")
{
    const std::filesystem::path dir = std::filesystem::current_path() / "tmp";
    std::filesystem::create_directories(dir);
    const std::filesystem::path archivePath = dir / "zone-registry-bases.bin";
    // the load pass rebuilds from ExtParsMission (no world Names in the unit
    // run, so the harbour takes the world's name both times)
    {
        QIStream in(kBaseSeedConfig, strlen(kBaseSeedConfig));
        ExtParsMission.Parse(in);
    }
    FakeBaseWorld world;
    {
        SeedBaseFixture f;
        f.Load(kBaseSeedConfig, false);
        const int port = f.registry.FindZoneIndex("Testland Harbour");
        REQUIRE(port >= 0);
        ZoneRecord& z = *f.registry.GetZoneMutable(port);
        z.owner = f.registry.ResistanceSide(); // liberated
        z.garrison = 3;
        z.capture = 40;
        z.occCapture = 25;
        z.lostCount = 1;
        // a deposit on the authored post whose origin is the seeded base
        ZoneRecord& post = *f.registry.GetZoneMutable(f.registry.FindZoneIndex("Post"));
        post.pending = 2;
        post.pendingOrigin = port;
        ParamArchiveSave ar(WorldSerializeVersion);
        REQUIRE(f.registry.Serialize(ar) == LSOK);
        REQUIRE(ar.SaveBin(archivePath.string().c_str()));
    }

    SECTION("the detector reproduces the base: its dynamic state comes back")
    {
        ZoneRegistry loaded;
        loaded.SetBaseProbeOverride(&world);
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        ar.SecondPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        const int port = loaded.FindZoneIndex("Testland Harbour");
        const ZoneRecord* z = loaded.GetZone(port);
        REQUIRE(z != nullptr);
        CHECK(z->seeded);
        CHECK(Str(z->ownerConfig) == "OCCUPIER");
        CHECK(Str(z->owner) == Str(loaded.ResistanceSide()));
        CHECK(z->garrison == Approx(3.0f));
        CHECK(z->garrisonMax == Approx(8.0f)); // static, config-rebuilt
        CHECK(z->capture == Approx(40.0f));
        CHECK(z->occCapture == Approx(25.0f));
        CHECK(z->lostCount == 1);
        CHECK(loaded.IsHeldBase(*z));
        CHECK(loaded.NSeededBases() == 2);
        CHECK(loaded.GetZone(loaded.FindZoneIndex("Post"))->pendingOrigin == port);
    }

    SECTION("a row for a base the detector no longer produces is dropped")
    {
        FakeBaseWorld gone;
        gone.enabled = false;
        ZoneRegistry loaded;
        loaded.SetBaseProbeOverride(&gone);
        ParamArchiveLoad ar;
        REQUIRE(ar.LoadBin(archivePath.string().c_str()));
        ar.FirstPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        ar.SecondPass();
        REQUIRE(loaded.Serialize(ar) == LSOK);
        CHECK(loaded.FindZoneIndex("Testland Harbour") == -1);
        CHECK(loaded.FindZoneIndex("Testland Airfield") == -1);
        CHECK(loaded.NZones() == 2);
        const ZoneRecord* post = loaded.GetZone(loaded.FindZoneIndex("Post"));
        REQUIRE(post != nullptr);
        CHECK(post->pending == 2);
        CHECK(post->pendingOrigin == -1); // the origin's name no longer resolves
    }
    ExtParsMission.Clear();
    std::filesystem::remove(archivePath);
}

TEST_CASE("ZoneRegistry - gmSeededBases / gmDetectedBases / gmZone seeded slot (issue #76)",
          "[game][guerrilla][zones][bases]")
{
    GGameState.Reset();
    Poseidon::Foundation::InitModules();
    ParamFile file;
    {
        QIStream in(kBaseSeedConfig, strlen(kBaseSeedConfig));
        file.Parse(in);
    }
    FakeBaseWorld world;
    ZoneRegistry& registry = ZoneRegistry::Instance();
    registry.Clear();

    // before any load: detection did not run, both lists are empty
    {
        GameValue seeded = GGameState.Evaluate("gmSeededBases");
        REQUIRE(seeded.GetType() == GameArray);
        CHECK(((const GameArrayType&)seeded).Size() == 0);
        GameValue detected = GGameState.Evaluate("gmDetectedBases");
        REQUIRE(detected.GetType() == GameArray);
        CHECK(((const GameArrayType&)detected).Size() == 0);
    }

    registry.LoadFromParams(file.FindEntry("CfgGuerrillaZones"), nullptr, nullptr, nullptr, file.FindEntry("Names"),
                            nullptr, nullptr, &world);
    GameValue seeded = GGameState.Evaluate("gmSeededBases");
    REQUIRE(seeded.GetType() == GameArray);
    const GameArrayType& rows = seeded;
    REQUIRE(rows.Size() == 2);
    const GameArrayType& air = rows[0];
    REQUIRE(air.Size() == 5);
    CHECK(ArrStr(air[0]) == "Testland Airfield");
    CHECK(ArrStr(air[1]) == "AIRFIELD");
    const GameArrayType& pos = air[2];
    REQUIRE(pos.Size() == 3);
    CHECK((float)pos[0] == Approx(3500.0f)); // easting
    CHECK((float)pos[1] == Approx(4100.0f)); // northing
    CHECK((float)pos[2] == Approx(20.0f));   // height
    CHECK((float)air[3] >= 0.5f);
    CHECK(((const GameArrayType&)air[4]).Size() > 0);

    GameValue detected = GGameState.Evaluate("gmDetectedBases");
    REQUIRE(detected.GetType() == GameArray);
    const GameArrayType& drows = detected;
    REQUIRE(drows.Size() == 2);
    const GameArrayType& port = drows[1];
    REQUIRE(port.Size() == 7);
    CHECK(ArrStr(port[1]) == "SEAPORT");
    CHECK(ArrStr(port[5]) == "seed");
    CHECK(ArrStr(port[6]) == "");

    // gmZone slot 10: the seeded flag, for bases and towns alike
    char expr[64];
    snprintf(expr, sizeof(expr), "gmZone %d", registry.FindZoneIndex("Testland Airfield"));
    GameValue zone = GGameState.Evaluate(expr);
    const GameArrayType& zrow = zone;
    REQUIRE(zrow.Size() == 11);
    CHECK((bool)zrow[10]);
    snprintf(expr, sizeof(expr), "gmZone %d", registry.FindZoneIndex("Camp"));
    GameValue camp = GGameState.Evaluate(expr);
    const GameArrayType& crow = camp;
    REQUIRE(crow.Size() == 11);
    CHECK_FALSE((bool)crow[10]);

    registry.Clear();
}
