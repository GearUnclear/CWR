// ============================================================================
//  [garagon round 3, DEATH] The 1x clip of his death fall among Morton's houses at dusk (stepped capture, one still camera).
//  Written by kaiju-notes\garagon\round3\death\gen_r3_death.py (edit that, not this file).
//  Garagon stands where kj_kill's staged kill leaves him (Morton, facing east) and dies through the combat
//  feature's own death (kj\combat\death.sqs). Quiet: nobody fires, --nosound.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
call compile preprocessFile "kjd_params.sqf"
if (isNil "GV_hour") then { GV_hour = 18.6 }
if (isNil "GV_at") then { GV_at = [5002.3, 4004] }
if (isNil "GV_dir0") then { GV_dir0 = 90 }
if (isNil "GV_cam") then { GV_cam = [100, 85, 4, 12, -10] }
if (isNil "GV_cam2") then { GV_cam2 = [295, 80, 4, 14, 0] }
if (isNil "GV_fov") then { GV_fov = 0.6 }
if (isNil "GV_pre") then { GV_pre = 1.0 }
if (isNil "GV_post") then { GV_post = 4.0 }
setDate [1985, 6, 10, GV_hour - (GV_hour mod 1), (GV_hour mod 1) * 60]
0 setOvercast 0
0 setFog 0
setViewDistance 2500
showCinemaBorder false
enableRadio false
triEnableShadows
triCaptureAtPresent true
KJR_FLICKER_R = 0
KJR_SHAKE_FULL = 0.01
KJR_SHAKE_R = 0.02
KJCB_BODY_TRACE = 30
kjgC = createCenter civilian
kjgG = createGroup civilian
kaiju = objNull
kjgAt = [GV_at select 0, GV_at select 1, 0]
"UDGaragon" createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir GV_dir0; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 60
if (isNil "KJ_deathPhase") then { KJ_deathPhase = "" }
gvProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
gvGnd = { gvProbe setPos [_this select 0, _this select 1, 0]; (getPosASL gvProbe) select 2 }
// a view [bearing from where he stands (clockwise from north), metres, eye above the ground there, aim height above
// his feet, metres to aim right of him across the view]; the aim is fixed on where he stood, not on the body
gvView = { private ["_b", "_d", "_e", "_a", "_r", "_cx", "_cz", "_g", "_ax", "_az"]; _b = _this select 0; _d = _this select 1; _e = _this select 2; _a = _this select 3; _r = _this select 4; _cx = (kjgAt select 0) + _d * sin _b; _cz = (kjgAt select 1) + _d * cos _b; _g = [_cx, _cz] call gvGnd; _ax = (kjgAt select 0) - _r * cos _b; _az = (kjgAt select 1) + _r * sin _b; [_cx, _g + _e, _cz, _ax - _cx, (gvG0 + _a) - (_g + _e), _az - _cz] }
gvG0 = [kjgAt select 0, kjgAt select 1] call gvGnd
gvCam = "camera" camCreate [kjgAt select 0, kjgAt select 1, 40]
gvCam cameraEffect ["internal", "back"]
if (true) then { gvCam camSetTarget [kjgAt select 0, kjgAt select 1, 15]; gvCam camSetFov GV_fov; gvCam camCommit 0 }
if (isNil "GV_settle") then { GV_settle = 60 }
triSimUntil { time > GV_settle }
logInfo format ["GV start: creature %1, hour %2, at %3 asl %4, dir %5, cam %6 fov %7, ground %8", typeOf kaiju, daytime, getPos kaiju, getPosASL kaiju, getDir kaiju, GV_cam, GV_fov, gvG0]
triSetView (GV_cam call gvView)
triSimFrames 8
triScreenshot "0000_warmup_discard"
triSetView ([100, 85, 4, 12, 0] call gvView)
triSimFrames 6
triScreenshot "a00_standing_100_85"
triSetView ([125, 90, 4, 12, 0] call gvView)
triSimFrames 6
triScreenshot "a01_standing_125_90"
triSetView ([235, 80, 3, 12, 0] call gvView)
triSimFrames 6
triScreenshot "a02_standing_235_80"
triSetView ([240, 110, 6, 10, 0] call gvView)
triSimFrames 6
triScreenshot "a03_standing_240_110"
triSetView ([60, 90, 4, 12, 0] call gvView)
triSimFrames 6
triScreenshot "a04_standing_60_90"
triSetView ([200, 90, 6, 10, 0] call gvView)
triSimFrames 6
triScreenshot "a05_standing_200_90"
triSetView ([170, 75, 3, 10, 0] call gvView)
triSimFrames 6
triScreenshot "a06_standing_170_75"
triSetView (GV_cam call gvView)
triSimFrames 6
triScreenshot "a99_standing_main"
if (true) then { [kaiju, 4] exec "kj\combat\bodywatch.sqs" }
// ---- he dies: the whole death of the combat feature
if (true) then { gvT0 = time; [kaiju] exec "kj\combat\death.sqs" }
triSimUntil { (KJ_deathPhase == "dark") || (time > gvT0 + 40) }
if (true) then { gvTd = time }
triSimUntil { time > gvTd + GV_pre }
logInfo format ["GV dying: phase %1, log %2", KJ_deathPhase, KJ_deathLog]
triSetView (GV_cam call gvView)
call { gvNop = 0; setAccTime 0 }
if (isNil "GV_dt") then { GV_dt = 0.033 }
if (isNil "GV_frames") then { GV_frames = 400 }
gvW = 60
gvTopUps = 0
gvWait = { private ["_n"]; _n = gvW; while { _n > 0 } do { if (_n > 600) then { triWaitFrames 600 } else { triWaitFrames _n }; _n = _n - 600 } }
gvStep = { private ["_goal", "_i"]; gvK = gvK + 1; _goal = gvClock + gvK * GV_dt; _i = 0; while { ((_goal - time) > 0.0005) && (_i < 12) } do { call gvWait; setAccTime ((_goal - time) / 0.3); triSimFrames 1; setAccTime 0; _i = _i + 1; if ((_goal - time) > 0.0005) then { gvW = gvW * 2; if (gvW > 6000) then { gvW = 6000 }; gvTopUps = gvTopUps + 1 } }; if (_i == 1) then { gvW = gvW * 0.98; if (gvW < 30) then { gvW = 30 } } }
gvClock = time
gvK = 0
call gvStep
logInfo format ["GVF 0 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0000"
call gvStep
logInfo format ["GVF 1 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0001"
call gvStep
logInfo format ["GVF 2 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0002"
call gvStep
logInfo format ["GVF 3 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0003"
call gvStep
logInfo format ["GVF 4 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0004"
call gvStep
logInfo format ["GVF 5 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0005"
call gvStep
logInfo format ["GVF 6 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0006"
call gvStep
logInfo format ["GVF 7 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0007"
call gvStep
logInfo format ["GVF 8 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0008"
call gvStep
logInfo format ["GVF 9 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0009"
call gvStep
logInfo format ["GVF 10 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0010"
call gvStep
logInfo format ["GVF 11 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0011"
call gvStep
logInfo format ["GVF 12 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0012"
call gvStep
logInfo format ["GVF 13 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0013"
call gvStep
logInfo format ["GVF 14 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0014"
call gvStep
logInfo format ["GVF 15 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0015"
call gvStep
logInfo format ["GVF 16 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0016"
call gvStep
logInfo format ["GVF 17 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0017"
call gvStep
logInfo format ["GVF 18 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0018"
call gvStep
logInfo format ["GVF 19 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0019"
call gvStep
logInfo format ["GVF 20 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0020"
call gvStep
logInfo format ["GVF 21 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0021"
call gvStep
logInfo format ["GVF 22 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0022"
call gvStep
logInfo format ["GVF 23 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0023"
call gvStep
logInfo format ["GVF 24 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0024"
call gvStep
logInfo format ["GVF 25 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0025"
call gvStep
logInfo format ["GVF 26 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0026"
call gvStep
logInfo format ["GVF 27 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0027"
call gvStep
logInfo format ["GVF 28 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0028"
call gvStep
logInfo format ["GVF 29 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0029"
call gvStep
logInfo format ["GVF 30 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0030"
call gvStep
logInfo format ["GVF 31 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0031"
call gvStep
logInfo format ["GVF 32 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0032"
call gvStep
logInfo format ["GVF 33 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0033"
call gvStep
logInfo format ["GVF 34 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0034"
call gvStep
logInfo format ["GVF 35 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0035"
call gvStep
logInfo format ["GVF 36 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0036"
call gvStep
logInfo format ["GVF 37 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0037"
call gvStep
logInfo format ["GVF 38 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0038"
call gvStep
logInfo format ["GVF 39 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0039"
call gvStep
logInfo format ["GVF 40 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0040"
call gvStep
logInfo format ["GVF 41 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0041"
call gvStep
logInfo format ["GVF 42 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0042"
call gvStep
logInfo format ["GVF 43 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0043"
call gvStep
logInfo format ["GVF 44 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0044"
call gvStep
logInfo format ["GVF 45 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0045"
call gvStep
logInfo format ["GVF 46 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0046"
call gvStep
logInfo format ["GVF 47 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0047"
call gvStep
logInfo format ["GVF 48 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0048"
call gvStep
logInfo format ["GVF 49 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0049"
call gvStep
logInfo format ["GVF 50 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0050"
call gvStep
logInfo format ["GVF 51 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0051"
call gvStep
logInfo format ["GVF 52 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0052"
call gvStep
logInfo format ["GVF 53 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0053"
call gvStep
logInfo format ["GVF 54 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0054"
call gvStep
logInfo format ["GVF 55 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0055"
call gvStep
logInfo format ["GVF 56 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0056"
call gvStep
logInfo format ["GVF 57 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0057"
call gvStep
logInfo format ["GVF 58 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0058"
call gvStep
logInfo format ["GVF 59 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0059"
call gvStep
logInfo format ["GVF 60 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0060"
call gvStep
logInfo format ["GVF 61 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0061"
call gvStep
logInfo format ["GVF 62 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0062"
call gvStep
logInfo format ["GVF 63 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0063"
call gvStep
logInfo format ["GVF 64 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0064"
call gvStep
logInfo format ["GVF 65 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0065"
call gvStep
logInfo format ["GVF 66 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0066"
call gvStep
logInfo format ["GVF 67 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0067"
call gvStep
logInfo format ["GVF 68 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0068"
call gvStep
logInfo format ["GVF 69 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0069"
call gvStep
logInfo format ["GVF 70 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0070"
call gvStep
logInfo format ["GVF 71 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0071"
call gvStep
logInfo format ["GVF 72 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0072"
call gvStep
logInfo format ["GVF 73 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0073"
call gvStep
logInfo format ["GVF 74 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0074"
call gvStep
logInfo format ["GVF 75 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0075"
call gvStep
logInfo format ["GVF 76 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0076"
call gvStep
logInfo format ["GVF 77 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0077"
call gvStep
logInfo format ["GVF 78 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0078"
call gvStep
logInfo format ["GVF 79 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0079"
call gvStep
logInfo format ["GVF 80 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0080"
call gvStep
logInfo format ["GVF 81 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0081"
call gvStep
logInfo format ["GVF 82 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0082"
call gvStep
logInfo format ["GVF 83 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0083"
call gvStep
logInfo format ["GVF 84 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0084"
call gvStep
logInfo format ["GVF 85 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0085"
call gvStep
logInfo format ["GVF 86 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0086"
call gvStep
logInfo format ["GVF 87 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0087"
call gvStep
logInfo format ["GVF 88 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0088"
call gvStep
logInfo format ["GVF 89 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0089"
call gvStep
logInfo format ["GVF 90 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0090"
call gvStep
logInfo format ["GVF 91 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0091"
call gvStep
logInfo format ["GVF 92 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0092"
call gvStep
logInfo format ["GVF 93 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0093"
call gvStep
logInfo format ["GVF 94 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0094"
call gvStep
logInfo format ["GVF 95 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0095"
call gvStep
logInfo format ["GVF 96 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0096"
call gvStep
logInfo format ["GVF 97 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0097"
call gvStep
logInfo format ["GVF 98 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0098"
call gvStep
logInfo format ["GVF 99 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0099"
call gvStep
logInfo format ["GVF 100 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0100"
call gvStep
logInfo format ["GVF 101 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0101"
call gvStep
logInfo format ["GVF 102 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0102"
call gvStep
logInfo format ["GVF 103 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0103"
call gvStep
logInfo format ["GVF 104 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0104"
call gvStep
logInfo format ["GVF 105 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0105"
call gvStep
logInfo format ["GVF 106 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0106"
call gvStep
logInfo format ["GVF 107 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0107"
call gvStep
logInfo format ["GVF 108 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0108"
call gvStep
logInfo format ["GVF 109 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0109"
call gvStep
logInfo format ["GVF 110 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0110"
call gvStep
logInfo format ["GVF 111 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0111"
call gvStep
logInfo format ["GVF 112 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0112"
call gvStep
logInfo format ["GVF 113 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0113"
call gvStep
logInfo format ["GVF 114 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0114"
call gvStep
logInfo format ["GVF 115 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0115"
call gvStep
logInfo format ["GVF 116 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0116"
call gvStep
logInfo format ["GVF 117 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0117"
call gvStep
logInfo format ["GVF 118 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0118"
call gvStep
logInfo format ["GVF 119 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0119"
call gvStep
logInfo format ["GVF 120 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0120"
call gvStep
logInfo format ["GVF 121 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0121"
call gvStep
logInfo format ["GVF 122 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0122"
call gvStep
logInfo format ["GVF 123 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0123"
call gvStep
logInfo format ["GVF 124 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0124"
call gvStep
logInfo format ["GVF 125 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0125"
call gvStep
logInfo format ["GVF 126 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0126"
call gvStep
logInfo format ["GVF 127 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0127"
call gvStep
logInfo format ["GVF 128 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0128"
call gvStep
logInfo format ["GVF 129 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0129"
call gvStep
logInfo format ["GVF 130 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0130"
call gvStep
logInfo format ["GVF 131 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0131"
call gvStep
logInfo format ["GVF 132 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0132"
call gvStep
logInfo format ["GVF 133 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0133"
call gvStep
logInfo format ["GVF 134 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0134"
call gvStep
logInfo format ["GVF 135 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0135"
call gvStep
logInfo format ["GVF 136 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0136"
call gvStep
logInfo format ["GVF 137 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0137"
call gvStep
logInfo format ["GVF 138 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0138"
call gvStep
logInfo format ["GVF 139 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0139"
call gvStep
logInfo format ["GVF 140 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0140"
call gvStep
logInfo format ["GVF 141 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0141"
call gvStep
logInfo format ["GVF 142 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0142"
call gvStep
logInfo format ["GVF 143 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0143"
call gvStep
logInfo format ["GVF 144 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0144"
call gvStep
logInfo format ["GVF 145 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0145"
call gvStep
logInfo format ["GVF 146 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0146"
call gvStep
logInfo format ["GVF 147 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0147"
call gvStep
logInfo format ["GVF 148 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0148"
call gvStep
logInfo format ["GVF 149 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0149"
call gvStep
logInfo format ["GVF 150 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0150"
call gvStep
logInfo format ["GVF 151 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0151"
call gvStep
logInfo format ["GVF 152 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0152"
call gvStep
logInfo format ["GVF 153 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0153"
call gvStep
logInfo format ["GVF 154 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0154"
call gvStep
logInfo format ["GVF 155 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0155"
call gvStep
logInfo format ["GVF 156 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0156"
call gvStep
logInfo format ["GVF 157 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0157"
call gvStep
logInfo format ["GVF 158 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0158"
call gvStep
logInfo format ["GVF 159 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0159"
call gvStep
logInfo format ["GVF 160 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0160"
call gvStep
logInfo format ["GVF 161 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0161"
call gvStep
logInfo format ["GVF 162 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0162"
call gvStep
logInfo format ["GVF 163 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0163"
call gvStep
logInfo format ["GVF 164 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0164"
call gvStep
logInfo format ["GVF 165 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0165"
call gvStep
logInfo format ["GVF 166 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0166"
call gvStep
logInfo format ["GVF 167 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0167"
call gvStep
logInfo format ["GVF 168 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0168"
call gvStep
logInfo format ["GVF 169 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0169"
call gvStep
logInfo format ["GVF 170 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0170"
call gvStep
logInfo format ["GVF 171 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0171"
call gvStep
logInfo format ["GVF 172 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0172"
call gvStep
logInfo format ["GVF 173 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0173"
call gvStep
logInfo format ["GVF 174 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0174"
call gvStep
logInfo format ["GVF 175 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0175"
call gvStep
logInfo format ["GVF 176 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0176"
call gvStep
logInfo format ["GVF 177 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0177"
call gvStep
logInfo format ["GVF 178 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0178"
call gvStep
logInfo format ["GVF 179 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0179"
call gvStep
logInfo format ["GVF 180 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0180"
call gvStep
logInfo format ["GVF 181 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0181"
call gvStep
logInfo format ["GVF 182 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0182"
call gvStep
logInfo format ["GVF 183 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0183"
call gvStep
logInfo format ["GVF 184 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0184"
call gvStep
logInfo format ["GVF 185 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0185"
call gvStep
logInfo format ["GVF 186 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0186"
call gvStep
logInfo format ["GVF 187 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0187"
call gvStep
logInfo format ["GVF 188 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0188"
call gvStep
logInfo format ["GVF 189 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0189"
call gvStep
logInfo format ["GVF 190 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0190"
call gvStep
logInfo format ["GVF 191 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0191"
call gvStep
logInfo format ["GVF 192 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0192"
call gvStep
logInfo format ["GVF 193 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0193"
call gvStep
logInfo format ["GVF 194 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0194"
call gvStep
logInfo format ["GVF 195 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0195"
call gvStep
logInfo format ["GVF 196 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0196"
call gvStep
logInfo format ["GVF 197 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0197"
call gvStep
logInfo format ["GVF 198 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0198"
call gvStep
logInfo format ["GVF 199 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0199"
call gvStep
logInfo format ["GVF 200 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0200"
call gvStep
logInfo format ["GVF 201 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0201"
call gvStep
logInfo format ["GVF 202 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0202"
call gvStep
logInfo format ["GVF 203 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0203"
call gvStep
logInfo format ["GVF 204 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0204"
call gvStep
logInfo format ["GVF 205 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0205"
call gvStep
logInfo format ["GVF 206 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0206"
call gvStep
logInfo format ["GVF 207 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0207"
call gvStep
logInfo format ["GVF 208 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0208"
call gvStep
logInfo format ["GVF 209 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0209"
call gvStep
logInfo format ["GVF 210 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0210"
call gvStep
logInfo format ["GVF 211 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0211"
call gvStep
logInfo format ["GVF 212 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0212"
call gvStep
logInfo format ["GVF 213 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0213"
call gvStep
logInfo format ["GVF 214 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0214"
call gvStep
logInfo format ["GVF 215 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0215"
call gvStep
logInfo format ["GVF 216 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0216"
call gvStep
logInfo format ["GVF 217 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0217"
call gvStep
logInfo format ["GVF 218 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0218"
call gvStep
logInfo format ["GVF 219 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0219"
call gvStep
logInfo format ["GVF 220 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0220"
call gvStep
logInfo format ["GVF 221 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0221"
call gvStep
logInfo format ["GVF 222 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0222"
call gvStep
logInfo format ["GVF 223 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0223"
call gvStep
logInfo format ["GVF 224 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0224"
call gvStep
logInfo format ["GVF 225 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0225"
call gvStep
logInfo format ["GVF 226 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0226"
call gvStep
logInfo format ["GVF 227 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0227"
call gvStep
logInfo format ["GVF 228 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0228"
call gvStep
logInfo format ["GVF 229 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0229"
call gvStep
logInfo format ["GVF 230 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0230"
call gvStep
logInfo format ["GVF 231 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0231"
call gvStep
logInfo format ["GVF 232 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0232"
call gvStep
logInfo format ["GVF 233 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0233"
call gvStep
logInfo format ["GVF 234 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0234"
call gvStep
logInfo format ["GVF 235 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0235"
call gvStep
logInfo format ["GVF 236 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0236"
call gvStep
logInfo format ["GVF 237 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0237"
call gvStep
logInfo format ["GVF 238 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0238"
call gvStep
logInfo format ["GVF 239 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0239"
call gvStep
logInfo format ["GVF 240 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0240"
call gvStep
logInfo format ["GVF 241 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0241"
call gvStep
logInfo format ["GVF 242 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0242"
call gvStep
logInfo format ["GVF 243 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0243"
call gvStep
logInfo format ["GVF 244 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0244"
call gvStep
logInfo format ["GVF 245 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0245"
call gvStep
logInfo format ["GVF 246 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0246"
call gvStep
logInfo format ["GVF 247 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0247"
call gvStep
logInfo format ["GVF 248 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0248"
call gvStep
logInfo format ["GVF 249 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0249"
call gvStep
logInfo format ["GVF 250 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0250"
call gvStep
logInfo format ["GVF 251 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0251"
call gvStep
logInfo format ["GVF 252 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0252"
call gvStep
logInfo format ["GVF 253 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0253"
call gvStep
logInfo format ["GVF 254 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0254"
call gvStep
logInfo format ["GVF 255 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0255"
call gvStep
logInfo format ["GVF 256 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0256"
call gvStep
logInfo format ["GVF 257 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0257"
call gvStep
logInfo format ["GVF 258 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0258"
call gvStep
logInfo format ["GVF 259 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0259"
call gvStep
logInfo format ["GVF 260 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0260"
call gvStep
logInfo format ["GVF 261 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0261"
call gvStep
logInfo format ["GVF 262 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0262"
call gvStep
logInfo format ["GVF 263 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0263"
call gvStep
logInfo format ["GVF 264 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0264"
call gvStep
logInfo format ["GVF 265 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0265"
call gvStep
logInfo format ["GVF 266 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0266"
call gvStep
logInfo format ["GVF 267 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0267"
call gvStep
logInfo format ["GVF 268 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0268"
call gvStep
logInfo format ["GVF 269 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0269"
call gvStep
logInfo format ["GVF 270 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0270"
call gvStep
logInfo format ["GVF 271 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0271"
call gvStep
logInfo format ["GVF 272 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0272"
call gvStep
logInfo format ["GVF 273 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0273"
call gvStep
logInfo format ["GVF 274 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0274"
call gvStep
logInfo format ["GVF 275 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0275"
call gvStep
logInfo format ["GVF 276 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0276"
call gvStep
logInfo format ["GVF 277 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0277"
call gvStep
logInfo format ["GVF 278 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0278"
call gvStep
logInfo format ["GVF 279 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0279"
call gvStep
logInfo format ["GVF 280 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0280"
call gvStep
logInfo format ["GVF 281 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0281"
call gvStep
logInfo format ["GVF 282 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0282"
call gvStep
logInfo format ["GVF 283 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0283"
call gvStep
logInfo format ["GVF 284 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0284"
call gvStep
logInfo format ["GVF 285 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0285"
call gvStep
logInfo format ["GVF 286 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0286"
call gvStep
logInfo format ["GVF 287 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0287"
call gvStep
logInfo format ["GVF 288 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0288"
call gvStep
logInfo format ["GVF 289 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0289"
call gvStep
logInfo format ["GVF 290 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0290"
call gvStep
logInfo format ["GVF 291 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0291"
call gvStep
logInfo format ["GVF 292 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0292"
call gvStep
logInfo format ["GVF 293 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0293"
call gvStep
logInfo format ["GVF 294 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0294"
call gvStep
logInfo format ["GVF 295 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0295"
call gvStep
logInfo format ["GVF 296 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0296"
call gvStep
logInfo format ["GVF 297 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0297"
call gvStep
logInfo format ["GVF 298 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0298"
call gvStep
logInfo format ["GVF 299 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0299"
call gvStep
logInfo format ["GVF 300 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0300"
call gvStep
logInfo format ["GVF 301 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0301"
call gvStep
logInfo format ["GVF 302 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0302"
call gvStep
logInfo format ["GVF 303 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0303"
call gvStep
logInfo format ["GVF 304 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0304"
call gvStep
logInfo format ["GVF 305 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0305"
call gvStep
logInfo format ["GVF 306 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0306"
call gvStep
logInfo format ["GVF 307 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0307"
call gvStep
logInfo format ["GVF 308 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0308"
call gvStep
logInfo format ["GVF 309 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0309"
call gvStep
logInfo format ["GVF 310 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0310"
call gvStep
logInfo format ["GVF 311 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0311"
call gvStep
logInfo format ["GVF 312 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0312"
call gvStep
logInfo format ["GVF 313 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0313"
call gvStep
logInfo format ["GVF 314 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0314"
call gvStep
logInfo format ["GVF 315 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0315"
call gvStep
logInfo format ["GVF 316 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0316"
call gvStep
logInfo format ["GVF 317 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0317"
call gvStep
logInfo format ["GVF 318 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0318"
call gvStep
logInfo format ["GVF 319 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0319"
call gvStep
logInfo format ["GVF 320 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0320"
call gvStep
logInfo format ["GVF 321 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0321"
call gvStep
logInfo format ["GVF 322 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0322"
call gvStep
logInfo format ["GVF 323 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0323"
call gvStep
logInfo format ["GVF 324 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0324"
call gvStep
logInfo format ["GVF 325 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0325"
call gvStep
logInfo format ["GVF 326 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0326"
call gvStep
logInfo format ["GVF 327 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0327"
call gvStep
logInfo format ["GVF 328 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0328"
call gvStep
logInfo format ["GVF 329 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0329"
call gvStep
logInfo format ["GVF 330 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0330"
call gvStep
logInfo format ["GVF 331 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0331"
call gvStep
logInfo format ["GVF 332 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0332"
call gvStep
logInfo format ["GVF 333 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0333"
call gvStep
logInfo format ["GVF 334 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0334"
call gvStep
logInfo format ["GVF 335 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0335"
call gvStep
logInfo format ["GVF 336 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0336"
call gvStep
logInfo format ["GVF 337 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0337"
call gvStep
logInfo format ["GVF 338 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0338"
call gvStep
logInfo format ["GVF 339 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0339"
call gvStep
logInfo format ["GVF 340 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0340"
call gvStep
logInfo format ["GVF 341 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0341"
call gvStep
logInfo format ["GVF 342 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0342"
call gvStep
logInfo format ["GVF 343 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0343"
call gvStep
logInfo format ["GVF 344 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0344"
call gvStep
logInfo format ["GVF 345 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0345"
call gvStep
logInfo format ["GVF 346 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0346"
call gvStep
logInfo format ["GVF 347 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0347"
call gvStep
logInfo format ["GVF 348 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0348"
call gvStep
logInfo format ["GVF 349 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0349"
call gvStep
logInfo format ["GVF 350 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0350"
call gvStep
logInfo format ["GVF 351 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0351"
call gvStep
logInfo format ["GVF 352 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0352"
call gvStep
logInfo format ["GVF 353 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0353"
call gvStep
logInfo format ["GVF 354 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0354"
call gvStep
logInfo format ["GVF 355 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0355"
call gvStep
logInfo format ["GVF 356 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0356"
call gvStep
logInfo format ["GVF 357 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0357"
call gvStep
logInfo format ["GVF 358 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0358"
call gvStep
logInfo format ["GVF 359 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0359"
call gvStep
logInfo format ["GVF 360 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0360"
call gvStep
logInfo format ["GVF 361 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0361"
call gvStep
logInfo format ["GVF 362 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0362"
call gvStep
logInfo format ["GVF 363 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0363"
call gvStep
logInfo format ["GVF 364 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0364"
call gvStep
logInfo format ["GVF 365 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0365"
call gvStep
logInfo format ["GVF 366 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0366"
call gvStep
logInfo format ["GVF 367 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0367"
call gvStep
logInfo format ["GVF 368 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0368"
call gvStep
logInfo format ["GVF 369 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0369"
call gvStep
logInfo format ["GVF 370 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0370"
call gvStep
logInfo format ["GVF 371 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0371"
call gvStep
logInfo format ["GVF 372 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0372"
call gvStep
logInfo format ["GVF 373 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0373"
call gvStep
logInfo format ["GVF 374 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0374"
call gvStep
logInfo format ["GVF 375 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0375"
call gvStep
logInfo format ["GVF 376 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0376"
call gvStep
logInfo format ["GVF 377 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0377"
call gvStep
logInfo format ["GVF 378 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0378"
call gvStep
logInfo format ["GVF 379 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0379"
call gvStep
logInfo format ["GVF 380 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0380"
call gvStep
logInfo format ["GVF 381 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0381"
call gvStep
logInfo format ["GVF 382 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0382"
call gvStep
logInfo format ["GVF 383 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0383"
call gvStep
logInfo format ["GVF 384 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0384"
call gvStep
logInfo format ["GVF 385 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0385"
call gvStep
logInfo format ["GVF 386 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0386"
call gvStep
logInfo format ["GVF 387 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0387"
call gvStep
logInfo format ["GVF 388 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0388"
call gvStep
logInfo format ["GVF 389 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0389"
call gvStep
logInfo format ["GVF 390 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0390"
call gvStep
logInfo format ["GVF 391 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0391"
call gvStep
logInfo format ["GVF 392 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0392"
call gvStep
logInfo format ["GVF 393 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0393"
call gvStep
logInfo format ["GVF 394 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0394"
call gvStep
logInfo format ["GVF 395 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0395"
call gvStep
logInfo format ["GVF 396 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0396"
call gvStep
logInfo format ["GVF 397 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0397"
call gvStep
logInfo format ["GVF 398 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0398"
call gvStep
logInfo format ["GVF 399 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_deathPhase, "dead", getMove kaiju, "none", 0, []]
triScreenshot "f0399"
call { gvNop = 0; setAccTime 1 }
logInfo format ["GV clock: top-ups %1", gvTopUps]
triSimUntil { (KJ_deathPhase == "body") || (time > gvT0 + 80) }
triSimFrames 30
triSetView ([100, 85, 4, 12, 0] call gvView)
triSimFrames 6
triScreenshot "z00_lying_100_85"
triSetView ([125, 90, 4, 12, 0] call gvView)
triSimFrames 6
triScreenshot "z01_lying_125_90"
triSetView ([235, 80, 3, 12, 0] call gvView)
triSimFrames 6
triScreenshot "z02_lying_235_80"
triSetView ([240, 110, 6, 10, 0] call gvView)
triSimFrames 6
triScreenshot "z03_lying_240_110"
triSetView ([60, 90, 4, 12, 0] call gvView)
triSimFrames 6
triScreenshot "z04_lying_60_90"
triSetView ([200, 90, 6, 10, 0] call gvView)
triSimFrames 6
triScreenshot "z05_lying_200_90"
triSetView ([170, 75, 3, 10, 0] call gvView)
triSimFrames 6
triScreenshot "z06_lying_170_75"
triSetView ([kjgAt select 0, gvG0 + 140, (kjgAt select 1) - 30, 0, -140, 30])
triSimFrames 6
triScreenshot "z90_above"
logInfo format ["GV body: phase %1, log %2, pos %3 asl %4, bodywatch %5 %6 %7", KJ_deathPhase, KJ_deathLog, getPos kaiju, getPosASL kaiju, KJBW_jumps, KJBW_rise, KJBW_dip]
logInfo "GV END"
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
