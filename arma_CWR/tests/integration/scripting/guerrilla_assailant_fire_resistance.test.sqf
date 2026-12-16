triSimUntil { not (isNil "GM_AS_READY") }
GM_AS_REMAINING = 100000
GM_SHK_CHANCE = -100
GM_COMP_ALIVE = [false]
GM_CIV_RADIUS = 0
GM_QRF_TICK = 999999
{deleteVehicle _x} forEach ((units group player) - [player])
player allowDammage false
removeAllWeapons player
player setCaptive true
player setPos [7500, 5700, 0]
asZone = gmZoneIndex "Village"
asG = [asZone] call GM_fnCivSpawnTown
asShooter = leader asG
asShooter setPos [7480, 5700, 0]
asShooter setDir 90
asShooter disableAI "MOVE"
asShooter allowDammage false
asShots = 0
asShooter addEventHandler ["fired", {asShots = asShots + 1}]
asTG = createGroup resistance
"SoldierGB" createUnit [[7500,5700,0],asTG,"asTarget = this",0.5,"PRIVATE"]
// Keep the personal extorter off the shooter/target line: a bullet aimed
// at the player must not hit the fixture soldier on its way past.
player setPos [7480,6000,0]
asTarget disableAI "TARGET"
asTarget disableAI "AUTOTARGET"
asTarget disableAI "MOVE"
asTarget stop true
(group asTarget) setCombatMode "BLUE"
// A shot at anyone is not evidence of a shot at this soldier, even when the
// shooter also knows about him. Hit reports [victim, shooter, damage]; only
// this assailant hitting this soldier counts. Leave damage enabled so the
// native Hit event can fire.
asTargetHits = 0
asTarget addEventHandler ["hit", {if ((_this select 1) == asShooter) then {asTargetHits = asTargetHits + 1}}]
triAssert [gmAssailantRegister [asShooter,"RESISTER",player,"Village"]]
triSimUntil { asTargetHits > 0 }
triAssertGe [asTargetHits, 1]
triAssertGt [asShots, 0]
triAssert [captive player]
triAssertEq [gmUndercoverStatus, 0]
triAssertEq [gmUndercoverWitnesses, 0]
triAssertGe [((group asShooter) knowsAbout asTarget), 0.1]
triEndTest
