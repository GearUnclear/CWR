// ============================================================================
//  [garagon] BREATH lane look bench: the breath piece on its own, no creature.
//  Lays rows of beam pieces in the dusk sky as fire.sqs lays them (50 m pieces
//  along a line that falls toward the ground) and photographs them, so the
//  look of the beam can be judged and its faults found:
//    row 1  the round 3 piece (KJDiagOld: 2.4 m core, halo planes, sheath planes)
//    row 2  its core alone, row 3 its halo planes alone, row 4 its sheath alone
//    row 5  the fix round piece (KJBreathSeg: thin core) with the particle glow
//           of kj\beam\fns.sqf (KJ_beam_fnHalo), when the script set has it
//  Needs the scratch mount tmp\@gar_fx built with -Diag (the KJDiag* classes).
//    run-kj.ps1 -Name gar_breath_look -Mount @gar_fx
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 3900, 0]
setDate [1985, 6, 10, 19, 40]
0 setOvercast 0.2
0 setFog 0
setViewDistance 2000
showCinemaBorder false
call compile preprocessFile "kj\init.sqf"
KJ_beamProbeObj = "KJBeamProbe" createVehicle [4800, 4000, 0]
KJ_beamProbeOfs = 0
call compile preprocessFile "kj\beam\fns.sqf"
KJ_beamDropAGL = true
kjlFails = []
kjlChk = { if (!(_this select 0)) then { kjlFails = kjlFails + [_this select 1]; logInfo format ["KJL CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJL ok: %1", _this select 1] } }
kjlGround = { private ["_g"]; KJ_beamProbeObj setPos [_this select 0, _this select 1, 0]; (getPosASL KJ_beamProbeObj) select 2 }
// a row: [class, x0, y, height at the start above the ground] -> the pieces, laid from (x0, y) eastward
// along a line that falls 7 degrees, as fire.sqs lays them (setVectorDirAndUp with the beam's own up)
kjlRow = {
    private ["_cls", "_x0", "_y", "_h", "_g", "_c", "_a", "_segs", "_i", "_s"];
    _cls = _this select 0; _x0 = _this select 1; _y = _this select 2; _h = _this select 3;
    _g = [_x0, _y] call kjlGround;
    _c = [_x0, _y, _g + _h];
    _a = [_x0 + 300, _y, _g + _h - 300 * 0.1228];
    _segs = [];
    _i = 0;
    while { _i < 4 } do { _s = _cls createVehicle [_x0, _y, 0]; _segs = _segs + [_s]; _i = _i + 1 };
    KJ_beamSegs = _segs; KJ_beamSegLen = 50; KJ_beamDrawn = 0;
    [_c, _a, 200] call KJ_beam_fnDraw;
    [_c, _a, _segs]
};
kjlRows = []
{ kjlRows = kjlRows + [[_x select 0, _x select 1, (_x select 0) call kjlRow]] } forEach [[["KJDiagOld", 4800, 4300, 45], "old"], [["KJDiagCore", 4800, 4450, 45], "core"], [["KJDiagHalo", 4800, 4600, 45], "halo"], [["KJDiagSheath", 4800, 4750, 45], "sheath"], [["KJBreathSeg", 4800, 4900, 45], "new"]]
logInfo format ["KJL rows laid: %1", kjlRows]
triSimFrames 30
triSetView [4600, 200, 3800, 0, 0, 1]
triSimFrames 10
triScreenshot "00_warmup_discard"
// a view: [x, y, height above the ground, look-at x, y, height above the ground]
kjlView = { private ["_g", "_tg", "_dx", "_dy", "_dz", "_l"]; _g = ([_this select 0, _this select 1] call kjlGround) + (_this select 2); _tg = ([_this select 3, _this select 4] call kjlGround) + (_this select 5); _dx = (_this select 3) - (_this select 0); _dy = (_this select 4) - (_this select 1); _dz = _tg - _g; _l = sqrt (_dx * _dx + _dy * _dy + _dz * _dz); [_this select 0, _g, _this select 1, _dx / _l, _dz / _l, _dy / _l] }
// the particle glow of the new piece, every frame for a while (when the script set has it)
kjlHalo = { if (!(isNil "KJ_beam_fnHalo")) then { private ["_r"]; _r = (kjlRows select 4) select 2; [_r select 0, _r select 1, 200, 1] call KJ_beam_fnHalo } }
// each row from the side, low, the sky behind; then from above with the ground behind
{
    private ["_y", "_n"];
    _n = _x select 1;
    _y = (_x select 0) select 2;
    triSetView ([4900, _y - 150, 8, 4900, _y, 35] call kjlView);
    { call kjlHalo; triSimFrames 2 } forEach [1, 2, 3, 4, 5, 6];
    triScreenshot format ["%1_side_low", _n];
    triSetView ([4900, _y - 150, 90, 4900, _y, 20] call kjlView);
    { call kjlHalo; triSimFrames 2 } forEach [1, 2, 3, 4, 5, 6];
    triScreenshot format ["%1_side_high", _n];
    triSetView ([4760, _y - 90, 40, 4950, _y, 30] call kjlView);
    { call kjlHalo; triSimFrames 2 } forEach [1, 2, 3, 4, 5, 6];
    triScreenshot format ["%1_oblique", _n];
    triSetView ([4760, _y - 12, 50, 5000, _y, 25] call kjlView);
    { call kjlHalo; triSimFrames 2 } forEach [1, 2, 3, 4, 5, 6];
    triScreenshot format ["%1_endon", _n]
} forEach kjlRows
// the old row turned about its own axis by 45 and 90 degrees: does the dark band follow the planes?
if (true) then { private ["_r", "_d"]; _r = (kjlRows select 0) select 2; _d = [((_r select 1) select 0) - ((_r select 0) select 0), ((_r select 1) select 1) - ((_r select 0) select 1), ((_r select 1) select 2) - ((_r select 0) select 2)]; kjlDir = _d }
{
    private ["_r", "_l", "_ux", "_uy", "_uz", "_s", "_up", "_rt", "_a"];
    _r = (kjlRows select 0) select 2;
    _l = sqrt (((kjlDir select 0) ^ 2) + ((kjlDir select 1) ^ 2) + ((kjlDir select 2) ^ 2));
    _ux = (kjlDir select 0) / _l; _uy = (kjlDir select 1) / _l; _uz = (kjlDir select 2) / _l;
    _s = sqrt (_ux * _ux + _uy * _uy);
    _up = [0 - _ux * _uz / _s, 0 - _uy * _uz / _s, _s];
    _rt = [_uy * (_up select 2) - _uz * (_up select 1), _uz * (_up select 0) - _ux * (_up select 2), _ux * (_up select 1) - _uy * (_up select 0)];
    _a = _x;
    { _x setVectorDirAndUp [[_ux, _uy, _uz], [((_up select 0) * cos _a) + ((_rt select 0) * sin _a), ((_up select 1) * cos _a) + ((_rt select 1) * sin _a), ((_up select 2) * cos _a) + ((_rt select 2) * sin _a)]] } forEach (_r select 2);
    triSetView ([4900, 4150, 8, 4900, 4300, 35] call kjlView);
    triSimFrames 6;
    triScreenshot format ["old_side_low_roll%1", _a]
} forEach [22, 45, 90]
[true, "bench ran"] call kjlChk
logInfo format ["KJL RESULT: %1 checks failed: %2", count kjlFails, kjlFails]
triSimFrames 5
triEndTest
