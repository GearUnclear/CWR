// ============================================================================
//  [garagon round 3, DEATH] Scout: candidate views of his death among the houses, the fall at about 10 fps.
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
if (isNil "GV_cam") then { GV_cam = [115, 80, 4, 14, 0] }
if (isNil "GV_cam2") then { GV_cam2 = [295, 80, 4, 14, 0] }
if (isNil "GV_fov") then { GV_fov = 0.7 }
if (isNil "GV_pre") then { GV_pre = 2.0 }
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
KJBW_jumps = []; KJBW_rise = 0; KJBW_dip = 0
triSetView ([115, 80, 4, 14, 0] call gvView)
triSimFrames 6
triScreenshot "a00_standing_115_80"
triSetView ([140, 80, 4, 12, 0] call gvView)
triSimFrames 6
triScreenshot "a01_standing_140_80"
triSetView ([90, 90, 6, 14, 0] call gvView)
triSimFrames 6
triScreenshot "a02_standing_90_90"
triSetView ([160, 110, 8, 10, 0] call gvView)
triSimFrames 6
triScreenshot "a03_standing_160_110"
triSetView ([295, 80, 4, 14, 0] call gvView)
triSimFrames 6
triScreenshot "a04_standing_295_80"
triSetView ([250, 90, 6, 12, 0] call gvView)
triSimFrames 6
triScreenshot "a05_standing_250_90"
triSetView ([200, 100, 8, 8, 0] call gvView)
triSimFrames 6
triScreenshot "a06_standing_200_100"
triSetView ([20, 90, 6, 14, 0] call gvView)
triSimFrames 6
triScreenshot "a07_standing_20_90"
if (true) then { [kaiju, 4] exec "kj\combat\bodywatch.sqs" }
// ---- he dies: the whole death of the combat feature
if (true) then { gvT0 = time; [kaiju] exec "kj\combat\death.sqs" }
triSimUntil { (KJ_deathPhase == "dark") || (time > gvT0 + 40) }
if (true) then { gvTd = time }
triSimUntil { time > gvTd + 1.5 }
logInfo format ["GV dying: phase %1, log %2", KJ_deathPhase, KJ_deathLog]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f000_v1"
logInfo format ["GVS 0 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f001_v2"
logInfo format ["GVS 1 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f002_v1"
logInfo format ["GVS 2 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f003_v2"
logInfo format ["GVS 3 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f004_v1"
logInfo format ["GVS 4 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f005_v2"
logInfo format ["GVS 5 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f006_v1"
logInfo format ["GVS 6 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f007_v2"
logInfo format ["GVS 7 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f008_v1"
logInfo format ["GVS 8 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f009_v2"
logInfo format ["GVS 9 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f010_v1"
logInfo format ["GVS 10 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f011_v2"
logInfo format ["GVS 11 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f012_v1"
logInfo format ["GVS 12 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f013_v2"
logInfo format ["GVS 13 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f014_v1"
logInfo format ["GVS 14 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f015_v2"
logInfo format ["GVS 15 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f016_v1"
logInfo format ["GVS 16 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f017_v2"
logInfo format ["GVS 17 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f018_v1"
logInfo format ["GVS 18 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f019_v2"
logInfo format ["GVS 19 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f020_v1"
logInfo format ["GVS 20 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f021_v2"
logInfo format ["GVS 21 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f022_v1"
logInfo format ["GVS 22 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f023_v2"
logInfo format ["GVS 23 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f024_v1"
logInfo format ["GVS 24 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f025_v2"
logInfo format ["GVS 25 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f026_v1"
logInfo format ["GVS 26 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f027_v2"
logInfo format ["GVS 27 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f028_v1"
logInfo format ["GVS 28 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f029_v2"
logInfo format ["GVS 29 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f030_v1"
logInfo format ["GVS 30 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f031_v2"
logInfo format ["GVS 31 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f032_v1"
logInfo format ["GVS 32 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f033_v2"
logInfo format ["GVS 33 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f034_v1"
logInfo format ["GVS 34 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f035_v2"
logInfo format ["GVS 35 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f036_v1"
logInfo format ["GVS 36 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f037_v2"
logInfo format ["GVS 37 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f038_v1"
logInfo format ["GVS 38 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f039_v2"
logInfo format ["GVS 39 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f040_v1"
logInfo format ["GVS 40 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f041_v2"
logInfo format ["GVS 41 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f042_v1"
logInfo format ["GVS 42 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f043_v2"
logInfo format ["GVS 43 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f044_v1"
logInfo format ["GVS 44 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f045_v2"
logInfo format ["GVS 45 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f046_v1"
logInfo format ["GVS 46 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f047_v2"
logInfo format ["GVS 47 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f048_v1"
logInfo format ["GVS 48 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f049_v2"
logInfo format ["GVS 49 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f050_v1"
logInfo format ["GVS 50 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f051_v2"
logInfo format ["GVS 51 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f052_v1"
logInfo format ["GVS 52 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f053_v2"
logInfo format ["GVS 53 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f054_v1"
logInfo format ["GVS 54 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f055_v2"
logInfo format ["GVS 55 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f056_v1"
logInfo format ["GVS 56 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f057_v2"
logInfo format ["GVS 57 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f058_v1"
logInfo format ["GVS 58 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f059_v2"
logInfo format ["GVS 59 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f060_v1"
logInfo format ["GVS 60 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f061_v2"
logInfo format ["GVS 61 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f062_v1"
logInfo format ["GVS 62 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f063_v2"
logInfo format ["GVS 63 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f064_v1"
logInfo format ["GVS 64 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f065_v2"
logInfo format ["GVS 65 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f066_v1"
logInfo format ["GVS 66 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f067_v2"
logInfo format ["GVS 67 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f068_v1"
logInfo format ["GVS 68 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f069_v2"
logInfo format ["GVS 69 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f070_v1"
logInfo format ["GVS 70 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f071_v2"
logInfo format ["GVS 71 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f072_v1"
logInfo format ["GVS 72 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f073_v2"
logInfo format ["GVS 73 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f074_v1"
logInfo format ["GVS 74 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f075_v2"
logInfo format ["GVS 75 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f076_v1"
logInfo format ["GVS 76 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f077_v2"
logInfo format ["GVS 77 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f078_v1"
logInfo format ["GVS 78 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f079_v2"
logInfo format ["GVS 79 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f080_v1"
logInfo format ["GVS 80 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f081_v2"
logInfo format ["GVS 81 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f082_v1"
logInfo format ["GVS 82 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f083_v2"
logInfo format ["GVS 83 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f084_v1"
logInfo format ["GVS 84 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f085_v2"
logInfo format ["GVS 85 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f086_v1"
logInfo format ["GVS 86 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f087_v2"
logInfo format ["GVS 87 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f088_v1"
logInfo format ["GVS 88 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f089_v2"
logInfo format ["GVS 89 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f090_v1"
logInfo format ["GVS 90 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f091_v2"
logInfo format ["GVS 91 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f092_v1"
logInfo format ["GVS 92 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f093_v2"
logInfo format ["GVS 93 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f094_v1"
logInfo format ["GVS 94 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f095_v2"
logInfo format ["GVS 95 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f096_v1"
logInfo format ["GVS 96 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f097_v2"
logInfo format ["GVS 97 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f098_v1"
logInfo format ["GVS 98 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f099_v2"
logInfo format ["GVS 99 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f100_v1"
logInfo format ["GVS 100 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f101_v2"
logInfo format ["GVS 101 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f102_v1"
logInfo format ["GVS 102 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f103_v2"
logInfo format ["GVS 103 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f104_v1"
logInfo format ["GVS 104 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f105_v2"
logInfo format ["GVS 105 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f106_v1"
logInfo format ["GVS 106 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f107_v2"
logInfo format ["GVS 107 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam call gvView)
triSimFrames 1
triScreenshot "f108_v1"
logInfo format ["GVS 108 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
if (true) then { gvTk = time }
triSimUntil { time > gvTk + 0.1 }
triSetView (GV_cam2 call gvView)
triSimFrames 1
triScreenshot "f109_v2"
logInfo format ["GVS 109 %1 %2 %3 %4", time, KJ_deathPhase, getPosASL kaiju, getMove kaiju]
triSimUntil { (KJ_deathPhase == "body") || (time > gvT0 + 60) }
triSimFrames 60
triSetView ([115, 80, 4, 14, 0] call gvView)
triSimFrames 6
triScreenshot "z00_lying_115_80"
triSetView ([140, 80, 4, 12, 0] call gvView)
triSimFrames 6
triScreenshot "z01_lying_140_80"
triSetView ([90, 90, 6, 14, 0] call gvView)
triSimFrames 6
triScreenshot "z02_lying_90_90"
triSetView ([160, 110, 8, 10, 0] call gvView)
triSimFrames 6
triScreenshot "z03_lying_160_110"
triSetView ([295, 80, 4, 14, 0] call gvView)
triSimFrames 6
triScreenshot "z04_lying_295_80"
triSetView ([250, 90, 6, 12, 0] call gvView)
triSimFrames 6
triScreenshot "z05_lying_250_90"
triSetView ([200, 100, 8, 8, 0] call gvView)
triSimFrames 6
triScreenshot "z06_lying_200_100"
triSetView ([20, 90, 6, 14, 0] call gvView)
triSimFrames 6
triScreenshot "z07_lying_20_90"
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
