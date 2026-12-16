// The AI diagnostics draw around a walking squad without breaking the game.
// The screenshots are for a person to look at; the test fails on a script
// error, a crash or a hang.
triSimUntil { alive player }
diagGrp = createGroup west
diagPos = getPos player
"SoldierWB" createUnit [[(diagPos select 0) + 4, (diagPos select 1) + 12, 0], diagGrp, "diagA = this", 0.5, "PRIVATE"]
"SoldierWB" createUnit [[(diagPos select 0) - 4, (diagPos select 1) + 12, 0], diagGrp, "diagB = this", 0.5, "PRIVATE"]
triSimUntil { !(isNil "diagA") && !(isNil "diagB") }
player setDir 0
diagA doMove [(diagPos select 0) + 4, (diagPos select 1) + 60, 0]
// The grids draw around the unit the camera is on.
diagA switchCamera "EXTERNAL"
triSimFrames 90
triScreenshot "01_diags_off"

"Path" diag_enable true
"Combat" diag_enable true
triSimFrames 90
triScreenshot "02_path_combat"

diag_toggle "Combat"
"Path" diag_enable false
"CostMap" diag_enable true
"LockMap" diag_enable true
triSimFrames 60
triScreenshot "03_cost_lock_map"

"all" diag_enable false
{ diag_drawmode _x } forEach ["Roadway", "Geometry", "ViewGeometry", "FireGeometry", "Paths", "NoSuchMode"]
triSimFrames 5
diag_drawmode "Geometry"
triSimFrames 30
triScreenshot "04_geometry"

diag_drawmode "Normal"
player switchCamera "INTERNAL"
triSimFrames 30
triScreenshot "05_diags_off_again"
triAssertEq [alive player, true]
triEndTest
