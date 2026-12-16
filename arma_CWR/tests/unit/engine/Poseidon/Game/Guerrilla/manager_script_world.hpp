#pragma once

// ScriptWorld: runs the shipped Guerrilla manager scripts
// (guerrilla-mode/core/**.sqs) outside the game (issue #40).
//
// What is REAL here: the .sqs files on disk, the engine's own script runner
// (Poseidon::Script - waits, labels, the line budget per frame) and the
// engine's evaluator.  init.sqs boots the managers exactly as a mission does.
//
// What is FAKE: the world commands the scripts call (units, groups, the gm*
// natives).  Each one is a few lines over the plain structs below, so a test
// sets up a situation, lets time run, and reads the result.  A handle is a
// string ("unit:3", "group:1", "veh:2", "<null>"); a side is its name.
//
// The fakes stand in for commands this test binary does not register:
// PoseidonCoreTests only ever calls GameState::Init(), never InitModules().
// The destructor puts the evaluator back as it was, so no other test sees them.

#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Game/Scripting/Scripts.hpp>
#include <Evaluator/express.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

GameValue ScriptExit(const GameState* state);
GameValue ScriptGoto(const GameState* state, GameValuePar oper1);

namespace ManagerScripts
{

using Pos = std::array<float, 3>;

inline const char* const kNull = "<null>";

struct Unit
{
    std::string cls;
    std::string group;
    std::string rank;
    float skill = 0;
    float rating = 0;
    bool alive = true;
    Pos pos{};
    std::vector<std::string> weapons;
    std::vector<std::string> magazines;
    std::vector<GameValue> killedHandlers;
    std::string driverOf;
    std::string gunnerOf;
};

struct Group
{
    std::string side;
    std::vector<std::string> units;
    std::string behaviour;
    std::string combatMode;
    std::vector<Pos> moves;
    std::vector<std::pair<Pos, std::string>> waypoints; // position, type
};

struct Vehicle
{
    std::string cls;
    Pos pos{};
};

struct Zone
{
    std::string name;
    std::string type;
    std::string owner;
    Pos pos{};
    float support = 0;
    float income = 0;
    float heat = 0;
    int alert = 0; // 0 GREEN, 1 YELLOW, 2 RED
    bool spawned = false;
    std::vector<std::string> garrison; // group handles
    std::vector<float> lastKnown;      // empty until somebody was seen
};

struct Action
{
    std::string title;
    std::string script;
};

class ScriptWorld
{
  public:
    static constexpr Pos kCamp{1000, 1000, 0};

    std::map<std::string, Unit> units;
    std::map<std::string, Group> groups;
    std::map<std::string, Vehicle> vehicles;
    std::vector<Zone> zones;
    std::map<std::string, std::string> factionValues;
    std::vector<std::string> squad;
    std::string escortClass;

    std::map<int, Action> actions; // the player's action menu
    std::vector<std::string> hints;
    std::vector<std::string> notes;
    std::map<std::string, std::string> objectives; // id -> last state set
    std::map<std::string, std::string> statuses;
    std::vector<std::string> errors; // script errors and misused handles

    std::string player;

    // the two refusals the engine answers with "nothing there"
    bool refuseUnits = false;
    bool refuseGroups = false;

    // `managers`: the core scripts init.sqs may start, besides lib.sqs.  The
    // exec lines of the others are skipped.
    explicit ScriptWorld(std::set<std::string> managers) : _managers(std::move(managers))
    {
        REQUIRE(s_world == nullptr);
        s_world = this;
        _managers.insert("lib.sqs");
        _savedTime = Poseidon::Glob.time;
        _savedInfo = GameState::DefaultInfoFunctions();
        _errorSink.world = this;
        _errorSink.next = _savedInfo;
        GameState::SetDefaultInfoFunctions(&_errorSink);
        _savedState = std::make_unique<GameState>(GGameState);
        GGameState.Init();
        GGameState.Reset();
        RegisterFakes();

        factionValues = {{"recruitFighter", "Fighter"},   {"recruitSpecialist", "Specialist"},
                         {"companionClass", "Companion"}, {"officer", "Officer"},
                         {"baseWeapon", "BaseRifle"},     {"baseMagazine", "BaseMag"},
                         {"lootRiflemanWeapon", "AK74"},  {"lootRiflemanMag", "AK74Mag"},
                         {"lootMGWeapon", "PK"},          {"lootMGMag", "PKMag"}};
        player = NewUnit("Player", NewGroup("GUER"), kCamp);
        zones.push_back({"Camp", "CAMP", "GUER", kCamp});
    }

    ~ScriptWorld()
    {
        _scripts.clear();
        GGameState = *_savedState;
        GameState::SetDefaultInfoFunctions(_savedInfo);
        Poseidon::Glob.time = _savedTime;
        s_world = nullptr;
    }

    ScriptWorld(const ScriptWorld&) = delete;
    ScriptWorld& operator=(const ScriptWorld&) = delete;

    // --- driving -----------------------------------------------------------

    // run init.sqs and let every started manager reach its first wait
    void Boot()
    {
        Do("[] exec \"\\gmcore\\init.sqs\"");
        Run(2); // init.sqs is longer than one frame's line budget
        REQUIRE(Flag("GM_LIB_READY"));
        REQUIRE(_scripts.size() == _managers.size() - 1); // lib.sqs and init.sqs are done
    }

    // advance mission time, stepping scripts the way World::SimulateScripts does
    void Run(float seconds)
    {
        const int frames = static_cast<int>(std::lround(seconds / kFrame));
        for (int f = 0; f < frames; ++f)
        {
            Poseidon::Glob.time += kFrame;
            for (size_t i = 0; i < _scripts.size();)
            {
                Ref<Poseidon::Script> script = _scripts[i];
                if (script->OnSimulate())
                    _scripts.erase(_scripts.begin() + static_cast<std::ptrdiff_t>(i));
                else
                    ++i;
            }
        }
        RequireClean();
    }

    // execute one statement as if a script ran it
    void Do(const std::string& statement)
    {
        GGameState.Execute(statement.c_str());
        RequireClean();
    }

    // pick an entry of the player's action menu: the engine runs the action's
    // script FILE with [target, caller, id]
    void Choose(const std::string& titlePrefix)
    {
        for (const auto& [id, action] : actions)
        {
            if (action.title.rfind(titlePrefix, 0) == 0)
            {
                Do("[player, player, " + std::to_string(id) + "] exec \"" + action.script + "\"");
                return;
            }
        }
        FAIL("no action in the menu starts with: " << titlePrefix);
    }

    bool Offers(const std::string& titlePrefix) const
    {
        return std::any_of(actions.begin(), actions.end(),
                           [&](const auto& entry) { return entry.second.title.rfind(titlePrefix, 0) == 0; });
    }

    // fire a native event at the handler init.sqs registered for it
    void Fire(const std::string& event, const std::string& argsSource)
    {
        REQUIRE(_handlers.count(event) == 1);
        GGameState.VarSet("ud_test_handler", _handlers[event]);
        Do(argsSource + " call ud_test_handler");
    }

    void Kill(const std::string& unit)
    {
        units.at(unit).alive = false;
        const std::vector<GameValue> handlers = units.at(unit).killedHandlers;
        for (const GameValue& handler : handlers)
        {
            GGameState.VarSet("ud_test_handler", handler);
            Do("[\"" + unit + "\", player] call ud_test_handler");
        }
    }

    // --- building ----------------------------------------------------------

    std::string NewGroup(const std::string& side)
    {
        const std::string handle = "group:" + std::to_string(++_nextHandle);
        groups[handle].side = side;
        return handle;
    }

    std::string NewUnit(const std::string& cls, const std::string& group, Pos pos, float skill = 0.5f,
                        const std::string& rank = "PRIVATE")
    {
        const std::string handle = "unit:" + std::to_string(++_nextHandle);
        Unit& u = units[handle];
        u.cls = cls;
        u.group = group;
        u.pos = pos;
        u.skill = skill;
        u.rank = rank;
        groups.at(group).units.push_back(handle);
        return handle;
    }

    void RemoveUnit(const std::string& unit)
    {
        const auto it = units.find(unit);
        if (it == units.end())
            return;
        const auto group = groups.find(it->second.group);
        if (group != groups.end())
            std::erase(group->second.units, unit);
        units.erase(it);
    }

    // --- reading -----------------------------------------------------------

    float Num(const std::string& expression) { return static_cast<GameScalarType>(Value(expression, GameScalar)); }
    bool Flag(const std::string& expression) { return static_cast<GameBoolType>(Value(expression, GameBool)); }
    std::string Text(const std::string& expression) { return S(Value(expression, GameString)); }

    std::vector<std::string> PlayerSquad() const { return groups.at(units.at(player).group).units; }

    std::vector<std::string> OfClass(const std::string& cls) const
    {
        std::vector<std::string> found;
        for (const auto& [handle, unit] : units)
        {
            if (unit.cls == cls)
                found.push_back(handle);
        }
        return found;
    }

    static int CountContaining(const std::vector<std::string>& lines, const std::string& text)
    {
        return static_cast<int>(std::count_if(lines.begin(), lines.end(), [&](const std::string& line)
                                              { return line.find(text) != std::string::npos; }));
    }

  private:
    static constexpr float kFrame = 0.1f;

    // Script errors only reach the log in the game; here they fail the test.
    struct ErrorSink : GameStateInfoFunctions
    {
        ScriptWorld* world = nullptr;
        GameStateInfoFunctions* next = nullptr;
        const char* GetErrorString(EvalError error) const override { return next->GetErrorString(error); }
        RString GetTypeName(GameType type) const override { return next->GetTypeName(type); }
        void DisplayErrorMessage(const char* position, const char* error) const override
        {
            world->errors.push_back(std::string(error) + " at: " + position);
        }
    };

    inline static ScriptWorld* s_world = nullptr;

    std::set<std::string> _managers;
    std::vector<Ref<Poseidon::Script>> _scripts;
    std::map<std::string, GameValue> _handlers;
    ErrorSink _errorSink;
    std::unique_ptr<GameState> _savedState;
    GameStateInfoFunctions* _savedInfo = nullptr;
    Poseidon::Foundation::Time _savedTime;
    int _nextHandle = 0;
    int _nextAction = 0;

    void RequireClean()
    {
        for (const std::string& error : errors)
            UNSCOPED_INFO(error);
        REQUIRE(errors.empty());
    }

    GameValue Value(const std::string& expression, GameType expected)
    {
        GameValue value = GGameState.Evaluate(expression.c_str());
        RequireClean();
        INFO("expression: " << expression);
        REQUIRE(value.GetType() == expected);
        return value;
    }

    // --- conversions -------------------------------------------------------

    static std::string S(GameValuePar v)
    {
        const GameStringType text = v;
        return static_cast<const char*>(text);
    }
    static float F(GameValuePar v) { return static_cast<GameScalarType>(v); }
    static const GameArrayType& A(GameValuePar v) { return v; }
    static GameValue V(const std::string& s) { return GameValue(s.c_str()); }
    static GameValue V(const Pos& p)
    {
        GameArrayType a;
        for (float c : p)
            a.Add(GameValue(c));
        return GameValue(a);
    }
    static GameValue V(const std::vector<std::string>& list)
    {
        GameArrayType a;
        for (const std::string& s : list)
            a.Add(V(s));
        return GameValue(a);
    }
    static Pos P(GameValuePar v)
    {
        const GameArrayType& a = A(v);
        Pos p{};
        for (int i = 0; i < 3 && i < a.Size(); ++i)
            p[static_cast<size_t>(i)] = F(a[i]);
        return p;
    }

    // A null or deleted handle is legal and reads as nothing.  A handle of the
    // wrong KIND is a type error in the game, so it is one here.
    template <typename T>
    static T* Find(std::map<std::string, T>& table, const char* kind, GameValuePar v)
    {
        const std::string handle = S(v);
        if (handle != kNull && handle.rfind(kind, 0) != 0)
            s_world->errors.push_back("expected a " + std::string(kind) + " handle, got \"" + handle + "\"");
        const auto it = table.find(handle);
        return it == table.end() ? nullptr : &it->second;
    }
    static Unit* FindUnit(GameValuePar v) { return Find(s_world->units, "unit:", v); }
    static Group* FindGroup(GameValuePar v) { return Find(s_world->groups, "group:", v); }
    static Zone& ZoneAt(GameValuePar v) { return s_world->zones.at(static_cast<size_t>(F(v))); }

    static void Nular(GameType type, const char* name, ProcNular proc)
    {
        GGameState.NewNularOp(GameNular(type, name, proc));
    }
    static void Unary(GameType type, const char* name, GameType arg, ProcUnary proc)
    {
        GGameState.NewFunction(GameFunction(type, name, proc, arg));
    }
    static void Binary(GameType type, const char* name, GameType left, GameType right, ProcBinary proc)
    {
        GGameState.NewOperator(GameOperator(type, name, function, proc, left, right));
    }

    using GS = const GameState*;
    using GV = GameValuePar;

    static void RegisterFakes()
    {
        // script flow: the engine's own goto and exit; exec feeds _scripts
        Nular(GameNothing, "exit", ScriptExit);
        Unary(GameNothing, "goto", GameString, ScriptGoto);
        Binary(GameNothing, "exec", GameVoid, GameString, Exec);

        Unary(GameString, "format", GameArray, Format);
        Unary(GameNothing, "hint", GameString,
              [](GS, GV text)
              {
                  s_world->hints.push_back(S(text));
                  return GameValue();
              });

        Nular(GameString, "player", [](GS) { return V(s_world->player); });
        Nular(GameString, "objNull", [](GS) { return GameValue(kNull); });
        Nular(GameString, "west", [](GS) { return GameValue("WEST"); });
        Nular(GameString, "east", [](GS) { return GameValue("EAST"); });
        Nular(GameString, "resistance", [](GS) { return GameValue("GUER"); });
        Nular(GameString, "civilian", [](GS) { return GameValue("CIV"); });

        RegisterUnitFakes();
        RegisterGroupFakes();
        RegisterMissionFakes();
        RegisterGuerrillaFakes();
    }

    static void RegisterUnitFakes()
    {
        Unary(GameBool, "isNull", GameString,
              [](GS, GV v)
              {
                  const std::string h = S(v);
                  return GameValue(s_world->units.count(h) + s_world->groups.count(h) + s_world->vehicles.count(h) ==
                                   0);
              });
        Unary(GameBool, "alive", GameString,
              [](GS, GV v)
              {
                  const Unit* u = FindUnit(v);
                  return GameValue(u != nullptr && u->alive);
              });
        for (const char* name : {"getPos", "position"})
        {
            Unary(GameArray, name, GameString,
                  [](GS, GV v)
                  {
                      const Unit* u = FindUnit(v);
                      return V(u ? u->pos : Pos{});
                  });
        }
        Unary(GameScalar, "rating", GameString,
              [](GS, GV v)
              {
                  const Unit* u = FindUnit(v);
                  return GameValue(u ? u->rating : 0.0f);
              });
        Unary(GameScalar, "skill", GameString,
              [](GS, GV v)
              {
                  // AIUnit::GetAbility: the player always reads as fully able
                  const Unit* u = FindUnit(v);
                  if (u == nullptr || !u->alive)
                      return GameValue(0.0f);
                  return GameValue(S(v) == s_world->player ? 1.0f : u->skill);
              });
        Binary(GameNothing, "setSkill", GameString, GameScalar,
               [](GS, GV v, GV skill)
               {
                   if (Unit* u = FindUnit(v))
                       u->skill = F(skill);
                   return GameValue();
               });
        Binary(GameNothing, "setRank", GameString, GameString,
               [](GS, GV v, GV rank)
               {
                   if (Unit* u = FindUnit(v))
                       u->rank = S(rank);
                   return GameValue();
               });
        Binary(GameNothing, "setPos", GameString, GameArray,
               [](GS, GV v, GV pos)
               {
                   if (Unit* u = FindUnit(v))
                       u->pos = P(pos);
                   return GameValue();
               });

        // gear
        Unary(GameArray, "weapons", GameString,
              [](GS, GV v)
              {
                  const Unit* u = FindUnit(v);
                  return V(u ? u->weapons : std::vector<std::string>{});
              });
        Unary(GameArray, "magazines", GameString,
              [](GS, GV v)
              {
                  const Unit* u = FindUnit(v);
                  return V(u ? u->magazines : std::vector<std::string>{});
              });
        Unary(GameNothing, "removeAllWeapons", GameString,
              [](GS, GV v)
              {
                  if (Unit* u = FindUnit(v))
                  {
                      u->weapons.clear();
                      u->magazines.clear();
                  }
                  return GameValue();
              });
        Binary(GameNothing, "addWeapon", GameString, GameString,
               [](GS, GV v, GV weapon)
               {
                   if (Unit* u = FindUnit(v))
                       u->weapons.push_back(S(weapon));
                   return GameValue();
               });
        Binary(GameNothing, "addMagazine", GameString, GameString,
               [](GS, GV v, GV magazine)
               {
                   if (Unit* u = FindUnit(v))
                       u->magazines.push_back(S(magazine));
                   return GameValue();
               });
        Binary(GameNothing, "addEventHandler", GameString, GameArray,
               [](GS, GV v, GV args)
               {
                   Unit* u = FindUnit(v);
                   if (u != nullptr && S(A(args)[0]) == "killed")
                       u->killedHandlers.push_back(A(args)[1]);
                   return GameValue();
               });

        // vehicles
        Binary(GameString, "createVehicle", GameString, GameArray,
               [](GS, GV cls, GV pos)
               {
                   const std::string handle = "veh:" + std::to_string(++s_world->_nextHandle);
                   s_world->vehicles[handle] = {S(cls), P(pos)};
                   return V(handle);
               });
        Unary(GameNothing, "deleteVehicle", GameString,
              [](GS, GV v)
              {
                  s_world->RemoveUnit(S(v));
                  s_world->vehicles.erase(S(v));
                  return GameValue();
              });
        Binary(GameNothing, "moveInDriver", GameString, GameString,
               [](GS, GV v, GV vehicle)
               {
                   if (Unit* u = FindUnit(v))
                       u->driverOf = S(vehicle);
                   return GameValue();
               });
        Binary(GameNothing, "moveInGunner", GameString, GameString,
               [](GS, GV v, GV vehicle)
               {
                   if (Unit* u = FindUnit(v))
                       u->gunnerOf = S(vehicle);
                   return GameValue();
               });
    }

    static void RegisterGroupFakes()
    {
        Unary(GameString, "group", GameString,
              [](GS, GV v)
              {
                  const Unit* u = FindUnit(v);
                  return V(u ? u->group : std::string(kNull));
              });
        Unary(GameString, "side", GameString,
              [](GS, GV v)
              {
                  const Unit* u = FindUnit(v);
                  return V(u ? s_world->groups.at(u->group).side : std::string("CIV"));
              });
        Unary(GameArray, "units", GameString,
              [](GS, GV v)
              {
                  const Group* g = FindGroup(v);
                  return V(g ? g->units : std::vector<std::string>{});
              });
        Unary(GameString, "leader", GameString,
              [](GS, GV v)
              {
                  const Group* g = FindGroup(v);
                  return V(g != nullptr && !g->units.empty() ? g->units.front() : std::string(kNull));
              });
        Unary(GameString, "createCenter", GameString, [](GS, GV v) { return GameValue(v); });
        Unary(GameString, "createGroup", GameString,
              [](GS, GV side) { return V(s_world->refuseGroups ? std::string(kNull) : s_world->NewGroup(S(side))); });
        Unary(GameNothing, "deleteGroup", GameString,
              [](GS, GV v)
              {
                  // only an empty group goes away
                  const Group* g = FindGroup(v);
                  if (g != nullptr && g->units.empty())
                      s_world->groups.erase(S(v));
                  return GameValue();
              });
        // "class" createUnit [pos, group, init, skill, rank] returns Nothing,
        // also when the 12-man cap or a null group stopped it
        Binary(GameNothing, "createUnit", GameString, GameArray,
               [](GS, GV cls, GV v)
               {
                   const GameArrayType& a = A(v);
                   const Group* g = FindGroup(a[1]);
                   if (!s_world->refuseUnits && g != nullptr && g->units.size() < 12)
                       s_world->NewUnit(S(cls), S(a[1]), P(a[0]), F(a[3]), S(a[4]));
                   return GameValue();
               });
        Binary(GameNothing, "setBehaviour", GameString, GameString,
               [](GS, GV v, GV mode)
               {
                   if (Group* g = FindGroup(v))
                       g->behaviour = S(mode);
                   return GameValue();
               });
        Binary(GameNothing, "setCombatMode", GameString, GameString,
               [](GS, GV v, GV mode)
               {
                   if (Group* g = FindGroup(v))
                       g->combatMode = S(mode);
                   return GameValue();
               });
        Binary(GameNothing, "move", GameString, GameArray,
               [](GS, GV v, GV pos)
               {
                   if (Group* g = FindGroup(v))
                       g->moves.push_back(P(pos));
                   return GameValue();
               });
        // a waypoint handle is [group, index]
        Binary(GameArray, "addWaypoint", GameString, GameArray,
               [](GS, GV v, GV args)
               {
                   Group* g = FindGroup(v);
                   GameArrayType waypoint;
                   waypoint.Add(v);
                   waypoint.Add(GameValue(g ? static_cast<float>(g->waypoints.size()) : -1.0f));
                   if (g != nullptr)
                       g->waypoints.push_back({P(A(args)[0]), ""});
                   return GameValue(waypoint);
               });
        Binary(GameNothing, "setWaypointType", GameArray, GameString,
               [](GS, GV v, GV type)
               {
                   if (Group* g = FindGroup(A(v)[0]))
                       g->waypoints.at(static_cast<size_t>(F(A(v)[1]))).second = S(type);
                   return GameValue();
               });
    }

    static void RegisterMissionFakes()
    {
        Binary(GameScalar, "distance", GameArray, GameArray,
               [](GS, GV a, GV b)
               {
                   const Pos p = P(a);
                   const Pos q = P(b);
                   return GameValue(std::hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]));
               });
        // no roads in this world: the callers keep their unsnapped position
        Unary(GameString, "nearestObject", GameArray, [](GS, GV) { return GameValue(kNull); });

        // the player's action menu
        Binary(GameScalar, "addAction", GameString, GameArray,
               [](GS, GV v, GV args)
               {
                   if (S(v) != s_world->player)
                       s_world->errors.push_back("addAction on somebody other than the player");
                   const int id = s_world->_nextAction++;
                   s_world->actions[id] = {S(A(args)[0]), S(A(args)[1])};
                   return GameValue(static_cast<float>(id));
               });
        Binary(GameNothing, "removeAction", GameString, GameScalar,
               [](GS, GV, GV id)
               {
                   s_world->actions.erase(static_cast<int>(F(id)));
                   return GameValue();
               });

        // markers: init.sqs creates them, nothing here reads them
        Unary(GameString, "createMarker", GameArray, [](GS, GV v) { return GameValue(A(v)[0]); });
        Binary(GameNothing, "setMarkerType", GameString, GameString, [](GS, GV, GV) { return GameValue(); });
        Binary(GameNothing, "setMarkerSize", GameString, GameArray, [](GS, GV, GV) { return GameValue(); });
    }

    static void RegisterGuerrillaFakes()
    {
        Nular(GameString, "gmOccupierSide", [](GS) { return GameValue("EAST"); });
        Nular(GameString, "gmResistanceSide", [](GS) { return GameValue("GUER"); });
        Nular(GameBool, "gmCampaignWon", [](GS) { return GameValue(false); });
        Nular(GameScalar, "gmZoneCount", [](GS) { return GameValue(static_cast<float>(s_world->zones.size())); });

        // [name, type, owner, garrison, support, income, heat, marker, pos, capture]
        Unary(GameArray, "gmZone", GameScalar,
              [](GS, GV v)
              {
                  const Zone& z = ZoneAt(v);
                  GameArrayType a;
                  a.Add(V(z.name));
                  a.Add(V(z.type));
                  a.Add(V(z.owner));
                  a.Add(GameValue(0.0f));
                  a.Add(GameValue(z.support));
                  a.Add(GameValue(z.income));
                  a.Add(GameValue(z.heat));
                  a.Add(V("marker_" + z.name));
                  a.Add(V(z.pos));
                  a.Add(GameValue(0.0f));
                  return GameValue(a);
              });
        Unary(GameNothing, "gmZoneSet", GameArray,
              [](GS, GV v)
              {
                  const GameArrayType& a = A(v);
                  if (S(a[1]) == "heatDecay")
                      ZoneAt(a[0]).heat = std::max(0.0f, ZoneAt(a[0]).heat - F(a[2]));
                  else
                      s_world->errors.push_back("gmZoneSet: unexpected field " + S(a[1]));
                  return GameValue();
              });
        Unary(GameScalar, "gmZoneAlert", GameScalar,
              [](GS, GV v) { return GameValue(static_cast<float>(ZoneAt(v).alert)); });
        Unary(GameArray, "gmZoneLastKnown", GameScalar,
              [](GS, GV v)
              {
                  GameArrayType a;
                  for (float c : ZoneAt(v).lastKnown)
                      a.Add(GameValue(c));
                  return GameValue(a);
              });
        Unary(GameBool, "gmGarrisonSpawned", GameScalar, [](GS, GV v) { return GameValue(ZoneAt(v).spawned); });
        Unary(GameArray, "gmGarrisonGroups", GameScalar, [](GS, GV v) { return V(ZoneAt(v).garrison); });
        for (const char* name : {"gmZoneOnEvent", "gmAlertOnEvent", "gmGarrisonOnEvent", "gmTrafficOnEvent"})
        {
            Unary(GameNothing, name, GameArray,
                  [](GS, GV v)
                  {
                      s_world->_handlers[S(A(v)[0])] = A(v)[1];
                      return GameValue();
                  });
        }

        // faction descriptors: "" for a key the faction does not have
        Unary(GameString, "gmFactionValue", GameArray,
              [](GS, GV v)
              {
                  const auto it = s_world->factionValues.find(S(A(v)[1]));
                  return V(it == s_world->factionValues.end() ? std::string() : it->second);
              });
        Unary(GameArray, "gmFactionSquad", GameArray, [](GS, GV) { return V(s_world->squad); });
        Unary(GameString, "gmFactionTierClass", GameArray, [](GS, GV) { return GameValue("TierSoldier"); });
        Unary(GameString, "gmFactionVehicle", GameArray, [](GS, GV) { return V(s_world->escortClass); });
        Unary(GameBool, "gmClassExists", GameString, [](GS, GV) { return GameValue(true); });
        Unary(GameString, "gmDisplayName", GameString, [](GS, GV v) { return GameValue(v); });

        // journal and legends
        Unary(GameNothing, "gmJournalNote", GameArray,
              [](GS, GV v)
              {
                  s_world->notes.push_back(S(A(v)[0]));
                  return GameValue();
              });
        Unary(GameNothing, "gmJournalObjective", GameArray,
              [](GS, GV v)
              {
                  s_world->objectives[S(A(v)[0])] = S(A(v)[2]);
                  return GameValue();
              });
        Unary(GameNothing, "gmJournalStatus", GameArray,
              [](GS, GV v)
              {
                  s_world->statuses[S(A(v)[0])] = S(A(v)[1]);
                  return GameValue();
              });
        Unary(GameString, "gmLegendName", GameScalar,
              [](GS state, GV index)
              {
                  const GameValue names = state->VarGet("gm_comp_names");
                  return GameValue(A(names)[static_cast<int>(F(index))]);
              });
        Unary(GameNothing, "gmLegendBind", GameArray, [](GS, GV) { return GameValue(); });
    }

    static GameValue Format(const GameState*, GameValuePar v)
    {
        const GameArrayType& a = A(v);
        const std::string pattern = S(a[0]);
        std::string out;
        for (size_t i = 0; i < pattern.size(); ++i)
        {
            const bool slot = pattern[i] == '%' && i + 1 < pattern.size() &&
                              std::isdigit(static_cast<unsigned char>(pattern[i + 1])) != 0;
            if (!slot)
            {
                out += pattern[i];
                continue;
            }
            const int index = pattern[++i] - '0';
            if (index < a.Size())
            {
                const RString text = a[index].GetText();
                out += a[index].GetType() == GameString ? S(a[index]) : std::string(static_cast<const char*>(text));
            }
        }
        return V(out);
    }

    // "\gmcore\..." is the installed copy of guerrilla-mode/core.  The file is
    // read from the repo through the engine's loader (same line splitting,
    // same 4096 byte line limit).
    static GameValue Exec(const GameState*, GameValuePar argument, GameValuePar file)
    {
        const std::string prefix = "\\gmcore\\";
        std::string name = S(file);
        if (name.rfind(prefix, 0) != 0)
        {
            s_world->errors.push_back("exec outside the script core: " + name);
            return GameValue();
        }
        name = name.substr(prefix.size());
        std::replace(name.begin(), name.end(), '\\', '/');

        // [] exec is a manager boot; an action click always passes arguments
        const std::string leaf = name.substr(name.rfind('/') + 1);
        if (leaf != "init.sqs" && A(argument).Size() == 0 && s_world->_managers.count(leaf) == 0)
            return GameValue();

        const std::string path =
            (std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "guerrilla-mode" / "core" / name).generic_string();
        Ref<Poseidon::Script> script = new Poseidon::Script(RString(("\\" + path).c_str()), argument);
        if (script->IsTerminated())
            s_world->errors.push_back("script did not load: " + path);
        s_world->_scripts.push_back(script);
        return GameValue();
    }
};

} // namespace ManagerScripts
