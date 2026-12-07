// ============================================================================
//  Canteen cup: 1.1 m on a Fence sandbag wall, 1.5 cm hops for 2 frames on the four thud frames, recorded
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
call { setDate [1985, 6, 16, 19, 40] }
call { 0 setOvercast 0.2; 0 setFog 0; 0 setRain 0 }
call { setViewDistance 1500 }
call { createCenter civilian; createCenter west; createCenter east; hlGC = createGroup civilian }
call { HL_CAM = "camera" camCreate [4900, 3960, 30]; HL_CAM cameraEffect ["internal", "back"]; HL_CAM camCommit 0 }
call { HW_ON = false; HW_QUIT = false; HL_ARMED = false; HL_ARMF = 0 }
call { hlStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["HEN step %1", hlStep] }
triSimFrames 30
call { HL_REF = [5305.4, 4065.6, [5305.4, 4065.6] call hlGnd]; logInfo format ["HEN ref gate %1 heading 60.06", HL_REF] }
call { HL_FP = ([[5305.4, 4065.6], 60.06, 2, 2.5] call hlOff); fen = "Fence" createVehicle HL_FP; fen setDir 150.06; fen setPos [HL_FP select 0, HL_FP select 1, 0]; logInfo format ["HEN fence %1 asl %2 type %3", getPos fen, getPosASL fen, typeOf fen] }
call { HL_FP = kjPoint [fen, [0, 0, 0]]; logInfo format ["HEN fence origin %1 getPos %2", HL_FP, getPos fen] }
call { cup = objNull; cup = "UDCanteenCup" createVehicle HL_FP; cup setDir 30; cup setPos [HL_FP select 0, HL_FP select 1, 1.1]; logInfo format ["HEN cup placed %1 pos %2 asl %3 gnd %4 road %5 type %6", time, getPos cup, getPosASL cup, [HL_FP select 0, HL_FP select 1] call hlGnd, [HL_FP select 0, HL_FP select 1] call hlRoadZ, typeOf cup] }
call { private ["_s", "_k", "_q"]; _s = ""; _k = -1; while { _k <= 1 } do { _q = [HL_FP, 150.06, _k, 0] call hlOff; _s = _s + format ["%1:%2:%3;", _k, ([_q select 0, _q select 1] call hlRoadZ) - ([_q select 0, _q select 1] call hlGnd), [_q select 0, _q select 1] call hlRoadZ]; _k = _k + 0.25 }; logInfo format ["HEN bagtop %1", _s] }
triSimFrames 60
call { logInfo format ["HEN cup after60 %1 pos %2 asl %3", time, getPos cup, getPosASL cup] }
call { HL_V = [cup, 1.2, 240.06, 0.35, 0] call hlViewRel }
triSetView HL_V
call { hlPz = triPauseGame; hlSet = triSettleScene [120, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
triSetView HL_V
triSimFrames 4
triScreenshot "cup_on_bags"
call { HL_V = [cup, 0.5, 210.06, 0.03, 0.03] call hlViewRel }
triSetView HL_V
triSimFrames 4
triScreenshot "cup_on_bags_level"
call { private ["_c", "_e"]; _c = getPosASL cup; _e = [[_c select 0, _c select 1], 210.06, -0.55, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, (_c select 2) - ([_e select 0, _e select 1] call hlGnd) + 0.06]; HL_CAM camSetTarget [_c select 0, _c select 1, (_c select 2) - ([_c select 0, _c select 1] call hlGnd) + 0.04]; HL_CAM camSetFov 0.12; HL_CAM camCommit 0 }
triClearView
call { HW_ON = true; [cup, "cup"] exec "hen_objwatch.sqs"; [fen, "fence"] exec "hen_objwatch.sqs" }
call { [cup, [45, 93, 126, 150], 0.015, 2] exec "hen_hop.sqs" }
call { hlPz = triPauseGame; hlSet = triSettleScene [240, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; hlRec = triRecord ["cup_hop_co5.raw", 210, 0]; logInfo format ["HEN rec %1 armed %2 time %3 thud frames [45, 93, 126, 150]", hlRec, HL_ARMF, time] }
triRecordState
call { logInfo format ["HEN rec done %1 frame %2", triRecordState, triFrameCount] }
triSimFrames 10
call { HW_ON = false; logInfo format ["HEN cup final %1 pos %2 asl %3", time, getPos cup, getPosASL cup] }
triAssert [!(isNull cup)]
call { HW_QUIT = true }
call { hlStep = triSetFixedStep 0 }
call { logInfo format ["HEN END %1", time] }
triEndTest
