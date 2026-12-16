#include <catch2/catch_test_macros.hpp>

#include <Poseidon/Foundation/Modules/Modules.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Foundation/Types/Pointers.hpp>
#include <Poseidon/Game/Commands/GameStateExt.hpp>
#include <Poseidon/Game/Commands/NearestObjectsTypeFilter.hpp>
#include <Poseidon/IO/ParamFile/ParamFile.hpp>
#include <Poseidon/IO/ParamFileExt.hpp>
#include <Poseidon/World/Entities/Vehicles/Vehicle.hpp>
#include <Poseidon/World/Scene/Object.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>

#include <initializer_list>

using namespace Poseidon;

GameValue GetNearestObjects(const GameState* state, GameValuePar oper1);

// nearestObjects with a class name that no loaded addon defines used to drop the name, end up with
// an empty type list and treat that as the [] wildcard, returning every object in range (issue #108).

namespace
{
// A config with the class roots VehicleTypes.New looks in, and no vehicles in them.
class EmptyVehicleConfig
{
  public:
    EmptyVehicleConfig()
    {
        Pars.Clear();
        Pars.AddClass("CfgVehicles");
        Pars.AddClass("CfgAmmo");
        Pars.AddClass("CfgNonAIVehicles");
    }
    ~EmptyVehicleConfig() { Pars.Clear(); }
};

// Puts bare types in the bank, so VehicleTypes.New finds them without a full vehicle config.
class RegisteredTypes
{
  public:
    RegisteredTypes() : _bankSize(VehicleTypes.Size()) {}
    ~RegisteredTypes() { VehicleTypes.Resize(_bankSize); }

    EntityType* Add(const char* name, EntityType* parent)
    {
        Ref<EntityType> type = new EntityType(nullptr);
        type->_className = name;
        type->_parentType = parent;
        type->_scopeLevel = 2;
        VehicleTypes.Add(type);
        return type;
    }

  private:
    int _bankSize;
};

class GlobalLandscapeScope
{
  public:
    explicit GlobalLandscapeScope(Landscape* landscape) : _previous(GLandscape) { GLandscape = landscape; }
    ~GlobalLandscapeScope() { GLandscape = _previous; }

  private:
    Landscape* _previous;
};

GameValue MakeArray(std::initializer_list<GameValue> items)
{
    GameValue value = GGameState.CreateGameValue(GameArray);
    GameArrayType& array = value;
    for (const GameValue& item : items)
    {
        array.Add(item);
    }
    return value;
}

NearestObjectsTypeFilter MakeFilter(std::initializer_list<GameValue> typeNames)
{
    GameValue names = MakeArray(typeNames);
    const GameArrayType& array = names;
    return NearestObjectsTypeFilter(array);
}
} // namespace

TEST_CASE("nearestObjects type filter keeps wildcard and missing classes apart", "[game][gameStateExt][nearestObjects]")
{
    GGameState.Reset();
    Poseidon::Foundation::InitModules();
    EmptyVehicleConfig config;
    RegisteredTypes types;
    EntityType* base = types.Add("UT108Vehicle", nullptr);
    EntityType* car = types.Add("UT108Car", base);
    EntityType* tree = types.Add("UT108Tree", nullptr);

    SECTION("empty list matches everything")
    {
        const NearestObjectsTypeFilter filter = MakeFilter({});
        CHECK(filter.MatchesAny());
        CHECK(filter.Matches(car));
        CHECK(filter.Matches(nullptr));
    }

    SECTION("missing classes only match nothing")
    {
        const NearestObjectsTypeFilter filter = MakeFilter({GameValue("UT108Missing"), GameValue("UT108AlsoMissing")});
        CHECK_FALSE(filter.MatchesAny());
        CHECK_FALSE(filter.Matches(car));
        CHECK_FALSE(filter.Matches(tree));
        CHECK_FALSE(filter.Matches(nullptr));
    }

    SECTION("an empty class name is not a wildcard")
    {
        const NearestObjectsTypeFilter filter = MakeFilter({GameValue("")});
        CHECK_FALSE(filter.MatchesAny());
        CHECK_FALSE(filter.Matches(car));
    }

    SECTION("known and missing classes match the known ones")
    {
        const NearestObjectsTypeFilter filter = MakeFilter({GameValue("UT108Missing"), GameValue("UT108Vehicle")});
        CHECK_FALSE(filter.MatchesAny());
        CHECK(filter.Matches(base));
        CHECK(filter.Matches(car)); // derived class
        CHECK_FALSE(filter.Matches(tree));
        CHECK_FALSE(filter.Matches(nullptr));
    }
}

TEST_CASE("nearestObjects returns nothing when every requested class is missing",
          "[game][gameStateExt][nearestObjects]")
{
    GGameState.Reset();
    Poseidon::Foundation::InitModules();
    EmptyVehicleConfig config;

    Landscape landscape(nullptr, nullptr);
    GlobalLandscapeScope globalLandscape(&landscape);
    Ref<ObjectPlain> object = new ObjectPlain(nullptr, 1);
    landscape.AddObject(object, nullptr, nullptr, true);

    const auto count = [](const GameValue& typeNames)
    {
        const GameValue center = MakeArray({GameValue(0.0f), GameValue(0.0f), GameValue(0.0f)});
        const GameValue found = GetNearestObjects(&GGameState, MakeArray({center, typeNames, GameValue(100.0f)}));
        const GameArrayType& array = found;
        return array.Size();
    };

    CHECK(count(MakeArray({})) == 1);
    CHECK(count(MakeArray({GameValue("UT108Missing")})) == 0);
    CHECK(count(MakeArray({GameValue("UT108Missing"), GameValue("UT108AlsoMissing")})) == 0);
}
