// ============================================================================
//  Hen review take: every action, close and medium, 1x, dusk, the cold-open road (gate mark)
//  Written by gen_hen_tests.py / henlib.py (edit those, not this file). HenLab.Eden.
// ============================================================================
triSimUntil { alive player }
triCaptureAtPresent true
call compile preprocessFile "hen_lib.sqf"
call { logInfo format ["HEN lib %1", HL_VERSION] }
call { hlLit = triSetLighting "remastered"; hlPin = triPinObjectDetail 1; logInfo format ["HEN look %1 %2 window %3", hlLit, hlPin, triGetWindowSize] }
player allowDammage false
player setCaptive true
removeAllWeapons player
call { player setPos [4900, 3960, 0] }
enableRadio false
showCinemaBorder false
call { setDate [1985, 6, 16, 18, 55] }
call { 0 setOvercast 0.2; 0 setFog 0; 0 setRain 0 }
call { setViewDistance 1500 }
call { createCenter civilian; createCenter west; createCenter east; hlGC = createGroup civilian }
call { HL_CAM = "camera" camCreate [4900, 3960, 30]; HL_CAM cameraEffect ["internal", "back"]; HL_CAM camCommit 0 }
call { HW_ON = false; HW_QUIT = false; HL_ARMED = false; HL_ARMF = 0 }
call { hlStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["HEN step %1", hlStep] }
triSimFrames 30
call { HL_REF = [5305.4, 4065.6, [5305.4, 4065.6] call hlGnd]; logInfo format ["HEN ref gate %1 heading 60.06", HL_REF] }
call { UDH_READY = false; [] exec "\udhen\init.sqs" }
triSimUntil { UDH_READY }
call { logInfo format ["HEN review api %1 place %2 bolt %3", UDH_VERSION, !(isNil "udHenPlace"), !(isNil "udHenBolt")] }
call { private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [([[5305.4, 4065.6], 60.06, 0, -2.2] call hlOff), _g, "hen = this", 0.5, "PRIVATE"] }
call { if (!(isNull hen)) then { hen setPos ([[5305.4, 4065.6], 60.06, 0, -2.2] call hlOff); hen setDir 150.06; hen setCaptive true; hen call hlAnimLog }; logInfo format ["HEN spawn %1 type %2 alive %3 move %4 pos %5", time, typeOf hen, alive hen, getMove hen, getPosASL hen] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1 }
call { HL_FP = ([[5305.4, 4065.6], 60.06, 6, 4] call hlOff); fen = "Fence" createVehicle HL_FP; fen setDir 150.06; fen setPos [HL_FP select 0, HL_FP select 1, 0] }
call { HL_FP = kjPoint [fen, [0, 0, 0]]; cup = "UDCanteenCup" createVehicle HL_FP; cup setDir 30; cup setPos [HL_FP select 0, HL_FP select 1, 1.1] }
call { HL_CUP0 = getPosASL cup }
call { HL_PP = ([[5305.4, 4065.6], 60.06, 2, 0] call hlOff); HL_PG = [HL_PP select 0, HL_PP select 1] call hlGnd }
call { hen setPos [HL_PP select 0, HL_PP select 1, 0]; hen setDir 150.06; hen switchMove ""; cup setPos [(HL_PP select 0) + 0.25, HL_PP select 1, 0] }
call { cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + 0]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + 0] }
call { private ["_e"]; _e = [HL_PP, 60.06, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0 }
triSimFrames 3
call { logInfo format ["HEN sinkprobe road dz 0 hen %1 cup %2 gnd %3 foot %4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]] }
triScreenshot "sink_road_00"
call { cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + 0.01]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + 0.01] }
call { private ["_e"]; _e = [HL_PP, 60.06, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0 }
triSimFrames 3
call { logInfo format ["HEN sinkprobe road dz 0.01 hen %1 cup %2 gnd %3 foot %4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]] }
triScreenshot "sink_road_01"
call { cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + 0.02]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + 0.02] }
call { private ["_e"]; _e = [HL_PP, 60.06, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0 }
triSimFrames 3
call { logInfo format ["HEN sinkprobe road dz 0.02 hen %1 cup %2 gnd %3 foot %4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]] }
triScreenshot "sink_road_02"
call { cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + 0.03]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + 0.03] }
call { private ["_e"]; _e = [HL_PP, 60.06, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0 }
triSimFrames 3
call { logInfo format ["HEN sinkprobe road dz 0.03 hen %1 cup %2 gnd %3 foot %4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]] }
triScreenshot "sink_road_03"
call { HL_PP = ([[5305.4, 4065.6], 60.06, 2, 7.5] call hlOff); HL_PG = [HL_PP select 0, HL_PP select 1] call hlGnd }
call { hen setPos [HL_PP select 0, HL_PP select 1, 0]; hen setDir 150.06; hen switchMove ""; cup setPos [(HL_PP select 0) + 0.25, HL_PP select 1, 0] }
call { cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + 0]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + 0] }
call { private ["_e"]; _e = [HL_PP, 60.06, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0 }
triSimFrames 3
call { logInfo format ["HEN sinkprobe grass dz 0 hen %1 cup %2 gnd %3 foot %4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]] }
triScreenshot "sink_grass_00"
call { cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + 0.01]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + 0.01] }
call { private ["_e"]; _e = [HL_PP, 60.06, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0 }
triSimFrames 3
call { logInfo format ["HEN sinkprobe grass dz 0.01 hen %1 cup %2 gnd %3 foot %4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]] }
triScreenshot "sink_grass_01"
call { cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + 0.02]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + 0.02] }
call { private ["_e"]; _e = [HL_PP, 60.06, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0 }
triSimFrames 3
call { logInfo format ["HEN sinkprobe grass dz 0.02 hen %1 cup %2 gnd %3 foot %4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]] }
triScreenshot "sink_grass_02"
call { cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + 0.03]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + 0.03] }
call { private ["_e"]; _e = [HL_PP, 60.06, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0 }
triSimFrames 3
call { logInfo format ["HEN sinkprobe grass dz 0.03 hen %1 cup %2 gnd %3 foot %4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]] }
triScreenshot "sink_grass_03"
call { cup setPos [HL_FP select 0, HL_FP select 1, 1.1]; HL_CUP0 = getPosASL cup }
call { [hen, ([[5305.4, 4065.6], 60.06, 0, -2.3] call hlOff), 150.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, -0.4, 2.6] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 0, -1.1] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.45]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.16]; HL_CAM camSetFov 0.62; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[0.4, "[hen, ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff)] call udHenWalkTo"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r01_walk_in_medium.raw", 315, 0]; logInfo format ["HEN rec r01_walk_in_medium %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r01_walk_in_medium %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { [hen, ([[5305.4, 4065.6], 60.06, 0, -1.5] call hlOff), 150.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, 0.25, 1.4] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 0, -0.6] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.22]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.2]; HL_CAM camSetFov 0.36; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[0.3, "[hen, ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff)] call udHenWalkTo"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r02_walk_in_close.raw", 210, 0]; logInfo format ["HEN rec r02_walk_in_close %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r02_walk_in_close %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { [hen, ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff), 170.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, 0, 2.5] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.25]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.25]; HL_CAM camSetFov 0.27; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[0.9, "[hen, ""R""] call udHenLook"], [2.6, "[hen, ""L""] call udHenLook"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r03_look_close.raw", 210, 0]; logInfo format ["HEN rec r03_look_close %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r03_look_close %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { [hen, ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff), 120.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, -1.6, 1.2] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.6]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.2]; HL_CAM camSetFov 0.55; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[0.6, "[hen, ""L""] call udHenLook"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r04_look_medium.raw", 120, 0]; logInfo format ["HEN rec r04_look_medium %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r04_look_medium %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { [hen, ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff), 60.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, 0.1, 1.15] call hlOff); _g = ([[5305.4, 4065.6], 60.06, -0.08, 0] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.18]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.12]; HL_CAM camSetFov 0.33; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[0.5, "[hen, 2] call udHenPeck"], [1.9, "[hen, 1] call udHenPeck"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r05_peck_close.raw", 138, 0]; logInfo format ["HEN rec r05_peck_close %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r05_peck_close %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, 1.5, 1.4] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.7]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.15]; HL_CAM camSetFov 0.55; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[0.5, "[hen, 1] call udHenPeck"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r06_peck_medium.raw", 90, 0]; logInfo format ["HEN rec r06_peck_medium %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r06_peck_medium %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { [hen, ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff), 200.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, -0.55, 0.75] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.32]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.24]; HL_CAM camSetFov 0.45; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [] exec "hen_review_shot.sqs"; hlRec = triRecord ["r07_idle_close.raw", 195, 0]; logInfo format ["HEN rec r07_idle_close %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r07_idle_close %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { [hen, ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff), 200.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, -0.8, 3] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 1.2, 0] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.8]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.2]; HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[1, "[hen, 60.06, true] call udHenBolt"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r08_bolt_hop_medium.raw", 108, 0]; logInfo format ["HEN rec r08_bolt_hop_medium %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r08_bolt_hop_medium %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { hen call udHenStop }
call { [hen, ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff), 90.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, -1, 0.7] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 0.5, 0] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.3]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.2]; HL_CAM camSetFov 0.5; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[0.8, "[hen, 80.06] call udHenBolt"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r09_bolt_close.raw", 78, 0]; logInfo format ["HEN rec r09_bolt_close %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r09_bolt_close %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { hen call udHenStop }
call { [hen, ([[5305.4, 4065.6], 60.06, -2.5, 0] call hlOff), 60.06] call udHenPlace }
call { private ["_e", "_g"]; _e = ([[5305.4, 4065.6], 60.06, 0, 3.6] call hlOff); _g = ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff); HL_CAM camSetPos [_e select 0, _e select 1, 0.5]; HL_CAM camSetTarget [_g select 0, _g select 1, 0.2]; HL_CAM camSetFov 0.9; HL_CAM camCommit 0 }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [[0.5, "[hen, 60.06] call udHenBolt"]] exec "hen_review_shot.sqs"; hlRec = triRecord ["r10_run_side.raw", 90, 0]; logInfo format ["HEN rec r10_run_side %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r10_run_side %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { hen call udHenStop }
call { private ["_c", "_e"]; _c = getPosASL cup; _e = [[_c select 0, _c select 1], 210.06, -0.55, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, (_c select 2) - ([_e select 0, _e select 1] call hlGnd) + 0.07]; HL_CAM camSetTarget [_c select 0, _c select 1, (_c select 2) - ([_c select 0, _c select 1] call hlGnd) + 0.045]; HL_CAM camSetFov 0.12; HL_CAM camCommit 0 }
call { [cup, [15, 63, 96, 120], 0.015, 2] exec "hen_hop.sqs" }
call { hlPz = triPauseGame; hlSet = triSettleScene [150, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [] exec "hen_review_shot.sqs"; hlRec = triRecord ["r11_cup_thuds.raw", 138, 0]; logInfo format ["HEN rec r11_cup_thuds %1 armed %2 time %3 daytime %4", hlRec, HL_ARMF, time, daytime] }
triRecordState
call { logInfo format ["HEN rec done r11_cup_thuds %1 frame %2 move %3", triRecordState, triFrameCount, getMove hen] }
call { HL_ARMED = false }
call { logInfo format ["HEN review end %1 cup %2 cup0 %3", time, getPosASL cup, HL_CUP0] }
call { HW_QUIT = true }
call { hlStep = triSetFixedStep 0 }
call { logInfo format ["HEN END %1", time] }
triEndTest
