// ============================================================================
//  udgest probe
//  Written by a generator on production\kit\promolib60.py (edit that, not this file). --nosound.
// ============================================================================
triSimUntil { GM_LIB_READY }
triSimUntil { alive player }
triCaptureAtPresent true
call { prDet = triDeterministic true; logInfo format ["PROMO det %1", prDet] }
call { prRS = triSetRenderScale 1; logInfo format ["PROMO rs %1 1", prRS] }
call { prMs = triSetMsaa 4; logInfo format ["PROMO msaa %1 4", prMs] }
call { prVs = triSetVsync 0; prCap = triSetFpsCap 0; logInfo format ["PROMO vsync %1 cap %2", prVs, prCap] }
call { prLit = triSetLighting "remastered"; logInfo format ["PROMO lit %1", prLit] }
call { prPin = triPinObjectDetail 1; logInfo format ["PROMO pin %1", prPin] }
call { logInfo format ["PROMO window %1", triGetWindowSize] }
call { logInfo format ["PROMO build %1", triBuildId] }
call { prSeed = triSeedRandom 47; logInfo format ["PROMO seed %1", prSeed] }
player allowDammage false
player setCaptive true
enableRadio false
showCinemaBorder false
call compile preprocessFile "promo_lib.sqf"
call compile preprocessFile "hero.sqf"
call { player setPos [7520, 4840, 0] }
call { setDate [1985, 6, 16, 19, 28] }
call { 0 setOvercast 0.15; 0 setFog 0.03; 0 setRain 0 }
call { setViewDistance 2000 }
PC_CAM = "camera" camCreate (getPos player)
PC_CAM cameraEffect ["internal", "back"]
[] exec "promo_cam.sqs"
[] exec "civclear.sqs"
call { prStep = triSetFixedStep 0.017; setAccTime 1; PC_DT = 0.017; PC_HEAD = 0.255; logInfo format ["PROMO step %1", prStep] }
call { logInfo format ["PROMO start %1 daytime %2 player %3", typeOf player, daytime, getPos player] }
triSimFrames 30
call compile preprocessFile "ev_sc01.sqf"
call compile preprocessFile "gest_lib.sqf"
call { call compile loadFile "\udgest\gest.sqf"; logInfo format ["UDGEST api %1", UDGEST_VERSION] }
call { [] call evClear }
call { logInfo format ["Q0 near MA %1", nearestObjects [[7596.9, 4688.9, 0], [], 4]]; logInfo format ["Q0 near PA %1", nearestObjects [[7579.21, 4691.51, 0], [], 4]] }
call { qA = [east, "SoldierEB", [7579.21, 4691.51, 0], 110] call evMan; logInfo format ["Q1 PA %1", getMove qA] }
triSimFrames 120
call { logInfo format ["Q2 PA sim ok %1", getMove qA]; (group qA) setBehaviour "SAFE"; qA disableAI "MOVE" }
triSimFrames 120
call { logInfo format ["Q3 PA safe ok %1", getMove qA]; [qA, "A_point_yell"] call udGestPlay }
triSimFrames 120
call { logInfo format ["Q4 PA gesture %1", getMove qA]; qB = [east, "SoldierEB", [7596.9, 4688.9, 0], 110] call evMan; logInfo format ["Q5 MA %1", getMove qB] }
triSimFrames 120
call { logInfo format ["Q6 MA sim ok %1 %2", getMove qB, getMove qA] }
PC_QUIT = true
call { prStep = triSetFixedStep 0 }
call { logInfo format ["PROMO END"] }
triEndTest
