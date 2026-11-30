// ============================================================================
//  [garagon] Scout for the v2 review clip (video lane, fix 7). No take.
//  1) the date is set before anything is drawn (GV_hour, default 18.75 on
//     10 June: the sun about 4 degrees up in the WNW), a minute to settle;
//  2) an inventory of the statics around Morton (GVB lines: every object of
//     20 kg and up that is not a forest block, with type, position, heading,
//     mass and model name) and the ground heights on a 25 m grid (GVH);
//  3) top-down shots over the town (aerial_*), for the street layout;
//  4) a ring of eye-level shots from the square every 45 degrees (pan_*), to
//     see where the sun and its glow sit on the map at this hour.
//  Garagon stands held still at [4900, 4004] for scale. Quiet, --nosound.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
call compile preprocessFile "kjd_params.sqf"
if (isNil "GV_hour") then { GV_hour = 18.75 }
if (isNil "GV_day") then { GV_day = 10 }
if (isNil "GV_month") then { GV_month = 6 }
if (isNil "GV_oc") then { GV_oc = 0.2 }
if (isNil "GV_fog") then { GV_fog = 0 }
if (isNil "GV_inv") then { GV_inv = true }
if (isNil "GV_shots") then { GV_shots = true }
// the inventory square: centre GV_cx, GV_cy (default Morton, the v1 grid), half size GV_half
if (isNil "GV_cx") then { GV_cx = 5075 }
if (isNil "GV_cy") then { GV_cy = 4025 }
if (isNil "GV_half") then { GV_half = 675 }
setDate [1985, GV_month, GV_day, GV_hour - (GV_hour mod 1), (GV_hour mod 1) * 60]
0 setOvercast GV_oc
0 setFog GV_fog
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
gvHold = { ded setCaptive true; ded disableAI "MOVE"; ded disableAI "TARGET"; ded disableAI "AUTOTARGET"; ded setBehaviour "CARELESS"; ded stop true; ded setDir (_this select 1); ded setPos (_this select 0) }
[gvAt, 90] call gvHold
gvProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
gvCam = "camera" camCreate [4900, 3800, 30]
gvCam cameraEffect ["internal", "back"]
gvFov = { gvCam camSetTarget [4900, 4004, 30]; gvCam camSetFov _this; gvCam camCommit 0 }
0.7 call gvFov
gvGnd = { gvProbe setPos [_this select 0, _this select 1, 0]; (getPosASL gvProbe) select 2 }
gvNote = { logInfo format ["GVSHOT %1 hour %2", _this, daytime] }
// eye-level ring: [x, y, eye, bearing]
gvRing = { private ["_g", "_b"]; _g = [_this select 0, _this select 1] call gvGnd; _b = _this select 3; [_this select 0, _g + (_this select 2), _this select 1, sin _b, 0.08, cos _b] }
// straight down from height h above the ground at x, y (north up in the frame)
gvDown = { private ["_g"]; _g = [_this select 0, _this select 1] call gvGnd; [_this select 0, _g + (_this select 2), _this select 1, 0, -1, 0.02] }
triSimFrames 30
if (true) then { gvT = time }
triSimUntil { time > gvT + 60 }
logInfo format ["GV scout start: hour %1, date %2 %3, overcast %4, fog %5", daytime, GV_day, GV_month, overcast, fog]
// ---- 2) inventory and ground heights ----
if (GV_inv) then { gvSeen = []; gvNB = 0; gvNS = 0 }
if (GV_inv) then { gvXs = []; gvYs = []; gvI = GV_cx - GV_half; while { gvI <= GV_cx + GV_half } do { gvXs = gvXs + [gvI]; gvI = gvI + 150 }; gvI = GV_cy - GV_half + 150; while { gvI <= GV_cy + GV_half } do { gvYs = gvYs + [gvI]; gvI = gvI + 150 } }
if (GV_inv) then { { private ["_y"]; _y = _x; { private ["_o"]; _o = nearestObjects [[_x, _y, 0], [], 107]; { if (!(_x in gvSeen)) then { gvSeen = gvSeen + [_x]; if ((getMass _x) >= 20) then { if ((("Forest" countType [_x]) == 0) and (("Man" countType [_x]) == 0) and (("AllVehicles" countType [_x]) == 0)) then { if ((getMass _x) >= 10000) then { gvNB = gvNB + 1 } else { gvNS = gvNS + 1 }; logInfo format ["GVB|%1|%2|%3|%4|%5|%6", typeOf _x, getPos _x, getDir _x, getMass _x, _x, ("Static" countType [_x])] } } } } forEach _o } forEach gvXs } forEach gvYs }
if (GV_inv) then { logInfo format ["GV inventory: %1 objects seen, %2 big, %3 small", count gvSeen, gvNB, gvNS] }
if (GV_inv) then { gvHx = []; gvI = 0; while { gvI <= (2 * GV_half / 25) } do { gvHx = gvHx + [GV_cx - GV_half + gvI * 25]; gvI = gvI + 1 } }
if (GV_inv) then { logInfo format ["GVHX %1 25", GV_cx - GV_half] }
if (GV_inv) then { gvJ = 0; while { gvJ <= (2 * GV_half / 25) } do { private ["_y", "_r"]; _y = GV_cy - GV_half + gvJ * 25; _r = ""; { _r = _r + format [" %1", ([_x, _y] call gvGnd) - (([_x, _y] call gvGnd) mod 0.1)] } forEach gvHx; logInfo format ["GVH %1%2", _y, _r]; gvJ = gvJ + 1 } }
if (!GV_shots) then { logInfo "GV END"; triEndTest }
// ---- 3) top-down shots, 450 m up, fov 0.7 (about 630 m across) ----
0.7 call gvFov
{ triSetView ([_x select 0, _x select 1, 450] call gvDown); triSimFrames 8; triScreenshot (_x select 2); (_x select 2) call gvNote } forEach [[4750, 4050, "aerial_w"], [5150, 4050, "aerial_c"], [5550, 4050, "aerial_e"], [4750, 3650, "aerial_sw"], [5150, 3650, "aerial_s"], [5550, 3650, "aerial_se"]]
1.2 call gvFov
{ triSetView ([_x select 0, _x select 1, 900] call gvDown); triSimFrames 8; triScreenshot (_x select 2); (_x select 2) call gvNote } forEach [[5100, 3950, "aerial_big"]]
// ---- 4) eye-level ring from the square ----
0.75 call gvFov
{ triSetView ([5050, 3975, 1.8, _x] call gvRing); triSimFrames 8; triScreenshot format ["pan_%1", _x]; (format ["pan_%1", _x]) call gvNote } forEach [0, 45, 90, 135, 180, 225, 270, 292, 315]
// the same, high: 60 m up, looking toward the sun's bearing and its opposite
{ triSetView ([5050, 3975, 60, _x] call gvRing); triSimFrames 8; triScreenshot format ["high_%1", _x]; (format ["high_%1", _x]) call gvNote } forEach [292, 112]
triAssert [alive ded]
logInfo "GV END"
triEndTest
