comment "udanim scripting API, shipped in udanim.pbo. Load it once with: call compile loadFile ""\udanim\udanim.sqf"" (loadFile takes a \pbo\path; this file has no // comments and no # directives for that reason).";
comment "unit call udSmokeStart: a standing man with his rifle slung (behaviour SAFE or CARELESS) starts smoking and keeps at it. unit call udSmokeStop: he drops the hand and stands. unit call udSmoking: true while he is in one of the smoke moves. unit call udSignalUp: the move-up signal once (3.2 s), then he stands. Each returns true if the move was asked for.";
comment "getMove gives the move name in lower case, so the lists below are lower case.";
comment "The same without this file: unit playMove ""UDSmokeIn"" / ""UDSmokeOut"" / ""UDSignalUp"". Never disableAI ANIM on the man, or a one-shot freezes on its last frame. Use playMove, not switchMove, so the game blends in.";

UDANIM_VERSION = 1;
UDANIM_NO_GUARD = [];

udAnimReady = {
    (alive _this) && (_this == vehicle _this) && ((getMove _this) in ["stand", "standvar2", "udsmokeout"])
};

udSmoking = {
    (getMove _this) in ["udsmokein", "udsmoke"]
};

udSmokeStart = {
    private ["_ok"];
    _ok = _this call udAnimReady;
    if (_ok) then { _this enableAI "ANIM"; _this playMove "UDSmokeIn" };
    _ok
};

udSmokeStop = {
    private ["_ok"];
    _ok = _this call udSmoking;
    if (_ok) then { _this playMove "UDSmokeOut" };
    _ok
};

udSignalUp = {
    private ["_ok"];
    _ok = _this call udAnimReady;
    if (_ok) then { _this enableAI "ANIM"; _this playMove "UDSignalUp" };
    _ok
};
