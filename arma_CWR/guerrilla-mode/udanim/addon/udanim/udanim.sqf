comment "udanim scripting API, shipped in udanim.pbo. Load it once with: call compile loadFile ""\udanim\udanim.sqf"" (loadFile takes a \pbo\path; this file has no // comments and no # directives for that reason).";
comment "unit call udSmokeStart: a standing man with his rifle slung (behaviour SAFE or CARELESS) starts smoking and keeps at it. unit call udSmokeStop: he drops the hand and stands. unit call udSmoking: true while he is in one of the smoke moves. unit call udSignalUp: the move-up signal once (3.2 s), then he stands. Each returns true if the move was asked for.";
comment "There are two loops (A 10 s, B 11.5 s) so men side by side do not move in step: unit call udSmokeStart picks one at random, unit call udSmokeStartA or unit call udSmokeStartB picks it for you.";
comment "getMove gives the move name in lower case, so the lists below are lower case.";
comment "udSmokeStart also starts the cigarette (smokefx.sqf: specks for the cigarette and ember, a wisp, a breath of smoke). With a bare playMove there is no cigarette: add unit call udSmokeFx.";
comment "The same without this file: unit playMove ""UDSmokeIn"" / ""UDSmokeOut"" / ""UDSignalUp"". Never disableAI ANIM on the man, or a one-shot freezes on its last frame. Use playMove, not switchMove, so the game blends in.";

UDANIM_VERSION = 4;
call compile loadFile "\udanim\smoke_tab.sqf";
call compile loadFile "\udanim\smokefx.sqf";
UDANIM_NO_GUARD = [];
UDSMOKE_LEAD = 0.017;

udAnimReady = {
    (alive _this) && (_this == vehicle _this) && ((getMove _this) in ["stand", "standvar2", "udsmokeout"])
};

udSmoking = {
    (getMove _this) in ["udsmokein", "udsmoke", "udsmokein2", "udsmoke2", "udtakesmoke"]
};

udSmokeBegin = {
    private ["_u", "_ok"];
    _u = _this select 0;
    _ok = _u call udAnimReady;
    if (_ok) then {
        _u enableAI "ANIM";
        if ((_this select 1) == 2) then { _u playMove "UDSmokeIn2" } else { _u playMove "UDSmokeIn" };
        _u call udSmokeFx;
    };
    _ok
};
udSmokeStartA = { [_this, 1] call udSmokeBegin };
udSmokeStartB = { [_this, 2] call udSmokeBegin };
udSmokeStart = { if ((random 1) < 0.5) then { [_this, 1] call udSmokeBegin } else { [_this, 2] call udSmokeBegin } };

udSmokeStop = {
    private ["_ok"];
    _ok = _this call udSmoking;
    if (_ok) then { _this playMove "UDSmokeOut" };
    _ok
};

comment "The hand-off: [a, b] call udSmokeHandoff. A smokes and passes his cigarette to B, who smokes on (loop B; b call udSmokeStop ends it). Both must be standing with the rifle slung (Stand). It sets B at his place beside A (udSmokeHandoffPlace: UDHANDOFF in smoke_tab.sqf, 0.77 m away on the left of A, a little ahead, turned 40 degrees toward him), starts UDGiveSmoke and UDTakeSmoke on the same frame and starts handoff.sqs, which draws the one cigarette in the hand of A until the contact (4.9 s) and in the hand of B after it. The clips are solved for that one placement on level ground: [a, b] call udSmokeHandoffStep gives the height step between the two men in metres, and each centimetre of it is a centimetre the hands miss by. Stop both men first (doStop, or disableAI MOVE) so the AI does not turn them, and keep the camera 2 m or more away (particles vanish closer).";
comment "[a, b] call udSmokeHandoffPlace sets B at his place unless he is there already (within 1.5 cm and 1 degree): setting a settled man down again moves him a few millimetres, which shows as a two frame twitch if it happens on the frame the clip starts. Place the pair, let them settle a second, then call udSmokeHandoff.";
udSmokeHandoffPlace = {
    private ["_a", "_b", "_d", "_p", "_q", "_r", "_f", "_x", "_y", "_t"];
    _a = _this select 0; _b = _this select 1; _d = getDir _a; _p = getPos _a; _q = getPos _b;
    _r = UDHANDOFF select 0; _f = UDHANDOFF select 1;
    _x = (_p select 0) + _r * (cos _d) + _f * (sin _d);
    _y = (_p select 1) - _r * (sin _d) + _f * (cos _d);
    _t = ((getDir _b) - _d - (UDHANDOFF select 2) + 540) mod 360 - 180;
    if (_t < 0) then { _t = 0 - _t };
    if ((((_x - (_q select 0)) ^ 2 + (_y - (_q select 1)) ^ 2) > 0.000225) || (_t > 1)) then {
        _b setPos [_x, _y, 0];
        _b setDir (_d + (UDHANDOFF select 2));
    };
};
udSmokeHandoffStep = {
    private ["_s"];
    _s = ((getPosASL (_this select 1)) select 2) - ((getPosASL (_this select 0)) select 2);
    if (_s < 0) then { _s = 0 - _s };
    _s
};
udSmokeHandoff = {
    private ["_a", "_b", "_ok"];
    _a = _this select 0; _b = _this select 1;
    _ok = (_a call udAnimReady) && (_b call udAnimReady) && (_a != _b);
    if (_ok) then {
        _this call udSmokeHandoffPlace;
        _a enableAI "ANIM"; _b enableAI "ANIM";
        _a playMove "UDGiveSmoke"; _a playMove "UDGiveSmokeOut";
        _b playMove "UDTakeSmoke";
        _this exec "\udanim\handoff.sqs";
    };
    _ok
};
udSmokeGiving = { (getMove _this) in ["udgivesmoke", "udgivesmokeout"] };

udSignalUp = {
    private ["_ok"];
    _ok = _this call udAnimReady;
    if (_ok) then { _this enableAI "ANIM"; _this playMove "UDSignalUp" };
    _ok
};
