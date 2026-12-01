// Bonfire trailer kit: film-set lighting presets on the engine's film lights (filmLight* commands, video-production
// engine with the film-lights patch; crews' guide: production\kit\FILM-LIGHTS.md).
// Load after promo_lib.sqf (it uses psGnd):   call compile preprocessFile "film_lights.sqf"
//
// Film lights are invisible: no flare, no glow, no source in frame. They light surfaces only (not smoke or the air).
// Positions are getPos order [east, north, metres above the ground].
//
// Levels are in STOPS against the frame's exposure (filmLightMeter): 0 = a face lit to a good mid tone at this frame's
// exposure, +1 twice that, -2 a quarter. The same stops read alike by day, at dusk and at night because the meter
// carries the camera's exposure. Set the lights once the scene has settled (the meter follows the camera).
//
// The subject is an OBJECT (a unit is lit at its head, FL_HEAD = 1.55 m; for a spot on the ground use
// [pos] call flMark, an invisible helper). The camera is an object (PC_CAM).
//
//   _h = [subject, camera, keyStops, colours, options] call flThreePoint   -> [key, fill, rim] handles
//        colours: [key, fill, rim]: names, kelvin numbers or [r, g, b]; default ["daylight", "daylight", "daylight"]
//        options: [side, follow, keyDist, shadow, aimHeight]: side 1 = key on camera-left of the subject as the
//                 camera sees him, -1 camera-right; follow true = the lights ride on the subject (they keep their
//                 angles to him as he walks); keyDist metres (default 3); shadow true = the key casts a shadow
//                 (night only); aimHeight metres above the subject's origin (default FL_HEAD)
//   [subject, camera, stops, colour, options] call flKey / flFill / flRim / flKicker   -> one handle
//   [object, stops, colour, size] call flPractical      -> a boost round a practical (default "fire", restrained)
//   [subject, camera, stops] call flBounce              -> a large soft fill from low in front (default -1.5 stops)
//   [subject, bearing, stops] call flMoonKey            -> a high, cool, soft key from far off at that compass bearing
//   [handle, stops, seconds] call flFade                -> eases a preset's light to a new level (simulation seconds)
//   [] call flClear                                     -> removes every film light
//
// Colour rules (Bonfire): daylight sources for keys and fills (FL_DAYLIGHT), "moonlight" for night keys, "fire" or
// "candle" only for a practical's boost, and restrained. No amber, gold or orange look.

FL_DAYLIGHT = ["noon", "daylight", "overcast", "shade"];
FL_FIRE = "fire";
FL_MOON = "moonlight";
// The screen level stops 0 aims a white surface at (linear), from the night calibration (FILM-LIGHTS.md).
FL_K0 = 0.45;
// Ratios of the three-point preset (stops against the key): fill a quarter, rim a little over the key.
FL_FILL_STOPS = -2;
FL_RIM_STOPS = 0.5;
FL_HEAD = 1.55;
if (isNil "FL_LOG") then { FL_LOG = true };
// [handle, intensity at stops 0] of every preset light (flFade)
FL_REG = [];

// [stops, distance, size] call flIntensity -> the light's intensity (irradiance at 1 m) for that level at that distance
flIntensity = {
    private ["_m", "_k", "_e", "_d", "_s"];
    _m = filmLightMeter; _k = _m select 0;
    if (_k <= 0) then { _k = 1 };
    _e = FL_K0 * (2 ^ (_this select 0)) / _k;
    _d = _this select 1; _s = _this select 2;
    _e * (_s * _s + _d * _d) / (_s * _s + 1)
};

// [pos] call flMark -> an invisible helper object standing at [east, north, height] (a subject that is not a unit)
flMark = {
    private ["_o", "_p"];
    _p = _this select 0;
    _o = "HeliHEmpty" createVehicle [_p select 0, _p select 1, 0];
    _o setPos [_p select 0, _p select 1, 0];
    _o
};

// [from, to] call flAz -> compass bearing (deg) from `from` to `to`
flAz = { (((_this select 1) select 0) - ((_this select 0) select 0)) atan2 (((_this select 1) select 1) - ((_this select 0) select 1)) };

// [at, bearing, distance, height] call flPlace -> [east, north, height above the ground there]; `height` is over the
// ground under `at` (the subject's), so a key keeps its angle on a slope (psGnd: promo_lib.sqf)
flPlace = {
    private ["_a", "_b", "_d", "_e", "_n"];
    _a = _this select 0; _b = _this select 1; _d = _this select 2;
    _e = (_a select 0) + _d * (sin _b); _n = (_a select 1) + _d * (cos _b);
    [_e, _n, (_this select 3) + ([_a select 0, _a select 1] call psGnd) - ([_e, _n] call psGnd)]
};

// [subject, worldPos, follow] call flWhere -> a where for filmLightCreate: the world position, or (follow) the same
// point as a model offset riding on the subject
flWhere = {
    private ["_o", "_w", "_p", "_dx", "_dy", "_h"];
    _o = _this select 0; _w = _this select 1;
    if (!(_this select 2)) then { _w } else {
        _p = getPos _o; _h = getDir _o;
        _dx = (_w select 0) - (_p select 0); _dy = (_w select 1) - (_p select 1);
        [_o, [_dx * (cos _h) - _dy * (sin _h), _dx * (sin _h) + _dy * (cos _h),
              ((_w select 2) + ([_w select 0, _w select 1] call psGnd)) - ((_p select 2) + ([_p select 0, _p select 1] call psGnd))]]
    }
};

// [subject, camera, options] call flGeo -> [at, camera bearing from the subject, side, follow, keyDist, shadow, aimH]
flGeo = {
    private ["_s", "_c", "_o", "_at", "_p", "_side", "_fol", "_kd", "_sh", "_ah"];
    _s = _this select 0; _c = _this select 1; _o = []; if ((count _this) > 2) then { _o = _this select 2 };
    _side = 1; _fol = false; _kd = 3; _sh = false; _ah = FL_HEAD;
    if ((count _o) > 0) then { _side = _o select 0 };
    if ((count _o) > 1) then { _fol = _o select 1 };
    if ((count _o) > 2) then { _kd = _o select 2 };
    if ((count _o) > 3) then { _sh = _o select 3 };
    if ((count _o) > 4) then { _ah = _o select 4 };
    _p = getPos _s;
    _at = [_p select 0, _p select 1, (_p select 2) + _ah];
    [_at, [_at, getPos _c] call flAz, _side, _fol, _kd, _sh, _ah]
};

// [subject, worldPos, stops, colour, coneDeg, softness, size, shadow, follow, aimH, reach] call flSpot -> handle;
// reach = the light's range over its distance to the subject (default 3). A back light ends just past the subject
// (reach 1.4) so its beam leaves no pool on the ground in front of him; its level is kept at the subject.
flSpot = {
    private ["_s", "_w", "_p", "_at", "_d", "_i", "_h", "_size", "_r", "_q", "_win"];
    _s = _this select 0; _w = _this select 1; _size = _this select 6;
    _p = getPos _s;
    _at = [_p select 0, _p select 1, (_p select 2) + (_this select 9)];
    _d = sqrt (((_w select 0) - (_at select 0)) ^ 2 + ((_w select 1) - (_at select 1)) ^ 2 + ((_w select 2) - (_at select 2)) ^ 2);
    _i = [_this select 2, _d, _size] call flIntensity;
    _r = 3; if ((count _this) > 10) then { _r = _this select 10 };
    _r = _d * _r; if ((_r < 12) && ((count _this) <= 10)) then { _r = 12 };
    _q = (_d * _d) / (_r * _r); _win = (1 - _q * _q) * (1 - _q * _q);
    if (_win > 0.05) then { _i = _i / _win };
    _h = filmLightCreate [[_s, _w, _this select 8] call flWhere, "spot", _this select 3, _i, _r, [[_s, [0, 0, _this select 9]], _this select 4, _this select 5], _this select 7, _size];
    if (_h > 0) then { FL_REG set [count FL_REG, [_h, _i / (2 ^ (_this select 2))]] };
    if (FL_LOG) then { if (_h > 0) then { logInfo format ["FILMLIGHT preset stops=%1 d=%2 %3", _this select 2, _d, filmLightInfo _h] } else { logInfo format ["FILMLIGHT preset refused: %1", filmLightError] } };
    _h
};

// [subject, camera, stops, colour, options] call flKey: 45 deg off the lens axis, 35 deg up, a soft-edged cone
flKey = {
    private ["_g", "_w"];
    _g = [_this select 0, _this select 1, if ((count _this) > 4) then { _this select 4 } else { [] }] call flGeo;
    _w = [_g select 0, (_g select 1) + 45 * (_g select 2), (_g select 4) * (cos 35), ((_g select 0) select 2) + (_g select 4) * (sin 35)] call flPlace;
    [_this select 0, _w, _this select 2, _this select 3, 32, 0.7, 0.35, _g select 5, _g select 3, _g select 6] call flSpot
};

// fill: the other side, 30 deg off the axis, at eye height, a big soft source
flFill = {
    private ["_g", "_w"];
    _g = [_this select 0, _this select 1, if ((count _this) > 4) then { _this select 4 } else { [] }] call flGeo;
    _w = [_g select 0, (_g select 1) - 30 * (_g select 2), (_g select 4) * 1.2, ((_g select 0) select 2) + 0.2] call flPlace;
    [_this select 0, _w, _this select 2, _this select 3, 60, 1, 1.2, false, _g select 3, _g select 6] call flSpot
};

// rim (back light): behind the subject, a little to the key side, high, a tight cone
flRim = {
    private ["_g", "_w"];
    _g = [_this select 0, _this select 1, if ((count _this) > 4) then { _this select 4 } else { [] }] call flGeo;
    _w = [_g select 0, (_g select 1) + 180 - 25 * (_g select 2), (_g select 4) * 0.9, ((_g select 0) select 2) + (_g select 4) * 0.8] call flPlace;
    [_this select 0, _w, _this select 2, _this select 3, 25, 0.5, 0.2, false, _g select 3, _g select 6, 1.4] call flSpot
};

// kicker: behind on the fill side, low, grazing the cheek
flKicker = {
    private ["_g", "_w"];
    _g = [_this select 0, _this select 1, if ((count _this) > 4) then { _this select 4 } else { [] }] call flGeo;
    _w = [_g select 0, (_g select 1) + 180 + 50 * (_g select 2), (_g select 4) * 0.8, ((_g select 0) select 2) - 0.1] call flPlace;
    [_this select 0, _w, _this select 2, _this select 3, 20, 0.5, 0.15, false, _g select 3, _g select 6, 1.4] call flSpot
};

// [subject, camera, keyStops, colours, options] call flThreePoint -> [key, fill, rim]
flThreePoint = {
    private ["_c", "_o", "_k"];
    _c = ["daylight", "daylight", "daylight"]; if ((count _this) > 3) then { _c = _this select 3 };
    _o = []; if ((count _this) > 4) then { _o = _this select 4 };
    _k = _this select 2;
    [[_this select 0, _this select 1, _k, _c select 0, _o] call flKey,
     [_this select 0, _this select 1, _k + FL_FILL_STOPS, _c select 1, _o] call flFill,
     [_this select 0, _this select 1, _k + FL_RIM_STOPS, _c select 2, _o] call flRim]
};

// [object, stops, colour, size] call flPractical: a boost round a lamp, a fire or a window, riding 1 m above the
// object's origin. Point light, no shadow. Default colour "fire" (restrained), size 0.6 m.
flPractical = {
    private ["_c", "_s", "_i", "_h"];
    _c = FL_FIRE; if ((count _this) > 2) then { _c = _this select 2 };
    _s = 0.6; if ((count _this) > 3) then { _s = _this select 3 };
    _i = [_this select 1, 2, _s] call flIntensity;
    _h = filmLightCreate [[_this select 0, [0, 0, 1]], "point", _c, _i, 12, [[0, 0, -1]], false, _s];
    if (_h > 0) then { FL_REG set [count FL_REG, [_h, _i / (2 ^ (_this select 1))]] };
    if (FL_LOG) then { logInfo format ["FILMLIGHT practical h=%1 I=%2", _h, _i] };
    _h
};

// [subject, camera, stops] call flBounce: a 2.5 m soft source low in front, between the lens and the subject (the
// ground or a bounce card). Default -1.5 stops.
flBounce = {
    private ["_g", "_w", "_st"];
    _st = -1.5; if ((count _this) > 2) then { _st = _this select 2 };
    _g = [_this select 0, _this select 1, []] call flGeo;
    _w = [_g select 0, _g select 1, 2.5, ((_g select 0) select 2) - 1.3] call flPlace;
    [_this select 0, _w, _st, "daylight", 80, 1, 2.5, false, false, _g select 6] call flSpot
};

// [subject, bearing, stops] call flMoonKey: a cool soft key 25 m off at 40 deg up from compass bearing `bearing`
flMoonKey = {
    private ["_g", "_w", "_st"];
    _st = 0; if ((count _this) > 2) then { _st = _this select 2 };
    _g = [_this select 0, _this select 0, []] call flGeo;
    _w = [_g select 0, _this select 1, 25 * (cos 40), ((_g select 0) select 2) + 25 * (sin 40)] call flPlace;
    [_this select 0, _w, _st, FL_MOON, 20, 1, 3, false, false, _g select 6] call flSpot
};

// [handle, stops, seconds] call flFade: a preset's light to `stops`, eased over `seconds` of simulation
flFade = {
    private ["_h", "_b"];
    _h = _this select 0; _b = -1;
    { if ((_x select 0) == _h) then { _b = _x select 1 } } forEach FL_REG;
    if (_b < 0) then { false } else { filmLightSet [_h, "intensity", _b * (2 ^ (_this select 1)), "fade", _this select 2] }
};

flClear = { FL_REG = []; filmLightClear };
