"""[garagon] Writes the review clip test gv_clip.test.sqf / .toml (video lane).

    python gen_gvclip.py                    # the v2 take (staging STAGES['v2'], fix 7)
    python gen_gvclip.py --stage v1         # the v1 take of 2026-11-23 01:27 (garagon-review.mp4)
    python gen_gvclip.py [--frames 2150] [--wait 45]

Then (one command each, the lead runs them once the final mount tmp\\@udgaragon is built):

    powershell -NoProfile -File run-gvid.ps1 -Name gv_clip -Tag clipv2
    python encode_gvclip.py <run folder> --check
    python encode_gvclip.py <run folder> --first <k> --last <k> --out <kaiju-notes>\\garagon\\review\\garagon-review-v2.mp4

ONE still camera, ONE continuous take, stepped capture at 0.033 s of game time a frame (the kaiju video
recipe, video/kvlib.py): the world is frozen between frames (setAccTime 0) and each frame is one statement
call { triWaitFrames W; setAccTime (1/9); triSimFrames 1; setAccTime 0 } (the render-only pump passes the
0.3 s cap of AppIdle, so one tick simulates 0.297 x 1/9 = 0.033 s). Encoded at 1000/33 fps the clip is real
time (1x). Every frame logs its game time (GVF lines); encode_gvclip.py checks the steps.

The take: every value below is written into the test as a default and can be overridden for one run
through run-gvid.ps1 -Set (kjd_params.sqf is read first):
  GV_hour, GV_day, GV_month, GV_oc, GV_fog, GV_vd   light and weather (the date is set before anything is
                                                    drawn; a minute of game time lets the eye settle)
  GV_start [x, y], GV_dir0                          where he stands at the start and his heading
  GV_plant [x, y]                                   where he plants: he walks the straight line from
                                                    GV_start toward it (the brain's "drawn" order at a goal
                                                    200 m past it) and gets the beam order once he is
                                                    within GV_stopEarly metres of it along that line
  GV_recFrom                                        the take starts once he has walked this far (m), so
                                                    the walk is under way on frame 0
  GV_tgt [x, y, z]                                  the first house the breath hits (the brain's target)
  GV_path [[x, y], ...]                             the houses in sweep order (first = GV_tgt), resolved
                                                    to the house objects there and handed to the BREATH
                                                    lane's KJ_beamPath (objects or [x, y] places)
  GV_cam [x, y, eye above ground, aim x, aim y, aim height above the ground there], GV_fov
  GV_skipRoar (false: the brain's beat and the roars play), GV_shake (v2 true: the footfall thud and the
  hit's shake move the view; false: a dead still camera, as v1), KJR_FLICKER_R = 0 (the street lamps' stutter steps the whole frame's brightness: v1 clip1).
"""
import argparse
import os

HERE = os.path.dirname(os.path.abspath(__file__))

STAGES = {
    # v1 (2026-11-23 01:27): dusk 19:45 (sun 5.7 deg below the horizon: flat maroon sky), camera on a
    # field south-west of Morton, he walks east along y 4004, breath east across the town.
    'v1': dict(hour=19.75, day=10, month=6, oc=0.2, fog=0, vd=2500,
               start=[4836, 4004], dir0=90, plant=[4901, 4004], recFrom=20, stopEarly=6,
               tgt=[5220, 4004, 0], path=[],
               cam=[4860, 3905, 14, 4955, 4004, 22], fov=0.62, skipRoar=True, still=0.5, shake=False),
    # v2 (scouted 2026-11-23, garagon video NOTES.md "v2 staging"): Morton, the open field at the head of the
    # sea inlet. Low sun (about 6 deg up, bearing 292) over the forest hill right of him; he walks NE (front
    # three-quarter) on the bearing of house 174 so he plants already facing it (the brain turns only when
    # more than 6 deg off: no turn, no idle), then burns 174, the barn 176 and 172, each nearer the camera.
    'v2': dict(hour=18.45, day=10, month=6, oc=0, fog=0, vd=2500,
               start=[4837.5, 4128.2], dir0=181.3, plant=[4836.6, 4088.2], recFrom=10, stopEarly=12,
               tgt=[4834.5, 3995.1, 6], path=[[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996.0]],
               cam=[4940, 4070, 2, 4821.2, 4053.3, 24], fov=0.75, skipRoar=False, still=None, shake=True, smokeEvery=0),
    # v3 (fix round 2, 2026-11-26): v2's camera family (Morton, camera (4940, 4070) looking WSW, profile walk right
    # to left, sun low just right of and behind him). BRAIN's recipe (brain NOTES "For VIDEO"): he starts from a
    # stand 18.6 m behind the plant (GarWalkStart 1.88 m + one stride of 9.29 m + ANIM's stop clip v2, a walk cycle
    # coming to rest, 7.41 m), the beam order goes out early in stride 1 (3 m of progress, in the pre-roll), the take
    # starts at 8.9 m (take 2, 2026-11-26 late; take 1 used the old 1.73 s stop clip: 23.2 m, order 6.2, from 11.3). The walk is moved
    # south off v2's slope onto the plateau. Rim light from the engine (kjVersion 5 traits rimLight / rimWidth).
    'v3': dict(hour=18.45, day=10, month=6, oc=0, fog=0, vd=2500,
               start=[4837.0, 4110.6], dir0=181.2, plant=[4836.6, 4092.0], recFrom=8.9, stopEarly=15.6,
               tgt=[4834.5, 3995.1, 6], path=[[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996.0]],
               cam=[4940, 4070, 8, 4821.2, 4053.3, 27], fov=0.75, skipRoar=False, still=None, shake=True, smokeEvery=0,
               rim=0.9, rimW=0.25),
    # [garagon round 3, MOTION] M6 proof: v3's walk, stop and beat, filmed close on the feet and legs on v3's own
    # sight line (the plant to v3's camera, bearing 102, clear of the birch grove at (4850..4868, 4073..4081)),
    # 80 m out, eye 8 m as v3 (a crest hides the feet from 2 m), so the walk crosses the frame right to left.
    # Morning light from behind the camera (the v3 dusk sun would be straight ahead), a dead still camera (no
    # footfall shake), the take from 14.5 m of progress: the stop's closing step, the switch into GarBeat, its roar.
    # Write it with --wait 60 (a 1080p frame here pumps only about 100 frames a second; the clock doubles the wait
    # when a tick falls short).
    'r3_motion_stop': dict(hour=9.5, day=10, month=6, oc=0, fog=0, vd=2500,
                           start=[4837.0, 4110.6], dir0=181.2, plant=[4836.6, 4092.0], recFrom=14.5, stopEarly=15.6,
                           tgt=[4834.5, 3995.1, 6], path=[[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996.0]],
                           cam=[4914.8, 4075.4, 8.0, 4836.6, 4091.0, 4], fov=0.24, skipRoar=False, still=None,
                           shake=False, smokeEvery=0),
    # [garagon round 3, MOTION] M1 to M4 proof (the lane lead): the whole act chain filmed close from his left
    # (v3's side, on the plant-to-v3-camera line, 80 m out), aimed at his chest so head, chest, arms and the
    # hips fill the frame: the plant, GarBeat's roar, the charge, the wind-up, the beam sweep along v3's three
    # houses (to his left, toward the camera side) and GarRoarEnd. The round 3 walk (start + one stride + stop =
    # 30.2 m) starts on the slope north of the plateau; the take starts at 26 m of progress. Morning light from
    # behind the camera, a dead still camera.
    'r3_motion_acts': dict(hour=9.5, day=10, month=6, oc=0, fog=0, vd=2500,
                           start=[4837.25, 4122.19], dir0=181.2, plant=[4836.6, 4092.0], recFrom=26.0, stopEarly=27.2,
                           tgt=[4834.5, 3995.1, 6], path=[[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996.0]],
                           cam=[4914.8, 4075.4, 10.0, 4836.6, 4091.0, 22], fov=0.55, skipRoar=False, still=None,
                           shake=False, smokeEvery=0),
    # [garagon round 3, GLOW] G1 to G4 proof: v3's walk, plant, beat, charge and breath on the round 2 clips, filmed
    # close from his left on v3's own sight line (80 m out, eye 12 m), aimed 26 m up on his crest so the fins, the
    # head and mouth, the arms and the chest fill the frame. Dusk 18:27 (v3's light, sun behind him); the night take
    # is the same with -Set 'GV_hour = 22.5;'. A dead still camera; the take starts just before he plants.
    'r3_glow_close': dict(hour=18.45, day=10, month=6, oc=0, fog=0, vd=2500,
                          start=[4837.0, 4110.6], dir0=181.2, plant=[4836.6, 4092.0], recFrom=15.5, stopEarly=15.6,
                          tgt=[4834.5, 3995.1, 6], path=[[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996.0]],
                          cam=[4914.8, 4075.4, 12.0, 4836.6, 4091.0, 26], fov=0.42, skipRoar=False, still=None,
                          shake=False, smokeEvery=0, rim=0.9, rimW=0.25),
    # [garagon round 3, MOTION] M5 proof (the WALK sub-agent): the new walk from a stand, close, front three-quarter.
    # the flat plateau north of Morton (16.3 m ASL over x 4796..4934, y 4036..4100: video NOTES v3prev1 and the
    # walk's own probe), 19 m south of gar_steer's walk 2 (clear of the birch at (4836, 4065) and the grove at
    # (4860..4870, 4073), which hid his left foot in preview wpv2), heading 97 (east, into the morning sun); the
    # camera ahead and to his left (front three-quarter, about 45 deg, 92 m off at the start and 76 m at the end;
    # the sun behind the camera's left), eye 3 m, so his front, both arms, the stride and both feet show. No beam
    # order (stopEarly -1000: he walks on toward the goal 200 m past the plant).
    'r3_motion_walk': dict(hour=9.5, day=10, month=6, oc=0, fog=0, vd=2500,
                           start=[4850.0, 4043.0], dir0=97.0, plant=[4899.6, 4036.9], recFrom=0.2, stopEarly=-1000,
                           tgt=[4834.5, 3995.1, 6], path=[],
                           cam=[4933.0, 4093.3, 3.0, 4865.9, 4041.0, 15], fov=0.45, skipRoar=True, still=None,
                           shake=False, smokeEvery=0),
}

HEAD = r'''// ============================================================================
//  [garagon] The review clip: one still camera, one continuous take at 1x.
//  Written by gen_gvclip.py (stage @STAGE@; edit that, not this file).
//  Garagon walks from GV_start toward GV_plant, plants, gets the beam order
//  (the brain's beat, the fin waves, the breath along GV_path). Stepped
//  capture, 0.033 s of game time a frame. Quiet: nobody fires, --nosound.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
call compile preprocessFile "kjd_params.sqf"
@DEFAULTS@
setDate [1985, GV_month, GV_day, GV_hour - (GV_hour mod 1), (GV_hour mod 1) * 60]
0 setOvercast GV_oc
0 setFog GV_fog
setViewDistance GV_vd
showCinemaBorder false
triEnableShadows
triCaptureAtPresent true
if (!GV_shake) then { KJR_SHAKE_FULL = 0.01; KJR_SHAKE_R = 0.02 }
// the street lamps stutter while he is near (KJR_FLICKER_R): on film each stutter steps the whole ground
// 20 to 46 of 255 in one frame (clip1). Off, as the Dedushka shoot did.
KJR_FLICKER_R = 0
kjgC = createCenter civilian
kjgG = createGroup civilian
kaiju = objNull
kjgAt = [GV_start select 0, GV_start select 1, 0]
"UDGaragon" createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
gvOverride = { if (!GV_shake) then { KJ_beamT_shake = [0, 0, 0, 0] }; if (!(isNil "GV_still")) then { KJ_beamT_still = GV_still }; if (!(isNil "GV_smokeEvery")) then { KJ_beamT_smokeEvery = GV_smokeEvery }; if (!(isNil "GV_lightDay")) then { KJ_beamT_lightDay = GV_lightDay } }
if (true) then { kaiju setDir GV_dir0; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = gvOverride; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
// [v3] the engine's rim light (kjVersion 5): a warm rim from the sun behind him, narrow so the hide stays grey-purple
if ((!(isNil "GV_rim")) && KJ_native && (KJ_engineVersion >= 5)) then { call compile format ["kjSet [kaiju, ""rimLight"", %1]; kjSet [kaiju, ""rimWidth"", %2]", GV_rim, GV_rimW] }
if (!(isNil "GV_rim")) then { logInfo format ["GV rim: %1 width %2 (engine %3)", GV_rim, GV_rimW, KJ_engineVersion] }
[kaiju] exec "kj\brain\watch.sqs"
// the eye's accommodation starts from the mission's 11:00 and needs most of a minute of game time to settle
if (isNil "GV_settle") then { GV_settle = 60 }
triSimUntil { time > GV_settle }
gvProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
gvGnd = { gvProbe setPos [_this select 0, _this select 1, 0]; (getPosASL gvProbe) select 2 }
// the houses of the path: the heaviest static within 9 m of each place (a house is 10 t and up)
gvHouseAt = { private ["_b", "_m", "_d", "_p"]; _b = objNull; _m = 9999; { if (((getMass _x) >= 10000) and (("Forest" countType [_x]) == 0) and (("AllVehicles" countType [_x]) == 0)) then { _p = getPos _x; _d = (((_p select 0) - (_this select 0)) * ((_p select 0) - (_this select 0))) + (((_p select 1) - (_this select 1)) * ((_p select 1) - (_this select 1))); if (_d < _m) then { _b = _x; _m = _d } } } forEach (nearestObjects [[_this select 0, _this select 1, 0], [], 9]); _b }
if (true) then { gvPathObjs = []; { private ["_h"]; _h = _x call gvHouseAt; if (isNull _h) then { gvPathObjs = gvPathObjs + [[_x select 0, _x select 1]] } else { gvPathObjs = gvPathObjs + [_h] } } forEach GV_path }
logInfo format ["GV path: %1 -> %2", GV_path, gvPathObjs]
@PROBE@
gvCam = "camera" camCreate [GV_cam select 0, GV_cam select 1, 30]
gvCam cameraEffect ["internal", "back"]
showCinemaBorder false
enableRadio false
if (true) then { gvCam camSetTarget [GV_cam select 3, GV_cam select 4, 20]; gvCam camSetFov GV_fov; gvCam camCommit 0 }
if (true) then { gvG0 = [GV_cam select 0, GV_cam select 1] call gvGnd; gvGa = [GV_cam select 3, GV_cam select 4] call gvGnd; gvView = [GV_cam select 0, gvG0 + (GV_cam select 2), GV_cam select 1, (GV_cam select 3) - (GV_cam select 0), (gvGa + (GV_cam select 5)) - (gvG0 + (GV_cam select 2)), (GV_cam select 4) - (GV_cam select 1)] }
if (isNil "KJ_beamPhase") then { KJ_beamPhase = "" }
if (isNil "KJ_beamCharge") then { KJ_beamCharge = 0 }
if (isNil "KJ_finsNow") then { KJ_finsNow = [] }
if (isNil "KJ_finsWaves") then { KJ_finsWaves = 0 }
// the walk line: unit vector from the start to the plant point, its length, the goal 200 m past it
if (true) then { gvDx = (GV_plant select 0) - (GV_start select 0); gvDy = (GV_plant select 1) - (GV_start select 1); gvL = sqrt (gvDx * gvDx + gvDy * gvDy); gvUx = gvDx / gvL; gvUy = gvDy / gvL; gvGoal = [(GV_plant select 0) + 200 * gvUx, (GV_plant select 1) + 200 * gvUy, 0] }
gvProg = { (((getPos kaiju) select 0) - (GV_start select 0)) * gvUx + (((getPos kaiju) select 1) - (GV_start select 1)) * gvUy }
logInfo format ["GV start: creature %1, native %2 (version %3), hour %4, at %5, cam %6 view %7 fov %8, walk %9 m to %10, take from %11 m", typeOf kaiju, KJ_native, KJ_engineVersion, daytime, getPos kaiju, GV_cam, gvView, GV_fov, gvL, GV_plant, GV_recFrom]
triSetView gvView
triSimFrames 8
triScreenshot "0000_warmup_discard"
@RIMSHOTS@// ---- he walks: the order is given at normal speed, the take starts once he is under way
gvOrdered = false
if (true) then { KJ_brainOrder = ["drawn", gvGoal] }
if (true) then { gvT0 = time }
// [v3] the beam order may fall in the pre-roll (BRAIN's recipe: in stride 1, before the take starts in stride 2)
if (true) then { gvPre = GV_recFrom; if ((gvL - GV_stopEarly) < gvPre) then { gvPre = gvL - GV_stopEarly } }
triSimUntil { ((call gvProg) > gvPre) || (time > gvT0 + 90) }
@ORDERPRE@
triSimUntil { ((call gvProg) > GV_recFrom) || (time > gvT0 + 90) }
logInfo format ["GV under way: %1 m after %2 s, at %3, move %4, state %5", call gvProg, time - gvT0, getPos kaiju, getMove kaiju, KJ_state]
triSetView gvView
call { gvNop = 0; setAccTime 0 }
// the stepped clock: every frame advances game time by exactly GV_dt. AppIdle's step is the wall time since
// its last call, capped at 0.3 s, times the acc time. A tick at acc (missing / 0.3) therefore never passes
// the goal; when the wall wait was under 0.3 s it falls short, the wait (gvW frames of the render-only pump)
// is doubled and another tick tops the frame up. Clear-only wait frames ran anywhere from about 1000 to
// 6300 fps on 2026-11-23 (clipv2, clipv2b), so no fixed wait is safe. Game time counts whole ms and a tick's
// share is rounded (steptest2: asking half a ms extra gave 0.032 / 0.034 pairs), so the tick asks for exactly what
// is missing.
if (isNil "GV_dt") then { GV_dt = 0.033 }
gvW = @W@
gvTopUps = 0
gvWait = { private ["_n"]; _n = gvW; while { _n > 0 } do { if (_n > 600) then { triWaitFrames 600 } else { triWaitFrames _n }; _n = _n - 600 } }
gvStep = { private ["_goal", "_i"]; gvK = gvK + 1; _goal = gvClock + gvK * GV_dt; _i = 0; while { ((_goal - time) > 0.0005) && (_i < 12) } do { call gvWait; setAccTime ((_goal - time) / 0.3); triSimFrames 1; setAccTime 0; _i = _i + 1; if ((_goal - time) > 0.0005) then { gvW = gvW * 2; if (gvW > 6000) then { gvW = 6000 }; gvTopUps = gvTopUps + 1 } }; if (_i == 1) then { gvW = gvW * 0.98; if (gvW < 30) then { gvW = 30 } } }
gvClock = time
gvK = 0
'''

STEP = 'call gvStep'

# --probe: ground heights (ASL, 0.1 m) on a 4 m grid round the walk and on the line from the camera to him
PROBE = r'''if (true) then { gvPy = 4140; while { gvPy >= 4036 } do { gvRow = ""; gvPx = 4796; while { gvPx <= 4884 } do { gvH = [gvPx, gvPy] call gvGnd; gvRow = gvRow + format [" %1", (gvH * 10 - ((gvH * 10) mod 1)) / 10]; gvPx = gvPx + 4 }; logInfo format ["GVH %1 from x 4796 step 4:%2", gvPy, gvRow]; gvPy = gvPy - 4 } }
if (true) then { gvI = 0; gvRow = ""; while { gvI <= 40 } do { gvPx = (GV_cam select 0) + ((GV_plant select 0) - (GV_cam select 0)) * gvI / 40; gvPy = (GV_cam select 1) + ((GV_plant select 1) + 8 - (GV_cam select 1)) * gvI / 40; gvH = [gvPx, gvPy] call gvGnd; gvRow = gvRow + format [" %1", (gvH * 10 - ((gvH * 10) mod 1)) / 10]; gvI = gvI + 1 }; logInfo format ["GVL cam to plant+8 north, 41 samples:%1", gvRow] }
if (true) then { { gvP = getPos _x; logInfo format ["GVO %1 %2 %3 | %4", gvP select 0, gvP select 1, gvP select 2, _x] } forEach (nearestObjects [[((GV_cam select 0) + (GV_plant select 0)) / 2, ((GV_cam select 1) + (GV_plant select 1)) / 2, 0], [], 80]) }
'''
RIMSHOTS = r'''if ((!(isNil "GV_rim")) && (KJ_engineVersion >= 5)) then { call compile "kjSet [kaiju, ""rimLight"", 0]" }
triSimFrames 6
triScreenshot "0001_rim_off"
if ((!(isNil "GV_rim")) && (KJ_engineVersion >= 5)) then { call compile format ["kjSet [kaiju, ""rimLight"", %1]", GV_rim] }
triSimFrames 6
triScreenshot "0002_rim_on"
if ((!(isNil "GV_rim")) && (KJ_engineVersion >= 5)) then { call compile "kjSet [kaiju, ""rimLight"", 1.4]; kjSet [kaiju, ""rimWidth"", 0.25]" }
triSimFrames 6
triScreenshot "0003_rim_14"
if ((!(isNil "GV_rim")) && (KJ_engineVersion >= 5)) then { call compile format ["kjSet [kaiju, ""rimLight"", %1]; kjSet [kaiju, ""rimWidth"", %2]", GV_rim, GV_rimW] }
triSimFrames 2
'''


def waits(w):
    return str(int(w))

LOG = ('logInfo format ["GVF {k} %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, '
       'KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]')
ORDER = ('if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then {{ gvOrdered = true; if (GV_skipRoar) then {{ KJB_lastRoar = time }}; '
         'if ((count gvPathObjs) > 0) then {{ KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }}; '
         'KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame {k}, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }}')

TAIL = r'''setAccTime 1
logInfo format ["GV end: states %1, fins log %2, waves %3, peak %4, band calls %5, clock top-up ticks %6, last wait %7", KJT_states, KJ_finsLog, KJ_finsWaves, KJ_finsPeak, KJ_bandCalls, gvTopUps, gvW]
logInfo "GV END"
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false; KJ_beamAbort = true }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
'''

TOML = '''# [garagon] The review clip (video lane experiment): one still camera, one continuous take, stepped capture
# at 0.033 s of game time a frame. Needs the mount tmp/@udgaragon. Written by gen_gvclip.py (stage {stage}).
# Run it through garagon/video/run-gvid.ps1 -Name gv_clip. One game, hidden desktop, --nosound.
tags = ["kaiju", "experiment", "video", "garagon"]
binary = "PoseidonGame"
mission = "experiments/kaiju/integration/DedushkaLab.Eden"
timeout = {timeout}
assert_timeout = 900
extra_args = ["--nosound", "--no-strict", "--width", "1920", "--height", "1080", "--mods-dir", "..", "--mod", "@udgaragon"]
'''


def sqf(v):
    if isinstance(v, bool):
        return 'true' if v else 'false'
    if isinstance(v, (list, tuple)):
        return '[' + ', '.join(sqf(x) for x in v) + ']'
    return '%g' % v


def defaults(s):
    names = [('GV_hour', 'hour'), ('GV_day', 'day'), ('GV_month', 'month'), ('GV_oc', 'oc'), ('GV_fog', 'fog'),
             ('GV_vd', 'vd'), ('GV_start', 'start'), ('GV_dir0', 'dir0'), ('GV_plant', 'plant'),
             ('GV_recFrom', 'recFrom'), ('GV_stopEarly', 'stopEarly'), ('GV_tgt', 'tgt'), ('GV_path', 'path'),
             ('GV_cam', 'cam'), ('GV_fov', 'fov'), ('GV_skipRoar', 'skipRoar')]
    out = ['if (isNil "%s") then { %s = %s }' % (n, n, sqf(s[k])) for n, k in names]
    out.append('if (isNil "GV_shake") then { GV_shake = %s }' % sqf(s.get('shake', False)))
    if s.get('smokeEvery') is not None:
        out.append('if (isNil "GV_smokeEvery") then { GV_smokeEvery = %s }' % sqf(s['smokeEvery']))
    if s.get('still') is not None:
        out.append('if (isNil "GV_still") then { GV_still = %s }' % sqf(s['still']))
    if s.get('lightDay') is not None:
        out.append('if (isNil "GV_lightDay") then { GV_lightDay = %s }' % sqf(s['lightDay']))
    if s.get('rim') is not None:
        out.append('if (isNil "GV_rim") then { GV_rim = %s }' % sqf(s['rim']))
        out.append('if (isNil "GV_rimW") then { GV_rimW = %s }' % sqf(s.get('rimW', 0.5)))
    return '\n'.join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--stage', default='v3', choices=sorted(STAGES))
    ap.add_argument('--frames', type=int, default=2150)
    ap.add_argument('--wait', type=int, default=3000)
    ap.add_argument('--name', default='gv_clip', help='test name (a short low-res check: --name gv_cliptest --frames 900 --res 960x540)')
    ap.add_argument('--res', default='1920x1080')
    ap.add_argument('--probe', action='store_true', help='log the ground height grid round the walk (GVH lines) and along the sight line (GVL), and take two stills before the walk: rim light off and on')
    ap.add_argument('--preview', type=float, default=0, help='a path check, not a take: the game runs at normal speed and one frame is taken every PREVIEW s of game time (stepped capture needs the real time between ticks to pass the 0.3 s AppIdle cap: at 960x540 with --wait 15 a step was 0.002 s, not 0.033)')
    a = ap.parse_args()
    rw, rh = a.res.split('x')
    head = HEAD.replace('@STAGE@', a.stage).replace('@DEFAULTS@', defaults(STAGES[a.stage])).replace('@W@', str(a.wait))
    head = head.replace('@ORDERPRE@', ORDER.format(k='pre'))
    head = head.replace('@PROBE@', PROBE if a.probe else '')
    head = head.replace('@RIMSHOTS@', RIMSHOTS if a.probe else '')
    if a.preview > 0:
        head = head.replace('call { gvNop = 0; setAccTime 0 }', 'gvTp = time')
    lines = [head.rstrip('\n')]
    for k in range(a.frames):
        if a.preview > 0:
            lines.append('triSimUntil { time > gvTp + %g }' % ((k + 1) * a.preview))
        else:
            lines.append(STEP)
        lines.append(LOG.format(k=k))
        lines.append(ORDER.format(k=k))
        lines.append('triScreenshot "f%04d"' % k)
    lines.append(TAIL.rstrip('\n'))
    with open(os.path.join(HERE, a.name + '.test.sqf'), 'w', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    with open(os.path.join(HERE, a.name + '.test.toml'), 'w', newline='\n') as f:
        f.write(TOML.format(stage=a.stage, timeout=max(1800, int(a.frames * 1.6) + 600)).replace('"1920", "--height", "1080"', '"%s", "--height", "%s"' % (rw, rh)))
    print('%s (stage %s): %d frames (%.1f s at 30.3 fps), wait %d, %s' % (a.name, a.stage, a.frames, a.frames * 0.033, a.wait, a.res))


if __name__ == '__main__':
    main()
