// udgest: soldier gesture clips for the Uslu dur! "Bonfire" trailer cold open (CO-3 to B01):
// A points at the hen and yells, B gives the deadpan, both startle at the blast. Experiment, not wired
// into Guerrilla Mode. Packed by ../build-udgest.ps1 into udgest.pbo; the pbo name is the path prefix,
// so its files resolve as \udgest\... Clips: ..\..\anim\gen_gest_anim.py (Bohemia-derived, local only).
//
// No new unit classes: the stock soldiers already use CfgMovesMC, so this file MERGES its states into
// CfgMovesMC >> States (the priest build's method, priest-build ...\priest\addon\udpriest\config.cpp):
// - an existing class re-declared here is updated in place and its BASE IS RESET to what this file says,
//   so every re-declared stock class carries exactly its stock base and stays empty;
// - a base name is looked up after the merge from the enclosing class (`class GestBase : Default` inside
//   States finds CfgMovesMC >> Default; `: SitDownToStand` finds the stock state);
// - never `class X;` (this parser aborts on forward declarations), never `class X : X`.
//
// A's clips start and end on the stock "Stand" pose (bezstanistat.rtm, rifle slung: the SAFE stand).
// B's clips start and end on the stock sit (bezsedi.rtm frame 0, the pose EffectStandSitDownVer2 plays).

#define private   0
#define protected 1
#define public    2

#define STAND_DYING "StandDying", 0.1, "StandDyingVer2", 0.1
#define SIT_DYING "SitDownDying", 0.1
// Edge costs: the engine stores cost x 50 in a signed char (SoldierOld.hpp MotionEdge), so a cost above 2.54 wraps
// NEGATIVE and a negative cycle hangs the AI's move path search (MotionType::FindPath never returns): proven in game,
// any soldier hung the take as soon as SAFE asked for a path. Keep every cost at 2.5 or less. Entry costs are the
// maximum on purpose: playMove asks for a gesture by name, so the cost never stops it, but a cheap edge would let the
// AI route an ordinary stance change THROUGH a gesture (Stand -> gesture -> Stand).
#define FROM_STAND "Stand", 2.5, "StandVar2", 2.5
#define FROM_SIT "EffectStandSitDown", 2.5, "EffectStandSitDownVer1", 2.5, "EffectStandSitDownVer2", 2.5, "EffectStandSitDownStill", 2.5, "GestBSit", 2.5, "GestBSitIn", 2.5
#define TO_RUN "StandRunF", 0.1, "StandWalkF", 0.3, "CivilRunF", 0.1, "CivilWalkF", 0.3

class CfgPatches
{
    class udgest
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
        class SitActions : StandActions {};

        // A with his arm out: the AI keeps him in the hold until a script plays the sink
        class GestAPointActions : StandActions
        {
            stop = "GestAPointHold";
            default = "GestAPointHold";
            turnL = "";
            turnR = "";
        };
        // B sitting: whatever stance the AI asks for (SAFE stand, AWARE combat, a crouch), he stays seated.
        // Only a playMove ("SitDownToStand", "GestBScramble", a gesture) or death takes him out of it.
        // B jolting awake: every stance the AI may ask for is the scramble (in game the stock map sent a weaponless
        // man straight to "civil", a sitting-to-standing slide with no stand-up)
        class GestBStartleSitActions : StandActions
        {
            stop = "GestBScramble";
            default = "GestBScramble";
            stand = "GestBScramble";
            combat = "GestBScramble";
            crouch = "GestBScramble";
            civil = "GestBScramble";
            up = "GestBScramble";
            down = "GestBScramble";
            lying = "GestBScramble";
            civilLying = "GestBScramble";
            fireNotPossible = "GestBScramble";
            turnL = "";
            turnR = "";
        };
        class GestBSitActions : SitActions
        {
            stop = "GestBSit";
            default = "GestBSit";
            stand = "GestBSit";
            combat = "GestBSit";
            crouch = "GestBSit";
            civil = "GestBSit";
            up = "GestBSit";
            down = "GestBSit";
            lying = "GestBSit";
            civilLying = "GestBSit";
            weaponOn = "GestBSit";
            weaponOff = "GestBSit";
            fireNotPossible = "GestBSit";
            binocOn = "GestBSit";
            binocOff = "GestBSit";
            handGunOn = "GestBSit";
            turnL = "";
            turnR = "";
        };
    };

    class Default {};

    class States
    {
        class GestBase : Default
        {
            actions = "StandActions";
            // the clip drives every bone: no aiming, leg or head-look overlay (head = headNo; doWatch has no
            // effect while a gesture plays, the clip owns the head)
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
            // a blend into a gesture starts it at its first frame
            interpolationRestart = 1;
            interpolationSpeed = 5;
            variantsAI[] = {""};
            variantsPlayer[] = {};
            equivalentTo = "";
            connectTo[] = {};
            connectFrom[] = {};
            interpolateWith[] = {};
            interpolateFrom[] = {};
            interpolateTo[] = {STAND_DYING};
        };

        // ---- A, standing (rifle slung) ----
        // the self-contained shout: snap, point, bounce, back to the stand (3.5 s)
        class GestAPointYell : GestBase
        {
            file = "\udgest\anim\gest_a_point_yell.rtm";
            speed = -3.5;
            looped = 0;
            interpolateFrom[] = {FROM_STAND};
            connectTo[] = {"Stand", 1};
        };
        // the shout that ends holding the point (2.6 s), then GestAPointHold until GestAPointSink
        class GestAPoint : GestBase
        {
            file = "\udgest\anim\gest_a_point.rtm";
            actions = "GestAPointActions";
            speed = -2.6;
            looped = 0;
            interpolateFrom[] = {FROM_STAND};
            connectTo[] = {"GestAPointHold", 1};
        };
        class GestAPointHold : GestBase
        {
            file = "\udgest\anim\gest_a_point_hold.rtm";
            actions = "GestAPointActions";
            speed = -3;
            looped = 1;
            interpolateTo[] = {"GestAPointSink", 2.5, "GestAStartle", 2.5, "Stand", 2.5, STAND_DYING};
        };
        // the arm sinks back to the stand (2.4 s); the head is free here so a doWatch can turn it (to B)
        class GestAPointSink : GestBase
        {
            file = "\udgest\anim\gest_a_point_sink.rtm";
            head = "headDefault";
            speed = -2.4;
            looped = 0;
            connectTo[] = {"Stand", 1};
        };
        // the blast: 0.7 s jolt and a half step back, then a run (StandRunF keeps the rifle slung)
        class GestAStartle : GestBase
        {
            file = "\udgest\anim\gest_a_startle.rtm";
            speed = -0.7;
            looped = 0;
            interpolationSpeed = 8;
            interpolateFrom[] = {FROM_STAND, "GestAPointHold", 2.5, "GestAPointSink", 2.5};
            interpolateTo[] = {TO_RUN, "Stand", 1, STAND_DYING};
        };
        // B's standing variant: a hunch with both hands up to the helmet (0.7 s)
        class GestBStartle : GestAStartle
        {
            file = "\udgest\anim\gest_b_startle.rtm";
            speed = -0.7;
        };

        // ---- B, sitting against the sandbags ----
        // the sit with slow breathing; the head is free (doWatch works) as in the stock sit
        class GestBSit : GestBase
        {
            file = "\udgest\anim\gest_b_sit.rtm";
            actions = "GestBSitActions";
            head = "headDefault";
            speed = -5;
            looped = 1;
            interpolateFrom[] = {"EffectStandSitDown", 2.5, "EffectStandSitDownVer1", 2.5, "EffectStandSitDownVer2", 2.5, "EffectStandSitDownStill", 2.5, "StandToSitDown", 2.5};
            interpolateTo[] = {"SitDownToStand", 1, SIT_DYING};
        };
        // static entry for udGestPlace: frame 0 of the sit, done at once, then the AI blends into GestBSit
        class GestBSitIn : GestBSit
        {
            speed = 10000000000;
            interpolateFrom[] = {};
            interpolateTo[] = {"GestBSit", 1, "SitDownToStand", 1, SIT_DYING};
        };
        class GestBDeadpan : GestBase
        {
            file = "\udgest\anim\gest_b_deadpan.rtm";
            actions = "GestBSitActions";
            speed = -3.7;
            looped = 0;
            interpolateFrom[] = {FROM_SIT};
            connectTo[] = {"GestBSit", 1};
            interpolateTo[] = {SIT_DYING};
        };
        class GestBFlick : GestBDeadpan
        {
            file = "\udgest\anim\gest_b_flick.rtm";
            speed = -1.7;
        };
        // jolt awake (0.7 s, ends on the stock stand-up's first frame), then the scramble up
        class GestBStartleSit : GestBDeadpan
        {
            file = "\udgest\anim\gest_b_startle_sit.rtm";
            actions = "GestBStartleSitActions";
            speed = -0.7;
            interpolationSpeed = 8;
            connectTo[] = {"GestBScramble", 1};
        };
        // the stock stand-up (bezvztava.rtm, 2.5 s) played at 2.0 s: a scramble
        // (a GestBase state, not `: SitDownToStand`: the config merge tool drops a class whose base is only in
        // the base config; the bare file name resolves like the stock entry's)
        class GestBScramble : GestBase
        {
            file = "bezvztava.rtm";
            head = "headDefault";
            speed = -2.0;
            looped = 0;
            interpolationSpeed = 8;
            interpolateFrom[] = {FROM_SIT};
            connectTo[] = {"Stand", 1};
            interpolateTo[] = {TO_RUN, STAND_DYING};
        };
    };
};
