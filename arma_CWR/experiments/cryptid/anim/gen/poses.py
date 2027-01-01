"""The poses every clip starts from or passes through.

Angles (pitch, roll, yaw) in degrees, convention in chupa_fk.py. 'h' = pelvis
joint height above the ground in metres, 'y' = forward offset of the pelvis in
metres (on top of the clip's travel), 'x' = sideways (+ = the creature's right).
"""
import numpy as np
import chupa_fk as K
from clipkit import sym, merge

# ------------------------------------------------------------------ signature asymmetry
# Present in every hub unless a clip says otherwise:
#   A1 head carried rolled +8 (tilted toward its right)
#   A2 left shoulder hiked: lrameno roll -20 (right -10)
#   A3 right arm lags the gait by 3 frames and swings at 60 %
#   A4 left hind foot lifts low and lands late (drags)
HEAD_ROLL = 8

# ------------------------------------------------------------------ helpers
def hub_tips(hub):
    """World tip positions (claws, toes) and head pivot of a hub with pelvis at (0, 0, h)."""
    from clipkit import tips
    p = dict(hub)
    root = np.array([0.0, 0.0, hub["h"] - K.joint("sacrum")[2]])
    p["root_t"] = root
    m = K.fk(p)
    out = {}
    for limb, (bone, pt) in tips().items():
        out[limb] = K.xf(m, bone, pt)
    out["head"] = K.xf(m, "krk", K.joint("skull"))
    return out



# ------------------------------------------------------------------ hubs
PRONE = sym({  # all fours, belly low, elbows above the back, neck vertical, head level
    "bricho": (-62, 0, 0), "zebra": (-20, 0, 0), "hrudnik": (-12, 0, 0),
    "krk": (72, 0, 0), "hlava": (20, HEAD_ROLL, 0),
    "pstehno": (120, 0, -35), "pholen": (-140, 0, 0), "pchodidlo": (60, 0, 0), "pprsty": (-20, 0, 0),
    "prameno": (0, -10, 0), "pbiceps": (-35, -85, 0), "ploket": (115, 0, -20), "pruka": (30, 0, 0),
})
PRONE["lrameno"] = (0, -20, 0)
PRONE["h"] = 0.43

CROUCH = sym({  # hunched biped, torso near flat, claws hanging to the ground
    "bricho": (-40, 0, 0), "zebra": (-18, 0, 0), "hrudnik": (-16, 0, 0),
    "krk": (45, 0, 0), "hlava": (25, HEAD_ROLL, 0),
    "pstehno": (95, -6, 0), "pholen": (-120, 0, 0), "pchodidlo": (45, 0, 0), "pprsty": (-15, 0, 0),
    "prameno": (0, -10, 0), "pbiceps": (74, -10, 0), "ploket": (26, 0, 0), "pruka": (0, 0, 0),
})
CROUCH["lrameno"] = (0, -20, 0)
CROUCH["h"] = 0.79

UP = sym({  # attack stance: tall, chest forward, right claws high, left low
    "bricho": (-15, 0, 0), "zebra": (-10, 0, 0), "hrudnik": (-10, 0, 0),
    "krk": (20, 0, 0), "hlava": (15, HEAD_ROLL, 0),
    "pstehno": (35, -4, 0), "pholen": (-50, 0, 0), "pchodidlo": (15, 0, 0),
    "prameno": (0, -10, 0),
})
UP.update({"pbiceps": (110, 0, -30), "ploket": (45, 0, 0), "pruka": (-20, 0, 0),
           "lbiceps": (45, -35, 10), "lloket": (75, 0, 0), "lruka": (0, 0, 0), "lrameno": (0, -20, 0)})
UP["h"] = 1.09

PIN = sym({  # on a fallen man: forelimbs pinning wide, head down at his neck
    "bricho": (-68, 0, 0), "zebra": (-22, 0, 0), "hrudnik": (-20, 0, 0),
    "krk": (30, 0, 0), "hlava": (-25, HEAD_ROLL, 0),
    "pstehno": (115, 0, -30), "pholen": (-135, 0, 0), "pchodidlo": (60, 0, 0), "pprsty": (-20, 0, 0),
    "prameno": (0, -10, 0), "pbiceps": (20, -60, 0), "ploket": (70, 0, -10), "pruka": (35, 0, 0),
})
PIN["lrameno"] = (0, -20, 0)
PIN["h"] = 0.52

GAL = sym({  # gallop base: chest flat and low, elbows out (not up), neck forward
    "bricho": (-70, 0, 0), "zebra": (-14, 0, 0), "hrudnik": (-8, 0, 0),
    "krk": (55, 0, 0), "hlava": (37, HEAD_ROLL, 0),
    "pstehno": (100, 0, -15), "pholen": (-120, 0, 0), "pchodidlo": (50, 0, 0), "pprsty": (-15, 0, 0),
    "prameno": (0, -10, 0), "pbiceps": (60, -45, 0), "ploket": (40, 0, -10), "pruka": (20, 0, 0),
})
GAL["lrameno"] = (0, -20, 0)
GAL["h"] = 0.62

def plant_hub(hub, limbs, chain=("elbow", "wrist")):
    """Solve the given limbs of a hub so their tips sit at the given height, same x/y."""
    from clipkit import solve_limb, CH
    vals = {(b, a): hub.get(b, (0, 0, 0))[a] for b, a in CH}
    root = np.array([0.0, 0.0, hub["h"] - K.joint("sacrum")[2]])
    T = hub_tips(hub)
    for limb, z in limbs.items():
        from clipkit import IKCH
        bs = IKCH[limb]
        dof = [(bs[1], 0), (bs[2], 0)] if chain == ("elbow", "wrist") else None
        solve_limb(vals, root, limb, np.array([T[limb][0], T[limb][1], z]), key=("hub", id(hub), limb), dof=dof, w_lat=0.0)
    for b in K.BONES:
        if b in hub or any(abs(vals[(b, a)]) > 1e-6 for a in range(3)):
            hub[b] = tuple(round(vals[(b, a)], 1) for a in range(3))


def plant_feet(hub, y, tilt):
    """Bend hips and knees so both feet stand on the ground with the middle toe at y (from the pelvis)
    and the foot tilted by tilt degrees (negative = heel high). The heights and lean of the body stay."""
    from scipy.optimize import least_squares
    root = np.array([0.0, 0.0, hub["h"] - K.joint("sacrum")[2]])
    toes = np.isin(K.mesh()[1], ["pchodidlo", "pprsty"])
    hip0, knee0 = hub["pstehno"][0], hub["pholen"][0]

    def bend(x):
        p = dict(hub, root_t=root)
        p["pstehno"] = (x[0],) + tuple(hub["pstehno"][1:])
        p["pholen"] = (x[1], 0, 0)
        p["pchodidlo"] = (tilt - hub["bricho"][0] - x[0] - x[1], 0, 0)
        return p

    def miss(x):
        m = K.fk(bend(x))
        return [(K.xf(m, "pprsty", K.landmarks()["toe_R"])[1] - y) * 50, K.skin(m)[toes, 2].min() * 50,
                (x[0] - hip0) * 0.002, (x[1] - knee0) * 0.002]

    r = least_squares(miss, [hip0, knee0], bounds=([-20, -160], [165, -5]))
    p = bend(r.x)
    for b in ("pstehno", "pholen", "pchodidlo"):
        hub[b] = hub[K.MIRROR[b]] = tuple(round(float(v), 1) for v in p[b])


GAL["ploket"] = GAL["lloket"] = (75, 0, -10)
GAL["pbiceps"] = GAL["lbiceps"] = (60, -25, 0)
plant_hub(PRONE, {"RF": 0.0, "LF": 0.0})
plant_feet(PRONE, -0.14, -33)
plant_feet(CROUCH, 0.02, -20)
plant_hub(GAL, {"RF": 0.0, "LF": 0.0})
PIN["h"] = 0.56
plant_hub(PIN, {"RF": 0.12, "LF": 0.12})
plant_feet(PIN, -0.21, -25)

HUBS = {"PRONE": PRONE, "CROUCH": CROUCH, "UP": UP, "PIN": PIN, "GALLOP": GAL}

# run poses, built on the hubs
LOPE = merge(CROUCH, {"bricho": (-45, 0, 0), "zebra": (-15, 0, 0), "hrudnik": (-10, 0, 0), "krk": (55, 0, 0),
                      "pbiceps": (60, -12, 0), "lbiceps": (60, -12, 0), "ploket": (25, 0, 0), "lloket": (25, 0, 0), "h": 0.82})
RUSH = merge(UP, {"bricho": (-25, 0, 0), "zebra": (-12, 0, 0), "hrudnik": (-8, 0, 0), "krk": (35, 0, 0), "h": 1.02})
