// ============================================================================
//  [garagon] The breath seen from BEHIND him (GearUnclear/CWR#247): his body
//  hides the glow at his mouth, and the lit fins light the grass as a light,
//  not as a flat disc. Everon, 16 June 19:20 (dusk), him at (9466, 1707)
//  firing away from the lens into the village. The game stands still two
//  seconds into the breath and every frame shows that same instant:
//    burn_*       the breath as it is
//    flash_now_*  the ignition flash on top, through the engine's kjDrop
//    flash_old_*  the same flash through plain `drop` (what #247 saw: it is
//                 painted over his head and back)
//    spine_old_*  the spine light with its reach not held: the flat disc
//    v1 low behind him, v2 60 m up behind him, v3 side on
//  Look at the frames: soft checks (KJG lines) cover only the wiring. Quiet: nobody fires.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [9000, 1300, 0]
if (true) then { kjgLit = triSetLighting "remastered"; logInfo format ["KJG lighting %1", kjgLit] }
setDate [1985, 6, 16, 19, 20]
0 setOvercast 0.2
0 setFog 0.09
setViewDistance 2500
showCinemaBorder false
KJR_FLICKER_R = 0
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDGaragon" }
kjgC = createCenter civilian
kjgG = createGroup civilian
kaiju = objNull
kjgAt = [9466, 1707, 0]
KJD_class createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 122; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamIgnoreSpent = true; KJ_beamOverride = { KJ_beamT_spent = 5; KJ_beamT_smokeEvery = 0 }; KJB_SPENT = 5; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJG CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJG ok: %1", _this select 1] } }
kjgProbe = "HeliHEmpty" createVehicle [9000, 1320, 0]
kjgGround = { kjgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kjgProbe) select 2 }
// a view: [x, y, eye above the ground, look-at x, y, height above the ground there]
kjgLook = { private ["_g", "_tg", "_dx", "_dy", "_dz", "_l"]; _g = ([_this select 0, _this select 1] call kjgGround) + (_this select 2); _tg = ([_this select 3, _this select 4] call kjgGround) + (_this select 5); _dx = (_this select 3) - (_this select 0); _dy = (_this select 4) - (_this select 1); _dz = _tg - _g; _l = sqrt (_dx * _dx + _dy * _dy + _dz * _dz); [_this select 0, _g, _this select 1, _dx / _l, _dz / _l, _dy / _l] }
kjgCam = "camera" camCreate [9376, 1734, 30]
kjgCam cameraEffect ["internal", "back"]
if (true) then { kjgCam camSetTarget [9466, 1707, 20]; kjgCam camSetFov 0.6; kjgCam camCommit 0 }
if (true) then { kjgV1 = [9376.4, 1734, 3, 9466, 1707, 24] call kjgLook; kjgV2 = [9335.6, 1800.3, 60, 9520, 1680, 12] call kjgLook; kjgV3 = [9520, 1830, 12, 9500, 1690, 24] call kjgLook }
[KJ_breath == "spine", "data: his breath is the spine breath (kjBreath)"] call kjChk
[KJ_native && ((format ["%1", kjDropVersion]) == "1"), "engine: kjDrop is there"] call kjChk
if (true) then { kjgBad = kjDrop [3, [1, 2]]; kjgBad2 = kjDrop ["3", []] }
[!kjgBad && !kjgBad2, "engine: kjDrop answers false on a malformed argument"] call kjChk
triSetView kjgV1
triSimFrames 8
triScreenshot "00_warmup_discard"

// ---- the breath, frozen two seconds in ------------------------------------------------------------
if (true) then { kjgT = time; KJ_beamPath = [[9659.9, 1598.1], [9704.7, 1572]]; KJ_brainOrder = ["beam", [9659.9, 1598.1]] }
triSimUntil { (KJ_beamPhase == "fire") || (time > kjgT + 90) }
[KJ_beamPhase == "fire", "the breath burns"] call kjChk
kjgT1 = time
triSimUntil { time > kjgT1 + 2 }
[(format ["%1", KJ_beamDropNative]) == "true", "its glow is dropped through kjDrop"] call kjChk
[(KJ_finsSpine > 0.2) && (KJ_finsSpine * 50 < 20), "the fins light the ground, at full strength only short of it"] call kjChk
setAccTime 0
triSetView kjgV1
triWaitFrames 4
triScreenshot "burn_v1"
triSetView kjgV2
triWaitFrames 4
triScreenshot "burn_v2"
triSetView kjgV3
triWaitFrames 4
triScreenshot "burn_v3"

// ---- the ignition flash lit again at this instant (the call fire.sqs makes), capped, then plain -----
if (true) then { kjgM = kaiju call KJ_beam_fnMouth; kjgC0 = kjgM select 0; kjgD0 = kjgM select 1; [[(kjgC0 select 0) + 3 * (kjgD0 select 0), (kjgC0 select 1) + 3 * (kjgD0 select 1), (kjgC0 select 2) + 3 * (kjgD0 select 2)], KJ_beamT_flash select 0, KJ_beamT_flash select 1, KJ_beamT_flash select 2, KJ_beamC_fire, 1, 3] call KJ_beam_fnGlow }
triSetView kjgV1
triWaitFrames 4
triScreenshot "flash_now_v1"
triSetView kjgV3
triWaitFrames 4
triScreenshot "flash_now_v3"
KJ_beamDropNative = false
if (true) then { kjgM = kaiju call KJ_beam_fnMouth; kjgC0 = kjgM select 0; kjgD0 = kjgM select 1; [[(kjgC0 select 0) + 3 * (kjgD0 select 0), (kjgC0 select 1) + 3 * (kjgD0 select 1), (kjgC0 select 2) + 3 * (kjgD0 select 2)], KJ_beamT_flash select 0, KJ_beamT_flash select 1, KJ_beamT_flash select 2, KJ_beamC_fire, 1, 3] call KJ_beam_fnGlow }
triSetView kjgV1
triWaitFrames 4
triScreenshot "flash_old_v1"
triSetView kjgV3
triWaitFrames 4
triScreenshot "flash_old_v3"
KJ_beamDropNative = true

// ---- the old spine light at this instant (its brightness times the fins' strength, not held) -------
if (true) then { kjgS = (KJG_SPINE_LIGHT select 2) * 1.15; kjLight [kaiju, "spine", KJG_SPINE_LIGHT select 0, KJG_SPINE_LIGHT select 1, kjgS] }
triSetView kjgV2
triWaitFrames 4
triScreenshot "spine_old_v2"
setAccTime 1

logInfo format ["KJG RESULT: %1 checks failed: %2", count kjFails, kjFails]
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
