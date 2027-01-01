#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/EntityAIType.hpp>
#include <Poseidon/AI/VehicleAI.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/World/Entities/Weapons/Weapons.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace Poseidon;

// Strategic exposure held for a known target must follow the center's friendship
// table (issue #139). The whole chain runs for real: AICenter::Think books the
// target, AIMap marks the cells dirty and RecalculateExposure fills them on a
// small flat landscape. Only the vehicle type is synthetic (no game data).
namespace
{
class ArmedTestType : public EntityAIType
{
  public:
    ArmedTestType() : EntityAIType(nullptr)
    {
        Ref<AmmoType> ammo = new AmmoType(nullptr);
        ammo->maxRange = 120.0f;
        Ref<WeaponModeType> mode = new WeaponModeType();
        mode->_ammo = ammo.GetRef();
        Ref<MagazineType> magazine = new MagazineType();
        magazine->_modes.Add(mode);
        Ref<MuzzleType> muzzle = new MuzzleType();
        muzzle->_typicalMagazine = magazine;
        Ref<WeaponType> weapon = new WeaponType();
        weapon->_muzzles.Add(muzzle);
        _weapons.Add(weapon);
    }

    Threat GetStrategicThreat(float, float, float) const override { return Threat(500.0f, 500.0f, 500.0f); }
};

class ExposureWorld
{
  public:
    static constexpr int TargetCell = 16;

    ExposureWorld() : _savedLandscape(GLandscape), _savedTime(Glob.time), _landscape(nullptr, nullptr)
    {
        GLandscape = &_landscape;
        Glob.time = Foundation::Time(1000000);
        _type = new ArmedTestType();
        _center = new AICenter(TWest);
        for (int side = 0; side < TSideUnknown; side++)
        {
            _center->SetFriendship(static_cast<TargetSide>(side), 1.0f);
        }
    }

    ~ExposureWorld()
    {
        _center = nullptr;
        _type = nullptr;
        Glob.time = _savedTime;
        GLandscape = _savedLandscape;
    }

    AICenter& Center() { return *_center; }

    // a fresh sighting of the same motionless target: same cell, side and type
    void Observe(TargetSide side)
    {
        Target target(nullptr);
        const float middle = (TargetCell + 0.5f) * LandGrid;
        target.position = Vector3(middle, 10.0f, middle);
        target.posError = Vector3(3.0f, 0.0f, 0.0f);
        target.side = side;
        target.type = _type;
        target.accuracy = 4.0f;
        target.accuracyTime = Glob.time;
        target.sideAccuracy = side == TSideUnknown ? 0.0f : 4.0f;
        target.sideAccuracyTime = Glob.time;
        target.lastSeen = Glob.time;
        _center->UpdateTarget(target);
    }

    // long enough for every queued change and dirty cell, far below ExposureTimeout
    void Settle(TargetSide side)
    {
        for (int i = 0; i < 100; i++)
        {
            Glob.time = Glob.time + 0.1f;
            Observe(side);
            _center->Think();
        }
    }

    float EnemyExposure() const { return _center->GetExposureOptimistic(TargetCell, TargetCell); }
    float UnknownExposure() const { return _center->GetExposureUnknown(TargetCell, TargetCell); }

  private:
    Landscape* _savedLandscape;
    Foundation::Time _savedTime;
    Landscape _landscape;
    Ref<ArmedTestType> _type;
    Ref<AICenter> _center;
};
} // namespace

TEST_CASE("held enemy exposure clears when the target's side becomes friendly", "[ai][exposure]")
{
    ExposureWorld world;
    world.Center().SetFriendship(TEast, 0.0f);
    world.Settle(TEast);
    REQUIRE(world.Center().NTargets() == 1);
    REQUIRE(world.Center().GetTarget(0)._exposure);
    REQUIRE(world.EnemyExposure() > 0.0f);

    // only the friendship changes; the sightings stay fresh and identical
    world.Center().SetFriendship(TEast, 1.0f);
    world.Settle(TEast);
    CHECK_FALSE(world.Center().GetTarget(0)._exposure);
    CHECK(world.EnemyExposure() == 0.0f);
    CHECK(world.UnknownExposure() == 0.0f);

    // and it is booked again when the side turns hostile once more
    world.Center().SetFriendship(TEast, 0.0f);
    world.Settle(TEast);
    CHECK(world.Center().GetTarget(0)._exposure);
    CHECK(world.EnemyExposure() > 0.0f);
}

TEST_CASE("held exposure survives friendship changes that keep its category", "[ai][exposure]")
{
    ExposureWorld world;

    SECTION("enemy stays enemy")
    {
        world.Center().SetFriendship(TEast, 0.0f);
        world.Settle(TEast);
        const float before = world.EnemyExposure();
        REQUIRE(before > 0.0f);

        world.Center().SetFriendship(TEast, 0.3f);
        world.Settle(TEast);
        CHECK(world.Center().GetTarget(0)._exposure);
        CHECK(world.EnemyExposure() == before);
    }

    SECTION("unknown side ignores the friendship table")
    {
        world.Settle(TSideUnknown);
        const float before = world.UnknownExposure();
        REQUIRE(before > 0.0f);

        world.Center().SetFriendship(TEast, 0.0f);
        world.Settle(TSideUnknown);
        CHECK(world.Center().GetTarget(0)._exposure);
        CHECK(world.UnknownExposure() == before);
        CHECK(world.EnemyExposure() == 0.0f);
    }
}
