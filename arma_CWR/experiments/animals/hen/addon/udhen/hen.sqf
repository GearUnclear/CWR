// hen.sqf: the scripting API of the hen (UDHen). Load it once per mission with
//   UDH_READY = false; [] exec "\udhen\init.sqs"      then wait until UDH_READY
// init.sqs is made from this file by ../make_init_sqs.py: preprocessFile cannot read an addon path (FindScript
// searches only the mission and scripts\), exec can. A mission may also copy this file beside it and run
//   call compile preprocessFile "hen.sqf"
// Every function returns true when the order was given. The walk and the bolt steer with the engine's kjSteer
// (Game/Kaiju), which drives the unit's own move graph, so the feet play the real clips.
//   [hen, pos, dir] call udHenPlace        set it down (on the ground), facing dir, idle
//   [hen, pos] call udHenWalkTo            walk there in a straight line and stop through HenStop
//   hen call udHenArrived                  true once the walk has ended in the idle
//   hen call udHenStop                     stop where it is (from a walk: through HenStop)
//   [hen, n] call udHenPeck                n = 1 or 2 pecks
//   [hen, "L" or "R"] call udHenLook       the head bob and a look to its left or right
//   [hen, heading or pos(, hop)] call udHenBolt   the startle and the run (hop = true: a flap-hop first)
//   hen call udHenHop                      one flap-hop
UDH_VERSION = 1;
UDH_STOPDIST = 0.11;   // metres left when the walk is told to stop (the stop clip carries it about 5 cm on)
// per-hen state lives on the unit: udh_tok (order counter; a newer order ends an older script), udh_arr (arrived)
udHenToken = {
    private ["_k"];
    _k = (_this getVariable ["udh_tok", 0]) + 1;
    _this setVariable ["udh_tok", _k];
    _k
};
udHenPlace = {
    private ["_h", "_p"];
    _h = _this select 0; _p = _this select 1;
    _h call udHenToken;
    kjSteerStop _h;
    _h disableAI "MOVE";
    // no setBehaviour here: the default behaviour is what the walk and run were proven in (hen_all)
    (group _h) setCombatMode "BLUE";
    _h setPos [_p select 0, _p select 1, 0];
    _h setDir (_this select 2);
    // switchMove "" (no external move) and not switchMove "HenIdle": a scripted switchMove is held until its
    // clip has played one cycle (Man::AdvanceMoveQueue, _externalMove), and the idle is 6 s long, so every order
    // after it waited up to 6 s (hen_all 2026-11-30). With "" the default move plays under the AI and the next
    // order or playMove starts at once.
    _h switchMove "";
    _h setVariable ["udh_arr", true];
    true
};
udHenWalkTo = {
    private ["_h", "_k"];
    _h = _this select 0;
    _k = _h call udHenToken;
    _h setVariable ["udh_arr", false];
    [_h, _this select 1, _k] exec "\udhen\walkto.sqs";
    true
};
udHenArrived = { _this getVariable ["udh_arr", true] };
udHenStop = {
    _this call udHenToken;
    kjSteerStop _this;
    _this setVariable ["udh_arr", true];
    true
};
udHenPeck = {
    private ["_h"];
    _h = _this select 0;
    if ((_this select 1) >= 2) then { _h playMove "HenPeck2" } else { _h playMove "HenPeck" };
    true
};
udHenLook = {
    private ["_h"];
    _h = _this select 0;
    if ((_this select 1) == "R") then { _h playMove "HenLookR" } else { _h playMove "HenLookL" };
    true
};
udHenBolt = {
    private ["_h", "_t", "_k", "_hop"];
    _h = _this select 0; _t = _this select 1;
    _hop = false;
    if ((count _this) > 2) then { _hop = _this select 2 };
    _k = _h call udHenToken;
    _h setVariable ["udh_arr", false];
    // the startle (or the hop) whips the body round to the heading in 0.2 s (bolt.sqs), so a bolt that reverses
    // does not stop to turn in place; the run is steered from the end of the whip (hop: from its landing)
    if (_hop) then { _h switchMove "HenFlapHop" } else { _h switchMove "HenStartle" };
    [_h, _t, _k, _hop] exec "\udhen\bolt.sqs";
    true
};
// [hen, pos(, hop)] call udHenBoltTo: the bolt towards a position (it keeps running past it)
udHenBoltTo = {
    private ["_h", "_p", "_hd"];
    _h = _this select 0; _p = _this select 1;
    _hd = ((_p select 0) - ((getPos _h) select 0)) atan2 ((_p select 1) - ((getPos _h) select 1));
    if ((count _this) > 2) then { [_h, _hd, _this select 2] call udHenBolt } else { [_h, _hd] call udHenBolt }
};
udHenHop = { _this playMove "HenFlapHop"; true };
