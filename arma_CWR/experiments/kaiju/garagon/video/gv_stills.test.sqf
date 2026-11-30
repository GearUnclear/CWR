// ============================================================================
//  [garagon] Review stills of Garagon (video lane). He stands held still at
//  the clip's spot north of the road west of Morton (Everon, [4900, 4004],
//  facing east), and is photographed wide and close at the hour the take
//  sets (GV_hour, from kjd_params.sqf; run-gvid.ps1 -Set 'GV_hour = 19.75;').
//  The date is set before anything is drawn (a day-to-night switch after day
//  frames draws the night scene grey: engine NOTES, glow2). The fins are lit
//  by the engine's per-band glow (kjGlowSel, kjVersion 3); the kj script set
//  is not started. Also takes the candidate views of the review clip (he is
//  set at the walk's start and end) and logs ground heights south of him.
//  Quiet: nobody fires, --nosound.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
call compile preprocessFile "kjd_params.sqf"
if (isNil "GV_hour") then { GV_hour = 15.5 }
if (isNil "GV_lit") then { GV_lit = 1.3 }
setDate [1985, 6, 10, GV_hour - (GV_hour mod 1), (GV_hour mod 1) * 60]
0 setOvercast 0.2
0 setFog 0
setViewDistance 2500
showCinemaBorder false
triEnableShadows
triCaptureAtPresent true
gvC = createCenter civilian
gvG = createGroup civilian
ded = objNull
gvAt = [4900, 4004, 0]
"UDGaragon" createUnit [gvAt, gvG, "ded = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull ded)]
gvHold = { ded setCaptive true; ded disableAI "MOVE"; ded disableAI "TARGET"; ded disableAI "AUTOTARGET"; ded setBehaviour "CARELESS"; ded stop true; ded setDir 90; ded setPos _this }
gvAt call gvHold
gvProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
gvCam = "camera" camCreate [4900, 3800, 30]
gvCam cameraEffect ["internal", "back"]
gvFov = { gvCam camSetTarget [4900, 4004, 30]; gvCam camSetFov _this; gvCam camCommit 0 }
0.5 call gvFov
gvGnd = { gvProbe setPos [_this select 0, _this select 1, 0]; (getPosASL gvProbe) select 2 }
// [bearing from him (clockwise from north), metres, eye above the ground there, aim height on him, metres to aim right of him (across the view)]
gvView = { private ["_b", "_d", "_e", "_a", "_p", "_cx", "_cz", "_g", "_r", "_ax", "_az"]; _b = _this select 0; _d = _this select 1; _e = _this select 2; _a = _this select 3; _r = 0; if ((count _this) > 4) then { _r = _this select 4 }; _p = getPosASL ded; _cx = (_p select 0) + _d * sin _b; _cz = (_p select 1) + _d * cos _b; _g = [_cx, _cz] call gvGnd; _ax = (_p select 0) - _r * cos _b; _az = (_p select 1) + _r * sin _b; gvLast = [_cx, _cz, _g, _d]; [_cx, _g + _e, _cz, _ax - _cx, ((_p select 2) + _a) - (_g + _e), _az - _cz] }
// a fixed camera: [x, y, eye above ground, aim x, aim y, aim height above the ground there]
gvFixed = { private ["_g", "_ga"]; _g = [_this select 0, _this select 1] call gvGnd; _ga = [_this select 3, _this select 4] call gvGnd; gvLast = _this; [_this select 0, _g + (_this select 2), _this select 1, (_this select 3) - (_this select 0), (_ga + (_this select 5)) - (_g + (_this select 2)), (_this select 4) - (_this select 1)] }
gvNote = { logInfo format ["GVSHOT %1 cam %2 asl %3 move %4 hour %5", _this, gvLast, getPosASL ded, getMove ded, daytime] }
gvShot = { triSetView ((_this select 1) call gvView); triSimFrames 6; triScreenshot (_this select 0); (_this select 0) call gvNote }
gvShotF = { triSetView ((_this select 1) call gvFixed); triSimFrames 6; triScreenshot (_this select 0); (_this select 0) call gvNote }
gvLight = { private ["_n"]; _n = 0; if (kjVersion >= 3) then { { if (kjGlowSel [ded, format ["kj_glow%1", _x], _this, 0.2]) then { _n = _n + 1 } } forEach [1, 2, 3, 4, 5, 6, 7] }; triSimFrames 40; logInfo format ["GVFINS strength %1 on %2 bands", _this, _n] }
triSimFrames 60
logInfo format ["GV start: hour %1, pos %2 asl %3 dir %4 move %5 kjVersion %6", daytime, getPos ded, getPosASL ded, getDir ded, getMove ded, kjVersion]
// ground heights south of him (rows y, columns x every 25 m), for the clip's camera
gvXs = [4780, 4805, 4830, 4855, 4880, 4905, 4930, 4955, 4980, 5005, 5030]
{ private ["_y", "_r"]; _y = _x; _r = ""; { _r = _r + format [" %1", ([_x, _y] call gvGnd)] } forEach gvXs; logInfo format ["GVH %1%2", _y, _r] } forEach [3780, 3805, 3830, 3855, 3880, 3905, 3930, 3955, 3980, 4005, 4030]
["00_warmup_discard", [180, 200, 15, 22]] call gvShot
// ---- night: the date is set, then a minute of game time for the eye to settle ----
setDate [1985, 6, 10, 23, 30]
if (true) then { gvT = time }
triSimUntil { time > gvT + 60 }
logInfo format ["GV night: hour %1", daytime]
0.55 call gvFov
["night_W1_wide_sw140m", [4840, 3880, 20, 4905, 4004, 22]] call gvShotF
0.42 call gvFov
["night_W2_wide_ne200m", [40, 200, 8, 22]] call gvShot
0.42 call gvFov
["night_W3_wide_nw190m", [300, 190, 8, 22]] call gvShot
0.62 call gvFov
["night_C1_close_q3front_70m", [120, 70, 10, 22]] call gvShot
0.62 call gvFov
["night_C2_close_leftside_75m", [10, 75, 6, 22]] call gvShot
0.62 call gvFov
["night_C3_head_35m", [125, 35, 30, 34]] call gvShot
0.62 call gvFov
["night_C4_fins_back_45m", [250, 45, 30, 32]] call gvShot
GV_lit call gvLight
0.55 call gvFov
["night_L_W1_wide_sw140m", [4840, 3880, 20, 4905, 4004, 22]] call gvShotF
0.42 call gvFov
["night_L_W2_wide_ne200m", [40, 200, 8, 22]] call gvShot
0.42 call gvFov
["night_L_W3_wide_nw190m", [300, 190, 8, 22]] call gvShot
0.62 call gvFov
["night_L_C1_close_q3front_70m", [120, 70, 10, 22]] call gvShot
0.62 call gvFov
["night_L_C2_close_leftside_75m", [10, 75, 6, 22]] call gvShot
0.62 call gvFov
["night_L_C3_head_35m", [125, 35, 30, 34]] call gvShot
0.62 call gvFov
["night_L_C4_fins_back_45m", [250, 45, 30, 32]] call gvShot
0 call gvLight
// ---- day: the date is set, then a minute of game time for the eye to settle ----
setDate [1985, 6, 10, 15, 30]
if (true) then { gvT = time }
triSimUntil { time > gvT + 60 }
logInfo format ["GV day: hour %1", daytime]
0.55 call gvFov
["day_W1_wide_sw140m", [4840, 3880, 20, 4905, 4004, 22]] call gvShotF
0.42 call gvFov
["day_W2_wide_ne200m", [40, 200, 8, 22]] call gvShot
0.42 call gvFov
["day_W3_wide_nw190m", [300, 190, 8, 22]] call gvShot
0.62 call gvFov
["day_C1_close_q3front_70m", [120, 70, 10, 22]] call gvShot
0.62 call gvFov
["day_C2_close_leftside_75m", [10, 75, 6, 22]] call gvShot
0.62 call gvFov
["day_C3_head_35m", [125, 35, 30, 34]] call gvShot
0.62 call gvFov
["day_C4_fins_back_45m", [250, 45, 30, 32]] call gvShot
GV_lit call gvLight
0.55 call gvFov
["day_L_W1_wide_sw140m", [4840, 3880, 20, 4905, 4004, 22]] call gvShotF
0.42 call gvFov
["day_L_W2_wide_ne200m", [40, 200, 8, 22]] call gvShot
0.42 call gvFov
["day_L_W3_wide_nw190m", [300, 190, 8, 22]] call gvShot
0.62 call gvFov
["day_L_C1_close_q3front_70m", [120, 70, 10, 22]] call gvShot
0.62 call gvFov
["day_L_C2_close_leftside_75m", [10, 75, 6, 22]] call gvShot
0.62 call gvFov
["day_L_C3_head_35m", [125, 35, 30, 34]] call gvShot
0.62 call gvFov
["day_L_C4_fins_back_45m", [250, 45, 30, 32]] call gvShot
0 call gvLight
// ---- dusk: the date is set, then a minute of game time for the eye to settle ----
setDate [1985, 6, 10, 19, 45]
if (true) then { gvT = time }
triSimUntil { time > gvT + 60 }
logInfo format ["GV dusk: hour %1", daytime]
0.55 call gvFov
["dusk_W1_wide_sw140m", [4840, 3880, 20, 4905, 4004, 22]] call gvShotF
0.42 call gvFov
["dusk_W2_wide_ne200m", [40, 200, 8, 22]] call gvShot
0.42 call gvFov
["dusk_W3_wide_nw190m", [300, 190, 8, 22]] call gvShot
0.62 call gvFov
["dusk_C1_close_q3front_70m", [120, 70, 10, 22]] call gvShot
0.62 call gvFov
["dusk_C2_close_leftside_75m", [10, 75, 6, 22]] call gvShot
0.62 call gvFov
["dusk_C3_head_35m", [125, 35, 30, 34]] call gvShot
0.62 call gvFov
["dusk_C4_fins_back_45m", [250, 45, 30, 32]] call gvShot
GV_lit call gvLight
0.55 call gvFov
["dusk_L_W1_wide_sw140m", [4840, 3880, 20, 4905, 4004, 22]] call gvShotF
0.42 call gvFov
["dusk_L_W2_wide_ne200m", [40, 200, 8, 22]] call gvShot
0.42 call gvFov
["dusk_L_W3_wide_nw190m", [300, 190, 8, 22]] call gvShot
0.62 call gvFov
["dusk_L_C1_close_q3front_70m", [120, 70, 10, 22]] call gvShot
0.62 call gvFov
["dusk_L_C2_close_leftside_75m", [10, 75, 6, 22]] call gvShot
0.62 call gvFov
["dusk_L_C3_head_35m", [125, 35, 30, 34]] call gvShot
0.62 call gvFov
["dusk_L_C4_fins_back_45m", [250, 45, 30, 32]] call gvShot
0 call gvLight
triAssert [alive ded]
logInfo "GV END"
triEndTest
