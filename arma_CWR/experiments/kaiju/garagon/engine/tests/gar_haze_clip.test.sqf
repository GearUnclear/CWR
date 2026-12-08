// ============================================================================
//  [garagon haze] Garagon's glow 7 fins with and without the glow's blue haze. Written by
//  gen_haze_tests.py; edit that, not this. One GARG7 RESULT line at the end.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
setDate [1985, 6, 10, 18, 27]
0 setOvercast 0
0 setFog 0
setViewDistance 2500
showCinemaBorder false
triEnableShadows
kgC = createCenter civilian
kgG = createGroup civilian
kgAt = [4836.6, 4092.0, 0]
kgFails = []
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARG7 CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARG7 ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4940, 4070, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.75
kgCam camCommit 0
kgProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kgGnd = { kgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kgProbe) select 2 }
kgViewOn = { private ["_c", "_f", "_g0"]; _c = _this select 0; _f = kjPoint [kg, _this select 1]; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); [_c select 0, _g0, _c select 1, (_f select 0) - (_c select 0), (_f select 2) - _g0, (_f select 1) - (_c select 1)] }
// glow 7's spine light (kjxins.sqs KJG_SPINE_LIGHT), following the strongest band
kgSpine = { private ["_b"]; _b = _this; if (_b > 1.5) then { _b = 1.5 }; if (kg7) then { if (_b > 0.02) then { kjLight [kg, "spine", [0, -16, 20], [0.12, 0.45, 1.1], 0.35 * _b] } else { kjLight [kg, "spine", [0, 0, 0], [0, 0, 0], 0] } } }
kgAll = { private ["_s"]; _s = _this; { kjGlowSel [kg, _x, _s, 0] } forEach kgBands; _s call kgSpine }
kgSet7 = { private ["_i", "_m"]; _i = 0; _m = 0; { kjGlowSel [kg, _x, _this select _i, 0]; if ((_this select _i) > _m) then { _m = _this select _i }; _i = _i + 1 } forEach kgBands; _m call kgSpine }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }

kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir 181.2; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
if (true) then { kjSet [kg, "glowLook", 3]; kjSet [kg, "glowTex", 0.9]; kjSet [kg, "glowFacet", 0.25]; kjSet [kg, "glowGain", 1.2]; kjSet [kg, "glowCore", 0.6]; kjSet [kg, "glowEdge", 0.35]; kjSet [kg, "glowHotCore", 0.7]; kjSet [kg, "glowStone", 0.35]; kjSet [kg, "finLight", 1.0]; kjSet [kg, "finReach", 5]; kjSet [kg, "lightFlare", 0] }
kg7 = false
kg7 = kjSet [kg, "glowLight", 0]
if (kg7) then { kjSet [kg, "glowLight", 4]; kjSet [kg, "glowColR", 0.12]; kjSet [kg, "glowColG", 0.42]; kjSet [kg, "glowColB", 1]; kjSet [kg, "glowHotR", 0.18]; kjSet [kg, "glowHotG", 0.5]; kjSet [kg, "glowHotB", 1]; kjSet [kg, "glowHotCore", 0.3]; kjSet [kg, "finLight", 3]; kjSet [kg, "finReach", 8]; kjSet [kg, "glowFacet", 0]; kjSet [kg, "glowEdge", 0.75]; kjSet [kg, "glowStone", 0.1] }
logInfo format ["GARG7 glow 7 %1: glowLight %2 finLight %3 finReach %4 gain %5", kg7, kjGet [kg, "glowLight"], kjGet [kg, "finLight"], kjGet [kg, "finReach"], kjGet [kg, "glowGain"]]
triSetView ([[4866.6, 4122.0, 20], [0, -6, 22]] call kgViewOn)
triSimFrames 30
triScreenshot "00_warmup_discard"
[({ _x > 0 } count (call kgVerts)) == 7, "every band is on the model"] call kgChk
kgH = false
if (kg7) then { kgH = kjSet [kg, "glowHaze", 1] }
[kgH, "the binary has glowHaze (the kaiju glow haze)"] call kgChk
logInfo format ["GARH haze %1: glowHaze %2", kgH, kjGet [kg, "glowHaze"]]
if (kgH) then { kjSet [kg, "glowHaze", 1] }
// ---- dusk burn clip, view B, 6 s at 30 fps, game time frozen ----
setAccTime 1
setDate [1985, 6, 10, 18, 27]
call kgHold
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
triSetView ([[4866.6, 4122.0, 20], [0, -6, 22]] call kgViewOn)
triSimFrames 20
if (true) then { [1.15, 1.252, 1.151, 1.103, 1.122, 1.13, 1.221] call kgSet7 }
triSimFrames 90
if (true) then { [1.15, 1.252, 1.151, 1.103, 1.122, 1.13, 1.221] call kgSet7 }
triSimFrames 2
triScreenshot "clip_000"
if (true) then { [1.199, 1.235, 1.123, 1.112, 1.118, 1.148, 1.242] call kgSet7 }
triSimFrames 2
triScreenshot "clip_001"
if (true) then { [1.234, 1.203, 1.11, 1.119, 1.114, 1.178, 1.244] call kgSet7 }
triSimFrames 2
triScreenshot "clip_002"
if (true) then { [1.249, 1.167, 1.109, 1.119, 1.117, 1.212, 1.224] call kgSet7 }
triSimFrames 2
triScreenshot "clip_003"
if (true) then { [1.243, 1.138, 1.116, 1.113, 1.133, 1.24, 1.184] call kgSet7 }
triSimFrames 2
triScreenshot "clip_004"
if (true) then { [1.225, 1.122, 1.121, 1.105, 1.163, 1.251, 1.134] call kgSet7 }
triSimFrames 2
triScreenshot "clip_005"
if (true) then { [1.21, 1.12, 1.119, 1.105, 1.2, 1.238, 1.087] call kgSet7 }
triSimFrames 2
triScreenshot "clip_006"
if (true) then { [1.218, 1.126, 1.11, 1.118, 1.234, 1.204, 1.057] call kgSet7 }
triSimFrames 2
triScreenshot "clip_007"
if (true) then { [1.266, 1.138, 1.1, 1.146, 1.253, 1.156, 1.049] call kgSet7 }
triSimFrames 2
triScreenshot "clip_008"
if (true) then { [1.353, 1.156, 1.096, 1.185, 1.249, 1.107, 1.064] call kgSet7 }
triSimFrames 2
triScreenshot "clip_009"
if (true) then { [1.46, 1.189, 1.109, 1.224, 1.222, 1.07, 1.094] call kgSet7 }
triSimFrames 2
triScreenshot "clip_010"
if (true) then { [1.548, 1.248, 1.146, 1.251, 1.178, 1.054, 1.129] call kgSet7 }
triSimFrames 2
triScreenshot "clip_011"
if (true) then { [1.577, 1.337, 1.211, 1.259, 1.128, 1.061, 1.157] call kgSet7 }
triSimFrames 2
triScreenshot "clip_012"
if (true) then { [1.53, 1.445, 1.304, 1.245, 1.086, 1.084, 1.173] call kgSet7 }
triSimFrames 2
triScreenshot "clip_013"
if (true) then { [1.426, 1.542, 1.419, 1.221, 1.064, 1.115, 1.177] call kgSet7 }
triSimFrames 2
triScreenshot "clip_014"
if (true) then { [1.306, 1.596, 1.537, 1.203, 1.064, 1.143, 1.174] call kgSet7 }
triSimFrames 2
triScreenshot "clip_015"
if (true) then { [1.209, 1.592, 1.628, 1.216, 1.088, 1.161, 1.173] call kgSet7 }
triSimFrames 2
triScreenshot "clip_016"
if (true) then { [1.159, 1.537, 1.658, 1.274, 1.132, 1.168, 1.177] call kgSet7 }
triSimFrames 2
triScreenshot "clip_017"
if (true) then { [1.156, 1.456, 1.613, 1.37, 1.196, 1.17, 1.19] call kgSet7 }
triSimFrames 2
triScreenshot "clip_018"
if (true) then { [1.184, 1.368, 1.503, 1.474, 1.279, 1.178, 1.206] call kgSet7 }
triSimFrames 2
triScreenshot "clip_019"
if (true) then { [1.222, 1.286, 1.368, 1.545, 1.38, 1.206, 1.219] call kgSet7 }
triSimFrames 2
triScreenshot "clip_020"
if (true) then { [1.251, 1.213, 1.248, 1.551, 1.486, 1.264, 1.221] call kgSet7 }
triSimFrames 2
triScreenshot "clip_021"
if (true) then { [1.26, 1.153, 1.171, 1.493, 1.573, 1.357, 1.212] call kgSet7 }
triSimFrames 2
triScreenshot "clip_022"
if (true) then { [1.244, 1.109, 1.136, 1.396, 1.612, 1.473, 1.201] call kgSet7 }
triSimFrames 2
triScreenshot "clip_023"
if (true) then { [1.209, 1.085, 1.13, 1.298, 1.595, 1.581, 1.206] call kgSet7 }
triSimFrames 2
triScreenshot "clip_024"
if (true) then { [1.165, 1.081, 1.135, 1.225, 1.531, 1.642, 1.245] call kgSet7 }
triSimFrames 2
triScreenshot "clip_025"
if (true) then { [1.125, 1.092, 1.138, 1.187, 1.447, 1.626, 1.322] call kgSet7 }
triSimFrames 2
triScreenshot "clip_026"
if (true) then { [1.098, 1.108, 1.137, 1.182, 1.364, 1.531, 1.421] call kgSet7 }
triSimFrames 2
triScreenshot "clip_027"
if (true) then { [1.089, 1.122, 1.135, 1.198, 1.291, 1.39, 1.506] call kgSet7 }
triSimFrames 2
triScreenshot "clip_028"
if (true) then { [1.094, 1.128, 1.14, 1.221, 1.225, 1.251, 1.546] call kgSet7 }
triSimFrames 2
triScreenshot "clip_029"
if (true) then { [1.107, 1.127, 1.156, 1.238, 1.164, 1.152, 1.528] call kgSet7 }
triSimFrames 2
triScreenshot "clip_030"
if (true) then { [1.118, 1.125, 1.183, 1.237, 1.108, 1.108, 1.466] call kgSet7 }
triSimFrames 2
triScreenshot "clip_031"
if (true) then { [1.123, 1.128, 1.213, 1.215, 1.065, 1.109, 1.385] call kgSet7 }
triSimFrames 2
triScreenshot "clip_032"
if (true) then { [1.12, 1.143, 1.237, 1.175, 1.044, 1.138, 1.31] call kgSet7 }
triSimFrames 2
triScreenshot "clip_033"
if (true) then { [1.116, 1.169, 1.245, 1.125, 1.048, 1.172, 1.25] call kgSet7 }
triSimFrames 2
triScreenshot "clip_034"
if (true) then { [1.116, 1.203, 1.231, 1.08, 1.074, 1.197, 1.209] call kgSet7 }
triSimFrames 2
triScreenshot "clip_035"
if (true) then { [1.128, 1.233, 1.196, 1.051, 1.112, 1.207, 1.185] call kgSet7 }
triSimFrames 2
triScreenshot "clip_036"
if (true) then { [1.154, 1.25, 1.147, 1.046, 1.152, 1.203, 1.176] call kgSet7 }
triSimFrames 2
triScreenshot "clip_037"
if (true) then { [1.19, 1.244, 1.099, 1.064, 1.181, 1.192, 1.177] call kgSet7 }
triSimFrames 2
triScreenshot "clip_038"
if (true) then { [1.225, 1.215, 1.063, 1.097, 1.196, 1.182, 1.18] call kgSet7 }
triSimFrames 2
triScreenshot "clip_039"
if (true) then { [1.249, 1.17, 1.049, 1.135, 1.197, 1.179, 1.177] call kgSet7 }
triSimFrames 2
triScreenshot "clip_040"
if (true) then { [1.253, 1.12, 1.058, 1.166, 1.189, 1.183, 1.162] call kgSet7 }
triSimFrames 2
triScreenshot "clip_041"
if (true) then { [1.233, 1.078, 1.085, 1.184, 1.182, 1.189, 1.135] call kgSet7 }
triSimFrames 2
triScreenshot "clip_042"
if (true) then { [1.194, 1.056, 1.119, 1.188, 1.18, 1.189, 1.1] call kgSet7 }
triSimFrames 2
triScreenshot "clip_043"
if (true) then { [1.152, 1.056, 1.15, 1.184, 1.186, 1.177, 1.067] call kgSet7 }
triSimFrames 2
triScreenshot "clip_044"
if (true) then { [1.124, 1.077, 1.171, 1.179, 1.195, 1.151, 1.049] call kgSet7 }
triSimFrames 2
triScreenshot "clip_045"
if (true) then { [1.132, 1.111, 1.178, 1.179, 1.2, 1.114, 1.053] call kgSet7 }
triSimFrames 2
triScreenshot "clip_046"
if (true) then { [1.19, 1.15, 1.177, 1.187, 1.191, 1.077, 1.08] call kgSet7 }
triSimFrames 2
triScreenshot "clip_047"
if (true) then { [1.296, 1.193, 1.175, 1.2, 1.168, 1.051, 1.125] call kgSet7 }
triSimFrames 2
triScreenshot "clip_048"
if (true) then { [1.427, 1.246, 1.181, 1.208, 1.131, 1.045, 1.175] call kgSet7 }
triSimFrames 2
triScreenshot "clip_049"
if (true) then { [1.541, 1.319, 1.203, 1.206, 1.09, 1.064, 1.217] call kgSet7 }
triSimFrames 2
triScreenshot "clip_050"
if (true) then { [1.595, 1.417, 1.245, 1.187, 1.057, 1.104, 1.241] call kgSet7 }
triSimFrames 2
triScreenshot "clip_051"
if (true) then { [1.572, 1.524, 1.309, 1.157, 1.042, 1.153, 1.242] call kgSet7 }
triSimFrames 2
triScreenshot "clip_052"
if (true) then { [1.488, 1.612, 1.391, 1.128, 1.053, 1.199, 1.224] call kgSet7 }
triSimFrames 2
triScreenshot "clip_053"
if (true) then { [1.381, 1.647, 1.479, 1.12, 1.088, 1.229, 1.196] call kgSet7 }
triSimFrames 2
triScreenshot "clip_054"
if (true) then { [1.291, 1.616, 1.547, 1.155, 1.141, 1.239, 1.167] call kgSet7 }
triSimFrames 2
triScreenshot "clip_055"
if (true) then { [1.238, 1.53, 1.566, 1.243, 1.206, 1.229, 1.147] call kgSet7 }
triSimFrames 2
triScreenshot "clip_056"
if (true) then { [1.222, 1.416, 1.522, 1.373, 1.28, 1.209, 1.138] call kgSet7 }
triSimFrames 2
triScreenshot "clip_057"
if (true) then { [1.227, 1.3, 1.428, 1.509, 1.362, 1.192, 1.138] call kgSet7 }
triSimFrames 2
triScreenshot "clip_058"
if (true) then { [1.234, 1.199, 1.318, 1.606, 1.452, 1.194, 1.14] call kgSet7 }
triSimFrames 2
triScreenshot "clip_059"
if (true) then { [1.23, 1.12, 1.231, 1.628, 1.541, 1.228, 1.14] call kgSet7 }
triSimFrames 2
triScreenshot "clip_060"
if (true) then { [1.207, 1.067, 1.186, 1.576, 1.604, 1.3, 1.138] call kgSet7 }
triSimFrames 2
triScreenshot "clip_061"
if (true) then { [1.166, 1.044, 1.181, 1.475, 1.619, 1.399, 1.145] call kgSet7 }
triSimFrames 2
triScreenshot "clip_062"
if (true) then { [1.118, 1.048, 1.196, 1.364, 1.576, 1.499, 1.176] call kgSet7 }
triSimFrames 2
triScreenshot "clip_063"
if (true) then { [1.074, 1.077, 1.213, 1.272, 1.488, 1.561, 1.246] call kgSet7 }
triSimFrames 2
triScreenshot "clip_064"
if (true) then { [1.047, 1.118, 1.218, 1.212, 1.383, 1.555, 1.357] call kgSet7 }
triSimFrames 2
triScreenshot "clip_065"
if (true) then { [1.044, 1.16, 1.211, 1.181, 1.285, 1.482, 1.485] call kgSet7 }
triSimFrames 2
triScreenshot "clip_066"
if (true) then { [1.064, 1.192, 1.196, 1.171, 1.206, 1.371, 1.591] call kgSet7 }
triSimFrames 2
triScreenshot "clip_067"
if (true) then { [1.101, 1.207, 1.182, 1.17, 1.145, 1.266, 1.639] call kgSet7 }
triSimFrames 2
triScreenshot "clip_068"
if (true) then { [1.142, 1.206, 1.174, 1.166, 1.099, 1.2, 1.615] call kgSet7 }
triSimFrames 2
triScreenshot "clip_069"
if (true) then { [1.175, 1.196, 1.175, 1.153, 1.069, 1.182, 1.535] call kgSet7 }
triSimFrames 2
triScreenshot "clip_070"
if (true) then { [1.194, 1.184, 1.178, 1.129, 1.059, 1.199, 1.428] call kgSet7 }
triSimFrames 2
triScreenshot "clip_071"
if (true) then { [1.198, 1.179, 1.178, 1.097, 1.072, 1.23, 1.321] call kgSet7 }
triSimFrames 2
triScreenshot "clip_072"
if (true) then { [1.192, 1.18, 1.167, 1.069, 1.107, 1.253, 1.23] call kgSet7 }
triSimFrames 2
triScreenshot "clip_073"
if (true) then { [1.184, 1.186, 1.143, 1.053, 1.155, 1.256, 1.163] call kgSet7 }
triSimFrames 2
triScreenshot "clip_074"
if (true) then { [1.18, 1.189, 1.11, 1.059, 1.204, 1.238, 1.12] call kgSet7 }
triSimFrames 2
triScreenshot "clip_075"
if (true) then { [1.184, 1.181, 1.076, 1.088, 1.24, 1.203, 1.1] call kgSet7 }
triSimFrames 2
triScreenshot "clip_076"
if (true) then { [1.192, 1.159, 1.053, 1.133, 1.254, 1.163, 1.098] call kgSet7 }
triSimFrames 2
triScreenshot "clip_077"
if (true) then { [1.198, 1.125, 1.05, 1.183, 1.244, 1.13, 1.107] call kgSet7 }
triSimFrames 2
triScreenshot "clip_078"
if (true) then { [1.194, 1.087, 1.071, 1.225, 1.216, 1.111, 1.116] call kgSet7 }
triSimFrames 2
triScreenshot "clip_079"
if (true) then { [1.175, 1.056, 1.111, 1.247, 1.179, 1.106, 1.12] call kgSet7 }
triSimFrames 2
triScreenshot "clip_080"
if (true) then { [1.143, 1.045, 1.161, 1.247, 1.146, 1.111, 1.117] call kgSet7 }
triSimFrames 2
triScreenshot "clip_081"
if (true) then { [1.104, 1.057, 1.207, 1.226, 1.124, 1.118, 1.11] call kgSet7 }
triSimFrames 2
triScreenshot "clip_082"
if (true) then { [1.075, 1.092, 1.237, 1.193, 1.116, 1.12, 1.106] call kgSet7 }
triSimFrames 2
triScreenshot "clip_083"
if (true) then { [1.072, 1.14, 1.245, 1.161, 1.118, 1.115, 1.114] call kgSet7 }
triSimFrames 2
triScreenshot "clip_084"
if (true) then { [1.112, 1.192, 1.231, 1.138, 1.122, 1.105, 1.136] call kgSet7 }
triSimFrames 2
triScreenshot "clip_085"
if (true) then { [1.205, 1.237, 1.205, 1.127, 1.123, 1.097, 1.171] call kgSet7 }
triSimFrames 2
triScreenshot "clip_086"
if (true) then { [1.342, 1.274, 1.176, 1.126, 1.116, 1.101, 1.21] call kgSet7 }
triSimFrames 2
triScreenshot "clip_087"
if (true) then { [1.497, 1.312, 1.157, 1.129, 1.103, 1.119, 1.243] call kgSet7 }
triSimFrames 2
triScreenshot "clip_088"
if (true) then { [1.623, 1.364, 1.156, 1.129, 1.091, 1.153, 1.257] call kgSet7 }
triSimFrames 2
triScreenshot "clip_089"
if (true) then { [1.679, 1.437, 1.18, 1.121, 1.089, 1.195, 1.246] call kgSet7 }
triSimFrames 2
triScreenshot "clip_090"
if (true) then { [1.648, 1.518, 1.232, 1.111, 1.103, 1.233, 1.214] call kgSet7 }
triSimFrames 2
triScreenshot "clip_091"
if (true) then { [1.547, 1.581, 1.31, 1.109, 1.135, 1.256, 1.167] call kgSet7 }
triSimFrames 2
triScreenshot "clip_092"
if (true) then { [1.419, 1.594, 1.403, 1.133, 1.18, 1.255, 1.118] call kgSet7 }
triSimFrames 2
triScreenshot "clip_093"
if (true) then { [1.304, 1.546, 1.485, 1.2, 1.23, 1.23, 1.082] call kgSet7 }
triSimFrames 2
triScreenshot "clip_094"
if (true) then { [1.226, 1.449, 1.528, 1.315, 1.279, 1.189, 1.065] call kgSet7 }
triSimFrames 2
triScreenshot "clip_095"
if (true) then { [1.184, 1.333, 1.515, 1.462, 1.325, 1.144, 1.068] call kgSet7 }
triSimFrames 2
triScreenshot "clip_096"
if (true) then { [1.168, 1.226, 1.454, 1.602, 1.374, 1.112, 1.088] call kgSet7 }
triSimFrames 2
triScreenshot "clip_097"
if (true) then { [1.159, 1.144, 1.375, 1.689, 1.431, 1.11, 1.114] call kgSet7 }
triSimFrames 2
triScreenshot "clip_098"
if (true) then { [1.146, 1.092, 1.311, 1.69, 1.491, 1.15, 1.139] call kgSet7 }
triSimFrames 2
triScreenshot "clip_099"
if (true) then { [1.124, 1.073, 1.279, 1.608, 1.534, 1.236, 1.163] call kgSet7 }
triSimFrames 2
triScreenshot "clip_100"
if (true) then { [1.097, 1.083, 1.271, 1.474, 1.538, 1.356, 1.192] call kgSet7 }
triSimFrames 2
triScreenshot "clip_101"
if (true) then { [1.071, 1.116, 1.272, 1.332, 1.495, 1.48, 1.242] call kgSet7 }
triSimFrames 2
triScreenshot "clip_102"
if (true) then { [1.059, 1.163, 1.263, 1.216, 1.415, 1.567, 1.326] call kgSet7 }
triSimFrames 2
triScreenshot "clip_103"
if (true) then { [1.067, 1.211, 1.238, 1.139, 1.326, 1.587, 1.44] call kgSet7 }
triSimFrames 2
triScreenshot "clip_104"
if (true) then { [1.096, 1.245, 1.199, 1.101, 1.249, 1.537, 1.562] call kgSet7 }
triSimFrames 2
triScreenshot "clip_105"
if (true) then { [1.141, 1.257, 1.156, 1.093, 1.194, 1.444, 1.651] call kgSet7 }
triSimFrames 2
triScreenshot "clip_106"
if (true) then { [1.191, 1.245, 1.121, 1.102, 1.158, 1.35, 1.672] call kgSet7 }
triSimFrames 2
triScreenshot "clip_107"
if (true) then { [1.232, 1.213, 1.1, 1.115, 1.138, 1.285, 1.616] call kgSet7 }
triSimFrames 2
triScreenshot "clip_108"
if (true) then { [1.253, 1.174, 1.096, 1.123, 1.132, 1.256, 1.502] call kgSet7 }
triSimFrames 2
triScreenshot "clip_109"
if (true) then { [1.249, 1.138, 1.103, 1.124, 1.139, 1.251, 1.365] call kgSet7 }
triSimFrames 2
triScreenshot "clip_110"
if (true) then { [1.225, 1.114, 1.113, 1.12, 1.16, 1.251, 1.237] call kgSet7 }
triSimFrames 2
triScreenshot "clip_111"
if (true) then { [1.19, 1.105, 1.12, 1.117, 1.191, 1.24, 1.138] call kgSet7 }
triSimFrames 2
triScreenshot "clip_112"
if (true) then { [1.154, 1.108, 1.119, 1.124, 1.223, 1.21, 1.076] call kgSet7 }
triSimFrames 2
triScreenshot "clip_113"
if (true) then { [1.128, 1.116, 1.113, 1.145, 1.245, 1.165, 1.05] call kgSet7 }
triSimFrames 2
triScreenshot "clip_114"
if (true) then { [1.116, 1.12, 1.108, 1.177, 1.247, 1.114, 1.056] call kgSet7 }
triSimFrames 2
triScreenshot "clip_115"
if (true) then { [1.116, 1.117, 1.111, 1.213, 1.227, 1.073, 1.084] call kgSet7 }
triSimFrames 2
triScreenshot "clip_116"
if (true) then { [1.12, 1.109, 1.129, 1.242, 1.186, 1.05, 1.122] call kgSet7 }
triSimFrames 2
triScreenshot "clip_117"
if (true) then { [1.123, 1.1, 1.161, 1.253, 1.136, 1.051, 1.157] call kgSet7 }
triSimFrames 2
triScreenshot "clip_118"
if (true) then { [1.119, 1.099, 1.2, 1.241, 1.09, 1.073, 1.181] call kgSet7 }
triSimFrames 2
triScreenshot "clip_119"
if (true) then { [1.108, 1.113, 1.235, 1.206, 1.06, 1.107, 1.19] call kgSet7 }
triSimFrames 2
triScreenshot "clip_120"
if (true) then { [1.098, 1.143, 1.255, 1.158, 1.052, 1.141, 1.188] call kgSet7 }
triSimFrames 2
triScreenshot "clip_121"
if (true) then { [1.099, 1.184, 1.251, 1.11, 1.066, 1.167, 1.182] call kgSet7 }
triSimFrames 2
triScreenshot "clip_122"
if (true) then { [1.126, 1.225, 1.224, 1.073, 1.095, 1.179, 1.179] call kgSet7 }
triSimFrames 2
triScreenshot "clip_123"
if (true) then { [1.19, 1.256, 1.18, 1.057, 1.127, 1.18, 1.183] call kgSet7 }
triSimFrames 2
triScreenshot "clip_124"
if (true) then { [1.296, 1.271, 1.131, 1.063, 1.153, 1.176, 1.194] call kgSet7 }
triSimFrames 2
triScreenshot "clip_125"
if (true) then { [1.434, 1.274, 1.091, 1.086, 1.167, 1.175, 1.204] call kgSet7 }
triSimFrames 2
triScreenshot "clip_126"
if (true) then { [1.575, 1.279, 1.072, 1.115, 1.171, 1.181, 1.205] call kgSet7 }
triSimFrames 2
triScreenshot "clip_127"
if (true) then { [1.676, 1.304, 1.082, 1.14, 1.169, 1.194, 1.192] call kgSet7 }
triSimFrames 2
triScreenshot "clip_128"
if (true) then { [1.7, 1.359, 1.124, 1.158, 1.169, 1.208, 1.162] call kgSet7 }
triSimFrames 2
triScreenshot "clip_129"
if (true) then { [1.635, 1.434, 1.199, 1.168, 1.176, 1.215, 1.121] call kgSet7 }
triSimFrames 2
triScreenshot "clip_130"
if (true) then { [1.504, 1.501, 1.304, 1.181, 1.192, 1.207, 1.079] call kgSet7 }
triSimFrames 2
triScreenshot "clip_131"
if (true) then { [1.353, 1.527, 1.422, 1.214, 1.213, 1.181, 1.049] call kgSet7 }
triSimFrames 2
triScreenshot "clip_132"
if (true) then { [1.225, 1.498, 1.528, 1.28, 1.232, 1.141, 1.041] call kgSet7 }
triSimFrames 2
triScreenshot "clip_133"
if (true) then { [1.144, 1.424, 1.591, 1.385, 1.248, 1.096, 1.058] call kgSet7 }
triSimFrames 2
triScreenshot "clip_134"
if (true) then { [1.109, 1.333, 1.592, 1.512, 1.264, 1.063, 1.095] call kgSet7 }
triSimFrames 2
triScreenshot "clip_135"
if (true) then { [1.106, 1.251, 1.537, 1.625, 1.291, 1.054, 1.142] call kgSet7 }
triSimFrames 2
triScreenshot "clip_136"
if (true) then { [1.117, 1.193, 1.455, 1.678, 1.338, 1.083, 1.188] call kgSet7 }
triSimFrames 2
triScreenshot "clip_137"
if (true) then { [1.127, 1.162, 1.377, 1.646, 1.402, 1.157, 1.222] call kgSet7 }
triSimFrames 2
triScreenshot "clip_138"
if (true) then { [1.132, 1.155, 1.32, 1.536, 1.461, 1.274, 1.244] call kgSet7 }
triSimFrames 2
triScreenshot "clip_139"
if (true) then { [1.13, 1.168, 1.281, 1.385, 1.492, 1.417, 1.263] call kgSet7 }
triSimFrames 2
triScreenshot "clip_140"
if (true) then { [1.129, 1.194, 1.247, 1.24, 1.481, 1.556, 1.296] call kgSet7 }
triSimFrames 2
triScreenshot "clip_141"
if (true) then { [1.135, 1.222, 1.207, 1.132, 1.433, 1.648, 1.357] call kgSet7 }
triSimFrames 2
triScreenshot "clip_142"
if (true) then { [1.153, 1.241, 1.158, 1.077, 1.371, 1.664, 1.447] call kgSet7 }
triSimFrames 2
triScreenshot "clip_143"
if (true) then { [1.182, 1.241, 1.107, 1.068, 1.315, 1.602, 1.543] call kgSet7 }
triSimFrames 2
triScreenshot "clip_144"
if (true) then { [1.214, 1.219, 1.066, 1.091, 1.271, 1.491, 1.607] call kgSet7 }
triSimFrames 2
triScreenshot "clip_145"
if (true) then { [1.24, 1.178, 1.045, 1.129, 1.238, 1.375, 1.607] call kgSet7 }
triSimFrames 2
triScreenshot "clip_146"
if (true) then { [1.249, 1.128, 1.049, 1.166, 1.212, 1.284, 1.536] call kgSet7 }
triSimFrames 2
triScreenshot "clip_147"
if (true) then { [1.234, 1.082, 1.074, 1.192, 1.192, 1.228, 1.416] call kgSet7 }
triSimFrames 2
triScreenshot "clip_148"
if (true) then { [1.199, 1.054, 1.111, 1.201, 1.18, 1.198, 1.284] call kgSet7 }
triSimFrames 2
triScreenshot "clip_149"
if (true) then { [1.15, 1.048, 1.149, 1.197, 1.178, 1.178, 1.173] call kgSet7 }
triSimFrames 2
triScreenshot "clip_150"
if (true) then { [1.101, 1.065, 1.177, 1.188, 1.182, 1.154, 1.102] call kgSet7 }
triSimFrames 2
triScreenshot "clip_151"
if (true) then { [1.066, 1.097, 1.19, 1.181, 1.186, 1.122, 1.073] call kgSet7 }
triSimFrames 2
triScreenshot "clip_152"
if (true) then { [1.051, 1.133, 1.191, 1.181, 1.183, 1.088, 1.082] call kgSet7 }
triSimFrames 2
triScreenshot "clip_153"
if (true) then { [1.06, 1.162, 1.184, 1.187, 1.167, 1.06, 1.118] call kgSet7 }
triSimFrames 2
triScreenshot "clip_154"
if (true) then { [1.086, 1.178, 1.179, 1.195, 1.137, 1.049, 1.167] call kgSet7 }
triSimFrames 2
triScreenshot "clip_155"
if (true) then { [1.118, 1.182, 1.181, 1.195, 1.1, 1.062, 1.213] call kgSet7 }
triSimFrames 2
triScreenshot "clip_156"
if (true) then { [1.147, 1.178, 1.19, 1.182, 1.066, 1.096, 1.243] call kgSet7 }
triSimFrames 2
triScreenshot "clip_157"
if (true) then { [1.165, 1.175, 1.201, 1.154, 1.047, 1.144, 1.251] call kgSet7 }
triSimFrames 2
triScreenshot "clip_158"
if (true) then { [1.172, 1.179, 1.205, 1.115, 1.051, 1.193, 1.236] call kgSet7 }
triSimFrames 2
triScreenshot "clip_159"
if (true) then { [1.173, 1.19, 1.197, 1.076, 1.078, 1.23, 1.206] call kgSet7 }
triSimFrames 2
triScreenshot "clip_160"
if (true) then { [1.179, 1.204, 1.171, 1.049, 1.122, 1.246, 1.171] call kgSet7 }
triSimFrames 2
triScreenshot "clip_161"
if (true) then { [1.201, 1.215, 1.133, 1.044, 1.172, 1.239, 1.143] call kgSet7 }
triSimFrames 2
triScreenshot "clip_162"
if (true) then { [1.252, 1.215, 1.09, 1.062, 1.214, 1.216, 1.127] call kgSet7 }
triSimFrames 2
triScreenshot "clip_163"
if (true) then { [1.335, 1.203, 1.056, 1.101, 1.237, 1.185, 1.123] call kgSet7 }
triSimFrames 2
triScreenshot "clip_164"
if (true) then { [1.444, 1.187, 1.043, 1.15, 1.239, 1.157, 1.126] call kgSet7 }
triSimFrames 2
triScreenshot "clip_165"
if (true) then { [1.552, 1.186, 1.057, 1.195, 1.222, 1.14, 1.127] call kgSet7 }
triSimFrames 2
triScreenshot "clip_166"
if (true) then { [1.623, 1.219, 1.1, 1.226, 1.196, 1.133, 1.123] call kgSet7 }
triSimFrames 2
triScreenshot "clip_167"
if (true) then { [1.622, 1.294, 1.172, 1.237, 1.169, 1.134, 1.11] call kgSet7 }
triSimFrames 2
triScreenshot "clip_168"
if (true) then { [1.543, 1.399, 1.27, 1.232, 1.152, 1.135, 1.094] call kgSet7 }
triSimFrames 2
triScreenshot "clip_169"
if (true) then { [1.412, 1.499, 1.385, 1.225, 1.145, 1.129, 1.083] call kgSet7 }
triSimFrames 2
triScreenshot "clip_170"
if (true) then { [1.275, 1.557, 1.504, 1.233, 1.147, 1.115, 1.085] call kgSet7 }
triSimFrames 2
triScreenshot "clip_171"
if (true) then { [1.171, 1.554, 1.602, 1.274, 1.154, 1.095, 1.105] call kgSet7 }
triSimFrames 2
triScreenshot "clip_172"
if (true) then { [1.121, 1.498, 1.649, 1.354, 1.166, 1.08, 1.142] call kgSet7 }
triSimFrames 2
triScreenshot "clip_173"
if (true) then { [1.119, 1.415, 1.628, 1.459, 1.187, 1.079, 1.188] call kgSet7 }
triSimFrames 2
triScreenshot "clip_174"
if (true) then { [1.145, 1.331, 1.55, 1.553, 1.23, 1.102, 1.23] call kgSet7 }
triSimFrames 2
triScreenshot "clip_175"
if (true) then { [1.178, 1.262, 1.442, 1.596, 1.302, 1.157, 1.257] call kgSet7 }
triSimFrames 2
triScreenshot "clip_176"
if (true) then { [1.203, 1.214, 1.339, 1.563, 1.397, 1.247, 1.264] call kgSet7 }
triSimFrames 2
triScreenshot "clip_177"
if (true) then { [1.211, 1.186, 1.259, 1.462, 1.491, 1.366, 1.253] call kgSet7 }
triSimFrames 2
triScreenshot "clip_178"
if (true) then { [1.206, 1.174, 1.203, 1.332, 1.553, 1.499, 1.239] call kgSet7 }
triSimFrames 2
triScreenshot "clip_179"
0 call kgAll
setAccTime 1
logInfo format ["GARG7 RESULT: %1 checks failed %2", count kgFails, kgFails]
triAssert [(count kgFails) == 0]
triEndTest
