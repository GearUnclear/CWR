"""Offline check of a moves class against the engine's rules (no game).

Input: text dumps from `PoseidonTools config dump <merged.bin> <class>` of the
moves class, its base (CfgMovesMC) and CfgManActions, where merged.bin is the
stock CONFIG.BIN with the addon merged in by `config merge` (the same
ParamClass::Update the game uses for addons).

Usage: python -I check_moves.py chupa_dump.cpp mc_dump.cpp manact_dump.cpp [MovesClass]
(MovesClass defaults to the last root class with a base, e.g. CfgMovesChupa;
pass CfgMovesMC to check the stock set.)

What it replays (engine file:line in NOTES.md):
- ParamClass::Find: own entries, then the base chain, then the parent.
- Base lookup at merge time: from the parent scope with the class itself
  already inserted, so `class X : X` points at itself.
- MotionType::Load: move ids = States' own entries; edges from
  Interpolations, transitions, connectFrom/To, interpolateWith/To/From,
  in that order, a later edge replacing an earlier one; cost stored as
  char(cost * 50).
- MoveInfo / ActionMap keys that must resolve.
- The AI stance rule: a map whose upDegree differs from the wanted stance
  issues the stance action; the target must carry the wanted upDegree, or
  the AI loops (the stock prone-turn flicker).
- Movement actions of a map must stay in its own upDegree.
"""
import re
import sys


class Cls:
    def __init__(self, name, base_name, parent):
        self.name = name
        self.base_name = base_name
        self.parent = parent
        self.base = None
        self.entries = {}  # lower name -> value (Cls, str, float, list)
        self.order = []

    def own(self, key):
        return self.entries.get(key.lower())

    def find(self, key, depth=0):
        if depth > 200:
            raise RuntimeError('lookup cycle at %s (%s)' % (self.path(), key))
        v = self.own(key)
        if v is not None:
            return v
        if self.base is not None:
            return self.base.find(key, depth + 1)
        if self.parent is not None:
            return self.parent.find(key, depth + 1)
        return None

    def path(self):
        p, c = [], self
        while c is not None and c.name:
            p.append(c.name)
            c = c.parent
        return ' >> '.join(reversed(p))


TOKEN = re.compile(r'"(?:[^"]|"")*"|-?[A-Za-z0-9_.]+(?:[eE][-+][0-9]+)?|\[\]|[{}=:;,]')


def tokens(text):
    for m in TOKEN.finditer(text):
        yield m.group(0)


def value(tok):
    if tok.startswith('"'):
        return tok[1:-1].replace('""', '"')
    try:
        return float(tok)
    except ValueError:
        return tok


def parse_into(root, text):
    toks = list(tokens(text))
    i = 0
    stack = [root]
    while i < len(toks):
        t = toks[i]
        if t == 'class':
            name = toks[i + 1]
            i += 2
            base = None
            if toks[i] == ':':
                base = toks[i + 1]
                i += 2
            assert toks[i] == '{', (name, toks[i])
            i += 1
            c = Cls(name, base, stack[-1])
            stack[-1].entries[name.lower()] = c
            stack[-1].order.append(name)
            stack.append(c)
        elif t == '}':
            stack.pop()
            i += 1
            while i < len(toks) and toks[i] == ';':
                i += 1
        elif t == ';':
            i += 1
        else:
            key = t
            i += 1
            if toks[i] == '[]':
                i += 2  # [] =
                assert toks[i] == '{'
                i += 1
                arr = []
                while toks[i] != '}':
                    if toks[i] != ',':
                        arr.append(value(toks[i]))
                    i += 1
                i += 1
                stack[-1].entries[key.lower()] = arr
            else:
                assert toks[i] == '=', (key, toks[i])
                stack[-1].entries[key.lower()] = value(toks[i + 1])
                i += 2
            stack[-1].order.append(key)


def link_bases(c, problems):
    for name in c.order:
        e = c.own(name)
        if isinstance(e, Cls):
            if e.base_name:
                # Merge-time lookup: from the parent scope, the class itself
                # already inserted there.
                b = c.find(e.base_name)
                if b is e:
                    problems.append('SELF BASE: %s : %s' % (e.path(), e.base_name))
                elif not isinstance(b, Cls):
                    problems.append('MISSING BASE: %s : %s' % (e.path(), e.base_name))
                else:
                    e.base = b
            link_bases(e, problems)


MOVEINFO_KEYS = ['file', 'preload', 'actions', 'disableWeapons', 'disableWeaponsLong', 'enableOptics',
                 'showWeaponAim', 'enableMissile', 'enableBinocular', 'showItemInHand', 'showItemInRightHand',
                 'showHandGun', 'onLandBeg', 'onLandEnd', 'onLadder', 'speed', 'duty', 'soundEnabled',
                 'soundOverride', 'soundEdge1', 'soundEdge2', 'relSpeedMin', 'relSpeedMax', 'aiming', 'legs',
                 'head', 'equivalentTo', 'variantAfter', 'interpolationSpeed', 'interpolationRestart',
                 'limitGunMovement', 'terminal', 'aimPrecision', 'visibleSize', 'variantsPlayer', 'variantsAI',
                 'looped', 'connectFrom', 'connectTo', 'interpolateWith', 'interpolateTo', 'interpolateFrom',
                 'connectAs']
ACTIONS = ('Stop StopRelaxed TurnL TurnR TurnLRelaxed TurnRRelaxed ReloadMagazine ReloadMGun ReloadAT '
           'ReloadMortar ThrowGrenade WalkF WalkLF WalkRF WalkL WalkR WalkLB WalkRB WalkB SlowF SlowLF SlowRF '
           'SlowL SlowR SlowLB SlowRB SlowB FastF FastLF FastRF FastL FastR FastLB FastRB FastB Down Up Lying '
           'Stand Combat Crouch Civil CivilLying FireNotPossible Die WeaponOn WeaponOff Default JumpOff '
           'StrokeFist StrokeGun SitDown Salute BinocOn BinocOff PutDown Medic Treated LadderOnDown LadderOnUp '
           'LadderOff LadderOffTop LadderOffBottom GetInCar GetOutCar GetInTank GetOutTank TakeFlag '
           'HandGunOn').split()
# The AI only ever asks these of a map while moving (SoldierOldAI.cpp:2167-2244).
MOVEMENT = ['Stop', 'Default', 'TurnL', 'TurnR', 'WalkF', 'SlowF', 'FastF', 'WalkB', 'SlowB', 'FastB']
# Wanted stance -> stance action for an unarmed man (SoldierOldAI.cpp:2071-2165).
STANCE_ACTION = {3: 'CivilLying', 6: 'Crouch', 11: 'Civil'}
POS_BY_NAME = {'manposdead': 0, 'manposweapon': 1, 'manposbinoclying': 2, 'manposlyingnoweapon': 3,
               'manposlying': 4, 'manposhandgunlying': 5, 'manposcrouch': 6, 'manposhandguncrouch': 7,
               'manposcombat': 8, 'manposhandgunstand': 9, 'manposstand': 10, 'manposnoweapon': 11,
               'manposbinoc': 12, 'manposbinocstand': 13}
POS_NAMES = {0: 'dead', 3: 'lyingNoWeapon', 6: 'crouch', 8: 'combat', 10: 'stand', 11: 'noWeapon'}


def main(chupa_path, mc_path, manact_path, moves_name=None):
    root = Cls('', None, None)
    for p in (manact_path, mc_path, chupa_path):
        parse_into(root, open(p, encoding='utf-8', errors='replace').read())
    problems = []
    link_bases(root, problems)
    if moves_name:
        moves = root.own(moves_name)
    else:
        moves = [root.own(n) for n in root.order if isinstance(root.own(n), Cls) and root.own(n).base_name][-1]
    print('moves class:', moves.path(), 'skeleton name =', moves.name)
    states = moves.find('States')
    actions = moves.find('Actions')
    ids = [n for n in states.order if isinstance(states.own(n), Cls)]
    idset = {n.lower(): n for n in ids}
    print('states (move ids):', len(ids))

    # Keys.
    for n in ids:
        s = states.own(n)
        for k in MOVEINFO_KEYS:
            if s.find(k) is None:
                problems.append('MISSING KEY %s >> %s' % (n, k))
    maps = {}
    for n in ids:
        an = states.own(n).find('actions')
        m = actions.find(an) if isinstance(an, str) else None
        if not isinstance(m, Cls):
            problems.append('BAD actions %s -> %s' % (n, an))
            continue
        maps[n] = m
    if not isinstance(actions.own('NoActions'), Cls):
        problems.append('Actions has no NoActions class')
    used_maps = {m.name: m for m in maps.values()}
    used_maps['NoActions'] = actions.own('NoActions')
    for mn, m in used_maps.items():
        for k in ['upDegree', 'turnSpeed', 'limitFast'] + ACTIONS:
            v = m.find(k)
            if v is None:
                problems.append('MISSING ACTION KEY %s >> %s' % (mn, k))
            elif k in ACTIONS and v != '' and str(v).lower() not in idset:
                problems.append('ACTION TO UNKNOWN MOVE %s.%s = %s' % (mn, k, v))

    # Edges, in MotionType::Load order.
    edges = {}

    def add(a, b, kind, cost, where):
        if a.lower() not in idset or b.lower() not in idset:
            problems.append('BAD MOVE in %s: %s -> %s' % (where, a, b))
            return
        ic = int(round(float(cost) * 50))
        if ic > 127 or ic < 0:
            problems.append('COST OVERFLOW %s: %s -> %s cost %s (char %d)' % (where, a, b, cost, ic))
        edges[(idset[a.lower()], idset[b.lower()])] = (kind, ic)

    inter = moves.find('Interpolations')
    for gname in inter.order:
        g = inter.own(gname)
        for s in g[1:]:
            for r in g[1:]:
                if r != s:
                    add(r, s, 'ipol', g[0], 'Interpolations.' + gname)
    for key, kind in (('transitionsInterpolated', 'ipol'), ('transitionsSimple', 'simple')):
        arr = moves.find(key) or []
        for i in range(0, len(arr) - 2, 3):
            add(arr[i], arr[i + 1], kind, arr[i + 2], key)
    for n in ids:
        s = states.own(n)
        cf = s.find('connectFrom')
        for i in range(0, len(cf) - 1, 2):
            add(cf[i], n, 'simple', cf[i + 1], n + '.connectFrom')
        ct = s.find('connectTo')
        for i in range(0, len(ct) - 1, 2):
            add(n, ct[i], 'simple', ct[i + 1], n + '.connectTo')
        iw = s.find('interpolateWith')
        for i in range(0, len(iw) - 1, 2):
            add(n, iw[i], 'ipol', iw[i + 1], n + '.interpolateWith')
            add(iw[i], n, 'ipol', iw[i + 1], n + '.interpolateWith')
        it = s.find('interpolateTo')
        for i in range(0, len(it) - 1, 2):
            add(n, it[i], 'ipol', it[i + 1], n + '.interpolateTo')
        ifr = s.find('interpolateFrom')
        for i in range(0, len(ifr) - 1, 2):
            add(ifr[i], n, 'ipol', ifr[i + 1], n + '.interpolateFrom')
    print('edges:', len(edges))

    def path(a, b):
        # Dijkstra on int costs, as MotionType::FindPath.
        if (a, b) in edges:
            return [b]
        dist = {a: 0}
        prev = {}
        todo = set(ids)
        while todo:
            cur = min(todo, key=lambda x: dist.get(x, 1 << 30))
            if dist.get(cur, 1 << 30) >= 1 << 30:
                break
            todo.remove(cur)
            for (x, y), (_, c) in edges.items():
                if x == cur and dist[cur] + c < dist.get(y, 1 << 30):
                    dist[y] = dist[cur] + c
                    prev[y] = cur
        if b not in dist:
            return None
        out = [b]
        while out[0] != a and prev.get(out[0]) != a:
            out.insert(0, prev[out[0]])
        return out

    def up(state):
        v = maps[state].find('upDegree')
        return POS_BY_NAME[v.lower()] if isinstance(v, str) else int(v)

    # Stance rules.
    for n in ids:
        if n not in maps:
            continue
        m = maps[n]
        u = up(n)
        if u in (8, 10, -1, 0) and moves.name != 'CfgMovesMC':
            continue  # aliases, dying, dead
        if u not in (3, 6, 11):
            continue  # armed stances: an unarmed man never wants them
        for act in MOVEMENT:
            t = m.find(act)
            if t:
                t = idset[t.lower()]
                if up(t) != u:
                    problems.append('STANCE LEAK %s (%s): %s -> %s (%s)' % (n, POS_NAMES.get(u), act, t,
                                                                            POS_NAMES.get(up(t))))
        for want, act in STANCE_ACTION.items():
            if want == u:
                continue
            t = m.find(act)
            if not t:
                problems.append('NO STANCE ACTION %s.%s (wanted %s)' % (n, act, POS_NAMES[want]))
                continue
            t = idset[t.lower()]
            if up(t) != want:
                problems.append('STANCE LOOP %s: wanted %s, %s -> %s is %s' % (n, POS_NAMES[want], act, t,
                                                                              POS_NAMES.get(up(t))))
    # Spawn defaults.
    for deg in (10, 8):
        found = [mm for mm in used_maps.values()
                 if (POS_BY_NAME.get(str(mm.find('upDegree')).lower(), mm.find('upDegree'))) == deg]
        if not found:
            problems.append('NO MAP with upDegree %d (%s): spawn would have no move' % (deg, POS_NAMES[deg]))
        else:
            print('spawn default for %s: %s' % (POS_NAMES[deg], found[0].find('default')))
    # Every action target reachable from its state (skipped for big sets).
    for n in (ids if len(ids) < 100 else []):
        if n not in maps or up(n) in (8, 10, -1, 0):
            continue
        for act in ACTIONS:
            t = maps[n].find(act)
            if t:
                t = idset[t.lower()]
                if t != n and path(n, t) is None:
                    problems.append('NO PATH %s -> %s (%s)' % (n, t, act))
    # Looped consistency per file.
    loops = {}
    for n in ids:
        s = states.own(n)
        loops.setdefault(s.find('file'), set()).add(float(s.find('looped')))
    for f, v in loops.items():
        if len(v) > 1:
            problems.append('LOOPED MISMATCH on %s: %s' % (f, v))

    # Report a few routes.
    for a, b in [('ChupaFreeze', 'ChupaIdle'), ('ChupaGallop', 'ChupaPounce'), ('ChupaPounce', 'ChupaFeed'),
                 ('ChupaFeed', 'ChupaRecoil'), ('ChupaRecoil', 'ChupaGallop'), ('ChupaIdle', 'ChupaDead'),
                 ('ChupaCrawlF', 'ChupaDead'), ('ChupaFeed', 'ChupaIdle'), ('ChupaGallop', 'ChupaFreeze'),
                 ('ChupaRush', 'ChupaIdle'), ('ChupaIdle', 'ChupaFeed'), ('ChupaCrouch', 'ChupaFreeze')]:
        if a in idset.values() and b in idset.values():
            p = path(a, b)
            kinds = []
            prev = a
            for x in p or []:
                kinds.append('%s(%s)' % (x, edges[(prev, x)][0]))
                prev = x
            print('route %s -> %s: %s' % (a, b, ' '.join(kinds) if p else 'NONE'))

    print()
    if problems:
        print('%d problem(s):' % len(problems))
        for p in problems:
            print('  ' + p)
        return 1
    print('OK: no problems')
    return 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:5]))
