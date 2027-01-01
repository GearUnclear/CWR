"""[garagon glow 7, 2026-12-07] Writes gar_glow7.test.sqf / .toml and gar_glow7_clip.test.sqf / .toml: Garagon's
fins with his production look 6 set (kj\\fx\\fins.sqs KJG_LOOK6_SET) and, when the binary knows the trait
glowLight, the glow 7 additions (GLOW7 below), on the real model UDGaragon (mount @udgaragon, read only).

The owner (2026-12-07) on look 6: "they just don't look to be glowing, they just look recolored". These frames
are the before/after proof: the same test runs on the old binary (glowLight unknown, round 3's look) and the
new one.

gar_glow7: by day (13:00), at dusk (18:27) and by night (22:30), from behind him (view B, back three-quarter from
the north-east, his back to the camera) and a close-up on the fins from the same spot (view C, narrow lens).
Frames <time>_<view>_<what>; _u is the unlit twin of the same frozen instant; s100 / s160 the band strength.
gar_glow7_clip: dusk, view B, 6 s at 30 frames a second with game time frozen, the bands driven per frame as
the burn drives them (kj\\fx\\fins.sqf KJG_fnBurn2: level 1.15, flicker, a ripple from the tail to the neck
every 1.3 s), so the frames are a 1x clip by construction.

Write: python gen_glow7_tests.py   (writes beside this file)
"""

import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))

AT = (4836.6, 4092.0)  # the v3 plant (gen_look6_tests.py)
DIR = 181.2
CAM_B = (round(AT[0] + 30, 1), round(AT[1] + 30, 1), 20)
AIM_B = "[0, -6, 22]"
# the close-up: from the same side, nearer, on the fins of the hump (triSetView keeps its own lens, so the
# close-up is a nearer camera, not a narrower one)
CAM_C = (round(AT[0] + 13, 1), round(AT[1] + 15, 1), 24)
AIM_C = "[0, -8, 21]"

# Garagon's production look 6 (kj\fx\fins.sqs KJG_LOOK6_SET, 2026-11-30)
PROD = ('kjSet [kg, "glowLook", 3]; kjSet [kg, "glowTex", 0.9]; kjSet [kg, "glowFacet", 0.25]; '
        'kjSet [kg, "glowGain", 1.2]; kjSet [kg, "glowCore", 0.6]; kjSet [kg, "glowEdge", 0.35]; '
        'kjSet [kg, "glowHotCore", 0.7]; kjSet [kg, "glowStone", 0.35]; kjSet [kg, "finLight", 1.0]; '
        'kjSet [kg, "finReach", 5]; kjSet [kg, "lightFlare", 0]')
# glow 7 (sent only when kjSet glowLight answers true, so the old binary shoots round 3's look)
GLOW7 = ('kjSet [kg, "glowLight", 4]; kjSet [kg, "glowColR", 0.12]; kjSet [kg, "glowColG", 0.42]; '
         'kjSet [kg, "glowColB", 1]; kjSet [kg, "glowHotR", 0.18]; kjSet [kg, "glowHotG", 0.5]; '
         'kjSet [kg, "glowHotB", 1]; kjSet [kg, "glowHotCore", 0.3]; kjSet [kg, "finLight", 3]; '
         'kjSet [kg, "finReach", 8]; kjSet [kg, "glowFacet", 0]; kjSet [kg, "glowEdge", 0.75]; '
         'kjSet [kg, "glowStone", 0.1]')

HEAD = r"""// ============================================================================
//  [garagon glow 7] Garagon's fins, production look 6 plus glow 7 when the binary has glowLight. Written by
//  gen_glow7_tests.py; edit that, not this. One GARG7 RESULT line at the end.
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
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARG7 CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARG7 ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4940, 4070, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.75
kgCam camCommit 0
kgProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kgGnd = { kgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kgProbe) select 2 }
kgViewOn = { private ["_c", "_f", "_g0"]; _c = _this select 0; _f = kjPoint [kg, _this select 1]; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); [_c select 0, _g0, _c select 1, (_f select 0) - (_c select 0), (_f select 2) - _g0, (_f select 1) - (_c select 1)] }
// glow 7's spine light (kjxins.sqs KJG_SPINE_LIGHT), following the strongest band
kgSpine = { private ["_b"]; _b = _this; if (_b > 1.5) then { _b = 1.5 }; if (kg7) then { if (_b > 0.02) then { kjLight [kg, "spine", [0, -16, 20], [0.12, 0.45, 1.1], 0.35 * _b] } else { kjLight [kg, "spine", [0, 0, 0], [0, 0, 0], 0] } } }
kgAll = { private ["_s"]; _s = _this; { kjGlowSel [kg, _x, _s, 0] } forEach kgBands; _s call kgSpine }
kgSet7 = { private ["_i", "_m"]; _i = 0; _m = 0; { kjGlowSel [kg, _x, _this select _i, 0]; if ((_this select _i) > _m) then { _m = _this select _i }; _i = _i + 1 } forEach kgBands; _m call kgSpine }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }

kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir @DIR@; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
if (true) then { @PROD@ }
kg7 = false
kg7 = kjSet [kg, "glowLight", 0]
if (kg7) then { @GLOW7@ }
logInfo format ["GARG7 glow 7 %1: glowLight %2 finLight %3 finReach %4 gain %5", kg7, kjGet [kg, "glowLight"], kjGet [kg, "finLight"], kjGet [kg, "finReach"], kjGet [kg, "glowGain"]]
triSetView ([[@CAMB@], @AIMB@] call kgViewOn)
triSimFrames 30
triScreenshot "00_warmup_discard"
[({ _x > 0 } count (call kgVerts)) == 7, "every band is on the model"] call kgChk
"""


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


def view(close):
    c, aim = (CAM_C, AIM_C) if close else (CAM_B, AIM_B)
    return [f"triSetView ([[{c[0]}, {c[1]}, {c[2]}], {aim}] call kgViewOn)", "triSimFrames 20"]


def shot(name, strength):
    # 90 frames: the camera's exposure adapts to the lit fins (camAdapt, about a second), as it does in play
    return [f"if (true) then {{ {strength} call kgAll }}", "triSimFrames 90", f'triScreenshot "{name}"']


def head():
    return (HEAD.replace("@AT@", f"{AT[0]}, {AT[1]}").replace("@DIR@", str(DIR)).replace("@PROD@", PROD)
            .replace("@GLOW7@", GLOW7).replace("@CAMB@", f"{CAM_B[0]}, {CAM_B[1]}, {CAM_B[2]}")
            .replace("@AIMB@", AIM_B))


def tail(path_check=True):
    return [
        "0 call kgAll",
        "setAccTime 1",
        'logInfo format ["GARG7 RESULT: %1 checks failed %2", count kgFails, kgFails]',
        "triAssert [(count kgFails) == 0]",
        "triEndTest",
    ]


def stills():
    out = []
    for tag, hh, mm in (("day", 13, 0), ("dusk", 18, 27), ("night", 22, 30)):
        out += [f"// ---- {tag} ----"] + settle(hh, mm)
        out += view(False)
        out += shot(f"{tag}_B_u", 0) + shot(f"{tag}_B_s100", 1.0) + shot(f"{tag}_B_s160", 1.6)
        out += view(True)
        out += shot(f"{tag}_C_u", 0) + shot(f"{tag}_C_s100", 1.0) + shot(f"{tag}_C_s160", 1.6)
        out += ["0 call kgAll"]
    return out


def burn(t, b):
    """Band b (0 tail .. 6 neck) at time t: the burn level, an uneven flicker and the ripple tail to neck."""
    level = 1.15
    flick = 0.07 * math.sin(2 * math.pi * 1.7 * t + 1.3 * b) + 0.04 * math.sin(2 * math.pi * 3.1 * t + 2.1 * b)
    rip = 0.0
    for k in range(-1, 6):
        t0 = 0.4 + 1.3 * k + 0.55 * b / 6.0
        rip += 0.45 * math.exp(-((t - t0) / 0.12) ** 2)
    return round(max(0.0, min(2.0, level + flick + rip)), 3)


def clip():
    out = ["// ---- dusk burn clip, view B, 6 s at 30 fps, game time frozen ----"] + settle(18, 27) + view(False)
    out += [f"if (true) then {{ {[burn(0, b) for b in range(7)]} call kgSet7 }}", "triSimFrames 90"]
    for f in range(180):
        t = f / 30.0
        s = [burn(t, b) for b in range(7)]
        out += [f"if (true) then {{ {s} call kgSet7 }}", "triSimFrames 2", f'triScreenshot "clip_{f:03d}"']
    return out


TOML = """# [garagon glow 7] Written by gen_glow7_tests.py. Garagon's fins, production look 6 plus glow 7 when the binary
# has glowLight. Quiet: nobody is armed, --nosound.
tags = ["kaiju", "experiment", "garagon", "engine"]
binary = "PoseidonGame"
mission = "experiments/kaiju/garagon/art/ingame/GaragonPhoto.Eden"
timeout = {to}
assert_timeout = 120
extra_args = ["--nosound", "--no-strict", "--width", "1600", "--height", "900", "--mods-dir", "..", "--mod", "@udgaragon"]
"""


def write(name, body, to):
    with open(os.path.join(HERE, name + ".test.sqf"), "w", newline="\n") as f:
        f.write(head() + "\n".join(body) + "\n")
    with open(os.path.join(HERE, name + ".test.toml"), "w", newline="\n") as f:
        f.write(TOML.format(to=to))


if __name__ == "__main__":
    write("gar_glow7", stills() + tail(), 1500)
    write("gar_glow7_clip", clip() + tail(), 1800)
    print("wrote gar_glow7 and gar_glow7_clip")
