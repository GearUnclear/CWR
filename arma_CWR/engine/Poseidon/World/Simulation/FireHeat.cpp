#include <Poseidon/World/Simulation/FireHeat.hpp>

#include <algorithm>
#include <cmath>

namespace Poseidon::firespread
{

namespace
{
constexpr float kPi = 3.14159265f;
constexpr float kG = 9.81f;
} // namespace

// ---- Draws ----
std::uint32_t HeatHash(std::uint32_t id, std::uint32_t step, std::uint32_t seed)
{
    // murmur3's finaliser over a combined key.
    std::uint32_t h = seed ^ 0x9E3779B9u;
    const auto mix = [&h](std::uint32_t k)
    {
        k *= 0xCC9E2D51u;
        k = (k << 15) | (k >> 17);
        k *= 0x1B873593u;
        h ^= k;
        h = (h << 13) | (h >> 19);
        h = h * 5u + 0xE6546B64u;
    };
    mix(id);
    mix(step);
    h ^= 8u;
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}

float HeatHash01(std::uint32_t id, std::uint32_t step, std::uint32_t seed)
{
    return static_cast<float>(HeatHash(id, step, seed) >> 8) * (1.0f / 16777216.0f);
}

// ---- Radiation ----
float ViewFactorCorner(float a, float b, float d)
{
    if (a <= 0.0f || b <= 0.0f)
        return 0.0f;
    d = std::max(d, 1e-4f);
    const float x = a / d, y = b / d;
    const float sx = std::sqrt(1.0f + x * x), sy = std::sqrt(1.0f + y * y);
    return (x / sx * std::atan(y / sx) + y / sy * std::atan(x / sy)) / (2.0f * kPi);
}

namespace
{
float SignedCorner(float u, float v, float d)
{
    const float s = (u < 0.0f ? -1.0f : 1.0f) * (v < 0.0f ? -1.0f : 1.0f);
    return s * ViewFactorCorner(std::fabs(u), std::fabs(v), d);
}
} // namespace

float ViewFactorRect(float u0, float u1, float v0, float v1, float d)
{
    if (u1 <= u0 || v1 <= v0)
        return 0.0f;
    const float f =
        SignedCorner(u1, v1, d) - SignedCorner(u0, v1, d) - SignedCorner(u1, v0, d) + SignedCorner(u0, v0, d);
    return std::clamp(f, 0.0f, 1.0f);
}

float ViewFactorCentred(float w, float h, float d)
{
    return 4.0f * ViewFactorCorner(0.5f * w, 0.5f * h, d);
}

float ViewFactorGroundPatch(float w, float h, float d)
{
    return ViewFactorRect(-0.5f * w, 0.5f * w, 0.0f, h, d);
}

float Transmissivity(float d)
{
    if (d <= 1.0f)
        return 1.0f;
    return std::clamp(1.0f - 0.058f * std::log(d), 0.7f, 1.0f);
}

float PointSourceFlux(float hrrKw, float radiantFrac, float r, float cosine)
{
    r = std::max(r, 0.1f);
    return Transmissivity(r) * radiantFrac * hrrKw * std::max(cosine, 0.0f) / (4.0f * kPi * r * r);
}

float FlameSheetFlux(float emissiveKwM2, float widthM, float lengthM, float tiltRad, float d, float yM)
{
    const float lv = lengthM * std::cos(tiltRad);
    const float dd = std::max(d - 0.5f * lengthM * std::sin(tiltRad), 0.1f);
    const float f = ViewFactorRect(-0.5f * widthM, 0.5f * widthM, -yM, lv - yM, dd);
    return Transmissivity(dd) * emissiveKwM2 * f;
}

float PoolEmissive(float diameterM)
{
    const float e = std::exp(-0.12f * std::max(diameterM, 0.0f));
    return 140.0f * e + 20.0f * (1.0f - e);
}

float HeskestadFlameHeight(float hrrKw, float diameterM)
{
    return std::max(0.0f, 0.235f * std::pow(std::max(hrrKw, 0.0f), 0.4f) - 1.02f * diameterM);
}

float FlameEmissive(float tempK, float depthM, float absorptionPerM)
{
    const float t2 = tempK * tempK;
    return (1.0f - std::exp(-absorptionPerM * std::max(depthM, 0.0f))) * kStefanBoltzmannKw * t2 * t2;
}

// ---- Glass ----
bool StepGlass(GlassPane& g, float outsideKwM2, float roomKw, float roomFlashoverKw, float dt)
{
    if (g.out)
        return false;
    if (StepLedger(g.crack, GlassCrackLaw(), outsideKwM2, true, dt))
        g.cracked = true;
    bool falls = StepLedger(g.fallout, GlassFalloutLaw(), outsideKwM2, true, dt);
    if (roomFlashoverKw > 0.0f && roomKw >= kGlassInsideShare * roomFlashoverKw)
    {
        g.insideHotS += dt;
        if (g.insideHotS >= kGlassInsideHoldS)
            falls = true;
    }
    if (falls)
    {
        g.cracked = true;
        g.out = true;
    }
    return falls;
}

bool ThickSustains(float thicknessMm, bool inCorner, bool litterAtBase, float qKwM2)
{
    return thicknessMm < 20.0f || inCorner || litterAtBase || qKwM2 > 10.0f;
}

// ---- Compartments ----
float GrowthAlpha(Growth g)
{
    switch (g)
    {
        case Growth::Slow:
            return 0.00293f;
        case Growth::Fast:
            return 0.0469f;
        case Growth::UltraFast:
            return 0.1876f;
        default:
            return 0.01172f;
    }
}

float FlashoverKw(float aSqrtH)
{
    return 750.0f * aSqrtH;
}

float VentLimitedKw(float aSqrtH)
{
    return 1500.0f * aSqrtH;
}

float WindowFlameHeight(float widthM, float heightM)
{
    if (widthM <= 0.0f || heightM <= 0.0f)
        return 0.0f;
    const float m = 0.092f * widthM * heightM * std::sqrt(heightM);
    return std::max(0.0f, 12.8f * std::pow(m / widthM, 2.0f / 3.0f) - heightM);
}

namespace
{
constexpr float kDoorASqrtH = 0.9f * 2.0f * 1.41421356f; // a 0.9 x 2 m doorway
constexpr float kLeakASqrtH = 0.3f;                      // a shut room's leakage, for its cap
constexpr float kRoomBurnKwM2 = 250.0f;                  // fuel-surface limit inside a room (wood crib scale)
constexpr float kOpenBurnKwM2 = 600.0f;                  // a collapsed or open timber pile
constexpr float kTimberMJkg = 17.0f;
constexpr float kOutShare = 0.02f; // a zone or part is out with this share of its fuel left (embers, char)

enum DrawTag : std::uint32_t
{
    kDrawFeature = 1,
    kDrawDoor = 100,
    kDrawPlume = 200,
    kDrawStair = 300,
    kDrawCeiling = 400,
    kDrawFloorFail = 500,
    kDrawShutter = 600,
    kDrawEmber = 700,
    kDrawShed = 800,
    kDrawCurtain = 900,
    kDrawBed = 1000,
};

float Draw(std::uint32_t seed, std::uint32_t tag, std::uint32_t k, float lo, float hi)
{
    return lo + (hi - lo) * HeatHash01(tag, k, seed);
}

bool IsOpenBuilding(HouseKind k)
{
    return k == HouseKind::Shed || k == HouseKind::Barn || k == HouseKind::FuelStation;
}

float WindowASqrtH(const HouseZone& z)
{
    return static_cast<float>(z.windows) * z.winW * z.winH * std::sqrt(z.winH);
}

void Schedule(House& h, int zone, float at, Growth g)
{
    if (zone < 0)
        return;
    HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    if (z.phase != ZonePhase::Idle && z.phase != ZonePhase::Smoulder)
        return;
    if (z.igniteAt < 0.0f || at < z.igniteAt)
    {
        z.igniteAt = at;
        z.igniteGrowth = g;
    }
}

void OnFlash(House& h, int zi)
{
    HouseZone& z = h.zones[static_cast<std::size_t>(zi)];
    const HouseFeatures& f = h.f;
    const std::uint32_t k = static_cast<std::uint32_t>(zi);
    z.flashT = h.t;
    if (h.firstFlashT < 0.0f)
        h.firstFlashT = h.t;
    z.glass.out = true; // the fire room's own glass is out at about flashover
    if (z.attic)
        return;
    if (IsOpenBuilding(h.spec.kind))
    {
        // Cladding chars through, the shed falls in.
        const float through = 15.0f / Draw(h.seed, kDrawShed, 0, 1.0f, 1.5f);
        h.collapseAt = h.t + through * 60.0f;
        return;
    }
    // Through the doorways on its floor: the flashed room's flux on the next
    // room's contents (upholstery, CHF 10, TRP 120), after a closed door
    // burns through (10 to 20 min).
    for (int nb : {z.left, z.right})
    {
        if (nb < 0)
            continue;
        const float q = f.doorFluxKwM2 * Draw(h.seed, kDrawDoor, k * 8u + static_cast<std::uint32_t>(nb), 0.95f, 1.05f);
        float delay = std::max(LedgerTimeAt(UpholsteryLaw(), q), 1.0f);
        if (!f.innerDoorsOpen)
            delay += 60.0f * Draw(h.seed, kDrawDoor + 50u, k * 8u + static_cast<std::uint32_t>(nb), 10.0f, 20.0f);
        Schedule(h, nb, h.t + delay, Growth::Medium);
    }
    if (z.above >= 0 && !h.zones[static_cast<std::size_t>(z.above)].attic)
    {
        HouseZone& up = h.zones[static_cast<std::size_t>(z.above)];
        float best = 1e30f;
        bool byPlume = false;
        // The window plume on the pane above (fallout q_cr 25, 6000 kW s/m2);
        // closed shutters above hold it 10 to 15 min more.
        if (z.windows > 0 && up.windows > 0)
        {
            const float q = f.plumeFluxKwM2 * Draw(h.seed, kDrawPlume, k, 0.8f, 1.2f);
            float tp = std::max(LedgerTimeAt(GlassFalloutLaw(), q), 30.0f);
            if (!up.shutterGone)
                tp += 60.0f * Draw(h.seed, kDrawPlume + 50u, k, 10.0f, 15.0f);
            best = tp;
            byPlume = true;
        }
        // An open timber stair from the stair room (the first ground room).
        if (f.stair && z.floor == 0 && (zi % h.roomsPerFloor) == 0)
        {
            const float ts = 60.0f * Draw(h.seed, kDrawStair, k, 2.0f, 4.0f);
            if (ts < best)
            {
                best = ts;
                byPlume = false;
            }
        }
        // Through the floor: the boards char through with 4 mm left.
        const float tf = 60.0f * std::max(f.boardMm - 4.0f, 1.0f) / f.charMmMin;
        if (tf < best)
        {
            best = tf;
            byPlume = false;
        }
        // Through its broken window the plume lights the curtains: fast
        // growth (the consult: 3 to 5 min); a stair or the floor: medium.
        if (byPlume)
            up.glass.out = true;
        Schedule(h, z.above, h.t + best, byPlume ? Growth::Fast : Growth::Medium);
        // The joists above fail 30 to 45 min after flashover below.
        const float fail = h.t + 60.0f * Draw(h.seed, kDrawFloorFail, k, 30.0f, 45.0f);
        if (h.floorFailAt < 0.0f || fail < h.floorFailAt)
            h.floorFailAt = fail;
    }
    if (z.above >= 0 && h.zones[static_cast<std::size_t>(z.above)].attic)
    {
        float tc;
        switch (f.ceiling)
        {
            case Ceiling::OpenHatch:
                tc = 60.0f * Draw(h.seed, kDrawCeiling, k, 1.0f, 3.0f);
                break;
            case Ceiling::Boards:
                tc = 60.0f * Draw(h.seed, kDrawCeiling, k, 8.0f, 15.0f);
                break;
            case Ceiling::LathPlaster:
                tc = 60.0f * (std::max(f.boardMm - 4.0f, 1.0f) / f.charMmMin +
                              Draw(h.seed, kDrawCeiling + 50u, k, 15.0f, 20.0f));
                break;
            default:
                tc = 60.0f * std::max(f.boardMm - 4.0f, 1.0f) / f.charMmMin;
                break;
        }
        Schedule(h, z.above, h.t + tc, Growth::Medium);
    }
}

float FuelSurfaceKw(const House& h, const HouseZone& z)
{
    const bool open = IsOpenBuilding(h.spec.kind) && h.collapseT >= 0.0f;
    return (open ? kOpenBurnKwM2 : kRoomBurnKwM2) * z.areaM2;
}
} // namespace

HouseFeatures HouseFeaturesAt(const HouseSpec& spec)
{
    // Fixed by position (half-metre lattice) and kind.
    const std::uint32_t px = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(spec.x * 2.0f)));
    const std::uint32_t pz = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::lround(spec.z * 2.0f)));
    const std::uint32_t s = HeatHash(px, pz, 0xF1E5EEDu + static_cast<std::uint32_t>(spec.kind));
    std::uint32_t i = 0;
    const auto u = [&](float lo, float hi) { return Draw(s, kDrawFeature, i++, lo, hi); };
    HouseFeatures f;
    f.shutters = u(0, 1) < 0.35f;
    f.openWindow = u(0, 1) < 0.15f;
    f.frontDoorOpen = u(0, 1) < 0.10f;
    f.innerDoorsOpen = u(0, 1) < 0.75f;
    f.stair = u(0, 1) < 0.35f;
    const float c = u(0, 1);
    f.ceiling = c < 0.35f ? Ceiling::OpenHatch
                          : (c < 0.74f ? Ceiling::Boards : (c < 0.96f ? Ceiling::TongueGroove : Ceiling::LathPlaster));
    f.boardMm = u(18.0f, 22.0f);
    f.charMmMin = u(0.8f, 1.0f);
    f.rafterFailMm = u(13.0f, 17.0f);
    f.rafterCharMmMin = u(0.70f, 0.80f);
    f.battenFailMin = u(6.0f, 12.0f);
    f.atticInvolveKw = u(1500.0f, 4000.0f);
    f.doorFluxKwM2 = u(32.0f, 44.0f); // 10 to 25 s on upholstery, the design's doorway spread
    f.plumeFluxKwM2 = u(50.0f, 90.0f);
    f.stallMin = u(8.0f, 15.0f);
    // (b911) the b911 consult's shares, drawn after the rest
    f.debris = u(0, 1) < 0.30f;
    f.openEaves = u(0, 1) < 0.60f;
    f.openUpper = u(0, 1) < 0.25f;
    return f;
}

House BuildHouse(const HouseSpec& spec, std::uint32_t seed)
{
    House h;
    h.spec = spec;
    h.f = HouseFeaturesAt(spec);
    h.seed = seed;
    const float area = std::max(4.0f * spec.halfX * spec.halfZ, 4.0f);
    const float perimeter = 4.0f * (spec.halfX + spec.halfZ);
    if (IsOpenBuilding(spec.kind))
    {
        HouseZone z;
        z.areaM2 = area;
        const float contents = spec.kind == HouseKind::Barn ? 1500.0f : 300.0f;
        // Timber cladding, 15 mm softwood boards: 8 kg/m2 of wall.
        const float cladding = perimeter * std::min(spec.wallM, 3.0f) * 8.0f * kTimberMJkg;
        z.fuel0MJ = z.fuelMJ = area * contents + cladding;
        z.windows = 0;
        z.frontDoor = true;
        z.shutterGone = true;
        h.zones.push_back(z);
        h.floors = 1;
        h.roomsPerFloor = 1;
        return h;
    }
    h.floors = (spec.wallM >= 5.0f && spec.kind != HouseKind::Church) ? 2 : 1;
    h.roomsPerFloor = spec.kind == HouseKind::Church ? 1 : std::max(1, static_cast<int>(std::lround(area / 20.0f)));
    const float contents =
        spec.kind == HouseKind::Masonry ? 400.0f : (spec.kind == HouseKind::Church ? 150.0f : 500.0f);
    // Glazed windows at every other 3.5 m slot (kWindowSpacingM): about one
    // 1.0 x 1.2 m window to a 20 m2 room, as the consult's check house.
    const int windowsPerFloor = std::max(h.roomsPerFloor, static_cast<int>(std::lround(perimeter / 7.0f)));
    const int n = h.roomsPerFloor;
    for (int fl = 0; fl < h.floors; ++fl)
        for (int r = 0; r < n; ++r)
        {
            HouseZone z;
            z.floor = fl;
            z.areaM2 = area / static_cast<float>(n);
            // Ground rooms under a timber floor also burn half its 30 kg/m2.
            const float perM2 = contents + (fl + 1 < h.floors ? 0.5f * 30.0f * kTimberMJkg : 0.0f);
            z.fuel0MJ = z.fuelMJ = z.areaM2 * perM2;
            z.windows = windowsPerFloor / n + (r < windowsPerFloor % n ? 1 : 0);
            if (spec.kind == HouseKind::Church)
                z.winH = 2.0f;
            z.left = r > 0 ? fl * n + r - 1 : -1;
            z.right = r + 1 < n ? fl * n + r + 1 : -1;
            z.below = fl > 0 ? (fl - 1) * n + r : -1;
            z.above = fl + 1 < h.floors ? (fl + 1) * n + r : h.floors * n;
            z.frontDoor = fl == 0 && r == 0;
            z.shutterGone = !h.f.shutters;
            {
                const std::uint32_t zk = static_cast<std::uint32_t>(fl * n + r);
                z.curtainAtGlass = Draw(h.seed, kDrawCurtain, zk, 0.0f, 1.0f) < kCurtainAtGlassShare;
                z.shutterSustains = Draw(h.seed, kDrawShutter + 70u, zk, 0.0f, 1.0f) < kShutterSustainShare;
            }
            h.zones.push_back(z);
        }
    HouseZone attic;
    attic.attic = true;
    attic.floor = h.floors;
    attic.areaM2 = area;
    attic.windows = 0;
    attic.shutterGone = true;
    // Roof timber 20 kg per m2 of roof (1.15 m2 a m2 of plan); a church's big roof half again.
    attic.fuel0MJ = attic.fuelMJ = area * 20.0f * 1.15f * kTimberMJkg * (spec.kind == HouseKind::Church ? 1.5f : 1.0f);
    h.atticZone = static_cast<int>(h.zones.size());
    h.zones.push_back(attic);
    if (h.f.openWindow && h.zones[0].windows > 0)
        h.zones[0].glass.out = true;
    // (b911) an upper window open (the first upper room)
    if (h.f.openUpper && h.floors > 1 && h.zones[static_cast<std::size_t>(n)].windows > 0)
        h.zones[static_cast<std::size_t>(n)].glass.out = true;
    return h;
}

void IgniteZone(House& h, int zone, Growth g, float smoulderS)
{
    if (zone < 0 || zone >= static_cast<int>(h.zones.size()))
        return;
    HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    if (z.phase != ZonePhase::Idle && z.phase != ZonePhase::Smoulder)
        return;
    z.phase = ZonePhase::Smoulder;
    z.igniteAt = h.t + std::max(smoulderS, 0.0f);
    z.igniteGrowth = g;
}

int IgniteHouseFromEmber(House& h, std::uint32_t drawSeed, bool atticFirst)
{
    int zone = 0;
    if (atticFirst && h.atticZone >= 0)
        zone = h.atticZone;
    else
        zone = static_cast<int>(HeatHash(kDrawEmber, 1u, drawSeed) % static_cast<std::uint32_t>(h.roomsPerFloor));
    // Smoulder: lognormal, median 15 min, sigma 0.55, held to 5 .. 40 min.
    const float u1 = std::max(HeatHash01(kDrawEmber, 2u, drawSeed), 1e-6f);
    const float u2 = HeatHash01(kDrawEmber, 3u, drawSeed);
    const float n = std::sqrt(-2.0f * std::log(u1)) * std::cos(2.0f * kPi * u2);
    const float smoulder = std::clamp(900.0f * std::exp(0.55f * n), 300.0f, 2400.0f);
    Growth g = Growth::Slow;
    if (h.spec.kind == HouseKind::Shed || h.spec.kind == HouseKind::FuelStation)
        g = Growth::Fast;
    else if (h.spec.kind == HouseKind::Barn)
        g = Growth::UltraFast;
    IgniteZone(h, zone, g, smoulder);
    return zone;
}

float EmberSmoulderS(EmberBed bed, std::uint32_t drawSeed)
{
    // lognormal: median, sigma_ln, held to lo .. hi (min; the b911 consult)
    float med = 3.0f, sig = 0.7f, lo = 0.5f, hi = 15.0f;
    if (bed == EmberBed::Attic)
    {
        med = 20.0f;
        lo = 5.0f;
        hi = 90.0f;
    }
    else if (bed == EmberBed::Bedding)
    {
        med = 30.0f;
        sig = 0.6f;
        lo = 10.0f;
        hi = 120.0f;
    }
    const float u1 = std::max(HeatHash01(kDrawBed, 2u, drawSeed), 1e-6f);
    const float u2 = HeatHash01(kDrawBed, 3u, drawSeed);
    const float n = std::sqrt(-2.0f * std::log(u1)) * std::cos(2.0f * kPi * u2);
    return 60.0f * std::clamp(med * std::exp(sig * n), lo, hi);
}

int IgniteHouseFromEmberOn(House& h, std::uint32_t drawSeed, EmberBed bed, int zone)
{
    if ((bed == EmberBed::Debris || bed == EmberBed::Attic) && h.atticZone >= 0)
        zone = h.atticZone;
    if (zone < 0 || zone >= static_cast<int>(h.zones.size()))
        zone = 0;
    const HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    if (z.phase != ZonePhase::Idle || z.igniteAt >= 0.0f)
        return -1;
    Growth g = Growth::Slow;
    if (h.spec.kind == HouseKind::Shed || h.spec.kind == HouseKind::FuelStation)
        g = Growth::Fast;
    else if (h.spec.kind == HouseKind::Barn)
        g = Growth::UltraFast;
    IgniteZone(h, zone, g, EmberSmoulderS(bed, drawSeed));
    return zone;
}

float ZoneWindowASqrtH(const HouseZone& z)
{
    return WindowASqrtH(z);
}

float ZoneVentAsqrtH(const House& h, int zone)
{
    const HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    float v = 0.0f;
    if (z.attic)
    {
        // Tiles leak; an open roof is wide open.
        return h.roofOpenT >= 0.0f ? 0.2f * z.areaM2 : 0.02f * z.areaM2;
    }
    if (z.windows > 0 && z.glass.out && z.shutterGone)
        v += WindowASqrtH(z);
    if (z.frontDoor && (h.f.frontDoorOpen || IsOpenBuilding(h.spec.kind)))
        v +=
            IsOpenBuilding(h.spec.kind) && h.spec.kind == HouseKind::Barn ? 3.0f * 3.0f * std::sqrt(3.0f) : kDoorASqrtH;
    if (IsOpenBuilding(h.spec.kind) && h.collapseT >= 0.0f)
        v += 0.2f * z.areaM2;
    if (!z.attic && h.collapseT >= 0.0f && z.above == h.atticZone)
        v += 0.05f * z.areaM2; // the roof is gone over it
    if (!z.attic && h.floorFailT >= 0.0f && z.floor == 0 && h.floors > 1)
        v += 0.05f * z.areaM2; // the floor above has fallen in
    // A room with no vented window of its own breathes through an open door
    // into a neighbour's broken window.
    if (h.f.innerDoorsOpen && v <= 0.0f)
        for (int nb : {z.left, z.right})
            if (nb >= 0)
            {
                const HouseZone& o = h.zones[static_cast<std::size_t>(nb)];
                if (o.windows > 0 && o.glass.out && o.shutterGone)
                    v += 0.5f * std::min(WindowASqrtH(o), kDoorASqrtH);
            }
    return v;
}

namespace
{
float RefASqrtH(const House& h, const HouseZone& z)
{
    // Its windows as if open, and the front door if it stands open: what the
    // gas layer's heat is measured against while the glass holds.
    const float r = WindowASqrtH(z) + (z.frontDoor && h.f.frontDoorOpen ? kDoorASqrtH : 0.0f);
    return r > 0.0f ? r : kLeakASqrtH;
}
} // namespace

float ZoneFlashoverRefKw(const House& h, int zone)
{
    if (zone < 0 || zone >= static_cast<int>(h.zones.size()))
        return FlashoverKw(kLeakASqrtH);
    return FlashoverKw(RefASqrtH(h, h.zones[static_cast<std::size_t>(zone)]));
}

float ZoneWindowFlameM(const House& h, int zone)
{
    const HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    if (z.attic || z.windows == 0 || !z.glass.out || !z.shutterGone)
        return 0.0f;
    if (z.phase != ZonePhase::Flashed)
        return 0.0f;
    return WindowFlameHeight(z.winW, z.winH);
}

void StepHouse(House& h, float dt, const float* windowFluxKwM2, const bool* flameContact)
{
    if (dt <= 0.0f)
        return;
    h.t += dt;
    const int nz = static_cast<int>(h.zones.size());
    bool anyLit = false, anyPending = false;
    for (int i = 0; i < nz; ++i)
    {
        HouseZone& z = h.zones[static_cast<std::size_t>(i)];
        // Scheduled ignition.
        if ((z.phase == ZonePhase::Idle || z.phase == ZonePhase::Smoulder) && z.igniteAt >= 0.0f && h.t >= z.igniteAt)
        {
            z.phase = ZonePhase::Growing;
            z.alpha = GrowthAlpha(z.igniteGrowth);
            z.growS = 0.0f;
            z.firstFlameT = h.t;
            if (h.firstFlameT < 0.0f)
                h.firstFlameT = h.t;
        }
        // Shutters burnt through from inside, 5 to 10 min after the glass went.
        if (!z.shutterGone && z.shutterGoneAt >= 0.0f && h.t >= z.shutterGoneAt)
            z.shutterGone = true;
        // From outside: shutters, glass, then the contents behind.
        const float qOut = windowFluxKwM2 ? windowFluxKwM2[i] : 0.0f;
        if (qOut > 0.0f && z.windows > 0 && !z.attic)
        {
            const bool contact = flameContact && flameContact[i];
            float onGlass = qOut;
            if (!z.shutterGone)
            {
                // (b911) a shutter that does not keep flaming only chars and
                // stays shut over the glass (the b911 consult: a quarter keep
                // flaming after a grass flame's touch)
                const bool lit =
                    !z.shutterCharred && (StepLedger(z.shutter, WoodLaw(0.7f), qOut, contact, dt) || z.shutter.ignited);
                if (lit && !z.shutterSustains)
                    z.shutterCharred = true;
                if (lit && z.shutterSustains)
                {
                    // A thin shutter sustains; it burns for about two minutes on the glass.
                    if (z.shutterGoneAt < 0.0f)
                        z.shutterGoneAt = h.t + 120.0f;
                    onGlass = std::max(qOut, 90.0f);
                }
                else
                    onGlass = 0.0f;
            }
            if (!z.glass.out)
                StepGlass(z.glass, onGlass, 0.0f, 0.0f, dt);
            if (z.phase == ZonePhase::Idle)
            {
                // (b911) glass passes only the radiant share of a flame's
                // touch; contents back in the room see kContentsShare of
                // what reaches a curtain hung at the glass
                float qc = z.glass.out ? onGlass : kGlassTransmit * onGlass * (contact ? kContactRadiantShare : 1.0f);
                if (!z.curtainAtGlass)
                    qc *= kContentsShare;
                if (StepLedger(z.curtain, CurtainLaw(), qc, true, dt))
                    Schedule(h, i, h.t, Growth::Fast);
            }
        }
        if (z.phase == ZonePhase::Growing)
        {
            z.growS += dt;
            const float want = z.alpha * z.growS * z.growS;
            const float qfoRef = FlashoverKw(RefASqrtH(h, z));
            if (z.attic)
            {
                z.q = want;
                if (want >= h.f.atticInvolveKw)
                {
                    z.phase = ZonePhase::Flashed;
                    z.flashT = h.t;
                    h.atticInvolvedT = h.t;
                    h.roofOpenAt = h.t + 60.0f * h.f.battenFailMin;
                    h.collapseAt = h.t + 60.0f * h.f.rafterFailMm / h.f.rafterCharMmMin;
                }
            }
            else
            {
                if (z.windows > 0 && !z.glass.out)
                    StepGlass(z.glass, 0.0f, std::min(want, 0.7f * qfoRef), qfoRef, dt);
                if (z.glass.out && !z.shutterGone && z.shutterGoneAt < 0.0f)
                    z.shutterGoneAt =
                        h.t + 60.0f * Draw(h.seed, kDrawShutter, static_cast<std::uint32_t>(i), 5.0f, 10.0f);
                const float vent = ZoneVentAsqrtH(h, i);
                if (vent <= 0.0f)
                {
                    const float cap = 0.7f * qfoRef;
                    z.q = std::min(want, cap);
                    if (want >= cap)
                    {
                        z.capS += dt;
                        // Held at its cap with no opening: it smoulders out
                        // unless shutters are still to burn through.
                        if (z.capS >= 60.0f * h.f.stallMin && z.shutterGoneAt < 0.0f)
                        {
                            z.phase = ZonePhase::Out;
                            z.stalled = true;
                            z.outT = h.t;
                            z.q = 0.0f;
                        }
                    }
                }
                else
                {
                    z.q = want;
                    if (want >= FlashoverKw(vent))
                    {
                        z.phase = ZonePhase::Flashed;
                        OnFlash(h, i);
                    }
                }
            }
            z.fuelMJ = std::max(0.0f, z.fuelMJ - z.q * dt * 1e-3f);
        }
        else if (z.phase == ZonePhase::Flashed || z.phase == ZonePhase::Decaying)
        {
            float qv;
            if (z.attic)
                qv = h.roofOpenT >= 0.0f ? FuelSurfaceKw(h, z) : 0.5f * FuelSurfaceKw(h, z);
            else
                qv = VentLimitedKw(ZoneVentAsqrtH(h, i));
            float q = std::min(qv, FuelSurfaceKw(h, z));
            if (z.fuelMJ < 0.2f * z.fuel0MJ)
            {
                z.phase = ZonePhase::Decaying;
                q *= z.fuelMJ / (0.2f * z.fuel0MJ);
            }
            z.q = q;
            z.fuelMJ = std::max(0.0f, z.fuelMJ - q * dt * 1e-3f);
            if (z.fuelMJ <= kOutShare * z.fuel0MJ)
            {
                z.phase = ZonePhase::Out;
                z.outT = h.t;
                z.q = 0.0f;
            }
        }
        if (z.phase == ZonePhase::Growing || z.phase == ZonePhase::Flashed || z.phase == ZonePhase::Decaying)
            anyLit = true;
        if ((z.phase == ZonePhase::Idle || z.phase == ZonePhase::Smoulder) && z.igniteAt >= 0.0f)
            anyPending = true;
    }
    if (h.roofOpenAt >= 0.0f && h.roofOpenT < 0.0f && h.t >= h.roofOpenAt)
        h.roofOpenT = h.t;
    if (h.collapseAt >= 0.0f && h.collapseT < 0.0f && h.t >= h.collapseAt)
    {
        h.collapseT = h.t;
        if (h.roofOpenT < 0.0f)
            h.roofOpenT = h.t;
    }
    if (h.floorFailAt >= 0.0f && h.floorFailT < 0.0f && h.t >= h.floorFailAt)
        h.floorFailT = h.t;
    if (h.firstFlameT >= 0.0f && h.outT < 0.0f && !anyLit && !anyPending)
        h.outT = h.t;
}

// ---- (kaiju beam heat) ----
float BeamFluxKwM2(float tempK)
{
    const float t2 = tempK * tempK;
    return kStefanBoltzmannKw * t2 * t2;
}

float ZoneFlashoverEnergyKJ(const House& h, int zone)
{
    // what its own fire releases growing to flashover at fast growth:
    // the integral of alpha t^2 to t_fo = sqrt(Q_fo / alpha)
    const float qfo = ZoneFlashoverRefKw(h, zone);
    return qfo * std::sqrt(qfo) / (3.0f * std::sqrt(GrowthAlpha(Growth::Fast)));
}

float HouseBlastEnergyKJ(const House& h)
{
    // its gas volume: the rooms' floors a storey high, the attic half one
    float v = 0.0f;
    for (const HouseZone& z : h.zones)
        v += z.areaM2 * kBlastStoreyM * (z.attic ? 0.5f : 1.0f);
    return kBlastStructKpa * v / (kBlastGamma - 1.0f); // kPa m3 = kJ
}

bool ZoneFlashedAtOnce(const HouseZone& z)
{
    return z.flashT >= 0.0f && z.growS <= 0.0f;
}

namespace
{
// A zone driven straight past flashover by heat from outside: its openings
// blown out, flashed now with no growth behind it, burning at once at what
// its openings (an attic: its roof) let it burn.
bool FlashAtOnce(House& h, int zi)
{
    HouseZone& z = h.zones[static_cast<std::size_t>(zi)];
    if (z.phase == ZonePhase::Flashed || z.phase == ZonePhase::Decaying || z.phase == ZonePhase::Out)
        return false;
    if (!z.attic)
    {
        z.glass.out = z.glass.cracked = true;
        z.shutterGone = true;
    }
    z.phase = ZonePhase::Flashed;
    z.igniteAt = -1.0f;
    z.alpha = GrowthAlpha(Growth::UltraFast);
    z.growS = 0.0f;
    z.capS = 0.0f;
    if (z.firstFlameT < 0.0f)
        z.firstFlameT = h.t;
    if (h.firstFlameT < 0.0f)
        h.firstFlameT = h.t;
    if (z.attic)
    {
        z.flashT = h.t;
        if (h.firstFlashT < 0.0f)
            h.firstFlashT = h.t;
        if (h.atticInvolvedT < 0.0f)
            h.atticInvolvedT = h.t;
        if (h.roofOpenAt < 0.0f)
            h.roofOpenAt = h.t + 60.0f * h.f.battenFailMin;
        if (h.collapseAt < 0.0f)
            h.collapseAt = h.t + 60.0f * h.f.rafterFailMm / h.f.rafterCharMmMin;
        z.q = h.roofOpenT >= 0.0f ? FuelSurfaceKw(h, z) : 0.5f * FuelSurfaceKw(h, z);
    }
    else
    {
        OnFlash(h, zi); // its flash time, and the rooms round it lit as a flashed room lights them
        z.q = std::min(VentLimitedKw(ZoneVentAsqrtH(h, zi)), FuelSurfaceKw(h, z));
    }
    return true;
}
} // namespace

ExtremeDose DoseHouseExtreme(House& h, int zone, float energyKJ)
{
    ExtremeDose r;
    const int nz = static_cast<int>(h.zones.size());
    if (nz <= 0 || !(energyKJ > 0.0f))
        return r;
    if (zone < 0 || zone >= nz)
        zone = 0;
    r.zone = zone;
    r.energyKJ = energyKJ;
    r.flashKJ = ZoneFlashoverEnergyKJ(h, zone);
    r.blastKJ = HouseBlastEnergyKJ(h);
    // the room it entered is driven past flashover first; what is left over
    // bursts the building's gas
    if (energyKJ >= r.flashKJ + r.blastKJ)
    {
        // the structural blast: the roof's covering lifted, then every zone
        // through by the blast's flame front
        r.blast = true;
        if (h.roofOpenT < 0.0f)
        {
            h.roofOpenT = h.t;
            h.roofOpenAt = h.t;
        }
        // the overpressure the burst raises in its gas: past
        // kBlastCollapseKpa its roof is blown off and the house is gutted
        // (falls in now); a timber shed's or barn's boarding does not stand
        // even the least blast: it falls in and burns as an open heap
        r.overKpa = (energyKJ - r.flashKJ) / std::max(r.blastKJ, 1.0f) * kBlastStructKpa;
        if ((IsOpenBuilding(h.spec.kind) || r.overKpa >= kBlastCollapseKpa) && h.collapseT < 0.0f)
        {
            h.collapseT = h.collapseAt = h.t;
            r.collapse = true;
        }
        float fuel = 0.0f;
        for (HouseZone& z : h.zones)
        {
            fuel += kBlastFuelShare * z.fuelMJ;
            z.fuelMJ *= 1.0f - kBlastFuelShare;
        }
        r.fireballKg = fuel / kBlastTimberMJkg;
        for (int i = 0; i < nz; ++i)
            r.flashed += FlashAtOnce(h, i) ? 1 : 0;
        return r;
    }
    if (energyKJ >= r.flashKJ)
    {
        r.flashed = FlashAtOnce(h, zone) ? 1 : 0;
        return r;
    }
    // under flashover: the room's contents alight, its glass out
    HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    if (z.phase == ZonePhase::Idle || z.phase == ZonePhase::Smoulder)
    {
        if (!z.attic)
        {
            z.glass.out = z.glass.cracked = true;
            z.shutterGone = true;
        }
        IgniteZone(h, zone, Growth::Fast, 0.0f);
        r.caught = true;
    }
    return r;
}

float HouseHrrKw(const House& h)
{
    float q = 0.0f;
    for (const HouseZone& z : h.zones)
        q += z.q;
    return q;
}

bool HouseBurning(const House& h)
{
    return h.firstFlameT >= 0.0f && h.outT < 0.0f;
}

// ---- Tanks ----
LiquidProps LiquidPropsOf(LiquidFuel f)
{
    if (f == LiquidFuel::Diesel)
        return {3.0f, 840.0f, 44.4f};
    return {4.5f, 740.0f, 43.7f};
}

float TankFlowM3s(float holeDiameterM, float headM)
{
    if (holeDiameterM <= 0.0f || headM <= 0.0f)
        return 0.0f;
    const float a = 0.25f * kPi * holeDiameterM * holeDiameterM;
    return kOrificeCd * a * std::sqrt(2.0f * kG * headM);
}

namespace
{
float HeadAboveHole(const FuelTankSpec& tank, float holeHeightM)
{
    const float h0 = tank.volumeM3 / std::max(tank.planAreaM2, 0.01f);
    return std::max(h0 - std::max(holeHeightM, 0.0f), 0.0f);
}
} // namespace

float TankDrainS(const FuelTankSpec& tank, float holeDiameterM, float holeHeightM)
{
    const float h0 = HeadAboveHole(tank, holeHeightM);
    if (holeDiameterM <= 0.0f || h0 <= 0.0f)
        return 0.0f;
    const float a = 0.25f * kPi * holeDiameterM * holeDiameterM;
    return tank.planAreaM2 / (kOrificeCd * a) * std::sqrt(2.0f * h0 / kG);
}

float TankHeadAt(const FuelTankSpec& tank, float holeDiameterM, float tS, float holeHeightM)
{
    const float h0 = HeadAboveHole(tank, holeHeightM);
    const float tEnd = TankDrainS(tank, holeDiameterM, holeHeightM);
    if (tEnd <= 0.0f || tS >= tEnd)
        return 0.0f;
    const float r = std::sqrt(h0) * (1.0f - std::max(tS, 0.0f) / tEnd);
    return r * r;
}

float LeakPoolAreaM2(const FuelTankSpec& tank, float holeDiameterM, float tS, float holeHeightM)
{
    const float q = TankFlowM3s(holeDiameterM, TankHeadAt(tank, holeDiameterM, tS, holeHeightM));
    const float v = LiquidPropsOf(tank.fuel).regressionMmMin * 1e-3f / 60.0f;
    return q / v;
}

float PoolHrrKw(LiquidFuel f, float areaM2)
{
    const LiquidProps p = LiquidPropsOf(f);
    const float mDot = p.regressionMmMin * 1e-3f / 60.0f * p.densityKgM3; // kg/m2 s
    return mDot * std::max(areaM2, 0.0f) * p.heatMJkg * 1000.0f;
}

float RuptureBurnS(const FuelTankSpec& tank, float poolAreaM2)
{
    const float v = LiquidPropsOf(tank.fuel).regressionMmMin * 1e-3f / 60.0f;
    return tank.volumeM3 / (std::max(poolAreaM2, 1.0f) * v);
}

float FragmentHoleDiameterM(float u1, float u2)
{
    u1 = std::max(u1, 1e-6f);
    const float n = std::sqrt(-2.0f * std::log(u1)) * std::cos(2.0f * kPi * u2);
    return std::clamp(0.027f * std::exp(0.2f * n), 0.0225f, 0.035f);
}

float EquivalentHoleDiameterM(float d, int n)
{
    return d * std::sqrt(static_cast<float>(std::max(n, 0)));
}

// ---- Vehicles ----
VehicleSpec VehicleSpecOf(VehicleClass cls)
{
    VehicleSpec s;
    s.cls = cls;
    switch (cls)
    {
        case VehicleClass::Jeep:
            s.fuelLitres = 78.0f;
            s.tyres = 4;
            s.canvas = true;
            break;
        case VehicleClass::Truck:
        case VehicleClass::Tanker:
            s.fuelLitres = 360.0f;
            s.tyres = 6;
            s.canvas = cls == VehicleClass::Truck;
            break;
        default:
            break;
    }
    return s;
}

namespace
{
VehiclePartState& Part(VehicleFire& v, VehiclePart p)
{
    return v.parts[static_cast<int>(p)];
}
const VehiclePartState& Part(const VehicleFire& v, VehiclePart p)
{
    return v.parts[static_cast<int>(p)];
}
void SetPart(VehicleFire& v, VehiclePart p, const LedgerLaw& law, float fuelMJ, float peakKw, Growth g)
{
    VehiclePartState& s = Part(v, p);
    s.present = true;
    s.law = law;
    s.fuel0MJ = s.fuelMJ = fuelMJ;
    s.peakKw = peakKw;
    s.alpha = GrowthAlpha(g);
}
void Light(VehicleFire& v, VehiclePart p)
{
    VehiclePartState& s = Part(v, p);
    if (!s.present || s.burning || s.burnt)
        return;
    s.burning = true;
    s.ledger.ignited = true;
    s.igniteT = v.t;
    s.growS = 0.0f;
    if ((p == VehiclePart::Cab || p == VehiclePart::Fuel) && v.wreckT < 0.0f)
        v.wreckT = v.t;
}
// The flux a burning part puts on another at its peak (kW/m2; judgement on
// the objects design's component table).
float Coupling(VehiclePart from, VehiclePart to)
{
    using P = VehiclePart;
    switch (from)
    {
        case P::Underbody:
            return to == P::Tyres ? 40.0f : (to == P::Cab ? 12.0f : 0.0f);
        case P::Canvas:
            return to == P::Bed ? 40.0f : 0.0f; // its flux on the cab is the spec's
        case P::Cab:
            return to == P::Tyres ? 35.0f : (to == P::Canvas ? 90.0f : (to == P::Bed ? 20.0f : 0.0f));
        case P::Tyres:
            return to == P::Cab ? 8.0f : (to == P::Underbody ? 30.0f : 0.0f); // 8: under the seats' CHF
        case P::Bed:
            return to == P::Cab ? 25.0f : (to == P::Tyres ? 20.0f : (to == P::Canvas ? 60.0f : 0.0f));
        case P::Fuel:
            return 90.0f; // a pool fire under it: flame contact on everything
        default:
            return 0.0f;
    }
}
} // namespace

LedgerLaw SeatLaw()
{
    return ThickSolidLaw(12.0f, 220.0f, 30.0f);
}

VehicleFire BuildVehicleFire(const VehicleSpec& spec, std::uint32_t seed)
{
    VehicleFire v;
    v.spec = spec;
    const bool truck = spec.cls == VehicleClass::Truck || spec.cls == VehicleClass::Tanker;
    v.debris = spec.litterUnder && HeatHash01(5u, 0u, seed) < spec.debrisShare;
    v.canvasTreated = spec.canvas && HeatHash01(6u, 0u, seed) < spec.canvasTreatedShare;
    if (spec.litterUnder)
    {
        if (v.debris)
        {
            // (step 16) a debris pad: the old pad's numbers (the consult: 20
            // to 60 MJ, 100 to 300 kW, 2 to 5 min, J)
            SetPart(v, VehiclePart::Underbody, LitterLaw(), truck ? 60.0f : 40.0f, 300.0f, Growth::Fast);
        }
        else
        {
            // (step 16) the cell's cured grass under it: load x footprint x
            // kPadLoadShare x 18.6 MJ/kg, flaming its length over the front's
            // rate plus the residence time, at once
            const float area = spec.padFootprintM2 > 0.0f ? spec.padFootprintM2 : (truck ? 17.0f : 5.0f);
            const float len = spec.padLengthM > 0.0f ? spec.padLengthM : (truck ? 7.0f : 4.0f);
            const float mj = std::max(spec.padLoadKgM2, 0.0f) * area * kPadLoadShare * kPadHeatMJkg;
            const float burnS = std::max(spec.padResidenceS, 1.0f) + len / std::max(spec.padRosMps, 0.02f);
            SetPart(v, VehiclePart::Underbody, LitterLaw(), mj, mj * 1000.0f / burnS, Growth::UltraFast);
            Part(v, VehiclePart::Underbody).alpha = 1e9f; // no growth: the grass flames at once
        }
    }
    SetPart(v, VehiclePart::Cab, SeatLaw(), 1500.0f, 1750.0f, Growth::Medium);
    // Car tyre 0.4 GJ at 0.15 to 0.25 MW; truck tyre 2.5 GJ at 0.6 to 0.9 MW.
    const float tyreMJ = truck ? 2500.0f : 400.0f, tyreKw = truck ? 750.0f : 250.0f;
    SetPart(v, VehiclePart::Tyres, TyreLaw(), tyreMJ * static_cast<float>(spec.tyres),
            tyreKw * static_cast<float>(spec.tyres), Growth::Medium);
    const LiquidProps lp = LiquidPropsOf(spec.fuel);
    // A vented tank meters its fuel into a small pool (0.8 m2 a car, 1.5 a
    // truck: a car's peak stays in the measured 1.5 to 4 MW of older cars);
    // the design's free 7.5 m2 pool is a burst tank's.
    SetPart(v, VehiclePart::Fuel, LedgerLaw{}, spec.fuelLitres * 1e-3f * lp.densityKgM3 * lp.heatMJkg,
            PoolHrrKw(spec.fuel, truck ? 1.5f : 0.8f), Growth::UltraFast);
    Part(v, VehiclePart::Fuel).law.threshold = 1e30f; // only the fire itself reaches the fuel
    if (spec.canvas)
    {
        LedgerLaw cl = CanvasLaw();
        if (v.canvasTreated)
        {
            cl.qCritKwM2 = kCanvasTreatedQcrKwM2;
            cl.threshold = kCanvasTreatedThreshold;
        }
        SetPart(v, VehiclePart::Canvas, cl, truck ? 150.0f : 30.0f, truck ? 1500.0f : 500.0f, Growth::Fast);
    }
    if (spec.cls == VehicleClass::Truck)
        SetPart(v, VehiclePart::Bed, WoodLaw(0.7f), 5000.0f, 3000.0f, Growth::Medium);
    if (v.spec.canvasOnCabKwM2 < 0.0f)
    {
        // (step 16) a burning top falls in on the seats on kCanvasFallShare of
        // tops (J), lying on them at kCanvasFallKwM2 (20 to 40, J: the
        // consult's 30 is a seat's about 2 min, so 30 to 40 lights about half
        // the time within a top's burn); otherwise none (was 15 to 40 on
        // every top, times its share of its peak)
        const float u = HeatHash01(1u, 0u, seed);
        v.spec.canvasOnCabKwM2 = u < kCanvasFallShare ? 30.0f + 10.0f * (u / kCanvasFallShare) : 0.0f;
    }
    v.fuelLineS = 120.0f + 180.0f * HeatHash01(2u, 0u, seed);
    v.tankAfterCabS = spec.tankUnderSeat ? kSeatTankMinS + (kSeatTankMaxS - kSeatTankMinS) * HeatHash01(3u, 0u, seed)
                                         : 300.0f + 300.0f * HeatHash01(3u, 0u, seed);
    return v;
}

bool IgniteVehiclePart(VehicleFire& v, VehiclePart p)
{
    const VehiclePartState& s = v.parts[static_cast<int>(p)];
    if (!s.present || s.burning || s.burnt)
        return false;
    Light(v, p);
    return true;
}

namespace
{
// A part gone out early: what burnt of it stays burnt (a holed canvas, a
// scorched tyre), the rest no longer burns.
void PutOut(VehiclePartState& s)
{
    s.burning = false;
    s.burnt = true;
    s.q = 0.0f;
}
} // namespace

void StepVehicleFire(VehicleFire& v, float dt, const float* partFluxKwM2, bool pilot, const bool* partPilot)
{
    if (dt <= 0.0f)
        return;
    v.t += dt;
    // Flux on each part from outside and from the parts burning now.
    float q[kVehicleParts] = {};
    float own[kVehicleParts] = {};
    for (int j = 0; j < kVehicleParts; ++j)
    {
        q[j] = own[j] = partFluxKwM2 ? partFluxKwM2[j] : 0.0f;
        for (int i = 0; i < kVehicleParts; ++i)
        {
            const VehiclePartState& s = v.parts[i];
            if (i == j || !s.burning || s.peakKw <= 0.0f)
                continue;
            float c = Coupling(static_cast<VehiclePart>(i), static_cast<VehiclePart>(j));
            if (static_cast<VehiclePart>(i) == VehiclePart::Canvas && static_cast<VehiclePart>(j) == VehiclePart::Cab)
            {
                // (step 16) a fallen top lies burning on the seats: its flux
                // for as long as it burns (the consult's 30 to 90 s), not
                // its share of its peak
                q[j] += v.spec.canvasOnCabKwM2;
                continue;
            }
            q[j] += c * std::min(s.q / s.peakKw, 1.0f);
        }
    }
    for (int j = 0; j < kVehicleParts; ++j)
    {
        VehiclePartState& s = v.parts[j];
        if (!s.present || s.burning || s.burnt)
            continue;
        LedgerLaw law = s.law;
        bool lit = pilot || q[j] > 0.0f;
        if (static_cast<VehiclePart>(j) == VehiclePart::Canvas && partPilot)
        {
            // (step 16) no flame touching the canvas (nor a burning part
            // under it): its autoignition q_cr (Babrauskas 2003, M)
            if (!partPilot[j] && q[j] - own[j] <= 0.0f)
                law.qCritKwM2 = std::max(law.qCritKwM2, kCanvasAutoQcrKwM2);
            lit = q[j] > 0.0f;
        }
        if (StepLedger(s.ledger, law, q[j], lit, dt))
        {
            s.ledger.ignited = false;
            Light(v, static_cast<VehiclePart>(j));
        }
    }
    // (step 16) a lit tyre burns on only while a flux of kTyreHoldKwM2 keeps
    // reaching it for kTyreHoldS; otherwise it goes out within kTyreOutS (J)
    {
        VehiclePartState& ty = Part(v, VehiclePart::Tyres);
        const int jt = static_cast<int>(VehiclePart::Tyres);
        if (ty.burning && v.tyreHoldS < kTyreHoldS)
        {
            if (q[jt] >= kTyreHoldKwM2)
            {
                v.tyreHoldS += dt;
                v.tyreLowS = 0.0f;
            }
            else if ((v.tyreLowS += dt) >= kTyreOutS)
                PutOut(ty);
        }
    }
    // (step 16) a lit wooden bed burns on only while kBedHoldKwM2 reaches it
    // for kBedHoldS; otherwise it goes out within kTyreOutS (charred planks)
    {
        VehiclePartState& bd = Part(v, VehiclePart::Bed);
        const int jb = static_cast<int>(VehiclePart::Bed);
        if (bd.burning && v.bedHoldS < kBedHoldS)
        {
            if (q[jb] >= kBedHoldKwM2)
            {
                v.bedHoldS += dt;
                v.bedLowS = 0.0f;
            }
            else if ((v.bedLowS += dt) >= kTyreOutS)
                PutOut(bd);
        }
    }
    // (step 16) a treated canvas goes out unless held at kCanvasTreatedHoldKwM2
    if (v.canvasTreated)
    {
        VehiclePartState& cv = Part(v, VehiclePart::Canvas);
        const int jc = static_cast<int>(VehiclePart::Canvas);
        if (cv.burning)
        {
            if (q[jc] >= kCanvasTreatedHoldKwM2)
                v.canvasLowS = 0.0f;
            else if ((v.canvasLowS += dt) >= kCanvasTreatedOutS)
                PutOut(cv);
        }
    }
    // (step 16) the fuel line's hose joints under the flaming pad and the
    // sustained fires round them (no timer), the tank into a cab fire
    if (Part(v, VehiclePart::Underbody).burning)
        v.underbodyFireS += dt;
    {
        const auto share = [&](VehiclePart p)
        {
            const VehiclePartState& s = Part(v, p);
            return s.burning && s.peakKw > 0.0f ? std::min(s.q / s.peakKw, 1.0f) : 0.0f;
        };
        const float qh =
            std::max({kHosePadKwM2 * share(VehiclePart::Underbody), kHoseSustainedKwM2 * share(VehiclePart::Tyres),
                      kHoseSustainedKwM2 * share(VehiclePart::Cab), kHoseSustainedKwM2 * share(VehiclePart::Bed)});
        LedgerLaw hl;
        hl.qCritKwM2 = kHoseQcrKwM2;
        hl.exponent = 1.0f;
        hl.threshold = kHoseThreshold * (v.spec.fuel == LiquidFuel::Diesel ? kHoseDieselK : 1.0f);
        hl.coolTauS = kHoseCoolS;
        if (StepLedger(v.hose, hl, qh, true, dt))
            Light(v, VehiclePart::Fuel);
    }
    if (Part(v, VehiclePart::Cab).burning)
    {
        v.cabFireS += dt;
        if (v.cabFireS >= v.tankAfterCabS)
            Light(v, VehiclePart::Fuel);
    }
    for (int j = 0; j < kVehicleParts; ++j)
    {
        VehiclePartState& s = v.parts[j];
        if (!s.burning)
            continue;
        s.growS += dt;
        float qq = std::min(s.peakKw, s.alpha * s.growS * s.growS);
        if (s.fuelMJ < 0.2f * s.fuel0MJ)
            qq = std::min(qq, s.peakKw * s.fuelMJ / (0.2f * s.fuel0MJ));
        s.q = qq;
        s.fuelMJ = std::max(0.0f, s.fuelMJ - qq * dt * 1e-3f);
        if (s.fuelMJ <= kOutShare * s.fuel0MJ)
        {
            s.burning = false;
            s.burnt = true;
            s.q = 0.0f;
        }
    }
}

bool VehicleDamaged(const VehicleFire& v)
{
    for (const VehiclePartState& s : v.parts)
        if (s.burning || s.burnt)
            return true;
    return false;
}

float VehicleHrrKw(const VehicleFire& v)
{
    float q = 0.0f;
    for (const VehiclePartState& s : v.parts)
        q += s.q;
    return q;
}

} // namespace Poseidon::firespread
