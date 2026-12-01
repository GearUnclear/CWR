#include <Poseidon/World/Simulation/FireHeatWorld.hpp>

#include <Poseidon/World/Simulation/FireHouseState.hpp>
#include <Poseidon/World/Simulation/FireSave.hpp>

#include <Poseidon/Foundation/Logging/Logging.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <type_traits>
#include <unordered_set>

namespace Poseidon::firespread
{

namespace
{
constexpr float kPi = 3.14159265f;
constexpr float kReachTileM = 32.0f;

std::uint32_t ReachKey(std::int32_t ix, std::int32_t iz)
{
    return (static_cast<std::uint32_t>((ix + 32768) & 0xFFFF) << 16) |
           static_cast<std::uint32_t>((iz + 32768) & 0xFFFF);
}
std::int32_t ReachIndex(float v)
{
    return static_cast<std::int32_t>(std::floor(v / kReachTileM));
}

// Heskestad inverted: the heat release (kW) of a flame L long over a base D across.
float HrrFromFlame(float flameM, float diameterM)
{
    const float k = (std::max(flameM, 0.0f) + 1.02f * std::max(diameterM, 0.0f)) / 0.235f;
    return std::pow(std::max(k, 0.0f), 2.5f);
}

// (route) A Poisson count of mean lambda from one uniform (its inverse CDF).
int PoissonOf(float lambda, float u)
{
    if (lambda <= 0.0f)
        return 0;
    float p = std::exp(-lambda), c = p;
    int k = 0;
    while (u > c && k < 256)
    {
        ++k;
        p *= lambda / static_cast<float>(k);
        c += p;
    }
    return k;
}
// A standard normal from two uniforms (Box-Muller).
float NormalOf(float u1, float u2)
{
    return std::sqrt(-2.0f * std::log(std::clamp(u1, 1e-6f, 1.0f))) * std::cos(6.2831853f * u2);
}
// How much of [a, b] lies in [lo, hi].
float Overlap(float a, float b, float lo, float hi)
{
    return std::max(0.0f, std::min(b, hi) - std::max(a, lo));
}

const char* SideOf(const HeatReceiver& r)
{
    if (r.nx * r.nx + r.nz * r.nz < 0.25f)
        return "-";
    if (std::fabs(r.nz) >= std::fabs(r.nx))
        return r.nz > 0.0f ? "n" : "s";
    return r.nx > 0.0f ? "e" : "w";
}

const char* KindName(ReceptorKind k)
{
    switch (k)
    {
        case ReceptorKind::Building:
            return "building";
        case ReceptorKind::Vehicle:
            return "vehicle";
        case ReceptorKind::Ground:
            return "ground";
        default:
            return "plant";
    }
}

const char* PartName(int j)
{
    switch (static_cast<VehiclePart>(j))
    {
        case VehiclePart::Underbody:
            return "underbody";
        case VehiclePart::Canvas:
            return "canvas";
        case VehiclePart::Cab:
            return "cab";
        case VehiclePart::Tyres:
            return "tyres";
        case VehiclePart::Fuel:
            return "fuel";
        case VehiclePart::Bed:
            return "bed";
        default:
            return "part";
    }
}

HouseKind HouseKindOf(BuildingKind k)
{
    switch (k)
    {
        case BuildingKind::Shed:
            return HouseKind::Shed;
        case BuildingKind::Barn:
            return HouseKind::Barn;
        case BuildingKind::Church:
            return HouseKind::Church;
        case BuildingKind::FuelStation:
            return HouseKind::FuelStation;
        case BuildingKind::Masonry:
            return HouseKind::Masonry;
        default:
            return HouseKind::StoneHouse;
    }
}

const char* CeilingName(Ceiling c)
{
    switch (c)
    {
        case Ceiling::OpenHatch:
            return "hatch";
        case Ceiling::Boards:
            return "boards";
        case Ceiling::TongueGroove:
            return "tg";
        default:
            return "lath";
    }
}

LedgerLaw Piloted(LedgerLaw l)
{
    l.needsPilot = true;
    return l;
}

// A cab's shell (OBJECTS-DESIGN.md C, painted steel and toughened glass):
// n = 1 above kCabShellQcrKwM2 to 2500 kW s/m2; it cools back with 300 s.
// (step 16, p16 consult: a 0.8 mm steel door at 90 kW/m2 reaches 150 to 200 C
// in a grass flame's 7 s, scorching paint and seals; tempered glass survives
// about 40 kW/m2 for minutes (Mowrer 1998; Babrauskas 2011); cars in grass
// burnovers kept their glass (Leonard et al. 2006): q_cr 10 to 20 (J), and
// kCabLeak of the outside flux reaches the seats through it, not
// kGlassTransmit's 30% (J). 36 s at 90, 83 s at 50.)
constexpr float kCabShellQcrKwM2 = 20.0f;
constexpr float kCabLeak = 0.1f;
// (step 16) an open side (an M151 has no doors, a UAZ's canvas doors once
// burnt) lets this share of the flame on its side onto the seats (the
// seats' inboard offset; J), with no shell.
constexpr float kOpenSideShare = 0.5f;
LedgerLaw CabShieldLaw()
{
    LedgerLaw l;
    l.qCritKwM2 = kCabShellQcrKwM2;
    l.exponent = 1.0f;
    l.threshold = 2500.0f;
    l.coolTauS = 300.0f;
    return l;
}
} // namespace

float BrandDayShare(float m1h)
{
    return std::clamp((kDayTypicalM1h - m1h) / (kDayTypicalM1h - kDayWorstM1h), 0.0f, 1.0f);
}

// ---- Ids ----
std::uint32_t HeatCellId(std::int32_t i, std::int32_t j)
{
    const std::uint32_t id =
        (static_cast<std::uint32_t>((i + 16384) & 0x7FFF) << 15) | static_cast<std::uint32_t>((j + 16384) & 0x7FFF);
    return id ? id : 1u;
}
std::uint64_t VehiclePartFireId(int vehicleIndex, int part)
{
    return kVehiclePartFireBit | (static_cast<std::uint64_t>((vehicleIndex + 1) & 0xFFFFF) << 8) |
           static_cast<std::uint64_t>(part & 0xFF);
}
std::uint32_t HeatObjectId(std::uint64_t objectFireId)
{
    if (objectFireId >> 63)
    {
        // a building's part: (1 << 63) | (index + 1) << 8 | part (FireWorld::BuildingFires)
        const std::uint32_t idx1 = static_cast<std::uint32_t>((objectFireId >> 8) & 0x1FFFFFu);
        return kHeatIdObject | (1u << 29) | (idx1 << 8) | static_cast<std::uint32_t>(objectFireId & 0xFFu);
    }
    if (objectFireId & kVehiclePartFireBit)
    {
        // (steps 12 and 13) a parked vehicle's part (VehiclePartFireId)
        const std::uint32_t idx1 = static_cast<std::uint32_t>((objectFireId >> 8) & 0xFFFFFu);
        return kHeatIdObject | (1u << 28) | (idx1 << 8) | static_cast<std::uint32_t>(objectFireId & 0xFFu);
    }
    std::uint32_t h = static_cast<std::uint32_t>(objectFireId ^ (objectFireId >> 32)) * 2654435761u;
    h ^= h >> 15;
    return kHeatIdObject | (h & ((1u << 28) - 1u)) | 1u;
}
std::uint32_t HeatShrubId(float x, float z)
{
    const std::uint32_t h =
        HeatHash(static_cast<std::uint32_t>(static_cast<std::int32_t>(std::floor(x * 10.0f))),
                 static_cast<std::uint32_t>(static_cast<std::int32_t>(std::floor(z * 10.0f))), 0x5A7Bu);
    return kHeatIdShrub | (h & 0x3FFFFFFFu) | 1u;
}
namespace
{
// A building's own parts' ids (HeatObjectId) carry its index in these bits.
std::uint32_t BuildingExcludeId(int index)
{
    return kHeatIdObject | (1u << 29) | ((static_cast<std::uint32_t>(index + 1) & 0x1FFFFFu) << 8);
}
constexpr std::uint32_t kBuildingExcludeMask = 0xFFFFFF00u;
// (steps 12 and 13) A parked vehicle's own parts' ids (HeatObjectId).
std::uint32_t VehicleExcludeId(int index)
{
    return kHeatIdObject | (1u << 28) | ((static_cast<std::uint32_t>(index + 1) & 0xFFFFFu) << 8);
}
} // namespace

// ---- Sources ----
CellFlameNow CellFlameAt(const Cell& c, double t, float stepSec)
{
    CellFlameNow f;
    if (c.state != CellState::Burning || c.flameSec <= 0.0f)
        return f;
    // StrengthOf, at t: from when the front entered its square to the end of
    // its window, then (an ignition line's cell) its backing phase's.
    const double ign = static_cast<double>(c.igniteTime);
    f.backing = c.hasBack && t >= ign + static_cast<double>(c.flameSec);
    double from = static_cast<double>(c.entryTime), to = ign + static_cast<double>(c.flameSec) - stepSec;
    if (f.backing)
    {
        from = ign + static_cast<double>(c.flameSec);
        to = static_cast<double>(c.backIgnite) + static_cast<double>(c.backFlameSec) - stepSec;
    }
    const float age = static_cast<float>(t - from);
    if (age <= 0.0f)
        return f;
    const float life = std::max(static_cast<float>(to - from), 0.5f);
    const float in = std::min(1.0f, age / std::max(0.5f, std::min(3.0f, 0.2f * life)));
    const float out = std::clamp((life - age) / (0.4f * life), 0.0f, 1.0f);
    const float s = in * out;
    if (s <= 0.0f)
        return f;
    f.on = true;
    f.strength = s;
    const float flame = f.backing ? c.backFlameM : c.flameM;
    f.flameMaxM = flame;
    f.flameM = flame * (0.3f + 0.7f * s);
    f.intensityKwM = f.backing ? c.backIntensityKwM : c.intensityKwM;
    // FillFront's planar front, at t.
    const float vlife = std::max((f.backing ? c.backFlameSec : c.flameSec) - stepSec, 0.5f);
    const float vage = static_cast<float>(t - static_cast<double>(f.backing ? c.backIgnite : c.igniteTime));
    f.crossSec = std::min(f.backing ? c.backCross : c.crossSec, vlife);
    f.frontX = f.backing ? c.backX : c.frontX;
    f.frontZ = f.backing ? c.backZ : c.frontZ;
    f.rateMps = f.backing ? c.backRate : c.rateMps;
    f.across = f.crossSec > 0.0f ? std::clamp(vage / f.crossSec, 0.0f, 1.0f) : 0.5f;
    // (beyond its far edge: how long since it crossed, for a run on into a built square)
    f.past = f.crossSec > 0.0f ? std::max(vage - f.crossSec, 0.0f) : 0.0f;
    return f;
}

void LeanAxis(float tiltRad, float windX, float windZ, float& ax, float& ay, float& az)
{
    const float w = std::sqrt(windX * windX + windZ * windZ);
    if (w < 0.1f || tiltRad <= 0.0f)
    {
        ax = 0.0f;
        ay = 1.0f;
        az = 0.0f;
        return;
    }
    const float s = std::sin(tiltRad);
    ax = s * windX / w;
    ay = std::cos(tiltRad);
    az = s * windZ / w;
}

bool CellPanelSource(std::uint32_t id, float cx, float cz, float groundY, float cellM, const CellFlameNow& f,
                     float residenceSec, float midflameMs, float windX, float windZ, std::uint8_t builtSides,
                     HeatSource& out)
{
    if (!f.on || f.flameM < 0.05f)
        return false;
    float dx = f.frontX, dz = f.frontZ;
    const bool front = f.crossSec > 0.0f && dx * dx + dz * dz > 0.25f;
    if (front)
    {
        const float l = std::sqrt(dx * dx + dz * dz);
        dx /= l;
        dz /= l;
    }
    // The flaming strip: R t_r deep behind its leading edge.
    const float depth = std::clamp(f.rateMps * residenceSec, 0.2f, cellM);
    float off = 0.0f;
    if (front)
    {
        float lead = (f.across - 0.5f) * cellM;
        // A side ahead that borders a building's bare cell: its ground runs on
        // into that square (BuiltRunOn) up to the building's apron.
        const std::uint8_t bit = std::fabs(dx) >= std::fabs(dz) ? (dx > 0.0f ? 1u : 2u) : (dz > 0.0f ? 4u : 8u);
        if ((builtSides & bit) && f.past > 0.0f)
            lead = 0.5f * cellM + std::min(f.past * f.rateMps, 0.5f * cellM);
        off = lead - 0.5f * depth;
        off = std::clamp(off, -0.5f * cellM, cellM);
    }
    out = HeatSource();
    out.id = id;
    out.kind = HeatSourceKind::Panel;
    out.x = cx + dx * off * (front ? 1.0f : 0.0f);
    out.z = cz + dz * off * (front ? 1.0f : 0.0f);
    out.y = groundY;
    LeanAxis(FlameTiltRad(midflameMs, f.flameM), windX, windZ, out.axisX, out.axisY, out.axisZ);
    out.widthM = cellM;
    out.flameM = f.flameM;
    out.depthM = depth;
    out.faceX = front ? dx : 0.0f;
    out.faceZ = front ? dz : 0.0f;
    out.emissiveKwM2 = FlameEmissive(kPanelFlameK, depth);
    out.hrrKw = std::max(f.intensityKwM, 0.0f) * cellM;
    out.radiantFrac = 0.17f;
    out.contactKwM2 = 90.0f;
    const float mwm = std::max(f.intensityKwM, 0.0f) * 1e-3f;
    // (b911) a weak head lofts nothing (kPanelEmberMinMWm .. kPanelEmberFullMWm)
    const float loft = std::clamp((mwm - kPanelEmberMinMWm) / (kPanelEmberFullMWm - kPanelEmberMinMWm), 0.0f, 1.0f);
    out.emberRate = kPanelEmbersPerMWm * mwm * loft * f.strength * (cellM / 8.0f);
    out.emberMedianM = kPanelEmberMedianM + kPanelEmberMedianPerMWm * mwm;
    out.emberSigmaLn = kPanelEmberSigma;
    out.emberCapM = mwm > kPanelEmberCapHighMWm ? kPanelEmberCapHighM : kPanelEmberCapM;
    return true;
}

bool TorchSource(std::uint32_t id, float x, float z, float groundY, float treeH, float torchM, float windMs,
                 float windX, float windZ, HeatSource& out)
{
    if (torchM < 0.3f || treeH <= 0.0f)
        return false;
    out = HeatSource();
    out.id = id;
    out.kind = HeatSourceKind::Column;
    out.x = x;
    out.z = z;
    out.y = groundY + 0.3f * treeH;
    out.widthM = std::max(0.5f * treeH, 1.0f);
    out.flameM = torchM;
    out.depthM = out.widthM;
    // the crown's wind: about 0.6 of the 10 m wind
    LeanAxis(FlameTiltRad(0.6f * windMs, torchM), windX, windZ, out.axisX, out.axisY, out.axisZ);
    out.emissiveKwM2 = kTorchEmissive;
    out.hrrKw = HrrFromFlame(torchM, out.widthM);
    out.radiantFrac = 0.3f;
    out.contactKwM2 = 100.0f;
    out.emberRate = 20.0f * std::min(torchM / std::max(treeH, 1.0f), 1.0f);
    out.emberMedianM = 30.0f;
    out.emberSigmaLn = 0.9f;
    out.emberCapM = 300.0f;
    return true;
}

bool ShrubSource(std::uint32_t id, float x, float y, float z, float radiusM, float flameM, float midflameMs,
                 float windX, float windZ, HeatSource& out)
{
    if (flameM < 0.1f)
        return false;
    out = HeatSource();
    out.id = id;
    out.kind = HeatSourceKind::Column;
    out.x = x;
    out.y = y;
    out.z = z;
    out.widthM = std::max(2.0f * radiusM, 0.5f);
    out.flameM = flameM;
    out.depthM = out.widthM;
    LeanAxis(FlameTiltRad(midflameMs, flameM), windX, windZ, out.axisX, out.axisY, out.axisZ);
    out.emissiveKwM2 = kShrubEmissive;
    // a single shrub 0.1 to 1 MW (Etlinger and Beall 2004)
    out.hrrKw = std::clamp(HrrFromFlame(flameM, out.widthM), 100.0f, 1000.0f);
    out.radiantFrac = 0.3f;
    out.contactKwM2 = 90.0f;
    out.emberRate = 5.0f;
    out.emberMedianM = 15.0f;
    out.emberSigmaLn = 0.8f;
    out.emberCapM = 60.0f;
    return true;
}

bool ObjectFireSource(const ObjectFire& of, float tiltRad, float windX, float windZ, HeatSource& out)
{
    if (of.shape == ObjectFireShape::Ball || of.shape == ObjectFireShape::Jet)
        return false; // (a fireball's and a jet's harm is the stock blast's, seconds long)
    if (of.flameM < 0.1f || of.heat <= 0.0f || of.heatMW <= 0.0f)
        return false;
    out = HeatSource();
    out.id = HeatObjectId(of.id);
    out.x = of.x;
    out.y = of.y;
    out.z = of.z;
    out.flameM = of.flameM;
    out.hrrKw = of.heatMW * 1000.0f;
    out.radiantFrac = kObjectRadiantShare;
    out.contactKwM2 = 100.0f;
    out.emberRate = of.emberRate;
    out.emberMedianM = std::max(of.emberMedianM, 0.5f);
    out.emberSigmaLn = std::max(of.emberSigma, 0.1f);
    out.emberCapM = std::max(of.emberMaxM, 1.0f);
    // (route) a building's brands land as events (HeatShadow::Brands): out
    // to their real spotting distance, past the tiles a sample reads
    out.discreteEmbers = of.owner == kObjectOwnerBuilding;
    switch (of.shape)
    {
        case ObjectFireShape::Face:
        {
            // out of an opening: its flames from the opening's head up the wall
            out.kind = HeatSourceKind::Opening;
            out.y = of.y + of.halfW;
            out.widthM = std::max(2.0f * of.halfL, 0.5f);
            out.depthM = 0.5f;
            out.faceX = of.faceX;
            out.faceZ = of.faceZ;
            out.emissiveKwM2 = kOpeningEmissive;
            out.axisX = 0.0f;
            out.axisY = 1.0f;
            out.axisZ = 0.0f;
            break;
        }
        case ObjectFireShape::Pool:
        {
            const float d = 2.0f * std::sqrt(std::max(of.halfL * of.halfW, 0.01f));
            out.kind = HeatSourceKind::Pool;
            out.y = of.groundY;
            out.widthM = d;
            out.depthM = d;
            out.emissiveKwM2 = PoolEmissive(d);
            LeanAxis(tiltRad, windX, windZ, out.axisX, out.axisY, out.axisZ);
            break;
        }
        default:
        {
            out.kind = HeatSourceKind::Column;
            out.widthM = std::max(2.0f * std::sqrt(std::max(of.halfL * of.halfW, 0.0f)), 0.5f);
            out.depthM = out.widthM;
            out.emissiveKwM2 = of.owner == kObjectOwnerBuilding ? kBuildingEmissive : kCarEmissive;
            LeanAxis(tiltRad, windX, windZ, out.axisX, out.axisY, out.axisZ);
            break;
        }
    }
    return true;
}

const char* PatchKindName(PatchKind k)
{
    switch (k)
    {
        case PatchKind::Window:
            return "window";
        case PatchKind::Eave:
            return "eave";
        case PatchKind::Roof:
            return "roof";
        case PatchKind::Cladding:
            return "cladding";
        case PatchKind::Fence:
            return "fence";
        case PatchKind::Underbody:
            return "underbody";
        case PatchKind::Canvas:
            return "canvas";
        case PatchKind::Cab:
            return "cab";
        case PatchKind::Tyres:
            return "tyres";
        case PatchKind::Bed:
            return "bed";
        case PatchKind::Ground:
            return "ground";
        default:
            return "plant";
    }
}

// ---- The shadow ----
HeatShadow::HeatShadow()
{
    HeatField::Params p;
    p.tileM = kHeatTileM;
    _field = HeatField(p);
    _sink = [](const std::string& line) { LOG_INFO(Script, "{}", line.c_str()); };
}

void HeatShadow::Clear()
{
    HeatField::Params p;
    p.tileM = kHeatTileM;
    _field = HeatField(p);
    _obj.clear();
    _patches.clear();
    _reach.clear();
    _maxReach = 0.0f;
    _cursor = 0;
    _stats = HeatShadowStats();
    _stepOn = false;
    _stepK = _stepN = _stepFirstDeferred = 0;
    _landings.clear();
    _groundLit.clear();
}

void HeatShadow::Begin(std::uint32_t step, std::uint32_t seed, double simT, double fireClock, float windX, float windZ,
                       float m1h, float mLive)
{
    _step = step;
    _seed = seed;
    _simT = simT;
    _clock = fireClock;
    _windX = windX;
    _windZ = windZ;
    _m1h = m1h;
    _mLive = mLive;
    _field.Begin(step, seed, windX, windZ);
    _reach.clear();
    _maxReach = 0.0f;
}

void HeatShadow::AddSource(const HeatSource& s)
{
    _field.Add(s);
    // How far it reaches (over 1 kW/m2 as a point, plus its flame and width).
    const float p = s.hrrKw > 0.0f ? s.radiantFrac * s.hrrKw : s.emissiveKwM2 * s.widthM * s.flameM;
    float r = std::sqrt(std::max(p, 0.0f) / (4.0f * kPi)) + s.flameM + 0.5f * s.widthM;
    if (s.emberRate > 0.0f && !s.discreteEmbers)
        r = std::max(r, std::min(s.emberMedianM * 2.0f, s.emberCapM));
    r = std::clamp(r, 4.0f, 120.0f);
    float& at = _reach[ReachKey(ReachIndex(s.x), ReachIndex(s.z))];
    at = std::max(at, r);
    _maxReach = std::max(_maxReach, r);
}

void HeatShadow::Build()
{
    const auto t0 = std::chrono::steady_clock::now();
    _field.Build();
    _stats.msBuild = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    _stats.sources = static_cast<int>(_field.SourceCount());
    _stats.tiles = static_cast<int>(_field.TileCount());
}

bool HeatShadow::Near(float x, float z, float r) const
{
    if (_reach.empty())
        return false;
    const float span = r + _maxReach;
    const std::int32_t i0 = ReachIndex(x - span), i1 = ReachIndex(x + span);
    const std::int32_t j0 = ReachIndex(z - span), j1 = ReachIndex(z + span);
    for (std::int32_t j = j0; j <= j1; ++j)
        for (std::int32_t i = i0; i <= i1; ++i)
        {
            const auto it = _reach.find(ReachKey(i, j));
            if (it == _reach.end())
                continue;
            // the gap from (x, z) to the tile's square
            const float qx = std::clamp(x, i * kReachTileM, (i + 1) * kReachTileM);
            const float qz = std::clamp(z, j * kReachTileM, (j + 1) * kReachTileM);
            const float d = std::sqrt((qx - x) * (qx - x) + (qz - z) * (qz - z));
            if (d <= it->second + r)
                return true;
        }
    return false;
}

float HeatShadow::ProbeKwM2(float x, float y, float z, float halfH) const
{
    HeatReceiver r;
    r.x = x;
    r.y = y;
    r.z = z;
    r.bottomM = y - halfH;
    r.topM = y + halfH;
    r.sizeM = 0.25f;
    const HeatSample q = _field.Sample(r);
    return std::min((q.qContact > 0.0f ? std::max(q.qContact, q.qRad) : q.qRad) + q.qConv, kPatchMaxKwM2);
}

int HeatShadow::AddObj(Obj&& o)
{
    const int idx = static_cast<int>(_obj.size());
    _obj.push_back(std::move(o));
    _stats.objects = static_cast<int>(_obj.size());
    return idx;
}

int HeatShadow::AddBuilding(const BuildingReceptorSpec& s)
{
    if (s.kind == BuildingKind::Never)
        return -1;
    Obj o;
    o.kind = ReceptorKind::Building;
    o.index = s.index;
    o.seed = s.seed ? s.seed : 1u;
    o.name = s.name;
    o.x = s.cx;
    o.z = s.cz;
    o.y = s.y;
    o.reachM = std::sqrt(s.hx * s.hx + s.hz * s.hz) + 2.0f;
    o.bkind = s.kind;
    o.fence = s.kind == BuildingKind::Fence;
    // (route) its walls' frame and plan for brands and debris
    o.ax = s.ax;
    o.az = s.az;
    o.bx = s.bx;
    o.bz = s.bz;
    o.cx = s.cx + s.ax * s.walls.ox + s.bx * s.walls.oz;
    o.cz = s.cz + s.az * s.walls.ox + s.bz * s.walls.oz;
    o.whx = std::max(s.walls.hx, 0.5f);
    o.whz = std::max(s.walls.hz, 0.5f);
    o.planM2 = (2.0f * std::max(s.hx, 0.5f) + 1.0f) * (2.0f * std::max(s.hz, 0.5f) + 1.0f);
    const HouseKind hk = HouseKindOf(s.kind);
    const bool open = hk == HouseKind::Shed || hk == HouseKind::Barn || hk == HouseKind::FuelStation;
    if (!o.fence)
    {
        HouseSpec hs;
        hs.kind = hk;
        hs.halfX = std::max(s.walls.hx, 0.5f);
        hs.halfZ = std::max(s.walls.hz, 0.5f);
        hs.wallM = s.wallM;
        hs.x = s.cx;
        hs.z = s.cz;
        o.house = BuildHouse(hs, o.seed);
        o.hasHouse = true;
    }
    // (b911) a barn's hay, a share of sheds' (fixed by position)
    o.hay = s.kind == BuildingKind::Barn ||
            (s.kind == BuildingKind::Shed && HeatHash01(o.seed, 0x4A7u, 0x5EEDu) < kShedHayShare);
    o.firstPatch = static_cast<int>(_patches.size());
    const std::uint32_t exclude = BuildingExcludeId(s.index);
    int local = 0;
    auto world = [&](float lx, float lz, float& wx, float& wz)
    {
        wx = s.cx + s.ax * lx + s.bx * lz;
        wz = s.cz + s.az * lx + s.bz * lz;
    };
    auto push = [&](HeatPatch p)
    {
        p.r.excludeId = exclude;
        p.r.excludeMask = kBuildingExcludeMask;
        p.id =
            HeatHash(static_cast<std::uint32_t>(s.index + 1), static_cast<std::uint32_t>(local++), 0xB17Du ^ o.seed) |
            1u;
        _patches.push_back(p);
    };
    const WallFrame& w = s.walls;
    const bool fenceAlongX = s.hx >= s.hz;
    for (int side = 0; side < 4; ++side)
    {
        const bool alongX = side < 2; // a face along its x axis (normal along its z)
        const float halfLen = alongX ? w.hx : w.hz;
        const float len = 2.0f * halfLen;
        const float sgn = (side & 1) ? -1.0f : 1.0f;
        float lx = w.ox, lz = w.oz;
        if (alongX)
            lz += sgn * w.hz;
        else
            lx += sgn * w.hx;
        float px, pz;
        world(lx, lz, px, pz);
        const float nx = (alongX ? s.bx : s.ax) * sgn, nz = (alongX ? s.bz : s.az) * sgn;
        px += 0.05f * nx;
        pz += 0.05f * nz;
        HeatPatch p;
        p.side = static_cast<std::int8_t>(side);
        p.r.x = px;
        p.r.z = pz;
        p.r.nx = nx;
        p.r.nz = nz;
        if (o.fence)
        {
            if (alongX != fenceAlongX)
                continue;
            p.kind = PatchKind::Fence;
            p.r.y = s.y + 0.6f;
            p.r.bottomM = s.y;
            p.r.topM = s.y + 1.2f;
            p.r.sizeM = std::max(halfLen, 0.5f);
            p.law = Piloted(WoodLaw(0.7f));
            push(p);
            continue;
        }
        const House& h = o.house;
        if (open)
        {
            // timber walls: the cladding is the fuel (its gaps take embers)
            const float top = std::min(s.wallM, 3.0f);
            p.kind = PatchKind::Cladding;
            p.zone = 0;
            p.r.y = s.y + 0.5f * top;
            p.r.bottomM = s.y;
            p.r.topM = s.y + top;
            p.r.sizeM = std::max(halfLen, 0.5f);
            p.law = Piloted(WoodLaw(0.7f));
            p.emberAreaM2 = kEmberAreaCladdingPerM * len;
            p.emberP = kEmberPCladding;
            if (o.hay && side == 0)
            {
                p.ember2AreaM2 = kEmberAreaHay;
                p.ember2P = kEmberPHay;
            }
            push(p);
            continue;
        }
        // Its windows on each floor (one patch a wall and floor): the frames
        // (Cohen wood, piloted), the shutters, glass and contents behind
        // through its room's compartment (StepHouse); its eaves.
        for (int fl = 0; fl < h.floors; ++fl)
        {
            const int zone = fl * h.roomsPerFloor + (side % std::max(h.roomsPerFloor, 1));
            if (zone < 0 || zone >= static_cast<int>(h.zones.size()) ||
                h.zones[static_cast<std::size_t>(zone)].windows <= 0)
                continue;
            HeatPatch q = p;
            q.kind = PatchKind::Window;
            q.floor = static_cast<std::int8_t>(fl);
            q.zone = static_cast<std::int8_t>(std::min(zone, 127));
            const float lift = s.upperM * static_cast<float>(fl);
            q.r.bottomM = s.y + s.sillM + lift;
            q.r.topM = s.y + s.headM + lift;
            q.r.y = 0.5f * (q.r.bottomM + q.r.topM);
            q.r.sizeM = std::clamp(halfLen, 0.5f, 2.5f);
            q.law = Piloted(WoodLaw(1.0f));
            q.emberAreaM2 =
                kEmberAreaWindow * std::max(1.0f, std::round(len / 7.0f)); // (its windows: every other 3.5 m)
            q.emberP = kEmberPBedding;
            push(q);
        }
        HeatPatch e = p;
        e.kind = PatchKind::Eave;
        e.zone = static_cast<std::int8_t>(std::min(h.atticZone, 127));
        e.r.topM = s.y + s.wallM;
        e.r.bottomM = e.r.topM - 0.5f;
        e.r.y = e.r.topM - 0.2f;
        e.r.sizeM = std::clamp(halfLen, 0.5f, 3.0f);
        e.law = Piloted(WoodLaw(0.7f));
        e.emberAreaM2 = kEmberAreaEavePerM * len;
        e.emberP = h.f.openEaves ? kEmberPEave : 0.0f; // (b911) boxed-in eaves take none
        push(e);
    }
    if (!o.fence)
    {
        HeatPatch r;
        r.kind = PatchKind::Roof;
        r.zone = static_cast<std::int8_t>(open ? 0 : std::min(o.house.atticZone, 127));
        r.r.x = s.cx;
        r.r.z = s.cz;
        r.r.y = s.y + s.h;
        r.r.ny = 1.0f;
        r.r.bottomM = s.y + s.wallM;
        r.r.topM = s.y + s.h;
        r.r.sizeM = std::max(std::min(s.hx, s.hz), 0.5f);
        r.emberAreaM2 = 4.0f * s.hx * s.hz;
        r.emberP = kEmberPRoof;
        // (b911) a house's gutters and valleys full of leaves
        if (!open && o.house.f.debris)
        {
            r.ember2AreaM2 = kEmberAreaDebris;
            r.ember2P = kEmberPDebris;
        }
        // (tiles do not take a flame from radiation; no ledger)
        r.law.threshold = 1e30f;
        push(r);
    }
    o.patches = static_cast<int>(_patches.size()) - o.firstPatch;
    const int idx = AddObj(std::move(o));
    const Obj& oo = _obj[static_cast<std::size_t>(idx)];
    char buf[320];
    std::snprintf(buf, sizeof(buf),
                  "UDFIRE;event=receptorreg;kind=building;id=%d;name=%s;x=%.1f;z=%.1f;bkind=%d;patches=%d;floors=%d;"
                  "rooms=%d;shutters=%d;openwin=%d;ceiling=%s;walls=%.1fx%.1f;simt=%.1f",
                  oo.index, oo.name.c_str(), oo.x, oo.z, static_cast<int>(oo.bkind), oo.patches,
                  oo.hasHouse ? oo.house.floors : 0, oo.hasHouse ? oo.house.roomsPerFloor : 0,
                  oo.hasHouse && oo.house.f.shutters ? 1 : 0, oo.hasHouse && oo.house.f.openWindow ? 1 : 0,
                  oo.hasHouse ? CeilingName(oo.house.f.ceiling) : "-", 2.0f * s.walls.hx, 2.0f * s.walls.hz, _simT);
    if (_sink)
        _sink(buf);
    return idx;
}

int HeatShadow::AddVehicle(const VehicleReceptorSpec& s)
{
    Obj o;
    o.kind = ReceptorKind::Vehicle;
    o.index = s.index;
    o.seed = s.seed ? s.seed : 1u;
    o.name = s.name;
    o.x = s.x;
    o.z = s.z;
    o.y = s.y;
    o.reachM = std::sqrt(s.halfL * s.halfL + s.halfW * s.halfW) + 1.0f;
    o.vcls = s.cls;
    VehicleSpec vs = VehicleSpecOf(s.cls);
    if (s.fuelL > 0.0f)
        vs.fuelLitres = s.fuelL;
    vs.litterUnder = s.litterUnder;
    {
        // (step 16) its pad's footprint and length, its debris, its make: an
        // M151 (no doors, its tank under the seat), a UAZ (canvas doors), US
        // or Warsaw Pact canvas, a diesel truck (the p16 consult)
        vs.padFootprintM2 = 4.0f * s.halfL * s.halfW;
        vs.padLengthM = 2.0f * s.halfL;
        vs.debrisShare = kDebrisPadShare;
        const bool m151 = s.name.find("jeep") != std::string::npos;
        const bool us = m151 || s.name.find("truck5t") != std::string::npos;
        vs.canvasTreatedShare = us ? kCanvasTreatedShareUS : kCanvasTreatedShareSU;
        vs.tankUnderSeat = m151;
        vs.openSide = m151;
        vs.canvasDoors = s.name.find("uaz") != std::string::npos;
        if (s.cls == VehicleClass::Truck || s.cls == VehicleClass::Tanker)
            vs.fuel = LiquidFuel::Diesel;
    }
    o.veh = BuildVehicleFire(vs, o.seed);
    o.firstPatch = static_cast<int>(_patches.size());
    const float ux = s.ux, uz = s.uz, cxr = -uz, czr = ux;
    int local = 0;
    auto push = [&](HeatPatch p)
    {
        p.id = HeatHash(static_cast<std::uint32_t>(s.index + 1), static_cast<std::uint32_t>(local++), 0xCA7Eu) | 1u;
        // (steps 12 and 13) its own burning parts heat it through its own coupling
        p.r.excludeId = VehicleExcludeId(s.index);
        p.r.excludeMask = kBuildingExcludeMask;
        _patches.push_back(p);
    };
    const float hgt = std::max(s.heightM, 1.0f);
    {
        HeatPatch p;
        p.kind = PatchKind::Underbody;
        p.r.x = s.x;
        p.r.z = s.z;
        p.r.y = s.y + 0.2f;
        p.r.bottomM = s.y;
        p.r.topM = s.y + 0.4f;
        p.r.sizeM = s.halfW;
        push(p);
    }
    if (vs.canvas)
    {
        HeatPatch p;
        p.kind = PatchKind::Canvas;
        p.r.x = s.x - ux * 0.3f * s.halfL;
        p.r.z = s.z - uz * 0.3f * s.halfL;
        p.r.y = s.y + 0.85f * hgt;
        p.r.bottomM = s.y + 0.6f * hgt;
        p.r.topM = s.y + hgt;
        p.r.sizeM = s.halfW;
        push(p);
    }
    for (int k = 0; k < 2; ++k)
    {
        const float sg = k ? -1.0f : 1.0f;
        HeatPatch p;
        p.kind = PatchKind::Cab;
        p.side = static_cast<std::int8_t>(k);
        p.r.x = s.x + cxr * sg * (s.halfW + 0.05f) + ux * 0.3f * s.halfL;
        p.r.z = s.z + czr * sg * (s.halfW + 0.05f) + uz * 0.3f * s.halfL;
        p.r.nx = cxr * sg;
        p.r.nz = czr * sg;
        p.r.y = s.y + 0.6f * hgt;
        p.r.bottomM = s.y + 0.4f * hgt;
        p.r.topM = s.y + 0.85f * hgt;
        p.r.sizeM = std::min(s.halfL, 1.2f);
        push(p);
    }
    {
        HeatPatch p;
        p.kind = PatchKind::Tyres;
        p.r.x = s.x;
        p.r.z = s.z;
        p.r.y = s.y + 0.4f;
        p.r.bottomM = s.y;
        p.r.topM = s.y + 0.8f;
        p.r.sizeM = s.halfW + 0.2f;
        push(p);
    }
    if (s.cls == VehicleClass::Truck)
    {
        HeatPatch p;
        p.kind = PatchKind::Bed;
        p.r.x = s.x - ux * 0.5f * s.halfL;
        p.r.z = s.z - uz * 0.5f * s.halfL;
        p.r.y = s.y + 0.6f * hgt;
        p.r.bottomM = s.y + 0.4f * hgt;
        p.r.topM = s.y + hgt;
        p.r.sizeM = s.halfW;
        push(p);
    }
    o.patches = static_cast<int>(_patches.size()) - o.firstPatch;
    const int idx = AddObj(std::move(o));
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "UDFIRE;event=receptorreg;kind=vehicle;id=%d;name=%s;x=%.1f;z=%.1f;cls=%d;canvas=%d;litter=%d;"
                  "fuel=%.0f;patches=%d;simt=%.1f",
                  s.index, s.name.c_str(), s.x, s.z, static_cast<int>(s.cls), vs.canvas ? 1 : 0, vs.litterUnder ? 1 : 0,
                  vs.fuelLitres, _obj[static_cast<std::size_t>(idx)].patches, _simT);
    if (_sink)
        _sink(buf);
    return idx;
}

int HeatShadow::AddPlant(const PlantReceptorSpec& s)
{
    Obj o;
    o.kind = ReceptorKind::Plant;
    o.index = s.index;
    o.seed = HeatShrubId(s.x, s.z);
    o.name = s.name;
    o.x = s.x;
    o.z = s.z;
    o.y = s.y;
    o.reachM = std::max(s.r, 0.3f);
    o.deadRich = s.deadRich;
    o.firstPatch = static_cast<int>(_patches.size());
    HeatPatch p;
    p.kind = PatchKind::Plant;
    p.r.x = s.x;
    p.r.z = s.z;
    p.r.y = s.y + 0.5f * s.h;
    p.r.bottomM = s.y;
    p.r.topM = s.y + std::max(s.h, 0.3f);
    p.r.sizeM = std::max(s.r, 0.3f);
    p.r.excludeId = o.seed; // its own flare
    p.id = o.seed;
    _patches.push_back(p);
    o.patches = 1;
    const int idx = AddObj(std::move(o));
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "UDFIRE;event=receptorreg;kind=plant;id=%d;name=%s;x=%.1f;z=%.1f;h=%.2f;r=%.2f;simt=%.1f", s.index,
                  s.name.c_str(), s.x, s.z, s.h, s.r, _simT);
    if (_sink)
        _sink(buf);
    return idx;
}

int HeatShadow::AddGround(const GroundReceptorSpec& s)
{
    if (s.pts.empty())
        return -1;
    Obj o;
    o.kind = ReceptorKind::Ground;
    o.index = s.index;
    o.building = s.index;
    o.seed = HeatHash(static_cast<std::uint32_t>(s.index + 1), 0x6A0Du, 0x6A0Du) | 1u;
    o.name = "ground";
    o.x = s.x;
    o.z = s.z;
    o.reachM = std::max(s.reachM, 1.0f);
    o.firstPatch = static_cast<int>(_patches.size());
    std::uint32_t local = 0;
    for (const GroundPoint& g : s.pts)
    {
        HeatPatch p;
        p.kind = PatchKind::Ground;
        p.r.x = g.x;
        p.r.z = g.z;
        p.r.y = g.y + 0.25f;
        p.r.bottomM = g.y;
        p.r.topM = g.y + 0.5f;
        p.r.sizeM = 0.5f;
        p.load = std::max(g.load1hKgM2, 0.02f);
        p.id = HeatHash(o.seed, local++, 0x6A0Eu) | 1u;
        _patches.push_back(p);
    }
    o.patches = static_cast<int>(_patches.size()) - o.firstPatch;
    const int idx = AddObj(std::move(o));
    char buf[200];
    std::snprintf(buf, sizeof(buf), "UDFIRE;event=receptorreg;kind=ground;id=%d;x=%.1f;z=%.1f;patches=%d;simt=%.1f",
                  s.index, s.x, s.z, _obj[static_cast<std::size_t>(idx)].patches, _simT);
    if (_sink)
        _sink(buf);
    return idx;
}

void HeatShadow::SetGroundDead(int obj, int patch)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return;
    const Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (o.kind != ReceptorKind::Ground || patch < 0 || patch >= o.patches)
        return;
    _patches[static_cast<std::size_t>(o.firstPatch + patch)].dead = true;
}

int HeatShadow::GroundPatchIndex(int obj, int m) const
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return -1;
    const Obj& o = _obj[static_cast<std::size_t>(obj)];
    return o.kind == ReceptorKind::Ground && m >= 0 && m < o.patches ? o.firstPatch + m : -1;
}

void HeatShadow::TakeGroundLit(std::vector<GroundLit>& out)
{
    out.insert(out.end(), _groundLit.begin(), _groundLit.end());
    _groundLit.clear();
}

void HeatShadow::LandOn(int obj, double t)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return;
    _landings.emplace_back(obj, t);
}

void HeatShadow::SetVehicleLitter(int obj, bool litter)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return;
    Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (o.kind != ReceptorKind::Vehicle || o.litterKnown)
        return;
    o.litterKnown = true;
    if (o.veh.spec.litterUnder == litter)
        return;
    // only before any heat reached it (its ledgers start afresh)
    for (const VehiclePartState& p : o.veh.parts)
        if (p.ledger.acc > 0.0f || p.burning || p.burnt)
            return;
    VehicleSpec vs = o.veh.spec;
    vs.litterUnder = litter;
    o.veh = BuildVehicleFire(vs, o.seed);
}

void HeatShadow::SetVehiclePad(int obj, float loadKgM2, float rosMps, float residenceS)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return;
    Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (o.kind != ReceptorKind::Vehicle || o.veh.debris)
        return;
    VehiclePartState& pad = o.veh.parts[static_cast<int>(VehiclePart::Underbody)];
    if (!pad.present || pad.burning || pad.burnt)
        return;
    // (step 16) its grass pad as the cell under it burns: rebuilt with the
    // cell's load, rate and residence, its ledger kept
    VehicleSpec vs = o.veh.spec;
    vs.padLoadKgM2 = loadKgM2;
    vs.padRosMps = rosMps;
    vs.padResidenceS = residenceS;
    const VehicleFire fresh = BuildVehicleFire(vs, o.seed);
    const VehiclePartState& np = fresh.parts[static_cast<int>(VehiclePart::Underbody)];
    pad.fuel0MJ = pad.fuelMJ = np.fuel0MJ;
    pad.peakKw = np.peakKw;
    o.veh.spec.padLoadKgM2 = loadKgM2;
    o.veh.spec.padRosMps = rosMps;
    o.veh.spec.padResidenceS = residenceS;
}

void HeatShadow::SetVehicleGone(int obj)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return;
    Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (o.gone)
        return;
    ClosePeak(o);
    o.gone = true;
    o.awake = false;
    Emit(o, -1, "gone", "today", 0.0f, 0.0f, o.ignClock, _clock);
}

const VehicleFire* HeatShadow::VehicleFireOf(int obj) const
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return nullptr;
    const Obj& o = _obj[static_cast<std::size_t>(obj)];
    return o.kind == ReceptorKind::Vehicle ? &o.veh : nullptr;
}

bool HeatShadow::VehicleCabOpen(int obj) const
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return false;
    const Obj& o = _obj[static_cast<std::size_t>(obj)];
    return o.kind == ReceptorKind::Vehicle && o.cabOpen;
}

bool HeatShadow::VehicleGone(int obj) const
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return true;
    return _obj[static_cast<std::size_t>(obj)].gone;
}

void HeatShadow::TodayBuilding(int obj, double passClock, double firstFlameClock)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return;
    Obj& o = _obj[static_cast<std::size_t>(obj)];
    float qmax = 0.0f;
    for (int k = 0; k < o.patches; ++k)
        qmax = std::max(qmax, _patches[static_cast<std::size_t>(o.firstPatch + k)].q);
    if (passClock >= 0.0 && !o.todayPassLogged)
    {
        o.todayPassLogged = true;
        o.todayPass = passClock;
        _stats.bPassed++;
        Emit(o, -1, "today", firstFlameClock >= 0.0 ? "caught" : "passed", qmax, 0.0f, o.ignClock,
             firstFlameClock >= 0.0 ? firstFlameClock : -1.0);
    }
    if (firstFlameClock >= 0.0 && !o.todayFlameLogged)
    {
        o.todayFlameLogged = true;
        o.todayFlame = firstFlameClock;
        _stats.bToday++;
        Emit(o, -1, "todayflame", "caught", qmax, 0.0f, o.ignClock, firstFlameClock);
    }
}

void HeatShadow::TodayPlant(int obj, double contactClock, bool flared)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return;
    Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (contactClock < 0.0 || o.todayPassLogged)
        return;
    o.todayPassLogged = true;
    o.todayPass = contactClock;
    if (flared)
    {
        o.todayFlame = contactClock;
        _stats.pToday++;
    }
    const HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch)];
    Emit(o, 0, "today", flared ? "flare" : "contact", p.q, 100.0f * LedgerShare(p.ledger, p.law), o.ignClock,
         flared ? contactClock : -1.0);
}

bool HeatShadow::PlantHeat(int obj, PlantHeatState& out) const
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return false;
    const Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (o.kind != ReceptorKind::Plant || o.patches < 1)
        return false;
    const HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch)];
    const LedgerLaw leaf = LeafScorchLaw(true);
    out.level = leaf.threshold > 0.0f ? p.scorch.acc / leaf.threshold : 0.0f;
    out.scorchClock = p.scorchClock;
    const float l = std::sqrt(p.heatDirX * p.heatDirX + p.heatDirZ * p.heatDirZ);
    out.fromX = l > 1e-6f ? p.heatDirX / l : 0.0f;
    out.fromZ = l > 1e-6f ? p.heatDirZ / l : 0.0f;
    out.ignited = p.ignited;
    out.igniteClock = p.igniteClock;
    out.qPeak = p.qPeak;
    return true;
}

double HeatShadow::WouldIgniteClock(int obj) const
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return -1.0;
    return _obj[static_cast<std::size_t>(obj)].ignClock;
}

void HeatShadow::OverlayPoints(std::vector<HeatOverlayPoint>& out) const
{
    for (const Obj& o : _obj)
    {
        if (!o.awake || o.gone)
            continue;
        for (int k = 0; k < o.patches; ++k)
        {
            const HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + k)];
            HeatOverlayPoint q;
            q.x = p.r.x;
            q.y = p.r.y;
            q.z = p.r.z;
            q.q = p.q;
            q.sizeM = o.kind == ReceptorKind::Building ? 0.45f : 0.3f;
            out.push_back(q);
        }
    }
}

float HeatShadow::EmberScale() const
{
    const float ref = EmberIgnitionChance(0.05f);
    return ref > 0.0f ? std::clamp(EmberIgnitionChance(_m1h) / ref, 0.0f, 1.25f) : 0.0f;
}

bool HeatShadow::EmberSuccess(const HeatPatch& p, float dt) const
{
    if (p.ember <= 0.0f || p.emberAreaM2 <= 0.0f || p.emberP <= 0.0f)
        return false;
    const float n = p.ember * p.emberAreaM2 * p.emberP * EmberScale() * dt;
    const float chance = 1.0f - std::exp(-n);
    return HeatHash01(p.id, _step, _seed) < chance;
}

void HeatShadow::Emit(const Obj& o, int patch, const char* what, const char* route, float q, float ftp, double ign,
                      double pass)
{
    if (!_sink)
        return;
    ReceptorEvent e;
    e.kind = KindName(o.kind);
    e.id = o.index;
    e.patch = patch;
    e.x = o.x;
    e.z = o.z;
    e.side = "-";
    const char* pk = "-";
    if (patch >= 0 && patch < o.patches)
    {
        const HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + patch)];
        e.x = p.r.x;
        e.z = p.r.z;
        e.side = SideOf(p.r);
        pk = PatchKindName(p.kind);
    }
    e.fluxKwM2 = q;
    e.ftp = ftp;
    e.igniteSec = static_cast<float>(ign);
    e.passSec = static_cast<float>(pass);
    e.simTime = static_cast<float>(_simT);
    e.what = what;
    e.route = route;
    std::string line = ReceptorEventLine(e);
    line += ";part=";
    line += pk;
    line += ";name=";
    line += o.name;
    _sink(line);
}

void HeatShadow::ClosePeak(Obj& o)
{
    if (o.epPeak >= 2.0f)
    {
        const HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + std::max(o.epPeakPatch, 0))];
        Emit(o, o.epPeakPatch, "peak", p.contact ? "contact" : "radiant", o.epPeak,
             100.0f * LedgerShare(p.ledger, p.law), o.ignClock, o.todayFlame);
    }
    o.epPeak = 0.0f;
    o.epPeakPatch = -1;
}

void HeatShadow::Step()
{
    StepBegin();
    StepSome(static_cast<std::size_t>(-1));
}

void HeatShadow::StepBegin()
{
    _stats.steps++;
    _stats.awake = _stats.samples = _stats.deferred = 0;
    _stepN = _obj.size();
    _stepK = 0;
    _stepBudget = kHeatMaxSamplesPerStep;
    _stepFirstDeferred = _stepN;
    _stepMs = 0.0;
    _stepOn = true;
    // (route) the brands landed on receptors by now, for this step
    std::size_t w = 0;
    for (std::size_t k = 0; k < _landings.size(); ++k)
    {
        const auto& l = _landings[k];
        if (l.second <= _simT + 1e-6)
        {
            _obj[static_cast<std::size_t>(l.first)].landed++;
            _stats.landed++;
        }
        else
            _landings[w++] = l;
    }
    _landings.resize(w);
}

bool HeatShadow::StepSome(std::size_t maxObjects)
{
    if (!_stepOn)
        return true;
    const auto t0 = std::chrono::steady_clock::now();
    std::size_t done = 0;
    for (; _stepK < _stepN && done < maxObjects; ++_stepK, ++done)
        StepObject((_cursor + _stepK) % _stepN);
    _stepMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (_stepK < _stepN)
        return false;
    if (_stepFirstDeferred != _stepN)
        _cursor = _stepFirstDeferred;
    _stats.msSample = _stepMs;
    _stepOn = false;
    return true;
}

void HeatShadow::StepObject(std::size_t idx)
{
    Obj& o = _obj[idx];
    if (o.gone)
        return;
    // (route) a grass ring's points still to take heat (none left: it is done)
    int cost = o.patches;
    if (o.kind == ReceptorKind::Ground)
    {
        cost = 0;
        for (int m = 0; m < o.patches; ++m)
        {
            const HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
            cost += p.dead || p.ignited ? 0 : 1;
        }
        if (cost == 0)
        {
            o.gone = true;
            return;
        }
    }
    const bool near = Near(o.x, o.z, o.reachM);
    if (!near && o.awake)
    {
        ClosePeak(o);
        o.awake = false;
        for (int m = 0; m < o.patches; ++m)
        {
            HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
            p.q = p.ember = 0.0f;
            p.contact = p.pilot = false;
        }
    }
    if (near && _stepBudget < cost)
    {
        _stats.deferred++;
        if (_stepFirstDeferred == _stepN)
            _stepFirstDeferred = idx;
        // (b911) a burning or smouldering building's compartments, a
        // burning vehicle's parts, run on unsampled (their clocks never wait)
        const bool house = o.kind == ReceptorKind::Building && o.hasHouse && o.houseOn;
        const bool vehicle = o.kind == ReceptorKind::Vehicle && o.vehOn;
        if ((house || vehicle) && o.lastSim >= 0.0)
        {
            const double ddt = std::clamp(_simT - o.lastSim, 0.0, 8.0 * static_cast<double>(kHeatStepSec));
            o.lastSim = _simT;
            if (ddt > 0.0 && house)
                StepBuilding(o, static_cast<float>(ddt), false);
            else if (ddt > 0.0)
                StepVehicle(o, static_cast<float>(ddt), false);
        }
        return; // (its time waits: lastSim kept; its landed brands too)
    }
    const double dt = o.lastSim < 0.0 ? static_cast<double>(kHeatStepSec)
                                      : std::clamp(_simT - o.lastSim, 0.0, 8.0 * static_cast<double>(kHeatStepSec));
    o.lastSim = _simT;
    if (near)
    {
        _stepBudget -= cost;
        _stats.awake++;
        for (int m = 0; m < o.patches; ++m)
        {
            HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
            if (p.dead || (o.kind == ReceptorKind::Ground && p.ignited))
                continue;
            const HeatSample s = _field.Sample(p.r);
            // in a flame its contact flux is the total (Frankman 2013: the
            // flame's own radiation is in it), else the radiation; plus the plume
            p.q = std::min((s.qContact > 0.0f ? std::max(s.qContact, s.qRad) : s.qRad) + s.qConv, kPatchMaxKwM2);
            p.contact = s.qContact > 0.0f;
            if (o.kind == ReceptorKind::Vehicle)
            {
                // (step 16) its residence time of flame contact per touch
                if (p.contact)
                {
                    p.contactS = p.contactGapS > kVehicleContactGapS ? 0.0f : p.contactS;
                    p.contactGapS = 0.0f;
                    p.contactS += static_cast<float>(dt);
                    if (p.contactS > std::max(o.veh.spec.padResidenceS, 1.0f))
                    {
                        p.q = std::min(s.qRad + s.qConv, kPatchMaxKwM2);
                        p.contact = false;
                    }
                }
                else
                    p.contactGapS += static_cast<float>(dt);
            }
            p.pilot = s.pilot || p.contact;
            p.ember = s.emberFluxM2s;
            p.qPeak = std::max(p.qPeak, p.q);
            if (p.kind == PatchKind::Plant)
            {
                // (step 14) the side its heat comes from; from then on the
                // patch is the crown's face toward it (its outer 40%, to the
                // same crown edge): the leaves that scorch are the facing
                // shell's (the p14 consult: 0.3 to 0.5 m in)
                p.heatDirX += s.fromX;
                p.heatDirZ += s.fromZ;
                const float l = std::sqrt(p.heatDirX * p.heatDirX + p.heatDirZ * p.heatDirZ);
                if (l > 1e-6f)
                {
                    p.r.x = o.x + kPlantFaceOffset * o.reachM * p.heatDirX / l;
                    p.r.z = o.z + kPlantFaceOffset * o.reachM * p.heatDirZ / l;
                    p.r.sizeM = std::max((1.0f - kPlantFaceOffset) * o.reachM, 0.3f);
                }
            }
            if (p.q > o.epPeak)
            {
                o.epPeak = p.q;
                o.epPeakPatch = m;
            }
            _stats.samples++;
        }
        o.awake = true;
    }
    // (route) its landed brands: a building steps its ember routes on them
    // as if sampled (asleep, nothing else reaches it)
    const bool landed = o.landed > 0;
    if (landed)
        TakeLandings(o, static_cast<float>(std::max(dt, 1e-3)));
    if (dt > 0.0)
    {
        const bool sampled = near || (landed && o.kind == ReceptorKind::Building);
        if (o.kind == ReceptorKind::Building)
            StepBuilding(o, static_cast<float>(dt), sampled);
        else if (o.kind == ReceptorKind::Vehicle)
            StepVehicle(o, static_cast<float>(dt), near);
        else if (o.kind == ReceptorKind::Ground)
            StepGround(o, static_cast<float>(dt), near);
        else
            StepPlant(o, static_cast<float>(dt), near);
    }
    if (landed && !near && o.kind == ReceptorKind::Building)
        for (int m = 0; m < o.patches; ++m)
            _patches[static_cast<std::size_t>(o.firstPatch + m)].ember = 0.0f;
}

void HeatShadow::TakeLandings(Obj& o, float dt)
{
    const int n = o.landed;
    o.landed = 0;
    if (n <= 0)
        return;
    const float day = BrandDayShare(_m1h);
    auto blend = [day](float typ, float worst) { return typ + (worst - typ) * day; };
    switch (o.kind)
    {
        case ReceptorKind::Building:
        {
            // its brands a flux over its plan for this step: each patch's
            // ember routes (roof, debris, eaves, open windows, cladding, hay)
            const float flux = static_cast<float>(n) / (std::max(o.planM2, 1.0f) * std::max(dt, 1e-3f));
            for (int m = 0; m < o.patches; ++m)
                _patches[static_cast<std::size_t>(o.firstPatch + m)].ember += flux;
            break;
        }
        case ReceptorKind::Vehicle:
        {
            VehicleFire& v = o.veh;
            const bool canvas = v.parts[static_cast<int>(VehiclePart::Canvas)].present &&
                                !v.parts[static_cast<int>(VehiclePart::Canvas)].burning &&
                                !v.parts[static_cast<int>(VehiclePart::Canvas)].burnt;
            for (int k = 0; k < n; ++k)
            {
                const std::uint32_t key = o.seed ^ (0x9E3779B9u * static_cast<std::uint32_t>(k + 1));
                const float where = HeatHash01(key, _step, _seed ^ 0x7E1Au);
                const float roll = HeatHash01(key, _step, _seed ^ 0x7E1Bu);
                const float when = HeatHash01(key, _step, _seed ^ 0x7E1Cu);
                const float go = HeatHash01(key, _step, _seed ^ 0x7E1Du);
                VehiclePart part = VehiclePart::Count;
                float p = 0.0f, lo = 0.0f, hi = 0.0f;
                bool flames = true;
                if (o.vcls == VehicleClass::Jeep)
                {
                    if (canvas && where < kJeepCanvasShare)
                    {
                        part = VehiclePart::Canvas;
                        p = blend(kBrandPCanvasTyp, kBrandPCanvasWorst);
                        lo = kCanvasSmoulderMinSec;
                        hi = kCanvasSmoulderMaxSec;
                        flames = go < kCanvasFlameShare;
                    }
                    else
                    {
                        part = VehiclePart::Cab;
                        p = blend(kBrandPCabTyp, kBrandPCabWorst);
                        lo = kCabSmoulderMinSec;
                        hi = kCabSmoulderMaxSec;
                    }
                }
                else if (o.vcls == VehicleClass::Truck && where < kTruckCoverShare)
                {
                    if (canvas)
                    {
                        part = VehiclePart::Canvas;
                        p = blend(kBrandPCanvasTyp, kBrandPCanvasWorst);
                        lo = kCanvasSmoulderMinSec;
                        hi = kCanvasSmoulderMaxSec;
                        flames = go < kCanvasFlameShare;
                    }
                    else
                    {
                        // its bed beneath: debris and straw on a share of it, else planks
                        part = VehiclePart::Bed;
                        const bool debris = go < kBedDebrisShare;
                        p = debris ? blend(kBrandPBedDebrisTyp, kBrandPBedDebrisWorst)
                                   : blend(kBrandPBedPlankTyp, kBrandPBedPlankWorst);
                        lo = kBedDebrisMinSec;
                        hi = kBedDebrisMaxSec;
                    }
                }
                else if (o.vcls == VehicleClass::Car && where < kCarCabShare)
                {
                    part = VehiclePart::Cab;
                    p = blend(kBrandPCabTyp, kBrandPCabWorst);
                    lo = kCabSmoulderMinSec;
                    hi = kCabSmoulderMaxSec;
                }
                if (part == VehiclePart::Count || !v.parts[static_cast<int>(part)].present || roll >= p)
                    continue;
                const double at = _simT + static_cast<double>(lo + (hi - lo) * when);
                char buf[200];
                std::snprintf(buf, sizeof(buf),
                              "UDFIRE;event=receptor;kind=vehicle;id=%d;ev=brand;part=%s;flames=%d;at=%.1f;simt=%.1f;"
                              "name=%s",
                              o.index, PartName(static_cast<int>(part)), flames ? 1 : 0, at, _simT, o.name.c_str());
                if (_sink)
                    _sink(buf);
                if (!flames)
                    continue; // (a hole smouldered through, out)
                if (o.vehPendPart < 0 || at < o.vehPendAt)
                {
                    o.vehPendPart = static_cast<int>(part);
                    o.vehPendAt = at;
                }
            }
            break;
        }
        case ReceptorKind::Plant:
        {
            HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch)];
            if (p.ignited)
                break;
            const float pb = o.deadRich ? blend(kBrandPBushDeadTyp, kBrandPBushDeadWorst)
                                        : blend(kBrandPBushLiveTyp, kBrandPBushLiveWorst);
            const float chance = 1.0f - std::pow(1.0f - pb, static_cast<float>(n));
            if (HeatHash01(o.seed ^ 0xB0B5u, _step, _seed) >= chance)
                break;
            p.ignited = true;
            p.igniteClock = _clock; // (step 14) its flare's start
            _stats.landLit++;
            if (o.ignClock < 0.0)
            {
                o.ignClock = _clock;
                o.ignSim = _simT;
                _stats.pWould++;
            }
            Emit(o, 0, "ignite", "ember", p.q, 100.0f, _clock, o.todayFlame);
            break;
        }
        default:
            break;
    }
}

void HeatShadow::StepGround(Obj& o, float dt, bool sampled)
{
    if (!sampled)
        return;
    const float wind10 = std::sqrt(_windX * _windX + _windZ * _windZ);
    for (int m = 0; m < o.patches; ++m)
    {
        HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
        if (p.dead || p.ignited)
            continue;
        // cured grass at the fine fuel's moisture, piloted (flame contact, a
        // flame within reach, a brand), against its midflame wind
        p.law = FineFuelLaw(p.load, _m1h, 0.4f * wind10);
        if (!StepLedger(p.ledger, p.law, p.q, p.pilot || p.ember > 0.0f, dt))
            continue;
        p.ignited = true;
        _stats.groundLit++;
        GroundLit g;
        g.obj = static_cast<int>(&o - _obj.data());
        g.building = o.building;
        g.patch = m;
        g.x = p.r.x;
        g.z = p.r.z;
        g.t = _simT;
        g.route = p.contact ? "contact" : "radiant";
        _groundLit.push_back(g);
        Emit(o, m, "ignite", g.route, p.q, 100.0f, _clock, -1.0);
    }
}

void HeatShadow::Brands(std::vector<BrandDrop>& out)
{
    const float u = std::sqrt(_windX * _windX + _windZ * _windZ);
    const float ex = u > 0.5f ? _windX / u : 0.0f, ez = u > 0.5f ? _windZ / u : 0.0f;
    const float spread = EmberSpreadRad(u);
    const float flightMps = std::max(u, 1.0f);
    // The buildings' brands (their sources' embers), lofted: a lognormal
    // distance downwind (its spread narrowing with the wind), off its edge.
    for (const HeatSource& s : _field.Sources())
    {
        if (!s.discreteEmbers || s.emberRate <= 0.0f)
            continue;
        const int n = PoissonOf(s.emberRate * kHeatStepSec, HeatHash01(s.id, _step, _seed ^ 0xB4A0u));
        for (int k = 0; k < n; ++k)
        {
            const std::uint32_t key = s.id ^ (0x9E3779B9u * static_cast<std::uint32_t>(k + 1));
            const float nd = NormalOf(HeatHash01(key, _step, _seed ^ 0xB4A1u), HeatHash01(key, _step, _seed ^ 0xB4A2u));
            const float na = NormalOf(HeatHash01(key, _step, _seed ^ 0xB4A3u), HeatHash01(key, _step, _seed ^ 0xB4A4u));
            const float d = std::min(s.emberCapM, std::max(s.emberMedianM, 0.5f) * std::exp(s.emberSigmaLn * nd));
            const float ang = u > 0.5f ? std::atan2(ez, ex) + std::clamp(0.5f * spread * na, -spread, spread)
                                       : 6.2831853f * HeatHash01(key, _step, _seed ^ 0xB4A5u);
            const float c = std::cos(ang), sn = std::sin(ang), edge = 0.5f * s.widthM;
            BrandDrop b;
            b.x = s.x + c * (edge + d);
            b.z = s.z + sn * (edge + d);
            b.d = d;
            b.t = _simT + std::min(static_cast<double>(d / flightMps), 20.0);
            b.u = HeatHash01(key, _step, _seed ^ 0xB4A6u);
            b.source = s.id;
            b.kind = BrandKind::Glowing;
            out.push_back(b);
            _stats.brands++;
        }
    }
    // Burning debris off a house's eaves once its roof is open, and off its
    // roof as it falls in: the pieces that land past its apron.
    for (Obj& o : _obj)
    {
        if (o.kind != ReceptorKind::Building || !o.hasHouse || !o.houseOn || o.gone)
            continue;
        const House& h = o.house;
        const float tb = HouseTb(h);
        if (tb < 0.0f)
            continue;
        const float t0 = o.debrisTb < 0.0f ? 0.0f : o.debrisTb;
        o.debrisTb = tb;
        if (tb <= t0)
            continue;
        const HouseEvents e = HouseEventsOf(h);
        const float perim = 4.0f * (o.whx + o.whz);
        float eave = 0.0f, fall = 0.0f;
        if (e.roofOpen >= 0.0f)
            eave = perim * kEaveDebrisPerM * kEaveDebrisOutShare *
                   Overlap(t0, tb, e.roofOpen, e.roofOpen + kEaveDebrisSec) / kEaveDebrisSec;
        if (e.collapse >= 0.0f)
            fall = perim * kCollapseDebrisPerM * kCollapseDebrisOutShare *
                   Overlap(t0, tb, e.collapse, e.collapse + kHouseBurstSec) / kHouseBurstSec;
        const int n = PoissonOf(eave + fall, HeatHash01(o.seed ^ 0xDEB0u, _step, _seed));
        for (int k = 0; k < n; ++k)
        {
            const std::uint32_t key = o.seed ^ (0x85EBCA6Bu * static_cast<std::uint32_t>(k + 1));
            const bool fromRoof = HeatHash01(key, _step, _seed ^ 0xDEB1u) * (eave + fall) < fall;
            const float outM = fromRoof ? kCollapseDebrisOutM : kEaveDebrisOutM;
            // where along its walls (by their length), how far past the apron
            float a = HeatHash01(key, _step, _seed ^ 0xDEB2u) * perim;
            const float off = kDebrisApronM + (outM - kDebrisApronM) * HeatHash01(key, _step, _seed ^ 0xDEB3u);
            float lx = 0.0f, lz = 0.0f;
            const float lenX = 2.0f * o.whx, lenZ = 2.0f * o.whz;
            if (a < 2.0f * lenX)
            {
                const float sg = a < lenX ? 1.0f : -1.0f;
                lx = std::fmod(a, lenX) - o.whx;
                lz = sg * (o.whz + off);
            }
            else
            {
                a -= 2.0f * lenX;
                const float sg = a < lenZ ? 1.0f : -1.0f;
                lz = std::fmod(a, lenZ) - o.whz;
                lx = sg * (o.whx + off);
            }
            BrandDrop b;
            b.x = o.cx + o.ax * lx + o.bx * lz;
            b.z = o.cz + o.az * lx + o.bz * lz;
            b.d = off;
            b.t = _simT;
            b.u = HeatHash01(key, _step, _seed ^ 0xDEB4u);
            b.source = o.seed;
            b.kind = BrandKind::Debris;
            out.push_back(b);
            _stats.debris++;
        }
    }
}

void HeatShadow::StepBuilding(Obj& o, float dt, bool sampled)
{
    if (o.fence)
    {
        if (!sampled)
            return;
        for (int m = 0; m < o.patches; ++m)
        {
            HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
            if (!p.ignited && StepLedger(p.ledger, p.law, p.q, p.pilot || p.ember > 0.0f, dt))
            {
                p.ignited = true;
                if (o.ignClock < 0.0)
                {
                    o.ignClock = _clock;
                    o.ignSim = _simT;
                    _stats.bWould++;
                }
                if (!o.lit)
                {
                    o.lit = true;
                    o.litRoute = p.contact ? "contact" : "radiant";
                    o.litSide = SideOf(p.r);
                }
                Emit(o, m, "ignite", p.contact ? "contact" : "radiant", p.q, 100.0f, _clock, o.todayFlame);
            }
        }
        return;
    }
    House& h = o.house;
    const bool pending = [&]
    {
        for (const HouseZone& z : h.zones)
            if ((z.phase == ZonePhase::Idle || z.phase == ZonePhase::Smoulder) && z.igniteAt >= 0.0f)
                return true;
        return false;
    }();
    bool frames = false;
    for (int m = 0; m < o.patches && !frames; ++m)
        frames = _patches[static_cast<std::size_t>(o.firstPatch + m)].frameAt >= 0.0;
    if (!sampled && !o.houseOn)
        return;
    if (!sampled && !pending && !frames && !HouseBurning(h))
        return;
    o.houseOn = true;
    const std::size_t nz = h.zones.size();
    std::vector<float> zq(nz, 0.0f);
    std::unique_ptr<bool[]> zc(new bool[nz]());
    const bool open =
        h.spec.kind == HouseKind::Shed || h.spec.kind == HouseKind::Barn || h.spec.kind == HouseKind::FuelStation;
    // what lit each zone (its patch and route; none: the heat through its
    // windows onto the contents behind, StepHouse's curtain)
    if (o.zoneCause.size() != nz)
    {
        o.zoneCause.assign(nz, -1);
        o.zoneRoute.assign(nz, nullptr);
    }
    auto cause = [&](int zone, int m, const char* route)
    {
        if (zone >= 0 && zone < static_cast<int>(nz) && !o.zoneRoute[static_cast<std::size_t>(zone)])
        {
            o.zoneCause[static_cast<std::size_t>(zone)] = m;
            o.zoneRoute[static_cast<std::size_t>(zone)] = route;
        }
    };
    auto idle = [&](int zone)
    {
        return zone >= 0 && zone < static_cast<int>(nz) &&
               h.zones[static_cast<std::size_t>(zone)].phase == ZonePhase::Idle &&
               h.zones[static_cast<std::size_t>(zone)].igniteAt < 0.0f;
    };
    auto light = [&](int m, int zone, Growth g, const char* route)
    {
        HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
        if (!idle(zone))
            return;
        IgniteZone(h, zone, g, 0.0f);
        cause(zone, m, route);
        Emit(o, m, PatchKindName(p.kind), route, p.q, 100.0f, _clock, o.todayFlame);
    };
    auto ember = [&](int m, EmberBed bed, int zone)
    {
        HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
        const int lit = IgniteHouseFromEmberOn(h, HeatHash(p.id, _step, _seed), bed, zone);
        if (lit < 0)
            return;
        const HouseZone& z = h.zones[static_cast<std::size_t>(lit)];
        cause(lit, m, "ember");
        // its first flame after the smoulder (fire clock)
        static const char* const kBed[] = {"debris", "attic", "bedding", "hay"};
        Emit(o, m, "ember", kBed[static_cast<int>(bed) & 3], p.q, p.ember * 1000.0f,
             _clock + static_cast<double>(z.igniteAt - h.t), o.todayFlame);
    };
    // (b911) a window frame that kept flaming: its glass, then perhaps the room
    for (int m = 0; m < o.patches; ++m)
    {
        HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
        if (p.frameAt < 0.0 || _simT < p.frameAt || p.zone < 0 || p.zone >= static_cast<int>(nz))
            continue;
        p.frameAt = -2.0;
        HouseZone& z = h.zones[static_cast<std::size_t>(p.zone)];
        const bool glass = HeatHash01(p.id, 0xF4A5u, _seed) < kFrameGlassShare;
        const bool room = HeatHash01(p.id, 0xF4A6u, _seed) < kFrameRoomShare;
        if ((glass || room) && !z.glass.out)
        {
            z.glass.out = z.glass.cracked = true;
            Emit(o, m, "frameglass", "frame", p.q, 100.0f, _clock, o.todayFlame);
        }
        if (room)
            light(m, p.zone, Growth::Fast, "frame");
    }
    if (sampled)
        for (int m = 0; m < o.patches; ++m)
        {
            HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
            const bool pilot = p.pilot || p.ember > 0.0f;
            const char* route = p.contact ? "contact" : "radiant";
            switch (p.kind)
            {
                case PatchKind::Window:
                {
                    if (p.zone >= 0 && p.zone < static_cast<int>(nz))
                    {
                        zq[static_cast<std::size_t>(p.zone)] = std::max(zq[static_cast<std::size_t>(p.zone)], p.q);
                        zc[static_cast<std::size_t>(p.zone)] = zc[static_cast<std::size_t>(p.zone)] || p.contact;
                    }
                    if (!p.ignited && StepLedger(p.ledger, p.law, p.q, pilot, dt))
                    {
                        // (b911) a frame lit by the flame's touch mostly chars
                        // once it passes; one in ten keeps flaming (its glass
                        // and perhaps its room later: above)
                        p.ignited = true;
                        const bool keeps = HeatHash01(p.id, 0xF4A3u, _seed) < kFrameSustainShare;
                        Emit(o, m, keeps ? "frame" : "framechar", route, p.q, 100.0f, _clock, o.todayFlame);
                        if (keeps)
                            p.frameAt = _simT + kFrameGlassMinSec +
                                        (kFrameGlassMaxSec - kFrameGlassMinSec) * HeatHash01(p.id, 0xF4A4u, _seed);
                    }
                    // a brand through an open or broken window (its shutters
                    // open too), on the windward side, onto the bedding
                    const bool through = p.zone >= 0 && p.zone < static_cast<int>(nz) &&
                                         h.zones[static_cast<std::size_t>(p.zone)].glass.out &&
                                         h.zones[static_cast<std::size_t>(p.zone)].shutterGone;
                    if (through && idle(p.zone) && EmberRoute(p, dt, WindwardShare(p)) > 0)
                        ember(m, EmberBed::Bedding, p.zone);
                    break;
                }
                case PatchKind::Eave:
                {
                    if (!p.ignited && StepLedger(p.ledger, p.law, p.q, pilot, dt))
                    {
                        // (b911) a fascia keeps flaming one time in ten
                        p.ignited = true;
                        if (HeatHash01(p.id, 0xEA7Eu, _seed) < kEaveSustainShare)
                            light(m, p.zone, Growth::Slow, route);
                        else
                            Emit(o, m, "eavechar", route, p.q, 100.0f, _clock, o.todayFlame);
                    }
                    if (idle(h.atticZone) && EmberRoute(p, dt, 1.0f) > 0)
                        ember(m, EmberBed::Attic, h.atticZone);
                    break;
                }
                case PatchKind::Roof:
                {
                    const int az = open ? 0 : h.atticZone;
                    if (idle(az))
                    {
                        const int r = EmberRoute(p, dt, 1.0f);
                        if (r > 0)
                            ember(m, open || r == 2 ? EmberBed::Debris : EmberBed::Attic, az);
                    }
                    break;
                }
                case PatchKind::Cladding:
                {
                    if (!p.ignited && StepLedger(p.ledger, p.law, p.q, pilot, dt))
                    {
                        p.ignited = true;
                        light(m, 0, h.spec.kind == HouseKind::Barn ? Growth::UltraFast : Growth::Fast, route);
                    }
                    if (idle(0))
                    {
                        const int r = EmberRoute(p, dt, 1.0f);
                        if (r > 0)
                            ember(m, r == 2 ? EmberBed::Hay : EmberBed::Debris, 0);
                    }
                    break;
                }
                default:
                    break;
            }
        }
    const float flashBefore = h.firstFlashT;
    const float flameBefore = h.firstFlameT;
    const float collapseBefore = h.collapseT;
    const float outBefore = h.outT;
    StepHouse(h, dt, zq.data(), zc.get());
    if (h.firstFlameT >= 0.0f && flameBefore < 0.0f)
    {
        // its first flame on or in it: what lit it, or (none recorded) the
        // heat through a window onto the contents behind
        int zone = 0;
        for (std::size_t k = 0; k < nz; ++k)
            if (h.zones[k].firstFlameT == h.firstFlameT)
            {
                zone = static_cast<int>(k);
                break;
            }
        int m = o.zoneCause[static_cast<std::size_t>(zone)];
        const char* known = o.zoneRoute[static_cast<std::size_t>(zone)];
        const char* route = known ? known : "glass";
        if (m < 0 && !known)
        {
            float best = -1.0f;
            for (int k = 0; k < o.patches; ++k)
            {
                const HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + k)];
                if (p.kind == PatchKind::Window && p.zone == zone && p.q > best)
                {
                    best = p.q;
                    m = k;
                }
            }
        }
        const double at = _clock - static_cast<double>(h.t - h.firstFlameT);
        if (o.ignClock < 0.0)
        {
            o.ignClock = at;
            o.ignSim = _simT - static_cast<double>(h.t - h.firstFlameT);
            _stats.bWould++;
        }
        const float q = m >= 0 ? _patches[static_cast<std::size_t>(o.firstPatch + m)].q : 0.0f;
        o.lit = true;
        o.litRoute = route;
        o.litSide = m >= 0 ? SideOf(_patches[static_cast<std::size_t>(o.firstPatch + m)].r) : "-";
        Emit(o, m, "ignite", route, q, 100.0f, at, o.todayFlame);
    }
    if (h.firstFlashT >= 0.0f && flashBefore < 0.0f)
        Emit(o, -1, "flash", "-", HouseHrrKw(h) * 1e-3f, 0.0f, _clock - static_cast<double>(h.t - h.firstFlashT),
             o.todayFlame);
    if (h.collapseT >= 0.0f && collapseBefore < 0.0f)
        Emit(o, -1, "collapse", "-", HouseHrrKw(h) * 1e-3f, 0.0f, _clock, o.todayFlame);
    if (h.outT >= 0.0f && outBefore < 0.0f)
        Emit(o, -1, "out", h.collapseT >= 0.0f ? "burnt" : "stalled", 0.0f, 0.0f, _clock, o.todayFlame);
}

int HeatShadow::EmberRoute(const HeatPatch& p, float dt, float emberScale) const
{
    if (p.ember <= 0.0f || emberScale <= 0.0f)
        return 0;
    const float a = p.emberAreaM2 * p.emberP, b = p.ember2AreaM2 * p.ember2P;
    const float n = p.ember * (a + b) * EmberScale() * emberScale * dt;
    if (n <= 0.0f || HeatHash01(p.id, _step, _seed) >= 1.0f - std::exp(-n))
        return 0;
    return HeatHash01(p.id ^ 0x9E3779B9u, _step, _seed) * (a + b) < a ? 1 : 2;
}

float HeatShadow::WindwardShare(const HeatPatch& p) const
{
    const float w = std::sqrt(_windX * _windX + _windZ * _windZ);
    if (w < 0.5f || p.r.nx * p.r.nx + p.r.nz * p.r.nz < 0.25f)
        return 1.0f;
    return std::clamp(-(p.r.nx * _windX + p.r.nz * _windZ) / w, 0.0f, 1.0f);
}

const House* HeatShadow::HouseOf(int obj) const
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return nullptr;
    const Obj& o = _obj[static_cast<std::size_t>(obj)];
    return o.kind == ReceptorKind::Building && o.hasHouse ? &o.house : nullptr;
}

bool HeatShadow::BuildingLit(int obj, const char** route, const char** side) const
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return false;
    const Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (o.kind != ReceptorKind::Building || !o.lit)
        return false;
    if (route)
        *route = o.litRoute;
    if (side)
        *side = o.litSide;
    return true;
}

bool HeatShadow::IgniteBuildingNow(int obj, Growth g, bool attic, bool breakGlass, const char* why)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()))
        return false;
    Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (o.kind != ReceptorKind::Building || o.gone)
        return false;
    if (o.fence)
    {
        if (o.lit)
            return false;
        for (int m = 0; m < o.patches; ++m)
            _patches[static_cast<std::size_t>(o.firstPatch + m)].ignited = true;
        o.lit = true;
        o.litRoute = why;
        o.ignClock = _clock;
        o.ignSim = _simT;
        _stats.bWould++;
        Emit(o, -1, "ignite", why, 0.0f, 100.0f, _clock, o.todayFlame);
        return true;
    }
    if (!o.hasHouse)
        return false;
    House& h = o.house;
    if (h.firstFlameT >= 0.0f)
        return false;
    for (const HouseZone& z : h.zones)
        if (z.igniteAt >= 0.0f)
            return false; // (already smouldering or set alight)
    const bool open =
        h.spec.kind == HouseKind::Shed || h.spec.kind == HouseKind::Barn || h.spec.kind == HouseKind::FuelStation;
    int zone = 0;
    if (!open && attic && h.atticZone >= 0)
        zone = h.atticZone;
    else if (!open)
        zone = static_cast<int>(HeatHash(o.seed, 0x5C1u, _seed) %
                                static_cast<std::uint32_t>(std::max(h.roomsPerFloor, 1)));
    HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    if (z.phase != ZonePhase::Idle && z.phase != ZonePhase::Smoulder)
        return false;
    if (breakGlass && !z.attic && z.windows > 0)
    {
        z.glass.out = z.glass.cracked = true;
        z.shutterGone = true;
    }
    IgniteZone(h, zone, g, 0.0f);
    if (o.zoneCause.size() != h.zones.size())
    {
        o.zoneCause.assign(h.zones.size(), -1);
        o.zoneRoute.assign(h.zones.size(), nullptr);
    }
    o.zoneCause[static_cast<std::size_t>(zone)] = -1;
    o.zoneRoute[static_cast<std::size_t>(zone)] = why;
    o.houseOn = true;
    Emit(o, -1, "start", why, 0.0f, 0.0f, _clock, o.todayFlame);
    return true;
}

bool HeatShadow::DoseBuildingNow(int obj, float energyKJ, int side, int floor, const char* why, ExtremeDose* out)
{
    if (obj < 0 || obj >= static_cast<int>(_obj.size()) || !(energyKJ > 0.0f))
        return false;
    Obj& o = _obj[static_cast<std::size_t>(obj)];
    if (o.kind != ReceptorKind::Building || o.gone)
        return false;
    if (o.fence)
    {
        // a fence's faces: all alight (nothing of a fence stands such a dose)
        if (!o.lit)
        {
            for (int m = 0; m < o.patches; ++m)
                _patches[static_cast<std::size_t>(o.firstPatch + m)].ignited = true;
            o.lit = true;
            o.litRoute = why;
            o.ignClock = _clock;
            o.ignSim = _simT;
            _stats.bWould++;
            Emit(o, -1, "ignite", why, 0.0f, 100.0f, _clock, o.todayFlame);
        }
        return true;
    }
    if (!o.hasHouse)
        return false;
    House& h = o.house;
    const bool open =
        h.spec.kind == HouseKind::Shed || h.spec.kind == HouseKind::Barn || h.spec.kind == HouseKind::FuelStation;
    int zone = 0;
    if (!open)
        zone = floor >= h.floors && h.atticZone >= 0 ? h.atticZone : HouseZoneOfWall(h, side, floor);
    const float flameBefore = h.firstFlameT, flashBefore = h.firstFlashT;
    const ExtremeDose d = DoseHouseExtreme(h, zone, energyKJ);
    if (out)
        *out = d;
    if (d.flashed == 0 && !d.caught)
        return false;
    if (o.zoneCause.size() != h.zones.size())
    {
        o.zoneCause.assign(h.zones.size(), -1);
        o.zoneRoute.assign(h.zones.size(), nullptr);
    }
    for (std::size_t k = 0; k < h.zones.size(); ++k)
        if (!o.zoneRoute[k] && h.zones[k].phase != ZonePhase::Idle)
            o.zoneRoute[k] = why;
    o.houseOn = true;
    if (!o.lit)
    {
        o.lit = true;
        o.litRoute = why;
        o.litSide = "-";
    }
    if (o.ignClock < 0.0)
    {
        o.ignClock = _clock;
        o.ignSim = _simT;
        _stats.bWould++;
    }
    if (flameBefore < 0.0f && h.firstFlameT >= 0.0f)
        Emit(o, -1, "ignite", why, d.energyKJ, 100.0f, _clock, o.todayFlame);
    if (flashBefore < 0.0f && h.firstFlashT >= 0.0f)
        Emit(o, -1, "flash", why, HouseHrrKw(h) * 1e-3f, 0.0f, _clock, o.todayFlame);
    return true;
}

void HeatShadow::StepVehicle(Obj& o, float dt, bool sampled)
{
    VehicleFire& v = o.veh;
    // (route) a brand's smoulder on its canvas, seats or bed goes to flame
    if (o.vehPendPart >= 0 && _simT >= o.vehPendAt)
    {
        const VehiclePart part = static_cast<VehiclePart>(o.vehPendPart);
        o.vehPendPart = -1;
        if (IgniteVehiclePart(v, part))
        {
            o.vehOn = true;
            _stats.landLit++;
            Emit(o, -1, PartName(static_cast<int>(part)), "ember", 0.0f, 100.0f, _clock, -1.0);
        }
    }
    if (!sampled && !o.vehOn)
        return;
    // ((route) a part just lit grows from nothing: it steps on)
    const bool anyBurning =
        std::any_of(std::begin(v.parts), std::end(v.parts), [](const VehiclePartState& ps) { return ps.burning; });
    if (!sampled && VehicleHrrKw(v) <= 0.0f && !anyBurning)
        return;
    o.vehOn = true;
    float pf[kVehicleParts] = {};
    int pp[kVehicleParts];
    for (int& k : pp)
        k = -1;
    bool pilot = false;
    bool partPilot[kVehicleParts] = {};
    if (sampled)
        for (int m = 0; m < o.patches; ++m)
        {
            const HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch + m)];
            int j = -1;
            float q = p.q;
            switch (p.kind)
            {
                case PatchKind::Underbody:
                    j = static_cast<int>(VehiclePart::Underbody);
                    break;
                case PatchKind::Canvas:
                    j = static_cast<int>(VehiclePart::Canvas);
                    break;
                case PatchKind::Cab:
                    // painted steel and glass shield the seats (kCabShield: the
                    // lining reached after 40 to 60 s at 50 kW/m2, toughened
                    // glass out above 29); until then a share comes through
                    j = static_cast<int>(VehiclePart::Cab);
                    break;
                case PatchKind::Tyres:
                    j = static_cast<int>(VehiclePart::Tyres);
                    break;
                case PatchKind::Bed:
                    j = static_cast<int>(VehiclePart::Bed);
                    break;
                default:
                    break;
            }
            if (j >= 0 && q >= pf[j])
            {
                pf[j] = q;
                pp[j] = m;
            }
            if (j >= 0)
                partPilot[j] = partPilot[j] || p.contact;
            pilot = pilot || p.pilot;
        }
    {
        // the cab's shell (its hottest side) before the seats; (step 16) an
        // open side lets kOpenSideShare of a flame touching it onto them
        const int cab = static_cast<int>(VehiclePart::Cab), cv = static_cast<int>(VehiclePart::Canvas);
        if (sampled && !o.cabOpen && StepLedger(o.cabShield, CabShieldLaw(), pf[cab], true, dt))
            o.cabOpen = true;
        const bool open = v.spec.openSide || (v.spec.canvasDoors && (v.parts[cv].burnt || v.parts[cv].burning));
        if (open && !o.cabOpen)
            pf[cab] = partPilot[cab] ? kOpenSideShare * pf[cab] : kCabLeak * pf[cab];
        else if (!o.cabOpen)
            pf[cab] *= kCabLeak;
    }
    StepVehicleFire(v, dt, pf, pilot, partPilot);
    for (int j = 0; j < kVehicleParts; ++j)
    {
        const VehiclePartState& s = v.parts[j];
        if (o.partLogged[j] || !(s.burning || s.burnt))
            continue;
        o.partLogged[j] = true;
        const double at = _clock - static_cast<double>(v.t - std::max(s.igniteT, 0.0f));
        if (o.ignClock < 0.0)
        {
            o.ignClock = at;
            o.ignSim = _simT;
            _stats.vWould++;
        }
        const int m = pp[j];
        Emit(o, m, PartName(j),
             m >= 0 && _patches[static_cast<std::size_t>(o.firstPatch + m)].contact ? "contact" : "radiant", pf[j],
             100.0f, at, -1.0);
    }
    if (VehicleWrecked(v) && !o.wreckLogged)
    {
        o.wreckLogged = true;
        _stats.vWreck++;
        Emit(o, -1, "wreck", "-", VehicleHrrKw(v) * 1e-3f, 0.0f, _clock - static_cast<double>(v.t - v.wreckT), -1.0);
    }
}

void HeatShadow::StepPlant(Obj& o, float dt, bool sampled)
{
    if (!sampled)
        return;
    HeatPatch& p = _patches[static_cast<std::size_t>(o.firstPatch)];
    if (p.ignited)
        return;
    // its foliage: a fine fuel at its live moisture, piloted (contact or a
    // flame within reach), against the brush's midflame wind
    const float wind10 = std::sqrt(_windX * _windX + _windZ * _windZ);
    p.law = FineFuelLaw(0.4f, _mLive, 0.4f * wind10);
    // (step 14) its leaves go on browning past the lethal dose (its look's
    // level), whether or not its foliage lights this step
    const LedgerLaw leaf = LeafScorchLaw(true);
    const bool browned = StepLedger(p.scorch, leaf, p.q, true, dt);
    if (p.scorchClock < 0.0 && p.scorch.acc >= leaf.threshold)
        p.scorchClock = _clock;
    if (StepLedger(p.ledger, p.law, p.q, p.pilot, dt))
    {
        p.ignited = true;
        p.igniteClock = _clock;
        if (o.ignClock < 0.0)
        {
            o.ignClock = _clock;
            o.ignSim = _simT;
            _stats.pWould++;
        }
        Emit(o, 0, "ignite", p.contact ? "contact" : "radiant", p.q, 100.0f, _clock, o.todayFlame);
        return;
    }
    if (!p.scorched && browned)
    {
        p.scorched = true;
        _stats.pScorch++;
        Emit(o, 0, "scorch", p.contact ? "contact" : "radiant", p.q, 100.0f * LedgerShare(p.ledger, p.law), _clock,
             o.todayFlame);
    }
}

// ---- (step 15) saving ----
const char* InternFireName(const std::string& s)
{
    static std::unordered_set<std::string> names;
    return names.insert(s).first->c_str();
}

namespace
{
void PutName(SaveWriter& w, const char* s)
{
    w.Bool(s != nullptr);
    if (s)
        w.Str(s);
}
const char* GetName(SaveReader& r)
{
    if (!r.Bool())
        return nullptr;
    std::string s;
    r.Str(s);
    return InternFireName(s);
}
} // namespace

void SaveHouse(SaveWriter& w, const House& h)
{
    static_assert(std::is_trivially_copyable_v<HouseZone> && std::is_trivially_copyable_v<HouseSpec> &&
                      std::is_trivially_copyable_v<HouseFeatures>,
                  "a house's parts save as bytes");
    w.Pod(h.spec);
    w.Pod(h.f);
    w.I32(h.floors);
    w.I32(h.roomsPerFloor);
    w.I32(h.atticZone);
    w.PodVec(h.zones);
    w.F32(h.t);
    w.F32(h.firstFlameT);
    w.F32(h.firstFlashT);
    w.F32(h.atticInvolvedT);
    w.F32(h.roofOpenT);
    w.F32(h.collapseT);
    w.F32(h.floorFailT);
    w.F32(h.outT);
    w.F32(h.roofOpenAt);
    w.F32(h.collapseAt);
    w.F32(h.floorFailAt);
    w.U32(h.seed);
}

bool LoadHouse(SaveReader& r, House& h)
{
    r.Pod(h.spec);
    r.Pod(h.f);
    h.floors = r.I32();
    h.roomsPerFloor = r.I32();
    h.atticZone = r.I32();
    r.PodVec(h.zones);
    h.t = r.F32();
    h.firstFlameT = r.F32();
    h.firstFlashT = r.F32();
    h.atticInvolvedT = r.F32();
    h.roofOpenT = r.F32();
    h.collapseT = r.F32();
    h.floorFailT = r.F32();
    h.outT = r.F32();
    h.roofOpenAt = r.F32();
    h.collapseAt = r.F32();
    h.floorFailAt = r.F32();
    h.seed = r.U32();
    return r.Ok() && h.atticZone < static_cast<int>(h.zones.size());
}

std::uint32_t HeatShadow::SaveLayout()
{
    return LayoutTag({sizeof(HeatPatch), sizeof(HeatSource), sizeof(HouseZone), sizeof(HouseSpec),
                      sizeof(HouseFeatures), sizeof(VehicleFire), sizeof(LedgerState), sizeof(HeatShadowStats),
                      static_cast<std::size_t>(kVehicleParts)});
}

void HeatShadow::Save(SaveWriter& w) const
{
    static_assert(std::is_trivially_copyable_v<HeatPatch> && std::is_trivially_copyable_v<HeatSource> &&
                      std::is_trivially_copyable_v<VehicleFire>,
                  "the receptors' ledgers save as bytes");
    w.U32(SaveLayout());
    // the last step's field: its sources (sorted as built), its step and wind
    w.U32(_step);
    w.U32(_seed);
    w.F64(_simT);
    w.F64(_clock);
    w.F32(_windX);
    w.F32(_windZ);
    w.F32(_m1h);
    w.F32(_mLive);
    w.PodVec(_field.Sources());
    w.Var(_obj.size());
    for (const Obj& o : _obj)
    {
        w.U8(static_cast<std::uint8_t>(o.kind));
        w.I32(o.index);
        w.U32(o.seed);
        w.Str(o.name);
        w.F32(o.x);
        w.F32(o.z);
        w.F32(o.y);
        w.F32(o.reachM);
        w.I32(o.firstPatch);
        w.I32(o.patches);
        w.Bool(o.hasHouse);
        w.Bool(o.fence);
        w.U8(static_cast<std::uint8_t>(o.bkind));
        if (o.hasHouse)
            SaveHouse(w, o.house);
        w.Bool(o.houseOn);
        w.F64(o.houseSimT0);
        w.Pod(o.veh);
        w.Bool(o.vehOn);
        w.Bool(o.gone);
        w.Bool(o.litterKnown);
        for (int p = 0; p < kVehicleParts; ++p)
            w.Bool(o.partLogged[p]);
        w.Bool(o.wreckLogged);
        w.Pod(o.cabShield);
        w.Bool(o.cabOpen);
        w.F64(o.ignClock);
        w.F64(o.ignSim);
        w.F64(o.todayPass);
        w.F64(o.todayFlame);
        w.Bool(o.todayPassLogged);
        w.Bool(o.todayFlameLogged);
        w.Bool(o.awake);
        w.F64(o.lastSim);
        w.F32(o.epPeak);
        w.I32(o.epPeakPatch);
        w.PodVec(o.zoneCause);
        w.Var(o.zoneRoute.size());
        for (const char* s : o.zoneRoute)
            PutName(w, s);
        w.Bool(o.lit);
        PutName(w, o.litRoute);
        PutName(w, o.litSide);
        w.Bool(o.hay);
        w.I32(o.landed);
        w.F32(o.cx);
        w.F32(o.cz);
        w.F32(o.ax);
        w.F32(o.az);
        w.F32(o.bx);
        w.F32(o.bz);
        w.F32(o.whx);
        w.F32(o.whz);
        w.F32(o.planM2);
        w.F32(o.debrisTb);
        w.U8(static_cast<std::uint8_t>(o.vcls));
        w.I32(o.vehPendPart);
        w.F64(o.vehPendAt);
        w.Bool(o.deadRich);
        w.I32(o.building);
    }
    // the patches as word deltas, each against the one before (a building's
    // share their laws and most of their ledgers)
    w.Var(_patches.size());
    for (std::size_t k = 0; k < _patches.size(); ++k)
        PutWordDelta(w, &_patches[k], k > 0 ? &_patches[k - 1] : nullptr, sizeof(HeatPatch));
    {
        std::vector<std::pair<std::uint32_t, float>> reach(_reach.begin(), _reach.end());
        std::sort(reach.begin(), reach.end());
        w.PodVec(reach);
    }
    w.F32(_maxReach);
    w.U64(_cursor);
    w.Bool(_stepOn);
    w.U64(_stepK);
    w.U64(_stepN);
    w.U64(_stepFirstDeferred);
    w.I32(_stepBudget);
    w.PodVec(_landings);
    w.Var(_groundLit.size());
    for (const GroundLit& g : _groundLit)
    {
        w.I32(g.obj);
        w.I32(g.building);
        w.I32(g.patch);
        w.F32(g.x);
        w.F32(g.z);
        w.F64(g.t);
        PutName(w, g.route);
    }
    w.Pod(_stats);
}

bool HeatShadow::Load(SaveReader& r, std::uint32_t version)
{
    Clear();
    if (version != kSaveVersion || r.U32() != SaveLayout() || !r.Ok())
        return false;
    const std::uint32_t step = r.U32(), seed = r.U32();
    const double simT = r.F64(), clock = r.F64();
    const float windX = r.F32(), windZ = r.F32(), m1h = r.F32(), mLive = r.F32();
    std::vector<HeatSource> src;
    r.PodVec(src);
    const std::size_t n = r.Count(16);
    for (std::size_t k = 0; k < n && r.Ok(); ++k)
    {
        Obj o;
        o.kind = static_cast<ReceptorKind>(r.U8());
        o.index = r.I32();
        o.seed = r.U32();
        r.Str(o.name);
        o.x = r.F32();
        o.z = r.F32();
        o.y = r.F32();
        o.reachM = r.F32();
        o.firstPatch = r.I32();
        o.patches = r.I32();
        o.hasHouse = r.Bool();
        o.fence = r.Bool();
        o.bkind = static_cast<BuildingKind>(r.U8());
        if (o.hasHouse && !LoadHouse(r, o.house))
            break;
        o.houseOn = r.Bool();
        o.houseSimT0 = r.F64();
        r.Pod(o.veh);
        o.vehOn = r.Bool();
        o.gone = r.Bool();
        o.litterKnown = r.Bool();
        for (int p = 0; p < kVehicleParts; ++p)
            o.partLogged[p] = r.Bool();
        o.wreckLogged = r.Bool();
        r.Pod(o.cabShield);
        o.cabOpen = r.Bool();
        o.ignClock = r.F64();
        o.ignSim = r.F64();
        o.todayPass = r.F64();
        o.todayFlame = r.F64();
        o.todayPassLogged = r.Bool();
        o.todayFlameLogged = r.Bool();
        o.awake = r.Bool();
        o.lastSim = r.F64();
        o.epPeak = r.F32();
        o.epPeakPatch = r.I32();
        r.PodVec(o.zoneCause);
        const std::size_t nr = r.Count(1);
        o.zoneRoute.resize(nr);
        for (std::size_t m = 0; m < nr; ++m)
            o.zoneRoute[m] = GetName(r);
        o.lit = r.Bool();
        o.litRoute = GetName(r);
        o.litSide = GetName(r);
        o.hay = r.Bool();
        o.landed = r.I32();
        o.cx = r.F32();
        o.cz = r.F32();
        o.ax = r.F32();
        o.az = r.F32();
        o.bx = r.F32();
        o.bz = r.F32();
        o.whx = r.F32();
        o.whz = r.F32();
        o.planM2 = r.F32();
        o.debrisTb = r.F32();
        o.vcls = static_cast<VehicleClass>(r.U8());
        o.vehPendPart = r.I32();
        o.vehPendAt = r.F64();
        o.deadRich = r.Bool();
        o.building = r.I32();
        _obj.push_back(std::move(o));
    }
    {
        const std::size_t np = r.Count(1);
        _patches.resize(np);
        for (std::size_t k = 0; k < np && r.Ok(); ++k)
            GetWordDelta(r, &_patches[k], k > 0 ? &_patches[k - 1] : nullptr, sizeof(HeatPatch));
    }
    std::vector<std::pair<std::uint32_t, float>> reach;
    r.PodVec(reach);
    const float maxReach = r.F32();
    _cursor = static_cast<std::size_t>(r.U64());
    _stepOn = r.Bool();
    _stepK = static_cast<std::size_t>(r.U64());
    _stepN = static_cast<std::size_t>(r.U64());
    _stepFirstDeferred = static_cast<std::size_t>(r.U64());
    _stepBudget = r.I32();
    r.PodVec(_landings);
    const std::size_t ng = r.Count(24);
    for (std::size_t k = 0; k < ng && r.Ok(); ++k)
    {
        GroundLit g;
        g.obj = r.I32();
        g.building = r.I32();
        g.patch = r.I32();
        g.x = r.F32();
        g.z = r.F32();
        g.t = r.F64();
        g.route = GetName(r);
        _groundLit.push_back(g);
    }
    r.Pod(_stats);
    // every patch of every object within the patches read
    bool ok = r.Ok() && _obj.size() == n;
    for (const Obj& o : _obj)
        ok = ok && o.firstPatch >= 0 && o.patches >= 0 &&
             static_cast<std::size_t>(o.firstPatch) + static_cast<std::size_t>(o.patches) <= _patches.size();
    if (!ok)
    {
        Clear();
        return false;
    }
    // the field as the last step built it (Begin, its sources, Build), then
    // its reach as it was
    const HeatShadowStats stats = _stats;
    Begin(step, seed, simT, clock, windX, windZ, m1h, mLive);
    for (const HeatSource& s : src)
        _field.Add(s);
    _field.Build();
    _stats = stats;
    for (const auto& kv : reach)
        _reach[kv.first] = kv.second;
    _maxReach = maxReach;
    return true;
}

} // namespace Poseidon::firespread
