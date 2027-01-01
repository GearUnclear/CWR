#include <Poseidon/World/Simulation/FireMoisture.hpp>
#include <Poseidon/World/Simulation/FireSave.hpp>

#include <algorithm>
#include <cmath>

namespace Poseidon::firespread
{

namespace
{
float Smooth01(float x)
{
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

float LerpF(float a, float b, float t)
{
    return a + (b - a) * t;
}

DayAir LerpAir(const DayAir& a, const DayAir& b, float t)
{
    DayAir o;
    o.tmaxC = LerpF(a.tmaxC, b.tmaxC, t);
    o.tminC = LerpF(a.tminC, b.tminC, t);
    o.rhMinPct = LerpF(a.rhMinPct, b.rhMinPct, t);
    o.rhMaxPct = LerpF(a.rhMaxPct, b.rhMaxPct, t);
    return o;
}

constexpr std::int64_t kDaySec = 86400;
} // namespace

double MoistureClockSec(int year, float timeInYear, float timeOfDay)
{
    // The clock's day: its year fraction is day + time of day over 365 (the
    // time of day kept at full precision, the year fraction to about 2 s).
    const double tod = std::clamp(static_cast<double>(timeOfDay), 0.0, 1.0);
    const double day = std::round(static_cast<double>(timeInYear) * 365.0 - tod);
    return ((static_cast<double>(year) * 365.0) + day + tod) * static_cast<double>(kDaySec);
}

float WorstDayShare(float overcast, float wind10Ms)
{
    const float clear = Smooth01((kWorstClearNone - overcast) / (kWorstClearNone - kWorstClearFull));
    const float windy = Smooth01((wind10Ms - kWorstWindFrom) / (kWorstWindFull - kWorstWindFrom));
    return clear * windy;
}

float DampDayShare(float overcast)
{
    return Smooth01((overcast - kDampFrom) / (kDampFull - kDampFrom));
}

DayAir BlendDayAir(Climate c, float dayOfYear, float worst, float damp)
{
    const DayAir typ = ClimateDayAir(c, dayOfYear, FireDay::Typical);
    DayAir a = typ;
    if (damp > 0.0f)
        a = LerpAir(a, ClimateDayAir(c, dayOfYear, FireDay::Damp), damp);
    if (worst > 0.0f)
        a = LerpAir(a, ClimateDayAir(c, dayOfYear, FireDay::Worst), worst);
    return a;
}

void MoistureDriver::SetDayOverride(int day)
{
    const int d = day < 0 || day > static_cast<int>(FireDay::Damp) ? -1 : day;
    if (d != _dayOverride)
    {
        _dayOverride = d;
        _ready = false; // the day's air is another: spin up anew
    }
}

void MoistureDriver::SetPerClass(bool on)
{
    if (on != _perClass)
    {
        _perClass = on;
        _tableInit = false;
    }
}

MoistureEnv MoistureDriver::EnvAt(const MoistureInputs& in, std::int64_t k, float& hour, float& doy)
{
    const std::int64_t sec = k * static_cast<std::int64_t>(kMoistureStepSec);
    const std::int64_t day = sec >= 0 ? sec / kDaySec : (sec - kDaySec + 1) / kDaySec;
    hour = static_cast<float>(static_cast<double>(sec - day * kDaySec) / 3600.0);
    const std::int64_t dy = ((day % 365) + 365) % 365;
    doy = static_cast<float>(dy);
    if (day != _liveDay)
    {
        // Live fuel, curing and foliar for the date (changes by the day only,
        // so the grid re-solves for it at most once a day).
        _live = LiveFuelOf(in.climate, doy + 0.5f);
        _liveDay = day;
    }
    MoistureEnv env;
    if (_dayOverride >= 0)
    {
        env.air = ClimateDayAir(in.climate, doy + hour / 24.0f, static_cast<FireDay>(_dayOverride));
        _worst = _dayOverride == static_cast<int>(FireDay::Worst) ? 1.0f : 0.0f;
        _damp = _dayOverride == static_cast<int>(FireDay::Damp) ? 1.0f : 0.0f;
    }
    else
    {
        _worst = WorstDayShare(_ovcMean, _windMean);
        _damp = DampDayShare(_ovcMean) * (1.0f - _worst);
        env.air = BlendDayAir(in.climate, doy + hour / 24.0f, _worst, _damp);
    }
    // The sun the player sees at that date (the engine's own latitude).
    env.sun = SunDayEngine(in.latitudeRad, static_cast<float>((static_cast<double>(dy) + hour / 24.0) / 365.0));
    env.weather = in.weather;
    _air = env.air;
    _sun = env.sun;
    _hour = hour;
    return env;
}

void MoistureDriver::StepLattice(const MoistureInputs& in, std::int64_t k)
{
    const float a = 1.0f - std::exp(-static_cast<float>(kMoistureStepSec) / kDayMeanTauSec);
    _ovcMean += (std::clamp(in.weather.overcast, 0.0f, 1.0f) - _ovcMean) * a;
    _windMean += (std::max(in.weather.windMs, 0.0f) - _windMean) * a;
    float hour = 0.0f, doy = 0.0f;
    const MoistureEnv env = EnvAt(in, k, hour, doy);
    _field.Step(env, hour, static_cast<float>(kMoistureStepSec));
    _steps++;
}

void MoistureDriver::SpinUp(const MoistureInputs& in, std::int64_t k)
{
    _ovcMean = std::clamp(in.weather.overcast, 0.0f, 1.0f);
    _windMean = std::max(in.weather.windMs, 0.0f);
    float hour = 0.0f, doy = 0.0f;
    MoistureEnv env = EnvAt(in, k, hour, doy);
    // 47 h of the date's weather without rain, then the soil bucket from the
    // world's wetness and the last hour with the weather as it is (rain too).
    MoistureEnv dry = env;
    dry.weather.rain = 0.0f;
    _field.Reset();
    _field.SpinUp(dry, hour - 1.0f, kMoistureSpinUpH - 1.0f, kMoistureSpinUpStepSec);
    const float soil = 10.0f * std::clamp(in.wetSurface, 0.0f, 1.0f);
    for (int c = 0; c < kMoistureClasses; ++c)
        _field.Class(c).soilMm = std::max(_field.Class(c).soilMm, soil);
    const int last = static_cast<int>(3600.0f / kMoistureSpinUpStepSec);
    for (int i = 1; i <= last; ++i)
        _field.Step(env, hour - 1.0f + static_cast<float>(i) * kMoistureSpinUpStepSec / 3600.0f,
                    kMoistureSpinUpStepSec);
    _k = k;
    _ready = true;
    _tableInit = false;
    _spinups++;
}

bool MoistureDriver::BuildTable()
{
    bool changed = !_tableInit;
    const int n = TableN();
    for (int i = 0; i < n; ++i)
    {
        const int cls = _perClass ? i : OpenFlatMoistureClass();
        const FuelMoistureState& s = _field.Class(cls);
        Moisture& t = _table[static_cast<std::size_t>(i)];
        const bool move = !_tableInit || std::fabs(s.m1 - t.m1h) > kMoistureResolveStep ||
                          std::fabs(s.m10 - t.m10h) > kMoistureResolveStep ||
                          std::fabs(s.m100 - t.m100h) > kMoistureResolveStep;
        Moisture m = t;
        if (move)
        {
            m.m1h = s.m1;
            m.m10h = s.m10;
            m.m100h = s.m100;
        }
        m.mLive = _live.woody;
        m.foliar = _live.foliar;
        m.curing = _live.curing;
        m.mHerb = _live.herb;
        m.mxGrass = kGrassExtinction;
        if (m.m1h != t.m1h || m.m10h != t.m10h || m.m100h != t.m100h || m.mLive != t.mLive || m.foliar != t.foliar ||
            m.curing != t.curing || m.mHerb != t.mHerb || m.mxGrass != t.mxGrass)
        {
            t = m;
            changed = true;
        }
    }
    _tableInit = true;
    return changed;
}

bool MoistureDriver::Update(const MoistureInputs& in)
{
    const double now = MoistureClockSec(in.year, in.timeInYear, in.timeOfDay);
    const auto k = static_cast<std::int64_t>(std::floor(now / kMoistureStepSec));
    if (!_ready || k < _k || k - _k > kMoistureCatchSteps)
        SpinUp(in, k);
    else
        while (_k < k)
            StepLattice(in, ++_k);
    bool changed = BuildTable();
    // Night stability (S7), in steps of 0.01 so the grid's heads go stale
    // only every few minutes through the evening.
    const float f = std::round(100.0f * NightWindFactor(_sun, _hour, _ovcMean, _windMean)) / 100.0f;
    if (f != _midflame)
    {
        _midflame = f;
        changed = true;
    }
    return changed;
}

MoistureSample MoistureDriver::Sample(int cls) const
{
    return _field.Sample(std::clamp(cls, 0, kMoistureClasses - 1), _live);
}

// ---- (step 15) saving ----
void MoistureDriver::Save(SaveWriter& w) const
{
    w.U32(LayoutTag({sizeof(FuelMoistureState), sizeof(DayAir), sizeof(SunDay), sizeof(LiveFuel), sizeof(Moisture),
                     static_cast<std::size_t>(kMoistureClasses)}));
    for (int c = 0; c < kMoistureClasses; ++c)
        w.Pod(_field.Class(c));
    w.Bool(_ready);
    w.Pod(_k);
    w.I32(_dayOverride);
    w.Bool(_perClass);
    w.Bool(_tableInit);
    w.F32(_ovcMean);
    w.F32(_windMean);
    w.F32(_worst);
    w.F32(_damp);
    w.F32(_hour);
    w.Pod(_air);
    w.Pod(_sun);
    w.Pod(_live);
    w.Pod(_liveDay);
    w.F32(_midflame);
    w.PodVec(_table);
    w.I32(_spinups);
    w.Pod(_steps);
}

bool MoistureDriver::Load(SaveReader& r, std::uint32_t version)
{
    if (version != kSaveVersion ||
        r.U32() != LayoutTag({sizeof(FuelMoistureState), sizeof(DayAir), sizeof(SunDay), sizeof(LiveFuel),
                              sizeof(Moisture), static_cast<std::size_t>(kMoistureClasses)}))
        return false;
    MoistureDriver d;
    for (int c = 0; c < kMoistureClasses; ++c)
        r.Pod(d._field.Class(c));
    d._ready = r.Bool();
    r.Pod(d._k);
    d._dayOverride = r.I32();
    d._perClass = r.Bool();
    d._tableInit = r.Bool();
    d._ovcMean = r.F32();
    d._windMean = r.F32();
    d._worst = r.F32();
    d._damp = r.F32();
    d._hour = r.F32();
    r.Pod(d._air);
    r.Pod(d._sun);
    r.Pod(d._live);
    r.Pod(d._liveDay);
    d._midflame = r.F32();
    r.PodVec(d._table);
    d._spinups = r.I32();
    r.Pod(d._steps);
    if (!r.Ok() || d._table.size() != static_cast<std::size_t>(kMoistureClasses))
        return false;
    *this = std::move(d);
    return true;
}

} // namespace Poseidon::firespread
