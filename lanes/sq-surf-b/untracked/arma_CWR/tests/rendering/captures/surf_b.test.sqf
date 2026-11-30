// SURF-B lane (perf squad, scratch; from SHORE-FOAM): shore stills on Abel's west coast,
// the vgate golden setup (deterministic, fixed 1/60 step, 300 settle frames,
// remastered only). Views that show the waterline, which the standard views
// barely do: along the coast both ways at noon and sunset, and down on the
// waterline in the early afternoon. Run through run-captures.ps1
// (the squad bench's job command); the bench sets POSEIDON_XP_WATER per side.
#include "capture_lib.sqf"

triSimUntil { alive player }

capWorld = "Abel"
capFov = 0.7
capSimT = 0
capPinTime = false
capUseView = false
capProps = []
capView = "setup"
capModeName = "none"
capLit = "none"
capGpu = "none"
capPerf = "none"
capFire = objNull
capBurnV = objNull
capJeep = objNull
capDrv = objNull

call { format ["view=setup;event=window_boot;size=%1", triGetWindowSize] call capLog }
triCaptureAtPresent true
triSetMsaa 4
triSetRenderScale 1.0
showCinemaBorder false
enableRadio false
player setCaptive true
player allowDamage false

createCenter west
createCenter east
capGrpW = createGroup west
capGrpE = createGroup east
capProbe = "HeliHEmpty" createVehicle [1550, 5150, 0]
capCam = "camera" camCreate [1550, 5150, 2]
capCam cameraEffect ["internal", "back"]

triSimFrames 240
call { format ["view=setup;event=setup;world=Abel;msaa=4;scale=1.0;window=%1;capture=present;lobo=%2", triGetWindowSize, "LoBo_camnet" call capHas] call capLog }

capBurn = { if (not (isNull capFire)) then { capFire inflame true }; if (not (isNull capBurnV)) then { capBurnV inflame true } }

call { capDetOn = triDeterministic true; format ["view=setup;event=det;deterministic=%1", capDetOn] call capLog }
call { capStepRes = triSetFixedStep (1/60); format ["view=setup;event=step;res=%1", capStepRes] call capLog }
call { capFixedSettle = 300; capSettleWaitMs = 1000; format ["view=setup;event=fixedframes;frames=%1;tail=%2;wait_ms=%3", capFixedSettle, capSettleTail, capSettleWaitMs] call capLog }


// ---- surf_noon_stand
call { capRain = 0; capEyeAbs = false }
["surf_noon_stand", 1553, 5150, 1.8, 320, -6, [1985, 7, 5, 12, 30], 0, 0, 4000] call capBegin
call { capSimT = 1500; capSimRes = triSetSimTime capSimT; format ["view=%1;event=clock;simT=%2;res=%3", capView, capSimT, capSimRes] call capLog }
call { capDriftRes = triPinCloudDrift [1830, 970, 0]; format ["view=%1;event=clouds;drift=%2", capView, capDriftRes] call capLog }
triSimFrames 150
"remastered" call capMode
triWait 1000
[] call capModeTail
triSimFrames 60
[] call capPin
call { capRt = triResetTemporal 1; format ["view=%1;event=det;reset=%2", capView, capRt] call capLog }
call { capSd = triSeedRandom 1; format ["view=%1;event=det;seed=%2", capView, capSd] call capLog }
triSimFrames 32
triScreenshot "surf_noon_stand__gold"
"surf_noon_stand__gold" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t01"
"surf_noon_stand__t01" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t02"
"surf_noon_stand__t02" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t03"
"surf_noon_stand__t03" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t04"
"surf_noon_stand__t04" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t05"
"surf_noon_stand__t05" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t06"
"surf_noon_stand__t06" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t07"
"surf_noon_stand__t07" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t08"
"surf_noon_stand__t08" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t09"
"surf_noon_stand__t09" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t10"
"surf_noon_stand__t10" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t11"
"surf_noon_stand__t11" call capRecord
triSimFrames 60
triScreenshot "surf_noon_stand__t12"
"surf_noon_stand__t12" call capRecord
[] call capClear
call { capDriftRes = triPinCloudDrift [] }

// ---- surf_sunset_hold
call { capRain = 0; capEyeAbs = false }
["surf_sunset_hold", 1550, 5150, 3, 278, -6, [1985, 7, 5, 18, 35], 0, 0, 4000] call capBegin
call { capSimT = 1700; capSimRes = triSetSimTime capSimT; format ["view=%1;event=clock;simT=%2;res=%3", capView, capSimT, capSimRes] call capLog }
call { capDriftRes = triPinCloudDrift [1830, 970, 0]; format ["view=%1;event=clouds;drift=%2", capView, capDriftRes] call capLog }
triSimFrames 150
"remastered" call capMode
triWait 1000
[] call capModeTail
triSimFrames 60
[] call capPin
call { capRt = triResetTemporal 1; format ["view=%1;event=det;reset=%2", capView, capRt] call capLog }
call { capSd = triSeedRandom 1; format ["view=%1;event=det;seed=%2", capView, capSd] call capLog }
triSimFrames 32
triScreenshot "surf_sunset_hold__gold"
"surf_sunset_hold__gold" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t01"
"surf_sunset_hold__t01" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t02"
"surf_sunset_hold__t02" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t03"
"surf_sunset_hold__t03" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t04"
"surf_sunset_hold__t04" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t05"
"surf_sunset_hold__t05" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t06"
"surf_sunset_hold__t06" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t07"
"surf_sunset_hold__t07" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t08"
"surf_sunset_hold__t08" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t09"
"surf_sunset_hold__t09" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t10"
"surf_sunset_hold__t10" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t11"
"surf_sunset_hold__t11" call capRecord
triSimFrames 60
triScreenshot "surf_sunset_hold__t12"
"surf_sunset_hold__t12" call capRecord
[] call capClear
call { capDriftRes = triPinCloudDrift [] }

// ---- shore_north_noon
call { capRain = 0; capEyeAbs = false }
["shore_north_noon", 1550, 5150, 4, 355, -6, [1985, 7, 5, 13, 0], 0, 0, 4000] call capBegin
call { capSimT = 1500; capSimRes = triSetSimTime capSimT; format ["view=%1;event=clock;simT=%2;res=%3", capView, capSimT, capSimRes] call capLog }
call { capDriftRes = triPinCloudDrift [1830, 970, 0]; format ["view=%1;event=clouds;drift=%2", capView, capDriftRes] call capLog }
triSimFrames 150
"remastered" call capMode
triWait 1000
[] call capModeTail
triSimFrames 60
[] call capPin
call { capRt = triResetTemporal 1; format ["view=%1;event=det;reset=%2", capView, capRt] call capLog }
call { capSd = triSeedRandom 1; format ["view=%1;event=det;seed=%2", capView, capSd] call capLog }
triSimFrames 32
triScreenshot "shore_north_noon__gold"
"shore_north_noon__gold" call capRecord
[] call capClear
call { capDriftRes = triPinCloudDrift [] }

// ---- shore_north_sunset
call { capRain = 0; capEyeAbs = false }
["shore_north_sunset", 1550, 5150, 4, 355, -6, [1985, 7, 5, 18, 35], 0, 0, 4000] call capBegin
call { capSimT = 900; capSimRes = triSetSimTime capSimT; format ["view=%1;event=clock;simT=%2;res=%3", capView, capSimT, capSimRes] call capLog }
call { capDriftRes = triPinCloudDrift [1830, 970, 0]; format ["view=%1;event=clouds;drift=%2", capView, capDriftRes] call capLog }
triSimFrames 150
"remastered" call capMode
triWait 1000
[] call capModeTail
triSimFrames 60
[] call capPin
call { capRt = triResetTemporal 1; format ["view=%1;event=det;reset=%2", capView, capRt] call capLog }
call { capSd = triSeedRandom 1; format ["view=%1;event=det;seed=%2", capView, capSd] call capLog }
triSimFrames 32
triScreenshot "shore_north_sunset__gold"
"shore_north_sunset__gold" call capRecord
[] call capClear
call { capDriftRes = triPinCloudDrift [] }

// ---- shore_down_beach
call { capRain = 0; capEyeAbs = false }
["shore_down_beach", 1550, 5150, 8, 300, -15, [1985, 7, 5, 14, 0], 0, 0, 4000] call capBegin
call { capSimT = 1100; capSimRes = triSetSimTime capSimT; format ["view=%1;event=clock;simT=%2;res=%3", capView, capSimT, capSimRes] call capLog }
call { capDriftRes = triPinCloudDrift [1830, 970, 0]; format ["view=%1;event=clouds;drift=%2", capView, capDriftRes] call capLog }
triSimFrames 150
"remastered" call capMode
triWait 1000
[] call capModeTail
triSimFrames 60
[] call capPin
call { capRt = triResetTemporal 1; format ["view=%1;event=det;reset=%2", capView, capRt] call capLog }
call { capSd = triSeedRandom 1; format ["view=%1;event=det;seed=%2", capView, capSd] call capLog }
triSimFrames 32
triScreenshot "shore_down_beach__gold"
"shore_down_beach__gold" call capRecord
triSimFrames 60
triScreenshot "shore_down_beach__t01"
"shore_down_beach__t01" call capRecord
triSimFrames 60
triScreenshot "shore_down_beach__t02"
"shore_down_beach__t02" call capRecord
triSimFrames 60
triScreenshot "shore_down_beach__t03"
"shore_down_beach__t03" call capRecord
triSimFrames 60
triScreenshot "shore_down_beach__t04"
"shore_down_beach__t04" call capRecord
triSimFrames 60
triScreenshot "shore_down_beach__t05"
"shore_down_beach__t05" call capRecord
triSimFrames 60
triScreenshot "shore_down_beach__t06"
"shore_down_beach__t06" call capRecord
[] call capClear
call { capDriftRes = triPinCloudDrift [] }

// ---- surf_top_noon
call { capRain = 0; capEyeAbs = false }
["surf_top_noon", 1560, 5150, 25, 278, -50, [1985, 7, 5, 12, 30], 0, 0, 4000] call capBegin
call { capSimT = 1500; capSimRes = triSetSimTime capSimT; format ["view=%1;event=clock;simT=%2;res=%3", capView, capSimT, capSimRes] call capLog }
call { capDriftRes = triPinCloudDrift [1830, 970, 0]; format ["view=%1;event=clouds;drift=%2", capView, capDriftRes] call capLog }
triSimFrames 150
"remastered" call capMode
triWait 1000
[] call capModeTail
triSimFrames 60
[] call capPin
call { capRt = triResetTemporal 1; format ["view=%1;event=det;reset=%2", capView, capRt] call capLog }
call { capSd = triSeedRandom 1; format ["view=%1;event=det;seed=%2", capView, capSd] call capLog }
triSimFrames 32
triScreenshot "surf_top_noon__gold"
"surf_top_noon__gold" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t01"
"surf_top_noon__t01" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t02"
"surf_top_noon__t02" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t03"
"surf_top_noon__t03" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t04"
"surf_top_noon__t04" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t05"
"surf_top_noon__t05" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t06"
"surf_top_noon__t06" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t07"
"surf_top_noon__t07" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t08"
"surf_top_noon__t08" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t09"
"surf_top_noon__t09" call capRecord
triSimFrames 60
triScreenshot "surf_top_noon__t10"
"surf_top_noon__t10" call capRecord
[] call capClear
call { capDriftRes = triPinCloudDrift [] }

call { "view=done;event=done" call capLog }
triEndTest
