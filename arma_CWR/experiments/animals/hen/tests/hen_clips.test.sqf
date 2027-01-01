// ============================================================================
//  Hen clips: every CfgMovesHen state forced and played; loop wraps; stills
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
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { hen disableAI "MOVE"; hen disableAI "ANIM"; hen stop true }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenIdle"; logInfo format ["HEN force HenIdle %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenIdle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenIdle"
call { [hen, "c_HenIdle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenWalk"; logInfo format ["HEN force HenWalk %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenWalk", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenWalk"
call { [hen, "c_HenWalk", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenRun"; logInfo format ["HEN force HenRun %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenRun", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenRun"
call { [hen, "c_HenRun", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenTurnL"; logInfo format ["HEN force HenTurnL %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenTurnL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenTurnL"
call { [hen, "c_HenTurnL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenTurnR"; logInfo format ["HEN force HenTurnR %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenTurnR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenTurnR"
call { [hen, "c_HenTurnR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenStop"; logInfo format ["HEN force HenStop %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenStop"
call { [hen, "c_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "i_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenStop"; logInfo format ["HEN play HenStop %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "p_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "p_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenLookL"; logInfo format ["HEN force HenLookL %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenLookL"
call { [hen, "c_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "i_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenLookL"; logInfo format ["HEN play HenLookL %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "p_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "p_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenLookR"; logInfo format ["HEN force HenLookR %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenLookR"
call { [hen, "c_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "i_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenLookR"; logInfo format ["HEN play HenLookR %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "p_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "p_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenPeck"; logInfo format ["HEN force HenPeck %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenPeck"
call { [hen, "c_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "i_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenPeck"; logInfo format ["HEN play HenPeck %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "p_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "p_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenPeck2"; logInfo format ["HEN force HenPeck2 %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenPeck2"
call { [hen, "c_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "i_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenPeck2"; logInfo format ["HEN play HenPeck2 %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "p_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "p_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenStartle"; logInfo format ["HEN force HenStartle %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenStartle"
call { [hen, "c_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "i_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenStartle"; logInfo format ["HEN play HenStartle %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "p_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "p_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenFlapHop"; logInfo format ["HEN force HenFlapHop %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenFlapHop"
call { [hen, "c_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "i_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenFlapHop"; logInfo format ["HEN play HenFlapHop %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "p_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "p_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen enableAI "ANIM"; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1 }
call { hen setDammage 1; logInfo format ["HEN kill %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "c_HenDying", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 30] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.15] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenDying"
call { [hen, "c_HenDying", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.1] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenDead"
call { logInfo format ["HEN dead %1 move %2 alive %3", time, getMove hen, alive hen] }
triAssert [!(alive hen)]
call { HW_QUIT = true }
call { hlStep = triSetFixedStep 0 }
call { logInfo format ["HEN END %1", time] }
triEndTest
