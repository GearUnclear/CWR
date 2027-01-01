// kj\beam\fns.sqf: the functions of Dedushka's breath. fire.sqs loads this once
// (call compile preprocessFile). Tuning values are the KJ_beamT_* globals set at
// the top of fire.sqs; nothing here holds a number of its own that shapes the feel.
//
// Positions here are [x, y(north), z(above sea level)] unless a name says otherwise.

// [x, y] -> ground height above sea level there (0 over the sea).
KJ_beam_fnGround = {
    private ["_h"];
    KJ_beamProbeObj setPos [_this select 0, _this select 1, 0];
    _h = ((getPosASL KJ_beamProbeObj) select 2) - KJ_beamProbeOfs;
    if (_h < 0) then { _h = 0 };
    _h
};

// kaiju -> the furnace (where the beam leaves the chest), from his position and
// facing and the offsets measured off his own model at the start.
// [integration] On the kaiju binary: the furnace point of his model in his CURRENT pose (he
// straightens for the beam, and the point goes with him).
KJ_beam_fnChest = {
    private ["_p", "_d", "_c"];
    _c = [];
    // [garagon] the breath point (KJ_beamPoint, set by fire.sqs): the furnace, or Garagon's mouth
    if (isNil "KJ_beamPoint") then { KJ_beamPoint = KJ_furnacePoint };
    if (KJ_native) then { _c = kjPoint [_this, KJ_beamPoint] };
    if ((count _c) != 3) then {
        _p = getPosASL _this;
        _d = getDir _this;
        _c = [(_p select 0) + KJ_beamChestFwd * sin _d, (_p select 1) + KJ_beamChestFwd * cos _d, (_p select 2) + KJ_beamChestUp]
    };
    _c
};

// [from, to] angles in degrees -> signed shortest turn, -180..180.
KJ_beam_fnTurn = {
    private ["_d"];
    _d = ((_this select 1) - (_this select 0)) mod 360;
    if (_d > 180) then { _d = _d - 360 };
    if (_d < -180) then { _d = _d + 360 };
    _d
};

// [chest, aim, length]: lays the beam pieces from the chest along the line to
// the aim point, as far as length. Pieces past the end go under the ground.
// [beam contact] It also keeps the beam it drew, KJ_beamGeo = [mouth, unit direction, drawn length]:
// the far end of the last piece laid (the spine breath's is pulled back to exactly length; with no piece
// laid, 0). That is the one beam everything else reads: what it touches (KJ_beam_fnBurn), where it meets
// the ground and so where its trail burns (KJ_beam_fnIgnite), what a strike takes (KJ_beam_fnStrike).
KJ_beam_fnDraw = {
    private ["_c", "_a", "_len", "_dx", "_dy", "_dz", "_l", "_ux", "_uy", "_uz", "_s", "_up", "_dir", "_i", "_n", "_m", "_seg", "_used", "_end"];
    _c = _this select 0;
    _a = _this select 1;
    _len = _this select 2;
    _dx = (_a select 0) - (_c select 0);
    _dy = (_a select 1) - (_c select 1);
    _dz = (_a select 2) - (_c select 2);
    _l = sqrt (_dx * _dx + _dy * _dy + _dz * _dz);
    if (_l < 1) then { _l = 1; _dx = 0; _dy = 1; _dz = 0 };
    if (_len <= 0) then { _len = _l + 5 };
    _ux = _dx / _l;
    _uy = _dy / _l;
    _uz = _dz / _l;
    _s = sqrt (_ux * _ux + _uy * _uy);
    if (_s < 0.01) then { _up = [0, 1, 0] } else { _up = [0 - _ux * _uz / _s, 0 - _uy * _uz / _s, _s] };
    _dir = [_ux, _uy, _uz];
    _n = count KJ_beamSegs;
    _i = 0;
    _used = 0;
    while { _i < _n } do {
        _seg = KJ_beamSegs select _i;
        if (KJ_beamSegLen * _i < _len) then {
            _m = KJ_beamSegLen * (_i + 0.5);
            // [garagon] the spine breath ends exactly at its length (it travels out and draws back):
            // the last piece is pulled back so its far end is the front; under one piece long, none shows
            if (isNil "KJ_beamClamp") then { KJ_beamClamp = false };
            if (KJ_beamClamp) then { if ((_m + KJ_beamSegLen / 2) > _len) then { _m = _len - KJ_beamSegLen / 2; if (_m < (KJ_beamSegLen / 2)) then { _m = -1 } } };
            if (_m < 0) then {
                if (_i < KJ_beamDrawn) then { _seg setPosASL [_c select 0, _c select 1, -400] };
            } else {
                _seg setPosASL [(_c select 0) + _ux * _m, (_c select 1) + _uy * _m, (_c select 2) + _uz * _m];
                _seg setVectorDirAndUp [_dir, _up];
                _used = _i + 1;
            };
        } else {
            if (_i < KJ_beamDrawn) then { _seg setPosASL [_c select 0, _c select 1, -400] };
        };
        _i = _i + 1;
    };
    KJ_beamDrawn = _used;
    KJ_beamDir = _dir;
    KJ_beamLen = _len;
    _end = KJ_beamSegLen * _used;
    if (KJ_beamClamp and (_used > 0)) then { _end = _len };
    KJ_beamGeo = [[_c select 0, _c select 1, _c select 2], _dir, _end];
};

// Puts every beam piece out of sight.
KJ_beam_fnHide = {
    private ["_p"];
    _p = getPosASL KJ_beamOwner;
    { _x setPosASL [_p select 0, _p select 1, -400] } forEach KJ_beamSegs;
    KJ_beamDrawn = 0;
    if (!(isNil "KJ_beamGeo")) then { KJ_beamGeo = [KJ_beamGeo select 0, KJ_beamGeo select 1, 0] };
};

// [x, y, z above sea level] -> the same point as `drop` wants it. In the game
// binary the tests run on, `drop` takes the height of an array position above
// the ground, not above the sea (measured at the start of fire.sqs with a
// particle that reports where it was; KJ_beamDropAGL holds the answer).
KJ_beam_fnDropPos = {
    if (KJ_beamDropAGL) then { [_this select 0, _this select 1, (_this select 2) - ([_this select 0, _this select 1] call KJ_beam_fnGround)] } else { _this }
};

// [metres, particle array] call KJ_beam_fnDropNear : `drop`, the sprite brought at most that many metres
// toward the viewer for its depth test (the engine's kjDrop, API.md). Plain `drop` brings a sprite its whole
// size nearer, so from behind him the 70 m ignition flash and the wide glow by his mouth drew over his back
// (GearUnclear/CWR#247). Given its distance ahead of the mouth, a glow never passes the mouth, whatever the
// view. Without kjDrop: plain `drop`.
KJ_beam_fnDropNear = {
    if (isNil "KJ_beamDropNative") then {
        KJ_beamDropNative = false;
        if (isNil "KJ_native") then { KJ_native = false };
        if (KJ_native) then { KJ_beamDropNative = (format ["%1", kjDropVersion]) != (format ["%1", KJ_noSuchVariable_]) };
        if (KJ_beamDropNative) then { KJ_beam_fnDropEngine = compile "kjDrop _this" };
        logInfo format ["KJBEAM drop: engine %1", KJ_beamDropNative];
    };
    if (KJ_beamDropNative) then { _this call KJ_beam_fnDropEngine } else { drop (_this select 1) };
};

// [pos, size at birth, size at death, life, [r, g, b], alpha] or the same and [.., metres]: one fullbright
// glow sprite; metres: KJ_beam_fnDropNear's.
KJ_beam_fnGlow = {
    private ["_pa"];
    _pa = ["\kjbeam\kjbeam_glow", "", "Billboard", 1, _this select 3, (_this select 0) call KJ_beam_fnDropPos, [0, 0, 0], 0, 1.275, 1, 0, [_this select 1, _this select 2], [(_this select 4) + [_this select 5], (_this select 4) + [0]], [0], 1, 0, "", ""];
    if ((count _this) > 6) then { [_this select 6, _pa] call KJ_beam_fnDropNear } else { drop _pa };
};

// [pos, how many, scatter, speed up, speed sideways]: sparks that rise, drift and die.
KJ_beam_fnSparks = {
    private ["_p", "_i", "_sc", "_up", "_side"];
    // [garagon] their colours: the furnace's, or the spine breath's (KJ_beamC_sparks, set by fire.sqs)
    if (isNil "KJ_beamC_sparks") then { KJ_beamC_sparks = [[1, 0.85, 0.5, 1], [1, 0.4, 0.05, 0.8], [0.8, 0.15, 0.02, 0]] };
    _p = (_this select 0) call KJ_beam_fnDropPos;
    _sc = _this select 2;
    _up = _this select 3;
    _side = _this select 4;
    _i = 0;
    while { _i < (_this select 1) } do {
        drop ["\kjbeam\kjbeam_glow", "", "Billboard", 1, 1.1 + random 1.6, [(_p select 0) + _sc - random (2 * _sc), (_p select 1) + _sc - random (2 * _sc), (_p select 2) + _sc - random (2 * _sc)], [_side - random (2 * _side), _side - random (2 * _side), _up * (0.5 + random 1)], 0, 1.5, 1, 0.04, [0.9, 0.25], KJ_beamC_sparks, [0], 0.3, 1.5, "", ""];
        _i = _i + 1;
    };
};

// [pos, size at birth, size at death, life, grey, alpha, speed up]: one puff of smoke or haze.
KJ_beam_fnPuff = {
    private ["_g"];
    _g = _this select 4;
    drop ["cl_basic", "", "Billboard", 1, _this select 3, (_this select 0) call KJ_beam_fnDropPos, [1 - random 2, 1 - random 2, _this select 6], 0, 1.275, 1.04, 0.06, [_this select 1, _this select 2], [[_g, _g, _g, 0], [_g, _g, _g, _this select 5], [_g, _g, _g, 0]], [0], 0.5, 0.6, "", ""];
};

// [[x, y], big]: the scripted after-fire, called only by KJ_beam_fnIgnite. A fire
// where the beam has been, unless one already burns close by or the budget is spent. Every other fire gets a smoke column that outlasts it.
KJ_beam_fnSite = {
    private ["_p", "_ok", "_f", "_s", "_cls", "_n", "_g2", "_se"];
    _p = _this select 0;
    _n = count KJ_beamSites;
    if (_n >= KJ_beamT_fireMax) exitWith {};
    _ok = true;
    _g2 = KJ_beamSiteGap * KJ_beamSiteGap;
    { if (_ok) then { if ((((_x select 1) select 0) - (_p select 0)) ^ 2 + (((_x select 1) select 1) - (_p select 1)) ^ 2 < _g2) then { _ok = false } } } forEach KJ_beamSites;
    if (!_ok) exitWith {};
    _cls = "KJBeamFlame";
    if (_this select 1) then { _cls = "KJBeamFlameBig" };
    _f = _cls createVehicle [_p select 0, _p select 1, 0];
    _f setPos [_p select 0, _p select 1, 0];
    _f inflame true;
    _s = objNull;
    // every KJ_beamT_smokeEvery-th fire gets a smoke column (2 = the old rule; 0 = none)
    _se = KJ_beamT_smokeEvery;
    if (_se < 1) then { _se = 1000000 };
    if (((_n mod _se) == 0) and (KJ_beamT_smokeEvery > 0)) then {
        _s = "KJBeamSmoke" createVehicle [_p select 0, _p select 1, 0];
        _s setPos [(_p select 0) + 1, (_p select 1) + 1, 0];
        _s inflame true;
    };
    KJ_beamSites = KJ_beamSites + [[_f, [_p select 0, _p select 1], time + KJ_beamT_fireTime + random 50, _s, time + KJ_beamT_smokeTime + random 50]];
    KJ_beamFires = KJ_beamFires + 1;
};

// [from, to] (points above sea level: where the beam leaves the mouth or the chest, and its aim) call
// KJ_beam_fnGroundHit : [x, y] where the drawn beam first meets the ground. The beam is drawn from `from`
// through `to` and on for 5 m (KJ_beam_fnDraw), so it is walked out that far in 10 m steps, then narrowed
// to about 0.3 m. A beam that never reaches the ground (one that ends on a wall) gives `to`'s own [x, y].
KJ_beam_fnGroundHit = {
    private ["_c", "_a", "_dx", "_dy", "_dz", "_l", "_ext", "_s", "_lo", "_hi", "_m", "_i", "_px", "_py", "_pz", "_r"];
    _c = _this select 0;
    _a = _this select 1;
    _r = [_a select 0, _a select 1];
    _dx = (_a select 0) - (_c select 0);
    _dy = (_a select 1) - (_c select 1);
    _dz = (_a select 2) - (_c select 2);
    _l = sqrt (_dx * _dx + _dy * _dy + _dz * _dz);
    if (_l >= 1) then {
        _dx = _dx / _l;
        _dy = _dy / _l;
        _dz = _dz / _l;
        _ext = _l + 5;
        _lo = 0;
        _hi = -1;
        _s = 10;
        while { _hi < 0 && _lo < _ext } do {
            if (_s > _ext) then { _s = _ext };
            _px = (_c select 0) + _dx * _s;
            _py = (_c select 1) + _dy * _s;
            _pz = (_c select 2) + _dz * _s;
            if (_pz <= ([_px, _py] call KJ_beam_fnGround)) then { _hi = _s } else { _lo = _s; _s = _s + 10 };
        };
        if (_hi >= 0) then {
            _i = 0;
            while { _i < 5 } do {
                _m = (_lo + _hi) / 2;
                _px = (_c select 0) + _dx * _m;
                _py = (_c select 1) + _dy * _m;
                _pz = (_c select 2) + _dz * _m;
                if (_pz <= ([_px, _py] call KJ_beam_fnGround)) then { _hi = _m } else { _lo = _m };
                _i = _i + 1;
            };
            _r = [(_c select 0) + _dx * _hi, (_c select 1) + _dy * _hi];
        };
    };
    _r
};

// call KJ_beam_fnFireLane : true while the engine's native fire lane is on (POSEIDON_XP_FIRESPREAD,
// kjFireLane, kjVersion 6). Asked once and kept in KJ_beamFireLane. Then the beam's fire is the lane's.
KJ_beam_fnFireLane = {
    if (isNil "KJ_beamFireLane") then {
        KJ_beamFireLane = false;
        if (isNil "KJ_engineVersion") then { KJ_engineVersion = 0 };
        if (isNil "KJ_native") then { KJ_native = false };
        if (KJ_native and (KJ_engineVersion >= 6)) then { KJ_beamFireLane = call compile "kjFireLane" };
        logInfo format ["KJBEAM fire lane: %1 (engine version %2)", KJ_beamFireLane, KJ_engineVersion];
    };
    KJ_beamFireLane
};

// object call KJ_beam_fnTakesHeat : true for a thing with a class that stands on the map (a house, a shed,
// a wall), whose fire the lane may decide. Never a man, a vehicle, a tree or a forest block (a map object
// with no class) or one of the beam's own parts.
KJ_beam_fnTakesHeat = {
    private ["_o", "_t", "_ok"];
    _o = _this;
    _ok = false;
    if (!(isNull _o)) then {
        _t = typeOf _o;
        if ((_t != "") and (!(_t in KJ_beamOwnTypes))) then {
            _ok = (("Man" countType [_o]) == 0) and (("AllVehicles" countType [_o]) == 0) and (("Static" countType [_o]) > 0)
        }
    };
    _ok
};

// ======================= THE ONE PLACE A FIRE IS STARTED =======================
// [[x, y] or [x, y, z], strength 0..1, why, (a trail point) where the beam leaves from]: every ignition
// point of the beam goes through here and nowhere else. why is "trail" (the line burnt into the ground),
// "wreck" (a vehicle), "razed" (the ground under a building or tree that fell) or "heat" (the beam's
// heat on a building it is about to bring down). Each one but "heat" is recorded in KJ_beamIgnitions as
// [x, y, strength, time].
//
// With the engine's native fire lane on (KJ_beam_fnFireLane) every point goes to the lane
// (kjBeamFire, Game/Kaiju KaijuMath.hpp PlanBeamFire): it lights its own fuel cells round a trail or
// razed point and passes the heat over its buildings for "heat" (before the fall: the lane never lights
// a building that is already destroyed); a wreck burns from its own fuel there, so it asks nothing. The
// lane decides by its own rules what catches, spreads and burns out, and the beam lights none of its own
// fires (KJ_beam_fnSite), so nothing burns twice. KJ_beamLaneCells counts the cells the lane lit.
// With the lane off, or on an older engine, the scripted after-fire (KJ_beam_fnSite: Fire-class objects
// from the kjbeam addon, with a budget and a least gap) is lit as before, and "heat" does nothing.
//
// [beam contact] A trail point given with the point the beam leaves from is lit where the drawn beam
// meets the ground (KJ_beamVisHit, from the touch pass KJ_beam_fnBurn made this tick), and not at all
// when the drawn beam does not reach the ground. "heat" asks the lane for the buildings within
// KJ_beamT_heatReach of the point (the contact point: only the building the core touched), not within
// burnRadius. A point at [0, 0] (the position of an object already gone) is never lit.
KJ_beam_fnIgnite = {
    private ["_p", "_s", "_why", "_lit", "_go", "_r"];
    _p = _this select 0;
    _s = _this select 1;
    _why = _this select 2;
    _go = true;
    if ((_why == "trail") and ((count _this) > 3)) then {
        if (isNil "KJ_beamVisHit") then { KJ_beamVisHit = [] };
        if ((count KJ_beamVisHit) == 3) then { _p = [KJ_beamVisHit select 0, KJ_beamVisHit select 1] } else { _go = false; KJ_beamLastGround = [] };
    };
    // [beam heat: the ground] with the 99999 degree beam (kjVersion 8, lane on) a trail point is the beam's
    // ground track since its last hit: the lane sears it (a char furrow, a blast mark at the hit) and lights
    // only the fuel cells that take the flame (kjBeamGround), never a disc of every cell
    if (_go and (_why == "trail")) then {
        if (call KJ_beam_fnHeatLane) then {
            if (isNil "KJ_beamLastGround") then { KJ_beamLastGround = [] };
            _r = _p;
            if ((count KJ_beamLastGround) == 2) then { _r = KJ_beamLastGround };
            _lit = call compile format ["kjBeamGround [%1, %2, %3, %4, %5, %6, false, %7, %8, %9]", _r select 0, _r select 1, _p select 0, _p select 1, KJ_beamT_coreR, KJ_beamT_hitSplash, KJ_beamT_ground select 0, KJ_beamT_ground select 1, KJ_beamT_ground select 2];
            KJ_beamLastGround = [_p select 0, _p select 1];
            if (isNil "KJ_beamLaneCells") then { KJ_beamLaneCells = 0 };
            if (_lit > 0) then { KJ_beamLaneCells = KJ_beamLaneCells + _lit };
            if ((((KJ_beamLastIgn select 0) - (_p select 0)) ^ 2 + ((KJ_beamLastIgn select 1) - (_p select 1)) ^ 2) >= (KJ_beamT_igniteGap * KJ_beamT_igniteGap)) then { KJ_beamLastIgn = [_p select 0, _p select 1]; KJ_beamIgnitions = KJ_beamIgnitions + [[_p select 0, _p select 1, _s, time]] };
            _go = false;
        };
    };
    if (_go and ((_p select 0) == 0) and ((_p select 1) == 0)) then { _go = false; logInfo format ["KJBEAM ignite refused at [0, 0] (%1)", _why] };
    if (_go and (_why == "trail")) then {
        if ((((KJ_beamLastIgn select 0) - (_p select 0)) ^ 2 + ((KJ_beamLastIgn select 1) - (_p select 1)) ^ 2) < (KJ_beamT_igniteGap * KJ_beamT_igniteGap)) then { _go = false } else { KJ_beamLastIgn = [_p select 0, _p select 1] };
    };
    if (_go) then {
        if (isNil "KJ_beamLaneCells") then { KJ_beamLaneCells = 0 };
        if (_why != "heat") then { KJ_beamIgnitions = KJ_beamIgnitions + [[_p select 0, _p select 1, _s, time]] };
        _lit = -1;
        _r = KJ_beamT_burnRadius;
        if (_why == "heat") then { _r = KJ_beamT_heatReach };
        if (call KJ_beam_fnFireLane) then { _lit = call compile format ["kjBeamFire [%1, %2, ""%3"", %4, %5]", _p select 0, _p select 1, _why, _s, _r] };
        if (_lit >= 0) then {
            KJ_beamLaneCells = KJ_beamLaneCells + _lit;
        } else {
            if (_why != "heat") then { [_p, _s > 0.8] call KJ_beam_fnSite };
        };
    };
};
// ================================================================================

// [object, [x, y, z] the point of it the drawn core touched]: what the beam does to one thing it
// touches (KJ_beam_fnBurn). A man dies, a vehicle is wrecked (an aircraft too), a building, a tree, a
// wall stands a beat longer, then goes (KJ_beam_fnDue); its contact point is kept, and there its ground
// burns when it falls. With the native fire lane on, a thing with a class (a house, a shed, a wall) takes
// the beam's heat now, while it still stands, at the contact point (KJ_beam_fnIgnite "heat": only that
// building). A forest block (a whole stand of trees in one object) is never brought down whole.
// [beam devastation, KJ_beamT_devastate, on for every kaiju] Nothing is left to a roll: a man burns where he
// fell (a razed fire at the point the core touched him), a building is set alight now with certainty
// (KJ_beam_fnIgniteHouse) and falls only once it burns, a tree or bush burns at its contact point when it
// falls (KJ_beam_fnDue). A vehicle is wrecked as before and burns from its own fuel (the lane's NotifyWreck).
KJ_beam_fnTouch = {
    private ["_o", "_q", "_t", "_w"];
    _o = _this select 0;
    _q = _this select 1;
    if (_o == KJ_beamOwner) exitWith {};
    _t = typeOf _o;
    if (_t in KJ_beamOwnTypes) exitWith {};
    KJ_beamBurnt = KJ_beamBurnt + [_o];
    if (("Man" countType [_o]) > 0) exitWith {
        if (alive _o) then { [_o, _q] call KJ_beam_fnHeatThing; [_o, KJ_beamOwner] call KJ_fnKill; KJ_beamKills = KJ_beamKills + 1 };
        if (KJ_beamT_devastate) then { [[_q select 0, _q select 1], KJ_beamT_razedStrength, "razed"] call KJ_beam_fnIgnite };
    };
    if (("AllVehicles" countType [_o]) > 0) exitWith {
        if (alive _o) then {
            [_o, _q] call KJ_beam_fnHeatThing;
            [_o, KJ_beamOwner] call KJ_fnKill;
            if (("Air" countType [_o]) > 0) then {
                KJ_beamAirKills = KJ_beamAirKills + 1;
                KJ_beamLastAirKill = time;
                [getPosASL _o, 30, 4, 1.2, [1, 0.9, 0.7], 1] call KJ_beam_fnGlow;
            } else {
                KJ_beamWrecks = KJ_beamWrecks + 1;
                [[_q select 0, _q select 1], 0.7, "wreck"] call KJ_beam_fnIgnite;
            };
        };
    };
    if (("Forest" countType [_o]) > 0) exitWith {};
    if ((damage _o) < 1) then {
        _w = time + KJ_beamT_fallDelay + random KJ_beamT_fallSpread;
        KJ_beamQueue = KJ_beamQueue + [[_o, _w, [_q select 0, _q select 1], (_q select 2) - ([_q select 0, _q select 1] call KJ_beam_fnGround), [_o, _q, _w] call KJ_beam_fnHeatNow]];
    };
};

// [object, [x, y, z] the contact point, time it is due to fall] call KJ_beam_fnHeatNow : the beam's fire on a
// thing with a class (a house, a shed, a wall) while it still stands; returns the latest time its fall may
// wait for it to catch (0: no wait). Devastation (KJ_beamT_devastate): KJ_beam_fnIgniteHouse, certain. Else,
// with the native fire lane on, the lane's heat pass at the contact point (KJ_beam_fnIgnite "heat", a roll).
KJ_beam_fnHeatNow = {
    private ["_o", "_q", "_wait"];
    _o = _this select 0;
    _q = _this select 1;
    _wait = 0;
    if (_o call KJ_beam_fnTakesHeat) then {
        if (KJ_beamT_devastate) then {
            if (([_o, _q] call KJ_beam_fnIgniteHouse) == 0) then { _wait = (_this select 2) + KJ_beamT_igniteWait };
        } else {
            if (call KJ_beam_fnFireLane) then { [[_q select 0, _q select 1], 1, "heat"] call KJ_beam_fnIgnite };
        };
    };
    _wait
};

// call KJ_beam_fnIgniteLane : true when the native fire lane is on and the engine sets a building alight
// with certainty (kjBeamIgnite, kjVersion 7). Asked once and kept in KJ_beamIgniteLane.
KJ_beam_fnIgniteLane = {
    if (isNil "KJ_beamIgniteLane") then {
        KJ_beamIgniteLane = false;
        if (call KJ_beam_fnFireLane) then { KJ_beamIgniteLane = KJ_engineVersion >= 7 };
        if (KJ_beamIgniteLane) then { KJ_beam_fnIgniteEngine = compile "kjBeamIgnite _this" };
        logInfo format ["KJBEAM building ignition: engine %1", KJ_beamIgniteLane];
    };
    KJ_beamIgniteLane
};

// call KJ_beam_fnHeatLane : [beam heat, kjVersion 8] true when the native fire lane is on and the engine
// takes the beam as what it is, an object at about 99999 degrees (kjBeamHeat, the lane's NotifyBeamHeat).
// Asked once and kept in KJ_beamHeatLane.
KJ_beam_fnHeatLane = {
    if (isNil "KJ_beamHeatLane") then {
        KJ_beamHeatLane = false;
        if (call KJ_beam_fnFireLane) then { KJ_beamHeatLane = KJ_engineVersion >= 8 };
        if (KJ_beamHeatLane) then { KJ_beam_fnHeatEngine = compile "kjBeamHeat _this" };
        logInfo format ["KJBEAM heat source: engine %1", KJ_beamHeatLane];
    };
    KJ_beamHeatLane
};

// [object, [x, y, z] where the core touched it] call KJ_beam_fnHeatThing : [beam heat] the beam's core is
// an object at about 99999 degrees: what it touches (only that) takes its heat for one pass
// (KJ_beamT_heatDwell s over the core's cross section, KJ_beamT_coreR) and answers by the fire lane's own
// laws: a building blows out and is fully involved (2), a vehicle's tank flash-boils so it goes up in its
// whole fuel's fireball when it is wrecked, a man's clothing catches and he burns to death (1). -1 when the
// lane does not take it (lane off, an engine before kjVersion 8, a thing it does not heat).
KJ_beam_fnHeatThing = {
    private ["_r"];
    _r = -1;
    if (call KJ_beam_fnHeatLane) then {
        _r = [_this select 0, _this select 1, KJ_beamT_coreR, KJ_beamT_heatDwell] call KJ_beam_fnHeatEngine;
        logInfo format ["KJBEAM heat: %1 %2 at %3: %4", _this select 0, typeOf (_this select 0), _this select 1, _r];
    };
    _r
};

// [object, [x, y, z] where the core touched it] call KJ_beam_fnIgniteHouse : [beam devastation] a building
// the drawn core touches is set alight now, while it stands, with certainty, never a roll. With the native
// fire lane on (kjBeamIgnite, the lane's NotifyIgniteBuilding) the lane lights it as a big fireball's catch
// would (its windows blown in, the room behind alight, fast; a shed's or barn's timber), and from there it
// burns, spreads and falls in by the lane's own rules. Returns the lane's word: 1 alight, 0 alight at the
// lane's next heat step (KJ_beam_fnDue holds its fall until then: a destroyed building that has not caught
// never catches), -1 not a building the lane burns (a lamp post). On a lane-on engine without the command,
// the lane's heat pass (its roll), as before. With the lane off, a big scripted flame at the contact point
// (KJ_beam_fnSite), recorded in KJ_beamIgnitions with the razed strength.
KJ_beam_fnIgniteHouse = {
    private ["_o", "_q", "_r"];
    _o = _this select 0;
    _q = _this select 1;
    _r = -1;
    // [beam heat] the 99999 degree beam: blown out and fully involved at once (2), alight (1)
    if (call KJ_beam_fnHeatLane) then {
        _r = [_o, _q] call KJ_beam_fnHeatThing;
        if (_r == 2) then { _r = 1 };
    };
    if ((_r < 0) and (call KJ_beam_fnIgniteLane)) then {
        _r = [_o, "ignite"] call KJ_beam_fnIgniteEngine;
        logInfo format ["KJBEAM devastate: %1 %2 set alight at %3: %4", _o, typeOf _o, _q, _r];
    } else {
        if (call KJ_beam_fnFireLane) then {
            [[_q select 0, _q select 1], 1, "heat"] call KJ_beam_fnIgnite;
        } else {
            KJ_beamIgnitions = KJ_beamIgnitions + [[_q select 0, _q select 1, KJ_beamT_razedStrength, time]];
            [[_q select 0, _q select 1], true] call KJ_beam_fnSite;
        };
    };
    _r
};

// [[mouth, unit direction, drawn length] (KJ_beamGeo), the same of the pass before or [], aircraft only]
// call KJ_beam_fnTouchList : [visible length, [x, y, z] where the drawn core first meets the ground or [],
// [[object, [x, y, z] its point nearest the core], ...]]: everything the drawn beam touches: the core
// (KJ_beamT_coreR round the line, cut at its first ground contact) passing through a thing's box, swept
// from the pass before, and the splash (KJ_beamT_hitSplash) where it meets the ground. On the kaiju binary
// the engine answers (kjBeamTouch, Game/Kaiju/KaijuBeamMath.hpp); without it, KJ_beam_fnTouchStock.
KJ_beam_fnTouchList = {
    private ["_g", "_r"];
    if (isNil "KJ_beamTouchNative") then {
        KJ_beamTouchNative = false;
        if (isNil "KJ_native") then { KJ_native = false };
        if (KJ_native) then { KJ_beamTouchNative = (format ["%1", kjBeamTouchVersion]) != (format ["%1", KJ_noSuchVariable_]) };
        if (KJ_beamTouchNative) then { KJ_beam_fnTouchEngine = compile "kjBeamTouch _this" };
        logInfo format ["KJBEAM touch: engine %1", KJ_beamTouchNative];
    };
    _g = _this select 0;
    _r = [];
    if (KJ_beamTouchNative) then {
        _r = [KJ_beamOwner, _g select 0, _g select 1, _g select 2, KJ_beamT_coreR, KJ_beamT_hitSplash, _this select 1, _this select 2] call KJ_beam_fnTouchEngine;
        if ((count _r) != 3) then { _r = [0, [], []] };
    } else {
        _r = [_g, _this select 2] call KJ_beam_fnTouchStock;
    };
    _r
};

// [[mouth, unit direction, drawn length], aircraft only] call KJ_beam_fnTouchStock : KJ_beam_fnTouchList
// without the engine (the stock binary): the visible beam walked out in 4 m steps to the ground, and only
// the things whose position lies within the core and a metre of it.
KJ_beam_fnTouchStock = {
    private ["_g", "_m", "_u", "_len", "_vis", "_hit", "_out", "_s", "_px", "_py", "_pz", "_p", "_wx", "_wy", "_wz", "_t", "_d2", "_seen"];
    _g = _this select 0;
    _m = _g select 0;
    _u = _g select 1;
    _len = _g select 2;
    _vis = _len;
    _hit = [];
    _s = 4;
    while { ((count _hit) == 0) && (_s < (_len + 4)) } do {
        if (_s > _len) then { _s = _len };
        _px = (_m select 0) + (_u select 0) * _s;
        _py = (_m select 1) + (_u select 1) * _s;
        _pz = (_m select 2) + (_u select 2) * _s;
        if (_pz <= ([_px, _py] call KJ_beam_fnGround)) then { _vis = _s; _hit = [_px, _py, _pz] };
        _s = _s + 4;
    };
    _out = [];
    _seen = [];
    if (!(_this select 1)) then {
        _s = 0;
        while { _s <= _vis } do {
            _px = (_m select 0) + (_u select 0) * _s;
            _py = (_m select 1) + (_u select 1) * _s;
            _pz = (_m select 2) + (_u select 2) * _s;
            {
                if (!(_x in _seen)) then {
                    _p = getPosASL _x;
                    _wx = (_p select 0) - (_m select 0);
                    _wy = (_p select 1) - (_m select 1);
                    _wz = (_p select 2) + 1 - (_m select 2);
                    _t = _wx * (_u select 0) + _wy * (_u select 1) + _wz * (_u select 2);
                    if ((_t > 0) and (_t <= _vis)) then {
                        _d2 = _wx * _wx + _wy * _wy + _wz * _wz - _t * _t;
                        if (_d2 < ((KJ_beamT_coreR + 1) ^ 2)) then { _seen = _seen + [_x]; _out = _out + [[_x, _p]] };
                    };
                };
            } forEach (nearestObjects [[_px, _py, _pz - ([_px, _py] call KJ_beam_fnGround)], [], 4]);
            _s = _s + 4;
        };
    };
    [_vis, _hit, _out]
};

// [chest, unit direction, length, ground too]: everything the drawn beam touches right now
// (KJ_beam_fnTouch on each). [beam contact] The beam is the one KJ_beam_fnDraw last drew (KJ_beamGeo),
// not the arguments (kept for the callers, which pass what was just drawn); it is swept from the last pass
// (KJ_beamGeoPrev, when that pass is under half a second old). Without "ground too" (the sky phase) only
// aircraft are tested. Keeps KJ_beamVisLen and KJ_beamVisHit (where the drawn core meets the ground, or
// []) for the trail fire of this tick.
KJ_beam_fnBurn = {
    private ["_g", "_prev", "_res"];
    if (isNil "KJ_beamGeo") exitWith { KJ_beamVisHit = [] };
    _g = KJ_beamGeo;
    _prev = [];
    if (!(isNil "KJ_beamGeoPrev")) then { if ((time - KJ_beamGeoPrevT) < 0.5) then { _prev = KJ_beamGeoPrev } };
    _res = [_g, _prev, !(_this select 3)] call KJ_beam_fnTouchList;
    KJ_beamGeoPrev = _g;
    KJ_beamGeoPrevT = time;
    KJ_beamVisLen = _res select 0;
    KJ_beamVisHit = _res select 1;
    { if (!((_x select 0) in KJ_beamBurnt)) then { [_x select 0, _x select 1] call KJ_beam_fnTouch } } forEach (_res select 2);
};

// Brings down whatever is due to fall, and lights what it leaves: at the place kept when the beam
// touched it, the point of it the core touched (an object that is gone by now is dropped, never lit at
// [0, 0]), with KJ_beamT_razedStrength.
// [beam devastation] A building set alight (KJ_beam_fnIgniteHouse) falls only once the lane says it burns,
// or KJ_beamT_igniteWait seconds past its due time, so it burns as it falls; then it leans over
// (KJ_beam_fnBreak) for every kaiju. A thing with no class (a tree, a bush) the core touched higher than
// KJ_beamT_razedLow still burns at its contact point, with KJ_beamT_crownStrength (its crown's cell).
KJ_beam_fnDue = {
    private ["_keep", "_o", "_p", "_h", "_hold"];
    if ((count KJ_beamQueue) > 0) then {
        _keep = [];
        {
            _hold = false;
            if (((_x select 1) <= time) and ((count _x) > 4)) then {
                if ((_x select 4) > time) then {
                    if (!(isNull (_x select 0))) then { _hold = (([_x select 0, "state"] call KJ_beam_fnIgniteEngine) == 0) };
                    if (!_hold) then { _x set [4, 0] };
                } else {
                    if ((_x select 4) > 0) then { logInfo format ["KJBEAM devastate: %1 had not caught %2 s past its fall: it falls", _x select 0, KJ_beamT_igniteWait]; _x set [4, 0] };
                };
            };
            if (((_x select 1) <= time) and (!_hold)) then {
                _o = _x select 0;
                _p = [0, 0];
                if ((count _x) > 2) then { _p = _x select 2 };
                if (!(isNull _o)) then { if (((_p select 0) == 0) and ((_p select 1) == 0)) then { _p = getPos _o } };
                if ((!(isNull _o)) and ((damage _o) < 1)) then {
                    [_o, KJ_beamOwner] call KJ_fnKill;
                    if ((damage _o) >= 1) then {
                        KJ_beamRazed = KJ_beamRazed + 1;
                        // (only where the core touched it near the ground: a crown or a roof the beam passed over
                        // lights no ground fire under it, KJ_beamT_razedLow)
                        _h = 0; if ((count _x) > 3) then { _h = _x select 3 };
                        // [beam heat: the ground] with the 99999 degree beam the ground under a felled thing is one more
                        // point of its seared ground: its cell lights only if its fuel takes the flame (kjBeamGround),
                        // never a disc of every cell (a row of felled roadside trees made a row of fires)
                        if (call KJ_beam_fnHeatLane) then {
                            call compile format ["kjBeamGround [%1, %2, %1, %2, %3, 0, false]", _p select 0, _p select 1, KJ_beamT_coreR];
                        } else {
                        if (_h <= KJ_beamT_razedLow) then {
                            [[_p select 0, _p select 1], KJ_beamT_razedStrength, "razed"] call KJ_beam_fnIgnite
                        } else {
                            if (KJ_beamT_devastate and (!(isNull _o))) then { if ((typeOf _o) == "") then { [[_p select 0, _p select 1], KJ_beamT_crownStrength, "razed"] call KJ_beam_fnIgnite } };
                        };
                        };
                        // [garagon, fix round 2] a building the breath brought down leans over as it goes
                        // ([beam devastation] for every kaiju)
                        if (isNil "KJ_beamSpine") then { KJ_beamSpine = false };
                        if ((KJ_beamSpine or KJ_beamT_devastate) and (!(isNull _o))) then { [_o, 0.6] call KJ_beam_fnBreak };
                    };
                };
            } else {
                _keep = _keep + [_x];
            };
        } forEach KJ_beamQueue;
        KJ_beamQueue = _keep;
    };
};

// Puts out the fires and the smoke whose time is up.
KJ_beam_fnExpire = {
    private ["_keep"];
    _keep = [];
    {
        if ((_x select 2) <= time) then { if (!(isNull (_x select 0))) then { deleteVehicle (_x select 0) } };
        if ((_x select 4) <= time) then {
            if (!(isNull (_x select 3))) then { deleteVehicle (_x select 3) };
            if (!(isNull (_x select 0))) then { deleteVehicle (_x select 0) };
        } else {
            _keep = _keep + [_x];
        };
    } forEach KJ_beamSites;
    KJ_beamSites = _keep;
};

// [chest, level 0..4]: which furnace light burns (0 none, 1 ember .. 4 white).
KJ_beam_fnLight = {
    private ["_i", "_c", "_l"];
    _c = _this select 0;
    _i = 0;
    while { _i < (count KJ_beamLights) } do {
        _l = KJ_beamLights select _i;
        _l setPosASL _c;
        _l inflame ((_i + 1) == (_this select 1));
        _i = _i + 1;
    };
    KJ_beamLightLevel = _this select 1;
};

// ============================ [garagon] THE SPINE BREATH ============================
// Everything below is used only by the spine breath (fire.sqs, kjBreath = "spine": Garagon, fix
// round 2026-11-23). Dedushka's beam never calls it. Tuning: the KJ_beamT_* and KJ_beamH_* values in
// the spine block at the top of fire.sqs.

// [from, aim, length (0 or less: to the aim), strength 0..1]: the soft glow round the breath's hot core.
// Particles, not model faces: a particle never writes depth, so two layers of glow can never hide each
// other (the round 3 piece's crossed alpha planes did: the dark stair-stepped sliver, see build_breath in
// gen_kjbeam.py). Layers (KJ_beamH_layers): a tight blue-white glow hugging the core, a wider blue glow,
// a faint wide haze. Each starts a few metres ahead of the mouth so the open mouth stays in sight, and
// drifts a little along the breath, so it streams out of him. A particle comes no nearer the viewer than the
// mouth (KJ_beam_fnDropNear), so from behind him his body hides the glow near it.
KJ_beam_fnHalo = {
    private ["_c", "_a", "_len", "_q", "_dx", "_dy", "_dz", "_l", "_ux", "_uy", "_uz", "_m", "_p", "_j", "_lay", "_step", "_sz", "_col", "_al", "_life", "_sp", "_fl", "_va", "_f", "_w", "_fk"];
    if (isNil "KJ_beamH_layers") then {
        // [first metre, step, size at birth, size at death, [r, g, b], alpha, jitter, drift, flow along the breath m/s]
        KJ_beamH_layers = [[3, 3.5, 7, 9, [0.82, 0.92, 1], 0.58, 0.5, 0.4, 25], [6, 7, 15, 19, [0.55, 0.74, 1], 0.24, 1.5, 1.2, 25], [12, 16, 30, 40, [0.38, 0.55, 1], 0.07, 3, 2.5, 18]];
        KJ_beamH_life = 0.2
    };
    // [fix round 2] the shape along the breath: KJ_beamH_shape [share of the size at the mouth, metres over which
    // it widens to full, metres before the far end where it flares, flare factor, flicker (share)]. Unset: the
    // round 1 even width.
    if (isNil "KJ_beamH_shape") then { KJ_beamH_shape = [1, 1, 0, 1, 0] };
    _fk = 1 + (KJ_beamH_shape select 4) * (1 - random 2);
    _c = _this select 0;
    _a = _this select 1;
    _len = _this select 2;
    _q = _this select 3;
    // (optional) how fast the aim moves, [x, y, z] m/s: each particle moves with the part of the breath it
    // belongs to (a share of it by its distance along), so a sweeping breath leaves no trail of glow behind
    _va = [0, 0, 0];
    if ((count _this) > 4) then { _va = _this select 4 };
    _dx = (_a select 0) - (_c select 0);
    _dy = (_a select 1) - (_c select 1);
    _dz = (_a select 2) - (_c select 2);
    _l = sqrt (_dx * _dx + _dy * _dy + _dz * _dz);
    if (_l < 1) exitWith {};
    if ((_len <= 0) or (_len > _l)) then { _len = _l };
    _ux = _dx / _l;
    _uy = _dy / _l;
    _uz = _dz / _l;
    _life = KJ_beamH_life;
    {
        _lay = _x;
        _step = _lay select 1;
        _col = _lay select 4;
        _al = (_lay select 5) * _q;
        _j = _lay select 6;
        _sp = _lay select 7;
        _fl = _lay select 8;
        _m = (_lay select 0) + random _step;
        while { _m < _len } do {
            // the width here: narrower out of the mouth, widening to full, flaring before the far end
            _w = (KJ_beamH_shape select 0) + (1 - (KJ_beamH_shape select 0)) * _m / (KJ_beamH_shape select 1);
            if (_w > 1) then { _w = 1 };
            if ((KJ_beamH_shape select 2) > 0) then { if (_m > (_len - (KJ_beamH_shape select 2))) then { _w = _w * (1 + ((KJ_beamH_shape select 3) - 1) * (_m - _len + (KJ_beamH_shape select 2)) / (KJ_beamH_shape select 2)) } };
            _w = _w * _fk;
            _p = [(_c select 0) + _ux * _m + (_j - random (2 * _j)) * _w, (_c select 1) + _uy * _m + (_j - random (2 * _j)) * _w, (_c select 2) + _uz * _m + (_j - random (2 * _j)) * _w];
            _sz = (_lay select 2) * (0.85 + random 0.3) * _w;
            _f = _m / _l;
            [_m, ["\kjbeam\kjbeam_soft", "", "Billboard", 1, _life, _p call KJ_beam_fnDropPos, [_ux * _fl + (_sp - random (2 * _sp)) * _w + _f * (_va select 0), _uy * _fl + (_sp - random (2 * _sp)) * _w + _f * (_va select 1), _uz * _fl + (_sp - random (2 * _sp)) * _w + _f * (_va select 2)], 0, 1.275, 1, 0, [_sz, (_lay select 3) * (0.85 + random 0.3) * _w], [_col + [_al], _col + [_al * 0.85], _col + [0]], [0], 0, 0, "", ""]] call KJ_beam_fnDropNear;
            // (the step follows the width, so the narrow part near the mouth stays one smooth glow)
            _m = _m + _step * (0.35 + 0.65 * _w)
        }
    } forEach KJ_beamH_layers;
};

// kaiju -> [mouth, unit direction of the breath out of it]: the breath point in his current pose
// (kjPoint of gar_breath) and the direction to the point a metre ahead of it (gar_breath_dir), so the
// breath leaves where the head really is and points the way the head points. Without the points (stock
// binary, or a model without them): the breath point and his facing, level.
KJ_beam_fnMouth = {
    private ["_c", "_d", "_v", "_l", "_h"];
    _c = _this call KJ_beam_fnChest;
    _v = [];
    if (KJ_native and (KJ_beamDirPoint != "")) then {
        _d = kjPoint [_this, KJ_beamDirPoint];
        if ((count _d) == 3) then {
            _v = [(_d select 0) - (_c select 0), (_d select 1) - (_c select 1), (_d select 2) - (_c select 2)];
            _l = sqrt (((_v select 0) ^ 2) + ((_v select 1) ^ 2) + ((_v select 2) ^ 2));
            if (_l > 0.05) then { _v = [(_v select 0) / _l, (_v select 1) / _l, (_v select 2) / _l] } else { _v = [] }
        }
    };
    if ((count _v) != 3) then { _h = getDir _this; _v = [sin _h, cos _h, 0] };
    [_c, _v]
};

// object call KJ_beam_fnIsBuilding : true for a standing building the breath can bring down (a building
// with a class, map or mission, heavy enough to collapse as a building: the engine's own split at 10 t,
// kj\crush\init.sqf KJC_fnKind). Never a man, a vehicle, a tree block or one of the beam's own parts.
// getMass is asked only of a thing with a shape (on the stock engine it crashes on one without).
KJ_beam_fnIsBuilding = {
    private ["_o", "_t", "_n", "_l", "_ok"];
    _o = _this;
    _ok = false;
    if (!(isNull _o)) then {
        if ((getDammage _o) < 1) then {
            _t = typeOf _o;
            if (!(_t in KJ_beamOwnTypes)) then {
                if ((("Man" countType [_o]) == 0) and (("AllVehicles" countType [_o]) == 0) and (("Forest" countType [_o]) == 0)) then {
                    _n = format ["%1", _o];
                    _l = sizeofstr _n;
                    _ok = true;
                    if (_l >= 10) then { _ok = (substr [_n, _l - 10, _l]) != "<no shape>" };
                    if (_ok) then {
                        _ok = false;
                        // (a map object with no class is a forest block, a tree or a rock, never a house)
                        if ((_t != "") and (("Static" countType [_o]) > 0)) then { _ok = (getMass _o) >= (KJ_beamT_street select 5) }
                    }
                }
            }
        }
    };
    _ok
};

// [kaiju position, first target [x, y], first target object or objNull] call KJ_beam_fnStreet :
// the breath's path through a town, [[x, y, object or objNull], ...], first the target. When the target
// is a place, the nearest building to it is taken (within KJ_beamT_street select 6). Then the line of
// buildings beside it: every bearing out of the target (each 15 degrees) that runs across his view (not
// into the depth) is tried, the buildings within a street's half width of that line are taken in order
// along it, at least a gap apart, while the whole path stays inside the widest arc he sweeps; the
// bearing with the most buildings wins. That is a street, or the row of houses along one, in any town.
// With no building beside the target, the path is the target and a point on the ground beside it, so
// the breath still sweeps (and burns its line into the ground). KJ_beamT_street:
// [most buildings, how far from the target to look, street half width, least gap, widest arc in degrees,
//  least mass of a building in kg, how far from a target place its building may be].
KJ_beam_fnStreet = {
    private ["_k", "_t", "_to", "_cands", "_b0", "_best", "_bestScore", "_a", "_ux", "_uy", "_lat", "_pts", "_s", "_d", "_dx", "_dy", "_picked", "_lastS", "_i", "_j", "_m", "_tmp", "_score", "_r", "_arc", "_bs", "_bb", "_pos", "_near", "_nd", "_x0", "_y0"];
    _k = _this select 0;
    _t = _this select 1;
    _to = _this select 2;
    _r = KJ_beamT_street select 1;
    // the target: a building (or whatever object was named), or the building nearest the place
    if (isNull _to) then {
        _near = objNull;
        _nd = 1000000000;
        {
            if (_x call KJ_beam_fnIsBuilding) then {
                _d = ((getPos _x) select 0) - (_t select 0);
                _dy = ((getPos _x) select 1) - (_t select 1);
                _d = _d * _d + _dy * _dy;
                if (_d < _nd) then { _nd = _d; _near = _x }
            }
        } forEach (nearestObjects [[_t select 0, _t select 1, 0], [], KJ_beamT_street select 6]);
        if (!(isNull _near)) then { _to = _near; _t = getPos _near }
    };
    _x0 = _t select 0;
    _y0 = _t select 1;
    _b0 = ((_x0 - (_k select 0)) atan2 (_y0 - (_k select 1)));
    _cands = [];
    {
        if ((!(_x == _to)) and (_x call KJ_beam_fnIsBuilding)) then {
            _pos = getPos _x;
            _d = sqrt ((((_pos select 0) - (_k select 0)) ^ 2) + (((_pos select 1) - (_k select 1)) ^ 2));
            if ((_d >= KJ_beamT_rangeMin) and (_d <= KJ_beamT_rangeMax)) then { _cands = _cands + [_x] }
        }
    } forEach (nearestObjects [[_x0, _y0, 0], [], _r]);
    _best = [];
    _bestScore = -1;
    _a = 0;
    while { _a < 360 } do {
        _ux = sin _a;
        _uy = cos _a;
        _lat = abs (sin (_a - _b0));
        if (_lat >= 0.45) then {
            // the buildings along this line, nearest the target first
            _pts = [];
            {
                _pos = getPos _x;
                _dx = (_pos select 0) - _x0;
                _dy = (_pos select 1) - _y0;
                _s = _dx * _ux + _dy * _uy;
                _d = abs (_dx * _uy - _dy * _ux);
                if ((_s > 6) and (_d < (KJ_beamT_street select 2))) then { _pts = _pts + [[_s, _x]] }
            } forEach _cands;
            // (sorted by hand: the lists are short)
            _i = 0;
            while { _i < (count _pts) } do {
                _m = _i;
                _j = _i + 1;
                while { _j < (count _pts) } do { if (((_pts select _j) select 0) < ((_pts select _m) select 0)) then { _m = _j }; _j = _j + 1 };
                if (_m != _i) then { _tmp = _pts select _i; _pts set [_i, _pts select _m]; _pts set [_m, _tmp] };
                _i = _i + 1
            };
            _picked = [];
            _lastS = 0;
            {
                if (((count _picked) < ((KJ_beamT_street select 0) - 1)) and (((_x select 0) - _lastS) >= (KJ_beamT_street select 3))) then {
                    _pos = getPos (_x select 1);
                    _bb = ((_pos select 0) - (_k select 0)) atan2 ((_pos select 1) - (_k select 1));
                    _arc = abs ([_b0, _bb] call KJ_beam_fnTurn);
                    if (_arc <= (KJ_beamT_street select 4)) then { _picked = _picked + [_x select 1]; _lastS = _x select 0 }
                }
            } forEach _pts;
            _score = (count _picked) + 0.5 * _lat;
            if (_score > _bestScore) then { _bestScore = _score; _best = _picked; _bs = _a }
        };
        _a = _a + 15
    };
    _pts = [[_x0, _y0, _to]];
    { _pts = _pts + [[(getPos _x) select 0, (getPos _x) select 1, _x]] } forEach _best;
    if ((count _best) == 0) then {
        // nothing beside it: sweep across the view over the ground for a while
        _bs = _b0 + 90;
        _d = sqrt (((_x0 - (_k select 0)) ^ 2) + ((_y0 - (_k select 1)) ^ 2));
        _s = 0.35 * _d;
        if (_s > 120) then { _s = 120 };
        _pts = _pts + [[_x0 + _s * (sin _bs), _y0 + _s * (cos _bs), objNull]]
    };
    logInfo format ["KJBEAM street: target %1 (%2), line bearing %3, %4 more buildings %5, path %6", [_x0, _y0], typeOf _to, _bs, count _best, _best, _pts];
    _pts
};

// [[x, y, z above sea level], object or objNull] call KJ_beam_fnStrike : the breath lands. A white-blue
// flash, a burst of fire, debris thrown out and falling, a cloud of smoke, the ground shakes, and the
// thing it hit goes: a building collapses on the spot (the engine's own destruction), a vehicle is
// wrecked; a fire is left where the core touched it. KJ_beamStrikes counts them; KJ_beamStrikeLog has
// [time, type, damage after].
// [beam contact] The stop's object is taken only when the beam drawn now touches it (KJ_beam_fnTouchList on
// KJ_beamGeo): a vehicle that drove off while the breath hopped to where it stood, or a building the core
// passes over, is spared, and the strike is a ground strike. A ground strike lights its fire where the drawn
// beam meets the ground (none when it does not reach the ground).
KJ_beam_fnStrike = {
    private ["_p", "_o", "_g", "_i", "_v", "_a", "_s", "_big", "_hp", "_why", "_res", "_tq"];
    _p = _this select 0;
    _o = _this select 1;
    _big = 1;
    _res = [0, [], []];
    if (!(isNil "KJ_beamGeo")) then { _res = [KJ_beamGeo, [], false] call KJ_beam_fnTouchList };
    _tq = [];
    if (!(isNull _o)) then {
        { if ((_x select 0) == _o) then { _tq = _x select 1 } } forEach (_res select 2);
        if ((count _tq) == 0) then { logInfo format ["KJBEAM strike: the drawn breath does not touch %1 at %2: spared", typeOf _o, getPos _o]; _o = objNull };
    };
    [_p, 36, 14, 0.35, KJ_beamC_impact, 1] call KJ_beam_fnGlow;
    [_p, 22, 30, 0.9, [1, 0.8, 0.55], 0.75] call KJ_beam_fnGlow;
    // the fire burst: hot white to orange, rising and spreading
    _i = 0;
    while { _i < 16 } do {
        _a = random 360;
        _v = 5 + random 10;
        drop ["\kjbeam\kjbeam_glow", "", "Billboard", 1, 1 + random 1, _p call KJ_beam_fnDropPos, [_v * sin _a, _v * cos _a, 4 + random 12], 0, 1.275, 1, 0.3, [8 + random 6, 22 + random 12], [[1, 0.95, 0.8, 0.95], [1, 0.6, 0.18, 0.75], [0.6, 0.2, 0.05, 0]], [0], 0, 0, "", ""];
        _i = _i + 1
    };
    // burning pieces flung out and falling (they read at night where dark debris does not)
    _i = 0;
    while { _i < 14 } do {
        _a = random 360;
        _v = 7 + random 12;
        drop ["\kjbeam\kjbeam_glow", "", "Billboard", 1, 2 + random 1.5, _p call KJ_beam_fnDropPos, [_v * sin _a, _v * cos _a, 10 + random 14], 0, 30, 1, 0.02, [1.6, 1.2], [[1, 0.8, 0.4, 1], [1, 0.45, 0.1, 1], [0.6, 0.15, 0.02, 0]], [0], 0, 0, "", ""];
        _i = _i + 1
    };
    // debris: dark lumps thrown up and out, falling back
    _i = 0;
    while { _i < 16 } do {
        _a = random 360;
        _v = 6 + random 10;
        _s = 0.8 + random 1.6;
        drop ["cl_basic", "", "Billboard", 1, 2.2 + random 1.5, _p call KJ_beam_fnDropPos, [_v * sin _a, _v * cos _a, 8 + random 14], 0, 40, 1, 0.02, [_s, _s], [[0.09, 0.08, 0.07, 1], [0.12, 0.1, 0.09, 1], [0.12, 0.1, 0.09, 0]], [0], 0, 0, "", ""];
        _i = _i + 1
    };
    // smoke rolling up out of it ([fix round 2] it starts KJ_beamT_strikeSmoke [metres up, rise m/s] above the
    // hit and rises faster, so the breath still reaches its target in the clear instead of into a dark cloud)
    _s = [0, 2];
    if (!(isNil "KJ_beamT_strikeSmoke")) then { _s = KJ_beamT_strikeSmoke };
    _i = 0;
    while { _i < 5 } do {
        _g = 1;
        if ((count _s) > 2) then { _g = _s select 2 };
        [[(_p select 0) + 6 - random 12, (_p select 1) + 6 - random 12, (_p select 2) + (_s select 0) + random 4], 9 + random 4, (30 + random 12) * _g, (6 + random 3) * _g, 0.22 + random 0.08, 0.7, (_s select 1) + random 3] call KJ_beam_fnPuff;
        _i = _i + 1
    };
    [_p, 1.3, 1.2, 0.5 * KJ_heightM, 6 * KJ_heightM, 0] call KJ_fnShake;
    // [fix round 2] the hit kicks back up the breath into him
    if ((!(isNil "KJ_beamT_recoil")) and KJ_beamAimNative) then { _g = KJ_beamT_recoil select 2; [_g select 0, _g select 1, _g select 2, _g select 3] call KJ_beam_fnKick };
    // the place it hit: where the core touched the object, or where the drawn beam meets the ground
    _hp = [];
    if ((count (_res select 1)) == 3) then { _hp = [(_res select 1) select 0, (_res select 1) select 1] };
    _why = "razed";
    if (!(isNull _o)) then {
        _hp = [_tq select 0, _tq select 1];
        if ((("AllVehicles" countType [_o]) > 0) and (("Man" countType [_o]) == 0)) then { _why = "wreck" };
        // with the native fire lane on, a building takes the breath's heat while it still stands (once: one
        // the burn walk already touched has had it)
        if ((!KJ_beamT_devastate) and ((getDammage _o) < 1) and (!(_o in KJ_beamBurnt)) and (call KJ_beam_fnFireLane)) then { if (_o call KJ_beam_fnTakesHeat) then { [_hp, 1, "heat"] call KJ_beam_fnIgnite } };
    };
    // [beam devastation] a building the breath strikes is set alight now and falls (and leans) a beat later,
    // once it burns, through the fall queue (KJ_beam_fnTouch, KJ_beam_fnDue); a man or a vehicle goes at once
    if ((!(isNull _o)) and KJ_beamT_devastate) then {
        if (((getDammage _o) < 1) and (("AllVehicles" countType [_o]) == 0) and (("Man" countType [_o]) == 0)) then {
            if (!(_o in KJ_beamBurnt)) then { [_o, _tq] call KJ_beam_fnTouch };
            KJ_beamStrikeLog = KJ_beamStrikeLog + [[time, typeOf _o, getDammage _o]];
            _o = objNull;
        };
    };
    if (!(isNull _o)) then {
        if ((getDammage _o) < 1) then {
            [_o, _tq] call KJ_beam_fnHeatThing;
            [_o, KJ_beamOwner] call KJ_fnKill;
            KJ_beamBurnt = KJ_beamBurnt + [_o];
            if ((("AllVehicles" countType [_o]) > 0) and (("Man" countType [_o]) == 0)) then { KJ_beamWrecks = KJ_beamWrecks + 1 } else { if ((getDammage _o) >= 1) then { KJ_beamRazed = KJ_beamRazed + 1 } }
        };
        // [fix round 2] a building the breath hits breaks for all to see: the engine's own collapse only warps
        // the model a little (ObjTrash.cpp MakeDestroyed: up to a fifth lower, a little skew), so a low barn
        // still stood whole in v2 at 54.5 s; it is tipped over as well (KJ_beam_fnBreak)
        if ((("AllVehicles" countType [_o]) == 0) and (("Man" countType [_o]) == 0)) then { [_o, 0.15] call KJ_beam_fnBreak };
        KJ_beamStrikeLog = KJ_beamStrikeLog + [[time, typeOf _o, getDammage _o]]
    } else {
        if ((count _tq) == 0) then { KJ_beamStrikeLog = KJ_beamStrikeLog + [[time, "ground", -1]] };
    };
    KJ_beamStrikes = KJ_beamStrikes + 1;
    // [beam heat: the ground] a ground strike sears a wide blast mark and its fuel-richest cells flare (kjBeamGround)
    if ((count _hp) == 2) then {
        // (a struck building, tree or vehicle: its ground is a point of seared ground, its own fire the lane's)
        if ((!(isNull _o)) and (call KJ_beam_fnHeatLane)) then {
            call compile format ["kjBeamGround [%1, %2, %1, %2, %3, 0, false]", _hp select 0, _hp select 1, KJ_beamT_coreR];
        };
        if ((!(isNull _o)) and (call KJ_beam_fnHeatLane)) then {} else {
        if ((isNull _o) and (call KJ_beam_fnHeatLane)) then {
            _s = call compile format ["kjBeamGround [%1, %2, %1, %2, %3, %4, true]", _hp select 0, _hp select 1, KJ_beamT_coreR, KJ_beamT_hitSplash];
            KJ_beamIgnitions = KJ_beamIgnitions + [[_hp select 0, _hp select 1, 1, time]];
        } else { [_hp, 1, _why] call KJ_beam_fnIgnite };
        };
    };
};

// [a, b] call KJ_beam_fnDist3 : metres between two [x, y, z] points.
KJ_beam_fnDist3 = {
    sqrt (((((_this select 0) select 0) - ((_this select 1) select 0)) ^ 2) + ((((_this select 0) select 1) - ((_this select 1) select 1)) ^ 2) + ((((_this select 0) select 2) - ((_this select 1) select 2)) ^ 2))
};

// [x, y, object or objNull] (a stop of the path) call KJ_beam_fnStopAim : where the breath aims at it,
// [x, y, z above sea level]: a building's walls (KJ_beamT_aimUp over the ground), a vehicle's body
// (where it is now), or the ground (KJ_beamT_aimLow).
KJ_beam_fnStopAim = {
    private ["_o", "_x0", "_y0", "_h"];
    _o = _this select 2;
    _x0 = _this select 0;
    _y0 = _this select 1;
    _h = KJ_beamT_aimLow;
    if (!(isNull _o)) then {
        _h = KJ_beamT_aimUp;
        if (("AllVehicles" countType [_o]) > 0) then { _h = 1.6; _x0 = (getPos _o) select 0; _y0 = (getPos _o) select 1 }
    };
    [_x0, _y0, ([_x0, _y0] call KJ_beam_fnGround) + _h]
};

// [kaiju, mouth, breath direction, aim] call KJ_beam_fnSpineFx : what goes on every frame while the spine
// breath burns (fire.sqs, its dwell and sweep): the beam's loop and tremor, the particle glow, and every
// KJ_beamT_fxTick the burn along the line (KJ_beam_fnBurn), a small flare a few metres ahead of the mouth
// (the open mouth stays in sight), and where it lands its glow, sparks, steam, the light (KJ_bsHit) and
// the line it burns into the ground. Its clocks are the KJ_bs* globals fire.sqs sets.
KJ_beam_fnSpineFx = {
    private ["_k", "_c", "_d", "_a", "_g", "_f", "_h"];
    _k = _this select 0;
    _c = _this select 1;
    _d = _this select 2;
    _a = _this select 3;
    _h = KJ_bsHgt;
    if (time >= KJ_bsLoopAt) then { KJ_bsLoopAt = time + KJ_beamT_loopSnd; KJ_beamSnd = KJ_beamSnd + [["KJ_BeamLoop", time]]; [_k, "KJ_BeamLoop", "", 7, 0.6] exec "kj\roar\snd.sqs" };
    if (time >= KJ_bsShakeAt) then { KJ_bsShakeAt = time + 0.9; [getPos _k, KJ_beamT_shake select 3, 1.1, 1.5 * _h, 14 * _h, 0] call KJ_fnShake };
    if (time >= KJ_bsHaloAt) then {
        // the aim's speed since the last puff of glow (the glow moves with the sweep)
        _g = [0, 0, 0];
        if ((count KJ_bsAimPrev) == 4) then { _f = time - (KJ_bsAimPrev select 3); if (_f > 0.01) then { _g = [((_a select 0) - (KJ_bsAimPrev select 0)) / _f, ((_a select 1) - (KJ_bsAimPrev select 1)) / _f, ((_a select 2) - (KJ_bsAimPrev select 2)) / _f] } };
        KJ_bsAimPrev = [_a select 0, _a select 1, _a select 2, time];
        KJ_bsHaloAt = time + KJ_beamT_haloTick;
        [_c, _a, 0, 1, _g] call KJ_beam_fnHalo
    };
    // [fix round 2] the breath shoves him back now and then while it burns (KJ_beamT_recoil select 1:
    // [least, most seconds between, least, most degrees up, degrees either side, seconds up, seconds back])
    if ((!(isNil "KJ_beamT_recoil")) and KJ_beamAimNative) then {
        if (isNil "KJ_bsShoveAt") then { KJ_bsShoveAt = 0 };
        if (time >= KJ_bsShoveAt) then {
            _g = KJ_beamT_recoil select 1;
            KJ_bsShoveAt = time + (_g select 0) + random ((_g select 1) - (_g select 0));
            [(_g select 4) - random (2 * (_g select 4)), (_g select 2) + random ((_g select 3) - (_g select 2)), _g select 5, _g select 6] call KJ_beam_fnKick
        }
    };
    if (time >= KJ_bsTick) then {
        KJ_bsTick = time + KJ_beamT_fxTick;
        [_c, KJ_beamDir, KJ_beamLen, true] call KJ_beam_fnBurn;
        _g = (KJ_beamT_mouthFire select 0) * (0.85 + random 0.3);
        _f = KJ_beamT_mouthFire select 1;
        [[(_c select 0) + (_d select 0) * _f, (_c select 1) + (_d select 1) * _f, (_c select 2) + (_d select 2) * _f], _g, _g * 0.7, 0.22, KJ_beamC_fire, 0.9] call KJ_beam_fnGlow;
        [_c, 2, 2, 6, 3] call KJ_beam_fnSparks;
        // [fix round 2] where it lands: a hot white-blue splash with a wide fin-blue glow round it, blue-white
        // spray, and only pale steam (the dark puff each tick left a trail of dark dots along the swept ground
        // that cut the end of the breath into beads, v2 38 to 39 s)
        [_a, (9 + random 5) * KJ_beamT_burnRadius / 10, 5 * KJ_beamT_burnRadius / 10, 0.25, KJ_beamC_impact, 1] call KJ_beam_fnGlow;
        if (!(isNil "KJ_beamT_splash")) then {
            [_a, (KJ_beamT_splash select 0) * (0.85 + random 0.3), (KJ_beamT_splash select 1), 0.3, KJ_beamC_halo, KJ_beamT_splash select 2] call KJ_beam_fnGlow
        };
        [_a, 5, 1.5, 9, 7] call KJ_beam_fnSparks;
        _f = 0.15;
        if (!(isNil "KJ_beamT_impactSteam")) then { _f = KJ_beamT_impactSteam };
        [_a, 3, 12, 4, _f, 0.5, 5] call KJ_beam_fnPuff;
        if (!(isNull KJ_bsHit)) then { KJ_bsHit setPosASL [_a select 0, _a select 1, (_a select 2) + 3] };
        // the breath's lights (kaiju binary): one just ahead of the mouth (his face, arms and chest take it), one a
        // share of the way along the breath (the ground under it and his body)
        if (KJ_native and (!(isNil "KJ_beamT_lights"))) then { [_k, _c, _d, _a] call KJ_beam_fnLights };
        if (!(isNil "KJ_beamT_groundGlow")) then { [_k, _c, _a] call KJ_beam_fnGroundGlow };
        [_a, 0.4, "trail", _c] call KJ_beam_fnIgnite
    };
};

// [mouth, breath direction, 0..1 how far into the inhale] call KJ_beam_fnInhale : [fix round 2] cold motes
// drawn from the air ahead of him into the mouth, more and brighter as the ignition nears (KJ_beamT_inhale).
// Each starts somewhere in the half space ahead of the mouth and flies straight in, arriving as it fades.
KJ_beam_fnInhale = {
    private ["_c", "_d", "_q", "_n", "_i", "_r", "_v", "_l", "_p", "_t", "_col", "_s"];
    _c = _this select 0;
    _d = _this select 1;
    _q = _this select 2;
    if (_q < 0) then { _q = 0 };
    if (_q > 1) then { _q = 1 };
    // (this binary has no floor: n - n mod 1)
    _n = (KJ_beamT_inhale select 1) * (0.3 + 0.7 * _q) + random 1;
    _n = _n - (_n mod 1);
    _t = KJ_beamT_inhale select 3;
    _s = KJ_beamT_inhale select 4;
    _col = KJ_beamC_halo;
    _i = 0;
    while { _i < _n } do {
        _r = ((KJ_beamT_inhale select 2) select 0) + random (((KJ_beamT_inhale select 2) select 1) - ((KJ_beamT_inhale select 2) select 0));
        // a direction mostly ahead, spread wide
        _v = [(_d select 0) + 1.4 - random 2.8, (_d select 1) + 1.4 - random 2.8, (_d select 2) + 0.9 - random 1.8];
        _l = sqrt (((_v select 0) ^ 2) + ((_v select 1) ^ 2) + ((_v select 2) ^ 2));
        if (_l < 0.1) then { _v = _d; _l = 1 };
        _p = [(_c select 0) + (_v select 0) * _r / _l, (_c select 1) + (_v select 1) * _r / _l, (_c select 2) + (_v select 2) * _r / _l];
        drop ["\kjbeam\kjbeam_glow", "", "Billboard", 1, _t, _p call KJ_beam_fnDropPos, [((_c select 0) - (_p select 0)) / _t, ((_c select 1) - (_p select 1)) / _t, ((_c select 2) - (_p select 2)) / _t], 0, 1.275, 1, 0, [_s select 0, _s select 1], [_col + [0], _col + [0.5 + 0.4 * _q], [0.85, 0.94, 1, 0]], [0], 0, 0, "", ""];
        _i = _i + 1
    };
};

// [yaw degrees, pitch degrees, seconds to reach it, seconds to settle] call KJ_beam_fnKick : one recoil kick of
// his head and upper body through the aim layer (laid on the aim by KJ_beam_fnAim).
KJ_beam_fnKick = {
    if (isNil "KJ_beamRecoil") then { KJ_beamRecoil = [] };
    KJ_beamRecoil = KJ_beamRecoil + [[time, _this select 0, _this select 1, _this select 2, _this select 3]];
    if (isNil "KJ_beamKickLog") then { KJ_beamKickLog = [] };
    KJ_beamKickLog = KJ_beamKickLog + [[time, _this select 0, _this select 1]];
};

// call KJ_beam_fnRecoil : [yaw, pitch] of every kick still going (up over its rise, eased back over its
// settle); spent kicks are dropped.
KJ_beam_fnRecoil = {
    private ["_y", "_p", "_keep", "_t", "_f", "_u"];
    _y = 0;
    _p = 0;
    _keep = [];
    {
        _t = time - (_x select 0);
        if (_t < ((_x select 3) + (_x select 4))) then {
            _keep = _keep + [_x];
            if (_t < (_x select 3)) then { _f = _t / (_x select 3); _f = _f * (2 - _f) } else { _u = (_t - (_x select 3)) / (_x select 4); _f = (1 - _u) * (1 - _u) };
            _y = _y + (_x select 1) * _f;
            _p = _p + (_x select 2) * _f
        }
    } forEach KJ_beamRecoil;
    KJ_beamRecoil = _keep;
    [_y, _p]
};

// [kaiju, mouth, breath direction, aim] call KJ_beam_fnLights : the breath's point lights in the fin colour,
// set where they belong now (kjLight with a model offset, called again in place), so its light falls on the
// FRONT of him from the breath's side: his face, arms and chest. KJ_beamT_lights: [[metres ahead of the mouth
// along the breath, metres below the mouth, [r, g, b], brightness], ...] (slot "breath", then "breathmid").
// v3 take (fix round 2): a light 45% of the way along the breath and a strong colour washed his whole hide a
// flat pale grey (the engine adds 0.15 of a light's colour as ambient, which ignores the facing), so the lights
// now sit just ahead of and under the mouth, small and saturated. A brightness of 0 leaves the slot dark.
// Flickers a little with the breath.
KJ_beam_fnLights = {
    private ["_k", "_c", "_d", "_a", "_e", "_p", "_fl", "_i", "_sl"];
    _k = _this select 0;
    _c = _this select 1;
    _d = _this select 2;
    _a = _this select 3;
    _fl = 0.85 + random 0.3;
    _sl = ["breath", "breathmid"];
    _i = 0;
    while { (_i < (count KJ_beamT_lights)) and (_i < 2) } do {
        _e = KJ_beamT_lights select _i;
        if ((_e select 3) > 0) then {
            _p = [(_c select 0) + (_d select 0) * (_e select 0), (_c select 1) + (_d select 1) * (_e select 0), (_c select 2) + (_d select 2) * (_e select 0) - (_e select 1)];
            kjLight [_k, _sl select _i, [_k, _p] call KJ_beam_fnToModel, _e select 2, (_e select 3) * _fl]
        } else {
            kjLight [_k, _sl select _i, [0, 0, 0], [0, 0, 0], 0]
        };
        _i = _i + 1
    };
};

// [kaiju, mouth, aim] call KJ_beam_fnGroundGlow : [fix round 2, v3 take] the breath's light on the ground. The
// engine lights only his own mesh by day (lightDay), so the ground gets faint fin-blue glow sprites: under the
// first stretch of the breath out from his feet, and in a pool round where it lands. Each sprite is centred
// below the ground (KJ_beamT_groundGlow select 4: that share of its size), so the ground hides its lower part and
// only a low dome of light shows on the grass; from behind him his legs hide it (KJ_beam_fnDropNear).
// Short-lived, redrawn every pass. KJ_beamT_groundGlow: [[metres from his feet where the stretch starts, where
// it ends, sprites on it], metres across, alpha, seconds, share sunk, [sprites at the impact, metres round it, metres across there]].
KJ_beam_fnGroundGlow = {
    private ["_k", "_c", "_a", "_g", "_kp", "_dx", "_dy", "_l", "_ux", "_uy", "_i", "_m", "_x0", "_y0", "_sz", "_r", "_t", "_col", "_im"];
    _k = _this select 0;
    _c = _this select 1;
    _a = _this select 2;
    _g = KJ_beamT_groundGlow;
    _col = KJ_beamC_halo;
    _kp = getPosASL _k;
    _dx = (_a select 0) - (_kp select 0);
    _dy = (_a select 1) - (_kp select 1);
    _l = sqrt (_dx * _dx + _dy * _dy);
    if (_l < 1) exitWith {};
    _ux = _dx / _l;
    _uy = _dy / _l;
    _i = 0;
    while { _i < ((_g select 0) select 2) } do {
        _m = ((_g select 0) select 0) + random (((_g select 0) select 1) - ((_g select 0) select 0));
        if (_m < _l) then {
            _x0 = (_kp select 0) + _ux * _m + 3 - random 6;
            _y0 = (_kp select 1) + _uy * _m + 3 - random 6;
            _sz = (_g select 1) * (0.8 + random 0.4);
            [_m, ["\kjbeam\kjbeam_soft", "", "Billboard", 1, _g select 3, [_x0, _y0, ([_x0, _y0] call KJ_beam_fnGround) - (_g select 4) * _sz] call KJ_beam_fnDropPos, [0, 0, 0], 0, 1.275, 1, 0, [_sz, _sz], [_col + [0], _col + [_g select 2], _col + [0]], [0], 0, 0, "", ""]] call KJ_beam_fnDropNear
        };
        _i = _i + 1
    };
    _im = _g select 5;
    _i = 0;
    while { _i < (_im select 0) } do {
        _r = random (_im select 1);
        _t = random 360;
        _x0 = (_a select 0) + _r * (sin _t);
        _y0 = (_a select 1) + _r * (cos _t);
        _sz = (_im select 2) * (0.8 + random 0.4);
        drop ["\kjbeam\kjbeam_soft", "", "Billboard", 1, _g select 3, [_x0, _y0, ([_x0, _y0] call KJ_beam_fnGround) - (_g select 4) * _sz] call KJ_beam_fnDropPos, [0, 0, 0], 0, 1.275, 1, 0, [_sz, _sz], [_col + [0], _col + [_g select 2], _col + [0]], [0], 0, 0, "", ""];
        _i = _i + 1
    };
};

// [kaiju] call KJ_beam_fnLightsOff : the breath's lights out
KJ_beam_fnLightsOff = {
    if (KJ_native) then {
        kjLight [_this select 0, "breath", [0, 0, 0], [0, 0, 0], 0];
        kjLight [_this select 0, "breathmid", [0, 0, 0], [0, 0, 0], 0];
    };
};

// [unit, [x, y, z above sea level]] call KJ_beam_fnToModel : [right, forward, up] from his feet in his frame
// (the kjLight offset convention)
KJ_beam_fnToModel = {
    private ["_u", "_p", "_o", "_d", "_dx", "_dy"];
    _u = _this select 0;
    _p = _this select 1;
    _o = getPosASL _u;
    _d = getDir _u;
    _dx = (_p select 0) - (_o select 0);
    _dy = (_p select 1) - (_o select 1);
    [_dx * (cos _d) - _dy * (sin _d), _dx * (sin _d) + _dy * (cos _d), (_p select 2) - (_o select 2)]
};

// [kaiju, aim [x, y, z above sea level]] call KJ_beam_fnAim : the head drives the breath. With the
// engine's aim layer (kjVersion 4) his head, neck and upper body turn to the aim; else, when his moves
// class has the ANIM lane's hold clips (GarBeamHoldL / C / R, 18 degrees each way, leaning in), the one
// nearest the aim is played and the moves blend over 2 s; else nothing (the breath still leaves from the
// real mouth).
// KJ_beamAimLog: [[time, how, yaw, pitch], ...] each change of how.
KJ_beam_fnAim = {
    private ["_k", "_a", "_c", "_dx", "_dy", "_dz", "_yaw", "_pit", "_how", "_mv", "_h", "_mo", "_m", "_d", "_ey", "_ep", "_ag", "_cy", "_cp"];
    _k = _this select 0;
    _a = _this select 1;
    _c = getPosASL _k;
    _dx = (_a select 0) - (_c select 0);
    _dy = (_a select 1) - (_c select 1);
    _h = KJ_beamT_aimFrom;
    _dz = (_a select 2) - ((_c select 2) + _h);
    // where the aim lies from his body: off his facing (+ = to his right) and up or down
    _yaw = [getDir _k, _dx atan2 _dy] call KJ_beam_fnTurn;
    _pit = _dz atan2 (sqrt (_dx * _dx + _dy * _dy));
    _how = "none";
    if (KJ_beamAimNative) then {
        _how = "layer";
        // the aim layer turns the head over the clip's own pose, so it is steered by what is still
        // wrong: the angle between the mouth's own line now and the line from the mouth to the aim is
        // added to where the layer is now (kjAimGet), every KJ_beamT_aimStep seconds, eased
        if (time >= KJ_beamAimNext) then {
            KJ_beamAimNext = time + KJ_beamT_aimStep;
            _mo = _k call KJ_beam_fnMouth;
            _m = _mo select 0;
            _d = _mo select 1;
            _dx = (_a select 0) - (_m select 0);
            _dy = (_a select 1) - (_m select 1);
            _dz = (_a select 2) - (_m select 2);
            _ey = [(_d select 0) atan2 (_d select 1), _dx atan2 _dy] call KJ_beam_fnTurn;
            _ep = (_dz atan2 (sqrt (_dx * _dx + _dy * _dy))) - ((_d select 2) atan2 (sqrt (((_d select 0) ^ 2) + ((_d select 1) ^ 2))));
            _ag = call compile "kjAimGet _k";
            _cy = 0;
            _cp = 0;
            if ((count _ag) >= 2) then { _cy = _ag select 0; _cp = _ag select 1 };
            _cy = _cy + _ey;
            _cp = _cp + _ep;
            if (_cy > (KJ_beamT_aimMax select 0)) then { _cy = KJ_beamT_aimMax select 0 };
            if (_cy < (0 - (KJ_beamT_aimMax select 0))) then { _cy = 0 - (KJ_beamT_aimMax select 0) };
            if (_cp > (KJ_beamT_aimMax select 1)) then { _cp = KJ_beamT_aimMax select 1 };
            if (_cp < (0 - (KJ_beamT_aimMax select 1))) then { _cp = 0 - (KJ_beamT_aimMax select 1) };
            // [fix round 2] the recoil (KJ_beam_fnRecoil): kicks laid on top of the aim. The aim itself stays
            // right: it is worked out from the layer's angle now plus what the mouth's line still misses, so a
            // kick in the layer does not pull the aim off (the beam is drawn from the mouth to the target, the
            // head and chest jolt round it)
            _ag = [0, 0];
            if (!(isNil "KJ_beamRecoil")) then { _ag = call KJ_beam_fnRecoil };
            _ep = KJ_beamT_aimEase;
            if (((abs (_ag select 0)) + (abs (_ag select 1))) > 0.05) then { _ep = 1.5 * KJ_beamT_aimStep };
            call compile format ["kjAim [_k, %1, %2, %3]", _cy + (_ag select 0), _cp + (_ag select 1), _ep];
            KJ_beamAimCmd = [_cy, _cp, _ey, _ag select 0, _ag select 1]
        }
    } else {
        if ((count KJ_beamHolds) == 3) then {
            _how = "clips";
            _mv = KJ_beamHolds select 1;
            if (_yaw < (0 - (KJ_beamT_holdSide))) then { _mv = KJ_beamHolds select 0 };
            if (_yaw > KJ_beamT_holdSide) then { _mv = KJ_beamHolds select 2 };
            // (a hold clip lasts one 2.4 s cycle and playMove queues first in, first out: queue one
            // cycle at a time, again as it runs out, or the next one at once when the aim changes side)
            if ((_mv != KJ_beamHoldNow) or (time >= KJ_beamHoldAt)) then { KJ_beamHoldNow = _mv; KJ_beamHoldAt = time + KJ_beamT_holdCycle; _k playMove _mv }
        }
    };
    if ((count KJ_beamAimLog) == 0) then { KJ_beamAimLog = [[time, _how, _yaw, _pit]] } else { if (((KJ_beamAimLog select ((count KJ_beamAimLog) - 1)) select 1) != _how) then { KJ_beamAimLog = KJ_beamAimLog + [[time, _how, _yaw, _pit]] } };
    KJ_beamAimNow = [_yaw, _pit];
};

// ======================= [garagon, fix round 2, 2026-11-26] EVERY HOUSE IT HITS BREAKS =======================

// [object, seconds to wait] call KJ_beam_fnBreak : a building the spine breath destroyed leans over and
// settles (kj\beam\break.sqs), tipped away from him, so it reads as broken whatever the engine's collapse
// does to its model. Only a building (a static of KJ_beamT_break select 3 kg or more, not a tree, a man or
// a vehicle), once. A map building cannot be moved, but it can be turned (setVectorDirAndUp), and the
// engine keeps a destroyed model's points on the ground as it turns, so it leans into the ground.
KJ_beam_fnBreak = {
    private ["_o", "_ok", "_t"];
    _o = _this select 0;
    _ok = false;
    if (isNil "KJ_beamT_break") exitWith {};
    if (isNil "KJ_beamBroken") then { KJ_beamBroken = [] };
    if (!(isNull _o)) then {
        if (!(_o in KJ_beamBroken)) then {
            _t = typeOf _o;
            if ((_t != "") and (!(_t in KJ_beamOwnTypes))) then {
                if ((("Static" countType [_o]) > 0) and (("Forest" countType [_o]) == 0) and (("Man" countType [_o]) == 0) and (("AllVehicles" countType [_o]) == 0)) then {
                    _ok = (getMass _o) >= (KJ_beamT_break select 3)
                }
            }
        }
    };
    if (_ok) then {
        KJ_beamBroken = KJ_beamBroken + [_o];
        [_o, _this select 1, KJ_beamOwner] exec "kj\beam\break.sqs"
    };
};

// (the beam devastation's settings, should a caller use these functions before kj\beam\fire.sqs sets them)
if (isNil "KJ_beamT_devastate") then { KJ_beamT_devastate = true; KJ_beamT_igniteWait = 3; KJ_beamT_crownStrength = 0 };
if (isNil "KJ_beamT_heatDwell") then { KJ_beamT_heatDwell = 0.1 };
if (isNil "KJ_beamT_ground") then { KJ_beamT_ground = [0.7, 1.8, 1.5] };

KJ_beamFnsLoaded = true;
