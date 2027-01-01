"""Procedural hand-paint of the chupacabra atlas (512x512 colour map).

python paint_chupa.py <texel_data.npz> [out_dir]

out_dir defaults to art/textures.

Reads the per-texel surface data baked by bake_texel_data.py (design-space
position, smooth normal, region, bone group, island, fan tip value) and paints
every feature in 3D: the hide colours, painted top light and occlusion, ribs,
hip bones, shoulder blades, spine knobs, tendons, scars, old wounds, dried
blood, mud, quills, claws, teeth, mouth, socket and the ember eye. Because each
texel is coloured from its 3D position, strokes run continuously across UV
seams. Texels outside the islands get the nearest island colour (padding) so
mipmaps and DXT1 blocks do not bleed background into the model.

Only numpy, scipy and Pillow; no external images. Fixed seeds, so the output
is reproducible.
"""
import os
import sys
import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.normpath(os.path.join(HERE, ".."))
DATA = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "texel_data.npz")
sys.path.insert(0, ART)
import chupa_rig  # noqa: E402
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ART, "textures")
S = 512

d = np.load(DATA)
pos3 = d["pos"].astype(np.float64)
nrm3 = d["nrm"].astype(np.float64)
rid2 = d["rid"].astype(int)
grp2 = d["grp"].astype(int)
isl2 = d["isl"].astype(int)
tip2 = d["tip"].astype(np.float64)
inside2 = d["inside"]
cov = d["covered"]
REG = list(d["regions"])
GRP = list(d["groups"])
ISL = list(d["islands"])

# work on the flat list of covered texels
P = pos3[cov]
N = nrm3[cov]
X, Y, Z = np.abs(P[:, 0]), P[:, 1], P[:, 2]
NX, NY, NZ = N[:, 0] * np.sign(P[:, 0] + 1e-9), N[:, 1], N[:, 2]  # NX > 0 = facing outward
rid = rid2[cov]
grp = grp2[cov]
isl = isl2[cov]
tip = tip2[cov]
n = len(P)
PA = np.stack([X, Y, Z], 1)  # mirrored-half position (x >= 0)


def hexc(h):
    h = h.lstrip("#")
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], np.float64) / 255.0


HIDE = hexc("#616957")
STRIPE = hexc("#454a40")
BELLY = hexc("#7d7d6b")
BONE = hexc("#a89e80")
QUILL = hexc("#26211f")
TOOTH = hexc("#dbd1a8")
MOUTH = hexc("#5c1214")
SOCKET = hexc("#2b2b26")
EYE = hexc("#ff8c26")
BLOOD_OLD = hexc("#230b08")
BLOOD = hexc("#3e130e")
BLOOD_WET = hexc("#6a1812")
SCAR = hexc("#857a6c")
MUD = hexc("#4b4434")


def R(name):
    return rid == REG.index(name)


def G(*names):
    return np.isin(grp, [GRP.index(g) for g in names])


def I(*names):
    return np.isin(isl, [ISL.index(i) for i in names])


def sstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


# ------------------------------------------------------------------ 3D value noise
_perm = np.random.default_rng(7).permutation(4096)


def _hash(ix, iy, iz, seed):
    h = (ix * 73856093) ^ (iy * 19349663) ^ (iz * 83492791) ^ (seed * 2654435761)
    h = h & 0xFFFFFFFF
    h = _perm[h % 4096] ^ (h >> 12)
    return (_perm[h % 4096] + (h % 997) * 4096) % 65536 / 65535.0


def vnoise(p, seed=0):
    p = np.asarray(p, np.float64) + seed * 17.13
    i = np.floor(p).astype(np.int64)
    f = p - i
    f = f * f * (3 - 2 * f)
    out = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (f[:, 0] if dx else 1 - f[:, 0]) * (f[:, 1] if dy else 1 - f[:, 1]) * (f[:, 2] if dz else 1 - f[:, 2])
                out = out + w * _hash(i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz, seed)
    return out


def fbm(p, octaves=4, seed=0):
    a, s, tot = 0.5, 1.0, 0.0
    out = 0.0
    for o in range(octaves):
        out = out + a * vnoise(p * s, seed + o * 31)
        tot += a
        a *= 0.5
        s *= 2.03
    return out / tot


def seg_dist(p, a, b):
    a = np.asarray(a, np.float64)
    b = np.asarray(b, np.float64)
    ab = b - a
    t = np.clip(((p - a) @ ab) / max(ab @ ab, 1e-12), 0, 1)
    q = a + t[:, None] * ab
    return np.linalg.norm(p - q, axis=1), t


col = np.zeros((n, 3))


def over(mask_alpha, c):
    """Paint colour c (rgb or per-texel rgb) with alpha (n,) over col."""
    global col
    a = np.clip(mask_alpha, 0, 1)[:, None]
    col = col * (1 - a) + np.asarray(c) * a


def mul(f):
    global col
    col = col * np.asarray(f)[:, None]


# body part masks
body = R("skin") | R("back") | R("belly")
headg = G("hlava")
torso_g = G("bricho", "zebra", "hrudnik", "pzadek") & I("torso", "torso_cs", "torso_ce")
tail_m = I("tail")
neck_m = I("neck")
arm_m = I("arm", "arm_cs", "arm_ce") | G("prameno", "pbiceps", "ploket", "pruka")
hand_m = G("pruka")
leg_m = I("leg", "leg_cs", "foot", "foot_ce") | G("pstehno", "pholen", "pchodidlo", "pprsty")

# torso centre line (y as a function of z) for the rib angle
tm = torso_g & (rid >= 0)
zb = np.arange(0.80, 1.62, 0.02)
yc_tab = []
for z0 in zb:
    b = tm & (np.abs(Z - z0) < 0.02)
    yc_tab.append(0.5 * (Y[b].min() + Y[b].max()) if b.sum() > 10 else np.nan)
yc_tab = np.array(yc_tab)
ok = ~np.isnan(yc_tab)
yc_tab = np.interp(zb, zb[ok], yc_tab[ok])
YC = np.interp(Z, zb, yc_tab)
PHI = np.arctan2(X, Y - YC)  # 0 = front, pi/2 = side, pi = back

# ================================================================== 1. base hide
large = fbm(PA * 7.0, 3, 1)          # big blotches (~15 cm)
mid = fbm(PA * 26.0, 3, 2)
grain = vnoise(PA * 140.0, 3)
# brush strokes run along the body axis (z) for body and limbs, along y on the head
axis_scale = np.where(headg[:, None], [70.0, 14.0, 70.0], [70.0, 70.0, 12.0])
stroke = fbm(PA * axis_scale, 2, 4)

base = np.tile(HIDE, (n, 1))
# hue drift: some patches greener, some greyer / browner
green = HIDE * np.array([0.92, 1.04, 0.92])
brown = HIDE * np.array([1.06, 0.98, 0.90])
t = sstep(0.35, 0.65, large)[:, None]
base = base * (1 - t) + (green * 0.55 + brown * 0.45) * t
base = base * (1 - 0.35 * sstep(0.55, 0.75, mid))[:, None] + brown * (0.35 * sstep(0.55, 0.75, mid))[:, None]

# dorsal stripe: down the back midline, over the skull, down the tail
dors = np.zeros(n)
dors = np.maximum(dors, (torso_g | neck_m) * (1 - sstep(0.035, 0.095, X)) * sstep(-0.1, 0.6, -NY))
dors = np.maximum(dors, tail_m * sstep(-0.3, 0.4, -NY + 0.4 * NZ))
dors = np.maximum(dors, headg * body * (1 - sstep(0.012, 0.045, X)) * sstep(0.1, 0.7, NZ) * sstep(1.66, 1.71, Z))
# limbs: outer back side a little darker
dors = np.maximum(dors, (arm_m | leg_m) * 0.45 * sstep(0.0, 0.8, -NY * 0.7 + NX * 0.5))
dors = np.clip(dors + 0.25 * (mid - 0.5) * (dors > 0.05), 0, 1)
base = base * (1 - dors[:, None]) + STRIPE * dors[:, None]

# sick pale belly, throat, under the jaw, inner limbs
ven = np.zeros(n)
ven = np.maximum(ven, torso_g * sstep(0.25, 0.8, NY) * (1 - sstep(0.06, 0.115, X)) * sstep(0.9, 1.0, Z))
ven = np.maximum(ven, neck_m * sstep(0.2, 0.8, NY - 0.3 * NZ) * (1 - sstep(0.02, 0.05, X)))
ven = np.maximum(ven, (headg & body) * sstep(0.1, 0.7, -NZ) * (Y > -0.02))
ven = np.maximum(ven, (arm_m | leg_m) * 0.55 * sstep(0.1, 0.8, -NX))
ven = np.maximum(ven, R("belly") * 0.85)
ven = np.clip(ven * (0.85 + 0.3 * (large - 0.5)), 0, 1)
sick = BELLY * np.array([1.0, 1.0, 0.93])
base = base * (1 - ven[:, None]) + sick * ven[:, None]

lum = base @ np.array([0.30, 0.59, 0.11])
base = base * 0.85 + lum[:, None] * 0.15
col = base.copy()

# grain and brush strokes (hand-painted break-up, not photo noise)
mul(0.93 + 0.12 * stroke + 0.06 * (grain - 0.5))

# ================================================================== 2. painted light and occlusion
light = 0.86 + 0.24 * NZ + 0.05 * NY            # top light, slightly from the front
light += 0.05 * np.clip(NX, 0, 1)                # outer faces catch the light
ao = np.ones(n)
ao *= 0.80 + 0.20 * sstep(0.0, 0.55, Z)          # darker toward the ground
# arm hanging beside the ribs: shadow on the torso side, and on the inner arm
ao *= 1 - 0.28 * torso_g * sstep(0.07, 0.12, X) * sstep(0.2, 0.8, NX) * sstep(1.05, 1.2, Z) * (1 - sstep(1.42, 1.5, Z))
ao *= 1 - 0.22 * arm_m * sstep(0.1, 0.8, -NX)
# crotch and inner thigh
ao *= 1 - 0.30 * leg_m * sstep(0.0, 0.7, -NX) * sstep(0.7, 0.95, Z)
ao *= 1 - 0.30 * torso_g * (1 - sstep(0.02, 0.07, X)) * (1 - sstep(0.86, 0.96, Z))
# under the jaw and the back of the skull onto the neck
ao *= 1 - 0.30 * neck_m * sstep(1.58, 1.66, Z) * sstep(0.0, 0.6, NY)
ao *= 1 - 0.25 * (headg & body) * sstep(0.2, 0.8, -NZ)
# armpit
d_pit, _ = seg_dist(PA, (0.12, -0.01, 1.40), (0.12, 0.01, 1.36))
ao *= 1 - 0.35 * (1 - sstep(0.0, 0.05, d_pit)) * (torso_g | arm_m)
shade = np.where(body, light * ao, 1.0)
mul(shade)


def highlight(alpha, strength=0.22, tint=BONE):
    """Painted light stroke: lift toward a pale bony tint."""
    over(alpha * strength / 0.22 * 0.22, col * 0.35 + tint * 0.85)


def shadow(alpha, strength=0.4):
    over(alpha * strength, col * 0.35 + np.array([0.04, 0.05, 0.04]))


# ================================================================== 3. ribs, sternum, belly hollow
s = Z + 0.05 * np.cos(PHI)
SP = 0.046
fr = ((s - 1.10) / SP) % 1.0
rib_n = np.floor((s - 1.10) / SP)
wob = 0.12 * (vnoise(PA * np.array([5, 5, 30.0]), 11) - 0.5)
fr = (fr + wob) % 1.0
rib_hi = np.exp(-((fr - 0.42) / 0.12) ** 2)
rib_sh = np.exp(-((fr - 0.80) / 0.11) ** 2)
x_arch = 1.17 + 0.20 * (1 - sstep(0.0, 0.10, X))     # costal arch on the front
vis = torso_g * body * (rib_n >= 0) * (rib_n <= 7)
vis = vis * np.where(PHI < 1.3, sstep(x_arch - 0.005, x_arch + 0.03, Z), 1.0)
vis = vis * sstep(0.25, 0.75, PHI) * (1 - 0.55 * sstep(2.1, 2.7, PHI))
vis = vis * (1 - sstep(1.47, 1.52, Z)) * (0.75 + 0.5 * (mid - 0.5))
highlight(vis * rib_hi * 0.9)
shadow(vis * rib_sh, 0.55)
# costal arch: a hard shadow under the rib cage where the belly is sucked in
arch_line = torso_g * body * (PHI < 1.6) * np.exp(-((Z - (x_arch - 0.025)) / 0.018) ** 2) * sstep(0.1, 0.6, NY)
shadow(arch_line, 0.55)
hollow = torso_g * body * sstep(0.5, 1.8, PHI) * (1 - sstep(1.8, 2.6, PHI)) * sstep(1.02, 1.07, Z) * (1 - sstep(1.12, 1.17, Z))
shadow(hollow, 0.35)
# sternum ridge
stern = torso_g * (1 - sstep(0.006, 0.02, X)) * sstep(1.32, 1.36, Z) * (1 - sstep(1.50, 1.54, Z)) * (NY > 0.3)
highlight(stern * 0.7)
# a dark line down the belly
linea = torso_g * (1 - sstep(0.002, 0.008, X)) * sstep(0.95, 1.0, Z) * (1 - sstep(1.30, 1.34, Z)) * (NY > 0.2)
shadow(linea, 0.35)

# ================================================================== 4. hip bones, pelvis, shoulder blades, spine knobs
# iliac crest showing on the torso front-side, with the groin crease under it
d_il, t_il = seg_dist(PA, (0.125, -0.03, 1.05), (0.10, 0.06, 1.02))
highlight(torso_g * body * (1 - sstep(0.004, 0.016, d_il)) * 1.0)
d_gr, _ = seg_dist(PA, (0.10, 0.06, 1.00), (0.03, 0.07, 0.88))
shadow((torso_g | leg_m) * body * (1 - sstep(0.003, 0.014, d_gr)), 0.6)
shadow(torso_g * body * np.exp(-((Z - 1.035) / 0.015) ** 2) * sstep(0.04, 0.09, X) * (NY > -0.4) * (1 - sstep(0.004, 0.02, d_il)), 0.25)
# shoulder blade outlines on the back (the bone itself is its own knob mesh)
for c, r in (((0.075, -0.13, 1.44), 0.06),):
    dsc = np.linalg.norm(PA - np.array(c), axis=1)
    rim = np.exp(-((dsc - r) / 0.010) ** 2) * (Z < c[2] + 0.01) * (NY < 0.1)
    shadow(torso_g * body * rim, 0.55)
    highlight(torso_g * body * np.exp(-((dsc - r * 0.55) / 0.012) ** 2) * (Z > c[2] - 0.02) * (NY < 0), 0.18)
# vertebra knobs between the quills
vk = ((Z - 0.90) / 0.034) % 1.0
spine_line = (torso_g | neck_m | tail_m) * body * (1 - sstep(0.004, 0.016, X)) * (NY < -0.3)
highlight(spine_line * np.exp(-((vk - 0.35) / 0.15) ** 2) * 0.8)
shadow(spine_line * np.exp(-((vk - 0.75) / 0.12) ** 2), 0.45)
# neck: throat tendons and folds
for a, b in (((0.035, 0.03, 1.66), (0.012, 0.06, 1.50)),):
    dn, _ = seg_dist(PA, a, b)
    highlight(neck_m * body * (1 - sstep(0.003, 0.010, dn)) * 0.8)
    shadow(neck_m * body * (1 - sstep(0.004, 0.012, np.abs(dn - 0.014))) * (X > 0.02), 0.3)
fold = neck_m * body * np.exp(-((((Z - 1.47) / 0.05) % 1.0 - 0.5) / 0.08) ** 2) * (NY > -0.2) * (1 - sstep(0.03, 0.05, X))
shadow(fold * 0.6, 0.4)

# ================================================================== 5. limbs: bony joints, tendons
J = {k: np.array(v) for k, v in chupa_rig.JOINTS.items()}  # design space, right side
J["ankle"] = np.array((0.222, 0.004, 0.115))  # the knob low on the foot, under the hock
dsh = np.linalg.norm(PA - J["shoulder"], axis=1)
highlight(arm_m * body * (1 - sstep(0.01, 0.05, dsh)) * sstep(0.2, 0.8, NZ + 0.3 * NX) * 1.0)
del_ = np.linalg.norm(PA - J["elbow"], axis=1)
highlight(arm_m * body * (1 - sstep(0.008, 0.035, del_)) * sstep(-0.2, 0.6, -NY + 0.3 * NX))
shadow(arm_m * body * np.exp(-((del_ - 0.03) / 0.008) ** 2) * (NY > 0.2), 0.45)  # inner elbow crease
# forearm tendons
for off in (0.012, -0.012):
    a = J["elbow"] + np.array([0.004, 0.02 + off * 0.3, -0.04])
    b = J["wrist"] + np.array([0.006, 0.02 + off * 0.6, 0.02])
    dt, _ = seg_dist(PA, a + [off * 0.4, 0, 0], b + [off * 0.4, 0, 0])
    highlight(arm_m * body * (1 - sstep(0.002, 0.007, dt)) * 0.75)
    shadow(arm_m * body * (1 - sstep(0.002, 0.007, np.abs(dt - 0.009))), 0.3)
# upper arm: bone line on the outside
dub, _ = seg_dist(PA, J["shoulder"] + [0.012, 0, -0.05], J["elbow"] + [0.01, 0, 0.04])
highlight(arm_m * body * (1 - sstep(0.002, 0.008, dub)) * sstep(0.2, 0.8, NX) * 0.6)
# knuckles on the hand
hk = hand_m * body * np.exp(-((Z - 0.745) / 0.012) ** 2)
highlight(hk * (0.5 + 0.5 * np.cos((Y + 0.01) * 2 * np.pi / 0.025)) * 0.9)
wristc = arm_m * body * np.exp(-((Z - 0.835) / 0.006) ** 2)
shadow(wristc, 0.4)
# finger joints as dark rings
fj = (hand_m & body & I("finger0", "finger1", "finger2")) * np.exp(-((((Z - 0.55) / 0.06) % 1.0 - 0.5) / 0.09) ** 2)
shadow(fj, 0.45)
# knee cap, shin ridge, ankle knobs, thigh
dkn = np.linalg.norm(PA - (J["knee"] + [0.0, 0.035, 0.01]), axis=1)
highlight(leg_m * body * (1 - sstep(0.012, 0.04, dkn)) * 1.1)
shadow(leg_m * body * np.exp(-((dkn - 0.045) / 0.009) ** 2) * (Z < J["knee"][2] + 0.01), 0.4)
dknb = np.linalg.norm(PA - (J["knee"] + [0.0, -0.04, 0.0]), axis=1)
shadow(leg_m * body * (1 - sstep(0.01, 0.04, dknb)) * (NY < -0.2), 0.5)  # behind the knee
dsn, _ = seg_dist(PA, J["knee"] + [0.0, 0.03, -0.04], J["ankle"] + [0.0, 0.03, 0.08])
highlight(leg_m * body * (1 - sstep(0.003, 0.011, dsn)) * sstep(0.1, 0.7, NY) * 1.0)
shadow(leg_m * body * (1 - sstep(0.003, 0.012, np.abs(dsn - 0.017))) * sstep(-0.2, 0.5, NY) * (NX < 0.3), 0.35)
dank = np.linalg.norm(PA - (J["ankle"] + [0.015, 0.0, 0.0]), axis=1)
highlight(leg_m * body * (1 - sstep(0.005, 0.022, dank)) * 0.9)
dfe, _ = seg_dist(PA, J["hip"] + [0.035, 0.0, -0.05], J["knee"] + [0.02, 0.0, 0.08])
highlight(leg_m * body * (1 - sstep(0.002, 0.009, dfe)) * sstep(0.2, 0.8, NX) * 0.5)
# foot tendons
for k in (-0.015, 0.0, 0.015):
    dft, _ = seg_dist(PA, J["ankle"] + [k, 0.02, -0.02], J["ankle"] + [k * 1.5 + 0.005, 0.11, -0.08])
    highlight(leg_m * body * (1 - sstep(0.001, 0.005, dft)) * (NZ > 0.2) * 0.6)

# ================================================================== 6. head details
hb = headg & body
# brow ridge: light on top, deep shadow under it into the socket
brow = I("brow") & body
highlight(brow * sstep(0.2, 0.8, NZ) * 0.9)
shadow(brow * sstep(0.0, 0.7, -NZ + 0.2 * NY), 0.6)
highlight((I("cheek") & body) * sstep(0.0, 0.7, NZ + 0.3 * NX) * 0.6)
# socket rim shadow on the head around the socket region
sock_pts = PA[R("socket")]
eye_pts = PA[R("eye")]
mouth_pts = PA[R("mouth")]
tree_sock = cKDTree(sock_pts)
tree_eye = cKDTree(eye_pts)
tree_mouth = cKDTree(mouth_pts)
d_sock, _ = tree_sock.query(PA)
d_eye, _ = tree_eye.query(PA)
d_mouth, _ = tree_mouth.query(PA)
shadow(hb * (1 - sstep(0.0, 0.018, d_sock)), 0.55)
# snout wrinkles across the top of the muzzle
wr = hb * (Y > 0.12) * (Y < 0.30) * sstep(0.2, 0.7, NZ)
wv = ((Y - 0.12) / 0.022 + 0.6 * (vnoise(PA * 40, 21) - 0.5)) % 1.0
shadow(wr * np.exp(-((wv - 0.5) / 0.09) ** 2) * (1 - sstep(0.02, 0.035, X)), 0.4)
highlight(wr * np.exp(-((wv - 0.25) / 0.10) ** 2) * (1 - sstep(0.02, 0.035, X)) * 0.4)
# nostrils near the snout tip
for nc in ((0.012, 0.315, 1.655),):
    dno = np.linalg.norm((PA - np.array(nc)) * np.array([1.0, 0.6, 1.4]), axis=1)
    over(hb * (1 - sstep(0.003, 0.007, dno)), np.array([0.07, 0.05, 0.05]))
# lip edge: a dark line where the hide meets the mouth, wet red just inside
lip = (hb | (headg & R("belly"))) * (1 - sstep(0.002, 0.007, d_mouth))
over(lip * 0.8, np.array([0.12, 0.05, 0.05]))
# jaw muscle and the corner of the mouth
djm = np.linalg.norm(PA - np.array([0.045, 0.0, 1.66]), axis=1)
shadow(hb * (1 - sstep(0.01, 0.035, djm)) * (NX > 0.2), 0.35)
# skull plates: faint darker lines on the head top
plates = hb * sstep(0.3, 0.8, NZ) * (np.abs(vnoise(PA * 55, 23) - 0.5) < 0.04)
shadow(plates * 0.8, 0.25)
# ears: dark inner, pale rim
ear = I("ear")
shadow(ear * sstep(0.0, 0.8, -NX), 0.55)
over(ear * sstep(0.2, 0.6, -NX) * 0.35, MOUTH * 0.8)

# ================================================================== 7. scars and old wounds
rng = np.random.default_rng(1966)


def pick_surface(mask, k):
    idx = np.nonzero(mask)[0]
    return idx[rng.choice(len(idx), size=k, replace=False)]


def tangent_dir(nv, ang):
    up = np.array([0, 0, 1.0]) if abs(nv[2]) < 0.9 else np.array([0, 1.0, 0])
    t1 = np.cross(nv, up); t1 /= np.linalg.norm(t1)
    t2 = np.cross(nv, t1)
    return np.cos(ang) * t1 + np.sin(ang) * t2


NA = np.stack([np.abs(N[:, 0]), N[:, 1], N[:, 2]], 1)  # normal in the mirrored half
scars = []  # (a, b, nrm, width)
inside_flat = inside2[cov]
targets = [
    (torso_g & body & inside_flat & (PHI > 0.9) & (PHI < 2.4) & (Z > 1.05) & (Z < 1.45), 3, True),
    (torso_g & body & inside_flat & (PHI > 2.4) & (Z > 1.1) & (Z < 1.45) & (X > 0.03), 2, False),
    (leg_m & body & inside_flat & (Z > 0.62) & (Z < 0.92) & (NX > 0.3), 2, True),
    (arm_m & body & inside_flat & (Z > 1.14) & (Z < 1.38) & (NX > 0.3), 2, False),
    (neck_m & body & inside_flat & (NX > 0.4), 1, False),
    (hb & inside_flat & (Y > 0.10) & (Y < 0.22) & (NX > 0.6) & (Z > 1.66), 1, True),
    (tail_m & inside_flat, 1, False),
]
for mask, k, rake in targets:
    for i in pick_surface(mask, k):
        c, nv = PA[i], NA[i]
        ang = rng.uniform(-0.9, 0.9) + (np.pi / 2 if rng.random() < 0.3 else 0)
        dvec = tangent_dir(nv, ang)
        L = rng.uniform(0.07, 0.14)
        w = rng.uniform(0.0030, 0.0045)
        if rake:  # three parallel claw rakes
            side = np.cross(nv, dvec)
            for j in (-1, 0, 1):
                o = side * rng.uniform(0.012, 0.019) * j + dvec * rng.uniform(-0.015, 0.015)
                Lj = L * rng.uniform(0.75, 1.0)
                scars.append((c + o - dvec * Lj / 2, c + o + dvec * Lj / 2, nv, w))
        else:
            scars.append((c - dvec * L / 2, c + dvec * L / 2, nv, w))

scar_core = np.zeros(n)
scar_rim = np.zeros(n)
for a, b, nv, w in scars:
    # distance measured in the scar's tangent plane, so a straight stroke
    # follows the curved surface instead of touching it at one point
    ab = b - a
    tt = np.clip(((PA - a) @ ab) / (ab @ ab), 0, 1)
    rel = PA - (a + tt[:, None] * ab)
    hgt = rel @ nv
    dd = np.linalg.norm(rel - hgt[:, None] * nv[None, :], axis=1) + 2.0 * np.maximum(np.abs(hgt) - 0.03, 0)
    facing = sstep(0.2, 0.6, NA @ nv)
    taper = np.sin(np.clip(tt, 0, 1) * np.pi) ** 0.5  # thin at both ends
    ww = w * (0.25 + 0.75 * taper)
    scar_core = np.maximum(scar_core, facing * (1 - sstep(ww * 0.45, ww, dd)) * body)
    scar_rim = np.maximum(scar_rim, facing * np.exp(-((dd - ww * 1.3) / (ww * 0.6)) ** 2) * body)
shadow(scar_rim, 0.38)
scar_tint = np.array([0.56, 0.47, 0.43])
over(scar_core * 0.7 * sstep(0.25, 0.55, vnoise(PA * 120, 33)), col * 0.5 + scar_tint * 0.5)

# puckered old bullet wounds (it has been shot at before)
for c in ((0.115, 0.06, 1.26), (0.17, 0.05, 0.84), (0.155, -0.05, 1.30)):
    c = np.array(c)
    dw = np.linalg.norm(PA - c, axis=1)
    ang = np.arctan2(PA[:, 2] - c[2], PA[:, 1] - c[1])
    ray = 0.5 + 0.5 * np.cos(ang * 7 + 3 * vnoise(PA * 80, 41))
    m = body & (dw < 0.03)
    over(m * (1 - sstep(0.004, 0.011 + 0.003 * ray, dw)) * 0.5, col * 0.5 + np.array([0.56, 0.47, 0.43]) * 0.5)
    over(m * (1 - sstep(0.0015, 0.0045, dw)), np.array([0.10, 0.04, 0.03]))

# one half-healed gash on the left-and-right flank (mirrored): scab in a raw edge
dg, tg = seg_dist(PA, (0.12, -0.04, 1.18), (0.10, 0.07, 1.09))
gm = torso_g & body
gw = 0.006 * np.sin(np.clip(tg, 0, 1) * np.pi) ** 0.6 + 0.001
over(gm * np.exp(-((dg - gw * 1.4) / 0.004) ** 2) * 0.7, np.array([0.55, 0.22, 0.20]))
over(gm * (1 - sstep(gw * 0.7, gw * 1.2, dg)), BLOOD_OLD * (0.9 + 0.4 * grain[:, None]))

# ================================================================== 8. sick veins
vein_n = vnoise(PA * np.array([45, 45, 18.0]), 51)
vein = np.exp(-((vein_n - 0.5) / 0.018) ** 2)
vein_m = body * (ven * 0.8 + 0.25) * (torso_g | arm_m | neck_m | leg_m) * sstep(0.45, 0.65, fbm(PA * 9, 2, 52))
over(vein * vein_m * 0.35, np.array([0.30, 0.33, 0.36]))

# mange: a few dark sick patches with a raw, reddish edge
les_n = fbm(PA * 11.0, 3, 57)
les = body * (torso_g | leg_m | arm_m | neck_m | tail_m) * ~headg
les_a = les * sstep(0.64, 0.74, les_n)
over(les_a * 0.45, col * 0.55 + np.array([0.02, 0.02, 0.015]))

# ================================================================== 9. mud on the feet and shins
mud = (leg_m | tail_m) * (1 - sstep(0.06, 0.42, Z + 0.15 * (fbm(PA * 18, 3, 61) - 0.5)))
mud_a = np.clip(mud * (0.55 + 0.6 * (fbm(PA * 35, 2, 62) - 0.3)), 0, 0.85)
over(mud_a, MUD * (0.85 + 0.3 * grain[:, None]))

# ================================================================== 10. quills, claws, spurs, bone knobs
spine_r = R("spine")
claw_r = R("claw")
bone_r = R("bone")
streak = vnoise(PA * np.array([400.0, 400.0, 400.0]), 71)
# quills: near black, fading to old bone at the tips, with growth bands and streaks
qt = sstep(0.30, 0.95, tip)
qcol = QUILL[None, :] * (1 - qt[:, None]) + BONE[None, :] * qt[:, None]
band = 1 - 0.18 * np.exp(-((((tip * 5.0) % 1.0) - 0.5) / 0.12) ** 2) * (tip < 0.7)
qcol = qcol * (band * (0.88 + 0.22 * streak))[:, None]
# painted light: lit edge of the quill
qcol = qcol * (0.85 + 0.25 * np.clip(NZ * 0.5 + NX * 0.5 + 0.5, 0, 1))[:, None]
over(spine_r * 1.0, qcol)
# claws: same but blood dried along the cutting half
ct = sstep(0.35, 0.97, tip)
ccol = QUILL[None, :] * (1 - ct[:, None]) + BONE[None, :] * ct[:, None]
ccol = ccol * (0.85 + 0.25 * streak)[:, None]
ccol = ccol * (0.85 + 0.25 * np.clip(NX * 0.5 + 0.5, 0, 1))[:, None]
over(claw_r * 1.0, ccol)
claw_blood = claw_r * G("pruka") * sstep(0.15, 0.45, tip) * (1 - sstep(0.70, 0.9, tip)) * sstep(0.52, 0.62, fbm(PA * 60, 2, 73))
over(claw_blood * 0.7, BLOOD * (0.8 + 0.4 * grain[:, None]))
over(claw_r * G("pprsty") * (1 - sstep(0.3, 0.8, tip)) * 0.5, MUD)
# hand claws: blood soaks the base where they leave the fingers
over(claw_r * G("pruka") * (1 - sstep(0.02, 0.18, tip)) * 0.6, BLOOD_OLD)
# spurs (elbow, heel): horn coloured, dark base, bone tip
spur = bone_r & I("elbow_spur", "heel_spur")
st = sstep(0.2, 0.95, tip)
scol = (QUILL * 1.3)[None, :] * (1 - st[:, None]) + (BONE * 1.05)[None, :] * st[:, None]
over(spur * 1.0, scol * (0.85 + 0.25 * streak)[:, None])
# hip bones and shoulder blades: hide stretched over bone, worn pale on top
knob = bone_r & I("hip_bone", "scapula")
kt = sstep(0.2, 1.0, tip)
kcol = HIDE[None, :] * (1 - kt[:, None] * 0.75) + BONE[None, :] * (kt[:, None] * 0.75)
kcol = kcol * (0.80 + 0.30 * np.clip(NZ * 0.6 + 0.5, 0, 1))[:, None] * (0.92 + 0.15 * stroke)[:, None]
over(knob * 1.0, kcol)
shadow(knob * (1 - sstep(0.0, 0.25, tip)), 0.5)

# ================================================================== 11. teeth
tooth_r = R("tooth")
tt_ = sstep(0.0, 1.0, tip)
tcol = (TOOTH * np.array([0.80, 0.74, 0.55]))[None, :] * (1 - tt_[:, None]) + (TOOTH * np.array([1.0, 0.98, 0.92]))[None, :] * tt_[:, None]
tcol = tcol * (0.88 + 0.18 * streak)[:, None]
# darker edges read as gaps between the teeth
tooth_mask2 = np.zeros((S, S), bool)
tooth_mask2[cov] = tooth_r & inside_flat
edge_d = ndimage.distance_transform_edt(tooth_mask2)[cov]
tcol = tcol * (0.55 + 0.45 * sstep(0.5, 3.0, edge_d))[:, None]
over(tooth_r * 1.0, tcol)
# gum line and old blood at the root
over(tooth_r * (1 - sstep(0.0, 0.22, tip)) * 0.9, MOUTH * 0.7)
over(tooth_r * sstep(0.12, 0.6, 1 - tip) * sstep(0.45, 0.6, fbm(PA * 90, 2, 81)) * 0.75, BLOOD)
# a crack line on some teeth
crack = tooth_r * (np.abs(vnoise(PA * np.array([300, 60, 60.0]), 83) - 0.5) < 0.03) * (tip > 0.3)
shadow(crack * 1.0, 0.5)

# ================================================================== 12. mouth: raw red, wet, dark throat
mouth_r = R("mouth")
throat = sstep(0.06, 0.16, Y)  # deep at the back of the mouth, brighter toward the front
mcol = (MOUTH * 0.28)[None, :] * (1 - throat[:, None]) + (MOUTH * 0.68)[None, :] * throat[:, None]
mcol = mcol * (0.85 + 0.3 * fbm(PA * 70, 2, 91))[:, None]
# gum ridge along the teeth
tree_tooth = cKDTree(PA[tooth_r])
d_tooth, _ = tree_tooth.query(PA)
mcol = mcol * (1 - 0.0)  # keep palette
gum = (1 - sstep(0.004, 0.012, d_tooth)) * throat
mcol = mcol * (1 - gum[:, None] * 0.6) + (MOUTH * np.array([1.35, 1.15, 1.1]))[None, :] * gum[:, None] * 0.6
# ridged palate
pal = 0.5 + 0.5 * np.cos(Y * 2 * np.pi / 0.02)
mcol = mcol * (0.85 + 0.2 * pal)[:, None]
mcol = mcol * np.where(I("jaw"), 0.8, 1.0)[:, None]  # the floor faces the sky; keep it from going neon
over(mouth_r * 1.0, mcol)
# wet glints (painted)
glint = mouth_r * sstep(0.86, 0.90, vnoise(PA * 160, 95)) * throat
over(glint * 0.45, np.array([0.80, 0.45, 0.42]))

# ================================================================== 13. dried blood: muzzle, chin, throat, chest, forearms, hands
bn = fbm(PA * 45, 3, 101)
# muzzle and lips
jawv = sstep(1.64, 1.60, Z)  # lower jaw (below the mouth line) takes more
reach = 0.008 + 0.006 * jawv + 0.008 * (bn - 0.5)
mb = (hb | (headg & R("belly"))) * (1 - sstep(reach * 0.5, reach, d_mouth))
mb = mb * sstep(0.42, 0.55, bn + 0.2 * (1 - sstep(0.0, 0.008, d_mouth)))
over(mb * 0.85, BLOOD * (0.75 + 0.5 * grain[:, None]))
# chin and underjaw soaked, running back toward the throat
jaw_runs = vnoise(PA * np.array([60.0, 160.0, 12.0]), 121)
jr = (hb | (headg & R("belly"))) * jawv * sstep(0.62, 0.70, jaw_runs) * (1 - sstep(0.012, 0.045, d_mouth))
over(jr * 0.8, BLOOD * (0.8 + 0.3 * grain[:, None]))
over(R("mouth") * sstep(0.55, 0.65, fbm(PA * 70, 2, 123)) * 0.6, BLOOD_OLD)
chin = headg * R("belly") * sstep(0.10, 0.22, Y) * sstep(0.45, 0.58, bn)
over(chin * 0.75, BLOOD_OLD * (0.9 + 0.3 * grain[:, None]))
# drips down the throat and chest (thin streaks, fading downward)
drip_n = vnoise(PA * np.array([140.0, 30.0, 4.0]), 111)
drip = sstep(0.68, 0.74, drip_n) * (1 - sstep(0.0, 0.045, X))
drip_z = sstep(1.12 + 0.18 * vnoise(PA * np.array([90.0, 30.0, 3.0]), 113), 1.45, Z)
front = sstep(0.1, 0.5, NY)
over((neck_m | torso_g) * body * drip * drip_z * front * 0.85, BLOOD * (0.8 + 0.4 * grain[:, None]))
over(neck_m * body * front * (1 - sstep(0.02, 0.05, X)) * sstep(1.56, 1.66, Z) * sstep(0.38, 0.5, bn) * 0.8, BLOOD_OLD)
# forearms and hands: soaked to the wrist, splashed up to the elbow
fa = (arm_m | hand_m) * body
soak = sstep(1.03, 0.75, Z)
runs = vnoise(PA * np.array([110.0, 110.0, 9.0]), 115)
m = soak + 0.45 * (bn - 0.5) + 0.55 * (runs - 0.5) + 0.12 * sstep(0.0, 0.8, NY)
over(fa * sstep(0.45, 0.58, m) * 0.85, BLOOD * (0.7 + 0.5 * grain[:, None]))
over(fa * sstep(0.70, 0.95, m) * 0.85, BLOOD_OLD)
spl = fa * sstep(1.27, 0.95, Z) * sstep(0.85, 0.88, vnoise(PA * 120, 117))
over(spl * 0.9, BLOOD)
# a few spatters on the chest and thighs
spc = (torso_g | leg_m) * body * sstep(0.88, 0.91, vnoise(PA * 110, 119)) * sstep(0.2, 0.6, NY) * sstep(0.7, 1.0, Z)
over(spc * 0.85, BLOOD)
# wet edge highlight on the blood (dried blood is dark in the middle, redder rim)
# (kept subtle; nothing glossy)

# ================================================================== 14. socket and ember eye
sock_r = R("socket")
sc = SOCKET * (0.65 + 0.35 * sstep(0.0, 0.03, d_eye))[:, None]
# warm bounce from the eye on the socket walls
warm = (1 - sstep(0.0, 0.022, d_eye)) * 0.5
sc = sc * (1 - warm[:, None] * 0.6) + (EYE * 0.55)[None, :] * warm[:, None] * 0.6
over(sock_r * 1.0, sc * (0.9 + 0.2 * grain[:, None]))
# eye: radial from the centre of its UV island
eye_r = R("eye")
yy, xx = np.nonzero(cov)
ein = eye_r & inside_flat
ecx, ecy = xx[ein].mean(), yy[ein].mean()
ehw = (xx[ein].max() - xx[ein].min()) / 2
ehh = (yy[ein].max() - yy[ein].min()) / 2
er = np.sqrt(((xx - ecx) / ehw) ** 2 + ((yy - ecy) / ehh) ** 2)
core = hexc("#fff4c0")
hot = hexc("#ffc04a")
rim = hexc("#c2380c")
ecol = core[None, :] * (1 - sstep(0.0, 0.35, er))[:, None] + hot[None, :] * (sstep(0.0, 0.35, er) * (1 - sstep(0.35, 0.65, er)))[:, None] \
    + EYE[None, :] * (sstep(0.35, 0.65, er) * (1 - sstep(0.65, 0.92, er)))[:, None] + rim[None, :] * sstep(0.65, 0.92, er)[:, None]
# narrow slit pupil, dark ember red so the eye still reads as a light
sw = 0.11 * np.sqrt(np.clip(1 - ((yy - ecy) / (ehh * 0.8)) ** 2, 0, 1))  # lens-shaped slit
slit = (1 - sstep(sw * 0.5, sw + 0.02, np.abs(xx - ecx) / ehw)) * (sw > 0.01)
ecol = ecol * (1 - slit[:, None] * 0.75) + hexc("#7a1a04")[None, :] * slit[:, None] * 0.75
over(eye_r * 1.0, ecol)

# ================================================================== write atlas with padding
img = np.zeros((S, S, 3))
img[cov] = np.clip(col, 0, 1)
dist, (iy, ix) = ndimage.distance_transform_edt(~cov, return_indices=True)
img = img[iy, ix]
# soften only the far background a little so mip levels average toward island colours
blur = np.stack([ndimage.gaussian_filter(img[..., c], 2.0) for c in range(3)], -1)
far = sstep(6, 12, dist)[..., None]
img = img * (1 - far) + blur * far
out8 = (np.clip(img, 0, 1) * 255 + 0.5).astype(np.uint8)
os.makedirs(OUT, exist_ok=True)
Image.fromarray(out8, "RGB").save(os.path.join(OUT, "chupa_co.png"))
small = Image.fromarray(out8, "RGB").resize((256, 256), Image.LANCZOS)
small.save(os.path.join(OUT, "chupa_co_256.png"))
print("wrote", os.path.join(OUT, "chupa_co.png"), "and chupa_co_256.png;", len(scars), "scar strokes")
