// ============================================================================
//  [garagon] Candidate stills for the v2 review clip (video lane, fix 7).
//  Written by gen_gvscout.py (edit that, not this file). He is held still at
//  each candidate spot, photographed from each candidate camera, unlit and
//  with the fins lit by kjGlowSel, at each hour. Quiet, --nosound.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
call compile preprocessFile "kjd_params.sqf"
setDate [1985, 6, 10, 18, 30]
0 setOvercast 0.0
0 setFog 0.0
setViewDistance 2500
showCinemaBorder false
triEnableShadows
triCaptureAtPresent true
gvC = createCenter civilian
gvG = createGroup civilian
ded = objNull
"UDGaragon" createUnit [[4810, 4015, 0], gvG, "ded = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull ded)]
gvHold = { ded setCaptive true; ded disableAI "MOVE"; ded disableAI "TARGET"; ded disableAI "AUTOTARGET"; ded setBehaviour "CARELESS"; ded stop true; ded setDir (_this select 2); ded setPos [_this select 0, _this select 1, 0] }
gvProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
gvCam = "camera" camCreate [4900, 3800, 30]
gvCam cameraEffect ["internal", "back"]
gvFov = { gvCam camSetTarget [4900, 4004, 30]; gvCam camSetFov _this; gvCam camCommit 0 }
gvGnd = { gvProbe setPos [_this select 0, _this select 1, 0]; (getPosASL gvProbe) select 2 }
gvFixed = { private ["_g", "_ga"]; _g = [_this select 0, _this select 1] call gvGnd; _ga = [_this select 3, _this select 4] call gvGnd; [_this select 0, _g + (_this select 2), _this select 1, (_this select 3) - (_this select 0), (_ga + (_this select 5)) - (_g + (_this select 2)), (_this select 4) - (_this select 1)] }
gvLight = { private ["_n"]; _n = 0; if (kjVersion >= 3) then { { if (kjGlowSel [ded, format ["kj_glow%1", _x], _this, 0.2]) then { _n = _n + 1 } } forEach [1, 2, 3, 4, 5, 6, 7] }; triSimFrames 40; logInfo format ["GVFINS strength %1 on %2 bands", _this, _n] }
gvLit = -1
gvShot = { private ["_c"]; _c = _this select 1; (_this select 3) call gvFov; triSetView (_c call gvFixed); triSimFrames 8; logInfo format ["GVSHOT %1 cam %2 fov %3 him %4 dir %5 hour %6", _this select 0, _c, _this select 3, getPosASL ded, getDir ded, daytime] }
triSimFrames 30
setDate [1985, 6, 10, 18, 30]
if (true) then { gvT = time }
triSimUntil { time > gvT + 60 }
logInfo format ["GV hour %1 (set 1830)", daytime]
[4810, 4015, 95] call gvHold
triSimFrames 20
["1830_e3_M1_f30", [5175, 3988, 3, 4810, 4015, 20], 0, 0.3] call gvShot
triScreenshot "1830_e3_M1_f30"
["1830_e3_M1_f45", [5175, 3988, 3, 4810, 4015, 18], 0, 0.45] call gvShot
triScreenshot "1830_e3_M1_f45"
["1830_e12_M1_f35", [5175, 3988, 12, 4810, 4015, 22], 0, 0.35] call gvShot
triScreenshot "1830_e12_M1_f35"
["1830_se3_M1_f35", [5160, 3960, 3, 4810, 4015, 18], 0, 0.35] call gvShot
triScreenshot "1830_se3_M1_f35"
["1830_mid2_M1_f40", [5110, 3978, 2, 4810, 4015, 20], 0, 0.4] call gvShot
triScreenshot "1830_mid2_M1_f40"
1.3 call gvLight
["1830_e3_M1_f30_lit", [5175, 3988, 3, 4810, 4015, 20], 0, 0.3] call gvShot
triScreenshot "1830_e3_M1_f30_lit"
[4840, 4130, 110] call gvHold
triSimFrames 20
0 call gvLight
["1830_e3_M2_f35", [5175, 3975, 3, 4840, 4130, 20], 0, 0.35] call gvShot
triScreenshot "1830_e3_M2_f35"
["1830_e3_M2_f55", [5175, 3975, 3, 4960, 4050, 12], 0, 0.55] call gvShot
triScreenshot "1830_e3_M2_f55"
1.3 call gvLight
["1830_e3_M2_f35_lit", [5175, 3975, 3, 4840, 4130, 20], 0, 0.35] call gvShot
triScreenshot "1830_e3_M2_f35_lit"
[4770, 4150, 160] call gvHold
triSimFrames 20
0 call gvLight
["1830_e3_M3_f40", [5175, 3988, 3, 4770, 4150, 20], 0, 0.4] call gvShot
triScreenshot "1830_e3_M3_f40"
[4860, 4060, 120] call gvHold
triSimFrames 20
["1830_e3_M4_f40", [5175, 3988, 3, 4860, 4060, 20], 0, 0.4] call gvShot
triScreenshot "1830_e3_M4_f40"
[4810, 4015, 95] call gvHold
triSimFrames 20
["1830_sky294", [5175, 3988, 3, 4262, 4395, 70], 0, 0.7] call gvShot
triScreenshot "1830_sky294"
setDate [1985, 6, 10, 18, 45]
if (true) then { gvT = time }
triSimUntil { time > gvT + 60 }
logInfo format ["GV hour %1 (set 1845)", daytime]
[4810, 4015, 95] call gvHold
triSimFrames 20
["1845_e3_M1_f30", [5175, 3988, 3, 4810, 4015, 20], 0, 0.3] call gvShot
triScreenshot "1845_e3_M1_f30"
["1845_e3_M1_f45", [5175, 3988, 3, 4810, 4015, 18], 0, 0.45] call gvShot
triScreenshot "1845_e3_M1_f45"
["1845_e12_M1_f35", [5175, 3988, 12, 4810, 4015, 22], 0, 0.35] call gvShot
triScreenshot "1845_e12_M1_f35"
["1845_se3_M1_f35", [5160, 3960, 3, 4810, 4015, 18], 0, 0.35] call gvShot
triScreenshot "1845_se3_M1_f35"
["1845_mid2_M1_f40", [5110, 3978, 2, 4810, 4015, 20], 0, 0.4] call gvShot
triScreenshot "1845_mid2_M1_f40"
1.3 call gvLight
["1845_e3_M1_f30_lit", [5175, 3988, 3, 4810, 4015, 20], 0, 0.3] call gvShot
triScreenshot "1845_e3_M1_f30_lit"
[4840, 4130, 110] call gvHold
triSimFrames 20
0 call gvLight
["1845_e3_M2_f35", [5175, 3975, 3, 4840, 4130, 20], 0, 0.35] call gvShot
triScreenshot "1845_e3_M2_f35"
["1845_e3_M2_f55", [5175, 3975, 3, 4960, 4050, 12], 0, 0.55] call gvShot
triScreenshot "1845_e3_M2_f55"
1.3 call gvLight
["1845_e3_M2_f35_lit", [5175, 3975, 3, 4840, 4130, 20], 0, 0.35] call gvShot
triScreenshot "1845_e3_M2_f35_lit"
[4770, 4150, 160] call gvHold
triSimFrames 20
0 call gvLight
["1845_e3_M3_f40", [5175, 3988, 3, 4770, 4150, 20], 0, 0.4] call gvShot
triScreenshot "1845_e3_M3_f40"
[4860, 4060, 120] call gvHold
triSimFrames 20
["1845_e3_M4_f40", [5175, 3988, 3, 4860, 4060, 20], 0, 0.4] call gvShot
triScreenshot "1845_e3_M4_f40"
[4810, 4015, 95] call gvHold
triSimFrames 20
["1845_sky294", [5175, 3988, 3, 4262, 4395, 70], 0, 0.7] call gvShot
triScreenshot "1845_sky294"
setDate [1985, 6, 10, 19, 0]
if (true) then { gvT = time }
triSimUntil { time > gvT + 60 }
logInfo format ["GV hour %1 (set 1900)", daytime]
[4810, 4015, 95] call gvHold
triSimFrames 20
["1900_e3_M1_f30", [5175, 3988, 3, 4810, 4015, 20], 0, 0.3] call gvShot
triScreenshot "1900_e3_M1_f30"
["1900_e3_M1_f45", [5175, 3988, 3, 4810, 4015, 18], 0, 0.45] call gvShot
triScreenshot "1900_e3_M1_f45"
["1900_e12_M1_f35", [5175, 3988, 12, 4810, 4015, 22], 0, 0.35] call gvShot
triScreenshot "1900_e12_M1_f35"
["1900_se3_M1_f35", [5160, 3960, 3, 4810, 4015, 18], 0, 0.35] call gvShot
triScreenshot "1900_se3_M1_f35"
["1900_mid2_M1_f40", [5110, 3978, 2, 4810, 4015, 20], 0, 0.4] call gvShot
triScreenshot "1900_mid2_M1_f40"
1.3 call gvLight
["1900_e3_M1_f30_lit", [5175, 3988, 3, 4810, 4015, 20], 0, 0.3] call gvShot
triScreenshot "1900_e3_M1_f30_lit"
[4840, 4130, 110] call gvHold
triSimFrames 20
0 call gvLight
["1900_e3_M2_f35", [5175, 3975, 3, 4840, 4130, 20], 0, 0.35] call gvShot
triScreenshot "1900_e3_M2_f35"
["1900_e3_M2_f55", [5175, 3975, 3, 4960, 4050, 12], 0, 0.55] call gvShot
triScreenshot "1900_e3_M2_f55"
1.3 call gvLight
["1900_e3_M2_f35_lit", [5175, 3975, 3, 4840, 4130, 20], 0, 0.35] call gvShot
triScreenshot "1900_e3_M2_f35_lit"
[4770, 4150, 160] call gvHold
triSimFrames 20
0 call gvLight
["1900_e3_M3_f40", [5175, 3988, 3, 4770, 4150, 20], 0, 0.4] call gvShot
triScreenshot "1900_e3_M3_f40"
[4860, 4060, 120] call gvHold
triSimFrames 20
["1900_e3_M4_f40", [5175, 3988, 3, 4860, 4060, 20], 0, 0.4] call gvShot
triScreenshot "1900_e3_M4_f40"
[4810, 4015, 95] call gvHold
triSimFrames 20
["1900_sky294", [5175, 3988, 3, 4262, 4395, 70], 0, 0.7] call gvShot
triScreenshot "1900_sky294"
triAssert [alive ded]
logInfo "GV END"
triEndTest
