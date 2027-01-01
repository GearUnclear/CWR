// ============================================================================
//  Priest anim lane: the shot's sequence through the pbo API only (AI animation ON, as the API leaves it),
//  recorded from three-quarter behind, with per-frame points (PF lines) to find pops.
//  Part 1: place, stand 2 s, raise, cry, cry, slump, slumped hold (25 s, one take).
//  Part 2: place again straight into the orans, cry at once, lower, stand (13 s, one take).
//  Mission PriestLab.Eden (infra's), helpers from its priest_lib.sqf. Run with
//  tools\run-priest.ps1 -Test <this file> -Priest [-Mount <mount root>].
// ============================================================================
triSimUntil { alive player }
triCaptureAtPresent true
call compile preprocessFile "priest_lib.sqf"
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
call { PL_REF = [4790, 7058, [4790, 7058] call plGnd]; AS_PTS = ["lruka", "pruka", "hlava", "stopal", "stopap", "priest_hand_l", "priest_hand_r", "priest_head", "priest_foot_l", "priest_foot_r", "priest_hem_f", "priest_hem_b"] }
call { private ["_g"]; _g = createGroup civilian; priest = objNull; "UDPriest" createUnit [([[4790, 7058], 165, 0, 0] call plOff), _g, "priest = this", 0.5, "PRIVATE"] }
call { call compile loadFile "\udpriest\priest.sqf"; logInfo format ["PRIEST api %1 %2 %3 %4 %5", !(isNil "udPriestPlace"), !(isNil "udPriestRaise"), !(isNil "udPriestCry"), !(isNil "udPriestSlump"), !(isNil "udPriestLower")] }
call { priest setCaptive true; priest allowDammage false; priest call plAnimLog; [priest, ([[4790, 7058], 165, 0, 0] call plOff), 165] call udPriestPlace; logInfo format ["PRIEST placed %1 type %2 move %3 dir %4", time, typeOf priest, getMove priest, getDir priest] }
call { PL_T0 = time }
triSimUntil { time > PL_T0 + 2 }
call { PL_EYE = [priest, 6, 25, 1.4, -3, 0.35] call plCamOn }
triClearView
triSimFrames 10
call { plRec = triRecord ["anim_seq_a.raw", 780, 0]; logInfo format ["PRIEST rec a %1 frame %2", plRec, triFrameCount] }
call { [priest, "S0", AS_PTS, 60] call plFrames }
call { priest call udPriestRaise; logInfo format ["AS|raise|%1|%2|%3", triFrameCount, time, getMove priest] }
call { [priest, "R1", AS_PTS, 150] call plFrames }
call { priest call udPriestCry; logInfo format ["AS|cry1|%1|%2|%3", triFrameCount, time, getMove priest] }
call { [priest, "C1", AS_PTS, 125] call plFrames }
call { priest call udPriestCry; logInfo format ["AS|cry2|%1|%2|%3", triFrameCount, time, getMove priest] }
call { [priest, "C2", AS_PTS, 125] call plFrames }
call { priest call udPriestSlump; logInfo format ["AS|slump|%1|%2|%3", triFrameCount, time, getMove priest] }
call { [priest, "SL", AS_PTS, 310] call plFrames }
call { logInfo format ["PRIEST rec a done %1 move %2 dir %3", triRecordState, getMove priest, getDir priest] }
triSimFrames 15
call { PL_EYE = [priest, 6, 345, 1.4, -3, 0.35] call plCamOn }
triSimFrames 10
call { plRec = triRecord ["anim_seq_b.raw", 400, 0]; logInfo format ["PRIEST rec b %1 frame %2", plRec, triFrameCount] }
call { [priest, ([[4790, 7058], 165, 0, 0] call plOff), 165, "orans"] call udPriestPlace; logInfo format ["AS|placeorans|%1|%2|%3", triFrameCount, time, getMove priest] }
call { [priest, "O2", AS_PTS, 30] call plFrames }
call { priest call udPriestCry; logInfo format ["AS|cry3|%1|%2|%3", triFrameCount, time, getMove priest] }
call { [priest, "C3", AS_PTS, 110] call plFrames }
call { priest call udPriestLower; logInfo format ["AS|lower|%1|%2|%3", triFrameCount, time, getMove priest] }
call { [priest, "L1", AS_PTS, 240] call plFrames }
call { logInfo format ["PRIEST final %1 type %2 alive %3 move %4 dir %5 rec %6", time, typeOf priest, alive priest, getMove priest, getDir priest, triRecordState] }
triSimFrames 30
triAssert [alive priest]
call { PW_QUIT = true }
call { plStep = triSetFixedStep 0 }
call { logInfo format ["PRIEST END %1", time] }
triEndTest
