// Persistent HQ scenery and campaign-owned supplies. Never inherit the
// prefilled stock ammo-box variants: a new cache must start completely empty.
class CfgVehicles
{
    // Supplements are parsed independently. Empty base declarations retain
    // their stock fields when merged; this parser has no forward declarations.
    class All {};
    class Static: All {};
    class Building: Static {};
    class Strategic: Building {};
    class ReammoBox: Strategic {};
    class WeaponHolder: ReammoBox {};
    class Camp: Strategic {};
    class CampEmpty: Camp {};
    class GMHqCacheIndoor: WeaponHolder
    {
        scope=2;
        model="\data3d\bedna_ammo.p3d";
        displayName="Headquarters cache";
        showWeaponCargo=0;
        class TransportWeapons {};
        class TransportMagazines {};
    };
    class GMHqCacheOutdoor: GMHqCacheIndoor
    {
        model="\data3d\hromada_beden.p3d";
    };
    // Static scenery keeps the desk at its selected interior floor height.
    class GMHqDesk: Camp
    {
        scope=2;
        model="\data3d\stulsuplikmapa.p3d";
        displayName="Headquarters map desk";
        mapSize=1;
    };
    class GMHqTent: CampEmpty
    {
        scope=2;
        displayName="Headquarters tent";
    };

    // ---- the White Shirt Rebellion (issue #237) ----------------------------
    // Bodies for the WhiteShirtRebellion descriptor in guerrilla-factions.hpp.
    // They sit in THIS file because bin\config-extra.cpp includes both headers
    // into one config, and the parser refuses a second `class CfgVehicles`
    // there ("Member already defined") instead of merging it.
    //
    // The look is stock: "MC civil", the pale work shirt over dark trousers,
    // inherited through BIS's own armed-civilian class SoldierGFakeC. No body
    // here may name a model of its own or derive from a uniformed soldier: the
    // player has to tell these fighters from the occupier at a glance.
    // scope=1 like SoldierGFakeC: spawnable, but not in the editor list.
    class AllVehicles: All {};
    class Land: AllVehicles {};
    class Man: Land {};
    class Civilian: Man {};
    class SoldierGFakeC: Civilian {};
    class UDWhiteShirtFighter: SoldierGFakeC
    {
        displayName="White Shirt Fighter";
        // stock class Soldier's slots; SoldierGFakeC carries a reduced set that
        // cannot hold a machine gun's or a launcher's ammunition
        weaponSlots="1 + 16 + 10*256 + 2*4096 + 2 + 4*32";
        // an armed man, not the bystander class Civilian rates as harmless
        threat[]={1,0.05,0.05};
        weapons[]={"AK47CZ","Throw","Put"};
        magazines[]={"AK47","AK47","AK47","AK47","HandGrenade","HandGrenade"};
    };
    class UDWhiteShirtVeteran: UDWhiteShirtFighter
    {
        displayName="White Shirt Veteran";
        weapons[]={"FAL","Throw","Put"};
        magazines[]={"FALMag","FALMag","FALMag","FALMag","HandGrenade","HandGrenade"};
    };
    class UDWhiteShirtHunter: UDWhiteShirtFighter
    {
        displayName="White Shirt Hunter";
        weapons[]={"Kozlice","Throw","Put"};
        magazines[]={"KozliceBall","KozliceBall","KozliceBall","KozliceBall","KozliceShell","KozliceShell"};
    };
    class UDWhiteShirtLeader: UDWhiteShirtFighter
    {
        displayName="White Shirt Leader";
        nameSound="officer";
        cost=500000;
        weapons[]={"AK47","Binocular","Throw","Put"};
        magazines[]={"AK47","AK47","AK47","AK47","HandGrenade","HandGrenade"};
    };
    class UDWhiteShirtMG: UDWhiteShirtFighter
    {
        displayName="White Shirt Machine Gunner";
        nameSound="machineGunner";
        threat[]={1,0.1,0.8};
        weapons[]={"PK","Throw","Put"};
        magazines[]={"PK","PK","PK","PK","PK"};
    };
    class UDWhiteShirtAT: UDWhiteShirtFighter
    {
        displayName="White Shirt Anti-tank";
        nameSound="missileSoldier";
        threat[]={1,0.9,0.1};
        weapons[]={"AK47CZ","RPGLauncher","Throw","Put"};
        magazines[]={"AK47","AK47","AK47","AK47","RPGLauncher","RPGLauncher","RPGLauncher"};
    };
    class UDWhiteShirtMedic: UDWhiteShirtFighter
    {
        displayName="White Shirt Medic";
        nameSound="medic";
        picture="\misc\medik.paa";
        attendant=1;
        cost=60000;
        magazines[]={"AK47","AK47","AK47","AK47"};
    };
};
