// Fixture: a soldier class owned by the addon `udunlisted`. The mission
// boot_fail_unlisted_addon.Demo places it without listing the addon in its
// addOns[], so CheckAccess raises the warning that latches the error level and
// World::InitVehicles rejects the --autotest boot. Base chain re-declared, not
// forward-declared (this config reader has no `class X;` form).
//
// The addon is in no CfgAddons/PreloadAddons list on purpose. The sequence
// scripting/guerrilla_unlisted_body_save_reload uses that: the only way
// `udunlistedfixture` becomes active there is the grant a picked player body
// gets at launch, and after a load the copy of that grant in the save. The
// rifle (its own magazine, as the stock M16 is) is gear the soldier does not
// carry, for a script to hand out later.

#define private   0
#define protected 1
#define public    2

class CfgPatches
{
    class UDUnlistedFixture
    {
        units[] = {"UDUnlistedSoldier"};
        weapons[] = {"UDUnlistedRifle"};
        requiredVersion = 0.1;
    };
};

class CfgVehicles
{
    class All {};
    class AllVehicles : All {};
    class Land : AllVehicles {};
    class Man : Land {};
    class Soldier : Man {};
    class SoldierWB : Soldier {};

    class UDUnlistedSoldier : SoldierWB
    {
        scope = public;
        displayName = "UD Unlisted Soldier";
    };
};

class CfgWeapons
{
    class Default {};
    class MGun : Default {};
    class Riffle : MGun {};
    class M16 : Riffle {};

    class UDUnlistedRifle : M16
    {
        displayName = "UD Unlisted Rifle";
        magazines[] = {"UDUnlistedRifle"};
    };
};
