// Bonfire trailer kit: THE HERO (kit\HERO.md). Every crew uses this file unchanged, so the hero is the same man
// in every scene: a local turned fighter in civilian work clothes and a cap, the old hunting rifle.
// Loaded by the take header (promolib60.header): call compile preprocessFile "hero.sqf"
//
//   _u = [pos, dir, group or side] call udHero        -> the unit (also in udHeroU)
//   e.g. hero = [[7120, 6050, 0], 270, resistance] call udHero
//
// pos is getPos order [east, north, metres above the ground]. A side makes a new group of that side; pass a group to
// put him in a squad (he does not lead it unless he is its first unit). He is added to CC_KEEP so civclear.sqs
// never deletes him, and he cannot be hurt unless UD_HERO_MORTAL is true before the call.
// Walk him with kjSteer [hero, pos, "walk" | "slow" | "fast", arrive metres, clip rate] (psSteer in promo_lib.sqf),
// never doMove jogs (#222). Rifle lowered (walk, jog): setUnitPos "AUTO" + group "SAFE" (the default for a new
// group). Rifle raised (tactical advance, sprint under fire): (group hero) setBehaviour "AWARE". HERO.md has the notes.

UD_HERO_CLASS = "Civilian";             // chosen in the hero probe (HERO.md): pale grey-blue work shirt, dark trousers
UD_HERO_FACE = "Face2";                 // face lineup (HERO.md): dark hair, stubble; also CfgIdentities >> UDHero >> face in every PromoBase description.ext
UD_HERO_IDENTITY = "UDHero";
UD_HERO_WEAPON = "Kozlice";             // the stock hunting gun (kozl.pbo), the oldest rifle the game has
UD_HERO_MUZZLE = "KozliceBallMuzzle";   // single ball rounds, the rifle barrel
UD_HERO_MAGS = ["KozliceBall", "KozliceBall", "KozliceBall", "KozliceBall", "KozliceBall", "KozliceBall", "KozliceShell"];
if (isNil "UD_HERO_MORTAL") then { UD_HERO_MORTAL = false };
if (isNil "CC_KEEP") then { CC_KEEP = [] };
udHeroU = objNull;

// [class, pos, dir, group or side] call udHeroAs -> a unit of that class kitted as the hero (the probe's candidates)
udHeroAs = {
    private ["_c", "_p", "_d", "_g", "_s", "_u", "_new"];
    _c = _this select 0; _p = _this select 1; _d = _this select 2; _g = _this select 3;
    _s = format ["%1", _g];
    _new = false;
    if (_s in ["WEST", "EAST", "GUER", "CIV", "LOGIC", "RESISTANCE", "CIVILIAN"]) then { _g = createGroup _g; _new = true };
    udHeroU = objNull;
    _c createUnit [_p, _g, "udHeroU = this", 0.8, "SERGEANT"];
    _u = udHeroU;
    if (!(isNull _u)) then {
        removeAllWeapons _u;
        { _u addMagazine _x } forEach UD_HERO_MAGS;
        _u addWeapon UD_HERO_WEAPON;
        _u selectWeapon UD_HERO_MUZZLE;
        _u setIdentity UD_HERO_IDENTITY;
        _u setFace UD_HERO_FACE;
        _u setPos _p;
        _u setDir _d;
        if (!UD_HERO_MORTAL) then { _u allowDammage false };
        // the relaxed carry: unit position AUTO and a SAFE group walk him with the rifle lowered (ManPosStand);
        // setUnitPos "UP" or an AWARE / COMBAT group raise it (the hunched aimed walk). See HERO.md.
        _u setUnitPos "AUTO";
        if (_new) then { (group _u) setBehaviour "SAFE"; (group _u) setSpeedMode "LIMITED" };
        CC_KEEP set [count CC_KEEP, _u];
        logInfo format ["PROMO hero %1 class %2 at %3 dir %4 side %5 weapon %6 group %7", _u, _c, getPos _u, getDir _u, side _u, primaryWeapon _u, _s];
    } else {
        logInfo format ["PROMO hero FAILED class %1 group %2", _c, _s];
    };
    _u
};

// [pos, dir, group or side] call udHero -> THE HERO
udHero = { [UD_HERO_CLASS, _this select 0, _this select 1, _this select 2] call udHeroAs };
