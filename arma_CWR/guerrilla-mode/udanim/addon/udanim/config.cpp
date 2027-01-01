// udanim: Uslu dur! soldier animations made from scratch (no stock animation data).
//   UDSmokeIn -> UDSmoke (loop A) -> UDSmokeOut   a guard smoking, rifle slung, cigarette in the left hand
//   UDSmokeIn2 -> UDSmoke2 (loop B) -> UDSmokeOut the same with a second loop, so two guards are not in step
//   UDSignalUp                                  a leader's "move up / follow me" arm signal, rifle slung
//   UDGiveSmoke -> UDGiveSmokeOut, UDTakeSmoke  two men: A passes his cigarette to B, who smokes on (loop B)
// Clips: ..\..\anim\gen_udanim.py writes them, ..\..\build-udanim.ps1 packs this folder as udanim.pbo
// (the pbo name is the path prefix, so the files resolve as \udanim\...).
//
// The stock soldiers use CfgMovesMC, so this file MERGES its states into CfgMovesMC >> States (the method the
// trailer gesture addon udgest proved in game):
// - an existing class re-declared here is updated in place and its base is reset to what this file says, so
//   every re-declared stock class carries exactly its stock base and stays empty;
// - never `class X;` (the parser aborts on forward declarations), never `class X : X`.
// Edge costs: engines without the issue #236 fix keep cost x 50 in a signed char (SoldierOld.hpp MotionEdge), so a
// cost above 2.54 wraps negative there and a negative cycle hangs every soldier's move path search. Keep every cost
// at 2.5 or less so the addon is safe on those too.
// Entry costs are the maximum on purpose: playMove asks for a move by name, so the cost never stops it, but a
// cheap entry would let the AI route an ordinary stance change through a gesture.

#define STAND_DYING "StandDying", 0.1, "StandDyingVer2", 0.1
#define FROM_STAND "Stand", 2.5, "StandVar2", 2.5
#define TO_MOVE "StandRunF", 0.3, "StandWalkF", 0.3

class CfgPatches
{
    class udanim
    {
        units[] = {};
        weapons[] = {};
        requiredVersion = 1.30;
        // CfgMovesMC lives in the base config (no owner addon)
        requiredAddons[] = {};
    };
};

class CfgManActions {};

class CfgMovesMC
{
    class Actions
    {
        class NoActionsAll : CfgManActions {};
        class NoActions : NoActionsAll {};
        class StandActions : NoActions {};

        // smoking: standing still keeps him in the loop. Every other request (combat, crouch, lying, a walk, a
        // run) keeps its stock target, so an alerted or ordered man leaves the loop by himself.
        class UDSmokeActions : StandActions
        {
            stop = "UDSmoke";
            default = "UDSmoke";
            turnL = "";
            turnR = "";
        };
        // the same for the second loop, so a man who started on loop B stays on loop B
        class UDSmoke2Actions : UDSmokeActions
        {
            stop = "UDSmoke2";
            default = "UDSmoke2";
        };
    };

    class Default {};

    class States
    {
        class UDAnimBase : Default
        {
            actions = "StandActions";
            // the clip drives every bone: no aiming, leg or head-look overlay
            aiming = "aimingNo";
            legs = "legsNo";
            head = "headNo";
            limitGunMovement = 0;
            disableWeapons = 1;
            disableWeaponsLong = 1;
            showWeaponAim = 0;
            soundEnabled = 0;
            duty = -1;
            relSpeedMin = 1;
            relSpeedMax = 1;
            preload = 1;
            // a blend into a clip starts it at its first frame
            interpolationRestart = 1;
            interpolationSpeed = 4;
            variantsAI[] = {""};
            variantsPlayer[] = {};
            equivalentTo = "";
            connectTo[] = {};
            connectFrom[] = {};
            interpolateWith[] = {};
            interpolateFrom[] = {};
            interpolateTo[] = {STAND_DYING};
        };

        // ---- the guard's smoke ----
        // Overlays (seen in game, frame by frame): where two moves differ in their head or leg overlay the man pops
        // by a few millimetres for one frame at the hand-over. So every smoke move keeps the stock Stand's leg
        // overlay (legsDefault), the way in and the loops own the head (headNo, the head keys and the cigarette at
        // the lips must agree), and the way out gives the head back (headDefault): that switch happens inside
        // the moving blend from the loop, and the hand-over to the stock Stand then has nothing left to switch.
        // stand -> the hold with the cigarette low in the left hand (1.1 s), then loop A
        class UDSmokeIn : UDAnimBase
        {
            file = "\udanim\anim\ud_smoke_in.rtm";
            actions = "UDSmokeActions";
            legs = "legsDefault";
            speed = -1.1;
            looped = 0;
            interpolateFrom[] = {FROM_STAND};
            connectTo[] = {"UDSmoke", 0.1};
            interpolateTo[] = {"Combat", 1.0, "Stand", 1.5, STAND_DYING};
        };
        // the same way in, then loop B
        class UDSmokeIn2 : UDSmokeIn
        {
            actions = "UDSmoke2Actions";
            connectTo[] = {"UDSmoke2", 0.1};
        };
        // loop A (10 s): hand to the lips, a long drag, the breath out with the head back, a flick of ash, the
        // weight over to the right leg and back, a look along the road
        class UDSmoke : UDAnimBase
        {
            file = "\udanim\anim\ud_smoke_loop.rtm";
            actions = "UDSmokeActions";
            legs = "legsDefault";
            speed = -10;
            looped = 1;
            interpolationRestart = 0;
            interpolateTo[] = {"UDSmokeOut", 0.3, "Combat", 0.5, "Stand", 1.5, "Crouch", 1.0, "Lying", 1.5, TO_MOVE, STAND_DYING};
        };
        // loop B (11.5 s): settles on the right leg, a look to his right, a shorter drag late, the breath out
        // low, a neck and shoulder roll. Another length and another order, so two guards do not move in step.
        class UDSmoke2 : UDSmoke
        {
            file = "\udanim\anim\ud_smoke_loop_b.rtm";
            actions = "UDSmoke2Actions";
            speed = -11.5;
        };
        // he flicks the butt away, drops the hand and comes back to the stand (1.2 s); the game then
        // blends to the stock Stand
        class UDSmokeOut : UDAnimBase
        {
            file = "\udanim\anim\ud_smoke_out.rtm";
            legs = "legsDefault";
            head = "headDefault";
            // The hand-over to the stock Stand, measured frame by frame at four speeds. The game blends for about
            // 0.45 s after this clip ends and then switches. UD's stand pose is drawn by eye and sits a few
            // centimetres off the stock one, so: speed 1 was cut short (a jump of 4000 pixels), 4 and 8 finished early
            // as a quick second move and still left a one frame step at the switch, and 2 (the stock Stand's own
            // value) fills the time and leaves no step.
            interpolationSpeed = 2;
            speed = -1.2;
            looped = 0;
            interpolateTo[] = {"Stand", 0.1, "Combat", 0.5, TO_MOVE, STAND_DYING};
        };

        // ---- the hand-off: A (UDGiveSmoke, then UDGiveSmokeOut) passes his cigarette to B (UDTakeSmoke) ----
        // Two clips solved on one timeline: start both on the same frame with B at his place beside A
        // (udSmokeHandoff in udanim.sqf does it) and the hands meet at 4.9 s. Same overlay rules as the smoke.
        // A: up from the stand with the cigarette, a drag, the breath out, he looks to B and holds it out; after B
        // takes it the hand drops low and the head comes back to the front (6.3 s). UDGiveSmokeOut settles him to the
        // stand; it gives the head back to the game, so UDGiveSmoke must end with the head straight. Ask for both, one after the other
        // (playMove "UDGiveSmoke" then playMove "UDGiveSmokeOut"): a move the game picks by itself is left again as
        // soon as it is blended in, so without the second playMove he just blends from the low hand to Stand.
        class UDGiveSmoke : UDAnimBase
        {
            file = "\udanim\anim\ud_give_smoke.rtm";
            legs = "legsDefault";
            speed = -6.3;
            looped = 0;
            interpolateFrom[] = {FROM_STAND};
            interpolateTo[] = {"UDGiveSmokeOut", 0.1, "Combat", 1.0, "Stand", 1.5, STAND_DYING};
        };
        // A's low hand settles and he is back in the stand (1.0 s); head and blend speed as UDSmokeOut
        class UDGiveSmokeOut : UDSmokeOut
        {
            file = "\udanim\anim\ud_give_smoke_out.rtm";
            speed = -1;
        };
        // B: he watches A, reaches as it is held out, takes it at 4.9 s, a drag, the breath out, and settles on
        // the smoking hold (9 s); loop B carries on from there, so UDSmokeOut (udSmokeStop) ends it
        class UDTakeSmoke : UDSmokeIn2
        {
            file = "\udanim\anim\ud_take_smoke.rtm";
            speed = -9;
        };

        // ---- the leader's signal ----
        // "move up / follow me" (3.2 s): a look back over the right shoulder, the right arm up and back, two
        // sweeps over the shoulder to the front, back to the stand
        class UDSignalUp : UDAnimBase
        {
            file = "\udanim\anim\ud_signal_up.rtm";
            speed = -3.2;
            looped = 0;
            interpolationSpeed = 6;
            interpolateFrom[] = {FROM_STAND};
            interpolateTo[] = {"Stand", 0.1, "Combat", 0.5, TO_MOVE, STAND_DYING};
        };
    };
};
