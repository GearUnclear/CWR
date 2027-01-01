// udchupa: the chupacabra creature as a Man-class unit (experiment, not wired
// into Guerrilla Mode). Packed by ../build-udchupa.ps1 into udchupa.pbo; the
// pbo file name is the path prefix, so its files resolve as \udchupa\...
//
// The creature has its own skeleton (art/chupa_rig.py) and plays only its own
// clips, through its own moves class CfgMovesChupa (moves_chupa.hpp). The
// game's own man animations do not fit it.
// No forward declarations anywhere: `class X;` aborts this parser, so the
// base chains are re-declared empty, which merges onto the originals.

#define private   0
#define protected 1
#define public    2

// The build script puts the file in the place of this line, so the packed pbo
// never relies on #include.
#include "moves_chupa.hpp"

class CfgPatches
{
    class udchupa
    {
        units[] = {"UDChupacabra", "UDChupacabraAnim"};
        weapons[] = {};
        requiredVersion = 1.30;
        // Civilian, Man and CfgModels >> Man live in the base config (no owner
        // addon), so nothing has to be required.
        requiredAddons[] = {};
    };
};

class CfgModels
{
    class Default {};
    class Head : Default {};
    class Man : Default {};
    // Looked up by the model's file stem (chupacabra.p3d). Inheriting Man
    // gives the man's section splits (wound selections, hlava, krk); the
    // creature has none of the wound selections yet, so they simply match
    // nothing.
    class chupacabra : Man {};
};

class CfgVehicles
{
    class All {};
    class AllVehicles : All {};
    class Land : AllVehicles {};
    class Man : Land {};
    class Civilian : Man {};

    class UDChupacabra : Civilian
    {
        scope = public;
        side = 3;                       // civilian by default; a script may put it in any group
        displayName = "Chupacabra";
        model = "\udchupa\chupacabra";
        moves = "CfgMovesChupa";
        // km/h. Caps the AI's wanted speed (SoldierOldAI.cpp:1786-1789) and
        // scales LIMITED (0.22x, AISubgroup.cpp:2289-2296). Above the rush
        // and gallop clip speeds so the AI never asks them to slow down.
        maxSpeed = 30;
        hiddenSelections[] = {};
        // Tougher than a man (Man armor = 3), not a tank: about two rifle
        // hits to the body.
        armor = 6;
        armorStructural = 2;
        cost = 50000;
        // Civilian carries Throw and Put; the creature carries nothing.
        weapons[] = {};
        magazines[] = {};
    };
    // The older name of the same creature; missions and tests still use it.
    class UDChupacabraAnim : UDChupacabra {};
};
