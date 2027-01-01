// ============================================================================
//  Hen suite in one boot: spawn, clips, feet flat and slope, bolt, API, cup hop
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
call { hen = objNull; cup = objNull; fen = objNull; HCO_DONE = false; HA_SPAWN = [] }
call { HW_ON = false; HL_ARMED = false; HCO_DONE = false; { if (!(isNull _x)) then { deleteVehicle _x } } forEach [hen, cup, fen]; hen = objNull; cup = objNull; fen = objNull; HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
triClearView
triSimFrames 10
call { setDate [1985, 6, 16, 10, 0]; logInfo format ["HEN section spawn %1 %2", time, triFrameCount] }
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
call { [hen, "spawn:idle", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body", "hen_head", "hen_beak"], 90] call hlFrames }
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
call { HA_SPAWN = [!(isNull hen), typeOf hen, alive hen, getMove hen, typeOf cup]; logInfo format ["HEN spawncheck %1", HA_SPAWN] }
call { logInfo format ["HEN section_end spawn %1 %2 hen %3 alive %4 move %5", time, triFrameCount, typeOf hen, alive hen, getMove hen] }
call { HW_ON = false; HL_ARMED = false; HCO_DONE = false; { if (!(isNull _x)) then { deleteVehicle _x } } forEach [hen, cup, fen]; hen = objNull; cup = objNull; fen = objNull; HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
triClearView
triSimFrames 10
call { setDate [1985, 6, 16, 10, 0]; logInfo format ["HEN section clips %1 %2", time, triFrameCount] }
call { HL_REF = [5157.3, 4011, [5157.3, 4011] call hlGnd]; logInfo format ["HEN ref flat %1 heading 83.7", HL_REF] }
call { private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [([[5157.3, 4011], 83.7, 0, 0] call hlOff), _g, "hen = this", 0.5, "PRIVATE"] }
call { if (!(isNull hen)) then { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen setCaptive true; hen call hlAnimLog }; logInfo format ["HEN spawn %1 type %2 alive %3 move %4 pos %5", time, typeOf hen, alive hen, getMove hen, getPosASL hen] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { hen disableAI "MOVE"; hen disableAI "ANIM"; hen stop true }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenIdle"; logInfo format ["HEN force HenIdle %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenIdle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenIdle"
call { [hen, "clips:c_HenIdle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenWalk"; logInfo format ["HEN force HenWalk %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenWalk", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenWalk"
call { [hen, "clips:c_HenWalk", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenRun"; logInfo format ["HEN force HenRun %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenRun", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenRun"
call { [hen, "clips:c_HenRun", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenTurnL"; logInfo format ["HEN force HenTurnL %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenTurnL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenTurnL"
call { [hen, "clips:c_HenTurnL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenTurnR"; logInfo format ["HEN force HenTurnR %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenTurnR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 20] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenTurnR"
call { [hen, "clips:c_HenTurnR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r"], 100] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenStop"; logInfo format ["HEN force HenStop %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenStop"
call { [hen, "clips:c_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "clips:i_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenStop"; logInfo format ["HEN play HenStop %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:p_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "clips:p_HenStop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenLookL"; logInfo format ["HEN force HenLookL %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenLookL"
call { [hen, "clips:c_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "clips:i_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenLookL"; logInfo format ["HEN play HenLookL %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:p_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "clips:p_HenLookL", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenLookR"; logInfo format ["HEN force HenLookR %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenLookR"
call { [hen, "clips:c_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "clips:i_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenLookR"; logInfo format ["HEN play HenLookR %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:p_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "clips:p_HenLookR", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenPeck"; logInfo format ["HEN force HenPeck %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenPeck"
call { [hen, "clips:c_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "clips:i_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenPeck"; logInfo format ["HEN play HenPeck %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:p_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "clips:p_HenPeck", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenPeck2"; logInfo format ["HEN force HenPeck2 %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenPeck2"
call { [hen, "clips:c_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "clips:i_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenPeck2"; logInfo format ["HEN play HenPeck2 %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:p_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "clips:p_HenPeck2", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenStartle"; logInfo format ["HEN force HenStartle %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenStartle"
call { [hen, "clips:c_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "clips:i_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenStartle"; logInfo format ["HEN play HenStartle %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:p_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "clips:p_HenStartle", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "HenFlapHop"; logInfo format ["HEN force HenFlapHop %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 12] call hlFrames }
call { HL_V = [hen, 1.4, 143.7, 0.3, 0.2] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenFlapHop"
call { [hen, "clips:c_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { [hen, "clips:i_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 15] call hlFrames }
call { hen enableAI "ANIM"; hen playMove "HenFlapHop"; logInfo format ["HEN play HenFlapHop %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:p_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "clips:p_HenFlapHop", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { hen disableAI "ANIM" }
call { hen setPos ([[5157.3, 4011], 83.7, 0, 0] call hlOff); hen setDir 83.7; hen enableAI "ANIM"; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1 }
call { hen setDammage 1; logInfo format ["HEN kill %1 %2 move %3", time, triFrameCount, getMove hen] }
call { [hen, "clips:c_HenDying", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 30] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.15] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenDying"
call { [hen, "clips:c_HenDying", ["hen_head", "hen_beak", "hen_body", "hen_tail", "hen_foot_l", "hen_foot_r"], 90] call hlFrames }
call { HL_V = [hen, 1.6, 173.7, 0.3, 0.1] call hlViewOn }
triSetView HL_V
triSimFrames 4
triScreenshot "clip_HenDead"
call { logInfo format ["HEN dead %1 move %2 alive %3", time, getMove hen, alive hen] }
call { logInfo format ["HEN section_end clips %1 %2 hen %3 alive %4 move %5", time, triFrameCount, typeOf hen, alive hen, getMove hen] }
call { HW_ON = false; HL_ARMED = false; HCO_DONE = false; { if (!(isNull _x)) then { deleteVehicle _x } } forEach [hen, cup, fen]; hen = objNull; cup = objNull; fen = objNull; HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
triClearView
triSimFrames 10
call { setDate [1985, 6, 16, 10, 0]; logInfo format ["HEN section flat %1 %2", time, triFrameCount] }
call { HL_REF = [5157.3, 4011, [5157.3, 4011] call hlGnd]; logInfo format ["HEN ref flat %1 heading 83.7", HL_REF] }
call { private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [([[5157.3, 4011], 83.7, -5, 0] call hlOff), _g, "hen = this", 0.5, "PRIVATE"] }
call { if (!(isNull hen)) then { hen setPos ([[5157.3, 4011], 83.7, -5, 0] call hlOff); hen setDir 83.7; hen setCaptive true; hen call hlAnimLog }; logInfo format ["HEN spawn %1 type %2 alive %3 move %4 pos %5", time, typeOf hen, alive hen, getMove hen, getPosASL hen] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 2 }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5157.3, 4011], 83.7, -4, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "flat:idle_walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5157.3, 4011], 83.7, 4, 0] call hlOff), "walk", 1, 1]; logInfo format ["HEN order walk_up %1 %2 gait walk ok %3 to %4", time, triFrameCount, hlOk, ([[5157.3, 4011], 83.7, 4, 0] call hlOff)] }
call { [hen, "flat:walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "flat:walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { HL_V = [hen, 1.8, 173.7, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_walk_up_side"
call { [hen, "flat:walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "flat:walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop walk_up %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "flat:stop_walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5157.3, 4011], 83.7, -12, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "flat:idle_run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5157.3, 4011], 83.7, 12, 0] call hlOff), "fast", 1, 1]; logInfo format ["HEN order run_up %1 %2 gait fast ok %3 to %4", time, triFrameCount, hlOk, ([[5157.3, 4011], 83.7, 12, 0] call hlOff)] }
call { [hen, "flat:run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { HL_V = [hen, 1.8, 173.7, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_run_up_side"
call { [hen, "flat:run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop run_up %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "flat:stop_run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { logInfo format ["HEN section_end flat %1 %2 hen %3 alive %4 move %5", time, triFrameCount, typeOf hen, alive hen, getMove hen] }
call { HW_ON = false; HL_ARMED = false; HCO_DONE = false; { if (!(isNull _x)) then { deleteVehicle _x } } forEach [hen, cup, fen]; hen = objNull; cup = objNull; fen = objNull; HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
triClearView
triSimFrames 10
call { setDate [1985, 6, 16, 10, 0]; logInfo format ["HEN section slope %1 %2", time, triFrameCount] }
call { HL_REF = [5213.6, 4022.8, [5213.6, 4022.8] call hlGnd]; logInfo format ["HEN ref slope %1 heading 69.4", HL_REF] }
call { private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [([[5213.6, 4022.8], 69.4, -5, 0] call hlOff), _g, "hen = this", 0.5, "PRIVATE"] }
call { if (!(isNull hen)) then { hen setPos ([[5213.6, 4022.8], 69.4, -5, 0] call hlOff); hen setDir 69.4; hen setCaptive true; hen call hlAnimLog }; logInfo format ["HEN spawn %1 type %2 alive %3 move %4 pos %5", time, typeOf hen, alive hen, getMove hen, getPosASL hen] }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 2 }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5213.6, 4022.8], 69.4, -4, 0] call hlOff); hen setDir 69.4; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "slope:idle_walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5213.6, 4022.8], 69.4, 4, 0] call hlOff), "walk", 1, 1]; logInfo format ["HEN order walk_up %1 %2 gait walk ok %3 to %4", time, triFrameCount, hlOk, ([[5213.6, 4022.8], 69.4, 4, 0] call hlOff)] }
call { [hen, "slope:walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "slope:walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { HL_V = [hen, 1.8, 159.4, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_walk_up_side"
call { [hen, "slope:walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "slope:walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop walk_up %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "slope:stop_walk_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5213.6, 4022.8], 69.4, -12, 0] call hlOff); hen setDir 69.4; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "slope:idle_run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5213.6, 4022.8], 69.4, 12, 0] call hlOff), "fast", 1, 1]; logInfo format ["HEN order run_up %1 %2 gait fast ok %3 to %4", time, triFrameCount, hlOk, ([[5213.6, 4022.8], 69.4, 12, 0] call hlOff)] }
call { [hen, "slope:run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { HL_V = [hen, 1.8, 159.4, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_run_up_side"
call { [hen, "slope:run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop run_up %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "slope:stop_run_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5213.6, 4022.8], 69.4, 4, 0] call hlOff); hen setDir 249.4; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "slope:idle_walk_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5213.6, 4022.8], 69.4, -4, 0] call hlOff), "walk", 1, 1]; logInfo format ["HEN order walk_down %1 %2 gait walk ok %3 to %4", time, triFrameCount, hlOk, ([[5213.6, 4022.8], 69.4, -4, 0] call hlOff)] }
call { [hen, "slope:walk_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "slope:walk_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { HL_V = [hen, 1.8, 339.4, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_walk_down_side"
call { [hen, "slope:walk_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "slope:walk_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop walk_down %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "slope:stop_walk_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5213.6, 4022.8], 69.4, 12, 0] call hlOff); hen setDir 249.4; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "slope:idle_run_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5213.6, 4022.8], 69.4, -12, 0] call hlOff), "fast", 1, 1]; logInfo format ["HEN order run_down %1 %2 gait fast ok %3 to %4", time, triFrameCount, hlOk, ([[5213.6, 4022.8], 69.4, -12, 0] call hlOff)] }
call { [hen, "slope:run_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { HL_V = [hen, 1.8, 339.4, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_run_down_side"
call { [hen, "slope:run_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop run_down %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "slope:stop_run_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { HL_REF = [5305.4, 4065.6, [5305.4, 4065.6] call hlGnd]; logInfo format ["HEN ref gate %1 heading 60.06", HL_REF] }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5305.4, 4065.6], 60.06, 4, 0] call hlOff); hen setDir 240.06; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "slope:idle_walk_gate_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5305.4, 4065.6], 60.06, -4, 0] call hlOff), "walk", 1, 1]; logInfo format ["HEN order walk_gate_down %1 %2 gait walk ok %3 to %4", time, triFrameCount, hlOk, ([[5305.4, 4065.6], 60.06, -4, 0] call hlOff)] }
call { [hen, "slope:walk_gate_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "slope:walk_gate_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 75] call hlFrames }
call { HL_V = [hen, 1.8, 330.06, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_walk_gate_down_side"
call { [hen, "slope:walk_gate_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "slope:walk_gate_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 75] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop walk_gate_down %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "slope:stop_walk_gate_down", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5305.4, 4065.6], 60.06, -4, 0] call hlOff); hen setDir 60.06; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "slope:idle_walk_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5305.4, 4065.6], 60.06, 4, 0] call hlOff), "walk", 1, 1]; logInfo format ["HEN order walk_gate_up %1 %2 gait walk ok %3 to %4", time, triFrameCount, hlOk, ([[5305.4, 4065.6], 60.06, 4, 0] call hlOff)] }
call { [hen, "slope:walk_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "slope:walk_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 75] call hlFrames }
call { HL_V = [hen, 1.8, 150.06, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_walk_gate_up_side"
call { [hen, "slope:walk_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 150] call hlFrames }
call { [hen, "slope:walk_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 75] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop walk_gate_up %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "slope:stop_walk_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { hen enableAI "MOVE"; hen stop false; hen setPos ([[5305.4, 4065.6], 60.06, -12, 0] call hlOff); hen setDir 60.06; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 1.5 }
call { [hen, "slope:idle_run_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 30] call hlFrames }
call { hlOk = kjSteer [hen, ([[5305.4, 4065.6], 60.06, 12, 0] call hlOff), "fast", 1, 1]; logInfo format ["HEN order run_gate_up %1 %2 gait fast ok %3 to %4", time, triFrameCount, hlOk, ([[5305.4, 4065.6], 60.06, 12, 0] call hlOff)] }
call { [hen, "slope:run_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { HL_V = [hen, 1.8, 150.06, 0.12, 0.08] call hlViewOn }
triSetView HL_V
triSimFrames 2
triScreenshot "feet_run_gate_up_side"
call { [hen, "slope:run_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 90] call hlFrames }
call { kjSteerStop hen; logInfo format ["HEN steerstop run_gate_up %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { [hen, "slope:stop_run_gate_up", ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r", "hen_body"], 45] call hlFrames }
call { logInfo format ["HEN section_end slope %1 %2 hen %3 alive %4 move %5", time, triFrameCount, typeOf hen, alive hen, getMove hen] }
call { HW_ON = false; HL_ARMED = false; HCO_DONE = false; { if (!(isNull _x)) then { deleteVehicle _x } } forEach [hen, cup, fen]; hen = objNull; cup = objNull; fen = objNull; HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
triClearView
triSimFrames 10
call { setDate [1985, 6, 16, 10, 0]; logInfo format ["HEN section bolt %1 %2", time, triFrameCount] }
call { HL_REF = [5157.3, 4011, [5157.3, 4011] call hlGnd]; logInfo format ["HEN ref flat %1 heading 83.7", HL_REF] }
call { UDH_READY = false; [] exec "\udhen\init.sqs"; HL_T0 = time }
triSimUntil { UDH_READY || (time > HL_T0 + 10) }
call { logInfo format ["HEN api ready %1 at %2", UDH_READY, time] }
call { logInfo format ["HEN api defined bolt %1 place %2", !(isNil "udHenBolt"), !(isNil "udHenPlace")] }
call { private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [([[5157.3, 4011], 83.7, -14, 0] call hlOff), _g, "hen = this", 0.5, "PRIVATE"] }
call { if (!(isNull hen)) then { hen setPos ([[5157.3, 4011], 83.7, -14, 0] call hlOff); hen setDir 83.7; hen setCaptive true; hen call hlAnimLog }; logInfo format ["HEN spawn %1 type %2 alive %3 move %4 pos %5", time, typeOf hen, alive hen, getMove hen, getPosASL hen] }
call { kjSteerStop hen; hen setPos ([[5157.3, 4011], 83.7, -14, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 2 }
call { [hen, "bolt:pre_steer_fast", ["hen_body"], 10] call hlFrames }
call { hlR = kjSteer [hen, 83.7, "fast", 1, 1]; logInfo format ["HEN bolt_order steer_fast %1 %2 ret %3 move %4", time, triFrameCount, hlR, getMove hen] }
call { [hen, "bolt:steer_fast", ["hen_body", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "bolt:steer_fast", ["hen_body", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { logInfo format ["HEN bolt_end steer_fast %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { kjSteerStop hen; hen setPos ([[5157.3, 4011], 83.7, -14, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 2 }
call { [hen, "bolt:pre_api_bolt", ["hen_body"], 10] call hlFrames }
call { hlR = [hen, 83.7] call udHenBolt; logInfo format ["HEN bolt_order api_bolt %1 %2 ret %3 move %4", time, triFrameCount, hlR, getMove hen] }
call { [hen, "bolt:api_bolt", ["hen_body", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "bolt:api_bolt", ["hen_body", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { logInfo format ["HEN bolt_end api_bolt %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { kjSteerStop hen; hen setPos ([[5157.3, 4011], 83.7, -14, 0] call hlOff); hen setDir 83.7; hen switchMove "" }
call { HL_T0 = time }
triSimUntil { time > HL_T0 + 2 }
call { [hen, "bolt:pre_api_bolt_hop", ["hen_body"], 10] call hlFrames }
call { hlR = [hen, 83.7, true] call udHenBolt; logInfo format ["HEN bolt_order api_bolt_hop %1 %2 ret %3 move %4", time, triFrameCount, hlR, getMove hen] }
call { [hen, "bolt:api_bolt_hop", ["hen_body", "hen_foot_l", "hen_foot_r"], 150] call hlFrames }
call { [hen, "bolt:api_bolt_hop", ["hen_body", "hen_foot_l", "hen_foot_r"], 60] call hlFrames }
call { logInfo format ["HEN bolt_end api_bolt_hop %1 %2 move %3 pos %4", time, triFrameCount, getMove hen, getPosASL hen] }
call { kjSteerStop hen }
call { logInfo format ["HEN section_end bolt %1 %2 hen %3 alive %4 move %5", time, triFrameCount, typeOf hen, alive hen, getMove hen] }
call { HW_ON = false; HL_ARMED = false; HCO_DONE = false; { if (!(isNull _x)) then { deleteVehicle _x } } forEach [hen, cup, fen]; hen = objNull; cup = objNull; fen = objNull; HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
triClearView
triSimFrames 10
call { setDate [1985, 6, 16, 19, 40]; logInfo format ["HEN section api %1 %2", time, triFrameCount] }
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
call { HW_ON = true; [hen, "api:api", ["hen_body", "hen_head", "hen_foot_l", "hen_foot_r"]] exec "hen_watch.sqs" }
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
call { logInfo format ["HEN section_end api %1 %2 hen %3 alive %4 move %5", time, triFrameCount, typeOf hen, alive hen, getMove hen] }
call { HW_ON = false; HL_ARMED = false; HCO_DONE = false; { if (!(isNull _x)) then { deleteVehicle _x } } forEach [hen, cup, fen]; hen = objNull; cup = objNull; fen = objNull; HL_CAM camSetFov 0.7; HL_CAM camCommit 0 }
triClearView
triSimFrames 10
call { setDate [1985, 6, 16, 19, 40]; logInfo format ["HEN section cup %1 %2", time, triFrameCount] }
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
call { logInfo format ["HEN section_end cup %1 %2 hen %3 alive %4 move %5", time, triFrameCount, typeOf hen, alive hen, getMove hen] }
call { HW_QUIT = true }
call { hlStep = triSetFixedStep 0 }
call { logInfo format ["HEN END %1", time] }
triAssert [HA_SPAWN select 0]
triAssertEq [HA_SPAWN select 1, "UDHen"]
triAssert [HA_SPAWN select 2]
triAssertEq [HA_SPAWN select 4, "UDCanteenCup"]
triEndTest
