"""Garagon's settings for the finishing exporter (finish_garagon.py). Started from
integration\\addon\\models\\creature_cfg.py (Dedushka A and the Hound, which stay as they are).

File space in every number given as a point: x = his left, y = up, z = back, metres (the joint
file's space). Garagon is built facing -Y in Blender, so no yaw turn is made.
"""

ADDON = "udgaragon"          # texture prefix: udgaragon\<stem>.paa (31 characters at most)
MODEL = "garagon"            # model stem of the contract: garagon.p3d
N_BANDS = 7                  # kj_glow1 (tail end) .. kj_glow7 (neck); fin material gar_fin<n>
MASS_KG = 2.0e7              # as Dedushka

# ---- weights ---------------------------------------------------------------------------------------
# The art build blends its own weights (at most 3 bones, 1/128 steps). The exporter only checks them
# and repairs what breaks a rule (no bone, over 4 bones, a sum off 1). Rules in the form of
# creature_cfg.WEIGHTS can be listed here and are applied only with --weightfix 1.
WEIGHTS = []

# ---- clips: the joint file's "anim" block -------------------------------------------------------------
# The anim lane owns the clips (garagon\anim\gen_gar_anim.py). Only the fall is set here, as for
# Dedushka: he falls on his chest, lifted by the forward depth of the trunk (fall_depth is measured).
ANIM = {"fall_crumple": 1}

# ---- collision and hit shapes ----------------------------------------------------------------------
# (name, owner bone, [bones whose vertices it wraps], axis from joint, axis to joint or "@point" or None
# for up, options). One tapered box each, convex, in ONE bone, so it follows the animation.
# fire: only in FireGeometry. split_throat: the box is two, the throat piece (its own name) cut out of
# the front of the neck round the joint file's point `throat` (THROAT below), the rest the neck.
HULLS = [
    ("pelvis", "bricho", ["bricho"], None, None, {}),
    ("waist", "zebra", ["zebra"], "zebra", "hrudnik", {"min_side": 3.0}),
    ("chest", "hrudnik", ["hrudnik", "lrameno", "prameno"], None, None, {}),
    ("neck", "krk", ["krk"], "krk", "hlava", {"split_throat": "throat"}),
    ("head", "hlava", ["hlava"], "hlava", "@mouth", {}),
    ("jaw", "ded_jaw", ["ded_jaw"], "ded_jaw", "@mouth", {}),
    ("arm_l", "lbiceps", ["lbiceps"], "lbiceps", "lloket", {}),
    ("arm_r", "pbiceps", ["pbiceps"], "pbiceps", "ploket", {}),
    ("forearm_l", "lloket", ["lloket"], "lloket", "lruka", {"fire": True}),
    ("forearm_r", "ploket", ["ploket"], "ploket", "pruka", {"fire": True}),
    ("hand_l", "lruka", ["lruka"], "lruka", "@hand_l", {"fire": True}),
    ("hand_r", "pruka", ["pruka"], "pruka", "@hand_r", {"fire": True}),
    ("thigh_l", "lstehno", ["lstehno"], "lstehno", "lholen", {}),
    ("thigh_r", "pstehno", ["pstehno"], "pstehno", "pholen", {}),
    ("shin_l", "lholen", ["lholen"], "lholen", "lchodidlo", {"fire": True}),
    ("shin_r", "pholen", ["pholen"], "pholen", "pchodidlo", {"fire": True}),
    ("foot_l", "lchodidlo", ["lchodidlo", "lprsty"], "@heel_l", "lprsty", {"fire": True, "flat": True}),
    ("foot_r", "pchodidlo", ["pchodidlo", "pprsty"], "@heel_r", "pprsty", {"fire": True, "flat": True}),
    # The tail is in FireGeometry only: it drags low (5 to 19 m) and reaches 20 m back, and as part of the
    # collision shape it alone took the radius from 26.0 to 28.6 m (round 1 blockout), so the whole
    # shape had to be drawn in to 0.75 of its size instead of 0.82. The tail sweep is scripted.
    ("tail1", "ded_tail1", ["ded_tail1"], "ded_tail1", "ded_tail2", {"fire": True}),
    ("tail2", "ded_tail2", ["ded_tail2"], "ded_tail2", "ded_tail3", {"fire": True}),
    ("tail3", "ded_tail3", ["ded_tail3"], "ded_tail3", "@tail_tip", {"fire": True}),
]
# The fin slabs are thin and stand up to 2.3 m off the back: a box round them is mostly air. They are
# left out of the hulls (a round at a fin goes on into the back box behind it).
HULL_SKIP_FINS = True
# The throat piece: every vertex of these bones within THROAT_R metres of the joint file's `throat`.
THROAT = {"bones": ["krk", "hlava", "ded_jaw", "hrudnik"], "r": 4.0, "min_side": 2.5}

# Named hit regions in FireGeometry: selection name -> the hulls in it (the combat feature tells the
# place of a hit from its position; the names are there for it or the engine to use).
REGIONS = {
    "gar_hit_throat": ["throat"],
    "ded_hit_head": ["head", "jaw", "neck"],
    "ded_hit_body": ["chest", "pelvis", "waist", "tail1", "tail2", "tail3"],
    "ded_hit_arms": ["arm_l", "arm_r", "forearm_l", "forearm_r", "hand_l", "hand_r"],
    "ded_hit_legs": ["thigh_l", "thigh_r", "shin_l", "shin_r", "foot_l", "foot_r"],
}

GEO_FLOOR = 0.17             # share of the height under which Geometry has nothing
GEO_SWING_MARGIN = 2.0       # swinging parts are cut this much higher still
# The radius of the collision shape (half the diagonal of its box). The shared combat tuning (who
# fires at him, what a round costs) was measured on Dedushka A's 21.32 m; Garagon uses the same kj\
# scripts and the same toughness numbers, so his shape is drawn in to that radius when it is larger.
# None = leave it life size. See finish_garagon.py and the build README for the measured value.
GEO_RADIUS = 21.32

# ---- far LODs --------------------------------------------------------------------------------------
# Body (far_lod.py, run on a copy of LOD0 without the fins):
# (resolution as a share of the height, voxel size m, triangles, hide sheet px, glow sheet px (unused),
#  smallest piece kept m). The last LOD is also the shadow LOD: at most 512 faces in all, fins included.
FAR = [(0.50, 0.30, 2400, 1024, 64, 0.9), (0.80, 0.50, 900, 512, 64, 1.6), (1.15, 0.80, 300, 256, 64, 2.4)]   # round 5: 300 (was 360), the rock-slab fins need more of the 512 shadow LOD faces
# Fins: kept as their own pieces with their LOD0 UVs, gar_fin<n> textures and kj_glow<n> selections,
# reduced to this share of their LOD0 triangles per far LOD. A band is never dropped.
FAR_FINS = [0.50, 0.25, 0.09]
FAR_FIN_MIN_TRIS = 4         # per fin slab; a slab reduced under this keeps its LOD0 shape at that LOD
FAR_TEX_PX = 1024            # the LOD0 sheets are read at this size for the far bakes
SHADOW_MAX_FACES = 512

# ---- memory points ---------------------------------------------------------------------------------
BREATH_DOWN_DEG = 10.0       # gar_breath_dir: 1 m ahead of the mouth, this many degrees below level
ZAMERNY_IN_M = 1.0           # zamerny: this far inside the front of the chest, at the chest joint's height
