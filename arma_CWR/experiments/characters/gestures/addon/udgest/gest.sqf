comment "udgest scripting API, shipped in udgest.pbo. Load it once with: call compile loadFile ""\udgest\gest.sqf"". loadFile, not preprocessFile: this engine's preprocessFile only looks in the mission and scripts folders, loadFile takes a \pbo\path. So this file has no // comments and no # directives.";
comment "[unit, ""A_point_yell""] call udGestPlay plays a gesture (playMove, a 0.2 s blend, the clip starts at its first frame) and returns the state name, or """" for an unknown name. It turns the unit's ANIM AI on: never disableAI ANIM on a gesturing man, or one-shots freeze on their last frame and never hand over.";
comment "A (standing, rifle slung, the stock SAFE stand): A_point_yell (3.5 s, back to the stand), A_point (2.6 s, ends holding the point; he keeps holding until A_point_sink), A_point_sink (2.4 s), A_startle (0.7 s). B standing: B_startle (0.7 s). B sitting: B_sit (the sit loop), B_deadpan (3.7 s), B_flick (1.7 s), B_startle_sit (0.7 s, then the scramble up, 2.0 s, then the stand), B_scramble (the scramble alone).";
comment "[unit, posATL, dir, ""stand"" or ""sit""] call udGestPlace: setPos, setDir, disableAI MOVE, cut into the stand or the gesture sit (GestBSit keeps him seated whatever his behaviour). Do it before the take, not mid-clip.";
comment "B_startle_sit queues the scramble as a second playMove: a move the AI reaches by itself is not protected, and in game the weaponless man cut the scramble after one frame and slid up into the civil stand. playMove queues (a second playMove waits for the first one-shot to end).";
comment "Do not mix: a switchMove re-queues the move it interrupts, so never switchMove a gesture and then playMove on the same unit. Do not call the same one-shot again while it plays.";

UDGEST_VERSION = 1;
UDGEST_MAP = [
    ["A_point_yell", "GestAPointYell"], ["A_point", "GestAPoint"], ["A_point_hold", "GestAPointHold"],
    ["A_point_sink", "GestAPointSink"], ["A_startle", "GestAStartle"], ["B_startle", "GestBStartle"],
    ["B_sit", "GestBSit"], ["B_deadpan", "GestBDeadpan"], ["B_flick", "GestBFlick"],
    ["B_startle_sit", "GestBStartleSit"], ["B_scramble", "GestBScramble"]
];

udGestState = {
    private ["_s"];
    _s = "";
    { if ((_x select 0) == _this) then { _s = _x select 1 } } forEach UDGEST_MAP;
    _s
};

udGestPlay = {
    private ["_u", "_s"];
    _u = _this select 0;
    _s = (_this select 1) call udGestState;
    if (_s != "") then {
        _u enableAI "ANIM";
        _u playMove _s;
        if (_s == "GestBStartleSit") then { _u playMove "GestBScramble" };
        logInfo format ["UDGEST play %1 %2 at %3", _u, _s, time];
    } else {
        logInfo format ["UDGEST unknown gesture %1", _this select 1];
    };
    _s
};

udGestPlace = {
    private ["_u", "_m"];
    _u = _this select 0;
    _m = "Stand";
    if ((count _this) > 3) then { if ((_this select 3) == "sit") then { _m = "GestBSitIn" } };
    _u setPos (_this select 1);
    _u setDir (_this select 2);
    _u disableAI "MOVE";
    _u enableAI "ANIM";
    _u switchMove _m;
    logInfo format ["UDGEST place %1 %2 at %3", _u, _m, time];
    _u
};
