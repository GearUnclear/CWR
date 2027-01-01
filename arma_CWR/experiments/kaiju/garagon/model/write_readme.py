r"""Writes README.md in a finished Garagon build folder from what the steps left there.

  python write_readme.py <build dir>

Reads dedushka_export.json (finish_garagon.py), verify.json (verify_garagon.py), winding.txt
(features\finals\check_winding.py) and budget_lod<k>.txt (features\texres\check_texture_budget.py).
"""
import datetime
import json
import os
import sys


def load(path):
    try:
        with open(path, encoding="utf-8") as fh:
            return json.load(fh)
    except (OSError, ValueError):
        return None


def text(path):
    try:
        with open(path, encoding="utf-8") as fh:
            return fh.read().strip()
    except OSError:
        return ""


def main():
    d = os.path.abspath(sys.argv[1])
    s = load(os.path.join(d, "dedushka_export.json"))
    v = load(os.path.join(d, "verify.json")) or {}
    if s is None:
        raise SystemExit("no dedushka_export.json in %s" % d)
    L = []
    w = L.append
    w("# Garagon model build (`g`)")
    w("")
    w("Made %s by `garagon\\model\\finish-garagon.ps1` (kaiju worktree) from `%s`." % (
        datetime.datetime.now().strftime("%Y-%m-%d %H:%M"), s.get("blend")))
    w("Joint file in: `%s`." % s.get("rest_from"))
    if s.get("test_input"):
        w("")
        w("**TEST INPUT, NOT ART.** The .blend is %s. The geometry, weights, fins, LODs, hit shapes and points are" % s["test_input"])
        w("the art build's; the textures are flat colours that only tell the sheets apart. Rebuild on the painted .blend.")
    w("")
    w("## What is here")
    w("")
    w("| File | What |")
    w("|---|---|")
    w("| `garagon.p3d` | the model (MLOD). build-kj-dedushka.ps1 takes `<model>.p3d` when there is no `dedushka.p3d`, so no copy under the old name is written |")
    w("| `dedushka_rest.json` | the joint file (ud-rtm-rest/1) with the `anim` block (fall settings only) and the extra points `breath`, `tail_tip`, claws when low |")
    w("| `dedushka_export.json` | the exporter's summary (bounds, LODs, hulls, memory points with their distance to the surface, combat regions, warnings); the build script reads it under this name |")
    w("| `stage\\udgaragon\\*.paa` | every texture the p3d names, DXT1 |")
    w("| `gar_f<n>h.png` | the far LODs' baked hide sheets (PNG sources of their PAAs) |")
    w("| `verify.json`, `verify.log` | the read-back checks (the add-on's importer and the MLOD reader) |")
    w("| `winding.txt`, `budget_lod<k>.txt` | features\\finals\\check_winding.py and features\\texres\\check_texture_budget.py |")
    w("| `finish.log`, `blender.log` | the exporter's log |")
    w("")
    w("## Numbers")
    w("")
    w("- Height %.2f m to the crown, %.2f m with the fins; plan reach %.1f m." % (s["height_m"], s.get("height_with_fins_m", 0), s.get("plan_reach_m", 0)))
    w("- Sheets: body %s; fins %s." % (", ".join(s["sheets"]["body"]), ", ".join(s["sheets"]["fins"])))
    w("")
    w("| LOD | Resolution | Triangles | Points | Points after splits (estimate) | Fin faces per band 1..7 | Runs of faces |")
    w("|---|---|---|---|---|---|---|")
    res = [l["resolution"] for l in s["lods"] if float(l["resolution"]) < 1000]
    for k, row in enumerate(s["lod_detail"]):
        w("| %d | %s | %d | %d | %d | %s | %d |" % (k, res[k] if k < len(res) else "?", row["triangles"], row["vertices"],
                                                  row["split_vertices_estimate"],
                                                  " ".join(str(row["fin_faces_per_band"][str(b)]) for b in range(1, 8)), row["material_runs"]))
    w("")
    wg = s.get("weights_as_given", {})
    w("- Weights as the art build gave them: %d vertices, %d without a bone, %d over 4 bones, bones per vertex %s, sums %.4f to %.4f, %d off the 1/128 step. Kept as given (`--weightfix 0`)." % (
        wg.get("vertices", 0), wg.get("no_bone", 0), wg.get("over_4_bones", 0), wg.get("bones_per_vertex"), wg.get("sum_min", 0),
        wg.get("sum_max", 0), wg.get("weights_off_the_1_128_step", 0)))
    w("- Collision shape (Geometry): radius as fitted %.2f m, drawn in by %s to %.2f m (the shared combat tuning's 21.32); lowest point %.2f m (floor %.2f m). Hit shape (FireGeometry): %d boxes, the throat its own piece `gar_hit_throat`." % (
        s["geometry_radius_as_fitted_m"], s.get("geometry_drawn_in_by", "1.0"), s["geometry_radius_m"], s["geometry_lowest_m"],
        s["geometry_floor_m"], len(s["hulls"])))
    w("- Combat regions for gen_config.py: %s." % json.dumps(s.get("combat")))
    w("- Memory points: %d (`memory` in the summary lists each with its bone and its distance to the surface)." % len(s.get("memory", [])))
    w("")
    w("## Checks")
    w("")
    w("- Read-back (`verify.json`): %d checks, %d failed." % (len(v.get("checks", [])), v.get("failed", -1)))
    for r in v.get("checks", []):
        if not r["ok"]:
            w("  - FAILED: %s" % r["check"])
    wt = text(os.path.join(d, "winding.txt"))
    if wt:
        w("- Winding (whole LOD0, file order; negative is right way out, as Dedushka's -3735 m3): `%s`" % " ".join(wt.split()[-6:]))
    for k in range(0, 4):
        bt = text(os.path.join(d, "budget_lod%d.txt" % k))
        if bt:
            flags = [ln.strip() for ln in bt.splitlines() if ln.strip().startswith("FLAG")]
            w("- Texture budget LOD %d: %s" % (k, "nothing flagged" if not flags else "; ".join(flags)))
    w("")
    w("## Warnings of the exporter")
    w("")
    for x in s.get("warnings", []):
        w("- %s" % x)
    if not s.get("warnings"):
        w("- none")
    w("")
    with open(os.path.join(d, "README.md"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(L) + "\n")
    print("wrote %s" % os.path.join(d, "README.md"))


if __name__ == "__main__":
    main()
