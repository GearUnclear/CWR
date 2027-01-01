// ============================================================================
//  Priest spawn: UDPriest at the flat spot and at the ST-1 mark; points present; settled frames; stills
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
triSimUntil { time > PL_T0 + 1 }
call { logInfo format ["PRIEST settle1 %1 move %2 alive %3 pos %4 gnd %5", time, getMove priest, alive priest, getPosASL priest, PL_REF select 2] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1 }
call { logInfo format ["PRIEST settle2 %1 move %2 alive %3 pos %4 gnd %5", time, getMove priest, alive priest, getPosASL priest, PL_REF select 2] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1 }
call { logInfo format ["PRIEST settle3 %1 move %2 alive %3 pos %4 gnd %5", time, getMove priest, alive priest, getPosASL priest, PL_REF select 2] }
call { [priest, "spawn_flat", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 60] call plFrames }
call { PL_EYE = [priest, 4, 165, 1.2, -6, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|spawn_flat_front|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "spawn_flat_front"
call { PL_EYE = [priest, 4, 255, 1.2, -6, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|spawn_flat_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "spawn_flat_side"
call { PL_EYE = [priest, 4, 345, 1.2, -6, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|spawn_flat_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "spawn_flat_back"
call { PL_EYE = [priest, 4, 385, 1.2, -6, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|spawn_flat_34back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "spawn_flat_34back"
call { PL_EYE = [priest, 2.2, 255, 0.15, 0, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|spawn_flat_feet|%1|%2|%3|feet and hem against the ground", time, daytime, PL_OC] }
triScreenshot "spawn_flat_feet"
call { PL_REF = [4900, 6849.5, [4900, 6849.5] call plGnd]; logInfo format ["PRIEST ref mark %1 heading 165", PL_REF] }
call { private ["_g"]; _g = createGroup civilian; priest2 = objNull; "UDPriest" createUnit [([[4900, 6849.5], 165, 0, 0] call plOff), _g, "priest2 = this", 0.5, "PRIVATE"] }
call { if (!(isNull priest2)) then { priest2 setPos ([[4900, 6849.5], 165, 0, 0] call plOff); priest2 setDir 165; priest2 setCaptive true; priest2 allowDammage false; priest2 disableAI "MOVE"; priest2 call plAnimLog }; logInfo format ["PRIEST spawn priest2 %1 type %2 alive %3 move %4 pos %5 dir %6", time, typeOf priest2, alive priest2, getMove priest2, getPosASL priest2, getDir priest2] }
call { logInfo format ["PRIEST have priest2 %1", [priest2, ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"]] call plHave] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 3 }
call { logInfo format ["PRIEST settle_mark %1 move %2 alive %3 pos %4 gnd %5", time, getMove priest2, alive priest2, getPosASL priest2, PL_REF select 2] }
call { [priest2, "spawn_mark", ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"], 60] call plFrames }
call { PL_EYE = [priest2, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|spawn_mark_back|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "spawn_mark_back"
call { PL_EYE = [priest2, 4, 255, 1, -6, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|spawn_mark_side|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "spawn_mark_side"
call { PL_EYE = [priest2, 2.2, 255, 0.15, 0, 0.273] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|spawn_mark_feet|%1|%2|%3|feet and hem on the slope", time, daytime, PL_OC] }
triScreenshot "spawn_mark_feet"
call { logInfo format ["PRIEST final %1 type %2 alive %3 move %4 type2 %5 alive2 %6 move2 %7", time, typeOf priest, alive priest, getMove priest, typeOf priest2, alive priest2, getMove priest2] }
triAssert [!(isNull priest)]
triAssertEq [typeOf priest, "UDPriest"]
triAssert [alive priest]
triAssert [!(isNull priest2)]
triAssert [alive priest2]
call { PW_QUIT = true }
call { plStep = triSetFixedStep 0 }
call { logInfo format ["PRIEST END %1", time] }
triEndTest
