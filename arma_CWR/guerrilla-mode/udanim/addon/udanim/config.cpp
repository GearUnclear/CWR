// udanim: Uslu dur! soldier animations made from scratch (no stock animation data).
//   UDSmokeIn -> UDSmoke (loop) -> UDSmokeOut   a guard smoking, rifle slung, cigarette in the left hand
//   UDSignalUp                                  a leader's "move up / follow me" arm signal, rifle slung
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
        // stand -> the hold with the cigarette low in the left hand (1.1 s), then the loop
        class UDSmokeIn : UDAnimBase
        {
            file = "\udanim\anim\ud_smoke_in.rtm";
            actions = "UDSmokeActions";
            speed = -1.1;
            looped = 0;
            interpolateFrom[] = {FROM_STAND};
            connectTo[] = {"UDSmoke", 0.1};
            interpolateTo[] = {"Combat", 1.0, "Stand", 1.5, STAND_DYING};
        };
        // the loop (10 s): hand to the lips, a drag, a long breath out, a flick of ash, a look along the road
        class UDSmoke : UDAnimBase
        {
            file = "\udanim\anim\ud_smoke_loop.rtm";
            actions = "UDSmokeActions";
            speed = -10;
            looped = 1;
            interpolationRestart = 0;
            interpolateTo[] = {"UDSmokeOut", 0.3, "Combat", 0.5, "Stand", 1.5, "Crouch", 1.0, "Lying", 1.5, TO_MOVE, STAND_DYING};
        };
        // he drops the hand and comes back to the stand (1.0 s)
        class UDSmokeOut : UDAnimBase
        {
            file = "\udanim\anim\ud_smoke_out.rtm";
            speed = -1.0;
            looped = 0;
            interpolateTo[] = {"Stand", 0.1, "Combat", 0.5, TO_MOVE, STAND_DYING};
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
