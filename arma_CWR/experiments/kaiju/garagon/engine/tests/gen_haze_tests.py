"""[garagon haze, 2026-12-07] Writes gar_haze.test.sqf / .toml and gar_haze_clip.test.sqf / .toml: Garagon's glow 7
fins (gen_glow7_tests.py: same plant, cameras and look) with and without the blue haze the kaiju glow now spreads
past the fin edge (trait glowHaze; 0 = glow 7 exactly).

The owner (2026-12-07) on glow 7's board: "Yes, add haze", and "blue blue blue": the glow and its haze blue
throughout. By day and at dusk glow 7's light stopped dead at the fin edge.

gar_haze: day (13:00), dusk (18:27), night (22:30); view B (back three-quarter) and C (close-up), bands at 1.0.
Each moment is shot with glowHaze 0 (glow 7 as it is) and then at the HAZES weights, frozen game time, so the
frames differ by the haze alone. Frames <time>_<view>_h<weight x 100>. One check: the binary knows glowHaze.
gar_haze_clip: glow 7's 1x dusk burn clip (6 s, 30 fps, game time frozen) with the haze at weight 1.

Write: python gen_haze_tests.py   (writes beside this file)
"""

import os

import gen_glow7_tests as g7

HERE = os.path.dirname(os.path.abspath(__file__))
HAZES = (0, 1, 1.6)  # 0 = glow 7 now; 1 = the shipped default


def haze_on():
    return [
        "kgH = false",
        'if (kg7) then { kgH = kjSet [kg, "glowHaze", 1] }',
        '[kgH, "the binary has glowHaze (the kaiju glow haze)"] call kgChk',
        'logInfo format ["GARH haze %1: glowHaze %2", kgH, kjGet [kg, "glowHaze"]]',
    ]


def hazed(name, weight, strength=1.0, settle=90):
    return [f'if (kgH) then {{ kjSet [kg, "glowHaze", {weight}] }}'] + g7.shot(name, strength)[:1] + [
        f"triSimFrames {settle}", f'triScreenshot "{name}"']


def stills():
    out = haze_on()
    for tag, hh, mm in (("day", 13, 0), ("dusk", 18, 27), ("night", 22, 30)):
        out += [f"// ---- {tag} ----"] + g7.settle(hh, mm)
        for v, close in (("B", False), ("C", True)):
            out += g7.view(close)
            first = True
            for w in HAZES:
                # the first frame of a view waits for the camera to settle on the lit fins; the rest change the
                # haze only (display light, after the camera: the exposure does not move)
                out += hazed(f"{tag}_{v}_h{int(w * 100):03d}", w, 1.0, 90 if first else 10)
                first = False
            # a look probe: the fin's edge darker against its core (glowEdge 0.35, glow 7 has 0.75), haze 1
            out += ['if (kgH) then { kjSet [kg, "glowEdge", 0.35] }'] + hazed(f"{tag}_{v}_h100e35", 1, 1.0, 20)
            out += ['if (kgH) then { kjSet [kg, "glowEdge", 0.75] }']
        out += ["0 call kgAll"]
    return out


def clip():
    body = g7.clip()
    return haze_on() + ['if (kgH) then { kjSet [kg, "glowHaze", 1] }'] + body


def write(name, body, to):
    head = g7.head().replace("[garagon glow 7] Garagon's fins, production look 6 plus glow 7 when the binary has "
                             "glowLight. Written by\n//  gen_glow7_tests.py",
                             "[garagon haze] Garagon's glow 7 fins with and without the glow's blue haze. Written "
                             "by\n//  gen_haze_tests.py")
    with open(os.path.join(HERE, name + ".test.sqf"), "w", newline="\n") as f:
        f.write(head + "\n".join(body) + "\n")
    with open(os.path.join(HERE, name + ".test.toml"), "w", newline="\n") as f:
        f.write(g7.TOML.replace("[garagon glow 7] Written by gen_glow7_tests.py. Garagon's fins, production look 6 "
                                "plus glow 7 when the binary\n# has glowLight.",
                                "[garagon haze] Written by gen_haze_tests.py. Garagon's glow 7 fins with and "
                                "without the\n# glow's blue haze.").format(to=to))


if __name__ == "__main__":
    write("gar_haze", stills() + g7.tail(), 1500)
    write("gar_haze_clip", clip() + g7.tail(), 1800)
    print("wrote gar_haze and gar_haze_clip")
