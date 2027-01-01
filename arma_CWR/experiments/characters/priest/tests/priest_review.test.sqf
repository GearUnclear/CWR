// ============================================================================
//  Priest review: BACK and THREE-QUARTER takes at the mark at blue hour, 1x, 1920x1080, fixed step, plus phase stills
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
call { setDate [1985, 6, 16, 19, 50] }
call { 0 setOvercast 0.2; 0 setFog 0; 0 setRain 0; PL_OC = 0.2 }
call { setViewDistance 3500; PL_VD = 3500 }
call { createCenter civilian; createCenter west; createCenter east }
call { PL_CAM = "camera" camCreate [4600, 7350, 30]; PL_CAM cameraEffect ["internal", "back"]; PL_CAM camCommit 0 }
call { PW_ON = false; PW_QUIT = false; PL_ARMED = false; PL_ARMF = 0 }
call { plStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["PRIEST step %1", plStep] }
triSimFrames 30
call { PL_REF = [4900, 6849.5, [4900, 6849.5] call plGnd]; logInfo format ["PRIEST ref mark %1 heading 165", PL_REF] }
call { private ["_g"]; _g = createGroup civilian; priest = objNull; "UDPriest" createUnit [([[4900, 6849.5], 165, 0, 0] call plOff), _g, "priest = this", 0.5, "PRIVATE"] }
call { if (!(isNull priest)) then { priest setPos ([[4900, 6849.5], 165, 0, 0] call plOff); priest setDir 165; priest setCaptive true; priest allowDammage false; priest disableAI "MOVE"; priest call plAnimLog }; logInfo format ["PRIEST spawn priest %1 type %2 alive %3 move %4 pos %5 dir %6", time, typeOf priest, alive priest, getMove priest, getPosASL priest, getDir priest] }
call { logInfo format ["PRIEST have priest %1", [priest, ["priest_foot_l", "priest_foot_r", "priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_beard_tip", "priest_cross", "priest_hem_f", "priest_hem_b", "stopal", "stopap", "lchodidlo", "pchodidlo", "lruka", "pruka", "hlava", "pilot", "hrudnik", "zebra", "bricho"]] call plHave] }
call { logInfo format ["PRIEST review verb play daytime %1 overcast %2 vd %3", daytime, PL_OC, PL_VD] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2 }
call { priest setPos ([[4900, 6849.5], 165, 0, 0] call plOff); priest setDir 165; priest switchMove "PriestPlace" }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2 }
call { PL_EYE = [priest, 7, 357, 1.35, -3, 0.273] call plCamOn }
triClearView
call { PW_ON = true; PW_QUIT = false; [priest, "priest_review_back", ["priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_foot_l", "priest_foot_r", "lruka", "pruka", "hlava", "stopal", "stopap"]] exec "priest_watch.sqs" }
call { PL_ARMED = false; PL_SEQDONE = false; [priest, [[60, "PriestRaise"], [178, "PriestCry"], [304, "PriestSlump"]]] exec "priest_seq.sqs" }
call { plPz = triPauseGame; plSet = triSettleScene [300, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle take %1 %2 %3", "priest_review_back", plSet, plSS] }
call { PL_ARMF = triFrameCount; PL_ARMED = true; plRec = triRecord ["priest_review_back.raw", 495, 0]; logInfo format ["PRIEST rec priest_review_back %1 armed %2 time %3 daytime %4 overcast %5 vd %6 head 15 seq [[60, 'PriestRaise'], [178, 'PriestCry'], [304, 'PriestSlump']]", plRec, PL_ARMF, time, daytime, PL_OC, PL_VD] }
triRecordState
call { PW_ON = false; PW_QUIT = true; logInfo format ["PRIEST rec done priest_review_back %1 frame %2 seqdone %3 move %4", triRecordState, triFrameCount - PL_ARMF, PL_SEQDONE, getMove priest] }
triSimFrames 5
call { priest setPos ([[4900, 6849.5], 165, 0, 0] call plOff); priest setDir 165; priest switchMove "PriestPlace" }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2 }
call { PL_EYE = [priest, 6, 385, 1.35, -4, 0.33] call plCamOn }
triClearView
call { PW_ON = true; PW_QUIT = false; [priest, "priest_review_34", ["priest_hand_l", "priest_hand_r", "priest_head", "priest_hat_top", "priest_foot_l", "priest_foot_r", "lruka", "pruka", "hlava", "stopal", "stopap"]] exec "priest_watch.sqs" }
call { PL_ARMED = false; PL_SEQDONE = false; [priest, [[60, "PriestRaise"], [178, "PriestCry"], [304, "PriestSlump"]]] exec "priest_seq.sqs" }
call { plPz = triPauseGame; plSet = triSettleScene [300, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle take %1 %2 %3", "priest_review_34", plSet, plSS] }
call { PL_ARMF = triFrameCount; PL_ARMED = true; plRec = triRecord ["priest_review_34.raw", 495, 0]; logInfo format ["PRIEST rec priest_review_34 %1 armed %2 time %3 daytime %4 overcast %5 vd %6 head 15 seq [[60, 'PriestRaise'], [178, 'PriestCry'], [304, 'PriestSlump']]", plRec, PL_ARMF, time, daytime, PL_OC, PL_VD] }
triRecordState
call { PW_ON = false; PW_QUIT = true; logInfo format ["PRIEST rec done priest_review_34 %1 frame %2 seqdone %3 move %4", triRecordState, triFrameCount - PL_ARMF, PL_SEQDONE, getMove priest] }
triSimFrames 5
call { priest setPos ([[4900, 6849.5], 165, 0, 0] call plOff); priest setDir 165; priest switchMove "PriestPlace" }
call { PL_EYE = [priest, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2 }
call { logInfo format ["PS|rv_back_1_stand|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_back_1_stand"
call { [priest, "PriestRaise"] call PL_DO }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.5 }
call { logInfo format ["PS|rv_back_2_raise_mid|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_back_2_raise_mid"
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2.5 }
call { logInfo format ["PS|rv_back_3_orans|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_back_3_orans"
call { [priest, "PriestCry"] call PL_DO }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.3 }
call { logInfo format ["PS|rv_back_4_cry_peak|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_back_4_cry_peak"
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2.5 }
call { logInfo format ["PS|rv_back_5_orans_after|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_back_5_orans_after"
call { [priest, "PriestSlump"] call PL_DO }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.6 }
call { logInfo format ["PS|rv_back_6_slump_mid|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_back_6_slump_mid"
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 3 }
call { logInfo format ["PS|rv_back_7_slumped|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_back_7_slumped"
call { priest setPos ([[4900, 6849.5], 165, 0, 0] call plOff); priest setDir 165; priest switchMove "PriestPlace" }
call { PL_EYE = [priest, 6, 385, 1.35, -4, 0.33] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2 }
call { logInfo format ["PS|rv_34_1_stand|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_34_1_stand"
call { [priest, "PriestRaise"] call PL_DO }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.5 }
call { logInfo format ["PS|rv_34_2_raise_mid|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_34_2_raise_mid"
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2.5 }
call { logInfo format ["PS|rv_34_3_orans|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_34_3_orans"
call { [priest, "PriestCry"] call PL_DO }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.3 }
call { logInfo format ["PS|rv_34_4_cry_peak|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_34_4_cry_peak"
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2.5 }
call { logInfo format ["PS|rv_34_5_orans_after|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_34_5_orans_after"
call { [priest, "PriestSlump"] call PL_DO }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 1.6 }
call { logInfo format ["PS|rv_34_6_slump_mid|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_34_6_slump_mid"
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 3 }
call { logInfo format ["PS|rv_34_7_slumped|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_34_7_slumped"
call { setDate [1985, 6, 16, 19, 20]; priest switchMove "PriestOrans" }
call { PL_EYE = [priest, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|rv_time_1920_back_orans|%1|%2|%3|time compare", time, daytime, PL_OC] }
triScreenshot "rv_time_1920_back_orans"
call { setDate [1985, 6, 16, 19, 45]; priest switchMove "PriestOrans" }
call { PL_EYE = [priest, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|rv_time_1945_back_orans|%1|%2|%3|time compare", time, daytime, PL_OC] }
triScreenshot "rv_time_1945_back_orans"
call { setDate [1985, 6, 16, 20, 0]; priest switchMove "PriestOrans" }
call { PL_EYE = [priest, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|rv_time_2000_back_orans|%1|%2|%3|time compare", time, daytime, PL_OC] }
triScreenshot "rv_time_2000_back_orans"
call { setDate [1985, 6, 16, 20, 5]; priest switchMove "PriestOrans" }
call { PL_EYE = [priest, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|rv_time_2005_back_orans|%1|%2|%3|time compare", time, daytime, PL_OC] }
triScreenshot "rv_time_2005_back_orans"
call { setDate [1985, 6, 16, 17, 30] }
call { priest switchMove "PriestOrans" }
call { PL_EYE = [priest, 7, 357, 1.35, -3, 0.273] call plCamOn }
call { plPz = triPauseGame; plSet = triSettleScene [120, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %1 %2", plSet, plSS] }
triSimFrames 4
call { logInfo format ["PS|rv_day_back_orans|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_day_back_orans"
call { PL_EYE = [priest, 6, 385, 1.35, -4, 0.33] call plCamOn }
triSimFrames 4
call { logInfo format ["PS|rv_day_34_orans|%1|%2|%3|", time, daytime, PL_OC] }
triScreenshot "rv_day_34_orans"
call { logInfo format ["PRIEST final %1 type %2 alive %3 move %4", time, typeOf priest, alive priest, getMove priest] }
triAssert [alive priest]
call { PW_QUIT = true }
call { plStep = triSetFixedStep 0 }
call { logInfo format ["PRIEST END %1", time] }
triEndTest
