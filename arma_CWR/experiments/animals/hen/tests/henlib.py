"""Shared pieces of the hen tests: the test missions, the SQF helper library, the statement builder.

Used by gen_hen_tests.py (the tests) and gen_hen_probes.py (throwaway engine probes). Nothing here runs a game.

Missions (written by write_missions()):
  ..\\mission\\HenLab.Eden    addOns[] = {"udhen"}: needs the @udhen mount (run-hen.ps1 -Hen). A mission that names
                             an addon that is not mounted does not boot (see infra\\NOTES.md).
  ..\\mission\\HenProbe.Eden  the same without addOns[]: stock units only, for engine probes.
Both: Everon (world Eden), one civilian player parked far from the test spots, nothing else; hen_lib.sqf and
hen_watch.sqs beside mission.sqm.

Log lines the graders read (game_stdout.log, SCRIPT channel):
  HEN <tag> ...                    free-form events (spawn, moves, orders, results)
  HF|<tag>|frame|time|move|x,y,z|dir|<pt>=x,y,z,g,r;...
                                   one frame of a unit: frame = triFrameCount, time = sim time, x, y, z = the
                                   unit's ASL position minus HL_REF; per memory point its ASL position minus
                                   HL_REF, g = kjGround (terrain) under it minus HL_REF z, r = the height an
                                   object set at [x, y, 0] gets there (road surface) minus HL_REF z. "none" when
                                   the point does not exist.
  HA|<time>|<unit>|<move>          AnimChanged
  HP|...                           probe results
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..'))
MISSION_DIR = os.path.join(ROOT, 'mission')
# relative to the hen-build arma_CWR root (tri resolves a relative mission against its current directory, which
# run-hen.ps1 sets to that root; run-hen.ps1 also makes it absolute in the run copy unless -RelativeMission)
MISSION_REL = 'experiments/animals/hen/mission/%s'

# Scouted spots (infra\NOTES.md "Scout"): road centre, road heading (degrees, the direction the tests walk),
# grade along that heading in percent (measured in game with kjGround).
SPOTS = {
    # Morton main street, asphalt (asfatlka10 100, a gentle curve), measured in game (zz_probe_engine 2026-11-30):
    # grade +0.20 percent over -5..+5 m, cross slope 0.1 percent, nothing but road pieces within 6 m
    'flat': dict(pos=(5157.3, 4011.0), hdg=83.7),
    # Morton east entry, asphalt (asfaltka12), measured: +11.3 percent over -5..+5 m (10.1 below the centre, 12.5
    # above), cross slope -2.8 percent, only road pieces within 6 m (sign znacka_morton_end 13.6 m away)
    'slope': dict(pos=(5213.6, 4022.8), hdg=69.4),
    # the cold-open hen mark: the road centre line below the gate point [5300, 4075] (which is 10.9 m north of the
    # road), asphalt (asfaltka25 getDir 60.06), measured +16.9 percent uphill to the ENE, cross slope -4.3 percent
    'gate': dict(pos=(5305.4, 4065.6), hdg=60.06),
}
PLAYER_PARK = (4900.0, 3960.0)
# 16 June 1985 (the scout lane's date, new moon): 19:40 puts the sun 4.1 degrees under the horizon on Everon
# (sun.py --lat -40; 19:39 is -3.97). Daylight for the review stills: 10:00.
DUSK = (1985, 6, 16, 19, 40)
DAY = (1985, 6, 16, 10, 0)

MISSION_SQM = """// {title}. Written by tests/gen_hen_tests.py (henlib.py); edit that, not this file.
// Everon (Eden), one civilian player parked away from the test spots; the tests spawn everything else.
version=11;
class Mission
{{
{addons}	randomSeed=4243;
	class Intel
	{{
		viewDistance=1500;
		year=1985;
		month=6;
		day=16;
		hour=17;
		minute=30;
		weather=0.000000;
		weatherForecast=0.000000;
		fog=0.000000;
		fogForecast=0.000000;
	}};
	class Groups
	{{
		items=1;
		class Item0
		{{
			side="CIV";
			class Vehicles
			{{
				items=1;
				class Item0
				{{
					position[]={{{px:.1f},16.0,{pz:.1f}}};
					azimut=0.000000;
					id=0;
					side="CIV";
					vehicle="Civilian";
					player="PLAYER COMMANDER";
					leader=1;
					skill=0.600000;
				}};
			}};
		}};
	}};
}};
class Intro
{{
}};
class OutroWin
{{
}};
class OutroLoose
{{
}};
"""

ADDONS = """	addOns[]=
	{
		"udhen"
	};
	addOnsAuto[]=
	{
		"udhen"
	};
"""

DESCRIPTION = """// {title}. Written by tests/gen_hen_tests.py (henlib.py).
onLoadMission = "{title}";
respawn = 0;
"""

HEN_LIB = r"""// hen_lib.sqf: helpers for the hen tests. Written by tests/gen_hen_tests.py (henlib.py); edit that.
// call compile preprocessFile "hen_lib.sqf" from a test statement.
HL_VERSION = 5;
HL_REF = [0, 0, 0];
hlProbe = "HeliHEmpty" createVehicle [0, 0, 0];
// [x, y] call hlGnd -> the terrain height (kjGround)
hlGnd = { (kjGround [_this select 0, _this select 1]) select 0 };
// [x, y] call hlRoadZ -> the ASL height an object set at [x, y, 0] gets (the road surface on a road)
hlRoadZ = { hlProbe setPos [_this select 0, _this select 1, 0]; (getPosASL hlProbe) select 2 };
// [pos, heading, forward, right] call hlOff -> [x, y, 0]
hlOff = { private ["_p", "_h", "_f", "_r"]; _p = _this select 0; _h = _this select 1; _f = _this select 2; _r = _this select 3; [(_p select 0) + _f * (sin _h) + _r * (cos _h), (_p select 1) + _f * (cos _h) - _r * (sin _h), 0] };
// [unit, tag, [memory points]] call hlFrame -> logs one HF line (see henlib.py)
hlFrame = {
    private ["_u", "_s", "_q", "_p", "_x0", "_y0", "_z0"];
    _u = _this select 0; _s = ""; _x0 = HL_REF select 0; _y0 = HL_REF select 1; _z0 = HL_REF select 2;
    {
        _q = kjPoint [_u, _x];
        if ((count _q) == 3) then {
            _s = _s + format ["%1=%2,%3,%4,%5,%6;", _x, (_q select 0) - _x0, (_q select 1) - _y0, (_q select 2) - _z0,
                ([_q select 0, _q select 1] call hlGnd) - _z0, ([_q select 0, _q select 1] call hlRoadZ) - _z0];
        } else {
            _s = _s + format ["%1=none;", _x];
        };
    } forEach (_this select 2);
    _p = getPosASL _u;
    logInfo format ["HF|%1|%2|%3|%4|%5,%6,%7|%8|%9", _this select 1, triFrameCount, time, getMove _u,
        (_p select 0) - _x0, (_p select 1) - _y0, (_p select 2) - _z0, getDir _u, _s];
};
// [object, tag] call hlObjFrame -> logs one HO line: HO|tag|frame|time|x,y,z (ASL minus HL_REF)|getPos z
hlObjFrame = {
    private ["_p"];
    _p = getPosASL (_this select 0);
    logInfo format ["HO|%1|%2|%3|%4,%5,%6|%7", _this select 1, triFrameCount, time, (_p select 0) - (HL_REF select 0),
        (_p select 1) - (HL_REF select 1), (_p select 2) - (HL_REF select 2), (getPos (_this select 0)) select 2];
};
// [unit, tag, [points], frames] call hlFrames -> one HF line per simulated frame (triSimFrames 1 between)
hlFrames = {
    private ["_n"];
    _n = 0;
    while { _n < (_this select 3) } do { [_this select 0, _this select 1, _this select 2] call hlFrame; triSimFrames 1; _n = _n + 1 };
};
// [eye ASL, target ASL] call hlView -> a triSetView array
hlView = { private ["_e", "_t"]; _e = _this select 0; _t = _this select 1; [_e select 0, _e select 2, _e select 1, (_t select 0) - (_e select 0), (_t select 2) - (_e select 2), (_t select 1) - (_e select 1)] };
// [object, distance, bearing from the object to the eye, eye height, aim height] call hlViewOn -> triSetView array
hlViewOn = {
    private ["_o", "_p", "_d", "_b", "_e"];
    _o = _this select 0; _p = getPosASL _o; _d = _this select 1; _b = _this select 2;
    _e = [(_p select 0) + _d * (sin _b), (_p select 1) + _d * (cos _b), 0];
    _e set [2, ([_e select 0, _e select 1] call hlGnd) + (_this select 3)];
    [_e, [_p select 0, _p select 1, (_p select 2) + (_this select 4)]] call hlView
};
// [object, distance, bearing from the object to the eye, eye height, aim height] call hlViewRel -> triSetView
// array with both heights over the object's own origin (for props off the ground, like the cup on the bags)
hlViewRel = {
    private ["_o", "_p", "_d", "_b"];
    _o = _this select 0; _p = getPosASL _o; _d = _this select 1; _b = _this select 2;
    [[(_p select 0) + _d * (sin _b), (_p select 1) + _d * (cos _b), (_p select 2) + (_this select 3)], [_p select 0, _p select 1, (_p select 2) + (_this select 4)]] call hlView
};
// [unit, memory point, distance, bearing from the point to the eye, eye height over the point] call hlViewPt ->
// triSetView array aimed at the point (the unit origin + 0.3 m when the point is missing)
hlViewPt = {
    private ["_u", "_q", "_d", "_b"];
    _u = _this select 0; _q = kjPoint [_u, _this select 1]; _d = _this select 2; _b = _this select 3;
    if ((count _q) != 3) then { _q = getPosASL _u; _q = [_q select 0, _q select 1, (_q select 2) + 0.3] };
    [[(_q select 0) + _d * (sin _b), (_q select 1) + _d * (cos _b), (_q select 2) + (_this select 4)], _q] call hlView
};
// unit call hlAnimLog -> logs HA lines on every AnimChanged
hlAnimLog = { _this addEventHandler ["AnimChanged", { logInfo format ["HA|%1|%2|%3|%4", time, triFrameCount, _this select 0, _this select 1] }] };
// [pos, radius] call hlNear -> "model@dist;..." of every object within radius (roads included)
hlNear = {
    private ["_s", "_p"];
    _p = _this select 0; _s = "";
    { _s = _s + format ["%1@%2;", _x, (getPos _x) distance [_p select 0, _p select 1, 0]] } forEach (nearestObjects [[_p select 0, _p select 1, 0], [], _this select 1]);
    _s
};
"""

HEN_WATCH = """; hen_watch.sqs: per-frame logger, [unit, tag, [points]] exec "hen_watch.sqs". Written by gen_hen_tests.py.
; While HW_ON logs one HF line a simulated frame (hlFrame in hen_lib.sqf); exits when HW_QUIT or the unit is null.
_u = _this select 0
_t = _this select 1
_p = _this select 2
#w
? HW_QUIT : exit
? isNull _u : exit
? HW_ON : [_u, _t, _p] call hlFrame
~0.001
goto "w"
"""

HEN_OBJWATCH = """; hen_objwatch.sqs: per-frame object logger, [object, tag] exec "hen_objwatch.sqs". Written by gen_hen_tests.py.
; While HW_ON logs one HO line a simulated frame (hlObjFrame); exits when HW_QUIT or the object is null.
_o = _this select 0
_t = _this select 1
#w
? HW_QUIT : exit
? isNull _o : exit
? HW_ON : [_o, _t] call hlObjFrame
~0.001
goto "w"
"""

# The cold-open order through the hen's scripting API (CONTRACT.md "Scripting API"), sim-time waits.
HEN_COLDOPEN = """; hen_coldopen.sqs: [hen, start, mark, bolt heading, look side] exec "hen_coldopen.sqs". Written by gen_hen_tests.py.
; The cold-open order through the hen API (\\udhen\\hen.sqf): place on the verge, walk to the mark, (stops there
; through HenStop), look, peck twice, bolt with the flap-hop; then stop, a hop in place. HEN api lines log each
; call with its return value, sim time and frame. HCO_DONE = true at the end.
_h = _this select 0
_s = _this select 1
_m = _this select 2
_b = _this select 3
_side = _this select 4
HCO_DONE = false
_face = ((_m select 0) - (_s select 0)) atan2 ((_m select 1) - (_s select 1))
_r = [_h, _s, _face] call udHenPlace
logInfo format ["HEN api place %1 %2 ret %3 pos %4 dir %5 move %6", time, triFrameCount, _r, getPosASL _h, getDir _h, getMove _h]
~1.0
_r = [_h, _m] call udHenWalkTo
_tw = time
logInfo format ["HEN api walkto %1 %2 ret %3 mark %4", time, triFrameCount, _r, _m]
@ ((time > _tw + 30) || (_h call udHenArrived))
logInfo format ["HEN api arrived %1 %2 ok %3 pos %4 miss %5 move %6 took %7", time, triFrameCount, _h call udHenArrived, getPosASL _h, [(getPos _h) select 0, (getPos _h) select 1, 0] distance [_m select 0, _m select 1, 0], getMove _h, time - _tw]
~0.6
_r = [_h, _side] call udHenLook
logInfo format ["HEN api look %1 %2 ret %3 side %4 move %5", time, triFrameCount, _r, _side, getMove _h]
~1.6
_r = [_h, 2] call udHenPeck
logInfo format ["HEN api peck %1 %2 ret %3 move %4", time, triFrameCount, _r, getMove _h]
~2.6
HCO_BOLT = [time, triFrameCount]
_r = [_h, _b, true] call udHenBolt
logInfo format ["HEN api bolt %1 %2 ret %3 heading %4 move %5", time, triFrameCount, _r, _b, getMove _h]
~2.5
_r = _h call udHenStop
logInfo format ["HEN api stop %1 %2 ret %3 move %4 pos %5", time, triFrameCount, _r, getMove _h, getPosASL _h]
~2.0
_r = _h call udHenHop
logInfo format ["HEN api hop %1 %2 ret %3 move %4", time, triFrameCount, _r, getMove _h]
~2.0
logInfo format ["HEN api end %1 %2 move %3 pos %4", time, triFrameCount, getMove _h, getPosASL _h]
HCO_DONE = true
exit
"""

HEN_HOP = """; hen_hop.sqs: [object, [k1, k2, ...], dz, n] exec "hen_hop.sqs". Written by gen_hen_tests.py.
; Waits for HL_ARMED, then hops the object dz metres straight up for n simulated frames at the frames
; HL_ARMF + k (HL_ARMF = triFrameCount when the take was armed), with setPosASL, then puts it back exactly.
; Logs HH|up|i|frame|time|posASL and HH|down|... (the frame the script ran in).
_o = _this select 0
_ks = _this select 1
_dz = _this select 2
_n = _this select 3
_i = 0
_ku = 0
_p0 = getPosASL _o
@HL_ARMED
#wait
? _i >= (count _ks) : goto "done"
? (triFrameCount - HL_ARMF) >= (_ks select _i) : goto "up"
~0.001
goto "wait"
#up
_o setPosASL [_p0 select 0, _p0 select 1, (_p0 select 2) + _dz]
_ku = triFrameCount
logInfo format ["HH|up|%1|%2|%3|%4", _i, triFrameCount, time, getPosASL _o]
#hold
~0.001
? (triFrameCount - _ku) < _n : goto "hold"
_o setPosASL _p0
logInfo format ["HH|down|%1|%2|%3|%4", _i, triFrameCount, time, getPosASL _o]
_i = _i + 1
goto "wait"
#done
logInfo format ["HH|done|%1|%2", triFrameCount, time]
exit
"""

TOML = """# {title} (hen build experiment, not a regression lane). Written by {gen}; edit that, not this file.
# Run with tools\\run-hen.ps1 -Test {name}{henflag}. One game, hidden desktop, --nosound.
tags = ["experiment", "hen"]
binary = "PoseidonGame"
mission = "{mission}"
timeout = {timeout}
assert_timeout = {assert_timeout}
extra_args = ["--nosound", "--no-strict", "--width", "{w}", "--height", "{h}"]
"""


def write_missions():
    for name, addons in (('HenLab.Eden', True), ('HenProbe.Eden', False)):
        d = os.path.join(MISSION_DIR, name)
        os.makedirs(d, exist_ok=True)
        title = 'Hen lab' if addons else 'Hen probe (stock)'
        files = {
            'mission.sqm': MISSION_SQM.format(title=title, addons=ADDONS if addons else '', px=PLAYER_PARK[0],
                                              pz=PLAYER_PARK[1]),
            'description.ext': DESCRIPTION.format(title=title),
            'hen_lib.sqf': HEN_LIB,
            'hen_watch.sqs': HEN_WATCH,
            'hen_hop.sqs': HEN_HOP,
            'hen_objwatch.sqs': HEN_OBJWATCH,
        }
        if addons:
            files['hen_coldopen.sqs'] = HEN_COLDOPEN
        for fn, text in files.items():
            with open(os.path.join(d, fn), 'w', newline='\n') as f:
                f.write(text)


class T:
    """one test: a list of top-level SQF statements (one per line, as tri sends them)"""

    def __init__(self, name, title):
        self.name = name
        self.title = title
        self.lines = []

    def a(self, s):
        assert '\n' not in s, s
        self.lines.append(s)

    def c(self, s):
        """one statement inside call { } (a FAIL-shaped value never reaches tri)"""
        self.a('call { %s }' % s)

    def log(self, fmt, *args):
        self.c('logInfo format ["HEN %s"%s]' % (fmt, ''.join(', ' + x for x in args)))

    def shot(self, label):
        """one screenshot, its own top-level statement (a shot inside a longer statement races the capture)"""
        self.a('triScreenshot "%s"' % label)

    def wait(self, secs):
        self.c('HL_T0 = time')
        self.a('triSimUntil { time > HL_T0 + %g }' % secs)

    def frames(self, n):
        while n > 0:
            k = min(n, 600)
            self.a('triSimFrames %d' % k)
            n -= k

    def text(self):
        return '\n'.join(self.lines) + '\n'


def header(t, mission_title, date=DAY, lighting=True, fixed=True):
    t.a('// ' + '=' * 76)
    t.a('//  %s' % t.title)
    t.a('//  Written by gen_hen_tests.py / henlib.py (edit those, not this file). %s.' % mission_title)
    t.a('// ' + '=' * 76)
    t.a('triSimUntil { alive player }')
    t.a('triCaptureAtPresent true')
    t.a('call compile preprocessFile "hen_lib.sqf"')
    t.log('lib %1', 'HL_VERSION')
    if lighting:
        t.c('hlLit = triSetLighting "remastered"; hlPin = triPinObjectDetail 1; logInfo format ["HEN look %1 %2 window %3", hlLit, hlPin, triGetWindowSize]')
    t.a('player allowDammage false')
    t.a('player setCaptive true')
    t.a('removeAllWeapons player')
    t.c('player setPos [%g, %g, 0]' % PLAYER_PARK)
    t.a('enableRadio false')
    t.a('showCinemaBorder false')
    t.c('setDate [%d, %d, %d, %d, %d]' % date)
    t.c('0 setOvercast 0.2; 0 setFog 0; 0 setRain 0')
    t.c('setViewDistance 1500')
    t.c('createCenter civilian; createCenter west; createCenter east; hlGC = createGroup civilian')
    # a mission camera: no HUD; triSetView frames the stills
    t.c('HL_CAM = "camera" camCreate [%g, %g, 30]; HL_CAM cameraEffect ["internal", "back"]; HL_CAM camCommit 0' % PLAYER_PARK)
    t.c('HW_ON = false; HW_QUIT = false; HL_ARMED = false; HL_ARMF = 0')
    if fixed:
        t.c('hlStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["HEN step %1", hlStep]')
    t.frames(30)
    t.date = date
    t.body_start = len(t.lines)


def settle(t, frames=240):
    t.c('hlPz = triPauseGame; hlSet = triSettleScene [%d, 30, 2]; hlSS = triSceneStats; hlPz = triUnpauseGame; logInfo format ["HEN settle %%1 %%2", hlSet, hlSS]' % frames)


def footer(t):
    t.c('HW_QUIT = true')
    t.c('hlStep = triSetFixedStep 0')
    t.log('END %1', 'time')
    t.a('triEndTest')


def write(t, gen, mission='HenLab.Eden', timeout=900, assert_timeout=300, w=1920, h=1080):
    with open(os.path.join(HERE, t.name + '.test.sqf'), 'w', newline='\n') as f:
        f.write(t.text())
    with open(os.path.join(HERE, t.name + '.test.toml'), 'w', newline='\n') as f:
        f.write(TOML.format(title=t.title, gen=gen, name=t.name, henflag=' -Hen' if mission == 'HenLab.Eden' else '',
                            mission=MISSION_REL % mission, timeout=timeout, assert_timeout=assert_timeout, w=w, h=h))
    print('%s: %d statements' % (t.name, len(t.lines)))
