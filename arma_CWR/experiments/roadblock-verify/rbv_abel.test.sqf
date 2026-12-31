// Roadblock verify repro (abel). Written by gen_rbv.py; edit that. --nosound.
triSimUntil { GM_LIB_READY }
triSimUntil { alive player }
triCaptureAtPresent true
call { prLit = triSetLighting "remastered"; logInfo format ["PROMO lit %1", prLit] }
call { prPin = triPinObjectDetail 1; logInfo format ["PROMO pin %1", prPin] }
call { logInfo format ["PROMO window %1", triGetWindowSize] }
player allowDammage false
player setCaptive true
enableRadio false
showCinemaBorder false
call compile preprocessFile "promo_lib.sqf"
call { player setPos [1300, 12150, 0] }
call { setDate [1985, 6, 21, 16, 5] }
call { 0 setOvercast 0.2; 0 setFog 0; 0 setRain 0 }
call { setViewDistance 3000 }
PC_CAM = "camera" camCreate (getPos player)
PC_CAM cameraEffect ["internal", "back"]
[] exec "promo_cam.sqs"
[] exec "civclear.sqs"
call { prStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["PROMO step %1", prStep] }
triSimFrames 30
call { gmTrafficTune ["maxCiv", 0]; gmTrafficTune ["maxPatrols", 0]; gmTrafficTune ["maxConvoys", 0]; gmTrafficTune ["maxParked", 0] }
call { { if ((side _x) == civilian) then { if ((vehicle _x) != _x) then { deleteVehicle (vehicle _x) }; deleteVehicle _x } } forEach (nearestObjects [[1004, 12150, 0], ["Man"], 1200]) }
call { createCenter west; west setFriend [east, 1]; east setFriend [west, 1]; west setFriend [resistance, 1]; resistance setFriend [west, 1] }
call { RBV_BAR = "WireFence"; RBV_ARM = 3.54 }
call compile preprocessFile "rbstage.sqf"
call { logInfo format ["RBV stage bar %1 at %2 asl %3 dir %4 rbR %5 rbP %6 arm %7 u1 %8 u0 %9", typeOf rBar, getPos rBar, getPosASL rBar, getDir rBar, rbR, rbP, RB_ARM, getPos (rU select 1), getPos (rU select 0)] }
triSimFrames 30
call { PC_KIND = "lerp"; PC_EASE = 1; PC_ASL = false; PC_FOV0 = 0.26; PC_FOV1 = 0.26; PC_E0 = [rbR, rbA, -29, -4, 1.9] call psOffZ; PC_E1 = [rbR, rbA, -29, -4, 1.9] call psOffZ; PC_G0 = [rbR, rbA, 0, -3, 1.0] call psOffZ; PC_G1 = [rbR, rbA, 0, -3, 1.0] call psOffZ; PC_COBJ = objNull; PC_SUBJ = objNull; PC_SUBJP = []; PC_SUBJ2 = objNull; PC_SUBJP2 = []; PC_AIM = false; [] call pcHold }
call { prPz = triPauseGame; prSet = triSettleScene [300, 30, 2]; prSS = triSceneStats; prPz = triUnpauseGame; logInfo format ["PROMO settle %1 %2", prSet, prSS] }
call { RB_DELAY = 4 + PC_HEAD; [] exec "rbopen.sqs"; ["side", 10.5] exec "rbprobe.sqs"; "rbv_side" call pcLogOn; 10 call pcGo; prRec = triRecord ["rbv_side.raw", 315, 0]; logInfo format ["RBV rec side %1 at %2 cam %3 asl %4", prRec, time, getPos PC_CAM, getPosASL PC_CAM] }
triRecordState
call { PC_LOG = false }
call { logInfo format ["RBV done side %1", triRecordState] }
PC_RUN = false
call { { kjSteerStop _x } forEach [rU select 0, rU select 1] }
triSimFrames 5
call { rBar setDir rbH; rBar setPos rbR; [rU select 0, [rbR, rbA, 1.2, 1.5] call psOff, rbA, "UP"] call psPost; [rU select 1, [rbR, rbA, 1.2, -1.8] call psOff, rbA + 8, "UP"] call psPost }
call { rbvB1 = ["Barrel1", [rbR, rbA, -8, 6] call psOff, 0] call psProp; rbvB2 = ["Barrel1", [rbR, rbA, 3, -8] call psOff, 0] call psProp; logInfo format ["RBV barrels %1 %2 %3 %4", typeOf rbvB1, getPos rbvB1, typeOf rbvB2, getPos rbvB2] }
call { PC_RUN = false; rbvTop = [rbR, rbA, -3, -0.5] call psOff; PC_CAM camSetPos [rbvTop select 0, rbvTop select 1, 14]; PC_CAM camSetDir rbH; PC_CAM camSetDive -89; PC_CAM camSetFov 0.7; PC_CAM camCommit 0 }
triSimFrames 10
call { prPz = triPauseGame; prSet = triSettleScene [300, 30, 2]; prSS = triSceneStats; prPz = triUnpauseGame; logInfo format ["PROMO settle %1 %2", prSet, prSS] }
call { logInfo format ["RBV top cam %1 asl %2 dir %3 dive -89 fov 0.7", getPos PC_CAM, getPosASL PC_CAM, rbH] }
triScreenshot "top_rest"
call { RB_DELAY = 4 + PC_HEAD; [] exec "rbopen.sqs"; ["top", 10.5] exec "rbprobe.sqs"; prRec = triRecord ["rbv_top.raw", 315, 0]; logInfo format ["RBV rec top %1 at %2", prRec, time] }
triRecordState
call { logInfo format ["RBV done top %1", triRecordState] }
call { { kjSteerStop _x } forEach [rU select 0, rU select 1] }
call { rBar setDir rbH; rBar setPos rbR }
triSimFrames 4
call { logInfo format ["RBV still %1 bar %2 pos %3 asl %4 dir %5 rbP %6 arm %7", "hinge_a090_rest", typeOf rBar, getPos rBar, getPosASL rBar, getDir rBar, rbP, RB_ARM] }
triScreenshot "hinge_a090_rest"
call { rBar setDir (rbH + 40) }
triSimFrames 4
call { logInfo format ["RBV still %1 bar %2 pos %3 asl %4 dir %5 rbP %6 arm %7", "hinge_b130_setdir_only", typeOf rBar, getPos rBar, getPosASL rBar, getDir rBar, rbP, RB_ARM] }
triScreenshot "hinge_b130_setdir_only"
call { rBar setDir (rbH + 80) }
triSimFrames 4
call { logInfo format ["RBV still %1 bar %2 pos %3 asl %4 dir %5 rbP %6 arm %7", "hinge_c170_setdir_only", typeOf rBar, getPos rBar, getPosASL rBar, getDir rBar, rbP, RB_ARM] }
triScreenshot "hinge_c170_setdir_only"
call { rBar setDir (rbH + 40); rBar setPos [(rbP select 0) - RB_ARM * (cos (rbH + 40)), (rbP select 1) + RB_ARM * (sin (rbH + 40)), 0] }
triSimFrames 4
call { logInfo format ["RBV still %1 bar %2 pos %3 asl %4 dir %5 rbP %6 arm %7", "hinge_d130_rbswing", typeOf rBar, getPos rBar, getPosASL rBar, getDir rBar, rbP, RB_ARM] }
triScreenshot "hinge_d130_rbswing"
call { rBar setDir (rbH + 80); rBar setPos [(rbP select 0) - RB_ARM * (cos (rbH + 80)), (rbP select 1) + RB_ARM * (sin (rbH + 80)), 0] }
triSimFrames 4
call { logInfo format ["RBV still %1 bar %2 pos %3 asl %4 dir %5 rbP %6 arm %7", "hinge_e170_rbswing", typeOf rBar, getPos rBar, getPosASL rBar, getDir rBar, rbP, RB_ARM] }
triScreenshot "hinge_e170_rbswing"
call { rBar setPos [0, 0, 0]; rbvX = ["Fence", rbR, rbH] call psProp }
triSimFrames 4
call { logInfo format ["RBV still %1 pos %2 dir %3", typeOf rbvX, getPos rbvX, getDir rbvX] }
triScreenshot "prop_Fence_090"
call { rbvX setDir (rbH + 80) }
triSimFrames 4
call { logInfo format ["RBV still %1 pos %2 dir %3", typeOf rbvX, getPos rbvX, getDir rbvX] }
triScreenshot "prop_Fence_170_setdir_only"
call { deleteVehicle rbvX }
call { rBar setPos [0, 0, 0]; rbvX = ["WireFence", rbR, rbH] call psProp }
triSimFrames 4
call { logInfo format ["RBV still %1 pos %2 dir %3", typeOf rbvX, getPos rbvX, getDir rbvX] }
triScreenshot "prop_WireFence_090"
call { rbvX setDir (rbH + 80) }
triSimFrames 4
call { logInfo format ["RBV still %1 pos %2 dir %3", typeOf rbvX, getPos rbvX, getDir rbvX] }
triScreenshot "prop_WireFence_170_setdir_only"
call { deleteVehicle rbvX }
call { rBar setPos [0, 0, 0]; rbvX = ["Wire", rbR, rbH] call psProp }
triSimFrames 4
call { logInfo format ["RBV still %1 pos %2 dir %3", typeOf rbvX, getPos rbvX, getDir rbvX] }
triScreenshot "prop_Wire_090"
call { rbvX setDir (rbH + 80) }
triSimFrames 4
call { logInfo format ["RBV still %1 pos %2 dir %3", typeOf rbvX, getPos rbvX, getDir rbvX] }
triScreenshot "prop_Wire_170_setdir_only"
call { deleteVehicle rbvX }
PC_QUIT = true
call { prStep = triSetFixedStep 0 }
call { logInfo format ["RBV END"] }
triEndTest
