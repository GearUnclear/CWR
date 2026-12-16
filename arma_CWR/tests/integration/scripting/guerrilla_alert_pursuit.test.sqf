// ============================================================================
//  Guerrilla Mode - a pursuing garrison still alerts its own post (issue #109).
//    The alert machine used to place every occupier group by position alone:
//    a garrison that chased the player more than zoneArea (150 m) from every
//    zone centre had its live contact thrown away, so its post stayed GREEN.
//    The garrison cache's home zone now wins.  Full Remaster lane, mission
//    guerrilla_native.abel:
//      1. the Outpost garrison is moved, whole, to open ground more than
//         zoneArea from every zone, and held there without firing;
//      2. it sees the player standing 30 m away;
//      3. the Outpost (and only the Outpost) leaves GREEN.
// ============================================================================

triSimUntil { GM_LIB_READY }
player allowDammage false

// -- staging isolation, as in guerrilla_native_undercover: no companions, no
//    QRF convoy driving fresh groups into the stage ---------------------------
GM_COMP_ALIVE = [false]
GM_QRF_TICK = 999999
{deleteVehicle _x} forEach ((units group player) - [player])

gpOut = gmZoneIndex "Outpost"
triAssertGe [gpOut, 0]
triSimUntil { gmGarrisonSpawned gpOut }
triAssertEq [(gmZoneAlert gpOut), 0]
gpGrp = (gmGarrisonGroups gpOut) select 0
gpGrp setCombatMode "BLUE"
{_x disableAI "MOVE"; _x stop true} forEach (units gpGrp)

// -- the stage: no zone centre within zoneArea, seeded towns included ---------
gpPos = [7400, 6200, 0]
gpMin = 999999
gpI = 0
while {gpI < gmZoneCount} do {gpD = ((gmZone gpI) select 8) distance gpPos; if (gpD < gpMin) then {gpMin = gpD}; gpI = gpI + 1}
triAssertGt [gpMin, 200]

// -- the chase: the whole garrison out of its zone, the player in front of it --
gpN = 0
{_x setPos [(gpPos select 0) + gpN * 3, gpPos select 1, 0]; _x setDir 270; gpN = gpN + 1} forEach (units gpGrp)
player setPos [(gpPos select 0) - 30, gpPos select 1, 0]
player setCaptive false
gpGrp reveal player
triSimUntil { (gpGrp knowsAbout player) >= 1 }

// -- the home zone hears it ---------------------------------------------------
triSimUntil { (gmZoneAlert gpOut) >= 1 }
triAssertGt [((leader gpGrp) distance ((gmZone gpOut) select 8)), 150]
// -- and no other zone does ---------------------------------------------------
gpOther = 0
gpI = 0
while {gpI < gmZoneCount} do {if ((gpI != gpOut) and ((gmZoneAlert gpI) > 0)) then {gpOther = gpOther + 1}; gpI = gpI + 1}
triAssertEq [gpOther, 0]

triEndTest
