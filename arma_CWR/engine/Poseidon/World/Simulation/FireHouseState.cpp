#include <Poseidon/World/Simulation/FireHouseState.hpp>

#include <algorithm>
#include <cmath>

namespace Poseidon::firespread
{

namespace
{
constexpr float kDoorASqrtHRef = 0.9f * 2.0f * 1.41421356f; // a 0.9 x 2 m doorway (FireHeat.cpp's)
constexpr float kRoomSurfaceKwM2 = 250.0f, kHeapSurfaceKwM2 = 600.0f;

float Smooth(float e0, float e1, float x)
{
    if (e1 <= e0)
        return x >= e1 ? 1.0f : 0.0f;
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

bool OpenKind(HouseKind k)
{
    return k == HouseKind::Shed || k == HouseKind::Barn || k == HouseKind::FuelStation;
}

float Rel(const House& h, float t)
{
    return t >= 0.0f && h.firstFlameT >= 0.0f ? std::max(t - h.firstFlameT, 0.0f) : -1.0f;
}

bool Lit(ZonePhase p)
{
    return p == ZonePhase::Growing || p == ZonePhase::Flashed || p == ZonePhase::Decaying;
}

// Its growth before flashover (0..1): the hottest growing zone's heat over
// what flashes it (an attic: what involves it).
float GrowthShare(const House& h)
{
    float k = 0.0f;
    for (int i = 0; i < static_cast<int>(h.zones.size()); ++i)
    {
        const HouseZone& z = h.zones[static_cast<std::size_t>(i)];
        if (z.phase != ZonePhase::Growing)
            continue;
        const float ref = z.attic ? h.f.atticInvolveKw : ZoneFlashoverRefKw(h, i);
        k = std::max(k, z.q / std::max(ref, 1.0f));
    }
    return std::clamp(k, 0.0f, 1.0f);
}

float BurntShare(const House& h)
{
    float f0 = 0.0f, f = 0.0f;
    for (const HouseZone& z : h.zones)
    {
        f0 += z.fuel0MJ;
        f += z.fuelMJ;
    }
    return f0 > 0.0f ? std::clamp(1.0f - f / f0, 0.0f, 1.0f) : 0.0f;
}
} // namespace

float HouseTb(const House& h)
{
    return h.firstFlameT >= 0.0f ? h.t - h.firstFlameT : -1.0f;
}

HouseEvents HouseEventsOf(const House& h)
{
    HouseEvents e;
    e.flash = Rel(h, h.firstFlashT);
    e.roofOpen = Rel(h, h.roofOpenT);
    e.collapse = Rel(h, h.collapseT);
    e.floorFail = Rel(h, h.floorFailT);
    e.out = Rel(h, h.outT);
    // every room flashed (or out)
    float last = -1.0f;
    bool all = true, any = false;
    for (const HouseZone& z : h.zones)
    {
        if (z.attic)
            continue;
        if (z.flashT >= 0.0f)
        {
            last = std::max(last, z.flashT);
            any = true;
        }
        else if (z.phase != ZonePhase::Out)
            all = false;
    }
    if (all && any)
        e.spread = Rel(h, last);
    return e;
}

float HouseCapacityMW(const House& h)
{
    float kw = 0.0f;
    const bool open = OpenKind(h.spec.kind);
    for (const HouseZone& z : h.zones)
    {
        if (open)
            kw += kHeapSurfaceKwM2 * z.areaM2;
        else if (z.attic)
            kw += kRoomSurfaceKwM2 * z.areaM2;
        else
            kw += std::min(VentLimitedKw(ZoneWindowASqrtH(z) + (z.frontDoor ? kDoorASqrtHRef : 0.0f)),
                           kRoomSurfaceKwM2 * z.areaM2);
    }
    return std::max(kw * 1e-3f, 0.5f);
}

BuildingTimeline HouseLiveTimeline(const House& h, BuildingKind kind, const BuildingTimeline& drawn, float tb,
                                   float footD)
{
    BuildingTimeline t;
    t.kind = kind;
    t.glowSec = drawn.glowSec;
    t.smokeSec = drawn.smokeSec;
    const bool body = OpenKind(h.spec.kind);
    const HouseEvents e = HouseEventsOf(h);
    const float lead = std::max(tb, 0.0f) + kHouseEstLeadSec;
    // its first flame in the attic: a roof-first fire
    for (const HouseZone& z : h.zones)
        if (z.attic && z.firstFlameT >= 0.0f && z.firstFlameT <= h.firstFlameT)
            t.roofFirst = true;
    t.flashSec = e.flash >= 0.0f ? e.flash : std::max(lead, body ? kShedEstFlashSec : kHouseEstFlashSec);
    t.spreadSec = body ? t.flashSec : (e.spread >= 0.0f ? e.spread : std::max(lead, t.flashSec + 600.0f));
    // (from its first flashover, or from now while it has none: so the
    // estimate never steps back the moment it flashes over)
    const float flashFrom =
        e.flash >= 0.0f ? e.flash : std::max(std::max(tb, 0.0f), body ? kShedEstFlashSec : kHouseEstFlashSec);
    t.collapseSec = e.collapse >= 0.0f
                        ? e.collapse
                        : std::max(lead, flashFrom + (body ? kShedEstCollapseSec : kHouseEstCollapseSec));
    float floorAt = -1.0f;
    if (body)
        floorAt = e.collapse;
    else if (h.floors > 1)
        floorAt = e.floorFail;
    else if (e.collapse >= 0.0f)
        floorAt = e.collapse + kHouseEstFloorSec; // the rafters lie burning on its one floor
    t.floorSec = floorAt >= 0.0f ? std::max(floorAt, t.collapseSec)
                                 : std::max(lead, t.collapseSec + (body ? 0.0f : kHouseEstFloorSec));
    t.downSec = e.out >= 0.0f
                    ? std::max(e.out, 1.0f)
                    : std::max(lead + 540.0f, (body ? t.collapseSec + kShedEstDownSec : t.floorSec + kHouseEstDownSec));
    t.downSec = std::max(t.downSec, e.out >= 0.0f ? 1.0f : t.floorSec);
    t.peakMW = HouseCapacityMW(h);
    t.peakM =
        std::clamp(HeskestadFlameHeight(1000.0f * t.peakMW, (body ? 1.0f : 0.85f) * footD), 2.0f, body ? 15.0f : 12.0f);
    t.windowM = body ? 0.0f : WindowFlameHeight(1.0f, 1.2f);
    t.roofM = 0.5f * t.peakM;
    return t;
}

float HouseRoomWindowFlameM(const House& h, int zone, float tb)
{
    if (zone < 0 || zone >= static_cast<int>(h.zones.size()) || h.firstFlameT < 0.0f)
        return 0.0f;
    const HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    if (z.attic || z.windows <= 0 || !z.glass.out || !z.shutterGone || z.flashT < 0.0f)
        return 0.0f;
    if (z.phase != ZonePhase::Flashed && z.phase != ZonePhase::Decaying)
        return 0.0f;
    // (kaiju beam heat) a room flashed at once by a blast's flame front:
    // its window flames are out within kBlastFlameSec
    const float grow = ZoneFlashedAtOnce(z) ? kBlastFlameSec : kWindowGrowSec;
    float L = WindowFlameHeight(z.winW, z.winH) * Smooth(0.0f, grow, tb - Rel(h, z.flashT));
    if (z.phase == ZonePhase::Decaying)
        L *= std::clamp(z.fuelMJ / std::max(0.2f * z.fuel0MJ, 1e-3f), 0.0f, 1.0f);
    const HouseEvents e = HouseEventsOf(h);
    if (e.collapse >= 0.0f)
        L *= 1.0f - Smooth(e.collapse, e.collapse + kRoomRoofOpenSec, tb); // the openings draw air in
    if (z.floor > 0 && e.floorFail >= 0.0f)
        L *= 1.0f - Smooth(e.floorFail, e.floorFail + kRoomUpperOutSec, tb);
    return L;
}

RoomFire HouseRoomFireAt(const House& h, int zone, float tb)
{
    RoomFire r;
    if (zone < 0 || zone >= static_cast<int>(h.zones.size()) || h.firstFlameT < 0.0f)
        return r;
    const HouseZone& z = h.zones[static_cast<std::size_t>(zone)];
    if (z.attic)
        return r;
    const HouseEvents e = HouseEventsOf(h);
    // the house's smoke through its inner doors and stair into the rooms not burning
    const bool burning = h.outT < 0.0f;
    const float houseSmoke = burning ? std::clamp(HouseHrrKw(h) / 3000.0f, 0.0f, 1.0f) : 0.0f;
    const float seep = (h.f.innerDoorsOpen ? 0.5f : 0.25f) * houseSmoke;
    switch (z.phase)
    {
        case ZonePhase::Idle:
            r.layer = seep;
            break;
        case ZonePhase::Smoulder:
            r.layer = std::max(seep, z.igniteAt >= 0.0f ? 0.15f : 0.0f);
            break;
        case ZonePhase::Growing:
        {
            const float k = std::clamp(z.q / std::max(ZoneFlashoverRefKw(h, zone), 1.0f), 0.0f, 1.0f);
            r.fire = 0.04f + 0.26f * k;
            r.layer = std::max(seep, 0.2f + 0.8f * std::clamp(k / 0.6f, 0.0f, 1.0f));
            break;
        }
        case ZonePhase::Flashed:
        {
            // (kaiju beam heat) flashed at once: the room is alight within kBlastFlameSec
            const float flash = ZoneFlashedAtOnce(z) ? Smooth(0.0f, kBlastFlameSec, tb - Rel(h, z.flashT))
                                                     : Smooth(-10.0f, kRoomFlashSec, tb - Rel(h, z.flashT));
            r.fire = 0.3f + 0.7f * flash;
            r.layer = 1.0f + (kRoomFlashLayer - 1.0f) * flash;
            break;
        }
        case ZonePhase::Decaying:
        {
            const float share = std::clamp(z.fuelMJ / std::max(0.2f * z.fuel0MJ, 1e-3f), 0.0f, 1.0f);
            r.fire = 0.3f + 0.7f * share;
            r.layer = kRoomFlashLayer * share;
            break;
        }
        default: // out: a stalled room's last smoke
            r.layer = z.stalled ? 0.3f * (1.0f - Smooth(0.0f, kStallFadeSec, tb - Rel(h, z.outT))) : 0.0f;
            break;
    }
    if (e.collapse >= 0.0f)
    {
        const float open = Smooth(e.collapse, e.collapse + kRoomRoofOpenSec, tb);
        r.layer *= 1.0f - open;
        r.fire *= 1.0f - (z.floor > 0 ? 0.4f : 0.2f) * open;
    }
    if (z.floor > 0 && e.floorFail >= 0.0f)
        r.fire *= 1.0f - Smooth(e.floorFail, e.floorFail + kRoomUpperOutSec, tb);
    r.fire = std::clamp(r.fire, 0.0f, 1.0f);
    r.layer = std::clamp(r.layer, 0.0f, 1.0f);
    return r;
}

BuildingPhase HousePhaseOf(const House& h, BuildingKind kind, float tb, float footD, const BuildingTimeline& live)
{
    BuildingPhase p;
    if (h.firstFlameT < 0.0f || tb < 0.0f)
        return p;
    (void)kind;
    const HouseEvents e = HouseEventsOf(h);
    const bool body = OpenKind(h.spec.kind);
    p.collapsed = e.collapse >= 0.0f && tb >= e.collapse;
    if (e.out >= 0.0f && tb >= e.out)
    {
        if (p.collapsed)
            return BuildingPhaseAt(live, tb); // the rubble's afterglow and thin smoke
        // it died in a closed room: a thin smoke, then nothing
        const float a = tb - e.out;
        p.smoke = 0.3f * (1.0f - Smooth(0.0f, kStallFadeSec, a));
        p.black = 0.4f;
        p.over = a >= kStallFadeSec;
        return p;
    }
    const float hrr = HouseHrrKw(h);
    const float cap = 1000.0f * HouseCapacityMW(h);
    const float burnt = BurntShare(h);
    p.heatMW = hrr * 1e-3f;
    for (const HouseZone& z : h.zones)
        if (Lit(z.phase) && z.q > 30.0f)
            p.flaming = true;
    if (body)
    {
        p.bodyM = std::clamp(HeskestadFlameHeight(hrr, std::max(footD, 0.5f)), 0.0f, 15.0f);
        p.smoke = 0.25f + 0.75f * std::clamp(hrr / (0.5f * cap), 0.0f, 1.0f);
        p.black = h.spec.kind == HouseKind::FuelStation ? 1.0f : (h.spec.kind == HouseKind::Barn ? 0.7f : 0.85f);
        p.glow = p.collapsed ? 0.6f + 0.4f * burnt : 0.0f;
        return p;
    }
    // Its windows: the flashed rooms'.
    int total = 0;
    float lit = 0.0f, wM = 0.0f;
    for (int i = 0; i < static_cast<int>(h.zones.size()); ++i)
    {
        const HouseZone& z = h.zones[static_cast<std::size_t>(i)];
        if (z.attic)
            continue;
        total += z.windows;
        const float L = HouseRoomWindowFlameM(h, i, tb);
        if (L > 0.05f)
            lit += static_cast<float>(z.windows);
        wM = std::max(wM, L);
    }
    p.windows = total > 0 ? std::clamp(lit / static_cast<float>(total), 0.0f, 1.0f) : 0.0f;
    p.windowM = wM;
    // Over its walls: through the open roof (the attic's heat), then out of
    // the roofless shell (all of it), a burst as the roof falls in.
    const float attic = h.atticZone >= 0 ? h.zones[static_cast<std::size_t>(h.atticZone)].q : 0.0f;
    if (!p.collapsed)
    {
        if (e.roofOpen >= 0.0f && tb >= e.roofOpen && attic > 0.0f)
            p.topM = std::clamp(HeskestadFlameHeight(attic, 0.5f * footD), 0.5f, 10.0f);
    }
    else
    {
        const float burst = Smooth(e.collapse, e.collapse + 60.0f, tb);
        p.topM = std::clamp(HeskestadFlameHeight(hrr, 0.85f * footD), 0.0f, 12.0f) * (0.5f + 0.5f * burst);
    }
    // Low inside its shell once its floors are down.
    if (p.collapsed && (h.floors == 1 || (e.floorFail >= 0.0f && tb >= e.floorFail)))
        p.innerM = 2.5f * std::clamp((hrr - attic) / std::max(0.3f * cap, 1.0f), 0.0f, 1.0f);
    // Its smoke: grey from the eaves and a window as it grows, thickening and
    // darkening; black and pouring out once a room flashes over (a fully
    // involved house is smoked out); greying as the timber is spent.
    const bool flashed = e.flash >= 0.0f && tb >= e.flash;
    const float k = GrowthShare(h);
    if (!flashed)
    {
        p.smoke = 0.08f + 0.3f * k;
        p.black = 0.15f + 0.5f * k;
    }
    else
    {
        p.smoke = 0.4f + 0.6f * std::clamp(hrr / (0.4f * cap), 0.0f, 1.0f);
        p.black = p.collapsed ? 1.0f - 0.55f * Smooth(0.5f, 1.0f, burnt) : 1.0f;
    }
    p.glow = p.collapsed ? 0.4f + 0.6f * burnt : 0.0f;
    return p;
}

int HouseZoneOfWall(const House& h, int side, int floor)
{
    if (OpenKind(h.spec.kind) || h.roomsPerFloor <= 0)
        return 0;
    const int fl = std::clamp(floor, 0, std::max(h.floors - 1, 0));
    const int zone = fl * h.roomsPerFloor + ((side & 3) % h.roomsPerFloor);
    return std::clamp(zone, 0, static_cast<int>(h.zones.size()) - 1);
}

HouseEmbers HouseEmbersAt(const House& h, bool body, float tb, float dayIndex)
{
    HouseEmbers out;
    const HouseEvents e = HouseEventsOf(h);
    const float s = std::clamp(dayIndex, -0.5f, 1.2f);
    // (route consult) a shed's or barn's timber and hay throw more, from its
    // flashover; its flames over the walls and its body share them
    const bool timber = h.spec.kind == HouseKind::Shed || h.spec.kind == HouseKind::Barn;
    const float half = timber || body ? 0.5f : 1.0f;
    out.medianM = DayBlend(kHouseEmberMedianTypM, kHouseEmberMedianWorstM, s);
    out.capM = DayBlend(timber ? kShedEmberCapTypM : kHouseEmberCapTypM,
                        timber ? kShedEmberCapWorstM : kHouseEmberCapWorstM, s);
    if (e.collapse >= 0.0f && tb >= e.collapse && tb < e.collapse + kHouseBurstSec)
    {
        out.rate = half *
                   DayBlend(timber ? kShedBurstTyp : kHouseBurstTyp, timber ? kShedBurstWorst : kHouseBurstWorst, s) /
                   kHouseBurstSec;
        return out;
    }
    // the roof open (a shed or barn: from its flashover, its cladding through)
    const float from = timber || body ? e.flash : e.roofOpen;
    const float span = timber ? kShedEmberSec : kHouseEmberSec;
    if (from < 0.0f || tb < from || tb >= from + span || (e.out >= 0.0f && tb >= e.out))
    {
        out.rate = 0.0f;
        return out;
    }
    out.rate = half * DayBlend(timber ? kShedEmberRateTyp : kHouseEmberRateTyp,
                               timber ? kShedEmberRateWorst : kHouseEmberRateWorst, s);
    return out;
}

} // namespace Poseidon::firespread
