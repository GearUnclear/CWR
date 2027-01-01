"""Shared pieces of the priest tests: the test missions, the SQF helper library, the statement builder.

Used by gen_priest_tests.py. Nothing here runs a game. Adapted from the hen build's henlib.py (read only there).

Missions (written by write_missions()):
  ..\\mission\\PriestLab.Eden    addOns[] = {"udpriest"}: needs the @udpriest mount (run-priest.ps1 -Priest). A mission
                                that names an addon that is not mounted does not boot.
  ..\\mission\\PriestProbe.Eden  the same without addOns[]: stock units only (probes, stock smoke copies).
Both: Everon (world Eden), one civilian player parked far from the test spots (behind the review cameras, out of
frame), nothing else; priest_lib.sqf, priest_watch.sqs and priest_seq.sqs beside mission.sqm.

Log lines the grader reads (game_stdout.log, SCRIPT channel):
  PRIEST <tag> ...                 free-form events (spawn, points present, moves, settle, recordings)
  PF|<tag>|frame|time|move|x,y,z|dir|<pt>=x,y,z,g;...
                                   one frame of a unit: frame = triFrameCount, time = sim time, x, y, z = the unit's
                                   ASL position minus PL_REF; per memory point its ASL position minus PL_REF and
                                   g = kjGround under it minus PL_REF z. "none" when the point does not exist.
                                   A last pseudo point "origin" is the unit's own position and the ground under it.
  PA|<time>|<frame>|<unit>|<move>  AnimChanged
  PG|<tag>|x0,y,step,nx|z,z,z,...    one row of a kjGround grid (absolute ASL)
  PO|<tag>|<type>|<model>|x,y,z|dist   one object near a spot (nearestObjects)
  PS|<label>|time|daytime|overcast|note   a still and the light it was taken in
  PQ|i|move|frame since armed|time|move before|move after   the review sequence (priest_seq.sqs)
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..'))
MISSION_DIR = os.path.join(ROOT, 'mission')
# relative to the priest-build arma_CWR root (run-priest.ps1 makes it absolute in the run copy)
MISSION_REL = 'experiments/characters/priest/mission/%s'

# Spots. 'flat' for the unit tests, 'mark' for the shot. Update from the probe's measurement (infra\NOTES.md "Scout").
SPOTS = {
    # Montignac plateau, open flattened ground west of the village (offline: 45 m from the nearest object, 0 relief
    # over 16 m). Measured in game: see infra\NOTES.md.
    'flat': dict(pos=(4790.0, 7058.0), hdg=165.0),
    # ST-1 mark: the plateau's south lip about 270 m south of the bell tower (zvonice [4940, 7099]), just south of the
    # bush line, the drop to Provins (bearing 152) and Figari (169) in front. Measured in game: see infra\NOTES.md.
    # zz_priest_probe 2026-11-30 (runs\zz_probe1-1130-100618): the first pick [4915, 6832] measured -13.5 percent
    # along with 23 cm relief under his feet (too steep); the grader's pick on the 2.5 m kjGround grid is the crest
    # of the lip at [4900, 6849.5]: -2.9 percent along, -0.8 across, ground 160.98, drops 0.8 m at 10 m, 2.4 m at
    # 20 m, 6.5 m at 40 m in front, nothing within 4 m, nothing within 40 m in front (+-35 deg), 252.7 m from the tower
    'mark': dict(pos=(4900.0, 6849.5), hdg=165.0),
}
TOWER = (4940.0, 7099.0)
PLAYER_PARK = (4600.0, 7350.0)
DAY = (1985, 6, 16, 17, 30)
# blue hour pick for the review takes (16 June 1985), measured by the probe's sweep (infra\NOTES.md "Light"): the
# south sky dips to its darkest at 19:35 (luma 58) and brightens again into a blue upper sky over a rose band;
# 19:50 is the brightest blue-hour sky (99.5, 5x the land) with the figure still dark against it
BLUE = (1985, 6, 16, 19, 50)
TIME_COMPARE = [(19, 20), (19, 45), (20, 0), (20, 5)]
OVERCAST = 0.2

PRIEST_PTS = ['priest_foot_l', 'priest_foot_r', 'priest_hand_l', 'priest_hand_r', 'priest_head', 'priest_hat_top',
              'priest_beard_tip', 'priest_cross', 'priest_hem_f', 'priest_hem_b']
# stock memory points of the man models (Memory LOD of mc civil2stary.p3d): single-point selections
STOCK_PTS = ['stopal', 'stopap', 'lchodidlo', 'pchodidlo', 'lruka', 'pruka', 'hlava', 'pilot', 'hrudnik', 'zebra',
             'bricho']
ALL_PTS = PRIEST_PTS + STOCK_PTS
# what the grader falls back to when a priest point is missing (stand-in model); None = no stock stand-in
FALLBACK = {
    'priest_foot_l': 'stopal', 'priest_foot_r': 'stopap', 'priest_hand_l': 'lruka', 'priest_hand_r': 'pruka',
    'priest_head': 'hlava', 'priest_cross': 'hrudnik', 'priest_hat_top': None, 'priest_beard_tip': None,
    'priest_hem_f': None, 'priest_hem_b': None,
}
# static entry states (anim lane, 11:50): a switchMove into a LOOP holds the playMove queue until the loop's first
# cycle ends; switchMove into these static states instead (stand frame 0 / orans frame 0), the AI blends into the loop
ENTRY = {'PriestStand': 'PriestPlace', 'PriestOrans': 'PriestOransIn'}
STATES = ['PriestStand', 'PriestRaise', 'PriestOrans', 'PriestCry', 'PriestSlump', 'PriestSlumped', 'PriestLower']
LOOPS = ['PriestStand', 'PriestOrans', 'PriestSlumped']
CONNECT = {'PriestRaise': 'PriestOrans', 'PriestCry': 'PriestOrans', 'PriestSlump': 'PriestSlumped',
           'PriestLower': 'PriestStand'}
# contract lengths (s), used for how long to log; the grader measures the real ones
LENGTH = {'PriestStand': 6.0, 'PriestRaise': 3.0, 'PriestOrans': 5.0, 'PriestCry': 3.0, 'PriestSlump': 3.5,
          'PriestSlumped': 6.0, 'PriestLower': 2.5}
# stock stand-ins for the zz_stock smoke copies (mechanics only; no verdict on the look)
STOCK_MOVES = {'PriestPlace': 'Civil', 'PriestOransIn': 'FXangel', 'PriestStand': 'Civil', 'PriestRaise': 'FXangel', 'PriestOrans': 'FXangel', 'PriestCry': 'FXangel2',
               'PriestSlump': 'Civil', 'PriestSlumped': 'Civil', 'PriestLower': 'Civil'}

MISSION_SQM = """// {title}. Written by tests/gen_priest_tests.py (priestlib.py); edit that, not this file.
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
		weather=0.200000;
		weatherForecast=0.200000;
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
					position[]={{{px:.1f},136.0,{pz:.1f}}};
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
		"udpriest"
	};
	addOnsAuto[]=
	{
		"udpriest"
	};
"""

DESCRIPTION = """// {title}. Written by tests/gen_priest_tests.py (priestlib.py).
onLoadMission = "{title}";
respawn = 0;
"""

PRIEST_LIB = r"""// priest_lib.sqf: helpers for the priest tests. Written by tests/gen_priest_tests.py (priestlib.py); edit that.
// call compile preprocessFile "priest_lib.sqf" from a test statement.
PL_VERSION = 1;
PL_REF = [0, 0, 0];
// [x, y] call plGnd -> the terrain height (kjGround)
plGnd = { (kjGround [_this select 0, _this select 1]) select 0 };
// [pos, heading, forward, right] call plOff -> [x, y, 0]
plOff = { private ["_p", "_h", "_f", "_r"]; _p = _this select 0; _h = _this select 1; _f = _this select 2; _r = _this select 3; [(_p select 0) + _f * (sin _h) + _r * (cos _h), (_p select 1) + _f * (cos _h) - _r * (sin _h), 0] };
// [unit, tag, [memory points]] call plFrame -> logs one PF line (see priestlib.py)
plFrame = {
    private ["_u", "_s", "_q", "_p", "_x0", "_y0", "_z0"];
    _u = _this select 0; _s = ""; _x0 = PL_REF select 0; _y0 = PL_REF select 1; _z0 = PL_REF select 2;
    {
        _q = kjPoint [_u, _x];
        if ((count _q) == 3) then {
            _s = _s + format ["%1=%2,%3,%4,%5;", _x, (_q select 0) - _x0, (_q select 1) - _y0, (_q select 2) - _z0,
                ([_q select 0, _q select 1] call plGnd) - _z0];
        } else {
            _s = _s + format ["%1=none;", _x];
        };
    } forEach (_this select 2);
    _p = getPosASL _u;
    _s = _s + format ["origin=%1,%2,%3,%4;", (_p select 0) - _x0, (_p select 1) - _y0, (_p select 2) - _z0, ([_p select 0, _p select 1] call plGnd) - _z0];
    logInfo format ["PF|%1|%2|%3|%4|%5,%6,%7|%8|%9", _this select 1, triFrameCount, time, getMove _u,
        (_p select 0) - _x0, (_p select 1) - _y0, (_p select 2) - _z0, getDir _u, _s];
};
// [unit, tag, [points], frames] call plFrames -> one PF line per simulated frame (triSimFrames 1 between)
plFrames = {
    private ["_n"];
    _n = 0;
    while { _n < (_this select 3) } do { [_this select 0, _this select 1, _this select 2] call plFrame; triSimFrames 1; _n = _n + 1 };
};
// [unit, [points]] call plHave -> "name:1;name:0;..." which memory points the unit's model has
plHave = { private ["_s", "_k", "_u"]; _s = ""; _u = _this select 0; { _k = 0; if ((count (kjPoint [_u, _x])) == 3) then { _k = 1 }; _s = _s + format ["%1:%2;", _x, _k] } forEach (_this select 1); _s };
// [eye ASL, target ASL] call plView -> a triSetView array
plView = { private ["_e", "_t"]; _e = _this select 0; _t = _this select 1; [_e select 0, _e select 2, _e select 1, (_t select 0) - (_e select 0), (_t select 2) - (_e select 2), (_t select 1) - (_e select 1)] };
// [object, distance, bearing from the object to the eye, eye height over the OBJECT's feet, aim height] call plViewOn
// -> a triSetView array (eye height measured from the object's ground, so a camera uphill of him stays at his chest)
plViewOn = {
    private ["_o", "_p", "_d", "_b", "_e", "_g"];
    _o = _this select 0; _p = getPosASL _o; _d = _this select 1; _b = _this select 2; _g = [_p select 0, _p select 1] call plGnd;
    _e = [(_p select 0) + _d * (sin _b), (_p select 1) + _d * (cos _b), _g + (_this select 3)];
    if ((_e select 2) < (([_e select 0, _e select 1] call plGnd) + 0.25)) then { _e set [2, ([_e select 0, _e select 1] call plGnd) + 0.25] };
    [_e, [_p select 0, _p select 1, _g + (_this select 4)]] call plView
};
// [object, distance, bearing to the eye, eye height over his feet, pitch deg (negative = down), fov] call plCamOn
// -> puts PL_CAM there looking along the bearing back at him with that pitch (aim point 60 m out), commits at once
plCamOn = {
    private ["_o", "_p", "_d", "_b", "_g", "_e", "_h", "_t"];
    _o = _this select 0; _p = getPosASL _o; _d = _this select 1; _b = _this select 2; _g = [_p select 0, _p select 1] call plGnd;
    _e = [(_p select 0) + _d * (sin _b), (_p select 1) + _d * (cos _b), _g + (_this select 3)];
    if ((_e select 2) < (([_e select 0, _e select 1] call plGnd) + 0.25)) then { _e set [2, ([_e select 0, _e select 1] call plGnd) + 0.25] };
    _h = ((_p select 0) - (_e select 0)) atan2 ((_p select 1) - (_e select 1));
    _t = [(_e select 0) + 60 * (sin _h), (_e select 1) + 60 * (cos _h), (_e select 2) + 60 * (tan (_this select 4))];
    PL_CAM camSetPos [_e select 0, _e select 1, (_e select 2) - ([_e select 0, _e select 1] call plGnd)];
    PL_CAM camSetTarget [_t select 0, _t select 1, (_t select 2) - ([_t select 0, _t select 1] call plGnd)];
    PL_CAM camSetFov (_this select 5);
    PL_CAM camCommit 0;
    logInfo format ["PRIEST cam eye %1 heading %2 pitch %3 fov %4 eyeOverFeet %5 eyeOverGround %6", _e, _h, _this select 4, _this select 5, _this select 3, (_e select 2) - ([_e select 0, _e select 1] call plGnd)];
    [_e, _t]
};
// unit call plAnimLog -> logs PA lines on every AnimChanged
plAnimLog = { _this addEventHandler ["AnimChanged", { logInfo format ["PA|%1|%2|%3|%4", time, triFrameCount, _this select 0, _this select 1] }] };
// [tag, x0, y0, step, nx, ny] call plGrid -> one PG line per row of kjGround heights (absolute ASL):
// PG|tag|x0,y,step,nx|z,z,z,...
plGrid = {
    private ["_s", "_i", "_j", "_x0", "_y0", "_st"];
    _x0 = _this select 1; _y0 = _this select 2; _st = _this select 3; _j = 0;
    while { _j < (_this select 5) } do {
        _i = 0; _s = "";
        while { _i < (_this select 4) } do { _s = _s + format ["%1,", [_x0 + _i * _st, _y0 + _j * _st] call plGnd]; _i = _i + 1 };
        logInfo format ["PG|%1|%2,%3,%4,%5|%6", _this select 0, _x0, _y0 + _j * _st, _st, _this select 4, _s];
        _j = _j + 1;
    };
};
// [tag, [x, y], radius] call plNear -> one PO line per object within radius (roads and plants included)
plNear = {
    private ["_p", "_q"];
    _p = _this select 1;
    { _q = getPosASL _x; logInfo format ["PO|%1|%2|%3|%4,%5,%6|%7", _this select 0, typeOf _x, _x, _q select 0, _q select 1, _q select 2, [(_q select 0), (_q select 1), 0] distance [_p select 0, _p select 1, 0]] } forEach (nearestObjects [[_p select 0, _p select 1, 0], [], _this select 2]);
};
// [unit, move] call PL_DO -> issue one priest move (redefined by a test: playMove, switchMove or the pbo API)
PL_DO = { (_this select 0) playMove (_this select 1) };
"""

PRIEST_WATCH = """; priest_watch.sqs: per-frame logger, [unit, tag, [points]] exec "priest_watch.sqs". Written by gen_priest_tests.py.
; While PW_ON logs one PF line a simulated frame (plFrame in priest_lib.sqf); exits when PW_QUIT or the unit is null.
_u = _this select 0
_t = _this select 1
_p = _this select 2
#w
? PW_QUIT : exit
? isNull _u : exit
? PW_ON : [_u, _t, _p] call plFrame
~0.001
goto "w"
"""

# The review take's move sequence, on exact frames after the take was armed (PL_ARMF), like the hen's hen_hop.sqs.
PRIEST_SEQ = """; priest_seq.sqs: [unit, [[k, move], [k, move], ...]] exec "priest_seq.sqs". Written by gen_priest_tests.py.
; Waits for PL_ARMED, then at frame PL_ARMF + k issues each move through PL_DO (playMove unless the test redefined
; it). Logs PQ|i|move|frame|time|getMove before and after. PL_SEQDONE = true after the last one.
_u = _this select 0
_q = _this select 1
_i = 0
PL_SEQDONE = false
@PL_ARMED
#wait
? _i >= (count _q) : goto "done"
? (triFrameCount - PL_ARMF) >= ((_q select _i) select 0) : goto "go"
~0.001
goto "wait"
#go
_m0 = getMove _u
[_u, (_q select _i) select 1] call PL_DO
logInfo format ["PQ|%1|%2|%3|%4|%5|%6", _i, (_q select _i) select 1, triFrameCount - PL_ARMF, time, _m0, getMove _u]
_i = _i + 1
goto "wait"
#done
PL_SEQDONE = true
exit
"""

TOML = """# {title} (priest build experiment, not a regression lane). Written by {gen}; edit that, not this file.
# Run with tools\\run-priest.ps1 -Test {name}{flag}. One game, hidden desktop, --nosound.
tags = ["experiment", "priest"]
binary = "PoseidonGame"
mission = "{mission}"
timeout = {timeout}
assert_timeout = {assert_timeout}
extra_args = ["--nosound", "--no-strict", "--width", "{w}", "--height", "{h}"]
"""


def write_missions():
    for name, addons in (('PriestLab.Eden', True), ('PriestProbe.Eden', False)):
        d = os.path.join(MISSION_DIR, name)
        os.makedirs(d, exist_ok=True)
        title = 'Priest lab' if addons else 'Priest probe (stock)'
        files = {
            'mission.sqm': MISSION_SQM.format(title=title, addons=ADDONS if addons else '', px=PLAYER_PARK[0],
                                              pz=PLAYER_PARK[1]),
            'description.ext': DESCRIPTION.format(title=title),
            'priest_lib.sqf': PRIEST_LIB,
            'priest_watch.sqs': PRIEST_WATCH,
            'priest_seq.sqs': PRIEST_SEQ,
        }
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
        self.c('logInfo format ["PRIEST %s"%s]' % (fmt, ''.join(', ' + x for x in args)))

    def shot(self, label, note=''):
        """one screenshot, its own top-level statement (a shot inside a longer statement races the capture)"""
        self.c('logInfo format ["PS|%s|%%1|%%2|%%3|%s", time, daytime, PL_OC]' % (label, note))
        self.a('triScreenshot "%s"' % label)

    def wait(self, secs):
        self.c('PL_T0 = time')
        self.a('triSimUntil { time > PL_T0 + %g }' % secs)

    def frames(self, n):
        while n > 0:
            k = min(n, 600)
            self.a('triSimFrames %d' % k)
            n -= k

    def text(self):
        return '\n'.join(self.lines) + '\n'


def header(t, mission_title, date=DAY, view=1500, overcast=OVERCAST):
    t.a('// ' + '=' * 76)
    t.a('//  %s' % t.title)
    t.a('//  Written by gen_priest_tests.py / priestlib.py (edit those, not this file). %s.' % mission_title)
    t.a('// ' + '=' * 76)
    t.a('triSimUntil { alive player }')
    t.a('triCaptureAtPresent true')
    t.a('call compile preprocessFile "priest_lib.sqf"')
    t.log('lib %1', 'PL_VERSION')
    t.c('plLit = triSetLighting "remastered"; plPin = triPinObjectDetail 1; logInfo format ["PRIEST look %1 %2 window %3", plLit, plPin, triGetWindowSize]')
    t.a('player allowDammage false')
    t.a('player setCaptive true')
    t.a('removeAllWeapons player')
    t.c('player setPos [%g, %g, 0]' % PLAYER_PARK)
    t.a('enableRadio false')
    t.a('showCinemaBorder false')
    t.c('setDate [%d, %d, %d, %d, %d]' % date)
    t.c('0 setOvercast %g; 0 setFog 0; 0 setRain 0; PL_OC = %g' % (overcast, overcast))
    t.c('setViewDistance %d; PL_VD = %d' % (view, view))
    t.c('createCenter civilian; createCenter west; createCenter east')
    # a mission camera: no HUD; triSetView frames the stills, PL_CAM the recorded takes
    t.c('PL_CAM = "camera" camCreate [%g, %g, 30]; PL_CAM cameraEffect ["internal", "back"]; PL_CAM camCommit 0' % PLAYER_PARK)
    t.c('PW_ON = false; PW_QUIT = false; PL_ARMED = false; PL_ARMF = 0')
    t.c('plStep = triSetFixedStep 0.0333333; setAccTime 1; logInfo format ["PRIEST step %1", plStep]')
    t.frames(30)


def settle(t, frames=240):
    t.c('plPz = triPauseGame; plSet = triSettleScene [%d, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle %%1 %%2", plSet, plSS]' % frames)


def footer(t):
    t.c('PW_QUIT = true')
    t.c('plStep = triSetFixedStep 0')
    t.log('END %1', 'time')
    t.a('triEndTest')


def write(t, gen, mission='PriestLab.Eden', timeout=900, assert_timeout=600, w=1920, h=1080):
    with open(os.path.join(HERE, t.name + '.test.sqf'), 'w', newline='\n') as f:
        f.write(t.text())
    with open(os.path.join(HERE, t.name + '.test.toml'), 'w', newline='\n') as f:
        f.write(TOML.format(title=t.title, gen=gen, name=t.name, flag=' -Priest' if mission == 'PriestLab.Eden' else '',
                            mission=MISSION_REL % mission, timeout=timeout, assert_timeout=assert_timeout, w=w, h=h))
    print('%s: %d statements' % (t.name, len(t.lines)))
