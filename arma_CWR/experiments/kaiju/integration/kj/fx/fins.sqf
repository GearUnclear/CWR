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
    _plan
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
