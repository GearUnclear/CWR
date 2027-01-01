"""Stick-figure contact sheets of the gesture clips (matplotlib), for quick offline looks.

    python preview_sticks.py [--n 8] [--only name ...]

Rows: front (camera in front of him), side (from his left), three-quarter. Writes
kaiju-notes\\soldier-gestures\\anim\\previews\\<clip>.png and prints per-clip checks (feet drift, loop closure).
"""
import argparse
import os
import sys

import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_gest_anim as GA  # noqa: E402

OUT = r"D:\Arma_CWA_worktrees\kaiju-notes\soldier-gestures\anim\previews"
LINKS = [("bricho", "zebra"), ("zebra", "hrudnik"), ("hrudnik", "krk"), ("krk", "hlava"), ("hlava", "head_top"),
         ("hlava", "nose"),
         ("krk", "lbiceps"), ("lbiceps", "lloket"), ("lloket", "lruka"), ("lruka", "lhand_tip"),
         ("krk", "pbiceps"), ("pbiceps", "ploket"), ("ploket", "pruka"), ("pruka", "phand_tip"),
         ("bricho", "lstehno"), ("lstehno", "lholen"), ("lholen", "lchodidlo"), ("lchodidlo", "lprsty"),
         ("lprsty", "ltoe_tip"), ("lchodidlo", "lheel"),
         ("bricho", "pstehno"), ("pstehno", "pholen"), ("pholen", "pchodidlo"), ("pchodidlo", "pprsty"),
         ("pprsty", "ptoe_tip"), ("pchodidlo", "pheel")]


def views(p):
    # front: x' = -x (his left on screen right), y; side (from his left): x' = -z (forward to the left)... use z
    yield "front", np.array([-p[0], p[1]])
    yield "side", np.array([p[2], p[1]])
    c, s = np.cos(np.radians(40)), np.sin(np.radians(40))
    yield "3q", np.array([-(p[0] * c + p[2] * s), p[1]])


def color(a, b):
    if a.startswith("p") or b.startswith("p"):
        return "tab:red"
    if a.startswith("l") or b.startswith("l"):
        return "tab:blue"
    return "k"


def sheet(name, sk, seq, n, path):
    idx = np.linspace(0, len(seq) - 1, n).round().astype(int)
    fig, axs = plt.subplots(3, n, figsize=(2.0 * n, 7.2))
    for j, i in enumerate(idx):
        pts = sk.points(seq[i])
        for r, vname in enumerate(("front", "side", "3q")):
            ax = axs[r, j]
            for a, b in LINKS:
                pa = dict(views(pts[a]))[vname]
                pb = dict(views(pts[b]))[vname]
                ax.plot([pa[0], pb[0]], [pa[1], pb[1]], color=color(a, b), lw=1.6)
            hp = dict(views(pts["hlava"]))[vname]
            ax.add_patch(plt.Circle((hp[0], hp[1] + 0.1), 0.11, fill=False, color="k"))
            ax.axhline(0, color="0.6", lw=0.5)
            ax.set_xlim(-0.8, 0.8)
            ax.set_ylim(-0.05, 2.0)
            ax.set_aspect("equal")
            ax.set_xticks([])
            ax.set_yticks([])
            if r == 0:
                ax.set_title(f"{i / 30:.2f}s", fontsize=8)
        axs[0, 0].set_ylabel("front")
        axs[1, 0].set_ylabel("side (fwd left)")
        axs[2, 0].set_ylabel("3/4")
    fig.suptitle(name)
    fig.tight_layout()
    fig.savefig(path, dpi=70)
    plt.close(fig)


def checks(name, sk, seq, looped):
    p0 = sk.points(seq[0])
    worst = {}
    for s in ("l", "p"):
        for k in ("chodidlo", "toe_tip", "heel"):
            key = s + k
            d = max(float(np.linalg.norm(sk.points(q)[key] - p0[key])) for q in seq[:: max(1, len(seq) // 40)])
            worst[key] = round(d * 100, 2)
    m0, _ = sk.matrices(seq[0])
    m1, _ = sk.matrices(seq[-1])
    end = max(float(np.abs(m0[b] - m1[b]).max()) for b in m0)
    base = max(float(np.abs(m0[b] - sk.S[b]).max()) for b in m0)
    # biggest per-frame hand / head step (pop scan), m
    step = 0.0
    prev = None
    for q in seq:
        pt = sk.points(q)
        v = np.concatenate([pt["phand_tip"], pt["lhand_tip"], pt["head_top"]])
        if prev is not None:
            step = max(step, float(np.abs(v - prev).max()))
        prev = v
    print(f"{name}: feet cm {worst} | start-vs-base {base:.4f} end-vs-start {end:.4f} looped={looped} | max step/frame {step * 100:.1f} cm")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--n", type=int, default=8)
    ap.add_argument("--only", nargs="*")
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    ska, skb = GA.stand_skeleton(), GA.sit_skeleton()
    for sk, clips in ((ska, GA.a_clips(ska)), (skb, GA.b_clips(skb))):
        for name, (seq, looped, dur) in clips.items():
            if a.only and name not in a.only:
                continue
            checks(name, sk, seq, looped)
            sheet(name, sk, seq, a.n, os.path.join(OUT, name + ".png"))


if __name__ == "__main__":
    main()
