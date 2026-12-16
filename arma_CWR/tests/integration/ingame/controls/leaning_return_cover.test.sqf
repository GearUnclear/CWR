// Cover that moves in behind a leaned body must stop the way back (#68): the
// body holds at the contact instead of crossing the cover to reach neutral.
triSimUntil { alive player }
player setPos [7500,5700,0]
player setDir 0
leanSettle = time
triSimUntil { time > leanSettle + 2 }
// A desktop window that is not in the foreground reports focus loss, which
// correctly suspends leaning. Claim focus the way a real click would.
triWindowFocus true
triSimFrames 3
leanRoot = getPos player
// Where the eye is when neutral: the cover goes there, at head height, so the
// body's own collision box is clear of it while leaned left.
leanEyeX = (leanRoot select 0) + ((triLeanPose player) select 2)
leanWall = "UDLeanWall" createVehicle [7520,5720,0]
leanWall setDir 0

// Releasing the key.
triKeyDown 20
triSimUntil { ((triLeanPose player) select 0) < -0.95 }
leanWall setPos [leanEyeX,5700,1.1]
leanSettle = time
triSimUntil { time > leanSettle + 1 }
// Holding the key keeps the pose.
triAssertLt [(triLeanPose player) select 0, -0.9]
triKeyUp 20
leanSettle = time
triSimUntil { time > leanSettle + 1 }
triAssertLt [(triLeanPose player) select 0, -0.2]
triAssertLt [((triLeanPose player) select 2) + (leanRoot select 0), leanEyeX - 0.15]
triAssertLt [player distance leanRoot, 0.1]
// Taking the cover away lets the body finish the return.
leanWall setPos [7520,5720,0]
triSimUntil { abs ((triLeanPose player) select 0) < 0.01 }

// Focus loss drops the lean at once, but not through cover.
triKeyDown 20
triSimUntil { ((triLeanPose player) select 0) < -0.95 }
leanWall setPos [leanEyeX,5700,1.1]
triSimFrames 3
triAssertEq [triWindowFocus false, true]
leanSettle = time
triSimUntil { time > leanSettle + 1 }
triAssertLt [(triLeanPose player) select 0, -0.2]
triAssertEq [triWindowFocus true, true]
leanWall setPos [7520,5720,0]
triSimUntil { abs ((triLeanPose player) select 0) < 0.01 }
triKeyUp 20
triSimFrames 3

// So does a reload.
triFirePlayerWeapon
triKeyDown 20
triSimUntil { ((triLeanPose player) select 0) < -0.95 }
leanWall setPos [leanEyeX,5700,1.1]
triSimFrames 3
triKeyDown 21
triSimFrames 3
triKeyUp 21
// Check while the reload plays: its animation nudges the body off the cover
// later on, and the way back opens.
triSimFrames 30
triAssertLt [(triLeanPose player) select 0, -0.2]
triKeyUp 20
leanWall setPos [7520,5720,0]
triSimUntil { abs ((triLeanPose player) select 0) < 0.01 }
triAssertLt [player distance leanRoot, 0.15]
leanSettle = time
triSimUntil { time > leanSettle + 5 }

// The soldier turning his own head through thin cover is not a safe pose to
// hold: the lean still comes back to his side of it.
leanWall setDir 90
player setPos [7500,5700,0]
triSimFrames 30
leanRoot = getPos player
triKeyDown 8
triSimUntil { ((triLeanPose player) select 0) > 0.95 }
leanWall setPos [leanRoot select 0,(leanRoot select 1) - 0.25,1.1]
triSimFrames 3
triAssertGt [(triLeanPose player) select 0, 0.95]
player setDir 90
triSimFrames 5
triAssertGt [getDir player, 45]
triAssertLt [(triLeanPose player) select 0, 0.5]
triKeyUp 8
triSimUntil { abs ((triLeanPose player) select 0) < 0.01 }
deleteVehicle leanWall
triEndTest
