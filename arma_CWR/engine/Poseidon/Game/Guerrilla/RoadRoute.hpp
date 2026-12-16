#pragma once

// Which landmass a position stands on, for the services that send ground
// vehicles from zone to zone (Traffic.cpp PickDest).  The occupier-forces
// branch grows this class into its road-route search; only the landmass rule
// is here.

#include <Poseidon/Foundation/Math/Math3D.hpp>

namespace Poseidon::Guerrilla
{

class RoadRoute
{
  public:
    // the walkable landmass of pos: the landscape's geography cells joined
    // to each other over land (8 neighbours; deep water parts them, a road
    // or track across it is a bridge), labelled once per landscape.  A pos
    // on deep water takes the nearest land cell within 2 cells.  -1 without
    // a landscape, off the map or out at sea.  Malden's Southeast Compound
    // stands on an island of its own, 800 m of sea east of Le Port: no foot
    // or wheeled force crosses from it.
    static int Landmass(Vector3Par pos);
};

} // namespace Poseidon::Guerrilla
