// camSetDir / camSetDive with a nonzero camCommit must pan over that time.
//
// CameraVehicle::Commit used to drop the old target when it stored the angles,
// so the first frame after `_cam camCommit 4` already showed the new heading
// while camCommitted stayed false for four more seconds (issue #145).
//
// Broken-state delta: every mid-pan getDir reads the end heading.
//
// The checks sit half way through each pan with wide tolerances, because the
// frame that satisfies triSimUntil can be late on a slow machine. The exact
// interpolation is covered by test_camera_angles.cpp.
//
// Trident sends each statement as a separate eval, so variables are globals.

triSimUntil { time >= 1 }
triSimUntil { alive player }

player setPos [8151.0, 3100.0, 0.0]

cwrCam = "camera" camCreate [8151.0, 3148.0, 30.0]
cwrCam cameraEffect ["internal", "back"]
cwrCam camSetFov 0.7

cwrCam camSetDir 30
cwrCam camCommit 0
triSimFrames 30
triAssertNear [(getDir cwrCam), 30, 1]

// --- a quarter turn over 4 s --------------------------------------------------
cwrCam camSetDir 120
cwrCam camCommit 4
cwrT = time
triSimUntil { time >= cwrT + 2 }
triAssertNear [(getDir cwrCam), 75, 20]
triAssert [!(camCommitted cwrCam)]
triSimUntil { camCommitted cwrCam }
triSimFrames 5
triAssertNear [(getDir cwrCam), 120, 1]

// --- a half turn goes round clockwise -----------------------------------------
cwrCam camSetDir 300
cwrCam camCommit 4
cwrT = time
triSimUntil { time >= cwrT + 2 }
triAssertNear [(getDir cwrCam), 210, 40]
triSimUntil { camCommitted cwrCam }
triSimFrames 5
triAssertNear [(getDir cwrCam), 300, 1]

// --- from a camSetTarget view to an angle -------------------------------------
cwrCam camSetTarget [8151.0, 2648.0, 30.0]
cwrCam camCommit 0
triSimFrames 30
triAssertNear [(getDir cwrCam), 180, 1]
cwrCam camSetDir 90
cwrCam camCommit 4
cwrT = time
triSimUntil { time >= cwrT + 2 }
triAssertNear [(getDir cwrCam), 135, 20]
triSimUntil { camCommitted cwrCam }
triSimFrames 5
triAssertNear [(getDir cwrCam), 90, 1]

// --- camSetTarget interrupting a pan goes on from where the pan got to ---------
// From 90 towards 180, interrupted half way (135) by a slow turn to a target due
// south: shortly after, the view is still near 135, not at the pan's end.
cwrCam camSetDir 180
cwrCam camCommit 4
cwrT = time
triSimUntil { time >= cwrT + 2 }
cwrCam camSetTarget [8151.0, -96000.0, 30.0]
cwrCam camCommit 20
triSimFrames 5
triAssertNear [(getDir cwrCam), 135, 25]

cwrCam cameraEffect ["terminate", "back"]
triEndTest
