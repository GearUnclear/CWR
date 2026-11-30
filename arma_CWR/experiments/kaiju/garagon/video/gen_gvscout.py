"""[garagon] Writes gv_scout2.test.sqf / .toml: candidate stills for the v2 review clip (video lane).

    python gen_gvscout.py [--hours 18.5,18.75,19.0] [--oc 0] [--fog 0] [--day 10 --month 6] [--name gv_scout2]
        [--plan plan.json]   (poses and shots from a JSON file instead of the lists below)

Garagon is held still at each candidate spot (POSES) and photographed from each candidate camera (SHOTS),
unlit and with the fins lit by kjGlowSel (as gv_stills does), at each hour in turn. The date is set
before anything is drawn and each hour gets a minute of game time for the eye to settle. One screenshot
per top-level statement: with triCaptureAtPresent the file is written at the next present and the runner
holds the next statement until it exists, so a loop of shots inside one statement would race (scout1).
Times run forward only within the day (a day-to-night jump draws the night grey).
"""
import argparse
import os

HERE = os.path.dirname(os.path.abspath(__file__))

# name: [x, y, heading]
POSES = {
    'M1': [4810, 4015, 95],    # west end of Morton's main street, facing down it (east)
    'M2': [4840, 4130, 110],   # on the slope NW of the street, facing the town
    'M3': [4770, 4150, 160],   # coming down the slope, side-on to an east camera
    'M4': [4860, 4060, 120],   # foot of the slope, three-quarter to an east camera
}
# name: [camera x, y, eye above ground, aim: pose name or [x, y], aim height above the ground there, fov, lit]
SHOTS = [
    ['e3_M1_f30', 'M1', 5175, 3988, 3, 'M1', 20, 0.30, 0],
    ['e3_M1_f45', 'M1', 5175, 3988, 3, 'M1', 18, 0.45, 0],
    ['e12_M1_f35', 'M1', 5175, 3988, 12, 'M1', 22, 0.35, 0],
    ['se3_M1_f35', 'M1', 5160, 3960, 3, 'M1', 18, 0.35, 0],
    ['mid2_M1_f40', 'M1', 5110, 3978, 2, 'M1', 20, 0.40, 0],
    ['e3_M1_f30_lit', 'M1', 5175, 3988, 3, 'M1', 20, 0.30, 1],
    ['e3_M2_f35', 'M2', 5175, 3975, 3, 'M2', 20, 0.35, 0],
    ['e3_M2_f55', 'M2', 5175, 3975, 3, [4960, 4050], 12, 0.55, 0],
    ['e3_M2_f35_lit', 'M2', 5175, 3975, 3, 'M2', 20, 0.35, 1],
    ['e3_M3_f40', 'M3', 5175, 3988, 3, 'M3', 20, 0.40, 0],
    ['e3_M4_f40', 'M4', 5175, 3988, 3, 'M4', 20, 0.40, 0],
    ['sky294', 'M1', 5175, 3988, 3, [4262, 4395], 70, 0.70, 0],
]

HEAD = r'''// ============================================================================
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
setDate [1985, {month}, {day}, {h0}, {m0}]
0 setOvercast {oc}
0 setFog {fog}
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
gvHold = {{ ded setCaptive true; ded disableAI "MOVE"; ded disableAI "TARGET"; ded disableAI "AUTOTARGET"; ded setBehaviour "CARELESS"; ded stop true; ded setDir (_this select 2); ded setPos [_this select 0, _this select 1, 0] }}
gvProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
gvCam = "camera" camCreate [4900, 3800, 30]
gvCam cameraEffect ["internal", "back"]
gvFov = {{ gvCam camSetTarget [4900, 4004, 30]; gvCam camSetFov _this; gvCam camCommit 0 }}
gvGnd = {{ gvProbe setPos [_this select 0, _this select 1, 0]; (getPosASL gvProbe) select 2 }}
gvFixed = {{ private ["_g", "_ga"]; _g = [_this select 0, _this select 1] call gvGnd; _ga = [_this select 3, _this select 4] call gvGnd; [_this select 0, _g + (_this select 2), _this select 1, (_this select 3) - (_this select 0), (_ga + (_this select 5)) - (_g + (_this select 2)), (_this select 4) - (_this select 1)] }}
gvLight = {{ private ["_n"]; _n = 0; if (kjVersion >= 3) then {{ {{ if (kjGlowSel [ded, format ["kj_glow%1", _x], _this, 0.2]) then {{ _n = _n + 1 }} }} forEach [1, 2, 3, 4, 5, 6, 7] }}; triSimFrames 40; logInfo format ["GVFINS strength %1 on %2 bands", _this, _n] }}
gvLit = -1
gvShot = {{ private ["_c"]; _c = _this select 1; (_this select 3) call gvFov; triSetView (_c call gvFixed); triSimFrames 8; logInfo format ["GVSHOT %1 cam %2 fov %3 him %4 dir %5 hour %6", _this select 0, _c, _this select 3, getPosASL ded, getDir ded, daytime] }}
triSimFrames 30
'''

TAIL = r'''triAssert [alive ded]
logInfo "GV END"
triEndTest
'''


def hm(h):
    return int(h), int(round((h - int(h)) * 60))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--hours', default='18.5,18.75,19.0')
    ap.add_argument('--oc', type=float, default=0.0)
    ap.add_argument('--fog', type=float, default=0.0)
    ap.add_argument('--day', type=int, default=10)
    ap.add_argument('--month', type=int, default=6)
    ap.add_argument('--name', default='gv_scout2')
    ap.add_argument('--plan', default='', help='JSON file {"poses": {...}, "shots": [...]} replacing POSES and SHOTS')
    a = ap.parse_args()
    poses, shots = POSES, SHOTS
    if a.plan:
        import json
        with open(a.plan) as f:
            pl = json.load(f)
        poses, shots = pl['poses'], pl['shots']
    hours = [float(h) for h in a.hours.split(',')]
    h0, m0 = hm(hours[0])
    head = HEAD.replace('{{', '\x01').replace('}}', '\x02')
    for k, v in (('{month}', a.month), ('{day}', a.day), ('{h0}', h0), ('{m0}', m0), ('{oc}', a.oc), ('{fog}', a.fog)):
        head = head.replace(k, str(v))
    out = [head.replace('\x01', '{').replace('\x02', '}').rstrip('\n')]
    n = 0
    for h in hours:
        hh, mm = hm(h)
        tag = '%02d%02d' % (hh, mm)
        out.append('setDate [1985, %d, %d, %d, %d]' % (a.month, a.day, hh, mm))
        out.append('if (true) then { gvT = time }')
        out.append('triSimUntil { time > gvT + 60 }')
        out.append('logInfo format ["GV hour %%1 (set %s)", daytime]' % tag)
        pose = None
        lit = 0
        for s in shots:
            name, p, cx, cy, eye, aim, ah, fov, want = s
            if p != pose:
                out.append('%s call gvHold' % poses[p])
                out.append('triSimFrames 20')
                pose = p
            if want != lit:
                out.append('%s call gvLight' % (('%g' % (want if want not in (0, 1) else 1.3)) if want else '0'))
                lit = want
            if isinstance(aim, str):
                ax, ay = poses[aim][0], poses[aim][1]
            else:
                ax, ay = aim
            cam = '[%g, %g, %g, %g, %g, %g]' % (cx, cy, eye, ax, ay, ah)
            nm = '%s_%s' % (tag, name)
            out.append('["%s", %s, 0, %g] call gvShot' % (nm, cam, fov))
            out.append('triScreenshot "%s"' % nm)
            n += 1
        if lit:
            out.append('0 call gvLight')
    out.append(TAIL.rstrip('\n'))
    with open(os.path.join(HERE, a.name + '.test.sqf'), 'w', newline='\n') as f:
        f.write('\n'.join(out) + '\n')
    toml = ('# [garagon] Candidate stills for the v2 review clip (video lane experiment). Written by gen_gvscout.py.\n'
            '# Run it through garagon/video/run-gvid.ps1 -Name %s. Needs the mount tmp/@udgaragon.\n'
            'tags = ["kaiju", "experiment", "video", "garagon"]\n'
            'binary = "PoseidonGame"\n'
            'mission = "experiments/kaiju/integration/DedushkaLab.Eden"\n'
            'timeout = %d\n'
            'assert_timeout = 600\n'
            'extra_args = ["--nosound", "--no-strict", "--width", "1920", "--height", "1080", "--mods-dir", "..", "--mod", "@udgaragon"]\n'
            % (a.name, 900 + 120 * len(hours)))
    with open(os.path.join(HERE, a.name + '.test.toml'), 'w', newline='\n') as f:
        f.write(toml)
    print('%s: %d shots over %d hours' % (a.name, n, len(hours)))


if __name__ == '__main__':
    main()
