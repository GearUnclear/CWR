"""The sky gallery ("pretty clouds"): fixed still views and real-time motion clips in which the
sky is the subject, on two stock islands (Abel = Malden, Eden = Everon), no mods.

    python -I gen_sky.py --out <dir> [--stills a,b|all|none] [--motion a,b|all|none] [--list]

Writes sky_stills_<world>.test.sqf/.toml and sky_motion_<world>.test.sqf/.toml plus
sky.plan.json into <dir>. Shots are named <seq>_<view>.png in the tri output folder, clips
motion/<clip>.raw (+ .txt sidecar, recorder.py's format), 60 fps, every presented frame.

Stills follow gen_golden.py's determinism recipe: fixed date, weather, camera and sim clock, the
sky dome and the cloud shadow drift pinned (triPinCloudDrift, each view with its own dome turn),
a fixed 1/60 s step, triDeterministic, exactly FIXED_SETTLE frames of settling, the temporal
histories reset and the random generators seeded before the shot.

Motion clips start from the same pinned state, then RELEASE the clouds in the statement that
starts the camera path and the recorder, so the clouds drift at the speed the game gives them
(nothing is sped up). `ramp` = [from, to, seconds]: the overcast runs linearly during the clip
through the mission command setOvercast, as a mission's weather change does.

View keys as views.py, plus: turn = the sky clouds' position the dome is pinned at (it turns
0.3 degrees of azimuth per unit, kSkyTurnDegPerCloudsPos), why = what the view is for.
"""
import argparse
import os
import shutil
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gatelib  # noqa: E402
import capgen  # noqa: E402
import views  # noqa: E402
import gen_motion as gm  # noqa: E402

FIXED_SETTLE = 240
SETTLE_WAIT_MS = 1500
WORLDS = {w: dict(views.WORLDS[w], tags='["lighting_capture", "headful"]') for w in ("Abel", "Eden")}

STILLS = {
    "Eden": [
        dict(name="01_cumulus_noon", x=4700, z=10900, eye=1.75, h=165, p=13, date=[1985, 7, 5, 12, 30], vd=5000, overcast=0.42, turn=400,
             why="summer noon, fair weather cumulus over the northern fields"),
        dict(name="02_gold_afternoon", x=4700, z=10900, eye=1.75, h=240, p=12, date=[1985, 7, 5, 17, 50], vd=5000, overcast=0.45, turn=100,
             why="late afternoon gold, the sun low just outside the frame to the right"),
        dict(name="05_dawn", x=9900, z=4300, eye=3, h=48, p=9, date=[1985, 7, 5, 4, 56], vd=5000, overcast=0.45, turn=150,
             why="dawn over the east coast, sun 3 degrees up"),
        dict(name="06_broken_heavy", x=9200, z=3700, eye=1.75, h=288, p=14, date=[1985, 7, 5, 15, 0], vd=5000, overcast=0.6,
             why="broken heavy cloud, between broken (0.50) and the overcast texture (0.66)"),
        dict(name="07_overcast_full", x=3000, z=5500, eye=1.75, h=20, p=14, date=[1985, 7, 5, 11, 0], vd=4000, overcast=0.85,
             why="full overcast, dry"),
        dict(name="09_moonlit", x=6050, z=4262, eye=5, eyeAbs=True, h=150, p=13, date=[1985, 7, 1, 23, 0], vd=5000, overcast=0.45, turn=200,
             why="full moon 25 degrees up over the south bay, broken cloud"),
        dict(name="10_sea_horizon", x=4650, z=3230, eye=3, eyeAbs=True, h=200, p=3, date=[1985, 7, 5, 9, 0], vd=5000, overcast=0.4, turn=300,
             why="low horizon over the south sea, morning, fair"),
        dict(name="11_overhead", x=4700, z=10900, eye=1.75, h=165, p=55, date=[1985, 7, 5, 15, 30], vd=3000, overcast=0.45,
             why="looking up: the painted streaks near the zenith"),
    ],
    "Abel": [
        dict(name="03_sunset_behind_cloud", x=1550, z=5150, eye=3, h=277, p=10, date=[1985, 7, 5, 17, 50], vd=5000, overcast=0.5, turn=560,
             why="evening over the sea, the sun in frame behind cloud (17 degrees up: no cloud of today stands lower)"),
        dict(name="14_sunset_low", x=1550, z=5150, eye=3, h=282, p=8, date=[1985, 7, 5, 18, 50], vd=5000, overcast=0.5,
             why="the same sea an hour later, the sun 6 degrees up"),
        dict(name="04_dusk", x=1550, z=5150, eye=3, h=300, p=10, date=[1985, 7, 5, 19, 35], vd=5000, overcast=0.45,
             why="dusk, the sun 2 degrees under the horizon"),
        dict(name="12_handover_day", x=1550, z=5150, eye=3, h=300, p=12, date=[1985, 7, 5, 20, 22], vd=5000, overcast=0.45,
             why="the last minute of the day sky (its gate closes at sun -9 degrees)"),
        dict(name="13_handover_night", x=1550, z=5150, eye=3, h=300, p=12, date=[1985, 7, 5, 20, 23], vd=5000, overcast=0.45,
             why="one minute later, the night sky: the pair must look the same"),
        dict(name="08_storm", x=3350, z=3350, eye=3, h=170, p=9, date=[1985, 7, 5, 16, 0], vd=4000, overcast=1.0, rain=0.8,
             why="rain deck over the south bay"),
    ],
}


def _pan(name, like, h):
    """A still's view in motion: 8 degrees in 6 s, the clouds drifting at the game's speed."""
    return dict(name=name, like=like, h=h, hold=0.25, keys=[(0, 0, 0, 0, 0, 0, 0), (6, 0, 0, 0, 8, 0, 1)], why=f"slow pan over {like}")


MOTION = {
    "Eden": [
        dict(name="m1_pan_cumulus", like="01_cumulus_noon", h=150, hold=0.5,
             keys=[(0, 0, 0, 0, 0, 0, 0), (9, 0, 0, 0, 30, 0, 1)], why="slow 30 degree pan across cumulus"),
        dict(name="m3_weather_builds", like="01_cumulus_noon", hold=9.5, ramp=[0.25, 0.85, 8.0],
             keys=[(0, 0, 0, 0, 0, 0, 0)], why="the camera held, overcast 0.25 to 0.85 in 8 s"),
        _pan("m4_pan_gold", "02_gold_afternoon", 236), _pan("m5_pan_dawn", "05_dawn", 44), _pan("m6_pan_moonlit", "09_moonlit", 146),
    ],
    "Abel": [
        dict(name="m2_walk_trees", x=4674, z=10156, eye=1.75, h=75, p=14, date=[1985, 7, 5, 16, 30], vd=3000, overcast=0.45, hold=0.5,
             keys=[(0, 0, 0, 0, 0, 0, 0), (9, 12.0, 0, 3.2, 4, 0, 0)], why="walk toward the wood, the sky over the trees"),
        _pan("m7_pan_sunset", "14_sunset_low", 278), _pan("m8_pan_dusk", "04_dusk", 294),
    ],
}


def drift(v):
    cx, cz, _ = capgen.CLOUD_DRIFT
    return (f'call {{ capDriftRes = triPinCloudDrift [{cx}, {cz}, {v.get("turn", 0):g}]; '
            'format ["view=%1;event=clouds;drift=%2", capView, capDriftRes] call capLog }')


def setup(world, v0, title):
    return [capgen.header(world, v0, title),
            'call { capDetOn = triDeterministic true; format ["view=setup;event=det;deterministic=%1", capDetOn] call capLog }',
            'call { capStepRes = triSetFixedStep 0.0166667; setAccTime 1; format ["view=setup;event=step;res=%1", capStepRes] call capLog }',
            gatelib.fixed_settle_setup(FIXED_SETTLE, SETTLE_WAIT_MS)]


def stage(v, t):
    """The view pinned, settled and its temporal state reset."""
    out = capgen.begin(v, v["name"], sim_time=t) + [drift(v), "triSimFrames 150"]
    out += gatelib.mode_lines("remastered", FIXED_SETTLE, SETTLE_WAIT_MS)
    # every path starts at the view's own camera, so a clip's first frame is a settled one
    out += ["triSimFrames 60", "[] call capPin", drift(v),
            'call { capRt = triResetTemporal 1; capSd = triSeedRandom 1; '
            'format ["view=%1;event=det;reset=%2;seed=%3", capView, capRt, capSd] call capLog }']
    return out


def still(v, t):
    return ([f"\n// ---- {v['name']}: {v['why']}"] + stage(v, t) +
            ["triSimFrames 64", f'triScreenshot "{v["name"]}"', f'"{v["name"]}" call capRecord'] + capgen.end(v))


def clip(c, t):
    n = gm.clip_frames(c)
    v = dict(c)
    if c.get("ramp"):
        v["overcast"] = c["ramp"][0]
    ramp = f'{c["ramp"][2]:g} setOvercast {c["ramp"][1]:g}; ' if c.get("ramp") else ""
    return ([f"\n// ---- {c['name']}: {c['why']} ({n} frames)"] + stage(v, t) +
            ["triSimFrames 64",
             f'call {{ capDriftRes = triPinCloudDrift []; {ramp}capPathRes = triCamPath {gm.path_expr(c)}; '
             f'capRecRes = triRecord ["motion/{c["name"]}.raw", {n}, 0]; '
             'format ["view=%1;event=motion_start;path=%2;rec=%3;drift=%4", capView, capPathRes, capRecRes, capDriftRes] call capLog }',
             "triRecordState",
             'call { capRecSt = triRecordState; capPathRes = triCamPath []; '
             'format ["view=%1;event=motion_done;state=%2", capView, capRecSt] call capLog }',
             "[] call capPin"] + capgen.end(v))


def pick(table, want):
    table = {w: vs for w, vs in table.items() if vs}
    names = {v["name"]: w for w, vs in table.items() for v in vs}
    if want == "none":
        return {}
    chosen = list(names) if want == "all" else [n for n in want.split(",") if n]
    out = {}
    for c in chosen:
        hit = [n for n in names if n == c or n.startswith(c + "_")]
        if len(hit) != 1:
            raise SystemExit(f"gen_sky: '{c}' names {len(hit)} views; known: {', '.join(names)}")
        out.setdefault(names[hit[0]], []).append(hit[0])
    return {w: [v for v in table[w] if v["name"] in ns] for w, ns in out.items()}


def resolve(c):
    """A motion clip with its `like` still's camera, date and weather filled in."""
    if not c.get("like"):
        return dict(c)
    base = next(v for vs in STILLS.values() for v in vs if v["name"] == c["like"])
    return {**base, **c}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", default="")
    ap.add_argument("--stills", default="all")
    ap.add_argument("--motion", default="all")
    ap.add_argument("--scout", default="", help="try other dome turns: 03=0,100,200;01=50,150 (stills named <view>_t<turn>)")
    ap.add_argument("--list", action="store_true")
    o = ap.parse_args()
    if o.list or not o.out:
        for kind, table in (("still", STILLS), ("motion", MOTION)):
            for w, vs in table.items():
                for v in vs:
                    print(f"{kind:7}{w:6}{v['name']:26}{v['why']}")
        return 0
    os.makedirs(o.out, exist_ok=True)
    shutil.copyfile(os.path.join(gatelib.CAPTURES, "capture_lib.sqf"), os.path.join(o.out, "capture_lib.sqf"))
    if o.scout:
        turns = {k: v.split(",") for k, v in (x.split("=") for x in o.scout.split(";"))}
        for w, vs in STILLS.items():
            vs[:] = [dict(v, name=f"{v['name']}_t{t}", turn=float(t)) for v in vs for t in turns.get(v["name"][:2], [])]
        o.motion = "none"
    plan = dict(files=[], stills=[], motion=[])
    for kind, table, build in (("stills", pick(STILLS, o.stills), still), ("motion", pick(MOTION, o.motion), clip)):
        for world, vs in table.items():
            vs = [resolve(v) for v in vs]
            title = f"sky gallery {kind}: {world}"
            lines = setup(world, vs[0], title)
            # a view's sim clock does not depend on which other views are in the run
            order = [v["name"] for v in (STILLS if kind == "stills" else MOTION)[world]]
            for v in vs:
                lines += build(v, 200 + 200 * order.index(v["name"]))
            lines += ['\ncall { capStepRes = triSetFixedStep 0; "view=done;event=done" call capLog }', "triEndTest"]
            stem = f"sky_{kind}_{world.lower()}"
            capgen.write(Path(o.out) / f"{stem}.test.sqf", "\n".join(lines) + "\n")
            capgen.write(Path(o.out) / f"{stem}.test.toml", capgen.toml(world, title, WORLDS, timeout=2400, assert_timeout=600))
            plan["files"].append(str(Path(o.out) / f"{stem}.test.sqf"))
            plan[kind] += [dict(v, world=world) for v in vs]
    gatelib.write_json(os.path.join(o.out, "sky.plan.json"), plan)
    print("\n".join(plan["files"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
