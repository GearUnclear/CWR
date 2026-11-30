#pragma once

// A building's fire read off its compartment model (fire physics steps 10 and
// 11, RESOLVE-PLAN section 4, OBJECTS-DESIGN.md D and G3). With Params::heat
// on, a building that caught by heat burns as its House (FireHeat.hpp: rooms
// that grow by the air their openings let in, flash over, spread room to room
// and up, an attic that drops its battens and then its rafters, zones that go
// out when their fuel is spent). Nothing here draws a flash, spread or
// collapse time: everything the look and the field read comes from the
// House's state now:
//   - its timeline (BuildingTimeline) with the events that have happened at
//     their real times and the ones still to come at a running estimate (so
//     the look's soot, its roof's fall and its shell keep their old
//     consumers: an estimate only ever moves later until the event happens);
//   - its phase (BuildingPhase): window flames from the flashed rooms
//     (Eurocode 1 Annex B), flames over the walls from the attic's or the
//     shell's heat release (Heskestad), smoke from the growth and the heat,
//     the rubble's glow from the timber burnt;
//   - each room's fire for the inside look (RoomFire) and its window's flame;
//   - its embers into the heat field once its roof is open, and the burst at
//     its collapse (the b911 consult, squad-1122\b911\consult.txt).
// Pure: no engine state; the unit tests pin it.

#include <Poseidon/World/Simulation/FireHeat.hpp>
#include <Poseidon/World/Simulation/FireRoom.hpp>
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>

namespace Poseidon::firespread
{

// Seconds since its first flame inside on its own clock (< 0: none yet).
float HouseTb(const House& h);
// Its events, s since its first flame (< 0: not yet): its first flashover,
// every room flashed (or out), the roof's battens failed (the roof open), the
// rafters failed (the roof in), the upper floor fallen, all out.
struct HouseEvents
{
    float flash = -1.0f, spread = -1.0f, roofOpen = -1.0f, collapse = -1.0f, floorFail = -1.0f, out = -1.0f;
};
HouseEvents HouseEventsOf(const House& h);
// What it releases fully involved with its roof open (MW): each room's
// ventilation limit through its windows and front door (at most its fuel
// surface's), the attic's fuel surface; a shed's or barn's open heap.
float HouseCapacityMW(const House& h);
// The running estimates of events still to come (s since the first flame):
// flashover kHouseEstFlashSec (a shed kShedEstFlashSec), the roof's fall
// kHouseEstCollapseSec after the first flashover (a shed's kShedEstCollapseSec),
// the shell's floor kHouseEstFloorSec after it, all out kHouseEstDownSec after
// that; never before kHouseEstLeadSec from now.
constexpr float kHouseEstFlashSec = 600.0f, kShedEstFlashSec = 180.0f;
constexpr float kHouseEstCollapseSec = 2700.0f, kShedEstCollapseSec = 600.0f;
constexpr float kHouseEstFloorSec = 600.0f, kHouseEstDownSec = 3600.0f, kShedEstDownSec = 1800.0f;
constexpr float kHouseEstLeadSec = 60.0f;
// footD: its footprint's diameter (m, the flames' base). drawn: its drawn
// timeline (only its afterglow, glowSec and smokeSec, is kept).
BuildingTimeline HouseLiveTimeline(const House& h, BuildingKind kind, const BuildingTimeline& drawn, float tb,
                                   float footD);
// What it shows tb seconds after its first flame (its House's state now;
// live: HouseLiveTimeline's, for its afterglow once it is out). A fire that
// died in a closed room (never collapsed) smokes thinly for kStallFadeSec
// and is over.
constexpr float kStallFadeSec = 600.0f;
BuildingPhase HousePhaseOf(const House& h, BuildingKind kind, float tb, float footD, const BuildingTimeline& live);
// A room zone's fire for the look (FireRoom.hpp RoomFire) at tb (the
// flashover's ramp and the roof's opening run on tb, so a little ahead of the
// House reads smoothly).
RoomFire HouseRoomFireAt(const House& h, int zone, float tb);
// Its windows' flame (m): a flashed or decaying room's, its glass and
// shutters gone, growing in over kWindowGrowSec, none once the roof is open,
// an upper room's gone with its floor.
float HouseRoomWindowFlameM(const House& h, int zone, float tb);
// The zone a wall's windows on a floor open on (side 0 +z, 1 -z, 2 +x, 3 -x
// of its own frame): the receptor patch's (FireHeatWorld.cpp AddBuilding).
int HouseZoneOfWall(const House& h, int side, int floor);
// Its embers into the field (step 11; the b911 consult, corrected by the
// route consult, squad-1122\route\consult.txt, judgement J): a stone house
// once its roof is open, viable brands for kHouseEmberSec (typical 0.05 a
// second, worst 0.3: the tiles hold them in until they fall), and its
// collapse's burst over kHouseBurstSec (typical 60 brands, worst 200); a
// shed or barn (timber and hay) from its flashover for kShedEmberSec
// (typical 0.5 a second, worst 2) and its collapse's burst (200, 500). The
// landing median typical 15 m, worst 40 m; the cap a house's 100 to 300 m, a
// shed's 120 to 400 m (board fragments carry the long range); sigma_ln 0.9
// (Vodvarka 1969; Suzuki and Manzello 2012 to 2014). DayBlend by the day
// index s. A house's body part (none but a fuel station's) and a timber
// building's two parts (its flames over the walls, its body) half each.
constexpr float kHouseEmberSec = 1080.0f, kHouseBurstSec = 30.0f, kShedEmberSec = 750.0f;
constexpr float kHouseEmberRateTyp = 0.05f, kHouseEmberRateWorst = 0.3f;
constexpr float kHouseBurstTyp = 60.0f, kHouseBurstWorst = 200.0f;
constexpr float kShedEmberRateTyp = 0.5f, kShedEmberRateWorst = 2.0f;
constexpr float kShedBurstTyp = 200.0f, kShedBurstWorst = 500.0f;
constexpr float kHouseEmberMedianTypM = 15.0f, kHouseEmberMedianWorstM = 40.0f;
constexpr float kHouseEmberCapTypM = 100.0f, kHouseEmberCapWorstM = 300.0f;
constexpr float kShedEmberCapTypM = 120.0f, kShedEmberCapWorstM = 400.0f;
struct HouseEmbers
{
    float rate = 0.0f, medianM = 10.0f, sigma = 0.9f, capM = 50.0f;
};
HouseEmbers HouseEmbersAt(const House& h, bool body, float tb, float dayIndex);

} // namespace Poseidon::firespread
