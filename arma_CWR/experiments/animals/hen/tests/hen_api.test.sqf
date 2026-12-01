// ============================================================================
//  Hen API: the cold-open order (place, walk to the mark, stop, look, peck twice, bolt with hop), recorded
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
call { UDH_READY = false; [] exec "\udhen\init.sqs"; HL_T0 = time }
triSimUntil { UDH_READY || (time > HL_T0 + 10) }
call { logInfo format ["HEN api ready %1 at %2", UDH_READY, time] }
call { logInfo format ["HEN api defined place %1 walkto %2 arrived %3 stop %4 peck %5 look %6 bolt %7 hop %8", !(isNil "udHenPlace"), !(isNil "udHenWalkTo"), !(isNil "udHenArrived"), !(isNil "udHenStop"), !(isNil "udHenPeck"), !(isNil "udHenLook"), !(isNil "udHenBolt"), !(isNil "udHenHop")] }
call { HL_START = ([[5305.4, 4065.6], 60.06, 3, -2] call hlOff); HL_MARK = ([[5305.4, 4065.6], 60.06, 0, 0] call hlOff) }
call { private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [HL_START, _g, "hen = this", 0.5, "PRIVATE"] }
call { if (!(isNull hen)) then { hen setPos HL_START; hen setDir 240.06; hen setCaptive true; hen call hlAnimLog }; logInfo format ["HEN spawn %1 type %2 alive %3 move %4 pos %5", time, typeOf hen, alive hen, getMove hen, getPosASL hen] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1 }
call { private ["_e"]; _e = [[5305.4, 4065.6], 60.06, -7, 7] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 1.2]; HL_CAM camSetTarget [HL_MARK select 0, HL_MARK select 1, 0.3]; HL_CAM camSetFov 0.39; HL_CAM camCommit 0 }
call { HW_ON = true; [hen, "api", ["hen_body", "hen_head", "hen_foot_l", "hen_foot_r"]] exec "hen_watch.sqs" }
call { hlPz = triPauseGame; hlSet = triSettleScene [240, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
call { HL_ARMF = triFrameCount; HL_ARMED = true; [hen, HL_START, HL_MARK, 60.06, "L"] exec "hen_coldopen.sqs"; hlRec = triRecord ["hen_api_coldopen.raw", 555, 0]; logInfo format ["HEN rec %1 armed %2 time %3", hlRec, HL_ARMF, time] }
triRecordState
call { logInfo format ["HEN rec done %1 frame %2", triRecordState, triFrameCount] }
call { HL_T0 = time }
triSimUntil { HCO_DONE || (time > HL_T0 + 40) }
call { HW_ON = false }
call { [hen, HL_START, ((HL_MARK select 0) - (HL_START select 0)) atan2 ((HL_MARK select 1) - (HL_START select 1))] call udHenPlace; [hen, HL_MARK] call udHenWalkTo; HL_T0 = time }
triSimUntil { (hen call udHenArrived) || (time > HL_T0 + 30) }
call { logInfo format ["HEN api2 arrived %1 ok %2 miss %3", time, hen call udHenArrived, [(getPos hen) select 0, (getPos hen) select 1, 0] distance [HL_MARK select 0, HL_MARK select 1, 0]] }
call { HL_V = [hen, 2.5, 240.06, 0.25, 0.2] call hlViewOn }
triSetView HL_V
call { hlPz = triPauseGame; hlSet = triSettleScene [120, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
triSetView HL_V
triSimFrames 4
triScreenshot "api_arrived_co2b"
call { [hen, "L"] call udHenLook }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 0.6 }
call { HL_V = [hen, 1.2, 180.06, 0.25, 0.25] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "api_look"
call { [hen, 2] call udHenPeck }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 0.5 }
call { HL_V = [hen, 1.4, 150.06, 0.3, 0.15] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "api_peck"
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 2.5 }
call { [hen, 60.06, true] call udHenBolt; HL_T0 = time }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 0.35 }
call { HL_V = [hen, 4, 150.06, 0.6, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "api_bolt"
call { hen call udHenStop }
triAssert [alive hen]
call { HW_QUIT = true }
call { hlStep = triSetFixedStep 0 }
call { logInfo format ["HEN END %1", time] }
triEndTest
