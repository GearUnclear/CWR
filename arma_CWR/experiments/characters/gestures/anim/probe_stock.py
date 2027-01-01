"""Probe stock RTMs: posed joint positions and what the weapon bone (zbran) rides on."""
import os, sys, numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "..", "..", "apps", "tools", "BlenderAddon", "io_import_p3d")))
import rtm_io, rtm_rig
A = r"D:\Arma_CWA_worktrees\kaiju-notes\priest\ref\Anim"
REST = r"D:\Arma_CWA_worktrees\kaiju-notes\priest\anim\stock_rest.json"
rest = rtm_rig.load_rest_json(REST)
pv = {k: np.array(v + [1.0]) for k, v in rest["pivots"].items()}
def to4(m):
    a = np.eye(4); a[:3,0],a[:3,1],a[:3,2],a[:3,3] = m[0:3],m[3:6],m[6:9],m[9:12]; return a
for f in sys.argv[1:]:
    an = rtm_io.read_rtm(os.path.join(A, f))
    names = [n.lower() for n in an.bone_names]
    print("==", f, "phases", len(an.frames), "step", getattr(an, "step", None))
    for fi in [0, len(an.frames)//2]:
        M = {n: to4(m) for n, m in zip(names, an.frames[fi].matrices)}
        def J(b, par):
            return (M[par] @ pv[b])[:3]
        out = {}
        for b in ["bricho","zebra","hrudnik","krk","hlava","lbiceps","lloket","lruka","pbiceps","ploket","pruka","lstehno","lholen","lchodidlo","lprsty","pstehno","pholen","pchodidlo","pprsty"]:
            par = rest["parents"][b] or b
            if b in pv: out[b] = J(b, par)
        print(" frame", fi, " ".join(f"{b}=({v[0]:.2f},{v[1]:.2f},{v[2]:.2f})" for b, v in out.items()))
        # weapon bone vs candidates: zbran matrix relative to each bone (rigid if constant over frames)
    rel = {}
    for b in ["pruka","lruka","hrudnik","zebra","bricho"]:
        vals = []
        for fr in an.frames:
            M = {n: to4(m) for n, m in zip(names, fr.matrices)}
            vals.append(np.linalg.inv(M[b]) @ M["zbran"])
        vals = np.array(vals); rel[b] = float(np.abs(vals - vals[0]).max())
    M0 = {n: to4(m) for n, m in zip(names, an.frames[0].matrices)}
    print(" zbran rel-var:", {k: round(v,4) for k,v in rel.items()}, " zbran origin", np.round(M0["zbran"][:3,3],3), "pruka origin", np.round(M0["pruka"][:3,3],3), "hrudnik", np.round(M0["hrudnik"][:3,3],3))
