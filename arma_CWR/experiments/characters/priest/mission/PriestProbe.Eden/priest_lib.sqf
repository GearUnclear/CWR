// priest_lib.sqf: helpers for the priest tests. Written by tests/gen_priest_tests.py (priestlib.py); edit that.
// call compile preprocessFile "priest_lib.sqf" from a test statement.
PL_VERSION = 1;
PL_REF = [0, 0, 0];
// [x, y] call plGnd -> the terrain height (kjGround)
plGnd = { (kjGround [_this select 0, _this select 1]) select 0 };
// [pos, heading, forward, right] call plOff -> [x, y, 0]
plOff = { private ["_p", "_h", "_f", "_r"]; _p = _this select 0; _h = _this select 1; _f = _this select 2; _r = _this select 3; [(_p select 0) + _f * (sin _h) + _r * (cos _h), (_p select 1) + _f * (cos _h) - _r * (sin _h), 0] };
// [unit, tag, [memory points]] call plFrame -> logs one PF line (see priestlib.py)
plFrame = {
    private ["_u", "_s", "_q", "_p", "_x0", "_y0", "_z0"];
    _u = _this select 0; _s = ""; _x0 = PL_REF select 0; _y0 = PL_REF select 1; _z0 = PL_REF select 2;
    {
        _q = kjPoint [_u, _x];
        if ((count _q) == 3) then {
            _s = _s + format ["%1=%2,%3,%4,%5;", _x, (_q select 0) - _x0, (_q select 1) - _y0, (_q select 2) - _z0,
                ([_q select 0, _q select 1] call plGnd) - _z0];
        } else {
            _s = _s + format ["%1=none;", _x];
        };
    } forEach (_this select 2);
    _p = getPosASL _u;
    _s = _s + format ["origin=%1,%2,%3,%4;", (_p select 0) - _x0, (_p select 1) - _y0, (_p select 2) - _z0, ([_p select 0, _p select 1] call plGnd) - _z0];
    logInfo format ["PF|%1|%2|%3|%4|%5,%6,%7|%8|%9", _this select 1, triFrameCount, time, getMove _u,
        (_p select 0) - _x0, (_p select 1) - _y0, (_p select 2) - _z0, getDir _u, _s];
};
// [unit, tag, [points], frames] call plFrames -> one PF line per simulated frame (triSimFrames 1 between)
plFrames = {
    private ["_n"];
    _n = 0;
    while { _n < (_this select 3) } do { [_this select 0, _this select 1, _this select 2] call plFrame; triSimFrames 1; _n = _n + 1 };
};
// [unit, [points]] call plHave -> "name:1;name:0;..." which memory points the unit's model has
plHave = { private ["_s", "_k", "_u"]; _s = ""; _u = _this select 0; { _k = 0; if ((count (kjPoint [_u, _x])) == 3) then { _k = 1 }; _s = _s + format ["%1:%2;", _x, _k] } forEach (_this select 1); _s };
// [eye ASL, target ASL] call plView -> a triSetView array
plView = { private ["_e", "_t"]; _e = _this select 0; _t = _this select 1; [_e select 0, _e select 2, _e select 1, (_t select 0) - (_e select 0), (_t select 2) - (_e select 2), (_t select 1) - (_e select 1)] };
// [object, distance, bearing from the object to the eye, eye height over the OBJECT's feet, aim height] call plViewOn
// -> a triSetView array (eye height measured from the object's ground, so a camera uphill of him stays at his chest)
plViewOn = {
    private ["_o", "_p", "_d", "_b", "_e", "_g"];
    _o = _this select 0; _p = getPosASL _o; _d = _this select 1; _b = _this select 2; _g = [_p select 0, _p select 1] call plGnd;
    _e = [(_p select 0) + _d * (sin _b), (_p select 1) + _d * (cos _b), _g + (_this select 3)];
    if ((_e select 2) < (([_e select 0, _e select 1] call plGnd) + 0.25)) then { _e set [2, ([_e select 0, _e select 1] call plGnd) + 0.25] };
    [_e, [_p select 0, _p select 1, _g + (_this select 4)]] call plView
};
// [object, distance, bearing to the eye, eye height over his feet, pitch deg (negative = down), fov] call plCamOn
// -> puts PL_CAM there looking along the bearing back at him with that pitch (aim point 60 m out), commits at once
plCamOn = {
    private ["_o", "_p", "_d", "_b", "_g", "_e", "_h", "_t"];
    _o = _this select 0; _p = getPosASL _o; _d = _this select 1; _b = _this select 2; _g = [_p select 0, _p select 1] call plGnd;
    _e = [(_p select 0) + _d * (sin _b), (_p select 1) + _d * (cos _b), _g + (_this select 3)];
    if ((_e select 2) < (([_e select 0, _e select 1] call plGnd) + 0.25)) then { _e set [2, ([_e select 0, _e select 1] call plGnd) + 0.25] };
    _h = ((_p select 0) - (_e select 0)) atan2 ((_p select 1) - (_e select 1));
    _t = [(_e select 0) + 60 * (sin _h), (_e select 1) + 60 * (cos _h), (_e select 2) + 60 * (tan (_this select 4))];
    PL_CAM camSetPos [_e select 0, _e select 1, (_e select 2) - ([_e select 0, _e select 1] call plGnd)];
    PL_CAM camSetTarget [_t select 0, _t select 1, (_t select 2) - ([_t select 0, _t select 1] call plGnd)];
    PL_CAM camSetFov (_this select 5);
    PL_CAM camCommit 0;
    logInfo format ["PRIEST cam eye %1 heading %2 pitch %3 fov %4 eyeOverFeet %5 eyeOverGround %6", _e, _h, _this select 4, _this select 5, _this select 3, (_e select 2) - ([_e select 0, _e select 1] call plGnd)];
    [_e, _t]
};
// unit call plAnimLog -> logs PA lines on every AnimChanged
plAnimLog = { _this addEventHandler ["AnimChanged", { logInfo format ["PA|%1|%2|%3|%4", time, triFrameCount, _this select 0, _this select 1] }] };
// [tag, x0, y0, step, nx, ny] call plGrid -> one PG line per row of kjGround heights (absolute ASL):
// PG|tag|x0,y,step,nx|z,z,z,...
plGrid = {
    private ["_s", "_i", "_j", "_x0", "_y0", "_st"];
    _x0 = _this select 1; _y0 = _this select 2; _st = _this select 3; _j = 0;
    while { _j < (_this select 5) } do {
        _i = 0; _s = "";
        while { _i < (_this select 4) } do { _s = _s + format ["%1,", [_x0 + _i * _st, _y0 + _j * _st] call plGnd]; _i = _i + 1 };
        logInfo format ["PG|%1|%2,%3,%4,%5|%6", _this select 0, _x0, _y0 + _j * _st, _st, _this select 4, _s];
        _j = _j + 1;
    };
};
// [tag, [x, y], radius] call plNear -> one PO line per object within radius (roads and plants included)
plNear = {
    private ["_p", "_q"];
    _p = _this select 1;
    { _q = getPosASL _x; logInfo format ["PO|%1|%2|%3|%4,%5,%6|%7", _this select 0, typeOf _x, _x, _q select 0, _q select 1, _q select 2, [(_q select 0), (_q select 1), 0] distance [_p select 0, _p select 1, 0]] } forEach (nearestObjects [[_p select 0, _p select 1, 0], [], _this select 2]);
};
// [unit, move] call PL_DO -> issue one priest move (redefined by a test: playMove, switchMove or the pbo API)
PL_DO = { (_this select 0) playMove (_this select 1) };
