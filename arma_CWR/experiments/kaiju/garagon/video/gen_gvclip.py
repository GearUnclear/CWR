"""[garagon] Writes the review clip test gv_clip.test.sqf / .toml (video lane).

    python gen_gvclip.py [--frames 1950] [--wait 45]

ONE still camera, ONE continuous take, stepped capture at exactly 1/30 s of game time a frame (the kaiju
video recipe, video/kvlib.py): the world is frozen between frames (setAccTime 0) and each frame is one
statement  call { triWaitFrames W; setAccTime (1/9); triSimFrames 1; setAccTime 0 }  (the render-only pump
passes the 0.3 s cap of AppIdle, so the one tick simulates 0.3 x 1/9 = 1/30 s). Played at 30 fps the clip
is real time (1x). Every frame logs its game time (GVF lines); tools/encode_gvclip.py checks the steps.

The take (kjd_params.sqf, written by run-gvid.ps1 -Set): GV_hour, GV_x0 (where he stands at the start, y
4004, facing east), GV_xRec (the first frame is taken once he has walked past this x), GV_xStop (past this
x the brain is told "beam": he stops at the end of the stride, turns to the target, the fins light in
waves from the tail to the neck and the breath leaves his mouth), GV_tgt, GV_cam [x, y, eye above ground,
aim x, aim y, aim height above the ground there], GV_fov. The roar before the breath is skipped
(KJB_lastRoar set at the order) and the camera shake is switched off through the script set's own knobs
(a still camera). Nothing of the script set is edited.
"""
import argparse
import os

HERE = os.path.dirname(os.path.abspath(__file__))

HEAD = r'''// ============================================================================
//  [garagon] The review clip: one still camera, one continuous take at 1x.
//  Garagon walks in from the west, stops, the fins light in waves from the
//  tail to the neck, the breath leaves his mouth. Stepped capture, 1/30 s of
//  game time a frame. Written by gen_gvclip.py (edit that, not this file).
//  Quiet: nobody fires, --nosound.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
call compile preprocessFile "kjd_params.sqf"
if (isNil "GV_hour") then { GV_hour = 19.75 }
if (isNil "GV_x0") then { GV_x0 = 4836 }
if (isNil "GV_xRec") then { GV_xRec = 4856 }
if (isNil "GV_xStop") then { GV_xStop = 4895 }
if (isNil "GV_tgt") then { GV_tgt = [5220, 4004, 0] }
if (isNil "GV_cam") then { GV_cam = [4860, 3905, 14, 4955, 4004, 22] }
if (isNil "GV_fov") then { GV_fov = 0.62 }
setDate [1985, 6, 10, GV_hour - (GV_hour mod 1), (GV_hour mod 1) * 60]
0 setOvercast 0.2
0 setFog 0
setViewDistance 2500
showCinemaBorder false
triEnableShadows
triCaptureAtPresent true
KJR_SHAKE_FULL = 0.01
KJR_SHAKE_R = 0.02
// the street lamps stutter while he is near (KJR_FLICKER_R): on film each stutter steps the whole ground
// 20 to 46 of 255 in one frame (clip1). Off, as the Dedushka shoot did.
KJR_FLICKER_R = 0
if (isNil "GV_still") then { GV_still = 0.5 }
kjgC = createCenter civilian
kjgG = createGroup civilian
kaiju = objNull
kjgAt = [GV_x0, 4004, 0]
"UDGaragon" createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 90; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = { KJ_beamT_shake = [0, 0, 0, 0]; KJ_beamT_still = GV_still }; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
// the eye's accommodation starts from the mission's 11:00 and needs most of a minute of game time to
// settle at dusk (stills run 2: shots in the first 20 s were far darker than later ones)
if (isNil "GV_settle") then { GV_settle = 60 }
triSimUntil { time > GV_settle }
gvProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
gvGnd = { gvProbe setPos [_this select 0, _this select 1, 0]; (getPosASL gvProbe) select 2 }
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
logInfo format ["GV start: creature %1, native %2 (version %3), hour %4, at %5, cam %6 view %7 fov %8, start rec past x %9", typeOf kaiju, KJ_native, KJ_engineVersion, daytime, getPos kaiju, GV_cam, gvView, GV_fov, GV_xRec]
triSetView gvView
triSimFrames 8
triScreenshot "0000_warmup_discard"
// ---- he walks: the order is given at normal speed, the take starts once he is under way past GV_xRec
gvOrdered = false
if (true) then { KJ_brainOrder = ["drawn", [(GV_xStop + 200), 4004, 0]] }
if (true) then { gvT0 = time }
triSimUntil { (((getPos kaiju) select 0) > GV_xRec) || (time > gvT0 + 90) }
logInfo format ["GV under way: x %1 after %2 s, move %3, state %4", (getPos kaiju) select 0, time - gvT0, getMove kaiju, KJ_state]
triSetView gvView
call { gvNop = 0; setAccTime 0 }
'''

STEP = 'call {{ triWaitFrames {w}; setAccTime (1/9); triSimFrames 1; setAccTime 0 }}'
LOG = ('logInfo format ["GVF {k} %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, '
       'KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]')
ORDER = ('if ((!gvOrdered) && (((getPos kaiju) select 0) > GV_xStop)) then {{ gvOrdered = true; KJB_lastRoar = time; '
         'KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame {k}, time %1, x %2", time, (getPos kaiju) select 0] }}')

TAIL = r'''setAccTime 1
logInfo format ["GV end: states %1, fins log %2, waves %3, peak %4, band calls %5", KJT_states, KJ_finsLog, KJ_finsWaves, KJ_finsPeak, KJ_bandCalls]
logInfo "GV END"
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false; KJ_beamAbort = true }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
'''

TOML = '''# [garagon] The review clip (video lane experiment): one still camera, one continuous take, stepped capture
# at 1/30 s of game time a frame. Needs the mount tmp/@udgaragon. Written by gen_gvclip.py.
# Run it through garagon/video/run-gvid.ps1 -Name gv_clip. One game, hidden desktop, --nosound.
tags = ["kaiju", "experiment", "video", "garagon"]
binary = "PoseidonGame"
mission = "experiments/kaiju/integration/DedushkaLab.Eden"
timeout = {timeout}
assert_timeout = 900
extra_args = ["--nosound", "--no-strict", "--width", "1920", "--height", "1080", "--mods-dir", "..", "--mod", "@udgaragon"]
'''


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--frames', type=int, default=1950)
    ap.add_argument('--wait', type=int, default=45)
    a = ap.parse_args()
    lines = [HEAD.rstrip('\n')]
    for k in range(a.frames):
        lines.append(STEP.format(w=a.wait))
        lines.append(LOG.format(k=k))
        lines.append(ORDER.format(k=k))
        lines.append('triScreenshot "f%04d"' % k)
    lines.append(TAIL.rstrip('\n'))
    with open(os.path.join(HERE, 'gv_clip.test.sqf'), 'w', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    with open(os.path.join(HERE, 'gv_clip.test.toml'), 'w', newline='\n') as f:
        f.write(TOML.format(timeout=max(1800, int(a.frames * 1.6) + 600)))
    print('gv_clip: %d frames (%.1f s at 30 fps), wait %d' % (a.frames, a.frames / 30.0, a.wait))


if __name__ == '__main__':
    main()
