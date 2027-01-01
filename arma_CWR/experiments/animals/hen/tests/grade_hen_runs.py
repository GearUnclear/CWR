"""Grades hen test runs offline against CONTRACT.md "Targets" (kaiju-notes\\hen\\CONTRACT.md).

    python grade_hen_runs.py <run folder> [<run folder> ...] [--ground g|r] [--md out.md]
    python grade_hen_runs.py --feet <run folder> --tag c1walk --points stopaL,stopaP    (feet analysis on any HF tag)

A run folder is what tools\\run-hen.ps1 writes (run.json, tri.log, <test>\\game_stdout.log). The test is taken from
run.json (else from the log). Reads the HEN / HF / HA / HO / HH lines (formats in henlib.py). Writes grade.json and
grade.md into each run folder and prints the markdown.

Targets:
  spawn   UDHen and UDCanteenCup created, UDHen alive, getMove HenIdle after settling
  clips   each state reached (getMove and an AnimChanged line); loop wraps without a pop (largest frame-to-frame jump
          of a point in the hen's own frame against the clip's typical motion)
  feet    while planted (>= 2 frames moving at under 30 % of the body's speed, within 5 cm of the ground) each point moves at
          most 1.5 cm in the world over its stance and stays within 1.5 cm (flat) / 2.5 cm (slope) of kjGround
  bolt    ground speed 3.5 to 5 m/s within 0.5 s of the bolt order
  float   body centre height over ground inside BODY_BAND in idle, walk and run
  cup     every hop is 1.5 cm for exactly 2 frames and the cup returns exactly; it does not fall from 1.1 m
"""
import argparse
import glob
import json
import math
import os
import re
import statistics as st

SLIDE_TOL = 0.015
H_TOL = {'flat': 0.015, 'slope': 0.025}
LIFT = 0.05             # a planted point is within 5 cm of the ground (the measured error is reported, not assumed)
PLANT_FRAC = 0.3        # planted: the point moves at under 30 percent of the body's ground speed
MIN_STANCE = 2          # frames (a 3.8 m/s run cycle is 5.3 frames)
END_H = 0.003           # lift-off / touchdown frames over 3 mm are trimmed from the ends of a planted run
BODY_BAND = (0.15, 0.30)  # hen_body over ground (lead, 2026-11-30: rest 0.232, walk 0.226, run 0.19-0.21, peck 0.17)
BOLT_MIN, BOLT_MAX, BOLT_WITHIN = 3.5, 5.0, 0.5
FOOT_PTS = ['hen_foot_l', 'hen_foot_r', 'hen_toe_l', 'hen_toe_r', 'hen_heel_l', 'hen_heel_r']
ANSI = re.compile(r'\x1b\[[0-9;]*m')


# ---------------------------------------------------------------------------------------------------------------- parse
def script_lines(path):
    out = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for ln in f:
            ln = ANSI.sub('', ln)
            i = ln.find('[SCRIPT]')
            if i < 0:
                continue
            s = ln[i + 8:].strip()
            if s.startswith('"') and s.endswith('"'):
                s = s[1:-1]
            out.append(s)
    return out


def num(s):
    try:
        return float(s)
    except ValueError:
        return float('nan')


def parse(lines):
    hf, ha, ho, hh, hen = [], [], [], [], []
    for s in lines:
        if s.startswith('HF|'):
            p = s.split('|')
            if len(p) < 8:
                continue
            pts = {}
            for item in p[7].split(';'):
                if '=' not in item:
                    continue
                k, v = item.split('=', 1)
                if v == 'none':
                    pts[k] = None
                else:
                    vals = [num(x) for x in v.split(',')]
                    pts[k] = vals if len(vals) == 5 else None
            pos = [num(x) for x in p[5].split(',')]
            hf.append(dict(tag=p[1], frame=int(num(p[2])), t=num(p[3]), move=p[4], pos=pos, dir=num(p[6]), pts=pts))
        elif s.startswith('HA|'):
            p = s.split('|')
            ha.append(dict(t=num(p[1]), frame=int(num(p[2])), unit=p[3], move=p[4] if len(p) > 4 else ''))
        elif s.startswith('HO|'):
            p = s.split('|')
            ho.append(dict(tag=p[1], frame=int(num(p[2])), t=num(p[3]), pos=[num(x) for x in p[4].split(',')], z=num(p[5])))
        elif s.startswith('HH|'):
            p = s.split('|')
            if p[1] in ('up', 'down'):
                xyz = [num(x) for x in p[5].strip('[]').split(',')]
                hh.append(dict(kind=p[1], i=int(num(p[2])), frame=int(num(p[3])), t=num(p[4]), pos=xyz))
            else:
                hh.append(dict(kind=p[1], frame=int(num(p[2])) if len(p) > 2 else 0))
        elif s.startswith('HEN ') or s.startswith('HP '):
            hen.append(s)
    return dict(hf=hf, ha=ha, ho=ho, hh=hh, hen=hen)


def by_tag(hf, tag):
    return [r for r in hf if r['tag'] == tag]


def tags(hf):
    seen = []
    for r in hf:
        if r['tag'] not in seen:
            seen.append(r['tag'])
    return seen


def same_move(a, b):
    return a.lower() == b.lower()


# ---------------------------------------------------------------------------------------------------------------- feet
def stances(rows, pt, ground='g'):
    """planted runs of a foot point: consecutive frames where the point's horizontal motion into AND out of the
    frame is under PLANT_FRAC of the body's ground speed (or under 2 cm/s while the body stands), and the point is
    within LIFT of the ground. Speed-based, so a foot that slides while low is still caught (its extent is the
    slide), and the touchdown/lift-off frames, where the foot still moves, are not counted."""
    gi = 3 if ground == 'g' else 4
    n = len(rows)
    body = {}
    for t, v in speed_series(rows):
        body[t] = v
    ok = []
    for i in range(n):
        v = rows[i]['pts'].get(pt)
        if v is None or math.isnan(v[2]) or (v[2] - v[gi]) > LIFT:
            ok.append(False)
            continue
        bv = body.get(rows[i]['t'], 0.0)
        thr = max(0.02, PLANT_FRAC * bv)
        good = True
        for k in (i - 1, i + 1):
            if k < 0 or k >= n or rows[k]['pts'].get(pt) is None or abs(rows[k]['frame'] - rows[i]['frame']) != 1:
                continue
            w = rows[k]['pts'][pt]
            dt = abs(rows[k]['t'] - rows[i]['t']) or 1 / 30
            if math.hypot(w[0] - v[0], w[1] - v[1]) / dt > thr:
                good = False
        ok.append(good)
    runs, cur = [], []
    for i in range(n):
        if ok[i] and (not cur or rows[i]['frame'] == cur[-1][0] + 1):
            v = rows[i]['pts'][pt]
            cur.append((rows[i]['frame'], v[0], v[1], v[2] - v[gi]))
        else:
            if len(cur) >= MIN_STANCE:
                runs.append(cur)
            cur = []
            if ok[i]:
                v = rows[i]['pts'][pt]
                cur = [(rows[i]['frame'], v[0], v[1], v[2] - v[gi])]
    if len(cur) >= MIN_STANCE:
        runs.append(cur)
    base = ground_level(rows, pt, gi)
    trimmed = []
    for r in runs:
        while r and r[0][3] > base + END_H:
            r = r[1:]
        while r and r[-1][3] > base + END_H:
            r = r[:-1]
        if len(r) >= MIN_STANCE:
            trimmed.append(r)
    return trimmed


def ground_level(rows, pt, gi):
    """the point's planted height over the ground in this leg: the 5th percentile of its height (0 on flat road;
    a few mm on a slope, where the tilted foot sits a little over the terrain under the point)"""
    hs = sorted(r['pts'][pt][2] - r['pts'][pt][gi] for r in rows if r['pts'].get(pt) is not None)
    return hs[int(0.05 * (len(hs) - 1))] if hs else 0.0


def contact_slide(rows, pt, ground='g'):
    """largest horizontal move of the point between two consecutive frames that both have it on the ground
    (within 1 mm of its planted level): the run's stance is about one frame at 30 fps, so this is its slide measure"""
    gi = 3 if ground == 'g' else 4
    best, n = 0.0, 0
    base = ground_level(rows, pt, gi)
    for a, b in zip(rows, rows[1:]):
        va, vb = a['pts'].get(pt), b['pts'].get(pt)
        if va is None or vb is None or b['frame'] != a['frame'] + 1:
            continue
        if (va[2] - va[gi]) <= base + 0.001 and (vb[2] - vb[gi]) <= base + 0.001:
            n += 1
            best = max(best, math.hypot(vb[0] - va[0], vb[1] - va[1]))
    return n, best


def slide_of(run):
    """largest horizontal distance between any two samples of the stance (its extent in the world)"""
    best = 0.0
    for i in range(len(run)):
        for j in range(i + 1, len(run)):
            best = max(best, math.hypot(run[i][1] - run[j][1], run[i][2] - run[j][2]))
    return best


def grade_feet(rows, pts, htol, ground='g'):
    res = {}
    ok_all = True
    for pt in pts:
        have = [r for r in rows if r['pts'].get(pt) is not None]
        if not have:
            res[pt] = dict(present=False)
            ok_all = False
            continue
        runs = stances(rows, pt, ground)
        sl = [slide_of(r) for r in runs]
        he = [max(abs(s[3]) for s in r) for r in runs]
        bad = [i for i in range(len(runs)) if sl[i] > SLIDE_TOL or he[i] > htol]
        gi = 3 if ground == 'g' else 4
        hmin = min(r['pts'][pt][2] - r['pts'][pt][gi] for r in have)
        cn, cs = contact_slide(rows, pt, ground)
        res_contact = dict(contact_pairs=cn, contact_slide_max_cm=round(100 * cs, 2))
        res[pt] = dict(present=True, frames=len(have), stances=len(runs), **res_contact,
                       stance_frames=[len(r) for r in runs][:40],
                       slide_max_cm=round(100 * max(sl), 2) if sl else None,
                       slide_median_cm=round(100 * st.median(sl), 2) if sl else None,
                       height_err_max_cm=round(100 * max(he), 2) if he else None,
                       lowest_cm=round(100 * hmin, 2),
                       stances_failing=len(bad),
                       worst=[dict(frame0=runs[i][0][0], frames=len(runs[i]), slide_cm=round(100 * sl[i], 2), h_cm=round(100 * he[i], 2)) for i in sorted(bad, key=lambda i: -sl[i])[:5]])
        if runs:
            fail = bool(bad)
        else:
            fail = cn == 0 or cs > SLIDE_TOL
        if fail or hmin < -htol:
            ok_all = False
    return ok_all, res


def body_band(rows, ground='g'):
    gi = 3 if ground == 'g' else 4
    hs = [r['pts']['hen_body'][2] - r['pts']['hen_body'][gi] for r in rows if r['pts'].get('hen_body')]
    if not hs:
        return None
    return dict(min_m=round(min(hs), 3), max_m=round(max(hs), 3), ok=BODY_BAND[0] <= min(hs) and max(hs) <= BODY_BAND[1])


def speed_series(rows):
    """ground speed of the unit position, central difference over 2 frames each side"""
    out = []
    for i in range(2, len(rows) - 2):
        a, b = rows[i - 2], rows[i + 2]
        dt = b['t'] - a['t']
        if dt <= 0:
            continue
        out.append((rows[i]['t'], math.hypot(b['pos'][0] - a['pos'][0], b['pos'][1] - a['pos'][1]) / dt))
    return out


def grade_speed(rows, t0):
    sp = speed_series(rows)
    if not sp:
        return dict(ok=False, why='no frames')
    reach = next((t - t0 for t, v in sp if v >= BOLT_MIN), None)
    win = [v for t, v in sp if t0 + BOLT_WITHIN <= t <= t0 + BOLT_WITHIN + 1.0]
    mean = st.mean(win) if win else 0.0
    ok = reach is not None and reach <= BOLT_WITHIN and bool(win) and all(BOLT_MIN <= v <= BOLT_MAX for v in win)
    return dict(ok=ok, reach_s=None if reach is None else round(reach, 3), mean_0p5_1p5=round(mean, 2),
                min_in_window=round(min(win), 2) if win else None, max_in_window=round(max(win), 2) if win else None,
                max=round(max(v for _, v in sp), 2), series=[(round(t - t0, 3), round(v, 2)) for t, v in sp[::3]][:40])


# ---------------------------------------------------------------------------------------------------------------- tests
def hen_lines(d, key):
    return [s for s in d['hen'] if s.startswith('HEN ' + key)]


def g_spawn(d):
    out = {}
    sp = hen_lines(d, 'spawn')
    out['spawn'] = sp[:2]
    fin = hen_lines(d, 'final')
    out['final'] = fin
    f = fin[0] if fin else ''
    m = re.search(r'move (\S+) alive (\S+) type (\S+) cup (\S+)', f)
    if m:
        out['ok_type'] = m.group(3) == 'UDHen'
        out['ok_alive'] = m.group(2) == 'true'
        out['ok_idle'] = same_move(m.group(1), 'HenIdle')
        out['ok_cup'] = m.group(4) == 'UDCanteenCup'
    else:
        out['ok_type'] = out['ok_alive'] = out['ok_idle'] = out['ok_cup'] = False
    idle = by_tag(d['hf'], 'idle')
    out['idle_body'] = body_band(idle)
    if idle:
        ok, feet = grade_feet(idle, FOOT_PTS, H_TOL['flat'])
        out['idle_feet'] = dict(ok=ok, points={k: dict(slide_max_cm=v.get('slide_max_cm'), height_err_max_cm=v.get('height_err_max_cm'), stances=v.get('stances')) for k, v in feet.items()})
    out['ok'] = all(out[k] for k in ('ok_type', 'ok_alive', 'ok_idle', 'ok_cup')) and bool(out['idle_body'] and out['idle_body']['ok'])
    return out


def local(r, pt):
    """a point in the unit's own frame (right, forward, up) from an HF row"""
    v = r['pts'].get(pt)
    if v is None:
        return None
    dx, dy, dz = v[0] - r['pos'][0], v[1] - r['pos'][1], v[2] - r['pos'][2]
    a = math.radians(r['dir'])
    return (dx * math.cos(a) - dy * math.sin(a), dx * math.sin(a) + dy * math.cos(a), dz)


def pops(rows, pts):
    """a pop is a discontinuity: the frame-to-frame change of a point's velocity in the unit's own frame (its
    second difference) far above that point's usual change. Informational: a foot landing also stops abruptly."""
    out = {}
    for pt in pts:
        ls = [(r['frame'], local(r, pt)) for r in rows]
        acc = []
        for (f0, a), (f1, b), (f2, c) in zip(ls, ls[1:], ls[2:]):
            if a is None or b is None or c is None or f1 != f0 + 1 or f2 != f1 + 1:
                continue
            acc.append((math.dist((c[0] - 2 * b[0] + a[0], c[1] - 2 * b[1] + a[1], c[2] - 2 * b[2] + a[2]), (0, 0, 0)), f1))
        if len(acc) < 10:
            continue
        vals = sorted(x for x, _ in acc)
        p95 = vals[int(0.95 * (len(vals) - 1))]
        mx, fr = max(acc)
        out[pt] = dict(max_cm=round(100 * mx, 2), p95_cm=round(100 * p95, 2), at_frame=fr, pop=mx > max(0.015, 6 * p95))
    return out


def g_clips(d):
    out = {}
    states = ['HenIdle', 'HenWalk', 'HenRun', 'HenTurnL', 'HenTurnR', 'HenStop', 'HenLookL', 'HenLookR', 'HenPeck',
              'HenPeck2', 'HenStartle', 'HenFlapHop', 'HenDying']
    ha_moves = [h['move'] for h in d['ha']]
    ok_all = True
    for s in states:
        rows = by_tag(d['hf'], 'c_' + s)
        reached = any(same_move(r['move'], s) for r in rows)
        anim = any(same_move(m, s) for m in ha_moves)
        r = dict(forced_reached=reached, animchanged=anim, frames=len(rows))
        if s in ('HenIdle', 'HenWalk', 'HenRun', 'HenTurnL', 'HenTurnR'):
            r['pops'] = pops(rows, ['hen_head', 'hen_beak', 'hen_body', 'hen_tail', 'hen_foot_l', 'hen_foot_r', 'hen_toe_l', 'hen_toe_r'])
            r['popped'] = [k for k, v in r['pops'].items() if v['pop']]
        prow = by_tag(d['hf'], 'p_' + s)
        if prow:
            seq = []
            for x in prow:
                if not seq or seq[-1] != x['move']:
                    seq.append(x['move'])
            r['played_sequence'] = seq
            r['played_reached'] = any(same_move(m, s) for m in seq)
            r['played_back_to_idle'] = same_move(seq[-1], 'HenIdle') if seq else False
        good = reached and not r.get('popped') and r.get('played_reached', True) and r.get('played_back_to_idle', True)
        r['ok'] = good
        ok_all = ok_all and good
        out[s] = r
    dead = hen_lines(d, 'dead')
    out['dead'] = dead
    out['ok'] = ok_all
    return out


def g_feet(d, kind, ground='g'):
    out = {}
    ok_all = True
    legs = [t for t in tags(d['hf']) if t.startswith(('walk_', 'run_'))]
    for leg in legs:
        rows = by_tag(d['hf'], leg)
        # from the first frame the hen moves (an order given after a switchMove waits for the idle's cycle to end),
        # plus 0.6 s: the start from idle is not a stance of the walk
        start = None
        for a, b in zip(rows, rows[1:]):
            if math.hypot(b['pos'][0] - a['pos'][0], b['pos'][1] - a['pos'][1]) > 0.003:
                start = b
                break
        delay = None
        if start is not None:
            delay = round(start['t'] - rows[0]['t'], 2)
            rows = [r for r in rows if r['frame'] >= start['frame'] + 18]
        else:
            rows = []
        ok, feet = grade_feet(rows, FOOT_PTS, H_TOL[kind], ground)
        bb = body_band(rows, ground)
        moves = sorted(set(r['move'] for r in rows))
        sp = speed_series(rows)
        out[leg] = dict(ok=ok and bool(bb and bb['ok']), start_delay_s=delay, moves=moves, body=bb,
                        speed_mean=round(st.mean(v for _, v in sp), 3) if sp else None, points=feet)
        ok_all = ok_all and out[leg]['ok']
    for leg in [t for t in tags(d['hf']) if t.startswith('idle_')]:
        out[leg] = dict(body=body_band(by_tag(d['hf'], leg), ground))
    out['ok'] = ok_all and bool(legs)
    return out


def g_bolt(d):
    out = {}
    ok_all = True
    for s in hen_lines(d, 'bolt_order'):
        m = re.match(r'HEN bolt_order (\S+) (\S+) (\S+) ret (\S+)', s)
        if not m:
            continue
        label, t0 = m.group(1), num(m.group(2))
        r = grade_speed(by_tag(d['hf'], label), t0)
        r['ret'] = m.group(4)
        r['moves'] = []
        for x in by_tag(d['hf'], label):
            if not r['moves'] or r['moves'][-1] != x['move']:
                r['moves'].append(x['move'])
        out[label] = r
        ok_all = ok_all and r['ok']
    out['ok'] = ok_all and len(out) > 0
    return out


def g_api(d):
    out = {'calls': hen_lines(d, 'api')}
    rets = re.findall(r'HEN api (\w+) \S+ \S+ ret (\S+)', '\n'.join(out['calls']))
    out['returns'] = rets
    arr = [s for s in out['calls'] if s.startswith('HEN api arrived')]
    m = re.search(r'ok (\S+) .* miss (\S+)', arr[0]) if arr else None
    out['arrived'] = m.group(1) == 'true' if m else False
    out['arrive_miss_m'] = num(m.group(2)) if m else None
    b = [s for s in out['calls'] if s.startswith('HEN api bolt ')]
    if b:
        t0 = num(b[0].split()[3])
        out['bolt'] = grade_speed([r for r in by_tag(d['hf'], 'api') if r['t'] >= t0 - 0.2], t0)
    seq = []
    for r in by_tag(d['hf'], 'api'):
        if not seq or seq[-1][1] != r['move']:
            seq.append((round(r['t'], 2), r['move']))
    out['move_sequence'] = seq
    out['ok'] = all(v == 'true' for _, v in rets) and out['arrived'] and bool(out.get('bolt', {}).get('ok'))
    return out


def g_cup(d):
    out = {}
    placed = hen_lines(d, 'cup placed')
    after = hen_lines(d, 'cup after60')
    out['placed'] = placed
    out['after60'] = after
    hops = []
    ups = [h for h in d['hh'] if h['kind'] == 'up']
    downs = [h for h in d['hh'] if h['kind'] == 'down']
    cup = [o for o in d['ho'] if o['tag'] == 'cup']
    base = None
    if cup:
        zs = sorted(o['pos'][2] for o in cup)
        base = zs[len(zs) // 2]
    armed = None
    for s in hen_lines(d, 'rec '):
        m = re.search(r' armed (\d+) time', s)
        if m:
            armed = int(num(m.group(1)))
    base_abs = None
    m = re.search(r'asl \[([^\]]+)\]', after[0]) if after else None
    if m:
        base_abs = num(m.group(1).split(',')[2])
    out['base_asl'] = base_abs
    for u in ups:
        dn = next((x for x in downs if x['i'] == u['i']), None)
        h = dict(i=u['i'], up_frame=u['frame'], k=None if armed is None else u['frame'] - armed,
                 held_frames=None if dn is None else dn['frame'] - u['frame'],
                 dz_cm=None if dn is None else round(100 * (u['pos'][2] - dn['pos'][2]), 3),
                 back_exact=None if (dn is None or base_abs is None) else abs(dn['pos'][2] - base_abs) < 0.0005)
        # frames the per-frame log saw raised
        if base is not None:
            raised = [o['frame'] for o in cup if o['pos'][2] - base > 0.005 and u['frame'] - 1 <= o['frame'] <= u['frame'] + 6]
            h['raised_frames_logged'] = raised
        hops.append(h)
    out['hops'] = hops
    out['base_rel_z'] = base
    stray = [o['frame'] for o in cup if base is not None and abs(o['pos'][2] - base) > 0.0005
             and not any(h['up_frame'] - 1 <= o['frame'] <= h['up_frame'] + 3 for h in hops)]
    out['stray_frames'] = stray[:20]
    ok = len(hops) == 4 and all(h['held_frames'] == 2 and h['back_exact'] and abs(h['dz_cm'] - 1.5) < 0.1 for h in hops) and not stray
    m = re.search(r'pos \[([^\]]+)\]', placed[0]) if placed else None
    m2 = re.search(r'pos \[([^\]]+)\]', after[0]) if after else None
    if m and m2:
        z0, z1 = num(m.group(1).split(',')[2]), num(m2.group(1).split(',')[2])
        out['getpos_z_placed'], out['getpos_z_after60'] = z0, z1
        ok = ok and abs(z0 - 1.1) < 0.05 and abs(z1 - z0) < 0.001
    out['bagtop'] = hen_lines(d, 'bagtop')
    out['ok'] = ok
    return out


SECTION_GRADERS = {'spawn': g_spawn, 'clips': g_clips, 'flat': lambda d: g_feet(d, 'flat'),
                   'slope': lambda d: g_feet(d, 'slope'), 'bolt': g_bolt, 'api': g_api, 'cup': g_cup}


def g_all(d):
    """hen_all: one boot, sections marked by 'HEN section <name> <time> <frame>'; HF tags carry '<name>:'"""
    marks = []
    for i, s in enumerate(d['hen']):
        m = re.match(r'HEN section (\w+) (\S+) (\S+)', s)
        if m:
            marks.append((m.group(1), i, int(num(m.group(3)))))
    out = {}
    ok_all = bool(marks)
    for j, (name, i0, f0) in enumerate(marks):
        i1, f1 = (marks[j + 1][1], marks[j + 1][2]) if j + 1 < len(marks) else (len(d['hen']), 1 << 40)
        sub = dict(
            hf=[dict(r, tag=r['tag'][len(name) + 1:]) for r in d['hf'] if r['tag'].startswith(name + ':')],
            ha=[r for r in d['ha'] if f0 <= r['frame'] < f1],
            ho=[r for r in d['ho'] if f0 <= r['frame'] < f1],
            hh=[r for r in d['hh'] if f0 <= r.get('frame', 0) < f1],
            hen=d['hen'][i0:i1])
        try:
            res = SECTION_GRADERS[name](sub)
        except Exception as e:  # a section that logged nothing usable
            res = dict(ok=False, why='grader error: %r' % e)
        out[name] = res
        ok_all = ok_all and bool(res.get('ok'))
    out['ok'] = ok_all
    out['summary'] = {k: ('PASS' if v.get('ok') else 'FAIL') for k, v in out.items() if isinstance(v, dict)}
    return out


GRADERS = {
    'hen_all': g_all,
    'hen_spawn': g_spawn, 'hen_clips': g_clips, 'hen_feet_flat': lambda d: g_feet(d, 'flat'),
    'hen_feet_slope': lambda d: g_feet(d, 'slope'), 'hen_bolt': g_bolt, 'hen_api': g_api, 'cup_hop': g_cup,
}


def find_log(run):
    c = glob.glob(os.path.join(run, '**', 'game_stdout.log'), recursive=True)
    return c[0] if c else None


def test_of(run):
    j = os.path.join(run, 'run.json')
    if os.path.exists(j):
        with open(j, encoding='utf-8-sig') as f:
            info = json.load(f)
        return os.path.basename(info.get('test', '')).replace('.test.sqf', '').replace('zz_stock_', ''), info
    return os.path.basename(run).rsplit('-', 2)[0], {}


def md_of(name, run, info, res):
    lines = ['### %s: %s' % (name, 'PASS' if res.get('ok') else 'FAIL'), '', 'Run: `%s`' % run]
    if info:
        lines.append('tri exit %s, passed %s, %s s, mount `%s`' % (info.get('exit'), info.get('passed'), info.get('seconds'), info.get('mountReady')))
    lines.append('')
    lines.append('```')
    lines.append(json.dumps(res, indent=1)[:60000])
    lines.append('```')
    return '\n'.join(lines) + '\n'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('runs', nargs='*')
    ap.add_argument('--ground', default='g', choices=['g', 'r'])
    ap.add_argument('--feet')
    ap.add_argument('--tag')
    ap.add_argument('--points')
    ap.add_argument('--tol', type=float, default=0.015)
    ap.add_argument('--md')
    a = ap.parse_args()
    if a.feet:
        d = parse(script_lines(find_log(a.feet)))
        rows = by_tag(d['hf'], a.tag)
        ok, res = grade_feet(rows, a.points.split(','), a.tol, a.ground)
        print(json.dumps(dict(ok=ok, rows=len(rows), points=res, speed=round(st.mean(v for _, v in speed_series(rows)), 3) if len(rows) > 5 else None), indent=1))
        return
    md = []
    for run in a.runs:
        name, info = test_of(run)
        log = find_log(run)
        if not log or name not in GRADERS:
            res = dict(ok=False, why='no game_stdout.log' if not log else 'no grader for %s' % name)
        else:
            d = parse(script_lines(log))
            res = GRADERS[name](d) if name not in ('hen_feet_flat', 'hen_feet_slope') else (
                g_feet(d, 'flat' if name.endswith('flat') else 'slope', a.ground))
        with open(os.path.join(run, 'grade.json'), 'w', encoding='utf-8') as f:
            json.dump(res, f, indent=1)
        m = md_of(name, run, info, res)
        with open(os.path.join(run, 'grade.md'), 'w', encoding='utf-8') as f:
            f.write(m)
        md.append(m)
        print(m)
    if a.md:
        with open(a.md, 'w', encoding='utf-8') as f:
            f.write('\n'.join(md))


if __name__ == '__main__':
    main()
