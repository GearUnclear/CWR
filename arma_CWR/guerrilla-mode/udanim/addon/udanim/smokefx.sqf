comment "udanim: the cigarette of a smoking man, drawn with particles (there is no cigarette model and the hand has no finger bones). Loaded by udanim.sqf. unit call udSmokeFx starts it (udSmokeStart does that for you); it ends by itself when the man leaves the smoke moves.";
comment "Every frame: a row of sixteen small white specks from the filter end to the lit end, an ember speck at the tip (bigger and brighter through the drag), a thin wisp off the tip; one thin grey breath of smoke out of the mouth after each drag (small faint puffs that spread; kept dull on purpose so it never reads as a glowing ball at night); on the way out the butt is flicked away. The points come from smoke_tab.sqf (the same rig that made the clips), in the man's own frame.";
comment "Optional: UDANIM_EMBER_HOOK = { ... } is called every frame with [unit, ember position, hot (0 or 1)], for a light on the ember.";

udSmokeRow = { private ["_r"]; _r = []; { if ((_x select 0) == _this) then { _r = _x } } forEach UDSMOKE_TAB; _r };

udSmokePt = {
    private ["_a", "_k", "_n", "_i", "_f", "_p", "_q"];
    _a = _this select 0; _k = _this select 1; _n = count _a;
    if (_k < 0) then { _k = 0 };
    if (_k > (_n - 1)) then { _k = _n - 1 };
    _i = _k - (_k mod 1); _f = _k - _i;
    _p = _a select _i; _q = _p;
    if (_i < (_n - 1)) then { _q = _a select (_i + 1) };
    [(_p select 0) + ((_q select 0) - (_p select 0)) * _f, (_p select 1) + ((_q select 1) - (_p select 1)) * _f, (_p select 2) + ((_q select 2) - (_p select 2)) * _f]
};

comment "A point of the man's own frame [right, forward, up] as a drop position. drop and getPos measure height from the ground under the point itself, not under the man, so on a slope a hand held out in front of him is over higher or lower ground than his feet: without the correction the cigarette sat up to a hand-width off the hand on sloping ground and moved against it as the hand moved (seen by a trailer crew). UDSMOKE_G is the ground's rise per metre east and north under the man, set by udSmokeDraw from udSmokeSlope before any point is worked out.";
UDSMOKE_G = [0, 0];
UDSMOKE_PROBE = objNull;
UDSMOKE_LEVEL = false;
udSmokeWorld = {
    private ["_u", "_h", "_d", "_p", "_x", "_y"];
    _u = _this select 0; _h = _this select 1; _d = getDir _u; _p = getPos _u;
    _x = (_h select 0) * (cos _d) + (_h select 1) * (sin _d);
    _y = (_h select 1) * (cos _d) - (_h select 0) * (sin _d);
    [(_p select 0) + _x, (_p select 1) + _y, (_p select 2) + (_h select 2) - (UDSMOKE_G select 0) * _x - (UDSMOKE_G select 1) * _y]
};

comment "unit call udSmokeSlope: [rise per metre east, rise per metre north] of the ground under him, read with one hidden helper object set down half a metre to each side (there is no command for the ground height at a point). UDSMOKE_LEVEL = true turns the correction off.";
udSmokeSlope = {
    private ["_p", "_a", "_b", "_c", "_d"];
    if (isNull UDSMOKE_PROBE) then { UDSMOKE_PROBE = "HeliHEmpty" createVehicle [0, 0, 0] };
    _p = getPos _this;
    UDSMOKE_PROBE setPos [(_p select 0) + 0.5, _p select 1, 0]; _a = (getPosASL UDSMOKE_PROBE) select 2;
    UDSMOKE_PROBE setPos [(_p select 0) - 0.5, _p select 1, 0]; _b = (getPosASL UDSMOKE_PROBE) select 2;
    UDSMOKE_PROBE setPos [_p select 0, (_p select 1) + 0.5, 0]; _c = (getPosASL UDSMOKE_PROBE) select 2;
    UDSMOKE_PROBE setPos [_p select 0, (_p select 1) - 0.5, 0]; _d = (getPosASL UDSMOKE_PROBE) select 2;
    if (UDSMOKE_LEVEL) then { [0, 0] } else { [_a - _b, _c - _d] }
};

udSmokeSpeck = {
    drop ["cl_basic", "", "Billboard", 1, _this select 3, _this select 0, [0, 0, 0], 0, 1.275, 1, 0, [_this select 1], [_this select 2], [0], 0, 0, "", ""];
};

comment "How bright the smoke is drawn: full by day, dull at dusk and at night, so it never reads as a glowing ball in the dark. Worked out from the hour once per cigarette.";
udSmokeDay = {
    private ["_h", "_k"];
    _h = daytime - 12; if (_h < 0) then { _h = 0 - _h };
    _k = (8.2 - _h) / 1.6;
    if (_k > 1) then { _k = 1 }; if (_k < 0) then { _k = 0 };
    0.4 + 0.6 * _k
};

comment "[unit, move, seconds since the move began, frame seconds, state] call udSmokeDraw. state = [next wisp time, puffs left, next puff time, butt gone, brightness, next slope check, ground slope]. A table row is [move, seconds, samples a second, filter ends, lit ends, mouth points, face directions, ember hot from, ember hot to, breath out at, loops].";
udSmokeDraw = {
    private ["_u", "_m", "_t", "_life", "_st", "_row", "_k", "_f", "_e", "_mo", "_di", "_hot", "_i", "_s", "_c", "_d", "_v", "_show", "_g", "_a", "_n"];
    _u = _this select 0; _m = _this select 1; _t = _this select 2; _life = _this select 3; _st = _this select 4;
    _row = _m call udSmokeRow;
    if ((count _st) < 7) then { _st set [5, 0]; _st set [6, [0, 0]] };
    if (time > (_st select 5)) then { _st set [6, _u call udSmokeSlope]; _st set [5, time + 1] };
    UDSMOKE_G = _st select 6;
    if ((count _row) > 0) then {
        if (_row select 10) then { _t = _t mod (_row select 1) };
        _k = _t * (_row select 2);
        _f = [_u, [_row select 3, _k] call udSmokePt] call udSmokeWorld;
        _e = [_u, [_row select 4, _k] call udSmokePt] call udSmokeWorld;
        _g = _st select 4;
        _show = true;
        if ((!(_row select 10)) && (_m != "udsmokeout") && (_t < 0.35)) then { _show = false };
        if (_m == "udsmokeout") then {
            if (_t > 0.4) then {
                _show = false;
                if (!(_st select 3)) then {
                    _st set [3, true];
                    _d = getDir _u;
                    drop ["cl_basic", "", "Billboard", 1, 0.55, _e, [1.6 * (sin (_d - 70)), 1.6 * (cos (_d - 70)), 0.5], 0, 6, 1, 0, [0.008, 0.006], [[1, 0.45, 0.12, 1], [1, 0.4, 0.1, 0.6]], [0], 0, 0, "", ""];
                };
            };
        };
        if (_show) then {
            _hot = 0;
            if ((_t > (_row select 7)) && (_t < (_row select 8))) then { _hot = 1 };
            _i = 0;
            while { _i < 24 } do {
                _s = _i / 24.5;
                [[(_f select 0) + ((_e select 0) - (_f select 0)) * _s, (_f select 1) + ((_e select 1) - (_f select 1)) * _s, (_f select 2) + ((_e select 2) - (_f select 2)) * _s], 0.0075, [0.96 * _g, 0.96 * _g, 0.93 * _g, 1], _life] call udSmokeSpeck;
                _i = _i + 1;
            };
            if (_hot > 0) then { [_e, 0.016, [1, 0.62, 0.22, 1], _life] call udSmokeSpeck } else { [_e, 0.011, [1, 0.42, 0.1, 1], _life] call udSmokeSpeck };
            if (!(isNil "UDANIM_EMBER_HOOK")) then { [_u, _e, _hot] call UDANIM_EMBER_HOOK };
            if (time > (_st select 0)) then {
                _st set [0, time + 0.06];
                _c = 0.9 * _g;
                drop ["cl_basic", "", "Billboard", 1, 2.2, [_e select 0, _e select 1, (_e select 2) + 0.015], [((random 1) - 0.5) * 0.04, ((random 1) - 0.5) * 0.04, 0.2], 0.3, 1.25, 1, 0.3, [0.01, 0.035, 0.08], [[_c, _c, _c, 0.0], [_c, _c, _c, 0.1], [_c, _c, _c, 0.04], [_c, _c, _c, 0]], [0], 0.4, 0.05, "", ""];
            };
        };
        comment "the breath out: a stream of small soft puffs from the lips for about 0.55 s, close enough together to read as one plume and not as separate balls. Each is visible from the lips on (a puff that fades in is only seen a hand away from the face) and leaves along the way the face points and a little upward, slows, spreads and thins. It weighs what the air weighs, so it hangs and drifts and does not shoot up over his head. Low drag against the air (rubbing 0.12) so a breeze does not carry it back over his shoulder at once.";
        _a = _row select 9;
        if ((_a > 0) && (_t > _a) && (_t < (_a + 0.2)) && ((_st select 1) == 0) && (time > (_st select 2))) then { _st set [1, 16] };
        if (((_st select 1) > 0) && (time > (_st select 2))) then {
            _mo = [_u, [_row select 5, _k] call udSmokePt] call udSmokeWorld;
            _di = [_row select 6, _k] call udSmokePt;
            _d = getDir _u;
            _n = _st select 1;
            _v = 0.18 + 0.012 * _n;
            _c = [(_di select 0) * (cos _d) + (_di select 1) * (sin _d), (_di select 1) * (cos _d) - (_di select 0) * (sin _d)];
            _s = 0.95 * _g;
            drop ["cl_basic", "", "Billboard", 1, 1.4, [(_mo select 0) + 0.05 * (_c select 0), (_mo select 1) + 0.05 * (_c select 1), (_mo select 2) - 0.02], [_v * (_c select 0) + (random 0.12) - 0.06, _v * (_c select 1) + (random 0.12) - 0.06, 0.02 + random 0.06], 0.3, 1.277, 1, 0.1, [0.04, 0.09, 0.15, 0.2], [[_s, _s, _s, 0.36], [_s, _s, _s, 0.26], [_s, _s, _s, 0.1], [_s, _s, _s, 0]], [0], 0.4, 0.06, "", ""];
            _st set [1, _n - 1];
            _st set [2, time + 0.034];
            if (_n == 1) then { _st set [2, time + 1.5] };
        };
    };
};

udSmokeFx = { [_this] exec "\udanim\smokefx.sqs" };
