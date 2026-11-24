// Garagon animation timing, written by gen_gar_anim.py (garagon\anim). Do not edit: rerun the generator.
// Positions are [right, forward, up] in metres from the unit's position, unit facing forward.
// KJ_animClips: [move, seconds, looped, metres per cycle, [[event, seconds, [right, forward, up]], ...]]
KJ_animClips = [
  ["DedIdle", 10.5, true, 0, [["breath_in", 0.875, [-0.32, 6.87, 31.11]], ["breath_in", 4.375, [-0.82, 6.86, 31.09]], ["breath_in", 7.875, [1.16, 6.87, 31.04]]]],
  ["DedWalk", 5.8, true, 9.2881, [["foot_r_down", 0.986, [10.04, 5.04, 0.06]], ["foot_l_up", 1.914, [-10.04, -1.19, 0.26]], ["foot_l_down", 3.886, [-10.04, 5.04, 0.06]], ["foot_r_up", 4.814, [10.04, -1.19, 0.26]]]],
  ["DedTurnL", 6.4, true, 0, [["foot_r_down", 1.088, [9.03, 4.81, 0.04]], ["foot_l_down", 4.288, [-10.18, -1.04, 0.04]]]],
  ["DedTurnR", 6.4, true, 0, [["foot_l_down", 1.088, [-9.03, 4.81, 0.04]], ["foot_r_down", 4.288, [10.18, -1.04, 0.04]]]],
  ["DedRoar", 8.5, false, 0, [["head_down", 2, [0, 9.67, 28.6]], ["roar_start", 3, [0, 8.03, 36.94]], ["roar_full", 3.9, [-0.86, 4.8, 40.98]], ["roar_end", 6.6, [0.31, 6.56, 39.28]]]],
  ["DedBeamRise", 6, false, 0, [["wave1", 1.3, [0, 6.4, 31.85]], ["wave2", 2.7, [-0.02, 4.81, 33.32]], ["wave3", 3.8, [-0.04, 4.31, 33.53]], ["thrust", 4.6, [0.03, 4.22, 34.95]], ["fire_ready", 6, [0, 12.98, 32.94]]]],
  ["DedBeamHold", 2.4, true, 0, [["furnace", 0, [-0.05, 12.98, 32.94]]]],
  ["DedBeamLower", 6.5, false, 0, [["jaw_shut", 1.4, [-1.06, 11.68, 30.83]], ["ribs_closed", 1.4, [-1.06, 11.68, 30.83]], ["head_shake", 1.5, [-0.47, 11.37, 37.65]], ["lowest", 2.6, [0.61, 11.14, 36.23]]]],
  ["DedStomp", 7.5, false, 0, [["foot_r_up", 1.7, [10.04, 1.97, 0]], ["foot_top", 3.9, [10.04, 2.84, 6.97]], ["impact", 4.75, [10.04, 6.23, 0.2]], ["foot_r_home", 7, [10.04, 1.97, 0]]]],
  ["DedSwat", 7.5, false, 0, [["arm_raised", 2.5, [17.04, -15.24, 41.61]], ["sweep_00", 2.8, [17, -15.1, 41.65]], ["sweep_01", 2.962, [16.73, -13.3, 42.53]], ["sweep_02", 3.125, [16.1, -8.65, 44.98]], ["sweep_03", 3.287, [13.54, -0.82, 47.9]], ["sweep_04", 3.45, [7.59, 7.74, 47.97]], ["sweep_05", 3.612, [-0.91, 13.38, 43.54]], ["sweep_06", 3.775, [-7.86, 14.46, 37.66]], ["sweep_07", 3.937, [-11.68, 13.64, 34.09]], ["sweep_08", 4.1, [-13.59, 13.14, 33.1]], ["arm_down", 7.2, [10.43, 17.13, 16.82]]]],
  ["DedFlinch", 3.8, false, 0, [["deepest", 0.4, [0.51, 1.08, 42.84]], ["foot_r_down", 1.15, [10.04, -0.35, 0]], ["foot_r_home", 3, [10.04, 1.97, 0]]]],
  ["DedDormant", 16, true, 0, []],
  ["GarTailSweep", 7.5, false, 0, [["tail_wound", 2.2, [-6.37, -12.83, 0.67]], ["tail_00", 2.5, [-6.37, -12.83, 0.67]], ["tail_01", 2.695, [-6.33, -12.9, 0.66]], ["tail_02", 2.89, [-5.27, -14.37, 0.49]], ["tail_03", 3.085, [-1.08, -16.85, 0.26]], ["tail_04", 3.28, [5.29, -15.26, 0.68]], ["tail_05", 3.475, [8.21, -10, 1.56]], ["tail_06", 3.67, [8.01, -5.98, 2.18]], ["tail_07", 3.865, [7.29, -3.92, 2.42]], ["tail_08", 4.06, [7.21, -3.57, 2.33]], ["tail_09", 4.255, [7.12, -3.54, 2.35]], ["tail_10", 4.45, [7.07, -3.52, 2.37]], ["tail_home", 7.3, [0.83, -16.91, 0.41]]]],
  ["GarBeat", 8.5, false, 0, [["planted", 1, [0, 9.52, 30.2]], ["roar_start", 1.7, [0, 9.2, 33.6]], ["roar_full", 2.4, [0.11, 3.8, 41.63]], ["roar_end", 3.4, [-0.05, 3.95, 41.52]], ["look_left", 4.4, [-5.54, 7.04, 33.08]], ["look_mid", 5.4, [0, 8.6, 33.29]], ["look_right", 6.2, [5.54, 7.05, 33.08]], ["heave", 7.3, [0, 6.26, 31.72]], ["settled", 8.4, [0, 8.61, 34.35]]]],
  ["GarBeamHoldL", 2.4, true, 0, [["furnace", 0, [-5.74, 12.37, 32.93]]]],
  ["GarBeamHoldR", 2.4, true, 0, [["furnace", 0, [5.64, 12.38, 32.95]]]],
  ["DedDying", 6.5, false, 0, []]
];
KJ_animWalkStep = 9.2881;
KJ_animWalkSecs = 5.8;
KJ_animWalkSpeed = 1.6014;
KJ_animWalkSlowest = 0.6;
KJ_animWalkBlend = 1;
// Footfalls of the walk: [phase 0..1, "L" or "R", [right, forward, up] where the sole lands].
KJ_animWalkFalls = [[0.17, "R", [10.04, 5.04, 0.06]], [0.67, "L", [-10.04, 5.04, 0.06]]];
KJ_animTurnSecs = 6.4;
KJ_animTurnRate = 0.14;
KJ_animTurnFallsL = [[0.17, "R", [9.03, 4.81, 0.04]], [0.67, "L", [-10.18, -1.04, 0.04]]];
KJ_animTurnFallsR = [[0.17, "L", [-9.03, 4.81, 0.04]], [0.67, "R", [10.18, -1.04, 0.04]]];
// The stomp: seconds from the start of DedStomp to the impact, and where the sole comes down.
KJ_animStompTime = 4.75;
KJ_animStompPos = [10.04, 6.23, 0.2];
KJ_animStompFoot = "R";
KJ_animStompSecs = 7.5;
KJ_animSwatSecs = 7.5;
KJ_animRoarSecs = 8.5;
KJ_animFlinchSecs = 3.8;
// The swat: [seconds, hand position] samples across the sweep.
KJ_animSwatPath = [[2.8, [17, -15.1, 41.65]], [2.962, [16.73, -13.3, 42.53]], [3.125, [16.1, -8.65, 44.98]], [3.287, [13.54, -0.82, 47.9]], [3.45, [7.59, 7.74, 47.97]], [3.612, [-0.91, 13.38, 43.54]], [3.775, [-7.86, 14.46, 37.66]], [3.937, [-11.68, 13.64, 34.09]], [4.1, [-13.59, 13.14, 33.1]]];
// The roar: seconds from the start of DedRoar to the mouth opening and to the end of the cry.
KJ_animRoarStart = 3;
KJ_animRoarEnd = 6.6;
KJ_animRoarMouth = [-0.86, 4.8, 40.98];
// The beam: seconds DedBeamRise takes, and the furnace point while he holds.
KJ_animBeamRiseSecs = 6;
KJ_animBeamHoldSecs = 2.4;
KJ_animBeamLowerSecs = 6.5;
KJ_animBeamFurnace = [0, 12.98, 32.94];
KJ_animFurnace = [0, 8.62, 34.35];
KJ_animHeightTall = 39.5;
KJ_animHeight = 41.17;
// ---- Garagon (gen_gar_anim.py) -------------------------------------------------------------
// The tail sweep (names the integration lane reads): seconds GarTailSweep takes, the tail root in the
// normal carriage, and [seconds, tail tip [right, forward, up]] samples across the sweep (the crush
// lane hits what the tip passes). The tip goes round from behind him on one side to the other side.
KJ_animTailSecs = 7.5;
KJ_animTailRoot = [0, -7.79, 12.91];
KJ_animTailPath = [[2.5, [-6.37, -12.83, 0.67]], [2.695, [-6.33, -12.9, 0.66]], [2.89, [-5.27, -14.37, 0.49]], [3.085, [-1.08, -16.85, 0.26]], [3.28, [5.29, -15.26, 0.68]], [3.475, [8.21, -10, 1.56]], [3.67, [8.01, -5.98, 2.18]], [3.865, [7.29, -3.92, 2.42]], [4.06, [7.21, -3.57, 2.33]], [4.255, [7.12, -3.54, 2.35]], [4.45, [7.07, -3.52, 2.37]]];
KJ_animTailSide = "R";
KJ_animTailWound = 2.2;
// The breath: seconds into DedBeamRise of each chest heave (light a fin wave on each), the thrust into
// the fire pose, the mouth in the fire pose, and the throat (the weak spot) in the normal and the fire pose.
KJ_animGarWaves = [1.3, 2.7, 3.8];
KJ_animGarThrust = 4.6;
KJ_animGarMouthFire = [0, 12.98, 32.94];
KJ_animGarThroat = [0, 7.44, 30.56];
KJ_animGarThroatFire = [0, 9.36, 26.7];
// GarBeat (fix round): the beat before the breath. Seconds it takes, and [event, seconds, [right, forward,
// up]] (mouth, the heave at the throat). Play it from the idle; it ends on the normal carriage, where
// DedBeamRise starts (the moves class lets it blend straight into DedBeamRise).
KJ_animGarBeatSecs = 8.5;
KJ_animGarBeat = [["planted", 1, [0, 9.52, 30.2]], ["roar_start", 1.7, [0, 9.2, 33.6]], ["roar_full", 2.4, [0.11, 3.8, 41.63]], ["roar_end", 3.4, [-0.05, 3.95, 41.52]], ["look_left", 4.4, [-5.54, 7.04, 33.08]], ["look_mid", 5.4, [0, 8.6, 33.29]], ["look_right", 6.2, [5.54, 7.05, 33.08]], ["heave", 7.3, [0, 6.26, 31.72]], ["settled", 8.4, [0, 8.61, 34.35]]];
// The aim holds (fallback for the engine aim layer): [move, muzzle yaw deg (+ = his left), mouth
// [right, forward, up], muzzle pitch deg]. Same loop length as DedBeamHold (KJ_animBeamHoldSecs), same
// mouth height and jaw. GarBeamHoldC is DedBeamHold's clip with the slow aim blend.
KJ_animGarAimSecs = 2.4;
KJ_animGarAim = [["GarBeamHoldL", 18, [-5.69, 12.38, 32.94], -9], ["GarBeamHoldC", 0, [0, 12.98, 32.94], -9], ["GarBeamHoldR", -18, [5.69, 12.38, 32.94], -9]];
KJ_animLoaded = true;
