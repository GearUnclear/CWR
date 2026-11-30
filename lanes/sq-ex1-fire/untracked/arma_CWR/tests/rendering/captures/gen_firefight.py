"""EX1-FIRE live firefight scenes (PERF-PLAN EXP-S1, EXP-S2).

    python -I gen_firefight.py --out <dir> [--order 0,1,2,...] [--windows 20] [--name fire_a]
                               [--scenes q12,q23,n50_12,...] [--smoke] [--pin 1]

Writes <name>.test.sqf/.toml and capture_lib.sqf. A timing test, not a regression test: run
it through the perf squad's queue. Mission: tests/integration/missions/guerrilla_native.abel, so
the native Guerrilla services (zones, garrisons, traffic, undercover) tick during the fight.

Stage: the crossroads town on Abel at about [7134, 8962]. Resistance comes in along the north-east
road, the occupier along the south-west road, groups of ten (riflemen, two machine gunners, a rocket
man, an officer), real AI with RED combat mode and damage on, ordered into the crossroads. Replacement
groups walk in at the window boundaries, so the head count holds through the casualties; dead men
stay where they fall until the scene ends. A three-truck convoy runs the north-west to south-east road
through the fight and a burning wreck and a fire stand in the street. The camera is a man's eye at
the south-east edge of town, looking at the crossroads with the island behind it, 4,500 m view.

Scenes, each at 12:00 and 23:00 of a moonless July day:
  qNN      the same view with nobody in it (the floor the fight sits on)
  nA_HH    A AI (convoy drivers included)
  stress   EXP-S2, 23:00 only: two teams of six that cannot be hurt, fixed in place, shooting across
           the street within 30 m of the camera, two wrecks burning within 30 m. Windows alternate
           combat lights on and off (remastered,combatLights=0,combatShadows=0). --scale 2 makes the GPU
           the limit, so its sections hold GPU work and not submission gaps.
  ruin     a quiet noon view, then the four nearest houses destroyed one by one (setDammage 1), two
           windows and a still after each: what a ruin costs for good.
  loud_HH  the fight in full view, an upper bound for the combat particle and record items: fixed men
           that cannot be hurt, mostly machine gunners, six teams a side facing across the street the
           camera looks down, seven extra wrecks and fires on top of the usual two. Far more fire and
           smoke than any walking fight here. loudmM_HH has M men, loudmMf0_HH leaves the extra
           wrecks and fires out: the sweep that shows which of the two the cost follows.
           Do not run it as it stands: during its first timed job (2026-11-06) the owner heard the game
           freeze with a terrible sound and had it killed. See the EX1-FIRE lane's REPORT.txt.
  nA_HHd   as nA_HH, but after window 6 the fog drifts from 0 to 0.02 over a minute, the way the
           world's own weather walk does: the proof of what turns the day's cheap fog march off.

Weather: capBegin's "0 setOvercast" and "0 setFog" zero the time to the next weather change, so the
next step draws a random target and the fog can drift up for the rest of the scene. Fog over 0.001
turns the noon march into the night one, four times dearer. Every scene now pins the weather for a day
(--no-pin-weather gives the old behaviour) and logs AI sight's air at each window boundary (event=wx).

Reading per window of 256 frames: the rings triPerfRing, triGpuRing and triSimRing (one CSV each,
labelled <scene>_w<k>), event=meas, triSimStats, and one event=fight line with the head count.
The next window's timers are reset in the same statement as the dump, so the gap holds a few frames.
"""
import argparse
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import capgen  # noqa: E402

TOWN = dict(cx=7134, cz=8962)
CAM = dict(x=7170, z=8915, eye=1.75, h=322, p=1)
DATES = {"12": [1985, 7, 12, 12, 0], "23": [1985, 7, 12, 23, 0]}
VD = 4500
OFF = "remastered,combatLights=0,combatShadows=0"
CPU_TIMERS = [True]
PIN_WEATHER = [True]
LOUD_WRECKS = [(36, 7), (52, -9), (68, 8)]
LOUD_FIRES = [(30, 4), (44, -6), (58, 5), (72, -5)]
LOUD_TEAMS = [(16, -14, 0), (24, -14, 0), (32, -14, 0), (40, -14, 0), (48, -14, 0), (56, -14, 0),
              (20, 12, 1), (28, 12, 1), (36, 12, 1), (44, 12, 1), (52, 12, 1), (60, 12, 1)]

HELPERS = r'''
capTimerReset = { capGpuOff = triGpuTimes false; capGpuOn = triGpuTimes true; capPerfRes = triPerfReset 0 }
capMeas = {
    capGpu = triGpuTimes true;
    capPerf = triPerfStats 0;
    format ["view=%1;event=meas;label=%2;mode=%3;lit=%4;fps=%5;%6;perf=%7;gpu=%8", capView, _this, capModeName, capLit, triFps, triSceneStats, capPerf, capGpu] call capLog;
}
capBurn = { if (not (isNull capFire)) then { capFire inflame true }; if (not (isNull capBurnV)) then { capBurnV inflame true }; { _x inflame true } forEach fbWrecks }

fbCX = 7134
fbCZ = 8962
fbRally = [[7232, 9031], [7030, 8902]]
fbConvoyFrom = [6868, 9189]
fbConvoyTo = [7302, 8833, 0]
fbGroups = []
fbMen = []
fbCars = []
fbTarget = 0
fbSpawned = 0
fbConvoyG = grpNull
fbConvoyRuns = 0
fbFixed = false

fbRosterA = [["OfficerG", "SoldierGB"], ["SoldierGB"], ["SoldierGMG", "SoldierGB"], ["SoldierGB"], ["SoldierGLAW", "SoldierGB"], ["SoldierGB"], ["SoldierGMG", "SoldierGB"], ["SoldierGB"], ["SoldierGB"], ["SoldierGB"]]
fbRosterB = [["OfficerE", "SoldierEB"], ["SoldierEB"], ["SoldierEMG", "SoldierEB"], ["SoldierEB"], ["SoldierELAW", "SoldierEB"], ["SoldierEB"], ["SoldierEMG", "SoldierEB"], ["SoldierEB"], ["SoldierEB"], ["SoldierEB"]]
fbRosterA0 = fbRosterA
fbRosterB0 = fbRosterB
fbRosterAL = [["SoldierGMG", "SoldierGB"], ["SoldierGMG", "SoldierGB"], ["SoldierGB"], ["SoldierGMG", "SoldierGB"], ["SoldierGMG", "SoldierGB"], ["SoldierGB"], ["SoldierGMG", "SoldierGB"], ["SoldierGMG", "SoldierGB"], ["SoldierGB"], ["SoldierGMG", "SoldierGB"]]
fbRosterBL = [["SoldierEMG", "SoldierEB"], ["SoldierEMG", "SoldierEB"], ["SoldierEB"], ["SoldierEMG", "SoldierEB"], ["SoldierEMG", "SoldierEB"], ["SoldierEB"], ["SoldierEMG", "SoldierEB"], ["SoldierEMG", "SoldierEB"], ["SoldierEB"], ["SoldierEMG", "SoldierEB"]]
fbWrecks = []

// [side 0|1, x, z, size, destX, destZ] call fbSpawnGroup -> the group
fbSpawnGroup = {
    private ["_side", "_x0", "_z0", "_size", "_g", "_ros", "_k", "_cls", "_mag"];
    _side = _this select 0;
    _x0 = _this select 1;
    _z0 = _this select 2;
    _size = _this select 3;
    if (_side == 0) then { _g = createGroup resistance; _ros = fbRosterA } else { _g = createGroup east; _ros = fbRosterB };
    _k = 0;
    while { _k < _size } do {
        _cls = (_ros select (_k mod 10)) call capPick;
        capNewUnit = objNull;
        _cls createUnit [[_x0 + 3 * (_k mod 5), _z0 + 3 * (_k / 5 - ((_k / 5) mod 1)), 0], _g, "capNewUnit = this", 0.6, "PRIVATE"];
        if (not (isNull capNewUnit)) then {
            fbMen = fbMen + [capNewUnit];
            if (fbFixed) then { capNewUnit allowDamage false; capNewUnit disableAI "MOVE" };
        };
        _k = _k + 1;
    };
    _g setCombatMode "RED";
    _g setBehaviour "AWARE";
    _g setSpeedMode "FULL";
    if (not fbFixed) then { (leader _g) doMove [_this select 4, _this select 5, 0] };
    fbGroups = fbGroups + [[_g, _side]];
    fbSpawned = fbSpawned + _size;
    _g
}

// A group for side `_this` at its rally point, some way along the front, ordered to the crossroads.
fbReinforce = {
    private ["_r", "_ox", "_oz", "_size"];
    _r = fbRally select (_this select 0);
    _size = _this select 1;
    _ox = 80 - random 160;
    _oz = 80 - random 160;
    [_this select 0, (_r select 0) + _ox, (_r select 1) - _ox * 0.5 + _oz * 0.2, _size, fbCX + 50 - random 100, fbCZ + 50 - random 100] call fbSpawnGroup;
}

// Three trucks, a driver each, down the road through the fight.
fbConvoy = {
    private ["_k", "_v", "_px", "_pz"];
    fbConvoyG = createGroup east;
    fbConvoyRuns = fbConvoyRuns + 1;
    _k = 0;
    while { _k < 3 } do {
        _px = (fbConvoyFrom select 0) - 18 * _k * 0.76;
        _pz = (fbConvoyFrom select 1) + 18 * _k * 0.65;
        _v = (["Ural", "Truck5t"] call capPick) createVehicle [_px, _pz, 0];
        _v setDir 130;
        fbCars = fbCars + [_v];
        capNewUnit = objNull;
        "SoldierEB" createUnit [[_px + 6, _pz, 0], fbConvoyG, "capNewUnit = this", 0.6, "PRIVATE"];
        if (not (isNull capNewUnit)) then { capNewUnit moveInDriver _v; fbMen = fbMen + [capNewUnit] };
        _k = _k + 1;
    };
    fbConvoyG setCombatMode "BLUE";
    fbConvoyG setBehaviour "SAFE";
    fbConvoyG setSpeedMode "NORMAL";
    (leader fbConvoyG) doMove fbConvoyTo;
    format ["view=%1;event=convoy;run=%2", capView, fbConvoyRuns] call capLog;
}

// [total AI] call fbStart: the whole fight, both sides at once, convoy included.
fbStart = {
    private ["_n", "_side", "_rem", "_size", "_k", "_r", "_ox"];
    _n = _this select 0;
    fbTarget = _n / 2;
    _side = 0;
    while { _side < 2 } do {
        _rem = fbTarget;
        if (_side == 1) then { _rem = _rem - 3 };
        _k = 0;
        while { _rem > 0 } do {
            _size = 10;
            if (_rem < 10) then { _size = _rem };
            _r = fbRally select _side;
            _ox = 45 * (_k - 2.5);
            [_side, (_r select 0) + _ox, (_r select 1) - _ox * 1.3, _size, fbCX + 50 - random 100, fbCZ + 50 - random 100] call fbSpawnGroup;
            _rem = _rem - _size;
            _k = _k + 1;
        };
        _side = _side + 1;
    };
    [] call fbConvoy;
    format ["view=%1;event=fightstart;n=%2;men=%3;groups=%4", capView, _n, count fbMen, count fbGroups] call capLog;
}

// The window boundary: count heads, send replacements, top up ammunition, log.
fbTick = {
    private ["_a", "_b", "_e", "_c", "_dead", "_drv", "_need", "_v"];
    _a = 0;
    _b = 0;
    { _e = _x; _c = {alive _x} count (units (_e select 0)); if ((_e select 1) == 0) then { _a = _a + _c } else { _b = _b + _c } } forEach fbGroups;
    _drv = {alive _x} count (units fbConvoyG);
    _dead = (count fbMen) - _a - _b - _drv;
    format ["view=%1;event=fight;label=%2;a=%3;b=%4;drivers=%5;dead=%6;frame=%7;t=%8;spawned=%9", capView, _this, _a, _b, _drv, _dead, triFrameCount, time, fbSpawned] call capLog;
    format ["view=%1;event=wx;label=%2;sight=%3", capView, _this, triFogSight [[7134, 8962, 1.7], [7170, 8915, 1.7]]] call capLog;
    if ((count fbGroups) > 0) then { format ["view=%1;event=where;g0=%2;gN=%3;convoy=%4;beh=%5", capView, getPos (leader ((fbGroups select 0) select 0)), getPos (leader ((fbGroups select ((count fbGroups) - 1)) select 0)), getPos (leader fbConvoyG), behaviour (leader ((fbGroups select 0) select 0))] call capLog };
    if (fbTarget > 0) then {
        _need = fbTarget - _a;
        if (_need >= 5) then { if (_need > 10) then { _need = 10 }; [0, _need] call fbReinforce };
        _need = fbTarget - 3 - _b;
        if (_need >= 5) then { if (_need > 10) then { _need = 10 }; [1, _need] call fbReinforce };
        if (_drv == 0) then { [] call fbConvoy };
        if ((leader fbConvoyG) distance fbConvoyTo < 60) then { { _v = vehicle _x; deleteVehicle _x; deleteVehicle _v } forEach (units fbConvoyG); [] call fbConvoy };
    };
    { if (alive _x) then { if ((count (magazines _x)) > 0) then { if ((count (magazines _x)) < 3) then { _x addMagazine ((magazines _x) select 0) } } } } forEach fbMen;
}

// Everything the fight left behind.
fbStop = {
    { deleteVehicle _x } forEach fbMen;
    { deleteVehicle _x } forEach fbCars;
    fbMen = [];
    fbCars = [];
    fbGroups = [];
    fbTarget = 0;
    fbFixed = false;
    fbRosterA = fbRosterA0;
    fbRosterB = fbRosterB0;
    { deleteVehicle _x } forEach fbWrecks;
    fbWrecks = [];
}

// [forward, right, side] call fbTeam: six fixed men near the camera.
fbTeam = {
    private ["_p"];
    _p = [_this select 0, _this select 1] call capRel;
    [_this select 2, _p select 0, _p select 1, 6, 0, 0] call fbSpawnGroup;
}
'''

RING = ('call {{ format ["view=%1;event=ring;label={lab}", capView] call capLog; '
        'capRing = triPerfRing [{frames}, "{lab}"]; capGRing = triGpuRing [{frames}, "{lab}"]; '
        'capSRing = triSimRing [{frames}, "{lab}"]; '
        'format ["view=%1;event=ringres;label={lab};cpu=%2;gpu=%3;sim=%4", capView, capRing, capGRing, capSRing] call capLog; '
        '"{lab}" call capMeas; format ["view=%1;event=sim;label={lab};%2", capView, triSimStats] call capLog; '
        '"{lab}" call fbTick; {extra}[] call capBurn; [] call capTimerReset }}')

WRECK = ['capBurnV = [["Ural", "Truck5t"], 42, 8, 30, "veh"] call capSpawn;',
         'if (not (isNull capBurnV)) then { capBurnV allowDamage true; capBurnV setDammage 1; capBurnV inflame true };',
         'capFire = [["Fire"], 30, -9, 0, "veh"] call capSpawn;',
         'if (not (isNull capFire)) then { capFire inflame true };']
WRECK2 = ['capBurn2 = [["Ural", "Truck5t"], 24, -10, 80, "veh"] call capSpawn;',
          'if (not (isNull capBurn2)) then { capBurn2 allowDamage true; capBurn2 setDammage 1; capBurn2 inflame true };']


def view(name, hour):
    return dict(name=name, x=CAM["x"], z=CAM["z"], eye=CAM["eye"], h=CAM["h"], p=CAM["p"], date=DATES[hour], vd=VD,
                overcast=0.15)


def stage(name, hour, pin, props):
    v = view(name, hour)
    out = [f"\n// ---- {name}"]
    out += capgen.begin(v, name)
    out.append(f"call {{ capDetail = {pin} }}")
    if PIN_WEATHER[0]:
        out.append('call { 86400 setFog 0; 86400 setOvercast 0.15 }')
    out.append(f'call {{ player setPos [{CAM["x"]} + 2, {CAM["z"]} - 2, 0] }}')
    if props:
        out.append("call {")
        out += ["    " + s for s in props]
        out.append("}")
    out.append("triSimFrames 150")
    out.append('"remastered" call capMode')
    out.append("[] call capBurn")
    if CPU_TIMERS[0]:
        out.append('call { capCpu = triCpuStats true }')
    return out, v


def windows(name, n, frames, extra=lambda k: ""):
    out = ["[] call capTimerReset"]
    for k in range(1, n + 1):
        out.append(f"triSimFrames {frames}")
        out.append(RING.format(lab=f"{name}_w{k}", frames=frames, extra=extra(k)))
    return out


def fog_drift(k):
    return "60 setFog 0.02; " if k == 6 else ""


def scene_quiet(hour, n, frames, pin):
    name = f"q{hour}"
    out, v = stage(name, hour, pin, WRECK)
    out.append("triSimFrames 120")
    out += windows(name, n, frames)
    out.append("triSimFrames 3")
    out.append(f'triScreenshot "{name}"')
    out.append(f'"{name}" call capRecord')
    out += capgen.end(v)
    return out


def scene_fight(ai, hour, n, frames, pin, warm, drift=False):
    name = f"n{ai}_{hour}" + ("d" if drift else "")
    out, v = stage(name, hour, pin, WRECK)
    out.append(f"[{ai}] call fbStart")
    left = warm
    while left > 0:
        step = min(left, 600)
        out.append(f"triSimFrames {step}")
        left -= step
    out.append(f'"{name}_warm" call fbTick')
    half = n // 2
    out += windows(name, half, frames, fog_drift if drift else (lambda k: ""))
    out.append("triSimFrames 3")
    out.append(f'triScreenshot "{name}__a"')
    out.append(f'"{name}__a" call capRecord')
    # the second half keeps counting on from the first
    rest = ["[] call capTimerReset"]
    for k in range(half + 1, n + 1):
        rest.append(f"triSimFrames {frames}")
        rest.append(RING.format(lab=f"{name}_w{k}", frames=frames, extra=""))
    out += rest
    out.append("triSimFrames 3")
    out.append(f'triScreenshot "{name}__b"')
    out.append(f'"{name}__b" call capRecord')
    out.append("[] call fbStop")
    out += capgen.end(v)
    out.append("triSimFrames 120")
    return out


def scene_stress(n, frames, pin, scale=1.0):
    name = "stress_23"
    out, v = stage(name, "23", pin, WRECK + WRECK2)
    # at render scale 2 the GPU is the limit, so its sections hold GPU work and not submission gaps
    out.append(f"call {{ capScRes = triSetRenderScale {scale} }}")
    out.append("call { fbFixed = true }")
    out.append("[16, -16, 0] call fbTeam")
    out.append("[20, 14, 1] call fbTeam")
    out.append('call { format ["view=%1;event=stress;men=%2", capView, count fbMen] call capLog }')
    out.append("triSimFrames 300")
    out.append("triSimFrames 300")
    out.append("[] call capTimerReset")
    for k in range(1, 2 * n + 1):
        lit = "on" if k % 2 else "off"
        setting = "remastered" if lit == "on" else OFF
        lab = f"{name}_{lit}_w{(k + 1) // 2}"
        out.append(f'call {{ capLit = triSetLighting "{setting}"; capModeName = "{lit}" }}')
        out.append("triSimFrames 40")
        out.append("[] call capTimerReset")
        out.append(f"triSimFrames {frames}")
        out.append(RING.format(lab=lab, frames=frames, extra=""))
    out.append('call { capLit = triSetLighting "remastered"; capModeName = "remastered" }')
    out.append("call { capScRes = triSetRenderScale 1.0 }")
    out.append("triSimFrames 30")
    out.append(f'triScreenshot "{name}"')
    out.append(f'"{name}" call capRecord')
    out.append("[] call fbStop")
    out.append("call { if (not (isNull capBurn2)) then { deleteVehicle capBurn2 } }")
    out += capgen.end(v)
    out.append("triSimFrames 120")
    return out


def scene_loud(name, hour, n, frames, pin, men=72, fires=True):
    """The fight in full view: fixed men that cannot be hurt across the street, wrecks and fires burning."""
    wrecks = []
    for k, (fwd, right) in enumerate(LOUD_WRECKS if fires else []):
        wrecks += [f'fbW = [["Ural", "Truck5t"], {fwd}, {right}, {40 + 30 * k}, "veh"] call capSpawn;',
                   'if (not (isNull fbW)) then { fbW allowDamage true; fbW setDammage 1; fbW inflame true; fbWrecks = fbWrecks + [fbW] };']
    for fwd, right in LOUD_FIRES if fires else []:
        wrecks += [f'fbW = [["Fire"], {fwd}, {right}, 0, "veh"] call capSpawn;',
                   'if (not (isNull fbW)) then { fbW inflame true; fbWrecks = fbWrecks + [fbW] };']
    out, v = stage(name, hour, pin, WRECK + WRECK2 + wrecks)
    out.append("call { fbFixed = true; fbRosterA = fbRosterAL; fbRosterB = fbRosterBL }")
    # teams alternate sides, nearest first, so a smaller sweep step keeps both sides in the fight
    teams = [t for pair in zip(LOUD_TEAMS[:6], LOUD_TEAMS[6:]) for t in pair][:men // 6]
    for fwd, right, side in teams:
        out.append(f"[{fwd}, {right}, {side}] call fbTeam")
    out.append('call { format ["view=%1;event=loud;men=%2;wrecks=%3", capView, count fbMen, count fbWrecks] call capLog }')
    out.append("triSimFrames 300")
    out.append("triSimFrames 300")
    out.append('"loud_warm" call fbTick')
    out += windows(name, n, frames)
    out.append("triSimFrames 3")
    out.append(f'triScreenshot "{name}"')
    out.append(f'"{name}" call capRecord')
    out.append("[] call fbStop")
    out.append("call { if (not (isNull capBurn2)) then { deleteVehicle capBurn2 } }")
    out += capgen.end(v)
    out.append("triSimFrames 120")
    return out


def scene_ruin(frames, pin, houses=4):
    """A quiet noon view, then the nearest houses destroyed one by one: what one ruin costs for good."""
    name = "ruin"
    out, v = stage(name, "12", pin, [])
    out.append("triSimFrames 120")
    out += windows(f"{name}_h0", 2, frames)
    out.append('call { fbHouses = nearestObjects [[7134, 8962, 0], ["House"], 150]; '
               'format ["view=%1;event=houses;n=%2", capView, count fbHouses] call capLog }')
    for k in range(houses):
        out.append(f'call {{ fbH = fbHouses select {k}; format ["view=%1;event=ruin;k={k};class=%2;pos=%3", capView, '
                   'typeOf fbH, getPos fbH] call capLog; fbH setDammage 1 }')
        out.append("triSimFrames 600")
        out.append("triSimFrames 300")
        out += windows(f"{name}_h{k + 1}", 2, frames)
        out.append("triSimFrames 3")
        out.append(f'triScreenshot "ruin_h{k + 1}"')
        out.append(f'"ruin_h{k + 1}" call capRecord')
    out += capgen.end(v)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", required=True)
    ap.add_argument("--name", default="fire_a")
    ap.add_argument("--scenes", default="q12,n50_12,n100_12,n130_12,q23,n50_23,n100_23,n130_23,stress")
    ap.add_argument("--rotate", type=int, default=0, help="start the scene list this many places on")
    ap.add_argument("--windows", type=int, default=20)
    ap.add_argument("--quiet-windows", type=int, default=6)
    ap.add_argument("--stress-windows", type=int, default=8, help="per side, on and off")
    ap.add_argument("--frames", type=int, default=256)
    ap.add_argument("--warm", type=int, default=1200)
    ap.add_argument("--pin", type=int, default=1)
    ap.add_argument("--scale", type=float, default=1.0, help="render scale of the stress scene")
    ap.add_argument("--no-cpu-timers", action="store_true", help="leave triCpuStats off: the plain frame time")
    ap.add_argument("--no-pin-weather", action="store_true", help="let the world's weather walk run, as the first jobs did")
    a = ap.parse_args()
    CPU_TIMERS[0] = not a.no_cpu_timers
    PIN_WEATHER[0] = not a.no_pin_weather
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(HERE / "capture_lib.sqf", out / "capture_lib.sqf")
    scenes = [s for s in a.scenes.split(",") if s]
    r = a.rotate % len(scenes)
    scenes = scenes[r:] + scenes[:r]
    v0 = dict(x=CAM["x"], z=CAM["z"])
    lines = [capgen.header("Abel", v0, "EX1-FIRE: a live town firefight"), HELPERS]
    # Script civilians, shakedowns and the QRF stay off so the head count is the one asked for; the
    # native services stay on. The data dir needs a gmcore that matches this engine: a script error
    # aborts a test.
    lines.append("GM_CIV_RADIUS = 0")
    lines.append("GM_SHK_CHANCE = -100")
    lines.append("GM_QRF_TICK = 999999")
    lines.append("createCenter resistance")
    lines.append("capBurn2 = objNull")
    lines.append('call { capVsRes = triSetVsync 0; capCapRes = triSetFpsCap 0; '
                 'format ["view=setup;event=config;vsync=%1;fpscap=%2;scenes=%3", capVsRes, capCapRes, "'
                 + " ".join(scenes) + '"] call capLog }')
    for s in scenes:
        if s.startswith("q"):
            lines += scene_quiet(s[1:], a.quiet_windows, a.frames, a.pin)
        elif s.startswith("n"):
            ai, hour = s[1:].split("_")
            lines += scene_fight(int(ai), hour[:2], a.windows, a.frames, a.pin, a.warm, drift=hour.endswith("d"))
        elif s.startswith("loud"):
            m = re.fullmatch(r"loud(?:m(\d+))?(f0)?_(\d\d)", s)
            lines += scene_loud(s, m.group(3), a.windows, a.frames, a.pin, men=int(m.group(1) or 72), fires=not m.group(2))
        elif s == "stress":
            lines += scene_stress(a.stress_windows, a.frames, a.pin, a.scale)
        elif s == "ruin":
            lines += scene_ruin(a.frames, a.pin)
        else:
            raise SystemExit(f"unknown scene {s}")
    lines.append('\ncall { "view=done;event=done" call capLog }')
    lines.append("triEndTest")
    capgen.write(out / f"{a.name}.test.sqf", "\n".join(lines) + "\n")
    toml = '''# EX1-FIRE: a timing test, run through the perf squad's queue.
binary = "PoseidonGame"
mission = "tests/integration/missions/guerrilla_native.abel"
tags = ["lighting_capture", "headful", "exclusive"]
timeout = 3000
assert_timeout = 240
extra_args = ["--dev", "--no-strict", "--display-mode", "windowed", "--width", "1920", "--height", "1080"]
'''
    capgen.write(out / f"{a.name}.test.toml", toml)
    print(out / f"{a.name}.test.sqf", len(lines), scenes)


if __name__ == "__main__":
    main()
