// Garagon animation timing, written by gen_gar_anim.py (garagon\anim). Do not edit: rerun the generator.
// Positions are [right, forward, up] in metres from the unit's position, unit facing forward.
// KJ_animClips: [move, seconds, looped, metres per cycle, [[event, seconds, [right, forward, up]], ...]]
KJ_animClips = [
  ["DedIdle", 10.5, true, 0, [["breath_in", 0.875, [-0.48, 6.78, 31.47]], ["breath_in", 4.375, [-0.84, 6.77, 31.46]], ["breath_in", 7.875, [1.35, 6.72, 31.48]]]],
  ["DedWalk", 5.8, true, 9.2881, [["foot_l_up", 0.741, [-10.04, -1.29, 0.62]], ["foot_l_down", 2.713, [-10.04, 5.04, 0]], ["foot_r_up", 3.641, [10.04, -1.29, 0.62]], ["foot_r_down", 5.613, [10.04, 5.04, 0]]]],
  ["DedTurnL", 5.6, true, 0, [["foot_l_up", 0.952, [-10.04, 1.81, 0.5]], ["foot_l_down", 3.136, [-10.04, 1.97, 0.1]], ["foot_r_up", 3.472, [9.6, -3.45, 0.52]], ["foot_r_down", 4.816, [10.04, 1.97, 0.03]]]],
  ["DedTurnR", 5.6, true, 0, [["foot_r_up", 0.952, [10.04, 1.81, 0.5]], ["foot_r_down", 3.136, [10.04, 1.97, 0.1]], ["foot_l_up", 3.472, [-9.6, -3.45, 0.52]], ["foot_l_down", 4.816, [-10.04, 1.97, 0.03]]]],
  ["DedRoar", 8.5, false, 0, [["head_down", 2, [0, 8.05, 28.67]], ["roar_start", 3, [0, 6.84, 36.36]], ["roar_full", 3.9, [-0.91, 3.89, 40.23]], ["roar_end", 6.6, [0.32, 5.53, 38.58]]]],
  ["DedBeamRise", 6.6, false, 0, [["wave1", 1, [-0.45, 5.93, 32.92]], ["wave2", 2.2, [-0.01, 4.71, 33.61]], ["wave3", 3.4, [0.51, 3.86, 34.01]], ["inhale_start", 3.7, [0.3, 4.12, 33.84]], ["inhale_full", 5.35, [-0.16, -1.44, 38.3]], ["thrust", 5.55, [-0.12, -1.28, 38.43]], ["snap_done", 6.15, [0, 12.92, 31.69]], ["fire_ready", 6.6, [0, 12.02, 33.74]]]],
  ["DedBeamHold", 2.4, true, 0, [["furnace", 0, [0, 11.8, 33.77]], ["shoved", 0, [0.01, 9.11, 26.49]], ["driven", 0.6, [0.13, 8.83, 26.01]]]],
  ["DedBeamLower", 6.5, false, 0, [["jaw_shut", 1.4, [-0.74, 10.25, 30.69]], ["ribs_closed", 1.4, [-0.74, 10.25, 30.69]], ["head_shake", 1.5, [-0.41, 11.41, 38.09]], ["lowest", 2.6, [0.79, 11.17, 36.49]]]],
  ["DedStomp", 7.5, false, 0, [["foot_r_up", 1.7, [10.04, 1.97, 0]], ["foot_top", 3.9, [10.04, 2.85, 6.95]], ["impact", 4.75, [10.04, 6.06, 0.53]], ["foot_r_home", 7, [10.04, 1.97, 0]]]],
  ["DedSwat", 7.5, false, 0, [["arm_raised", 2.5, [17.04, -15.24, 41.61]], ["sweep_00", 2.8, [17, -15.09, 41.65]], ["sweep_01", 2.962, [16.74, -13.41, 42.46]], ["sweep_02", 3.125, [16.1, -8.65, 44.98]], ["sweep_03", 3.287, [13.54, -0.82, 47.91]], ["sweep_04", 3.45, [7.59, 7.73, 47.95]], ["sweep_05", 3.612, [-0.92, 13.4, 43.55]], ["sweep_06", 3.775, [-7.82, 14.44, 37.7]], ["sweep_07", 3.937, [-11.63, 13.67, 34.18]], ["sweep_08", 4.1, [-13.56, 13.14, 33.11]], ["arm_down", 7.2, [10.43, 17.13, 16.82]]]],
  ["DedFlinch", 3.8, false, 0, [["deepest", 0.4, [0.72, 0.75, 43.62]], ["foot_r_down", 1.15, [10.04, -0.35, 0]], ["foot_r_home", 3, [10.04, 1.97, 0]]]],
  ["DedDormant", 16, true, 0, []],
  ["GarTailSweep", 7.5, false, 0, [["tail_wound", 2.2, [-6.37, -12.83, 0.67]], ["tail_00", 2.5, [-6.37, -12.83, 0.67]], ["tail_01", 2.695, [-6.31, -12.94, 0.65]], ["tail_02", 2.89, [-5.33, -14.34, 0.5]], ["tail_03", 3.085, [-1.07, -16.83, 0.25]], ["tail_04", 3.28, [5.29, -15.26, 0.66]], ["tail_05", 3.475, [8.22, -10, 1.55]], ["tail_06", 3.67, [8.02, -5.94, 2.18]], ["tail_07", 3.865, [7.35, -4.05, 2.38]], ["tail_08", 4.06, [7.23, -3.61, 2.34]], ["tail_09", 4.255, [7.12, -3.54, 2.36]], ["tail_10", 4.45, [7.07, -3.52, 2.37]], ["tail_home", 7.3, [0.83, -16.91, 0.41]]]],
  ["GarBeat", 3, false, 0, [["planted", 0.4, [-0.45, 7.53, 30.94]], ["roar_start", 0.62, [-0.77, 7.21, 31.63]], ["roar_full", 1.05, [-2.66, 4.57, 37.04]], ["roar_end", 2.15, [-2.51, 6.52, 36.17]], ["settled", 2.95, [-0.02, 7.22, 33.92]]]],
  ["GarBeamHoldL", 2.4, true, 0, [["furnace", 0, [-5.49, 11.21, 33.77]], ["shoved", 0, [-3.52, 8.91, 26.5]], ["driven", 0.6, [-3.42, 8.68, 26.05]]]],
  ["GarBeamHoldR", 2.4, true, 0, [["furnace", 0, [5.49, 11.21, 33.77]], ["shoved", 0, [3.54, 8.9, 26.49]], ["driven", 0.6, [3.65, 8.52, 25.98]]]],
  ["GarWalkStart", 2.6, false, 1.8786, [["foot_r_up", 0.78, [10.04, 1.21, 0.62]], ["foot_r_down", 2.413, [10.04, 4.87, 0.07]]]],
  ["GarWalkStop", 5.8, false, 7.4095, [["foot_l_down", 2.713, [-10.04, 5.91, 0.14]], ["foot_r_up", 2.945, [10.04, 0.78, 0.65]], ["foot_r_down", 4.988, [10.04, 3.01, 0.17]]]],
  ["GarTurnL", 4.4, false, 0, [["foot_l_up", 0.748, [-10.04, 1.81, 0.47]], ["foot_l_down", 2.464, [-10.05, 1.97, 0.18]], ["foot_r_up", 2.728, [10.17, -0.84, 0.53]], ["foot_r_down", 3.784, [10.04, 1.97, 0.12]]]],
  ["GarTurnR", 4.4, false, 0, [["foot_r_up", 0.748, [10.04, 1.81, 0.47]], ["foot_r_down", 2.464, [10.05, 1.97, 0.18]], ["foot_l_up", 2.728, [-10.17, -0.84, 0.53]], ["foot_l_down", 3.784, [-10.04, 1.97, 0.12]]]],
  ["GarRoarEnd", 5.4, false, 0, [["gather", 0.8, [-0.7, 7.29, 30.43]], ["roar_start", 1.05, [-0.97, 7.34, 31.56]], ["roar_full", 1.6, [-2.7, 4.96, 37.42]], ["roar_end", 3.5, [-1.15, 4.33, 37.16]], ["spent", 4.7, [0.36, 8.74, 31.46]]]],
  ["GarEndHold", 5, true, 0, [["breath_in", 0.625, [-0.73, 7.16, 29.89]], ["breath_out", 1.875, [-0.64, 9.77, 29.93]], ["breath_in", 3.125, [0.53, 7.17, 29.89]], ["breath_out", 4.375, [1.17, 9.65, 29.76]]]],
  ["DedDying", 6.5, false, 0, []]
];
KJ_animWalkStep = 9.2881;
KJ_animWalkSecs = 5.8;
KJ_animWalkSpeed = 1.6014;
KJ_animWalkSlowest = 0.6;
KJ_animWalkBlend = 1;
// Footfalls of the walk: [phase 0..1, "L" or "R", [right, forward, up] where the sole lands].
KJ_animWalkFalls = [[0.4677, "L", [-10.04, 5.04, 0]], [0.9677, "R", [10.04, 5.04, 0]]];
KJ_animTurnSecs = 5.6;
KJ_animTurnRate = 0.0935;
KJ_animTurnFallsL = [[0.17, "L", [-10.04, 1.81, 0.5]], [0.56, "L", [-10.04, 1.97, 0.1]], [0.62, "R", [9.6, -3.45, 0.52]], [0.86, "R", [10.04, 1.97, 0.03]]];
KJ_animTurnFallsR = [[0.17, "R", [10.04, 1.81, 0.5]], [0.56, "R", [10.04, 1.97, 0.1]], [0.62, "L", [-9.6, -3.45, 0.52]], [0.86, "L", [-10.04, 1.97, 0.03]]];
// The stomp: seconds from the start of DedStomp to the impact, and where the sole comes down.
KJ_animStompTime = 4.75;
KJ_animStompPos = [10.04, 6.06, 0.53];
KJ_animStompFoot = "R";
KJ_animStompSecs = 7.5;
KJ_animSwatSecs = 7.5;
KJ_animRoarSecs = 8.5;
KJ_animFlinchSecs = 3.8;
// The swat: [seconds, hand position] samples across the sweep.
KJ_animSwatPath = [[2.8, [17, -15.09, 41.65]], [2.962, [16.74, -13.41, 42.46]], [3.125, [16.1, -8.65, 44.98]], [3.287, [13.54, -0.82, 47.91]], [3.45, [7.59, 7.73, 47.95]], [3.612, [-0.92, 13.4, 43.55]], [3.775, [-7.82, 14.44, 37.7]], [3.937, [-11.63, 13.67, 34.18]], [4.1, [-13.56, 13.14, 33.11]]];
// The roar: seconds from the start of DedRoar to the mouth opening and to the end of the cry.
KJ_animRoarStart = 3;
KJ_animRoarEnd = 6.6;
KJ_animRoarMouth = [-0.91, 3.89, 40.23];
// The beam: seconds DedBeamRise takes, and the furnace point while he holds.
KJ_animBeamRiseSecs = 6.6;
KJ_animBeamHoldSecs = 2.4;
KJ_animBeamLowerSecs = 6.5;
KJ_animBeamFurnace = [0, 12.02, 33.74];
KJ_animFurnace = [0, 7.24, 33.91];
KJ_animHeightTall = 41.21;
KJ_animHeight = 41.7;
// ---- Garagon (gen_gar_anim.py) -------------------------------------------------------------
// The tail sweep (names the integration lane reads): seconds GarTailSweep takes, the tail root in the
// normal carriage, and [seconds, tail tip [right, forward, up]] samples across the sweep (the crush
// lane hits what the tip passes). The tip goes round from behind him on one side to the other side.
KJ_animTailSecs = 7.5;
KJ_animTailRoot = [0, -7.79, 12.91];
KJ_animTailPath = [[2.5, [-6.37, -12.83, 0.67]], [2.695, [-6.31, -12.94, 0.65]], [2.89, [-5.33, -14.34, 0.5]], [3.085, [-1.07, -16.83, 0.25]], [3.28, [5.29, -15.26, 0.66]], [3.475, [8.22, -10, 1.55]], [3.67, [8.02, -5.94, 2.18]], [3.865, [7.35, -4.05, 2.38]], [4.06, [7.23, -3.61, 2.34]], [4.255, [7.12, -3.54, 2.36]], [4.45, [7.07, -3.52, 2.37]]];
KJ_animTailSide = "R";
KJ_animTailWound = 2.2;
// The breath: seconds into DedBeamRise of each chest heave (light a fin wave on each), the thrust into
// the fire pose, the mouth in the fire pose, and the throat (the weak spot) in the normal and the fire pose.
KJ_animGarWaves = [1, 2.2, 3.4];
KJ_animGarThrust = 5.55;
KJ_animGarMouthFire = [0, 12.02, 33.74];
KJ_animGarThroat = [0, 7.7, 30.59];
KJ_animGarThroatFire = [0, 9.61, 26.64];
// GarBeat (fix round): the beat before the breath. Seconds it takes, and [event, seconds, [right, forward,
// up]] (mouth, the heave at the throat). Play it from the idle; it ends on the normal carriage, where
// DedBeamRise starts (the moves class lets it blend straight into DedBeamRise).
KJ_animGarBeatSecs = 3;
KJ_animGarBeat = [["planted", 0.4, [-0.45, 7.53, 30.94]], ["roar_start", 0.62, [-0.77, 7.21, 31.63]], ["roar_full", 1.05, [-2.66, 4.57, 37.04]], ["roar_end", 2.15, [-2.51, 6.52, 36.17]], ["settled", 2.95, [-0.02, 7.22, 33.92]]];
// The aim holds (fallback for the engine aim layer): [move, muzzle yaw deg (+ = his left), mouth
// [right, forward, up], muzzle pitch deg]. Same loop length as DedBeamHold (KJ_animBeamHoldSecs), same
// mouth height and jaw. GarBeamHoldC is DedBeamHold's clip with the slow aim blend.
KJ_animGarAimSecs = 2.4;
KJ_animGarAim = [["GarBeamHoldL", 18, [-5.56, 11.41, 33.74], -9], ["GarBeamHoldC", 0, [0, 12.01, 33.74], -9], ["GarBeamHoldR", -18, [5.56, 11.41, 33.74], -9]];

// Fix round 2 (gar_gait.py): the feet.
// Walk start and stop: [move, seconds, metres the body moves, [seconds to each footfall]]. GarWalkStart
// goes from DedIdle straight on into DedStride (queue both). GarWalkStop is the last walk cycle, coming
// to rest on the idle stance: queue it in place of the last DedStride (it takes over at the cycle end).
KJ_animGarWalkStart = ["GarWalkStart", 2.6, 1.8786, [2.413]];
KJ_animGarWalkStop = ["GarWalkStop", 5.8, 7.4095, [2.713, 4.988]];
// Turns on the spot: [move, seconds per cycle, degrees per cycle (+ = left), the body turns from .. to
// (seconds into the cycle, at a constant rate; setDir it only then), looped]. Every cycle starts and ends
// on the idle stance.
KJ_animGarTurn = [["DedTurnL", 5.6, 30, 1.4, 2.8, true], ["DedTurnR", 5.6, -30, 1.4, 2.8, true], ["GarTurnL", 4.4, 15, 1.1, 2.2, false], ["GarTurnR", 4.4, -15, 1.1, 2.2, false]];

// gar_acts.py (fix round 2): the wind-up, the victory roar and the closing hold.
// DedBeamRise: seconds it takes; [event, seconds, [right, forward, up]] (waves at the throat, the
// inhale, the thrust = the start of the head's snap forward: fire the ignition flash on it).
KJ_animGarRiseSecs = 6.6;
KJ_animGarRise = [["wave1", 1, [-0.45, 5.93, 32.92]], ["wave2", 2.2, [-0.01, 4.71, 33.61]], ["wave3", 3.4, [0.51, 3.86, 34.01]], ["inhale_start", 3.7, [0.3, 4.12, 33.84]], ["inhale_full", 5.35, [-0.16, -1.44, 38.3]], ["thrust", 5.55, [-0.12, -1.28, 38.43]], ["snap_done", 6.15, [0, 12.92, 31.69]], ["fire_ready", 6.6, [0, 12.02, 33.74]]];
KJ_animGarInhale = [3.7, 5.35];
// GarRoarEnd: the victory roar out of the beam hold; [event, seconds, mouth [right, forward, up]].
KJ_animGarRoarEndSecs = 5.4;
KJ_animGarRoarEnd = [["gather", 0.8, [-0.7, 7.29, 30.43]], ["roar_start", 1.05, [-0.97, 7.34, 31.56]], ["roar_full", 1.6, [-2.7, 4.96, 37.42]], ["roar_end", 3.5, [-1.15, 4.33, 37.16]], ["spent", 4.7, [0.36, 8.74, 31.46]]];
// GarEndHold: the closing hold, a loop; queue one cycle (playMove) per KJ_animGarEndHoldSecs.
KJ_animGarEndHoldSecs = 5;
KJ_animGarJawRest = 12;
KJ_animLoaded = true;
