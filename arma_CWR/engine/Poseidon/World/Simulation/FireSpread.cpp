#include <Poseidon/World/Simulation/FireSpread.hpp>
#include <Poseidon/World/Simulation/FireSave.hpp>
#include <Poseidon/World/Simulation/HeatField.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>
#include <type_traits>

namespace Poseidon::firespread
{

namespace
{
// Rothermel's constants (US customary, as published).
constexpr float kRhoP = 32.0f;      // oven-dry particle density (lb/ft3)
constexpr float kHeat = 8000.0f;    // low heat content (Btu/lb)
constexpr float kMineral = 0.0555f; // total mineral content
constexpr float kEtaS = 0.4174f;    // mineral damping at effective mineral content 0.010 (0.174 Se^-0.19)
constexpr float kTonsAcreToLbFt2 = 2000.0f / 43560.0f;
constexpr float kSav10h = 109.0f, kSav100h = 30.0f, kSavLive = 1500.0f;
constexpr float kMpsToFtMin = 196.850394f;
constexpr float kFtMinToMps = 0.00508f;
constexpr float kBtuFtSToKwM = 3.46139f;
constexpr float kMpsToMph = 2.2369363f;
constexpr float kBtuFt2MinToKwM2 = 0.18927f; // 1055.06 J / (0.092903 m2 x 60 s)
constexpr float kFtToM = 0.3048f;

float MoistureDamping(float m, float mx)
{
    if (mx <= 0.0f)
        return 0.0f;
    const float r = std::min(m / mx, 1.0f);
    return std::max(0.0f, 1.0f - 2.59f * r + 5.11f * r * r - 3.52f * r * r * r);
}
} // namespace

const FuelModel& Model(int fm)
{
    // Anderson (1982), "Aids to determining fuel models for estimating fire
    // behavior", INT-122: 1 h / 10 h / 100 h / live loads (tons/acre), 1 h
    // surface-to-volume (1/ft), depth (ft), dead extinction moisture. Wind
    // adjustment factors for unsheltered fuel from the same models' fuel bed
    // depths (Albini and Baughman 1979 table, as BehavePlus uses).
    static const FuelModel models[kFuelModels] = {
        {"none", 0, 0, 0, 0, 1, 1, 0, 0},
        {"short grass", 0.74f, 0.00f, 0.00f, 0.00f, 3500, 1.0f, 0.12f, 0.36f},
        {"timber grass and understory", 2.00f, 1.00f, 0.50f, 0.50f, 3000, 1.0f, 0.15f, 0.36f},
        {"tall grass", 3.01f, 0.00f, 0.00f, 0.00f, 1500, 2.5f, 0.25f, 0.44f},
        {"chaparral", 5.01f, 4.01f, 2.00f, 5.01f, 2000, 6.0f, 0.20f, 0.55f},
        {"brush", 1.00f, 0.50f, 0.00f, 2.00f, 2000, 2.0f, 0.20f, 0.42f},
        {"dormant brush", 1.50f, 2.50f, 2.00f, 0.00f, 1750, 2.5f, 0.25f, 0.44f},
        {"southern rough", 1.13f, 1.87f, 1.50f, 0.37f, 1750, 2.5f, 0.40f, 0.44f},
        {"closed timber litter", 1.50f, 1.00f, 2.50f, 0.00f, 2000, 0.2f, 0.30f, 0.28f},
        {"hardwood litter", 2.92f, 0.41f, 0.15f, 0.00f, 2500, 0.2f, 0.25f, 0.28f},
        {"timber litter and understory", 3.01f, 2.00f, 5.01f, 2.00f, 2000, 1.0f, 0.25f, 0.36f},
        {"light logging slash", 1.50f, 4.51f, 5.51f, 0.00f, 1500, 1.0f, 0.15f, 0.36f},
        {"medium logging slash", 4.01f, 14.03f, 16.53f, 0.00f, 1500, 2.3f, 0.20f, 0.43f},
        {"heavy logging slash", 7.01f, 23.04f, 28.05f, 0.00f, 1500, 3.0f, 0.25f, 0.46f},
    };
    return models[(fm >= 0 && fm < kFuelModels) ? fm : 0];
}

float DeadExtinction(int fm, const Moisture& m)
{
    return fm == 1 && m.mxGrass > 0.0f ? m.mxGrass : Model(fm).mxDead;
}

SurfaceFire SolveSurface(int fm, const Moisture& mo)
{
    SurfaceFire s;
    if (fm <= 0 || fm >= kFuelModels)
        return s;
    const FuelModel& m = Model(fm);
    const float mxDead = DeadExtinction(fm, mo); // (dynamic moisture: grass 0.15)
    struct P
    {
        float w0, sav, mf;
    };
    P dead[3] = {{m.w1h * kTonsAcreToLbFt2, m.sav1h, mo.m1h},
                 {m.w10h * kTonsAcreToLbFt2, kSav10h, mo.m10h},
                 {m.w100h * kTonsAcreToLbFt2, kSav100h, mo.m100h}};
    P live = {m.wLive * kTonsAcreToLbFt2, kSavLive, mo.mLive};
    if ((fm == 1 || fm == 3) && mo.curing < 1.0f)
    {
        // (dynamic moisture, S6) the uncured share of the grass is live herb
        const float cured = std::clamp(mo.curing, 0.0f, 1.0f);
        live = {dead[0].w0 * (1.0f - cured), m.sav1h, mo.mHerb};
        dead[0].w0 *= cured;
    }

    float aDead = 0.0f;
    for (const P& p : dead)
        aDead += p.sav * p.w0 / kRhoP;
    const float aLive = live.sav * live.w0 / kRhoP;
    const float aTotal = aDead + aLive;
    if (aDead <= 0.0f)
        return s;

    // Category values weighted by surface area (Rothermel 1972).
    float sigDead = 0.0f, wnDead = 0.0f, mDead = 0.0f, sinkDead = 0.0f;
    for (const P& p : dead)
    {
        const float f = (p.sav * p.w0 / kRhoP) / aDead;
        sigDead += f * p.sav;
        wnDead += f * p.w0 * (1.0f - kMineral);
        mDead += f * p.mf;
        if (p.w0 > 0.0f)
            sinkDead += f * std::exp(-138.0f / p.sav) * (250.0f + 1116.0f * p.mf);
    }
    float sigLive = 0.0f, wnLive = 0.0f, sinkLive = 0.0f, mxLive = mxDead;
    if (aLive > 0.0f)
    {
        sigLive = live.sav;
        wnLive = live.w0 * (1.0f - kMineral);
        sinkLive = std::exp(-138.0f / live.sav) * (250.0f + 1116.0f * live.mf);
        // Live extinction moisture (Albini 1976): from the dead to live fine fuel ratio.
        float deadFine = 0.0f, deadFineM = 0.0f;
        for (const P& p : dead)
        {
            const float k = p.w0 * std::exp(-138.0f / p.sav);
            deadFine += k;
            deadFineM += k * p.mf;
        }
        const float liveFine = live.w0 * std::exp(-500.0f / live.sav);
        const float mfDeadFine = deadFine > 0.0f ? deadFineM / deadFine : 0.0f;
        const float wRatio = liveFine > 0.0f ? deadFine / liveFine : 0.0f;
        mxLive = std::max(mxDead, 2.9f * wRatio * (1.0f - mfDeadFine / mxDead) - 0.226f);
    }
    const float fDead = aDead / aTotal, fLive = aLive / aTotal;
    const float sigma = fDead * sigDead + fLive * sigLive;

    const float w0Total = dead[0].w0 + dead[1].w0 + dead[2].w0 + live.w0;
    const float rhoB = w0Total / m.depthFt;
    const float beta = rhoB / kRhoP;
    const float betaOp = 3.348f * std::pow(sigma, -0.8189f);
    const float ratio = beta / betaOp;
    const float s15 = std::pow(sigma, 1.5f);
    const float gammaMax = s15 / (495.0f + 0.0594f * s15);
    const float a = 133.0f * std::pow(sigma, -0.7913f);
    const float gamma = gammaMax * std::pow(ratio, a) * std::exp(a * (1.0f - ratio));

    const float ir =
        gamma * kHeat * kEtaS * (wnDead * MoistureDamping(mDead, mxDead) + wnLive * MoistureDamping(live.mf, mxLive));
    const float xi = std::exp((0.792f + 0.681f * std::sqrt(sigma)) * (beta + 0.1f)) / (192.0f + 0.2595f * sigma);
    const float sink = rhoB * (fDead * sinkDead + fLive * sinkLive);

    s.irBtu = ir;
    s.sigma = sigma;
    s.beta = beta;
    s.betaOp = betaOp;
    s.r0Ftmin = sink > 0.0f ? ir * xi / sink : 0.0f;
    s.burns = s.r0Ftmin > 1e-4f;
    s.windC = 7.47f * std::exp(-0.133f * std::pow(sigma, 0.55f));
    s.windB = 0.02526f * std::pow(sigma, 0.54f);
    s.windE = 0.715f * std::exp(-3.59e-4f * sigma);
    s.slopeK = 5.275f * std::pow(beta, -0.3f);
    s.residenceSec = 60.0f * 384.0f / sigma;
    // (Params::heat, physics step 6) the heat budget's terms
    s.xiIrKwM2 = xi * ir * kBtuFt2MinToKwM2;
    s.lossKwM2 = PreheatLossKwM2(m.depthFt * kFtToM);
    s.mDead = mDead;
    s.mxDead = mxDead;
    return s;
}

float PreheatLossKwM2(float bedDepthM)
{
    return kPreheatCoolKwM2 * std::min(1.0f, kPreheatDepthM / std::max(bedDepthM, 1e-3f));
}

float BackingWindFactor(float wind10Mps)
{
    return std::exp(-0.05039f * std::max(wind10Mps, 0.0f) * 3.6f);
}

float BackingFloorShare(float wind10Mps)
{
    return std::max(BackingWindFactor(wind10Mps), kBackFloorShare);
}

float LossShare(const SurfaceFire& s)
{
    return s.xiIrKwM2 > 1e-6f ? s.lossKwM2 / s.xiIrKwM2 : 1e3f;
}

float RaySpeed(float rate, float hx, float hz, float ecc, float dx, float dz, const LossCut& cut)
{
    const float c = dx * hx + dz * hz;
    const float vell = rate * (1.0f - ecc) / std::max(1e-4f, 1.0f - ecc * c);
    return std::max(vell, cut.backMps) - cut.lossMps;
}

float PersistenceLimit(int fm, float mxDead, float wind10Mps)
{
    if (fm == 1 || fm == 3)
        return std::max(GrassPersistenceLimit(wind10Mps), mxDead + 0.05f);
    return mxDead + 0.08f; // (FuelMoisture.hpp kLitterPersistenceMargin)
}

bool DormantRetryDue(std::int32_t i, std::int32_t j, long long step, float stepSec, float retrySec)
{
    const long long every = std::max(1L, std::lround(retrySec / std::max(stepSec, 1e-3f)));
    const std::uint32_t h =
        (static_cast<std::uint32_t>(i) * 73856093u ^ static_cast<std::uint32_t>(j) * 19349663u) * 2654435761u;
    return (step + static_cast<long long>(h >> 8)) % every == 0;
}

float DormantLimitSec(int fm)
{
    if (fm == 1 || fm == 3)
        return 3.0f * 3600.0f;
    if (fm >= 11)
        return 24.0f * 3600.0f;
    return 12.0f * 3600.0f;
}

float LengthToBreadth(float wind10Mps, bool grass)
{
    // U the 10 m open wind in km/h. Forest and shrub: Forestry Canada Fire
    // Danger Group (1992), ST-X-3 eq. 79, fitted to Alexander's (1985) data
    // (5.0 at 40 km/h; Rothermel's 1991 midflame form gave 3.2 there). Grass:
    // ST-X-3 eq. 80 as corrected by Wotton, Alexander and Taylor (2009,
    // GLC-X-10), 1.1 U^0.464 from 1 km/h (6.06 at 40 km/h); both confirmed in
    // the Canadian Forest Service's cffdrs package (the fire science consult).
    const float u = std::max(0.0f, wind10Mps) * 3.6f;
    if (grass)
        return u < 1.0f ? 1.0f : std::min(kGrassMaxLB, 1.1f * std::pow(u, 0.464f));
    return 1.0f + 8.729f * std::pow(1.0f - std::exp(-0.030f * u), 2.155f);
}

HeadFire SolveHead(const SurfaceFire& s, float windX, float windZ, float slopeX, float slopeZ, float waf, bool grass)
{
    HeadFire h;
    if (!s.burns)
        return h;
    const float ratioE = std::pow(s.beta / s.betaOp, -s.windE);
    const float u = std::sqrt(windX * windX + windZ * windZ);
    const float uFt = u * kMpsToFtMin;
    const float phiW = uFt > 0.0f ? s.windC * std::pow(uFt, s.windB) * ratioE : 0.0f;
    const float g = std::sqrt(slopeX * slopeX + slopeZ * slopeZ);
    const float phiS = s.slopeK * g * g;
    // Wind and slope as vectors (BEHAVE).
    float vx = (u > 1e-4f ? phiW * windX / u : 0.0f) + (g > 1e-5f ? phiS * slopeX / g : 0.0f);
    float vz = (u > 1e-4f ? phiW * windZ / u : 0.0f) + (g > 1e-5f ? phiS * slopeZ / g : 0.0f);
    float phiE = std::sqrt(vx * vx + vz * vz);
    if (phiE > 1e-6f)
    {
        h.dirX = vx / phiE;
        h.dirZ = vz / phiE;
    }
    // Effective wind speed, capped by Rothermel's wind limit (0.9 IR, ft/min).
    float ueFt = phiE > 0.0f ? std::pow(phiE / (s.windC * ratioE), 1.0f / s.windB) : 0.0f;
    const float limit = 0.9f * s.irBtu;
    if (ueFt > limit)
    {
        ueFt = limit;
        phiE = s.windC * std::pow(ueFt, s.windB) * ratioE;
    }
    const float headFtMin = s.r0Ftmin * (1.0f + phiE);
    h.rateMps = headFtMin * kFtMinToMps;
    if (grass)
        h.rateMps = std::min(h.rateMps, kGrassMaxRateMps);
    // The effective (wind and slope) midflame wind, back to the 10 m wind.
    h.lengthToBreadth = LengthToBreadth(ueFt / kMpsToFtMin / std::max(waf, 0.05f), grass);
    const float lb = h.lengthToBreadth;
    h.eccentricity = lb > 1.0f ? std::sqrt(lb * lb - 1.0f) / lb : 0.0f;
    h.intensityKwM = IntensityAt(s, h.rateMps);
    h.flameM = FlameLengthM(h.intensityKwM);
    return h;
}

float RateToward(const HeadFire& h, float dirX, float dirZ)
{
    // Elliptical front with the ignition at the rear focus.
    const float c = dirX * h.dirX + dirZ * h.dirZ;
    const float e = h.eccentricity;
    return h.rateMps * (1.0f - e) / std::max(1e-4f, 1.0f - e * c);
}

float IntensityAt(const SurfaceFire& s, float rateMps)
{
    // Byram intensity = reaction intensity x flame depth = IR x R x t_r (Btu/ft/s).
    const float rFtMin = rateMps / kFtMinToMps;
    const float ib = s.irBtu * rFtMin * (s.residenceSec / 60.0f) / 60.0f;
    return ib * kBtuFtSToKwM;
}

float FlameLengthM(float intensityKwM)
{
    // Byram (1959): L = 0.0775 I^0.46 (m, kW/m).
    return intensityKwM > 0.0f ? 0.0775f * std::pow(intensityKwM, 0.46f) : 0.0f;
}

float TorchingIntensityKwM(float canopyBaseM, float foliarMoisture)
{
    // Van Wagner (1977): I0 = (0.010 CBH (460 + 25.9 FMC))^1.5, FMC in percent.
    const float v = 0.010f * canopyBaseM * (460.0f + 25.9f * foliarMoisture * 100.0f);
    return std::pow(std::max(0.0f, v), 1.5f);
}

float CrownCriticalMps(float canopyBulkKgM3)
{
    // Van Wagner (1977): R0 = 3 / CBD m/min.
    return 3.0f / std::max(canopyBulkKgM3, 0.01f) / 60.0f;
}

float CruzActiveCrownMps(float wind10Mps, float canopyBulkKgM3, float m1h)
{
    const float u10Kmh = std::max(wind10Mps, 0.0f) * 3.6f;
    const float effm = std::clamp(m1h, 0.0f, 0.6f) * 100.0f;
    return 11.02f * std::pow(u10Kmh, 0.90f) * std::pow(std::max(canopyBulkKgM3, 0.01f), 0.19f) *
           std::exp(-0.17f * effm) / 60.0f;
}

float CrownBaseM(float baseM, float treeHeightM, bool juniper)
{
    if (juniper)
        return kJuniperBaseM;
    return treeHeightM > 0.0f ? std::min(baseM, kStandBaseShare * treeHeightM) : baseM;
}

float FlameTiltRad(float windMps, float flameM)
{
    const float u = std::max(windMps, 0.0f);
    return std::min(kFlameTiltMax, std::atan(kFlameTiltK * u / std::sqrt(9.81f * std::max(flameM, 0.05f))));
}

float TorchEnvelope(float t)
{
    return TorchEnvelopeOver(t, kTorchSec);
}

float TorchEnvelopeOver(float t, float torchSec)
{
    const float a = t - kTorchDelaySec;
    if (a <= 0.0f || a >= torchSec)
        return 0.0f;
    auto smooth = [](float x)
    {
        x = std::clamp(x, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    };
    return smooth(a / kTorchRiseSec) * smooth((torchSec - a) / kTorchFallSec);
}

float TorchRatio(int treesTorching)
{
    return std::min(kTorchRatioMax, kTorchRatio * std::pow(static_cast<float>(std::max(treesTorching, 1)), 0.4f));
}

float BuildUp(float ageSec, float perMin)
{
    if (perMin <= 0.0f)
        return 1.0f;
    return 1.0f - std::exp(-perMin / 60.0f * std::max(ageSec, 0.0f));
}

float BuildUpRun(float age0Sec, float elapsedSec, float perMin)
{
    const float e = std::max(elapsedSec, 0.0f);
    if (perMin <= 0.0f)
        return e;
    // The integral of 1 - exp(-k (age0 + t)) over t from 0 to e.
    const float k = perMin / 60.0f;
    return e - std::exp(-k * std::max(age0Sec, 0.0f)) * (1.0f - std::exp(-k * e)) / k;
}

float LineStartShare(float widthM)
{
    if (widthM >= kMatureLineM)
        return 1.0f;
    if (widthM <= 0.0f)
        return 0.0f;
    // Cheney and Gould's (1995) head-width law up to kLineLawM, then straight
    // up to the full rate at kMatureLineM.
    if (widthM <= kLineLawM)
        return std::exp(-kLineWidthK / widthM);
    const float at = std::exp(-kLineWidthK / kLineLawM);
    return at + (1.0f - at) * (widthM - kLineLawM) / (kMatureLineM - kLineLawM);
}

float LineStartAge(float widthM, float perMin)
{
    const float s = LineStartShare(widthM);
    if (s >= 1.0f)
        return kMatureAgeSec;
    if (perMin <= 0.0f || s <= 0.0f)
        return 0.0f;
    // BuildUp's inverse: 1 - exp(-a t) = s.
    return -std::log(1.0f - s) * 60.0f / perMin;
}

float AlbiniTorchSpotMaxM(float treeM, float wind10Mps)
{
    // Albini (1979), "Spot fire distance from burning trees: a predictive
    // model", USDA FS GTR INT-56, in BehavePlus's form (Spot module,
    // torching trees), US units. One tree torching (n = 1).
    if (treeM <= 0.0f || wind10Mps <= 0.0f)
        return 0.0f;
    const float htFt = treeM / 0.3048f;
    // The tree's diameter at breast height from its height: open-grown
    // conifers of 8 to 15 m stand about 2.2 cm of DBH a metre of height (our
    // allometry, a judgement: the game knows only the shape's height).
    const float dbhIn = std::max(2.2f * treeM / 2.54f, 2.0f);
    // Steady flame height (ft) and duration of a torching tree: Albini's
    // coefficients for pines (ponderosa and lodgepole: 12.9, 0.453; 12.6,
    // -0.256; the islands' conifers are mostly pines).
    const float zf = 12.9f * std::pow(dbhIn, 0.453f);
    const float tf = 12.6f * std::pow(dbhIn, -0.256f);
    // The firebrand's lofted height (ft), by the tree's height over the flame's.
    const float ratio = htFt / zf;
    float a = 4.70f, b = 0.0f;
    if (ratio >= 1.0f)
    {
        a = 4.24f;
        b = 0.332f;
    }
    else if (ratio >= 0.5f)
    {
        a = 3.64f;
        b = 0.391f;
    }
    else if (tf < 3.5f)
    {
        // (a tree under half its flame's height: by the flame's duration,
        // as BehavePlus's spot.cpp selects it)
        a = 2.78f;
        b = 0.418f;
    }
    const float z = a * std::pow(tf, b) * zf + 0.5f * htFt;
    // Its drift down a logarithmic wind profile over flat ground: the
    // downwind cover (open: half its height; the torching tree's height
    // standing for the stand's) and the 20 ft wind (the 10 m wind / 1.15).
    const float hc = 0.5f * htFt;
    if (z <= hc)
        return 0.0f;
    const float u20Mph = wind10Mps / 1.15f * kMpsToMph;
    const float zr = z / hc;
    const float miles = 0.000718f * u20Mph * std::sqrt(hc) * (0.362f + 0.5f * std::sqrt(zr) * std::log(zr));
    return std::max(0.0f, miles * 1609.344f);
}

namespace
{
float TorchBrandWindShare(float wind10Mps)
{
    return std::clamp((wind10Mps - kTorchBrandWindLowMps) / (kTorchBrandWindHighMps - kTorchBrandWindLowMps), 0.0f,
                      1.0f);
}
} // namespace

float TorchBrandCount(float wind10Mps, float crownFlameM)
{
    const float n = kTorchBrandsLow + (kTorchBrandsHigh - kTorchBrandsLow) * TorchBrandWindShare(wind10Mps);
    const float r = std::max(crownFlameM, 0.0f) / kTorchBrandRefM;
    return n * std::clamp(r * r, kTorchBrandScaleMin, kTorchBrandScaleMax);
}

float TorchBrandMedianM(float wind10Mps)
{
    return kTorchBrandMedianLowM + (kTorchBrandMedianHighM - kTorchBrandMedianLowM) * TorchBrandWindShare(wind10Mps);
}

float TorchBrandSigma(float wind10Mps)
{
    return kTorchBrandSigmaLow + (kTorchBrandSigmaHigh - kTorchBrandSigmaLow) * TorchBrandWindShare(wind10Mps);
}

float SpotDistanceM(float capM, float u1, float u2)
{
    if (capM <= 0.0f)
        return 0.0f;
    // Box-Muller: a standard normal from two uniforms.
    const float n = std::sqrt(-2.0f * std::log(std::clamp(u1, 1e-6f, 1.0f))) * std::cos(6.2831853f * u2);
    return std::min(capM, kSpotMedianShare * capM * std::exp(kSpotLogSigma * n));
}

namespace
{
// Where along the front's way across a cell (0 at the edge it came in by, 1
// at the far one) the point (ox, oz) off its centre lies.
float AlongFront(float crossSec, float frontX, float frontZ, float ox, float oz, float cellM)
{
    return crossSec > 0.0f ? std::clamp((ox * frontX + oz * frontZ) / cellM + 0.5f, 0.0f, 1.0f) : 0.0f;
}

std::uint32_t HashU(std::uint32_t h)
{
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}

// 0..1 from a lattice point and a salt.
float Lattice01(std::int32_t i, std::int32_t j, std::uint32_t salt)
{
    const std::uint32_t h =
        HashU(static_cast<std::uint32_t>(i) * 0x8da6b343u ^ static_cast<std::uint32_t>(j) * 0xd8163841u ^ salt);
    return static_cast<float>(h >> 8) / 16777216.0f;
}

// Smooth value noise (-1..1) at (x, z) in lattice units.
float ValueNoise(float x, float z, std::uint32_t salt)
{
    const float fx = std::floor(x), fz = std::floor(z);
    const std::int32_t i = static_cast<std::int32_t>(fx), j = static_cast<std::int32_t>(fz);
    float u = x - fx, w = z - fz;
    u = u * u * (3.0f - 2.0f * u);
    w = w * w * (3.0f - 2.0f * w);
    const float a = Lattice01(i, j, salt), b = Lattice01(i + 1, j, salt);
    const float c = Lattice01(i, j + 1, salt), d = Lattice01(i + 1, j + 1, salt);
    return 2.0f * ((a + (b - a) * u) * (1.0f - w) + (c + (d - c) * u) * w) - 1.0f;
}

// Two smooth value noises (-1..1) at once from one hash a lattice point
// (its high and low 16 bits): half the hashing of two ValueNoise calls.
void ValueNoise2(float x, float z, std::uint32_t salt, float& n0, float& n1)
{
    const float fx = std::floor(x), fz = std::floor(z);
    const std::int32_t i = static_cast<std::int32_t>(fx), j = static_cast<std::int32_t>(fz);
    float u = x - fx, w = z - fz;
    u = u * u * (3.0f - 2.0f * u);
    w = w * w * (3.0f - 2.0f * w);
    auto h = [salt](std::int32_t a, std::int32_t b)
    { return HashU(static_cast<std::uint32_t>(a) * 0x8da6b343u ^ static_cast<std::uint32_t>(b) * 0xd8163841u ^ salt); };
    const std::uint32_t ha = h(i, j), hb = h(i + 1, j), hc = h(i, j + 1), hd = h(i + 1, j + 1);
    auto mix = [u, w](float a, float b, float c, float dd)
    { return 2.0f * ((a + (b - a) * u) * (1.0f - w) + (c + (dd - c) * u) * w) - 1.0f; };
    constexpr float k = 1.0f / 65535.0f;
    n0 = mix((ha >> 16) * k, (hb >> 16) * k, (hc >> 16) * k, (hd >> 16) * k);
    n1 = mix((ha & 0xffffu) * k, (hb & 0xffffu) * k, (hc & 0xffffu) * k, (hd & 0xffffu) * k);
}
} // namespace

float Gauge(float px, float pz, float rate, float hx, float hz, float ecc, const LossCut* cut)
{
    if (rate <= 1e-6f)
        return 1e9f;
    const float r = std::sqrt(px * px + pz * pz);
    if (cut && cut->On())
    {
        // (Params::heat, physics step 6) the ray speed toward p, the backing
        // floor's and less the loss
        if (r < 1e-6f)
            return 0.0f;
        const float v = RaySpeed(rate, hx, hz, ecc, px / r, pz / r, *cut);
        return v > 1e-6f ? std::min(r / v, kNeverSec) : kNeverSec;
    }
    return (r - ecc * (px * hx + pz * hz)) / (rate * (1.0f - ecc));
}

float GaugeNormal(float px, float pz, float rate, float hx, float hz, float ecc, const LossCut& cut, float& nx,
                  float& nz)
{
    nx = hx;
    nz = hz;
    const float r = std::sqrt(px * px + pz * pz);
    if (r < 1e-3f)
        return std::max(RaySpeed(rate, hx, hz, ecc, hx, hz, cut), 0.0f);
    const float ux = px / r, uz = pz / r;
    // theta from the head: p^ = cos h + sin h_perp, h_perp = (-hz, hx)
    const float c = ux * hx + uz * hz, sn = ux * -hz + uz * hx;
    const float den = std::max(1e-4f, 1.0f - ecc * c);
    const float vell = rate * (1.0f - ecc) / den;
    float v = 0.0f, dv = 0.0f; // V(theta) and dV/dtheta
    if (vell >= cut.backMps)
    {
        v = vell - cut.lossMps;
        dv = -vell * ecc * sn / den;
    }
    else
        v = cut.backMps - cut.lossMps;
    if (v <= 1e-6f)
        return 0.0f;
    // grad g = r^ / V - (V' / V^2) theta^, theta^ = -sin h + cos h_perp
    const float tx = -sn * hx + c * -hz, tz = -sn * hz + c * hx;
    const float gx = ux / v - dv / (v * v) * tx, gz = uz / v - dv / (v * v) * tz;
    const float gl = std::sqrt(gx * gx + gz * gz);
    if (gl < 1e-9f)
        return v;
    nx = gx / gl;
    nz = gz / gl;
    return 1.0f / gl;
}

float SegmentGauge(float wx, float wz, float ux, float uz, float halfM, float rate, float hx, float hz, float ecc,
                   float* qx, float* qz, const LossCut* cut)
{
    if (cut && cut->On() && halfM > 0.0f)
    {
        // (Params::heat, physics step 6) the shrunk wavelet has no closed
        // form: the least of the ellipse's closed-form point, the foot of the
        // perpendicular (the backing floor's circle's) and the point between
        const float along = wx * ux + wz * uz;
        const float px = wx - along * ux, pz = wz - along * uz;
        const float perp = std::sqrt(px * px + pz * pz);
        const float k = ecc * (ux * hx + uz * hz);
        const float se = std::clamp(along - k * perp / std::sqrt(std::max(1.0f - k * k, 1e-6f)), -halfM, halfM);
        const float sc = std::clamp(along, -halfM, halfM);
        float best = kNeverSec, bs = se;
        for (float s : {se, sc, 0.5f * (se + sc)})
        {
            const float g = Gauge(wx - s * ux, wz - s * uz, rate, hx, hz, ecc, cut);
            if (g < best)
            {
                best = g;
                bs = s;
            }
        }
        if (qx)
            *qx = bs * ux;
        if (qz)
            *qz = bs * uz;
        return best;
    }
    float s = 0.0f;
    if (halfM > 0.0f)
    {
        // The nearest point in travel time: along the segment where the ray
        // to the point leaves it at the angle whose cosine is e (u.h)
        // (the minimum of |w - s u| - e (w - s u).h, a convex function of s).
        const float along = wx * ux + wz * uz;
        const float px = wx - along * ux, pz = wz - along * uz;
        const float perp = std::sqrt(px * px + pz * pz);
        const float k = ecc * (ux * hx + uz * hz);
        s = std::clamp(along - k * perp / std::sqrt(std::max(1.0f - k * k, 1e-6f)), -halfM, halfM);
    }
    if (qx)
        *qx = s * ux;
    if (qz)
        *qz = s * uz;
    return Gauge(wx - s * ux, wz - s * uz, rate, hx, hz, ecc, cut);
}

float AnchorGauge(const Anchor& a, float wx, float wz, float rate, float hx, float hz, float ecc, float* qx, float* qz,
                  const LossCut* cut)
{
    float sx = 0.0f, sz = 0.0f;
    float g = 0.0f;
    if (a.radiusM > 0.0f)
    {
        // An area: inside it, now; else the soonest of its widest chord
        // square to the head and its foremost and hindmost points (the front
        // of a disc in a narrow ellipse is those three's, near enough).
        if (wx * wx + wz * wz <= a.radiusM * a.radiusM)
            g = 0.0f;
        else
        {
            g = SegmentGauge(wx, wz, -hz, hx, a.radiusM, rate, hx, hz, ecc, &sx, &sz, cut);
            for (float k : {1.0f, -1.0f})
            {
                const float fx = k * a.radiusM * hx, fz = k * a.radiusM * hz;
                const float gf = Gauge(wx - fx, wz - fz, rate, hx, hz, ecc, cut);
                if (gf < g)
                {
                    g = gf;
                    sx = fx;
                    sz = fz;
                }
            }
            if (cut && cut->On())
            {
                // (the backing floor's circle: the disc's point toward it)
                const float wl = std::sqrt(wx * wx + wz * wz);
                const float fx = a.radiusM * wx / wl, fz = a.radiusM * wz / wl;
                const float gf = Gauge(wx - fx, wz - fz, rate, hx, hz, ecc, cut);
                if (gf < g)
                {
                    g = gf;
                    sx = fx;
                    sz = fz;
                }
            }
        }
    }
    else
        g = SegmentGauge(wx, wz, a.ux, a.uz, a.halfM, rate, hx, hz, ecc, &sx, &sz, cut);
    if (qx)
        *qx = sx;
    if (qz)
        *qz = sz;
    return g;
}

float FrontSpeed(float rate, float hx, float hz, float ecc, float nx, float nz, const LossCut* cut)
{
    if (cut && cut->On())
    {
        // (Params::heat, physics step 6) the support of the ray speeds,
        // max over theta of max(0, V(theta)) cos(theta - phi): 24 directions,
        // then a golden section round the best
        auto f = [&](float th)
        {
            const float dx = std::cos(th), dz = std::sin(th);
            return std::max(RaySpeed(rate, hx, hz, ecc, dx, dz, *cut), 0.0f) * (dx * nx + dz * nz);
        };
        constexpr int kN = 24;
        constexpr float kStep = 6.2831853f / kN;
        const float phi = std::atan2(nz, nx);
        float bestT = phi, best = f(phi);
        for (int k = 1; k < kN; ++k)
        {
            const float th = phi + kStep * static_cast<float>(k);
            const float v = f(th);
            if (v > best)
            {
                best = v;
                bestT = th;
            }
        }
        float lo = bestT - kStep, hi = bestT + kStep;
        constexpr float kG = 0.618034f;
        float a = hi - kG * (hi - lo), b = lo + kG * (hi - lo);
        float fa = f(a), fb = f(b);
        for (int it = 0; it < 12; ++it)
        {
            if (fa < fb)
            {
                lo = a;
                a = b;
                fa = fb;
                b = lo + kG * (hi - lo);
                fb = f(b);
            }
            else
            {
                hi = b;
                b = a;
                fb = fa;
                a = hi - kG * (hi - lo);
                fa = f(a);
            }
        }
        return std::max(best, std::max(fa, fb));
    }
    // The support function of the rear-focus ellipse (semi-major R / (1 + e)
    // about a centre e of it ahead of the focus).
    const float c = std::clamp(nx * hx + nz * hz, -1.0f, 1.0f);
    return rate / (1.0f + ecc) * (ecc * c + std::sqrt(c * c + (1.0f - ecc * ecc) * (1.0f - c * c)));
}

float BuildUpTime(float age0Sec, float runSec, float perMin)
{
    if (runSec <= 0.0f)
        return 0.0f;
    if (perMin <= 0.0f || age0Sec >= kMatureAgeSec)
        return runSec;
    const float k = perMin / 60.0f;
    const float a0 = std::max(age0Sec, 0.0f);
    // Newton on BuildUpRun(a0, t) = run from above (it is convex in t).
    float t = std::max(runSec, std::sqrt(2.0f * runSec / k)) + runSec;
    for (int it = 0; it < 12; ++it)
    {
        const float f = BuildUpRun(a0, t, perMin) - runSec;
        const float d = std::max(BuildUp(a0 + t, perMin), 1e-4f);
        const float nt = std::max(0.0f, t - f / d);
        if (std::fabs(nt - t) < 1e-3f)
            return nt;
        t = nt;
    }
    return t;
}

float SquareEntryGauge(const Anchor& src, float cx, float cz, float qx, float qz, float half, float rate, float hx,
                       float hz, float ecc, float& ex, float& ez, const LossCut* cut)
{
    // The source's point nearest the centre, off the centre.
    const float px = src.cx + qx - cx, pz = src.cz + qz - cz;
    if (std::fabs(px) <= half && std::fabs(pz) <= half)
    {
        ex = px;
        ez = pz;
        return 0.0f;
    }
    float best = 1e30f;
    // Its corners from the whole source (a straight front's soonest).
    for (int k = 0; k < 4; ++k)
    {
        const float kx = k & 1 ? half : -half, kz = k & 2 ? half : -half;
        const float g = AnchorGauge(src, cx + kx - src.cx, cz + kz - src.cz, rate, hx, hz, ecc, nullptr, nullptr, cut);
        if (g < best)
        {
            best = g;
            ex = kx;
            ez = kz;
        }
    }
    // Its edges from that point: the gauge to a point on an edge is the
    // gauge from the edge to the point with the head reversed, whose minimum
    // along the edge has the closed form.
    for (int k = 0; k < 4; ++k)
    {
        const bool alongZ = k < 2;
        const float ecx = alongZ ? (k == 0 ? half : -half) : 0.0f, ecz = alongZ ? 0.0f : (k == 2 ? half : -half);
        const float eux = alongZ ? 0.0f : 1.0f, euz = alongZ ? 1.0f : 0.0f;
        float sx = 0.0f, sz = 0.0f;
        const float g = SegmentGauge(px - ecx, pz - ecz, eux, euz, half, rate, -hx, -hz, ecc, &sx, &sz, cut);
        if (g < best)
        {
            best = g;
            ex = ecx + sx;
            ez = ecz + sz;
        }
    }
    return best;
}

float FrontRadiusM(float px, float pz, float hx, float hz, float ecc)
{
    // The level set of the gauge: its curvature is t.H.t / |grad| with the
    // Hessian of |p| (the linear part has none): (1 - (t.p^)^2) / (|p| |p^ - e h|).
    const float r = std::sqrt(px * px + pz * pz);
    if (r < 1e-3f)
        return 0.0f;
    const float ux = px / r, uz = pz / r;
    const float gx = ux - ecc * hx, gz = uz - ecc * hz;
    const float gl = std::sqrt(gx * gx + gz * gz);
    if (gl < 1e-6f)
        return 1e9f;
    const float tp = (-gz * ux + gx * uz) / gl;
    const float k = (1.0f - tp * tp) / (r * gl);
    return k > 1e-9f ? 1.0f / k : 1e9f;
}

Anchor FrontPiece(const Anchor& old, float qx, float qz, float px, float pz, float nx, float nz, float hx, float hz,
                  float ecc, float t, float age, float maxHalf)
{
    Anchor a;
    a.cx = px;
    a.cz = pz;
    a.t = t;
    a.age = age;
    a.radiusM = 0.0f;
    const float s = qx * old.ux + qz * old.uz; // the nearest point's place along old
    const float spanLo = std::min(old.spanLo, -old.halfM), spanHi = std::max(old.spanHi, old.halfM);
    if (old.halfM > 0.0f && s >= spanLo - 1e-3f && s <= spanHi + 1e-3f)
    {
        // Inside old's straight front the front is old carried on: the piece
        // lies along it, over that front's span within maxHalf of the point
        // (the span carried with it).
        const float lo = std::max(-maxHalf, spanLo - s), hi = std::min(maxHalf, spanHi - s);
        const float mid = 0.5f * (lo + hi);
        a.ux = old.ux;
        a.uz = old.uz;
        a.cx += old.ux * mid;
        a.cz += old.uz * mid;
        a.halfM = std::max(0.0f, 0.5f * (hi - lo));
        a.spanLo = spanLo - s - mid;
        a.spanHi = spanHi - s - mid;
        return a;
    }
    // Else the front is the ellipse from that point: square to its normal,
    // as wide as its curvature allows.
    const float nl = std::sqrt(nx * nx + nz * nz);
    a.ux = nl > 1e-6f ? -nz / nl : 1.0f;
    a.uz = nl > 1e-6f ? nx / nl : 0.0f;
    const float rho = FrontRadiusM(px - (old.cx + qx), pz - (old.cz + qz), hx, hz, ecc);
    a.halfM = nl > 1e-6f ? std::min(maxHalf, std::sqrt(2.0f * kAnchorBulgeM * rho)) : 0.0f;
    a.spanLo = -a.halfM;
    a.spanHi = a.halfM;
    return a;
}

void EdgeWarp(float x, float z, float& wx, float& wz)
{
    // (one octave: the char's finer raggedness is the ground shader's own warp)
    const float a = 1.0f / kEdgeNoiseCellM;
    float x0 = 0.0f, z0 = 0.0f;
    ValueNoise2(x * a, z * a, 0x1234567u, x0, z0);
    wx = kEdgeNoiseM * x0;
    wz = kEdgeNoiseM * z0;
}

float WindWanderRad(double t, std::uint32_t seed, float sigmaDeg)
{
    if (sigmaDeg <= 0.0f)
        return 0.0f;
    // Three swings of equal share: each sine's standard deviation is its
    // amplitude over the root of two.
    const float amp = sigmaDeg * 0.0174532925f * std::sqrt(2.0f / 3.0f);
    float turn = 0.0f;
    for (int k = 0; k < 3; ++k)
    {
        const float phase =
            6.2831853f * static_cast<float>(HashU(seed * 2654435761u + 977u * (k + 1)) >> 8) / 16777216.0f;
        turn += amp * static_cast<float>(std::sin(6.283185307179586 * t / kWanderPeriodsSec[k] + phase));
    }
    return turn;
}

float FuelNoiseFactor(std::int32_t i, std::int32_t j, std::uint32_t seed, float scale)
{
    if (scale <= 0.0f)
        return 1.0f;
    const float smooth = ValueNoise(static_cast<float>(i) / kFuelNoiseCells, static_cast<float>(j) / kFuelNoiseCells,
                                    seed ^ 0x51ed270bu);
    const float own = 2.0f * Lattice01(i, j, seed ^ 0x2b8f1a3du) - 1.0f;
    return std::exp(scale * (0.22f * smooth + 0.12f * own));
}

float RoadEmberRate(float intensityKwM, float wind10Mps, float gapEffM, float reachM, float pIgnite)
{
    if (wind10Mps < kRoadEmberMinWindMps || intensityKwM <= 0.0f)
        return 0.0f;
    return kRoadEmberK * (intensityKwM / 2000.0f) * std::pow(wind10Mps / 11.0f, 1.5f) *
           std::exp(-std::max(gapEffM - reachM, 0.0f) / kRoadEmberDecayM) * std::max(pIgnite, 0.0f);
}

GapFlux GapFluxAt(const GapFlame& f, float distM, float recvYM, float wallAtM, float wallTopM)
{
    GapFlux out;
    const float len = f.flameM;
    if (len < 0.05f || distM < 0.0f)
        return out;
    const bool wall = wallAtM >= 0.0f && wallTopM > 0.0f;
    const float st = std::sin(f.tiltRad), ct = std::cos(f.tiltRad);
    // The flame's run across the gap per metre of its length (leaned only by
    // the wind's share across), its body's reach and the forward bursts'.
    const float s = st * std::clamp(f.lean, 0.0f, 1.0f);
    const float body = len * s, reach = body + 0.4f * len;
    // Contact on ground fuel x metres past the foot of a flame len long:
    // full under its leaning body, falling to the tip's at its reach's end.
    auto groundContact = [s](float l, float x)
    {
        const float b = l * s, r = b + 0.4f * l;
        if (l <= 0.05f || x > r)
            return 0.0f;
        if (x <= b)
            return kGapContactKwM2;
        return kGapContactKwM2 + (kGapTipContactKwM2 - kGapContactKwM2) * (x - b) / std::max(0.4f * l, 1e-3f);
    };
    if (wall && recvYM < wallTopM)
    {
        // In the wall's shadow: no radiation below its top. Ground fuel
        // behind it takes contact only from a flame that reaches the wall
        // and clears its top: the length left above the top laps over and
        // lies down past it (a 2.5 m head over a 1 m wall; not a grass
        // head's over 2 m, nor a flank's).
        const float above = ct > 1e-3f ? len - wallTopM / ct : 0.0f;
        if (recvYM <= 2.0f * kGapRecvYM && wallAtM <= reach && distM >= wallAtM)
            out.qContact = groundContact(above, distM - wallAtM);
        out.pilot = out.qContact > 0.0f;
        return out;
    }
    if (!wall && recvYM <= 2.0f * kGapRecvYM)
        out.qContact = groundContact(len, distM);
    else if (ct > 1e-3f && (!wall || (body >= wallAtM && len * ct > wallTopM)))
    {
        // Above the ground (or the wall's top, once the flame clears it): in
        // the leaning flame where its axis stands at the receiver's height,
        // its strip's depth behind its leading surface.
        const float l = recvYM / ct;
        const float lead = l * s;
        if (l <= len && distM <= lead && distM >= lead - std::max(f.depthM, 0.3f))
            out.qContact = kGapContactKwM2 * std::clamp(2.0f * (1.0f - l / len), 0.0f, 1.0f);
    }
    out.pilot = out.qContact > 0.0f || (!wall && distM <= kGapPilotM);
    // Radiation: the flame as a panel, in a frame across the gap (x toward
    // the receiver, y up, z along the edge), its strip behind its leading
    // edge; past a wall only its part above the top.
    const float baseY = wall ? wallTopM : 0.0f;
    const float above = wall ? len - wallTopM / std::max(ct, 1e-3f) : len;
    if (above > 0.05f)
    {
        HeatSource src;
        src.id = 1;
        src.kind = HeatSourceKind::Panel;
        src.x = -0.5f * f.depthM + (wall ? wallTopM * s / std::max(ct, 1e-3f) : 0.0f);
        src.y = baseY;
        src.z = 0.0f;
        src.axisX = st * f.lean;
        src.axisY = ct;
        src.axisZ = st * f.leanAlong;
        src.widthM = f.widthM;
        src.flameM = above;
        src.depthM = f.depthM;
        src.faceX = 1.0f;
        src.faceZ = 0.0f;
        src.emissiveKwM2 = f.emissiveKwM2;
        HeatReceiver r;
        r.x = distM;
        r.y = recvYM;
        r.z = 0.0f;
        r.nx = -1.0f;
        r.bottomM = std::max(recvYM - kGapRecvYM, 0.0f);
        r.topM = recvYM + kGapRecvYM;
        r.sizeM = 0.5f;
        out.qRad = HeatSourceRadiation(src, r);
    }
    return out;
}

float GapEmberTableP(float intensityKwM)
{
    const float m = std::max(intensityKwM, 0.0f) * 1e-3f; // MW/m
    if (m <= 1.0f)
        return 0.05f * m;
    if (m <= 5.0f)
        return 0.05f + 0.05f * (m - 1.0f);
    if (m <= 10.0f)
        return 0.25f + 0.07f * (m - 5.0f);
    if (m <= 20.0f)
        return 0.6f + 0.03f * (m - 10.0f);
    return 0.9f;
}

float GapEmberPer100(float intensityKwM, float m1h, bool treesUpwind, float gapAlongWindM, float cosHead)
{
    if (cosHead < kGapEmberHeadCos)
        return 0.0f;
    float p = GapEmberTableP(intensityKwM);
    p *= std::pow(0.5f, std::max(m1h - kGapEmberDryM, 0.0f) / kGapEmberHalvingM);
    if (treesUpwind)
        p *= 3.0f;
    p *= std::min(std::exp(-(gapAlongWindM - kGapEmberRefM) / kRoadEmberDecayM), kGapEmberWidthMax);
    return std::min(p, kGapEmberMaxP);
}

bool BareAt(const BurningView& v, float ox, float oz)
{
    // (physics step 8) beyond a wall across its square, seen from its centre
    for (int k = 0; k < v.walls; ++k)
    {
        const float ex = v.wallBX[k] - v.wallAX[k], ez = v.wallBZ[k] - v.wallAZ[k];
        const float den = ox * ez - oz * ex;
        if (std::fabs(den) < 1e-9f)
            continue;
        const float t = (v.wallAX[k] * ez - v.wallAZ[k] * ex) / den;
        const float u = (v.wallAX[k] * oz - v.wallAZ[k] * ox) / den;
        if (t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f)
            return true;
    }
    if (v.roadHalf <= 0.0f)
        return false;
    // Its signed distance from the centre line, positive on the cell's side.
    const float s = ((ox - v.roadX) * v.roadDZ - (oz - v.roadZ) * v.roadDX) * v.roadSide;
    return s < v.roadHalf;
}

namespace
{
// The front's age at the point (px, pz) off the cell's centre (warped or not).
float AgeAtPoint(const BurningView& v, float px, float pz, float cellM, float* speedMps);
} // namespace

float FrontAgeAt(const BurningView& v, float ox, float oz, float cellM, float* speedMps)
{
    if (speedMps)
        *speedMps = std::max(v.rateMps, 0.004f);
    if (BareAt(v, ox, oz))
        return -1e9f;
    if (!v.exact && !v.grid && !v.planar)
        return v.age - AlongFront(v.crossSec, v.frontX, v.frontZ, ox, oz, cellM) * v.crossSec;
    float wx = 0.0f, wz = 0.0f;
    EdgeWarp(v.x + ox, v.z + oz, wx, wz);
    return AgeAtPoint(v, ox + wx, oz + wz, cellM, speedMps);
}

float FrontAgeField(const BurningView& v, float ox, float oz, float cellM)
{
    if (!v.exact && !v.grid && !v.planar)
        return v.age - AlongFront(v.crossSec, v.frontX, v.frontZ, ox, oz, cellM) * v.crossSec;
    float wx = 0.0f, wz = 0.0f;
    EdgeWarp(v.x + ox, v.z + oz, wx, wz);
    return AgeAtPoint(v, ox + wx, oz + wz, cellM, nullptr);
}

namespace
{
// FrontDepthAt's directions, round the circle.
struct DepthDirs
{
    float x[kFrontDepthDirs], z[kFrontDepthDirs];
    DepthDirs()
    {
        for (int k = 0; k < kFrontDepthDirs; ++k)
        {
            const float ang = 6.2831853f * static_cast<float>(k) / static_cast<float>(kFrontDepthDirs);
            x[k] = std::cos(ang);
            z[k] = std::sin(ang);
        }
    }
};
const DepthDirs& Dirs()
{
    static const DepthDirs d;
    return d;
}
} // namespace

FrontDepthSupport FrontDepthSupportOf(const BurningView& v)
{
    // The burnt area now: {g < gRun}, the seed's segment or disc grown by
    // gRun times the ellipse (support FrontSpeed), about the anchor.
    FrontDepthSupport sup;
    sup.on = v.exact;
    if (!sup.on)
        return sup;
    const DepthDirs& d = Dirs();
    for (int k = 0; k < kFrontDepthDirs; ++k)
    {
        const float seed =
            v.ancRadius > 0.0f ? v.ancRadius : v.ancHalf * std::fabs(v.ancUX * d.x[k] + v.ancUZ * d.z[k]);
        sup.s[k] = v.gRun * FrontSpeed(v.gRate, v.gDirX, v.gDirZ, v.gEcc, d.x[k], d.z[k]) + seed;
    }
    return sup;
}

float FrontDepthAt(const BurningView& v, const FrontDepthSupport& sup, float ox, float oz, float ageSec, float speedMps)
{
    const float flat = std::max(ageSec, 0.0f) * std::max(speedMps, 0.0f);
    if (!sup.on || ageSec <= 0.0f)
        return flat;
    // From a point inside it the nearest edge is the least of that support
    // less the point's reach, over the directions (through the same edge
    // noise as the field).
    float wx = 0.0f, wz = 0.0f;
    EdgeWarp(v.x + ox, v.z + oz, wx, wz);
    const float px = ox + wx - v.ancX, pz = oz + wz - v.ancZ;
    const DepthDirs& d = Dirs();
    float depth = flat;
    for (int k = 0; k < kFrontDepthDirs; ++k)
        depth = std::min(depth, sup.s[k] - (px * d.x[k] + pz * d.z[k]));
    return std::max(depth, 0.0f);
}

float FrontDepthAt(const BurningView& v, float ox, float oz, float ageSec, float speedMps)
{
    return FrontDepthAt(v, FrontDepthSupportOf(v), ox, oz, ageSec, speedMps);
}

namespace
{
float AgeAtPoint(const BurningView& v, float px, float pz, float cellM, float* speedMps)
{
    // The cell's own source (its anchor, through the cell's ellipse now,
    // matched to the centre's arrival): exact near a seed (a young fire round,
    // a line two-sided), and a narrow head's true width anywhere.
    float best = -1e30f, speed = std::max(v.rateMps, 0.004f);
    if (v.exact || v.ancHalf < kNarrowSourceM || !v.grid)
    {
        const float ax = px - v.ancX, az = pz - v.ancZ;
        float qx = 0.0f, qz = 0.0f;
        Anchor a;
        a.ux = v.ancUX;
        a.uz = v.ancUZ;
        a.halfM = v.ancHalf;
        a.radiusM = v.ancRadius;
        const float g = AnchorGauge(a, ax, az, v.gRate, v.gDirX, v.gDirZ, v.gEcc, &qx, &qz);
        // (the dance fix) behind the centre the build-up's share when the
        // front passed it, ahead of it the share now (FillFront)
        const float ahead = std::max(v.gGrownAhead > 0.0f ? v.gGrownAhead : v.gGrown, 0.02f);
        const float behind = std::max(v.gGrown, 0.02f);
        const float gCentre = v.gRun - v.ageC * (v.ageC > 0.0f ? ahead : behind);
        const float grown = g > gCentre ? ahead : behind;
        best = v.ageC + (gCentre - g) / grown;
        const float rx = ax - qx, rz = az - qz, r = speedMps ? std::sqrt(rx * rx + rz * rz) : 0.0f;
        if (r > 1e-3f)
        {
            const float gx = rx / r - v.gEcc * v.gDirX, gz = rz / r - v.gEcc * v.gDirZ;
            speed = std::max(v.gRate * (1.0f - v.gEcc) / std::max(std::sqrt(gx * gx + gz * gz), 1e-4f) * grown, 0.004f);
        }
    }
    if (!v.exact)
    {
        // Elsewhere the front is the union of its sources: the arrival field
        // between the 3 x 3 centres (bilinear in the quarter of the block the
        // point lies in) where it came sooner, so the cells draw one front.
        float a = -1e30f, sp = speed;
        if (v.grid)
        {
            const float u = std::clamp(px / cellM + 1.0f, 0.0f, 2.0f);
            const float w = std::clamp(pz / cellM + 1.0f, 0.0f, 2.0f);
            const int i0 = std::min(static_cast<int>(u), 1), j0 = std::min(static_cast<int>(w), 1);
            const float fu = u - static_cast<float>(i0), fw = w - static_cast<float>(j0);
            const float a00 = v.nbAge[j0 * 3 + i0], a10 = v.nbAge[j0 * 3 + i0 + 1];
            const float a01 = v.nbAge[(j0 + 1) * 3 + i0], a11 = v.nbAge[(j0 + 1) * 3 + i0 + 1];
            a = (a00 + (a10 - a00) * fu) * (1.0f - fw) + (a01 + (a11 - a01) * fu) * fw;
            if (speedMps)
            {
                const float gx = ((a10 - a00) * (1.0f - fw) + (a11 - a01) * fw) / cellM;
                const float gz = ((a01 - a00) * (1.0f - fu) + (a11 - a10) * fu) / cellM;
                sp = std::clamp(1.0f / std::max(std::sqrt(gx * gx + gz * gz), 1e-4f), 0.004f, 10.0f);
            }
        }
        else
            a = v.ageC - (px * v.frontX + pz * v.frontZ) / std::max(v.rateMps, 0.004f);
        // (a wide source's front is straight, which the field draws exactly:
        // only a point-like one, a narrow head, joins it)
        if (a > best)
        {
            best = a;
            speed = sp;
        }
    }
    if (speedMps)
        *speedMps = speed;
    return best;
}
} // namespace

void AgeView(BurningView& v, float newAge)
{
    const float d = newAge - v.age;
    // (its run to the front: behind its centre's share, past it the share ahead)
    const float ahead = std::max(v.gGrownAhead > 0.0f ? v.gGrownAhead : v.gGrown, 0.02f);
    const float behind = std::max(v.gGrown, 0.02f);
    const float gCentre = v.gRun - v.ageC * (v.ageC > 0.0f ? ahead : behind);
    v.ageC += d;
    v.gRun = gCentre + v.ageC * (v.ageC > 0.0f ? ahead : behind);
    for (float& a : v.nbAge)
        a += d;
    v.age = newAge;
}

PartFlame SurfacePart(const BurningView& v, float ox, float oz, float cellM)
{
    PartFlame out;
    const float tr = std::max(v.residenceSec, 0.5f);
    const float a = FrontAgeAt(v, ox, oz, cellM);
    if (a <= 0.0f || a >= tr)
        return out;
    const float left = 1.0f - a / tr; // the share of this point's fuel still to burn
    const float in = std::min(1.0f, a / std::min(kAttachSec, 0.3f * tr));
    const float formed = in * in * (3.0f - 2.0f * in);
    out.heat = formed * left;
    out.length = formed * std::pow(left, 0.46f);
    return out;
}

// ---------------------------------------------------------------------------

FireGrid::FireGrid(const Params& params, FuelQuery fuel, HeightQuery height)
    : _p(params), _fuel(std::move(fuel)), _height(std::move(height)), _rng(params.seed)
{
    SetMoisture(_p.moisture);
}

FireGrid::~FireGrid()
{
    Clear();
}

void FireGrid::SetMoisture(const Moisture& m)
{
    const Moisture old = _p.moisture;
    _p.moisture = m;
    bool killed = false;
    for (int fm = 0; fm < kFuelModels; ++fm)
    {
        const bool burned = _surface[fm].burns;
        _surface[fm] = SolveSurface(fm, m);
        killed = killed || (burned && !_surface[fm].burns);
    }
    // (Bug A) A cell's cached head fire (UpdateHead) went stale only with the
    // wind, so in a fixed wind a moisture change (rain, a script's m1h) never
    // reached a cell that had cached one. Only on a real change: the same
    // moisture set again (fireSpreadSet's other names do) re-solves nothing.
    if (m.m1h != old.m1h || m.m10h != old.m10h || m.m100h != old.m100h || m.mLive != old.mLive ||
        m.foliar != old.foliar || m.mxGrass != old.mxGrass || m.curing != old.curing || m.mHerb != old.mHerb)
        _windStamp++;
    // (Bug B probe) every front cell in that model closes on its next visit
    if (killed)
        _moistureKill = true;
}

namespace
{
bool SameMoisture(const Moisture& a, const Moisture& b)
{
    return a.m1h == b.m1h && a.m10h == b.m10h && a.m100h == b.m100h && a.mLive == b.mLive && a.foliar == b.foliar &&
           a.mxGrass == b.mxGrass && a.curing == b.curing && a.mHerb == b.mHerb;
}
} // namespace

void FireGrid::SetMoistureClasses(const Moisture* m, int n)
{
    if (!m || (n != 1 && n != kMoistureClassCount))
        return;
    const bool fresh = _nCls != n;
    if (fresh)
    {
        _nCls = n;
        _clsMoist.assign(static_cast<std::size_t>(n), Moisture());
        _clsSurf.assign(static_cast<std::size_t>(n) * kFuelModels, SurfaceFire());
    }
    bool changed = fresh, killed = false;
    for (int c = 0; c < n; ++c)
    {
        Moisture& cm = _clsMoist[static_cast<std::size_t>(c)];
        if (!fresh && SameMoisture(cm, m[c]))
            continue;
        cm = m[c];
        changed = true;
        for (int fm = 0; fm < kFuelModels; ++fm)
        {
            SurfaceFire& s = _clsSurf[static_cast<std::size_t>(c * kFuelModels + fm)];
            // (the classes taking over from the one moisture: a fuel model
            // that burned under it and not in its class counts as a crossing)
            const bool burned = fresh ? _surface[fm].burns : s.burns;
            s = SolveSurface(fm, cm);
            killed = killed || (burned && !s.burns);
        }
    }
    if (changed)
        _windStamp++; // (Bug A) every cached head fire goes stale
    if (killed)
        _moistureKill = true;
}

void FireGrid::ClearMoistureClasses()
{
    if (_nCls == 0)
        return;
    _nCls = 0;
    _clsMoist.clear();
    _clsSurf.clear();
    _windStamp++;
}

void FireGrid::SetMidflameFactor(float k)
{
    k = std::clamp(k, 0.0f, 1.0f);
    if (k == _midflameK)
        return;
    _midflameK = k;
    _windStamp++;
}

void FireGrid::Clear()
{
    for (auto& kv : _tiles)
        delete kv.second;
    _tiles.clear();
    _front.clear();
    _flaming.clear();
    _offers.clear();
    _caught.clear();
    _torches.clear();
    _pending.clear();
    _queuedWaiting = 0;
    _seedFix.clear();
    _walls.clear();
    _gaps.clear();
    _gapIndex.clear();
    _gapEvents.clear();
    _holds.clear();
    _holdIndex.clear();
    _holdEvents.clear();
    _cursor = 0;
    _acc = 0.0f;
    _stats = Stats();
    _haveBounds = false;
    _moistureKill = false;
    _killStepsLeft = 0;
    _killCells = 0;
    _syncLast.clear();
    _gen++;
}

std::int32_t FireGrid::IndexOf(float v) const
{
    return static_cast<std::int32_t>(std::floor(v / _p.cellM));
}

static std::int32_t FloorDiv(std::int32_t a, std::int32_t b)
{
    return (a >= 0) ? a / b : -((-a + b - 1) / b);
}

Cell* FireGrid::CellAt(std::int32_t i, std::int32_t j, bool create)
{
    const std::int32_t ti = FloorDiv(i, kTile), tj = FloorDiv(j, kTile);
    const std::uint64_t key = TileKey(ti, tj);
    auto it = _tiles.find(key);
    Tile* tile = nullptr;
    if (it == _tiles.end())
    {
        if (!create)
            return nullptr;
        tile = new Tile();
        _tiles.emplace(key, tile);
        _stats.tiles = static_cast<int>(_tiles.size());
    }
    else
    {
        tile = it->second;
    }
    Cell& c = tile->cells[(j - tj * kTile) * kTile + (i - ti * kTile)];
    if (c.state == CellState::Unknown && create)
        Classify(c, i, j);
    return &c;
}

const Cell* FireGrid::CellAtConst(std::int32_t i, std::int32_t j) const
{
    const std::int32_t ti = FloorDiv(i, kTile), tj = FloorDiv(j, kTile);
    auto it = _tiles.find(TileKey(ti, tj));
    if (it == _tiles.end())
        return nullptr;
    return &it->second->cells[(j - tj * kTile) * kTile + (i - ti * kTile)];
}

namespace
{
// (physics step 8) a fuel load's tons per acre in kg/m2, and a grass flame's
// temperature (K; FireHeatWorld.hpp kPanelFlameK)
constexpr float kTonsPerAcreKgM2 = 0.2242f;
constexpr float kGapFlameK = 1100.0f;
// (physics step 8) A cell's key in the walls' and the gap ledgers' maps.
std::uint64_t GapCellKey(std::int32_t i, std::int32_t j)
{
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(i)) << 32) | static_cast<std::uint32_t>(j);
}
// The segments a..b and c..d cross (or touch).
bool SegmentsCross(float ax, float az, float bx, float bz, float cx, float cz, float dx, float dz)
{
    const float rx = bx - ax, rz = bz - az, sx = dx - cx, sz = dz - cz;
    const float den = rx * sz - rz * sx;
    if (std::fabs(den) < 1e-9f)
        return false;
    const float t = ((cx - ax) * sz - (cz - az) * sx) / den;
    const float u = ((cx - ax) * rz - (cz - az) * rx) / den;
    return t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f;
}
} // namespace

void FireGrid::Classify(Cell& c, std::int32_t i, std::int32_t j)
{
    const float x = CentreX(i), z = CentreZ(j);
    const Fuel f = _fuel ? _fuel(x, z) : Fuel();
    c.model = f.model < kFuelModels ? f.model : 0;
    c.canopy = f.canopy;
    c.sheltered = f.sheltered;
    c.conifer = f.conifer;
    c.canopyConifer = f.canopyConifer;
    c.olive = f.olive;
    c.canopyBaseM = f.canopyBaseM;
    c.canopyBulk = f.canopyBulkKgM3 > 0.0f ? f.canopyBulkKgM3 : 0.12f;
    // Only a tree standing in the cell torches here (one just outside it
    // shelters the cell's grass but torches in its own cell).
    c.treeH = f.canopy ? f.treeHeightM : 0.0f;
    c.treeOX = f.treeOffX;
    c.treeOZ = f.treeOffZ;
    c.shrubH = f.shrubHeightM;
    c.fuelK = FuelNoiseFactor(i, j, _p.seed, _p.fuelNoise);
    c.roadHalfM = f.roadHalfM;
    c.built = f.built;
    // (Params::heat, physics step 7) its burnable share; under kCoverMin a
    // front does not carry there, so the cell is bare
    c.cover = std::clamp(f.cover, 0.0f, 1.0f);
    if (_p.heat && c.cover < kCoverMin)
        c.model = 0;
    // (Params::heat, physics step 8) its walls: occluders between cells
    c.walls = 0;
    if (_p.heat && !f.walls.empty())
    {
        c.walls = static_cast<std::uint8_t>(std::min<std::size_t>(f.walls.size(), 255));
        _walls[GapCellKey(i, j)] = f.walls;
    }
    if (f.roadHalfM > 0.0f)
    {
        const float dl = std::sqrt(f.roadDirX * f.roadDirX + f.roadDirZ * f.roadDirZ);
        c.roadX = x + f.roadOffX;
        c.roadZ = z + f.roadOffZ;
        c.roadDX = dl > 1e-6f ? f.roadDirX / dl : 0.0f;
        c.roadDZ = dl > 1e-6f ? f.roadDirZ / dl : 1.0f;
    }
    c.heightM = _height ? _height(x, z) : 0.0f;
    if (_height)
    {
        const float h = 0.5f * _p.cellM;
        c.gx = (_height(x + h, z) - _height(x - h, z)) / _p.cellM;
        c.gz = (_height(x, z + h) - _height(x, z - h)) / _p.cellM;
    }
    // (dynamic moisture) its moisture class: its slope, aspect and shade, and
    // its height against the ring kMoistureRingM round it (a hollow, a ridge);
    // with the switch off the open flat class, and no more height samples.
    c.mclass = static_cast<std::uint8_t>(OpenFlatMoistureClass());
    if (_p.heat && _height)
    {
        const float r = kMoistureRingM;
        const float ring = 0.25f * (_height(x + r, z) + _height(x - r, z) + _height(x, z + r) + _height(x, z - r));
        const int shade = f.sheltered ? 2 : (f.canopy ? 1 : 0);
        c.mclass = static_cast<std::uint8_t>(GroundMoistureClass(c.gx, c.gz, shade, c.heightM, ring));
    }
    c.windStamp = 0;
    c.state = CellState::Unburnt;
    _stats.known++;
    if (!_haveBounds)
    {
        _minI = _maxI = i;
        _minJ = _maxJ = j;
        _haveBounds = true;
    }
    else
    {
        _minI = std::min(_minI, i);
        _maxI = std::max(_maxI, i);
        _minJ = std::min(_minJ, j);
        _maxJ = std::max(_maxJ, j);
    }
}

float FireGrid::Rand()
{
    _rng = _rng * 1664525u + 1013904223u;
    return static_cast<float>(_rng >> 8) / static_cast<float>(1u << 24);
}

void FireGrid::UpdateHead(Cell& c, float wind10X, float wind10Z)
{
    if (c.windStamp == _windStamp)
        return;
    c.windStamp = _windStamp;
    // The cell's fuel, its midflame wind and its slope set the ellipse.
    const float waf = c.sheltered ? 0.15f : Model(c.model).waf;
    // (dynamic moisture, S7) the night's stability on the midflame wind only
    // (1 by day and with the switch off)
    const float mk = _midflameK;
    const HeadFire h =
        SolveHead(Surf(c), wind10X * waf * mk, wind10Z * waf * mk, c.gx, c.gz, waf, c.model >= 1 && c.model <= 3);
    c.hRate = h.rateMps * c.fuelK;
    c.hDirX = h.dirX;
    c.hDirZ = h.dirZ;
    c.hEcc = h.eccentricity;
    c.hLB = h.lengthToBreadth;
    c.hCrown = 0.0f;
    // (Params::heat, physics step 6) the backing floor and the loss as ray
    // speeds: the no-wind rate times Phi_b (the 10 m wind as the night's
    // stability leaves it for the fuel) and times Lp / (xi IR)
    c.hBack = c.hLoss = 0.0f;
    if (_p.heat && Surf(c).burns)
    {
        const SurfaceFire& s = Surf(c);
        const float r0 = s.r0Ftmin * kFtMinToMps * c.fuelK;
        // (step 16) held at kBackFloorShare of the no-wind rate in any wind
        c.hBack = r0 * BackingFloorShare(std::sqrt(wind10X * wind10X + wind10Z * wind10Z) * mk);
        c.hLoss = r0 * LossShare(s);
    }
    // (only a conifer forest carries a crown fire: deciduous broadleaf
    // forest practically never crowns in summer; (Params::crown) a closed
    // cell with no tree of its own carries it where the canopy over it, its
    // neighbours' crowns, is mostly conifer)
    c.hCrownDirX = c.hDirX;
    c.hCrownDirZ = c.hDirZ;
    const bool coniferCanopy = c.conifer || (_p.crown && c.treeH <= 0.0f && c.canopyConifer);
    if (c.sheltered && coniferCanopy)
    {
        // Active crown fire: Rothermel (1991), 3.34 x fuel model 10 at a 0.4 wind
        // adjustment, when it beats Van Wagner's critical rate 3 / CBD (m/min).
        const HeadFire h10 = SolveHead(SurfOf(c, 10), wind10X * 0.4f * mk, wind10Z * 0.4f * mk, c.gx, c.gz);
        // (crown round 3) with the crown switch Cruz et al.'s active rate
        // (CruzActiveCrownMps) in the open 10 m wind; off, Rothermel's as before.
        // (crown round 4) Cruz was fitted to the open 10 m wind as measured,
        // the night's stability in it: the midflame factor (mk) is for the
        // wind down in the fuel and is not taken a second time.
        const float crown = _p.crown ? CruzActiveCrownMps(std::sqrt(wind10X * wind10X + wind10Z * wind10Z),
                                                          c.canopyBulk, MoistureOf(c).m1h)
                                     : 3.34f * h10.rateMps;
        if (crown * 60.0f >= 3.0f / c.canopyBulk)
        {
            c.hCrown = crown;
            c.hCrownDirX = h10.dirX;
            c.hCrownDirZ = h10.dirZ;
        }
    }
}

bool FireGrid::Admit(Cell& c)
{
    if (c.state != CellState::Unburnt || c.model == 0 || !Surf(c).burns)
        return false;
    if (static_cast<int>(_front.size() + _caught.size()) >= _p.maxFront)
    {
        _stats.deferred++;
        return false;
    }
    c.state = CellState::Burning;
    c.gapDrawn = false;
    c.hasBack = false;
    c.torching = false;
    c.torchFromSec = -1.0f;
    c.crownRun = false;
    return true;
}

bool FireGrid::CrownGives(const Cell& g, float now) const
{
    if (!_p.crown)
        return g.torching; // (as before: any torching cell, as long as it is on the front)
    // A burning conifer crown (an olive's brief partial torch carries no
    // crown fire), or a cell an active crown fire reached (with no tree, the
    // canopy over it), for its crown's burn.
    if (!((g.torching && g.conifer && !g.olive) || g.crownRun))
        return false;
    return TorchAgeAt(g, static_cast<double>(now)) < kTorchDelaySec + TorchSecOf(g);
}

float FireGrid::TorchSecOf(const Cell& c) const
{
    if (c.olive)
        return kOliveTorchSec;
    return _p.stand && StandCell(c) ? kStandTorchSec : kTorchSec;
}

bool FireGrid::NeighbourCrownBurning(std::int32_t i, std::int32_t j, double now) const
{
    for (int dj = -1; dj <= 1; ++dj)
        for (int di = -1; di <= 1; ++di)
        {
            if (di == 0 && dj == 0)
                continue;
            const Cell* o = CellAtConst(i + di, j + dj);
            if (!o || !o->torching || !o->conifer || o->olive || o->treeH <= 0.0f)
                continue;
            // (its crown alight, or set to torch as the front reaches its
            // tree: a cell caught at its edge before the front reached the
            // neighbour's tree would otherwise break the chain)
            if (TorchAgeAt(*o, now) < kTorchDelaySec + TorchSecOf(*o))
                return true;
        }
    return false;
}

// (Params::stand) How near the open fire's head must point at the edge cell
// (the cosine between its head and the way to the cell): a head or a
// shoulder, not a flank running along the edge.
constexpr float kEdgeHeadCos = 0.5f;

bool FireGrid::OpenFireRunsIn(std::int32_t i, std::int32_t j, float kwM) const
{
    for (int dj = -1; dj <= 1; ++dj)
        for (int di = -1; di <= 1; ++di)
        {
            if (di == 0 && dj == 0)
                continue;
            const Cell* o = CellAtConst(i + di, j + dj);
            if (!o || o->state != CellState::Burning || o->model == 0 || StandCell(*o) || o->intensityKwM < kwM)
                continue;
            // the way from it to the cell, against its head
            const float wx = static_cast<float>(-di), wz = static_cast<float>(-dj);
            const float wl = std::sqrt(wx * wx + wz * wz);
            if ((wx * o->hDirX + wz * o->hDirZ) / wl >= kEdgeHeadCos)
                return true;
        }
    return false;
}

void FireGrid::DecideTorch(std::int32_t i, std::int32_t j, Cell& c)
{
    if (c.torching)
        return;
    // Only a tree standing in the cell torches (the canopy flag, any tree
    // within 9 m, shelters the grass but has no crown here), only a conifer
    // (Van Wagner 1977 was fitted to conifer stands near 100% foliar
    // moisture; summer broadleaf foliage at 150 to 250% scorches rather than
    // torches), and only when the surface fire beats its critical intensity.
    // An olive only partly: from kOliveTorchKwM, about kOliveTorchShare of them.
    // (Params::crown) A conifer an active crown fire reached torches whatever
    // its own surface fire (Van Wagner's conditional crown fire: the surface
    // fire alone could not start its crown, the crown fire running through
    // the stand does).
    const std::uint32_t oh = static_cast<std::uint32_t>(i) * 73856093u ^ static_cast<std::uint32_t>(j) * 19349663u;
    const bool oliveTorch = c.olive && c.intensityKwM >= kOliveTorchKwM &&
                            static_cast<float>((oh * 2654435761u) >> 8) / 16777216.0f < kOliveTorchShare;
    const bool crownTorch = c.crownRun && c.conifer && !c.olive;
    // (Params::stand) a closed stand's conifer beside a burning crown: crown
    // to crown contact (kStandTorchSec)
    const bool surfaceTorch = c.intensityKwM >= TorchingIntensityKwM(c.canopyBaseM, MoistureOf(c).foliar);
    const bool contactTorch = _p.stand && c.canopy && c.treeH > 0.0f && c.conifer && StandCell(c) && !crownTorch &&
                              !surfaceTorch && NeighbourCrownBurning(i, j, _stats.simTime);
    // (Params::stand) a closed stand's edge: the open fire's head running
    // into it brings its own flame to the edge crowns (Van Wagner's test with
    // the arriving fire's intensity, not the sheltered litter's; the edge
    // trees are open grown on that side, their foliage as low as the stand's
    // crown base or lower), so a grass head fire torches the edge and the
    // stand carries it on crown to crown (contactTorch, the crown fire)
    const bool edgeTorch = _p.stand && c.canopy && c.treeH > 0.0f && c.conifer && StandCell(c) && !crownTorch &&
                           !surfaceTorch && !contactTorch &&
                           OpenFireRunsIn(i, j, TorchingIntensityKwM(c.canopyBaseM, MoistureOf(c).foliar));
    if (c.canopy && c.treeH > 0.0f &&
        ((c.conifer && (crownTorch || contactTorch || edgeTorch || surfaceTorch)) || oliveTorch))
    {
        // The crown torches (its flame: TorchFlameM, TorchRatio x the
        // tree's height) once the front reaches its tree, and the cell flames
        // until it has burnt out. The surface flame keeps Byram's length.
        c.torching = true;
        // (an ignition line's own cell: its tree's reach from the line, SeedFields)
        float treeAt = c.torchFromSec >= 0.0f
                           ? c.torchFromSec
                           : AlongFront(c.crossSec, c.frontX, c.frontZ, c.treeOX, c.treeOZ, _p.cellM) * c.crossSec;
        // (Params::stand) a crown lit by its neighbour's or by the open
        // fire at the edge catches now, not when its own litter fire (a
        // sheltered floor's creeps at a few cm/s) reaches the trunk
        if (contactTorch || edgeTorch)
        {
            const float now = std::max(0.0f, static_cast<float>(_stats.simTime - static_cast<double>(c.igniteTime)));
            if (now < treeAt)
            {
                c.torchFromSec = now;
                treeAt = now;
            }
        }
        c.flameSec = std::max(c.flameSec, treeAt + kTorchDelaySec + TorchSecOf(c) + _p.stepSec);
        _stats.torching++; // (a running total: Stats::torching)
        if (crownTorch)
            _stats.crownTorches++;
        if (contactTorch)
            _stats.standTorches++;
        if (edgeTorch)
            _stats.edgeTorches++;
        _torches.push_back({i, j});
    }
}

void FireGrid::Light(std::int32_t i, std::int32_t j, Cell& c)
{
    // (the dance fix) its drawn arrival as it catches (DrawnArrivalOf)
    c.drawnArrival = std::min(c.drawnArrival, c.centreTime);
    c.drawnCaughtT = static_cast<float>(_stats.simTime);
    _caught.push_back({i, j});
    _stats.ignitions++;
    const float cx = CentreX(i), cz = CentreZ(j);
    _stats.extMinX = std::min(_stats.extMinX, cx);
    _stats.extMaxX = std::max(_stats.extMaxX, cx);
    _stats.extMinZ = std::min(_stats.extMinZ, cz);
    _stats.extMaxZ = std::max(_stats.extMaxZ, cz);
}

namespace
{
// The cell's ellipse at a build-up share (its length to breadth grows from 1
// with it: FBP eq. 81).
float EccAt(const Cell& c, float grown)
{
    return EccentricityOf(1.0f + (c.hLB - 1.0f) * std::clamp(grown, 0.0f, 1.0f));
}
// (Params::heat, physics step 7) The share of a cell's fuel that burns: its
// intensity and heat release scale by its cover (1 with the switch off).
float CoverShare(const Cell& c, bool heat)
{
    return heat ? c.cover : 1.0f;
}
// Its square's half extent along a unit direction.
float HalfExtent(float cellM, float nx, float nz)
{
    return 0.5f * cellM * (std::fabs(nx) + std::fabs(nz));
}
// (the dance fix) The head its views draw with (FillFront): its head now, as
// it catches (its fields and its window are made with it too).
void FreezeDrawnHead(Cell& c)
{
    c.drawRate = c.hRate;
    c.drawDirX = c.hDirX;
    c.drawDirZ = c.hDirZ;
    c.drawLB = c.hLB;
}
// (the dance fix) A cell offered a front this step (its centre reached at
// eta): its drawn arrival the sooner of that and the one before run on by
// the step, so it comes sooner at once but later only with the clock.
void DrawnArrivalOffer(Cell& c, float eta, float stepSec)
{
    c.drawnArrival = c.drawnArrival < kNoDrawnArrival ? std::min(eta, c.drawnArrival + stepSec) : eta;
}
// Its arrival as its neighbours' views draw it (FillFront's arrival field):
// offered, its drawn arrival; caught, its centre's time, but no later than
// its drawn arrival when it caught run on with the clock (its neighbours
// drew it sooner, and their fronts must not run back). False when neither.
bool DrawnArrivalOf(const Cell& k, double now, double& t)
{
    if (k.state == CellState::Burning || k.state == CellState::Burnt)
    {
        t = std::min(static_cast<double>(k.centreTime),
                     static_cast<double>(k.drawnArrival) + std::max(0.0, now - static_cast<double>(k.drawnCaughtT)));
        return true;
    }
    if (k.state == CellState::Unburnt && k.model != 0 && k.drawnArrival < kNoDrawnArrival)
    {
        t = static_cast<double>(k.drawnArrival);
        return true;
    }
    return false;
}
} // namespace

void FireGrid::SeedFields(std::int32_t i, std::int32_t j, Cell& c)
{
    // (with the wind of the step it is made in: an ignition between steps
    // takes the next step's)
    UpdateHead(c, _windX, _windZ);
    FreezeDrawnHead(c);
    const SurfaceFire& s = Surf(c);
    const Anchor& a = c.anchor;
    const float t0 = a.t, age = a.age;
    const float cx = CentreX(i), cz = CentreZ(j);
    const float grown = BuildUp(age, _p.buildUpPerMin), ecc = EccAt(c, grown);
    const float rate = std::max(c.hRate, 1e-3f);
    c.fireAge0 = age;
    c.entryTime = t0;
    c.centreTime =
        t0 + BuildUpTime(age, AnchorGauge(a, cx - a.cx, cz - a.cz, rate, c.hDirX, c.hDirZ, ecc), _p.buildUpPerMin);
    c.drawnArrival = std::min(c.drawnArrival, c.centreTime); // (the dance fix) redone with the step's wind
    c.hasBack = false;
    if (a.halfM <= 0.0f)
    {
        // A point (or an area) starts as a flank-strength fire (the no-wind
        // rate) and lights its cell from itself (no planar front: crossSec 0);
        // its window lasts until the front has crossed to the far corner and
        // burnt there.
        const float r0 = std::max(s.r0Ftmin * kFtMinToMps * c.fuelK, 0.004f);
        c.rateMps = r0;
        c.intensityKwM = IntensityAt(s, r0) * CoverShare(c, _p.heat);
        c.flameM = FlameLengthM(c.intensityKwM);
        c.frontX = c.frontZ = 0.0f;
        c.crossSec = 0.0f;
        c.igniteTime = t0;
        const float h = 0.5f * _p.cellM;
        float far = 0.0f;
        for (int k = 0; k < 4; ++k)
            far = std::max(far, AnchorGauge(a, cx + (k & 1 ? h : -h) - a.cx, cz + (k & 2 ? h : -h) - a.cz, rate,
                                            c.hDirX, c.hDirZ, ecc));
        c.flameSec = std::clamp(BuildUpTime(age, far + kEdgeNoiseM / rate, _p.buildUpPerMin) + s.residenceSec,
                                s.residenceSec + 2.0f, 900.0f);
        return;
    }
    // A line: a planar front leaves it on each side, the head phase on the
    // side the head runs to (window: its crossing to the far edge and the
    // residence), then the backing phase on the other.
    float nx = -a.uz, nz = a.ux;
    if (nx * c.hDirX + nz * c.hDirZ < 0.0f)
    {
        nx = -nx;
        nz = -nz;
    }
    const float l = (a.cx - cx) * nx + (a.cz - cz) * nz; // the line's offset along the head normal
    const float half = HalfExtent(_p.cellM, nx, nz);
    auto phase = [&](float px, float pz, float off, float& cross, float& igniteAt, float& window, float& rateMps,
                     float& intensity, float& flame)
    {
        const float veq = std::max(FrontSpeed(rate, c.hDirX, c.hDirZ, ecc, px, pz), 1e-4f);
        const float d = std::max(half - off, 0.0f);
        const float tFar = BuildUpTime(age, d / veq, _p.buildUpPerMin);
        const float v = std::max(d > 0.05f && tFar > 1e-3f ? d / tFar : veq * std::max(grown, 0.02f), 0.004f);
        rateMps = std::max(veq * BuildUp(age + 0.5f * tFar, _p.buildUpPerMin), 0.004f);
        intensity = IntensityAt(s, rateMps) * CoverShare(c, _p.heat);
        flame = FlameLengthM(intensity);
        cross = std::min(_p.cellM / v, 900.0f);
        igniteAt = t0 + (-0.5f * _p.cellM - off) / v;
        window = std::min(900.0f, t0 + tFar + std::min(kEdgeNoiseM / v, kEntryNoiseMaxSec) + s.residenceSec - igniteAt);
    };
    c.frontX = nx;
    c.frontZ = nz;
    phase(nx, nz, l, c.crossSec, c.igniteTime, c.flameSec, c.rateMps, c.intensityKwM, c.flameM);
    c.hasBack = true;
    c.backX = -nx;
    c.backZ = -nz;
    phase(-nx, -nz, -l, c.backCross, c.backIgnite, c.backFlameSec, c.backRate, c.backIntensityKwM, c.backFlameM);
    // (the backing phase begins once the head phase's window is over; none
    // when the line lies on the cell's back edge)
    if (c.backIgnite + c.backFlameSec <= c.igniteTime + c.flameSec + 0.5f)
        c.hasBack = false;
    // (crown round 4) Its tree is reached from the line's own side: the head
    // phase downwind of the line, the backing phase upwind, never before the
    // line was lit. The planar head phase's clock (AlongFront) ran back past
    // the ignition for a trunk upwind of the line, so a seed's crown had
    // burnt out before the first step, and gave a trunk downwind of it a
    // crown that offered before any flame.
    if (c.treeH > 0.0f)
    {
        const float reach =
            t0 + BuildUpTime(age,
                             AnchorGauge(a, cx + c.treeOX - a.cx, cz + c.treeOZ - a.cz, rate, c.hDirX, c.hDirZ, ecc),
                             _p.buildUpPerMin);
        const float from = std::max(0.0f, reach - c.igniteTime);
        // (a crown its neighbour or the open fire lit first keeps that time)
        c.torchFromSec = c.torching && c.torchFromSec >= 0.0f ? std::min(c.torchFromSec, from) : from;
    }
}

bool FireGrid::CatchPoint(std::int32_t i, std::int32_t j, Cell& c, float px, float pz, float ageSec, float radiusM)
{
    if (!Admit(c))
        return false;
    const float now = static_cast<float>(_stats.simTime);
    c.anchor = Anchor{px, pz, 1.0f, 0.0f, 0.0f, now, std::max(ageSec, 0.0f), ++_anchorIds, true, {}, radiusM};
    SeedFields(i, j, c);
    Light(i, j, c);
    _seedFix.push_back({i, j});
    return true;
}

bool FireGrid::CatchOffer(std::int32_t i, std::int32_t j, Cell& c, const Offer& o)
{
    if (!Admit(c))
        return false;
    const SurfaceFire& s = Surf(c);
    const float now = static_cast<float>(_stats.simTime);
    // (Params::crown) the winning offer was an active crown fire's
    const bool crownCatch = _p.crown && o.crown && c.hCrown > 0.0f;
    const float late = std::clamp(now - o.eta, 0.0f, _p.stepSec);
    c.entryTime = now - late;
    c.fireAge0 = std::max(0.0f, o.ageNow - late);
    c.centreTime = std::max(o.etaCentre, c.entryTime);
    // The front's normal and normal speed at the centre: the arrival field
    // it came from (the neighbours it reached earlier, a plane fitted through
    // their centre times and its own, the nearer weighing more) where that
    // agrees with its source's (within 60 degrees); else the source's own (a
    // seed's first cells, a narrow head). Within the ellipse's own back and
    // head rates; the intensity and flames from it (a flank's are a flank's).
    float nx = o.nx, nz = o.nz;
    float v = o.vn * std::max(o.grown, 0.0f);
    {
        float sxx = 0.0f, sxz = 0.0f, szz = 0.0f, bx = 0.0f, bz = 0.0f;
        int count = 0;
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di)
            {
                const Cell* k = (di || dj) ? CellAtConst(i + di, j + dj) : nullptr;
                if (!k || (k->state != CellState::Burning && k->state != CellState::Burnt) ||
                    k->centreTime >= c.centreTime - 0.05f)
                    continue;
                const float dx = static_cast<float>(di) * _p.cellM, dz = static_cast<float>(dj) * _p.cellM;
                const float w = 1.0f / (dx * dx + dz * dz), dt = k->centreTime - c.centreTime;
                sxx += w * dx * dx;
                sxz += w * dx * dz;
                szz += w * dz * dz;
                bx += w * dx * dt;
                bz += w * dz * dt;
                count++;
            }
        const float det = sxx * szz - sxz * sxz;
        if (count >= 2 && det > 1e-3f * (sxx + szz) * (sxx + szz))
        {
            const float gx = (szz * bx - sxz * bz) / det, gz = (sxx * bz - sxz * bx) / det;
            const float gl = std::sqrt(gx * gx + gz * gz);
            if (gl > 1e-6f && gx * o.nx + gz * o.nz > 0.5f * gl)
            {
                nx = gx / gl;
                nz = gz / gl;
                v = 1.0f / gl;
            }
        }
        // (Params::crown) an active crown fire's catch runs within the crown's
        // own ellipse (its rate, no loss: the canopy carries it), and the
        // surface fuel under it burns at that rate (an active crown fire's
        // surface and crown phases advance as one: Van Wagner 1977)
        const float headRate = crownCatch ? std::max(c.hRate, c.hCrown) : c.hRate;
        const float ecc = o.ecc, rate = std::max(headRate, 1e-3f), g = std::max(o.grown, 0.02f);
        if (_p.heat && !crownCatch)
        {
            // (physics step 6) within the head's and the back's ray speeds,
            // the backing floor's and less the loss (no 1e-3 floor)
            const LossCut cut = CutOf(c);
            const float head = std::max(RaySpeed(c.hRate, c.hDirX, c.hDirZ, ecc, c.hDirX, c.hDirZ, cut), 0.0f);
            const float back = std::max(RaySpeed(c.hRate, c.hDirX, c.hDirZ, ecc, -c.hDirX, -c.hDirZ, cut), 0.0f);
            const float hi = std::max(head, back) * g;
            v = std::clamp(v, std::min(back * g, hi), hi);
        }
        else
            v = std::clamp(v, rate * (1.0f - ecc) / (1.0f + ecc) * g, rate * g);
    }
    v = std::max(v, 0.004f);
    c.rateMps = v;
    c.intensityKwM = IntensityAt(s, v) * CoverShare(c, _p.heat);
    c.flameM = FlameLengthM(c.intensityKwM);
    const float nl = std::sqrt(nx * nx + nz * nz);
    c.frontX = nl > 1e-4f ? nx / nl : 0.0f;
    c.frontZ = nl > 1e-4f ? nz / nl : 0.0f;
    // The planar front across the square: it passes the centre at the
    // centre's arrival, the near edge half a crossing before; the window runs
    // until the far corner (and its edge noise) has burnt for the residence.
    c.crossSec = std::min(_p.cellM / v, 900.0f);
    c.igniteTime = c.centreTime - 0.5f * c.crossSec;
    const float far = std::max(c.centreTime + HalfExtent(_p.cellM, c.frontX, c.frontZ) / v, o.etaLast) +
                      std::min(kEdgeNoiseM / v, kEntryNoiseMaxSec);
    c.flameSec = std::min(900.0f, far + s.residenceSec - c.igniteTime);
    if (o.slide)
    {
        // A new anchor on the same ray, kAnchorSlideM behind the cell: the
        // front there (its time from the old anchor's).
        const float dt = BuildUpTime(o.src.age, o.slideRun, _p.buildUpPerMin);
        c.anchor = FrontPiece(o.src, o.qx, o.qz, o.slideX, o.slideZ, c.frontX, c.frontZ, o.hx, o.hz, o.ecc,
                              o.src.t + dt, o.src.age + dt, kAnchorSlideHalfM);
        c.anchor.id = ++_anchorIds;
        _stats.slides++;
    }
    else
        c.anchor = o.src;
    if (crownCatch)
    {
        // (Params::crown) part of an active crown fire: its tree torches
        // (DecideTorch) and it passes the run on while its crown burns
        // (CrownGives). Its own piece of front through its centre at its
        // centre's time is its anchor, so the surface fire leaving it (into
        // fuel the crown fire does not carry) starts where the crown fire
        // reached, not back at the giver's crown.
        c.crownRun = true;
        _stats.crownRuns++;
        c.anchor = FrontPiece(o.src, o.qx, o.qz, CentreX(i), CentreZ(j), c.frontX, c.frontZ, o.hx, o.hz, o.ecc,
                              c.centreTime, c.fireAge0 + std::max(0.0f, c.centreTime - c.entryTime), kLocalHalfM);
        c.anchor.id = ++_anchorIds;
    }
    FreezeDrawnHead(c);
    DecideTorch(i, j, c);
    Light(i, j, c);
    return true;
}

bool FireGrid::Ignite(float x, float z)
{
    if (_replica)
        return false; // (step 15) a client's grid never decides a catch
    const std::int32_t i = IndexOf(x), j = IndexOf(z);
    Cell* c = CellAt(i, j, true);
    const bool ok = c && c->model && CatchPoint(i, j, *c, x, z, 0.0f);
    for (const Key& k : _caught)
    {
        _front.push_back(k);
        _flaming.push_back(k);
    }
    _caught.clear();
    return ok;
}

int FireGrid::IgniteArea(float x, float z, float radiusM)
{
    if (_replica)
        return 0;
    // Its cells all at once, all of one fire from the disc (its edge burning now).
    int n = 0;
    const std::int32_t r = static_cast<std::int32_t>(std::ceil(radiusM / _p.cellM));
    const std::int32_t ci = IndexOf(x), cj = IndexOf(z);
    // (Params::crown) part grown by its width (LineStartAge), else young
    // under kMatureLineM across
    const float age = _p.crown ? LineStartAge(2.0f * radiusM, _p.buildUpPerMin)
                               : (2.0f * radiusM >= kMatureLineM ? kMatureAgeSec : 0.0f);
    for (std::int32_t j = cj - r; j <= cj + r; ++j)
        for (std::int32_t i = ci - r; i <= ci + r; ++i)
        {
            const float dx = CentreX(i) - x, dz = CentreZ(j) - z;
            if (dx * dx + dz * dz > radiusM * radiusM + 0.25f * _p.cellM * _p.cellM)
                continue;
            Cell* c = CellAt(i, j, true);
            if (c && c->model && CatchPoint(i, j, *c, x, z, age, radiusM))
                n++;
        }
    for (const Key& k : _caught)
    {
        _front.push_back(k);
        _flaming.push_back(k);
    }
    _caught.clear();
    return n;
}

int FireGrid::IgniteLine(float x0, float z0, float x1, float z1)
{
    if (_replica)
        return 0;
    const float len = std::sqrt((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
    // (Params::crown) part grown by its length (LineStartAge), else young
    // under kMatureLineM
    const float age = _p.crown ? LineStartAge(len, _p.buildUpPerMin) : (len >= kMatureLineM ? kMatureAgeSec : 0.0f);
    const int steps = std::max(1, static_cast<int>(std::ceil(len / (0.5f * _p.cellM))));
    const float now = static_cast<float>(_stats.simTime);
    const float ux = len > 1e-3f ? (x1 - x0) / len : 1.0f, uz = len > 1e-3f ? (z1 - z0) / len : 0.0f;
    // The line's runs of burnable cells: each run's piece of the line is the
    // anchor of its cells (a bare cell or a road breaks it).
    struct Run
    {
        std::vector<Key> cells;
        float s0 = 0.0f, s1 = 0.0f;
    };
    std::vector<Run> runs;
    Key last{0, 0};
    bool haveLast = false, open = false;
    for (int k = 0; k <= steps; ++k)
    {
        const float s = len * static_cast<float>(k) / static_cast<float>(steps);
        const std::int32_t i = IndexOf(x0 + ux * s), j = IndexOf(z0 + uz * s);
        if (haveLast && i == last.i && j == last.j)
        {
            if (open)
                runs.back().s1 = s;
            continue;
        }
        last = {i, j};
        haveLast = true;
        Cell* c = CellAt(i, j, true);
        const bool burns = c && c->state == CellState::Unburnt && c->model && Surf(*c).burns;
        if (!burns)
        {
            open = false;
            continue;
        }
        if (!open)
        {
            runs.push_back(Run());
            runs.back().s0 = s;
        }
        open = true;
        runs.back().cells.push_back({i, j});
        runs.back().s1 = s;
    }
    const float step = len / static_cast<float>(steps);
    int n = 0;
    for (Run& run : runs)
    {
        const float s0 = std::max(0.0f, run.s0 - 0.5f * step), s1 = std::min(len, run.s1 + 0.5f * step);
        const float sc = 0.5f * (s0 + s1);
        const Anchor line{x0 + ux * sc, z0 + uz * sc, ux, uz, 0.5f * (s1 - s0), now, age, ++_anchorIds, true, 0.0f};
        for (const Key& key : run.cells)
        {
            Cell* c = CellAt(key.i, key.j, true);
            if (!c || !Admit(*c))
                continue;
            c->anchor = line;
            SeedFields(key.i, key.j, *c);
            Light(key.i, key.j, *c);
            _seedFix.push_back(key);
            n++;
        }
    }
    for (const Key& k : _caught)
    {
        _front.push_back(k);
        _flaming.push_back(k);
    }
    _caught.clear();
    return n;
}

float FireGrid::TorchAgeOf(const Cell& c) const
{
    return TorchAgeAt(c, DisplayTime());
}

float FireGrid::TorchShape(const Cell& c, float torchAge) const
{
    if (!c.olive)
        return TorchEnvelopeOver(torchAge, TorchSecOf(c));
    // the olive's briefer torch: the same shape over kOliveTorchSec
    return TorchEnvelope(kTorchDelaySec + (torchAge - kTorchDelaySec) * (kTorchSec / kOliveTorchSec));
}

float FireGrid::TorchFlameM(const Cell& c, std::int32_t i, std::int32_t j, float* maxM, int* groupN) const
{
    if (groupN)
        *groupN = 1;
    if (!c.torching || c.treeH <= 0.0f)
    {
        if (maxM)
            *maxM = 0.0f;
        return 0.0f;
    }
    float ratio = kOliveTorchRatio;
    if (!c.olive)
    {
        // The trees torching together round it (its 8 neighbours' torches
        // burning now) flame higher (Albini's N^0.4).
        int n = 1;
        const double t = DisplayTime();
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di)
            {
                if (di == 0 && dj == 0)
                    continue;
                const Cell* o = CellAtConst(i + di, j + dj);
                if (o && o->torching && o->treeH > 0.0f && TorchShape(*o, TorchAgeAt(*o, t)) > 0.0f)
                    n++;
            }
        ratio = TorchRatio(n);
        if (groupN)
            *groupN = n;
    }
    const float full = std::max(0.0f, ratio - kTorchFootShare) * c.treeH;
    if (maxM)
        *maxM = full;
    return full * TorchShape(c, TorchAgeOf(c));
}

float FireGrid::TorchAgeAt(const Cell& c, double t) const
{
    const float age = static_cast<float>(t - static_cast<double>(c.igniteTime));
    if (c.torchFromSec >= 0.0f)
        return age - c.torchFromSec;
    return age - AlongFront(c.crossSec, c.frontX, c.frontZ, c.treeOX, c.treeOZ, _p.cellM) * c.crossSec;
}

float FireGrid::StrengthOf(const Cell& c) const
{
    if (c.state != CellState::Burning || c.flameSec <= 0.0f)
        return 0.0f;
    // On the display clock, over the window the views show (it ends a step
    // before the cell lies burnt, so nothing is cut off while it still
    // shows): from when the front entered its square to the end of its
    // window, then (an ignition line's cell) over its backing phase's.
    const double now = DisplayTime();
    double from = c.entryTime, to = static_cast<double>(c.igniteTime) + c.flameSec - _p.stepSec;
    if (c.hasBack && now >= static_cast<double>(c.igniteTime) + c.flameSec)
    {
        from = static_cast<double>(c.igniteTime) + c.flameSec;
        to = static_cast<double>(c.backIgnite) + c.backFlameSec - _p.stepSec;
    }
    const float age = static_cast<float>(now - from);
    if (age <= 0.0f)
        return 0.0f;
    const float life = std::max(static_cast<float>(to - from), 0.5f);
    const float in = std::min(1.0f, age / std::max(0.5f, std::min(3.0f, 0.2f * life)));
    const float out = std::clamp((life - age) / (0.4f * life), 0.0f, 1.0f);
    return in * out;
}

// (crown round 4) The round 2 view's four bools model..exact were packed into
// one word with ancX the next; crownRun went in after torching.
constexpr std::size_t kViewModelAt = offsetof(BurningView, model);
static_assert(offsetof(BurningView, torching) == kViewModelAt + 1 &&
                  offsetof(BurningView, crownRun) == kViewModelAt + 2 &&
                  offsetof(BurningView, sheltered) == kViewModelAt + 3 &&
                  offsetof(BurningView, exact) == kViewModelAt + 4 && offsetof(BurningView, ancX) == kViewModelAt + 8,
              "BurningViewFromR2 widens the round 2 view around crownRun");

void BurningViewFromR2(const unsigned char* old, BurningView& v)
{
    unsigned char* n = reinterpret_cast<unsigned char*>(&v);
    std::memcpy(n, old, kViewModelAt + 2);                        // through model and torching
    n[kViewModelAt + 2] = 0;                                      // crownRun: none then
    std::memcpy(n + kViewModelAt + 3, old + kViewModelAt + 2, 2); // sheltered, exact
    std::memset(n + kViewModelAt + 5, 0, 3);
    std::memcpy(n + kViewModelAt + 8, old + kViewModelAt + 4, kBurningViewBytesR2 - (kViewModelAt + 4));
}

float PartStrength(const BurningView& v, float ox, float oz, float cellM)
{
    // The point's own age (since the front reached it) and window.
    const float a = FrontAgeAt(v, ox, oz, cellM);
    if (a <= 0.0f)
        return 0.0f;
    const float d = std::max(v.life - v.crossSec, 0.5f);
    const float in = std::min(1.0f, a / std::max(0.5f, std::min(3.0f, 0.2f * d)));
    const float out = std::clamp((d - a) / (0.4f * d), 0.0f, 1.0f);
    return in * out;
}

void FireGrid::Tick(float dt, float wind10X, float wind10Z)
{
    if (_replica)
    {
        ReplicaTick(dt);
        return;
    }
    // (physics step 14) a holdover smouldering keeps the grid stepping (none
    // with the heat switch off: as before)
    if (!Ticking())
    {
        _acc = 0.0f;
        return;
    }
    _acc += dt;
    int steps = 0;
    while (_acc >= _p.stepSec && steps < _p.maxStepsPerTick)
    {
        // The wind this step: the given wind turned by the wander at the
        // step's own sim time (never the frame's).
        const float turn = WanderRad(_stats.simTime + _p.stepSec);
        const float c = std::cos(turn), sn = std::sin(turn);
        Step(wind10X * c - wind10Z * sn, wind10X * sn + wind10Z * c);
        _acc -= _p.stepSec;
        steps++;
    }
    if (_acc > _p.stepSec)
        _acc = _p.stepSec;
}

void FireGrid::Step(float wind10X, float wind10Z)
{
    _stats.steps++;
    _stats.simTime += _p.stepSec;
    const float now = static_cast<float>(_stats.simTime);
    _windX = wind10X;
    _windZ = wind10Z;

    // The 8 adjacent cells: the 4 sides (+x, -x, +z, -z), then the corners.
    // No knight's moves: the anchors give every direction, and a step never
    // jumps a cell (the lattice's free crossing of a one-cell gap is gone).
    static const int kDi[8] = {1, -1, 0, 0, 1, -1, -1, 1};
    static const int kDj[8] = {0, 0, 1, -1, 1, 1, -1, -1};

    const std::size_t n = _front.size();
    // (Past maxFrontPerStep the front is visited round robin: the travel
    // times run on the clock, so a cell visited late loses no time.)
    const std::size_t todo = std::min<std::size_t>(n, static_cast<std::size_t>(_p.maxFrontPerStep));
    if (_cursor >= n)
        _cursor = 0;

    // The cached head fires go stale when the wind has moved by a tenth of a
    // metre a second (half a degree at 11 m/s: a wandering wind turns them smoothly).
    if (std::fabs(wind10X - _stampWindX) + std::fabs(wind10Z - _stampWindZ) > 0.1f)
    {
        _windStamp++;
        _stampWindX = wind10X;
        _stampWindZ = wind10Z;
    }
    // The cells lit since the last step take this step's wind (their fronts, windows and torches).
    for (const Key& k : _seedFix)
    {
        Cell* c = CellAt(k.i, k.j, false);
        if (c && c->state == CellState::Burning)
        {
            SeedFields(k.i, k.j, *c);
            DecideTorch(k.i, k.j, *c);
        }
    }
    _seedFix.clear();
    // (Params::heat, physics step 6) the 10 m wind for the persistence
    // limit, and the dormant edges counted this step
    const float u10 = std::sqrt(wind10X * wind10X + wind10Z * wind10Z);
    int dormantNow = 0;
    _keep.assign(n, 1);
    std::vector<std::uint8_t>& keep = _keep;
    // (Bug B probe, counting only) a moisture crossing's closures are those
    // of the steps that visit the front list round once from now.
    if (_moistureKill)
    {
        _moistureKill = false;
        _killStepsLeft = todo > 0 ? static_cast<int>((n + todo - 1) / todo) : 0;
        _killCells = 0;
    }

    for (std::size_t k = 0; k < todo; ++k)
    {
        const std::size_t idx = (_cursor + k) % n;
        const Key key = _front[idx];
        Cell* c = CellAt(key.i, key.j, false);
        if (!c)
        {
            keep[idx] = 0;
            _stats.frontClosed++;
            continue;
        }
        // (p6b) Its retry step (DormantRetryDue: once a kDormantRetrySec, not
        // every step). Between them a dormant edge stays on, waiting, once it
        // has burnt out (a cell still burning is visited every step: its
        // flames may heat a road's or wall's far side, step 8's GapFace); a
        // neighbour no ray reached is offered again only then (below).
        const bool retryDue = DormantRetryDue(key.i, key.j, _stats.steps, _p.stepSec, _p.dormantRetrySec);
        if (_p.heat && !retryDue && c->dormantSince != kNotDormant && c->state != CellState::Burning &&
            now - c->dormantSince < DormantLimitSec(c->model))
        {
            dormantNow++;
            continue;
        }
        const float gx = CentreX(key.i), gz = CentreZ(key.j);
        bool open = false;
        // (Params::heat, physics step 6) an offer was made; unburnt fuel
        // under the persistence limit waits beside it (no offer reached it)
        bool offered = false, waiting = false;
        // (Params::heat, physics step 8) its flames at a road's or wall's near
        // edge still to come or burning: it stays on the front for them (a
        // gap's far side is no fuel waiting for it: it never counts for the
        // dormant edge)
        bool gapHold = false;
        std::uint8_t roadSides = 0, bareSides = 0, builtSides = 0;
        for (int d = 0; d < 8; ++d)
        {
            const std::int32_t ni = key.i + kDi[d], nj = key.j + kDj[d];
            Cell* nc = CellAt(ni, nj, true);
            if (!nc)
                continue;
            if (d < 4 && nc->model == 0 && nc->roadHalfM <= 0.0f)
                bareSides = static_cast<std::uint8_t>(bareSides | (1u << d));
            // (buildings builder) a building's bare cell (not a road's): the
            // drawing runs on into it; the spread is the bare cell's as before
            if (d < 4 && nc->model == 0 && nc->roadHalfM <= 0.0f && nc->built)
                builtSides = static_cast<std::uint8_t>(builtSides | (1u << d));
            if (nc->model == 0 && nc->roadHalfM > 0.0f)
            {
                // A bare road cell beside it: its ground runs on to the bare
                // edge there; the road's far side is the cell beyond, crossed
                // by flame contact within reach, else only by embers.
                if (d < 4)
                    roadSides = static_cast<std::uint8_t>(roadSides | (1u << d));
                if (_p.heat)
                {
                    // (physics step 8) no step across: the far edge's fuel
                    // takes the flames' heat on its ledger, else embers
                    if (c->state == CellState::Burning &&
                        GapFace(*c, key.i, key.j, RoadGap(*nc, gx, gz), wind10X, wind10Z))
                        gapHold = true;
                    continue;
                }
                if (c->state != CellState::Burning)
                    continue;
                float gapEff = 0.0f, reach = 0.0f;
                GapReach(*c, *nc, wind10X, wind10Z, gapEff, reach);
                if (gapEff > reach)
                {
                    RoadEmbers(*c, key.i, key.j, *nc, wind10X, wind10Z);
                    continue;
                }
                const std::int32_t fi = key.i + 2 * kDi[d], fj = key.j + 2 * kDj[d];
                Cell* fc = CellAt(fi, fj, true);
                if (fc && fc->state == CellState::Unburnt && fc->model && Surf(*fc).burns)
                {
                    UpdateHead(*fc, wind10X, wind10Z);
                    open = true;
                    OfferTo(*c, key.i, key.j, *fc, fi, fj, wind10X, wind10Z, true);
                }
                continue;
            }
            if (nc->state != CellState::Unburnt || nc->model == 0)
                continue;
            const SurfaceFire& s = Surf(*nc);
            if (!s.burns)
            {
                // (Params::heat, physics step 6) past its extinction moisture
                // but under the persistence limit: the edge waits for it
                if (_p.heat && s.mDead < PersistenceLimit(nc->model, s.mxDead, u10))
                    waiting = true;
                continue;
            }
            UpdateHead(*nc, wind10X, wind10Z);
            // (Params::heat, physics step 8) A wall between them: no spread
            // through it; its far side is reached only by embers.
            if (_p.heat && (c->walls || nc->walls))
                if (const WallPiece* w = WallBetween(*c, key.i, key.j, *nc, ni, nj))
                {
                    _stats.wallBlocks++;
                    if (c->state == CellState::Burning &&
                        GapFace(*c, key.i, key.j, WallGap(*w, gx, gz), wind10X, wind10Z))
                        gapHold = true;
                    continue;
                }
            // A road between them: flame contact, or embers only.
            bool contact = false;
            if (const Cell* road = RoadBetween(*c, *nc, gx, gz, CentreX(ni), CentreZ(nj)))
            {
                if (_p.heat)
                {
                    // (physics step 8) the far side by its ledger or embers
                    if (c->state == CellState::Burning &&
                        GapFace(*c, key.i, key.j, RoadGap(*road, gx, gz), wind10X, wind10Z))
                        gapHold = true;
                    continue;
                }
                float gapEff = 0.0f, reach = 0.0f;
                GapReach(*c, *road, wind10X, wind10Z, gapEff, reach);
                if (gapEff > reach)
                {
                    if (c->state == CellState::Burning)
                        RoadEmbers(*c, key.i, key.j, *road, wind10X, wind10Z);
                    continue;
                }
                contact = true;
            }
            // (Params::heat, physics step 7) into a patchy cell, or past a
            // corner with both cells beside it bare, only when the flames
            // bridge the gap (crown to crown and a road crossed by flame
            // contact are their own tests); the giver tries again while it
            // flames (its flames grow with its build-up and the wind)
            if (_p.heat && !contact && !(CrownGives(*c, now) && nc->hCrown > 0.0f) &&
                !Bridges(*c, key.i, key.j, *nc, ni, nj, d, wind10X, wind10Z))
            {
                if (c->state == CellState::Burning)
                    open = true;
                continue;
            }
            if (_p.heat)
            {
                // (physics step 6) an offer only where a ray reaches. (p6b)
                // A neighbour no ray reached waits for this cell's retry step
                // (once a kDormantRetrySec, not every step).
                const std::uint8_t bit = static_cast<std::uint8_t>(1u << d);
                if ((c->refusedDirs & bit) && !retryDue)
                {
                    waiting = true;
                    continue;
                }
                if (OfferTo(*c, key.i, key.j, *nc, ni, nj, wind10X, wind10Z, contact))
                {
                    offered = true;
                    c->refusedDirs = static_cast<std::uint8_t>(c->refusedDirs & ~bit);
                }
                else
                {
                    waiting = true;
                    c->refusedDirs = static_cast<std::uint8_t>(c->refusedDirs | bit);
                }
                continue;
            }
            open = true;
            OfferTo(*c, key.i, key.j, *nc, ni, nj, wind10X, wind10Z, contact);
        }
        c->roadSides = roadSides;
        c->bareSides = bareSides;
        c->builtSides = builtSides;
        if (_p.heat && !open)
        {
            // (physics step 6) A front cell that offered stays on (waking
            // from a dormancy); one that offered nothing while fuel under the
            // persistence limit waits beside it is a dormant edge until
            // DormantLimitSec; else it closes (no direction offers).
            if (offered)
            {
                if (c->dormantSince != kNotDormant)
                {
                    if (now - c->dormantSince >= kDormantWakeSec)
                    {
                        c->wakeT = now;
                        _stats.wakes++;
                    }
                    c->dormantSince = kNotDormant;
                }
                open = true;
            }
            else if (waiting)
            {
                if (c->dormantSince == kNotDormant)
                    c->dormantSince = now;
                if (now - c->dormantSince < DormantLimitSec(c->model))
                {
                    open = true;
                    dormantNow++;
                }
                else
                    _stats.dormantOut++;
            }
        }
        if (gapHold)
            open = true;
        if (!open)
        {
            keep[idx] = 0;
            c->offFront = true;
            _stats.frontClosed++;
            _stats.frontClosedNoOffer++;
            if (_killStepsLeft > 0)
                _killCells++;
        }
    }
    _cursor = n > 0 ? (_cursor + todo) % n : 0;
    if (_p.heat)
        _stats.dormant = dormantNow;
    if (_killStepsLeft > 0 && --_killStepsLeft == 0 && _killCells > 0)
    {
        _stats.moistureDeletes++;
        _stats.moistureDeleteCells += _killCells;
        _killCells = 0;
    }

    // Embers from the torching trees, and the road embers landing now.
    Torches(wind10X, wind10Z);
    Pending();
    // (Params::heat, physics step 8) the far edges' ledgers
    if (_p.heat)
        GapLedgers();
    // (physics step 14) the holdovers due this step: rain, burning out, relights
    if (_p.heat && !_holds.empty())
        StepHoldovers(wind10X, wind10Z);

    // Offers: each cell catches once the soonest front offered it has entered its square.
    for (const Offer& o : _offers)
    {
        Cell* c = CellAt(o.key.i, o.key.j, false);
        if (!c)
            continue;
        c->offered = false;
        c->offer = -1;
        if (c->state != CellState::Unburnt)
            continue;
        DrawnArrivalOffer(*c, o.etaCentre, _p.stepSec);
        if (o.eta > now)
            continue;
        CatchOffer(o.key.i, o.key.j, *c, o);
    }
    _offers.clear();

    // The front: drop the closed cells, join the newly caught.
    std::size_t w = 0;
    for (std::size_t r = 0; r < n; ++r)
        if (keep[r])
            _front[w++] = _front[r];
    _front.resize(w);
    for (const Key& k : _caught)
    {
        _front.push_back(k);
        _flaming.push_back(k);
    }
    _caught.clear();
    if (_cursor >= _front.size())
        _cursor = 0;

    // Flaming cells whose time is up lie burnt (an ignition line's cell once
    // its backing phase is over too); the rest keep their head fires fresh
    // (their views draw the front from them).
    w = 0;
    for (std::size_t r = 0; r < _flaming.size(); ++r)
    {
        Cell* c = CellAt(_flaming[r].i, _flaming[r].j, false);
        if (!c || c->state != CellState::Burning)
            continue;
        const bool over =
            (now - c->igniteTime >= c->flameSec && (!c->hasBack || now - c->backIgnite >= c->backFlameSec)) ||
            InteriorOut(*c, _flaming[r].i, _flaming[r].j, static_cast<float>(now));
        if (over)
        {
            c->state = CellState::Burnt;
            _stats.burnt++;
            // (physics step 14) its heavy fuel may hold over
            if (_p.heat && _p.holdovers)
                MakeHoldover(_flaming[r].i, _flaming[r].j, *c);
            continue;
        }
        UpdateHead(*c, wind10X, wind10Z);
        _flaming[w++] = _flaming[r];
    }
    _flaming.resize(w);
    _stats.burning = static_cast<int>(_flaming.size());
    _stats.front = static_cast<int>(_front.size());
}

// ---- (Params::heat, physics step 14) smoulder holdovers (FireHoldover.hpp) ----
void FireGrid::SetHoldoverEnv(const float* m1000, const float* fuelTempC, int n, float rainMmH)
{
    _rainMmH = std::max(rainMmH, 0.0f);
    if (!m1000 || !fuelTempC || n <= 0)
    {
        _holdM1000.clear();
        _holdTempC.clear();
        return;
    }
    _holdM1000.assign(m1000, m1000 + n);
    _holdTempC.assign(fuelTempC, fuelTempC + n);
}

float FireGrid::HoldoverM1000(const Cell& c) const
{
    if (_holdM1000.empty())
        return 0.13f;
    const std::size_t k = _holdM1000.size() > 1 ? std::min<std::size_t>(c.mclass, _holdM1000.size() - 1) : 0;
    return _holdM1000[k];
}

float FireGrid::HoldoverFuelTempC(const Cell& c) const
{
    if (_holdTempC.empty())
        return 30.0f;
    const std::size_t k = _holdTempC.size() > 1 ? std::min<std::size_t>(c.mclass, _holdTempC.size() - 1) : 0;
    return _holdTempC[k];
}

namespace
{
std::uint32_t HoldoverCellId(std::int32_t i, std::int32_t j)
{
    return (static_cast<std::uint32_t>(i) * 73856093u ^ static_cast<std::uint32_t>(j) * 19349663u) * 2654435761u;
}
} // namespace

void FireGrid::MakeHoldover(std::int32_t i, std::int32_t j, const Cell& c)
{
    const std::uint64_t key = GapCellKey(i, j);
    if (_holdIndex.count(key))
        return;
    const HoldoverFuel fuel = HoldoverFuelOf(c.model, c.treeH, c.conifer, c.olive);
    if (fuel == HoldoverFuel::None)
        return;
    // its own draws (the cell and the run's seed: the same every run)
    const std::uint32_t id = HoldoverCellId(i, j);
    const float m1000 = HoldoverM1000(c);
    if (!HoldoverForms(fuel, m1000, HeatHash01(id, 1u, _p.seed)))
        return;
    const float now = static_cast<float>(_stats.simTime);
    Holdover h;
    h.key = {i, j};
    h.fuel = fuel;
    h.start = now;
    h.end = now + HoldoverDurationSec(fuel, m1000, HeatHash01(id, 2u, _p.seed), HeatHash01(id, 3u, _p.seed));
    h.rainKillMm = HoldoverRainKillMm(fuel, HeatHash01(id, 4u, _p.seed));
    h.kw = HoldoverLawOf(fuel).kw;
    h.intensityKwM = c.intensityKwM;
    h.model = c.model;
    _holdIndex.emplace(key, _holds.size());
    _holds.push_back(h);
    _stats.holdMade++;
    _stats.holdovers = static_cast<int>(_holds.size());
}

void FireGrid::StepHoldovers(float wind10X, float wind10Z)
{
    static const int kDi[8] = {1, -1, 0, 0, 1, -1, -1, 1};
    static const int kDj[8] = {0, 0, 1, -1, 1, 1, -1, -1};
    const float now = static_cast<float>(_stats.simTime);
    const long long every = std::max(1L, std::lround(kHoldoverCheckSec / std::max(_p.stepSec, 1e-3f)));
    // the wind at the fuel: the 10 m wind under the night's stability
    const float wind = std::sqrt(wind10X * wind10X + wind10Z * wind10Z) * _midflameK;
    float kw = 0.0f;
    for (std::size_t r = 0; r < _holds.size();)
    {
        Holdover& h = _holds[r];
        if (now >= h.end)
        {
            // out: burnt out (or a quenched one's fade over)
            if (!h.quenched)
                _stats.holdOut++;
            _holdIndex.erase(GapCellKey(h.key.i, h.key.j));
            if (r + 1 < _holds.size())
            {
                _holds[r] = _holds.back();
                _holdIndex[GapCellKey(_holds[r].key.i, _holds[r].key.j)] = r;
            }
            _holds.pop_back();
            continue;
        }
        ++r;
        if (h.quenched)
            continue;
        kw += h.kw;
        const std::uint32_t id = HoldoverCellId(h.key.i, h.key.j);
        if ((_stats.steps + static_cast<long long>(id >> 8)) % every != 0)
            continue;
        const float cx = CentreX(h.key.i), cz = CentreZ(h.key.j);
        // Rain: heavy rain puts it out by its fuel's rate; light rain only slows it.
        h.rainMm += HoldoverRainMm(_rainMmH, kHoldoverCheckSec);
        if (h.rainMm >= h.rainKillMm)
        {
            h.quenched = true;
            h.end = std::min(h.end, now + kHoldoverFadeSec);
            _stats.holdRainOut++;
            HoldoverEvent e;
            e.t = _stats.simTime;
            e.relight = false;
            e.x = cx;
            e.z = cz;
            e.fuel = h.fuel;
            e.ageSec = now - h.start;
            e.rainMm = h.rainMm;
            _holdEvents.push_back(e);
            continue;
        }
        // Its neighbours only once its cell has left the front (a dormant edge
        // owns them while it waits there).
        const Cell* c = CellAtConst(h.key.i, h.key.j);
        if (!c || !c->offFront)
            continue;
        int best = -1;
        float bestM = 1e9f;
        for (int d = 0; d < 8; ++d)
        {
            const std::int32_t ni = h.key.i + kDi[d], nj = h.key.j + kDj[d];
            // (never classifies a cell: a ray meeting an unknown cell stops,
            // so a holdover's look must not change the spread before it relights)
            Cell* nc = CellAt(ni, nj, false);
            if (!nc || nc->state != CellState::Unburnt || nc->offered || !Burnable(*nc) || !Surf(*nc).burns)
                continue;
            if ((c->walls || nc->walls) && WallBetween(*c, h.key.i, h.key.j, *nc, ni, nj))
                continue;
            if (RoadBetween(*c, *nc, cx, cz, CentreX(ni), CentreZ(nj)))
                continue;
            const float m = MoistureOf(*nc).m1h;
            if (m < bestM)
            {
                bestM = m;
                best = d;
            }
        }
        if (best < 0)
            continue;
        const std::int32_t ni = h.key.i + kDi[best], nj = h.key.j + kDj[best];
        Cell* nc = CellAt(ni, nj, false);
        const HoldoverLaw law = HoldoverLawOf(h.fuel);
        const float age = now - h.start;
        const float chance = HoldoverRelightChance(bestM, HoldoverFuelTempC(*nc), wind, law.creeps, age,
                                                   kHoldoverCheckSec * _p.holdoverRelightK);
        if (chance <= 0.0f || HeatHash01(id, 16u + static_cast<std::uint32_t>(_stats.steps / every), _p.seed) >= chance)
            continue;
        // It lights the fine fuel at the edge it lies on: a young point fire there.
        const float px = 0.5f * (cx + CentreX(ni)), pz = 0.5f * (cz + CentreZ(nj));
        if (!CatchPoint(ni, nj, *nc, px, pz, 0.0f))
            continue;
        h.relights++;
        _stats.holdRelights++;
        HoldoverEvent e;
        e.t = _stats.simTime;
        e.x = cx;
        e.z = cz;
        e.nx = CentreX(ni);
        e.nz = CentreZ(nj);
        e.fuel = h.fuel;
        e.ageSec = age;
        e.m1h = bestM;
        e.windMs = wind;
        e.chance = chance;
        e.rainMm = h.rainMm;
        _holdEvents.push_back(e);
    }
    _stats.holdovers = static_cast<int>(_holds.size());
    _stats.holdKw = kw;
}

void FireGrid::TakeHoldoverEvents(std::vector<HoldoverEvent>& out)
{
    out.insert(out.end(), _holdEvents.begin(), _holdEvents.end());
    _holdEvents.clear();
}

void FireGrid::CollectHoldovers(std::vector<HoldoverView>& out) const
{
    const float now = static_cast<float>(_stats.simTime);
    for (const Holdover& h : _holds)
    {
        HoldoverView v;
        v.x = CentreX(h.key.i);
        v.z = CentreZ(h.key.j);
        v.fuel = h.fuel;
        v.leftSec = std::max(h.end - now, 0.0f);
        v.ageSec = now - h.start;
        v.kw = h.quenched ? 0.0f : h.kw;
        v.intensityKwM = h.intensityKwM;
        v.model = h.model;
        v.quenched = h.quenched;
        out.push_back(v);
    }
}

float FireGrid::HoldoverLeftAt(float x, float z) const
{
    if (_holds.empty())
        return -1.0f;
    const auto it = _holdIndex.find(GapCellKey(IndexOf(x), IndexOf(z)));
    if (it == _holdIndex.end())
        return -1.0f;
    return std::max(_holds[it->second].end - static_cast<float>(_stats.simTime), 0.0f);
}

bool FireGrid::InteriorOut(const Cell& c, std::int32_t i, std::int32_t j, float now) const
{
    // A cell whose source said its last corner burns late (a narrow head's
    // far side, reached backwards from it) is often reached sooner by its
    // neighbours' fronts. Once every neighbour is caught (or has no fuel),
    // the drawn front across the square is the arrival between their
    // centres: the square is crossed when its latest corner (the mean of the
    // four centres round it) is, and the cell is out its residence and edge
    // noise after that. (Not an ignition line's cell, nor one drawing its
    // seed's own field, near it: FillFront's exact; not a torching crown.)
    if (c.hasBack || c.torching)
        return false;
    if (c.anchor.seed)
    {
        const float px = CentreX(i) - c.anchor.cx, pz = CentreZ(j) - c.anchor.cz;
        const float s = std::clamp(px * c.anchor.ux + pz * c.anchor.uz, -c.anchor.halfM, c.anchor.halfM);
        const float dx = px - s * c.anchor.ux, dz = pz - s * c.anchor.uz;
        if (std::sqrt(dx * dx + dz * dz) <= kSeedExactM + c.anchor.radiusM + _p.cellM)
            return false;
    }
    float t[9];
    for (int dj = -1; dj <= 1; ++dj)
        for (int di = -1; di <= 1; ++di)
        {
            const Cell* k = (di || dj) ? CellAtConst(i + di, j + dj) : &c;
            if (!k)
                return false;
            if (k->state == CellState::Burning || k->state == CellState::Burnt)
                t[(dj + 1) * 3 + di + 1] = k->centreTime;
            else if (k->model == 0)
                t[(dj + 1) * 3 + di + 1] = c.centreTime;
            else
                return false;
        }
    float latest = -1e30f;
    for (int sz = 0; sz <= 1; ++sz)
        for (int sx = 0; sx <= 1; ++sx)
            latest = std::max(latest, 0.25f * (t[sz * 3 + sx] + t[sz * 3 + sx + 1] + t[(sz + 1) * 3 + sx] +
                                               t[(sz + 1) * 3 + sx + 1]));
    const float v = std::max(c.rateMps, 1e-3f);
    return now >= latest + Surf(c).residenceSec + std::min(kEdgeNoiseM / v, kEntryNoiseMaxSec);
}

Anchor FireGrid::LocalAnchor(const Cell& g, std::int32_t gi, std::int32_t gj)
{
    // A point or a line ignition spreads from itself.
    if (g.hasBack || (g.frontX == 0.0f && g.frontZ == 0.0f))
        return g.anchor;
    // Any other cell from the piece of front through its centre at its
    // centre's time (as straight as its own anchor says the front is there).
    const Anchor& a = g.anchor;
    const float cx = CentreX(gi), cz = CentreZ(gj);
    const float now = static_cast<float>(_stats.simTime);
    const float ecc = EccAt(g, BuildUp(a.age + std::max(0.0f, now - a.t), _p.buildUpPerMin));
    float qx = 0.0f, qz = 0.0f;
    AnchorGauge(a, cx - a.cx, cz - a.cz, std::max(g.hRate, 1e-3f), g.hDirX, g.hDirZ, ecc, &qx, &qz);
    Anchor l = FrontPiece(a, qx, qz, cx, cz, g.frontX, g.frontZ, g.hDirX, g.hDirZ, ecc, g.centreTime,
                          g.fireAge0 + std::max(0.0f, g.centreTime - g.entryTime), kLocalHalfM);
    l.id = ++_anchorIds;
    return l;
}

Anchor FireGrid::TorchPiece(const Cell& g, std::int32_t gi, std::int32_t gj, const Anchor& local, float flames)
{
    const float tx = CentreX(gi) + g.treeOX, tz = CentreZ(gj) + g.treeOZ;
    if (g.hasBack || (g.frontX == 0.0f && g.frontZ == 0.0f))
    {
        // An ignition's own cell (its anchor the line or the point itself):
        // the line's piece through its tree (a point: the tree), its age
        // carried on to the flames.
        const Anchor& a = g.anchor;
        Anchor l = a;
        const float age = a.age + std::max(0.0f, flames - a.t);
        if (a.halfM > 0.0f)
        {
            const float lo = std::min(a.spanLo, -a.halfM), hi = std::max(a.spanHi, a.halfM);
            const float s = std::clamp((tx - a.cx) * a.ux + (tz - a.cz) * a.uz, lo, hi);
            l = FrontPiece(a, s * a.ux, s * a.uz, tx, tz, g.frontX, g.frontZ, g.hDirX, g.hDirZ, 0.0f, flames, age,
                           kLocalHalfM);
        }
        else
        {
            l.cx = tx;
            l.cz = tz;
            l.t = flames;
            l.age = age;
            l.radiusM = 0.0f;
            l.spanLo = l.spanHi = 0.0f;
        }
        l.seed = false;
        l.id = ++_anchorIds;
        return l;
    }
    // Any other cell: its piece of front moved square to itself onto the tree.
    Anchor l = local;
    const float nx = -l.uz, nz = l.ux;
    const float off = (tx - l.cx) * nx + (tz - l.cz) * nz;
    l.cx += off * nx;
    l.cz += off * nz;
    l.t = flames;
    return l;
}

bool FireGrid::OfferTo(const Cell& g, std::int32_t gi, std::int32_t gj, Cell& n, std::int32_t ni, std::int32_t nj,
                       float wind10X, float wind10Z, bool contact)
{
    (void)wind10X;
    (void)wind10Z;
    const float now = static_cast<float>(_stats.simTime);
    const float nx = CentreX(ni), nz = CentreZ(nj);
    // Crown to crown, once the giving cell torches and the crowns can carry it.
    float crown = CrownGives(g, now) && n.hCrown > 0.0f ? n.hCrown : 0.0f;
    bool crownOffered = false;
    if (_p.crown && crown > 0.0f)
    {
        // (Params::crown) The crown fire's own offer: from the giver's own
        // piece of front at the cell's crown rate along the crown's own head
        // (Consider takes it only where the crown fire is active there); the
        // surface fire's offer below as if no crown burnt, the sooner wins.
        Anchor l = LocalAnchor(g, gi, gj);
        // (crown round 3) A torching crown gives from when its crown flames,
        // not from when its own surface fire reaches the cell's centre: under
        // a closed canopy that litter fire creeps at a few cm/s, and its
        // centre's time lay minutes past the crown's whole burn, so no crown
        // offer ever came in time (crownrun 0/0 in every probe). A cell the
        // crown fire itself caught keeps its own piece (CatchOffer).
        // (crown round 4) From its tree and exactly then: the round 3 min()
        // kept a piece of surface front that passed the centre before the
        // crown flamed, and an ignition line's own cells offered from the
        // line at the moment it was lit, so a crown run started before any
        // donor showed flame.
        if (g.torching && !g.crownRun)
            l = TorchPiece(g, gi, gj, l, now - TorchAgeAt(g, static_cast<double>(now)) + kTorchDelaySec);
        const float grown = BuildUp(l.age + std::max(0.0f, now - l.t), _p.buildUpPerMin);
        const float ecc = EccAt(n, grown);
        float qx = 0.0f, qz = 0.0f;
        const float gc = AnchorGauge(l, nx - l.cx, nz - l.cz, crown, n.hCrownDirX, n.hCrownDirZ, ecc, &qx, &qz);
        crownOffered = Consider(n, ni, nj, l, gc, qx, qz, false, 0.0f, 0.0f, 0.0f, crown);
        crown = 0.0f;
    }
    if (crownOffered)
    {
        // (the surface's offer too, but its refusal no longer counts: an offer was made)
        OfferSurface(g, gi, gj, n, ni, nj, contact);
        return true;
    }
    return OfferSurface(g, gi, gj, n, ni, nj, contact, crown);
}

bool FireGrid::OfferSurface(const Cell& g, std::int32_t gi, std::int32_t gj, Cell& n, std::int32_t ni, std::int32_t nj,
                            bool contact, float crown)
{
    const float now = static_cast<float>(_stats.simTime);
    const float nx = CentreX(ni), nz = CentreZ(nj);
    // (Params::heat, physics step 6) the cell's loss and backing floor (not
    // on a crown's rate), no 1e-3 m/s floor; a dormant edge past
    // kDormantWakeSec, or one that woke from one, offers from its own piece
    // of front at that moment (now while it waits)
    const LossCut cut = crown > n.hRate ? LossCut{} : CutOf(n);
    const float rateFloor = _p.heat ? 0.0f : 1e-3f;
    const bool longDormant = g.dormantSince != kNotDormant && now - g.dormantSince >= kDormantWakeSec;
    const bool woke = _p.heat && (longDormant || g.wakeT != kNotDormant);
    if (!contact && crown <= 0.0f && !woke)
    {
        // The giver's anchor: the ray from its nearest point (in travel time)
        // to the cell's centre, through each cell's own ellipse.
        const Anchor& a = g.anchor;
        const float grown = BuildUp(a.age + std::max(0.0f, now - a.t), _p.buildUpPerMin);
        const float ecc = EccAt(n, grown);
        float qx = 0.0f, qz = 0.0f;
        AnchorGauge(a, nx - a.cx, nz - a.cz, std::max(n.hRate, rateFloor), n.hDirX, n.hDirZ, ecc, &qx, &qz, &cut);
        const float px = a.cx + qx, pz = a.cz + qz;
        const float dx = nx - px, dz = nz - pz;
        const float dist = std::sqrt(dx * dx + dz * dz);
        if (dist <= kAnchorMaxM + 1.5f * _p.cellM)
        {
            // Past kAnchorMaxM it slides: a new anchor kAnchorSlideM behind the cell on this ray.
            const bool slide = dist > kAnchorMaxM;
            float run = 0.0f, runNear = 0.0f;
            if (RayRun(nx, nz, px, pz, grown, slide ? kAnchorSlideM : 0.0f, run, runNear))
            {
                const float sx = slide ? nx - dx * (kAnchorSlideM / dist) : 0.0f;
                const float sz = slide ? nz - dz * (kAnchorSlideM / dist) : 0.0f;
                return Consider(n, ni, nj, a, run, qx, qz, slide, run - runNear, sx, sz, 0.0f);
            }
        }
    }
    // Its own piece of front (and a crown's rate, or a gap crossed by flame contact).
    Anchor l = LocalAnchor(g, gi, gj);
    if (woke)
    {
        // (physics step 6) the piece at the moment it woke, its fire's age carried on
        const float t = longDormant ? now : g.wakeT;
        l.age += std::max(0.0f, t - l.t);
        l.t = t;
    }
    const float grown = BuildUp(l.age + std::max(0.0f, now - l.t), _p.buildUpPerMin);
    const float ecc = EccAt(n, grown);
    const float rate = std::max(std::max(n.hRate, crown), rateFloor);
    float qx = 0.0f, qz = 0.0f;
    const float gc = AnchorGauge(l, nx - l.cx, nz - l.cz, rate, n.hDirX, n.hDirZ, ecc, &qx, &qz, &cut);
    if (_p.heat && gc >= kNeverSec)
    {
        _stats.lossRefusals++;
        return false;
    }
    _stats.localOffers++;
    return Consider(n, ni, nj, l, gc, qx, qz, false, 0.0f, 0.0f, 0.0f, crown);
}

bool FireGrid::Consider(Cell& n, std::int32_t ni, std::int32_t nj, const Anchor& src, float gCentre, float qx, float qz,
                        bool slide, float slideRun, float slideX, float slideZ, float crownRate)
{
    const float now = static_cast<float>(_stats.simTime);
    // (a source still ahead in time, a cell caught as the front entered its
    // square whose centre it has not reached: its run is negative until then)
    const float since = now - src.t;
    const float ageNow = src.age + std::max(0.0f, since);
    const float grown = BuildUp(ageNow, _p.buildUpPerMin);
    const float run = since >= 0.0f ? BuildUpRun(src.age, since, _p.buildUpPerMin)
                                    : since * std::max(BuildUp(src.age, _p.buildUpPerMin), 0.02f);
    // The front at the cell's centre: its normal (the gauge's gradient
    // through the cell's own ellipse) and normal speed.
    const float ecc = EccAt(n, grown);
    // (Params::heat, physics step 6) the cell's loss and backing floor (not
    // on a crown's rate), no 1e-3 m/s floor
    const LossCut cut = crownRate > n.hRate ? LossCut{} : CutOf(n);
    const float rate = std::max(std::max(n.hRate, crownRate), _p.heat ? 0.0f : 1e-3f);
    // (Params::crown) a crown fire's offer runs along the crown's own head
    // (the wind at 0.4 over the canopy, not the sheltered surface's)
    const bool crownOn = _p.crown && crownRate > 0.0f;
    const float hx = crownOn ? n.hCrownDirX : n.hDirX, hz = crownOn ? n.hCrownDirZ : n.hDirZ;
    const float px = CentreX(ni) - (src.cx + qx), pz = CentreZ(nj) - (src.cz + qz);
    const float r = std::sqrt(px * px + pz * pz);
    float nx = hx, nz = hz, vn = 1e-4f;
    if (cut.On())
        vn = std::max(GaugeNormal(px, pz, rate, hx, hz, ecc, cut, nx, nz), 1e-4f);
    else
    {
        float gx = hx, gz = hz;
        if (r > 1e-3f)
        {
            gx = px / r - ecc * hx;
            gz = pz / r - ecc * hz;
        }
        const float gl = std::sqrt(gx * gx + gz * gz);
        nx = gl > 1e-6f ? gx / gl : hx;
        nz = gl > 1e-6f ? gz / gl : hz;
        vn = std::max(FrontSpeed(rate, hx, hz, ecc, nx, nz), 1e-4f);
    }
    // When it enters the square: the soonest of its corners from the source
    // (a straight front reaches one first) and of its edges from the source's
    // point nearest the centre (a narrow head can reach an edge between
    // corners), carried by the ray's own time, less the edge noise's reach
    // there; and when it reaches the centre.
    const float single =
        AnchorGauge(src, CentreX(ni) - src.cx, CentreZ(nj) - src.cz, rate, hx, hz, ecc, nullptr, nullptr, &cut);
    if (cut.On() && (single >= kNeverSec || gCentre >= kNeverSec))
    {
        // (physics step 6) no ray from the source reaches the cell's centre
        _stats.lossRefusals++;
        return false;
    }
    float ex = 0.0f, ez = 0.0f;
    const float sq =
        SquareEntryGauge(src, CentreX(ni), CentreZ(nj), qx, qz, 0.5f * _p.cellM, rate, hx, hz, ecc, ex, ez, &cut);
    // (the front's speed there: from the source's own nearest point to it)
    float eqx = 0.0f, eqz = 0.0f;
    AnchorGauge(src, CentreX(ni) + ex - src.cx, CentreZ(nj) + ez - src.cz, rate, hx, hz, ecc, &eqx, &eqz, &cut);
    const float ux = CentreX(ni) + ex - (src.cx + eqx), uz = CentreZ(nj) + ez - (src.cz + eqz);
    const float ul = std::sqrt(ux * ux + uz * uz);
    float vEntry = vn;
    if (ul > 1e-3f)
    {
        if (cut.On())
        {
            float enx = 0.0f, enz = 0.0f;
            const float ve = GaugeNormal(ux, uz, rate, hx, hz, ecc, cut, enx, enz);
            vEntry = ve > 0.0f ? ve : vn;
        }
        else
        {
            const float ax = ux / ul - ecc * hx, az = uz / ul - ecc * hz;
            vEntry = rate * (1.0f - ecc) / std::max(std::sqrt(ax * ax + az * az), 1e-4f);
        }
    }
    // (Params::crown) Van Wagner (1977): the crown fire is active (runs crown
    // to crown) only where its spread beats the critical rate 3 / CBD; slower
    // there (a flank, or a run not yet built up), it is no crown run: the
    // surface fire's own offer stands.
    if (crownOn && vn * std::max(grown, 0.02f) < CrownCriticalMps(n.canopyBulk))
        return false;
    const float gEntry =
        std::max(0.0f, sq + (gCentre - single) - std::min(kEdgeNoiseM / std::max(vEntry, 1e-4f), kEntryNoiseMaxSec));
    // And when it reaches the square's last corner (the window's end).
    float gLast = 0.0f;
    for (int k = 0; k < 4; ++k)
    {
        const float kx = (k & 1 ? 0.5f : -0.5f) * _p.cellM, kz = (k & 2 ? 0.5f : -0.5f) * _p.cellM;
        const float gk = AnchorGauge(src, CentreX(ni) + kx - src.cx, CentreZ(nj) + kz - src.cz, rate, hx, hz, ecc,
                                     nullptr, nullptr, &cut);
        // (physics step 6: a corner no ray reaches does not hold the window open)
        if (gk < kNeverSec)
            gLast = std::max(gLast, gk);
    }
    gLast += gCentre - single;
    const float speed = std::max(grown, 0.02f);
    const float eta = now + (gEntry - run) / speed;
    if (!n.offered)
    {
        n.offered = true;
        n.offer = static_cast<std::int32_t>(_offers.size());
        _offers.push_back(Offer());
        _offers.back().key = {ni, nj};
    }
    Offer& o = _offers[static_cast<std::size_t>(n.offer)];
    // (a near tie goes to the wider source: a straight front stays a segment)
    const float rank = eta - 0.01f * std::min(src.halfM, kAnchorSlideHalfM);
    if (rank >= o.rank)
        return true;
    o.rank = rank;
    o.eta = eta;
    o.etaCentre = now + (gCentre - run) / speed;
    o.etaLast = now + (gLast - run) / speed;
    o.nx = nx;
    o.nz = nz;
    o.vn = vn;
    o.grown = grown;
    o.ageNow = ageNow;
    o.src = src;
    o.qx = qx;
    o.qz = qz;
    o.hx = hx;
    o.hz = hz;
    o.ecc = ecc;
    o.slide = slide;
    o.slideRun = slideRun;
    o.slideX = slideX;
    o.slideZ = slideZ;
    o.crown = crownOn;
    return true;
}

bool FireGrid::RayRun(float x0, float z0, float x1, float z1, float grown, float nearM, float& run, float& runNear)
{
    _stats.rays++;
    run = runNear = 0.0f;
    const float dx = x1 - x0, dz = z1 - z0;
    const float len = std::sqrt(dx * dx + dz * dz);
    if (len < 1e-3f)
        return true;
    // Walked from the cell (x0, z0) back to the anchor (x1, z1); the fire
    // travels the other way, (ux, uz).
    const float bx = dx / len, bz = dz / len, ux = -bx, uz = -bz;
    const float cell = _p.cellM;
    std::int32_t i = IndexOf(x0), j = IndexOf(z0);
    const std::int32_t iEnd = IndexOf(x1), jEnd = IndexOf(z1);
    const int stepI = bx > 0.0f ? 1 : -1, stepJ = bz > 0.0f ? 1 : -1;
    auto first = [cell](float p, float d, std::int32_t idx)
    {
        if (std::fabs(d) < 1e-6f)
            return 1e30f;
        const float edge = static_cast<float>(d > 0.0f ? idx + 1 : idx) * cell;
        return (edge - p) / d;
    };
    float tx = first(x0, bx, i), tz = first(z0, bz, j);
    const float stepX = std::fabs(bx) > 1e-6f ? cell / std::fabs(bx) : 1e30f;
    const float stepZ = std::fabs(bz) > 1e-6f ? cell / std::fabs(bz) : 1e30f;
    float s0 = 0.0f;
    for (int guard = 0; guard < 64; ++guard)
    {
        const bool last = i == iEnd && j == jEnd;
        const float s1 = last ? len : std::min(std::min(tx, tz), len);
        Cell* c = CellAt(i, j, false);
        if (!c || c->state == CellState::Unknown || c->model == 0 || !Surf(*c).burns)
            return false;
        if (c->roadHalfM > 0.0f)
        {
            // The ray's piece in this cell must stay off its road's bare surface, on one side of it.
            const float nrx = c->roadDZ, nrz = -c->roadDX;
            const float d0 = (x0 + bx * s0 - c->roadX) * nrx + (z0 + bz * s0 - c->roadZ) * nrz;
            const float d1 = (x0 + bx * s1 - c->roadX) * nrx + (z0 + bz * s1 - c->roadZ) * nrz;
            if (d0 * d1 < 0.0f || std::fabs(d0) < c->roadHalfM || std::fabs(d1) < c->roadHalfM)
                return false;
        }
        // (Params::heat, physics step 8) nor through a wall
        if (_p.heat && c->walls)
            if (const std::vector<WallPiece>* ws = WallsOf(i, j))
                for (const WallPiece& w : *ws)
                    if (SegmentsCross(x0 + bx * s0, z0 + bz * s0, x0 + bx * s1, z0 + bz * s1, w.x0, w.z0, w.x1, w.z1))
                        return false;
        UpdateHead(*c, _windX, _windZ);
        const float e = EccAt(*c, grown);
        float slow = c->hRate > 1e-6f ? (1.0f - e * (ux * c->hDirX + uz * c->hDirZ)) / (c->hRate * (1.0f - e)) : 1e9f;
        if (_p.heat)
        {
            // (physics step 6) the ray speed with the backing floor, less
            // the loss: a cell that cannot carry the fire this way breaks it
            const float v = RaySpeed(c->hRate, c->hDirX, c->hDirZ, e, ux, uz, CutOf(*c));
            if (v <= 1e-6f)
                return false;
            slow = 1.0f / v;
        }
        run += (s1 - s0) * slow;
        if (s0 < nearM)
            runNear += (std::min(s1, nearM) - s0) * slow;
        if (last || s1 >= len)
            return true;
        s0 = s1;
        if (tx < tz)
        {
            i += stepI;
            tx += stepX;
        }
        else
        {
            j += stepJ;
            tz += stepZ;
        }
    }
    return false;
}

const Cell* FireGrid::RoadBetween(const Cell& a, const Cell& b, float ax, float az, float bx, float bz) const
{
    for (const Cell* r : {&a, &b})
    {
        if (r->roadHalfM <= 0.0f)
            continue;
        const float nrx = r->roadDZ, nrz = -r->roadDX;
        const float sa = (ax - r->roadX) * nrx + (az - r->roadZ) * nrz;
        const float sb = (bx - r->roadX) * nrx + (bz - r->roadZ) * nrz;
        if (sa * sb < 0.0f || std::fabs(sa) < r->roadHalfM || std::fabs(sb) < r->roadHalfM)
            return r;
    }
    return nullptr;
}

void FireGrid::GapReach(const Cell& g, const Cell& road, float wind10X, float wind10Z, float& gapEff,
                        float& reach) const
{
    const float u10 = std::sqrt(wind10X * wind10X + wind10Z * wind10Z);
    const float nrx = road.roadDZ, nrz = -road.roadDX;
    const float cosWN = u10 > 1e-3f ? (wind10X * nrx + wind10Z * nrz) / u10 : 1.0f;
    gapEff = GapAlongWindM(2.0f * road.roadHalfM, cosWN);
    const float waf = g.sheltered ? 0.15f : Model(g.model).waf;
    reach = FlameReachM(g.flameM, FlameTiltRad(waf * u10, g.flameM));
}

bool FireGrid::Burnable(const Cell& c) const
{
    return c.model != 0 && _surface[c.model].burns && (!_p.heat || c.cover >= kCoverMin);
}

float FireGrid::ReachToward(const Cell& g, float dirX, float dirZ, float wind10X, float wind10Z) const
{
    // The front that way: the giver's ellipse's normal speed there at its
    // build-up (a head's toward the wind, a flank's across it), its
    // intensity from that and its cover, Byram's flame from that.
    const float now = static_cast<float>(_stats.simTime);
    const float grown = std::max(BuildUp(g.fireAge0 + std::max(0.0f, now - g.entryTime), _p.buildUpPerMin), 0.02f);
    const LossCut cut = CutOf(g); // (physics step 6)
    const float v = FrontSpeed(std::max(g.hRate, 1e-3f), g.hDirX, g.hDirZ, EccAt(g, grown), dirX, dirZ, &cut) * grown;
    const float flame = FlameLengthM(IntensityAt(_surface[g.model], v) * CoverShare(g, _p.heat));
    // Leaned by the midflame wind only as far as the wind blows that way (an
    // upright flame reaches its depth alone).
    const float u10 = std::sqrt(wind10X * wind10X + wind10Z * wind10Z);
    const float waf = g.sheltered ? 0.15f : Model(g.model).waf;
    const float lean = u10 > 1e-3f ? std::max(0.0f, (wind10X * dirX + wind10Z * dirZ) / u10) : 0.0f;
    return flame * std::sin(FlameTiltRad(waf * u10, flame)) * lean + 0.4f * flame;
}

bool FireGrid::Bridges(const Cell& g, std::int32_t gi, std::int32_t gj, const Cell& n, std::int32_t ni, std::int32_t nj,
                       int d, float wind10X, float wind10Z)
{
    // A corner offer (the 8 directions' last 4) keeps the lattice's
    // continuity only through a burnable cell beside it; past two bare ones
    // (a one-cell bare line along the diagonal: a wall, a strip of rock) it
    // is a gap like any other.
    const bool diagonal = d >= 4;
    bool sideFuel = true;
    if (diagonal)
    {
        const Cell* a = CellAtConst(ni, gj);
        const Cell* b = CellAtConst(gi, nj);
        sideFuel = (a && Burnable(*a)) || (b && Burnable(*b));
    }
    const float gap = CrossingGapM(n.cover, diagonal, sideFuel, _p.cellM);
    if (gap <= 0.0f)
        return true;
    // Only a flaming giver's flames bridge it.
    if (gap < kNoCrossingM && g.state == CellState::Burning)
    {
        float dx = CentreX(ni) - CentreX(gi), dz = CentreZ(nj) - CentreZ(gj);
        const float dl = std::sqrt(dx * dx + dz * dz);
        dx /= dl;
        dz /= dl;
        if (ReachToward(g, dx, dz, wind10X, wind10Z) >= gap)
            return true;
    }
    _stats.bridgeFails++;
    if (diagonal && !sideFuel)
        _stats.cornerFails++;
    return false;
}

void FireGrid::RoadEmbers(Cell& g, std::int32_t gi, std::int32_t gj, const Cell& road, float wind10X, float wind10Z)
{
    // Once per cell, as its front burns out against the gap.
    if (g.gapDrawn || g.state != CellState::Burning)
        return;
    g.gapDrawn = true;
    _stats.roadDraws++;
    const float u10 = std::sqrt(wind10X * wind10X + wind10Z * wind10Z);
    if (!_p.spotting || u10 < kRoadEmberMinWindMps)
        return;
    float gapEff = 0.0f, reach = 0.0f;
    GapReach(g, road, wind10X, wind10Z, gapEff, reach);
    const float gx = CentreX(gi), gz = CentreZ(gj);
    const float nrx = road.roadDZ, nrz = -road.roadDX;
    const float sG = (gx - road.roadX) * nrx + (gz - road.roadZ) * nrz;
    const float fx = sG >= 0.0f ? -nrx : nrx, fz = sG >= 0.0f ? -nrz : nrz; // toward the far side
    // The front's intensity toward the road (a head square on, a flank along it).
    const float now = static_cast<float>(_stats.simTime);
    const float grown = std::max(BuildUp(g.fireAge0 + std::max(0.0f, now - g.entryTime), _p.buildUpPerMin), 0.02f);
    const float v = FrontSpeed(std::max(g.hRate, 1e-3f), g.hDirX, g.hDirZ, EccAt(g, grown), fx, fz) * grown;
    // (Bug C: the world's with heat on; dynamic moisture: the giver's class)
    const float pig = GridEmberChance(MoistureOf(g).m1h, _p.heat);
    const float rate = RoadEmberRate(IntensityAt(Surf(g), v), u10, gapEff, reach, pig);
    if (Rand() >= 1.0f - std::exp(-kRoadFrontM * rate))
        return;
    // A spot fire 1 to 5 m past the far edge, up to 3 m along the road, 5 to 25 s on.
    const float footX = gx - sG * nrx, footZ = gz - sG * nrz;
    const float across = road.roadHalfM + 1.0f + 4.0f * Rand(), along = 3.0f * (2.0f * Rand() - 1.0f);
    _pending.push_back({footX + fx * across + road.roadDX * along, footZ + fz * across + road.roadDZ * along,
                        now + 5.0f + 20.0f * Rand()});
    _stats.roadEmbers++;
}

// ---- (Params::heat, physics step 8) gaps crossed by heat ----
void FireGrid::TakeGapEvents(std::vector<GapEvent>& out)
{
    out.insert(out.end(), _gapEvents.begin(), _gapEvents.end());
    _gapEvents.clear();
}

void FireGrid::QueueSpot(float x, float z, double t, float u, SpotChance kind, float scale)
{
    if (_replica)
        return;
    PendingSpot p;
    p.x = x;
    p.z = z;
    p.t = static_cast<float>(t);
    p.queued = true;
    p.u = u;
    p.scale = scale;
    p.chance = static_cast<std::uint8_t>(kind);
    _pending.push_back(p);
    _stats.queuedSpots++;
    _queuedWaiting++;
}

const Cell* FireGrid::CellAtPoint(float x, float z, bool classify)
{
    return classify ? CellAt(IndexOf(x), IndexOf(z), true) : CellAtConst(IndexOf(x), IndexOf(z));
}

const std::vector<WallPiece>* FireGrid::WallsOf(std::int32_t i, std::int32_t j) const
{
    const auto it = _walls.find(GapCellKey(i, j));
    return it == _walls.end() ? nullptr : &it->second;
}

const WallPiece* FireGrid::WallBetween(const Cell& a, std::int32_t ai, std::int32_t aj, const Cell& b, std::int32_t bi,
                                       std::int32_t bj) const
{
    const float ax = CentreX(ai), az = CentreZ(aj), bx = CentreX(bi), bz = CentreZ(bj);
    for (int k = 0; k < 2; ++k)
    {
        if (!(k == 0 ? a.walls : b.walls))
            continue;
        if (const std::vector<WallPiece>* ws = k == 0 ? WallsOf(ai, aj) : WallsOf(bi, bj))
            for (const WallPiece& w : *ws)
                if (SegmentsCross(ax, az, bx, bz, w.x0, w.z0, w.x1, w.z1))
                    return &w;
    }
    return nullptr;
}

FireGrid::GapGeom FireGrid::RoadGap(const Cell& road, float gx, float gz) const
{
    GapGeom gg;
    const float nrx = road.roadDZ, nrz = -road.roadDX;
    const float sG = (gx - road.roadX) * nrx + (gz - road.roadZ) * nrz;
    gg.nX = sG >= 0.0f ? -nrx : nrx;
    gg.nZ = sG >= 0.0f ? -nrz : nrz;
    gg.uX = road.roadDX;
    gg.uZ = road.roadDZ;
    gg.footX = gx - sG * nrx;
    gg.footZ = gz - sG * nrz;
    gg.halfM = road.roadHalfM;
    return gg;
}

FireGrid::GapGeom FireGrid::WallGap(const WallPiece& w, float gx, float gz) const
{
    GapGeom gg;
    const float dx = w.x1 - w.x0, dz = w.z1 - w.z0;
    const float len = std::sqrt(dx * dx + dz * dz);
    gg.uX = len > 1e-4f ? dx / len : 1.0f;
    gg.uZ = len > 1e-4f ? dz / len : 0.0f;
    const float t = std::clamp((gx - w.x0) * gg.uX + (gz - w.z0) * gg.uZ, 0.0f, len);
    gg.footX = w.x0 + gg.uX * t;
    gg.footZ = w.z0 + gg.uZ * t;
    const float nrx = gg.uZ, nrz = -gg.uX;
    const float sG = (gx - gg.footX) * nrx + (gz - gg.footZ) * nrz;
    gg.nX = sG >= 0.0f ? -nrx : nrx;
    gg.nZ = sG >= 0.0f ? -nrz : nrz;
    gg.halfM = std::max(w.halfThickM, 0.05f);
    gg.wall = true;
    gg.topM = w.topM;
    return gg;
}

bool FireGrid::TreesUpwind(std::int32_t gi, std::int32_t gj, float wind10X, float wind10Z) const
{
    const float u10 = std::sqrt(wind10X * wind10X + wind10Z * wind10Z);
    const float ux = u10 > 1e-3f ? wind10X / u10 : 0.0f, uz = u10 > 1e-3f ? wind10Z / u10 : 0.0f;
    const float cx = CentreX(gi), cz = CentreZ(gj);
    // its own cell, the cells one and two upwind, and either side of the first
    for (float d = 0.0f; d <= kGapTreesUpwindM; d += _p.cellM)
        for (int side = -1; side <= 1; ++side)
        {
            if (side != 0 && (d <= 0.0f || d > _p.cellM))
                continue;
            const float px = cx - ux * d - uz * _p.cellM * static_cast<float>(side);
            const float pz = cz - uz * d + ux * _p.cellM * static_cast<float>(side);
            const Cell* k = CellAtConst(IndexOf(px), IndexOf(pz));
            if (k && k->state != CellState::Unknown && (k->canopy || k->treeH > 0.0f))
                return true;
        }
    return false;
}

bool FireGrid::GapFace(Cell& g, std::int32_t gi, std::int32_t gj, const GapGeom& gg, float wind10X, float wind10Z)
{
    const float now = static_cast<float>(_stats.simTime);
    const float cx = CentreX(gi), cz = CentreZ(gj);
    // The far edge's fuel: the first burnable cell straight across from the
    // giver (a road cell's verge is its bare square's, not fuel), within a
    // cell of the edge.
    const float pfX = gg.footX + gg.nX * gg.halfM, pfZ = gg.footZ + gg.nZ * gg.halfM;
    Cell* r = nullptr;
    std::int32_t ri = 0, rj = 0;
    for (float in : {1.0f, 0.5f * _p.cellM + 1.0f})
    {
        ri = IndexOf(pfX + gg.nX * in);
        rj = IndexOf(pfZ + gg.nZ * in);
        if (ri == gi && rj == gj)
            continue;
        Cell* k = CellAt(ri, rj, true);
        if (k && k->model)
        {
            r = k;
            break;
        }
    }
    // The near edge (the bare surface's, the wall's face) off the giver's centre.
    const float pnX = gg.footX - gg.nX * gg.halfM, pnZ = gg.footZ - gg.nZ * gg.halfM;
    // The front toward the gap now: its normal speed that way at its
    // build-up now (a head's square on, a flank's along it).
    const float grown = std::max(BuildUp(g.fireAge0 + std::max(0.0f, now - g.entryTime), _p.buildUpPerMin), 0.02f);
    const float vn =
        std::max(FrontSpeed(std::max(g.hRate, 1e-3f), g.hDirX, g.hDirZ, EccAt(g, grown), gg.nX, gg.nZ) * grown, 0.004f);
    // When its front reaches the near edge: its planar front's, else (a
    // point start) its anchor's distance at that speed; never before it caught.
    float edgeT = 0.0f;
    if (g.crossSec > 0.0f && (g.frontX != 0.0f || g.frontZ != 0.0f))
        edgeT = g.centreTime + ((pnX - cx) * g.frontX + (pnZ - cz) * g.frontZ) / std::max(g.rateMps, 0.004f);
    else
    {
        const float ax = pnX - g.anchor.cx, az = pnZ - g.anchor.cz, bx = cx - g.anchor.cx, bz = cz - g.anchor.cz;
        edgeT = g.centreTime + (std::sqrt(ax * ax + az * az) - std::sqrt(bx * bx + bz * bz)) / vn;
    }
    edgeT = std::max(edgeT, g.entryTime);
    const SurfaceFire& sf = Surf(g);
    const float tr = std::max(sf.residenceSec, 1.0f);
    // Its one ember draw, once its flames stand at the near edge.
    if (!g.gapDrawn && now >= edgeT)
        GapEmbers(g, gi, gj, gg, r, vn, edgeT, wind10X, wind10Z);
    if (now > edgeT + tr)
        return false; // its flames at the edge are out
    // The far edge's fine fuel.
    if (!r || r->state != CellState::Unburnt || !Surf(*r).burns)
        return true;
    const float intensity = IntensityAt(sf, vn) * CoverShare(g, _p.heat);
    const float l0 = FlameLengthM(intensity);
    // Its flame now: at full length while its front comes, then at the edge
    // for the residence time, falling as the fuel burns out (L ~ I^0.46).
    const float flame = now < edgeT ? l0 : l0 * std::pow(std::max(0.0f, 1.0f - (now - edgeT) / tr), 0.46f);
    const float shortM = std::max(0.0f, (edgeT - now) * vn); // the front still short of the near edge
    if (flame < 0.05f || shortM > 4.0f * l0 + 10.0f)
        return true;
    const float u10 = std::sqrt(wind10X * wind10X + wind10Z * wind10Z);
    const float waf = g.sheltered ? 0.15f : Model(g.model).waf;
    GapFlame fl;
    fl.flameM = flame;
    fl.tiltRad = FlameTiltRad(waf * u10, flame);
    fl.lean = u10 > 1e-3f ? (wind10X * gg.nX + wind10Z * gg.nZ) / u10 : 0.0f;
    fl.leanAlong = u10 > 1e-3f ? (wind10X * gg.uX + wind10Z * gg.uZ) / u10 : 0.0f;
    fl.depthM = std::clamp(vn * tr, 0.2f, _p.cellM);
    fl.widthM = _p.cellM;
    fl.emissiveKwM2 = FlameEmissive(kGapFlameK, fl.depthM);
    // (a wall: its face where the near edge is, its top; the receiver at its far face)
    const GapFlux q = GapFluxAt(fl, shortM + 2.0f * gg.halfM, kGapRecvYM, gg.wall ? shortM : -1.0f, gg.topM);
    // (cap) in its flame the contact is the total (its own radiation is in
    // Frankman's 80 to 130 kW/m2), not contact plus radiation
    const float total = q.qContact > 0.0f ? std::max(q.qContact, q.qRad) : q.qRad;
    if (total <= 0.01f)
        return true;
    const std::uint64_t key = GapCellKey(ri, rj);
    auto it = _gapIndex.find(key);
    if (it == _gapIndex.end())
    {
        it = _gapIndex.emplace(key, _gaps.size()).first;
        _gaps.push_back(GapLedger());
        _gaps.back().key = {ri, rj};
    }
    GapLedger& e = _gaps[it->second];
    // (a giver meets one road through several neighbours: its heat once a step)
    const std::uint64_t giver = GapCellKey(gi, gj);
    if (e.stepTouched == static_cast<std::uint32_t>(_stats.steps) && e.lastGiver == giver)
        return true;
    e.lastGiver = giver;
    const float wafR = r->sheltered ? 0.15f : Model(r->model).waf;
    e.law = FineFuelLaw(std::max(Model(r->model).w1h * kTonsPerAcreKgM2, 0.02f), MoistureOf(*r).m1h,
                        wafR * u10 * _midflameK);
    const std::uint32_t step = static_cast<std::uint32_t>(_stats.steps);
    if (e.stepTouched != step)
    {
        e.stepTouched = step;
        e.qRad = e.qCon = 0.0f;
        e.qBest = -1.0f;
        e.pilot = false;
    }
    // (cap) the givers' flames in random overlap (HeatField.hpp's
    // CombineRadiation at sigma Tf^4), not summed past their black body
    e.qRad = CombineRadiation(e.qRad, q.qRad, RadiantBlackKwM2(fl.emissiveKwM2));
    e.qCon = std::max(e.qCon, q.qContact);
    e.pilot = e.pilot || q.pilot;
    if (total > e.qBest)
    {
        e.qBest = total;
        e.edgeX = gg.footX + gg.nX * gg.halfM;
        e.edgeZ = gg.footZ + gg.nZ * gg.halfM;
        e.uX = gg.uX;
        e.uZ = gg.uZ;
        e.edgeT = edgeT;
        e.gapM = 2.0f * gg.halfM;
        e.intensityKwM = intensity;
    }
    return true;
}

void FireGrid::GapEmbers(Cell& g, std::int32_t gi, std::int32_t gj, const GapGeom& gg, const Cell* far, float vn,
                         float edgeT, float wind10X, float wind10Z)
{
    g.gapDrawn = true;
    _stats.gapFaces++;
    const float u10 = std::sqrt(wind10X * wind10X + wind10Z * wind10Z);
    if (!_p.spotting || u10 < 1e-3f)
        return;
    const float cosHead = (wind10X * gg.nX + wind10Z * gg.nZ) / u10;
    const float intensity = IntensityAt(Surf(g), vn) * CoverShare(g, _p.heat);
    // the receptive fuel's moisture: the far side's (its class), else the giver's
    const float m1h = far && far->state != CellState::Unknown ? MoistureOf(*far).m1h : MoistureOf(g).m1h;
    const float gapAlong = gg.wall ? kGapEmberRefM : GapAlongWindM(2.0f * gg.halfM, cosHead);
    const float per100 = GapEmberPer100(intensity, m1h, TreesUpwind(gi, gj, wind10X, wind10Z), gapAlong, cosHead);
    GapEvent face;
    face.t = _stats.simTime;
    face.x = gg.footX;
    face.z = gg.footZ;
    face.how = GapHow::Face;
    face.wall = gg.wall;
    face.delaySec = static_cast<float>(_stats.simTime) - edgeT;
    face.gapM = 2.0f * gg.halfM;
    face.intensityKwM = intensity;
    face.per100 = per100;
    face.cosHead = cosHead;
    if (per100 <= 0.0f)
    {
        _gapEvents.push_back(face);
        return;
    }
    _stats.gapDraws++;
    face.thrown = Rand() < GapEmberCellChance(per100, _p.cellM);
    _gapEvents.push_back(face);
    if (!face.thrown)
        return;
    // A brand lands 1 to 5 m past the far edge, up to 3 m along it, 5 to 25 s
    // on (the consult: within 5 to 30 s of the head's arrival).
    const float now = static_cast<float>(_stats.simTime);
    const float across = gg.halfM + 1.0f + 4.0f * Rand(), along = 3.0f * (2.0f * Rand() - 1.0f);
    PendingSpot p;
    p.x = gg.footX + gg.nX * across + gg.uX * along;
    p.z = gg.footZ + gg.nZ * across + gg.uZ * along;
    p.t = now + 5.0f + 20.0f * Rand();
    p.gap = true;
    p.wall = gg.wall;
    p.edgeT = edgeT;
    p.gapM = 2.0f * gg.halfM;
    p.intensityKwM = intensity;
    _pending.push_back(p);
    _stats.gapEmbers++;
}

void FireGrid::GapLedgers()
{
    const float now = static_cast<float>(_stats.simTime);
    const std::uint32_t step = static_cast<std::uint32_t>(_stats.steps);
    for (std::size_t k = 0; k < _gaps.size();)
    {
        GapLedger& e = _gaps[k];
        Cell* r = CellAt(e.key.i, e.key.j, false);
        bool drop = !r || r->state != CellState::Unburnt;
        if (!drop)
        {
            const bool touched = e.stepTouched == step;
            // (cap) contact or the radiation, the larger (not both)
            const float q = touched ? (e.qCon > 0.0f ? std::max(e.qCon, e.qRad) : e.qRad) : 0.0f;
            if (touched)
            {
                e.eRad += e.qRad * _p.stepSec;
                e.eCon += e.qCon * _p.stepSec;
                e.qPeak = std::max(e.qPeak, q);
            }
            if (StepLedger(e.st, e.law, q, touched && e.pilot, _p.stepSec))
            {
                // It lights as a young line along the far edge, through its
                // centre's foot on it.
                const float rx = CentreX(e.key.i), rz = CentreZ(e.key.j);
                const float s = (rx - e.edgeX) * e.uX + (rz - e.edgeZ) * e.uZ;
                const Anchor line{e.edgeX + e.uX * s,
                                  e.edgeZ + e.uZ * s,
                                  e.uX,
                                  e.uZ,
                                  0.5f * _p.cellM,
                                  now,
                                  0.0f,
                                  ++_anchorIds,
                                  true,
                                  0.0f};
                if (CatchLine(e.key.i, e.key.j, *r, line))
                {
                    const bool contact = e.eCon >= e.eRad;
                    if (contact)
                        _stats.gapContact++;
                    else
                        _stats.gapRadiation++;
                    GapEvent ev;
                    ev.t = _stats.simTime;
                    ev.x = line.cx;
                    ev.z = line.cz;
                    ev.how = contact ? GapHow::Contact : GapHow::Radiation;
                    ev.delaySec = now - e.edgeT;
                    ev.gapM = e.gapM;
                    ev.intensityKwM = e.intensityKwM;
                    ev.qPeakKwM2 = e.qPeak;
                    _gapEvents.push_back(ev);
                }
                drop = true;
            }
            else if (!touched && e.st.acc <= 1e-3f)
                drop = true;
        }
        if (drop)
        {
            _gapIndex.erase(GapCellKey(e.key.i, e.key.j));
            if (k + 1 < _gaps.size())
            {
                _gaps[k] = _gaps.back();
                _gapIndex[GapCellKey(_gaps[k].key.i, _gaps[k].key.j)] = k;
            }
            _gaps.pop_back();
            continue;
        }
        ++k;
    }
}

bool FireGrid::CatchLine(std::int32_t i, std::int32_t j, Cell& c, const Anchor& line)
{
    if (!Admit(c))
        return false;
    c.anchor = line;
    SeedFields(i, j, c);
    Light(i, j, c);
    _seedFix.push_back({i, j});
    return true;
}

void FireGrid::Pending()
{
    const float now = static_cast<float>(_stats.simTime);
    std::size_t w = 0;
    for (std::size_t r = 0; r < _pending.size(); ++r)
    {
        const PendingSpot p = _pending[r];
        if (p.t > now)
        {
            _pending[w++] = p;
            continue;
        }
        if (p.queued)
            _queuedWaiting--;
        // (Params::heat, route) a gap's brand on a roof, a car, a bush: the
        // receptor's, not the grass's
        if (p.gap && _brandHook && _brandHook(p.x, p.z, static_cast<double>(p.t)))
        {
            _stats.brandsTaken++;
            continue;
        }
        // A spot fire starts young (its build-up ahead of it), as a point.
        const std::int32_t i = IndexOf(p.x), j = IndexOf(p.z);
        Cell* c = CellAt(i, j, true);
        if (c && c->model && p.queued && p.chance != static_cast<std::uint8_t>(SpotChance::Certain))
        {
            // (route) its chance by the fuel it landed in
            const float m = MoistureOf(*c).m1h;
            const float pc = p.chance == static_cast<std::uint8_t>(SpotChance::Glowing) ? GlowingBrandChance(m)
                                                                                        : EmberIgnitionChance(m);
            if (p.u >= pc * p.scale * CoverShare(*c, true))
                continue;
        }
        if (c && c->model && CatchPoint(i, j, *c, p.x, p.z, 0.0f))
        {
            if (p.queued)
                _stats.queuedLit++;
            else if (!p.gap)
                _stats.roadSpots++;
            else
            {
                // (physics step 8) a brand across a gap lit
                _stats.gapSpots++;
                GapEvent e;
                e.t = _stats.simTime;
                e.x = p.x;
                e.z = p.z;
                e.how = GapHow::Ember;
                e.wall = p.wall;
                e.delaySec = now - p.edgeT;
                e.gapM = p.gapM;
                e.intensityKwM = p.intensityKwM;
                _gapEvents.push_back(e);
            }
        }
    }
    _pending.resize(w);
}

void FireGrid::Torches(float wind10X, float wind10Z)
{
    const double now = _stats.simTime;
    const float u10 = std::sqrt(wind10X * wind10X + wind10Z * wind10Z);
    // The fine fuel's ignition chance for a landing ember (after Schroeder
    // 1969; Bug C: the world's with heat on).
    const float pig = GridEmberChance(_p.moisture.m1h, _p.heat);
    std::size_t w = 0;
    int burningNow = 0;
    for (std::size_t r = 0; r < _torches.size(); ++r)
    {
        const Key key = _torches[r];
        Cell* c = CellAt(key.i, key.j, false);
        if (!c || !c->torching)
            continue;
        const float age = TorchAgeAt(*c, now);
        const float torchSec = TorchSecOf(*c);
        if (age >= kTorchDelaySec + torchSec)
            continue; // its torch is over
        _torches[w++] = key;
        // (Stats::torchingNow) its crown in flame this step
        if (TorchShape(*c, age) > 0.0f)
            burningNow++;
        // Embers only while the crown torches, kSpotEmbersPerTree over its torch.
        if (!_p.spotting || u10 <= kSpotMinWindMps || TorchShape(*c, age) <= 0.0f)
            continue;
        if (_p.heat)
        {
            // (route) its brands as the field's: their count by the wind and
            // its crown flame, landing glowing, lighting by the receptive
            // fuel's cover and moisture (GlowingBrandChance)
            float fullM = 0.0f;
            int group = 1;
            TorchFlameM(*c, key.i, key.j, &fullM, &group);
            // (step 16) its own crown's brands, lofted farther by the group
            const float ownM = c->olive ? fullM : std::max(0.0f, TorchRatio(1) - kTorchFootShare) * c->treeH;
            const float loft = std::pow(static_cast<float>(std::min(group, kTorchGroupLoftMaxN)), kTorchGroupLoftExp);
            const float n = TorchBrandCount(u10, ownM);
            if (Rand() >= std::min(n / torchSec * _p.stepSec, 1.0f))
                continue;
            _stats.embers++;
            _stats.torchBrands++;
            const float cap = AlbiniTorchSpotMaxM(c->treeH, u10);
            const float u1 = std::max(Rand(), 1e-6f), u2 = Rand();
            const float nrm = std::sqrt(-2.0f * std::log(u1)) * std::cos(6.2831853f * u2);
            const float dist = std::min(cap, loft * TorchBrandMedianM(u10) * std::exp(TorchBrandSigma(u10) * nrm));
            const float side = (Rand() - 0.5f) * 0.4f;
            const float wx = wind10X / u10, wz = wind10Z / u10;
            const float tx = CentreX(key.i) + c->treeOX + (wx - wz * side) * dist;
            const float tz = CentreZ(key.j) + c->treeOZ + (wz + wx * side) * dist;
            const float roll = Rand();
            if (_brandHook && _brandHook(tx, tz, now))
            {
                _stats.brandsTaken++;
                continue;
            }
            const std::int32_t ti = IndexOf(tx), tj = IndexOf(tz);
            Cell* tc = CellAt(ti, tj, true);
            if (!tc || !tc->model)
                continue;
            if (roll >= GlowingBrandChance(MoistureOf(*tc).m1h) * CoverShare(*tc, true))
                continue;
            if (CatchPoint(ti, tj, *tc, tx, tz, 0.0f))
            {
                _stats.spots++;
                _stats.torchSpots++;
                _stats.spotMaxM = std::max(_stats.spotMaxM, dist);
            }
            continue;
        }
        if (Rand() >= kSpotEmbersPerTree / torchSec * _p.stepSec)
            continue;
        _stats.embers++;
        const float cap = AlbiniTorchSpotMaxM(c->treeH, u10);
        const float u1 = Rand(), u2 = Rand();
        const float dist = SpotDistanceM(cap, 1.0f - u1, u2);
        const float side = (Rand() - 0.5f) * 0.4f;
        const float wx = wind10X / u10, wz = wind10Z / u10;
        const float tx = CentreX(key.i) + c->treeOX + (wx - wz * side) * dist;
        const float tz = CentreZ(key.j) + c->treeOZ + (wz + wx * side) * dist;
        const std::int32_t ti = IndexOf(tx), tj = IndexOf(tz);
        // (dynamic moisture) with the classes on, the chance of the fuel it
        // lands in (its cell classed first; the draws keep their order)
        Cell* tc = _nCls > 0 ? CellAt(ti, tj, true) : nullptr;
        const float pigHere = tc ? GridEmberChance(MoistureOf(*tc).m1h, _p.heat) : pig;
        if (Rand() >= pigHere)
            continue;
        if (!tc)
            tc = CellAt(ti, tj, true);
        // A spot fire starts young (its build-up ahead of it), round, from where it landed.
        if (tc && tc->model && CatchPoint(ti, tj, *tc, tx, tz, 0.0f))
        {
            _stats.spots++;
            _stats.spotMaxM = std::max(_stats.spotMaxM, dist);
        }
    }
    _torches.resize(w);
    _stats.torchingNow = burningNow;
    _stats.torchingPeak = std::max(_stats.torchingPeak, burningNow);
}

void FireGrid::FillFront(const Cell& c, std::int32_t i, std::int32_t j, BurningView& v) const
{
    v.x = CentreX(i);
    v.z = CentreZ(j);
    v.y = c.heightM;
    const double now = DisplayTime();
    // The planar front across the cell: its head phase, or an ignition line
    // cell's backing phase once the head's window is over.
    v.backing = c.hasBack && now >= static_cast<double>(c.igniteTime) + c.flameSec;
    if (v.backing)
    {
        v.age = static_cast<float>(now - static_cast<double>(c.backIgnite));
        v.life = std::max(c.backFlameSec - _p.stepSec, 0.5f);
        v.crossSec = std::min(c.backCross, v.life);
        v.frontX = c.backX;
        v.frontZ = c.backZ;
        v.rateMps = c.backRate;
    }
    else
    {
        v.age = static_cast<float>(now - static_cast<double>(c.igniteTime));
        v.life = std::max(c.flameSec - _p.stepSec, 0.5f);
        v.crossSec = std::min(c.crossSec, v.life);
        v.frontX = c.frontX;
        v.frontZ = c.frontZ;
        v.rateMps = c.rateMps;
    }
    v.residenceSec = Surf(c).residenceSec;
    // The front across the cell: near a seed (a point, an area, the ignition
    // line) the seed's own field, through the cell's ellipse, matched to the
    // centre's arrival (a young fire is round, a line two-sided); elsewhere
    // the planar front through the centre's arrival square to its normal
    // (its neighbours' planes meet it, so the drawn front runs on).
    // (the dance fix) A point's drawn age never goes back: the ellipse is the
    // cell's head as it caught (FreezeDrawnHead: its head now followed the
    // wandering wind and swung the ellipse round its anchor, so the ground
    // unburnt and the flames jumped back where it withdrew), and the
    // build-up's share is the one when the front passed the centre behind
    // it (gGrown; the share now shrank the ages there as it grew) and the
    // one now ahead of it (gGrownAhead: it only brings the arrival sooner).
    v.planar = true;
    v.ageC = static_cast<float>(now - static_cast<double>(c.centreTime));
    v.ancRadius = c.anchor.radiusM;
    v.ancX = c.anchor.cx - v.x;
    v.ancZ = c.anchor.cz - v.z;
    v.ancUX = c.anchor.ux;
    v.ancUZ = c.anchor.uz;
    v.ancHalf = c.anchor.halfM;
    const float grownNow =
        std::max(BuildUp(c.anchor.age + std::max(0.0f, static_cast<float>(now - static_cast<double>(c.anchor.t))),
                         _p.buildUpPerMin),
                 0.02f);
    const float grown =
        std::max(BuildUp(c.anchor.age + std::max(0.0f, c.centreTime - c.anchor.t), _p.buildUpPerMin), 0.02f);
    v.gRate = std::max(c.drawRate, 1e-3f);
    v.gDirX = c.drawDirX;
    v.gDirZ = c.drawDirZ;
    v.gEcc = EccentricityOf(1.0f + (c.drawLB - 1.0f) * std::clamp(grownNow, 0.0f, 1.0f));
    v.gGrown = grown;
    v.gGrownAhead = std::max(grownNow, grown);
    Anchor a = c.anchor;
    a.cx = v.ancX;
    a.cz = v.ancZ;
    float qx = 0.0f, qz = 0.0f;
    const float gc = AnchorGauge(a, -v.ancX, -v.ancZ, v.gRate, v.gDirX, v.gDirZ, v.gEcc, &qx, &qz);
    v.gRun = gc + v.ageC * (v.ageC > 0.0f ? v.gGrownAhead : grown);
    const float qd = std::sqrt((v.ancX + qx) * (v.ancX + qx) + (v.ancZ + qz) * (v.ancZ + qz));
    v.exact = c.anchor.seed && qd <= kSeedExactM + c.anchor.radiusM;
    if (_p.heat && v.exact)
    {
        // (Params::heat, faults fix05) A seed's own field runs on the seed's
        // clock: the equilibrium seconds its fire has run since it started
        // (BuildUpRun, as Consider offers by), never the centre's arrival run
        // back at the centre's share. That arrival was made when the cell
        // caught, with the young fire's round ellipse, so a seed off the
        // centre (a point on a cell's edge, the cell beside it caught at
        // once) had its run tens of equilibrium seconds ahead: the drawn
        // burn ran out 8 to 12 m in its first half minute and then stood
        // still for a minute or two while the fire caught up with it.
        const float since = static_cast<float>(now - static_cast<double>(c.anchor.t));
        v.gRun = since > 0.0f ? BuildUpRun(c.anchor.age, since, _p.buildUpPerMin)
                              : since * std::max(BuildUp(c.anchor.age, _p.buildUpPerMin), 0.02f);
    }
    // The arrival field round it: its own centre's and its neighbours'
    // (caught or offered: their drawn arrival, DrawnArrivalOf; bare ground:
    // its own, never drawn there; else one cell on at its own speed, a cell
    // not looked at yet too, not as bare ground).
    v.grid = true;
    const float vC = std::max(c.rateMps, 0.004f);
    for (int dj = -1; dj <= 1; ++dj)
        for (int di = -1; di <= 1; ++di)
        {
            const Cell* k = (di || dj) ? CellAtConst(i + di, j + dj) : &c;
            float age = v.ageC;
            double t = 0.0;
            if (k == &c || (k && k->state != CellState::Unknown && k->model == 0))
                age = v.ageC;
            else if (k && DrawnArrivalOf(*k, now, t))
                age = static_cast<float>(now - t);
            else
                age = v.ageC - _p.cellM * std::sqrt(static_cast<float>(di * di + dj * dj)) / vC;
            v.nbAge[(dj + 1) * 3 + di + 1] = age;
        }
    if (c.roadHalfM > 0.0f)
    {
        v.roadX = c.roadX - v.x;
        v.roadZ = c.roadZ - v.z;
        v.roadDX = c.roadDX;
        v.roadDZ = c.roadDZ;
        v.roadHalf = c.roadHalfM;
        v.roadSide = (-v.roadX) * v.roadDZ - (-v.roadZ) * v.roadDX >= 0.0f ? 1.0f : -1.0f;
    }
    // (Params::heat, physics step 8) its walls, the pieces in line joined
    v.walls = 0;
    if (c.walls)
        if (const std::vector<WallPiece>* ws = WallsOf(i, j))
            for (const WallPiece& w : *ws)
            {
                float ax = w.x0 - v.x, az = w.z0 - v.z, bx = w.x1 - v.x, bz = w.z1 - v.z;
                const float len = std::sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
                if (len < 1e-3f)
                    continue;
                const float ux = (bx - ax) / len, uz = (bz - az) / len;
                // its face on the centre's side (the flames stop there, not
                // inside the stone)
                const float side = -(ax * uz - az * ux);
                if (std::fabs(side) > w.halfThickM)
                {
                    const float sx = (side > 0.0f ? 1.0f : -1.0f) * w.halfThickM;
                    ax += uz * sx;
                    az -= ux * sx;
                    bx += uz * sx;
                    bz -= ux * sx;
                }
                bool joined = false;
                for (int k = 0; k < v.walls && !joined; ++k)
                {
                    const float kx = v.wallBX[k] - v.wallAX[k], kz = v.wallBZ[k] - v.wallAZ[k];
                    const float kl = std::sqrt(kx * kx + kz * kz);
                    const float kux = kx / kl, kuz = kz / kl;
                    // in line: within 10 degrees and half a metre of its line
                    const float off = std::fabs((ax - v.wallAX[k]) * kuz - (az - v.wallAZ[k]) * kux);
                    if (std::fabs(ux * kuz - uz * kux) > 0.17f || off > 0.5f)
                        continue;
                    const float s0 = (ax - v.wallAX[k]) * kux + (az - v.wallAZ[k]) * kuz;
                    const float s1 = (bx - v.wallAX[k]) * kux + (bz - v.wallAZ[k]) * kuz;
                    const float lo = std::min(0.0f, std::min(s0, s1)), hi = std::max(kl, std::max(s0, s1));
                    const float x0 = v.wallAX[k], z0 = v.wallAZ[k];
                    v.wallAX[k] = x0 + kux * lo;
                    v.wallAZ[k] = z0 + kuz * lo;
                    v.wallBX[k] = x0 + kux * hi;
                    v.wallBZ[k] = z0 + kuz * hi;
                    joined = true;
                }
                if (!joined && v.walls < 2)
                {
                    v.wallAX[v.walls] = ax;
                    v.wallAZ[v.walls] = az;
                    v.wallBX[v.walls] = bx;
                    v.wallBZ[v.walls] = bz;
                    v.walls++;
                }
            }
    v.roadSides = c.roadSides;
    v.bareSides = c.bareSides;
    v.builtSides = c.builtSides;
}

void FireGrid::FillView(const Cell& c, std::int32_t i, std::int32_t j, BurningView& v) const
{
    FillFront(c, i, j, v);
    v.strength = StrengthOf(c);
    const float flame = v.backing ? c.backFlameM : c.flameM;
    v.flameM = flame * (0.3f + 0.7f * v.strength);
    v.flameMaxM = flame;
    v.intensityKwM = v.backing ? c.backIntensityKwM : c.intensityKwM;
    v.shrubH = c.shrubH;
    v.model = c.model;
    v.torching = c.torching;
    v.crownRun = c.crownRun;
    v.sheltered = c.sheltered;
    v.treeH = c.treeH;
    v.treeOX = c.treeOX;
    v.treeOZ = c.treeOZ;
    if (c.torching)
    {
        v.torchAge = TorchAgeOf(c);
        v.torchSec = TorchSecOf(c);
        v.torchM = TorchFlameM(c, i, j, &v.torchMaxM);
    }
}

void FireGrid::CollectBurning(std::vector<BurningView>& out) const
{
    out.clear();
    out.reserve(_flaming.size());
    for (const Key& k : _flaming)
    {
        const Cell* c = CellAtConst(k.i, k.j);
        if (!c || c->state != CellState::Burning)
            continue;
        BurningView v;
        FillView(*c, k.i, k.j, v);
        out.push_back(v);
    }
}

void FireGrid::CollectBurntInterior(std::vector<std::pair<float, float>>& out) const
{
    out.clear();
    for (const auto& kv : _tiles)
    {
        const std::int32_t ti = static_cast<std::int32_t>(static_cast<std::uint32_t>(kv.first >> 32));
        const std::int32_t tj = static_cast<std::int32_t>(static_cast<std::uint32_t>(kv.first & 0xffffffffu));
        for (int b = 0; b < kTile; ++b)
            for (int a = 0; a < kTile; ++a)
            {
                const Cell& c = kv.second->cells[b * kTile + a];
                if (c.state != CellState::Burnt || c.roadHalfM > 0.0f)
                    continue;
                const std::int32_t i = ti * kTile + a, j = tj * kTile + b;
                bool edge = false;
                for (int dj = -1; dj <= 1 && !edge; ++dj)
                    for (int di = -1; di <= 1 && !edge; ++di)
                    {
                        const Cell* o = CellAtConst(i + di, j + dj);
                        edge = !o || (o->state != CellState::Burnt && o->state != CellState::Burning);
                    }
                if (!edge)
                    out.emplace_back(CentreX(i), CentreZ(j));
            }
    }
}

void FireGrid::CollectBurntEdges(std::vector<BurningView>& out) const
{
    out.clear();
    for (const auto& kv : _tiles)
    {
        const std::int32_t ti = static_cast<std::int32_t>(static_cast<std::uint32_t>(kv.first >> 32));
        const std::int32_t tj = static_cast<std::int32_t>(static_cast<std::uint32_t>(kv.first & 0xffffffffu));
        for (int b = 0; b < kTile; ++b)
            for (int a = 0; a < kTile; ++a)
            {
                const Cell& c = kv.second->cells[b * kTile + a];
                if (c.state != CellState::Burnt)
                    continue;
                const std::int32_t i = ti * kTile + a, j = tj * kTile + b;
                bool edge = c.roadHalfM > 0.0f;
                for (int dj = -1; dj <= 1 && !edge; ++dj)
                    for (int di = -1; di <= 1 && !edge; ++di)
                    {
                        const Cell* o = CellAtConst(i + di, j + dj);
                        edge = !o || (o->state != CellState::Burnt && o->state != CellState::Burning);
                    }
                if (!edge)
                    continue;
                BurningView v;
                FillFront(c, i, j, v);
                v.model = c.model;
                out.push_back(v);
            }
    }
}

float FireGrid::DrawnAgeAt(float x, float z) const
{
    const std::int32_t i = IndexOf(x), j = IndexOf(z);
    const Cell* c = CellAtConst(i, j);
    BurningView v;
    if (c && (c->state == CellState::Burning || c->state == CellState::Burnt))
    {
        FillFront(*c, i, j, v);
        return FrontAgeAt(v, x - v.x, z - v.z, _p.cellM);
    }
    // Bare ground never burns (a road cell's verges do, from beside it).
    if (c && c->state != CellState::Unknown && c->model == 0 && c->roadHalfM <= 0.0f)
        return -1e9f;
    // Not caught yet: a caught neighbour's front coming into it (a road
    // cell's verge burns from beside it, up to the bare edge).
    float best = -1e9f;
    for (int dj = -1; dj <= 1; ++dj)
        for (int di = -1; di <= 1; ++di)
        {
            if (di == 0 && dj == 0)
                continue;
            const Cell* o = CellAtConst(i + di, j + dj);
            if (!o || (o->state != CellState::Burning && o->state != CellState::Burnt))
                continue;
            FillFront(*o, i + di, j + dj, v);
            best = std::max(best, FrontAgeAt(v, x - v.x, z - v.z, _p.cellM));
        }
    return best;
}

bool FireGrid::ViewAt(float x, float z, BurningView& out, CellState* state) const
{
    const std::int32_t i = IndexOf(x), j = IndexOf(z);
    const Cell* c = CellAtConst(i, j);
    if (!c || c->state == CellState::Unknown)
        return false;
    out = BurningView();
    if (c->state == CellState::Burning)
        FillView(*c, i, j, out);
    else
    {
        out.x = CentreX(i);
        out.z = CentreZ(j);
        out.model = c->model;
        out.treeH = c->treeH;
        out.shrubH = c->shrubH;
    }
    if (state)
        *state = c->state;
    return true;
}

CellState FireGrid::StateAt(float x, float z) const
{
    const Cell* c = CellAtConst(IndexOf(x), IndexOf(z));
    return c ? c->state : CellState::Unknown;
}

float FireGrid::CentreAgeAt(float x, float z) const
{
    const Cell* c = CellAtConst(IndexOf(x), IndexOf(z));
    if (!c || (c->state != CellState::Burning && c->state != CellState::Burnt))
        return -1e9f;
    return static_cast<float>(DisplayTime() - static_cast<double>(c->centreTime));
}

float FireGrid::StrengthAt(float x, float z, float* flameM) const
{
    const Cell* c = CellAtConst(IndexOf(x), IndexOf(z));
    const float s = c ? StrengthOf(*c) : 0.0f;
    if (flameM)
    {
        *flameM = (c && s > 0.0f) ? c->flameM * (0.3f + 0.7f * s) : 0.0f;
        // A torching crown's flame (it reaches the men under it).
        if (c && s > 0.0f && c->torching)
            *flameM = std::max(*flameM, TorchFlameM(*c, IndexOf(x), IndexOf(z)) + kTorchFootShare * c->treeH);
    }
    return s;
}

void FireGrid::CollectBurnt(std::vector<std::pair<float, float>>& out) const
{
    out.clear();
    for (const auto& kv : _tiles)
    {
        const std::int32_t ti = static_cast<std::int32_t>(static_cast<std::uint32_t>(kv.first >> 32));
        const std::int32_t tj = static_cast<std::int32_t>(static_cast<std::uint32_t>(kv.first & 0xffffffffu));
        for (int b = 0; b < kTile; ++b)
            for (int a = 0; a < kTile; ++a)
                if (kv.second->cells[b * kTile + a].state == CellState::Burnt)
                    out.emplace_back(CentreX(ti * kTile + a), CentreZ(tj * kTile + b));
    }
}

bool FireGrid::Bounds(float& minX, float& minZ, float& maxX, float& maxZ) const
{
    if (!_haveBounds)
        return false;
    minX = _minI * _p.cellM;
    minZ = _minJ * _p.cellM;
    maxX = (_maxI + 1) * _p.cellM;
    maxZ = (_maxJ + 1) * _p.cellM;
    return true;
}

// ---- (physics step 15) saving, and the multiplayer replica ----
namespace
{
// A cell as constructed (its padding zero, as a new tile's): the delta
// reference of a tile's first saved cell, and what a cell never touched is.
const Cell& DefaultCell()
{
    alignas(Cell) static unsigned char buf[sizeof(Cell)] = {};
    static const Cell* c = new (buf) Cell();
    return *c;
}
// The sync's record keys: a kind in the top byte, a cell's (i, j) in 28 bits each.
constexpr std::uint64_t kSyncCellKind = 1, kSyncHoldKind = 2, kSyncParamsKind = 3, kSyncClassKind = 4;
std::uint64_t SyncKey(std::uint64_t kind, std::int32_t i, std::int32_t j)
{
    return (kind << 56) | ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(i)) & 0x0fffffffull) << 28) |
           (static_cast<std::uint64_t>(static_cast<std::uint32_t>(j)) & 0x0fffffffull);
}
std::uint64_t SyncKind(std::uint64_t key)
{
    return key >> 56;
}
std::int32_t SyncI(std::uint64_t key)
{
    const std::uint32_t v = static_cast<std::uint32_t>((key >> 28) & 0x0fffffffull);
    return static_cast<std::int32_t>(v << 4) >> 4;
}
std::int32_t SyncJ(std::uint64_t key)
{
    const std::uint32_t v = static_cast<std::uint32_t>(key & 0x0fffffffull);
    return static_cast<std::int32_t>(v << 4) >> 4;
}
// The words of a cell a client never needs after its first record: its head
// cache (the wind's: the views draw from the head it caught with), its offer
// scratch and its dormancy (the server's own bookkeeping). Withheld from the
// deltas; with arrival also its drawn arrival (CellSyncTrigger: a change of
// it alone is sent only past kSyncArrivalSec).
std::vector<std::uint8_t> CellSyncMask(bool arrival)
{
    const std::size_t nw = (sizeof(Cell) + 3) / 4;
    std::vector<std::uint8_t> m((nw + 7) / 8, 0);
    // (whole words only: a field sharing a word with a drawn one is kept)
    auto word = [&](std::size_t off, std::size_t size)
    {
        if (off % 4 != 0 || size % 4 != 0)
            return;
        for (std::size_t k = off / 4; k < (off + size) / 4; ++k)
            m[k >> 3] = static_cast<std::uint8_t>(m[k >> 3] | (1u << (k & 7)));
    };
    word(offsetof(Cell, hRate), sizeof(float));
    word(offsetof(Cell, hDirX), sizeof(float));
    word(offsetof(Cell, hDirZ), sizeof(float));
    word(offsetof(Cell, hEcc), sizeof(float));
    word(offsetof(Cell, hCrown), sizeof(float));
    word(offsetof(Cell, hLB), sizeof(float));
    word(offsetof(Cell, hCrownDirX), sizeof(float));
    word(offsetof(Cell, hCrownDirZ), sizeof(float));
    word(offsetof(Cell, hBack), sizeof(float));
    word(offsetof(Cell, hLoss), sizeof(float));
    word(offsetof(Cell, dormantSince), sizeof(float));
    word(offsetof(Cell, wakeT), sizeof(float));
    word(offsetof(Cell, windStamp), sizeof(std::uint32_t));
    word(offsetof(Cell, offer), sizeof(std::int32_t));
    if (arrival)
        word(offsetof(Cell, drawnArrival), sizeof(float));
    return m;
}
const std::vector<std::uint8_t>& CellSyncIgnore()
{
    static const std::vector<std::uint8_t> m = CellSyncMask(false);
    return m;
}
const std::vector<std::uint8_t>& CellSyncTrigger()
{
    static const std::vector<std::uint8_t> m = CellSyncMask(true);
    return m;
}
// The moisture class record of the sync.
struct SyncClassRec
{
    std::int32_t n = 0;
    float midflame = 1.0f;
    Moisture m;
};
} // namespace

std::uint32_t FireGrid::SaveLayout()
{
    return LayoutTag({sizeof(Cell), sizeof(Anchor), sizeof(Params), sizeof(Moisture), sizeof(SurfaceFire), sizeof(Key),
                      sizeof(Offer), sizeof(PendingSpot), sizeof(GapLedger), sizeof(GapEvent), sizeof(Holdover),
                      sizeof(HoldoverEvent), sizeof(WallPiece), sizeof(Stats), offsetof(Cell, state),
                      offsetof(Cell, anchor), offsetof(Cell, drawnArrival)});
}

void FireGrid::Save(SaveWriter& w) const
{
    static_assert(std::is_trivially_copyable_v<Cell> && std::is_trivially_copyable_v<GapLedger> &&
                      std::is_trivially_copyable_v<Offer> && std::is_trivially_copyable_v<Holdover>,
                  "the grid saves its cells and ledgers as bytes");
    w.U32(SaveLayout());
    w.Pod(_p);
    for (int fm = 0; fm < kFuelModels; ++fm)
        w.Pod(_surface[fm]);
    w.I32(_nCls);
    w.PodVec(_clsMoist);
    w.PodVec(_clsSurf);
    w.F32(_midflameK);
    // The tiles in key order, each its cells that differ from a new one (by
    // index), each a word delta against the one saved before it.
    std::vector<std::uint64_t> keys;
    keys.reserve(_tiles.size());
    for (const auto& kv : _tiles)
        keys.push_back(kv.first);
    std::sort(keys.begin(), keys.end());
    w.Var(keys.size());
    const Cell& def = DefaultCell();
    for (std::uint64_t key : keys)
    {
        const Tile& t = *_tiles.at(key);
        w.U64(key);
        std::uint32_t n = 0;
        for (const Cell& c : t.cells)
            if (std::memcmp(&c, &def, sizeof(Cell)) != 0)
                n++;
        w.Var(n);
        const Cell* prev = &def;
        int last = -1;
        for (int k = 0; k < kTile * kTile; ++k)
        {
            const Cell& c = t.cells[k];
            if (std::memcmp(&c, &def, sizeof(Cell)) == 0)
                continue;
            w.Var(static_cast<std::uint64_t>(k - last - 1));
            last = k;
            PutWordDelta(w, &c, prev, sizeof(Cell));
            prev = &c;
        }
    }
    w.PodVec(_front);
    w.PodVec(_flaming);
    w.PodVec(_offers);
    w.PodVec(_pending);
    w.I32(_queuedWaiting);
    {
        std::vector<std::uint64_t> wk;
        for (const auto& kv : _walls)
            wk.push_back(kv.first);
        std::sort(wk.begin(), wk.end());
        w.Var(wk.size());
        for (std::uint64_t k : wk)
        {
            w.U64(k);
            w.PodVec(_walls.at(k));
        }
    }
    w.PodVec(_gaps);
    w.PodVec(_gapEvents);
    w.PodVec(_holds);
    w.PodVec(_holdEvents);
    w.PodVec(_holdM1000);
    w.PodVec(_holdTempC);
    w.F32(_rainMmH);
    w.PodVec(_seedFix);
    w.U32(_anchorIds);
    w.F32(_windX);
    w.F32(_windZ);
    w.PodVec(_caught);
    w.PodVec(_torches);
    w.U64(_cursor);
    w.F32(_acc);
    w.U32(_windStamp);
    w.F32(_stampWindX);
    w.F32(_stampWindZ);
    w.Bool(_moistureKill);
    w.I32(_killStepsLeft);
    w.I32(_killCells);
    w.U32(_rng);
    w.Pod(_stats);
    w.Bool(_haveBounds);
    w.I32(_minI);
    w.I32(_minJ);
    w.I32(_maxI);
    w.I32(_maxJ);
}

bool FireGrid::Load(SaveReader& r, std::uint32_t version)
{
    Clear();
    if ((version != kSaveVersion && version != kSaveVersionStaleHeads) || r.U32() != SaveLayout() || !r.Ok())
        return false;
    // (the params: the sim's own; the callbacks stay)
    Params p;
    r.Pod(p);
    SurfaceFire surf[kFuelModels];
    for (int fm = 0; fm < kFuelModels; ++fm)
        r.Pod(surf[fm]);
    const int nCls = r.I32();
    std::vector<Moisture> clsMoist;
    std::vector<SurfaceFire> clsSurf;
    r.PodVec(clsMoist);
    r.PodVec(clsSurf);
    const float midflameK = r.F32();
    if (!r.Ok() || (nCls != 0 && nCls != 1 && nCls != kMoistureClassCount) ||
        clsMoist.size() != static_cast<std::size_t>(nCls) ||
        clsSurf.size() != static_cast<std::size_t>(nCls) * kFuelModels)
        return false;
    const std::size_t nt = r.Count(sizeof(std::uint64_t) + 1);
    bool ok = r.Ok();
    for (std::size_t t = 0; ok && t < nt; ++t)
    {
        const std::uint64_t key = r.U64();
        const std::size_t n = r.Count(1);
        if (!r.Ok() || n > static_cast<std::size_t>(kTile * kTile) || _tiles.count(key))
        {
            ok = false;
            break;
        }
        Tile* tile = new Tile();
        _tiles.emplace(key, tile);
        const Cell* prev = &DefaultCell();
        int k = -1;
        for (std::size_t m = 0; m < n; ++m)
        {
            // (crown round 4) the index step checked against the slots left
            // before it is narrowed: a damaged image's huge step wrapped to a
            // negative index that passed the upper bound alone
            const std::uint64_t step = r.Var();
            if (!r.Ok() || step >= static_cast<std::uint64_t>(kTile * kTile - 1 - k))
            {
                ok = false;
                break;
            }
            k += static_cast<int>(step) + 1;
            if (!GetWordDelta(r, &tile->cells[k], prev, sizeof(Cell)))
            {
                ok = false;
                break;
            }
            prev = &tile->cells[k];
        }
    }
    ok = ok && r.PodVec(_front) && r.PodVec(_flaming) && r.PodVec(_offers) && r.PodVec(_pending);
    _queuedWaiting = r.I32();
    const std::size_t nw = ok ? r.Count(9) : 0;
    for (std::size_t m = 0; ok && m < nw; ++m)
    {
        const std::uint64_t k = r.U64();
        ok = r.PodVec(_walls[k]);
    }
    ok = ok && r.PodVec(_gaps) && r.PodVec(_gapEvents) && r.PodVec(_holds) && r.PodVec(_holdEvents) &&
         r.PodVec(_holdM1000) && r.PodVec(_holdTempC);
    _rainMmH = r.F32();
    ok = ok && r.PodVec(_seedFix);
    _anchorIds = r.U32();
    _windX = r.F32();
    _windZ = r.F32();
    ok = ok && r.PodVec(_caught) && r.PodVec(_torches);
    _cursor = static_cast<std::size_t>(r.U64());
    _acc = r.F32();
    _windStamp = r.U32();
    _stampWindX = r.F32();
    _stampWindZ = r.F32();
    _moistureKill = r.Bool();
    _killStepsLeft = r.I32();
    _killCells = r.I32();
    _rng = r.U32();
    r.Pod(_stats);
    _haveBounds = r.Bool();
    _minI = r.I32();
    _minJ = r.I32();
    _maxI = r.I32();
    _maxJ = r.I32();
    if (!ok || !r.Ok())
    {
        Clear();
        return false;
    }
    _p = p;
    for (int fm = 0; fm < kFuelModels; ++fm)
        _surface[fm] = surf[fm];
    _nCls = nCls;
    _clsMoist = std::move(clsMoist);
    _clsSurf = std::move(clsSurf);
    _midflameK = midflameK;
    if (version == kSaveVersionStaleHeads)
        _windStamp++; // (an older crown model's cached heads: all stale)
    for (std::size_t k = 0; k < _gaps.size(); ++k)
        _gapIndex[GapCellKey(_gaps[k].key.i, _gaps[k].key.j)] = k;
    for (std::size_t k = 0; k < _holds.size(); ++k)
        _holdIndex[GapCellKey(_holds[k].key.i, _holds[k].key.j)] = k;
    _stats.tiles = static_cast<int>(_tiles.size());
    return true;
}

// The cell (i, j) set to c on a replica: kept on the flaming list while it burns.
void FireGrid::ApplyCell(std::int32_t i, std::int32_t j, const Cell& c)
{
    Cell* d = CellAt(i, j, true);
    if (!d)
        return;
    const bool was = d->state == CellState::Burning;
    std::memcpy(static_cast<void*>(d), &c, sizeof(Cell));
    if (!was && d->state == CellState::Burning)
        _flaming.push_back({i, j});
    if (d->state == CellState::Burning || d->state == CellState::Burnt)
    {
        if (!_haveBounds)
        {
            _haveBounds = true;
            _minI = _maxI = i;
            _minJ = _maxJ = j;
        }
        _minI = std::min(_minI, i);
        _maxI = std::max(_maxI, i);
        _minJ = std::min(_minJ, j);
        _maxJ = std::max(_maxJ, j);
    }
}

int FireGrid::SyncWrite(SaveWriter& w, SyncSender& tx)
{
    int written = 0;
    // the header: its generation, its clock, its wind, its counts
    w.U32(_gen);
    w.F64(_stats.simTime);
    w.F32(_acc);
    w.F32(_windX);
    w.F32(_windZ);
    w.I32(_stats.ignitions);
    w.I32(_stats.burnt);
    // the records: into a scratch writer, counted, then appended
    SaveWriter body;
    if (tx.Put(body, SyncKey(kSyncParamsKind, 0, 0), &_p, sizeof(Params)))
        written++;
    // the moisture classes (the views' surface fires; one record each)
    for (int c = 0; c < std::max(_nCls, 1); ++c)
    {
        SyncClassRec rec;
        rec.n = _nCls;
        rec.midflame = _midflameK;
        rec.m = _nCls > 0 ? _clsMoist[static_cast<std::size_t>(c)] : _p.moisture;
        if (tx.Put(body, SyncKey(kSyncClassKind, c, 0), &rec, sizeof(rec)))
            written++;
    }
    // the cells that may have changed
    std::vector<Key> look;
    look.reserve(_front.size() * 9 + _flaming.size() + _syncLast.size());
    std::unordered_map<std::uint64_t, char> seen;
    auto add = [&](std::int32_t i, std::int32_t j)
    {
        if (seen.emplace(GapCellKey(i, j), 1).second)
            look.push_back({i, j});
    };
    for (const Key& k : _flaming)
        add(k.i, k.j);
    for (const Key& k : _front)
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di)
                add(k.i + di, k.j + dj);
    for (const Key& k : _caught)
        add(k.i, k.j);
    for (const Key& k : _seedFix)
        add(k.i, k.j);
    for (const Key& k : _syncLast)
        add(k.i, k.j);
    const std::vector<std::uint8_t>& ignore = CellSyncIgnore();
    const std::vector<std::uint8_t>& trigger = CellSyncTrigger();
    std::vector<Key> keep;
    for (const Key& k : look)
    {
        const Cell* c = CellAtConst(k.i, k.j);
        if (!c || c->state == CellState::Unknown)
            continue;
        // an unburnt cell no front has offered: nothing to draw
        if (c->state == CellState::Unburnt && c->drawnArrival >= kNoDrawnArrival)
            continue;
        const std::uint64_t key = SyncKey(kSyncCellKind, k.i, k.j);
        // sent when new, when a drawn word changed (not the head cache, the
        // scratch, the dormancy), or when its drawn arrival moved by more than
        // kSyncArrivalSec since it was sent; a delta then carries the words
        // that changed but those withheld (CellSyncIgnore)
        bool send = true;
        const std::vector<unsigned char>* sent = tx.Sent(key);
        if (sent && sent->size() == sizeof(Cell))
        {
            float a = 0.0f;
            std::memcpy(&a, sent->data() + offsetof(Cell, drawnArrival), sizeof(float));
            send = std::fabs(a - c->drawnArrival) > kSyncArrivalSec ||
                   WordsDiffer(c, sent->data(), sizeof(Cell), &trigger);
        }
        if (send && tx.Put(body, key, c, sizeof(Cell), true, &ignore, &DefaultCell()))
            written++;
        if (c->state == CellState::Burning || c->state == CellState::Unburnt)
            keep.push_back(k);
    }
    _syncLast = std::move(keep);
    // the holdovers (drawn: their smoke and glow), and the drops of those gone
    std::unordered_map<std::uint64_t, char> now;
    for (const Holdover& h : _holds)
    {
        const std::uint64_t key = SyncKey(kSyncHoldKind, h.key.i, h.key.j);
        now.emplace(key, 1);
        if (tx.Put(body, key, &h, sizeof(Holdover)))
            written++;
    }
    std::vector<std::uint64_t> had;
    tx.KeysOfKind(kSyncHoldKind << 56, ~0ull << 56, had);
    std::sort(had.begin(), had.end());
    for (std::uint64_t key : had)
        if (!now.count(key))
        {
            tx.Drop(body, key);
            written++;
        }
    w.Var(static_cast<std::uint64_t>(written));
    w.Bytes(body.Data().data(), body.Size());
    return written;
}

bool FireGrid::SyncApply(SaveReader& r, SyncReceiver& rx)
{
    const std::uint32_t gen = r.U32();
    const double simTime = r.F64();
    const float acc = r.F32();
    const float windX = r.F32(), windZ = r.F32();
    const int ignitions = r.I32(), burnt = r.I32();
    if (!r.Ok())
        return false;
    if (gen != _gen)
    {
        // the server's grid was cleared: so is this one (its records with it)
        Clear();
        _gen = gen;
        rx.ClearKind(kSyncCellKind << 56, ~0ull << 56);
        rx.ClearKind(kSyncHoldKind << 56, ~0ull << 56);
    }
    // the clock: the server's, eased in when within half a second
    const double here = _stats.simTime + _acc;
    const double there = simTime + acc;
    if (std::fabs(there - here) > 0.5)
    {
        _stats.simTime = simTime;
        _acc = acc;
    }
    else
        _acc += static_cast<float>(0.25 * (there - here));
    _windX = windX;
    _windZ = windZ;
    _stats.ignitions = ignitions;
    _stats.burnt = burnt;
    const std::size_t n = r.Count(1);
    bool whole = r.Ok();
    std::vector<unsigned char> rec;
    for (std::size_t m = 0; m < n && r.Ok(); ++m)
    {
        std::uint64_t key = 0;
        bool drop = false;
        if (!rx.Take(r, key, rec, drop, &DefaultCell(), sizeof(Cell)))
        {
            if (!r.Ok())
                return false;
            whole = false;
            continue;
        }
        const std::uint64_t kind = SyncKind(key);
        if (drop)
        {
            if (kind != kSyncHoldKind)
                continue;
            const auto it = _holdIndex.find(GapCellKey(SyncI(key), SyncJ(key)));
            if (it == _holdIndex.end())
                continue;
            const std::size_t at = it->second;
            _holdIndex.erase(it);
            if (at + 1 < _holds.size())
            {
                _holds[at] = _holds.back();
                _holdIndex[GapCellKey(_holds[at].key.i, _holds[at].key.j)] = at;
            }
            _holds.pop_back();
            continue;
        }
        if (kind == kSyncCellKind && rec.size() == sizeof(Cell))
        {
            Cell c;
            std::memcpy(static_cast<void*>(&c), rec.data(), sizeof(Cell));
            ApplyCell(SyncI(key), SyncJ(key), c);
        }
        else if (kind == kSyncHoldKind && rec.size() == sizeof(Holdover))
        {
            Holdover h;
            std::memcpy(static_cast<void*>(&h), rec.data(), sizeof(Holdover));
            const std::uint64_t hk = GapCellKey(h.key.i, h.key.j);
            const auto it = _holdIndex.find(hk);
            if (it != _holdIndex.end())
                _holds[it->second] = h;
            else
            {
                _holdIndex.emplace(hk, _holds.size());
                _holds.push_back(h);
            }
        }
        else if (kind == kSyncParamsKind && rec.size() == sizeof(Params))
            std::memcpy(static_cast<void*>(&_p), rec.data(), sizeof(Params));
        else if (kind == kSyncClassKind && rec.size() == sizeof(SyncClassRec))
        {
            SyncClassRec cr;
            std::memcpy(static_cast<void*>(&cr), rec.data(), sizeof(cr));
            _midflameK = cr.midflame;
            const int c = SyncI(key);
            if (cr.n == 0)
            {
                _nCls = 0;
                _clsMoist.clear();
                _clsSurf.clear();
                _p.moisture = cr.m;
                for (int fm = 0; fm < kFuelModels; ++fm)
                    _surface[fm] = SolveSurface(fm, cr.m);
            }
            else if (c >= 0 && c < cr.n && (cr.n == 1 || cr.n == kMoistureClassCount))
            {
                if (_nCls != cr.n)
                {
                    _nCls = cr.n;
                    _clsMoist.assign(static_cast<std::size_t>(cr.n), Moisture());
                    _clsSurf.assign(static_cast<std::size_t>(cr.n) * kFuelModels, SurfaceFire());
                }
                _clsMoist[static_cast<std::size_t>(c)] = cr.m;
                for (int fm = 0; fm < kFuelModels; ++fm)
                    _clsSurf[static_cast<std::size_t>(c * kFuelModels + fm)] = SolveSurface(fm, cr.m);
            }
        }
    }
    _stats.burning = static_cast<int>(_flaming.size());
    _stats.holdovers = static_cast<int>(_holds.size());
    _stats.tiles = static_cast<int>(_tiles.size());
    return r.Ok() && whole;
}

void FireGrid::ReplicaTick(float dt)
{
    _acc += dt;
    while (_acc >= _p.stepSec)
    {
        _acc -= _p.stepSec;
        _stats.simTime += _p.stepSec;
    }
    // the burning out, as Step has it (no holdovers: the server sends those)
    const float now = static_cast<float>(_stats.simTime);
    std::size_t w = 0;
    for (std::size_t r = 0; r < _flaming.size(); ++r)
    {
        Cell* c = CellAt(_flaming[r].i, _flaming[r].j, false);
        if (!c || c->state != CellState::Burning)
            continue;
        const bool over =
            (now - c->igniteTime >= c->flameSec && (!c->hasBack || now - c->backIgnite >= c->backFlameSec)) ||
            InteriorOut(*c, _flaming[r].i, _flaming[r].j, now);
        if (over)
        {
            c->state = CellState::Burnt;
            continue;
        }
        _flaming[w++] = _flaming[r];
    }
    _flaming.resize(w);
    _stats.burning = static_cast<int>(_flaming.size());
}

int FireGrid::SyncSnapshot(SaveWriter& w, const SyncSender& tx) const
{
    w.U32(_gen);
    w.F64(_stats.simTime);
    w.F32(_acc);
    w.F32(_windX);
    w.F32(_windZ);
    w.I32(_stats.ignitions);
    w.I32(_stats.burnt);
    SaveWriter body;
    const int n = tx.Snapshot(body);
    w.Var(static_cast<std::uint64_t>(n));
    w.Bytes(body.Data().data(), body.Size());
    return n;
}

} // namespace Poseidon::firespread
