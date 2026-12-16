#pragma once

#include <Poseidon/Foundation/Containers/Array.hpp>
#include <Poseidon/Game/Commands/GameStateExt.hpp>
#include <Poseidon/World/Entities/Vehicles/Vehicle.hpp>

namespace Poseidon
{

// The [typeNames] argument of nearestObjects, resolved once per query.
//
// Only an empty list is a wildcard. A list that names classes stays a filter even when none of
// them resolve (a class from a mod that is not loaded, or the "" of typeOf objNull), so such a
// query finds nothing instead of every object in range.
class NearestObjectsTypeFilter
{
  public:
    explicit NearestObjectsTypeFilter(const GameArrayType& typeNames) : _matchAny(typeNames.Size() == 0)
    {
        for (int i = 0; i < typeNames.Size(); i++)
        {
            if (typeNames[i].GetType() != GameString)
            {
                continue;
            }
            RString name = typeNames[i];
            const EntityType* type = VehicleTypes.New(name);
            if (type)
            {
                _types.Add(type);
            }
        }
    }

    bool MatchesAny() const { return _matchAny; }

    // type is null for an object that has no AI entity type (terrain, plain objects)
    bool Matches(const EntityType* type) const
    {
        if (_matchAny)
        {
            return true;
        }
        if (!type)
        {
            return false;
        }
        for (int i = 0; i < _types.Size(); i++)
        {
            if (type->IsKindOf(_types[i]))
            {
                return true;
            }
        }
        return false;
    }

  private:
    bool _matchAny;
    AutoArray<const EntityType*> _types;
};

} // namespace Poseidon
