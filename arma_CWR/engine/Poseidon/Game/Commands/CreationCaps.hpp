#pragma once

#include <Poseidon/Foundation/Logging/Logging.hpp>

namespace Poseidon
{
// Cap checks behind createUnit and createGroup. Both commands keep their
// original script result when a cap is hit (no unit, grpNull), because missions
// test for it; these checks make sure the drop is at least in the log (#234).

// True when a group holding nUnits men can take one more. Otherwise logs which
// man was dropped and returns false.
inline bool HasRoomForUnit(int nUnits, int maxUnits, const char* type, const char* side, const char* group)
{
    if (nUnits < maxUnits)
    {
        return true;
    }
    LOG_WARN(Script, "createUnit: '{}' not created, group '{}' ({}) is full: {} of {} men", type, group, side, nUnits,
             maxUnits);
    return false;
}

// True when a side holding nGroups groups can take one more. Otherwise logs the
// refused group and returns false.
inline bool HasRoomForGroup(int nGroups, int maxGroups, const char* side)
{
    if (nGroups < maxGroups)
    {
        return true;
    }
    LOG_WARN(Script, "createGroup: no group created, side {} is full: {} of {} groups", side, nGroups, maxGroups);
    return false;
}
} // namespace Poseidon
