// ============================================================================
//  Priest FXangel: the stock FXangel on a stock Civilian2 and on a UDPriest, frames and stills from behind
//  Written by gen_priest_tests.py / priestlib.py (edit those, not this file). PriestLab.Eden.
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
call { setViewDistance 1500; PL_VD = 1500 }
call { createCenter civilian; createCenter west; createCenter east }
call { PL_CAM = "camera" camCreate [4600, 7350, 30]; PL_CAM cameraEffect ["internal", "back"]; PL_CAM camCommit 0 }
call { PW_ON = false; PW_QUIT = false; PL_ARMED = false; PL_ARMF = 0 }
call { plStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["PRIEST step %1", plStep] }
triSimFrames 30
call { PL_REF = [4790, 7058, [4790, 7058] call plGnd]; logInfo format ["PRIEST ref flat %1 heading 165", PL_REF] }
call { private ["_g"]; _g = createGroup civilian; civ = objNull; "Civilian2" createUnit [([[4790, 7058], 165, 0, 0] call plOff), _g, "civ = this", 0.5, "PRIVATE"] }
call { if (!(isNull civ)) then { civ setPos ([[4790, 7058], 165, 0, 0] call plOff); civ setDir 165; civ setCaptive true; civ allowDammage false; civ disableAI "MOVE"; civ disableAI "ANIM"; civ call plAnimLog }; logInfo format ["PRIEST spawn civ %1 type %2 alive %3 move %4 pos %5 dir %6", time, typeOf civ, alive civ, getMove civ, getPosASL civ, getDir civ] }
call { logInfo format ["PRIEST have civ %1", [civ, ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"]] call plHave] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.5 }
call { civ switchMove "Civil"; logInfo format ["PRIEST switchMove Civil %1 %2 move %3 ref", time, triFrameCount, getMove civ] }
call { [civ, "fx_Civilian2_stand", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { civ switchMove "FXangel"; logInfo format ["PRIEST switchMove FXangel %1 %2 move %3 fx", time, triFrameCount, getMove civ] }
call { [civ, "fx_Civilian2_FXangel", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 45] call plFrames }
call { PL_EYE = [civ, 6, 345, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|fx_Civilian2_back_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_Civilian2_back_day"
call { PL_EYE = [civ, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_Civilian2_34back_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_Civilian2_34back_day"
call { PL_EYE = [civ, 5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_Civilian2_side_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_Civilian2_side_day"
call { PL_EYE = [civ, 5, 165, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_Civilian2_front_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_Civilian2_front_day"
call { civ switchMove "FXangel2"; logInfo format ["PRIEST switchMove FXangel2 %1 %2 move %3 fx2", time, triFrameCount, getMove civ] }
call { [civ, "fx_Civilian2_FXangel2", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 30] call plFrames }
call { PL_EYE = [civ, 6, 345, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_Civilian2_FXangel2_back_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_Civilian2_FXangel2_back_day"
call { PL_EYE = [civ, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_Civilian2_FXangel2_34back_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_Civilian2_FXangel2_34back_day"
call { civ switchMove "FXangel"; logInfo format ["PRIEST switchMove FXangel %1 %2 move %3 fx", time, triFrameCount, getMove civ] }
call { setDate [1985, 6, 16, 19, 50] }
call { PL_EYE = [civ, 6, 345, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|fx_Civilian2_back_blue|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_Civilian2_back_blue"
call { PL_EYE = [civ, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_Civilian2_34back_blue|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_Civilian2_34back_blue"
call { setDate [1985, 6, 16, 17, 30] }
call { logInfo format ["PRIEST fx_done Civilian2 %1 type %2 alive %3 move %4", time, typeOf civ, alive civ, getMove civ] }
call { deleteVehicle civ }
triSimFrames 10
call { private ["_g"]; _g = createGroup civilian; priest = objNull; "UDPriest" createUnit [([[4790, 7058], 165, 0, 0] call plOff), _g, "priest = this", 0.5, "PRIVATE"] }
call { if (!(isNull priest)) then { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165; priest setCaptive true; priest allowDammage false; priest disableAI "MOVE"; priest call plAnimLog }; logInfo format ["PRIEST spawn priest %1 type %2 alive %3 move %4 pos %5 dir %6", time, typeOf priest, alive priest, getMove priest, getPosASL priest, getDir priest] }
call { logInfo format ["PRIEST have priest %1", [priest, ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"]] call plHave] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.5 }
call { priest switchMove "Civil"; logInfo format ["PRIEST switchMove Civil %1 %2 move %3 ref", time, triFrameCount, getMove priest] }
call { [priest, "fx_UDPriest_stand", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { priest switchMove "FXangel"; logInfo format ["PRIEST switchMove FXangel %1 %2 move %3 fx", time, triFrameCount, getMove priest] }
call { [priest, "fx_UDPriest_FXangel", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 45] call plFrames }
call { PL_EYE = [priest, 6, 345, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|fx_UDPriest_back_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_UDPriest_back_day"
call { PL_EYE = [priest, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_UDPriest_34back_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_UDPriest_34back_day"
call { PL_EYE = [priest, 5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_UDPriest_side_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_UDPriest_side_day"
call { PL_EYE = [priest, 5, 165, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_UDPriest_front_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_UDPriest_front_day"
call { priest switchMove "FXangel2"; logInfo format ["PRIEST switchMove FXangel2 %1 %2 move %3 fx2", time, triFrameCount, getMove priest] }
call { [priest, "fx_UDPriest_FXangel2", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 30] call plFrames }
call { PL_EYE = [priest, 6, 345, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_UDPriest_FXangel2_back_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_UDPriest_FXangel2_back_day"
call { PL_EYE = [priest, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_UDPriest_FXangel2_34back_day|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_UDPriest_FXangel2_34back_day"
call { priest switchMove "FXangel"; logInfo format ["PRIEST switchMove FXangel %1 %2 move %3 fx", time, triFrameCount, getMove priest] }
call { setDate [1985, 6, 16, 19, 50] }
call { PL_EYE = [priest, 6, 345, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|fx_UDPriest_back_blue|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_UDPriest_back_blue"
call { PL_EYE = [priest, 5, 385, 1.35, -3, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|fx_UDPriest_34back_blue|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "fx_UDPriest_34back_blue"
call { setDate [1985, 6, 16, 17, 30] }
call { logInfo format ["PRIEST fx_done UDPriest %1 type %2 alive %3 move %4", time, typeOf priest, alive priest, getMove priest] }
call { deleteVehicle priest }
triSimFrames 10
call { PW_QUIT = true }
call { plStep = triSetFixedStep 0 }
call { logInfo format ["PRIEST END %1", time] }
triEndTest
