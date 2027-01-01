#include <Poseidon/World/Simulation/FuelMoisture.hpp>
#include <Poseidon/World/Simulation/FireSpread.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace Poseidon::firespread
{

namespace
{
constexpr float kPi = 3.14159265f;
constexpr float kDeg = kPi / 180.0f;
constexpr float kFloor = 0.02f; // the moisture design's floor on every dead fuel

float Wrap24(float h)
{
    h = std::fmod(h, 24.0f);
    return h < 0.0f ? h + 24.0f : h;
}

float Lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

bool SameName(const char* a, const char* b)
{
    for (; *a && *b; ++a, ++b)
        if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
            return false;
    return *a == *b;
}

struct ClimateRow
{
    DayAir summer, winter;
};
// Summer (July and August, typical day: the moisture design's presets) and
// late-January anchors (the design for Mediterranean and temperate, the
// consult's 2026-11-22 answer for the other three). (p6b) The Mediterranean
// dawn RH is 84%, not 72%: the July and August mean daily maximum of the west
// and central Mediterranean islands is 80 to 90% (the consult, 2026-11-23,
// from the national normals: Ajaccio 83 to 88, Cagliari 80 to 85, Palma 85 to
// 90, Malta Luqa 85 to 90; 72% is a windy Aegean regime's).
constexpr ClimateRow kClimates[] = {
    {{31.0f, 22.0f, 38.0f, 84.0f}, {14.0f, 7.0f, 60.0f, 85.0f}},  // Mediterranean
    {{25.0f, 13.0f, 45.0f, 95.0f}, {2.0f, -4.0f, 75.0f, 95.0f}},  // Temperate
    {{21.0f, 11.0f, 52.0f, 96.0f}, {-2.0f, -7.0f, 78.0f, 94.0f}}, // CoolTemperate
    {{38.0f, 22.0f, 12.0f, 45.0f}, {18.0f, 6.0f, 35.0f, 75.0f}},  // Desert
    {{30.0f, 19.0f, 35.0f, 75.0f}, {11.0f, 4.0f, 62.0f, 90.0f}},  // Levant
};
constexpr float kSummerMidDay = 211.0f;  // 31 July (0-based)
constexpr float kSummerHalfDays = 31.0f; // July and August hold the summer values
constexpr float kHalfYear = 182.5f;      // winter's anchor half a year on: 30 January
} // namespace

Climate ClimateOfWorld(const char* worldName)
{
    if (!worldName)
        return Climate::Mediterranean;
    if (SameName(worldName, "eden") || SameName(worldName, "noe"))
        return Climate::Temperate;
    if (SameName(worldName, "cain"))
        return Climate::CoolTemperate;
    if (SameName(worldName, "sinai"))
        return Climate::Desert;
    if (SameName(worldName, "lebanon80"))
        return Climate::Levant;
    return Climate::Mediterranean; // abel, intro and anything unknown
}

DayAir ClimateDayAir(Climate c, float dayOfYear, FireDay day)
{
    const ClimateRow& row = kClimates[static_cast<int>(c)];
    float d = std::fabs(std::fmod(dayOfYear - kSummerMidDay, 365.0f));
    if (d > kHalfYear)
        d = 365.0f - d;
    float w = 1.0f;
    if (d > kSummerHalfDays)
        w = 0.5f * (1.0f + std::cos(kPi * (d - kSummerHalfDays) / (kHalfYear - kSummerHalfDays)));
    DayAir a;
    a.tmaxC = Lerp(row.winter.tmaxC, row.summer.tmaxC, w);
    a.tminC = Lerp(row.winter.tminC, row.summer.tminC, w);
    a.rhMinPct = Lerp(row.winter.rhMinPct, row.summer.rhMinPct, w);
    a.rhMaxPct = Lerp(row.winter.rhMaxPct, row.summer.rhMaxPct, w);
    if (day == FireDay::Worst)
    {
        a.tmaxC += 7.0f;
        a.tminC += 5.0f;
        a.rhMinPct = std::min(a.rhMinPct, 12.0f);
        a.rhMaxPct = std::min(a.rhMaxPct, 35.0f);
    }
    else if (day == FireDay::Damp)
    {
        a.rhMinPct = std::min(a.rhMinPct + 20.0f, 100.0f);
        a.rhMaxPct = std::min(a.rhMaxPct + 20.0f, 100.0f);
    }
    return a;
}

// ---- The sun ----
void SunDay::Toward(float hour, float out[3]) const
{
    const float th = 2.0f * kPi * hour / 24.0f;
    const float c = std::cos(th), s = std::sin(th);
    for (int i = 0; i < 3; ++i)
        out[i] = base[i] + cosv[i] * c + sinv[i] * s;
}

float SunDay::ElevationDeg(float hour) const
{
    float v[3];
    Toward(hour, v);
    return std::asin(std::clamp(v[1], -1.0f, 1.0f)) / kDeg;
}

float SunDay::AzimuthDeg(float hour) const
{
    float v[3];
    Toward(hour, v);
    float a = std::atan2(v[0], v[2]) / kDeg;
    return a < 0.0f ? a + 360.0f : a;
}

float SunDay::NoonHour() const
{
    // y(theta) = b + c cos(theta) + s sin(theta) = b + R cos(theta - phi)
    return Wrap24(std::atan2(sinv[1], cosv[1]) * 24.0f / (2.0f * kPi));
}

float SunDay::DayLengthH() const
{
    const float r = std::hypot(cosv[1], sinv[1]);
    if (r <= 1e-6f)
        return base[1] > 0.0f ? 24.0f : 0.0f;
    const float k = std::clamp(-base[1] / r, -1.0f, 1.0f);
    return 2.0f * std::acos(k) * 24.0f / (2.0f * kPi);
}

float SunDay::SunriseHour() const
{
    return Wrap24(NoonHour() - 0.5f * DayLengthH());
}

float SunDay::SunsetHour() const
{
    return Wrap24(NoonHour() + 0.5f * DayLengthH());
}

SunDay SunDayAnalytic(float latitudeNorthDeg, float dayOfYear)
{
    const float dec = 23.0f * kDeg * std::sin(2.0f * kPi * (dayOfYear + 1.0f - 81.0f) / 365.0f);
    const float la = latitudeNorthDeg * kDeg;
    // Hour angle H = theta - pi: cos H = -cos theta, sin H = -sin theta.
    // east = -cos(dec) sin H; up = sin(la) sin(dec) + cos(la) cos(dec) cos H;
    // north = cos(la) sin(dec) - sin(la) cos(dec) cos H.
    SunDay s;
    s.base[0] = 0.0f;
    s.base[1] = std::sin(la) * std::sin(dec);
    s.base[2] = std::cos(la) * std::sin(dec);
    s.cosv[0] = 0.0f;
    s.cosv[1] = -std::cos(la) * std::cos(dec);
    s.cosv[2] = std::sin(la) * std::cos(dec);
    s.sinv[0] = std::cos(dec);
    s.sinv[1] = 0.0f;
    s.sinv[2] = 0.0f;
    return s;
}

namespace
{
// The engine's rotation matrices (Matrix3 MRotationX / MRotationY, as
// tests/rendering/captures/sunplan.py ports them), row-major, doubles.
struct M3
{
    double m[3][3];
};
M3 RotX(double a)
{
    const double s = std::sin(a), c = std::cos(a);
    return {{{1, 0, 0}, {0, c, -s}, {0, s, c}}};
}
M3 RotY(double a)
{
    const double s = std::sin(a), c = std::cos(a);
    return {{{c, 0, -s}, {0, 1, 0}, {s, 0, c}}};
}
M3 Mul(const M3& a, const M3& b)
{
    M3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    return r;
}
M3 Transpose(const M3& a)
{
    M3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r.m[i][j] = a.m[j][i];
    return r;
}
// LightSun::Recalculate's sun: the unit vector toward it (x east, y up, z north).
void EngineToward(double latRad, double timeInYear, double timeOfDay, double out[3])
{
    const M3 earthAxis = RotX(23.0 * 3.14159265358979 / 180.0);
    const M3 latitude = RotX(latRad);
    const M3 earthOnOrbit = RotY(timeInYear * 2.0 * 3.14159265358979);
    const M3 midnightToCurrent = RotY(timeOfDay * 2.0 * 3.14159265358979);
    const M3 cameraToCosmos = Mul(Mul(Mul(earthAxis, midnightToCurrent), earthOnOrbit), latitude);
    const M3 convert = Mul(RotX(-3.14159265358979 / 2.0), Transpose(cameraToCosmos));
    const double d[3] = {earthOnOrbit.m[0][2], earthOnOrbit.m[1][2], earthOnOrbit.m[2][2]};
    double light[3];
    for (int i = 0; i < 3; ++i)
        light[i] = convert.m[i][0] * d[0] + convert.m[i][1] * d[1] + convert.m[i][2] * d[2];
    light[0] = -light[0];
    light[2] = -light[2];
    for (int i = 0; i < 3; ++i)
        out[i] = -light[i];
}
} // namespace

SunDay SunDayEngine(float engineLatitudeRad, float timeInYear)
{
    // Linear in (cos theta, sin theta) for a fixed date, so three samples fix it.
    double v0[3], v1[3], v2[3];
    EngineToward(engineLatitudeRad, timeInYear, 0.0, v0);
    EngineToward(engineLatitudeRad, timeInYear, 0.25, v1);
    EngineToward(engineLatitudeRad, timeInYear, 0.5, v2);
    SunDay s;
    for (int i = 0; i < 3; ++i)
    {
        const double b = 0.5 * (v0[i] + v2[i]);
        s.base[i] = static_cast<float>(b);
        s.cosv[i] = static_cast<float>(0.5 * (v0[i] - v2[i]));
        s.sinv[i] = static_cast<float>(v1[i] - b);
    }
    return s;
}

// ---- Air ----
float SaturationVapourHpa(float tempC)
{
    return 6.112f * std::exp(17.62f * tempC / (243.12f + tempC));
}

float DewpointC(float tempC, float rhPct)
{
    const float e = SaturationVapourHpa(tempC) * std::max(rhPct, 0.1f) / 100.0f;
    const float l = std::log(e / 6.112f);
    return 243.12f * l / (17.62f - l);
}

AirNow DiurnalAir(const DayAir& day, const SunDay& sun, float hour, float overcast)
{
    constexpr float a = 1.86f, b = 2.2f;
    const float n = std::clamp(overcast, 0.0f, 1.0f);
    const float y = std::clamp(sun.DayLengthH(), 1.0f, 23.0f);
    const float rise = sun.SunriseHour();
    const float range = day.tmaxC - day.tminC;
    const float amp = range * (1.0f - 0.6f * n);
    const float tmin = day.tminC + 0.2f * n * range;
    const auto dayF = [&](float m) { return std::sin(kPi * m / (y + 2.0f * a)); };
    const float m = Wrap24(hour - rise);
    float f;
    if (m <= y)
        f = dayF(m);
    else
        f = dayF(y) * std::exp(-b * (m - y) / (24.0f - y));
    AirNow out;
    out.dayShape = f;
    out.tempC = tmin + amp * f;
    const float tdDay = DewpointC(day.tmaxC, day.rhMinPct);
    const float tdNight = DewpointC(day.tminC, day.rhMaxPct);
    const float td = tdNight + (tdDay - tdNight) * f;
    out.rhPct = std::min(100.0f, 100.0f * SaturationVapourHpa(td) / SaturationVapourHpa(out.tempC));
    return out;
}

float SimardEmc(float tempC, float rhPct)
{
    const float t = tempC * 9.0f / 5.0f + 32.0f;
    const float h = std::clamp(rhPct, 0.0f, 100.0f);
    float e;
    if (h < 10.0f)
        e = 0.03229f + 0.281073f * h - 0.000578f * h * t;
    else if (h < 50.0f)
        e = 2.22749f + 0.160107f * h - 0.014784f * t;
    else
        e = 21.0606f + 0.005565f * h * h - 0.00035f * h * t - 0.483199f * h;
    return std::max(e, 0.5f) / 100.0f;
}

float SolarIrradiance(float elevationDeg, float overcast)
{
    if (elevationDeg <= 0.0f)
        return 0.0f;
    const float n = std::clamp(overcast, 0.0f, 1.0f);
    return std::max(0.0f, 910.0f * std::sin(elevationDeg * kDeg) - 30.0f) * (1.0f - 0.75f * std::pow(n, 3.4f));
}

// ---- Sites ----
int MoistureClassOf(const MoistureSite& site)
{
    int aspect = 0;
    if (site.slopeDeg >= 5.0f)
    {
        float a = std::fmod(site.aspectDeg, 360.0f);
        if (a < 0.0f)
            a += 360.0f;
        const int dir = static_cast<int>(std::floor((a + 22.5f) / 45.0f)) % 8;
        const int steep = site.slopeDeg >= 17.5f ? 1 : 0;
        aspect = 1 + dir * 2 + steep;
    }
    return (aspect * 3 + static_cast<int>(site.shade)) * 3 + static_cast<int>(site.topo);
}

MoistureSite SiteOfMoistureClass(int cls)
{
    MoistureSite s;
    s.topo = static_cast<Topo>(cls % 3);
    s.shade = static_cast<Shade>((cls / 3) % 3);
    const int aspect = cls / 9;
    if (aspect > 0)
    {
        s.aspectDeg = 45.0f * static_cast<float>((aspect - 1) / 2);
        s.slopeDeg = ((aspect - 1) % 2) ? 25.0f : 10.0f;
    }
    return s;
}

Topo TopoOf(float heightM, float ringMeanHeightM)
{
    const float d = heightM - ringMeanHeightM;
    return d < -15.0f ? Topo::Hollow : (d > 15.0f ? Topo::Ridge : Topo::Mid);
}

// (FireSpread.hpp) a fire grid cell's class from its ground
int GroundMoistureClass(float gx, float gz, int shade, float heightM, float ringMeanM)
{
    static_assert(kMoistureClasses == kMoistureClassCount, "FireSpread.hpp's class count");
    MoistureSite s;
    const float g = std::sqrt(gx * gx + gz * gz);
    s.slopeDeg = std::atan(g) / kDeg;
    // the way it faces: downhill, 0 north, 90 east (x east, z north)
    s.aspectDeg = g > 1e-6f ? std::atan2(-gx, -gz) / kDeg : 0.0f;
    if (s.aspectDeg < 0.0f)
        s.aspectDeg += 360.0f;
    s.shade = static_cast<Shade>(std::clamp(shade, 0, 2));
    s.topo = TopoOf(heightM, ringMeanM);
    return MoistureClassOf(s);
}

int OpenFlatMoistureClass()
{
    return MoistureClassOf(MoistureSite{});
}

float NightFuelDepressionC(float overcast, float wind10Ms)
{
    const float c = std::clamp(overcast, 0.0f, 1.0f);
    return kGrassNightDepressionC * (1.0f - 0.85f * c * c) / (1.0f + 0.5f * std::max(wind10Ms, 0.0f));
}

float NightSkyShare(float sunElevationDeg)
{
    return std::clamp((6.0f - sunElevationDeg) / 16.0f, 0.0f, 1.0f);
}

float TopoNightShare(float overcast, float wind10Ms)
{
    // the depression's own cloud and wind term, 1 at 2 m/s under a clear sky
    // (at most 5 / 3: hollows 5 C colder on the calmest nights)
    return std::min(NightFuelDepressionC(overcast, wind10Ms) / (0.5f * kGrassNightDepressionC), 5.0f / 3.0f);
}

float DewWindShare(float wind10Ms)
{
    return std::clamp((6.0f - wind10Ms) / 2.0f, 0.0f, 1.0f);
}

float RainRateMmH(float density)
{
    return density > 0.0f ? 12.0f * std::pow(std::min(density, 1.0f), 1.5f) : 0.0f;
}

float FogHumidShare(float fog)
{
    return std::clamp((fog - 0.4f) / 0.4f, 0.0f, 1.0f);
}

// ---- The step ----
void StepFuelMoisture(FuelMoistureState& s, const MoistureSite& site, const MoistureEnv& env, float hour, float dtSec)
{
    if (dtSec <= 0.0f)
        return;
    const float dt = dtSec / 3600.0f; // hours
    const MoistureWeather& w = env.weather;
    const float h = Wrap24(hour);
    const float n = std::clamp(w.overcast, 0.0f, 1.0f);
    const float fogShare = FogHumidShare(w.fog);
    const bool canopy = site.shade != Shade::Open;

    // Rain, its interception store and the soil bucket.
    const float rain = RainRateMmH(w.rain);
    s.soilMm = std::max(0.0f, s.soilMm + rain * dt - s.soilMm * dt / 18.0f);
    const float storeCap = canopy ? 1.0f : 0.5f;

    // Air at the site. (p6b) The night's sky and wind: the 10 m wind as the
    // night's stability leaves it near the ground (NightWindFactor, the
    // commander's default: the near-ground wind drops at night), the cloud
    // with fog as cloud at the ground.
    AirNow air = DiurnalAir(env.air, env.sun, h, n);
    const float elev = env.sun.ElevationDeg(h);
    const float uNight = std::max(w.windMs, 0.0f) * NightWindFactor(env.sun, h, n, w.windMs);
    const float sky = std::max(n, fogShare);
    const float nightSky = NightSkyShare(elev);
    float topoNight = site.topo == Topo::Hollow ? kHollowNightC : (site.topo == Topo::Ridge ? kRidgeNightC : 0.0f);
    topoNight *= TopoNightShare(sky, uNight);
    if (site.shade == Shade::Closed)
        topoNight += 1.5f;
    const float nightShare = 1.0f - std::clamp(air.dayShape, 0.0f, 1.0f);
    float ta = air.tempC;
    float rh = air.rhPct;
    if (topoNight != 0.0f)
    {
        // Same air mass (dewpoint), colder or warmer air.
        const float td = DewpointC(ta, rh);
        ta += topoNight * nightShare;
        rh = std::min(100.0f, 100.0f * SaturationVapourHpa(td) / SaturationVapourHpa(ta));
    }
    if (s.soilMm > 0.0f)
    {
        const float td = DewpointC(ta, rh) + 4.0f * std::min(s.soilMm / 10.0f, 1.0f);
        rh = std::min(100.0f, 100.0f * SaturationVapourHpa(td) / SaturationVapourHpa(ta));
    }
    if (rain > 0.0f)
        rh = std::max(rh, 95.0f);
    rh += (100.0f - rh) * fogShare;

    // (p6b) The fuel at night: colder than the air under an open sky (none
    // under a closed canopy, half under a partial one), in the air's vapour.
    const float td = DewpointC(ta, rh);
    const float coverSky = site.shade == Shade::Closed ? 0.0f : (site.shade == Shade::Partial ? 0.5f : 1.0f);
    const float slopeSky = 0.5f * (1.0f + std::cos(site.slopeDeg * kDeg)); // the sky a slope sees
    // (a ridge stands above the night's inversion in the free wind: windier,
    // so its grass cools less, Hayes 1941's thermal belt; the inversion's
    // strength, TopoNightShare above, is the sheltered ground's)
    const float uFuel = site.topo == Topo::Ridge ? std::max(w.windMs, 0.0f) : uNight;
    const float tfNight = ta - NightFuelDepressionC(sky, uFuel) * nightSky * coverSky * slopeSky;
    const float rhNight = std::min(100.0f, 100.0f * SaturationVapourHpa(td) / SaturationVapourHpa(tfNight));

    // Sun at the fuel.
    float k = 0.0f;
    if (elev > 0.0f)
    {
        const float g = SolarIrradiance(elev, n);
        float ratio = 1.0f;
        if (site.slopeDeg > 0.0f)
        {
            const float sinE = std::sin(elev * kDeg), cosE = std::cos(elev * kDeg);
            const float sl = site.slopeDeg * kDeg;
            const float cosI =
                sinE * std::cos(sl) + cosE * std::sin(sl) * std::cos((env.sun.AzimuthDeg(h) - site.aspectDeg) * kDeg);
            ratio = std::min(std::max(cosI, 0.0f) / std::max(sinE, 0.05f), 3.0f);
        }
        const float diffuse = std::min(1.0f, 0.15f + 0.7f * n);
        float gf = g * (diffuse + (1.0f - diffuse) * ratio);
        gf *= site.shade == Shade::Closed ? 0.15f : (site.shade == Shade::Partial ? 0.5f : 1.0f);
        gf *= 1.0f - 0.7f * fogShare;
        k = std::clamp(gf / 1000.0f, 0.0f, 1.2f);
    }
    const float tf = tfNight + 25.0f * k * 5.0f / 9.0f;
    const float rhf = rhNight * (1.0f - 0.25f * k);
    const float emc = SimardEmc(tf, rhf);
    s.airTempC = ta;
    s.rhPct = rh;
    s.fuelTempC = tf;
    s.emc = emc;

    if (!s.init)
    {
        s.m1 = s.m10 = s.m100 = s.m1000 = std::max(emc, kFloor);
        s.init = true;
    }

    // The interception store fills before rain wets the fuel and empties by
    // evaporation after (linear, the consult: 0.4 to 0.6 mm/h in summer sun,
    // 0.1 to 0.15 overcast, 0.02 at night; three times slower under canopy).
    bool wetting = false;
    if (rain > 0.05f)
    {
        s.interceptMm += rain * dt;
        if (s.interceptMm >= storeCap)
        {
            s.interceptMm = storeCap;
            wetting = true;
        }
    }
    else
    {
        float evap = 0.02f + (elev > 0.0f ? 0.05f : 0.0f) + 0.45f * k;
        if (canopy)
            evap /= 3.0f;
        s.interceptMm = std::max(0.0f, s.interceptMm - evap * dt);
    }

    s.dew = false;
    if (wetting)
    {
        const float tgt1 = std::min(0.35f + 0.05f * rain, 0.6f);
        const float tau1 = std::clamp((10.0f / 60.0f) / std::max(rain, 0.2f), 0.05f, 0.5f);
        s.m1 = tgt1 + (s.m1 - tgt1) * std::exp(-dt / tau1);
        s.m10 = 0.35f + (s.m10 - 0.35f) * std::exp(-dt / 2.0f);
        s.m100 = 0.35f + (s.m100 - 0.35f) * std::exp(-dt / 60.0f);
        s.m1000 = 0.35f + (s.m1000 - 0.35f) * std::exp(-dt / 600.0f);
    }
    else
    {
        // One point of hysteresis: drying runs toward EMC + 0.01, wetting
        // toward EMC - 0.01 (Anderson 1990).
        const float e1 = emc + (s.m1 > emc ? 0.01f : -0.01f);
        const float tau1 = s.m1 > e1 ? (s.m1 > 0.35f ? 0.5f : 0.75f) : 1.5f;
        s.m1 = e1 + (s.m1 - e1) * std::exp(-dt / tau1);
        // (p6b) Dew where the fuel has fallen to the dewpoint (was: screen RH
        // at least 95 in a 10 m wind under 2 m/s: no Malden night ever had it)
        const float below = td - tfNight;
        if (below > 0.05f && site.shade != Shade::Closed)
        {
            const float rate = kDewRatePerH * std::min(below, 1.0f) * DewWindShare(uFuel) *
                               (site.shade == Shade::Partial ? 0.5f : 1.0f);
            if (rate > 0.0f)
            {
                s.dew = true;
                if (s.m1 < kDewCapM)
                    s.m1 = std::min(kDewCapM, s.m1 + rate * dt);
            }
        }
        if (fogShare > 0.5f)
        {
            // Fog deposition (the consult): radiation fog 3 to 5 points an
            // hour toward 0.35 to 0.40 in the open, wind-driven fog and drip
            // under trees 8 to 15 points toward 0.45 to 0.60.
            const bool driven = w.windMs > 3.0f;
            const float rate = (driven ? 0.10f : 0.04f) * fogShare;
            const float target = (driven && canopy) ? 0.50f : 0.37f;
            if (s.m1 < target)
                s.m1 = std::min(target, s.m1 + rate * dt);
        }
        s.m10 = emc + (s.m10 - emc) * std::exp(-dt / 10.0f);
        s.m100 = emc + (s.m100 - emc) * std::exp(-dt / 100.0f);
        s.m1000 = emc + (s.m1000 - emc) * std::exp(-dt / 1000.0f);
    }
    s.m1 = std::max(s.m1, kFloor);
    s.m10 = std::max(s.m10, kFloor);
    s.m100 = std::max(s.m100, kFloor);
    s.m1000 = std::max(s.m1000, kFloor);
}

void SpinUpFuelMoisture(FuelMoistureState& s, const MoistureSite& site, const MoistureEnv& env, float hourNow,
                        float hours, float dtSec)
{
    s.init = false;
    const int steps = std::max(1, static_cast<int>(std::lround(hours * 3600.0f / dtSec)));
    const double start = static_cast<double>(hourNow) - static_cast<double>(hours);
    for (int i = 0; i <= steps; ++i)
    {
        const double t = start + static_cast<double>(i) * dtSec / 3600.0;
        StepFuelMoisture(s, site, env, static_cast<float>(std::fmod(t + 2400.0, 24.0)), i == 0 ? 1e-3f : dtSec);
    }
}

// ---- Live fuel ----
namespace
{
struct LiveRow
{
    float woody[12], curingPct[12], herb[12], foliar[12];
};
constexpr float NA = 0.30f; // herb fully cured or dormant
constexpr LiveRow kLive[] = {
    // Mediterranean
    {{1.05f, 1.10f, 1.20f, 1.30f, 1.25f, 1.05f, 0.88f, 0.80f, 0.78f, 0.88f, 1.00f, 1.05f},
     {15, 10, 10, 20, 55, 90, 100, 100, 100, 90, 55, 30},
     {2.5f, 2.5f, 2.3f, 1.8f, 1.1f, 0.6f, NA, NA, NA, 2.5f, 2.8f, 2.6f},
     {1.15f, 1.15f, 1.10f, 1.05f, 1.12f, 1.25f, 1.15f, 1.10f, 1.05f, 1.10f, 1.15f, 1.15f}},
    // Temperate
    {{0.90f, 0.90f, 0.90f, 1.50f, 2.20f, 1.80f, 1.50f, 1.30f, 1.20f, 1.00f, 0.90f, 0.90f},
     {90, 95, 90, 60, 20, 15, 35, 50, 55, 70, 85, 90},
     {NA, NA, NA, 3.0f, 2.5f, 2.0f, 1.5f, 1.2f, 1.1f, 1.0f, NA, NA},
     {1.15f, 1.15f, 1.10f, 1.00f, 0.98f, 1.25f, 1.30f, 1.20f, 1.18f, 1.18f, 1.15f, 1.15f}},
    // CoolTemperate
    {{0.90f, 0.90f, 0.90f, 0.90f, 1.80f, 2.20f, 1.70f, 1.40f, 1.25f, 1.00f, 0.90f, 0.90f},
     {90, 95, 95, 80, 35, 15, 30, 40, 50, 70, 85, 90},
     {NA, NA, NA, NA, 3.0f, 2.5f, 1.8f, 1.4f, 1.2f, 1.0f, NA, NA},
     {1.15f, 1.15f, 1.12f, 1.05f, 0.95f, 1.05f, 1.35f, 1.25f, 1.20f, 1.18f, 1.15f, 1.15f}},
    // Desert
    {{0.85f, 0.95f, 1.05f, 1.00f, 0.85f, 0.70f, 0.62f, 0.60f, 0.58f, 0.60f, 0.65f, 0.75f},
     {80, 50, 40, 70, 95, 100, 100, 100, 100, 100, 100, 95},
     {1.5f, 2.0f, 2.0f, 1.2f, 0.6f, NA, NA, NA, NA, NA, NA, NA},
     {0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f, 0.85f}},
    // Levant
    {{1.00f, 1.08f, 1.18f, 1.25f, 1.15f, 0.95f, 0.82f, 0.75f, 0.72f, 0.78f, 0.90f, 0.98f},
     {15, 10, 10, 30, 70, 95, 100, 100, 100, 95, 65, 30},
     {2.5f, 2.5f, 2.2f, 1.6f, 0.9f, 0.5f, NA, NA, NA, 2.0f, 2.6f, 2.6f},
     {1.15f, 1.15f, 1.10f, 1.05f, 1.12f, 1.22f, 1.12f, 1.07f, 1.02f, 1.07f, 1.12f, 1.15f}},
};
constexpr float kMonthStart[13] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
float MonthCentre(int m)
{
    return 0.5f * (kMonthStart[m] + kMonthStart[m + 1]);
}
} // namespace

LiveFuel LiveFuelOf(Climate c, float dayOfYear)
{
    const LiveRow& r = kLive[static_cast<int>(c)];
    float d = std::fmod(dayOfYear, 365.0f);
    if (d < 0.0f)
        d += 365.0f;
    // Months i and j = i + 1 (wrapping) with d between their centres.
    int i = 11;
    for (int m = 0; m < 12; ++m)
        if (d >= MonthCentre(m))
            i = m;
    const int j = (i + 1) % 12;
    float c0 = MonthCentre(i), c1 = MonthCentre(j);
    if (c1 <= c0)
        c1 += 365.0f;
    if (d < c0)
        d += 365.0f;
    const float t = (d - c0) / (c1 - c0);
    LiveFuel l;
    l.woody = Lerp(r.woody[i], r.woody[j], t);
    l.curing = Lerp(r.curingPct[i], r.curingPct[j], t) / 100.0f;
    l.herb = Lerp(r.herb[i], r.herb[j], t);
    l.foliar = Lerp(r.foliar[i], r.foliar[j], t);
    return l;
}

// ---- What the fire reads ----
MoistureSample SampleMoisture(const FuelMoistureState& s, const LiveFuel& live)
{
    MoistureSample o;
    o.m1h = s.m1;
    o.m10h = s.m10;
    o.m100h = s.m100;
    o.m1000h = s.m1000;
    o.liveHerb = live.herb;
    o.liveWoody = live.woody;
    o.foliar = live.foliar;
    o.curing = live.curing;
    o.fuelTempC = s.fuelTempC;
    o.airTempC = s.airTempC;
    o.rhPct = s.rhPct;
    o.pIgnition = IgnitionProbability(s.m1, s.fuelTempC);
    return o;
}

float IgnitionProbability(float m1h, float fuelTempC)
{
    const float m = std::max(m1h, 0.0f) * 100.0f;
    const float t = fuelTempC;
    const float qign =
        144.5f - 0.266f * t - 0.00058f * t * t - 0.01f * t * m + 18.54f * (1.0f - std::exp(-0.151f * m)) + 6.4f * m;
    const float chi = (344.0f - qign) / 10.0f;
    if (chi <= 0.0f)
        return 0.0f;
    return std::clamp(0.000923f * std::pow(chi, 3.66f) / 50.0f, 0.0f, 1.0f);
}

float MoistureDamping(float m, float mx)
{
    if (mx <= 0.0f || m >= mx)
        return 0.0f;
    const float r = std::max(m, 0.0f) / mx;
    return std::clamp(1.0f - 2.59f * r + 5.11f * r * r - 3.52f * r * r * r, 0.0f, 1.0f);
}

float GrassRateMoistureFactor(float m, float mx)
{
    // Qig in Rothermel's Btu/lb: 250 + 1116 M.
    return MoistureDamping(m, mx) * 250.0f / (250.0f + 1116.0f * std::max(m, 0.0f));
}

float GrassPersistenceLimit(float wind10Ms)
{
    return wind10Ms * 3.6f > 10.0f ? 0.24f : 0.20f;
}

float NightWindFactor(const SunDay& sun, float hour, float overcast, float dayWind10Ms)
{
    const float len = sun.DayLengthH();
    if (len >= 23.9f)
        return 1.0f;
    const float set = sun.SunsetHour(), rise = sun.SunriseHour();
    // (p1m, the owner's "pick up mid-morning") the morning's wind comes back
    // as the night's inversion breaks, from an hour after sunrise to four
    // (was over the 1.5 h after sunrise: the fire picked up at 06:00 in July)
    constexpr float kMorningFromH = 1.0f, kMorningOverH = 3.0f;
    const float from = set - 1.0f;
    const float span = Wrap24(rise + kMorningFromH + kMorningOverH - from);
    const float t = Wrap24(hour - from);
    float wgt = 0.0f;
    if (t <= span)
        wgt = std::min(std::clamp(t / 3.5f, 0.0f, 1.0f), std::clamp((span - t) / kMorningOverH, 0.0f, 1.0f));
    const float rClear = std::clamp(0.25f + 0.06f * std::max(dayWind10Ms, 0.0f), 0.30f, 0.85f);
    const float r = Lerp(rClear, 0.85f, std::clamp(overcast, 0.0f, 1.0f));
    return 1.0f - wgt * (1.0f - r);
}

float TimberMoisture(const DayAir& day, bool indoor)
{
    const float t = 0.5f * (day.tmaxC + day.tminC);
    float rh = 0.5f * (day.rhMinPct + day.rhMaxPct);
    if (indoor)
        rh *= 0.8f;
    return SimardEmc(t, rh);
}

// ---- The field ----
void MoistureField::Reset()
{
    _s.fill(FuelMoistureState{});
}

void MoistureField::SpinUp(const MoistureEnv& env, float hourNow, float hours, float dtSec)
{
    for (int c = 0; c < kMoistureClasses; ++c)
        SpinUpFuelMoisture(_s[static_cast<std::size_t>(c)], SiteOfMoistureClass(c), env, hourNow, hours, dtSec);
}

void MoistureField::Step(const MoistureEnv& env, float hour, float dtSec)
{
    for (int c = 0; c < kMoistureClasses; ++c)
        StepFuelMoisture(_s[static_cast<std::size_t>(c)], SiteOfMoistureClass(c), env, hour, dtSec);
}

} // namespace Poseidon::firespread
