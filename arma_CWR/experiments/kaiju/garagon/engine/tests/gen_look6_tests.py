"""[garagon round 3, GLOW] Writes gar_look6_real.test.sqf / .toml: glow look 6 (trait glowLook 3, glowing rock),
the fin light on the hide (finLight, finReach), the breath's light on his body (kjLight with lightDay,
lightAmb) and the rim light, on Garagon's real model UDGaragon (mount @udgaragon, read only), at dusk
(10 June 18:27, the review clip's light) and by night (22:30), from CLOSE cameras (trailer close-ups).

Views (he stands where the v3 clip plants him, Morton, facing 181):
  N  near, on the v3 camera's bearing (his left side, sun behind him at dusk), 55 m, eye 14 m, on his crest
  B  back three-quarter from the north-east, 42 m, eye 20 m, on the crest and the hump between the fins
  H  head, on the v3 camera's bearing, 40 m, eye 26 m, on his mouth (the breath's light on face, arms, chest)
Game time is frozen while a view is shot (setAccTime 0), so every lit frame <time>_<view>_<what> has an
unlit twin <time>_<view>_<what>_u of the same instant. The fades (G2) run at normal speed, a frame every
0.2 s. Soft checks; one GARL6 RESULT line at the end.

Run (GLOW lane, one game): run-tri.ps1 -Test experiments/kaiju/garagon/engine/tests/gar_look6_real.test.sqf
   -Tag garlook6 -GameDir <dist\\gar3-glow> -OutDir <round3\\glow\\runs\\...>
Write: python gen_look6_tests.py   (writes beside this file)
"""

import os

HERE = os.path.dirname(os.path.abspath(__file__))

AT = (4836.6, 4092.0)  # the v3 plant
DIR = 181.2
# unit vector from him toward the v3 camera (4940, 4070)
_dx, _dy = 4940 - AT[0], 4070 - AT[1]
_l = (_dx * _dx + _dy * _dy) ** 0.5
U = (_dx / _l, _dy / _l)


def cam_on_bearing(dist, eye):
    return (round(AT[0] + U[0] * dist, 1), round(AT[1] + U[1] * dist, 1), eye)


VIEWS = {
    "N": (cam_on_bearing(55, 14), "[0, -3, 24]", 0.5),
    "B": ((round(AT[0] + 30, 1), round(AT[1] + 30, 1), 20), "[0, -6, 22]", 0.55),
    "H": (cam_on_bearing(45, 24), '"gar_breath"', 0.5),
}

HEAD = r"""// ============================================================================
//  [garagon round 3, GLOW] glow look 6 (glowLook 3: glowing rock), the fin light, the breath's light on
//  his body and the rim light, on Garagon's real model UDGaragon, close cameras, dusk 18:27 and night 22:30.
//  Written by gen_look6_tests.py; edit that, not this. Frames <time>_<view>_<what>[_u].png (_u: the unlit
//  twin of the same frozen instant). Soft checks; one GARL6 RESULT line at the end.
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
kgAt = [@AT@, 0]
kgFails = []
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARL6 CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARL6 ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4940, 4070, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.75
kgCam camCommit 0
kgFov = { kgCam camSetFov _this; kgCam camCommit 0 }
kgProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kgGnd = { kgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kgProbe) select 2 }
// camera [x, y, eye] aimed at a model point of his (a memory point name or [right, forward, up])
kgViewOn = { private ["_c", "_f", "_g0"]; _c = _this select 0; _f = kjPoint [kg, _this select 1]; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); [_c select 0, _g0, _c select 1, (_f select 0) - (_c select 0), (_f select 2) - _g0, (_f select 1) - (_c select 1)] }
kgAll = { private ["_s"]; _s = _this; { kjGlowSel [kg, _x, _s, 0] } forEach kgBands }
kgRamp = { private ["_s", "_t"]; _s = _this select 0; _t = _this select 1; { kjGlowSel [kg, _x, _s, _t] } forEach kgBands }
kgNow = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 0] } forEach kgBands; _r }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }
// a world point (ASL) as his model offset [right, forward, up from his feet]
kgToModel = { private ["_p", "_k", "_d", "_x", "_y"]; _p = _this; _k = getPosASL kg; _d = getDir kg; _x = (_p select 0) - (_k select 0); _y = (_p select 1) - (_k select 1); [_x * (cos _d) - _y * (sin _d), _x * (sin _d) + _y * (cos _d), (_p select 2) - (_k select 2)] }
// the breath's light as fns.sqf KJ_beam_fnLights lays it: [metres ahead along the breath, metres below the
// mouth, colour, brightness]
kgBreathLight = { private ["_e", "_c", "_d", "_l", "_u", "_p"]; _e = _this; _c = kjPoint [kg, "gar_breath"]; _d = kjPoint [kg, "gar_breath_dir"]; _u = [(_d select 0) - (_c select 0), (_d select 1) - (_c select 1), (_d select 2) - (_c select 2)]; _l = sqrt (((_u select 0) ^ 2) + ((_u select 1) ^ 2) + ((_u select 2) ^ 2)); if (_l < 0.01) then { _l = 1 }; _p = [(_c select 0) + (_u select 0) / _l * (_e select 0), (_c select 1) + (_u select 1) / _l * (_e select 0), (_c select 2) + (_u select 2) / _l * (_e select 0) - (_e select 1)]; kjLight [kg, "breath", _p call kgToModel, _e select 2, _e select 3] }
kgLook6 = { kjSet [kg, "glowLook", 3]; kjSet [kg, "glowTex", 0.9]; kjSet [kg, "glowFacet", 0.25]; kjSet [kg, "glowCore", 0.6]; kjSet [kg, "glowEdge", 0.35]; kjSet [kg, "glowHotCore", 0.45]; kjSet [kg, "glowStone", 0.35]; kjSet [kg, "finLight", 0] }

// ---- the unit -------------------------------------------------------------------
kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir @DIR@; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
[kjVersion >= 5, format ["kjVersion >= 5 (got %1)", kjVersion]] call kgChk
[(kjGet [kg, "finLight"]) == 0, "finLight is 0 (off) by default"] call kgChk
[(kjGet [kg, "lightFlare"]) == 1, "lightFlare is 1 (stock) by default"] call kgChk
[kjSet [kg, "glowCore", 0.6], "kjSet glowCore (look 6 traits are known)"] call kgChk
[kjSet [kg, "glowLook", 3], "kjSet glowLook 3"] call kgChk
[(kjGet [kg, "glowLook"]) == 3, "glowLook reads back 3"] call kgChk
call kgLook6
logInfo format ["GARL6 traits: core %1 edge %2 hotCore %3 stone %4 tex %5 facet %6 finLight %7 finReach %8 flare %9", kjGet [kg, "glowCore"], kjGet [kg, "glowEdge"], kjGet [kg, "glowHotCore"], kjGet [kg, "glowStone"], kjGet [kg, "glowTex"], kjGet [kg, "glowFacet"], kjGet [kg, "finLight"], kjGet [kg, "finReach"], kjGet [kg, "lightFlare"]]
triSetView ([[@NCAM@], [0, -3, 24]] call kgViewOn)
triSimFrames 30
triScreenshot "00_warmup_discard"
logInfo format ["GARL6 placed: %1 at %2 dir %3, band vertices %4", typeOf kg, getPosASL kg, getDir kg, call kgVerts]
[({ _x > 0 } count (call kgVerts)) == 7, "every band is on the model"] call kgChk
kgPath = kjGlowSelGet [kg, "kj_glow1"]; if ((count kgPath) > 5) then { [(kgPath select 5) == 2, format ["the bands are drawn on the hardware path (path %1: 1 software, 2 hardware)", kgPath select 5]] call kgChk } else { logInfo "GARL6 path: this binary does not report the draw path" }
"""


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


UNLIT = 'kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6'


def pct(x):
    return f"{int(round(x * 100)):03d}"


def settle(hh, mm):
    return [
        "setAccTime 1",
        f"setDate [1985, 6, 10, {hh}, {mm}]",
        "call kgHold",
        "if (true) then { kgT0 = time }",
        "triSimUntil { time > kgT0 + 60 }",
        "call kgHold",
        "triSimFrames 10",
        "setAccTime 0",
    ]


def view(v):
    cam, aim, fov = VIEWS[v]
    spot = f"([[{cam[0]}, {cam[1]}, {cam[2]}], {aim}] call kgViewOn)"
    return [f"{fov} call kgFov", f"triSetView {spot}", f"{fov} call kgFov", "triSimFrames 6"]


def looks(t, v):
    out = []
    out += pair(f"{t}_{v}_l5_100", 'kjSet [kg, "glowLook", 2]; kjSet [kg, "glowTex", 0.45]; 1.0 call kgAll', UNLIT)
    for s in (0.03, 0.15, 0.3, 0.5, 0.75, 1.0, 1.5, 2.0):
        out += pair(f"{t}_{v}_l6_{pct(s)}", f"{s} call kgAll", UNLIT)
    return out


def variants(t, v):
    out = []
    for name, setup in (("tex045", 'kjSet [kg, "glowTex", 0.45]'), ("stone000", 'kjSet [kg, "glowStone", 0]'),
                        ("stone060", 'kjSet [kg, "glowStone", 0.6]'), ("edge015", 'kjSet [kg, "glowEdge", 0.15]'),
                        ("hot080", 'kjSet [kg, "glowHotCore", 0.8]'), ("facet050", 'kjSet [kg, "glowFacet", 0.5]')):
        out += pair(f"{t}_{v}_l6v_{name}", f"{setup}; 1.0 call kgAll", UNLIT)
    return out


def finlight(t, v):
    out = []
    for f, r in ((0.8, 7), (1.5, 7), (1.5, 12)):
        out += pair(f"{t}_{v}_fin{pct(f)}r{r:02d}", f'kjSet [kg, "finReach", {r}]; kjSet [kg, "finLight", {f}]; 1.0 call kgAll', UNLIT)
    out += pair(f"{t}_{v}_fin150r07_s050", 'kjSet [kg, "finReach", 7]; kjSet [kg, "finLight", 1.5]; 0.5 call kgAll', UNLIT)
    return out


def fade(t, v, look):
    # G2: from 1.0 down to stone over 2.4 s (as a pulse's afterglow dies), frames every 0.2 s
    setup = "call kgLook6" if look == 6 else 'kjSet [kg, "glowLook", 2]; kjSet [kg, "glowTex", 0.45]'
    out = [
        "setAccTime 1",
        f"if (true) then {{ {setup}; 1.0 call kgAll }}",
        "triSimFrames 4",
        "if (true) then { [0, 2.4] call kgRamp; kgT0 = time }",
    ]
    for k in range(0, 14):
        out.append(f"triSimUntil {{ time > kgT0 + {k * 0.2:.1f} }}")
        out.append(f'triScreenshot "{t}_{v}_fade{look}_{k:02d}"')
    out.append(f'logInfo format ["GARL6 {t} {v} fade look {look} at the end: %1", call kgNow]')
    out.append('[((call kgNow) select 6) < 0.01, "after the fade every band is back to 0"] call kgChk')
    out.append(f"if (true) then {{ {UNLIT} }}")
    out.append("setAccTime 0")
    return out


def breathlight(t, v):
    # the breath's light on his face, arms and chest. now: round 2's value (fire.sqs KJ_beamT_lights and lightDay
    # 0.6, lightAmb 0); then stronger candidates, and one at the face plus one in front of the chest
    out = []
    reset = 'kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]'
    cands = (
        ("r2", "[5, 4, [0.1, 0.35, 1.0], 0.2] call kgBreathLight"),
        ("a", "[4, 3, [0.4, 1.1, 3.2], 0.12] call kgBreathLight"),
        ("b", "[3, 2, [0.6, 1.6, 4.5], 0.08] call kgBreathLight"),
        ("c", '[4, 3, [0.4, 1.1, 3.2], 0.12] call kgBreathLight; if (true) then { private ["_c"]; _c = kjPoint [kg, "gar_breath"]; kjLight [kg, "breathmid", ([(_c select 0), (_c select 1), (_c select 2) - 10] call kgToModel), [0.3, 0.8, 2.4], 0.1] }'),
    )
    for name, light in cands:
        setup = f'kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; {light}; 1.0 call kgAll'
        out += pair(f"{t}_{v}_bl_{name}", setup, reset + "; 1.0 call kgAll")
    out.append(f"if (true) then {{ {reset} }}")
    return out


def rim(t, v):
    out = []
    for r in (0.6, 0.9, 1.2, 1.6):
        out += pair(f"{t}_{v}_rim{pct(r)}w025", f'kjSet [kg, "rimWidth", 0.25]; kjSet [kg, "rimLight", {r}]', UNLIT)
    out += pair(f"{t}_{v}_rim090w025_s100", 'kjSet [kg, "rimWidth", 0.25]; kjSet [kg, "rimLight", 0.9]; 1.0 call kgAll', UNLIT)
    return out


def body():
    out = []
    for t, hh, mm in (("dusk", 18, 27), ("night", 22, 30)):
        out.append(f"\n// ---- {t} ------------------------------------------")
        out += settle(hh, mm)
        out += view("N")
        out += looks(t, "N")
        out += variants(t, "N")
        out += fade(t, "N", 5)
        out += view("N")
        out += fade(t, "N", 6)
        out += view("N")
        if t == "dusk":
            out += rim(t, "N")
        out += view("B")
        out += finlight(t, "B")
        out += pair(f"{t}_B_l6_100", "1.0 call kgAll", UNLIT)
        out += view("H")
        out += breathlight(t, "H")
        out += pair(f"{t}_H_l6_100", "1.0 call kgAll", UNLIT)
    return out


TAIL = r"""
setAccTime 1
logInfo format ["GARL6 RESULT: %1 checks failed %2", count kgFails, kgFails]
triAssert [(count kgFails) == 0]
triEndTest
"""

TOML = """# [garagon round 3, GLOW] glow look 6, the fin light, the breath light and the rim on UDGaragon (mount
# @udgaragon, read only), close cameras at dusk and night. Written by gen_look6_tests.py. Needs the GLOW
# lane's binary (dist\\gar3-glow). Quiet: nobody is armed, --nosound.
tags = ["kaiju", "experiment", "garagon", "engine"]
binary = "PoseidonGame"
mission = "experiments/kaiju/garagon/art/ingame/GaragonPhoto.Eden"
timeout = 2400
assert_timeout = 120
extra_args = ["--nosound", "--no-strict", "--width", "1600", "--height", "900", "--mods-dir", "..", "--mod", "@udgaragon"]
"""


def main():
    nc = VIEWS["N"][0]
    head = HEAD.replace("@AT@", f"{AT[0]}, {AT[1]}").replace("@DIR@", str(DIR)).replace("@NCAM@", f"{nc[0]}, {nc[1]}, {nc[2]}")
    lines = [head.rstrip("\n")] + body() + [TAIL.strip("\n")]
    with open(os.path.join(HERE, "gar_look6_real.test.sqf"), "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    with open(os.path.join(HERE, "gar_look6_real.test.toml"), "w", newline="\n") as f:
        f.write(TOML)
    print("gar_look6_real: %d lines" % len(lines))


if __name__ == "__main__":
    main()
