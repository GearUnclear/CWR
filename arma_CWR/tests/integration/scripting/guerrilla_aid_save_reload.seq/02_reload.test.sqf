triSimUntil { not (isNil "GM_AID_READY") }
triAssertEq [(triLoadGame "guerrilla_aid"), "OK"]
triSimFrames 3
triSimUntil { gmAidTicks > saTick + 3 }
triAssert [GM_AID_DEAD select 0]
triAssert [not (GM_AID_DEAD select 1)]
triAssert [not (isNull saPostB)]
triAssertEq [(GM_AID_NPC select 1), saPostB]
triAssertEq [gmAidCarried, 1]
// the restored menu still reaches the manager
[player, player, gmAidTakeAct] exec "\gmcore\scripts\aid_action.sqs"
triSimUntil { gmAidCarried == 2 }
// visit both towns: the closed post stays empty, nobody is charged again
saZ = (gmZone (gmZoneIndex (GM_AID_ZONES select 0))) select GM_Z_POS
player setPos [saZ select 0, saZ select 1, 0]
saT = gmAidTicks
triSimUntil { gmAidTicks > saT + 8 }
triAssert [GM_AID_DEAD select 0]
saLive = 0
if (not (isNull (GM_AID_NPC select 0))) then {if (alive (GM_AID_NPC select 0)) then {saLive = 1}}
triAssertEq [saLive, 0]
player setPos [(saPosB select 0) + 2, saPosB select 1, 0]
saT = gmCivTicks
triSimUntil { gmCivTicks > saT + 2 }
saSum = 0
{saSum = saSum + ((gmZone (gmZoneIndex _x)) select GM_Z_SUPPORT)} forEach ["Houdan", "Dourdan", "Arudy", "Saint Louis"]
triAssertEq [saSum, 160]
// the killed-EH came back with the body: his death still closes his post
saPostB setDammage 1
triSimUntil { GM_AID_DEAD select 1 }
triEndTest
