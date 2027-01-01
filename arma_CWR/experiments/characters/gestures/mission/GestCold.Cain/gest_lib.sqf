// gest_lib.sqf: test helpers for the udgest gesture checks (gest-build ...\gestures\tests\gen_gest_takes.py).
// call compile preprocessFile "gest_lib.sqf"
GL_PTS = ["stopal", "stopap", "lruka", "pruka", "hlava", "lchodidlo", "pchodidlo", "lprsty", "pprsty"];
// [unit, tag] call glFrame -> one GF line: GF|tag|frame|time|move|x,y,z|dir|pt=x,y,z;...
glFrame = {
    private ["_u", "_s", "_q", "_p"];
    _u = _this select 0; _s = "";
    {
        _q = kjPoint [_u, _x];
        if ((count _q) == 3) then { _s = _s + format ["%1=%2,%3,%4;", _x, _q select 0, _q select 1, _q select 2] } else { _s = _s + format ["%1=none;", _x] };
    } forEach GL_PTS;
    _p = getPosASL _u;
    logInfo format ["GF|%1|%2|%3|%4|%5,%6,%7|%8|%9", _this select 1, triFrameCount, time, getMove _u, _p select 0, _p select 1, _p select 2, getDir _u, _s];
};
// [[units], [tags], frames] call glFrames -> one GF line per unit per simulated frame
glFrames = {
    private ["_n", "_i"];
    _n = 0;
    while { _n < (_this select 2) } do {
        _i = 0;
        { [_x, (_this select 1) select _i] call glFrame; _i = _i + 1 } forEach (_this select 0);
        triSimFrames 1; _n = _n + 1;
    };
};
// unit call glAnimLog -> GA lines on every AnimChanged
glAnimLog = { _this addEventHandler ["AnimChanged", { logInfo format ["GA|%1|0|%2|%3", time, _this select 0, _this select 1] }] };
// [unit, [points]] call glHave -> "name:1;name:0;..."
glHave = { private ["_s", "_k", "_u"]; _s = ""; _u = _this select 0; { _k = 0; if ((count (kjPoint [_u, _x])) == 3) then { _k = 1 }; _s = _s + format ["%1:%2;", _x, _k] } forEach (_this select 1); _s };
