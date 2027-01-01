// ============================================================================
//  Priest moves: the playMove chain with per-frame points, each state forced with stills, the pbo API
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
call { private ["_g"]; _g = createGroup civilian; priest = objNull; "UDPriest" createUnit [([[4790, 7058], 165, 0, 0] call plOff), _g, "priest = this", 0.5, "PRIVATE"] }
call { if (!(isNull priest)) then { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165; priest setCaptive true; priest allowDammage false; priest disableAI "MOVE"; priest call plAnimLog }; logInfo format ["PRIEST spawn priest %1 type %2 alive %3 move %4 pos %5 dir %6", time, typeOf priest, alive priest, getMove priest, getPosASL priest, getDir priest] }
call { logInfo format ["PRIEST have priest %1", [priest, ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"]] call plHave] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2 }
call { logInfo format ["PRIEST part A chain %1", time] }
call { priest switchMove "PriestPlace"; logInfo format ["PRIEST switchMove PriestPlace %1 %2 move %3 A", time, triFrameCount, getMove priest] }
call { [priest, "A_PriestStand", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { [priest, "A_PriestStand", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { [priest, "A_PriestStand", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 75] call plFrames }
call { priest playMove "PriestRaise"; logInfo format ["PRIEST playMove PriestRaise %1 %2 move %3 A", time, triFrameCount, getMove priest] }
call { [priest, "A_PriestRaise", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 135] call plFrames }
call { [priest, "A_PriestOrans", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { [priest, "A_PriestOrans", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { [priest, "A_PriestOrans", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 15] call plFrames }
call { priest playMove "PriestCry"; logInfo format ["PRIEST playMove PriestCry %1 %2 move %3 A", time, triFrameCount, getMove priest] }
call { [priest, "A_PriestCry", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 135] call plFrames }
call { [priest, "A_PriestOrans2", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 60] call plFrames }
call { priest playMove "PriestSlump"; logInfo format ["PRIEST playMove PriestSlump %1 %2 move %3 A", time, triFrameCount, getMove priest] }
call { [priest, "A_PriestSlump", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { [priest, "A_PriestSlumped", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { [priest, "A_PriestSlumped", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { [priest, "A_PriestSlumped", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 75] call plFrames }
call { priest switchMove "PriestOransIn"; logInfo format ["PRIEST switchMove PriestOransIn %1 %2 move %3 A", time, triFrameCount, getMove priest] }
call { [priest, "A_PriestOrans3", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 30] call plFrames }
call { priest playMove "PriestLower"; logInfo format ["PRIEST playMove PriestLower %1 %2 move %3 A", time, triFrameCount, getMove priest] }
call { [priest, "A_PriestLower", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { [priest, "A_PriestLower", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 105] call plFrames }
call { [priest, "A_PriestStand2", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 90] call plFrames }
call { logInfo format ["PRIEST part B forced %1", time] }
call { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165 }
call { priest switchMove "PriestStand"; logInfo format ["PRIEST switchMove PriestStand %1 %2 move %3 B", time, triFrameCount, getMove priest] }
call { [priest, "B_PriestStand", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { PL_EYE = [priest, 4.5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestStand_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestStand_side"
call { PL_EYE = [priest, 4.5, 345, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestStand_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestStand_back"
call { PL_EYE = [priest, 4.5, 385, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestStand_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestStand_34back"
call { [priest, "B_PriestStand", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 40] call plFrames }
call { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165 }
call { priest switchMove "PriestRaise"; logInfo format ["PRIEST switchMove PriestRaise %1 %2 move %3 B", time, triFrameCount, getMove priest] }
call { [priest, "B_PriestRaise", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { PL_EYE = [priest, 4.5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestRaise_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestRaise_side"
call { PL_EYE = [priest, 4.5, 345, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestRaise_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestRaise_back"
call { PL_EYE = [priest, 4.5, 385, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestRaise_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestRaise_34back"
call { [priest, "B_PriestRaise", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 130] call plFrames }
call { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165 }
call { priest switchMove "PriestOrans"; logInfo format ["PRIEST switchMove PriestOrans %1 %2 move %3 B", time, triFrameCount, getMove priest] }
call { [priest, "B_PriestOrans", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { PL_EYE = [priest, 4.5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestOrans_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestOrans_side"
call { PL_EYE = [priest, 4.5, 345, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestOrans_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestOrans_back"
call { PL_EYE = [priest, 4.5, 385, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestOrans_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestOrans_34back"
call { [priest, "B_PriestOrans", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 40] call plFrames }
call { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165 }
call { priest switchMove "PriestCry"; logInfo format ["PRIEST switchMove PriestCry %1 %2 move %3 B", time, triFrameCount, getMove priest] }
call { [priest, "B_PriestCry", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { PL_EYE = [priest, 4.5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestCry_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestCry_side"
call { PL_EYE = [priest, 4.5, 345, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestCry_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestCry_back"
call { PL_EYE = [priest, 4.5, 385, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestCry_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestCry_34back"
call { [priest, "B_PriestCry", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 130] call plFrames }
call { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165 }
call { priest switchMove "PriestSlump"; logInfo format ["PRIEST switchMove PriestSlump %1 %2 move %3 B", time, triFrameCount, getMove priest] }
call { [priest, "B_PriestSlump", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { PL_EYE = [priest, 4.5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestSlump_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestSlump_side"
call { PL_EYE = [priest, 4.5, 345, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestSlump_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestSlump_back"
call { PL_EYE = [priest, 4.5, 385, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestSlump_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestSlump_34back"
call { [priest, "B_PriestSlump", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 145] call plFrames }
call { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165 }
call { priest switchMove "PriestSlumped"; logInfo format ["PRIEST switchMove PriestSlumped %1 %2 move %3 B", time, triFrameCount, getMove priest] }
call { [priest, "B_PriestSlumped", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { PL_EYE = [priest, 4.5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestSlumped_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestSlumped_side"
call { PL_EYE = [priest, 4.5, 345, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestSlumped_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestSlumped_back"
call { PL_EYE = [priest, 4.5, 385, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestSlumped_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestSlumped_34back"
call { [priest, "B_PriestSlumped", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 40] call plFrames }
call { priest setPos ([[4790, 7058], 165, 0, 0] call plOff); priest setDir 165 }
call { priest switchMove "PriestLower"; logInfo format ["PRIEST switchMove PriestLower %1 %2 move %3 B", time, triFrameCount, getMove priest] }
call { [priest, "B_PriestLower", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 20] call plFrames }
call { PL_EYE = [priest, 4.5, 255, 1.2, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestLower_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestLower_side"
call { PL_EYE = [priest, 4.5, 345, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestLower_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestLower_back"
call { PL_EYE = [priest, 4.5, 385, 1.3, -4, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|pose_PriestLower_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "pose_PriestLower_34back"
call { [priest, "B_PriestLower", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 115] call plFrames }
call { logInfo format ["PRIEST part C api %1", time] }
call { call compile loadFile "\udpriest\priest.sqf"; PL_API = !(isNil "udPriestPlace"); logInfo format ["PRIEST api defined place %1 raise %2 cry %3 slump %4 lower %5", !(isNil "udPriestPlace"), !(isNil "udPriestRaise"), !(isNil "udPriestCry"), !(isNil "udPriestSlump"), !(isNil "udPriestLower")] }
call { if (PL_API) then { PL_R = [priest, ([[4790, 7058], 165, 0, 0] call plOff), 165] call udPriestPlace; logInfo format ["PRIEST api place %1 %2 ret %3 move %4 pos %5 dir %6", time, triFrameCount, PL_R, getMove priest, getPosASL priest, getDir priest] } }
call { [priest, "C_place", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 45] call plFrames }
call { if (PL_API) then { PL_R = priest call udPriestRaise; logInfo format ["PRIEST api udPriestRaise %1 %2 ret %3 move %4", time, triFrameCount, PL_R, getMove priest] } }
call { [priest, "C_udPriestRaise", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 135] call plFrames }
call { if (PL_API) then { PL_R = priest call udPriestCry; logInfo format ["PRIEST api udPriestCry %1 %2 ret %3 move %4", time, triFrameCount, PL_R, getMove priest] } }
call { [priest, "C_udPriestCry", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 135] call plFrames }
call { if (PL_API) then { PL_R = priest call udPriestSlump; logInfo format ["PRIEST api udPriestSlump %1 %2 ret %3 move %4", time, triFrameCount, PL_R, getMove priest] } }
call { [priest, "C_udPriestSlump", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 150] call plFrames }
call { if (PL_API) then { PL_R = priest call udPriestLower; logInfo format ["PRIEST api udPriestLower %1 %2 ret %3 move %4", time, triFrameCount, PL_R, getMove priest] } }
call { [priest, "C_udPriestLower", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 120] call plFrames }
call { logInfo format ["PRIEST final %1 type %2 alive %3 move %4", time, typeOf priest, alive priest, getMove priest] }
triAssert [alive priest]
call { PW_QUIT = true }
call { plStep = triSetFixedStep 0 }
call { logInfo format ["PRIEST END %1", time] }
triEndTest
