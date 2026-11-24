// ============================================================================
//  kj\fx\fins.sqf  -  [garagon] the wave arithmetic of the fins. Loaded once by
//  kj\fx\fins.sqs. Bands are numbered from the tail end (1) to the neck (n,
//  KJ_glowBands); a strength is 0 (unlit stone) .. 1 (clearly lit) .. 2 (white hot).
//  Tuning: the block at the top of fins.sqs.
// ============================================================================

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
KJG_fnHalo = {
    private ["_u", "_s", "_i", "_q", "_e", "_p", "_o", "_d", "_cs", "_sn", "_sz", "_col", "_a"];
    _u = _this select 0;
    _s = _this select 1;
    _d = getDir _u;
    _cs = cos _d;
    _sn = sin _d;
    _col = KJ_glowColor;
    _i = 0;
    while { (_i < (count _s)) and (_i < (count KJG_HALO)) } do {
        _q = _s select _i;
        if (_q > (KJG_HALO_LOOK select 3)) then {
            _e = KJG_HALO select _i;
            _p = kjPoint [_u, _e select 0];
            if ((count _p) == 3) then {
                _o = _e select 1;
                _p = [(_p select 0) + (_o select 0) * _cs + (_o select 1) * _sn, (_p select 1) - (_o select 0) * _sn + (_o select 1) * _cs, (_p select 2) + (_o select 2)];
                // (drop takes the height above the ground on this binary: the ground under his feet will do)
                _p set [2, (_p select 2) - ((getPosASL _u) select 2) + ((getPos _u) select 2)];
                _a = (KJG_HALO_LOOK select 2) * (_q - (KJG_HALO_LOOK select 3)) / (1 - (KJG_HALO_LOOK select 3));
                if (_a > (KJG_HALO_LOOK select 2)) then { _a = KJG_HALO_LOOK select 2 };
                _sz = (KJG_HALO_LOOK select 0) * (0.85 + random 0.3);
                drop ["\kjbeam\kjbeam_soft", "", "Billboard", 1, KJG_HALO_LOOK select 1, _p, [0, 0, 0.6], 0, 1.275, 1, 0, [_sz, _sz * 1.15], [[(_col select 0) * 0.8, (_col select 1) * 0.9, _col select 2, 0], [(_col select 0) * 0.8, (_col select 1) * 0.9, _col select 2, _a], [(_col select 0) * 0.8, (_col select 1) * 0.9, _col select 2, 0]], [0], 0, 0, "", ""]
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

// [unit, strengths, seconds, scale] call KJG_fnSend : every band to its strength (times scale)
KJG_fnSend = {
    private ["_i", "_s", "_m"];
    _s = _this select 1;
    _i = 0;
    _m = 0;
    while { _i < (count _s) } do {
        [_this select 0, _i + 1, (_s select _i) * (_this select 3), _this select 2] call KJ_fnBand;
        if (((_s select _i) * (_this select 3)) > _m) then { _m = (_s select _i) * (_this select 3) };
        _i = _i + 1
    };
    if (_m > KJ_finsPeak) then { KJ_finsPeak = _m };
    _m
};

KJG_fnsLoaded = true;
