triSimUntil { not (isNil "GM_AID_READY") }
triSimUntil { not (isNil "gmShkTicks") }
GM_SHK_CHANCE = -100
GM_COMP_ALIVE = [false]
player allowDammage false
removeAllWeapons player
triSimUntil { (not (isNull (GM_AID_NPC select 0))) and (not (isNull (GM_AID_NPC select 1))) }
saPostB = GM_AID_NPC select 1
saPosB = GM_AID_POS select 1
// the player's side kills the worker of post 0: every town pays once
[GM_AID_NPC select 0, player] call GM_AID_fnKilledEH
(GM_AID_NPC select 0) setDammage 1
triSimUntil { GM_AID_DEAD select 0 }
saT = gmCivTicks
triSimUntil { gmCivTicks > saT + 2 }
saSum = 0
{saSum = saSum + ((gmZone (gmZoneIndex _x)) select GM_Z_SUPPORT)} forEach ["Houdan", "Dourdan", "Arudy", "Saint Louis"]
triAssertEq [saSum, 160]
// stand at the open post with one consignment and the menu mounted
player setPos [(saPosB select 0) + 2, saPosB select 1, 0]
gmAidCarried = 1
triSimUntil { gmAidTakeLbl == "Take aid consignment (free)" }
saTick = gmAidTicks
triAssertEq [(triSaveGame "guerrilla_aid"), "OK"]
triEndTest
