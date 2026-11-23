// Garagon animation timing, written by gen_gar_anim.py (garagon\anim). Do not edit: rerun the generator.
// Positions are [right, forward, up] in metres from the unit's position, unit facing forward.
// KJ_animClips: [move, seconds, looped, metres per cycle, [[event, seconds, [right, forward, up]], ...]]
KJ_animClips = [
  ["DedIdle", 10.5, true, 0, [["breath_in", 0.875, [-0.34, 10.63, 28.25]], ["breath_in", 4.375, [-0.92, 10.61, 28.24]], ["breath_in", 7.875, [1.28, 10.6, 28.19]]]],
  ["DedWalk", 5.8, true, 9.2881, [["foot_r_down", 0.986, [10.04, 5.04, 0.06]], ["foot_l_up", 1.914, [-10.04, -1.19, 0.26]], ["foot_l_down", 3.886, [-10.04, 5.04, 0.06]], ["foot_r_up", 4.814, [10.04, -1.19, 0.26]]]],
  ["DedTurnL", 6.4, true, 0, [["foot_r_down", 1.088, [9.03, 4.81, 0.04]], ["foot_l_down", 4.288, [-10.18, -1.04, 0.04]]]],
  ["DedTurnR", 6.4, true, 0, [["foot_l_down", 1.088, [-9.03, 4.81, 0.04]], ["foot_r_down", 4.288, [10.18, -1.04, 0.04]]]],
  ["DedRoar", 8.5, false, 0, [["head_down", 2, [0, 15.76, 25.82]], ["roar_start", 3, [0, 13.66, 36.68]], ["roar_full", 3.9, [-0.97, 9.59, 41.69]], ["roar_end", 6.6, [0.38, 11.75, 39.62]]]],
  ["DedBeamRise", 6, false, 0, [["wave1", 1.3, [0, 10.21, 29.3]], ["wave2", 2.7, [-0.02, 8.94, 31.13]], ["wave3", 3.8, [-0.04, 8.63, 31.34]], ["thrust", 4.6, [0.06, 10.52, 35.23]], ["fire_ready", 6, [0, 14.52, 33.8]]]],
  ["DedBeamHold", 2.4, true, 0, [["furnace", 0, [-0.05, 14.52, 33.8]]]],
  ["DedBeamLower", 6.5, false, 0, [["jaw_shut", 1.4, [-1.41, 14.18, 32.95]], ["ribs_closed", 1.4, [-1.41, 14.18, 32.95]], ["head_shake", 1.5, [-0.54, 9.74, 39.09]], ["lowest", 2.6, [0.43, 13.5, 35.64]]]],
  ["DedStomp", 7.5, false, 0, [["foot_r_up", 1.7, [10.04, 1.97, 0]], ["foot_top", 3.9, [10.04, 2.84, 6.96]], ["impact", 4.75, [10.04, 6.29, 0.07]], ["foot_r_home", 7, [10.04, 1.97, 0]]]],
  ["DedSwat", 7.5, false, 0, [["arm_raised", 2.5, [17.02, -12.1, 40.93]], ["sweep_00", 2.8, [16.98, -11.96, 40.96]], ["sweep_01", 2.962, [16.72, -10.18, 41.6]], ["sweep_02", 3.125, [16.17, -5.21, 43.63]], ["sweep_03", 3.287, [13.85, 2.9, 45.82]], ["sweep_04", 3.45, [8.1, 11.59, 45.23]], ["sweep_05", 3.612, [-0.53, 16.95, 40.53]], ["sweep_06", 3.775, [-7.78, 17.48, 34.79]], ["sweep_07", 3.937, [-11.84, 16.29, 31.41]], ["sweep_08", 4.1, [-13.82, 15.69, 30.53]], ["arm_down", 7.2, [10.43, 18.32, 13.48]]]],
  ["DedFlinch", 3.8, false, 0, [["deepest", 0.4, [0.42, 4.2, 41.58]], ["foot_r_down", 1.15, [10.04, -0.35, 0]], ["foot_r_home", 3, [10.04, 1.97, 0]]]],
  ["DedDormant", 16, true, 0, []],
  ["GarTailSweep", 7.5, false, 0, [["tail_wound", 2.2, [-6.23, -14.08, 0.38]], ["tail_00", 2.5, [-6.23, -14.08, 0.38]], ["tail_01", 2.695, [-6.18, -14.17, 0.38]], ["tail_02", 2.89, [-5.17, -15.53, 0.32]], ["tail_03", 3.085, [-0.91, -17.89, 0.28]], ["tail_04", 3.28, [5.32, -16.18, 0.6]], ["tail_05", 3.475, [8.14, -10.97, 1.1]], ["tail_06", 3.67, [7.93, -7.03, 1.41]], ["tail_07", 3.865, [7.25, -5.09, 1.54]], ["tail_08", 4.06, [7.17, -4.74, 1.54]], ["tail_09", 4.255, [7.08, -4.71, 1.56]], ["tail_10", 4.45, [7.03, -4.69, 1.57]], ["tail_home", 7.3, [0.97, -17.91, 0.42]]]],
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
KJ_animStompPos = [10.04, 6.29, 0.07];
KJ_animStompFoot = "R";
KJ_animStompSecs = 7.5;
KJ_animSwatSecs = 7.5;
KJ_animRoarSecs = 8.5;
KJ_animFlinchSecs = 3.8;
// The swat: [seconds, hand position] samples across the sweep.
KJ_animSwatPath = [[2.8, [16.98, -11.96, 40.96]], [2.962, [16.72, -10.18, 41.6]], [3.125, [16.17, -5.21, 43.63]], [3.287, [13.85, 2.9, 45.82]], [3.45, [8.1, 11.59, 45.23]], [3.612, [-0.53, 16.95, 40.53]], [3.775, [-7.78, 17.48, 34.79]], [3.937, [-11.84, 16.29, 31.41]], [4.1, [-13.82, 15.69, 30.53]]];
// The roar: seconds from the start of DedRoar to the mouth opening and to the end of the cry.
KJ_animRoarStart = 3;
KJ_animRoarEnd = 6.6;
KJ_animRoarMouth = [-0.97, 9.59, 41.69];
// The beam: seconds DedBeamRise takes, and the furnace point while he holds.
KJ_animBeamRiseSecs = 6;
KJ_animBeamHoldSecs = 2.4;
KJ_animBeamLowerSecs = 6.5;
KJ_animBeamFurnace = [0, 14.52, 33.8];
KJ_animFurnace = [0, 14.6, 33.4];
KJ_animHeightTall = 39.37;
KJ_animHeight = 39.87;
// ---- Garagon (gen_gar_anim.py) -------------------------------------------------------------
// The tail sweep (names the integration lane reads): seconds GarTailSweep takes, the tail root in the
// normal carriage, and [seconds, tail tip [right, forward, up]] samples across the sweep (the crush
// lane hits what the tip passes). The tip goes round from behind him on one side to the other side.
KJ_animTailSecs = 7.5;
KJ_animTailRoot = [0, -8, 12.2];
KJ_animTailPath = [[2.5, [-6.23, -14.08, 0.38]], [2.695, [-6.18, -14.17, 0.38]], [2.89, [-5.17, -15.53, 0.32]], [3.085, [-0.91, -17.89, 0.28]], [3.28, [5.32, -16.18, 0.6]], [3.475, [8.14, -10.97, 1.1]], [3.67, [7.93, -7.03, 1.41]], [3.865, [7.25, -5.09, 1.54]], [4.06, [7.17, -4.74, 1.54]], [4.255, [7.08, -4.71, 1.56]], [4.45, [7.03, -4.69, 1.57]]];
KJ_animTailSide = "R";
KJ_animTailWound = 2.2;
// The breath: seconds into DedBeamRise of each chest heave (light a fin wave on each), the thrust into
// the fire pose, the mouth in the fire pose, and the throat (the weak spot) in the normal and the fire pose.
KJ_animGarWaves = [1.3, 2.7, 3.8];
KJ_animGarThrust = 4.6;
KJ_animGarMouthFire = [0, 14.52, 33.8];
KJ_animGarThroat = [0, 10.94, 27.81];
KJ_animGarThroatFire = [0, 10.05, 26.35];
KJ_animLoaded = true;
