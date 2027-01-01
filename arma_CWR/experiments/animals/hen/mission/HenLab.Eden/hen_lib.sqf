// hen_lib.sqf: helpers for the hen tests. Written by tests/gen_hen_tests.py (henlib.py); edit that.
// call compile preprocessFile "hen_lib.sqf" from a test statement.
HL_VERSION = 5;
HL_REF = [0, 0, 0];
hlProbe = "HeliHEmpty" createVehicle [0, 0, 0];
// [x, y] call hlGnd -> the terrain height (kjGround)
hlGnd = { (kjGround [_this select 0, _this select 1]) select 0 };
// [x, y] call hlRoadZ -> the ASL height an object set at [x, y, 0] gets (the road surface on a road)
hlRoadZ = { hlProbe setPos [_this select 0, _this select 1, 0]; (getPosASL hlProbe) select 2 };
// [pos, heading, forward, right] call hlOff -> [x, y, 0]
hlOff = { private ["_p", "_h", "_f", "_r"]; _p = _this select 0; _h = _this select 1; _f = _this select 2; _r = _this select 3; [(_p select 0) + _f * (sin _h) + _r * (cos _h), (_p select 1) + _f * (cos _h) - _r * (sin _h), 0] };
// [unit, tag, [memory points]] call hlFrame -> logs one HF line (see henlib.py)
hlFrame = {
    private ["_u", "_s", "_q", "_p", "_x0", "_y0", "_z0"];
    _u = _this select 0; _s = ""; _x0 = HL_REF select 0; _y0 = HL_REF select 1; _z0 = HL_REF select 2;
    {
        _q = kjPoint [_u, _x];
        if ((count _q) == 3) then {
            _s = _s + format ["%1=%2,%3,%4,%5,%6;", _x, (_q select 0) - _x0, (_q select 1) - _y0, (_q select 2) - _z0,
                ([_q select 0, _q select 1] call hlGnd) - _z0, ([_q select 0, _q select 1] call hlRoadZ) - _z0];
        } else {
            _s = _s + format ["%1=none;", _x];
        };
    } forEach (_this select 2);
    _p = getPosASL _u;
    logInfo format ["HF|%1|%2|%3|%4|%5,%6,%7|%8|%9", _this select 1, triFrameCount, time, getMove _u,
        (_p select 0) - _x0, (_p select 1) - _y0, (_p select 2) - _z0, getDir _u, _s];
};
// [object, tag] call hlObjFrame -> logs one HO line: HO|tag|frame|time|x,y,z (ASL minus HL_REF)|getPos z
hlObjFrame = {
    private ["_p"];
    _p = getPosASL (_this select 0);
    logInfo format ["HO|%1|%2|%3|%4,%5,%6|%7", _this select 1, triFrameCount, time, (_p select 0) - (HL_REF select 0),
        (_p select 1) - (HL_REF select 1), (_p select 2) - (HL_REF select 2), (getPos (_this select 0)) select 2];
};
// [unit, tag, [points], frames] call hlFrames -> one HF line per simulated frame (triSimFrames 1 between)
hlFrames = {
    private ["_n"];
    _n = 0;
    while { _n < (_this select 3) } do { [_this select 0, _this select 1, _this select 2] call hlFrame; triSimFrames 1; _n = _n + 1 };
};
// [eye ASL, target ASL] call hlView -> a triSetView array
hlView = { private ["_e", "_t"]; _e = _this select 0; _t = _this select 1; [_e select 0, _e select 2, _e select 1, (_t select 0) - (_e select 0), (_t select 2) - (_e select 2), (_t select 1) - (_e select 1)] };
// [object, distance, bearing from the object to the eye, eye height, aim height] call hlViewOn -> triSetView array
hlViewOn = {
    private ["_o", "_p", "_d", "_b", "_e"];
    _o = _this select 0; _p = getPosASL _o; _d = _this select 1; _b = _this select 2;
    _e = [(_p select 0) + _d * (sin _b), (_p select 1) + _d * (cos _b), 0];
    _e set [2, ([_e select 0, _e select 1] call hlGnd) + (_this select 3)];
    [_e, [_p select 0, _p select 1, (_p select 2) + (_this select 4)]] call hlView
};
// [object, distance, bearing from the object to the eye, eye height, aim height] call hlViewRel -> triSetView
// array with both heights over the object's own origin (for props off the ground, like the cup on the bags)
hlViewRel = {
    private ["_o", "_p", "_d", "_b"];
    _o = _this select 0; _p = getPosASL _o; _d = _this select 1; _b = _this select 2;
    [[(_p select 0) + _d * (sin _b), (_p select 1) + _d * (cos _b), (_p select 2) + (_this select 3)], [_p select 0, _p select 1, (_p select 2) + (_this select 4)]] call hlView
};
// [unit, memory point, distance, bearing from the point to the eye, eye height over the point] call hlViewPt ->
// triSetView array aimed at the point (the unit origin + 0.3 m when the point is missing)
hlViewPt = {
    private ["_u", "_q", "_d", "_b"];
    _u = _this select 0; _q = kjPoint [_u, _this select 1]; _d = _this select 2; _b = _this select 3;
    if ((count _q) != 3) then { _q = getPosASL _u; _q = [_q select 0, _q select 1, (_q select 2) + 0.3] };
    [[(_q select 0) + _d * (sin _b), (_q select 1) + _d * (cos _b), (_q select 2) + (_this select 4)], _q] call hlView
};
// unit call hlAnimLog -> logs HA lines on every AnimChanged
hlAnimLog = { _this addEventHandler ["AnimChanged", { logInfo format ["HA|%1|%2|%3|%4", time, triFrameCount, _this select 0, _this select 1] }] };
// [pos, radius] call hlNear -> "model@dist;..." of every object within radius (roads included)
hlNear = {
    private ["_s", "_p"];
    _p = _this select 0; _s = "";
    { _s = _s + format ["%1@%2;", _x, (getPos _x) distance [_p select 0, _p select 1, 0]] } forEach (nearestObjects [[_p select 0, _p select 1, 0], [], _this select 1]);
    _s
};
