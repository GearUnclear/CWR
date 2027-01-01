r"""Turns udhen\hen.sqf into udhen\init.sqs (one statement per line) for the pbo.

    python make_init_sqs.py <hen.sqf> <init.sqs>

Why: preprocessFile only looks in the mission and in scripts\ (FindScript, OptionsUI.cpp), so it cannot load
"\udhen\hen.sqf" out of an addon, while exec takes an absolute "\addon\file.sqs" path (OpenScript, Scripts.cpp).
So missions run [] exec "\udhen\init.sqs" and wait for UDH_READY; a mission may also copy hen.sqf beside it and
call compile preprocessFile "hen.sqf" instead.
"""
import re
import sys

HEAD = (
    '; init.sqs: the hen API (made from hen.sqf by make_init_sqs.py). Run: [] exec "\\udhen\\init.sqs",\n'
    '; then wait for UDH_READY (the definitions run on the next script step).\n'
)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    lines = []
    for raw in open(src, encoding="utf-8").read().splitlines():
        s = re.sub(r"\s*//.*$", "", raw).rstrip()
        if s.strip():
            lines.append(s.strip())
    out = []
    cur = ""
    depth = 0
    for s in lines:
        cur = (cur + " " + s).strip() if cur else s
        depth += s.count("{") - s.count("}")
        if depth == 0 and cur.endswith(";"):
            out.append(cur[:-1])
            cur = ""
    if cur:
        out.append(cur.rstrip(";"))
    with open(dst, "w", newline="\n") as f:
        f.write(HEAD)
        f.write("UDH_READY = false\n")
        for s in out:
            f.write(s + "\n")
        f.write("UDH_READY = true\nexit\n")
    print("wrote", dst, len(out), "statements")


if __name__ == "__main__":
    main()
