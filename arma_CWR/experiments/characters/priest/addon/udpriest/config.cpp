// udpriest: UDPriest, an Eastern Orthodox priest for ST-1, the Uslu dur! trailer's last shot
// (experiment, not wired into Guerrilla Mode). Packed by ../build-udpriest.ps1 into udpriest.pbo;
// the pbo file name is the path prefix, so its files resolve as \udpriest\...
// Contract: kaiju-notes\priest\CONTRACT.md. Clips: ..\..\anim\gen_priest_anim.py.
//
// The model is the stock man re-dressed on the stock 25-bone skeleton, so the unit keeps the stock
// CfgMovesMC (walk, run, die all work) and this file MERGES seven priest states into
// CfgMovesMC >> States. Why a merge and not a moves class of its own: only a class's OWN States
// entries become moves (SoldierOld.cpp MotionType::Load loops States.GetEntryCount()), so a new
// class would need the whole stock state graph copied.
//
// How the merge resolves (ParamFile.cpp ParamClass::Update, read 2026-11-30):
// - A class in this file that already exists in the base config is updated in place: its entries
//   are added or overwritten, and its BASE IS RESET to what this file declares. A re-declared class
//   written WITHOUT its stock base (`class StandActions {}`) would cut it loose from NoActions
//   (`dstCls->_base = nullptr` when the class is writable). So every re-declared class below carries
//   exactly its stock base, and every one of them is empty.
// - The base of a class is looked up by name from the enclosing class after the merge, walking
//   bases and then parents (`Find(name, parent = true, base = true)`), so `class PriestBase : Default`
//   inside States finds CfgMovesMC >> Default.
// - Never write `class X : X` (the lookup would find the class itself) and never `class X;` (this
//   parser aborts on forward declarations).
// - Read-only stock classes (access = 3: CfgManActions, NoActionsAll, CfgMovesMC >> Default) take an
//   empty update silently; CfgMovesMC is access 1 (add only), so new states and action classes go in
//   and no stock value is touched.

#define private   0
#define protected 1
#define public    2

// Priest state clips and their lengths (speed < 0 = seconds per cycle). Keep in step with
// gen_priest_anim.py (its clips.json lists the same numbers).
#define PRIEST_DYING "CivilDying", 0.1, "CivilDyingVer2", 0.1

class CfgPatches
{
    class udpriest
    {
        units[] = {"UDPriest"};
        weapons[] = {};
        requiredVersion = 1.30;
        // Civilian, Man, CfgModels >> Man and CfgMovesMC live in the base config (no owner addon).
        requiredAddons[] = {};
    };
};

class CfgModels
{
    class Default {};
    class Head : Default {};
    class Man : Default {};
    // looked up by the model's file stem (udpriest.p3d): the man's section splits and wound selections
    class udpriest : Man {};
};

class CfgVehicles
{
    class All {};
    class AllVehicles : All {};
    class Land : AllVehicles {};
    class Man : Land {};
    class Civilian : Man {};

    class UDPriest : Civilian
    {
        scope = public;
        side = 3;
        displayName = "Priest";
        model = "\udpriest\udpriest";
        moves = "CfgMovesMC";
        hiddenSelections[] = {};
        // Civilian carries Throw and Put; the priest carries nothing, so he stays unarmed and the AI
        // keeps him in the "no weapon" stance the priest states are built on.
        weapons[] = {};
        magazines[] = {};
    };
};

class CfgManActions {};

class CfgMovesMC
{
    class Actions
    {
        // stock chain, re-declared empty with the stock bases
        class NoActionsAll : CfgManActions {};
        class NoActions : NoActionsAll {};
        class StandActions : NoActions {};
        class CivilActions : StandActions {};

        // The priest's action maps. Everything is the civilian's (walk, run, lie, die, upDegree
        // "manposnoweapon") except what the AI picks while he stands still: the state he is in,
        // so the AI never pulls him back to the stock stand after a playMove ends. No turning in
        // place (a turn would play the civilian's turn and pop the arms down).
        class PriestStandActions : CivilActions
        {
            stop = "PriestStand";
            default = "PriestStand";
            turnL = "";
            turnR = "";
        };
        class PriestOransActions : PriestStandActions
        {
            stop = "PriestOrans";
            default = "PriestOrans";
        };
        class PriestSlumpedActions : PriestStandActions
        {
            stop = "PriestSlumped";
            default = "PriestSlumped";
        };
    };

    class Default {};

    class States
    {
        class PriestBase : Default
        {
            actions = "PriestStandActions";
            // the clip drives every upper-body bone: no aiming, leg or head-look overlays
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
            // a blend into any priest state starts that clip at its first frame (the engine keeps
            // the old phase on an interpolation edge otherwise, SoldierOldMove.cpp MEdgeInterpol)
            interpolationRestart = 1;
            interpolationSpeed = 4;
            variantsAI[] = {""};
            variantsPlayer[] = {};
            equivalentTo = "";
            connectTo[] = {};
            connectFrom[] = {};
            interpolateWith[] = {};
            interpolateFrom[] = {};
            interpolateTo[] = {PRIEST_DYING};
        };
        // standing, arms down, breathing. Frame 0 = the stock stand (civilstat), so the blend from
        // and to the stock Civil stand shows no jump.
        class PriestStand : PriestBase
        {
            file = "\udpriest\anim\priest_stand.rtm";
            speed = -6;
            looped = 1;
            interpolationSpeed = 3;
            interpolateFrom[] = {"Civil", 1, "CivilStillV1", 1};
            interpolateTo[] = {"PriestRaise", 1, "Civil", 1, PRIEST_DYING};
        };
        // one shot: stand -> orans, ends on PriestOrans frame 0
        class PriestRaise : PriestBase
        {
            file = "\udpriest\anim\priest_raise.rtm";
            actions = "PriestOransActions";
            speed = -3;
            looped = 0;
            connectTo[] = {"PriestOrans", 1};
        };
        // held orans: breathing, slight sag and tremor
        class PriestOrans : PriestBase
        {
            file = "\udpriest\anim\priest_orans.rtm";
            actions = "PriestOransActions";
            speed = -5;
            looped = 1;
            interpolateTo[] = {"PriestCry", 1, "PriestSlump", 1, "PriestLower", 1, PRIEST_DYING};
        };
        // one cry: inhale, the call, settle; starts and ends on the orans pose
        class PriestCry : PriestBase
        {
            file = "\udpriest\anim\priest_cry.rtm";
            actions = "PriestOransActions";
            speed = -3;
            looped = 0;
            connectTo[] = {"PriestOrans", 1};
        };
        // "Lord, have mercy": the strength goes out; ends on PriestSlumped frame 0
        class PriestSlump : PriestBase
        {
            file = "\udpriest\anim\priest_slump.rtm";
            actions = "PriestSlumpedActions";
            speed = -3.5;
            looped = 0;
            connectTo[] = {"PriestSlumped", 1};
        };
        // slumped hold, slow breathing. A slow blend back to the stand (no clip) lets the AI walk
        // him away if a script ever asks.
        class PriestSlumped : PriestBase
        {
            file = "\udpriest\anim\priest_slumped.rtm";
            actions = "PriestSlumpedActions";
            speed = -6;
            looped = 1;
            interpolateTo[] = {"PriestStand", 2, PRIEST_DYING};
        };
        // one shot: orans -> stand
        class PriestLower : PriestBase
        {
            file = "\udpriest\anim\priest_lower.rtm";
            speed = -2.5;
            looped = 0;
            connectTo[] = {"PriestStand", 1};
        };
        // Entry points for switchMove (udPriestPlace). Static frame 0 of the stand and of the orans
        // (speed 1e10 "finishes" at once, SoldierOldMove.cpp AdvanceMoveQueue), so the switchMove'd
        // move is done on the next frame and the AI's stop action (the action map) blends him into
        // the loop, which starts on the same pose. A switchMove straight into a LOOP would hold the
        // playMove queue until the loop's first cycle ends (proven in game, 4 to 6 s late).
        class PriestPlace : PriestBase
        {
            file = "\udpriest\anim\priest_stand.rtm";
            speed = 10000000000;
            looped = 1;
            interpolateTo[] = {"PriestStand", 1, "PriestRaise", 1, "Civil", 1, PRIEST_DYING};
        };
        class PriestOransIn : PriestBase
        {
            file = "\udpriest\anim\priest_orans.rtm";
            actions = "PriestOransActions";
            speed = 10000000000;
            looped = 1;
            interpolateTo[] = {"PriestOrans", 1, "PriestCry", 1, "PriestSlump", 1, "PriestLower", 1, PRIEST_DYING};
        };
    };
};
