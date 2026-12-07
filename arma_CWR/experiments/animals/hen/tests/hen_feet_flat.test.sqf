// ============================================================================
//  Hen feet on the flat road: walk and run, every frame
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
call { private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [([[5157.3, 4011], 83.7, -5, 0] call hlOff), _g, "hen = this", 0.5, "PRIVATE"] }
call { if (!(isNull hen)) then { hen setPos ([[5157.3, 4011], 83.7, -5, 0] call hlOff); hen setDir 83.7; hen setCaptive true; hen call hlAnimLog }; logInfo format ["HEN spawn %1 type %2 alive %3 move %4 pos %5", time, typeOf hen, alive hen, getMove hen, getPosASL hen] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 2 }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5157.3, 4011], 83.7, -4, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "idle_walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5157.3, 4011], 83.7, 4, 0] call hlOff), "walk", 1, 1]; logInfo format ["HEN order walk_up %1 %2 gait walk ok %3 to %4", time, triFrameCount, hlOk, ([[5157.3, 4011], 83.7, 4, 0] call hlOff)] }
call { [hen, "walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { HL_V = [hen, 1.8, 173.7, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_walk_up_side"
call { [hen, "walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop walk_up %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "stop_walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5157.3, 4011], 83.7, -12, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "idle_run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5157.3, 4011], 83.7, 12, 0] call hlOff), "fast", 1, 1]; logInfo format ["HEN order run_up %1 %2 gait fast ok %3 to %4", time, triFrameCount, hlOk, ([[5157.3, 4011], 83.7, 12, 0] call hlOff)] }
call { [hen, "run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { HL_V = [hen, 1.8, 173.7, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_run_up_side"
call { [hen, "run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop run_up %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "stop_run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
triAssert [alive hen]
call { HW_QUIT = true }
call { hlStep = triSetFixedStep 0 }
call { logInfo format ["HEN END %1", time] }
triEndTest
