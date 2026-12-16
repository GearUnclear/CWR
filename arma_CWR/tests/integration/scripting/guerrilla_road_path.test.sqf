// ============================================================================
//  gmRoadPath on Malden (issue #221): a route between two road points follows
//  the road net, over any length, and is empty when an end has no road.
//  Before the fix every call returned [].
// ============================================================================

triSimUntil { GM_LIB_READY }

rpFrom = [7120, 6068, 0]
rpTo = [7404, 6025, 0]
rpPath = gmRoadPath [rpFrom, rpTo]
triAssertGe [count rpPath, 10]
triAssertGe [20, (rpPath select 0) distance rpFrom]
triAssertGe [20, (rpPath select ((count rpPath) - 1)) distance rpTo]

// -- every point is on a road -------------------------------------------------
rpOff = 0
{if ((count (gmRoadNearest _x)) == 0) then {rpOff = rpOff + 1}} forEach rpPath
triAssertEq [rpOff, 0]

// -- Village to La Riviere, far past the AI's 100-link hop ---------------------
rpLong = gmRoadPath [rpFrom, [3854, 3250, 0]]
triAssertGe [count rpLong, 200]

// -- no road at one end: the sea ----------------------------------------------
triAssertEq [count (gmRoadPath [rpFrom, [100, 100, 0]]), 0]

triEndTest
