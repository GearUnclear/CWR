// ============================================================================
//  Priest probe (stock): the mark and flat spot measured, the blue-hour sweep, stock FXangel, a short recording
//  Written by gen_priest_tests.py / priestlib.py (edit those, not this file). PriestProbe.Eden.
// ============================================================================
triSimUntil { alive player }
triCaptureAtPresent true
call compile preprocessFile "priest_lib.sqf"
call { logInfo format ["PRIEST lib %1", PL_VERSION] }
call { plLit = triSetLighting "remastered"; plPin = triPinObjectDetail 1; logInfo format ["PRIEST look %1 %2 window %3", plLit, plPin, triGetWindowSize] }
player allowDammage false
player setCaptive true
removeAllWeapons player
call { player setPos [4600, 7350, 0] }
enableRadio false
showCinemaBorder false
call { setDate [1985, 6, 16, 17, 30] }
call { 0 setOvercast 0.2; 0 setFog 0; 0 setRain 0; PL_OC = 0.2 }
call { setViewDistance 3500; PL_VD = 3500 }
call { createCenter civilian; createCenter west; createCenter east }
call { PL_CAM = "camera" camCreate [4600, 7350, 30]; PL_CAM cameraEffect ["internal", "back"]; PL_CAM camCommit 0 }
call { PW_ON = false; PW_QUIT = false; PL_ARMED = false; PL_ARMF = 0 }
call { plStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["PRIEST step %1", plStep] }
triSimFrames 30
call { PL_REF = [4900, 6849.5, [4900, 6849.5] call plGnd]; logInfo format ["PRIEST ref mark %1 heading 165", PL_REF] }
call { ["mark", 4850, 6804.5, 2.5, 41, 37] call plGrid }
call { ["flat", 4780, 7048, 1, 21, 21] call plGrid }
call { ["tower", 4920, 7079, 5, 9, 9] call plGrid }
call { ["mark", [4900, 6849.5], 60] call plNear }
call { ["front", ([[4900, 6849.5], 165, 90, 0] call plOff), 70] call plNear }
call { ["flat", [4790, 7058], 30] call plNear }
call { ["tower", [4940, 7099], 8] call plNear }
call { private ["_g"]; _g = createGroup civilian; man = objNull; "Civilian2" createUnit [([[4900, 6849.5], 165, 0, 0] call plOff), _g, "man = this", 0.5, "PRIVATE"] }
call { if (!(isNull man)) then { man setPos ([[4900, 6849.5], 165, 0, 0] call plOff); man setDir 165; man setCaptive true; man allowDammage false; man disableAI "MOVE"; man disableAI "ANIM"; man call plAnimLog }; logInfo format ["PRIEST spawn man %1 type %2 alive %3 move %4 pos %5 dir %6", time, typeOf man, alive man, getMove man, getPosASL man, getDir man] }
call { logInfo format ["PRIEST have man %1", [man, ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"]] call plHave] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2 }
call { logInfo format ["PRIEST man_on_mark %1 pos %2 gnd %3 dir %4 move %5", time, getPosASL man, [(getPosASL man) select 0, (getPosASL man) select 1] call plGnd, getDir man, getMove man] }
call { [man, "probe_mark_civil", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 15] call plFrames }
call { man switchMove "FXangel"; logInfo format ["PRIEST switchMove FXangel %1 %2 move %3 probe", time, triFrameCount, getMove man] }
call { [man, "probe_mark_FXangel", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 30] call plFrames }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|mark_day_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "mark_day_back"
call { PL_EYE = [man, 5, 385, 1.35, -2, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|mark_day_34|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "mark_day_34"
call { PL_EYE = [man, 12, 165, 1.6, 1, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|mark_day_front|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "mark_day_front"
call { PL_EYE = [man, 12, 255, 1.6, -2, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|mark_day_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "mark_day_side"
call { [man, 0.3, 345, 1.7, -4, 0.75] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|mark_day_his_view|%1|%2|%3|from his eye looking out, wide", time, daytime, PL_OC] }
triScreenshot "mark_day_his_view"
call { [man, 2, 345, 40, -80, 0.75] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|mark_day_overhead|%1|%2|%3|about 40 m over him, north up roughly", time, daytime, PL_OC] }
triScreenshot "mark_day_overhead"
call { [man, 60, 345, 25, -12, 0.5] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|mark_day_high_back|%1|%2|%3|crane end-ish, 60 m back 25 m up", time, daytime, PL_OC] }
triScreenshot "mark_day_high_back"
call { setDate [1985, 6, 16, 19, 0] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1900_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1900_back"
call { setDate [1985, 6, 16, 19, 10] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1910_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1910_back"
call { setDate [1985, 6, 16, 19, 15] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1915_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1915_back"
call { setDate [1985, 6, 16, 19, 20] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1920_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1920_back"
call { PL_EYE = [man, 5, 385, 1.35, -2, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|blue_1920_34|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1920_34"
call { setDate [1985, 6, 16, 19, 25] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1925_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1925_back"
call { setDate [1985, 6, 16, 19, 30] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1930_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1930_back"
call { PL_EYE = [man, 5, 385, 1.35, -2, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|blue_1930_34|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1930_34"
call { setDate [1985, 6, 16, 19, 35] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1935_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1935_back"
call { setDate [1985, 6, 16, 19, 40] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1940_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1940_back"
call { PL_EYE = [man, 5, 385, 1.35, -2, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|blue_1940_34|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1940_34"
call { setDate [1985, 6, 16, 19, 45] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1945_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1945_back"
call { setDate [1985, 6, 16, 19, 50] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1950_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1950_back"
call { setDate [1985, 6, 16, 19, 55] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1955_back|%1|%2|%3|overcast 0.2", time, daytime, PL_OC] }
triScreenshot "blue_1955_back"
call { setDate [1985, 6, 16, 19, 30]; 0 setOvercast 0; PL_OC = 0 }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1930_back_oc00|%1|%2|%3|overcast 0", time, daytime, PL_OC] }
triScreenshot "blue_1930_back_oc00"
call { setDate [1985, 6, 16, 19, 30]; 0 setOvercast 0.4; PL_OC = 0.4 }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|blue_1930_back_oc04|%1|%2|%3|overcast 0.4", time, daytime, PL_OC] }
triScreenshot "blue_1930_back_oc04"
call { 0 setOvercast 0.2; PL_OC = 0.2 }
call { setDate [1985, 6, 16, 19, 30] }
call { PL_EYE = [man, 7, 357, 1.35, -3, 0.273] call plCamOn }
triClearView
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
call { PL_ARMF = triFrameCount; plRec = triRecord ["zz_probe_rec.raw", 60, 0]; logInfo format ["PRIEST rec zz_probe_rec %1 armed %2", plRec, PL_ARMF] }
triRecordState
call { logInfo format ["PRIEST rec done zz_probe_rec %1", triRecordState] }
call { deleteVehicle man }
call { setDate [1985, 6, 16, 17, 30] }
call { PL_REF = [4790, 7058, [4790, 7058] call plGnd]; logInfo format ["PRIEST ref flat %1 heading 165", PL_REF] }
call { private ["_g"]; _g = createGroup civilian; civ = objNull; "Civilian2" createUnit [([[4790, 7058], 165, 0, 0] call plOff), _g, "civ = this", 0.5, "PRIVATE"] }
call { if (!(isNull civ)) then { civ setPos ([[4790, 7058], 165, 0, 0] call plOff); civ setDir 165; civ setCaptive true; civ allowDammage false; civ disableAI "MOVE"; civ disableAI "ANIM"; civ call plAnimLog }; logInfo format ["PRIEST spawn civ %1 type %2 alive %3 move %4 pos %5 dir %6", time, typeOf civ, alive civ, getMove civ, getPosASL civ, getDir civ] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.5 }
call { civ switchMove "Civil"; logInfo format ["PRIEST switchMove Civil %1 %2 move %3 flat", time, triFrameCount, getMove civ] }
call { [civ, "probe_flat_Civil", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 30] call plFrames }
call { PL_EYE = [civ, 6, 345, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|flat_Civil_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "flat_Civil_back"
call { PL_EYE = [civ, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|flat_Civil_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "flat_Civil_34back"
call { civ switchMove "FXangel"; logInfo format ["PRIEST switchMove FXangel %1 %2 move %3 flat", time, triFrameCount, getMove civ] }
call { [civ, "probe_flat_FXangel", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 30] call plFrames }
call { PL_EYE = [civ, 6, 345, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|flat_FXangel_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "flat_FXangel_back"
call { PL_EYE = [civ, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|flat_FXangel_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "flat_FXangel_34back"
call { civ switchMove "FXangel2"; logInfo format ["PRIEST switchMove FXangel2 %1 %2 move %3 flat", time, triFrameCount, getMove civ] }
call { [civ, "probe_flat_FXangel2", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 30] call plFrames }
call { PL_EYE = [civ, 6, 345, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|flat_FXangel2_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "flat_FXangel2_back"
call { PL_EYE = [civ, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|flat_FXangel2_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "flat_FXangel2_34back"
triAssert [alive civ]
call { PW_QUIT = true }
call { plStep = triSetFixedStep 0 }
call { logInfo format ["PRIEST END %1", time] }
triEndTest
