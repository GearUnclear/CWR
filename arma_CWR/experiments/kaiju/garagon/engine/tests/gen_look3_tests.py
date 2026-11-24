"""Writes the two look 3 tests of the Garagon engine lane (kjVersion 4).

gar_look3.test.sqf       the banded test unit UDGarFinTest (mount @kj_dedushka;@gar_engine)
gar_look3_real.test.sqf  Garagon's real model UDGarGaragon (mount @udgaragon, read only)

tri runs a test file line by line at the top level, and triSimFrames /
triScreenshot only wait there, so the frame series is written out unrolled.
Run: python gen_look3_tests.py   (writes beside this file)
"""

import os

HERE = os.path.dirname(os.path.abspath(__file__))

HEAD = r"""// ============================================================================
//  Garagon engine lane, kjVersion 4: glow band look 3 (trait glowLook 1) on
//  {who}.
//  Written by gen_look3_tests.py; edit that, not this.
//  Look 3 keeps the facets (main light against each face's normal), pushes the
//  colour toward a saturated icy blue as the strength rises and caps what is
//  added on top of the texture below white. Look 2 (glowLook 0, the default)
//  is shot too at 0.95 and 2 for comparison.
//  He faces north. Views: F = his left flank from the east at about 110 m, eye
//  height 14 m, aimed at the crest; Q = from behind on his left (south east)
//  at about 110 m; K = the flank at 1 km from 60 m up, normal lens; L = the
//  same through a long lens. By day (12:00), at dusk (19:50) and by night (23:30).
//  Frames: <time>_<view>_<look>_<strength x 100>.png, e.g. day_F_l3_095. The
//  offline judge is garagon\engine\look3_frames.py (each lit frame against the
//  unlit one of the same view). Soft checks, one GARL3 RESULT line at the end.
// ============================================================================
triSimUntil {{ alive player }}
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4900, 4080, 0]
setDate [1985, 6, 10, 12, 0]
0 setOvercast 0.2
0 setFog 0
setViewDistance 3000
showCinemaBorder false
kgC = createCenter civilian
kgG = createGroup civilian
kgAt = [4790, 4004, 0]
kgFails = []
kgChk = {{ if (!(_this select 0)) then {{ kgFails = kgFails + [_this select 1]; logInfo format ["GARL3 CHECK FAILED: %1", _this select 1] }} else {{ logInfo format ["GARL3 ok: %1", _this select 1] }} }}
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4790, 3880, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.7
kgCam camCommit 0
kgFov = {{ kgCam camSetTarget (getPos kg); kgCam camSetFov _this; kgCam camCommit 0 }}
kgProbe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kgAim = {aim}
kgView = {{ private ["_g", "_f"]; kgProbe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL kgProbe) select 2) + (_this select 2); _f = kjPoint [kg, kgAim]; [_this select 0, _g, _this select 1, (_f select 0) - (_this select 0), (_f select 2) - _g, (_f select 1) - (_this select 1)] }}
kgAll = {{ private ["_s"]; _s = _this; {{ kjGlowSel [kg, _x, _s, 0] }} forEach kgBands }}
kgNow = {{ private ["_r"]; _r = []; {{ _r = _r + [(kjGlowSelGet [kg, _x]) select 0] }} forEach kgBands; _r }}
kgVerts = {{ private ["_r"]; _r = []; {{ _r = _r + [(kjGlowSelGet [kg, _x]) select 4] }} forEach kgBands; _r }}

// ---- the unit -------------------------------------------------------------------
kg = objNull
"{cls}" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = {{ kg setDir 0; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }}
call kgHold
kjSet [kg, "lodPin", 1]
[(format ["%1", kjVersion]) == (format ["%1", 4]), format ["kjVersion == 4 (got %1)", kjVersion]] call kgChk
triSetView ([4900, 4004, 14] call kgView)
triSimFrames 30
triScreenshot "00_warmup_discard"
if (true) then {{ kgT0 = time }}
triSimUntil {{ time > kgT0 + 3 }}
[(kjGet [kg, "glowLook"]) == 0, "glowLook is 0 (look 2) by default"] call kgChk
[kjSet [kg, "glowLook", 1], "kjSet glowLook 1"] call kgChk
[(kjGet [kg, "glowLook"]) == 1, "glowLook reads back 1"] call kgChk
logInfo format ["GARL3 placed: %1 at %2, glow %3, glowShade %4, band vertices %5", typeOf kg, getPosASL kg, kjGet [kg, "glow"], kjGet [kg, "glowShade"], call kgVerts]
[({{ _x > 0 }} count (call kgVerts)) == 7, "every band is on the model"] call kgChk
// a wave in look 3 still runs (the look does not touch the ramps)
[(kjGlowWave [kg, kgBands, 1.6, 0.2, 0.3, 0.2, 0.5]) == 7, "kjGlowWave queues 7 bands in look 3"] call kgChk
if (true) then {{ kgT0 = time }}
triSimUntil {{ time > kgT0 + 0.9 }}
triScreenshot "wave_day_l3_a"
triSimUntil {{ time > kgT0 + 1.5 }}
triScreenshot "wave_day_l3_b"
triSimUntil {{ time > kgT0 + 4 }}
[((call kgNow) select 6) < 0.01, "after the wave every band is back to 0"] call kgChk
"""

TAIL = r"""
// ---- glowShade reads through ----------------------------------------------------
setDate [1985, 6, 10, 12, 0]
triSimFrames 60
0.7 call kgFov
triSetView ([4900, 4004, 14] call kgView)
kjSet [kg, "glowLook", 1]
[kjSet [kg, "glowShade", 0.9], "kjSet glowShade 0.9"] call kgChk
1 call kgAll
triSimFrames 6
triScreenshot "day_F_l3_100_shade090"
kjSet [kg, "glowShade", 0.55]
triSimFrames 4
triScreenshot "day_F_l3_100_shade055"
0 call kgAll

kjClear kg
logInfo format ["GARL3 RESULT: %1 checks failed: %2", count kgFails, kgFails]
triEndTest
"""

TIMES = [("day", 12, 0), ("dusk", 19, 50), ("night", 23, 30)]
# view: (label, camera spot [x, y, eye height], fov)
VIEWS = [("F", "[4900, 4004, 14]", 0.7), ("Q", "[4870, 3930, 14]", 0.7), ("K", "[5790, 4004, 60]", 0.7),
         ("L", "[5790, 4004, 60]", 0.1)]
SHOTS = [(1, 0.0, "000"), (1, 0.5, "050"), (1, 0.95, "095"), (1, 1.3, "130"), (1, 1.6, "160"), (1, 2.0, "200"),
         (0, 0.95, "095"), (0, 2.0, "200")]


def series():
    out = []
    for t, hh, mm in TIMES:
        out.append(f"\n// ---- {t} ------------------------------------------------------------------")
        out.append(f"setDate [1985, 6, 10, {hh}, {mm}]")
        out.append("triSimFrames 60")
        out.append("if (true) then { kgT0 = time }")
        out.append("triSimUntil { time > kgT0 + 3 }")
        for v, spot, fov in VIEWS:
            out.append(f"triSetView ({spot} call kgView)")
            if fov != 0.7:
                out.append(f"{fov} call kgFov")
            out.append("triSimFrames 10")
            look = None
            for lk, s, tag in SHOTS:
                if lk != look:
                    out.append(f'kjSet [kg, "glowLook", {lk}]')
                    look = lk
                out.append(f"{s} call kgAll")
                out.append("triSimFrames 5")
                out.append(f'triScreenshot "{t}_{v}_l{3 if lk else 2}_{tag}"')
            out.append(f'logInfo format ["GARL3 {t} {v}: far state %1, band 4 %2", kjFarState kg, kjGlowSelGet [kg, "kj_glow4"]]')
            out.append("0 call kgAll")
            out.append('kjSet [kg, "glowLook", 1]')
            if fov != 0.7:
                out.append("0.7 call kgFov")
    return "\n".join(out) + "\n"


TOML = """# Garagon engine lane, kjVersion 4: glow band look 3 on {who}.
# Written by gen_look3_tests.py. Needs a kjVersion 4 binary (dist\\gar-rwdi or a swapped dist\\kaiju-rwdi)
# and the mount {mount}. Run:
#   run-tri.ps1 -Test experiments/kaiju/garagon/engine/tests/{name}.test.sqf -Tag {tag}
#       -GameDir <dist dir> -OutDir <notes>\\runs\\...
# Quiet: nobody is armed, nobody fires, --nosound.
tags = ["kaiju", "experiment", "garagon", "engine"]
binary = "PoseidonGame"
mission = "{mission}"
timeout = 1200
assert_timeout = 120
extra_args = ["--nosound", "--no-strict", "--width", "1600", "--height", "900", "--mods-dir", "..", "--mod", "{mount}"]
"""


def write(name, who, cls, aim, mission, mount, tag):
    body = HEAD.format(who=who, cls=cls, aim=aim) + series() + TAIL
    with open(os.path.join(HERE, name + ".test.sqf"), "w", encoding="utf-8", newline="\n") as f:
        f.write(body)
    with open(os.path.join(HERE, name + ".test.toml"), "w", encoding="utf-8", newline="\n") as f:
        f.write(TOML.format(who=who, mission=mission, mount=mount, name=name, tag=tag))


if __name__ == "__main__":
    write("gar_look3", "the banded test unit UDGarFinTest (creature A with seven bands down its back)",
          "UDGarFinTest", "[0, -5, 24]", "experiments/kaiju/garagon/engine/tests/GarFinLab.Eden",
          "@kj_dedushka;@gar_engine", "garlook3")
    write("gar_look3_real", "Garagon's real model UDGaragon (mount @udgaragon, read only)",
          "UDGaragon", "[0, 0, 30]", "experiments/kaiju/garagon/art/ingame/GaragonPhoto.Eden",
          "@udgaragon", "garlook3real")
    print("written")
