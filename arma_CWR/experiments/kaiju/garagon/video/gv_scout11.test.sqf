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
setDate [1985, 6, 10, 18, 27]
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
setDate [1985, 6, 10, 18, 27]
if (true) then { gvT = time }
triSimUntil { time > gvT + 60 }
logInfo format ["GV hour %1 (set 1827)", daytime]
[4822.6, 4096.8, 173.3] call gvHold
triSimFrames 20
["1827_C_S", [4930, 4060, 2, 4815.9, 4022.9, 14], 0, 0.72] call gvShot
triScreenshot "1827_C_S"
[4824.1, 4083.9, 173.3] call gvHold
triSimFrames 20
["1827_C_M", [4930, 4060, 2, 4815.9, 4022.9, 14], 0, 0.72] call gvShot
triScreenshot "1827_C_M"
[4825.6, 4071.0, 173.3] call gvHold
triSimFrames 20
["1827_C_P", [4930, 4060, 2, 4815.9, 4022.9, 14], 0, 0.72] call gvShot
triScreenshot "1827_C_P"
0.6 call gvLight
["1827_C_P_lit06", [4930, 4060, 2, 4815.9, 4022.9, 14], 0, 0.72] call gvShot
triScreenshot "1827_C_P_lit06"
[4803.0, 4128.0, 166.7] call gvHold
triSimFrames 20
0 call gvLight
["1827_A_S", [4940, 4070, 2, 4822.4, 4046.3, 14], 0, 0.72] call gvShot
triScreenshot "1827_A_S"
[4806.0, 4115.4, 166.7] call gvHold
triSimFrames 20
["1827_A_M", [4940, 4070, 2, 4822.4, 4046.3, 14], 0, 0.72] call gvShot
triScreenshot "1827_A_M"
[4809.0, 4102.7, 166.7] call gvHold
triSimFrames 20
["1827_A_P", [4940, 4070, 2, 4822.4, 4046.3, 14], 0, 0.72] call gvShot
triScreenshot "1827_A_P"
0.6 call gvLight
["1827_A_P_lit06", [4940, 4070, 2, 4822.4, 4046.3, 14], 0, 0.72] call gvShot
triScreenshot "1827_A_P_lit06"
[4873.0, 3958.8, 75.1] call gvHold
triSimFrames 20
0 call gvLight
["1827_B_S", [5010, 3890, 2, 4949.3, 3993.5, 14], 0, 0.7] call gvShot
triScreenshot "1827_B_S"
[4885.5, 3962.2, 75.1] call gvHold
triSimFrames 20
["1827_B_M", [5010, 3890, 2, 4949.3, 3993.5, 14], 0, 0.7] call gvShot
triScreenshot "1827_B_M"
[4898.1, 3965.5, 75.1] call gvHold
triSimFrames 20
["1827_B_P", [5010, 3890, 2, 4949.3, 3993.5, 14], 0, 0.7] call gvShot
triScreenshot "1827_B_P"
0.6 call gvLight
["1827_B_P_lit06", [5010, 3890, 2, 4949.3, 3993.5, 14], 0, 0.7] call gvShot
triScreenshot "1827_B_P_lit06"
0 call gvLight
triAssert [alive ded]
logInfo "GV END"
triEndTest
