// udhen: the white hen (UDHen) and a canteen cup (UDCanteenCup) for the trailer cold open (experiment, not
// wired into Guerrilla Mode). Packed by ../build-udhen.ps1 into udhen.pbo; the pbo file name is the path
// prefix, so its files resolve as \udhen\...
//
// The hen is a tiny Man-class unit. Its model keeps the stock man bone names (the engine asks for zbran,
// roura, lruka, pruka and hlava by name) plus hen_neck2, hen_beak, hen_wattle and hen_tail, on its OWN rest
// pose (the standing hen, origin on the ground between the feet), so it has its own moves class, CfgMovesHen,
// with clips made for its own joints (../anim/gen_hen_anim.py). The engine names the skeleton after the moves
// class and fills it from the RTM headers.
//
// Config rules learnt on the chupacabra and Dedushka: no forward declarations (`class X;` aborts this parser),
// base chains are re-declared empty and merge onto the originals, never `class X : X`, edge costs at most 2.5,
// every movement action of an action class stays inside its own upDegree.
//
// Scripting: call compile preprocessFile "\udhen\hen.sqf" (udHenPlace, udHenWalkTo, udHenArrived, udHenStop,
// udHenPeck, udHenLook, udHenBolt, udHenHop). Moves can also be played directly (playMove "HenPeck").

#define private   0
#define protected 1
#define public    2

// ---------------------------------------------------------------------------
// Clips and timing (gen_hen_anim.py writes hen_anim_report.json with the same numbers).
// Negative speed = seconds per cycle. Ground speed = step / seconds.
// ---------------------------------------------------------------------------
#define HEN_SPD_IDLE     -6.0
#define HEN_SPD_WALK     -0.56
#define HEN_SPD_RUN      -0.176
#define HEN_SPD_TURN     -0.60
#define HEN_SPD_STOP     -0.45
#define HEN_SPD_LOOK     -2.0
#define HEN_SPD_PECK     -0.85
#define HEN_SPD_PECK2    -1.40
#define HEN_SPD_STARTLE  -0.30
#define HEN_SPD_HOP      -0.75
#define HEN_SPD_DIE      -1.10
#define HEN_SPD_STATIC   10000000000.0

// Turn rate cap, rad/s: a quick little bird.
#define HEN_TURN         4.5
// AI gait thresholds, m/s: FastF above limitFast, SlowF above 0.6 * limitFast, WalkF above 0.1. kjSteer asks
// 1 m/s for "walk" (WalkF), 3 for "slow" and 6 for "fast" (capped by maxSpeed): both run.
#define HEN_LIMITFAST    2.0

#define HEN_POS_DEAD     0
#define HEN_POS_LOW      3
#define HEN_POS_CROUCH   6
#define HEN_POS_COMBAT   8
#define HEN_POS_STAND    10
#define HEN_POS_UP       11

#define HEN_COST         1
#define HEN_COST_ACT     2

class CfgPatches
{
    class udhen
    {
        units[] = {"UDHen", "UDCanteenCup"};
        weapons[] = {};
        requiredVersion = 1.30;
        requiredAddons[] = {};
    };
};

class CfgModels
{
    class Default {};
    class Head : Default {};
    class Man : Default {};
    // Looked up by the model's file stem (hen.p3d).
    class hen : Man {};
    class canteen_cup : Default {};
};

class CfgManActions {};
class CfgMovesMC
{
    class Default {};
};

class CfgMovesHen : CfgMovesMC
{
    class Actions
    {
        // Required name: every move reads Actions >> NoActions. Also the dying state's map.
        class NoActions : CfgManActions
        {
            upDegree = -1;
            turnSpeed = 0;
            limitFast = 5;
        };
        class HenDeadActions : NoActions
        {
            upDegree = HEN_POS_DEAD;
        };
        // Upright family: an unarmed man lives in ManPos "no weapon" (11).
        class HenActions : NoActions
        {
            upDegree = HEN_POS_UP;
            turnSpeed = HEN_TURN;
            limitFast = HEN_LIMITFAST;
            stop = "HenIdle";
            default = "HenIdle";
            turnL = "HenTurnL";
            turnR = "HenTurnR";
            walkF = "HenWalk";
            walkLF = "HenWalk";
            walkRF = "HenWalk";
            walkL = "HenWalk";
            walkR = "HenWalk";
            slowF = "HenRun";
            slowLF = "HenRun";
            slowRF = "HenRun";
            slowL = "HenRun";
            slowR = "HenRun";
            fastF = "HenRun";
            fastLF = "HenRun";
            fastRF = "HenRun";
            fastL = "HenRun";
            fastR = "HenRun";
            // No backward clip: backing off means standing still.
            walkB = "HenIdle";
            walkLB = "HenIdle";
            walkRB = "HenIdle";
            slowB = "HenIdle";
            slowLB = "HenIdle";
            slowRB = "HenIdle";
            fastB = "HenIdle";
            fastLB = "HenIdle";
            fastRB = "HenIdle";
            civil = "HenIdle";
            stand = "HenIdle";
            combat = "HenIdle";
            up = "HenIdle";
            crouch = "HenIdleCrouch";
            civilLying = "HenIdleLow";
            lying = "HenIdleLow";
            down = "HenIdleLow";
            die = "HenDead";
            strokeFist = "";
            strokeGun = "";
        };
        // "Lying no weapon" (3) and crouch (6), asked under fire or in COMBAT: the same upright clips.
        class HenLowActions : HenActions
        {
            upDegree = HEN_POS_LOW;
            stop = "HenIdleLow";
            default = "HenIdleLow";
            turnL = "HenIdleLow";
            turnR = "HenIdleLow";
            walkF = "HenWalkLow";
            walkLF = "HenWalkLow";
            walkRF = "HenWalkLow";
            walkL = "HenWalkLow";
            walkR = "HenWalkLow";
            slowF = "HenRunLow";
            slowLF = "HenRunLow";
            slowRF = "HenRunLow";
            slowL = "HenRunLow";
            slowR = "HenRunLow";
            fastF = "HenRunLow";
            fastLF = "HenRunLow";
            fastRF = "HenRunLow";
            fastL = "HenRunLow";
            fastR = "HenRunLow";
            walkB = "HenIdleLow";
            walkLB = "HenIdleLow";
            walkRB = "HenIdleLow";
            slowB = "HenIdleLow";
            slowLB = "HenIdleLow";
            slowRB = "HenIdleLow";
            fastB = "HenIdleLow";
            fastLB = "HenIdleLow";
            fastRB = "HenIdleLow";
        };
        class HenCrouchActions : HenActions
        {
            upDegree = HEN_POS_CROUCH;
            stop = "HenIdleCrouch";
            default = "HenIdleCrouch";
            turnL = "HenIdleCrouch";
            turnR = "HenIdleCrouch";
            walkF = "HenWalkCrouch";
            walkLF = "HenWalkCrouch";
            walkRF = "HenWalkCrouch";
            walkL = "HenWalkCrouch";
            walkR = "HenWalkCrouch";
            slowF = "HenRunCrouch";
            slowLF = "HenRunCrouch";
            slowRF = "HenRunCrouch";
            slowL = "HenRunCrouch";
            slowR = "HenRunCrouch";
            fastF = "HenRunCrouch";
            fastLF = "HenRunCrouch";
            fastRF = "HenRunCrouch";
            fastL = "HenRunCrouch";
            fastR = "HenRunCrouch";
            walkB = "HenIdleCrouch";
            walkLB = "HenIdleCrouch";
            walkRB = "HenIdleCrouch";
            slowB = "HenIdleCrouch";
            slowLB = "HenIdleCrouch";
            slowRB = "HenIdleCrouch";
            fastB = "HenIdleCrouch";
            fastLB = "HenIdleCrouch";
            fastRB = "HenIdleCrouch";
        };
        // Spawn aliases: a new man starts in the default move of "stand" (SAFE, CARELESS) or "combat".
        class HenAliasStandActions : HenActions
        {
            upDegree = HEN_POS_STAND;
        };
        class HenAliasCombatActions : HenActions
        {
            upDegree = HEN_POS_COMBAT;
        };
    };

    // Shared state defaults, outside States so they are not moves themselves.
    class HenBase : Default
    {
        actions = "HenActions";
        file = "\udhen\anim\hen_idle.rtm";
        looped = 1;
        preload = 1;
        speed = HEN_SPD_IDLE;
        disableWeapons = 0;
        disableWeaponsLong = 0;
        enableOptics = 0;
        showWeaponAim = 0;
        limitGunMovement = 0;
        aiming = "aimingNo";
        // No engine leg skew or head turn: every bone comes from the clips.
        legs = "legsNo";
        head = "headNo";
        duty = -1;
        soundEnabled = 0;
        relSpeedMin = 1;
        relSpeedMax = 1;
        // 1 = the body follows the ground's slope (SoldierOldSim.cpp onLand): both feet stay on a sloped road.
        onLandBeg = 1;
        onLandEnd = 1;
        interpolationSpeed = 8;
        interpolationRestart = 0;
        visibleSize = 0.15;
        variantsAI[] = {""};
        variantsPlayer[] = {};
        equivalentTo = "";
        connectFrom[] = {};
        connectTo[] = {};
        interpolateWith[] = {};
        interpolateTo[] = {};
        interpolateFrom[] = {};
    };

    class States
    {
        class HenIdle : HenBase
        {
            interpolateTo[] = {"HenWalk", HEN_COST, "HenRun", HEN_COST, "HenTurnL", HEN_COST, "HenTurnR", HEN_COST,
                "HenLookL", HEN_COST_ACT, "HenLookR", HEN_COST_ACT, "HenPeck", HEN_COST_ACT, "HenPeck2", HEN_COST_ACT,
                "HenStartle", HEN_COST_ACT, "HenFlapHop", HEN_COST_ACT, "HenDying", 0.1};
        };
        class HenWalk : HenBase
        {
            file = "\udhen\anim\hen_walk.rtm";
            speed = HEN_SPD_WALK;
            // The walk ends through HenStop at the end of a cycle (phase 0 is where the stop clip starts), so the
            // feet never skate in the stop.
            connectTo[] = {"HenStop", HEN_COST};
            interpolateTo[] = {"HenRun", HEN_COST, "HenTurnL", HEN_COST, "HenTurnR", HEN_COST, "HenStartle", HEN_COST,
                "HenDying", 0.1};
        };
        class HenRun : HenBase
        {
            file = "\udhen\anim\hen_run.rtm";
            speed = HEN_SPD_RUN;
            interpolationSpeed = 10;
            interpolateTo[] = {"HenIdle", HEN_COST_ACT, "HenWalk", HEN_COST, "HenTurnL", HEN_COST, "HenTurnR", HEN_COST,
                "HenDying", 0.1};
        };
        class HenTurnL : HenBase
        {
            file = "\udhen\anim\hen_turnl.rtm";
            speed = HEN_SPD_TURN;
            interpolateTo[] = {"HenIdle", HEN_COST, "HenWalk", HEN_COST, "HenRun", HEN_COST, "HenTurnR", HEN_COST,
                "HenDying", 0.1};
        };
        class HenTurnR : HenTurnL
        {
            file = "\udhen\anim\hen_turnr.rtm";
            interpolateTo[] = {"HenIdle", HEN_COST, "HenWalk", HEN_COST, "HenRun", HEN_COST, "HenTurnL", HEN_COST,
                "HenDying", 0.1};
        };
        class HenStop : HenBase
        {
            file = "\udhen\anim\hen_stop.rtm";
            speed = HEN_SPD_STOP;
            looped = 0;
            connectTo[] = {"HenIdle", HEN_COST};
            interpolateTo[] = {"HenWalk", HEN_COST_ACT, "HenRun", HEN_COST, "HenStartle", HEN_COST, "HenDying", 0.1};
        };
        // One-shot gestures from the idle; each returns to it.
        class HenLookL : HenBase
        {
            file = "\udhen\anim\hen_lookl.rtm";
            speed = HEN_SPD_LOOK;
            looped = 0;
            interpolationSpeed = 10;
            connectTo[] = {"HenIdle", HEN_COST};
            interpolateTo[] = {"HenStartle", HEN_COST, "HenRun", HEN_COST_ACT, "HenDying", 0.1};
        };
        class HenLookR : HenLookL
        {
            file = "\udhen\anim\hen_lookr.rtm";
        };
        class HenPeck : HenLookL
        {
            file = "\udhen\anim\hen_peck.rtm";
            speed = HEN_SPD_PECK;
        };
        class HenPeck2 : HenLookL
        {
            file = "\udhen\anim\hen_peck2.rtm";
            speed = HEN_SPD_PECK2;
        };
        // The thud: a jolt that runs straight into the bolt.
        class HenStartle : HenBase
        {
            file = "\udhen\anim\hen_startle.rtm";
            speed = HEN_SPD_STARTLE;
            looped = 0;
            interpolationSpeed = 14;
            connectTo[] = {"HenRun", HEN_COST, "HenIdle", HEN_COST_ACT};
            interpolateTo[] = {"HenDying", 0.1};
        };
        class HenFlapHop : HenBase
        {
            file = "\udhen\anim\hen_hop.rtm";
            speed = HEN_SPD_HOP;
            looped = 0;
            interpolationSpeed = 12;
            connectTo[] = {"HenRun", HEN_COST, "HenIdle", HEN_COST};
            interpolateTo[] = {"HenDying", 0.1};
        };

        // Stance families the AI may ask for: the same clips under other upDegrees.
        class HenIdleLow : HenIdle
        {
            actions = "HenLowActions";
            interpolateWith[] = {"HenIdle", HEN_COST};
            interpolateTo[] = {"HenWalkLow", HEN_COST, "HenRunLow", HEN_COST, "HenDying", 0.1};
        };
        class HenWalkLow : HenWalk
        {
            actions = "HenLowActions";
            interpolateWith[] = {"HenWalk", HEN_COST};
            connectTo[] = {};
            interpolateTo[] = {"HenIdleLow", HEN_COST, "HenRunLow", HEN_COST, "HenDying", 0.1};
        };
        class HenRunLow : HenRun
        {
            actions = "HenLowActions";
            interpolateWith[] = {"HenRun", HEN_COST};
            interpolateTo[] = {"HenIdleLow", HEN_COST, "HenWalkLow", HEN_COST, "HenDying", 0.1};
        };
        class HenIdleCrouch : HenIdle
        {
            actions = "HenCrouchActions";
            interpolateWith[] = {"HenIdle", HEN_COST};
            interpolateTo[] = {"HenWalkCrouch", HEN_COST, "HenRunCrouch", HEN_COST, "HenDying", 0.1};
        };
        class HenWalkCrouch : HenWalk
        {
            actions = "HenCrouchActions";
            interpolateWith[] = {"HenWalk", HEN_COST};
            connectTo[] = {};
            interpolateTo[] = {"HenIdleCrouch", HEN_COST, "HenRunCrouch", HEN_COST, "HenDying", 0.1};
        };
        class HenRunCrouch : HenRun
        {
            actions = "HenCrouchActions";
            interpolateWith[] = {"HenRun", HEN_COST};
            interpolateTo[] = {"HenIdleCrouch", HEN_COST, "HenWalkCrouch", HEN_COST, "HenDying", 0.1};
        };

        class HenDying : HenBase
        {
            actions = "NoActions";
            file = "\udhen\anim\hen_die.rtm";
            speed = HEN_SPD_DIE;
            looped = 0;
            interpolationSpeed = 6;
            interpolationRestart = 1;
            connectTo[] = {"HenDead", HEN_COST};
            interpolateTo[] = {};
        };
        class HenDead : HenBase
        {
            // upDegree dead is what Man::IsDead() tests.
            actions = "HenDeadActions";
            file = "\udhen\anim\hen_dead.rtm";
            speed = HEN_SPD_STATIC;
            terminal = 1;
            interpolateTo[] = {};
        };

        // Spawn aliases (never entered by the AI).
        class HenAliasStand : HenBase
        {
            actions = "HenAliasStandActions";
            interpolateTo[] = {"HenIdle", HEN_COST};
        };
        class HenAliasCombat : HenBase
        {
            actions = "HenAliasCombatActions";
            interpolateTo[] = {"HenIdle", HEN_COST};
        };
    };

    class Interpolations
    {
        henUp[] = {HEN_COST, "HenIdle", "HenWalk", "HenRun"};
    };
    transitionsInterpolated[] = {};
    transitionsSimple[] = {};
    transitionsDisabled[] = {};
};

class CfgVehicles
{
    class All {};
    class AllVehicles : All {};
    class Land : AllVehicles {};
    class Man : Land {};
    class Civilian : Man {};
    class Static : All {};
    class Building : Static {};
    class NonStrategic : Building {};

    class UDHen : Civilian
    {
        scope = public;
        side = 3;
        displayName = "Hen";
        nameSound = "";
        model = "\udhen\hen";
        moves = "CfgMovesHen";
        hiddenSelections[] = {};
        weapons[] = {};
        magazines[] = {};
        // a hen: one hit and it is gone
        armor = 1;
        armorStructural = 1;
        cost = 100;
        audible = 0.02;
        camouflage = 0.4;
        accuracy = 1;
        // km/h; caps the AI's wanted speed: kjSteer "fast" asks 6 m/s, so the run (3.8 m/s) is always chosen
        maxSpeed = 18;
        precision = 0.3;
        brakeDistance = 0.3;
        formationX = 1;
        formationZ = 1;
        mapSize = 0.3;
        extCameraPosition[] = {0, 0.2, -1.2};
        canHideBodies = 0;
        canDeactivateMines = 0;
    };

    // A small aluminium canteen cup (the CO-5 insert). Static: it stays where setPosASL puts it, even on top
    // of a sandbag wall that has no roadway, and a script can hop it 1 to 2 cm on each thud.
    class UDCanteenCup : NonStrategic
    {
        scope = public;
        vehicleClass = "Objects";
        displayName = "Canteen cup";
        model = "\udhen\canteen_cup";
        icon = "Unknown_object";
        mapSize = 0.1;
        armor = 5;
        accuracy = 1000;
        cost = 0;
    };
};
