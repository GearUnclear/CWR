// ============================================================================
//  Town posts (issue #72), phase 1 of 2. Boots the SHIPPED Guerrilla.Abel
//  template and proves on Houdan (the "Village" CITY zone, inside the 800 m
//  cacheRadius at boot):
//    t1  the garrison of 4 is split: a guard group at a road approach and a
//        patrol. The post is on the edge of the town, inside the 150 m circle
//        the support gate counts, beside the road and not on it;
//    t2  the patrol walks: its leader gets well away from where he was while
//        the guards stay at their post;
//    t3  the order qrf.sqs gives on YELLOW, a group `move` to the responders,
//        takes the patrol out of the town, and the guards are still at their
//        post. The test gives the order itself: until issue #105 is fixed a
//        contact made with `reveal` has its last-known position at [0,0,0];
//    then saves for phase 2.
// ============================================================================

triSimUntil { GM_LIB_READY }
player allowDammage false
GM_COMP_ALIVE = [false]
{deleteVehicle _x} forEach ((units group player) - [player])

tpDist = {((((_this select 0) select 0) - ((_this select 1) select 0)) ^ 2 + (((_this select 0) select 1) - ((_this select 1) select 1)) ^ 2) ^ 0.5}
tpV = gmZoneIndex "Village"
triAssertGe [tpV, 0]
tpPos = (gmZone tpV) select 8

// ---- t1: the split and the post ---------------------------------------------
triSimUntil { gmGarrisonSpawned tpV }
triAssertEq [(gmGarrisonLive tpV), 4]
triAssertEq [(count (gmGarrisonGroups tpV)), 2]
triAssertEq [(count (gmGarrisonPosts tpV)), 1]
triAssertEq [(count (gmGarrisonResponders tpV)), 1]
tpGuard = ((gmGarrisonPosts tpV) select 0) select 0
tpPost = ((gmGarrisonPosts tpV) select 0) select 1
tpPatrol = (gmGarrisonResponders tpV) select 0
triAssertEq [(count units tpGuard), 2]
triAssertEq [(count units tpPatrol), 2]
tpD = [tpPost, tpPos] call tpDist
triAssertGe [tpD, 80]
triAssertGe [130, tpD]
tpRoad = gmRoadNearest tpPost
triAssertGe [20, ([tpPost, tpRoad] call tpDist)]
// the military post next door keeps its one group and has no guards
tpO = gmZoneIndex "Outpost"
triSimUntil { gmGarrisonSpawned tpO }
triAssertEq [(count (gmGarrisonPosts tpO)), 0]
triAssertEq [(count (gmGarrisonResponders tpO)), (count (gmGarrisonGroups tpO))]

// ---- t2: the patrol walks, the guards stand ---------------------------------
tpP0 = getPos leader tpPatrol
triSimUntil { ([(getPos leader tpPatrol), tpP0] call tpDist) > 40 }
triAssertGe [25, ([(getPos leader tpGuard), tpPost] call tpDist)]

// ---- t3: the responders' move takes the patrol only --------------------------
{_x setBehaviour "AWARE"; _x move (getPos player)} forEach (gmGarrisonResponders tpV)
triSimUntil { ([(getPos leader tpPatrol), tpPos] call tpDist) > 160 }
triAssertGe [25, ([(getPos leader tpGuard), tpPost] call tpDist)]

triAssertEq [(triSaveGame "townposts"), "OK"]
triEndTest
