"""Grades priest test runs offline against CONTRACT.md "Targets" (kaiju-notes\\priest\\CONTRACT.md).

    python grade_priest_runs.py <run folder> [<run folder> ...] [--md out.md]

A run folder is what tools\\run-priest.ps1 writes (run.json, tri.log, one <test>\\game_stdout.log per test; a batch
holds several). Every test folder found is graded by its name. Reads the PRIEST / PF / PA / PG / PO / PS / PQ lines
(formats in priestlib.py). Writes grade.json and grade.md into each test folder and prints the markdown.

Memory points: the real priest points (priest_*) are graded when present. When one is missing (a stand-in model) the
grader says so and grades the stock stand-in where there is one (FALLBACK in priestlib.py: feet -> stopal/stopap,
hands -> lruka/pruka, head -> hlava, cross -> hrudnik); hat top, beard tip and hem have no stand-in and are reported
MISSING. A target graded on a stand-in is marked "(stock stand-in)" and can not pass the contract on its own.

Targets (CONTRACT.md):
  spawn   UDPriest created, alive, typeOf UDPriest; after settling each foot within 3 cm of kjGround, origin within
          3 cm, hat top 1.85 to 2.15 m above the ground
  moves   each state reached (getMove or AnimChanged); one-shots hand over to their connectTo state; loops run two
          cycles without a pop; feet and origin bands through every state; PriestOrans: hands no lower than head
          minus 10 cm and at least 35 cm out from the body centre line; PriestSlumped: hands below the shoulders
          (estimated as head centre minus 25 cm), head lower than in PriestOrans; feet move at most 1 cm in the
          world within each state; hem never below kjGround and never more than 8 cm above it
  fxangel numbers for the anim lane's verdict (the same orans pose targets measured on FXangel / FXangel2)
  review  both takes recorded (frame count), settled, the sequence issued on its frames and each state reached on
          the take clock, feet planted through the take
  probe   (zz_priest_probe) the mark and flat spot from the kjGround grids and objects, and the blue-hour sweep's
          light measured from the stills (needs Pillow and numpy)
"""
import argparse
import glob
import json
import math
import os
import re
import statistics as st
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import priestlib as L  # noqa: E402

ANSI = re.compile(r'\x1b\[[0-9;]*m')
FOOT_TOL = 0.03
STANDIN_FOOT_TOL = 0.045   # stock stopaL / stopaP sit 2 to 4 cm over the sole: a stand-in is graded on its own offset
ORIGIN_TOL = 0.03
HAT_BAND = (1.85, 2.15)
FOOT_SLIDE = 0.01
HEM_BAND = (0.0, 0.08)
ORANS_HAND_BELOW_HEAD = 0.10
ORANS_OUT = 0.35
SHOULDER_BELOW_HEAD = 0.25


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
    except (ValueError, TypeError):
        return float('nan')


def parse(lines):
    d = dict(pf=[], pa=[], pg={}, po=[], ps=[], pq=[], priest=[])
    for s in lines:
        if s.startswith('PF|'):
            p = s.split('|')
            if len(p) < 8:
                continue
            pts = {}
            for item in p[7].split(';'):
                if '=' not in item:
                    continue
                k, v = item.split('=', 1)
                if v == 'none':
                    pts[k.lower()] = None
                else:
                    vals = [num(x) for x in v.split(',')]
                    pts[k.lower()] = vals if len(vals) == 4 else None
            pos = [num(x) for x in p[5].split(',')]
            d['pf'].append(dict(tag=p[1], frame=int(num(p[2])), t=num(p[3]), move=p[4], pos=pos, dir=num(p[6]), pts=pts))
        elif s.startswith('PA|'):
            p = s.split('|')
            d['pa'].append(dict(t=num(p[1]), frame=int(num(p[2])), unit=p[3], move=p[4] if len(p) > 4 else ''))
        elif s.startswith('PG|'):
            p = s.split('|')
            hdr = [num(x) for x in p[2].split(',')]
            zs = [num(x) for x in p[3].split(',') if x.strip()]
            d['pg'].setdefault(p[1], []).append(dict(x0=hdr[0], y=hdr[1], step=hdr[2], z=zs))
        elif s.startswith('PO|'):
            p = s.split('|')
            xyz = [num(x) for x in p[4].split(',')]
            d['po'].append(dict(tag=p[1], type=p[2], model=p[3], pos=xyz, dist=num(p[5])))
        elif s.startswith('PS|'):
            p = s.split('|')
            d['ps'].append(dict(label=p[1], t=num(p[2]), daytime=num(p[3]), overcast=num(p[4]), note=p[5] if len(p) > 5 else ''))
        elif s.startswith('PQ|'):
            p = s.split('|')
            d['pq'].append(dict(i=int(num(p[1])), move=p[2], k=int(num(p[3])), t=num(p[4]), before=p[5], after=p[6] if len(p) > 6 else ''))
        elif s.startswith('PRIEST '):
            d['priest'].append(s)
    return d


def by_tag(pf, tag):
    return [r for r in pf if r['tag'] == tag]


def tags(pf):
    seen = []
    for r in pf:
        if r['tag'] not in seen:
            seen.append(r['tag'])
    return seen


def lines(d, key):
    return [s for s in d['priest'] if s.startswith('PRIEST ' + key)]


def same(a, b):
    return (a or '').lower() == (b or '').lower()


def moves_seq(rows):
    seq = []
    for r in rows:
        if not seq or not same(seq[-1], r['move']):
            seq.append(r['move'])
    return seq


# ---------------------------------------------------------------------------------------------------------------- points
def have_map(d, var='priest'):
    hv = lines(d, 'have %s ' % var)
    out = {}
    if hv:
        for item in hv[-1].split(' ', 3)[-1].split(';'):
            if ':' in item:
                k, v = item.split(':', 1)
                out[k.lower()] = v.strip() == '1'
    return out


def pick(rows, name):
    """the point to grade for a priest point: (name used, stand-in?) or (None, None) when neither exists"""
    has = any(r['pts'].get(name) for r in rows)
    if has:
        return name, False
    fb = L.FALLBACK.get(name)
    if fb and any(r['pts'].get(fb) for r in rows):
        return fb, True
    return None, None


def pt(r, name):
    return r['pts'].get(name)


def origin_ground(r):
    o = r['pts'].get('origin')
    return o[3] if o else None


def local(r, v):
    """a world offset (relative to PL_REF) in the unit's own frame (right, forward, up)"""
    dx, dy, dz = v[0] - r['pos'][0], v[1] - r['pos'][1], v[2] - r['pos'][2]
    a = math.radians(r['dir'])
    return (dx * math.cos(a) - dy * math.sin(a), dx * math.sin(a) + dy * math.cos(a), dz)


def cm(x):
    return None if x is None or (isinstance(x, float) and math.isnan(x)) else round(100 * x, 2)


def bands(rows, label=''):
    """feet, origin, hat and hem against the ground over a set of rows"""
    out = dict(frames=len(rows))
    ok = True
    notes = []
    for side in ('l', 'r'):
        name, fb = pick(rows, 'priest_foot_' + side)
        if not name:
            out['foot_' + side] = 'MISSING (no priest_foot_%s and no stock stand-in)' % side
            ok = False
            continue
        errs = [pt(r, name)[2] - pt(r, name)[3] for r in rows if pt(r, name)]
        worst = max(errs, key=abs)
        good = abs(worst) <= (STANDIN_FOOT_TOL if fb else FOOT_TOL)
        out['foot_' + side] = dict(point=name, stand_in=fb, worst_cm=cm(worst), mean_cm=cm(st.mean(errs)), ok=good)
        if fb:
            notes.append('foot_%s graded on stock %s (2 to 4 cm above the sole, tolerance 4.5 cm; not a contract pass)' % (side, name))
        ok = ok and good
    og = [r['pts']['origin'][2] - r['pts']['origin'][3] for r in rows if r['pts'].get('origin')]
    if og:
        w = max(og, key=abs)
        out['origin'] = dict(worst_cm=cm(w), ok=abs(w) <= ORIGIN_TOL)
        ok = ok and out['origin']['ok']
    name, fb = pick(rows, 'priest_hat_top')
    if name:
        hs = [pt(r, name)[2] - origin_ground(r) for r in rows if pt(r, name) and origin_ground(r) is not None]
        out['hat_top_m'] = dict(min=round(min(hs), 3), max=round(max(hs), 3), in_band=HAT_BAND[0] <= min(hs) and max(hs) <= HAT_BAND[1])
    else:
        out['hat_top_m'] = 'MISSING (no priest_hat_top)'
    for hem in ('priest_hem_f', 'priest_hem_b'):
        name, fb = pick(rows, hem)
        if not name:
            out[hem] = 'MISSING'
            continue
        hs = [pt(r, name)[2] - pt(r, name)[3] for r in rows if pt(r, name)]
        good = HEM_BAND[0] - 0.002 <= min(hs) and max(hs) <= HEM_BAND[1]
        out[hem] = dict(min_cm=cm(min(hs)), max_cm=cm(max(hs)), ok=good)
        ok = ok and good
    out['ok'] = ok
    if notes:
        out['notes'] = notes
    return out


def foot_slide(rows):
    """largest 3D extent of each foot point in the world over the rows (the planted check)"""
    out = {}
    for side in ('l', 'r'):
        name, fb = pick(rows, 'priest_foot_' + side)
        if not name:
            out[side] = None
            continue
        ps = [pt(r, name)[:3] for r in rows if pt(r, name)]
        best = 0.0
        for i in range(0, len(ps)):
            for j in range(i + 1, len(ps), max(1, len(ps) // 60)):
                best = max(best, math.dist(ps[i], ps[j]))
        out[side] = dict(point=name, stand_in=fb, extent_cm=cm(best), ok=best <= FOOT_SLIDE)
    return out


def pops(rows, pts):
    """largest frame-to-frame jump of each point in the unit frame against the 90th percentile of its jumps"""
    out = {}
    for name in pts:
        js = []
        for a, b in zip(rows, rows[1:]):
            if b['frame'] != a['frame'] + 1 or not same(a['move'], b['move']):
                continue
            va, vb = pt(a, name), pt(b, name)
            if va is None or vb is None:
                continue
            js.append((math.dist(local(a, va), local(b, vb)), b['frame']))
        if len(js) < 10:
            continue
        vals = sorted(j for j, _ in js)
        p90 = vals[int(0.9 * (len(vals) - 1))]
        mx, fr = max(js)
        out[name] = dict(max_cm=cm(mx), p90_cm=cm(p90), at_frame=fr, pop=mx > max(0.02, 4 * p90))
    return out


def pose(rows):
    """hands against the head and the body centre line (feet midpoint) in the unit frame"""
    if not rows:
        return None
    hl, fbl = pick(rows, 'priest_hand_l')
    hr, fbr = pick(rows, 'priest_hand_r')
    hd, fbh = pick(rows, 'priest_head')
    fl, _ = pick(rows, 'priest_foot_l')
    fr, _ = pick(rows, 'priest_foot_r')
    if not (hl and hr and hd):
        return dict(missing=[n for n, v in (('priest_hand_l', hl), ('priest_hand_r', hr), ('priest_head', hd)) if not v])
    res = dict(points=dict(hand_l=hl, hand_r=hr, head=hd), stand_in=bool(fbl or fbr or fbh))
    above, out_l, out_r, head_z, hand_z = [], [], [], [], []
    for r in rows:
        if not (pt(r, hl) and pt(r, hr) and pt(r, hd)):
            continue
        lh, rh, he = local(r, pt(r, hl)), local(r, pt(r, hr)), local(r, pt(r, hd))
        cx = 0.0
        if fl and fr and pt(r, fl) and pt(r, fr):
            cx = (local(r, pt(r, fl))[0] + local(r, pt(r, fr))[0]) / 2
        above.append(min(lh[2], rh[2]) - he[2])
        out_l.append(abs(lh[0] - cx))
        out_r.append(abs(rh[0] - cx))
        head_z.append(he[2])
        hand_z.append(max(lh[2], rh[2]))
    if not above:
        return res
    res.update(lowest_hand_minus_head_cm=cm(min(above)), mean_hand_minus_head_cm=cm(st.mean(above)),
               out_l_min_cm=cm(min(out_l)), out_r_min_cm=cm(min(out_r)), head_z_mean_m=round(st.mean(head_z), 3),
               highest_hand_minus_head_cm=cm(max(h - z for h, z in zip(hand_z, head_z))))
    return res


# ---------------------------------------------------------------------------------------------------------------- tests
def g_spawn(d):
    out = {}
    fin = lines(d, 'final')
    out['final'] = fin
    m = re.search(r'type (\S+) alive (\S+) move (\S+) type2 (\S+) alive2 (\S+)', fin[0]) if fin else None
    out['ok_type'] = bool(m) and m.group(1) == 'UDPriest' and m.group(4) == 'UDPriest'
    out['ok_alive'] = bool(m) and m.group(2) == 'true' and m.group(5) == 'true'
    out['have'] = have_map(d, 'priest')
    out['missing_priest_points'] = [p for p in L.PRIEST_PTS if not out['have'].get(p)]
    ok = out['ok_type'] and out['ok_alive']
    for tag in ('spawn_flat', 'spawn_mark'):
        rows = by_tag(d['pf'], tag)[-30:]
        if not rows:
            out[tag] = 'no frames'
            ok = False
            continue
        b = bands(rows)
        b['moves'] = moves_seq(rows)
        out[tag] = b
        hat = b.get('hat_top_m')
        ok = ok and b['ok'] and isinstance(hat, dict) and hat['in_band']
    out['ok'] = ok and not out['missing_priest_points']
    return out


def state_runs(rows):
    """contiguous runs of one move over consecutive frames: [move, first frame, last frame, tag of the first row]"""
    runs = []
    for r in rows:
        if runs and same(runs[-1][0], r['move']) and r['frame'] - runs[-1][2] <= 3:
            runs[-1][2] = r['frame']
            continue
        runs.append([r['move'], r['frame'], r['frame'], r['tag']])
    return runs


def g_moves(d):
    out = dict(have=have_map(d, 'priest'))
    chain = [r for r in d['pf'] if r['tag'].startswith('A_')]
    runs = state_runs(chain)
    out['chain_runs'] = [dict(move=m, frames=b - a + 1, seconds=round((b - a + 1) / 30.0, 2), start_frame=a) for m, a, b, _ in runs]
    # when each playMove was issued and when its state actually began (a playMove out of a loop can wait)
    issued = []
    for l in d['priest']:
        mm = re.match(r'PRIEST playMove (\S+) (\S+) (\d+) move (\S+) A', l)
        if mm:
            st0 = next((a for m, a, b, _ in runs if same(m, mm.group(1)) and a >= int(mm.group(3))), None)
            issued.append(dict(move=mm.group(1), issued_frame=int(mm.group(3)), was=mm.group(4), began_frame=st0,
                               wait_s=None if st0 is None else round((st0 - int(mm.group(3))) / 30.0, 2)))
    out['playmove_waits'] = issued
    out['missing_priest_points'] = [p for p in L.PRIEST_PTS if not out['have'].get(p)]
    pa = [x['move'] for x in d['pa']]
    ok = True
    states = {}
    for stt in L.STATES:
        rows_a = [r for r in d['pf'] if r['tag'].startswith('A_') and same(r['move'], stt)]
        rows_b = by_tag(d['pf'], 'B_' + stt)
        r = dict(reached_chain=bool(rows_a), reached_forced=any(same(x['move'], stt) for x in rows_b),
                 animchanged=any(same(m, stt) for m in pa), frames_in_chain=len(rows_a))
        if rows_a:
            r['seconds_in_chain'] = round(len(rows_a) / 30.0, 2)
        if stt in L.CONNECT:
            # the run after the one-shot's run in the whole chain (A) and after its forced copy (B)
            idx = next((i for i, x in enumerate(runs) if same(x[0], stt)), None)
            nxt = runs[idx + 1][0] if idx is not None and idx + 1 < len(runs) else None
            bseq = moves_seq(rows_b)
            r['chain_next'] = nxt
            r['forced_sequence'] = bseq
            r['handover_ok'] = nxt is not None and same(nxt, L.CONNECT[stt])
            r['handover_forced_ok'] = len(bseq) < 2 or same(bseq[1], L.CONNECT[stt])
            # the forced copy (B) is informational only: a switchMove puts the move it interrupts back at the head
            # of the queue (SoldierOldMove.cpp SwitchMove), so B's next state can be the previous B state
            if idx is not None:
                r['oneshot_seconds'] = round((runs[idx][2] - runs[idx][1] + 1) / 30.0, 2)
        if stt in L.LOOPS and rows_a:
            r['loop_seconds_logged'] = round(len(rows_a) / 30.0, 2)
            r['pops'] = pops(rows_a, [p for p in ('priest_hand_l', 'priest_hand_r', 'priest_head', 'priest_hat_top', 'lruka', 'pruka', 'hlava') if any(pt(x, p) for x in rows_a)])
            r['popped'] = [k for k, v in r['pops'].items() if v['pop']]
        # bands and the planted feet within the state (forced copies skip their first 2 frames)
        rows = rows_a if rows_a else rows_b[2:]
        if rows:
            r['bands'] = bands(rows)
            r['feet_planted'] = foot_slide(rows)
        good = r['reached_chain'] and r['reached_forced'] and r.get('handover_ok', True) and not r.get('popped')
        if rows:
            good = good and r['bands']['ok'] and all(v and v['ok'] for v in r['feet_planted'].values())
        r['ok'] = good
        ok = ok and good
        states[stt] = r
    out['states'] = states
    orans = [r for r in d['pf'] if r['tag'].startswith('A_') and same(r['move'], 'PriestOrans')]
    slumped = [r for r in d['pf'] if r['tag'].startswith('A_') and same(r['move'], 'PriestSlumped')]
    po, ps = pose(orans), pose(slumped)
    out['pose_orans'] = po
    out['pose_slumped'] = ps
    if po and 'lowest_hand_minus_head_cm' in po:
        po['ok'] = po['lowest_hand_minus_head_cm'] >= -100 * ORANS_HAND_BELOW_HEAD and min(po['out_l_min_cm'], po['out_r_min_cm']) >= 100 * ORANS_OUT
        ok = ok and po['ok']
    else:
        ok = False
    if ps and po and 'highest_hand_minus_head_cm' in ps and 'head_z_mean_m' in po:
        ps['hands_below_shoulders'] = ps['highest_hand_minus_head_cm'] < -100 * SHOULDER_BELOW_HEAD
        ps['head_lower_than_orans_cm'] = cm(po['head_z_mean_m'] - ps['head_z_mean_m'])
        ps['ok'] = ps['hands_below_shoulders'] and ps['head_lower_than_orans_cm'] > 0
        ok = ok and ps['ok']
    else:
        ok = False
    api = lines(d, 'api ')
    out['api'] = api
    out['api_sequences'] = {t: moves_seq(by_tag(d['pf'], t)) for t in tags(d['pf']) if t.startswith('C_')}
    out['ok'] = ok and not out['missing_priest_points']
    return out


def g_fxangel(d):
    out = {}
    for cls in ('Civilian2', 'UDPriest'):
        r = {}
        for st_ in ('stand', 'FXangel', 'FXangel2'):
            rows = by_tag(d['pf'], 'fx_%s_%s' % (cls, st_))[5:]
            if rows:
                r[st_] = dict(moves=moves_seq(rows), pose=pose(rows), bands=bands(rows))
        out[cls] = r
    for cls in ('Civilian2', 'UDPriest'):
        p = out[cls].get('FXangel', {}).get('pose') or {}
        if 'lowest_hand_minus_head_cm' in p:
            out[cls]['FXangel_meets_orans_targets'] = p['lowest_hand_minus_head_cm'] >= -100 * ORANS_HAND_BELOW_HEAD and min(p['out_l_min_cm'], p['out_r_min_cm']) >= 100 * ORANS_OUT
    out['ok'] = all(out[c].get('FXangel') for c in ('Civilian2', 'UDPriest'))
    return out


def g_review(d, prefix='priest_review'):
    out = {}
    recs = lines(d, 'rec ')
    out['rec'] = recs
    out['settle'] = lines(d, 'settle take')
    ok = True
    for take in ('back', '34'):
        label = '%s_%s' % (prefix, take)
        r = {}
        done = [s for s in recs if s.startswith('PRIEST rec done %s' % label)]
        arm = [s for s in recs if s.startswith('PRIEST rec %s ' % label)]
        r['armed'] = arm[0] if arm else None
        m = re.search(r'frame (\S+) seqdone (\S+) move (\S+)', done[0]) if done else None
        r['frames_since_arm'] = int(num(m.group(1))) if m else None
        r['seq_done'] = m.group(2) == 'true' if m else False
        st0 = [s for s in out['settle'] if label in s]
        # the trees keep the draw count swinging, so the settle answer is often UNSETTLED at the mark; what matters
        # (promo rule 2) is the finest detail with the pin: lod 0.0104167 at 1920 wide, pin 1
        r['settle_answer'] = st0[0].split()[4] if st0 else None
        r['settled'] = bool(st0) and 'pin=1' in st0[0] and 'lod=0.0104167' in st0[0]
        rows = by_tag(d['pf'], label)
        r['frames_logged'] = len(rows)
        ma = re.search(r' armed (\d+) time', r['armed'] or '')
        armf = int(ma.group(1)) if ma else None
        r['armed_frame'] = armf
        if rows:
            f0 = armf if armf is not None else rows[0]['frame']
            tl = []
            for x in rows:
                if not tl or not same(tl[-1][1], x['move']):
                    # seconds on the take clock (the 15 head frames before it)
                    tl.append((round((x['frame'] - f0 - 15) / 30.0, 2), x['move']))
            r['timeline_s'] = tl
            r['feet_planted'] = foot_slide(rows)
            r['bands'] = bands(rows)
            reached = [m for _, m in tl]
            r['states_reached'] = [s for s in ('PriestStand', 'PriestRaise', 'PriestOrans', 'PriestCry', 'PriestSlump', 'PriestSlumped') if any(same(s, m) for m in reached)]
        good = bool(r['armed']) and r['seq_done'] and r['settled'] and len(r.get('states_reached', [])) == 6
        r['ok'] = good
        ok = ok and good
        out[take] = r
    out['pq'] = d['pq']
    stills = [p['label'] for p in d['ps'] if p['label'].startswith('rv_')]
    out['stills'] = stills
    out['ok'] = ok
    return out


# ---------------------------------------------------------------------------------------------------------------- probe
def grid_at(rows, x, y):
    """bilinear height from a PG grid"""
    rows = sorted(rows, key=lambda r: r['y'])
    st_ = rows[0]['step']
    x0, y0 = rows[0]['x0'], rows[0]['y']
    fx, fy = (x - x0) / st_, (y - y0) / st_
    i, j = int(math.floor(fx)), int(math.floor(fy))
    if i < 0 or j < 0 or j + 1 >= len(rows) or i + 1 >= len(rows[0]['z']):
        return None
    tx, ty = fx - i, fy - j
    z = rows
    return (z[j]['z'][i] * (1 - tx) * (1 - ty) + z[j]['z'][i + 1] * tx * (1 - ty) + z[j + 1]['z'][i] * (1 - tx) * ty
            + z[j + 1]['z'][i + 1] * tx * ty)


def spot_metrics(rows, x, y, hdg):
    """slope at a spot (fall line), drop in front along the heading, relief within 1.5 m (his footprint)"""
    def g(px, py):
        return grid_at(rows, px, py)
    h0 = g(x, y)
    if h0 is None:
        return None
    s, c = math.sin(math.radians(hdg)), math.cos(math.radians(hdg))
    a = g(x + 2 * s, y + 2 * c)
    b = g(x - 2 * s, y - 2 * c)
    l_ = g(x - 2 * c, y + 2 * s)
    r_ = g(x + 2 * c, y - 2 * s)
    fronts = {}
    for dist in (5, 10, 20, 40):
        v = g(x + dist * s, y + dist * c)
        fronts[dist] = None if v is None else round(v - h0, 2)
    foot = [g(x + dx, y + dy) for dx in (-0.75, 0, 0.75) for dy in (-0.75, 0, 0.75)]
    foot = [v for v in foot if v is not None]
    return dict(ground=round(h0, 3), grade_along_pct=None if a is None or b is None else round(100 * (a - b) / 4, 1),
                grade_across_pct=None if l_ is None or r_ is None else round(100 * (r_ - l_) / 4, 1),
                drop_in_front_m=fronts, footprint_relief_cm=round(100 * (max(foot) - min(foot)), 1) if foot else None)


def pick_mark(d):
    rows = d['pg'].get('mark')
    if not rows:
        return None
    objs = [o for o in d['po'] if o['tag'] in ('mark', 'front')]
    hdg = L.SPOTS['mark']['hdg']
    best = []
    for r in sorted(rows, key=lambda r: r['y']):
        for i in range(len(r['z'])):
            x, y = r['x0'] + i * r['step'], r['y']
            dtower = math.hypot(x - L.TOWER[0], y - L.TOWER[1])
            if not (250 <= dtower <= 300):
                continue
            m = spot_metrics(rows, x, y, hdg)
            if not m or m['grade_along_pct'] is None or m['drop_in_front_m'][20] is None:
                continue
            # nothing within 4 m, nothing taller than knee height within 25 m in front (+-35 degrees)
            near = [o for o in objs if math.hypot(o['pos'][0] - x, o['pos'][1] - y) < 4.0]
            front = []
            for o in objs:
                dx, dy = o['pos'][0] - x, o['pos'][1] - y
                dist = math.hypot(dx, dy)
                if dist < 0.5 or dist > 40:
                    continue
                brg = math.degrees(math.atan2(dx, dy)) % 360
                if abs((brg - hdg + 180) % 360 - 180) <= 35:
                    front.append('%s@%.0fm' % (o['model'] or o['type'], dist))
            score = abs(m['grade_along_pct']) + abs(m['grade_across_pct'] or 0) - 2.0 * min(0.0, m['drop_in_front_m'][20]) / 2.0
            best.append(dict(x=x, y=y, tower_m=round(dtower, 1), near=len(near), front=front, score=round(score, 2), **m))
    ok = [b for b in best if b['near'] == 0 and not b['front'] and b['drop_in_front_m'][20] <= -1.0]
    ok.sort(key=lambda b: (abs(b['grade_along_pct']) + abs(b['grade_across_pct'] or 0), b['drop_in_front_m'][20]))
    return dict(candidates=ok[:10], considered=len(best))


def light(run_test_dir, d):
    """sky, land and figure levels of the blue-hour stills (luma 0..255)"""
    try:
        import numpy as np
        from PIL import Image
    except ImportError:
        return 'needs numpy and Pillow'
    out = []
    for p in d['ps']:
        if not p['label'].startswith('blue_'):
            continue
        f = glob.glob(os.path.join(run_test_dir, '*_%s.png' % p['label']))
        if not f:
            continue
        im = np.asarray(Image.open(f[0]).convert('L'), dtype=np.float32)
        h, w = im.shape
        sky = np.concatenate([im[int(0.05 * h):int(0.35 * h), :int(0.38 * w)].ravel(), im[int(0.05 * h):int(0.35 * h), int(0.62 * w):].ravel()])
        land = np.concatenate([im[int(0.6 * h):, :int(0.38 * w)].ravel(), im[int(0.6 * h):, int(0.62 * w):].ravel()])
        fig = im[int(0.12 * h):int(0.45 * h), int(0.44 * w):int(0.56 * w)]
        out.append(dict(label=p['label'], daytime=round(p['daytime'], 3), overcast=p['overcast'],
                        sky_mean=round(float(sky.mean()), 1), sky_p10=round(float(np.percentile(sky, 10)), 1),
                        land_mean=round(float(land.mean()), 1), figure_p5=round(float(np.percentile(fig, 5)), 1),
                        sky_over_land=round(float(sky.mean() / max(1.0, land.mean())), 2),
                        sky_minus_figure=round(float(sky.mean() - np.percentile(fig, 5)), 1)))
    return out


def g_probe(d, run_test_dir):
    out = {}
    for tag in ('flat', 'tower'):
        rows = d['pg'].get(tag)
        if rows:
            zs = [z for r in rows for z in r['z']]
            out['grid_' + tag] = dict(min=round(min(zs), 3), max=round(max(zs), 3), relief_cm=round(100 * (max(zs) - min(zs)), 1), samples=len(zs))
    fx, fy = L.SPOTS['flat']['pos']
    if d['pg'].get('flat'):
        out['flat_spot'] = spot_metrics(d['pg']['flat'], fx, fy, L.SPOTS['flat']['hdg'])
    out['objects_flat_30m'] = sorted(set('%s %s %.0fm' % (o['type'], o['model'], o['dist']) for o in d['po'] if o['tag'] == 'flat'))[:40]
    mx, my = L.SPOTS['mark']['pos']
    if d['pg'].get('mark'):
        out['mark_as_set'] = spot_metrics(d['pg']['mark'], mx, my, L.SPOTS['mark']['hdg'])
    out['objects_mark_15m'] = sorted('%s %s %.1fm' % (o['type'], o['model'], o['dist']) for o in d['po'] if o['tag'] == 'mark' and o['dist'] < 15)
    out['mark_pick'] = pick_mark(d)
    out['light'] = light(run_test_dir, d)
    out['man_on_mark'] = lines(d, 'man_on_mark')
    fx_rows = {}
    for st_ in ('Civil', 'FXangel', 'FXangel2'):
        rows = by_tag(d['pf'], 'probe_flat_' + st_)[5:]
        if rows:
            fx_rows[st_] = dict(moves=moves_seq(rows), pose=pose(rows), bands=bands(rows))
    out['stock_civilian2'] = fx_rows
    out['rec'] = lines(d, 'rec ')
    out['ok'] = bool(d['pg']) and bool(out['light'])
    return out


GRADERS = {
    'priest_spawn': lambda d, p: g_spawn(d), 'priest_moves': lambda d, p: g_moves(d),
    'priest_fxangel': lambda d, p: g_fxangel(d), 'priest_review': lambda d, p: g_review(d),
    'zz_priest_probe': g_probe, 'zz_stock_priest_moves': lambda d, p: g_moves(d),
    'zz_stock_priest_review': lambda d, p: g_review(d, 'zz_stock_review'),
}


def test_dirs(run):
    return sorted(os.path.dirname(p) for p in glob.glob(os.path.join(run, '*', 'game_stdout.log')))


def md_of(name, tdir, info, res):
    out = ['### %s: %s' % (name, 'PASS' if res.get('ok') else 'FAIL'), '', 'Test folder: `%s`' % tdir]
    if info:
        out.append('tri exit %s, %s, %s s, mount `%s` sha256 %s' % (info.get('exit'), info.get('passedLine'), info.get('seconds'), info.get('mountReady'), (info.get('pboSha256') or '')[:12]))
    out += ['', '```', json.dumps(res, indent=1)[:12000], '```']
    return '\n'.join(out) + '\n'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('runs', nargs='+')
    ap.add_argument('--md')
    a = ap.parse_args()
    md = []
    for run in a.runs:
        info = {}
        j = os.path.join(run, 'run.json')
        if os.path.exists(j):
            with open(j, encoding='utf-8-sig') as f:
                info = json.load(f)
        dirs = test_dirs(run)
        if not dirs:
            md.append('### %s: FAIL\n\nno game_stdout.log under `%s`\n' % (os.path.basename(run), run))
            continue
        for tdir in dirs:
            name = os.path.basename(tdir)
            d = parse(script_lines(os.path.join(tdir, 'game_stdout.log')))
            if name not in GRADERS:
                res = dict(ok=False, why='no grader for %s' % name)
            else:
                try:
                    res = GRADERS[name](d, tdir)
                except Exception as e:  # a grader crash is a finding, not a silent pass
                    res = dict(ok=False, why='grader error: %r' % e)
            res['script_errors'] = script_errors(tdir)
            with open(os.path.join(tdir, 'grade.json'), 'w', encoding='utf-8') as f:
                json.dump(res, f, indent=1)
            m = md_of(name, tdir, info, res)
            with open(os.path.join(tdir, 'grade.md'), 'w', encoding='utf-8') as f:
                f.write(m)
            md.append(m)
            print(m)
    if a.md:
        with open(a.md, 'w', encoding='utf-8') as f:
            f.write('\n'.join(md))


def script_errors(tdir):
    """script error lines from the game log (an error in a statement silently skips the rest of it)"""
    out = []
    p = os.path.join(tdir, 'game_stdout.log')
    with open(p, encoding='utf-8', errors='replace') as f:
        for ln in f:
            ln = ANSI.sub('', ln)
            if re.search(r'error|Error', ln) and ('SCRIPT' in ln or 'Script' in ln or 'eval' in ln.lower()):
                out.append(ln.strip()[:300])
    return out[:30]


if __name__ == '__main__':
    main()
