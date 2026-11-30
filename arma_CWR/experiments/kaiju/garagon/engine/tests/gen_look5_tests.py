"""Writes gar_look5_real.test.sqf / .toml: the Garagon engine lane's kjVersion 5 test on his real model.

Glow look 5 (trait glowLook 2: a saturated emissive colour, hot above strength 1, the texture only
shading it) and the rim light (traits rimLight, rimWidth) on UDGaragon (mount @udgaragon, read
only), in the light of the review clip: Everon, Morton, 10 June 18:27, sun low behind him, the
clip's own camera (garagon\\video\\gen_gvclip.py stage v2). Also by day (12:00) and by night (22:30).

Game time is frozen (setAccTime 0) while a view is shot, so every lit frame has an unlit twin of the
same instant (tag ..._u right before it): the offline judge (garagon\\engine\\look5_frames.py) takes
the pixels that changed as the fin mask and compares the fins with the sky above them.

tri runs a test file line by line at the top level, so the series is written out unrolled.
Run: python gen_look5_tests.py   (writes beside this file)
"""

import os

HERE = os.path.dirname(os.path.abspath(__file__))

HEAD = r"""// ============================================================================
//  Garagon engine lane, kjVersion 5: glow look 5 (glowLook 2) and the rim light
//  (rimLight, rimWidth) on Garagon's real model UDGaragon (mount @udgaragon).
//  Written by gen_look5_tests.py; edit that, not this.
//  He stands where the v2 clip plants him (Morton, facing 181), seen from the
//  clip's camera: C = the clip frame (camera 4940 4070, eye 2 m, fov 0.75),
//  T = the same camera through a long lens on his crest (fov 0.22). Dusk 18:27
//  (the clip), day 12:00, night 22:30. Game time is frozen while a view is shot,
//  so every lit frame <set>_<what> has an unlit twin <set>_<what>_u.
//  Frames: <time>_<view>_<what>[_u].png. what: l3_152 (look 3 at 1.52, as the
//  breath sends 0.95), l5_<strength x 100>, rim<x 100>w<width x 100>_s<strength x 100>.
//  Soft checks; one GARL5 RESULT line at the end.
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
kgAt = [4836.6, 4088.2, 0]
kgFails = []
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARL5 CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARL5 ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4940, 4070, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.75
kgCam camCommit 0
kgFov = { kgCam camSetFov _this; kgCam camCommit 0 }
kgProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kgGnd = { kgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kgProbe) select 2 }
// camera [x, y, eye] aimed at a world point [x, y, height above its ground]
kgViewAt = { private ["_c", "_t", "_g0", "_g1"]; _c = _this select 0; _t = _this select 1; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); _g1 = ([_t select 0, _t select 1] call kgGnd) + (_t select 2); [_c select 0, _g0, _c select 1, (_t select 0) - (_c select 0), _g1 - _g0, (_t select 1) - (_c select 1)] }
// camera [x, y, eye] aimed at a model offset of his
kgViewOn = { private ["_c", "_f", "_g0"]; _c = _this select 0; _f = kjPoint [kg, _this select 1]; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); [_c select 0, _g0, _c select 1, (_f select 0) - (_c select 0), (_f select 2) - _g0, (_f select 1) - (_c select 1)] }
kgAll = { private ["_s"]; _s = _this; { kjGlowSel [kg, _x, _s, 0] } forEach kgBands }
kgNow = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 0] } forEach kgBands; _r }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }

// ---- the unit -------------------------------------------------------------------
kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir 181.3; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
[kjVersion >= 5, format ["kjVersion >= 5 (got %1)", kjVersion]] call kgChk
[(kjGet [kg, "glowLook"]) == 0, "glowLook is 0 (look 2) by default"] call kgChk
[(kjGet [kg, "rimLight"]) == 0, "rimLight is 0 (off) by default"] call kgChk
[(kjGet [kg, "lightDay"]) == 0, "lightDay is 0 (stock) by default"] call kgChk
[(kjGet [kg, "lightAmb"]) == 1, "lightAmb is 1 (stock) by default"] call kgChk
[kjSet [kg, "glowLook", 2], "kjSet glowLook 2"] call kgChk
[(kjGet [kg, "glowLook"]) == 2, "glowLook reads back 2"] call kgChk
logInfo format ["GARL5 traits: col %1 %2 %3, hot %4 %5 %6, tex %7, facet %8, gain %9", kjGet [kg, "glowColR"], kjGet [kg, "glowColG"], kjGet [kg, "glowColB"], kjGet [kg, "glowHotR"], kjGet [kg, "glowHotG"], kjGet [kg, "glowHotB"], kjGet [kg, "glowTex"], kjGet [kg, "glowFacet"], kjGet [kg, "glowGain"]]
triSetView ([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)
triSimFrames 30
triScreenshot "00_warmup_discard"
logInfo format ["GARL5 placed: %1 at %2 dir %3, band vertices %4", typeOf kg, getPosASL kg, getDir kg, call kgVerts]
[({ _x > 0 } count (call kgVerts)) == 7, "every band is on the model"] call kgChk
"""

# one shot: a lit state and its unlit twin, time frozen
def pair(name, setup, reset):
    return [
        f"if (true) then {{ {reset} }}",
        "triSimFrames 3",
        f'triScreenshot "{name}_u"',
        f"if (true) then {{ {setup} }}",
        "triSimFrames 3",
        f'triScreenshot "{name}"',
        f"if (true) then {{ {reset} }}",
    ]


UNLIT = 'kjSet [kg, "rimLight", 0]; 0 call kgAll'


def look_series(t, v):
    out = []
    out += pair(f"{t}_{v}_l3_152", 'kjSet [kg, "glowLook", 1]; 1.52 call kgAll', UNLIT + '; kjSet [kg, "glowLook", 2]')
    for s in (0.3, 0.6, 1.0, 1.4, 2.0):
        out += pair(f"{t}_{v}_l5_{int(round(s * 100)):03d}", f"{s} call kgAll", UNLIT)
    return out


def rim_series(t, v):
    out = []
    for r, w, s in ((0.7, 0.5, 0), (1.4, 0.5, 0), (2.0, 0.5, 0), (1.4, 0.2, 0), (1.4, 0.9, 0), (1.4, 0.5, 1.0)):
        name = f"{t}_{v}_rim{int(r * 100):03d}w{int(w * 100):03d}_s{int(s * 100):03d}"
        setup = f'kjSet [kg, "rimWidth", {w}]; kjSet [kg, "rimLight", {r}]; {s} call kgAll'
        out += pair(name, setup, UNLIT)
    out.append('kjSet [kg, "rimWidth", 0.5]')
    return out


def settle(hh, mm):
    return [
        "setAccTime 1",
        f"setDate [1985, 6, 10, {hh}, {mm}]",
        "call kgHold",
        "if (true) then { kgT0 = time }",
        "// the eye's accommodation needs most of a minute of game time to settle",
        "triSimUntil { time > kgT0 + 60 }",
        "call kgHold",
        "triSimFrames 10",
        "setAccTime 0",
    ]


VIEWS = {
    "C": ("([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)", 0.75),
    "T": ("([[4940, 4070, 2], [0, -3, 24]] call kgViewOn)", 0.22),
}


def view(v):
    spot, fov = VIEWS[v]
    return [f"{fov} call kgFov", f"triSetView {spot}", f"{fov} call kgFov", "triSimFrames 6"]


def wave(t, v):
    # a hot front (peak 2) that leaves a blue afterglow (rest 0.7), then drains; frames every 0.2 s
    out = [
        "setAccTime 1",
        f"if (true) then {{ {UNLIT} }}",
        "triSimFrames 4",
        f'triScreenshot "{t}_{v}_wave_u"',
        f'[(kjGlowWave [kg, kgBands, 2.0, 0.3, 0.25, 0.1, 0.6, 0.7]) == 7, "kjGlowWave queues 7 bands in look 5"] call kgChk',
        "if (true) then { kgT0 = time }",
    ]
    for k in range(1, 18):
        out.append(f"triSimUntil {{ time > kgT0 + {k * 0.2:.1f} }}")
        out.append(f'triScreenshot "{t}_{v}_wave_{k:02d}"')
    out.append(f'logInfo format ["GARL5 {t} {v} wave at the end: %1", call kgNow]')
    out.append('[((call kgNow) select 6) > 0.6, "the wave leaves the afterglow (rest 0.7) on the neck band"] call kgChk')
    out.append("{ kjGlowSel [kg, _x, 0, 1.5] } forEach kgBands")
    out.append("if (true) then { kgT0 = time }")
    out.append("triSimUntil { time > kgT0 + 0.75 }")
    out.append(f'triScreenshot "{t}_{v}_wave_drain"')
    out.append("triSimUntil { time > kgT0 + 2 }")
    out.append('[((call kgNow) select 6) < 0.01, "after the drain every band is back to 0"] call kgChk')
    out.append("setAccTime 0")
    return out


def lightday(t, v):
    # a blue kjLight 12 m in front of his chest (as the breath's mouth light); lightDay 0 (stock: by day
    # and at dusk the engine scales point lights by the night, so it casts nothing) against lightDay 1
    out = [
        'if (true) then { kjLight [kg, "l5test", [0, 12, 26], [0.5, 0.8, 2], 0.5] }',
        "triSimFrames 3",
    ]
    out += pair(f"{t}_{v}_lightday100", 'kjSet [kg, "lightDay", 1]', 'kjSet [kg, "lightDay", 0]')
    # lightAmb (build 5-05): BREATH's breath light (a weak blue light near the mouth), lightDay 0.6, with the
    # kaiju lights' flat ambient term kept (1, stock) and dropped (0); and lightAmb 0 alone (the night path)
    out.append('if (true) then { kjLight [kg, "l5test", [0, 6, 30], [0.1, 0.35, 1.0], 0.2] }')
    out.append("triSimFrames 3")
    reset = 'kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]'
    out += pair(f"{t}_{v}_ld060_amb100", 'kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 1]', reset)
    out += pair(f"{t}_{v}_ld060_amb000", 'kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]', reset)
    out += pair(f"{t}_{v}_ld000_amb000", 'kjSet [kg, "lightAmb", 0]', reset)
    out.append(f'logInfo format ["GARL5 {t} {v} lightDay: lights on him %1, night %2", kjLightCount kg, kjGet [kg, "lightDay"]]')
    out.append('if (true) then { kjLight [kg, "l5test", [0, 12, 26], [0.5, 0.8, 2], 0] }')
    return out


def body():
    out = []
    out.append("\n// ---- dusk 18:27, the clip's light ------------------------------------------")
    out += settle(18, 27)
    for v in ("C", "T"):
        out += view(v)
        out += look_series("dusk", v)
        out += rim_series("dusk", v)
    out += view("T")
    out += wave("dusk", "T")
    out += view("C")
    out += wave("dusk", "C")
    out += view("C")
    out += lightday("dusk", "C")
    out.append("\n// ---- day 12:00 ------------------------------------------------------------")
    out += settle(12, 0)
    for v in ("C", "T"):
        out += view(v)
        out += look_series("day", v)
    out += view("T")
    out += pair("day_T_rim140w050_s000", 'kjSet [kg, "rimLight", 1.4]; 0 call kgAll', UNLIT)
    out += view("C")
    out += lightday("day", "C")
    out.append("\n// ---- night 22:30 ----------------------------------------------------------")
    out += settle(22, 30)
    out += view("C")
    out += look_series("night", "C")
    out += lightday("night", "C")
    return "\n".join(out) + "\n"


TAIL = r"""
// ---- traits read through, and off again ------------------------------------------
setAccTime 1
kjSet [kg, "glowColR", 1]
kjSet [kg, "glowColG", 0.4]
kjSet [kg, "glowColB", 0.1]
[abs ((kjGet [kg, "glowColG"]) - 0.4) < 0.001, "glowColG reads back 0.4"] call kgChk
setDate [1985, 6, 10, 18, 27]
call kgHold
triSetView ([[4940, 4070, 2], [0, -3, 24]] call kgViewOn)
0.22 call kgFov
triSimFrames 30
1 call kgAll
triSimFrames 4
triScreenshot "dusk_T_orange_l5_100"
0 call kgAll
kjSet [kg, "glowLook", 0]
kjSet [kg, "rimLight", 0]
[(kjGet [kg, "glowLook"]) == 0, "glowLook back to 0"] call kgChk
kjClear kg
logInfo format ["GARL5 RESULT: %1 checks failed: %2", count kgFails, kgFails]
triEndTest
"""

TOML = """# Garagon engine lane, kjVersion 5: glow look 5 and the rim light on Garagon's real model UDGaragon
# (mount @udgaragon, read only), in the review clip's light. Written by gen_look5_tests.py.
# Needs a kjVersion 5 binary (dist\\gar-rwdi5). Run:
#   run-tri.ps1 -Test experiments/kaiju/garagon/engine/tests/gar_look5_real.test.sqf -Tag garlook5real
#       -GameDir <dist dir> -OutDir <notes>\\runs\\...
# Quiet: nobody is armed, nobody fires, --nosound.
tags = ["kaiju", "experiment", "garagon", "engine"]
binary = "PoseidonGame"
mission = "experiments/kaiju/garagon/art/ingame/GaragonPhoto.Eden"
timeout = 1500
assert_timeout = 120
extra_args = ["--nosound", "--no-strict", "--width", "1600", "--height", "900", "--mods-dir", "..", "--mod", "@udgaragon"]
"""


if __name__ == "__main__":
    with open(os.path.join(HERE, "gar_look5_real.test.sqf"), "w", encoding="utf-8", newline="\n") as f:
        f.write(HEAD + body() + TAIL)
    with open(os.path.join(HERE, "gar_look5_real.test.toml"), "w", encoding="utf-8", newline="\n") as f:
        f.write(TOML)
    print("written")
