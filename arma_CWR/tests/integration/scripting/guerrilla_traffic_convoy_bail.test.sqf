// ============================================================================
//  Guerrilla Mode ambient road traffic - a convoy ROUTED UNDER FIRE raises the
//  traffic alarm even though its truck crew got out alive (issue #170).
//  Full Remaster lane, mission guerrilla_offscreen.abel (Outpost <-> SEBase is
//  the occupier route).
//  The convoy loses its escort while the fight is fresh, so the truck crew
//  bails.  The driver and the group are alive, which is the ordinary branch of
//  AbandonEntry: it used to fire "bailed" and drop the row without queueing
//  the TrafficAmbush that a wiped convoy leaves.
//  Alert sources under control: zone knowledge counts only what the occupier
//  knows about the PLAYER, so a separate resistance soldier starts the fight
//  and the player stands well out of it, unarmed and captive.  Only the
//  ambush can turn the Outpost RED.
// ============================================================================

triSimUntil { GM_LIB_READY }
player allowDammage false
removeAllWeapons player
player setCaptive true
GM_QRF_TICK = 999999

cbBailed = []
gmTrafficOnEvent ["bailed", {cbBailed = cbBailed + [_this]}]

cbOut = gmZoneIndex "Outpost"
cbVil = gmZoneIndex "Village"
triAssertGe [cbOut, 0]
triAssertGe [cbVil, 0]
cbPos = (gmZone cbVil) select 8
player setPos [cbPos select 0, cbPos select 1, 0]
triSimFrames 5

cbTruck = gmTrafficForceSpawn ["convoy", cbOut]
triAssertEq [(format ["%1", isNull cbTruck]), "false"]
cbEsc = gmTrafficEscort cbTruck
triAssertEq [(format ["%1", isNull cbEsc]), "false"]
cbDrv = driver cbTruck
triAssertEq [(format ["%1", alive cbDrv]), "true"]
cbTruck allowDammage false

// cargo riders go first, in both hulls: getting a seated rider out trips the
// upstream AI_ERROR(_state == InCargo) check, which strict mode treats as fatal
// (see guerrilla_offscreen_convoy; a separate defect)
{if (_x != cbDrv) then {deleteVehicle _x}} forEach (crew cbTruck)
{if ((_x != (driver cbEsc)) and (_x != (gunner cbEsc))) then {deleteVehicle _x}} forEach (crew cbEsc)
triSimFrames 5
{_x allowDammage false} forEach (units (group cbDrv))
cbEsc allowDammage false

// -- the fight: both hulls out of fuel so the staging stands still, then a
//    resistance soldier 12 m off the truck's flank fires one LAW at it.  The
//    blast discloses every enemy group around it (Landscape::Disclose, whose
//    reach grows with the round), which is what the bail trigger reads.
//    COMBAT alone would not prove that: a leader who merely sees an enemy
//    sets it too.  Nobody but the escort hull may be hurt ----------------------
cbTruck setFuel 0
cbEsc setFuel 0
triSimUntil { (abs (speed cbTruck)) < 0.5 }
cbG = createGroup resistance
cbD = getDir cbTruck
cbT = getPos cbTruck
"SoldierGB" createUnit [[(cbT select 0) + (12 * (sin (cbD + 90))), (cbT select 1) + (12 * (cos (cbD + 90))), 0], cbG, "cbFoe = this", 0.5, "PRIVATE"]
cbFoe allowDammage false
cbFoe disableAI "MOVE"
cbFoe disableAI "TARGET"
cbFoe disableAI "AUTOTARGET"
cbFoe setDir (cbD - 90)
removeAllWeapons cbFoe
cbFoe addMagazine "LAWLauncher"
cbFoe addWeapon "LAWLauncher"
cbFoe selectWeapon "LAWLauncher"
cbShots = 0
cbFoe addEventHandler ["fired", {cbShots = cbShots + 1}]
triSimFrames 60
cbFoe fire "LAWLauncher"
triSimUntil { cbShots >= 1 }
triSimUntil { (behaviour cbDrv) == "COMBAT" }
triAssertEq [(format ["%1", cbTruck in gmTrafficVehicles]), "true"]
triAssertEq [count cbBailed, 0]
// nobody has alarmed the zone about the player
triAssertEq [(gmZoneAlert cbOut), 0]
cbHeat0 = (gmZone cbOut) select 6

// -- escort lost under fire: the crew bails, alive -----------------------------
cbEsc allowDammage true
cbEsc setDammage 1
triSimUntil { (count cbBailed) >= 1 }
triAssertEq [(format ["%1", ((cbBailed select 0) select 0) == cbTruck]), "true"]
triAssertEq [((cbBailed select 0) select 1), "convoy"]
triAssertEq [(format ["%1|%2", alive cbTruck, alive cbDrv]), "true|true"]
triAssertEq [(format ["%1", cbTruck in gmTrafficVehicles]), "false"]

// -- the alarm: a routed convoy is a RED-band contact at the Outpost, with heat -
triSimUntil { (gmZoneAlert cbOut) == 2 }
triAssertGt [((gmZone cbOut) select 6), cbHeat0]
triAssertEq [count cbBailed, 1]

triEndTest
