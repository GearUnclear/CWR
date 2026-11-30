// ============================================================================
//  Garagon photo test (art lane, experiment). Puts UDGaragon on the south edge
//  of Morton (Everon) facing the sea, holds him still, and photographs him:
//  front, three-quarter, side and back by day; close-ups of the head, the
//  fins, a hand and the feet (faces must not draw inside out); far views;
//  night, first with the fins unlit, then with all seven fin bands lit by
//  kjGlowSel (kjVersion 3 binary). Quiet: nobody fires, --nosound.
//  Camera helpers and the site are those of experiments/kaiju/dedushka_photo.test.sqf.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [5060, 4120, 0]
setDate [1985, 6, 10, 15, 30]
0 setOvercast 0.2
0 setFog 0
setViewDistance 5000
showCinemaBorder false
triEnableShadows
dpC = createCenter civilian
dpG = createGroup civilian
dpE = createCenter east
dpEG = createGroup east
ded = objNull
dpAt = [5055, 3870, 0]
"UDGaragon" createUnit [dpAt, dpG, "ded = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull ded)]
triAssertEq [typeOf ded, "UDGaragon"]
dpHold = { ded setCaptive true; ded disableAI "MOVE"; ded disableAI "TARGET"; ded disableAI "AUTOTARGET"; ded setBehaviour "CARELESS"; ded stop true; ded setDir 180; ded setPos dpAt }
call dpHold
dpTank = "T80" createVehicle [5068, 3848, 0]
dpTank setDir 250
dpMan = objNull
"SoldierEB" createUnit [[5060, 3846, 0], dpEG, "dpMan = this", 0.5, "PRIVATE"]
triSimFrames 5
if (true) then { dpMan setCaptive true; dpMan disableAI "MOVE"; dpMan setCombatMode "BLUE"; dpMan setBehaviour "CARELESS"; dpMan stop true; dpMan setDir 180 }
dpProbe = "HeliHEmpty" createVehicle [5055, 4200, 0]
dpCam = "camera" camCreate [5055, 3700, 30]
dpCam cameraEffect ["internal", "back"]
dpFov = { dpCam camSetTarget [5055, 3900, 30]; dpCam camSetFov _this; dpCam camCommit 0 }
0.7 call dpFov
dpView = { private ["_b", "_d", "_e", "_a", "_p", "_cx", "_cz", "_g"]; _b = _this select 0; _d = _this select 1; _e = _this select 2; _a = _this select 3; _p = getPosASL ded; _cx = (_p select 0) + _d * sin _b; _cz = (_p select 1) + _d * cos _b; dpProbe setPos [_cx, _cz, 0]; _g = (getPosASL dpProbe) select 2; dpLast = [_cx, _cz, _g, _d]; [_cx, _g + _e, _cz, (_p select 0) - _cx, ((_p select 2) + _a) - (_g + _e), (_p select 1) - _cz] }
dpNote = { logInfo format ["GARSHOT %1 cam %2 asl %3 move %4 alive %5", _this, dpLast, getPosASL ded, getMove ded, alive ded] }
dpShot = { private ["_n"]; _n = _this select 0; triSetView ((_this select 1) call dpView); triSimFrames 6; triScreenshot _n; _n call dpNote }
triSimFrames 200
logInfo format ["GARPHOTO placed: pos %1 asl %2 dir %3 move %4 kjVersion %5", getPos ded, getPosASL ded, getDir ded, getMove ded, kjVersion]
["00_warmup_discard", [180, 70, 1.7, 20]] call dpShot
// -- day, 15:30 (sun in the south west) -----------------------------------------
["d01_front_70m", [180, 70, 1.7, 20]] call dpShot
["d02_q3_left_75m", [130, 75, 6, 20]] call dpShot
["d03_side_left_95m", [90, 95, 4, 20]] call dpShot
["d04_back_right_80m", [300, 80, 8, 22]] call dpShot
["d05_q3_right_75m", [225, 75, 6, 20]] call dpShot
["d06_feet_up_14m", [180, 14, 1.7, 34]] call dpShot
["d07_scale_props", [150, 45, 2.5, 8]] call dpShot
// close-ups: faces must not draw inside out
["c01_head_front", [180, 26, 33, 35]] call dpShot
["c02_head_left", [135, 24, 34, 35]] call dpShot
["c03_head_right", [225, 24, 34, 35]] call dpShot
["c04_fins_back", [330, 30, 42, 30]] call dpShot
["c05_fins_side", [80, 32, 36, 30]] call dpShot
["c06_hand_left", [150, 26, 13, 12]] call dpShot
["c07_feet_front", [175, 20, 3, 2]] call dpShot
["c08_tail", [20, 30, 10, 6]] call dpShot
["d08_300m", [180, 300, 1.7, 20]] call dpShot
["d09_1km", [160, 1000, 1.7, 20]] call dpShot
0.15 call dpFov
["z01_1km_zoom", [160, 1000, 1.7, 20]] call dpShot
0.7 call dpFov
// -- noon ----------------------------------------------------------------------
setDate [1985, 6, 10, 12, 0]
triSimFrames 200
["m01_noon_q3", [130, 75, 6, 20]] call dpShot
["m02_noon_side", [90, 95, 4, 20]] call dpShot
// -- the v2 clip's light (round 5): 10 June 18:27, clear sky, the sun low at about bearing 292. He faces
// south as in the clip; the camera stands where the clip's did relative to him (bearing about 120 from
// him, looking into the sun past his right side), fov 0.75. The hide must read dark grey-purple here.
setDate [1985, 6, 10, 18, 27]
0 setOvercast 0
triSimFrames 200
0.75 call dpFov
["e01_clip1827_120m", [120, 120, 2, 22]] call dpShot
["e02_clip1827_70m", [120, 70, 2, 22]] call dpShot
["e03_clip1827_side_95m", [90, 95, 4, 20]] call dpShot
["e04_clip1827_head", [125, 28, 33, 35]] call dpShot
["e05_clip1827_front_70m", [180, 70, 1.7, 20]] call dpShot
["e06_clip1827_sunside_q3", [250, 75, 6, 20]] call dpShot
// v4: the clip's camera height (eye 8 m) and its rim light (kjVersion 5: rimLight 0.9, rimWidth 0.25), then off
if (kjVersion >= 5) then { kjSet [ded, "rimLight", 0.9]; kjSet [ded, "rimWidth", 0.25] }
triSimFrames 10
["e10_clip1827_rim_120m_eye8", [120, 120, 8, 22]] call dpShot
["e11_clip1827_rim_70m_eye8", [120, 70, 8, 22]] call dpShot
if (kjVersion >= 5) then { kjSet [ded, "rimLight", 0] }
triSimFrames 10
["e12_clip1827_norim_70m_eye8", [120, 70, 8, 22]] call dpShot
0.7 call dpFov
0 setOvercast 0.2
// -- dusk (round 4: the hide colour must hold in the game's dusk light) -----------
// 19:10 is the demo mission's dusk (play-demo -Time dusk); 19:40 is gar_breath's; 20:15 is late dusk.
setDate [1985, 6, 10, 19, 10]
triSimFrames 200
["k01_dusk1910_front_70m", [180, 70, 1.7, 20]] call dpShot
["k02_dusk1910_q3_75m", [130, 75, 6, 20]] call dpShot
["k03_dusk1910_side_95m", [90, 95, 4, 20]] call dpShot
["k04_dusk1910_head", [150, 26, 33, 35]] call dpShot
["k05_dusk1910_q3_right", [225, 75, 6, 20]] call dpShot
setDate [1985, 6, 10, 19, 40]
triSimFrames 200
["k06_dusk1940_q3_75m", [130, 75, 6, 20]] call dpShot
["k07_dusk1940_side_95m", [270, 95, 4, 20]] call dpShot
["k08_dusk1940_front_120m", [180, 120, 1.7, 20]] call dpShot
setDate [1985, 6, 10, 20, 15]
triSimFrames 200
["k09_dusk2015_q3_75m", [130, 75, 6, 20]] call dpShot
["k10_dusk2015_back_80m", [300, 80, 8, 22]] call dpShot
// -- night ---------------------------------------------------------------------
setDate [1985, 6, 10, 23, 30]
triSimFrames 300
["n01_night_front_70m", [180, 70, 1.7, 20]] call dpShot
["n02_night_q3_75m", [130, 75, 6, 20]] call dpShot
dpLit = 0
if (kjVersion >= 3) then { { if (kjGlowSel [ded, format ["kj_glow%1", _x], 1.3, 0.2]) then { dpLit = dpLit + 1 } } forEach [1, 2, 3, 4, 5, 6, 7] }
triSimFrames 40
logInfo format ["GARPHOTO fins lit: %1 bands", dpLit]
["n03_night_fins_lit_q3", [130, 75, 6, 20]] call dpShot
["n04_night_fins_lit_back", [300, 80, 8, 22]] call dpShot
["n05_night_fins_lit_side", [90, 95, 4, 20]] call dpShot
["n06_night_fins_lit_head", [135, 24, 34, 35]] call dpShot
["n07_night_fins_lit_1km", [160, 1000, 1.7, 20]] call dpShot
0.15 call dpFov
["n08_night_fins_lit_1km_zoom", [160, 1000, 1.7, 20]] call dpShot
0.7 call dpFov
setDate [1985, 6, 10, 15, 30]
triSimFrames 200
["d10_day_fins_lit_q3", [130, 75, 6, 20]] call dpShot
// round 5: the crown spikes are in band 7, so they light with the neck fins (look 1 here; the engine's
// glow look 5 is the ENGINE lane's)
setDate [1985, 6, 10, 18, 27]
0 setOvercast 0
triSimFrames 200
0.75 call dpFov
["e07_clip1827_fins_lit_head", [125, 28, 33, 35]] call dpShot
["e08_clip1827_fins_lit_120m", [120, 120, 2, 22]] call dpShot
["e09_clip1827_fins_lit_crown_side", [90, 30, 38, 37]] call dpShot
triAssert [alive ded]
triEndTest