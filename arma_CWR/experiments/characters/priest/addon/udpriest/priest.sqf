comment "UDPriest scripting API, shipped in udpriest.pbo. Load it with: call compile loadFile ""\udpriest\priest.sqf"". loadFile, not preprocessFile: this engine's preprocessFile only looks in the mission and scripts folders (OptionsUI.cpp FindScript), loadFile and exec take a \pbo\path. So this file has no // comments and no # directives.";
comment "[priest, posATL, dir] call udPriestPlace: setPos, setDir, disableAI MOVE, cut to the stock stand pose; he settles into PriestStand (breathing) within a frame. [priest, posATL, dir, ""orans""] call udPriestPlace: the same, but he starts already in the held orans (PriestOrans).";
comment "priest call udPriestRaise (stand to orans, 3.0 s), udPriestCry (one cry, 3.0 s, back to the orans), udPriestSlump (Lord have mercy, 3.5 s, then PriestSlumped), udPriestLower (orans to stand, 2.5 s). Each returns the unit and starts within a frame plus a 0.25 s blend.";
comment "Keep his AI on for animation (never disableAI ANIM): after a one-shot ends his own AI moves him into the held state. Do not switchMove into PriestStand, PriestOrans or PriestSlumped yourself: a switchMove'd loop blocks the next playMove until its first cycle ends (5 to 6 s). Do not call the same one-shot again while it is still playing.";

udPriestPlace = {
    private ["_p", "_pos", "_dir", "_start"];
    _p = _this select 0;
    _pos = _this select 1;
    _dir = _this select 2;
    _start = "PriestPlace";
    if ((count _this) > 3) then { if ((_this select 3) == "orans") then { _start = "PriestOransIn" } };
    _p setPos _pos;
    _p setDir _dir;
    _p disableAI "MOVE";
    _p switchMove _start;
    _p
};

udPriestRaise = {
    _this playMove "PriestRaise";
    _this
};

udPriestCry = {
    _this playMove "PriestCry";
    _this
};

udPriestSlump = {
    _this playMove "PriestSlump";
    _this
};

udPriestLower = {
    _this playMove "PriestLower";
    _this
};
