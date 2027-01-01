#include <Poseidon/World/Simulation/FireWreckFuel.hpp>

#include <algorithm>
#include <cmath>

namespace Poseidon::firespread
{

namespace
{
constexpr float kPi = 3.14159265f;

float Smooth(float e0, float e1, float x)
{
    const float k = std::clamp((x - e0) / std::max(e1 - e0, 1e-6f), 0.0f, 1.0f);
    return k * k * (3.0f - 2.0f * k);
}

VehiclePartState& Part(VehicleFire& v, VehiclePart p)
{
    return v.parts[static_cast<int>(p)];
}
const VehiclePartState& Part(const VehicleFire& v, VehiclePart p)
{
    return v.parts[static_cast<int>(p)];
}
bool Lit(const VehiclePartState& s)
{
    return s.present && (s.burning || s.burnt);
}
// A part alight now (as FireHeat's own lighting: its growth from 0).
void LightNow(VehicleFire& v, VehiclePart p)
{
    VehiclePartState& s = Part(v, p);
    if (!s.present || s.burning || s.burnt || s.fuel0MJ <= 0.0f)
        return;
    s.burning = true;
    s.ledger.ignited = true;
    s.igniteT = v.t;
    s.growS = 0.0f;
    if ((p == VehiclePart::Cab || p == VehiclePart::Fuel) && v.wreckT < 0.0f)
        v.wreckT = v.t;
}
float Disc(float areaM2)
{
    return std::sqrt(4.0f * std::max(areaM2, 0.0f) / kPi);
}
} // namespace

// ---- A parked vehicle's damage ----
float PartBurntShare(const VehiclePartState& s)
{
    if (!Lit(s) || s.fuel0MJ <= 0.0f)
        return 0.0f;
    return std::clamp(1.0f - s.fuelMJ / s.fuel0MJ, 0.0f, 1.0f);
}

VehicleHeatDamage VehicleHeatDamageOf(const VehicleFire& v, bool cabOpen)
{
    VehicleHeatDamage d;
    d.any = VehicleDamaged(v) || cabOpen;
    // each lit part's share: a third at once (its paint, its rubber's face),
    // the rest as it burns
    const auto share = [&](VehiclePart p)
    {
        const VehiclePartState& s = Part(v, p);
        return Lit(s) ? 0.3f + 0.7f * PartBurntShare(s) : 0.0f;
    };
    const VehiclePartState& tyres = Part(v, VehiclePart::Tyres);
    if (Lit(tyres))
        d.wheels = std::min(kHeatWheelHitMax, 0.35f + 0.5f * PartBurntShare(tyres));
    const float body = 0.25f * share(VehiclePart::Canvas) + 0.1f * share(VehiclePart::Underbody) +
                       0.25f * share(VehiclePart::Bed) + 0.1f * share(VehiclePart::Tyres) + (cabOpen ? 0.1f : 0.0f);
    d.body = std::min(kHeatBodyHitMax, body);
    d.glassOut = cabOpen;
    d.total = std::min(kHeatTotalMax, 0.6f * d.body + 0.3f * d.wheels + (cabOpen ? 0.05f : 0.0f));
    d.wreck = VehicleWrecked(v);
    d.drivable = !d.wreck && d.wheels < 0.9f;
    return d;
}

// ---- A wreck's fuel ----
const char* TankBreachName(TankBreach b)
{
    switch (b)
    {
        case TankBreach::Vent:
            return "vent";
        case TankBreach::Holes:
            return "holes";
        case TankBreach::Rupture:
            return "rupture";
        default:
            return "none";
    }
}

float VehiclePartAreaM2(VehiclePart p, bool truck, float sizeK)
{
    const float k = std::clamp(sizeK, 0.3f, 1.0f);
    switch (p)
    {
        case VehiclePart::Underbody:
            return (truck ? 12.0f : 5.0f) * k;
        case VehiclePart::Canvas:
            return (truck ? 8.0f : 4.0f) * k;
        case VehiclePart::Cab:
            return (truck ? 3.0f : 2.0f) * k;
        case VehiclePart::Tyres:
            return truck ? 0.7f : 0.35f; // one tyre's
        case VehiclePart::Bed:
            return 8.0f;
        default:
            return 1.0f; // a vented tank's small pool
    }
}

float VehiclePartFlameM(const VehicleFire& v, VehiclePart p, bool truck)
{
    const VehiclePartState& s = Part(v, p);
    if (s.q <= 0.0f)
        return 0.0f;
    float q = s.q, a = VehiclePartAreaM2(p, truck);
    if (p == VehiclePart::Tyres)
        q /= static_cast<float>(std::max(v.spec.tyres, 1));
    const float L = HeskestadFlameHeight(q, Disc(a));
    return q > 20.0f ? std::max(L, 0.15f) : L;
}

WreckFuel BuildWreckFuel(const WreckFuelSpec& spec, std::uint32_t seed, const VehicleFire* carried)
{
    WreckFuel w;
    w.spec = spec;
    const WreckFuelSpec& s = w.spec;
    const bool truck = s.cls != WreckClass::Car;
    const bool armour = s.cls == WreckClass::Armour;
    const float k = std::clamp(s.sizeK, 0.3f, 1.0f);
    if (carried)
        w.v = *carried;
    else
    {
        const VehicleClass vc = s.cls == WreckClass::Truck              ? VehicleClass::Truck
                                : s.cls == WreckClass::Tanker || armour ? VehicleClass::Tanker
                                : s.canvasTop                           ? VehicleClass::Jeep
                                                                        : VehicleClass::Car;
        VehicleSpec vs = VehicleSpecOf(vc);
        vs.fuelLitres = std::max(s.fuelL, 0.0f);
        vs.fuel = truck ? LiquidFuel::Diesel : LiquidFuel::Petrol;
        vs.litterUnder = false; // (the ground under it is the grid's)
        if (k < 1.0f)
            vs.tyres = 2;
        w.v = BuildVehicleFire(vs, seed);
        VehiclePartState& cab = Part(w.v, VehiclePart::Cab);
        if (k < 1.0f)
        {
            // a motorcycle: its seat and trim, a tenth of a car's
            cab.fuel0MJ = cab.fuelMJ = cab.fuel0MJ * 0.1f;
            cab.peakKw *= 0.2f;
        }
        if (armour)
        {
            // its interior, its rubber, its diesel inside its hull
            cab.fuel0MJ = cab.fuelMJ = kArmourCabMJ;
            cab.peakKw = kArmourCabKw;
            VehiclePartState& rub = Part(w.v, VehiclePart::Tyres);
            rub.fuel0MJ = rub.fuelMJ = kArmourRubberMJ;
            rub.peakKw = kArmourRubberKw;
            w.v.spec.tyres = 10;
            Part(w.v, VehiclePart::Fuel).peakKw = PoolHrrKw(LiquidFuel::Diesel, kHullPoolM2);
        }
    }
    {
        VehiclePartState& f = Part(w.v, VehiclePart::Fuel);
        if (f.fuel0MJ <= 0.0f && !f.burning && !f.burnt)
            f.present = false; // an empty tank
    }
    if (s.killed)
    {
        LightNow(w.v, VehiclePart::Cab);
        VehiclePartState& f = Part(w.v, VehiclePart::Fuel);
        if (f.present && !f.burning && !f.burnt)
        {
            if (armour)
                f.alpha = f.peakKw / (kHullRiseSec * kHullRiseSec);
            else
            {
                // its torn tank's spill: a thin pool round it, alight within seconds
                w.spillM2 = (truck ? kTruckSpillM2 : kCarSpillM2) * k;
                f.peakKw = kSpillRegK * PoolHrrKw(w.v.spec.fuel, w.spillM2);
                f.alpha = f.peakKw / (kSpillRiseSec * kSpillRiseSec);
            }
            LightNow(w.v, VehiclePart::Fuel);
        }
    }
    // its load
    if (s.cls == WreckClass::Tanker && s.loadL > 1.0f)
    {
        const float vol = s.loadL * 1e-3f;
        w.tank.volumeM3 = vol;
        // a fuel truck's tank (an ATZ-5's plan, 4.4 m2), the head its load's:
        // a part load drains sooner through the same hole
        w.tank.planAreaM2 = std::max(4.4f, vol / 1.6f);
        w.tank.fuel = LiquidFuel::Petrol;
        w.load0M3 = w.loadM3 = vol;
        w.breach = s.breach == TankBreach::None ? TankBreach::Vent : s.breach;
        switch (w.breach)
        {
            case TankBreach::Holes:
                w.holeM = s.holeM > 0.0f
                              ? s.holeM
                              : FragmentHoleDiameterM(HeatHash01(seed, 11u, 0x7A11u), HeatHash01(seed, 12u, 0x7A11u));
                if (s.leakedS > 0.0f)
                    w.loadM3 = TankHeadAt(w.tank, w.holeM, s.leakedS) * w.tank.planAreaM2;
                break;
            case TankBreach::Rupture:
                w.ruptureM2 = s.rupturePoolM2 > 0.0f
                                  ? s.rupturePoolM2
                                  : kRuptureMinM2 + (kRuptureMaxM2 - kRuptureMinM2) * HeatHash01(seed, 13u, 0x7A11u);
                w.groundM3 = w.loadM3;
                w.loadM3 = 0.0f;
                break;
            default:
                w.ventFailS = kVentFailMinS + (kVentFailMaxS - kVentFailMinS) * HeatHash01(seed, 14u, 0x7A11u);
                break;
        }
    }
    for (int j = 0; j < kVehicleParts; ++j)
        if (j != static_cast<int>(VehiclePart::Fuel) && w.v.parts[j].present)
            w.solid0MJ += w.v.parts[j].fuel0MJ;
    w.nominalKw = (armour ? kNominalArmourKw : truck ? kNominalTruckKw : kNominalCarKw) * k;
    w.tyrePeakKw = Part(w.v, VehiclePart::Tyres).peakKw;
    w.glowSpanS = (armour ? kGlowArmourSec : truck ? kGlowTruckSec : kGlowCarSec) * (k < 1.0f ? 0.8f : 1.0f);
    w.smokeTauS = armour ? kShellSmokeArmourSec : truck ? kShellSmokeTruckSec : kShellSmokeCarSec;
    w.emberK = s.cls == WreckClass::Truck || s.cls == WreckClass::Tanker ? 2.0f : 1.0f;
    return w;
}

void StepWreckFuel(WreckFuel& w, float dt)
{
    if (dt <= 0.0f)
        return;
    w.t += dt;
    const float v = LiquidPropsOf(w.tank.fuel).regressionMmMin * 1e-3f / 60.0f;
    if (w.breach == TankBreach::Vent && w.loadM3 > 0.0f)
    {
        // its shell heated by its truck's fire fails, then leaks through the tear
        if (VehicleHrrKw(w.v) > kVentHeatKw)
            w.ventS += dt;
        if (w.ventS >= w.ventFailS)
        {
            w.breach = TankBreach::Holes;
            w.holeM = kVentHoleM;
        }
    }
    if (w.breach == TankBreach::Holes)
    {
        // Torricelli: the leak at its head now; its pool settles where the
        // leak meets the burn (area = Q / regression), no wider than the ground lets it
        const float head = w.loadM3 / std::max(w.tank.planAreaM2, 0.01f);
        const float q = TankFlowM3s(w.holeM, head);
        w.loadM3 = std::max(0.0f, w.loadM3 - q * dt);
        const float eq = std::min(q / v, kLoadPoolMaxM2);
        const float tau = eq > w.poolM2 ? kLoadPoolGrowSec : kLoadPoolShrinkSec;
        w.poolM2 += (eq - w.poolM2) * (1.0f - std::exp(-dt / tau));
        if (w.loadM3 <= 0.0f && w.poolM2 < 0.05f)
            w.poolM2 = 0.0f;
    }
    else if (w.breach == TankBreach::Rupture)
    {
        // the whole load on the ground at once: its pool at its full width
        // while it is deep, thinning out over its last few millimetres
        if (w.groundM3 > 1e-5f)
        {
            const float film = std::max(w.ruptureM2 * kRuptureFilmM, 1e-6f);
            const float a = w.ruptureM2 * std::min(1.0f, w.groundM3 / film) * Smooth(0.0f, 2.0f, w.t);
            w.poolM2 = a;
            w.groundM3 = std::max(0.0f, w.groundM3 - a * v * dt);
        }
        else
            w.poolM2 = 0.0f;
        if (w.poolM2 < 0.05f && w.t > 3.0f)
            w.poolM2 = 0.0f;
    }
    w.poolKw = PoolHrrKw(w.tank.fuel, w.poolM2);
    if (w.poolKw > 0.0f && w.poolLitT < 0.0f)
        w.poolLitT = std::max(w.t - dt, 0.0f); // (fire grow-in) lit within this step: from its start
    w.poolPeakM2 = std::max(w.poolPeakM2, w.poolM2);
    // the truck over its burning load: flame contact on its tyres and underside
    float f[kVehicleParts] = {};
    const bool contact = w.poolKw > kLoadContactKw;
    if (contact)
    {
        f[static_cast<int>(VehiclePart::Tyres)] = kLoadOnTyresKwM2;
        f[static_cast<int>(VehiclePart::Underbody)] = kLoadOnTyresKwM2;
        f[static_cast<int>(VehiclePart::Cab)] = kLoadOnCabKwM2;
        f[static_cast<int>(VehiclePart::Bed)] = kLoadOnCabKwM2;
    }
    StepVehicleFire(w.v, dt, contact ? f : nullptr, contact);
    if (w.poolKw > kEngulfKw)
        w.engulfS += dt;
    if (w.flameEndT < 0.0f && w.t > 1.0f && !WreckFuelFlaming(w))
        w.flameEndT = w.t;
}

float WreckFuelKw(const WreckFuel& w)
{
    return VehicleHrrKw(w.v) + w.poolKw;
}

bool WreckFuelFlaming(const WreckFuel& w)
{
    if (w.poolM2 > 0.05f || w.groundM3 > 1e-5f)
        return true;
    if (w.breach == TankBreach::Holes && w.loadM3 > 1e-4f)
        return true;
    for (const VehiclePartState& s : w.v.parts)
        if (s.burning && s.q >= 0.0f)
            return true;
    return false;
}

WreckState WreckFuelState(const WreckFuel& w, const WreckTimeline& tl, float diameterM)
{
    WreckState s;
    const float t = w.t;
    const bool truck = w.spec.cls != WreckClass::Car;
    const bool tanker = w.spec.cls == WreckClass::Tanker;
    const VehicleFire& v = w.v;
    const auto q = [&](VehiclePart p) { return Part(v, p).q; };
    const float qCab = q(VehiclePart::Cab), qCanvas = q(VehiclePart::Canvas), qBed = q(VehiclePart::Bed);
    const float qUnder = q(VehiclePart::Underbody), qTyre = q(VehiclePart::Tyres), qFuel = q(VehiclePart::Fuel);
    const float solid = qCab + qCanvas + qBed + qUnder;
    const float bodyKw = solid + qFuel + qTyre;
    const VehiclePartState& fuel = Part(v, VehiclePart::Fuel);
    const float fuelShare = fuel.peakKw > 0.0f ? std::clamp(qFuel / fuel.peakKw, 0.0f, 1.0f) : 0.0f;
    // Its flames: the interior, canvas, bed, litter and its own fuel together
    // over their burning area (Heskestad), or its tyres' at the wheels.
    float area = 0.0f;
    const float k = std::clamp(w.spec.sizeK, 0.3f, 1.0f);
    for (VehiclePart p : {VehiclePart::Cab, VehiclePart::Canvas, VehiclePart::Bed, VehiclePart::Underbody})
        if (q(p) > 0.0f)
            area += VehiclePartAreaM2(p, truck, k);
    if (qFuel > 0.0f)
        area += w.spillM2 > 0.0f ? w.spillM2 * (0.4f + 0.6f * fuelShare) : VehiclePartAreaM2(VehiclePart::Fuel, truck);
    const float main = solid + qFuel;
    float L = main > 0.0f ? HeskestadFlameHeight(main, Disc(area)) : 0.0f;
    if (main > 20.0f)
        L = std::max(L, 0.2f);
    L = std::max(L, VehiclePartFlameM(v, VehiclePart::Tyres, truck));
    // a slow wander (a door burning through, a tyre going): up to 10% over a minute or two
    if (L > 0.0f)
        L *= 1.0f + 0.08f * std::sin(t * 0.061f + 1.3f) * std::sin(t * 0.017f + 0.4f);
    s.bodyFlameM = L;
    s.bodyMW = bodyKw * 1e-3f;
    s.heatShare = std::clamp(bodyKw / std::max(w.nominalKw, 1.0f), 0.0f, 1.0f);
    s.bodyHeat = L > 0.01f ? std::clamp(0.45f + 0.55f * s.heatShare, 0.0f, 1.0f) : 0.0f;
    // Its pool: a tanker's load (its own fire, its heat), or a torn tank's
    // thin spill round a car or a truck (its heat in the body's: low flames).
    if (tanker && w.poolM2 > 0.05f)
    {
        s.poolAreaM2 = w.poolM2;
        s.poolGrow = Smooth(0.0f, kPoolFlameGrowSec, t - std::max(w.poolLitT, 0.0f));
        s.poolFlameM = ThomasPoolFlameM(Disc(w.poolM2)) * s.poolGrow;
        s.poolMW = w.poolKw * 1e-3f;
    }
    else if (!tanker && qFuel > 0.0f && w.spillM2 > 0.0f)
    {
        s.poolAreaM2 = w.spillM2 * (0.4f + 0.6f * fuelShare);
        s.poolFlameM = 0.5f + 0.5f * fuelShare;
    }
    // Smoke by what burns (petrol and diesel, trim, rubber, the load's pool),
    // then the shell's dying away.
    const bool out = w.flameEndT >= 0.0f;
    const float after = out ? t - w.flameEndT : 0.0f;
    float smoke = qFuel * 1e-3f * kWreckSmokeFuel + solid * 1e-3f * kWreckSmokeBody + qTyre * 1e-3f * kWreckSmokeTyre;
    float black = 0.9f + 0.1f * std::min(qTyre / std::max(w.tyrePeakKw, 1.0f), 1.0f);
    if (out)
    {
        const float kk = std::exp(-after / std::max(w.smokeTauS, 1.0f));
        smoke = std::max(smoke, kShellSmokeShare * w.tyrePeakKw * 1e-3f * kWreckSmokeTyre * kk);
        black = 0.25f + 0.65f * kk;
    }
    s.smoke = smoke + s.poolMW * kWreckSmokePool;
    s.black = s.poolMW > 0.0f ? 1.0f : black;
    // Its embers: burning fuel's close in at first, then the interior's while it flames.
    const bool fuelEmbers = (qFuel > 0.0f && fuel.igniteT >= 0.0f && v.t - fuel.igniteT < kFuelEmberSec) ||
                            (w.poolKw > 0.0f && w.poolLitT >= 0.0f && t - w.poolLitT < kFuelEmberSec);
    if (fuelEmbers)
    {
        s.emberRate = kEmberFuelRate * w.emberK;
        s.emberFuel = true;
    }
    else if (!out && L > 0.3f)
        s.emberRate = kEmberAfterRate * w.emberK;
    // Its char by the share of its parts burnt (a tanker's by its pool too),
    // its bodywork's glow, its hot shell's.
    {
        float burnt = 0.0f;
        for (int j = 0; j < kVehicleParts; ++j)
            if (j != static_cast<int>(VehiclePart::Fuel) && v.parts[j].present)
                burnt += v.parts[j].fuel0MJ - v.parts[j].fuelMJ;
        float b = w.solid0MJ > 0.0f ? burnt / w.solid0MJ : 0.0f;
        if (tanker)
            b = std::max(b, w.engulfS / kEngulfCharSec);
        s.charK = out ? 1.0f : std::clamp((1.0f - std::exp(-3.0f * b)) / (1.0f - std::exp(-3.0f)), 0.0f, 1.0f);
    }
    const float G = std::max(w.glowSpanS, 1.0f);
    if (!out)
    {
        s.glow = (1.0f - 0.6f * s.heatShare) * Smooth(0.0f, 30.0f, t);
        s.shellGlow = Smooth(0.0f, kShellGlowInSec, t) * (kShellGlowFlaming + (1.0f - kShellGlowFlaming) * s.heatShare);
    }
    else
    {
        s.glow = 1.0f - Smooth(0.0f, G, after);
        s.shellGlow = kShellGlowEnd * std::exp(-after / (kShellGlowFall * G)) * (1.0f - Smooth(0.7f * G, G, after));
    }
    // its ammunition's jets (the timeline's)
    float cookEnd = tl.crackleEndSec;
    if (tl.jets > 0)
    {
        const WreckState j = WreckStateAt(tl, t, diameterM);
        s.jetM = j.jetM;
        s.jet = j.jet;
        for (int i = 0; i < tl.jets; ++i)
            cookEnd = std::max(cookEnd, tl.jetAt[i] + tl.jetSec[i]);
    }
    if (tl.blasts > 0)
        cookEnd = std::max(cookEnd, tl.blastAt[tl.blasts - 1] + 1.0f);
    s.flaming = s.bodyFlameM > 0.01f || s.poolFlameM > 0.01f || s.jetM > 0.01f;
    s.smoking = s.smoke > 0.01f;
    s.done = out && after >= G && s.smoke < 0.05f && t >= cookEnd;
    return s;
}

WreckState WreckFuelStateAt(const WreckFuel& w, float sinceStepS, const WreckTimeline& tl, float diameterM)
{
    if (!(sinceStepS > 0.0f))
        return WreckFuelState(w, tl, diameterM);
    WreckFuel now = w;
    StepWreckFuel(now, sinceStepS);
    return WreckFuelState(now, tl, diameterM);
}

float WreckLoadBurnS(const WreckFuel& w)
{
    switch (w.breach)
    {
        case TankBreach::Holes:
        {
            FuelTankSpec left = w.tank;
            left.volumeM3 = w.loadM3;
            return TankDrainS(left, w.holeM);
        }
        case TankBreach::Rupture:
        {
            FuelTankSpec on = w.tank;
            on.volumeM3 = w.groundM3;
            return RuptureBurnS(on, w.ruptureM2);
        }
        case TankBreach::Vent:
        {
            if (w.loadM3 <= 0.0f)
                return 0.0f;
            FuelTankSpec left = w.tank;
            left.volumeM3 = w.loadM3;
            return w.ventFailS + TankDrainS(left, kVentHoleM);
        }
        default:
            return 0.0f;
    }
}

float WreckLoadPoolStartM2(const WreckFuel& w)
{
    const float v = LiquidPropsOf(w.tank.fuel).regressionMmMin * 1e-3f / 60.0f;
    const float head = w.loadM3 / std::max(w.tank.planAreaM2, 0.01f);
    switch (w.breach)
    {
        case TankBreach::Holes:
            return std::min(TankFlowM3s(w.holeM, head) / v, kLoadPoolMaxM2);
        case TankBreach::Rupture:
            return w.ruptureM2;
        case TankBreach::Vent:
            return w.loadM3 > 0.0f ? std::min(TankFlowM3s(kVentHoleM, head) / v, kLoadPoolMaxM2) : 0.0f;
        default:
            return 0.0f;
    }
}

} // namespace Poseidon::firespread
