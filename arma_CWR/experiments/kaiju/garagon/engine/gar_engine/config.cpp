// gar_engine: the engine lane's glow-band test unit for Garagon (kjGlowSel, kjGlowWave).
// Creature A (UDDedushka) with a model that carries the seven bands kj_glow1 (low) .. kj_glow7
// (high) down its back, made by add_glow_bands.py (with the no-light flags of the contract).
// Everything else (clips, moves, traits, textures) is creature A's: mount it AFTER @kj_dedushka,
//   --mod "@kj_dedushka;@gar_engine"
// Built by build-gar-engine.ps1 beside this file into <git root>\tmp\@gar_engine.
// Config rules of the kaiju addons: no forward declarations, base chains re-declared empty.

#define private   0
#define protected 1
#define public    2

class CfgPatches
{
    class gar_engine
    {
        units[] = {"UDGarFinTest"};
        weapons[] = {};
        requiredVersion = 1.30;
        requiredAddons[] = {"uddedushka"};
    };
};

class CfgModels
{
    class Default {};
    class Man : Default {};
    class garfins : Man {};
};

class CfgVehicles
{
    class All {};
    class AllVehicles : All {};
    class Land : AllVehicles {};
    class Man : Land {};
    class Civilian : Man {};
    class UDDedushka : Civilian {};
    class UDGarFinTest : UDDedushka
    {
        scope = public;
        displayName = "Garagon fin test (engine lane)";
        model = "\gar_engine\garfins";
    };
};
