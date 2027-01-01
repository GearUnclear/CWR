// ============================================================================
//  kj\beam\spine_tune.sqf  -  [garagon round 3, 2026-11-30] the spine breath's own tunings.
//
//  Loaded by the brain (kj\brain\init.sqf KJB_fnSpineTune) when the creature's breath is the spine
//  breath (Garagon). KJ_beamSpineTune runs inside kj\beam\fire.sqs right after fire.sqs has set its
//  own tunings and BEFORE the mission's KJ_beamOverride, for one breath. So a value set here wins over
//  fire.sqs, and a mission or a take can still change it. fire.sqs itself stays as it is (another
//  lane owns it). Dedushka and the Hound never load this file.
//
//  Each round 3 lane changes only its own block below and says in its notes which values it set.
// ============================================================================
KJ_beamSpineTune = {
    // ---- MOTION (M4: the head and torso steer the breath, recoil, shoulder push) ----
    // the aim layer turns mostly the lower spine and chest (round 2: zebra 0.2, hrudnik 0.3, krk 0.25, hlava 0.25),
    // so the torso, shoulders and arms carry the sweep and the mouth swings with them (no pivot at the mouth)
    KJ_beamT_aimBones = [["zebra", 0.45], ["hrudnik", 0.35], ["krk", 0.1], ["hlava", 0.1]];
    KJ_beamT_aimMax = [40, 25];
    // a body this size eases onto each new aim (round 2: 0.6 s)
    KJ_beamT_aimEase = 0.8;
    // (tried and dropped 2026-11-30: the side hold clips GarBeamHoldL/R queued with the aim layer; a playMove'd
    // loop holds the next move back one to two cycles, so the closing roar came 3.7 s after the cut, takes
    // acts1 and acts2. The torso-heavy shares above carry the turn instead.)
    // recoil through the aim layer, now through the torso: [ignition kick [yaw, pitch up, s up, s back], shoves
    // [least, most s between, least, most deg up, deg either side, s up, s back], kick per strike]
    // (round 2: [[0, 8, 0.12, 1.0], [0.5, 1.0, 1.2, 2.6, 1.4, 0.09, 0.45], [0, 2.2, 0.08, 0.5]])
    KJ_beamT_recoil = [[0, 11, 0.1, 1.1], [0.45, 0.9, 2.0, 4.0, 2.5, 0.1, 0.5], [0, 4.5, 0.08, 0.6]];

    // ---- GLOW (G1 to G4: fins, mouth, light on the body and the ground) ----
    // G3, the white specks in front of the mouth: the breath's sparks (fire.sqs charge sparks at the mouth glow,
    // fns.sqf KJ_beam_fnSpineFx sparks at the mouth and at the impact each pass) are made invisible (alpha 0;
    // round 2: [[0.9, 0.96, 1, 1], [0.42, 0.66, 1, 0.85], [0.15, 0.3, 0.9, 0]]). The impact keeps its glow,
    // splash and steam.
    KJ_beamC_sparks = [[0.9, 0.96, 1, 0], [0.42, 0.66, 1, 0], [0.15, 0.3, 0.9, 0]];
    // G3, the cyan dots before the ignition: no inhale motes (motes a tick 0; round 2: [1.4, 6, [7, 15], 0.5,
    // [1.6, 0.5]])
    KJ_beamT_inhale = [1.4, 0, [7, 15], 0.5, [1.6, 0.5]];
    // G3, the small lavender star at the mouth: the charge's mouth glow sprite (fire.sqs, KJ_beamT_mouthCharge,
    // pale chargeA to chargeB; told apart in take g3diag, where it was coloured green). Size 0 = none (round 2:
    // [1.5, 6.5, 2.5]). The breath's own mouth flare once it burns (KJ_beamT_mouthFire) stays.
    KJ_beamT_mouthCharge = [0, 0, 2.5];
    // G4, the breath's light on his face, arms and chest: one small, strong, saturated light just ahead of and below
    // the mouth (fns.sqf KJ_beam_fnLights: [metres ahead along the breath, metres below the mouth, [r, g, b],
    // brightness]); full strength out to 50 m x brightness (6 m), then 1 / d squared, so his face and the arms in
    // front of it take most of it (round 2: [[5, 4, [0.1, 0.35, 1.0], 0.2], [0, 0, [0, 0, 0], 0]]). lightDay lays it
    // on his mesh at dusk (round 2: 0.6); lightAmb 0 keeps only the facing part (no hide-wide tint).
    KJ_beamT_lights = [[4, 3, [0.4, 1.1, 3.2], 0.12], [0, 0, [0, 0, 0], 0]];
    KJ_beamT_lightDay = 0.7;
    KJ_beamT_lightAmb = 0;
    // (diagnostic, KJG_DIAG true from a take's -Set: the suspects get loud colours so each can be told apart in
    // frames: sparks red, the charge mouth glow green, the inhale motes and the splash yellow)
    if (!(isNil "KJG_DIAG")) then {
        if (KJG_DIAG) then {
            KJ_beamC_sparks = [[1, 0, 0, 1], [1, 0, 0, 0.85], [1, 0, 0, 0]];
            KJ_beamC_chargeA = [0, 1, 0];
            KJ_beamC_chargeB = [0, 1, 0];
            KJ_beamT_inhale = [1.4, 6, [7, 15], 0.5, [1.6, 0.5]];
            KJ_beamC_halo = [1, 1, 0]
        }
    };
};
