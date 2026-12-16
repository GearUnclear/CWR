// Behaviour of the shared Guerrilla manager scripts (issue #40): economy,
// escalation, loot, recruit, companions and qrf, plus campaign.sqs's reload
// pass where it touches companions.
//
// These run the shipped .sqs files through the engine's own script runner in a
// small fake world (manager_script_world.hpp).  They need no game data.  They
// say nothing about the engine commands behind the fakes: spawning, AI and the
// native zone and alert services have their own unit and Trident tests.

#include "manager_script_world.hpp"

#include <catch2/catch_approx.hpp>

using Catch::Approx;
using ManagerScripts::Pos;
using ManagerScripts::ScriptWorld;
using ManagerScripts::Unit;
using ManagerScripts::Zone;

namespace
{

constexpr int kGreen = 0;
constexpr int kYellow = 1;
constexpr int kRed = 2;

Zone Military(const std::string& name, const std::string& owner, float income)
{
    Zone z{name, "OUTPOST", owner, {3000, 3000, 0}};
    z.income = income;
    return z;
}

Zone Town(const std::string& name, float support)
{
    Zone z{name, "CITY", "EAST", {5000, 5000, 0}};
    z.support = support;
    return z;
}

// an occupier zone whose garrison is spawned: one group of `men`
Zone Garrisoned(ScriptWorld& world, const std::string& name, int men)
{
    Zone z = Military(name, "EAST", 0);
    z.spawned = true;
    z.garrison = {world.NewGroup("EAST")};
    for (int i = 0; i < men; ++i)
    {
        const std::string man = world.NewUnit("Occupier", z.garrison[0], z.pos);
        world.units[man].weapons = {"PK"};
        world.units[man].magazines = {"PKMag", "PKMag"};
    }
    return z;
}

float Distance(const Pos& a, const Pos& b)
{
    return std::hypot(a[0] - b[0], a[1] - b[1]);
}

} // namespace

// ============================================================================
// economy.sqs
// ============================================================================

TEST_CASE("economy.sqs pays held bases and town support once per tick", "[guerrilla][scripts][economy]")
{
    ScriptWorld world({"economy.sqs"});
    world.zones.push_back(Military("Held", "GUER", 25));   // +25 R
    world.zones.push_back(Military("Enemy", "EAST", 500)); // nothing
    world.zones.push_back(Town("Loyal", 60));              // +30 R, +1 HR
    world.zones.push_back(Town("Wary", 40));               // +20 R, below the HR line
    world.zones.push_back(Town("Scared", 80));             // halved to +20 R, no HR
    world.zones[0].income = 500;                           // the Camp itself never pays
    world.Boot();
    world.Do("GM_PANIC_ZONES = [\"Scared\"]");

    world.Run(590);
    CHECK(world.Num("gmResources") == 100);
    CHECK(world.Num("gmManpower") == 2);
    CHECK(world.hints.empty());

    world.Run(15);
    CHECK(world.Num("gmResources") == 195);
    CHECK(world.Num("gmManpower") == 3);
    CHECK(world.hints.size() == 1);

    world.Run(600);
    CHECK(world.Num("gmResources") == 290);
    CHECK(world.Num("gmManpower") == 4);
}

TEST_CASE("economy.sqs stops manpower at the cap and stays quiet with no income", "[guerrilla][scripts][economy]")
{
    ScriptWorld world({"economy.sqs"});
    world.Boot();
    world.Run(605);
    CHECK(world.Num("gmResources") == 100);
    CHECK(world.hints.empty());

    for (int i = 0; i < 3; ++i)
        world.zones.push_back(Town("Loyal" + std::to_string(i), 100));
    world.Do("gmManpower = 11");
    world.Run(600);
    CHECK(world.Num("gmManpower") == 12);
}

// ============================================================================
// escalation.sqs
// ============================================================================

TEST_CASE("escalation.sqs steps the war level with the share of zones held", "[guerrilla][scripts][escalation]")
{
    ScriptWorld world({"escalation.sqs"});
    for (int i = 1; i < 20; ++i) // 20 zones with the Camp, so one zone is 5%
        world.zones.push_back(Military("Base" + std::to_string(i), "EAST", 0));
    world.Boot();

    const auto hold = [&](int zones)
    {
        for (int i = 0; i < 20; ++i)
            world.zones[static_cast<size_t>(i)].owner = i < zones ? "GUER" : "EAST";
        world.Run(65);
        return static_cast<int>(world.Num("gmWarLevel"));
    };

    // each band, from just under its edge to the edge itself
    CHECK(hold(3) == 1);
    CHECK(world.notes.empty());
    CHECK(hold(4) == 2);
    CHECK(hold(7) == 2);
    CHECK(hold(8) == 3);
    CHECK(hold(10) == 3);
    CHECK(hold(11) == 4);
    CHECK(hold(13) == 4);
    CHECK(hold(14) == 5);
    CHECK(hold(16) == 5);
    CHECK(hold(17) == 6);
    CHECK(hold(20) == 6);
    // one diary line per step, none while the level holds
    CHECK(world.notes.size() == 5);
    CHECK(ScriptWorld::CountContaining(world.notes, "War level 6.") == 1);

    CHECK(hold(1) == 1);
    CHECK(world.notes.size() == 6);
    CHECK(ScriptWorld::CountContaining(world.notes, "War level down to 1.") == 1);
}

TEST_CASE("escalation.sqs cools a zone only while it is calm", "[guerrilla][scripts][escalation]")
{
    ScriptWorld world({"escalation.sqs"});
    for (int alert : {kGreen, kYellow, kRed})
    {
        Zone z = Military("Alert" + std::to_string(alert), "EAST", 0);
        z.heat = 40;
        z.alert = alert;
        world.zones.push_back(z);
    }
    world.Boot();
    world.Run(55); // five fast ticks
    CHECK(world.zones[1].heat == Approx(35));
    CHECK(world.zones[2].heat == 40);
    CHECK(world.zones[3].heat == 40);
}

// ============================================================================
// loot.sqs
// ============================================================================

TEST_CASE("loot.sqs tallies and strips each garrison corpse once", "[guerrilla][scripts][loot]")
{
    ScriptWorld world({"loot.sqs"});
    world.zones.push_back(Garrisoned(world, "Outpost", 3));
    world.Boot();
    world.Run(30); // several sweeps over the same living men

    const std::string man = world.groups.at(world.zones[1].garrison[0]).units[0];
    world.Kill(man);
    CHECK(world.Text("GM_GEAR_ITEMS select 0") == "PK");
    CHECK(world.Num("GM_GEAR_COUNT select 0") == 1);
    CHECK(world.Text("GM_GEAR_ITEMS select 1") == "PKMag");
    CHECK(world.Num("GM_GEAR_COUNT select 1") == 2);
    CHECK(world.units.at(man).weapons.empty());
    CHECK(world.units.at(man).magazines.empty());

    // the dead leave the tag list, the living stay in it
    world.Run(11);
    CHECK(world.Num("count GM_LOOT_TAGGED") == 2);
}

TEST_CASE("loot.sqs tags a garrison that spawns later and keeps its event queues empty", "[guerrilla][scripts][loot]")
{
    ScriptWorld world({"loot.sqs"});
    world.zones.push_back(Garrisoned(world, "Outpost", 1));
    world.zones[1].spawned = false;
    world.Boot();
    world.Run(11);
    const std::string man = world.groups.at(world.zones[1].garrison[0]).units[0];
    CHECK(world.units.at(man).killedHandlers.empty());

    world.zones[1].spawned = true;
    world.Fire("garrisonSpawned", "[1, \"Outpost\", 1]");
    CHECK(world.Num("count gmEvtGarSpawned") == 1);
    world.Run(6);
    CHECK(world.Num("count gmEvtGarSpawned") == 0);
    CHECK(world.units.at(man).killedHandlers.size() == 1);
}

TEST_CASE("loot.sqs unlocks a pattern at the threshold, once, and recruits get it", "[guerrilla][scripts][loot]")
{
    ScriptWorld world({"loot.sqs"});
    world.zones.push_back(Garrisoned(world, "Outpost", 4));
    world.Boot();
    world.Do("GM_GEAR_THRESHOLD = 3");
    world.Run(6);
    CHECK(world.objectives["firstUnlock"] == "ACTIVE");

    const std::string recruit = world.NewUnit("Fighter", world.units.at(world.player).group, ScriptWorld::kCamp);
    const std::string equip = "[\"" + recruit + "\", \"MG\"] call GM_fnEquipFromUnlocked";
    const std::vector<std::string> men = world.groups.at(world.zones[1].garrison[0]).units;

    world.Kill(men[0]); // PK 1, PKMag 2
    world.Do(equip);
    CHECK(world.units.at(recruit).weapons == std::vector<std::string>{"BaseRifle"});
    CHECK(world.units.at(recruit).magazines == std::vector<std::string>(6, "BaseMag"));

    world.Kill(men[1]); // PK 2, PKMag 4: the magazine unlocks, the weapon does not
    CHECK(world.Flag("not (\"PK\" in GM_GEAR_UNLOCKED)"));
    world.Kill(men[2]); // PK 3
    CHECK(world.Flag("\"PK\" in GM_GEAR_UNLOCKED"));
    CHECK(world.objectives["firstUnlock"] == "DONE");
    world.Kill(men[3]);
    CHECK(ScriptWorld::CountContaining(world.hints, "PK is now standard issue") == 1);

    world.Do(equip);
    CHECK(world.units.at(recruit).weapons == std::vector<std::string>{"PK"});
    CHECK(world.units.at(recruit).magazines == std::vector<std::string>(4, "PKMag"));
}

// ============================================================================
// recruit.sqs, driven through the action menu and recruit_action.sqs
// ============================================================================

TEST_CASE("recruit.sqs mounts its menu at the Camp only", "[guerrilla][scripts][recruit]")
{
    ScriptWorld world({"recruit.sqs", "loot.sqs"});
    world.units.at(world.player).pos = {1100, 1000, 0};
    world.Boot();
    world.Run(3);
    CHECK_FALSE(world.Offers("Recruit Fighter"));

    world.units.at(world.player).pos = {1010, 1000, 0};
    world.Run(3);
    CHECK(world.Offers("Recruit Fighter"));
    CHECK(world.Offers("Recruit Specialist"));
    CHECK(world.Offers("Train Squad"));
    CHECK(world.actions.size() == 3);

    world.units.at(world.player).pos = {1100, 1000, 0};
    world.Run(3);
    CHECK(world.actions.empty());
}

TEST_CASE("recruit.sqs charges for a fighter and a specialist and kits them out", "[guerrilla][scripts][recruit]")
{
    ScriptWorld world({"recruit.sqs", "loot.sqs"});
    world.Boot();
    world.Run(3);
    CHECK(world.objectives["firstRecruit"] == "ACTIVE");

    world.Choose("Recruit Fighter");
    world.Run(3);
    REQUIRE(world.OfClass("Fighter").size() == 1);
    const Unit& fighter = world.units.at(world.OfClass("Fighter")[0]);
    CHECK(fighter.skill == Approx(0.35));
    CHECK(fighter.group == world.units.at(world.player).group);
    CHECK(fighter.weapons == std::vector<std::string>{"BaseRifle"});
    CHECK(world.Num("gmManpower") == 1);
    CHECK(world.Num("gmResources") == 100);
    CHECK(world.objectives["firstRecruit"] == "DONE");

    world.Choose("Recruit Specialist");
    world.Run(3);
    REQUIRE(world.OfClass("Specialist").size() == 1);
    CHECK(world.units.at(world.OfClass("Specialist")[0]).skill == Approx(0.6));
    CHECK(world.Num("gmManpower") == 0);
    CHECK(world.Num("gmResources") == 60);

    // out of people: refused, and the one request is not retried
    world.Choose("Recruit Fighter");
    world.Run(6);
    CHECK(world.PlayerSquad().size() == 3);
    CHECK(world.Num("gmManpower") == 0);
    CHECK(ScriptWorld::CountContaining(world.hints, "Not enough Manpower") == 1);

    // people but no money for a specialist
    world.Do("gmManpower = 5; gmResources = 39");
    world.Choose("Recruit Specialist");
    world.Run(3);
    CHECK(world.OfClass("Specialist").size() == 1);
    CHECK(world.Num("gmManpower") == 5);
    CHECK(world.Num("gmResources") == 39);
}

TEST_CASE("recruit.sqs opens one overflow group when the squad is full", "[guerrilla][scripts][recruit]")
{
    ScriptWorld world({"recruit.sqs", "loot.sqs"});
    world.Boot();
    world.Run(3);
    const std::string squad = world.units.at(world.player).group;
    while (world.PlayerSquad().size() < 12)
        world.NewUnit("Filler", squad, ScriptWorld::kCamp);
    world.Do("gmManpower = 5");

    world.Choose("Recruit Fighter");
    world.Run(3);
    world.Choose("Recruit Fighter");
    world.Run(3);
    CHECK(world.PlayerSquad().size() == 12);
    REQUIRE(world.Num("count GM_PLAYER_GROUPS") == 1);
    const auto& overflow = world.groups.at(world.Text("GM_PLAYER_GROUPS select 0"));
    CHECK(overflow.side == "GUER");
    CHECK(overflow.units.size() == 2);
    CHECK(world.Num("gmManpower") == 3);
}

TEST_CASE("recruit.sqs charges nothing when the engine creates no unit", "[guerrilla][scripts][recruit]")
{
    ScriptWorld world({"recruit.sqs", "loot.sqs"});
    world.Boot();
    world.Run(3);
    const size_t notesBefore = world.notes.size();

    world.refuseUnits = true;
    world.Choose("Recruit Specialist");
    world.Run(3);
    CHECK(world.PlayerSquad().size() == 1);
    CHECK(world.Num("gmManpower") == 2);
    CHECK(world.Num("gmResources") == 100);
    CHECK(world.objectives["firstRecruit"] == "ACTIVE");
    CHECK(world.notes.size() == notesBefore);
    CHECK(ScriptWorld::CountContaining(world.hints, "Nothing was spent") == 1);

    world.refuseUnits = false;
    world.Choose("Recruit Specialist");
    world.Run(3);
    CHECK(world.PlayerSquad().size() == 2);
    CHECK(world.Num("gmResources") == 60);
    CHECK(world.objectives["firstRecruit"] == "DONE");
}

TEST_CASE("recruit.sqs recovers after the engine refuses an overflow group", "[guerrilla][scripts][recruit]")
{
    ScriptWorld world({"recruit.sqs", "loot.sqs"});
    world.Boot();
    world.Run(3);
    const std::string squad = world.units.at(world.player).group;
    while (world.PlayerSquad().size() < 12)
        world.NewUnit("Filler", squad, ScriptWorld::kCamp);

    world.refuseGroups = true;
    world.Choose("Recruit Fighter");
    world.Run(3);
    CHECK(world.Num("gmManpower") == 2);
    CHECK(world.Num("count GM_PLAYER_GROUPS") == 0);

    world.refuseGroups = false;
    world.Choose("Recruit Fighter");
    world.Run(3);
    CHECK(world.OfClass("Fighter").size() == 1);
    CHECK(world.Num("gmManpower") == 1);
}

TEST_CASE("Train Squad raises fighters to the cap and never lowers a specialist", "[guerrilla][scripts][recruit]")
{
    ScriptWorld world({"recruit.sqs", "loot.sqs", "companions.sqs"});
    world.Boot();
    world.Run(3);
    const std::string squad = world.units.at(world.player).group;
    const std::string fighter = world.NewUnit("Fighter", squad, ScriptWorld::kCamp, 0.35f);
    const std::string specialist = world.NewUnit("Specialist", squad, ScriptWorld::kCamp, 0.6f);

    world.Choose("Train Squad"); // war level 1: cap 0.45
    world.Run(3);
    CHECK(world.units.at(fighter).skill == Approx(0.45));
    CHECK(world.units.at(specialist).skill == Approx(0.6));
    CHECK(world.Num("gmResources") == 70);

    // nobody left to raise: refused, not sold
    world.Choose("Train Squad");
    world.Run(3);
    CHECK(world.units.at(fighter).skill == Approx(0.45));
    CHECK(world.units.at(specialist).skill == Approx(0.6));
    CHECK(world.Num("gmResources") == 70);
    CHECK(ScriptWorld::CountContaining(world.hints, "Nothing was spent") == 1);

    // a higher war level opens the next step for both
    world.Do("gmWarLevel = 6"); // cap 0.7
    world.Choose("Train Squad");
    world.Run(3);
    CHECK(world.units.at(fighter).skill == Approx(0.55));
    CHECK(world.units.at(specialist).skill == Approx(0.7));
    CHECK(world.Num("gmResources") == 40);

    world.Do("gmResources = 29");
    world.Choose("Train Squad");
    world.Run(3);
    CHECK(world.units.at(fighter).skill == Approx(0.55));
    CHECK(world.Num("gmResources") == 29);
}

// ============================================================================
// companions.sqs
// ============================================================================

TEST_CASE("companions.sqs spawns the roster and turns survival and kills into XP", "[guerrilla][scripts][companions]")
{
    ScriptWorld world({"companions.sqs"});
    world.Boot();
    world.Run(6);
    REQUIRE(world.OfClass("Companion").size() == 1);
    const std::string petra = world.OfClass("Companion")[0];
    CHECK(world.Text("GM_COMP_OBJ select 0") == petra);
    CHECK(world.units.at(petra).group == world.units.at(world.player).group);
    CHECK(world.units.at(petra).rank == "CORPORAL");
    CHECK(world.units.at(petra).skill == Approx(0.45));
    CHECK(world.statuses["Companions"] == "Petra (CORPORAL)");
    CHECK(world.Num("GM_COMP_XP select 0") == 100);

    world.Run(11); // two ticks alive
    CHECK(world.Num("GM_COMP_XP select 0") == 102);

    world.units.at(petra).rating = 200; // one kill since the last look
    world.Run(11);
    CHECK(world.Num("GM_COMP_XP select 0") == 129);
    CHECK(world.OfClass("Companion").size() == 1);
}

TEST_CASE("companions.sqs promotes the live body at the XP threshold", "[guerrilla][scripts][companions]")
{
    ScriptWorld world({"companions.sqs"});
    world.Boot();
    world.Run(6);
    const std::string petra = world.OfClass("Companion").at(0);

    world.Do("GM_COMP_XP set [0, 248]");
    world.Run(6);
    CHECK(world.units.at(petra).rank == "CORPORAL");
    world.Run(6);
    CHECK(world.units.at(petra).rank == "SERGEANT");
    CHECK(world.units.at(petra).skill == Approx(0.55));
    CHECK(world.Text("GM_COMP_RANK select 0") == "SERGEANT");
    CHECK(world.statuses["Companions"] == "Petra (SERGEANT)");
}

TEST_CASE("companions.sqs never brings a dead companion back", "[guerrilla][scripts][companions]")
{
    ScriptWorld world({"companions.sqs"});
    world.Boot();
    world.Run(6);
    world.Kill(world.OfClass("Companion").at(0));
    world.Run(60);
    CHECK(world.OfClass("Companion").size() == 1); // the corpse, no second body
    CHECK(world.Flag("not (GM_COMP_ALIVE select 0)"));
    CHECK(world.Flag("isNull (GM_COMP_OBJ select 0)"));
    CHECK(ScriptWorld::CountContaining(world.hints, "Petra has fallen") == 1);
    CHECK(world.statuses["Companions"] == "Petra (fallen)");
}

TEST_CASE("Training a companion survives a reload, a lost body and a promotion",
          "[guerrilla][scripts][companions][recruit]")
{
    ScriptWorld world({"recruit.sqs", "loot.sqs", "companions.sqs", "campaign.sqs"});
    world.Boot();
    world.Run(6);
    const std::string petra = world.OfClass("Companion").at(0);
    world.Do("gmWarLevel = 6; gmResources = 200"); // cap 0.7

    world.Choose("Train Squad");
    world.Run(3);
    CHECK(world.units.at(petra).skill == Approx(0.55));

    SECTION("reload: campaign.sqs re-applies the roster row to the restored body")
    {
        world.Fire("campaignLoaded", "[1]");
        world.Run(6);
        CHECK(ScriptWorld::CountContaining(world.hints, "campaign restored") == 1);
        CHECK(world.units.at(petra).skill == Approx(0.55));
    }
    SECTION("the body did not survive the load: the new one is as skilled")
    {
        world.RemoveUnit(petra);
        world.Fire("campaignLoaded", "[1]");
        world.Run(11);
        REQUIRE(world.OfClass("Companion").size() == 1);
        CHECK(world.OfClass("Companion")[0] != petra);
        CHECK(world.units.at(world.OfClass("Companion")[0]).skill == Approx(0.55));
    }
    SECTION("a promotion to a rank whose table skill is lower keeps the training")
    {
        world.Choose("Train Squad");
        world.Run(3);
        world.Do("GM_COMP_XP set [0, 250]");
        world.Run(6);
        CHECK(world.units.at(petra).rank == "SERGEANT"); // table skill 0.55
        CHECK(world.units.at(petra).skill == Approx(0.65));
    }
}

// ============================================================================
// qrf.sqs
// ============================================================================

TEST_CASE("qrf.sqs sets garrison posture and sends a suspicious garrison to look", "[guerrilla][scripts][qrf]")
{
    ScriptWorld world({"qrf.sqs"});
    world.zones.push_back(Garrisoned(world, "Outpost", 2));
    const std::string garrison = world.zones[1].garrison[0];
    world.Boot();

    world.zones[1].alert = kYellow;
    world.zones[1].lastKnown = {2900, 2800, 0};
    world.Fire("alertChanged", "[1, \"Outpost\", 0, 1]");
    world.Run(6);
    CHECK(world.groups.at(garrison).behaviour == "AWARE");
    REQUIRE_FALSE(world.groups.at(garrison).moves.empty());
    CHECK(world.groups.at(garrison).moves.back() == Pos{2900, 2800, 0});
    CHECK_FALSE(world.Flag("GM_QRF_ACTIVE"));

    world.zones[1].alert = kGreen;
    world.Fire("alertChanged", "[1, \"Outpost\", 1, 0]");
    world.Run(6);
    CHECK(world.groups.at(garrison).behaviour == "SAFE");
    CHECK(world.Num("count gmEvtAlert") == 0);
}

TEST_CASE("qrf.sqs fields one reaction force and stands it down when the zone calms", "[guerrilla][scripts][qrf]")
{
    ScriptWorld world({"qrf.sqs"});
    world.squad = {"Rifleman", "Gunner", "Medic", "Rifleman", "Sniper"};
    world.escortClass = "Escort";
    world.zones.push_back(Garrisoned(world, "Outpost", 2));
    world.zones.push_back(Garrisoned(world, "Depot", 2));
    const Pos target = world.zones[1].pos;
    world.Boot();
    const size_t groupsBefore = world.groups.size();
    const size_t unitsBefore = world.units.size();

    world.zones[1].alert = kRed;
    world.zones[1].lastKnown = {2900, 2800, 0};
    world.zones[2].alert = kRed;
    world.Fire("alertChanged", "[1, \"Outpost\", 1, 2]");
    world.Run(6);
    CHECK(world.groups.at(world.zones[1].garrison[0]).behaviour == "COMBAT");
    REQUIRE(world.Flag("GM_QRF_ACTIVE"));
    CHECK(world.Num("GM_QRF_ZONE") == 1);

    const std::string qrf = world.Text("GM_QRF_GROUP");
    CHECK(world.groups.at(qrf).side == "EAST");
    CHECK(world.groups.at(qrf).units.size() == 6); // the squad and its officer
    CHECK(world.OfClass("Officer").size() == 1);
    CHECK(world.groups.at(qrf).combatMode == "RED");
    REQUIRE(world.groups.at(qrf).waypoints.size() == 2);
    CHECK(world.groups.at(qrf).waypoints[0].second == "MOVE");
    CHECK(world.groups.at(qrf).waypoints[1].second == "SAD");
    CHECK(world.groups.at(qrf).waypoints[1].first == Pos{2900, 2800, 0}); // where the enemy was seen
    REQUIRE(world.vehicles.size() == 1);
    const std::string escort = world.vehicles.begin()->first;
    CHECK(world.units.at(world.groups.at(qrf).units[0]).driverOf == escort);
    CHECK(world.units.at(world.groups.at(qrf).units[1]).gunnerOf == escort);

    // one at a time: the second RED zone waits
    world.Run(30);
    CHECK(world.groups.size() == groupsBefore + 1);
    CHECK(ScriptWorld::CountContaining(world.notes, "QRF moving") == 1);

    // stuck on the road: after GM_QRF_MAXTRAVEL the foot element is inserted
    for (const std::string& man : world.groups.at(qrf).units)
        world.units.at(man).pos = {3600, 3600, 0};
    world.Run(60);
    CHECK(Distance(world.units.at(world.groups.at(qrf).units[0]).pos, target) > 500);
    world.Run(60);
    for (const std::string& man : world.groups.at(qrf).units)
        CHECK(Distance(world.units.at(man).pos, target) < 100);

    world.zones[1].alert = kGreen;
    world.zones[2].alert = kGreen;
    world.Run(6);
    CHECK_FALSE(world.Flag("GM_QRF_ACTIVE"));
    CHECK(world.groups.size() == groupsBefore);
    CHECK(world.units.size() == unitsBefore);
    CHECK(world.vehicles.empty());
}

TEST_CASE("qrf.sqs falls back to one class and the zone centre", "[guerrilla][scripts][qrf]")
{
    // a faction with no tier roles, no vehicles, and nobody seen yet
    ScriptWorld world({"qrf.sqs"});
    world.zones.push_back(Garrisoned(world, "Outpost", 1));
    world.zones[1].alert = kRed;
    world.Boot();
    world.Run(6);
    REQUIRE(world.Flag("GM_QRF_ACTIVE"));
    CHECK(world.OfClass("TierSoldier").size() == 5);
    CHECK(world.OfClass("Officer").size() == 1);
    CHECK(world.vehicles.empty());
    CHECK(world.groups.at(world.Text("GM_QRF_GROUP")).waypoints.at(1).first == world.zones[1].pos);
}
