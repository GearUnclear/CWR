// ============================================================================
//  Hen spawn: UDHen and UDCanteenCup create, alive, settle in HenIdle; stills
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
call { setDate [1985, 6, 16, 10, 0] }
call { 0 setOvercast 0.2; 0 setFog 0; 0 setRain 0 }
call { setViewDistance 1500 }
call { createCenter civilian; createCenter west; createCenter east; hlGC = createGroup civilian }
call { HL_CAM = "camera" camCreate [4900, 3960, 30]; HL_CAM cameraEffect ["internal", "back"]; HL_CAM camCommit 0 }
call { HW_ON = false; HW_QUIT = false; HL_ARMED = false; HL_ARMF = 0 }
call { hlStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["HEN step %1", hlStep] }
triSimFrames 30
call { HL_REF = [5157.3, 4011, [5157.3, 4011] call hlGnd]; logInfo format ["HEN ref flat %1 heading 83.7", HL_REF] }
call { private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [([[5157.3, 4011], 83.7, 0, 0] call hlOff), _g, "hen = this", 0.5, "PRIVATE"] }
call { if (!(isNull hen)) then { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen setCaptive true; hen call hlAnimLog }; logInfo format ["HEN spawn %1 type %2 alive %3 move %4 pos %5", time, typeOf hen, alive hen, getMove hen, getPosASL hen] }
call { cup = objNull; cup = "UDCanteenCup" createVehicle ([[5157.3, 4011], 83.7, 0.6, 0.8] call hlOff); cup setPos [(([[5157.3, 4011], 83.7, 0.6, 0.8] call hlOff) select 0), (([[5157.3, 4011], 83.7, 0.6, 0.8] call hlOff) select 1), 0]; logInfo format ["HEN cup %1 type %2 pos %3 asl %4", time, typeOf cup, getPos cup, getPosASL cup] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1 }
call { logInfo format ["HEN settle1 %1 move %2 alive %3 pos %4", time, getMove hen, alive hen, getPosASL hen] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1 }
call { logInfo format ["HEN settle2 %1 move %2 alive %3 pos %4", time, getMove hen, alive hen, getPosASL hen] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1 }
call { logInfo format ["HEN settle3 %1 move %2 alive %3 pos %4", time, getMove hen, alive hen, getPosASL hen] }
call { [hen, "idle", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body", "hen_head", "hen_beak"], 90] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
call { hlPz = triPauseGame; hlSet = triSettleScene [120, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
triSetView HL_V
triSimFrames 4
triScreenshot "spawn_near_side"
call { HL_V = [hen, 1.4, 123.7, 0.35, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "spawn_near_34front"
call { HL_V = [hen, 1.2, 83.7, 0.15, 0.18] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "spawn_near_front_low"
call { HL_V = [hen, 12, 183.7, 1.6, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "spawn_far"
call { HL_V = [cup, 0.45, 153.7, 0.2, 0.04] call hlViewRel }
triSetView HL_V
triSimFrames 4
triScreenshot "spawn_cup_close"
call { HL_V = [hen, "hen_head", 0.35, 143.7, 0.02] call hlViewPt }
triSetView HL_V
call { hlPz = triPauseGame; hlSet = triSettleScene [120, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
triSetView HL_V
triSimFrames 4
triScreenshot "look_head_035_day"
call { HL_V = [hen, "hen_body", 1, 123.7, 0.12] call hlViewPt }
triSetView HL_V
triSimFrames 4
triScreenshot "look_34front_1m_day"
call { private ["_p", "_e"]; _p = getPos hen; _e = [_p, 83.7, 2.5, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.25]; HL_CAM camSetTarget [_p select 0, _p select 1, 0.3]; HL_CAM camSetFov 0.27; HL_CAM camCommit 0 }
triClearView
triSimFrames 4
call { logInfo format ["HEN still look_co2b_low_day fov %1 cam %2", triCamFov, getPos HL_CAM] }
triScreenshot "look_co2b_low_day"
call { HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
call { setDate [1985, 6, 16, 19, 40] }
call { HL_V = [hen, 2.5, 243.7, 0.25, 0.2] call hlViewOn }
triSetView HL_V
call { hlPz = triPauseGame; hlSet = triSettleScene [120, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
triSetView HL_V
triSimFrames 4
triScreenshot "spawn_dusk_near"
call { HL_V = [hen, "hen_head", 0.35, 143.7, 0.02] call hlViewPt }
triSetView HL_V
call { hlPz = triPauseGame; hlSet = triSettleScene [120, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %1 %2", hlSet, hlSS] }
triSetView HL_V
triSimFrames 4
triScreenshot "look_head_035_dusk"
call { HL_V = [hen, "hen_body", 1, 123.7, 0.12] call hlViewPt }
triSetView HL_V
triSimFrames 4
triScreenshot "look_34front_1m_dusk"
call { private ["_p", "_e"]; _p = getPos hen; _e = [_p, 83.7, 2.5, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.25]; HL_CAM camSetTarget [_p select 0, _p select 1, 0.3]; HL_CAM camSetFov 0.27; HL_CAM camCommit 0 }
triClearView
triSimFrames 4
call { logInfo format ["HEN still look_co2b_low_dusk fov %1 cam %2", triCamFov, getPos HL_CAM] }
triScreenshot "look_co2b_low_dusk"
call { HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
call { logInfo format ["HEN final %1 move %2 alive %3 type %4 cup %5", time, getMove hen, alive hen, typeOf hen, typeOf cup] }
triAssert [!(isNull hen)]
triAssertEq [typeOf hen, "UDHen"]
triAssert [alive hen]
triAssert [(getMove hen) == "HenIdle"]
triAssert [!(isNull cup)]
triAssertEq [typeOf cup, "UDCanteenCup"]
call { HW_QUIT = true }
call { hlStep = triSetFixedStep 0 }
call { logInfo format ["HEN END %1", time] }
triEndTest
