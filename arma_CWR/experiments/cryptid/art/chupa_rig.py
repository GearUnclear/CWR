"""The chupacabra's own skeleton: where its joints are, and which bone hangs on which.

Every position is placed on the creature's own body, as the mesh script (chupa_parts.py) shapes it:
the spine runs along its back, the neck starts between the shoulder blades and ends at the back of
the skull, the arms hang from low, narrow shoulders and reach past the knee, and the hind leg is a
digitigrade leg with a high hock and a short row of toes. Only the bone NAMES are the engine's; it
looks bones up by name.

Design space (metres): X = the creature's right, +Y = forward, Z = up, feet on Z = 0.
File space (the P3D and the RTM clips): x = its left, y = up, z = back, same origin. The rest pose
is the same in both, so an identity matrix leaves a bone where the mesh script put it.

Run as a script it writes the joint file the Blender rig reads:  python chupa_rig.py chupacabra_rest.json
"""
import json
import sys

# --- the trunk: joints on the back side of the body, where its spine is
# --- the right limbs; the left ones are the mirror image
JOINTS = {
    "sacrum": (0.0, -0.050, 1.070),         # top of the pelvis, above the root of the tail
    "waist": (0.0, -0.035, 1.150),          # just above the narrowest ring of the belly
    "ribs": (0.0, -0.035, 1.290),           # middle of the rib cage
    "neck_base": (0.0, -0.050, 1.500),      # between the shoulder blades
    "skull": (0.0, -0.035, 1.690),          # back of the skull, top end of the neck
    "scapula": (0.060, -0.060, 1.475),      # inner end of the shoulder blade
    "shoulder": (0.128, -0.022, 1.475),     # centre of the arm's top ball
    "elbow": (0.156, -0.012, 1.095),        # where the elbow spur sits
    "wrist": (0.196, -0.008, 0.835),        # above the long palm
    "hip": (0.078, -0.035, 0.945),          # inside the top of the thigh
    "knee": (0.126, 0.012, 0.595),          # behind the knee cap
    "hock": (0.205, -0.050, 0.205),         # the raised heel, under the heel spur
    "toe": (0.228, 0.070, 0.040),           # the ball of the foot
}

PARENT = {
    "bricho": None, "zebra": "bricho", "hrudnik": "zebra", "krk": "hrudnik", "hlava": "krk",
    "prameno": "hrudnik", "pbiceps": "prameno", "ploket": "pbiceps", "pruka": "ploket",
    "pzadek": "bricho", "pstehno": "pzadek", "pholen": "pstehno", "pchodidlo": "pholen",
    "pprsty": "pchodidlo",
}
PIVOT = {
    "bricho": "sacrum", "zebra": "waist", "hrudnik": "ribs", "krk": "neck_base", "hlava": "skull",
    "prameno": "scapula", "pbiceps": "shoulder", "ploket": "elbow", "pruka": "wrist",
    "pzadek": "sacrum", "pstehno": "hip", "pholen": "knee", "pchodidlo": "hock", "pprsty": "toe",
}
RIGHT = [b for b in PARENT if b[0] == "p"]
LEFT = {b: "l" + b[1:] for b in RIGHT}
for _b in RIGHT:
    PARENT[LEFT[_b]] = LEFT.get(PARENT[_b], PARENT[_b])
    PIVOT[LEFT[_b]] = "L:" + PIVOT[_b]
BONES = list(PARENT)                # the 23 body bones, parents first
# The engine also wants the two weapon bones in every clip; the creature carries nothing, so they ride along.
RIDERS = {"zbran": "pruka", "roura": "hrudnik"}


def joint(name):
    """Design-space position of a joint; "L:" in front means the left one."""
    if name.startswith("L:"):
        x, y, z = JOINTS[name[2:]]
        return (-x, y, z)
    return JOINTS[name]


def to_file(p):
    return (-p[0], p[2], -p[1])


def rest_json():
    piv = {b: [round(v, 5) + 0.0 for v in to_file(joint(PIVOT[b]))] for b in BONES}
    parents = dict(PARENT)
    for b, p in RIDERS.items():
        piv[b], parents[b] = piv[p], p
    return {"format": "ud-rtm-rest/1", "space": "file space: x = its left, y = up, z = back; ground at y = 0",
            "note": "The chupacabra's own joints, written by art/chupa_rig.py.",
            "parents": parents, "pivots": piv}


if __name__ == "__main__":
    with open(sys.argv[1], "w", newline="\n") as fh:
        json.dump(rest_json(), fh, indent=1, sort_keys=True)
        fh.write("\n")
