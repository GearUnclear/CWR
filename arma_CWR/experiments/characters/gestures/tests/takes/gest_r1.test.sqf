// ============================================================================
//  udgest soldier gestures: in-game checks and 1x review on the cold-open set (fl-rwdi)
//  Written by a generator on production\kit\promolib60.py (edit that, not this file). --nosound.
// ============================================================================
triSimUntil { GM_LIB_READY }
triSimUntil { alive player }
triCaptureAtPresent true
call { prDet = triDeterministic true; logInfo format ["PROMO det %1", prDet] }
call { prRS = triSetRenderScale 1.5; logInfo format ["PROMO rs %1 1.5", prRS] }
call { prMs = triSetMsaa 4; logInfo format ["PROMO msaa %1 4", prMs] }
call { prVs = triSetVsync 0; prCap = triSetFpsCap 0; logInfo format ["PROMO vsync %1 cap %2", prVs, prCap] }
call { prLit = triSetLighting "remastered"; logInfo format ["PROMO lit %1", prLit] }
call { prPin = triPinObjectDetail 1; logInfo format ["PROMO pin %1", prPin] }
call { logInfo format ["PROMO window %1", triGetWindowSize] }
call { logInfo format ["PROMO build %1", triBuildId] }
call { prSeed = triSeedRandom 47; logInfo format ["PROMO seed %1", prSeed] }
player allowDammage false
player setCaptive true
enableRadio false
showCinemaBorder false
call compile preprocessFile "promo_lib.sqf"
call compile preprocessFile "hero.sqf"
call { player setPos [7520, 4840, 0] }
call { setDate [1985, 6, 16, 19, 28] }
call { 0 setOvercast 0.15; 0 setFog 0.03; 0 setRain 0 }
call { setViewDistance 4000 }
PC_CAM = "camera" camCreate (getPos player)
PC_CAM cameraEffect ["internal", "back"]
[] exec "promo_cam.sqs"
[] exec "civclear.sqs"
call { prStep = triSetFixedStep 0.017; setAccTime 1; PC_DT = 0.017; PC_HEAD = 0.255; logInfo format ["PROMO step %1", prStep] }
call { logInfo format ["PROMO start %1 daytime %2 player %3", typeOf player, daytime, getPos player] }
triSimFrames 30
call compile preprocessFile "film_lights.sqf"
call { logInfo format ["filmLightVersion %1", filmLightVersion] }
call { prLift = triSetLighting "exposure=1.15"; logInfo format ["PROMO lift %1", prLift] }
call { gmTrafficTune ["maxCiv", 0]; gmTrafficTune ["maxPatrols", 0]; gmTrafficTune ["maxConvoys", 0]; gmTrafficTune ["maxParked", 0] }
call compile preprocessFile "ev_sc01.sqf"
call compile preprocessFile "gest_lib.sqf"
call { call compile loadFile "\udgest\gest.sqf"; logInfo format ["UDGEST api %1 map %2", UDGEST_VERSION, count UDGEST_MAP] }
call { resistance setFriend [east, 1]; east setFriend [resistance, 1]; civilian setFriend [east, 1]; east setFriend [civilian, 1] }
call { [] call evClear; CO_GEN = 0 }
call { _n = 0; { _x setFlagTexture ""; _n = _n + 1 } forEach (nearestObjects [[7450, 4800, 0], ["FlagCarrier"], 1500]); logInfo format ["PROMO flags blanked %1", _n] }
call { UDH_READY = false; [] exec "\udhen\init.sqs" }
triSimUntil { UDH_READY }
call { logInfo "GEST part mech" }
call { tA = [east, "SoldierEB", [7596.91, 4688.88, 0], 110] call evMan; logInfo format ["GEST spawned tA %1 %2", tA, getMove tA] }
call { (group tA) setBehaviour "SAFE"; tA disableAI "MOVE"; tA allowDammage false }
call { tB = [east, "SoldierEMG", [7598.92, 4691.75, 0], 215] call evMan; logInfo format ["GEST spawned tB %1 %2", tB, getMove tB] }
call { (group tB) setBehaviour "SAFE"; tB disableAI "MOVE"; tB allowDammage false }
call { tC = [east, "SoldierEMG", [7600.92, 4694.62, 0], 215] call evMan; logInfo format ["GEST spawned tC %1 %2", tC, getMove tC] }
call { (group tC) setBehaviour "SAFE"; tC disableAI "MOVE"; tC allowDammage false }
call { tD = [east, "SoldierEB", [7602.93, 4697.49, 0], 110] call evMan; logInfo format ["GEST spawned tD %1 %2", tD, getMove tD] }
call { (group tD) setBehaviour "SAFE"; tD disableAI "MOVE"; tD allowDammage false }
triSimFrames 60
call { removeAllWeapons tB; removeAllWeapons tC; [tA, [7596.91, 4688.88, 0], 110, "stand"] call udGestPlace; [tB, [7598.92, 4691.75, 0], 215, "sit"] call udGestPlace; [tD, [7602.93, 4697.49, 0], 110, "stand"] call udGestPlace; tC switchMove "EffectStandSitDownVer2"; tC disableAI "ANIM" }
call { logInfo format ["GEST have A %1", [tA, GL_PTS] call glHave]; logInfo format ["GEST have B %1", [tB, GL_PTS] call glHave] }
call { [[tA, tB, tC, tD], ["m0_A", "m0_B", "m0_C", "m0_D"], 120] call glFrames }
call { [tA, "A_point_yell"] call udGestPlay; [tB, "B_deadpan"] call udGestPlay; [tC, "B_deadpan"] call udGestPlay; logInfo "GEST step 1" }
call { [[tA, tB, tC, tD], ["m1_A", "m1_B", "m1_C", "m1_D"], 240] call glFrames }
call { [tA, "A_point"] call udGestPlay; [tB, "B_flick"] call udGestPlay; [tC, "B_flick"] call udGestPlay; logInfo "GEST step 2" }
call { [[tA, tB, tC, tD], ["m2_A", "m2_B", "m2_C", "m2_D"], 528] call glFrames }
call { [tA, "A_point_sink"] call udGestPlay; logInfo "GEST step 3" }
call { [[tA, tB, tC, tD], ["m3_A", "m3_B", "m3_C", "m3_D"], 180] call glFrames }
call { [tA, "A_startle"] call udGestPlay; [tD, "B_startle"] call udGestPlay; [tB, "B_startle_sit"] call udGestPlay; [tC, "B_startle_sit"] call udGestPlay; logInfo "GEST step 4" }
call { [[tA, tB, tC, tD], ["m4_A", "m4_B", "m4_C", "m4_D"], 33] call glFrames }
call { tA enableAI "MOVE"; tA stop false; kjSteer [tA, [7618.21, 4673.97, 0], "fast", 1.5, 1]; (group tD) setBehaviour "AWARE"; tD enableAI "MOVE"; tD stop false; kjSteer [tD, [7624.23, 4682.57, 0], "fast", 1.5, 1]; logInfo "GEST step 5 run A D" }
call { [[tA, tB, tC, tD], ["m5_A", "m5_B", "m5_C", "m5_D"], 100] call glFrames }
call { tB enableAI "MOVE"; tB stop false; kjSteer [tB, [7620.22, 4676.84, 0], "fast", 1.5, 1]; tC enableAI "MOVE"; tC stop false; kjSteer [tC, [7622.22, 4679.71, 0], "fast", 1.5, 1]; logInfo "GEST step 6 run B C" }
call { [[tA, tB, tC, tD], ["m6_A", "m6_B", "m6_C", "m6_D"], 150] call glFrames }
call { { kjSteerStop _x; deleteVehicle _x } forEach [tA, tB, tC, tD]; logInfo "GEST mech done" }
triSimFrames 30
call { fenB = "Fence" createVehicle [7583.64, 4693.29, 0]; fenB setDir 35; fenB setPos [7583.64, 4693.29, 0] }
call { HL_FP = kjPoint [fenB, [0, 0, 0]]; cup = "UDCanteenCup" createVehicle HL_FP; cup setDir 30; cup setPos [HL_FP select 0, HL_FP select 1, 0.95]; CUP0 = getPosASL cup }
call { sA = [east, "SoldierEB", [7579.21, 4691.51, 0], 110] call evMan; sB = [east, "SoldierEMG", [7582.23, 4691.29, 0], 215] call evMan; { (group _x) setBehaviour "SAFE"; _x disableAI "MOVE"; _x allowDammage false } forEach [sA, sB]; sB setUnitPos "UP" }
triSimFrames 60
call { removeAllWeapons sB; [sB, [7582.23, 4691.29, 0], 215, "sit"] call udGestPlace }
triSimFrames 120
call { logInfo format ["PROMO sB move %1", getMove sB] }
call { coMark = [[7582, 4692, 0]] call flMark }
call { createCenter civilian; private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [[7584.31, 4689.28, 0], _g, "hen = this", 0.5, "PRIVATE"]; hen setCaptive true; CC_KEEP set [count CC_KEEP, hen] }
call { kjSteerStop sA; kjSteerStop sB; [sA, [7579.21, 4691.51, 0], 110, "stand"] call udGestPlace; sA setMimic "Normal"; sA doWatch [7615.91, 4670.7, 1.6]; [sB, [7582.23, 4691.29, 0], 215, "sit"] call udGestPlace; sB setMimic "Normal"; sB doWatch [7581.69, 4690.51, 0]; hen switchMove ""; [hen, [7584.31, 4689.28, 0], 29.6045] call udHenPlace; cup setPosASL CUP0 }
call { [hen, [7584.56, 4689.72, 0], 95] call udHenPlace }
triSimFrames 150
call { PC_KIND = "lerp"; PC_EASE = 1; PC_ASL = false; PC_FOV0 = 0.385714; PC_FOV1 = 0.385714; PC_E0 = [7582.52, 4690.66, 0.9]; PC_E1 = [7582.22, 4690.75, 0.93]; PC_G0 = [7579.21, 4691.51, 1.45]; PC_G1 = [7579.21, 4691.51, 1.45]; PC_COBJ = objNull; PC_SUBJ = objNull; PC_SUBJP = []; PC_SUBJ2 = objNull; PC_SUBJP2 = []; PC_AIM = false; PC_FA = 0.3; PC_FB = 0.05; PC_SUBJZ = 0; PC_SUBJZ2 = 0; PC_SX = 0.5; PC_SY = 0.5; [] call pcHold }
triSimFrames 4
call { [] call flClear; _w = [[(getPos sA select 0), (getPos sA select 1), 0], ([getPos sA, getPos PC_CAM] call flAz) + 55, 2.4, 2.05] call flPlace; [sA, _w, -1, "overcast", 26, 0.8, 0.5, false, false, 1.55, 1.25] call flSpot; [sA, PC_CAM, 0.5, 3800, [1, false, 2.5, false, 1.55]] call flRim; [sA, PC_CAM, 0, 3800, [1, false, 2.2, false, 1.55]] call flKicker; logInfo format ["PROMO fl count %1 meter %2 err %3", filmLightCount, filmLightMeter, filmLightError] }
call { PC_HEAD = 0.255 }
call { prPz = triPauseGame; prSet = triSettleScene [300, 30, 2]; prSS = triSceneStats; prPz = triUnpauseGame; logInfo format ["PROMO settle %1 %2", prSet, prSS]; logInfo format ["PROMO feat %1", triFeatureState] }
call { CO_GEN = CO_GEN + 1; CO_OFF = 1.5; CO_T0 = time + PC_HEAD; [[0.45, "sA doWatch [7599.04, 4672.75, 1.7]"], [0.8, "sB doWatch [7581.92, 4690.84, 0]"], [1.9, "[hen, ""R""] call udHenLook"], [1.97, "[sA, ""A_point""] call udGestPlay"], [2.3, "sA setMimic ""Smile"""], [2.42, "sA say ""co_a_jockey"""], [3.42, "[hen, 2] call udHenPeck"], [4.2, "[sB, ""B_deadpan""] call udGestPlay"], [4.9, "[hen, 1] call udHenPeck"], [5.05, "sB say ""co_b_shutup"""], [6, "[hen, 2] call udHenPeck"], [6.35, "sA setMimic ""Normal""; sA doWatch [7582.23, 4691.29, 0.8]; [sA, ""A_point_sink""] call udGestPlay"], [7.4, "[] exec ""cup_hop.sqs"""], [7.5, "[hen, 95] call udHenBolt"], [7.6, "sB doWatch [7587.49, 4689.38, 1.0]"], [9, "[] exec ""cup_hop.sqs"""], [10.1, "[] exec ""cup_hop.sqs"""], [10.15, "sA setMimic ""Surprised""; sA doWatch [7222, 4830, 8]"], [10.55, "sB setMimic ""Surprised""; sB doWatch [7222, 4830, 8]"], [10.9, "[] exec ""cup_hop.sqs"""], [11.5, "[sA, ""A_startle""] call udGestPlay"], [11.52, "sA say ""co_a_scream"""], [11.7, "sB say ""co_b_yelp""; [sB, ""B_startle_sit""] call udGestPlay"], [12.4, "sB say ""co_b_go"""]] exec "co_tl.sqs"; "GEST__r1_a35" call pcLogOn; 4.794 call pcGo; prRec = triRecord ["GEST__r1_a35.raw", 297, 0]; logInfo format ["PROMO rec GEST__r1_a35 %1 at %2 daytime %3 step 17 sub 1", prRec, time, daytime] }
triRecordState
call { PC_LOG = false }
call { logInfo format ["PROMO done GEST__r1_a35 %1", triRecordState] }
PC_RUN = false
call { logInfo format ["GEST after GEST__r1_a35 A %1 B %2", getMove sA, getMove sB] }
call { CO_SET = CO_T0 + 7.8 }
triSimUntil { time > CO_SET }
call { CO_GEN = CO_GEN + 1; logInfo format ["GEST settled A %1 B %2", getMove sA, getMove sB] }
call { kjSteerStop sA; kjSteerStop sB; [sA, [7579.21, 4691.51, 0], 110, "stand"] call udGestPlace; sA setMimic "Normal"; sA doWatch [7615.91, 4670.7, 1.6]; [sB, [7582.23, 4691.29, 0], 215, "sit"] call udGestPlace; sB setMimic "Normal"; sB doWatch [7581.69, 4690.51, 0]; hen switchMove ""; [hen, [7584.31, 4689.28, 0], 29.6045] call udHenPlace; cup setPosASL CUP0 }
call { [hen, [7584.56, 4689.72, 0], 95] call udHenPlace }
triSimFrames 150
call { PC_KIND = "lerp"; PC_EASE = 1; PC_ASL = false; PC_FOV0 = 0.5625; PC_FOV1 = 0.5625; PC_E0 = [7583.81, 4688.84, 0.9]; PC_E1 = [7583.73, 4688.71, 0.9]; PC_G0 = [7580, 4691.93, 1.15]; PC_G1 = [7580, 4691.93, 1.15]; PC_COBJ = objNull; PC_SUBJ = objNull; PC_SUBJP = []; PC_SUBJ2 = objNull; PC_SUBJP2 = []; PC_AIM = false; PC_FA = 0.3; PC_FB = 0.05; PC_SUBJZ = 0; PC_SUBJZ2 = 0; PC_SX = 0.5; PC_SY = 0.5; [] call pcHold }
triSimFrames 4
call { [] call flClear; _w = [[(getPos sA select 0), (getPos sA select 1), 0], ([getPos sA, getPos PC_CAM] call flAz) + 65, 2.4, 2.05] call flPlace; [sA, _w, -1.5, "overcast", 26, 0.8, 0.5, false, false, 1.55, 1.25] call flSpot; [sA, PC_CAM, 0.5, 3800, [1, false, 2.5, false, 1.55]] call flRim; [sA, PC_CAM, -0.5, 3800, [1, false, 2.2, false, 1.55]] call flKicker; _w = [[(getPos sB select 0), (getPos sB select 1), 0], ([getPos sB, getPos PC_CAM] call flAz) + -65, 2, 1.25] call flPlace; [sB, _w, -1.5, "overcast", 26, 0.8, 0.5, false, false, 0.85, 1.25] call flSpot; [sB, PC_CAM, 0.5, 3800, [-1, false, 2, false, 0.85]] call flRim; [sB, PC_CAM, -0.5, 3800, [-1, false, 1.8, false, 0.85]] call flKicker; logInfo format ["PROMO fl count %1 meter %2 err %3", filmLightCount, filmLightMeter, filmLightError] }
call { PC_HEAD = 0.255 }
call { prPz = triPauseGame; prSet = triSettleScene [300, 30, 2]; prSS = triSceneStats; prPz = triUnpauseGame; logInfo format ["PROMO settle %1 %2", prSet, prSS]; logInfo format ["PROMO feat %1", triFeatureState] }
call { CO_GEN = CO_GEN + 1; CO_OFF = 1.5; CO_T0 = time + PC_HEAD; [[0.45, "sA doWatch [7599.04, 4672.75, 1.7]"], [0.8, "sB doWatch [7581.92, 4690.84, 0]"], [1.9, "[hen, ""R""] call udHenLook"], [1.97, "[sA, ""A_point""] call udGestPlay"], [2.3, "sA setMimic ""Smile"""], [2.42, "sA say ""co_a_jockey"""], [3.42, "[hen, 2] call udHenPeck"], [4.2, "[sB, ""B_deadpan""] call udGestPlay"], [4.9, "[hen, 1] call udHenPeck"], [5.05, "sB say ""co_b_shutup"""], [6, "[hen, 2] call udHenPeck"], [6.35, "sA setMimic ""Normal""; sA doWatch [7582.23, 4691.29, 0.8]; [sA, ""A_point_sink""] call udGestPlay"], [7.4, "[] exec ""cup_hop.sqs"""], [7.5, "[hen, 95] call udHenBolt"], [7.6, "sB doWatch [7587.49, 4689.38, 1.0]"], [9, "[] exec ""cup_hop.sqs"""], [10.1, "[] exec ""cup_hop.sqs"""], [10.15, "sA setMimic ""Surprised""; sA doWatch [7222, 4830, 8]"], [10.55, "sB setMimic ""Surprised""; sB doWatch [7222, 4830, 8]"], [10.9, "[] exec ""cup_hop.sqs"""], [11.5, "[sA, ""A_startle""] call udGestPlay"], [11.52, "sA say ""co_a_scream"""], [11.7, "sB say ""co_b_yelp""; [sB, ""B_startle_sit""] call udGestPlay"], [12.4, "sB say ""co_b_go"""]] exec "co_tl.sqs"; "GEST__r1_two" call pcLogOn; 7.956 call pcGo; prRec = triRecord ["GEST__r1_two.raw", 483, 0]; logInfo format ["PROMO rec GEST__r1_two %1 at %2 daytime %3 step 17 sub 1", prRec, time, daytime] }
triRecordState
call { PC_LOG = false }
call { logInfo format ["PROMO done GEST__r1_two %1", triRecordState] }
PC_RUN = false
call { logInfo format ["GEST after GEST__r1_two A %1 B %2", getMove sA, getMove sB] }
call { kjSteerStop sA; kjSteerStop sB; [sA, [7579.21, 4691.51, 0], 110, "stand"] call udGestPlace; sA setMimic "Normal"; sA doWatch [7615.91, 4670.7, 1.6]; [sB, [7582.23, 4691.29, 0], 215, "sit"] call udGestPlace; sB setMimic "Normal"; sB doWatch [7581.69, 4690.51, 0]; hen switchMove ""; [hen, [7584.31, 4689.28, 0], 29.6045] call udHenPlace; cup setPosASL CUP0 }
call { hen setPos [7637.71, 4701.82, 0] }
triSimFrames 150
call { PC_KIND = "lerp"; PC_EASE = 1; PC_ASL = false; PC_FOV0 = 0.482143; PC_FOV1 = 0.482143; PC_E0 = [7588.08, 4688.48, 1.1]; PC_E1 = [7587.9, 4688.57, 1.1]; PC_G0 = [7580.25, 4692.98, 1.4]; PC_G1 = [7580.25, 4692.98, 1.4]; PC_COBJ = objNull; PC_SUBJ = objNull; PC_SUBJP = []; PC_SUBJ2 = objNull; PC_SUBJP2 = []; PC_AIM = false; PC_FA = 0.3; PC_FB = 0.05; PC_SUBJZ = 0; PC_SUBJZ2 = 0; PC_SX = 0.5; PC_SY = 0.5; [] call pcHold }
triSimFrames 4
call { [] call flClear; _w = [[(getPos sA select 0), (getPos sA select 1), 0], ([getPos sA, getPos PC_CAM] call flAz) + 65, 2.4, 2.05] call flPlace; [sA, _w, -1.5, "overcast", 26, 0.8, 0.5, false, false, 1.55, 1.25] call flSpot; [sA, PC_CAM, 0.5, 3800, [1, false, 2.5, false, 1.55]] call flRim; [sA, PC_CAM, -0.5, 3800, [1, false, 2.2, false, 1.55]] call flKicker; _w = [[(getPos sB select 0), (getPos sB select 1), 0], ([getPos sB, getPos PC_CAM] call flAz) + -65, 2, 1.25] call flPlace; [sB, _w, -1.5, "overcast", 26, 0.8, 0.5, false, false, 0.85, 1.25] call flSpot; [sB, PC_CAM, 0.5, 3800, [-1, false, 2, false, 0.85]] call flRim; [sB, PC_CAM, -0.5, 3800, [-1, false, 1.8, false, 0.85]] call flKicker; logInfo format ["PROMO fl count %1 meter %2 err %3", filmLightCount, filmLightMeter, filmLightError] }
call { PC_HEAD = 0.255 }
call { prPz = triPauseGame; prSet = triSettleScene [300, 30, 2]; prSS = triSceneStats; prPz = triUnpauseGame; logInfo format ["PROMO settle %1 %2", prSet, prSS]; logInfo format ["PROMO feat %1", triFeatureState] }
call { CO_GEN = CO_GEN + 1; CO_OFF = 9.4; CO_T0 = time + PC_HEAD; [[0.45, "sA doWatch [7599.04, 4672.75, 1.7]"], [0.8, "sB doWatch [7581.92, 4690.84, 0]"], [1.97, "[sA, ""A_point""] call udGestPlay"], [2.3, "sA setMimic ""Smile"""], [2.42, "sA say ""co_a_jockey"""], [4.2, "[sB, ""B_deadpan""] call udGestPlay"], [5.05, "sB say ""co_b_shutup"""], [6.35, "sA setMimic ""Normal""; sA doWatch [7582.23, 4691.29, 0.8]; [sA, ""A_point_sink""] call udGestPlay"], [7.4, "[] exec ""cup_hop.sqs"""], [7.6, "sB doWatch [7587.49, 4689.38, 1.0]"], [9, "[] exec ""cup_hop.sqs"""], [10.1, "[] exec ""cup_hop.sqs"""], [10.15, "sA setMimic ""Surprised""; sA doWatch [7222, 4830, 8]"], [10.55, "sB setMimic ""Surprised""; sB doWatch [7222, 4830, 8]"], [10.9, "[] exec ""cup_hop.sqs"""], [11.5, "[sA, ""A_startle""] call udGestPlay"], [11.52, "sA say ""co_a_scream"""], [11.6, "[sA, 0.5, [[7578.38, 4693.8, 0], [7572.28, 4699.05, 0], [7556.85, 4708.39, 0]], ""fast"", 1.0, ""SAFE""] exec ""go.sqs""; [sB, 2.2, [[7579.65, 4694.74, 0], [7572.28, 4699.05, 0], [7559.41, 4708.55, 0]], ""fast"", 0.92, ""SAFE""] exec ""go.sqs"""], [11.7, "sB say ""co_b_yelp""; [sB, ""B_startle_sit""] call udGestPlay"], [12.4, "sB say ""co_b_go"""]] exec "co_tl.sqs"; "GEST__r1_wide" call pcLogOn; 5.304 call pcGo; prRec = triRecord ["GEST__r1_wide.raw", 327, 0]; logInfo format ["PROMO rec GEST__r1_wide %1 at %2 daytime %3 step 17 sub 1", prRec, time, daytime] }
triRecordState
call { PC_LOG = false }
call { logInfo format ["PROMO done GEST__r1_wide %1", triRecordState] }
PC_RUN = false
call { logInfo format ["GEST after GEST__r1_wide A %1 B %2", getMove sA, getMove sB] }
PC_QUIT = true
call { prStep = triSetFixedStep 0 }
call { logInfo format ["PROMO END"] }
triEndTest
