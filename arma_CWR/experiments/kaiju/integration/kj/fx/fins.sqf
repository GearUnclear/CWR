// ============================================================================
//  kj\fx\fins.sqf  -  [garagon] the wave arithmetic of the fins. Loaded once by
//  kj\fx\fins.sqs. Bands are numbered from the tail end (1) to the neck (n,
//  KJ_glowBands); a strength is 0 (unlit stone) .. 1 (clearly lit) .. 2 (white hot).
//  Tuning: the block at the top of fins.sqs.
// ============================================================================

// strengths call KJG_fnMax : the strongest
KJG_fnMax = {
    private ["_m"];
    _m = 0;
    { if (_x > _m) then { _m = _x } } forEach _this;
    _m
};

// n call KJG_fnZeros : n zeros
KJG_fnZeros = {
    private ["_a", "_i"];
    _a = [];
    _i = 0;
    while { _i < _this } do { _a = _a + [0]; _i = _i + 1 };
    _a
};

// [strengths, front in bands (0 = at the tail end), peak, floor] call KJG_fnFront
// One wave front running from the tail to the neck: a band the front has reached is lit at the
// peak, fading over KJG_WAVE_TAIL bands behind the front to the floor the wave leaves behind it.
// A band the front has not reached is left as it is. The strengths array is changed in place
// (the larger of what it holds and what this wave gives).
KJG_fnFront = {
    private ["_s", "_f", "_pk", "_fl", "_i", "_d", "_v"];
    _s = _this select 0;
    _f = _this select 1;
    _pk = _this select 2;
    _fl = _this select 3;
    _i = 0;
    while { _i < (count _s) } do {
        _d = _f - _i;
        if (_d >= 0) then {
            // up to the peak over the band the front is crossing, then down to the floor over KJG_WAVE_TAIL bands
            _v = _fl;
            if (_d < (1 + KJG_WAVE_TAIL)) then { _v = _fl + (_pk - _fl) * (1 - (_d - 1) / KJG_WAVE_TAIL) };
            if (_d < 1) then { _v = _fl + (_pk - _fl) * _d };
            if (_v > (_s select _i)) then { _s set [_i, _v] }
        };
        _i = _i + 1
    };
    _s
};

// call KJG_fnWavePlan : the waves of this charge, [[start, share, peak, floor], ...] as KJG_WAVES.
// When the clips say when his chest heaves (the timing table's KJ_animGarWaves, seconds into
// DedBeamRise, which the brain plays as the charge begins) each wave starts on a heave and runs
// until just after the next one (the last until the thrust, KJ_animGarThrust); else KJG_WAVES.
KJG_fnWavePlan = {
    private ["_plan", "_c", "_n", "_i", "_s", "_e", "_w"];
    _plan = KJG_WAVES;
    if ((!(isNil "KJ_animGarWaves")) and (!(isNil "KJ_beamT_charge"))) then {
        _c = KJ_beamT_charge;
        _n = count KJ_animGarWaves;
        if ((_c > 0) and (_n > 0)) then {
            _plan = [];
            _i = 0;
            while { _i < _n } do {
                _s = (KJ_animGarWaves select _i) / _c;
                _e = (KJ_animGarWaves select _i) + 2;
                if (_i < (_n - 1)) then { _e = (KJ_animGarWaves select (_i + 1)) + 0.6 } else { if (!(isNil "KJ_animGarThrust")) then { _e = KJ_animGarThrust + 0.4 } };
                _w = KJG_WAVES select ((count KJG_WAVES) - 1);
                if (_i < (count KJG_WAVES)) then { _w = KJG_WAVES select _i };
                _plan = _plan + [[_s, (_e / _c) - _s, _w select 2, _w select 3]];
                _i = _i + 1
            }
        }
    };
    // [fix round] one last fast wave right before the ignition (KJG_LAST), in place of a flat hold:
    // it starts KJG_LAST select 0 seconds before the charge ends and runs tail to neck in select 1
    if ((!(isNil "KJG_LAST")) and (!(isNil "KJ_beamT_charge"))) then {
        _c = KJ_beamT_charge;
        if (_c > ((KJG_LAST select 0) + 0.5)) then {
            _plan = _plan + [[(_c - (KJG_LAST select 0)) / _c, (KJG_LAST select 1) / _c, KJG_LAST select 2, KJG_LAST select 3]]
        }
    };
    _plan
};

// [n, seconds since the cut-off, strength it began from] call KJG_fnCut : strengths. The breath is cut:
// every band falls fast (eased) to KJG_CUT select 1 within KJG_CUT select 0 seconds, then to stone over
// KJG_CUT select 2 seconds. Tail first by a hair, so it reads as the light draining forward.
KJG_fnCut = {
    private ["_s", "_n", "_t", "_f", "_i", "_v", "_u", "_lo"];
    _n = _this select 0;
    _f = _this select 2;
    _lo = KJG_CUT select 1;
    if (_lo > _f) then { _lo = _f };
    _s = [];
    _i = 0;
    while { _i < _n } do {
        _t = (_this select 1) - 0.04 * (_n - 1 - _i);
        if (_t < 0) then { _t = 0 };
        if (_t < (KJG_CUT select 0)) then {
            _u = _t / (KJG_CUT select 0);
            _u = 1 - (1 - _u) * (1 - _u);
            _v = _f + (_lo - _f) * _u
        } else {
            _v = _lo * (1 - (_t - (KJG_CUT select 0)) / (KJG_CUT select 2));
            if (_v < 0) then { _v = 0 }
        };
        _s = _s + [_v];
        _i = _i + 1
    };
    _s
};

// [unit, strengths] call KJG_fnHalo : a soft cold halo round the lit crest. One faint particle per lit
// band at the band's place (KJG_HALO: a memory point of the bone it rides on and a rest-pose offset from
// it, [right, forward, up] in his frame), alpha by the band's strength. The particles never write depth,
// so the body in front of them hides their lower half: only the glow above the crest shows.
// [fix round 2] KJG_HALO entries may also be [band (1 = tail end), memory point, offset, size share]: several
// on one band (the big shoulder fins), and the crown (band n, on hlava). The colour is KJG_HALO_COL (the
// saturated fin blue), the alpha follows the band's strength up to KJG_HALO_LOOK select 2 at strength 1 and
// over (the hot edge does not blot more).
KJG_fnHalo = {
    private ["_u", "_s", "_i", "_q", "_e", "_p", "_o", "_d", "_cs", "_sn", "_sz", "_col", "_a", "_b", "_pt", "_f", "_h"];
    _u = _this select 0;
    _s = _this select 1;
    _d = getDir _u;
    _cs = cos _d;
    _sn = sin _d;
    _col = KJ_glowColor;
    if (!(isNil "KJG_HALO_COL")) then { _col = KJG_HALO_COL };
    _h = ((getPos _u) select 2) - ((getPosASL _u) select 2);
    _i = 0;
    while { _i < (count KJG_HALO) } do {
        _e = KJG_HALO select _i;
        // the old form [point, offset] is band i + 1
        if ((count _e) >= 3) then { _b = (_e select 0) - 1; _pt = _e select 1; _o = _e select 2; _f = 1; if ((count _e) > 3) then { _f = _e select 3 } } else { _b = _i; _pt = _e select 0; _o = _e select 1; _f = 1 };
        _q = 0;
        if ((_b >= 0) and (_b < (count _s))) then { _q = _s select _b };
        if (_q > (KJG_HALO_LOOK select 3)) then {
            _p = kjPoint [_u, _pt];
            if ((count _p) == 3) then {
                _p = [(_p select 0) + (_o select 0) * _cs + (_o select 1) * _sn, (_p select 1) - (_o select 0) * _sn + (_o select 1) * _cs, (_p select 2) + (_o select 2) + _h];
                _a = (KJG_HALO_LOOK select 2) * (_q - (KJG_HALO_LOOK select 3)) / (1 - (KJG_HALO_LOOK select 3));
                if (_a > (KJG_HALO_LOOK select 2)) then { _a = KJG_HALO_LOOK select 2 };
                _sz = (KJG_HALO_LOOK select 0) * _f * (0.85 + random 0.3);
                drop ["\kjbeam\kjbeam_soft", "", "Billboard", 1, KJG_HALO_LOOK select 1, _p, [0, 0, 0.6], 0, 1.275, 1, 0, [_sz, _sz * 1.15], [(_col + [0]), (_col + [_a]), (_col + [0])], [0], 0, 0, "", ""]
            }
        };
        _i = _i + 1
    }
};

// [n, charge 0..1, wave plan] call KJG_fnCharge : [strengths, how many waves have started]. The charge
// of the breath: the plan's waves (KJG_fnWavePlan) from the tail to the neck, each starting at its
// share of the charge, running faster and peaking brighter than the one before, and leaving the
// fins brighter behind it.
KJG_fnCharge = {
    private ["_s", "_p", "_w", "_n", "_k"];
    _n = _this select 0;
    _p = _this select 1;
    _s = _n call KJG_fnZeros;
    _k = 0;
    {
        if (_p >= (_x select 0)) then {
            _k = _k + 1;
            _w = (_p - (_x select 0)) / (_x select 1) * (_n + 1 + KJG_WAVE_TAIL);
            [_s, _w, _x select 2, _x select 3] call KJG_fnFront
        }
    } forEach (_this select 2);
    [_s, _k]
};

// [n, seconds since the roar began] call KJG_fnRoar : strengths. One quick faint wave and nothing behind it.
KJG_fnRoar = {
    private ["_s", "_n", "_f"];
    _n = _this select 0;
    _s = _n call KJG_fnZeros;
    _f = (_this select 1) / (KJG_ROAR_WAVE select 0) * (_n + 1 + KJG_WAVE_TAIL);
    if (_f < (_n + 1 + KJG_WAVE_TAIL)) then { [_s, _f, KJG_ROAR_WAVE select 1, 0] call KJG_fnFront };
    _s
};

// [unit, strengths, seconds, scale] call KJG_fnSend : every band to its strength (times scale, never over 2,
// the engine's top)
KJG_fnSend = {
    private ["_i", "_s", "_m", "_v"];
    _s = _this select 1;
    _i = 0;
    _m = 0;
    while { _i < (count _s) } do {
        _v = (_s select _i) * (_this select 3);
        if (_v > 2) then { _v = 2 };
        [_this select 0, _i + 1, _v, _this select 2] call KJ_fnBand;
        if (_v > _m) then { _m = _v };
        _i = _i + 1
    };
    if (_m > KJ_finsPeak) then { KJ_finsPeak = _m };
    _m
};

// ======================= [fix round 2, 2026-11-26] THE THREE PULSES =======================
// Strengths below are in the units of the engine's look 5 (kjVersion 5): 0 stone, 1 the full saturated fin
// colour, 1 to 2 mixed toward the hot colour (the leading edge). On look 3 (kjVersion 4) they are sent times
// KJG_SCALE3 and capped at 2 (look 3 saturates the blue from 1.3 up instead of going hot).
//
// One pulse is a front running up the fins from the tail end (band 1) to the neck and the crown (band n, the
// head's crown spikes are in it): each band it reaches flares to the hot edge, falls to the full colour,
// then to an afterglow, and the afterglow dies (eased) so the fins are dark again before the next pulse:
// KJG_P_LEVEL [edge, body, afterglow, the floor between pulses], KJG_P_SHAPE [seconds to rise, edge hold,
// edge to body, body hold, body to afterglow, afterglow to the floor]. The last pulse keeps its afterglow and
// the fins build from it to KJG_P_BUILD at the ignition (he rears back and inhales over it).

// [seconds since the front reached the band, hold the afterglow (bool)] call KJG_fnPulseVal : strength
KJG_fnPulseVal = {
    private ["_t", "_v", "_sh", "_lv", "_u", "_a"];
    _t = _this select 0;
    _sh = KJG_P_SHAPE;
    _lv = KJG_P_LEVEL;
    _v = 0;
    if (_t >= 0) then {
        _a = _sh select 0;
        if (_t < _a) then { _v = (_lv select 0) * _t / _a } else {
            _t = _t - _a;
            if (_t < (_sh select 1)) then { _v = _lv select 0 } else {
                _t = _t - (_sh select 1);
                if (_t < (_sh select 2)) then { _u = _t / (_sh select 2); _v = (_lv select 0) + ((_lv select 1) - (_lv select 0)) * _u } else {
                    _t = _t - (_sh select 2);
                    if (_t < (_sh select 3)) then { _v = _lv select 1 } else {
                        _t = _t - (_sh select 3);
                        if (_t < (_sh select 4)) then { _u = _t / (_sh select 4); _v = (_lv select 1) + ((_lv select 2) - (_lv select 1)) * _u } else {
                            _t = _t - (_sh select 4);
                            if (_this select 1) then { _v = _lv select 2 } else {
                                _u = _t / (_sh select 5);
                                if (_u > 1) then { _u = 1 };
                                _v = (_lv select 3) + ((_lv select 2) - (_lv select 3)) * (1 - _u) * (1 - _u)
                            }
                        }
                    }
                }
            }
        }
    };
    _v
};

// call KJG_fnPulsePlan : [[start (mission time), seconds tail to crown, last (bool)], ...] for this charge.
// Clock: the start of the rise clip (KJ_beamRiseAt, set by kj\beam\fire.sqs when it sees the clip begin).
// Pulse starts: the chest heaves of the timing table (KJ_animGarWaves, the first three), else KJG_P_AT
// (shares of the charge). Travel: KJG_P_TRAVEL, faster each time.
KJG_fnPulsePlan = {
    private ["_plan", "_r", "_c", "_at", "_i", "_tr"];
    _plan = [];
    _r = time;
    if (!(isNil "KJ_beamRiseAt")) then { _r = KJ_beamRiseAt };
    _c = 6;
    if (!(isNil "KJ_beamT_charge")) then { _c = KJ_beamT_charge };
    _at = [];
    if (!(isNil "KJ_animGarWaves")) then { { if ((count _at) < 3) then { _at = _at + [_x] } } forEach KJ_animGarWaves };
    if ((count _at) < 3) then { _at = []; { _at = _at + [_x * _c] } forEach KJG_P_AT };
    _i = 0;
    while { _i < 3 } do {
        _tr = KJG_P_TRAVEL select _i;
        _plan = _plan + [[_r + (_at select _i), _tr, _i == 2]];
        _i = _i + 1
    };
    _plan
};

// [n, plan, now] call KJG_fnPulses : [strengths, pulses started]. Before the first pulse the fins are stone;
// after it at least the floor between pulses; after the last pulse's front the afterglow builds toward
// KJG_P_BUILD at the ignition (KJ_beamIgnAt).
KJG_fnPulses = {
    private ["_n", "_plan", "_now", "_s", "_k", "_i", "_reach", "_v", "_p", "_b", "_q", "_ig", "_end"];
    _n = _this select 0;
    _plan = _this select 1;
    _now = _this select 2;
    _s = _n call KJG_fnZeros;
    _k = 0;
    {
        _p = _x;
        if (_now >= (_p select 0)) then {
            _k = _k + 1;
            _i = 0;
            while { _i < _n } do {
                _reach = (_p select 0) + (_p select 1) * _i / (_n - 1);
                _v = [_now - _reach, _p select 2] call KJG_fnPulseVal;
                if ((_v < (KJG_P_LEVEL select 3)) and (_now > (_p select 0))) then { _v = KJG_P_LEVEL select 3 };
                // the last pulse: past the front its afterglow builds toward the ignition
                if ((_p select 2) and (_now > _reach)) then {
                    _end = _reach + (KJG_P_SHAPE select 0) + (KJG_P_SHAPE select 1) + (KJG_P_SHAPE select 2) + (KJG_P_SHAPE select 3) + (KJG_P_SHAPE select 4);
                    _ig = _end + 0.5;
                    if (!(isNil "KJ_beamIgnAt")) then { _ig = KJ_beamIgnAt };
                    if ((_now > _end) and (_ig > _end)) then {
                        _q = (_now - _end) / (_ig - _end);
                        if (_q > 1) then { _q = 1 };
                        _b = (KJG_P_LEVEL select 2) + (KJG_P_BUILD - (KJG_P_LEVEL select 2)) * _q * _q;
                        if (_b > _v) then { _v = _b }
                    }
                };
                if (_v > (_s select _i)) then { _s set [_i, _v] };
                _i = _i + 1
            }
        }
    } forEach _plan;
    [_s, _k]
};

// [n, seconds since the ignition] call KJG_fnBurn2 : strengths while the breath burns. The ignition flash
// (KJG_IGN [strength, hold, fall]) on every band at once, then the burn (KJG_BURN [level, flicker]) with each
// band flickering on its own, and every KJG_RIPPLE [period, seconds tail to crown, extra] a soft ripple
// running up the fins, so the lit spine never sits flat.
KJG_fnBurn2 = {
    private ["_n", "_t", "_s", "_i", "_v", "_f", "_r", "_d"];
    _n = _this select 0;
    _t = _this select 1;
    _s = [];
    _i = 0;
    while { _i < _n } do {
        _v = (KJG_BURN select 0) + (KJG_BURN select 1) * (sin (360 * 2.3 * _t + 97 * _i)) * (0.6 + random 0.4);
        // the ripple: the crest of a slow wave passing up the spine
        _r = (_t mod (KJG_RIPPLE select 0)) - (KJG_RIPPLE select 1) * _i / (_n - 1);
        if ((_r >= 0) and (_r < 0.45)) then { _v = _v + (KJG_RIPPLE select 2) * (sin (400 * _r)) };
        // the ignition flash, on top
        _f = KJG_IGN select 0;
        if (_t > (KJG_IGN select 1)) then { _d = (_t - (KJG_IGN select 1)) / (KJG_IGN select 2); if (_d > 1) then { _d = 1 }; _f = (KJG_IGN select 0) + (_v - (KJG_IGN select 0)) * _d };
        if (_f > _v) then { _v = _f };
        _s = _s + [_v];
        _i = _i + 1
    };
    _s
};

// [n, seconds since the dim began, strength it began from] call KJG_fnClose : the closing beat after the
// breath and the victory roar. The fins dim slowly from their afterglow to stone over KJG_CLOSE select 0
// seconds (eased), with one last weak pulse running up them KJG_CLOSE select 1 seconds in (seconds tail to
// crown KJG_CLOSE select 2, its strength over the dimming glow KJG_CLOSE select 3).
KJG_fnClose = {
    private ["_n", "_t", "_f", "_s", "_i", "_u", "_v", "_d"];
    _n = _this select 0;
    _t = _this select 1;
    _f = _this select 2;
    _s = [];
    _i = 0;
    while { _i < _n } do {
        _u = _t / (KJG_CLOSE select 0);
        if (_u > 1) then { _u = 1 };
        // (it keeps most of its light for the first half, then goes: a slow dim the eye can follow)
        _v = _f * (1 - _u * _u * _u);
        _d = _t - (KJG_CLOSE select 1) - (KJG_CLOSE select 2) * _i / (_n - 1);
        if ((_d >= 0) and (_d < 1.2)) then { _v = _v + (KJG_CLOSE select 3) * (sin (150 * _d)) * (1 - _d / 1.2) };
        if (_v < 0) then { _v = 0 };
        _s = _s + [_v];
        _i = _i + 1
    };
    _s
};

KJG_fnsLoaded = true;
