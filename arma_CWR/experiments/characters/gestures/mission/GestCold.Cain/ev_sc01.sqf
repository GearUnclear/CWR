// everon crew: SC01 garrison (Kolgujev M1, dawn). call compile preprocessFile "ev_sc01.sqf" after promo_lib.sqf.
// All men walk and run with kjSteer (go.sqs), never doMove; vehicles drive with drv.sqs.
EV_LZ = 4820;
// [class, pos, dir] call evTent
evTent = { private ["_o"]; _o = [_this select 0, _this select 1, _this select 2] call psProp; _o };
// clear every unit near the base that is not ours (the gm services may put people here)
evClear = {
    private ["_n"]; _n = 0;
    { if ((_x != player) && (not (_x in EV_KEEP))) then { if ((vehicle _x) != _x) then { deleteVehicle (vehicle _x) }; deleteVehicle _x; _n = _n + 1 } } forEach (nearestObjects [[7450, 4800, 0], ["Man"], 900]);
    logInfo format ["PROMO evClear removed %1", _n];
};
EV_KEEP = [];
evKeep = { { EV_KEEP set [count EV_KEEP, _x] } forEach _this };
// [side, class, pos, dir] call evMan -> a man in his own group
evMan = { private ["_g"]; _g = createGroup (_this select 0); (_this select 1) createUnit [_this select 2, _g, "psU = this", 0.6, "PRIVATE"]; psU setPos (_this select 2); psU setDir (_this select 3); [psU] call evKeep; psU };
// rows: [unit, spawn, dir, legs, delay, gait, rate, behaviour, stance]; rows call evReset; [rows, offset] call evGo
evReset = {
    { private ["_u"]; _u = _x select 0; kjSteerStop _u; _u setPos (_x select 1); _u setDir (_x select 2); _u setUnitPos (_x select 8); _u disableAI "MOVE"; _u stop true } forEach _this;
};
evGo = {
    private ["_o", "_d"]; _o = _this select 1;
    { _d = (_x select 4) + _o; if (_d < 0) then { _d = 0 }; [_x select 0, _d, _x select 3, _x select 5, _x select 6, _x select 7] exec "go.sqs" } forEach (_this select 0);
};
// vehicle rows: [veh, spawn, dir, legs, delay, speed mode]; vrows call evVReset; [vrows, offset] call evVGo
evVReset = { { private ["_v"]; _v = _x select 0; doStop (driver _v); _v setVelocity [0, 0, 0]; _v setDir (_x select 2); _v setPos (_x select 1); _v setVelocity [0, 0, 0] } forEach _this };
evVGo = { private ["_o", "_d"]; _o = _this select 1; { _d = (_x select 4) + _o; if (_d < 0) then { _d = 0 }; [_x select 0, _d, _x select 3, _x select 5] exec "drv.sqs" } forEach (_this select 0) };
