#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>
#include <Poseidon/World/Simulation/FireBlast.hpp>
#include <Poseidon/World/Simulation/FireBlastDamage.hpp>
#include <Poseidon/World/Simulation/FireBlastHurt.hpp>
#include <Poseidon/World/Simulation/FireBuildingShell.hpp>
#include <Poseidon/World/Simulation/FireBurn.hpp>
#include <Poseidon/World/Simulation/FireHeatWorld.hpp>
#include <Poseidon/World/Simulation/FireHouseState.hpp>
#include <Poseidon/World/Simulation/FireIgnite.hpp>
#include <Poseidon/World/Simulation/FireMoisture.hpp>
#include <Poseidon/World/Simulation/FireSave.hpp>
#include <Poseidon/World/Simulation/FirePlume.hpp>
#include <Poseidon/World/Simulation/FireShell.hpp>
#include <Poseidon/World/Simulation/FireSpread.hpp>
#include <Poseidon/World/Simulation/FireVoices.hpp>
#include <Poseidon/World/Simulation/FireWreckFuel.hpp>

#include <Evaluator/express.hpp>
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/AICenter.hpp>
#include <Poseidon/AI/Path/ArcadeWaypoint.hpp>
#include <Poseidon/Audio/SoundScene.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Foundation/Containers/BoolArray.hpp>
#include <Poseidon/Foundation/Framework/DebugLog.hpp>
#include <Poseidon/Foundation/Logging/Logging.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Game/Commands/GameStateExt.hpp>
#include <Poseidon/Graphics/Core/Engine.hpp>
#include <Poseidon/Graphics/Rendering/Effects/Smokes.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/CombatLights.hpp>
#include <Poseidon/Graphics/Rendering/Shape/Shape.hpp>
#include <Poseidon/Graphics/Textures/TextureBank.hpp>
#include <Poseidon/Network/Network.hpp>
#include <Poseidon/World/Entities/Infantry/SoldierOld.hpp>
#include <Poseidon/World/Entities/Vehicles/Air/Airplane.hpp>
#include <Poseidon/World/Entities/Vehicles/Air/Helicopter.hpp>
#include <Poseidon/World/Entities/Vehicles/Ground/Motorcycle.hpp>
#include <Poseidon/World/Entities/Vehicles/Ground/Tank.hpp>
#include <Poseidon/World/Entities/Vehicles/House.hpp>
#include <Poseidon/World/Entities/Vehicles/Misc/Ship.hpp>
#include <Poseidon/World/Entities/Vehicles/Transport.hpp>
#include <Poseidon/World/Entities/Weapons/Shots.hpp>
#include <Poseidon/World/MapTypes.hpp>
#include <Poseidon/World/Scene/Camera/Camera.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/World/Terrain/Roads.hpp>
#include <Poseidon/World/World.hpp>
#include <Random/randomGen.hpp>

#include <SDL3/SDL_filesystem.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Poseidon::firespread
{

bool Enabled()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD");
        return v && v[0] != '\0' && std::strcmp(v, "0") != 0;
    }();
    return on;
}

bool BlastRealism()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD_BLAST");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on && Enabled();
}

bool Flee2()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD_FLEE2");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on && Enabled();
}

bool LodHold()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD_LODHOLD");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on && Enabled();
}

bool IgniteSources()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD_IGNITE");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on && Enabled();
}

bool TaaVeil()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD_TAAVEIL");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on && Enabled();
}

bool Voices()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD_VOICES");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on && Enabled();
}

namespace
{
float EnvFloat(const char* name, float def)
{
    const char* v = std::getenv(name);
    return (v && v[0]) ? static_cast<float>(std::atof(v)) : def;
}

using Clock = std::chrono::steady_clock;
double MsSince(Clock::time_point t0)
{
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

// The smoke over and downwind of the fire on a coarse grid of blocks: fed by
// the flaming cells, carried by the wind, thinning with time. It places the
// drawn smoke and it is what AI sight looks through, so the two agree.
struct SmokeField
{
    static constexpr float kBlock = 32.0f;
    static constexpr float kTopM = 60.0f; // plume depth above the ground that blocks sight
    int x0 = 0, z0 = 0, nx = 0, nz = 0;   // block index origin and size
    std::vector<float> d, tmp, src, heat, ground;
    std::vector<float> woody; // the share of src from shrubs and timber (0.7 a unit) and torching crowns (1)

    bool Valid() const { return nx > 0 && nz > 0; }
    int Idx(int bx, int bz) const { return (bz - z0) * nx + (bx - x0); }
    bool In(int bx, int bz) const { return bx >= x0 && bz >= z0 && bx < x0 + nx && bz < z0 + nz; }
    static int Block(float v) { return static_cast<int>(std::floor(v / kBlock)); }

    // Grows to cover a box of world metres (with a margin), keeping what it holds.
    void Cover(float minX, float minZ, float maxX, float maxZ)
    {
        const int margin = 14;
        const int bx0 = Block(minX) - margin, bz0 = Block(minZ) - margin;
        const int bx1 = Block(maxX) + margin, bz1 = Block(maxZ) + margin;
        if (Valid() && bx0 >= x0 && bz0 >= z0 && bx1 < x0 + nx && bz1 < z0 + nz)
            return;
        const int nx0 = std::min(bx0, Valid() ? x0 : bx0), nz0 = std::min(bz0, Valid() ? z0 : bz0);
        const int nx1 = std::max(bx1, Valid() ? x0 + nx - 1 : bx1), nz1 = std::max(bz1, Valid() ? z0 + nz - 1 : bz1);
        SmokeField g;
        g.x0 = nx0;
        g.z0 = nz0;
        g.nx = nx1 - nx0 + 1;
        g.nz = nz1 - nz0 + 1;
        const std::size_t n = static_cast<std::size_t>(g.nx) * g.nz;
        g.d.assign(n, 0.0f);
        g.src.assign(n, 0.0f);
        g.woody.assign(n, 0.0f);
        g.heat.assign(n, 0.0f);
        g.ground.assign(n, 0.0f);
        for (int bz = g.z0; bz < g.z0 + g.nz; ++bz)
            for (int bx = g.x0; bx < g.x0 + g.nx; ++bx)
            {
                const int k = g.Idx(bx, bz);
                if (In(bx, bz))
                {
                    g.d[k] = d[Idx(bx, bz)];
                    g.ground[k] = ground[Idx(bx, bz)];
                }
                else if (GLandscape)
                {
                    g.ground[k] = GLandscape->SurfaceY((bx + 0.5f) * kBlock, (bz + 0.5f) * kBlock);
                }
            }
        *this = std::move(g);
    }

    float At(float x, float z) const
    {
        const int bx = Block(x), bz = Block(z);
        return In(bx, bz) ? d[Idx(bx, bz)] : 0.0f;
    }

    // Carries the smoke downwind (semi-Lagrangian, bilinear), thins it, adds the sources.
    void Step(float dt, float wx, float wz)
    {
        if (!Valid())
            return;
        tmp.assign(d.size(), 0.0f);
        const float sx = wx * dt / kBlock, sz = wz * dt / kBlock;
        const float keep = std::exp(-dt / 45.0f);
        for (int j = 0; j < nz; ++j)
            for (int i = 0; i < nx; ++i)
            {
                const float fx = static_cast<float>(i) - sx, fz = static_cast<float>(j) - sz;
                const int ix = static_cast<int>(std::floor(fx)), iz = static_cast<int>(std::floor(fz));
                const float ax = fx - ix, az = fz - iz;
                auto get = [&](int a, int b) { return (a >= 0 && b >= 0 && a < nx && b < nz) ? d[b * nx + a] : 0.0f; };
                const float v = (get(ix, iz) * (1 - ax) + get(ix + 1, iz) * ax) * (1 - az) +
                                (get(ix, iz + 1) * (1 - ax) + get(ix + 1, iz + 1) * ax) * az;
                const int k = j * nx + i;
                tmp[k] = std::min(4.0f, v * keep + src[k] * dt);
            }
        d.swap(tmp);
    }

    // Transmittance along a line: Beer-Lambert through the smoke below the plume top.
    float Transmittance(Vector3Par from, Vector3Par to) const
    {
        if (!Valid())
            return 1.0f;
        const float minX = x0 * kBlock, minZ = z0 * kBlock, maxX = (x0 + nx) * kBlock, maxZ = (z0 + nz) * kBlock;
        if (std::max(from.X(), to.X()) < minX || std::min(from.X(), to.X()) > maxX ||
            std::max(from.Z(), to.Z()) < minZ || std::min(from.Z(), to.Z()) > maxZ)
            return 1.0f;
        const Vector3 seg = to - from;
        const float len = seg.Size();
        if (len < 1.0f)
            return 1.0f;
        const int n = std::min(160, static_cast<int>(len / 16.0f) + 1);
        const float ds = len / n;
        float tau = 0.0f;
        for (int s = 0; s < n; ++s)
        {
            const Vector3 p = from + seg * ((s + 0.5f) / n);
            const int bx = Block(p.X()), bz = Block(p.Z());
            if (!In(bx, bz))
                continue;
            const int k = Idx(bx, bz);
            if (d[k] <= 0.002f || p.Y() - ground[k] > kTopM)
                continue;
            tau += d[k] * ds;
        }
        // Extinction 0.04 per metre at density 1: 25 m of a dense plume dims sight to a third.
        return std::exp(-0.04f * tau);
    }
};

// A plant cell's key (its 8 m cell's indices), and a plant's own (its position).
inline std::uint64_t PlantCellKey(float x, float z, float cellM)
{
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(static_cast<int>(std::floor(x / cellM)))) << 32) |
           static_cast<std::uint32_t>(static_cast<int>(std::floor(z / cellM)));
}
inline std::uint64_t PlantKey(float x, float z)
{
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(static_cast<int>(std::floor(x * 10.0f)))) << 32) |
           static_cast<std::uint32_t>(static_cast<int>(std::floor(z * 10.0f)));
}
// One standing in a cell (FuelAt records them): its foot (world m), its
// height and its crown's radius (m), its class and its shape's name.
struct Plant
{
    float x = 0.0f, z = 0.0f, y = 0.0f;
    float h = 0.0f, r = 0.0f;
    PlantClass cls = PlantClass::Thicket;
    std::string name;
};
// One flaring (FireWorld::Draw): the plant, when its flare began on the
// fire's clock, the midflame wind there, and what the smoke and the lights
// take from it this frame; its drawn peak for the log (its main tongues
// while it is full: the tallest tip and flame, and their means).
struct Flare
{
    Plant p;
    double start = 0.0;
    float midflame = 0.0f;
    std::uint32_t key = 0;
    float strength = 0.0f, flameM = 0.0f;
    float dirX = 0.0f, dirZ = 1.0f; // the wind's direction when it began (its feet's lee side: fixed)
    float peakTip = 0.0f, peakFlame = 0.0f, tipSum = 0.0f, flameSum = 0.0f;
    int peakN = 0;
    bool logged = false;
};
// A plant's own fire (FireWorld::UpdatePlants; FireSpreadWorld.hpp PlantKind,
// PlantLookOf and PlantTable): the plant, its kind, its slots in the table,
// the earliest moment the drawn flames of a cell seen so far reach it
// (candidate: the cell's front, its intensity and flame, its fuel's wind) and
// when they did (contact, < 0 not yet), when the surface front reached its
// trunk if it torched (torchFront), and its look.
struct PlantFire
{
    Plant p;
    PlantKind kind = PlantKind::Broadleaf;
    int slots[4] = {-1, -1, -1, -1};
    double candidate = 1.0e30, contact = -1.0, torchFront = -1.0;
    float kwM = 0.0f, flameM = 0.0f, dirX = 0.0f, dirZ = 1.0f, midflame = 0.0f;
    bool scheduled = false, flared = false, torched = false, final = false;
    // (step 14, heat on) its contact came from its own ledgers (its leaves
    // browning by heat, a burning wreck beside it) before any drawn front
    // reached it: the front's reach still sets its bark (OfferPlant)
    bool heatContact = false;
    float heatTopM = -1.0f;     // the scorch top its ledger last gave (m; < 0 none yet)
    float heatTopDrawn = -1.0f; // (step 16) the top last written to its slot (m; not saved: < 0 writes it again)
    float flareOffSec = 0.0f;   // its ledger's flare this long after its contact (its sweep's times move by it)
    int heatLevelLogged = 0;
    PlantLook look;
};
inline bool HeatPlantKind(PlantKind k)
{
    return k == PlantKind::Thicket || k == PlantKind::Leafy || k == PlantKind::Reed || k == PlantKind::Olive;
}
// A plant table starts with kPlantSlotsStart slots and doubles while more
// than a third are taken (PlantTable), to kPlantSlotsMax; a plant's look is final
// kPlantFinalSec after its contact (every sweep and rise long over), within
// the shader clock's wrap.
constexpr int kPlantSlotsStart = 4096, kPlantSlotsMax = 32768;
constexpr double kPlantFinalSec = 400.0, kPlantLogM = 300.0;

// ---- Buildings (buildings builder) ----
// One building the fire knows (FuelAt registers every one it sees): its
// object, kind and box (world: its footprint's centre, its local x and z
// axes, half extents, the ground under it, its height and wall tops), whether
// a bush or a conifer stands against it; then its fire: the pass scheduled
// (the moment the drawn front reaches its apron) and the last one drawn, when
// its first flame inside began (catchAt, < 0 not caught) on the fire's clock
// and its timeline, whether the stock destruction, its embers and its heat
// on the things round it are done, its place among the burning, and its
// slots in the plant table (its burnt look).
struct Building
{
    Object* obj = nullptr;
    std::string name;
    BuildingKind kind = BuildingKind::StoneHouse;
    float cx = 0.0f, cz = 0.0f, y = 0.0f;
    float ax = 1.0f, az = 0.0f, bx = 0.0f, bz = 1.0f;
    float hx = 1.0f, hz = 1.0f;
    float h = 3.0f, wallM = 2.0f;
    // (H3) the walls its window flames stand on (FireShell.hpp WallFrameOf:
    // its burnt shell's measured walls, else its footprint)
    WallFrame walls;
    bool veg = false;
    std::uint32_t seed = 0;
    double passAt = -1.0, lastPass = -1.0e9;
    float passKwM = 0.0f, passFlameM = 0.0f;
    int passes = 0;
    bool scheduled = false, ember = false;
    double catchAt = -1.0;
    // its own fire's clock (s since its first flame inside; negative through
    // its delay), run on by the frames' time times the test aid objtime, so
    // a change of that factor never jumps it
    double tb = -1.0e9;
    BuildingTimeline tl;
    // (b911, steps 9 and 10) with Params::heat on, caught by heat and burning
    // as its House (FireHouseState.hpp): its drawn timeline kept for its
    // afterglow only (tl is then its live one, rebuilt each frame), its
    // footprint's diameter, each look room's House zone, by its openings' wall
    bool physics = false;
    BuildingTimeline tl0;
    float footD = 6.0f;
    std::int8_t roomZone[kRoomsMax] = {};
    bool live = false, destroyed = false, embersDone = false, heatDone = false, over = false, waiting = false;
    int slots[4] = {-1, -1, -1, -1};
    float lookDone = 0.0f; // the share of its burnt look last written (WriteBuildingLook)
    // (shell geometry, end-state agent) its burnt shell worn now
    // (FireShell.hpp ShellStageOf): -1 none, 0 piers, inner walls, rubble and
    // the collision cut while its roof falls, 1 what the fire took hidden too
    int shellStage = -1;
    float nowHeat = 0.0f; // how hard its rooms burn now (0..1; Gameplay: a man inside)
    // (the inside task) its openings (FireRoom.hpp, from its shape: in its
    // own frame from its origin, the object's position: side, along its
    // wall a0..a1, y0..y1 over its ground), its walls' plan in that frame
    // (x0, x1, z0, z1), its rooms, and its look's two extra feet in the
    // plant table (its rooms and openings for the shader, burnInterior):
    // none without openings (its stock windows are drawn as before)
    struct Open
    {
        int side = 0, room = 0;
        float a0 = 0.0f, a1 = 0.0f, y0 = 0.0f, y1 = 0.0f;
        OpeningKind kind = OpeningKind::Glass;
    };
    std::vector<Open> open;
    float wallsBox[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    RoomGrid rooms;
    int xslots[2][4] = {{-1, -1, -1, -1}, {-1, -1, -1, -1}};
    // The point (x, z) in its own frame (lx along its x axis, lz along its z).
    void Local(float x, float z, float& lx, float& lz) const
    {
        const float dx = x - cx, dz = z - cz;
        lx = dx * ax + dz * az;
        lz = dx * bx + dz * bz;
    }
    // (x, z) lies in its footprint grown by `grow` metres.
    bool Inside(float x, float z, float grow) const
    {
        float lx, lz;
        Local(x, z, lx, lz);
        return std::fabs(lx) <= hx + grow && std::fabs(lz) <= hz + grow;
    }
    // The gap (m) from (x, z) to its footprint (0 inside).
    float Gap(float x, float z) const
    {
        float lx, lz;
        Local(x, z, lx, lz);
        const float ox = std::max(std::fabs(lx) - hx, 0.0f), oz = std::max(std::fabs(lz) - hz, 0.0f);
        return std::sqrt(ox * ox + oz * oz);
    }
    // The gap between two footprints (m), from their corners and edges.
    float GapTo(const Building& o) const
    {
        float g = 1e9f;
        for (int k = 0; k < 4; ++k)
        {
            const float sx = (k & 1) ? 1.0f : -1.0f, sz = (k & 2) ? 1.0f : -1.0f;
            g = std::min(
                g, Gap(o.cx + (o.ax * o.hx * sx + o.bx * o.hz * sz), o.cz + (o.az * o.hx * sx + o.bz * o.hz * sz)));
            g = std::min(g, o.Gap(cx + (ax * hx * sx + bx * hz * sz), cz + (az * hx * sx + bz * hz * sz)));
        }
        return g;
    }
};
// A building's slots in the plant table (its burnt look, the object main's
// burnBuilding) carry kBuildingMark in their kind field.
constexpr float kBuildingMark = 7777.0f;

// A cell that has burnt (FireWorld::Draw keeps one for each cell it has seen
// burning, until kAfterKeepSec after its front left): its last live view,
// when its front reached it on the fire's clock, its drawn residence time,
// when its torching crown went out (< 0: none), and the frame it was last
// live in. Its drawn band, tail and debris burn on from it.
struct Afterburn
{
    BurningView v;
    double caught = 0.0, torchEndAt = -1.0;
    float trDraw = 0.0f;
    float gridX = 0.0f, gridZ = 1.0f; // its rows' direction when it lit all at once (the wind when first seen)
    std::uint32_t frame = 0;
    // Its debris pieces' times off the view's age (FrontAgeAt there less the
    // view's age; kPieceBare on the road's bare surface), in the order Draw
    // visits them, read at pieceFrame (a live cell's are read again every
    // kPieceRefreshFrames: its front barely moves in that time).
    std::vector<float> pieceAge;
    std::uint32_t pieceFrame = 0;
    // Its flames' light (UpdateLights: CellFlameLight followed over
    // kLightAttackSec and kLightReleaseSec, cd), their height (m) and its
    // ash's glow (0..1); the drawn front's age at its slices
    // (CellLightSliceAges) when last read, the clock then and the caught time
    // it was read for (a view that changes phase reads them again).
    float light = 0.0f, lightH = 0.0f, ember = 0.0f;
    float lightAge[kFlameLightSlices] = {};
    double lightAgeAt = -1.0, lightAgeCaught = 0.0;
    // (fix 6) its torch's tip in tree heights, eased (a neighbour joining the
    // torch raises the model's at once: the drawn column grows into it)
    float torchTip = 0.0f;
};
constexpr std::uint32_t kLightAgeFrames = 8;
constexpr float kPieceBare = -1e30f;
// (fix 08) a piece the level of detail dropped on a reading frame: its time
// is read when it is next drawn
constexpr float kPieceUnread = -2e30f;
constexpr std::uint32_t kPieceRefreshFrames = 8;

struct Stats
{
    double msGrid = 0, msSmoke = 0, msDraw = 0, msPlay = 0, msTotal = 0;
    // Draw's parts: the live cells, the burnt-out cells' bands and tails, the debris (ms, the last frame).
    double msDrawLive = 0, msDrawAfter = 0, msDrawDebris = 0;
    // (crown round 2) and its tail: the sparks, the plume and its shadow, the lights
    double msSparks = 0, msPlume = 0, msLights = 0;
    double msTotalMax = 0;
    // The worst frame since the last stats line, by part (ms): grid, smoke,
    // draw, play, Draw's live cells, records, debris, sparks, plume, lights.
    double worst[10] = {};
    // (cost) the thread's work in that worst frame (FireThreadWork) and the
    // wall time and work of every frame since the last line: the worst
    // frame's work in ms is worstWork x wallSum / workSum (its wall time far
    // over that: the thread waited, the fire did not work)
    double worstWork = 0, wallSum = 0, workSum = 0;
    // The fire's light on the player now (lux: its lights as handed to the
    // renderer, each at its falloff, no flicker, every direction alike) and
    // the sun's elevation (deg).
    float luxPlayer = 0.0f, sunDeg = 0.0f;
    int flamePuffs = 0, smokePuffs = 0, lights = 0, damaged = 0, fled = 0, trees = 0;
    // The last frame's light (UpdateLights): the flames' candela in reach, the
    // fill's, the lights picked and fading, the halo's cells, and the picks
    // changed since the last stats line.
    float lightCd = 0.0f, fillCd = 0.0f;
    int lightsPicked = 0, lightsFading = 0, lightCells = 0, lightSwaps = 0;
    // The last frame's flame sheets, the cells they came from, and the cells
    // the sheet budget left out (faded out before it, so none pops).
    int sheets = 0, sheetCells = 0, sheetCut = 0;
    // (crown round) Of sheets, the torching crowns' columns' (their own
    // budget, kMaxTorchSheets).
    int torchSheets = 0;
    // The plants flaring now, and all that have flared.
    int flares = 0, flaresTotal = 0;
    // The last frame's lingering: tail tongues, debris flames, glow points,
    // burnt-out cells drawn on, and the cells kept (_after).
    int tail = 0, debris = 0, glows = 0, afterCells = 0, afterKept = 0;
    // The last frame's burning bed sheets (the realism audit's fix 7).
    int beds = 0;
    long long sightCalls = 0, sightHits = 0;
    // Since the last stats line: AI sight checks that reached the smoke test, and their time.
    long long winSightCalls = 0, winSightNs = 0;
};

// The fire's sound (tools/firespread/gen_fire_sounds.py: our own synthesized
// fire processed through VST plugins; fx/fire_*.ogg beside the executable,
// loaded the first time a fire burns within kSoundReach). Up to kEmitters
// 3D emitters, each on one of the smoke field's 32 m blocks, the blocks that
// sound loudest where the camera is: a looping crackle bed (every burning
// cell, by its fireline intensity) and a looping roar (intense cells and
// torching crowns), their volumes following the block's fire smoothly (the
// engine's 3D volume is acoustic power: full level within sqrt(volume) x 30
// m, then falling with distance). Near the camera, branch snaps and resin
// pops (one-shots) at burning cells, more from shrubs, timber and torching
// crowns. Missing files mean no sound (logged once).
class FireSound
{
  public:
    static constexpr int kEmitters = 4;
    static constexpr int kPops = 12;
    static constexpr float kSoundReach = 900.0f; // a fire farther than this from the camera is not heard (m)
    static constexpr float kPopReach = 90.0f;    // snaps and pops only this near (m)
    // ---- Tunables ----
    static constexpr float kCrackleGain = 0.3f;    // crackle volume per unit of crackle power
    static constexpr float kRoarGain = 0.5f;       // roar volume per unit of roar power
    static constexpr float kRoarFromKwM = 1500.0f; // cells roar above this fireline intensity (kW/m) ...
    static constexpr float kRoarTorch = 4.0f;      // ... and a torching crown adds this much
    static constexpr float kFollow = 1.5f;         // volumes follow the fire at this rate (1/s)
    static constexpr float kPopRate = 0.12f;       // pops a second from a burning grass cell at full strength
    static constexpr float kPopRateMax = 8.0f;     // at most this many a second in all

    void Update(float dt, const std::vector<BurningView>& views, Vector3Par cam);
    void Stop();
    // For the stats line: the files loaded, live emitters (crackle, roar)
    // and pops started so far.
    bool Ready() const { return _ready; }
    void Live(int& crackle, int& roar) const
    {
        crackle = roar = 0;
        for (const Emitter& e : _emit)
        {
            crackle += e.crackle ? 1 : 0;
            roar += e.roar ? 1 : 0;
        }
    }
    long long PopsPlayed() const { return _popsPlayed; }
    // (voices) The fire's loudness at the camera as the engine ranks a 3D
    // sound (volume over the squared distance, never nearer than the
    // full-level radius), its emitters summed.
    float LoudnessAt(Vector3Par cam) const
    {
        float l = 0.0f;
        for (const Emitter& e : _emit)
        {
            const float vol = (e.crackle ? e.crackleVol : 0.0f) + (e.roar ? e.roarVol : 0.0f);
            if (e.block >= 0 && vol > 0.0f)
                l += vol / std::max(e.pos.Distance2(cam), vol * 900.0f);
        }
        return l;
    }
    // (ex) A round cooking off at pos (a wreck's crackle; WreckCrackleRate):
    // one of the pops, sharper and louder than a grass fire's, within
    // kRoundReach of the camera.
    static constexpr float kRoundReach = 400.0f;
    void Round(Vector3Par pos, Vector3Par cam);

  private:
    struct Emitter
    {
        long long block = -1; // the smoke block it sounds (bz * 2^32 + bx), -1 free
        Ref<IWave> crackle, roar;
        float crackleVol = 0.0f, roarVol = 0.0f;
        float freq = 1.0f;
        Vector3 pos = VZero;
    };
    bool Load();
    IWave* Open(const std::vector<char>& bytes, Vector3Par pos, float vol, float freq, bool loop);
    static void Release(Ref<IWave>& w)
    {
        if (w)
        {
            w->Stop();
            w = nullptr;
        }
    }

    bool _tried = false, _ready = false;
    std::vector<char> _crackleOgg, _roarOgg;
    std::vector<std::vector<char>> _popOggs;
    Emitter _emit[kEmitters];
    Ref<IWave> _pops[kPops];
    int _nextPop = 0;
    float _popCredit = 0.0f;
    long long _popsPlayed = 0;
    unsigned _rng = 0x9e3779b9u;
    float Rand()
    {
        _rng = _rng * 1664525u + 1013904223u;
        return static_cast<float>(_rng >> 8) * (1.0f / 16777216.0f);
    }
};

bool FireSound::Load()
{
    if (_tried)
        return _ready;
    _tried = true;
    const char* base = SDL_GetBasePath();
    const std::string dir = std::string(base ? base : "") + "fx/";
    auto read = [&](const std::string& name, std::vector<char>& out)
    {
        std::ifstream f(dir + name, std::ios::binary);
        if (!f)
            return false;
        out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        return !out.empty();
    };
    bool ok = read("fire_crackle_loop.ogg", _crackleOgg) && read("fire_roar_loop.ogg", _roarOgg);
    for (int i = 1; ok && i <= 6; ++i)
    {
        std::vector<char> b;
        if (read("fire_pop_" + std::to_string(i) + ".ogg", b))
            _popOggs.push_back(std::move(b));
    }
    _ready = ok && GSoundScene;
    if (_ready)
        LOG_INFO(Core, "fire spread: sounds loaded from {} ({} pops)", dir, _popOggs.size());
    else
        LOG_WARN(Core, "fire spread: no fire sounds at {}fire_*.ogg; the fire is silent", dir);
    return _ready;
}

IWave* FireSound::Open(const std::vector<char>& bytes, Vector3Par pos, float vol, float freq, bool loop)
{
    IWave* w = GSoundScene ? GSoundScene->OpenMemory(bytes.data(), bytes.size(), ".ogg") : nullptr;
    if (!w)
        return nullptr;
    w->SetKind(WaveEffect);
    w->Repeat(loop ? 1000000 : 1);
    w->SetVolume(vol, freq, true);
    w->SetPosition(pos, VZero, true);
    return w;
}

void FireSound::Stop()
{
    for (Emitter& e : _emit)
    {
        Release(e.crackle);
        Release(e.roar);
        e = Emitter{};
    }
    for (Ref<IWave>& p : _pops)
        Release(p);
}

void FireSound::Update(float dt, const std::vector<BurningView>& views, Vector3Par cam)
{
    // The fire's sound power by 32 m block near the camera: crackle from
    // every burning cell, roar from the intense ones and torching crowns.
    struct Block
    {
        float crackle = 0.0f, roar = 0.0f, x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
    };
    std::unordered_map<long long, Block> blocks;
    const float reach2 = kSoundReach * kSoundReach;
    float popWeight = 0.0f;
    int nearCells = 0;
    for (const BurningView& v : views)
    {
        const float dx = v.x - cam.X(), dz = v.z - cam.Z();
        const float d2 = dx * dx + dz * dz;
        if (d2 > reach2)
            continue;
        const long long bx = static_cast<long long>(std::floor(v.x / 32.0f));
        const long long bz = static_cast<long long>(std::floor(v.z / 32.0f));
        Block& b = blocks[bz * 4294967296LL + bx];
        const float c = v.strength * (0.3f + std::min(v.intensityKwM, 4000.0f) / 1000.0f);
        b.crackle += c;
        b.roar +=
            v.strength * (std::max(v.intensityKwM - kRoarFromKwM, 0.0f) / 1000.0f + (v.torching ? kRoarTorch : 0.0f));
        b.x += c * v.x;
        b.y += c * v.y;
        b.z += c * v.z;
        b.w += c;
        if (d2 < kPopReach * kPopReach)
        {
            popWeight += v.strength * ((v.model >= 4 || v.torching) ? 3.0f : 1.0f);
            ++nearCells;
        }
    }
    bool any = !blocks.empty();
    for (const Emitter& e : _emit)
        any = any || e.block >= 0;
    if (!any || !Load())
        return;
    // The loudest blocks where the camera is: power over the squared
    // distance, never nearer than the full-level radius.
    struct Pick
    {
        long long key;
        float score;
    };
    std::vector<Pick> picks;
    for (const auto& [key, b] : blocks)
    {
        if (b.w <= 0.0f)
            continue;
        const float vol = kCrackleGain * b.crackle + kRoarGain * b.roar;
        const float px = b.x / b.w - cam.X(), pz = b.z / b.w - cam.Z();
        const float ref = std::sqrt(std::max(vol, 1e-3f)) * 30.0f;
        picks.push_back({key, vol / std::max(px * px + pz * pz, ref * ref)});
    }
    std::sort(picks.begin(), picks.end(), [](const Pick& a, const Pick& b) { return a.score > b.score; });
    if (static_cast<int>(picks.size()) > kEmitters)
        picks.resize(kEmitters);
    // Emitters keep their block while it stays among the loudest; a new one
    // takes a free emitter and fades in, a dropped one fades out.
    auto chosen = [&](long long key)
    {
        for (const Pick& p : picks)
            if (p.key == key)
                return true;
        return false;
    };
    for (const Pick& p : picks)
    {
        bool held = false;
        for (const Emitter& e : _emit)
            held = held || e.block == p.key;
        if (held)
            continue;
        for (Emitter& e : _emit)
            if (e.block < 0)
            {
                e.block = p.key;
                e.freq = 0.92f + 0.16f * Rand();
                break;
            }
    }
    const float k = 1.0f - std::exp(-kFollow * dt);
    for (Emitter& e : _emit)
    {
        if (e.block < 0)
            continue;
        float tc = 0.0f, tr = 0.0f;
        const auto it = blocks.find(e.block);
        if (it != blocks.end() && chosen(e.block) && it->second.w > 0.0f)
        {
            const Block& b = it->second;
            tc = kCrackleGain * b.crackle;
            tr = kRoarGain * b.roar;
            e.pos = Vector3(b.x / b.w, b.y / b.w + 1.5f, b.z / b.w);
        }
        e.crackleVol += (tc - e.crackleVol) * k;
        e.roarVol += (tr - e.roarVol) * k;
        if (e.crackleVol < 0.01f && e.roarVol < 0.01f && tc <= 0.0f && tr <= 0.0f)
        {
            Release(e.crackle);
            Release(e.roar);
            e = Emitter{};
            continue;
        }
        if (!e.crackle)
            e.crackle = Open(_crackleOgg, e.pos, e.crackleVol, e.freq, true);
        if (!e.roar && e.roarVol > 0.01f)
            e.roar = Open(_roarOgg, e.pos, e.roarVol, e.freq, true);
        for (Ref<IWave>* w : {&e.crackle, &e.roar})
            if (*w)
            {
                (*w)->SetVolume(w == &e.crackle ? e.crackleVol : e.roarVol, e.freq);
                (*w)->SetPosition(e.pos, VZero);
            }
    }
    // Snaps and pops near the camera, at random burning cells there.
    if (_popOggs.empty() || nearCells == 0)
        return;
    _popCredit += std::min(kPopRate * popWeight, kPopRateMax) * dt;
    while (_popCredit >= 1.0f)
    {
        _popCredit -= 1.0f;
        int n = static_cast<int>(Rand() * static_cast<float>(nearCells));
        for (const BurningView& v : views)
        {
            const float dx = v.x - cam.X(), dz = v.z - cam.Z();
            if (dx * dx + dz * dz >= kPopReach * kPopReach || n-- > 0)
                continue;
            const Vector3 pos(v.x + (Rand() - 0.5f) * 6.0f, v.y + 0.3f + Rand() * (v.torching ? 8.0f : 1.0f),
                              v.z + (Rand() - 0.5f) * 6.0f);
            const size_t which =
                std::min(static_cast<size_t>(Rand() * static_cast<float>(_popOggs.size())), _popOggs.size() - 1);
            Ref<IWave>& slot = _pops[_nextPop];
            _nextPop = (_nextPop + 1) % kPops;
            Release(slot);
            slot = Open(_popOggs[which], pos, 0.5f + 1.5f * Rand(), 0.85f + 0.35f * Rand(), false);
            _popsPlayed += slot ? 1 : 0;
            break;
        }
    }
}

void FireSound::Round(Vector3Par pos, Vector3Par cam)
{
    if (pos.Distance2(cam) > kRoundReach * kRoundReach || !Load() || _popOggs.empty())
        return;
    const Vector3 at(pos.X() + (Rand() - 0.5f) * 2.0f, pos.Y() + Rand() * 1.5f, pos.Z() + (Rand() - 0.5f) * 2.0f);
    const size_t which =
        std::min(static_cast<size_t>(Rand() * static_cast<float>(_popOggs.size())), _popOggs.size() - 1);
    Ref<IWave>& slot = _pops[_nextPop];
    _nextPop = (_nextPop + 1) % kPops;
    Release(slot);
    slot = Open(_popOggs[which], at, 1.5f + 1.5f * Rand(), 1.2f + 0.4f * Rand(), false);
    _popsPlayed += slot ? 1 : 0;
}

// (voices) The people's voices near the fire (FireVoices.hpp: what is said
// and how often): one-shot clips from fx/voices/*.ogg beside the executable,
// loaded the first time a man would be heard; each plays at its man's head
// and follows him, and stops when he dies. Missing files mean silence
// (logged once).
class FireVoices
{
  public:
    explicit FireVoices(const FireSound* fire) : _fire(fire) {}
    // man is heard saying kind now (fire clock), if the gate lets him.
    void Say(Man* man, VoiceKind kind, double now, Vector3Par cam, float smoke);
    // A burn's damage step on man (sharp: his first pain, his clothing
    // caught): a cry when it has built enough.
    void Hurt(Man* man, float delta, bool sharp, double now, Vector3Par cam);
    // Each frame: the voices follow their men; a dead man's stops.
    void Update(double now);
    void Stop();
    long long Played() const { return _played; }
    // A uniform number in [0, 1) from the voices' own sequence (never the
    // fire's or the game's: voices change nothing they decide).
    float Roll() { return Rand(); }

  private:
    bool Load();
    int LiveCount() const
    {
        int n = 0;
        for (const Live& l : _live)
            n += l.wave ? 1 : 0;
        return n;
    }
    struct Live
    {
        OLink<Object> man;
        Ref<IWave> wave;
        double at = 0.0;
        int clip = 0;
        int frames = 0, playing = 0; // frames held, frames the sound scene had it playing
    };
    const FireSound* _fire = nullptr; // for the log: how far over the fire a voice is heard
    bool _tried = false, _ready = false;
    std::vector<std::vector<char>> _clips;
    std::vector<std::string> _names;
    VoiceBank _bank;
    VoiceGate _gate;
    std::unordered_map<const void*, VoicePain> _pain;
    Live _live[kVoiceLive];
    long long _played = 0;
    double _pruneAt = 0.0;
    unsigned _rng = 0x2545f491u;
    float Rand()
    {
        _rng = _rng * 1664525u + 1013904223u;
        return static_cast<float>(_rng >> 8) * (1.0f / 16777216.0f);
    }
};

bool FireVoices::Load()
{
    if (_tried)
        return _ready;
    _tried = true;
    const char* base = SDL_GetBasePath();
    const std::filesystem::path dir = std::filesystem::path(base ? base : "") / "fx" / "voices";
    std::error_code ec;
    std::vector<std::filesystem::path> files;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        if (e.is_regular_file(ec))
            files.push_back(e.path());
    std::sort(files.begin(), files.end());
    for (const std::filesystem::path& f : files)
    {
        VoiceWho who;
        VoiceKind kind;
        VoiceLang lang;
        const std::string name = f.filename().string();
        if (!ParseVoiceName(name, who, kind, lang))
            continue;
        std::ifstream in(f, std::ios::binary);
        std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (b.empty())
            continue;
        _bank.Add(who, kind, lang, static_cast<int>(_clips.size()));
        _clips.push_back(std::move(b));
        _names.push_back(name);
    }
    _ready = !_clips.empty() && GSoundScene;
    if (_ready)
        LOG_INFO(Core, "fire spread: {} voice clips loaded from {}", _clips.size(), dir.string());
    else
        LOG_WARN(Core,
                 "fire spread: no voice clips at {} (<who>_<kind>_<lang>_<n>.ogg); people near the fire are silent",
                 dir.string());
    return _ready;
}

void FireVoices::Say(Man* man, VoiceKind kind, double now, Vector3Par cam, float smoke)
{
    if (!Voices() || !man || man->IsDammageDestroyed() || !Load())
        return;
    AIUnit* unit = man->Brain();
    if (!unit || unit->IsPlayer())
        return; // the player's own man is not voiced
    AIGroup* grp = unit->GetGroup();
    const int side = grp && grp->GetCenter() ? static_cast<int>(grp->GetCenter()->GetSide())
                                             : static_cast<int>(man->GetTargetSide());
    const VoiceWho who = WhoOf(side == TCivilian, man->IsWoman());
    if (_bank.Count(who, kind) == 0)
        return;
    const Vector3 pos = man->Position();
    if (!_gate.Ask(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(man)), kind, pos.X(), pos.Z(), now,
                   LiveCount(), pos.Distance(cam)))
        return;
    const int clip = _bank.Pick(who, kind, LangOfSide(side), Rand());
    if (clip < 0)
        return;
    Live* slot = nullptr;
    for (Live& l : _live)
        if (!l.wave)
        {
            slot = &l;
            break;
        }
    if (!slot)
        return;
    const std::vector<char>& b = _clips[static_cast<std::size_t>(clip)];
    IWave* w = GSoundScene->OpenMemory(b.data(), b.size(), ".ogg");
    if (!w)
        return;
    const float pitch = 1.0f + kVoicePitchSpread * (2.0f * Rand() - 1.0f);
    // an effect, as the fire's own sounds: a cry in the world, not radio speech
    // (the speech slider is the radio's)
    static const float gain = EnvFloat("POSEIDON_XP_FIRESPREAD_VOICES_GAIN", 1.0f); // a tuning knob, 1 the default
    const float vol = kVoiceVolume[static_cast<int>(kind)] * gain;
    w->SetKind(WaveEffect);
    w->Repeat(1);
    w->SetVolume(vol, pitch, true);
    w->SetPosition(pos + Vector3(0.0f, 1.6f, 0.0f), man->ObjectSpeed(), true);
    slot->man = man;
    slot->wave = w;
    slot->at = now;
    slot->clip = clip;
    slot->frames = slot->playing = 0;
    ++_played;
    // over: the voice's loudness over the fire's at the camera (dB, as the
    // engine ranks 3D sounds; 99 with no fire heard)
    const float vl = vol / std::max(pos.Distance2(cam), vol * 900.0f);
    const float fl = _fire ? _fire->LoudnessAt(cam) : 0.0f;
    const float over = fl > 0.0f ? 10.0f * std::log10(vl / fl) : 99.0f;
    LOG_INFO(Script,
             "UDFIRE;event=voice;id={};kind={};who={};clip={};x={:.1f};z={:.1f};d={:.0f};smoke={:.2f};vol={:.1f};"
             "over={:.1f};clock={:.1f}",
             (const char*)man->GetDebugName(), VoiceKindName(kind), VoiceWhoName(who),
             _names[static_cast<std::size_t>(clip)], pos.X(), pos.Z(), pos.Distance(cam), smoke, vol, over, now);
}

void FireVoices::Hurt(Man* man, float delta, bool sharp, double now, Vector3Par cam)
{
    if (!Voices() || !man || man->IsDammageDestroyed())
        return;
    VoicePain& p = _pain[man];
    if (!p.Hurt(delta, sharp))
        return;
    const long long before = _played;
    Say(man, VoiceKind::Pain, now, cam, 0.0f);
    if (_played != before)
        p.Cried();
}

void FireVoices::Update(double now)
{
    for (Live& l : _live)
    {
        if (!l.wave)
            continue;
        Object* o = l.man.GetLink();
        Man* man = o ? dyn_cast<Man>(o) : nullptr;
        ++l.frames;
        l.playing += l.wave->State() == WaveState::Playing ? 1 : 0;
        if (l.wave->IsTerminated() || !man || man->IsDammageDestroyed())
        {
            // done, or its man is gone or dead: a dead man is silent
            LOG_INFO(Script,
                     "UDFIRE;event=voiceend;clip={};why={};frames={};playing={};life={:.1f};state={};vol={:.2f};accom={"
                     ":.4f};clock={:.1f}",
                     _names[static_cast<std::size_t>(l.clip)],
                     !man ? "gone" : (man->IsDammageDestroyed() ? "dead" : "done"), l.frames, l.playing, now - l.at,
                     static_cast<int>(l.wave->State()), l.wave->GetVolume(), l.wave->GetAccommodation(), now);
            l.wave->Stop();
            l.wave = nullptr;
            l.man = nullptr;
            continue;
        }
        l.wave->SetPosition(man->Position() + Vector3(0.0f, 1.6f, 0.0f), man->ObjectSpeed());
    }
    if (now >= _pruneAt)
    {
        _pruneAt = now + 10.0;
        _gate.Prune(now);
        for (auto it = _pain.begin(); it != _pain.end();)
            it = it->second.built <= 0.0f ? _pain.erase(it) : std::next(it);
    }
}

void FireVoices::Stop()
{
    for (Live& l : _live)
    {
        if (l.wave)
            l.wave->Stop();
        l.wave = nullptr;
        l.man = nullptr;
    }
    _pain.clear();
}

// A tree's kind as the fire reads it (FireWorld::KindOf).
enum class TreeKind : std::uint8_t
{
    Broadleaf,    // scorches, never torches (birch, oak, aspen, willow, hazel, fig)
    Conifer,      // pine, fir, larch and the rest: torches
    Spruce,       // torches readily: foliage to the ground
    MountainPine, // Pinus mugo: crown fuel touching the surface
    Olive,        // the one broadleaf that can partly torch
    Juniper,      // (Params::crown) a conifer with foliage to the ground (its own base)
};
// Crown base heights (m) of open-grown mountain pine and spruce (the fire
// science consult, 2026-11-16: judgement for open-grown trees).
constexpr float kMountainPineBaseM = 0.3f, kSpruceBaseM = 0.5f;
// (Params::crown) A juniper's and a stand's crown bases: CrownBaseM.
// Smoke (Simulate): grass's source a cell kSmokeGrassK x strength x
// sqrt(intensity), the other fuels that times their factor.
constexpr float kSmokeGrassK = 0.0005f;
constexpr float kSmokeShrub = 7.0f, kSmokeTimber = 4.0f, kSmokeCrown = 15.0f;
// Fresh burnt ground smokes thin and white (the consult, sixth round: the
// whole fresh burn for 1 to 3 min, strongest in the first 30 s): from the
// end of a cell's drawn band, kAfterSmokeShare of its flaming source dying
// away over kAfterSmokeSec; litter and wood, greyer, over kAfterSmokeTimberSec.
// A burnt cell's record is kept kAfterKeepSec after its front left it.
constexpr float kAfterSmokeShare = 0.15f, kAfterSmokeSec = 60.0f, kAfterSmokeTimberSec = 600.0f;
constexpr float kAfterKeepSec = 1500.0f;

// ---- The plume (EmitPlume; FirePlume.hpp the law, Smokes.hpp PlumePuff) ----
// The smoke (units: a grass fire's smoke a MW of heat released) is the fuel
// burnt times the smoke a fuel makes, so it goes with the heat: a burning
// cell's heat (kW) is its strength times its fireline intensity times its
// width, over the share of its life it flames (the front crosses its cell side
// in cellM / R, each point burns t_r). Per heat, shrub and timber fuel smoke
// kPlumeSmokeWoody times as much as grass and a torching crown kPlumeSmokeCrown
// (the consult, 6c: grass 0.2 to 0.5 kg/m2 at about 7 g/kg, maquis 1 to 3 at
// 12, crown 2 to 4 at 13 to 15: per kilogram, so per MW, 1 : 1.7 : 2). A
// torching crown releases kPlumeTorchMW at its peak (consult eighth 1: 20 to
// 30 MW for about 30 s), its smoke leaving from its flame's top. The fire's
// heat (the line's plume law) is eased over kPlumeHeatEaseSec.
constexpr float kPlumeSmokeWoody = 1.7f, kPlumeSmokeCrown = 2.0f;
constexpr float kPlumeTorchMW = 28.0f, kPlumeHeatEaseSec = 8.0f;
// Puffs a second at full smoke (kPlumeSmokeFull, a 30 m grass head;
// fireSpreadSet "smoke" and POSEIDON_XP_FIRESPREAD_SMOKE set the rate), fewer
// for less smoke, at least kPlumeRateMin while any burns. Each is born
// kPlumeBornM across (times 0.7..1.3; a torching crown's kPlumeTorchBorn times
// that), or larger and fewer while the fire is small on the screen: at least
// kPlumeMinPx pixels across, at most kPlumeLodMax times larger (and its square
// fewer).
constexpr float kPlumeRate = 30.0f, kPlumeRateMin = 1.0f, kPlumeSmokeFull = 60.0f;
constexpr float kPlumeBornM = 5.0f, kPlumeTorchBorn = 1.6f;
constexpr float kPlumeMinPx = 10.0f, kPlumeLodMax = 3.0f;
// Sources within kPlumeNearM of the eye are picked kPlumeNearBoost times more
// often (fading out by kPlumeNearEndM); a puff is born kPlumeSpacingFill as
// wide as the gap between its source's puffs at the wind near the ground
// (kPlumeLowWind of the 10 m wind), at most kPlumeBornMaxM.
constexpr float kPlumeNearBoost = 4.0f, kPlumeNearM = 60.0f, kPlumeNearEndM = 500.0f;
constexpr float kPlumeSpacingFill = 0.8f, kPlumeLowWind = 0.75f, kPlumeBornMaxM = 30.0f;
// Optical depth a smoke unit a second carries per square metre: seen side-on
// a kilometre downwind the scene's 120 m head (about kPlumeSmokeRef units in
// an 11 m/s wind, 178 m thick there) has an optical depth of 1 (consult
// eighth 1: 1 at 1 km, 0.6 at 2 km, 0.4 at 5 km).
constexpr float kPlumeSmokeRef = 250.0f;
constexpr float kPlumeOpticK = 11.0f * 178.0f / kPlumeSmokeRef;
// The plume's slow wander (PlumePuffSpec meander): two sines a side, periods (s).
constexpr float kPlumeWanderSec[4] = {73.0f, 29.0f, 47.0f, 19.0f};
constexpr float kPlumeLifeSec = 600.0f;
// The flames' light on the puffs (PlumeLightAt, lux at FirePlume.hpp's
// kPlumeGlowRgb): a block's heat is its flames' length (m, as the lights'
// heat) and a torching crown's kPlumeTorchGlow of its flame, eased over
// kPlumeGlowEaseSec.
constexpr float kPlumeTorchGlow = 3.0f, kPlumeGlowEaseSec = 1.0f;
constexpr int kPlumeGlowBlocks = 4; // blocks looked at each way (FirePlume.hpp kPlumeGlowRangeM)
// The plume's shadow (UpdatePlumeShadow): its blobs' stretches downwind (m),
// rebuilt every kPlumeShadowSec, each eased toward its rebuild over
// kPlumeShadowEaseSec (a blob keeps its stretch, so it never jumps).
constexpr float kPlumeShadowEdgesM[kPlumeShadowBlobs + 1] = {0.0f,    100.0f,  250.0f,  450.0f, 750.0f,
                                                             1150.0f, 1700.0f, 2400.0f, 3400.0f};
constexpr float kPlumeShadowSec = 0.25f, kPlumeShadowEaseSec = 0.5f;

// A plant's flare: the shape by class in FireSpreadWorld.hpp (FlareShapeOf);
// these are its start and drawing (Draw), smoke and sparks.
constexpr float kFlareMinFlameM = 0.5f, kLeafyMinShare = 0.7f, kOliveMinKwM = 1000.0f;
constexpr float kWhoompShare = 0.3f, kFlareStemShare = 0.35f;
constexpr float kFlareWindShare = 0.5f, kFlarePuffStretch = 0.1f, kFlarePuffGlow = 0.2f;
constexpr float kFlareFootFade = 0.15f, kFlareSmokeShare = 0.5f;
// (fix 6) A flare's volume tongues are drawn in toward its axis by these
// shares (main, fill): one flame body with several tips.
constexpr float kFlareConverge = 0.5f, kFlareConvergeFill = 0.3f;
// Its sparks are FireSparks.hpp's (FlareSparkPeak; EmitSparks). Each flare
// drawn within kFlareLogM of the camera logs its peak (UDFIRE;event=flare)
// when its full phase ends.
constexpr float kFlareLogM = 300.0f;
// A flare's smoke into the smoke field (Simulate), as a cell's: kSmokeGrassK x
// its strength x the square root of the intensity its flame stands for
// (Byram inverted: L = 0.0775 I^0.46), by its fuel's smoke (kSmokeShrub for
// a woody plant, grass's for a reed), kFlareSmokeShare of it (a plant is a
// few metres of front, not a cell's eight).
float FlareSmoke(const Flare& fl, float woody)
{
    if (fl.flameM <= 0.0f)
        return 0.0f;
    const float kwm = std::pow(fl.flameM / 0.0775f, 1.0f / 0.46f);
    return kFlareSmokeShare * kSmokeGrassK * fl.strength * std::sqrt(kwm) * (1.0f + (kSmokeShrub - 1.0f) * woody);
}
// Its heat (the lights and the soldiers' fear read it): a cell's is its
// flame's length a cell of front, a plant's its flame's over its width.
float FlareHeat(const Flare& fl, float cellM)
{
    return fl.strength * fl.flameM * std::max(2.0f * fl.p.r, 1.0f) / std::max(cellM, 1.0f);
}

// The tongues' feet (a debug measure, POSEIDON_XP_FIRESPREAD_FOOTSTATS=1;
// StatsLine foot): each drawn tongue's foot by its class and key, frame to
// frame, its world speed (m/s): the surface band, its tail, the debris
// flames, the glow points, the plants' flares, the torching crowns.
constexpr int kFootBand = 0, kFootTail = 1, kFootDebris = 2, kFootGlow = 3, kFootFlare = 4, kFootTorch = 5;
// (the realism audit's fix 7: the bed streaks under the band)
constexpr int kFootBed = 6;
constexpr int kFootClasses = 7;
struct FootStats
{
    struct Foot
    {
        float x, y, z;
    };
    std::unordered_map<std::uint64_t, Foot> prev, cur;
    long long n[kFootClasses] = {}, still[kFootClasses] = {};
    double sum[kFootClasses] = {};
    float max[kFootClasses] = {};
    std::uint32_t hist[kFootClasses][501] = {}; // 1 cm/s bins to 5 m/s, the last one over
    void Add(int cls, std::uint32_t key, float x, float y, float z, float dt)
    {
        const std::uint64_t k = (static_cast<std::uint64_t>(cls) << 32) | key;
        cur[k] = {x, y, z};
        const auto it = prev.find(k);
        if (it == prev.end() || dt <= 0.0f)
            return;
        const float dx = x - it->second.x, dy = y - it->second.y, dz = z - it->second.z;
        const float v = std::sqrt(dx * dx + dy * dy + dz * dz) / dt;
        n[cls]++;
        sum[cls] += v;
        max[cls] = std::max(max[cls], v);
        still[cls] += v < 0.02f ? 1 : 0;
        hist[cls][std::min(500, static_cast<int>(v / 0.01f))]++;
    }
    void EndFrame()
    {
        prev.swap(cur);
        cur.clear();
    }
    float P95(int cls) const
    {
        long long want = (n[cls] * 95 + 99) / 100, got = 0;
        for (int b = 0; b <= 500; ++b)
            if ((got += hist[cls][b]) >= want)
                return 0.01f * static_cast<float>(b + 1);
        return 0.0f;
    }
    void Reset()
    {
        for (int c = 0; c < kFootClasses; ++c)
        {
            n[c] = still[c] = 0;
            sum[c] = 0.0;
            max[c] = 0.0f;
            std::fill(std::begin(hist[c]), std::end(hist[c]), 0U);
        }
    }
};

// Roads (the fire science consult's ninth answer): a cell keeps the nearest
// road's line within kRoadReachM; the bare running surface is kRoadBareShare
// of the road's width (kRoadDefaultWidthM when its shape tells none); a road
// under kRoadMinWidthM is a two-rut track, thin fuel and no barrier.
constexpr float kRoadReachM = 14.0f, kRoadBareShare = 0.7f, kRoadMinWidthM = 2.5f, kRoadDefaultWidthM = 8.0f;
struct RoadHit
{
    float px = 0.0f, pz = 0.0f; // the nearest point on its centre line (world)
    float dx = 0.0f, dz = 1.0f; // its direction
    float halfBare = 0.0f;      // the bare surface's half width (m)
    float dist = 0.0f;          // the query point's distance from the centre line (m)
};
// The burn map's texels (UpdateBurnMap): this size while the fire fits the
// 512 texel window, coarser in steps of it beyond; each texel from the exact
// front (FrontAgeAt), its edges ramped over kBurnEdgeTexels texels so the
// bilinear map draws them where they are, not on texel lines.
constexpr float kBurnTexelM = 2.0f, kBurnEdgeTexels = 2.0f;

// ---- (followups) The buildings' run seed (BuildingDraw; FireSpreadWorld.hpp BuildingRunSeedFor) ----
// New each game: rolled at a new world (FireWorld::Ensure) and at each
// fireSpreadClear, from the clock, never from GRandGen (nothing in the game's
// own random stream moves); a fixed sequence in a deterministic world.
// fireSpreadSet "bseed" fixes it (s_bldSeedFixed) for repeated trials.
std::uint32_t s_bldRunSeed = 0, s_bldSeedRolls = 0;
bool s_bldSeedFixed = false;
void RollBuildingRunSeed()
{
    if (s_bldSeedFixed)
        return;
    const auto wall = static_cast<std::uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
    const auto mono = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const bool det = RandomDeterministicWorld();
    s_bldRunSeed = BuildingRunSeedFor(++s_bldSeedRolls, det, wall ^ (mono << 17) ^ (mono >> 13));
    LOG_INFO(Script, "UDFIRE;event=bseed;seed={};roll={};det={}", s_bldRunSeed, s_bldSeedRolls, det ? 1 : 0);
}

// (followups) a test aid: the wrecks' hot shell glow's light this many times
// its own (fireSpreadSet "wreckglow"; 1 its own), to judge it by eye
float s_wreckGlowScale = 1.0f;
// (smoketrim) a test aid: 0 the full world pass set-up at each return from
// the screen pass (KeepWorldPassSetup; fireSpreadSet "keeppass")
bool s_keepPass = true;
// (heat physics, people) the hot ground the AI reads (HotGroundLive): the
// fire's mask while one is built, and the game time it was built at
const HotMask* s_hotMask = nullptr;
float s_hotAt = -1e9f;
// (flee2) bumped at each change of the mask (built, summed, a client's rebuilt);
// the strategic fields' means built from it (HotFieldCost: count, cost ms)
std::uint32_t s_hotGen = 0;
int s_hotFieldBuilds = 0;
double s_hotFieldMsMax = 0.0;
// (flee2) the cook-off wrecks' lethal ground of the last mask (CookZonesBuild)
std::vector<CookZone> s_cookZones;

class FireWorld
{
  public:
    static FireWorld& Get()
    {
        static FireWorld w;
        return w;
    }

    FireGrid* Grid() { return _grid.get(); }

    FireGrid& Ensure()
    {
        if (!_grid || _land != GLandscape)
        {
            _land = GLandscape;
            Params p;
            p.moisture = _moisture;
            p.windWanderDeg = _wanderDeg;
            p.windWanderSeed = kWanderSeed;
            p.heat = _heat;
            p.crown = _crown;
            p.stand = _stand;
            _grid = std::make_unique<FireGrid>(
                p, [this](float x, float z) { return FuelAt(x, z); },
                [](float x, float z) { return GLandscape ? GLandscape->SurfaceY(x, z) : 0.0f; });
            // (Params::heat, route) a brand landing on a roof, a parked car or
            // a bush is the receptor's (the grid asks only with the heat on)
            _grid->SetBrandHook([this](float x, float z, double t)
                                { return _heat && HeatBrandLand(x, z, t + _heatIdle); });
            // (step 15) a client's grid is the server's replica; another world:
            // the sync starts again
            _grid->SetReplica(Replica());
            MpReset();
            _mpEpoch++;
            // (dynamic moisture) a new grid takes the field's table
            _mPushed = false;
            PushMoisture();
            _smoke = SmokeField();
            _texFuel.clear();
            _texShare.clear();
            _texCover.clear();
            _roadWidth.clear();
            _fleeUntil.clear();
            _plants.clear();
            _flares.clear();
            _flared.clear();
            _after.clear();
            ClearPlants();
            ClearLights();
            _sparks.Clear();
            // (buildings builder) another island: none of its buildings known yet
            // (followups: and a new run seed for their draws)
            RollBuildingRunSeed();
            _bld.clear();
            ShellClear();
            _bldByObj.clear();
            _bldCells.clear();
            _bldKind.clear();
            _bldSeen.clear();
            _bldSched.clear();
            _bldLive.clear();
            // (fire-objects)
            _objectFires.clear();
            ClearRoomLooks();
            _objPending.clear();
            _wrecks.clear();
            _wreckLooks.clear();
            _fireWrecked.clear();
            _beamStruck.clear();
            _beamScorch.clear();
            _beamCells.clear();
            _tankHoles.clear();
            HeatShadowReset();
        }
        return *_grid;
    }

    void Clear()
    {
        if (_grid)
            _grid->Clear();
        // (step 15) the server's clients start again from nothing
        if (_mpRole == 1)
        {
            _mpEpoch++;
            _mpTxGrid.Clear();
            _mpTxObj.Clear();
        }
        _smoke = SmokeField();
        _smokeLive = 0.0f;
        // The plume's puffs already out live on; its sources and light go.
        _plumeMW = _plumeSmoke = 0.0f;
        _glowHeat.clear();
        _glowY.clear();
        _glowNX = _glowNZ = 0;
        _sheets.clear();
        _beds.clear();
        _fleeUntil.clear();
        _plants.clear();
        _flares.clear();
        _flared.clear();
        _after.clear();
        ClearPlants();
        ClearLights();
        _sound.Stop();
        _voices.Stop();
        _sparks.Clear();
        // (buildings builder) the buildings' fires go out (a destroyed one
        // stays destroyed: the world's own state); they are known still
        for (Building& b : _bld)
        {
            const Building keep = b;
            b = Building();
            b.obj = keep.obj;
            b.name = keep.name;
            b.kind = keep.kind;
            b.cx = keep.cx;
            b.cz = keep.cz;
            b.y = keep.y;
            b.ax = keep.ax;
            b.az = keep.az;
            b.bx = keep.bx;
            b.bz = keep.bz;
            b.hx = keep.hx;
            b.hz = keep.hz;
            b.h = keep.h;
            b.wallM = keep.wallM;
            b.walls = keep.walls;
            b.open = keep.open;
            std::copy(std::begin(keep.wallsBox), std::end(keep.wallsBox), std::begin(b.wallsBox));
            b.rooms = keep.rooms;
            b.veg = keep.veg;
            b.seed = keep.seed;
        }
        _bldSeen.clear();
        _bldSched.clear();
        _bldLive.clear();
        // (end-state agent) a gutted one stays a burnt shell
        for (Building& b : _bld)
            if (b.obj && b.obj->IsGutted())
                QueueShell(b.obj, true);
        // (followups) a new fire draws anew (unless fireSpreadSet "bseed" fixed it)
        RollBuildingRunSeed();
        // (fire-objects)
        _objectFires.clear();
        ClearRoomLooks();
        _objPending.clear();
        _wrecks.clear();
        if (_heat)
        {
            // (step 13, B5) a burnt wreck stays burnt: its char kept, its glow gone
            for (auto& kv : _wreckLooks)
                kv.second.glow = 0.0f;
        }
        else
            _wreckLooks.clear();
        _fireWrecked.clear();
        _beamStruck.clear();
        _beamScorch.clear();
        _beamCells.clear();
        _tankHoles.clear();
        HeatShadowReset();
    }

    Moisture& MoistureRef() { return _moisture; }
    void SetWindOverride(bool on, float x, float z)
    {
        _windOverride = on;
        _windX = x;
        _windZ = z;
    }
    void SetBudgets(float flames, float smoke)
    {
        _flameBudget = flames;
        _smokeBudget = smoke;
    }

    // The weather's (or the override's) wind, before the wander: what the
    // grid is given (it turns it per step at its own sim time).
    void BaseWind(float& x, float& z) const
    {
        if (_windOverride || !GLandscape)
        {
            x = _windX;
            z = _windZ;
        }
        else
        {
            const Vector3 w = GLandscape->GetWind();
            x = w.X();
            z = w.Z();
        }
    }
    // The wind as the fire has it now: the base wind turned by the wander
    // (WindWanderRad, _wanderDeg: a frozen wind makes needle heads and
    // ruler-straight flanks) at the model's own time (the grid's display
    // time), so the drawing leans with the wind the spread used.
    void Wind(float& x, float& z) const
    {
        BaseWind(x, z);
        const float turn = WanderRadNow();
        if (turn != 0.0f)
        {
            const float c = std::cos(turn), s = std::sin(turn);
            const float rx = x * c - z * s, rz = x * s + z * c;
            x = rx;
            z = rz;
        }
    }
    float WanderRadNow() const
    {
        return _grid ? _grid->WanderRad(_grid->DisplayTime()) : WindWanderRad(_clock, kWanderSeed, _wanderDeg);
    }
    void SetWander(float deg)
    {
        _wanderDeg = std::max(deg, 0.0f);
        if (_grid)
            _grid->SetWander(_wanderDeg);
    }
    float WanderDeg() const { return _wanderDeg; }
    // The physics plan's master switch (Params::heat; fireSpreadSet "heat",
    // POSEIDON_XP_FIRESPREAD_HEAT): kept here and handed to each new grid.
    void SetHeat(bool on)
    {
        _heat = on;
        if (_grid)
            _grid->SetHeat(on);
        // (dynamic moisture) off: the fixed moisture again; on: the field's
        // from the next simulation step
        MoistureModeChanged();
    }
    bool Heat() const { return _heat; }
    // The crown round's switch (Params::crown; fireSpreadSet "crown",
    // POSEIDON_XP_FIRESPREAD_CROWN, on by default): crown fire carried crown
    // to crown, the junipers' and stands' crown bases, lines part grown by
    // length. Cells already classified keep their crown bases until the
    // next fireSpreadClear.
    void SetCrown(bool on)
    {
        _crown = on;
        if (_grid)
            _grid->SetCrown(on);
    }
    bool Crown() const { return _crown; }
    // (crown round 2) The closed stand switch (Params::stand; fireSpreadSet
    // "stand", POSEIDON_XP_FIRESPREAD_STAND, on by default): a closed
    // conifer stand's crowns burn longer, torch by contact and merge into
    // one wall. For the crowns that torch from now on.
    void SetStand(bool on)
    {
        _stand = on;
        if (_grid)
            _grid->SetStand(on);
    }
    // (crown round 3) The fire's quality (fireSpreadSet "quality",
    // POSEIDON_XP_FIRESPREAD_QUALITY: 0 low, 1 medium, 2 high, the default):
    // the surface tongues' level of detail lowered by kQualityBias levels at
    // every distance (the kept ones carry the dropped
    // ones' light, drawn as more tongues side by side, not stretched:
    // FlameSheet::spread), the torch columns' by kQualityTorchShare of it
    // (fewer tongues, each its own width).
    void SetQuality(int q) { _quality = std::clamp(q, 0, 2); }
    // (crown round 4) from a script's or the environment's number: clamped
    // before it is rounded (a huge one overflowed lround), a NaN high
    void SetQuality(float q)
    {
        SetQuality(static_cast<int>(std::lround(std::isfinite(q) ? std::clamp(q, 0.0f, 2.0f) : 2.0f)));
    }
    int Quality() const { return _quality; }
    float QualityBias() const;
    // (physics plan, Phase 0 step 4) the debug heat overlay (fireSpreadSet
    // "heatOverlay"): the receptor patches coloured by the flux on them, and
    // a lattice of ground probes round (x, z) (centre false: ahead of the
    // camera). Drawn only, never read by the fire.
    void SetHeatOverlay(bool on, bool centre = false, float x = 0.0f, float z = 0.0f)
    {
        _heatOverlay = on;
        _heatOverlayCentre = centre;
        _heatOverlayX = x;
        _heatOverlayZ = z;
    }
    bool HeatOverlayOn() const { return _heatOverlay; }

    // ---- (dynamic moisture, physics step 5; FireMoisture.hpp) ----
    // The field drives the fuel moisture with the heat switch on, unless a
    // script (fireSpreadSet "m1h", "mlive", ["moisture", "fixed"]) or the env
    // (POSEIDON_XP_FIRESPREAD_M1H, _MLIVE) pinned the fixed moisture: then
    // everything runs as with the switch off (fs_probe pins m1h).
    bool MoistureModel() const { return _heat && !_mPinned; }
    void PinMoisture(bool pinned)
    {
        if (pinned == _mPinned)
            return;
        _mPinned = pinned;
        MoistureModeChanged();
    }
    MoistureDriver& Driver() { return _md; }
    // The field to the clock's moment from the engine's inputs (SimulateWorld,
    // every frame with the model on, a fire or not), and its table to the grid.
    void StepMoisture();
    void PushMoisture();
    void MoistureModeChanged()
    {
        _mPushed = false;
        if (!MoistureModel() && _grid)
        {
            _grid->ClearMoistureClasses();
            _grid->SetMidflameFactor(1.0f);
        }
    }
    // The fuel moisture at a world point: its cell's class (the grid's, else
    // from the ground there, open), or the fixed moisture with the model off.
    MoistureSample MoistureAt(float x, float z) const;
    int MoistureClassAt(float x, float z) const;
    // The fine dead fuel moisture the world's receivers read at a point: the
    // field's with the model on; off, the fixed one as each read it before
    // (grid: the grid's, rain-wetted; else the script's).
    float FineM1hAt(float x, float z, bool grid) const
    {
        if (MoistureModel() && _md.Ready())
            return MoistureAt(x, z).m1h;
        return grid && _grid ? _grid->GetParams().moisture.m1h : _moisture.m1h;
    }
    // Building timber's equilibrium moisture today (the model off: -1).
    float TimberMoistureNow(bool indoor) const { return MoistureModel() && _md.Ready() ? _md.Timber(indoor) : -1.0f; }
    std::string MoistureLine() const;

    void Simulate(float dt);
    float Sight(Vector3Par from, Vector3Par to)
    {
        _stats.sightCalls++;
        const auto t0 = Clock::now();
        const float t = _smoke.Transmittance(from, to);
        _stats.winSightNs += std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - t0).count();
        _stats.winSightCalls++;
        if (t < 0.999f)
            _stats.sightHits++;
        return t;
    }
    bool Active() const { return _grid && (_grid->Active() || _smokeLive > 0.0f); }
    Fuel FuelProbe(float x, float z) { return FuelAt(x, z); }
    // (physics step 7, debug: fireSpreadFuel [x, z, 1]) the fuel at a point in
    // both modes, as a log line (UDFIRE;event=fuelprobe).
    void LogFuelProbe(float x, float z);
    bool BurnMap(BurnMapView& out)
    {
        if (!_grid || _burnSize == 0)
            return false;
        out.texels = _burn.data();
        out.size = _burnSize;
        out.x0 = _burnX0;
        out.z0 = _burnZ0;
        out.texelM = _burnTexel;
        out.version = _burnVersion;
        out.groundY = _groundY.empty() ? nullptr : _groundY.data();
        out.groundSize = _groundY.empty() ? 0 : kGroundSize;
        out.groundVersion = _groundVersion;
        out.plants = _pfTable.slots > 0 ? _pfTable.data.data() : nullptr;
        out.plantSlots = _pfTable.slots;
        out.plantVersion = _pfVersion;
        out.clock = _clock;
        return true;
    }
    // A tree's or a bush's own fire has burnt its leaves away (the shadow
    // pass drops them): found is false for an object the plant fire does not
    // know (a forest block), whose burn map then decides.
    bool PlantLeavesGone(const Object* obj, bool& found) const;
    // (followups) A burning (or burnt) wreck's look for the renderer
    // (DrawingWreck): its char and its shell's glow now; false for any other
    // object. HasWreckLooks: any at all (the draw asks only then).
    bool WreckLookOf(const Object* obj, float& charK, float& glow) const;
    bool HasWreckLooks() const { return !_wreckLooks.empty(); }
    bool Flames(FlameView& out)
    {
        if (!_grid || _sheets.empty())
            return false;
        out.sheets = _sheets.data();
        out.count = static_cast<int>(_sheets.size());
        out.time = static_cast<float>(_clock);
        return true;
    }
    bool Sparks(SparkView& out) const
    {
        const std::vector<SparkPoint>& p = _sparks.LastPoints();
        if (!_grid || p.empty())
            return false;
        out.points = p.data();
        out.count = static_cast<int>(p.size());
        out.glareM = _sparkGlareM;
        out.glareFromM = kSparkGlareFromM;
        out.glareToM = kSparkGlareToM;
        return true;
    }
    std::string StatsLine();
    // (buildings builder) fireSpreadBuilding and fireSpreadBuildings, and the
    // test aids fireSpreadSet "objtime" and "bseed".
    std::string BuildingCmd(float x, float z, bool ignite, bool roofFirst)
    {
        Ensure();
        return BuildingState(x, z, ignite, roofFirst);
    }
    std::string BuildingsScan(float x, float z, float r);
    // (end-state agent, TEST AID) the plant table's largest size (a power of
    // two, 256 to kPlantSlotsMax; it starts at no more): fireSpreadSet
    // "plantmax", to fill it in minutes and show a burnt look outlasting it
    void SetPlantMax(int n)
    {
        int m = 256;
        while (m < n && m < kPlantSlotsMax)
            m *= 2;
        _pfMaxSlots = m;
        _pfStartSlots = std::min(kPlantSlotsStart, m);
    }
    // (a test aid for the scenes) one number of the building nearest (x, z):
    // "tb" its fire's clock (s since its first flame inside; -1 not caught),
    // "flash", "spread", "collapse", "floor", "down" its timeline's moments
    float BuildingTime(float x, float z, const char* what);
    void SetObjTime(float k)
    {
        // (the buildings' clocks 0.01 to 1000 times; the wrecks' within their own 1 to 200)
        _objTime = std::clamp(k, 0.01f, 1000.0f);
        _objTimeK = std::clamp(k, 1.0f, 200.0f);
    }
    void BuildingHeat(float x, float z, float radiusM);
    // (kaiju) NotifyIgniteBuilding: obj set alight now with certainty, or its state
    int IgniteBuilding(Object* obj, bool ignite);
    // (kaiju beam heat) NotifyBeamHeat: the beam's extreme heat on what its
    // core touched; a vehicle it struck (its tank flash-boiled: the whole
    // load in its fireball, a tanker's ripped open)
    int BeamHeat(Object* obj, Vector3Par contact, float coreRadiusM, float dwellSec);
    bool BeamStruckOf(const Object* o) const { return o && _beamStruck.count(o) > 0; }
    // (kaiju beam ground) NotifyBeamGround: the beam's ground track seared
    // and lit where its fuel takes it; the bounds its scorch marks need
    int BeamGround(float x0, float z0, float x1, float z1, float coreRadiusM, float splashM, bool strike,
                   const BeamGroundTune& tune);
    void PaintBeamScorch(float& bx0, float& bz0, float& bx1, float& bz1, bool& any) const;
    float ObjTime() const { return _objTime; }
    bool LightCells(FlameLightView& out)
    {
        if (!_grid || _lightCells.empty())
            return false;
        out.cells = _lightCells.data();
        out.count = static_cast<int>(_lightCells.size());
        out.cellM = _grid->GetParams().cellM;
        return true;
    }
    // ---- Object fires (fire-objects) ----
    // A destroyed vehicle's wreck (NotifyWreck): its fire, and its fireball's
    // reach now; false when it is not a wreck the fire burns (not a vehicle,
    // on the water). A test wreck (fireSpreadWreck) has no vehicle.
    bool AddWreck(const Object* vehicle, float ballR);
    std::uint64_t AddTestWreck(float x, float z, WreckClass cls, float dirRad, bool fuel, int ammo, float ballR,
                               float firstJetSec = -1.0f, float holeMm = 0.0f);
    // (steps 12 and 13, heat on) A wreck that comes without a fireball or a
    // fuel blast: the fire made it (its cab or fuel caught), or a holed
    // tank's leak caught (WreckQuiet, Smokes.cpp). A blast's roll that holed
    // a tank (RollBlastTank): when, how often, when it is due to catch; a
    // tanker wrecked then burns its load through those holes. The test aid
    // fireSpreadSet "tankcatch": a holed tank always catches at once.
    bool WreckQuietOf(const Object* o) const;
    void NoteTankHole(const Object* o, int outcome, float delaySec);
    void SetTankCatch(bool on) { _tankCatch = on; }
    bool TankCatch() const { return _tankCatch; }
    void SetWreckBlast(bool on) { _wreckBlast = on; }
    bool WreckBlast() const { return _wreckBlast; }
    // (ex) A burst's ignition point (NotifyBlastAt; its chance already
    // drawn): a hot fragment's, after its smoulder.
    bool BlastLight(float x, float z, float delaySec)
    {
        Ensure();
        return ObjectLight(x, z, 1.0f, delaySec, ObjectIgniteKind::Fragment, 0);
    }
    // (ign) A round's point start (NotifyRound; its chance already drawn): a
    // tracer, an incendiary bullet or a flare at rest, after its delay.
    bool RoundLight(float x, float z, float delaySec)
    {
        Ensure();
        return ObjectLight(x, z, 1.0f, delaySec, ObjectIgniteKind::Brand, 0);
    }
    // (ign) No fuel at a point whatever its texture (the sea, a road's
    // running surface, a building's apron).
    bool RoundBare(float x, float z) { return PointBare(x, z); }
    int PendingIgnitions() const { return static_cast<int>(_objPending.size()); }
    // The radiant flux (kW/m2) the object fires throw on a point: each a
    // point source at its flames' middle, kObjectRadiantShare of its heat
    // radiated, no nearer than its footprint's half size.
    float ObjectFluxAt(float x, float y, float z) const;
    // A burst of brands (FireObjects.hpp EmberThrow).
    void ThrowEmbers(const EmberThrow& e);
    // The wrecks for the scenes (fireSpreadWrecks).
    std::string WrecksLine() const;
    // ---- (physics step 15) saving (FireSave.hpp; the image's blocks above SimulateWorld) ----
    // Anything to save: a grid that has burnt or knows cells, a wreck, a
    // parked vehicle's receptor, a brand waiting.
    bool HasSaveState() const;
    void SaveImage(SaveWriter& w);
    bool LoadImage(SaveReader& r);
    // A load's start: no fire (a new grid at the loaded world's first use).
    void ResetForLoad();
    // ---- (physics step 15) multiplayer (the section above SimulateWorld) ----
    // Each frame: the role (0 single player, 1 the server, 2 a client), the
    // server's sync every kMpSyncSec, a client's ask for a snapshot.
    void MpFrame(float dt);
    void MpReceive(int kind, const unsigned char* data, std::size_t n);
    void MpSnapshotTo(int dpnid);
    // (a client whose server runs the heat model: it sends the syncs)
    bool Replica() const { return _mpRole == 2 && _mpActive; }
    int MpRole() const { return _mpRole; }
    void MpVehicleDamage(Object* o, float wheels, float body, bool glassOut, float total);
    void MpVehicleWreck(Object* o);
    void MpTankHole(const Object* o, int outcome, float delaySec);

  private:
    FireWorld()
    {
        _moisture.m1h = EnvFloat("POSEIDON_XP_FIRESPREAD_M1H", 0.06f);
        _moisture.m10h = _moisture.m1h + 0.01f;
        _moisture.m100h = _moisture.m1h + 0.02f;
        _moisture.mLive = EnvFloat("POSEIDON_XP_FIRESPREAD_MLIVE", 0.9f);
        // (dynamic moisture) an env moisture pins the fixed moisture
        _mPinned = std::getenv("POSEIDON_XP_FIRESPREAD_M1H") || std::getenv("POSEIDON_XP_FIRESPREAD_MLIVE");
        _flameBudget = EnvFloat("POSEIDON_XP_FIRESPREAD_FLAMES", 60.0f);
        _footOn = EnvFloat("POSEIDON_XP_FIRESPREAD_FOOTSTATS", 0.0f) > 0.5f;
        _wanderDeg = std::max(0.0f, EnvFloat("POSEIDON_XP_FIRESPREAD_WANDER", kWindWanderDeg));
        // The physics plan's master switch (Params::heat), on by default in the
        // game since 2026-11-23 (owner); POSEIDON_XP_FIRESPREAD_HEAT=0 turns it
        // off, which keeps the pre-physics fire (the m11probeA reference).
        _heat = EnvFloat("POSEIDON_XP_FIRESPREAD_HEAT", 1.0f) > 0.5f;
        // The crown round's switch (Params::crown), on by default;
        // POSEIDON_XP_FIRESPREAD_CROWN=0 keeps the fire before it.
        _crown = EnvFloat("POSEIDON_XP_FIRESPREAD_CROWN", 1.0f) > 0.5f;
        // The crown round 2's closed stand switch (Params::stand), on by
        // default; POSEIDON_XP_FIRESPREAD_STAND=0 keeps the fire before it.
        _stand = EnvFloat("POSEIDON_XP_FIRESPREAD_STAND", 1.0f) > 0.5f;
        // (crown round 3) the fire's quality (SetQuality), high by default
        SetQuality(EnvFloat("POSEIDON_XP_FIRESPREAD_QUALITY", 2.0f));
        _smokeBudget = EnvFloat("POSEIDON_XP_FIRESPREAD_SMOKE", kPlumeRate);
        // (buildings builder) a test aid only: the object fires' clocks run
        // this many times faster (1: real time)
        _objTime = std::clamp(EnvFloat("POSEIDON_XP_FIRESPREAD_OBJTIME", 1.0f), 0.01f, 1000.0f);
        // (fire-objects) A test aid only, off by default: the object fires'
        // timelines run this many times faster (every clip using it says so).
        _objTimeK = std::clamp(EnvFloat("POSEIDON_XP_FIRESPREAD_OBJTIME", 1.0f), 1.0f, 200.0f);
        _smokeTable = new CloudletTTable();
        _smokeTable->Add(10000.0f, HWhite);
    }

    Fuel FuelAt(float x, float z) { return FuelAtMode(x, z, _heat, _crown); }
    // (physics step 7) heat: the continuous cover (Fuel::cover, sub-samples
    // over the cell's square) and the corrected texture classes
    // (TextureCover); off, the dithered all-or-nothing cell as before.
    // (Params::crown) crown: the crown round's crown bases (a juniper's own,
    // a stand's a share of its height).
    Fuel FuelAtMode(float x, float z, bool heat, bool crown = false);
    // (Params::heat) The burnable share of a texture's ground, by its corner
    // materials' codes (CodeCover) or, for a plain texture, its own.
    float TextureCover(Texture* tex);
    // (Params::heat) The burnable share at a point: the textures' covers as a
    // continuous field between the 50 m squares' centres.
    float CoverField(float x, float z);
    // The nearest road within kRoadReachM (false: none, or only tracks).
    bool RoadNear(float x, float z, RoadHit& out);
    float RoadWidth(const RoadLink* link);
    TreeKind KindOf(const LODShape* shape, bool forest);
    std::uint8_t TextureFuel(Texture* tex);
    float TextureShare(Texture* tex);
    float SquareShare(int i, int j);
    void Draw(float dt, const std::vector<BurningView>& views);
    // The sparks (FireSparks.hpp): made from this frame's fronts, flares and
    // torching crowns, then stepped (Draw calls it after the flames).
    void EmitSparks(float dt, const std::vector<BurningView>& views, Vector3Par cam, float wx, float wz);
    // Each plant's own fire (PlantFire): registered round every cell seen
    // burning, reached when the drawn flames touch it (its flare starts then),
    // its look in the plant table the renderer reads.
    void ClearPlants();
    void RegisterPlantCell(int ci, int cj, float cellM);
    bool InsertPlant(PlantFire& pf, int reserve);
    // (end-state agent) the plant table rebuilt: every plant's and every
    // building's look written again into its new slots
    void RewriteTableLooks();
    int BuildingSlotReserve() const;
    void OfferPlant(int idx, const BurningView& v, double caught, float cellM, float wdx, float wdz, float wind10);
    void ReachPlant(PlantFire& pf, float wdx, float wdz, const Vector3& cam);
    // (step 14, heat on) a plant's flare from start (its foliage's ledger, or
    // the old rule's contact), its look from its ledgers, and each heat step's
    // pass over the plant receptors (and the plants round each burning wreck)
    void StartFlare(PlantFire& pf, double start, float wdx, float wdz);
    void HeatPlantLook(PlantFire& pf, float dtSec);
    void HeatPlantStep();
    std::unordered_set<std::uint64_t> _heatPfWrecks;
    void WritePlant(const PlantFire& pf);
    void UpdatePlants(const std::vector<BurningView>& views, float wdx, float wdz, float wind10, const Vector3& cam);
    // ---- Buildings (buildings builder) ----
    // A building FuelAt sees (registered once: its kind, box, the bushes and
    // conifers against it; -1 for a shape too small to be one).
    int RegisterBuilding(Object* obj, const LODShape* shape, MapType mt);
    BuildingKind BuildingKindOfShape(const LODShape* shape, MapType mt);
    // The building whose footprint grown by `grow` metres holds (x, z), or -1;
    // whether any footprint and apron touch the 8 m cell at (x, z) or the
    // squares beside it (its run on).
    int BuildingAt(float x, float z, float grow) const;
    bool BuildingsNear(float x, float z) const;
    // The passes (the drawn front reaching a building's apron), the catches
    // and the burning: its sources in _objectFires, its reach, its embers,
    // the stock destruction, its burnt look (Draw calls it after the plants).
    void UpdateBuildings(float dt);
    void PassBuilding(int idx, const char* why, float chance);
    void CatchBuilding(int idx, double delaySec, bool roofFirst, const char* why);
    void BuildingFires(const Building& b, float tb, const BuildingPhase& ph, float wind10, float wdx, float wdz);
    // (b911, step 11) its embers into the heat field (FireHouseState.hpp
    // HouseEmbersAt) on its flames over the walls or its body
    void HouseEmbersOn(const House& h, bool body, float tb, const Building& b, ObjectFire& part) const;
    // Its phase now: its House's (b911) or its drawn timeline's.
    BuildingPhase PhaseNow(Building& b);
    void BuildingReach(int idx);
    void BuildingEmbers(int idx, float wind10, float wdx, float wdz);
    void WriteBuildingLook(Building& b, float tb, const BuildingPhase& ph);
    // (the inside task) A burning house's rooms as seen from outside, draw
    // only: each opening's flames (its room's, out of its upper part),
    // its light, its smoke and the eaves' (RoomLooks, into _roomFires,
    // _roomLights and _roomSmoke every frame), its rooms and openings for the
    // shader (WriteBuildingRooms: its two extra feet in the plant table).
    void RoomLooks(const Building& b, float tb, const BuildingPhase& ph, float wind10);
    void RoomShares(const Building& b, float share[kRoomsMax], int& first) const;
    void WriteBuildingRooms(Building& b, float tb, const BuildingPhase& ph);
    void CollectBuildingFeet(std::vector<PlantFootRef>& out, const Building* skip, int skipExt);
    void ClearRoomLooks()
    {
        _roomFires.clear();
        _roomLights.clear();
        _roomSmoke.clear();
    }
    void EmitRoomSmoke(float dt, Vector3Par cam, float w10, float dirX, float dirZ, LODShapeWithShadow* shape);
    // (shell geometry) its burnt shell from its roof's fall on: stage 0 at
    // the fall, stage 1 once the roof is down (FireBuildingShell.hpp)
    void StageBuildingShell(Building& b, float tb);

  public:
    // (end-state agent) FireShell.hpp NotifyGutted / NotifyUngutted
    void QueueShell(Object* obj, bool gutted)
    {
        if (obj)
            (gutted ? _shellPending : _shellRepaired).push_back(Ref<Object>(obj));
    }
    bool ShellsPending() const { return !_shellPending.empty() || !_shellRepaired.empty(); }
    ShellMode ShellModeOfShape(const LODShape* shape);
    int ShellStageFor(const Object* obj) const;
    // (script, TEST AID) what stops a line from p to q: [fire hits, view hits, visibility 0..1]
    std::string ShellRay(Vector3Par p, Vector3Par q) const;

  private:
    void DrainShells();
    // A building gutted with no fire of its own here: burnt out for good.
    void RestoreShell(int idx);
    // A building's flames on a man at (x, z) (Gameplay): a flame length (m)
    // and its strength (0..1), as a grass cell's StrengthAt gives them.
    float BuildingHeatAt(float x, float z, float& flameM) const;
    // The ember ignition chance and the day's index (FireDayIndex) now.
    // (dynamic moisture: at the point, FineM1hAt)
    float PigNow(float x, float z) const { return EmberIgnitionChance(FineM1hAt(x, z, false)); }
    float DayNow(float x, float z) const;
    std::string BuildingsLine() const;
    // (script) a building near (x, z): its state, or one set alight now
    std::string BuildingState(float x, float z, bool ignite, bool roofFirst);
    std::vector<Building> _bld;
    std::unordered_map<const Object*, int> _bldByObj;
    std::unordered_map<std::uint64_t, std::vector<int>> _bldCells;
    std::unordered_map<const LODShape*, BuildingKind> _bldKind;
    std::unordered_set<std::uint64_t> _bldSeen;
    std::vector<int> _bldSched, _bldLive;
    double _bldLookAt = -1.0e9;
    float _objTime = 1.0f;
    int _bldPassed = 0, _bldCaught = 0, _bldDestroyed = 0, _bldEmbersOut = 0, _bldBurning = 0, _bldParts = 0,
        _bldSmoking = 0, _bldBlack = 0;
    double _bldMs = 0.0; // UpdateBuildings' CPU this frame (StatsLine bms=)
    // (end-state agent) buildings gutted on this machine with no fire of
    // their own here (a remote machine's, a load, a clear): their burnt look
    // for good at the next frame (DrainShells); repaired ones lose it
    std::vector<Ref<Object>> _shellPending, _shellRepaired;
    int _bldShells = 0; // shells restored (StatsLine)
    // The plume (FirePlume.hpp, Smokes.hpp PlumePuff): its sources, its puffs
    // and the flames' light on them (PlumeFireLight).
    void EmitPlume(float dt, const std::vector<BurningView>& views, Vector3Par cam, float wx, float wz);
    // (followups) the object fires' own columns (FirePlume.hpp PlanObjectColumn)
    void EmitObjectPlumes(float dt, Vector3Par cam, float w10, float dirX, float dirZ, LODShapeWithShadow* shape);

    // The plume's shadow (GetPlumeShadow), from the puffs every kPlumeShadowSec
    // (_plumeShadowTarget, a blob per stretch), eased into _plumeShadow.
    void UpdatePlumeShadow(float dt, float wx, float wz);
    void RebuildPlumeShadow(float wx, float wz);

  public:
    bool PlumeLightAt(Vector3Par p, float rgb[3]) const;
    float PlumeMW() const { return _plumeMW; }
    bool PlumeShadow(PlumeShadowView& out) const
    {
        out = _plumeShadow;
        return out.count > 0;
    }

  private:
    void Gameplay(float dt, float windX, float windZ);
    // The flames' measurements since the last stats line (StatsLine fl_*):
    // per class, the model's length at each drawn tongue, the drawn flame's
    // length along its axis and its top's height over the ground (the
    // renderer draws the tip there exactly), its tilt, and what v4's flame
    // code would have drawn for the same tongue (its visible tip: the stacked
    // pieces with the flipbook's measured tip share, FlameTipShare).
    struct FlameMeasure
    {
        long long n = 0, lead = 0, lead4 = 0;
        double model = 0.0, drawn = 0.0, tilt = 0.0, size = 0.0;
        double leadModel = 0.0, leadDrawn = 0.0, leadTop = 0.0, lead4Drawn = 0.0, lead4Top = 0.0;
        float drawnMax = 0.0f, topMax = 0.0f, modelMax = 0.0f, v4Max = 0.0f, v4TopMax = 0.0f, sizeMax = 0.0f;
    };
    FlameMeasure _measure[4];
    void Measure(int cls, float model, float drawn, float top, float tilt, float share, float size = 0.0f);
    void MeasureV4(const BurningView& v, std::uint32_t cell, int k, float ox, float oz, float cellM, float wind10);

    std::unique_ptr<FireGrid> _grid;
    const Landscape* _land = nullptr;
    Moisture _moisture;
    SmokeField _smoke;
    float _smokeLive = 0.0f;
    std::unordered_map<const Texture*, std::uint8_t> _texFuel;
    std::unordered_map<const Texture*, float> _texShare;
    std::unordered_map<const Texture*, float> _texCover;     // (Params::heat) TextureCover
    std::unordered_map<const LODShape*, TreeKind> _treeKind; // KindOf's verdicts
    std::unordered_map<const RoadLink*, float> _roadWidth;   // RoadWidth's, by link
    std::unordered_map<const void*, float> _fleeUntil;
    // The plants that flare (FuelAt, by their 8 m cell), those flaring now
    // and those already reached (flared or scorched), by their position.
    std::unordered_map<std::uint64_t, std::vector<Plant>> _plants;
    std::vector<Flare> _flares;
    std::unordered_set<std::uint64_t> _flared;
    std::vector<FlameSheet> _volSheets; // (fix 6) the volume tongues, moved to the end of the list far to near
    std::vector<std::pair<float, int>> _volOrder; // (their squared distances and indices, sorted far to near)
    // Each plant's own fire (UpdatePlants): the plants, by their foot
    // (PlantKey), the 8 m cells registered with their plants, the cells seen
    // burning, the plants a seen cell's flames will reach (scheduled), the
    // table the renderer reads and its version (bumped at most kPlantTableHz
    // a second), and the counts for the stats line.
    std::vector<PlantFire> _pf;
    std::unordered_map<std::uint64_t, int> _pfByKey;
    std::unordered_map<std::uint64_t, std::vector<int>> _pfCells;
    std::unordered_set<std::uint64_t> _pfSeen;
    std::vector<int> _pfSched;
    PlantTable _pfTable;
    int _pfMaxSlots = kPlantSlotsMax, _pfStartSlots = kPlantSlotsStart; // (TEST AID plantmax)
    unsigned _pfVersion = 0;
    bool _pfDirty = false, _pfFull = false;
    double _pfBumpAt = -1.0e9, _pfFinalAt = 0.0;
    int _pfContacts = 0, _pfFlared = 0, _pfTorched = 0;
    // The cells that have burnt (by their 8 m cell), and Draw's frame count.
    std::unordered_map<std::uint64_t, Afterburn> _after;
    std::uint32_t _drawFrame = 0;
    // The lingering's measurements since the last stats line (StatsLine lg,
    // the consult's test 2): by time since the front (kLingerBinSec), the
    // burnt ground near the camera (m2, summed over frames), the flames
    // standing on it, and the ground under them (m2).
    double _lgArea[4] = {}, _lgPts[4] = {}, _lgFlame[4] = {};
    long long _lgFrames = 0;
    std::vector<BurningView> _views;
    std::vector<int> _pick;
    std::vector<float> _pickScore;       // by view index, this frame's
    float _lodBias = 0.0f;               // the tongues' level of detail lowered for the budget (Draw)
    int _quality = 2;                    // (crown round 3) the fire's quality (SetQuality)
    std::vector<FlameSheet> _sheets;     // GetFlames, rebuilt each step in Draw
    std::vector<SurfaceTongue> _tongues; // one cell's surface tongues (Draw's scratch)
    // The burning bed (the realism audit's fix 7; Draw): its sheets, outside
    // the tongues' budget (kMaxBedSheets), first in the drawing order; and the
    // drawing order's scratch.
    std::vector<FlameSheet> _beds, _mainSheets;
    FootStats _foot; // the feet's speeds (POSEIDON_XP_FIRESPREAD_FOOTSTATS)
    bool _footOn = false;
    int _footCls = kFootBand; // the class of the tongues being pushed
    // The fire's light (UpdateLights): its slots (kFireLightsMax picked, up to
    // kLightFadeSlots fading out, and the plume's fill), the pick, and the
    // ground halo's cells (GetFlameLightCells).
    static constexpr int kLightFadeSlots = 3;
    static constexpr int kLightSlots = kFireLightsMax + kLightFadeSlots + 1;
    struct LightSlot
    {
        std::uint64_t id = 0; // its source (0: free)
        lighting::CombatLightHandle handle;
        float power = 0.0f;                 // its candela now, before the flicker
        float x = 0.0f, y = 0.0f, z = 0.0f; // where it stands (followed)
        float core = 1.0f, spread = 0.0f;   // its shape (followed)
        float swingHz = 0.0f, swingPhase = 0.0f, swingAmp = 0.0f, fastAmp = 0.0f, slowAmp = 0.0f;
        std::uint32_t seed = 0, slowSeed = 0;
        bool leaving = false;
    };
    LightSlot _lightSlots[kLightSlots];
    LightPick _lightPick;
    std::vector<FlameLightCell> _lightCells;
    void UpdateLights(float dt, Vector3Par cam, float wx, float wz);
    void ClearLights();
    FireSound _sound;
    // (voices) the people's voices (FireVoices.hpp); VoicesMan: a man's
    // coughing in smoke and a frightened civilian's yelling, once a second
    FireVoices _voices{&_sound};
    void VoicesMan(Man* man, Vector3Par pos);
    static Vector3 VoiceCam()
    {
        return GLOB_SCENE && GLOB_SCENE->GetCamera() ? GLOB_SCENE->GetCamera()->Position()
                                                     : Vector3(1e7f, 0.0f, 1e7f); // no camera: out of reach
    }
    bool _windOverride = false;
    float _windX = 0.0f, _windZ = 0.0f;
    static constexpr std::uint32_t kWanderSeed = 0x77a2d1c5u;
    float _wanderDeg = kWindWanderDeg; // the wind's wander (deg, standard deviation; 0 none)
    bool _heat = false;                // the physics plan's master switch (Params::heat)
    bool _crown = false;               // the crown round's switch (Params::crown)
    bool _stand = false;               // the crown round 2's switch (Params::stand)
    int _moistureDeletesLogged = 0;    // (Bug B probe) the grid's moisture crossings logged so far
    // (Params::heat, physics step 8) A wall FuelAt sees: a stone or brick
    // wall (by its shape's name) as the grid's occluder, its footprint's
    // centre line, top and thickness (false for anything else; once an
    // object). The gap crossings taken from the grid each frame (logged).
    bool WallPieceOf(Object* obj, const LODShape* shape, WallPiece& out);
    std::unordered_map<const Object*, std::pair<bool, WallPiece>> _wallOf;
    std::vector<GapEvent> _gapEvents;
    // (dynamic moisture) the driver of the moisture field, whether a script
    // or the env pinned the fixed moisture (_moisture), whether the grid has
    // the driver's table, and what tells a load or another world
    MoistureDriver _md;
    bool _mPinned = false;
    bool _mPushed = false;
    const Landscape* _mLand = nullptr;
    double _mGlobTime = -1.0;
    float _flameBudget = 60.0f, _smokeBudget = kPlumeRate;
    float _smokeCredit = 0.0f;
    // The plume (EmitPlume): its sources this frame, the fire's heat release
    // and smoke eased (the line law's), the flames' light by smoke block
    // (heat and its height, eased; PlumeLightAt) and the last emission's
    // numbers for the stats line.
    struct PlumeSource
    {
        float x = 0.0f, z = 0.0f, y = 0.0f; // where (world m; y the ground)
        float smoke = 0.0f;                 // its smoke (smoke units)
        float woody = 0.0f;                 // its woody share
        float baseM = 0.0f;                 // where its smoke leaves the flames
        float jitterM = 0.0f;               // how far round (x, z) it may leave
        float torchMW = 0.0f;               // a torching crown's heat (its own law), 0 else
        float pick = 0.0f;                  // its weight in the pick (EmitPlume)
        const BurningView* cell = nullptr;  // a surface cell's (left where its front has reached)
    };
    std::vector<PlumeSource> _plumeSrc;
    std::vector<float> _plumeCum;
    float _plumeMW = 0.0f, _plumeSmoke = 0.0f;
    std::vector<float> _glowHeat, _glowY; // by smoke block
    int _glowX0 = 0, _glowZ0 = 0, _glowNX = 0, _glowNZ = 0;
    float _plumeRate = 0.0f, _plumeLod = 1.0f, _plumeWidth = 0.0f;
    int _plumeBorn = 0;
    // (followups) The object fires' own columns (EmitObjectPlumes): one a
    // burning object (its parts' smoke together), its credit of puffs kept by
    // its key from frame to frame (a column not seen this frame goes), the
    // columns and their puffs a second this frame, the puffs born since the
    // last stats line, and the budget's share they had.
    struct ObjColumn
    {
        std::uint64_t key = 0;
        float x = 0.0f, z = 0.0f, y = 0.0f; // its smoke's middle (world m; y the ground)
        float smoke = 0.0f, black = 0.0f, mw = 0.0f, baseM = 0.0f, bornM = 0.0f, jitterM = 0.0f;
        ObjectColumnPlan plan;
    };
    struct ObjColumnCredit
    {
        float credit = 1.0f; // a new column's first puff at once
        std::uint32_t frame = 0;
    };
    std::vector<ObjColumn> _objCols;
    std::unordered_map<std::uint64_t, ObjColumnCredit> _objColCredit;
    std::uint32_t _objColFrame = 0;
    int _objPlumeBorn = 0;
    float _objPlumeRate = 0.0f, _objPlumeScale = 1.0f;
    PlumeShadowView _plumeShadow, _plumeShadowTarget;
    float _plumeShadowTimer = 0.0f;
    float _playTimer = 0.0f, _aiTimer = 0.0f;
    double _clock = 0.0;
    Ref<CloudletTTable> _smokeTable;
    // The sparks: their pool, the front within kFrontSparkFullM of the camera
    // last frame (m), and their cost (ms: the last frame's, the most since the
    // last stats line).
    SparkPool _sparks;
    float _sparkFrontM = 0.0f, _sparkGlareM = 0.0f;
    double _msSparks = 0.0, _msSparksMax = 0.0;
    Stats _stats;
    // The scorched ground map (GetBurnMap), rebuilt kBurnMapHz times a second
    // while anything flames (the char follows the front), once a second else.
    std::vector<unsigned char> _burn;
    std::vector<std::pair<float, float>> _burntScratch;
    std::vector<BurningView> _edgeScratch; // the burnt cells on the burn's edge (UpdateBurnMap)
    int _burnSize = 0;
    float _burnX0 = 0.0f, _burnZ0 = 0.0f, _burnTexel = 4.0f;
    unsigned _burnVersion = 0;
    static constexpr int kGroundSize = 128;
    std::vector<float> _groundY;
    unsigned _groundVersion = 0;
    float _burnTimer = 0.0f;
    int _burnLastBurnt = -1, _burnLastBurning = -1;
    // (the dance fix) The map before this one and its window (LatchBurnMap:
    // the char only ever grows), and the grid's clock and ignitions when it
    // was painted (fewer, or an earlier clock: the fire was cleared, the map
    // starts afresh).
    std::vector<unsigned char> _burnPrev;
    BurnWindow _burnPrevWin;
    double _burnPrevSim = 0.0;
    int _burnPrevIgn = 0;
    void UpdateBurnMap(float dt);

    // ---- Object fires (fire-objects; FireObjects.hpp ObjectFire) ----
    // This frame's object fires (cleared and filled every frame in Simulate
    // by their owners: UpdateWrecks, and the buildings' at their merge), the
    // brands waiting out their delay before they light, the draws' random
    // sources (the ground's, and the looks', so what lights never depends on
    // what the camera sees), the test aid's timeline factor
    // (POSEIDON_XP_FIRESPREAD_OBJTIME), the ground they lit by kind and the
    // flames drawn, for the stats line; the sound's views (the cells' and
    // theirs).
    std::vector<ObjectFire> _objectFires;
    // (the inside task) this frame's room looks (RoomLooks: draw only, never
    // read by the gameplay), the object fires as drawn (Draw), the rooms'
    // smoke's own puff credit and random source (never the game's)
    std::vector<ObjectFire> _roomFires;
    struct RoomLight
    {
        std::uint64_t id = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f, cd = 0.0f, core = 1.0f, hz = 1.5f, amp = 0.25f;
        std::uint32_t seed = 0;
    };
    std::vector<RoomLight> _roomLights;
    struct RoomSmoke
    {
        std::uint64_t key = 0;
        float x = 0.0f, z = 0.0f, groundY = 0.0f; // where it leaves (a perimeter's middle)
        float ux = 1.0f, uz = 0.0f;               // along its opening, or the house's x axis
        float halfL = 0.0f, halfW = 0.0f;         // an opening's half width; a perimeter's half extents
        float outX = 0.0f, outZ = 0.0f;           // an opening's outward normal
        float baseM = 2.0f, riseM = 0.0f;         // its height over the ground; a roof field's rise to the ridge
        float climbM = 0.0f;                      // (inside 2) its climb near the house: to over the ridge
        float smoke = 0.0f, black = 1.0f, mw = 1.0f, bornM = 1.2f;
        int kind = 0; // 0 an opening, 1 the eaves all round, 2 the roof's tiles
    };
    std::vector<RoomSmoke> _roomSmoke;
    std::vector<const ObjectFire*> _drawObj;
    float _roomCredit = 0.0f, _roomPuffRate = 0.0f;
    ObjRand _roomRand{0x51f15e3dU};
    struct ObjectPending
    {
        float x = 0.0f, z = 0.0f;
        double at = 0.0;
        std::uint64_t source = 0;
        ObjectIgniteKind kind = ObjectIgniteKind::Brand;
    };
    std::vector<ObjectPending> _objPending;
    ObjRand _objRand{0x0b1ec7f1U}, _objLookRand{0x2c9277b5U};
    float _objTimeK = 1.0f;
    int _objLit[kObjectIgniteKinds] = {};
    int _objDrawn = 0;
    std::vector<BurningView> _soundViews;
    // The ground at a point never takes fire from an object fire: water, a
    // road's bare surface (the cell's own fuel decides the rest).
    bool PointBare(float x, float z);
    // One draw's try (FireObjects.hpp ObjectFireDraws' `light`): true when
    // the ground there took fire, or holds fire already, or could have.
    bool ObjectLight(float x, float z, float chance, float delaySec, ObjectIgniteKind kind, std::uint64_t source);
    // The object fires' draws for dt (their heat and embers) and the brands due now.
    void ObjectDraws(float dt, float wx, float wz);
    // ---- Wrecks (fire-objects) ----
    // Each burning wreck: its vehicle (followed while it lives; once it is
    // gone its fire fades out over kWreckGoneSec), its timeline from its
    // class, where it was destroyed (the fire's clock), its box (the shape's
    // plan and height, its equivalent width), its blasts thrown, a blast's
    // flash, the ground it lit by kind and its own random source.
    struct Wreck
    {
        OLink<Object> obj;
        bool hadObject = false;
        std::uint64_t id = 0;
        WreckTimeline tl;
        double born = 0.0;
        // (followups) its own clock (s): real time times the test aid's
        // factor, accumulated, so the factor may change while it burns
        // (fireSpreadSet "objtime"; as a building's)
        double age = 0.0;
        float x = 0.0f, z = 0.0f, groundY = 0.0f, aboveM = 0.0f, ux = 1.0f, uz = 0.0f;
        float halfL = 2.0f, halfW = 0.9f, heightM = 1.5f, diamM = 2.5f;
        float gone = 0.0f;
        int blastsDone = 0;
        float crackleCredit = 0.0f; // (ex) its rounds' pops due
        float ballR = 0.0f;         // its fuel fireball's radius (m; 0 none)
        double flashUntil = -1.0;
        float flashX = 0.0f, flashZ = 0.0f;
        int lit[kObjectIgniteKinds] = {};
        float firstLitAge = -1.0f;
        ObjRand rng;
        // (tanker fix) a tanker's spill: where its pool lies, its runs, and
        // the places its burning fuel lights the grass (TankerSpillOf)
        bool spilled = false;
        TankerSpill spill;
        // (step 13, heat on) what it holds, burning (FireWreckFuel.hpp): its
        // flames, smoke, heat, char and glow; its timeline keeps only its
        // ammunition's cook-off. Stepped at kWreckFuelStepSec of its clock.
        bool inv = false;
        WreckFuel fuel;
        double invAcc = 0.0;
        bool flameOutLogged = false;
    };
    std::vector<Wreck> _wrecks;
    // (step 13, F5) With the wrecks full, the one to go: heat on, a smoking
    // shell before a flaming one, the oldest first, its glow zeroed; off, the
    // oldest born (as before).
    void EvictWreck();
    void BuildWreckFuelFor(Wreck& w, const WreckConfig& cfg, float fuelL, float loadL, const Object* o, bool canvasTop,
                           float holeMm);
    WreckState WreckStateNow(const Wreck& w) const;
    struct TankHole
    {
        double holedAt = -1.0, catchAt = -1.0;
        int holes = 0;
    };
    std::unordered_map<const Object*, TankHole> _tankHoles;
    std::unordered_set<const Object*> _fireWrecked;
    std::unordered_set<const Object*> _beamStruck; // (kaiju beam heat) vehicles the beam touched
    // (kaiju beam ground) the char the beam seared into the ground (a furrow
    // along its track, a blast mark at its hit), painted into the burn map;
    // the fuel cells its track has crossed (each takes its draw once)
    struct BeamScorch
    {
        float x0 = 0.0f, z0 = 0.0f, x1 = 0.0f, z1 = 0.0f, halfW = 0.5f, discR = 1.0f;
        std::uint32_t seed = 0;
    };
    std::vector<BeamScorch> _beamScorch;
    std::unordered_set<std::uint64_t> _beamCells;
    bool _beamScorchDirty = false;
    bool _tankCatch = false;
    // (followups) Each wreck's look for the renderer (WreckLookOf), by its
    // vehicle: its char and its shell's glow, set by UpdateWrecks while it
    // burns and kept (its char, no glow) once its fire is over, while its
    // vehicle stands; at most kWreckLooksMax (the burnt-out ones go first).
    struct WreckLook
    {
        OLink<Object> obj;
        float charK = 0.0f, glow = 0.0f;
    };
    std::unordered_map<const Object*, WreckLook> _wreckLooks;
    bool _wreckBlast = false;
    std::uint64_t _objectIds = 0;
    void UpdateWrecks(float dt, float wx, float wz);
    void WreckBox(Wreck& w, const Object* o);
    ObjectFire WreckBodyOf(const Wreck& w) const;
    void WreckFireball(Wreck& w, float ballR);
    void WreckSpill(Wreck& w);

    // ---- (physics plan, Phase 0 step 4) the heat field in shadow mode (FireHeatWorld.hpp) ----
    // With Params::heat on, at each kHeatStepSec of the grid's clock: one
    // HeatField from what burns, the receptors (every building the fire
    // knows, the parked vehicles and the bushes near the front) stepped on
    // it and logged; nothing it computes is read by the fire.
    void HeatShadowReset();
    void HeatShadowFrame(float dt);
    void HeatShadowRun(double simT);
    void HeatShadowReceptors();
    // (step 12) after each heat step: each parked vehicle's damage from its
    // burning parts (drivable with tyres or canvas alone), a wreck once its
    // cab or fuel catches (no fireball); each frame, its burning parts' fires.
    void HeatVehicleStep();
    void HeatVehicleFires();
    // (b911, steps 9 to 11) the heat in charge of buildings: every building
    // the fire knows as a receptor now (a script's start needs its own at
    // once), the catches by heat after each step (CatchBuilding at the first
    // flame), a direct start (a script's arson, a fireball), the house a
    // building burns as (nullptr: none, its drawn timeline).
    void HeatRegisterBuildings();
    void HeatCatchPoll();
    bool HeatIgnite(int idx, Growth g, bool attic, bool breakGlass, const char* why);
    const House* HeatHouse(const Building& b) const;
    // (b911) its state from its House this frame: tb, its live timeline, its phase
    BuildingPhase HeatBuildingPhase(Building& b, const House& h);
    void HeatOverlayDraw();
    // (route) A heat step in parts over the frames (HeatShadowRun captures
    // its cells and objects at the step, HeatShadowWork does the rest within
    // a frame's budget, any split giving the same result): its flame panels,
    // the field, the receptors, then (HeatShadowFinish) the vehicles' damage,
    // the catches, the brands and debris, the grass round burning houses.
    // HeatShadowWork returns true once the step is done.
    bool HeatShadowWork(Clock::time_point t0, double budgetMs);
    void HeatShadowFinish();
    // (route) A brand landing at (x, z) at sim time t: true when a receptor
    // took it (a building under it, registered on first sight; a parked
    // vehicle; a bush near the front).
    bool HeatBrandLand(float x, float z, double t);
    // (route) The brands, debris and grass ledgers of a finished step: each
    // onto its receptor or the grid's grass; the grass round each building
    // burning by heat as receptors.
    void HeatRouteBrands();
    void HeatGroundRings();
    struct HeatCellSnap
    {
        std::int32_t i = 0, j = 0;
        float x = 0.0f, z = 0.0f, y = 0.0f, residenceSec = 0.0f, midflame = 0.0f;
        std::uint8_t builtSides = 0;
        CellFlameNow f;
        bool torch = false;
        float tx = 0.0f, tz = 0.0f, treeH = 0.0f, torchM = 0.0f;
    };
    std::vector<HeatCellSnap> _heatSnap;
    std::size_t _heatSnapNext = 0;
    int _heatPhase = 0; // 0 idle, 1 panels, 2 the field, 3 the receptors, 4 finish
    double _heatJobT = 0.0;
    float _heatWind10 = 0.0f, _heatWx = 0.0f, _heatWz = 0.0f;
    std::vector<BrandDrop> _heatBrands;
    std::vector<GroundLit> _heatGroundLit;
    std::vector<int> _heatGroundObj;                // by building: its grass ring's receptor (-1 none, -2 none to make)
    std::unordered_set<std::uint64_t> _heatScanned; // land squares scanned for a brand's building
    long long _heatBrandsLand = 0, _heatBrandsGrass = 0, _heatDebrisGrass = 0, _heatGroundQueued = 0;
    long long _heatObjBrands = 0;
    double _heatRouteAt = 0.0;
    HeatShadow _heatShadow;
    double _heatNextT = kHeatStepSec, _heatLastSim = -1.0;
    // (step 13) the heat clock runs on while the grid stands still (no
    // front, no burning cell): the grid's sim time plus _heatIdle, so a lone
    // wreck or a parked vehicle burning on is still stepped.
    double _heatIdle = 0.0;
    bool _heatOverlay = false, _heatOverlayCentre = false;
    float _heatOverlayX = 0.0f, _heatOverlayZ = 0.0f;
    // (physics step 14) the holdovers this frame (the smoke, the logs), their
    // events, and what they read (per moisture class, as the field steps)
    std::vector<HoldoverView> _holdViews;
    std::vector<HoldoverEvent> _holdEvents;
    std::vector<float> _holdM1000, _holdTempC;
    long long _holdEnvSteps = -1;
    int _holdEnvSpins = -1;
    void PushHoldoverEnv(float rainDensity);
    std::size_t _heatBldSeen = 0, _heatPfSeen = 0;
    std::vector<int> _heatBldObj, _heatPfObj; // by building and plant fire: its receptor (-1 none)
    std::vector<double> _heatBldFlame;        // by building: today's first flame (fire clock; -1 not caught)
    struct HeatVehicle
    {
        OLink<Object> obj;
        int recv = -1;
        bool gone = false;
        // (step 12) its place and box at registration, its class; a wreck
        // the fire made (when), handed on to its wreck (consumed); its damage
        // logged so far
        float x = 0.0f, z = 0.0f, y = 0.0f, ux = 0.0f, uz = 1.0f, halfL = 2.0f, halfW = 0.9f, heightM = 1.8f;
        float px = 0.0f, pz = 0.0f;
        VehicleClass cls = VehicleClass::Car;
        bool wrecked = false, consumed = false;
        double wreckedAt = -1.0;
        float loggedTotal = -1.0f;
        int loggedParts = 0;
        bool loggedDrivable = true;
    };
    std::vector<HeatVehicle> _heatVeh;
    std::unordered_map<const Object*, int> _heatVehByObj;
    std::vector<HeatOverlayPoint> _heatPts, _heatGround;
    // its cost: the frames' heat time since the last cost line (ms), the
    // most in one frame, and the whole run's
    double _heatMsSum = 0.0, _heatMsMax = 0.0, _heatMsRun = 0.0, _heatCostAt = 0.0;
    long long _heatFrames = 0, _heatFramesRun = 0;

    // ---- (heat physics, people; FireBurn.hpp) burns and the hot ground ----
    // At each heat step: the hot ground from the step's sources and the
    // front's spread ahead (HotMaskBuild); then each person on foot whose
    // owner is this machine samples the field and steps his burn ledger, the
    // damage it adds going through Object::DoDammage (kBurnAmmo) on the owner
    // (HeatPeopleStep). The AI reads the mask in its path planner (OperMap,
    // AIUnit::VerifyPath) and, each second, a man in heat or with flame due
    // makes for his refuge (HeatAi), and rejoins his group once his ground
    // and his leader's are cool (HeatRejoin).
    void HotMaskBuild();
    void HeatPeopleStep();
    void HeatAi(Man* man, AIUnit* unit, float flux, float windX, float windZ);
    void HeatRejoin();
    HotMask _hot;
    struct PersonBurn
    {
        BurnLedger l;
        std::uint32_t stamp = 0;
        float flux = 0.0f;
        float loggedDamage = 0.0f;
        bool inHeat = false, deadLogged = false;
        int steps = 0;
        std::uint32_t top = 0; // its strongest source at the last sample (id, kW/m2)
        float topKw = 0.0f;
        float x = 0.0f, z = 0.0f; // (flee2) where he stood, an AI's (the summed pass's lattice round him)
        bool ai = false;
        float gasC = 20.0f; // (voices) the gas round his head at the last sample (C)
    };
    std::unordered_map<const void*, PersonBurn> _people; // by man (the key never read through)
    std::uint32_t _burnStamp = 0;
    struct FledMan
    {
        OLink<Object> man;
        double at = 0.0;
        float tx = 0.0f, tz = 0.0f;
    };
    std::unordered_map<const void*, FledMan> _fireFled;
    std::unordered_map<const void*, double> _groupFledUntil; // a group's formation moving out (fire clock)
    std::unordered_map<const void*, int> _groupFledCmd;      // and the move it was given (its id)
    // (flee2) the summed pass (HeatSumWork, the heat step's phase 5): the
    // lattice points to look the field at, the next one; the walled in's ways
    // (HeatWalledIn), the frightened (HeatPanicHold), the strategic plans
    // looked at (HeatStratCheck) and the cost line's counts
    void HeatSumQueue();
    bool HeatSumWork(Clock::time_point t0, double budgetMs);
    bool HeatWalledIn(Man* man, AIUnit* unit, float flux, Vector3& tgt, EscapeOption& pick, int& houseB, int& houseK);
    bool HeatPanicHold(Man* man, AIUnit* unit);
    GroundKind GroundAt(float x, float z) const;
    bool PanicRun(Vector3Par pos, float fx, float fz, float windX, float windZ, Vector3& tgt) const;
    void PanicFarther(Vector3Par pos, Vector3& tgt) const;
    void HeatStratCheck(AIUnit* unit);
    void HeatFleeCost();
    void CookZonesBuild();
    std::size_t _cookLogged = 0;
    std::vector<std::pair<float, float>> _sumPts;
    std::size_t _sumNext = 0;
    std::vector<std::uint8_t> _sumSeen;
    struct PanicMan
    {
        OLink<Object> man;
        double at = 0.0;
        float tx = 0.0f, tz = 0.0f;
    };
    std::unordered_map<const void*, PanicMan> _panic;
    struct StratSeen
    {
        double at = -1e9;
        float extra = 0.0f;
    };
    std::unordered_map<const void*, StratSeen> _stratSeen;
    double _sumMsSum = 0.0, _sumMsMax = 0.0, _fleeCostAt = 0.0;
    double _decideMsSum = 0.0, _decideMsMax = 0.0; // a flee decision's cost (FindRefuge with its reach, walled in)
    long long _decides = 0;
    long long _sumSamples = 0, _sumRaised = 0, _sumSteps = 0, _sumCapped = 0;
    int _walledIn = 0, _walledKind[8] = {}, _panicked = 0, _broke = 0, _stratReplans = 0;

    // ---- (physics step 15) multiplayer ----
    int MpRoleNow() const;
    void MpReset();
    void MpWrite(SaveWriter& w, bool snapshot);
    void MpObjects(SaveWriter& body, int& n);
    bool MpApply(SaveReader& r);
    void MpApplyObject(std::uint64_t key, const std::vector<unsigned char>& data, bool drop);
    void MpRebuildHot();
    void MpSendEvent(const SaveWriter& w);
    void MpEvent(SaveReader& r);
    static void PutWreckBody(SaveWriter& w, const Wreck& wr);
    static void GetWreckBody(SaveReader& r, Wreck& wr);
    // the server's: the fire's epoch (a clear, another world: the clients
    // start again), its channels, its sync count; a client's: its channels,
    // the last sync applied and whether it has a base, the server's epoch
    // seen, its buildings' compartments and its vehicles' parts as sent, the
    // hot ground's blocks
    int _mpRole = 0;
    bool _mpActive = false; // (a client) the server's syncs come: its fire is their replica
    std::uint32_t _mpEpoch = 1, _mpSeq = 0, _mpLastSeq = 0, _mpSeenEpoch = 0;
    bool _mpBase = false;
    SyncSender _mpTxGrid, _mpTxObj;
    SyncReceiver _mpRxGrid, _mpRxObj;
    double _mpClock = 0.0, _mpSyncAt = -1e9, _mpAskAt = -1e9, _mpStatAt = 0.0;
    long long _mpBytesOut = 0, _mpBytesIn = 0;
    std::size_t _mpPeak = 0;
    int _mpSyncs = 0, _mpSnapshots = 0, _mpLost = 0;
    std::unordered_map<int, House> _mpHouses;
    std::unordered_map<int, VehicleFire> _mpVehFires;
    std::unordered_map<std::uint64_t, std::vector<unsigned char>> _mpHotBlocks;
    // its cost: the mask's build and the people's step (ms), since the last line
    double _hotMsSum = 0.0, _hotMsMax = 0.0, _peopleMsSum = 0.0, _peopleMsMax = 0.0, _peopleCostAt = 0.0;
    int _hotSteps = 0, _peopleSampled = 0, _burnLogs = 0, _burnFled = 0, _burnRejoined = 0;
};

std::uint8_t FireWorld::TextureFuel(Texture* tex)
{
    if (!tex)
        return 1;
    auto it = _texFuel.find(tex);
    if (it != _texFuel.end())
        return it->second;
    std::string name = (const char*)tex->GetName();
    std::string env = (const char*)tex->GetSoundEnv();
    std::string n = name + "|" + env;
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    auto has = [&](const char* s) { return n.find(s) != std::string::npos; };
    // Anderson models: cured summer grass is model 1 (short grass); crops and
    // tall meadow model 3; the forest floor model 9 or 10 (set below from the
    // forest objects); rock, sand, tarmac, concrete, mud and water nothing.
    std::uint8_t fm = 1;
    if (has("rock") || has("sand") || has("asphalt") || has("tarmac") || has("concrete") || has("road") ||
        has("water") || has("mud") || has("beton") || has("stone") || has("gravel") || has("pisek") || has("skala") ||
        has("silnice") || has("cesta") || has("more") || has("hard"))
        fm = 0;
    else if (has("pole") || has("field") || has("crop") || has("wheat"))
        fm = 3;
    else if (has("forest") || has("les") || has("wood"))
        fm = 9;
    _texFuel.emplace(tex, fm);
    LOG_INFO(Script, "UDFIRE;event=texture;name={};env={};fm={}", name.c_str(), env.c_str(), static_cast<int>(fm));
    return fm;
}

// The burnable share of a terrain texture. Island textures are blends of
// four corner materials named by two-letter codes (abel/ttshtttt.pac: three
// corners grass "tt", one rock "sh"); the share is the grass corners over
// four. A plain texture is all or nothing by its class (TextureFuel).
float FireWorld::TextureShare(Texture* tex)
{
    if (!tex)
        return 1.0f;
    auto it = _texShare.find(tex);
    if (it != _texShare.end())
        return it->second;
    std::string name = (const char*)tex->GetName();
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const std::size_t slash = name.find_last_of("\\/");
    std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
    const std::size_t dot = base.find('.');
    if (dot != std::string::npos)
        base = base.substr(0, dot);
    float share = TextureFuel(tex) != 0 ? 1.0f : 0.0f;
    if (base.size() == 8 && std::all_of(base.begin(), base.end(), [](unsigned char c) { return std::isalnum(c); }))
    {
        int grass = 0;
        for (int k = 0; k < 4; ++k)
        {
            const std::string code = base.substr(2 * k, 2);
            if (code == "tt" || code == "lt" || code == "ls")
                grass++;
        }
        share = grass / 4.0f;
        // A blend the engine calls grass with no corner code known as grass: mostly grass.
        if (grass == 0 && TextureFuel(tex) != 0)
            share = 0.75f;
    }
    _texShare.emplace(tex, share);
    return share;
}

float FireWorld::SquareShare(int i, int j)
{
    const int r = LandRange;
    i = std::clamp(i, 0, r - 1);
    j = std::clamp(j, 0, r - 1);
    return TextureShare(GLandscape->GetTexture(GLandscape->GetTexture(j, i)));
}

namespace
{
// (Params::heat, physics step 7) The burnable share of one corner material
// by its two-letter code (-1: not known), after the game's own surface
// classes (CONFIG.BIN CfgSurfaces: GrassAbel tt, GrassHigh tv, Grass tn,
// Forest pl, SandAbel pi, Sand ps, RockAbel sh, Rock s?, BetonAbel bt,
// Runway rw) and, where the config has none, the texture's look: p4 and pb
// scrub and bush ground, s3 rock with grass and moss in its cracks, mt dark
// wet earth, hl bare grey ground, b1 cobbles. The old share counted only tt
// (and lt, ls) as fuel in a blend, so tall grass (tv) and scrub (p4, pb)
// corners counted as bare there while the same plain textures counted as
// full fuel.
float CodeCover(const std::string& code)
{
    static const std::pair<const char*, float> kCodes[] = {
        {"tt", 1.0f}, {"tv", 1.0f}, {"tn", 1.0f}, {"tr", 1.0f}, {"tc", 1.0f},  {"lt", 1.0f}, {"ls", 1.0f},
        {"pl", 1.0f}, {"p4", 1.0f}, {"pb", 1.0f}, {"s3", 0.5f}, {"mt", 0.25f}, {"sh", 0.0f}, {"bt", 0.0f},
        {"pi", 0.0f}, {"ps", 0.0f}, {"hl", 0.0f}, {"rw", 0.0f}, {"b1", 0.0f}};
    for (const auto& kv : kCodes)
        if (code == kv.first)
            return kv.second;
    // (CfgSurfaces Rock: s???????)
    if (code.size() == 2 && code[0] == 's')
        return 0.0f;
    return -1.0f;
}
} // namespace

// (Params::heat) A blend's share is its corners' covers over four (a corner
// whose code is not known counts as the texture's own class); a plain
// texture's its code's. The village ground ("bah": CfgSurfaces' Village
// class, the beaten and paved ground of the villages' streets and yards) and
// a ploughed field ("pol") carry no fuel: TextureFuel, by name and sound,
// counts them as grass (N6, the paved street of Cancon burning).
float FireWorld::TextureCover(Texture* tex)
{
    if (!tex)
        return 1.0f;
    auto it = _texCover.find(tex);
    if (it != _texCover.end())
        return it->second;
    std::string name = (const char*)tex->GetName();
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const std::size_t slash = name.find_last_of("\\/");
    std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
    const std::size_t dot = base.find('.');
    if (dot != std::string::npos)
        base = base.substr(0, dot);
    const float own = TextureFuel(tex) != 0 ? 1.0f : 0.0f;
    float cover = own;
    if (base == "bah" || base == "pol")
        cover = 0.0f;
    else if (base.size() == 2 && CodeCover(base) >= 0.0f)
        cover = CodeCover(base);
    else if (base.size() == 8 && std::all_of(base.begin(), base.end(), [](unsigned char c) { return std::isalnum(c); }))
    {
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k)
        {
            const float c = CodeCover(base.substr(2 * k, 2));
            sum += c >= 0.0f ? c : own;
        }
        cover = 0.25f * sum;
    }
    _texCover.emplace(tex, cover);
    LOG_INFO(Script, "UDFIRE;event=texcover;name={};cover={:.2f}", name.c_str(), cover);
    return cover;
}

float FireWorld::CoverField(float x, float z)
{
    // As the old share's field: between the 50 m squares' centres, smoothstep weights.
    const int r = LandRange;
    auto square = [this, r](int i, int j)
    {
        i = std::clamp(i, 0, r - 1);
        j = std::clamp(j, 0, r - 1);
        return TextureCover(GLandscape->GetTexture(GLandscape->GetTexture(j, i)));
    };
    const float u = x * InvLandGrid - 0.5f, v = z * InvLandGrid - 0.5f;
    const int i0 = static_cast<int>(std::floor(u)), j0 = static_cast<int>(std::floor(v));
    float fu = u - i0, fv = v - j0;
    fu = fu * fu * (3.0f - 2.0f * fu);
    fv = fv * fv * (3.0f - 2.0f * fv);
    return (square(i0, j0) * (1 - fu) + square(i0 + 1, j0) * fu) * (1 - fv) +
           (square(i0, j0 + 1) * (1 - fu) + square(i0 + 1, j0 + 1) * fu) * fv;
}

// A tree's kind from its shape's name (the islands' trees are named in
// Czech: smrk spruce, jedle fir, borovice pine, pinie stone pine, modrin
// larch, jalovec juniper, cypris cypress, jehlicnaty coniferous; listnaty
// deciduous). A tree is a broadleaf unless its name says conifer; a forest
// block is a conifer forest unless its name says deciduous (the forest
// blocks the islands ship are spruce and pine plantations). Each shape's
// verdict is logged once (UDFIRE;event=treekind). Mountain pine (borovice
// horska, Pinus mugo) and spruce (smrk) keep their foliage to the ground;
// olive (oliva) is the one broadleaf that can partly torch (the fire science
// consult, 2026-11-16).
TreeKind FireWorld::KindOf(const LODShape* shape, bool forest)
{
    auto it = _treeKind.find(shape);
    if (it != _treeKind.end())
        return it->second;
    std::string n = shape ? (const char*)shape->GetName() : "";
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    auto has = [&](const char* s) { return n.find(s) != std::string::npos; };
    const bool needle = has("smrk") || has("jedl") || has("borov") || has("pini") || has("pine") || has("modrin") ||
                        has("jalov") || has("cypr") || has("cedr") || has("jehl") || has("spruce") || has("conif") ||
                        has("larch") || has("junip") || has("tuje") || has("thuja");
    const bool leaf = has("listn") || has("decid") || has("broadleaf");
    TreeKind kind = TreeKind::Broadleaf;
    if (forest)
        kind = leaf ? TreeKind::Broadleaf : TreeKind::Conifer;
    else if (has("horsk") || has("mugo"))
        kind = TreeKind::MountainPine;
    else if (has("smrk") || has("spruce"))
        kind = TreeKind::Spruce;
    else if (has("jalov") || has("junip"))
        kind = TreeKind::Juniper; // (a conifer: Conifer's in every rule but its crown base)
    else if (needle)
        kind = TreeKind::Conifer;
    else if (has("oliv"))
        kind = TreeKind::Olive;
    _treeKind.emplace(shape, kind);
    LOG_INFO(Script, "UDFIRE;event=treekind;shape={};forest={};kind={}", n.c_str(), forest ? 1 : 0,
             static_cast<int>(kind));
    return kind;
}

float FireWorld::RoadWidth(const RoadLink* link)
{
    auto it = _roadWidth.find(link);
    if (it != _roadWidth.end())
        return it->second;
    // From its shape: the left and right begin points (LB, PB) as the road
    // net reads them, else its roadway's extent across its local z.
    float w = 0.0f;
    Object* obj = link->GetObject();
    LODShape* shape = obj ? obj->GetShape() : nullptr;
    if (shape)
    {
        Shape* mem = shape->MemoryLevel();
        if (mem && mem->FindNamedSel("LB") >= 0 && mem->FindNamedSel("PB") >= 0)
        {
            const Vector3 d = mem->NamedPosition("LB") - mem->NamedPosition("PB");
            w = std::sqrt(d.X() * d.X() + d.Z() * d.Z()) * obj->Scale();
        }
        if (w < 0.5f)
        {
            if (Shape* road = shape->RoadwayLevel())
                w = (road->Max().X() - road->Min().X()) * obj->Scale();
        }
    }
    if (w < 0.5f)
        w = kRoadDefaultWidthM;
    w = std::clamp(w, 1.0f, 30.0f);
    _roadWidth.emplace(link, w);
    LOG_INFO(Script, "UDFIRE;event=road;shape={};width={:.2f};bare={:.2f}", shape ? (const char*)shape->GetName() : "?",
             w, kRoadBareShare * w);
    return w;
}

bool FireWorld::RoadNear(float x, float z, RoadHit& out)
{
    if (!GRoadNet)
        return false;
    const int xx = static_cast<int>(std::floor(x * InvLandGrid)), zz = static_cast<int>(std::floor(z * InvLandGrid));
    float best = kRoadReachM;
    bool found = false;
    for (int zi = zz - 1; zi <= zz + 1; ++zi)
        for (int xi = xx - 1; xi <= xx + 1; ++xi)
        {
            if (!InRange(xi, zi))
                continue;
            const RoadList& list = GRoadNet->GetRoadList(xi, zi);
            for (int k = 0; k < list.Size(); ++k)
            {
                const RoadLink* link = list[k];
                if (!link || link->NConnections() < 2)
                    continue;
                const Vector3* con = link->PosConnections();
                // Its centre line: begin to end (a crossing's second road its other pair).
                for (int p = 0; p + 1 < link->NConnections(); p += 2)
                {
                    const float ax = con[p].X(), az = con[p].Z();
                    const float ex = con[p + 1].X() - ax, ez = con[p + 1].Z() - az;
                    const float el2 = ex * ex + ez * ez;
                    if (el2 < 1e-4f)
                        continue;
                    const float t = std::clamp(((x - ax) * ex + (z - az) * ez) / el2, 0.0f, 1.0f);
                    const float px = ax + t * ex, pz = az + t * ez;
                    const float d = std::sqrt((x - px) * (x - px) + (z - pz) * (z - pz));
                    if (d >= best)
                        continue;
                    const float width = RoadWidth(link);
                    // A track too narrow to be a gap is thin fuel, not a barrier.
                    if (width < kRoadMinWidthM)
                        continue;
                    const float el = std::sqrt(el2);
                    best = d;
                    found = true;
                    out.px = px;
                    out.pz = pz;
                    out.dx = ex / el;
                    out.dz = ez / el;
                    out.halfBare = 0.5f * kRoadBareShare * width;
                    out.dist = d;
                }
            }
        }
    return found;
}

namespace
{
// (Params::heat, physics step 8) A wall that does not burn, by its shape's
// name (lower case): Abel's and Cain's zed_* (Czech for wall, the cemetery's
// zed_kamenna, 2 m of stone), anything named a wall. Wooden fences (newplot,
// ohrada: BuildingKind::Fence) are fuel and receptors, wire and pillars no
// barrier.
bool WallOccluderName(const std::string& n)
{
    return n.find("zed") != std::string::npos || n.find("wall") != std::string::npos;
}
// The wall's footprint (its centre line, grown by its half thickness)
// crosses the square half wide round (x, z): the segment clipped to it.
bool WallCrossesSquare(const WallPiece& w, float x, float z, float half)
{
    const float g = half + w.halfThickM;
    float t0 = 0.0f, t1 = 1.0f;
    const float dx = w.x1 - w.x0, dz = w.z1 - w.z0;
    const float p[4] = {-dx, dx, -dz, dz};
    const float q[4] = {w.x0 - (x - g), (x + g) - w.x0, w.z0 - (z - g), (z + g) - w.z0};
    for (int k = 0; k < 4; ++k)
    {
        if (std::fabs(p[k]) < 1e-9f)
        {
            if (q[k] < 0.0f)
                return false;
            continue;
        }
        const float r = q[k] / p[k];
        if (p[k] < 0.0f)
            t0 = std::max(t0, r);
        else
            t1 = std::min(t1, r);
        if (t0 > t1)
            return false;
    }
    return true;
}
const char* GapHowName(GapHow h)
{
    return h == GapHow::Contact     ? "contact"
           : h == GapHow::Radiation ? "radiation"
           : h == GapHow::Ember     ? "ember"
                                    : "face";
}
} // namespace

Fuel FireWorld::FuelAtMode(float x, float z, bool heat, bool crown)
{
    Fuel f;
    if (!GLandscape)
        return f;
    float dX = 0.0f, dZ = 0.0f;
    Texture* tex = nullptr;
    const float y = GLandscape->SurfaceY(x, z, &dX, &dZ, &tex);
    if (y < GLandscape->GetSeaLevelNoWave() + 0.3f)
        return f;
    // Roads are barriers, not fuel-less margins (the fire science consult's
    // ninth answer): only the bare running surface carries no fuel; the
    // verges keep theirs to its edge, and every cell near a road keeps its
    // line (the model's crossing rule, the char's and the flames' bare edge).
    {
        RoadHit road;
        if (RoadNear(x, z, road))
        {
            f.roadOffX = road.px - x;
            f.roadOffZ = road.pz - z;
            f.roadDirX = road.dx;
            f.roadDirZ = road.dz;
            f.roadHalfM = road.halfBare;
            if (road.dist < road.halfBare)
                return f;
        }
    }
    f.model = TextureFuel(tex);
    const float cellM = _grid ? _grid->GetParams().cellM : 8.0f;
    const float half = 0.5f * cellM;
    // (Params::heat, physics step 7) The cell's cover from kCoverSub x
    // kCoverSub points over its square (the query point its centre): each the
    // textures' cover there (CoverField), none on a road's bare running
    // surface or (below, with the map objects) a building's footprint and
    // apron. The cell burns as one front at that share (its intensity, the
    // bridging test) instead of the dither's all or nothing.
    constexpr int kCoverSub = 4;
    float subCover[kCoverSub * kCoverSub] = {};
    bool subBare[kCoverSub * kCoverSub] = {};
    auto subX = [&](int k) { return x - half + (static_cast<float>(k % kCoverSub) + 0.5f) * cellM / kCoverSub; };
    auto subZ = [&](int k) { return z - half + (static_cast<float>(k / kCoverSub) + 0.5f) * cellM / kCoverSub; };
    if (heat)
    {
        const bool roadNear = f.roadHalfM > 0.0f;
        for (int k = 0; k < kCoverSub * kCoverSub; ++k)
        {
            subCover[k] = CoverField(subX(k), subZ(k));
            RoadHit rh;
            if (roadNear && RoadNear(subX(k), subZ(k), rh) && rh.dist < rh.halfBare)
                subBare[k] = true;
        }
    }
    else
    {
        // The burnable share as a continuous field between the 50 m squares'
        // centres (smoothstep weights), against a threshold that varies per
        // cell, so a burn's edge follows the visible ground instead of the
        // squares' straight edges.
        const float u = x * InvLandGrid - 0.5f, v = z * InvLandGrid - 0.5f;
        const int i0 = static_cast<int>(std::floor(u)), j0 = static_cast<int>(std::floor(v));
        float fu = u - i0, fv = v - j0;
        fu = fu * fu * (3.0f - 2.0f * fu);
        fv = fv * fv * (3.0f - 2.0f * fv);
        const float share = (SquareShare(i0, j0) * (1 - fu) + SquareShare(i0 + 1, j0) * fu) * (1 - fv) +
                            (SquareShare(i0, j0 + 1) * (1 - fu) + SquareShare(i0 + 1, j0 + 1) * fu) * fv;
        std::uint32_t hsh = static_cast<std::uint32_t>(static_cast<int>(std::floor(x / 8.0f))) * 0x8da6b343u ^
                            static_cast<std::uint32_t>(static_cast<int>(std::floor(z / 8.0f))) * 0xd8163841u;
        hsh ^= hsh >> 13;
        hsh *= 0x5bd1e995u;
        hsh ^= hsh >> 15;
        const float threshold = 0.35f + 0.3f * static_cast<float>(hsh & 0xffffu) / 65535.0f;
        if (share < threshold)
            f.model = 0;
        else if (f.model == 0)
            f.model = 1; // a grass corner of a mostly rocky square
    }
    // Map objects: forest blocks give a forest floor under a canopy, a tree
    // near the cell's centre a canopy, a bush brush, a building or wall bare ground.
    const int gx = static_cast<int>(std::floor(x * InvLandGrid)), gz = static_cast<int>(std::floor(z * InvLandGrid));
    bool forest = false, built = false;
    int trees = 0, bigTrees = 0, coniferTrees = 0;
    // The tallest tree standing in the cell itself (the 8 m square round the
    // query point) and the tallest shrub near it: their heights from their
    // shapes' extent, so a torching crown's flame and a shrub's are sized by
    // what grows there.
    float treeH = 0.0f, treeX = 0.0f, treeZ = 0.0f, shrubH = 0.0f, forestH = 0.0f;
    TreeKind treeKind = TreeKind::Broadleaf;
    bool forestConifer = false;
    // The plants standing in the cell (its square round the query point, the
    // cell's centre) that flare, and how much of it each kind of bush covers.
    std::vector<Plant> plants;
    float coverThicket = 0.0f, coverLeafy = 0.0f, coverReed = 0.0f, thicketH = 0.0f;
    auto plantOf = [&](const Object* obj, const LODShape* shape, PlantClass cls)
    {
        Plant p;
        p.x = obj->Position().X();
        p.z = obj->Position().Z();
        p.y = GLandscape->SurfaceY(p.x, p.z);
        p.h = (shape->Max().Y() - shape->Min().Y()) * obj->Scale();
        p.r = 0.25f * ((shape->Max().X() - shape->Min().X()) + (shape->Max().Z() - shape->Min().Z())) * obj->Scale();
        p.cls = cls;
        p.name = (const char*)shape->GetName();
        return p;
    };
    for (int cz = gz - 1; cz <= gz + 1; ++cz)
        for (int cx = gx - 1; cx <= gx + 1; ++cx)
        {
            if (!InRange(cz, cx))
                continue;
            const ObjectList& list = GLandscape->GetObjects(cz, cx);
            for (int i = 0; i < list.Size(); ++i)
            {
                Object* obj = list[i];
                if (!obj || !obj->GetShape())
                    continue;
                const LODShape* shape = obj->GetShape();
                const MapType mt = shape->GetMapType();
                const Vector3 pos = obj->Position();
                const float dx = pos.X() - x, dz = pos.Z() - z;
                const float d2 = dx * dx + dz * dz;
                if (mt == MapForestSquare || mt == MapForestTriangle || mt == MapForestBorder)
                {
                    if (d2 > 80.0f * 80.0f)
                        continue;
                    const Vector3 m = obj->WorldInvTransform().FastTransform(Vector3(x, y, z));
                    const Vector3 lo = shape->Min(), hi = shape->Max();
                    if (m.X() >= lo.X() && m.X() <= hi.X() && m.Z() >= lo.Z() && m.Z() <= hi.Z())
                    {
                        forest = true;
                        forestH = std::max(forestH, (hi.Y() - lo.Y()) * obj->Scale());
                        forestConifer = forestConifer || KindOf(shape, true) != TreeKind::Broadleaf;
                    }
                }
                else if ((mt == MapTree || mt == MapSmallTree) && d2 < 9.0f * 9.0f)
                {
                    // An olive (low, open, cultivated) is a plant that flares,
                    // never a tree of a canopy: a grove keeps its ground fuel
                    // (the consult's species answer).
                    if (KindOf(shape, false) == TreeKind::Olive)
                    {
                        if (std::fabs(dx) <= half && std::fabs(dz) <= half)
                            plants.push_back(plantOf(obj, shape, PlantClass::Olive));
                        continue;
                    }
                    trees++;
                    if (mt == MapTree)
                        bigTrees++;
                    if (KindOf(shape, false) != TreeKind::Broadleaf)
                        coniferTrees++;
                    const float h = (shape->Max().Y() - shape->Min().Y()) * obj->Scale();
                    if (std::fabs(dx) <= 4.0f && std::fabs(dz) <= 4.0f && h > treeH)
                    {
                        treeH = h;
                        treeX = dx;
                        treeZ = dz;
                        treeKind = KindOf(shape, false);
                    }
                }
                else if (mt == MapBush)
                {
                    if (d2 < 6.0f * 6.0f)
                        shrubH = std::max(shrubH, (shape->Max().Y() - shape->Min().Y()) * obj->Scale());
                    if (std::fabs(dx) <= half && std::fabs(dz) <= half)
                    {
                        // Its class by its shape's name (the consult's species answer for Abel:
                        // rakosi a reed clump, listnac a leafy bush, krovi and the rest thickets).
                        std::string n = (const char*)shape->GetName();
                        std::transform(n.begin(), n.end(), n.begin(),
                                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                        const PlantClass cls = n.find("rakosi") != std::string::npos    ? PlantClass::Reed
                                               : n.find("listnac") != std::string::npos ? PlantClass::Leafy
                                                                                        : PlantClass::Thicket;
                        Plant p = plantOf(obj, shape, cls);
                        const float cover = 3.14159265f * p.r * p.r;
                        if (cls == PlantClass::Reed)
                            coverReed += cover;
                        else if (cls == PlantClass::Leafy)
                            coverLeafy += cover;
                        else
                        {
                            coverThicket += cover;
                            thicketH = std::max(thicketH, p.h);
                        }
                        plants.push_back(std::move(p));
                    }
                }
                else if (mt == MapHouse || mt == MapBuilding || mt == MapChurch || mt == MapChapel || mt == MapBunker ||
                         mt == MapFortress || mt == MapFuelstation || mt == MapHospital)
                {
                    // (buildings builder) Its own footprint and an apron of
                    // kBuildingApronM carry no fuel (the tenth answer), not a
                    // 14 m disc round its middle whatever its size: the grass
                    // round it burns up to the apron (the cells beside a bare
                    // one draw on into it: builtSides).
                    const int bi = RegisterBuilding(obj, shape, mt);
                    if (bi >= 0 && _bld[static_cast<std::size_t>(bi)].Inside(x, z, kBuildingApronM))
                        built = true;
                    if (heat && bi >= 0)
                        for (int k = 0; k < kCoverSub * kCoverSub; ++k)
                            if (_bld[static_cast<std::size_t>(bi)].Inside(subX(k), subZ(k), kBuildingApronM))
                                subBare[k] = true;
                }
                else if (mt == MapFence)
                {
                    RegisterBuilding(obj, shape, mt); // (a wooden fence: no apron, the grass burns to its foot)
                    // (Params::heat, physics step 8) a stone or brick wall
                    // whose footprint crosses the cell's square: an occluder
                    WallPiece wp;
                    if (heat && WallPieceOf(obj, shape, wp) && WallCrossesSquare(wp, x, z, half))
                        f.walls.push_back(wp);
                }
            }
        }
    if (built)
    {
        f.model = 0;
        f.built = true;
        f.cover = 0.0f;
        return f;
    }
    if (heat)
    {
        // (Params::heat) The cell's cover; under kCoverMin it is bare (a
        // front does not carry), a grass corner of a mostly bare square burns
        // as grass. A forest block's litter covers its ground whatever the
        // texture says (only roads and buildings bare there).
        float sum = 0.0f, ground = 0.0f;
        for (int k = 0; k < kCoverSub * kCoverSub; ++k)
            if (!subBare[k])
            {
                sum += subCover[k];
                ground += 1.0f;
            }
        constexpr float kSubs = static_cast<float>(kCoverSub * kCoverSub);
        f.cover = (forest ? ground : sum) / kSubs;
        if (f.cover < kCoverMin)
            f.model = 0;
        else if (f.model == 0)
            f.model = 1;
    }
    {
        const std::uint64_t key = PlantCellKey(x, z, cellM);
        if (plants.empty())
            _plants.erase(key);
        else
            _plants[key] = std::move(plants);
    }
    // Three or more trees within 9 m of the cell's centre close the canopy: a
    // forest floor (timber litter and understory, model 10) in sheltered air.
    // One or two are open-grown trees in the grass: the grass fire runs under
    // them in the open wind and can torch their low crowns.
    if (forest && forestH < 0.5f)
        forestH = kTorchDefaultTreeM;
    f.treeHeightM = treeH > 0.0f ? treeH : forestH;
    const bool needles = treeKind == TreeKind::Conifer || treeKind == TreeKind::Spruce ||
                         treeKind == TreeKind::MountainPine || treeKind == TreeKind::Juniper;
    f.conifer = treeH > 0.0f ? needles : forestConifer;
    // (Params::crown) the canopy over a cell with no tree of its own: a
    // forest block's kind, else most of the trees within 9 m conifers
    f.canopyConifer = treeH > 0.0f ? needles : (forest ? forestConifer : 2 * coniferTrees > trees);
    const bool juniper = treeH > 0.0f && treeKind == TreeKind::Juniper;
    f.olive = treeH > 0.0f && treeKind == TreeKind::Olive;
    f.treeOffX = treeX;
    f.treeOffZ = treeZ;
    f.shrubHeightM = shrubH;
    if (forest || (f.model != 0 && trees >= 3))
    {
        f.model = 10;
        f.canopy = true;
        f.sheltered = true;
        f.canopyBaseM = treeH > 0.0f && treeKind == TreeKind::MountainPine ? kMountainPineBaseM : 4.0f;
        // (Params::crown) a juniper's own base, a shorter stand's crown
        // lower than the flat 4 m (a share of its height)
        if (crown)
            f.canopyBaseM = CrownBaseM(f.canopyBaseM, f.treeHeightM, juniper);
    }
    else if (f.model != 0)
    {
        if (trees > 0)
        {
            f.canopy = true;
            // Open-grown trees keep low branches: a small tree's crown starts
            // about 1.5 m up, a grown tree's about 3 m (Van Wagner's CBH).
            f.canopyBaseM = bigTrees > 0 ? 3.0f : 1.5f;
            // Mountain pine and open-grown spruce keep foliage to the ground
            // (the consult: crown base about 0.3 m and 0.5 m).
            if (treeH > 0.0f && treeKind == TreeKind::MountainPine)
                f.canopyBaseM = kMountainPineBaseM;
            else if (treeH > 0.0f && treeKind == TreeKind::Spruce)
                f.canopyBaseM = kSpruceBaseM;
            // (Params::crown) a juniper's own base, a small tree's no higher
            // than a share of its height
            else if (crown && treeH > 0.0f)
                f.canopyBaseM = CrownBaseM(f.canopyBaseM, treeH, juniper);
        }
        // Bushes change the cell's fuel only when they cover much of it
        // (CoverModel: the consult's cover rule).
        f.model = CoverModel(f.model, coverThicket, coverLeafy, coverReed, cellM * cellM, thicketH);
    }
    return f;
}

void FireWorld::LogFuelProbe(float x, float z)
{
    if (!GLandscape)
        return;
    Texture* tex = nullptr;
    float dX = 0.0f, dZ = 0.0f;
    GLandscape->SurfaceY(x, z, &dX, &dZ, &tex);
    const Fuel off = FuelAtMode(x, z, false, _crown), on = FuelAtMode(x, z, true, _crown);
    RoadHit road;
    const bool hasRoad = RoadNear(x, z, road);
    LOG_INFO(Script,
             "UDFIRE;event=fuelprobe;x={:.1f};z={:.1f};tex={};env={};fm={};share={:.2f};texcover={:.2f};field={:.2f};"
             "off={};on={};cover={:.2f};built={};road={:.2f};roadhalf={:.2f};slope={:.3f}",
             x, z, tex ? (const char*)tex->GetName() : "none", tex ? (const char*)tex->GetSoundEnv() : "none",
             static_cast<int>(TextureFuel(tex)), TextureShare(tex), TextureCover(tex), CoverField(x, z),
             static_cast<int>(off.model), static_cast<int>(on.model), on.cover, on.built ? 1 : 0,
             hasRoad ? road.dist : -1.0f, hasRoad ? road.halfBare : 0.0f, std::sqrt(dX * dX + dZ * dZ));
}

bool FireWorld::WallPieceOf(Object* obj, const LODShape* shape, WallPiece& out)
{
    const auto it = _wallOf.find(obj);
    if (it != _wallOf.end())
    {
        out = it->second.second;
        return it->second.first;
    }
    WallPiece w;
    bool ok = false;
    std::string n = (const char*)shape->GetName();
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (GLandscape && WallOccluderName(n))
    {
        const Vector3 lo = shape->Min(), hi = shape->Max();
        const float sc = obj->Scale();
        const float hx = 0.5f * (hi.X() - lo.X()) * sc, hz = 0.5f * (hi.Z() - lo.Z()) * sc;
        const Vector3 mid = obj->PositionModelToWorld((lo + hi) * 0.5f);
        const Vector3 axis = hx >= hz ? obj->DirectionAside() : obj->Direction();
        const float al = std::sqrt(axis.X() * axis.X() + axis.Z() * axis.Z());
        const float ux = al > 1e-4f ? axis.X() / al : 1.0f, uz = al > 1e-4f ? axis.Z() / al : 0.0f;
        const float halfLen = std::max(hx, hz);
        const float top = mid.Y() + 0.5f * (hi.Y() - lo.Y()) * sc - GLandscape->SurfaceY(mid.X(), mid.Z());
        w.x0 = mid.X() - ux * halfLen;
        w.z0 = mid.Z() - uz * halfLen;
        w.x1 = mid.X() + ux * halfLen;
        w.z1 = mid.Z() + uz * halfLen;
        w.topM = std::clamp(top, 0.0f, 10.0f);
        w.halfThickM = std::max(std::min(hx, hz), 0.05f);
        ok = halfLen >= 0.75f && w.topM >= kWallMinTopM;
        LOG_INFO(Script, "UDFIRE;event=wall;shape={};x={:.1f};z={:.1f};len={:.1f};top={:.2f};thick={:.2f};occluder={}",
                 n.c_str(), mid.X(), mid.Z(), 2.0f * halfLen, w.topM, 2.0f * w.halfThickM, ok ? 1 : 0);
    }
    _wallOf.emplace(obj, std::make_pair(ok, w));
    out = w;
    return ok;
}

void FireWorld::Simulate(float dt)
{
    if (!_grid || dt <= 0.0f)
        return;
    const auto t0 = Clock::now();
    const double work0 = FireThreadWork();
    _clock += dt;
    if (ShellsPending())
        DrainShells();
    if (!MoistureModel())
    {
        // Rain wets the fine fuel past every model's extinction moisture.
        // (With the moisture model on, the field wets and dries it with its
        // lags instead: StepMoisture, before this.)
        Moisture m = _moisture;
        if (GLandscape && GLandscape->GetRainDensity() > 0.05f)
        {
            m.m1h = std::max(m.m1h, 0.35f);
            m.m10h = std::max(m.m10h, 0.35f);
            m.m100h = std::max(m.m100h, 0.35f);
        }
        if (m.m1h != _grid->GetParams().moisture.m1h)
            _grid->SetMoisture(m);
        // (physics step 14) the holdovers' rain with the moisture pinned
        if (_heat && GLandscape)
            _grid->SetHoldoverEnv(nullptr, nullptr, 0, RainRateMmH(GLandscape->GetRainDensity()));
    }
    float wx = 0.0f, wz = 0.0f;
    BaseWind(wx, wz);
    _grid->Tick(dt, wx, wz);
    if (_heat)
    {
        // (physics step 8) the gaps crossed this frame: how, how long after
        // the near side's flames reached the near edge, the gap, the intensity
        _gapEvents.clear();
        _grid->TakeGapEvents(_gapEvents);
        for (const GapEvent& e : _gapEvents)
            if (e.how == GapHow::Face)
                LOG_INFO(Script,
                         "UDFIRE;event=gapface;wall={};simt={:.2f};x={:.1f};z={:.1f};late={:.2f};gap={:.1f};I={:.0f};"
                         "cos={:.2f};p100={:.3f};thrown={}",
                         e.wall ? 1 : 0, e.t, e.x, e.z, e.delaySec, e.gapM, e.intensityKwM, e.cosHead, e.per100,
                         e.thrown ? 1 : 0);
            else
                LOG_INFO(Script,
                         "UDFIRE;event=gapcross;how={};wall={};simt={:.2f};x={:.1f};z={:.1f};delay={:.2f};gap={:.1f};"
                         "I={:.0f};q={:.0f}",
                         GapHowName(e.how), e.wall ? 1 : 0, e.t, e.x, e.z, e.delaySec, e.gapM, e.intensityKwM,
                         e.qPeakKwM2);
        // (physics step 14) the holdovers now, their relights and rain-outs
        _holdViews.clear();
        _grid->CollectHoldovers(_holdViews);
        _holdEvents.clear();
        _grid->TakeHoldoverEvents(_holdEvents);
        for (const HoldoverEvent& e : _holdEvents)
            LOG_INFO(Script,
                     "UDFIRE;event=holdover;what={};fuel={};simt={:.1f};daytime={:.2f};x={:.1f};z={:.1f};nx={:.1f};"
                     "nz={:.1f};age={:.0f};m1h={:.3f};wind={:.2f};chance={:.5f};rain={:.1f};alive={}",
                     e.relight ? "relight" : "rainout", HoldoverFuelName(e.fuel), e.t,
                     24.0f * Glob.clock.GetTimeOfDay(), e.x, e.z, e.nx, e.nz, e.ageSec, e.m1h, e.windMs, e.chance,
                     e.rainMm, _grid->HoldoverCount());
    }
    Wind(wx, wz);
    const auto t1 = Clock::now();
    _stats.msGrid = MsSince(t0);
    {
        // (Bug B probe, a log line only) a moisture crossing that closed the
        // front's cells at once (every front in that fuel, all over the map)
        const firespread::Stats& gs = _grid->GetStats();
        if (gs.moistureDeletes > _moistureDeletesLogged)
            LOG_INFO(Script,
                     "UDFIRE;event=frontfail;kind=moisture;crossings={};cells={};front={};m1h={:.3f};simt={:.1f}",
                     gs.moistureDeletes, gs.moistureDeleteCells, gs.front, _grid->GetParams().moisture.m1h, gs.simTime);
        _moistureDeletesLogged = gs.moistureDeletes;
    }

    _grid->CollectBurning(_views);
    // ---- Object fires (fire-objects): this frame's from their owners, and their draws ----
    _objectFires.clear();
    ClearRoomLooks();
    UpdateWrecks(dt, wx, wz);
    // (step 12) the parked vehicles' burning parts (heat on)
    if (_heat)
        HeatVehicleFires();
    // (buildings builder) the buildings' passes, catches and fires
    const auto tb0 = Clock::now();
    UpdateBuildings(dt);
    _bldMs = MsSince(tb0);
    ObjectDraws(dt, wx, wz);
    float bx0, bz0, bx1, bz1;
    if (_grid->Bounds(bx0, bz0, bx1, bz1))
        _smoke.Cover(bx0, bz0, bx1, bz1);
    if (!_objectFires.empty())
    {
        // (fire-objects) the smoke field's window over them too: the plume's
        // glow is kept by its blocks (they add no smoke to it: AI sight and
        // the soldiers' fear stay the grass fire's)
        float ox0 = 1e30f, oz0 = 1e30f, ox1 = -1e30f, oz1 = -1e30f;
        for (const ObjectFire& of : _objectFires)
        {
            ox0 = std::min(ox0, of.x);
            oz0 = std::min(oz0, of.z);
            ox1 = std::max(ox1, of.x);
            oz1 = std::max(oz1, of.z);
        }
        _smoke.Cover(ox0, oz0, ox1, oz1);
    }
    if (_smoke.Valid())
    {
        std::fill(_smoke.src.begin(), _smoke.src.end(), 0.0f);
        std::fill(_smoke.heat.begin(), _smoke.heat.end(), 0.0f);
        std::fill(_smoke.woody.begin(), _smoke.woody.end(), 0.0f);
        for (const BurningView& v : _views)
        {
            const int bx = SmokeField::Block(v.x), bz = SmokeField::Block(v.z);
            if (!_smoke.In(bx, bz))
                continue;
            const int k = _smoke.Idx(bx, bz);
            // Smoke grows with the fuel burnt per second (about the square
            // root of intensity here) times the smoke a fuel makes per
            // kilogram: by fuel, relative to grass, kSmokeShrub, kSmokeTimber,
            // kSmokeCrown (the fire science consult, 2026-11-16: grass 1,
            // shrub 5 to 10, conifer crown 10 to 20 per square metre burnt,
            // from fuel load times emission factor, Akagi et al. 2011).
            const float fuel =
                v.torching ? kSmokeCrown
                           : (v.model >= 4 && v.model <= 7 ? kSmokeShrub : (v.model >= 8 ? kSmokeTimber : 1.0f));
            const float src = kSmokeGrassK * v.strength * std::sqrt(std::max(v.intensityKwM, 1.0f)) * fuel;
            _smoke.src[k] += src;
            _smoke.woody[k] += src * (v.torching || v.model >= 4 ? 1.0f : 0.0f);
            _smoke.heat[k] += v.strength * v.flameM;
        }
        // The plants flaring (Draw's last frame): FlareSmoke, FlareHeat.
        for (const Flare& fl : _flares)
        {
            const int bx = SmokeField::Block(fl.p.x), bz = SmokeField::Block(fl.p.z);
            if (fl.strength <= 0.0f || !_smoke.In(bx, bz))
                continue;
            const int k = _smoke.Idx(bx, bz);
            const float woody = FlareShapeOf(fl.p.cls, fl.p.h).woody;
            const float src = FlareSmoke(fl, woody);
            _smoke.src[k] += src;
            _smoke.woody[k] += src * woody;
            _smoke.heat[k] += FlareHeat(fl, _grid->GetParams().cellM);
        }
        // Fresh burnt ground (the records Draw keeps): kAfterSmokeShare.
        for (const auto& [key, r] : _after)
        {
            const BurningView& v = r.v;
            const float since = static_cast<float>(_clock - r.caught) - 0.5f * v.crossSec - r.trDraw;
            const bool wood = v.model >= 4;
            const float fade = since > 0.0f ? std::exp(-since / (wood ? kAfterSmokeTimberSec : kAfterSmokeSec)) : 0.0f;
            const int bx = SmokeField::Block(v.x), bz = SmokeField::Block(v.z);
            if (fade < 0.01f || !_smoke.In(bx, bz))
                continue;
            const int k = _smoke.Idx(bx, bz);
            const float fuel = wood ? (v.model <= 7 ? kSmokeShrub : kSmokeTimber) : 1.0f;
            const float src = kAfterSmokeShare * kSmokeGrassK * std::sqrt(std::max(v.intensityKwM, 1.0f)) * fuel * fade;
            _smoke.src[k] += src;
            _smoke.woody[k] += src * (wood ? 0.3f : 0.0f);
        }
        // (physics step 14) the holdovers smouldering: a thread of white smoke
        // each, kHoldoverSmokeShare of their cell's flaming smoke (the p14 consult)
        for (const HoldoverView& h : _holdViews)
        {
            const int bx = SmokeField::Block(h.x), bz = SmokeField::Block(h.z);
            if (!_heat || h.quenched || !_smoke.In(bx, bz))
                continue;
            const int k = _smoke.Idx(bx, bz);
            const float fuel = h.model >= 4 ? (h.model <= 7 ? kSmokeShrub : kSmokeTimber) : kSmokeTimber;
            _smoke.src[k] += kHoldoverSmokeShare * kSmokeGrassK * std::sqrt(std::max(h.intensityKwM, 1.0f)) * fuel;
        }
        _smoke.Step(dt, wx * 0.8f, wz * 0.8f);
        float live = 0.0f;
        for (float d : _smoke.d)
            live += d;
        _smokeLive = live;
    }
    const auto t2 = Clock::now();
    _stats.msSmoke = std::chrono::duration<double, std::milli>(t2 - t1).count();

    Draw(dt, _views);
    if (GLOB_SCENE && GLOB_SCENE->GetCamera())
    {
        // (fire-objects) the object fires crackle and roar as cells of their
        // heat: a car's crackles, a truck's and a pool's roar, a jet roars
        const std::vector<BurningView>* sv = &_views;
        if (!_objectFires.empty())
        {
            _soundViews = _views;
            for (const ObjectFire& of : _objectFires)
            {
                if (of.flameM < 0.2f || of.heat <= 0.0f || of.shape == ObjectFireShape::Ball)
                    continue; // (a fireball's sound is the stock explosion's)
                BurningView v;
                v.x = of.x;
                v.z = of.z;
                v.y = of.groundY;
                v.strength = std::clamp(of.heat, 0.0f, 1.0f);
                v.intensityKwM = std::min(300.0f + 250.0f * of.heatMW, 6000.0f);
                v.model = 4;
                v.torching = of.shape == ObjectFireShape::Jet || of.heatMW > 50.0f;
                _soundViews.push_back(v);
            }
            sv = &_soundViews;
        }
        _sound.Update(dt, *sv, GLOB_SCENE->GetCamera()->Position());
        if (Voices())
            _voices.Update(_clock);
    }
    const auto t3 = Clock::now();
    _stats.msDraw = std::chrono::duration<double, std::milli>(t3 - t2).count();

    Gameplay(dt, wx, wz);
    UpdateBurnMap(dt);
    // (physics plan, Phase 0 step 4) the heat field and its receptors in shadow mode: logs only
    // (step 15: a client's is the server's: its receptors, catches and burns come in its records)
    if (_heat && !Replica())
        HeatShadowFrame(dt);
    if (_heatOverlay)
        HeatOverlayDraw();
    _stats.msPlay = MsSince(t3);
    _stats.msTotal = MsSince(t0);
    const double work = FireThreadWork() - work0;
    _stats.wallSum += _stats.msTotal;
    _stats.workSum += work;
    if (_stats.msTotal > _stats.msTotalMax)
    {
        _stats.worstWork = work;
        const double parts[10] = {_stats.msGrid,     _stats.msSmoke,     _stats.msDraw,       _stats.msPlay,
                                  _stats.msDrawLive, _stats.msDrawAfter, _stats.msDrawDebris, _stats.msSparks,
                                  _stats.msPlume,    _stats.msLights};
        std::copy(std::begin(parts), std::end(parts), std::begin(_stats.worst));
    }
    _stats.msTotalMax = std::max(_stats.msTotalMax, _stats.msTotal);
}

namespace
{
// ---- The flames' tunables (FireWorld::Draw) ----
// A fireline this weak (kW/m: low grass flames under about 0.6 m) creeps.
constexpr float kCreepBelowKwM = 120.0f;
// The flames' tempo is FireSpreadWorld.hpp's (FeatureRiseMps, LickHz): every
// tongue's visible features climb it at the speed of a free flame of its own
// full length (its flipbook's pulses come with it: the gas rises about 0.65 L
// a pulse, gen_flame_flipbook.py, so it licks at about 2.3 / sqrt(L) Hz), a
// grass or shrub tongue quickened by its midflame wind (LickWindFactor). Each
// tongue's length and rise are fixed for its life: the renderer plays its
// flipbook from the fire's clock, so a rate that drifted would race it.
// A torching column's tongues each keep their own length's tempo, never the
// column's (a small part with the big flame's speed through its own short
// length reads as frantic flicker: the consult), quickened by kTorchDraught
// for the column's draught (up to 1.3). The column puffs as a whole
// (ColumnPuffHz: about 0.6 Hz for a lone pine), the bulge climbing it at
// kBulgeLowK sqrt(z) m/s through its lower kPuffLowShare, then steady at
// kBulgeTopK sqrt(L) (half the centreline gas speed, McCaffrey 1979), so it
// takes about 2.5 s to run a 14 m column; as it passes, the tongues swell
// (kTorchBulge, below) and brighten by up to kPuffGlow (the big, slow puff
// dominating what the eye sees, the tongues' own licks a ripple on it).
constexpr float kTorchDraught = 1.2f;
constexpr float kBulgeLowK = 3.4f, kBulgeTopK = 2.15f, kPuffLowShare = 0.4f;
constexpr float kPuffGlow = 0.25f;
// (fix 6 follow-up) A volume tongue is not stretched by the puff: its length
// and width hold steady, and the puff is the bulge the renderer runs up it
// (FlameSheet::volumeBulge: a torch tongue widens by kTorchBulge of its width
// where the bulge is, a flare's by kFlareBulge), brighter where it swells.
constexpr float kTorchBulge = 0.16f, kFlareBulge = 0.08f;
// The bulge's time (s) to climb s metres of a torch column whose tempo length
// is Lnom: kBulgeLowK sqrt(z) through its lower kPuffLowShare, then steady.
// The drawn column (Draw) and its light (UpdateLights) both read it, so the
// light brightens as the bulge passes its point.
inline float TorchBulgeSec(float s, float Lnom)
{
    s = std::max(s, 0.0f);
    const float sLow = kPuffLowShare * Lnom;
    return s <= sLow ? 2.0f * std::sqrt(s) / kBulgeLowK
                     : 2.0f * std::sqrt(sLow) / kBulgeLowK + (s - sLow) / (kBulgeTopK * std::sqrt(Lnom));
}
// (fire-objects) An object fire's flame lean (rad): the tilt law
// (FlameTiltRad) in the wind at its mid height (a log profile from the 10 m
// wind, roughness kTorchWindZ0), at most kTorchTiltMax: a car's 4 m flames
// about 33 degrees in a 4.5 m/s wind and 50 in 12.5, a pool's 22 m about 24
// and 50 (the torches' law: one lean for every big flame).
inline float ObjectFlameTilt(float wind10, float flameM)
{
    const float L = std::max(flameM, 0.1f);
    const float z = std::max(0.5f * L, 0.2f);
    const float u = std::max(wind10, 0.0f) * std::log(z / kTorchWindZ0) / std::log(10.0f / kTorchWindZ0);
    return std::min(FlameTiltRad(std::max(u, 0.0f), L), kTorchTiltMax);
}
// (fire-objects) An object fire's flames: kObjMainPerM main tongues a metre
// of its footprint's half sizes (at least kObjMainMin, a box's kObjMainBox
// more, a pool's kObjMainPool more, at most kObjMainMax), kObjFillShare as
// many fill tongues low and fat round its base; the main tongues' tips drawn
// kObjConverge of the way in toward its leaning axis (the fill's
// kObjConvergeFill), its body necking kObjNeckShare of its flames up: one
// flame body with many tips, as a pool fire burns (the consult: a car's
// flames from every opening merging over it, a tanker's pool one wide column).
constexpr float kObjMainPerM = 2.6f, kObjMainBox = 4.0f, kObjMainPool = 6.0f, kObjFillShare = 1.0f;
constexpr int kObjMainMin = 4, kObjMainMax = 28, kObjFillMax = 22;
constexpr float kObjConverge = 0.55f, kObjConvergeFill = 0.25f, kObjNeckShare = 0.3f;
// (a tongue from the footprint's edge is kObjEdgeShort shorter than one from
// its middle; a pool's tongues converge kObjPoolConverge times more: its
// flame a cone, necking above its base)
constexpr float kObjEdgeShort = 0.4f, kObjPoolConverge = 1.4f;
// (the object fires' tongues may take kObjSheetReserve past the grass fire's
// tongue budget: Draw; kMaxSheets plus it, the torch columns' kMaxTorchSheets
// and the beds' kMaxBedSheets stay under the renderer's 32768)
constexpr int kObjSheetReserve = 1500;
// Its tongues: the main ones 0.7 to 1.15 of its flames' length, the fill 0.3
// to 0.55; their bodies kObjMainWiden and kObjFillWiden of their frame's
// width; a box's feet up to kObjFootUpM into its body. A face's tongues
// leave out kObjFaceOut of their length before they climb (their axis bent
// kObjFaceBend: out first, then up the wall). A jet's are kObjJetWide of their
// length across and climb kObjJetRise faster than a free flame's (driven gas).
constexpr float kObjMainWiden = 1.15f, kObjFillWiden = 1.5f, kObjFootUpM = 0.5f;
constexpr float kObjFaceOut = 0.55f, kObjFaceBend = 0.5f, kObjJetWide = 0.32f, kObjJetRise = 1.6f;
constexpr int kMaxCells = 1200;   // burning cells drawn at most, the strongest and nearest
constexpr int kMaxSheets = 18000; // tongues at most (the renderer draws at most 32768)
// (crown round) The torching crowns' columns' tongues at most, a budget of
// their own (32 a column: 128 full columns), so a crown run's columns never
// thin the surface fire's tongues nor wait on them; the nearest and
// strongest cells' first.
constexpr int kMaxTorchSheets = 4096;
// The burning bed's sheets at most, on top (the realism audit's fix 7: its own
// budget, so it never thins the tongues).
constexpr int kMaxBedSheets = 8000;
constexpr float kPieceM = 4.0f; // v4's flame pieces (MeasureV4)
// A tongue's full length varies about the model's by kTongueSpread either way
// (uniform: a standard deviation of 0.17 L, the consult's tip spread, so the
// top of a front is ragged, not a level row of tips; the realism audit's fix
// 7) and its width by kTongueWidthSpread (fixed for its life; the flipbook's
// pulses vary its tip from moment to moment by about 0.17 L more), and its
// lean's direction by up to kLeanJitterRad either side of the wind's (the
// gusts and eddies in a front): no two neighbours alike.
constexpr float kTongueSpread = 0.3f, kTongueWidthSpread = 0.25f, kLeanJitterRad = 0.17f;
// A front is many narrow tongues side by side (Finney et al. 2015: its peaks
// and troughs stand about 0.3 L apart; the consult). In each cell they stand
// on a grid fixed to the cell and turned to its front: kTongueSpacing of the
// cell's flame length apart along the front (at least kTongueSpacingMinM),
// in rows kRowSpacing of it apart through the flaming zone's depth (within
// kRowSpacingMinM..MaxM: rows at most about 1 m apart, so seen from above
// the bed between their feet is covered), each jittered by kGridJitter of
// its spacing, every other row shifted kRowStagger of a spacing along the
// front (so seen from straight downwind or upwind the rows behind fill the
// gaps between the tongues in front instead of lining up behind them: no
// picket fence; the realism audit's fix 7). A point flames as the front's
// flaming zone crosses it (SurfacePart: lit as the leading edge reaches it,
// its flame shortening as its fuel burns out), so the tongues light, burn and
// die with the front.
constexpr float kTongueSpacing = 0.3f, kTongueSpacingMinM = 0.18f, kRowStagger = 0.5f;
constexpr float kRowSpacing = 0.5f, kRowSpacingMinM = 0.25f, kRowSpacingMaxM = 1.0f;
constexpr float kGridJitter = 0.35f;
// (crown round 2: the picket fence the coordinator saw at 34 s) The level of
// detail keeps every other tongue along a row per level (LodKeep: by its
// index's trailing zeros), so with a fixed jitter of a spacing the tongues
// left far off (or near the camera with the budget's bias up) stood as
// evenly as fence posts. A tongue that outlives n levels is jittered by
// kGridJitter of 2^min(n, level) spacings instead (n at most
// kLodJitterLevels along a row, kLodJitterRows across them, the level the
// continuous one in use): the kept ones stay as irregular as the full set
// at every level, the full set near the camera is as before (its rows'
// stagger intact), a foot drifts only as slowly as the level itself (the
// camera's distance, the budget's bias at its rate), and one jittered past
// its row's chord is reflected back into it.
constexpr int kLodJitterLevels = 3, kLodJitterRows = 2;
// (The feet no longer wander along the front: the consult's seventh round
// corrected its second, the peaks' sideways motion is the upper flame's:
// FireSpreadWorld.hpp kSwayBand, kPeakSwing.)
// The R2 low-discrepancy sequence's steps (1/g and 1/g^2, g the plastic
// number): any first n points of it cover the square evenly.
constexpr float kR2X = 0.7548777f, kR2Z = 0.5698403f;
// Far off the tongues thin out: past the distance where a tongue spacing
// subtends kLodRad of the reference view (FireSpreadWorld.hpp
// FlameLodDistance: 1.5 of its pixels at 1920 across, so the kept tongues
// are never told apart), every other tongue (by its index along its row, and
// every other row) fades out per doubling of the distance, the rest
// kLodWiden times wider per level, at most kLodWidenMax, and every kept one
// carries the light of those dropped (SurfaceGrid::gain, FlameSheet::gain):
// a far front keeps its cover and its light without thousands of tiny
// tongues (the realism audit's C13: the old 0.004, with the fade through the
// heat, lost about six sevenths of a front's light by 1 km).
constexpr float kLodRad = 0.0015f;
constexpr float kLodWiden = 1.4f, kLodWidenMax = 3.0f;
// (crown round 3) A widened bed streak lies as floor(widen + kBedSplitRound)
// streaks side by side, at most kBedSplitMax (bedStreak).
constexpr float kBedSplitRound = 0.25f;
constexpr int kBedSplitMax = 3;
// (crown round 3) The fire's quality (FireWorld::SetQuality): its levels'
// lowered level of detail (low, medium, high), and the torch columns' share.
constexpr float kQualityBias[3] = {2.0f, 1.0f, 0.0f};
// (crown round 4) A torch column's tongues by quality (of its kTorchTongues +
// kTorchFill + kTorchShort): a stable subset, the same tongues every frame,
// balanced across the main, fill and short ones (TorchTongueRank), each at its
// own width: fewer tongues, never wider ones.
constexpr float kQualityTorchTongues[3] = {16.0f, 24.0f, 32.0f};
// Far off a column keeps half as many per level of detail (no fewer than
// kTorchTonguesMin), and when the columns in view would pass
// kTorchBudgetShare of kMaxTorchSheets each keeps its share of it, so every
// crown in view draws a column before any draws its full set.
constexpr float kTorchTonguesMin = 6.0f, kTorchBudgetShare = 0.9f;
// The debris left burning behind the front (flamelets, glow points, stems,
// litter) thins out from twice that (3 of the reference view's pixels): its
// pieces lie scattered, not in a front, and each kept one carries the dropped
// ones' light, so a burnt field at night stays a field of points at a fifth
// of the pieces (fix 08: at 2 km by night the CPU drew about 2500 debris
// points a frame at kLodRad).
constexpr float kDebrisLodRad = 2.0f * kLodRad;
// The tongue budget: past kBudgetHigh of kMaxSheets every cell's level of
// detail is lowered (kBudgetRate levels a second), under kBudgetLow raised
// again, so the budget is met before any cell is cut.
constexpr float kBudgetHigh = 0.85f, kBudgetLow = 0.6f, kBudgetRate = 1.5f, kBudgetBiasMax = 4.0f;
// (flicker2, LodHold) A whole level keeps a quarter of the tongues (LodKeep
// halves both a cell's rows and the tongues along them), so the level below
// draws up to kLodLevelGrowth times as many; a bias within kLodLevelEdge
// under a whole level counts as at it (its faded tongues are under the
// draw's least gain, 0.004, there).
constexpr float kLodLevelGrowth = 4.0f, kLodLevelEdge = 0.004f;
// The glow points on fresh burnt ground: tiny, low and dim (kGlowM tall,
// kGlowHeat of a flame's light): kSparklePerCell a cell for kSparkleSecMin
// to Max just behind the band (the stalk bases glowing: the consult's red
// sparkle), and where each flamelet or piece of wood has burnt out.
constexpr float kGlowM = 0.12f, kGlowHeat = 0.35f;
constexpr int kSparklePerCell = 24;
constexpr float kSparkleSecMin = 10.0f, kSparkleSecMax = 20.0f;
// The debris that burns on behind the front (the wildfire consult,
// 2026-11-17, sixth round; FireWorld::Draw): in grass the flamelets
// (FlameletLifeSec) and a long burner (a stick, a dead stem or thistle) in
// kLongShare of the cells, 0.3 to 0.8 m of flame for 2 to 10 min, glowing on
// to kLongGlowMaxSec; kShrubStems stems in a shrub cell (1 to 3 min); in
// conifer litter kTwigsMin..Max twigs and cones (1 to 3 min), kBranchesMin..
// Max branches (2 to 8 min) and a log or two in most cells (10 to 20 min),
// halved in hardwood litter, and the foot of a standing trunk in
// kTrunkBaseShare of the cells with a tree (1 to 5 min); a torched tree's
// bark and the debris at its foot burn on 1 to 5 min after its crown. Each
// flames as a tuft pinned to its fuel (FireSpreadWorld.hpp TuftTiltRad and
// the kTuft tunables). Drawn within FireSpreadWorld.hpp FlameLingerRangeM of
// the camera (a few hundred metres by day, the horizon at night: bright
// points then; fix 08), measured within kLingerNearM by time since the front
// (kLingerBinSec, give or take kLingerBinHalf).
constexpr float kLongShare = 0.3f, kLongGlowMaxSec = 1200.0f;
constexpr int kShrubStems = 8;
constexpr float kTwigsMin = 10.0f, kTwigsMax = 20.0f, kBranchesMin = 5.0f, kBranchesMax = 10.0f;
constexpr float kTrunkBaseShare = 0.4f;
constexpr float kLingerNearM = 150.0f;
constexpr int kLingerBins = 4;
constexpr float kLingerBinSec[kLingerBins] = {10.0f, 30.0f, 60.0f, 120.0f};
constexpr float kLingerBinHalf[kLingerBins] = {3.0f, 5.0f, 10.0f, 15.0f};
// A tongue's visible emissivity and absorptivity (Kirchhoff: a flame hides
// what is behind it as much as it glows) seen side on: 1 - exp(-k S), S its
// thickness (kTongueThick of its length, about its base's width) and k the
// visible absorption coefficient (1/m) by its fuel (the consult: grass 2 to
// 3, so one grass tongue is about half opaque at its core and a front builds
// its density by stacking tongues; shrubs 4 to 6; a crown or torch 5 to 8).
// The renderer raises it toward end on (the sight line through more flame).
constexpr float kTongueThick = 0.2f;
constexpr float kAbsorbGrass = 2.5f, kAbsorbLitter = 3.0f, kAbsorbShrub = 5.0f, kAbsorbCrown = 6.5f;
// A torching crown (kTorchCrownShare of the tree's height across): one column
// of merging tongues (the consult: the crown itself the brightest, densest
// part, the flame wrapping it, the column streaming from its downwind side).
// kTorchTongues of them stand in the crown (feet spread through its cone, the
// R2 sequence), each leaning with the column and reaching on toward its tip
// (kTorchReach of the way from its foot, give or take kTorchReachSpread);
// kTorchFill more, kTorchFillLen of the tree's height long, stand in the
// crown's lower two thirds and rise through it, leaning less, lit kTorchCrownK
// hotter (crown round 4: 120 K, was 60; the bright interior seen from inside
// the stand): the burning crown; kTorchShort more, short (kTorchShortLen of the
// column), escape sideways from the crown's edge. All fade in over
// kTorchFootFade of their length from a foot in the crown (not on the
// ground). The reach kTorchReach (give or take kTorchReachSpread) now sets
// only a main tongue's tempo length (its flipbook's rate, as before).
constexpr int kTorchTongues = 16, kTorchFill = 10, kTorchShort = 6;
static_assert(kTorchTongues + kTorchFill + kTorchShort == kTorchTongueCount, "TorchTongueRank's order");
constexpr float kTorchFootFade = 0.15f;
constexpr float kTorchCrownShare = 0.5f, kTorchReach = 0.85f, kTorchReachSpread = 0.3f;
constexpr float kTorchShortLen = 0.22f;
constexpr float kTorchFillLen = 0.45f, kTorchFillDraw = 1.2f, kTorchCrownK = 120.0f;
// (fix 6) The column's shape (FireSpreadWorld.hpp TorchColumnOf), its tongues
// drawn as volumes: the main tongues' tips stand between kTorchMainReachLo of
// the way from the tree's top to the column's tip and the tip itself (more
// toward it: the reach's share to kTorchMainReachPow), on the column's bent
// axis (TorchColumnOffset), kTorchMainSideLo to kTorchMainSideLo +
// kTorchMainSideSpan of its radius there off it, on their own side turned by
// up to half kTorchMainTurn either way, so the bundle converges raggedly;
// the fill tongues, kTorchFillDraw of their tempo's length, lean
// kTorchFillTilt of the column's lean; the
// short ones lean out from the crown's edge by kTorchShortOut against the
// column's lean. Their bodies are kTorchMainWiden, kTorchFillWiden and
// kTorchShortWiden of their frame's width (the main ones slimmer, so the
// column necks; the crown's fat), sooty to their tips (kTorchSoot). The
// column lights up the crown over kTorchClimb of its envelope, and its tip
// ratio eases toward the model's over kTorchTipEaseSec.
constexpr float kTorchMainReachLo = 0.15f, kTorchMainReachPow = 0.7f, kTorchMainTurn = 1.2f;
constexpr float kTorchMainSideLo = 0.2f, kTorchMainSideSpan = 0.6f;
constexpr float kTorchFillTilt = 0.6f, kTorchShortOut = 0.3f;
constexpr float kTorchMainWiden = 0.65f, kTorchFillWiden = 1.2f, kTorchShortWiden = 0.8f, kTorchSoot = 1.0f;
constexpr float kTorchClimb = 0.6f, kTorchTipEaseSec = 2.0f;
// (fire round 5) The owner's flat card look: a crown run's wall read as stacked
// flat cards with an even top. Each column is drawn from its own cell's hash
// (no clock, so saves and replays draw the same): its flame above the tree's
// top reaches kTorchTipSpread either way of the model's (a broken skyline of
// spires; the model's own tip ratio and its merge untouched, the drawn
// measure follows the drawing), its puff runs kTorchPuffSpread either way of its rate, and its tongues' feet
// take the R2 sequence turned by the cell (Cranley-Patterson: still evenly
// spread through the crown, but no longer tongue j at the same height and
// bearing in every tree, which stood the wall's tongues in rows). Each column
// burns kTorchCellTempK hotter or cooler, and each tongue kTorchTempSpreadK
// more either way, its tips up to kTorchSootSpread less sooty, so the wall
// parts into brighter and darker columns and its layers into bodies at their
// own depths (a tongue's spread alone averages out over the 32 of a column).
constexpr float kTorchTipSpread = 0.22f, kTorchPuffSpread = 0.25f;
constexpr float kTorchCellTempK = 40.0f, kTorchTempSpreadK = 45.0f, kTorchSootSpread = 0.35f;

// The flame measurements (StatsLine fl_*): grass (fuel models 1 to 3),
// shrubs (4 to 7), timber litter (8 to 13), torching crowns.
constexpr int kMeasureGrass = 0, kMeasureShrub = 1, kMeasureTimber = 2, kMeasureTorch = 3, kMeasureClasses = 4;
// A tongue counts as the strip's leading edge (where Byram's length is
// measured in the field) from this share of its length on.
constexpr float kMeasureLead = 0.85f;

float Hash01(std::uint32_t h)
{
    h ^= h >> 16;
    h *= 0x7feb352dU;
    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 16;
    return static_cast<float>(h & 0xffffffU) / 16777216.0f;
}
// A cell behind the camera claims kBehindShare of the budget it would in
// front, unless within kNearAnyWayM.
constexpr float kBehindShare = 0.2f, kNearAnyWayM = 25.0f;

// How much of the tongue at index i (along its row, or of a row) a level of
// detail lod keeps (0..1): the levels halve the tongues, the odd indices
// first, then those not a multiple of 4, and so on; each fades over its
// level, so none pops as the camera moves.
// How far (0..1) a band tongue is sunk now (kPeakSwing): every 2 to 5 s
// (its own period) it sinks for about a third of it, fading down and up
// again over 0.15 of it, out of step with its neighbours.
float PeakSink(std::uint32_t key, float t)
{
    const float period = 2.0f + 3.0f * Hash01(key * 2246822519U + 51U);
    const float s = std::fmod(t / period + Hash01(key * 3266489917U + 53U), 1.0f);
    auto ss = [](float e0, float e1, float x)
    {
        const float k = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return k * k * (3.0f - 2.0f * k);
    };
    return ss(0.0f, 0.15f, s) * (1.0f - ss(0.35f, 0.5f, s));
}
// A pulse (0..1) on for about duty of each period (its rise and fall 0.1 of
// it), its phase by the key: a flamelet's gusts and lulls.
float Pulse(std::uint32_t key, float t, float period, float duty)
{
    const float s = std::fmod(t / period + Hash01(key), 1.0f);
    auto ss = [](float e0, float e1, float x)
    {
        const float k = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return k * k * (3.0f - 2.0f * k);
    };
    return ss(0.0f, 0.1f, s) * (1.0f - ss(duty, duty + 0.1f, s));
}

int LodLevelOf(int i, int cap)
{
    if (i == 0)
        return cap;
    int level = 0;
    for (unsigned u = static_cast<unsigned>(i < 0 ? -i : i); (u & 1U) == 0 && level < cap; u >>= 1)
        ++level;
    return level;
}

float LodKeep(int i, float lod)
{
    if (lod <= 0.0f)
        return 1.0f;
    int level = 0;
    for (unsigned u = static_cast<unsigned>(i < 0 ? -i : i); u != 0 && (u & 1U) == 0 && level < 16; u >>= 1)
        ++level;
    if (i == 0)
        level = 16;
    return std::clamp(static_cast<float>(level) + 1.0f - lod, 0.0f, 1.0f);
}

// ---- Flames at range (fix 08): the light-keeping level of detail ----
// The keep of `count` tongues at indices first.. at a level of detail, summed.
float LodSumKeep(int first, int count, float lod)
{
    float sum = 0.0f;
    for (int i = first; i < first + count; ++i)
        sum += LodKeep(i, lod);
    return sum;
}
// A set of `count` like flames (a torch's or a flare's tongues, a kind of a
// cell's debris) at its level of detail: lod, and the gain each kept one
// carries (with its own keep) so the set's light stays that of all of them,
// over `widen` (a kept tongue drawn that much wider already brings that much
// more light).
struct LodSet
{
    float lod = 0.0f, gain = 1.0f;
};
// The last frame's draw ranges (m), for the stats line (far=...;frange=).
float s_drawRangeM = 0.0f, s_lingerRangeM = 0.0f;
LodSet FlameLodSet(int count, float lod, float widen = 1.0f)
{
    LodSet s;
    s.lod = lod;
    const float sum = LodSumKeep(0, count, lod);
    s.gain = sum > 1e-3f ? static_cast<float>(count) / (sum * std::max(widen, 1e-3f)) : 1.0f;
    return s;
}

// The kind of flame a tongue shows: by the fuel and the fire's intensity
// there, with a random mix (r, 0..1, fixed for the tongue) so no two patches
// of fire look alike. Fixed for the tongue's life (a change of style would
// swap its flipbook at once): a catching or dying tongue is short and dim
// instead. Fuel models are Anderson's 13: 1 to 3 grass, 4 to 7 shrub, 8 to
// 13 timber litter and slash.
FlameStyle PickStyle(const BurningView& v, float r)
{
    if (v.intensityKwM < kCreepBelowKwM && !v.torching) // a flank or a backing fire
        return r < 0.7f ? FlameStyle::Creep : FlameStyle::Front;
    if (v.torching)
        return r < 0.6f ? FlameStyle::Bushy : FlameStyle::Tongues;
    if (v.model >= 4 && v.model <= 7)
        return r < 0.5f ? FlameStyle::Bushy : (r < 0.8f ? FlameStyle::Tongues : FlameStyle::Front);
    if (v.model >= 8)
        return r < 0.5f ? FlameStyle::Creep : (r < 0.8f ? FlameStyle::Front : FlameStyle::Tongues);
    return r < 0.45f ? FlameStyle::Front : (r < 0.75f ? FlameStyle::Tongues : FlameStyle::Creep);
}
} // namespace

void FireWorld::Draw(float dt, const std::vector<BurningView>& views)
{
    if (!GLOB_SCENE || !GLOB_SCENE->GetCamera() || !GLOB_WORLD)
        return;
    const Vector3 cam = GLOB_SCENE->GetCamera()->Position();
    float wx = 0.0f, wz = 0.0f;
    Wind(wx, wz);

    // Flames at range (fix 08): how far they are drawn (by day the strongest
    // to a few km, the debris behind the front a few hundred metres; at night
    // all of it to the camera's far clip, the horizon), each faded out over
    // the last part of its range, and the zoom their level of detail is
    // worked at (FlameLodDistance).
    const float night = GLOB_SCENE->MainLight() ? std::clamp(GLOB_SCENE->MainLight()->NightEffect(), 0.0f, 1.0f) : 0.0f;
    const float clipFar = GLOB_SCENE->GetCamera()->ClipFar();
    const float camLeft = GLOB_SCENE->GetCamera()->Left();
    const float drawRangeM = FlameDrawRangeM(night, clipFar);
    const float lingerRangeM = FlameLingerRangeM(night, clipFar);
    s_drawRangeM = drawRangeM;
    s_lingerRangeM = lingerRangeM;

    // Flames: the renderer draws them (GetFlames) as flame tongues, many
    // narrow ones along each burning front (a grid of points per cell that
    // flame as the front's flaming zone crosses them), a torching crown as one
    // column of merging tongues; the strongest and nearest cells first, as
    // many as kMaxSheets tongues allow.
    _pick.clear();
    for (int i = 0; i < static_cast<int>(views.size()); ++i)
    {
        const BurningView& v = views[i];
        const float dx = v.x - cam.X(), dz = v.z - cam.Z();
        if (dx * dx + dz * dz > drawRangeM * drawRangeM || v.strength <= 0.0f)
            continue;
        _pick.push_back(i);
    }
    // A cell's claim on the budget: its flames over its distance, and less
    // behind the camera (smoothly by the bearing, so a turning camera never
    // pops a cell; a cell within kNearAnyWayM counts whatever its bearing).
    const Vector3 camDir = GLOB_SCENE->GetCamera()->Direction();
    const float cdl = std::sqrt(camDir.X() * camDir.X() + camDir.Z() * camDir.Z());
    const float cdx = cdl > 1e-3f ? camDir.X() / cdl : 0.0f, cdz = cdl > 1e-3f ? camDir.Z() / cdl : 0.0f;
    auto score = [&](int i)
    {
        const BurningView& v = views[i];
        const float dx = v.x - cam.X(), dz = v.z - cam.Z();
        const float d = std::sqrt(dx * dx + dz * dz);
        const float c = d > 1e-3f ? (dx * cdx + dz * cdz) / d : 1.0f;
        const float t = std::clamp((c + 0.3f) / 0.6f, 0.0f, 1.0f);
        const float facing = std::max(kBehindShare + (1.0f - kBehindShare) * t * t * (3.0f - 2.0f * t),
                                      std::clamp(1.0f - d / kNearAnyWayM, 0.0f, 1.0f));
        return facing * v.strength * std::max(0.3f, v.flameM) / (1.0f + d / 150.0f);
    };
    _pickScore.resize(views.size());
    for (int i : _pick)
        _pickScore[i] = score(i);
    std::sort(_pick.begin(), _pick.end(), [&](int a, int b) { return _pickScore[a] > _pickScore[b]; });
    if (static_cast<int>(_pick.size()) > kMaxCells)
        _pick.resize(kMaxCells);

    // Every flame's shape comes from the fire model, nothing is scaled for
    // looks: a tongue's length is the cell's Byram length at its point of the
    // flaming zone (SurfacePart: the tallest at the leading edge, shorter
    // behind as the fuel there burns out), it tilts downwind by the flame
    // Froude number in the cell's own midflame wind (FlameTiltRad; the fuel
    // model's wind adjustment factor, 0.15 under a closed canopy), so its
    // height is L cos(tilt) and its top leans L sin(tilt) downwind. A
    // torching crown's flame (TorchFlameM: TorchRatio x the tree's height)
    // stands on its tree, tilted by the 10 m wind. The renderer draws each
    // tongue's tip at exactly its length (the flipbook's measured tip share
    // per style, EngineGL33_FireFlames.cpp kFlipFlameShare).
    const float wind10 = std::sqrt(wx * wx + wz * wz);
    const float wdx = wind10 > 0.01f ? wx / wind10 : 0.0f, wdz = wind10 > 0.01f ? wz / wind10 : 1.0f;
    const float cellM = _grid->GetParams().cellM;
    const bool standOn = _grid->GetParams().stand;
    auto cellKey = [&](const BurningView& v)
    {
        return static_cast<std::uint32_t>(static_cast<int>(std::floor(v.x / cellM)) * 73856093) ^
               static_cast<std::uint32_t>(static_cast<int>(std::floor(v.z / cellM)) * 19349663);
    };
    // The class a flame counts under in the measurements (StatsLine), and its
    // fuel's visible absorption coefficient.
    auto classOf = [](const BurningView& v)
    { return v.model >= 4 && v.model <= 7 ? kMeasureShrub : (v.model >= 8 ? kMeasureTimber : kMeasureGrass); };
    auto absorbOf = [](int cls)
    { return cls == kMeasureShrub ? kAbsorbShrub : (cls == kMeasureTimber ? kAbsorbLitter : kAbsorbGrass); };
    auto emissivity = [](float k, float pathM) { return 1.0f - std::exp(-k * std::max(pathM, 0.0f)); };

    const float t = static_cast<float>(std::fmod(_clock, 3600.0));
    _sheets.clear();
    // One tongue: its foot at (fx, fy, fz), L long, tilted downwind (its lean
    // turned by up to kLeanJitterRad from the wind, by its key), its ribbon
    // width wide (give or take kTongueWidthSpread); lengthRef its full length
    // and riseMps its features' climb (both fixed for its life: its flipbook's
    // playback); its foot fading in over baseFade (0: the renderer's, from the
    // ground). False once the budget is full. Its level of detail's gain
    // (FlameSheet::gain) is pushGain, set just before the call and back to 1
    // after it (fix 08), so a push that does not set it draws as before.
    float pushGain = 1.0f;
    // (crown round 3) and its widening (FlameSheet::spread), set just before
    // the call the same way
    float pushSpread = 1.0f;
    // (fire-objects: the object fires' tongues may use kObjSheetReserve past the budget)
    int sheetCap = kMaxSheets;
    // (crown round) torchPush: the torch columns' tongues, counted in
    // torchSheets against kMaxTorchSheets (every other cap counts the rest)
    bool torchPush = false;
    int torchSheets = 0;
    auto push = [&](float fx, float fz, float fy, float L, float tilt, float width, float heat, float emis,
                    std::uint32_t key, FlameStyle style, float bend, float lengthRef, float riseMps, float tempK,
                    float baseFade, float swayAmp = 0.0f, float swayHz = 0.0f)
    {
        const float gain = pushGain;
        pushGain = 1.0f;
        const float spread = pushSpread;
        pushSpread = 1.0f;
        if (torchPush ? torchSheets >= kMaxTorchSheets : static_cast<int>(_sheets.size()) - torchSheets >= sheetCap)
            return false;
        if (torchPush)
            torchSheets++;
        FlameSheet f;
        f.gain = gain;
        f.spread = std::max(spread, 1.0f);
        f.x = fx;
        f.y = fy;
        f.z = fz;
        const float sl = std::sin(tilt), cl = std::cos(tilt);
        const float turn = kLeanJitterRad * (2.0f * Hash01(key * 747796405U + 11U) - 1.0f);
        const float ldx = wdx * std::cos(turn) - wdz * std::sin(turn),
                    ldz = wdx * std::sin(turn) + wdz * std::cos(turn);
        // the tip swings across the lean by swayAmp of the tongue's length
        // now (its foot stays: the renderer bends the axis)
        const float sway =
            swayAmp > 0.0f ? swayAmp * L * std::sin(6.2831853f * (swayHz * t + Hash01(key * 1597334677U + 7U))) : 0.0f;
        f.height = L * cl;
        f.leanX = ldx * L * sl - ldz * sway;
        f.leanZ = ldz * L * sl + ldx * sway;
        f.width = width * (1.0f - kTongueWidthSpread + 2.0f * kTongueWidthSpread * Hash01(key * 2891336453U + 29U));
        f.baseFade = baseFade;
        f.heat = std::min(1.0f, heat);
        f.emissivity = emis;
        f.seed = Hash01(key * 3266489917U + 3U);
        f.lengthRef = std::max(lengthRef, 0.05f);
        f.rise = riseMps;
        f.style = style;
        f.bend = bend;
        f.tempOffsetK = tempK;
        _sheets.push_back(f);
        if (_footOn)
            _foot.Add(_footCls, key, fx, fy, fz, dt);
        return true;
    };

    // ---- The burning bed (the realism audit's fix 7) ----
    // One bed sheet (FlameStyle::Bed): a straight ribbon lying on the ground
    // from its foot (fx, fy, fz: already lifted) along (ax, ay, az), width
    // wide, its light tempK off the bed's; into its own list (kMaxBedSheets),
    // drawn before the tongues so they stand on it. False once that is full.
    _beds.clear();
    // (fix 08: its level of detail's gain is bedGain, set just before the
    // call and back to 1 after it, as push's pushGain)
    float bedGain = 1.0f;
    auto pushBed = [&](float fx, float fy, float fz, float ax, float ay, float az, float width, float heat, float emis,
                       std::uint32_t key, float tempK, int footCls, float groundY)
    {
        const float gain = bedGain;
        bedGain = 1.0f;
        if (static_cast<int>(_beds.size()) >= kMaxBedSheets)
            return false;
        if (heat <= 0.004f)
            return true;
        FlameSheet f;
        f.gain = gain;
        f.x = fx;
        f.y = fy;
        f.z = fz;
        f.height = ay;
        f.leanX = ax;
        f.leanZ = az;
        f.width = width;
        f.heat = std::min(1.0f, heat);
        f.emissivity = emis;
        f.seed = Hash01(key * 3266489917U + 3U);
        f.lengthRef = std::max(std::sqrt(ax * ax + ay * ay + az * az), 0.05f);
        f.rise = 0.0f;
        f.bend = 1.0f; // (straight)
        f.baseFade = 0.0f;
        f.tempOffsetK = tempK;
        f.style = FlameStyle::Bed;
        _beds.push_back(f);
        if (_footOn)
            _foot.Add(footCls, key, fx, groundY, fz, dt); // (its foot on the ground: the lift is the ribbon's)
        return true;
    };

    // The burnt cells' records (_after): each live cell's last view, kept
    // after it burns out so its drawn band, tail and debris burn on.
    ++_drawFrame;
    for (const BurningView& v : views)
    {
        if (v.model == 0)
            continue;
        Afterburn& r = _after[PlantCellKey(v.x, v.z, cellM)];
        if (r.frame == 0)
        {
            r.gridX = wdx;
            r.gridZ = wdz;
        }
        r.v = v;
        r.caught = _clock - v.age;
        r.frame = _drawFrame;
        r.trDraw = BandResidenceSec(DrawResidenceSec(v.model, v.residenceSec), v.rateMps, v.flameMaxM);
        if (v.torching)
            r.torchEndAt = _clock - v.torchAge + kTorchDelaySec + (v.torchSec > 0.0f ? v.torchSec : kTorchSec);
    }
    auto lingerBin = [](float a)
    {
        for (int k = 0; k < kLingerBins; ++k)
            if (std::fabs(a - kLingerBinSec[k]) <= kLingerBinHalf[k])
                return k;
        return -1;
    };

    int cellsDrawn = 0;
    _stats.sheetCut = 0;
    _stats.tail = _stats.debris = _stats.glows = _stats.afterCells = 0;
    // A bed streak at a band tongue's foot (the realism audit's fix 7):
    // lying downwind from it along the tongue's own lean, as long as its full
    // flame leans, kBedWidthShare of it wide (at least kBedCoverK of the
    // tongue spacing, so streaks overlap), its heat across the band BedHeat
    // (brightest at the front, gone over the back third), cooler toward the
    // back. False once the beds' budget is full.
    // (fix 08: lodGain the band tongue's level of detail's gain, its keep with
    // the dropped streaks' light, as FlameSheet::gain)
    auto bedStreak = [&](const BurningView& v, const SurfaceTongue& s, const SurfaceGrid& g, float midflame,
                         float absorb, float trDraw, float lodGain)
    {
        const float x = s.age / std::max(trDraw, 0.1f);
        // (fire round 5: floored as x's, so a zero drawn residence never divides by 0)
        const float in = std::clamp(s.age / std::max(std::min(kLingerAttachSec, 0.3f * trDraw), 0.03f), 0.0f, 1.0f);
        const float heat = BedHeat(x) * in * in * (3.0f - 2.0f * in);
        if (heat <= 0.004f || lodGain <= 0.004f)
            return true;
        bedGain = lodGain;
        const float Lb = s.lmax;
        const float len = std::clamp(Lb * std::sin(FlameTiltRad(midflame, Lb)), kBedLenMinM, kBedLenMaxM) *
                          (0.75f + 0.5f * Hash01(s.key + 22U));
        const float w0 = std::max({kBedWidthShare * Lb, kBedCoverK * g.b, kBedWidthMinM});
        const float w = w0 * g.widen;
        const float turn = kLeanJitterRad * (2.0f * Hash01(s.key * 747796405U + 11U) - 1.0f);
        const float ddx = wdx * std::cos(turn) - wdz * std::sin(turn),
                    ddz = wdx * std::sin(turn) + wdz * std::cos(turn);
        const float fx = v.x + s.ox, fz = v.z + s.oz;
        const float fy = GLandscape ? GLandscape->SurfaceY(fx, fz) : v.y;
        const float ty = GLandscape ? GLandscape->SurfaceY(fx + ddx * len, fz + ddz * len) : fy;
        // (crown round 3) widened by the level of detail, it lies as up to
        // kBedSplitMax streaks side by side across its lean, each its own
        // width and key, each with the same gain (together the widened
        // streak's area and light), not one streak stretched into a smooth
        // round blob (the quality sheet's low and medium columns)
        const int n = std::clamp(static_cast<int>(std::floor(g.widen + kBedSplitRound)), 1, kBedSplitMax);
        const float wk = w / static_cast<float>(n);
        const float gainK = bedGain;
        bool ok = true;
        for (int k = 0; k < n && ok; ++k)
        {
            const float off = (static_cast<float>(k) - 0.5f * static_cast<float>(n - 1)) * wk;
            const float bx = fx - ddz * off, bz = fz + ddx * off;
            const float by = GLandscape && n > 1 ? GLandscape->SurfaceY(bx, bz) : fy;
            const float lk = len * (n > 1 ? 0.85f + 0.3f * Hash01(s.key * 97U + static_cast<std::uint32_t>(k)) : 1.0f);
            bedGain = gainK;
            // (its optical path: the flaming zone's depth seen side on, at least its own width)
            ok = pushBed(bx, by + kBedLift * w0, bz, ddx * lk, ty - fy, ddz * lk, wk, heat,
                         emissivity(absorb, std::max(wk, std::min(v.rateMps * trDraw, kBedPathMaxM))),
                         s.key * 2246822519U + 23U + static_cast<std::uint32_t>(k) * 7919U, -kBedBackCoolK * x,
                         kFootBed, by);
        }
        return ok;
    };
    // One cell's surface flames, live (in views) or burnt out (its record,
    // drawn on while its band or tail lasts): its grid of points, each
    // flaming from when the front reaches it through the drawn band and its
    // tail (LingerFlame, trDraw the drawn residence). A live cell's band
    // tongues are measured against the model (the tail has no model flame).
    auto surface = [&](const BurningView& v, float trDraw, float gridX, float gridZ, bool live)
    {
        const float dx = v.x - cam.X(), dz = v.z - cam.Z();
        const float dist = std::sqrt(dx * dx + dz * dz);
        const bool measured = dist < kLingerNearM;
        const std::uint32_t cell = cellKey(v);
        const float waf = v.sheltered ? 0.15f : Model(v.model).waf;
        const float midflame = waf * wind10;
        const float windRise = LickWindFactor(midflame); // a wind quickens the tongues' licks a little
        const int cls = classOf(v);
        const float absorb = absorbOf(cls);
        // (the level of detail at the zoom's distance; its kept tongues carry
        // the dropped ones' light, faded out at the edge of the range)
        const SurfaceGrid g = CellSurfaceTongues(v, trDraw, cellM, cell, gridX, gridZ, FlameLodDistance(dist, camLeft),
                                                 _lodBias + QualityBias(), _tongues);
        // (buildings builder) no flame foot inside a building's footprint and apron
        if (!_bld.empty() && BuildingsNear(v.x, v.z))
            _tongues.erase(std::remove_if(_tongues.begin(), _tongues.end(), [&](const SurfaceTongue& s)
                                          { return BuildingAt(v.x + s.ox, v.z + s.oz, kBuildingApronM) >= 0; }),
                           _tongues.end());
        const float cellGain = g.gain * FlameRangeFade(dist, drawRangeM);
        int counted = 0;
        for (const SurfaceTongue& s : _tongues)
        {
            const bool band = s.age < trDraw;
            // a band tongue sinks now and then (the peaks change place by
            // dying and being born); the tail's only shrink where they stand
            const float L = s.lmax * s.flame.length * (band ? 1.0f - kPeakSwing * PeakSink(s.key, t) : 1.0f);
            const float heat = s.flame.heat;
            const float lodGain = s.keep * cellGain;
            // the burning bed under the band (the realism audit's fix 7), with
            // the tongue's level of detail's gain (fix 08)
            if (band && Hash01(s.key + 21U) < kBedShare)
                bedStreak(v, s, g, midflame, absorb, trDraw, lodGain);
            if (heat <= 0.004f || lodGain <= 0.004f || L < 0.04f)
                continue;
            const float fx = v.x + s.ox, fz = v.z + s.oz;
            const float fy = GLandscape ? GLandscape->SurfaceY(fx, fz) : v.y;
            const FlameStyle style = PickStyle(v, Hash01(s.key + 5U));
            // a small tail tongue is a tuft: wider, its lean capped
            const float tuft = band ? 0.0f : TuftShare(L);
            const float width =
                FlameFrameWidth(static_cast<int>(style), L) * g.widen * (1.0f + (kTuftWiden - 1.0f) * tuft);
            const float tilt = band ? FlameTiltRad(midflame, L) : std::min(FlameTiltRad(midflame, L), kTuftTiltMax);
            const float q = Hash01(s.key + 8U);
            const float swayAmp =
                band ? kSwayBand + (kSwayBandMax - kSwayBand) * q : kSwayTail + (kSwayTailMax - kSwayTail) * q;
            const float swayHz = band ? 1.0f / SwayPeriodSec(s.lmax) : 1.0f / (0.5f + 0.5f * Hash01(s.key + 9U));
            _footCls = band ? kFootBand : kFootTail;
            pushGain = lodGain;
            pushSpread = g.widen;
            if (!push(fx, fz, fy, L, tilt, width, heat * (0.8f + 0.2f * Hash01(s.key + 6U)),
                      emissivity(absorb, kTongueThick * L), s.key, style, 0.0f, s.lmax,
                      FeatureRiseMps(s.lmax) * windRise, 0.0f, 0.0f, swayAmp, swayHz))
                return;
            if (!band)
                _stats.tail++;
            if (measured)
            {
                const int bin = lingerBin(s.age);
                if (bin >= 0)
                {
                    _lgPts[bin] += 1.0;
                    _lgFlame[bin] += g.a * g.b; // the ground the tongue stands for
                }
            }
            if (live && band)
            {
                Measure(cls, L, L, L * std::cos(tilt), tilt, s.flame.length, cls == kMeasureShrub ? v.shrubH : 0.0f);
                if (counted < 12)
                    MeasureV4(v, cell, counted, s.ox, s.oz, cellM, wind10);
                ++counted;
            }
        }
    };
    // (crown round 4) the torch columns in view share kMaxTorchSheets before any is drawn (TorchTongueCount)
    int torchCells = 0;
    for (int i : _pick)
        torchCells += views[static_cast<std::size_t>(i)].torchM > 0.05f ? 1 : 0;
    const float torchShare =
        torchCells > 0 ? kTorchBudgetShare * static_cast<float>(kMaxTorchSheets) / static_cast<float>(torchCells)
                       : static_cast<float>(kTorchTongues + kTorchFill + kTorchShort);
    const auto tLive = Clock::now();
    for (std::size_t n = 0; n < _pick.size(); ++n)
    {
        // (crown round) past the tongues' budget a cell's surface is cut,
        // its torching crown's column still drawn (its own budget)
        const bool full = static_cast<int>(_sheets.size()) - torchSheets >= kMaxSheets;
        const BurningView& v = views[_pick[n]];
        if (full)
        {
            _stats.sheetCut++;
            if (v.torchM <= 0.05f || torchSheets >= kMaxTorchSheets)
                continue;
        }
        else
            ++cellsDrawn;
        const float dx = v.x - cam.X(), dz = v.z - cam.Z();
        const float dist = std::sqrt(dx * dx + dz * dz);
        const std::uint32_t cell = cellKey(v);
        const auto rit = _after.find(PlantCellKey(v.x, v.z, cellM));
        if (!full)
            surface(v, BandResidenceSec(DrawResidenceSec(v.model, v.residenceSec), v.rateMps, v.flameMaxM),
                    rit != _after.end() ? rit->second.gridX : wdx, rit != _after.end() ? rit->second.gridZ : wdz, true);
        // A torching crown: one column of merging tongues (the consult),
        // drawn as volumes (fix 6: TorchColumnOf, the kTorch tunables). Their
        // feet stand through the crown's cone (fixed for their life); each
        // main tongue reaches for a point in the column's upper part on its
        // own side of the axis, inside the column's radius there, so the
        // bundle wraps the crown, necks above its top and tapers to the tip
        // TorchRatio tree heights above the ground (not a flag of parallel
        // streaks); the fill tongues rise through the crown, leaning less;
        // the short ones escape sideways from its edge. The column lights up
        // the crown from its foot (kTorchClimb) and dies back from its top;
        // the whole column puffs (a bulge climbing it), each tongue flickering
        // on its own flipbook at its own full length's tempo (Lown: fixed, as
        // before).
        if (v.torchM > 0.05f)
        {
            const float tx = v.x + v.treeOX, tz = v.z + v.treeOZ;
            const float H = std::max(v.treeH, 1.0f);
            const float crown = kTorchCrownShare * H;
            const float env = v.torchM / std::max(v.torchMaxM, 0.01f);
            // the tip in tree heights (the model's TorchRatio of the trees
            // torching round it now), eased: a neighbour joining grows it
            float tipRatio = (v.torchMaxM + kTorchFootShare * H) / H;
            if (rit != _after.end())
            {
                float& eased = rit->second.torchTip;
                eased =
                    eased <= 0.0f ? tipRatio : eased + (tipRatio - eased) * (1.0f - std::exp(-dt / kTorchTipEaseSec));
                tipRatio = eased;
            }
            // (Params::stand) a closed stand's crown merged with its
            // neighbours': its flame over the whole cell's canopy, one wall
            // with theirs (TorchMerge, TorchCrownW); its tongues as many,
            // each wider by the root of the widening, so the wider body
            // stays as dense; (crown round 3) a cell an active crown run
            // caught (BurningView::crownRun) wholly merged: the run's wall
            const float merge = v.crownRun ? 1.0f : (standOn && v.sheltered ? TorchMerge(tipRatio) : 0.0f);
            const float crownW = TorchCrownW(H, merge, cellM);
            // (fire round 5) its own reach above the tree's top, drawn only (kTorchTipSpread)
            const float tipK = 1.0f + kTorchTipSpread * (2.0f * Hash01(cell * 2654435761U + 41U) - 1.0f);
            const float drawTip = 1.0f + std::max(tipRatio - 1.0f, 0.0f) * tipK;
            const TorchColumn col = TorchColumnOf(H, crownW, drawTip, wind10, merge);
            const float tilt = col.tilt;
            const float sl = std::sin(tilt), cl = std::cos(tilt);
            const float g0 = GLandscape ? GLandscape->SurfaceY(tx, tz) : v.y;
            const float baseY = g0 + kTorchFootShare * H;
            // the column's full length along its lean, from the crown's foot
            const float Lcol = (col.tipM - col.crownBaseM) / cl;
            // The tempo's lengths are the lone tree's full flame (fixed by the
            // tree: they never drift as the torch grows and dies or its
            // neighbours join it, which would race the tongues' flipbooks).
            const float Lnom = std::max(0.5f, (kTorchRatio - kTorchFootShare) * H);
            // (fire round 5: each column's own rate, kTorchPuffSpread either way)
            const float puffHz = ColumnPuffHz(crown, Lnom) *
                                 (1.0f + kTorchPuffSpread * (2.0f * Hash01(cell * 2166136261U + 29U) - 1.0f));
            const float puffPhase = 6.2831853f * Hash01(cell * 2166136261U + 23U);
            // The bulge's time to climb s metres of the column: 3.4 sqrt(z)
            // through its lower part, then steady.
            auto bulgeSec = [&](float s) { return TorchBulgeSec(s, Lnom); };
            // (crown round: their own budget, so only their own distance's
            // level of detail, not the tongues' lowered one, _lodBias)
            const float lodD = std::log2(std::max(1.0f, FlameLodDistance(dist, camLeft) * kLodRad / (0.15f * crown)));
            // (crown round 4) the quality's and the distance's tongue count, within the frame's share
            // (TorchTongueCount); the kept tongues carry the dropped ones' light (fix 08), none is widened
            const float torchN = TorchTongueCount(kQualityTorchTongues[std::clamp(_quality, 0, 2)], lodD, torchShare);
            const float torchGain = static_cast<float>(kTorchTongues + kTorchFill + kTorchShort) / torchN;
            const float torchFade = FlameRangeFade(dist, drawRangeM);
            float topMax = 0.0f, drawnMax = 0.0f;
            // (fire round 5) the cell's turn of the feet's R2 sequence
            const float rotA = Hash01(cell * 2246822519U + 43U), rotB = Hash01(cell * 3266489917U + 47U);
            const float cellTempK = kTorchCellTempK * (2.0f * Hash01(cell * 2654435761U + 53U) - 1.0f);
            for (int j = 0; j < kTorchTongues + kTorchFill + kTorchShort; ++j)
            {
                const float keep = TorchTongueKeep(j, torchN);
                if (keep <= 0.0f)
                    continue;
                const std::uint32_t key = cell * 15485863U + static_cast<std::uint32_t>(j) * 32452843U + 977U;
                const bool fill = j >= kTorchTongues && j < kTorchTongues + kTorchFill;
                const bool shortOne = j >= kTorchTongues + kTorchFill;
                const float qa = std::fmod(0.5f + kR2X * static_cast<float>(j) + rotA, 1.0f);
                const float qb = std::fmod(0.5f + kR2Z * static_cast<float>(j) + rotB, 1.0f);
                // its foot: up the crown (0 its foot, 1 its top), within the
                // cone's radius there (a short one at the cone's edge)
                const float up = shortOne ? 0.2f + 0.7f * qa : (fill ? 0.65f * qa : 0.9f * qa);
                const float coneR = 0.5f * crownW * (1.0f - 0.75f * up);
                const float rr = coneR * (shortOne ? 0.85f + 0.15f * Hash01(key) : std::sqrt(Hash01(key)));
                const float ang = 6.2831853f * qb;
                const float rx = std::cos(ang), rz = std::sin(ang);
                const float fx = tx + rx * rr, fz = tz + rz * rr;
                const float fy = baseY + up * (1.0f - kTorchFootShare) * H;
                // how far up the column its foot is (along the leaning axis)
                const float s = (fy - baseY) * cl + ((fx - tx) * wdx + (fz - tz) * wdz) * sl;
                // the bulge climbing the column
                // (the puff: a bulge climbing the tongue, at this phase at its foot now)
                const float puffTurns = puffHz * (t - bulgeSec(s)) + puffPhase / 6.2831853f;
                // the crown lights from its foot up and dies back from its top
                const float envJ = std::clamp(env * (1.0f + kTorchClimb) - kTorchClimb * up, 0.0f, 1.0f);
                if (envJ <= 0.0f)
                    continue;
                // (no puff in its length or width: a steady body)
                const float stretch = envJ;
                // its full reach from its foot, then grown to now
                float cx = 0.0f, cy = 0.0f, cz = 0.0f;
                if (shortOne)
                {
                    // out from the crown's edge, leaning with the column
                    const float Ls = kTorchShortLen * Lcol * (0.7f + 0.6f * Hash01(key + 1U));
                    const float dx = kTorchShortOut * rx + wdx * sl, dy = cl, dz = kTorchShortOut * rz + wdz * sl;
                    const float dl = std::sqrt(dx * dx + dy * dy + dz * dz);
                    cx = dx / dl * Ls;
                    cy = dy / dl * Ls;
                    cz = dz / dl * Ls;
                }
                else if (fill)
                {
                    // up through the crown, leaning less than the column
                    const float Lf = kTorchFillDraw * kTorchFillLen * H * (0.7f + 0.6f * Hash01(key + 1U));
                    const float ft = kTorchFillTilt * tilt;
                    cx = wdx * std::sin(ft) * Lf;
                    cy = std::cos(ft) * Lf;
                    cz = wdz * std::sin(ft) * Lf;
                }
                else
                {
                    // into the column's upper part on its own side: the neck
                    // and the taper (most reach near the tip)
                    const float reach =
                        kTorchMainReachLo + (1.0f - kTorchMainReachLo) * std::pow(Hash01(key + 1U), kTorchMainReachPow);
                    const float zt = H + (col.tipM - H) * reach;
                    const float lean = TorchColumnOffset(col, zt);
                    const float side =
                        TorchColumnRadius(col, zt) * (kTorchMainSideLo + kTorchMainSideSpan * Hash01(key + 3U));
                    const float sa = ang + kTorchMainTurn * (Hash01(key + 4U) - 0.5f);
                    cx = tx + wdx * lean + std::cos(sa) * side - fx;
                    cy = g0 + zt - fy;
                    cz = tz + wdz * lean + std::sin(sa) * side - fz;
                }
                cx *= stretch;
                cy *= stretch;
                cz *= stretch;
                const float L = std::sqrt(cx * cx + cy * cy + cz * cz);
                if (L < 0.05f)
                    continue;
                // its own full length (the tree's, fixed): its tempo's
                const float sNom = up * (1.0f - kTorchFootShare) * H;
                const float Lown =
                    shortOne ? kTorchShortLen * Lnom * (0.7f + 0.6f * Hash01(key + 1U))
                    : fill
                        ? kTorchFillLen * H * (0.7f + 0.6f * Hash01(key + 1U))
                        : std::max(0.2f * Lnom, (Lnom - sNom) * (kTorchReach +
                                                                 kTorchReachSpread * (2.0f * Hash01(key + 1U) - 1.0f)));
                const FlameStyle style = Hash01(key + 2U) < 0.7f ? FlameStyle::Bushy : FlameStyle::Tongues;
                // (crown round 4) its own frame's aspect at every quality and distance: the merged wall's
                // width comes from its feet spread across crownW, not from wider tongues
                const float widen = shortOne ? kTorchShortWiden : (fill ? kTorchFillWiden : kTorchMainWiden);
                _footCls = kFootTorch;
                // (its level of detail's keep in the gain, the dropped tongues'
                // light carried: fix 08)
                pushGain = keep * torchGain * torchFade;
                torchPush = true;
                const bool pushed =
                    push(fx, fz, fy, L, tilt, widen * FlameFrameWidth(static_cast<int>(style), L),
                         (0.6f + 0.4f * envJ) * (1.0f - 0.5f * kPuffGlow), emissivity(kAbsorbCrown, 0.3f * L), key,
                         style, 1.0f, std::max(Lown, 0.5f), FeatureRiseMps(std::max(Lown, 0.5f)) * kTorchDraught,
                         (fill ? kTorchCrownK : -60.0f * up) + // the column's upper tongues are its cooler tips
                             cellTempK + kTorchTempSpreadK * (2.0f * Hash01(key + 5U) - 1.0f), // (fire round 5)
                         kTorchFootFade * L);
                torchPush = false;
                if (!pushed)
                    break;
                // its own direction (into the column), not the wind's: a volume
                FlameSheet& f = _sheets.back();
                f.height = cy;
                f.leanX = cx;
                f.leanZ = cz;
                f.volumeK = kAbsorbCrown;
                f.volumeR = 1.0f;
                f.volumeSoot = kTorchSoot * (1.0f - kTorchSootSpread * Hash01(key + 6U)); // (fire round 5)
                f.volumeLen = L / stretch; // its full reach: its place in the drawing order
                f.volumePuff = puffTurns;
                f.volumeWaveM = kBulgeTopK * std::sqrt(Lnom) / std::max(puffHz, 0.05f);
                f.volumeBulge = kTorchBulge;
                topMax = std::max(topMax, fy + cy - g0);
                drawnMax = std::max(drawnMax, L);
            }
            Measure(kMeasureTorch, v.torchM, drawnMax, topMax, tilt, env, v.treeH);
        }
    }
    // Burnt-out cells whose drawn band or tail outlast the fire model's
    // window (their records), drawn on as the live ones.
    const auto tAfter = Clock::now();
    _stats.msDrawLive = std::chrono::duration<double, std::milli>(tAfter - tLive).count();
    for (auto& [ckey, r] : _after)
    {
        if (r.frame == _drawFrame || static_cast<int>(_sheets.size()) - torchSheets >= kMaxSheets)
            continue;
        const float ageNow = static_cast<float>(_clock - r.caught);
        if (ageNow >= r.v.crossSec + kTailEnd * r.trDraw)
            continue;
        const float dx = r.v.x - cam.X(), dz = r.v.z - cam.Z();
        if (dx * dx + dz * dz > drawRangeM * drawRangeM)
            continue;
        BurningView v = r.v;
        AgeView(v, ageNow);
        v.torching = false;
        v.torchM = 0.0f;
        _stats.afterCells++;
        surface(v, r.trDraw, r.gridX, r.gridZ, false);
    }
    // The debris burning on near the camera (kGlowM and the debris tunables):
    // each piece where it lies in its cell, lit born seconds after the front
    // reached that point (cellTime: after the cell's own front), flaming
    // life seconds, its flame shrinking from h0 to h1 (base across), then
    // glowing glow seconds; gain its level of detail's (fix 08: a kept piece
    // carries the light of those its kind's level drops, faded at the range's
    // edge). False once the budget is full.
    struct Debris
    {
        float ox = 0.0f, oz = 0.0f, up = 0.0f;
        float born = 0.0f, life = 0.0f, h0 = 0.0f, h1 = 0.0f, glow = 0.0f, base = 0.3f;
        bool cellTime = false;
        float gain = 1.0f;
    };
    // The record whose pieces are visited, the next piece's slot in its
    // pieceAge, and whether its times are read again this frame.
    Afterburn* pieceRec = nullptr;
    std::size_t pieceSlot = 0;
    bool pieceRead = false;
    auto debris = [&](const BurningView& v, float age, std::uint32_t key, const Debris& d, float midflame,
                      float windRise, bool measured)
    {
        // (FrontAgeAt reads the view's own time: the record's age now shifts it)
        std::vector<float>& cache = pieceRec->pieceAge;
        const std::size_t slot = pieceSlot++;
        if (pieceRead || slot >= cache.size() || cache[slot] == kPieceUnread)
        {
            // (buildings builder: none inside a building's footprint and apron either)
            const float off = BareAt(v, d.ox, d.oz) || (!_bld.empty() && BuildingsNear(v.x, v.z) &&
                                                        BuildingAt(v.x + d.ox, v.z + d.oz, kBuildingApronM) >= 0)
                                  ? kPieceBare
                                  : (d.cellTime ? 0.0f : FrontAgeAt(v, d.ox, d.oz, cellM) - v.age);
            if (slot < cache.size())
                cache[slot] = off;
            else
                cache.push_back(off);
        }
        const float off = cache[slot];
        if (off == kPieceBare)
            return true;
        const float pa = d.cellTime ? age : off + age;
        const float since = pa - d.born;
        if (since <= 0.0f || since >= d.life + d.glow)
            return true;
        const float fx = v.x + d.ox, fz = v.z + d.oz;
        const float fy = (GLandscape ? GLandscape->SurfaceY(fx, fz) : v.y) + d.up;
        if (since < d.life)
        {
            // a tuft (the consult's seventh round): short, wide, leaning hard
            // downwind of its fuel and flapping in place, its length by
            // kTuftFlutter at about kTuftFlapHz; a gust presses it down and
            // gutters it (one in four at any time), a lull stands it up
            float L = d.h0 + (d.h1 - d.h0) * since / d.life;
            const float flap = 0.6f * std::sin(6.2831853f * (kTuftFlapHz * t + Hash01(key + 8U))) +
                               0.4f * std::sin(6.2831853f * (1.43f * kTuftFlapHz * t + Hash01(key + 9U)));
            const float gust = Pulse(key * 747796405U + 61U, t, 4.0f + 4.0f * Hash01(key + 10U), 0.25f);
            const float lull =
                Pulse(key * 2891336453U + 67U, t, 3.0f + 3.0f * Hash01(key + 11U), 0.25f) * (1.0f - gust);
            L *= (1.0f + kTuftFlutter * flap) * (1.0f - kTuftGutter * gust);
            const float tilt = TuftTiltRad(wind10, L, lull, gust);
            const FlameStyle style = FlameStyle::Creep;
            const float width = std::max(kTuftWiden * FlameFrameWidth(static_cast<int>(style), L), 0.6f * d.base);
            // (seen through its base: a tussock's flame is as thick as the clump under it)
            const float heat = (0.6f + 0.3f * Hash01(key + 6U)) * std::min(1.0f, 0.5f + 0.5f * since);
            _footCls = kFootDebris;
            pushGain = d.gain;
            if (!push(fx, fz, fy, L, tilt, width, heat,
                      emissivity(kAbsorbGrass, std::max(kTongueThick * L, 0.8f * d.base)), key, style, 0.0f, d.h0,
                      kTuftRise, 0.0f, 0.0f, kSwayTuft + (kSwayTuftMax - kSwayTuft) * Hash01(key + 12U),
                      2.5f + 2.5f * Hash01(key + 13U)))
                return false;
            _stats.debris++;
            if (measured)
            {
                const int bin = lingerBin(pa);
                if (bin >= 0)
                {
                    _lgPts[bin] += 1.0;
                    _lgFlame[bin] += 0.785 * d.base * d.base;
                }
            }
            return true;
        }
        const float g = std::clamp(1.0f - (since - d.life) / std::max(d.glow, 0.1f), 0.0f, 1.0f);
        if (g <= 0.01f)
            return true;
        _footCls = kFootGlow;
        pushGain = d.gain;
        if (!push(fx, fz, fy, kGlowM, 0.0f, 1.5f * FlameFrameWidth(static_cast<int>(FlameStyle::Creep), kGlowM),
                  g * kGlowHeat, emissivity(kAbsorbGrass, 0.36f), key, FlameStyle::Creep, 0.0f, kGlowM,
                  FeatureRiseMps(kGlowM), 0.0f, 0.0f))
            return false;
        _stats.glows++;
        return true;
    };
    const auto tDebris = Clock::now();
    _stats.msDrawAfter = std::chrono::duration<double, std::milli>(tDebris - tAfter).count();
    for (auto it = _after.begin(); it != _after.end();)
    {
        Afterburn& r = it->second;
        const float age = static_cast<float>(_clock - r.caught);
        // (physics step 14, F3) a cell whose heavy fuel holds over keeps its
        // record while it smoulders (its logs and stump glow on: Holdover)
        if (age > r.v.crossSec + kAfterKeepSec && !(_heat && _grid->HoldoverLeftAt(r.v.x, r.v.z) > 0.0f))
        {
            it = _after.erase(it);
            continue;
        }
        ++it;
        const BurningView& v = r.v;
        const float dx = v.x - cam.X(), dz = v.z - cam.Z();
        const float dist = std::sqrt(dx * dx + dz * dz);
        if (dist > lingerRangeM + cellM)
            continue;
        const bool measured = dist < kLingerNearM;
        if (measured)
            for (int k = 0; k < kLingerBins; ++k)
            {
                // the share of the cell the front reached within the bin's times ago
                const float lo = kLingerBinSec[k] - kLingerBinHalf[k], hi = kLingerBinSec[k] + kLingerBinHalf[k];
                float share = age >= lo && age <= hi ? 1.0f : 0.0f;
                if (v.crossSec > 0.0f)
                    share = std::max(0.0f,
                                     std::min(1.0f, (age - lo) / v.crossSec) - std::max(0.0f, (age - hi) / v.crossSec));
                _lgArea[k] += share * cellM * cellM;
            }
        if (static_cast<int>(_sheets.size()) - torchSheets >= kMaxSheets)
            continue;
        const std::uint32_t cell = cellKey(v);
        const float tr = r.trDraw;
        const float midflame = (v.sheltered ? 0.15f : Model(v.model).waf) * wind10;
        const float windRise = LickWindFactor(midflame);
        bool ok = true;
        pieceRec = &r;
        pieceSlot = 0;
        pieceRead = r.pieceAge.empty() || (r.frame > r.pieceFrame && _drawFrame - r.pieceFrame >= kPieceRefreshFrames);
        if (pieceRead)
            r.pieceFrame = _drawFrame;
        auto place = [&](std::uint32_t key, Debris& d)
        {
            d.ox = (Hash01(key + 1U) - 0.5f) * (cellM - 0.5f);
            d.oz = (Hash01(key + 2U) - 0.5f) * (cellM - 0.5f);
        };
        auto span = [&](std::uint32_t key, float lo, float hi) { return lo + (hi - lo) * Hash01(key); };
        // Each kind of n pieces, spread over the cell about cellM / sqrt(n)
        // apart, thins out far off by its own level of detail (at the zoom's
        // distance, never from the budget: near the camera every piece
        // stays), its kept pieces carrying the light of the dropped ones and
        // fading out at the range's edge (fix 08).
        const float lodDist = FlameLodDistance(dist, camLeft);
        const float rangeFade = FlameRangeFade(dist, lingerRangeM);
        auto kind = [&](int n)
        {
            const float spacing = cellM / std::sqrt(static_cast<float>(std::max(n, 1)));
            return FlameLodSet(n, std::log2(std::max(1.0f, lodDist * kDebrisLodRad / spacing)));
        };
        // A piece kept draws through debris(); a dropped one still takes its
        // slot in the record's pieceAge (fix 4's cache follows the visiting
        // order, so a dropped piece must not shift the next ones' times), its
        // time marked unread on a reading frame (read when next drawn).
        auto kept = [&](const LodSet& s, int k, Debris& d)
        {
            const float keep = LodKeep(k, s.lod);
            d.gain = keep * s.gain * rangeFade;
            if (keep > 0.0f && d.gain > 0.004f)
                return true;
            std::vector<float>& cache = pieceRec->pieceAge;
            const std::size_t slot = pieceSlot++;
            if (slot >= cache.size())
                cache.push_back(kPieceUnread);
            else if (pieceRead)
                cache[slot] = kPieceUnread;
            return false;
        };
        // the glow sparkle just behind the band
        // (physics step 14, F3) its holdover's seconds left (< 0 none): its logs,
        // its trunk's foot and one smoulder point glow on until it is out
        const float holdLeft = _heat ? _grid->HoldoverLeftAt(v.x, v.z) : -1.0f;
        const LodSet sparkleLod = kind(kSparklePerCell);
        for (int k = 0; k < kSparklePerCell && ok; ++k)
        {
            const std::uint32_t key = cell * 2971215073U + static_cast<std::uint32_t>(k) * 433494437U + 61U;
            Debris d;
            if (!kept(sparkleLod, k, d))
                continue;
            place(key, d);
            d.born = tr * span(key + 3U, 0.9f, 1.2f);
            d.glow = span(key + 4U, kSparkleSecMin, kSparkleSecMax);
            ok = debris(v, age, key, d, midflame, windRise, false);
        }
        // grass: the flamelets
        const int lets =
            static_cast<int>(std::lround(kFlameletsPerCell * FlameletScale(v.model) * (0.5f + Hash01(cell + 71U))));
        const LodSet letLod = kind(lets);
        for (int k = 0; k < lets && ok; ++k)
        {
            const std::uint32_t key = cell * 1597334677U + static_cast<std::uint32_t>(k) * 3812015801U + 17U;
            Debris d;
            if (!kept(letLod, k, d))
                continue;
            place(key, d);
            d.born = tr * span(key + 3U, 1.0f, 1.5f);
            d.life = FlameletLifeSec(Hash01(key + 10U), Hash01(key + 11U));
            d.h0 = 0.15f + 0.35f * std::pow(Hash01(key + 12U), 1.5f);
            d.h1 = 0.1f;
            d.glow = d.life * span(key + 13U, 1.0f, 3.0f);
            d.base = span(key + 14U, 0.2f, 0.5f);
            ok = debris(v, age, key, d, midflame, windRise, measured);
        }
        // grass and shrub: a long burner
        if (ok && v.model >= 1 && v.model <= 7 && Hash01(cell + 73U) < kLongShare)
        {
            const std::uint32_t key = cell * 3266489917U + 29U;
            Debris d;
            d.gain = rangeFade;
            place(key, d);
            d.born = tr * span(key + 3U, 1.0f, 1.5f);
            d.life = span(key + 10U, 120.0f, 600.0f);
            d.h0 = span(key + 12U, 0.3f, 0.8f);
            d.h1 = 0.2f;
            d.glow = std::max(60.0f, kLongGlowMaxSec - d.life);
            d.base = span(key + 14U, 0.2f, 0.4f);
            ok = debris(v, age, key, d, midflame, windRise, measured);
        }
        // shrub: the stems
        const LodSet stemLod = kind(kShrubStems);
        for (int k = 0; v.model >= 4 && v.model <= 7 && k < kShrubStems && ok; ++k)
        {
            const std::uint32_t key = cell * 2246822519U + static_cast<std::uint32_t>(k) * 374761393U + 31U;
            Debris d;
            if (!kept(stemLod, k, d))
                continue;
            place(key, d);
            d.born = tr * span(key + 3U, 0.8f, 1.2f);
            d.life = span(key + 10U, 60.0f, 180.0f);
            d.h0 = span(key + 12U, 0.2f, 0.5f);
            d.h1 = 0.1f;
            d.glow = span(key + 13U, 300.0f, 900.0f);
            d.base = span(key + 14U, 0.2f, 0.4f);
            ok = debris(v, age, key, d, midflame, windRise, measured);
        }
        // litter: twigs and cones, branches, logs (halved in hardwood
        // litter), and the foot of a standing trunk
        if (v.model >= 8)
        {
            const float share = v.model >= 10 ? 1.0f : 0.5f;
            const int twigs = static_cast<int>(std::lround(share * span(cell + 81U, kTwigsMin, kTwigsMax)));
            const int branches = static_cast<int>(std::lround(share * span(cell + 83U, kBranchesMin, kBranchesMax)));
            const float lq = Hash01(cell + 85U);
            const int logs = share >= 1.0f ? (lq < 0.25f ? 0 : (lq < 0.75f ? 1 : 2)) : (lq < 0.5f ? 0 : 1);
            const LodSet litterLod = kind(twigs + branches + logs);
            for (int k = 0; k < twigs + branches + logs && ok; ++k)
            {
                const std::uint32_t key = cell * 2654435761U + static_cast<std::uint32_t>(k) * 2246822519U + 37U;
                const bool twig = k < twigs, log = k >= twigs + branches;
                Debris d;
                if (!kept(litterLod, k, d))
                    continue;
                place(key, d);
                d.born = tr * span(key + 3U, 0.6f, 1.2f);
                d.life = twig ? span(key + 10U, 60.0f, 180.0f)
                              : (log ? span(key + 10U, 600.0f, 1200.0f) : span(key + 10U, 120.0f, 480.0f));
                d.h0 = twig ? span(key + 12U, 0.2f, 0.4f)
                            : (log ? span(key + 12U, 0.3f, 1.0f) : span(key + 12U, 0.2f, 0.6f));
                d.h1 = 0.1f;
                d.glow = twig ? span(key + 13U, 300.0f, 600.0f) : span(key + 13U, 300.0f, 900.0f);
                if (log && holdLeft > 0.0f)
                    d.glow = std::max(d.glow, age + holdLeft - d.born - d.life);
                d.base = log ? span(key + 14U, 0.6f, 1.2f) : span(key + 14U, 0.2f, 0.4f);
                ok = debris(v, age, key, d, midflame, windRise, measured);
            }
            if (ok && v.treeH > 0.0f && Hash01(cell + 87U) < kTrunkBaseShare)
                for (int k = 0; k < 2 && ok; ++k)
                {
                    const std::uint32_t key = cell * 3812015801U + static_cast<std::uint32_t>(k) * 1597334677U + 41U;
                    Debris d;
                    d.gain = rangeFade;
                    d.ox = v.treeOX + span(key + 1U, -0.3f, 0.3f);
                    d.oz = v.treeOZ + span(key + 2U, -0.3f, 0.3f);
                    d.born = tr * span(key + 3U, 0.8f, 1.2f);
                    d.life = span(key + 10U, 60.0f, 300.0f);
                    d.h0 = span(key + 12U, 0.3f, 1.0f);
                    d.h1 = 0.15f;
                    d.glow = span(key + 13U, 600.0f, 1200.0f);
                    if (holdLeft > 0.0f)
                        d.glow = std::max(d.glow, age + holdLeft - d.born - d.life);
                    d.base = 0.4f;
                    ok = debris(v, age, key, d, midflame, windRise, measured);
                }
        }
        // a torched tree: its bark (up to 2 m) and the burning debris
        // fallen round its foot, from about when its crown goes out
        if (r.torchEndAt > 0.0)
        {
            const float out = static_cast<float>(r.torchEndAt - r.caught);
            // (eight pieces within a metre or so of the trunk)
            const LodSet treeLod = FlameLodSet(8, std::log2(std::max(1.0f, lodDist * kDebrisLodRad / 1.0f)));
            for (int k = 0; k < 8 && ok; ++k)
            {
                const std::uint32_t key = cell * 2166136261U + static_cast<std::uint32_t>(k) * 16777619U + 43U;
                const bool bark = k < 3;
                const float ang = 6.2831853f * Hash01(key + 1U);
                const float rr = bark ? 0.25f : span(key + 2U, 0.5f, 1.5f);
                Debris d;
                if (!kept(treeLod, k, d))
                    continue;
                d.ox = v.treeOX + rr * std::cos(ang);
                d.oz = v.treeOZ + rr * std::sin(ang);
                d.up = bark ? span(key + 4U, 0.3f, 2.0f) : 0.0f;
                d.cellTime = true;
                d.born = out - (bark ? 0.0f : 20.0f) + span(key + 3U, 0.0f, 10.0f);
                d.life = bark ? span(key + 10U, 60.0f, 300.0f) : span(key + 10U, 120.0f, 300.0f);
                d.h0 = bark ? span(key + 12U, 0.3f, 1.0f) : span(key + 12U, 0.3f, 0.6f);
                d.h1 = 0.15f;
                d.glow = span(key + 13U, 300.0f, 900.0f);
                d.base = 0.4f;
                ok = debris(v, age, key, d, midflame, windRise, measured);
            }
        }
        // (physics step 14, F3) its holdover's smoulder point (a stump, a
        // root crown, the needle mound at a tree's foot, a patch of duff):
        // a dull glow from the end of its band until it is out (the last
        // piece, so no other piece's slot moves when it goes)
        if (ok && holdLeft > 0.0f)
        {
            const std::uint32_t key = cell * 2654435761U + 47U;
            Debris d;
            d.gain = rangeFade;
            if (v.treeH > 0.0f)
            {
                d.ox = v.treeOX + span(key + 1U, -0.3f, 0.3f);
                d.oz = v.treeOZ + span(key + 2U, -0.3f, 0.3f);
            }
            else
                place(key, d);
            d.cellTime = true;
            d.born = tr * 1.2f;
            d.life = 0.0f;
            d.glow = std::max(age + holdLeft - d.born, 1.0f);
            d.base = 0.4f;
            ok = debris(v, age, key, d, midflame, windRise, false);
        }
    }
    _stats.afterKept = static_cast<int>(_after.size());
    _stats.msDrawDebris = MsSince(tDebris);
    _lgFrames++;
    // Plants: every tree, bush, reed clump and olive the fire comes near has
    // its own fire (UpdatePlants). A bush, reed clump or olive flares as a
    // body from the moment the drawn flames touch it, if the surface fire
    // that reached it is strong enough for its class, and burns on by itself
    // after the grass round it is out (_flares): a line of burning bushes
    // standing in the black behind the front.
    UpdatePlants(views, wdx, wdz, wind10, cam);
    for (std::size_t n = 0; n < _flares.size();)
    {
        Flare& fl = _flares[n];
        const Plant& p = fl.p;
        const FlareShape s = FlareShapeOf(p.cls, p.h);
        const float a = static_cast<float>(_clock - fl.start);
        const float tFull = s.peakSec + s.fullSec, tDown = tFull + s.downSec, tEnd = tDown + s.stemSec;
        const float dx = p.x - cam.X(), dz = p.z - cam.Z();
        const float dist = std::sqrt(dx * dx + dz * dz);
        if (!fl.logged && a > tFull)
        {
            // Its peak against its height (the realism check: a thicket's tip
            // about 1.7 to 2 h up), for those drawn near the camera.
            if (fl.peakN > 0 && dist < kFlareLogM)
                LOG_INFO(Script,
                         "UDFIRE;event=flare;shape={};class={};h={:.2f};width={:.2f};x={:.1f};z={:.1f};flame={:.2f};"
                         "drawnMean={:.2f};drawnMax={:.2f};tipMean={:.2f};tipMax={:.2f};tipMeanOverH={:.2f};"
                         "tipMaxOverH={:.2f};start={:.1f}",
                         p.name.c_str(), static_cast<int>(p.cls), p.h, 2.0f * p.r, p.x, p.z, s.flameM,
                         fl.flameSum / std::max(fl.peakN, 1), fl.peakFlame, fl.tipSum / std::max(fl.peakN, 1),
                         fl.peakTip, fl.tipSum / std::max(fl.peakN, 1) / std::max(p.h, 0.1f),
                         fl.peakTip / std::max(p.h, 0.1f), fl.start);
            fl.logged = true;
        }
        if (a > tEnd)
        {
            _flares[n] = std::move(_flares.back());
            _flares.pop_back();
            continue;
        }
        ++n;
        auto ss = [](float e0, float e1, float x)
        {
            const float k = std::clamp((x - e0) / std::max(e1 - e0, 1e-3f), 0.0f, 1.0f);
            return k * k * (3.0f - 2.0f * k);
        };
        float env = 0.0f;
        if (a < s.peakSec)
            env = kWhoompShare * ss(0.0f, 0.66f * s.peakSec, a) +
                  (1.0f - kWhoompShare) * ss(0.6f * s.peakSec, s.peakSec, a);
        else if (a < tFull)
            env = 1.0f;
        else if (a < tDown)
            env = 1.0f - ss(0.0f, s.downSec, a - tFull);
        const float stem = s.stemSec > 0.0f && a >= tFull
                               ? kFlareStemShare * (1.0f - ss(0.5f * s.stemSec, s.stemSec, a - tDown))
                               : 0.0f;
        fl.strength = std::max(env, stem);
        fl.flameM = s.flameM * fl.strength;
        if (dist > drawRangeM || fl.strength <= 0.004f)
            continue;
        const float d = std::max(2.0f * p.r, 0.5f);
        // (crown round 3: not the quality's lowered level: a plant's few big
        // tongues thinned out read as smooth bright blobs; they are few)
        const float lod = std::log2(std::max(1.0f, FlameLodDistance(dist, camLeft) * kLodRad / (0.15f * d))) + _lodBias;
        // (the kept tongues carry the dropped ones' light: fix 08)
        const LodSet flareLod = FlameLodSet(s.mainN + s.fillN, lod);
        const float flareFade = FlameRangeFade(dist, drawRangeM);
        const float puffHz = ColumnPuffHz(d, s.flameM);
        const float puffPhase = 6.2831853f * Hash01(fl.key + 41U);
        const float windRise = LickWindFactor(fl.midflame);
        // (fix 6) Its tongues of kVolumeFromM or more (their full length) are
        // volumes, their tips drawn kFlareConverge (main) or
        // kFlareConvergeFill of the way in toward the flare's own axis (from
        // its body's middle, leaning at its full flame's tilt), so the flare
        // reads as one flame body with several tips, not a spray of streaks.
        const float axisTilt = FlameTiltRad(kFlareWindShare * wind10, std::max(s.flameM, 0.3f));
        const float axisTan = std::tan(axisTilt), axisY = p.y + 0.5f * p.h;
        for (int j = 0; j < s.mainN + s.fillN; ++j)
        {
            const float keep = LodKeep(j, lod);
            if (keep <= 0.0f)
                continue;
            const bool main = j < s.mainN;
            const std::uint32_t key = fl.key + static_cast<std::uint32_t>(j) * 2246822519U + 13U;
            const float q1 = Hash01(key + 1U), q2 = Hash01(key + 2U), q3 = Hash01(key + 3U), q4 = Hash01(key + 4U),
                        q5 = Hash01(key + 5U);
            // its foot: in the plant's body, most in its lee half
            const float footH = (main ? s.mainFoot0 + (s.mainFoot1 - s.mainFoot0) * q1
                                      : s.fillFoot0 + (s.fillFoot1 - s.fillFoot0) * q1) *
                                p.h;
            const float turn = (q3 < s.leeShare ? 0.0f : 3.14159265f) + (q4 - 0.5f) * 3.14159265f;
            const float ddx = fl.dirX * std::cos(turn) - fl.dirZ * std::sin(turn),
                        ddz = fl.dirX * std::sin(turn) + fl.dirZ * std::cos(turn);
            const float rr = s.spread * d * std::sqrt(q2);
            const float fx = p.x + ddx * rr, fz = p.z + ddz * rr, fy = p.y + footH;
            // its own full length (fixed: its tempo's) and now
            const float Lown = main ? s.flameM * (0.7f + 0.4f * q5) : 0.5f * s.flameM * (0.5f + 0.5f * q5);
            // (a volume keeps a steady size: its puff is the bulge the renderer runs up it)
            const bool volume = Lown >= kVolumeFromM;
            const float puffTurns = puffHz * (t - footH / FeatureRiseMps(s.flameM)) + puffPhase / 6.2831853f;
            const float puff = volume ? 0.5f : 0.5f + 0.5f * std::sin(6.2831853f * puffTurns);
            const float L =
                Lown * (main ? env : std::max(env, stem)) * (1.0f + kFlarePuffStretch * (puff - 0.5f) * 2.0f);
            if (L < 0.05f)
                continue;
            const float tilt = FlameTiltRad(kFlareWindShare * wind10, std::max(L, 0.3f));
            const FlameStyle style =
                Hash01(key + 6U) < s.bushyShare
                    ? FlameStyle::Bushy
                    : (p.cls == PlantClass::Reed && Hash01(key + 7U) < 0.5f ? FlameStyle::Front : FlameStyle::Tongues);
            const float width = s.widthK * FlameFrameWidth(static_cast<int>(style), L);
            const float heat = (main ? 0.55f + 0.45f * env : std::max(0.5f + 0.5f * env, stem > 0.0f ? 0.5f : 0.0f)) *
                               (1.0f - kFlarePuffGlow + kFlarePuffGlow * puff);
            _footCls = kFootFlare;
            pushGain = keep * flareLod.gain * flareFade;
            if (!push(fx, fz, fy, L, tilt, width, heat, emissivity(s.absorb, 0.3f * L), key, style,
                      volume ? 1.0f : (main ? 1.3f : 1.6f), std::max(Lown, 0.3f),
                      FeatureRiseMps(std::max(Lown, 0.3f)) * windRise, 0.0f, kFlareFootFade * L,
                      kSwayBand + (kSwayBandMax - kSwayBand) * Hash01(key + 8U), 1.0f / SwayPeriodSec(Lown)))
                break;
            if (volume)
            {
                // a volume, its tip drawn in toward the flare's axis at its height
                FlameSheet& f = _sheets.back();
                const float lean = std::max(fy + f.height - axisY, 0.0f) * axisTan;
                const float ax = p.x + fl.dirX * lean, az = p.z + fl.dirZ * lean;
                const float converge = main ? kFlareConverge : kFlareConvergeFill;
                f.leanX += (ax - (fx + f.leanX)) * converge;
                f.leanZ += (az - (fz + f.leanZ)) * converge;
                f.volumeK = s.absorb;
                f.volumeR = 1.0f;
                f.volumeSoot = s.woody;
                f.volumeLen = Lown; // its place in the drawing order
                f.volumePuff = puffTurns;
                f.volumeWaveM = FeatureRiseMps(s.flameM) / std::max(puffHz, 0.05f);
                f.volumeBulge = kFlareBulge;
            }
            if (main && a >= s.peakSec && a <= tFull)
            {
                const float tip = footH + L * std::cos(tilt);
                fl.peakTip = std::max(fl.peakTip, tip);
                fl.peakFlame = std::max(fl.peakFlame, L);
                fl.tipSum += tip;
                fl.flameSum += L;
                fl.peakN++;
            }
        }
    }
    _stats.flares = static_cast<int>(_flares.size());
    // ---- Object fires (fire-objects): their flames ----
    // Each object fire's flames (FireObjects.hpp ObjectFire) through the same
    // pass as the grass's and as volumes like a torch's: a box's or a pool's
    // one flame body standing on its footprint (its main tongues from feet
    // over it converging on its leaning axis, fill tongues low and fat round
    // its base, the body puffing as a whole at a pool fire's rate,
    // ColumnPuffHz of its width), a face's leaving its opening and climbing the
    // wall, a jet's straight along its way; a hot shell's glow points by night.
    // Their level of detail is the flares' (fix 08: the kept carry the light
    // of the dropped).
    _objDrawn = 0;
    // A few dozen tongues each, near the eye and the scene's subject: they
    // never wait on the grass fire's budget (a reserve of kObjSheetReserve
    // past it, within the renderer's 32768 with the torch columns' and the
    // beds') nor take its
    // lowered level of detail (_lodBias), only their own distance's.
    sheetCap = kMaxSheets + kObjSheetReserve;
    // (the inside task) the object fires as drawn: a part kept for its
    // gameplay only is not; the burning rooms' openings are (RoomLooks)
    _drawObj.clear();
    for (const ObjectFire& of : _objectFires)
        if (of.look)
            _drawObj.push_back(&of);
    for (const ObjectFire& of : _roomFires)
        _drawObj.push_back(&of);
    for (const ObjectFire* ofp : _drawObj)
    {
        const ObjectFire& of = *ofp;
        if (static_cast<int>(_sheets.size()) - torchSheets >= sheetCap)
            break;
        const float odx = of.x - cam.X(), odz = of.z - cam.Z();
        const float dist = std::sqrt(odx * odx + odz * odz);
        if (dist > drawRangeM)
            continue;
        const std::uint32_t okey =
            static_cast<std::uint32_t>(of.id * 2654435761ULL) ^ static_cast<std::uint32_t>(of.id >> 29) ^ 0x9e3779b9U;
        const float ofade = FlameRangeFade(dist, drawRangeM);
        _footCls = kFootFlare;
        // a hot shell's glow: a few dim points low round its foot
        if (of.glow > 0.02f && dist < lingerRangeM)
        {
            const float lfade = FlameRangeFade(dist, lingerRangeM);
            for (int j = 0; j < 6; ++j)
            {
                const std::uint32_t key = okey * 2246822519U + static_cast<std::uint32_t>(j) * 3266489917U + 17U;
                const float a = (Hash01(key) * 2.0f - 1.0f) * of.halfL,
                            c = (Hash01(key + 1U) < 0.5f ? -1.0f : 1.0f) * of.halfW;
                const float gx = of.x + a * of.ux - c * of.uz, gz = of.z + a * of.uz + c * of.ux;
                pushGain = lfade;
                push(gx, gz, of.groundY + 0.05f, kGlowM * (0.7f + 0.6f * Hash01(key + 2U)), 0.0f,
                     FlameFrameWidth(static_cast<int>(FlameStyle::Creep), kGlowM) * kTuftWiden, kGlowHeat * of.glow,
                     0.5f, key, FlameStyle::Creep, 1.6f, kGlowM, kTuftRise, -150.0f, 0.0f);
            }
        }
        if (of.flameM < 0.05f || of.heat <= 0.0f)
            continue;
        _objDrawn++;
        const float L = of.flameM;
        const float Lref = of.flameRefM > 0.05f ? of.flameRefM : L; // its tempo's length (fixed for its life)
        if (of.shape == ObjectFireShape::Jet)
        {
            // a straight bright body along its way, two thinner beside it
            const float jl = std::sqrt(of.jetX * of.jetX + of.jetY * of.jetY + of.jetZ * of.jetZ);
            const float jx = jl > 1e-3f ? of.jetX / jl : 0.0f, jy = jl > 1e-3f ? of.jetY / jl : 1.0f,
                        jz = jl > 1e-3f ? of.jetZ / jl : 0.0f;
            for (int j = 0; j < 3; ++j)
            {
                const std::uint32_t key = okey * 15485863U + static_cast<std::uint32_t>(j) * 32452843U + 991U;
                const float share = j == 0 ? 1.0f : 0.55f + 0.25f * Hash01(key);
                const float Lj = L * share, Ljref = Lref * share;
                const float sx = j == 0 ? 0.0f : 0.25f * (Hash01(key + 1U) - 0.5f);
                const float sz = j == 0 ? 0.0f : 0.25f * (Hash01(key + 2U) - 0.5f);
                // bent a little downwind by the wind over its length
                const float bendW = std::min(0.04f * wind10, 0.4f);
                float dx = jx + sx + wdx * bendW, dy = jy, dz = jz + sz + wdz * bendW;
                const float dl = std::sqrt(dx * dx + dy * dy + dz * dz);
                dx /= dl;
                dy /= dl;
                dz /= dl;
                pushGain = ofade;
                if (!push(of.x, of.z, of.y, Lj, 0.0f, kObjJetWide * Lj * (j == 0 ? 1.0f : 0.65f), of.heat,
                          emissivity(of.absorb, 0.2f * Lj), key, FlameStyle::Tongues, 1.0f, Ljref,
                          FeatureRiseMps(Ljref) * kObjJetRise, of.tempK, 0.05f * Lj))
                    break;
                FlameSheet& f = _sheets.back();
                f.height = dy * Lj;
                f.leanX = dx * Lj;
                f.leanZ = dz * Lj;
                f.volumeK = of.absorb;
                f.volumeR = 0.7f;
                f.volumeSoot = of.soot;
                f.volumeLen = Lj;
            }
            continue;
        }
        if (of.shape == ObjectFireShape::Ball)
        {
            // billowing out and up from the ball's lower part: fat volume
            // tongues, their feet through its lower two thirds, each leaning out
            // from its centre and up, their tips over its top
            const float R = std::max(of.halfL, 0.3f);
            const int n = std::clamp(static_cast<int>(std::lround(14.0f + 1.5f * R)), 14, 48);
            const float lod = std::log2(std::max(1.0f, FlameLodDistance(dist, camLeft) * kLodRad / (0.15f * R)));
            const LodSet set = FlameLodSet(n, lod);
            for (int j = 0; j < n; ++j)
            {
                const float keep = LodKeep(j, lod);
                if (keep <= 0.0f)
                    continue;
                const std::uint32_t key = okey * 15485863U + static_cast<std::uint32_t>(j) * 32452843U + 977U;
                const float qa = std::fmod(0.5f + kR2X * static_cast<float>(j), 1.0f);
                const float qb = std::fmod(0.5f + kR2Z * static_cast<float>(j), 1.0f);
                // a point of its lower two thirds (cos of the polar angle from -1 to 0.35), 0.4 to 0.8 of R out
                const float cz = -1.0f + 1.35f * qa, sz = std::sqrt(std::max(1.0f - cz * cz, 0.0f));
                const float ang = 6.2831853f * qb, rr = R * (0.3f + 0.4f * Hash01(key + 1U));
                const float ox = sz * std::cos(ang), oz = sz * std::sin(ang);
                const float fx = of.x + ox * rr, fy = of.y + cz * rr, fz = of.z + oz * rr;
                float dx = 0.3f * ox, dy = 1.0f + 0.3f * std::max(cz, 0.0f), dz = 0.3f * oz;
                const float dl = std::sqrt(dx * dx + dy * dy + dz * dz);
                const float share = 0.65f + 0.45f * Hash01(key + 2U);
                const float Lj = R * share, Ljref = Lref * share;
                const FlameStyle style = Hash01(key + 3U) < 0.7f ? FlameStyle::Bushy : FlameStyle::Tongues;
                pushGain = keep * set.gain * ofade;
                if (!push(fx, fz, fy, Lj, 0.0f, 1.8f * FlameFrameWidth(static_cast<int>(style), Lj), of.heat,
                          emissivity(of.absorb, 0.3f * Lj), key, style, 1.0f, Ljref, FeatureRiseMps(Ljref) * 1.4f,
                          of.tempK, 0.25f * Lj))
                    break;
                FlameSheet& f = _sheets.back();
                f.height = dy / dl * Lj;
                f.leanX = dx / dl * Lj;
                f.leanZ = dz / dl * Lj;
                f.volumeK = of.absorb;
                f.volumeR = 1.2f;
                f.volumeSoot = of.soot;
                f.volumeLen = Ljref;
            }
            continue;
        }
        if (of.shape == ObjectFireShape::Face)
        {
            // out of the opening's upper half, out along the face, then up the wall
            const int n = std::clamp(static_cast<int>(std::lround(2.0f + 2.5f * of.halfL)), 3, 12);
            const float lod = std::log2(
                std::max(1.0f, FlameLodDistance(dist, camLeft) * kLodRad / (0.3f * std::max(of.halfL, 0.3f))));
            const LodSet set = FlameLodSet(n, lod);
            const float puffHz = ColumnPuffHz(std::max(2.0f * of.halfL, 0.5f), Lref);
            const float puffPhase = Hash01(okey + 41U);
            for (int j = 0; j < n; ++j)
            {
                const float keep = LodKeep(j, lod);
                if (keep <= 0.0f)
                    continue;
                const std::uint32_t key = okey * 15485863U + static_cast<std::uint32_t>(j) * 32452843U + 977U;
                const float qa = std::fmod(0.5f + kR2X * static_cast<float>(j), 1.0f);
                const float a = (2.0f * qa - 1.0f) * 0.9f * of.halfL;
                // (the inside task: a room's flames leave its opening's upper part)
                const float fy = of.y + of.halfW * (of.room ? of.faceFoot0 + of.faceSpan * Hash01(key + 1U)
                                                            : 1.0f + 0.9f * Hash01(key + 1U));
                const float fx = of.x + a * of.ux + of.faceX * 0.1f, fz = of.z + a * of.uz + of.faceZ * 0.1f;
                const float share = 0.7f + 0.45f * Hash01(key + 2U);
                const float Lown = L * share, Lt = Lref * share;
                const float out = kObjFaceOut + 0.2f * wind10 * std::max(of.faceX * wdx + of.faceZ * wdz, 0.0f) / 10.0f;
                float dx = of.faceX * out + 0.15f * wdx, dy = 1.0f, dz = of.faceZ * out + 0.15f * wdz;
                const float dl = std::sqrt(dx * dx + dy * dy + dz * dz);
                const FlameStyle style = Hash01(key + 3U) < 0.6f ? FlameStyle::Bushy : FlameStyle::Tongues;
                const float puffTurns = puffHz * t + puffPhase;
                pushGain = keep * set.gain * ofade;
                if (!push(fx, fz, fy, Lown, 0.0f, kObjMainWiden * FlameFrameWidth(static_cast<int>(style), Lown),
                          of.heat, emissivity(of.absorb, 0.3f * Lown), key, style, kObjFaceBend, Lt, FeatureRiseMps(Lt),
                          of.tempK, kFlareFootFade * Lown))
                    break;
                FlameSheet& f = _sheets.back();
                f.height = dy / dl * Lown;
                f.leanX = dx / dl * Lown;
                f.leanZ = dz / dl * Lown;
                if (Lown >= kVolumeFromM)
                {
                    f.volumeK = of.absorb;
                    f.volumeR = 1.0f;
                    f.volumeSoot = of.soot;
                    f.volumeLen = Lt;
                    f.volumePuff = puffTurns;
                    f.volumeWaveM = FeatureRiseMps(Lref) / std::max(puffHz, 0.05f);
                    f.volumeBulge = kFlareBulge;
                    f.bend = 1.0f;
                }
            }
            continue;
        }
        // a box's or a pool's flame body
        const bool pool = of.shape == ObjectFireShape::Pool;
        const float hl = std::max(of.halfL, 0.2f), hw = std::max(of.halfW, 0.2f);
        const float D = 2.0f * std::sqrt(hl * hw);
        const int mainN =
            std::clamp(static_cast<int>(std::lround((pool ? kObjMainPool : kObjMainBox) + kObjMainPerM * (hl + hw))),
                       kObjMainMin, kObjMainMax);
        const int fillN =
            std::clamp(static_cast<int>(std::lround(kObjFillShare * static_cast<float>(mainN))), 3, kObjFillMax);
        const float lod = std::log2(std::max(1.0f, FlameLodDistance(dist, camLeft) * kLodRad / (0.15f * D)));
        const LodSet set = FlameLodSet(mainN + fillN, lod);
        const float puffHz = ColumnPuffHz(D, Lref);
        const float puffPhase = Hash01(okey + 41U);
        // ((tanker fix) a fuel pool's by the pool-fire law: 50 to 70 degrees in a wind)
        const float axisTilt = of.poolTilt ? PoolFlameTiltRad(wind10, D) : ObjectFlameTilt(wind10, L);
        const float axisTan = std::tan(axisTilt), axisY = of.y + kObjNeckShare * L;
        const float windRise = LickWindFactor(0.5f * wind10);
        for (int j = 0; j < mainN + fillN; ++j)
        {
            const float keep = LodKeep(j, lod);
            if (keep <= 0.0f)
                continue;
            const bool main = j < mainN;
            const std::uint32_t key = okey * 15485863U + static_cast<std::uint32_t>(j) * 32452843U + 977U;
            const float qa = std::fmod(0.5f + kR2X * static_cast<float>(j), 1.0f);
            const float qb = std::fmod(0.5f + kR2Z * static_cast<float>(j), 1.0f);
            // its foot over the footprint (the fill's toward its edge), a box's a little up its body
            float a = 0.0f, c = 0.0f;
            if (pool)
            {
                const float rr = main ? std::sqrt(qa) : 0.7f + 0.3f * qa, ang = 6.2831853f * qb;
                a = hl * rr * std::cos(ang);
                c = hw * rr * std::sin(ang);
            }
            else
            {
                a = (2.0f * qa - 1.0f) * hl;
                c = (2.0f * qb - 1.0f) * hw;
                if (!main)
                    c = (c < 0.0f ? -1.0f : 1.0f) * hw * (0.8f + 0.2f * Hash01(key + 9U));
            }
            const float fx = of.x + a * of.ux - c * of.uz, fz = of.z + a * of.uz + c * of.ux;
            const float fy = of.y + (pool ? 0.0f : kObjFootUpM * Hash01(key + 1U) * (main ? 1.0f : 0.3f));
            // (a pool fire is a cone: its tongues from the middle reach highest, those
            // from its edge less, kObjEdgeShort of it at the edge)
            const float edge = std::min(1.0f, (a * a) / (hl * hl) + (c * c) / (hw * hw));
            const float share = (main ? 0.7f + 0.45f * Hash01(key + 2U) : 0.3f + 0.25f * Hash01(key + 2U)) *
                                (1.0f - kObjEdgeShort * edge);
            const float Lown = L * share, Lt = Lref * share;
            // (a volume by its full length: one tongue never turns from a ribbon to a volume as the fire dies)
            const bool volume = Lt >= kVolumeFromM && Lown >= 0.5f * kVolumeFromM;
            const float puffTurns = puffHz * (t - (fy - of.y) / FeatureRiseMps(Lref)) + puffPhase;
            const float puff = 0.5f + 0.5f * std::sin(6.2831853f * puffTurns);
            const float Lnow = volume ? Lown : Lown * (1.0f + kFlarePuffStretch * (puff - 0.5f) * 2.0f);
            if (Lnow < 0.05f)
                continue;
            const float tilt = (of.poolTilt ? axisTilt : ObjectFlameTilt(wind10, Lnow)) * (main ? 1.0f : 0.7f);
            const FlameStyle style = Hash01(key + 3U) < 0.7f ? FlameStyle::Bushy : FlameStyle::Tongues;
            const float width = (main ? kObjMainWiden : kObjFillWiden) * FlameFrameWidth(static_cast<int>(style), Lnow);
            const float heat = std::min(1.0f, of.heat * (main ? 0.9f + 0.1f * Hash01(key + 4U) : 1.0f)) *
                               (1.0f - kFlarePuffGlow + kFlarePuffGlow * puff);
            pushGain = keep * set.gain * ofade;
            if (!push(fx, fz, fy, Lnow, tilt, width, heat, emissivity(of.absorb, 0.3f * Lnow), key, style,
                      volume ? 1.0f : 1.3f, std::max(Lt, 0.3f), FeatureRiseMps(std::max(Lt, 0.3f)) * windRise, of.tempK,
                      kFlareFootFade * Lnow, kSwayBand + (kSwayBandMax - kSwayBand) * Hash01(key + 8U),
                      1.0f / SwayPeriodSec(Lt)))
                break;
            if (volume)
            {
                // a volume, its tip drawn in toward the fire's leaning axis at its height
                FlameSheet& f = _sheets.back();
                const float lean = std::max(fy + f.height - axisY, 0.0f) * axisTan;
                const float ax = of.x + wdx * lean, az = of.z + wdz * lean;
                const float converge =
                    (main ? kObjConverge : kObjConvergeFill) * (pool ? kObjPoolConverge : 1.0f) * of.convergeK;
                f.leanX += (ax - (fx + f.leanX)) * converge;
                f.leanZ += (az - (fz + f.leanZ)) * converge;
                f.volumeK = of.absorb;
                f.volumeR = 1.0f;
                f.volumeSoot = of.soot;
                f.volumeLen = Lt;
                f.volumePuff = puffTurns;
                f.volumeWaveM = FeatureRiseMps(Lref) / std::max(puffHz, 0.05f);
                f.volumeBulge = pool ? kTorchBulge : kFlareBulge;
            }
        }
    }
    // (fix 6) The volume tongues (torches and flares) are drawn last, far to
    // near: the flame target composites in drawing order, and a near torch
    // drawn before a far one would be covered by it. The rest keep their order.
    // Each stands in that order by its middle at its full length
    // (FlameSheet::volumeLen), not its length now: the tongues of one column
    // overlap, and sorted by their length now they swapped places as each
    // puffed, a whole patch of the column changing from one frame to the next.
    // (crown round 2, cost) each one's distance worked out once and its
    // index sorted, not the sheets themselves with two square roots a compare
    _volSheets.clear();
    _volOrder.clear();
    {
        const float cx = cam.X(), cy = cam.Y(), cz = cam.Z();
        std::size_t w = 0;
        for (std::size_t k = 0; k < _sheets.size(); ++k)
        {
            const FlameSheet& f = _sheets[k];
            if (f.volumeK > 0.0f)
            {
                const float now = std::sqrt(f.leanX * f.leanX + f.height * f.height + f.leanZ * f.leanZ);
                const float h = f.volumeLen > 0.0f && now > 1e-3f ? 0.5f * f.volumeLen / now : 0.5f;
                const float x = f.x + h * f.leanX - cx, y = f.y + h * f.height - cy, z = f.z + h * f.leanZ - cz;
                _volOrder.emplace_back(x * x + y * y + z * z, static_cast<int>(_volSheets.size()));
                _volSheets.push_back(f);
            }
            else
            {
                if (w != k)
                    _sheets[w] = f;
                ++w;
            }
        }
        _sheets.resize(w);
    }
    if (!_volSheets.empty())
    {
        // (far to near; a tie keeps the list's order, as the stable order of
        // equal keys did not matter before either: the keys are distances)
        std::sort(_volOrder.begin(), _volOrder.end(), [](const std::pair<float, int>& u, const std::pair<float, int>& v)
                  { return u.first > v.first || (u.first == v.first && u.second < v.second); });
        _sheets.reserve(_sheets.size() + _volSheets.size());
        for (const auto& [d2, k] : _volOrder)
            _sheets.push_back(_volSheets[static_cast<std::size_t>(k)]);
    }
    if (_footOn)
        _foot.EndFrame();
    // The level of detail follows the budget: lowered while the tongues fill
    // most of it (or a cell was cut), raised again when they need far less.
    // (flicker2, LodHold) The tongues of a level fade out across it but are
    // drawn (and counted) until it is passed, so the count falls only as the
    // bias reaches a whole level, by up to kLodLevelGrowth: the bias comes
    // back below a whole level only when the count there times that still
    // fits under kBudgetLow. Without it the bias swung across the level every
    // frame (count over kBudgetHigh below it, under kBudgetLow at it), and
    // the tongues, beds, tails and debris cut at the full budget popped in
    // and out at 15 Hz (the owner's flicker, clipC 1:00).
    {
        // (crown round: the torch columns' own budget left out)
        const float used =
            static_cast<float>(static_cast<int>(_sheets.size()) - torchSheets) / static_cast<float>(kMaxSheets);
        if (used > kBudgetHigh || _stats.sheetCut > 0)
            _lodBias = std::min(kBudgetBiasMax, _lodBias + kBudgetRate * dt);
        else if (used < kBudgetLow)
        {
            const float lower = std::max(0.0f, _lodBias - kBudgetRate * dt);
            const float level = std::floor(_lodBias + kLodLevelEdge);
            if (LodHold() && lower < level && used * kLodLevelGrowth >= kBudgetLow)
                _lodBias = std::max(lower, level);
            else
                _lodBias = lower;
        }
    }
    _stats.sheets = static_cast<int>(_sheets.size());
    _stats.torchSheets = torchSheets;
    _stats.sheetCells = cellsDrawn;
    // The drawing order (the realism audit's fix 7): the burning bed first, so
    // the tongues standing on it composite over it, then the tongues as fix
    // 6 ordered them.
    _stats.beds = static_cast<int>(_beds.size());
    if (!_beds.empty())
    {
        _mainSheets.clear();
        _mainSheets.reserve(_beds.size() + _sheets.size());
        _mainSheets.insert(_mainSheets.end(), _beds.begin(), _beds.end());
        _mainSheets.insert(_mainSheets.end(), _sheets.begin(), _sheets.end());
        _sheets.swap(_mainSheets);
    }

    // Sparks: thrown up by this frame's flames (EmitSparks).
    const auto tSparks = Clock::now();
    EmitSparks(dt, views, cam, wx, wz);

    // Smoke: the plume (EmitPlume) and its shadow.
    const auto tPlume = Clock::now();
    _stats.msSparks = std::chrono::duration<double, std::milli>(tPlume - tSparks).count();
    EmitPlume(dt, views, cam, wx, wz);
    UpdatePlumeShadow(dt, wx, wz);

    // Light: the flames' own (UpdateLights).
    const auto tLights = Clock::now();
    _stats.msPlume = std::chrono::duration<double, std::milli>(tLights - tPlume).count();
    UpdateLights(dt, cam, wx, wz);
    _stats.msLights = MsSince(tLights);
}

void FireWorld::ClearLights()
{
    for (LightSlot& s : _lightSlots)
    {
        s.handle.Release();
        s = LightSlot{};
    }
    _lightPick = LightPick{};
    _lightCells.clear();
}

// The fire's light (FireSpreadWorld.hpp, "The fire's light"): each cell's
// flames as drawn (CellFlameLight, followed), summed into 32 m blocks, the
// torching crowns and flaring plants on their own, the strongest picked
// with hysteresis (LightPick) into persistent lights whose power, place and
// shape follow their sources, the rest lent to the nearest block light, and
// one broad fill from the lit smoke over the fire. Strengths are candela
// (CombatLights.hpp kind Wildfire puts them on the rig's scale, by day and
// by night); the flicker is laid on after the follow, so the follow never
// smooths it away.
void FireWorld::UpdateLights(float dt, Vector3Par cam, float wx, float wz)
{
    const float cellM = _grid->GetParams().cellM;
    const float t = static_cast<float>(std::fmod(_clock, 3600.0));
    const float wind10 = std::sqrt(wx * wx + wz * wz);
    const float wdx = wind10 > 0.01f ? wx / wind10 : 0.0f, wdz = wind10 > 0.01f ? wz / wind10 : 1.0f;
    const bool standOn = _grid->GetParams().stand;
    constexpr std::uint64_t kBlockKind = 1, kTorchKind = 2, kFlareKind = 3, kFillKind = 4, kObjectKind = 5;
    auto idOf = [](std::uint64_t kind, std::uint64_t key) { return (kind << 60) | (key & 0x0FFFFFFFFFFFFFFFULL); };
    auto blockKey = [](int bx, int bz)
    {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(bx) & 0x0FFFFFFFU) << 28) |
               (static_cast<std::uint64_t>(static_cast<std::uint32_t>(bz) & 0x0FFFFFFFU));
    };
    auto blockSeed = [](int bx, int bz)
    { return static_cast<std::uint32_t>(bx) * 73856093U ^ static_cast<std::uint32_t>(bz) * 19349663U; };
    // the whole fire's gusts (every light and the halo breathe with them)
    const float gust = 1.0f + kFireSlowAmp * LightNoise(t, kFireSlowRate, 0x2545f491U);

    // Each cell's flames as drawn, followed (never a step), into the halo's
    // cells (flickered) and the blocks (not: the light's own flicker is laid
    // on the light).
    struct Block
    {
        double cd = 0.0, x = 0.0, z = 0.0, y = 0.0, h = 0.0, r2 = 0.0;
        int bx = 0, bz = 0;
    };
    std::unordered_map<std::uint64_t, Block> blocks;
    _lightCells.clear();
    for (auto& [key, r] : _after)
    {
        BurningView v = r.v;
        const bool live = r.frame == _drawFrame;
        if (!live)
        {
            const float ageNow = static_cast<float>(_clock - r.caught);
            // long done: its flamelets and glow are out too
            if (r.light < 1.0f && r.ember < 0.002f && ageNow > v.crossSec + 2.0f * r.trDraw + 600.0f)
                continue;
            AgeView(v, ageNow); // as Draw ages a record (fix 04's front fields too)
            v.torching = false;
            v.torchM = 0.0f;
        }
        // The drawn front's age at the slices (fix 04's field, as the tongues
        // read it), read again every kLightAgeFrames frames (and when the view
        // changed phase) and run on with the clock between; a cell whose band
        // and tail are long over or not near takes the planar estimate.
        float ages[kFlameLightSlices];
        {
            const float aEnd = kTailEnd * r.trDraw;
            const bool near = v.age > -30.0f && v.age - v.crossSec < aEnd + 30.0f;
            const std::uint32_t stagger = static_cast<std::uint32_t>(key ^ (key >> 32)) % kLightAgeFrames;
            if (near &&
                (r.lightAgeAt < 0.0 || r.lightAgeCaught != r.caught || (_drawFrame + stagger) % kLightAgeFrames == 0))
            {
                CellLightSliceAges(v, cellM, r.lightAge);
                r.lightAgeAt = _clock;
                r.lightAgeCaught = r.caught;
            }
            if (near && r.lightAgeAt >= 0.0)
            {
                const float run = static_cast<float>(_clock - r.lightAgeAt);
                for (int k = 0; k < kFlameLightSlices; ++k)
                    ages[k] = r.lightAge[k] + run;
            }
            else
                for (int k = 0; k < kFlameLightSlices; ++k)
                    ages[k] = v.crossSec > 0.0f ? v.age - (static_cast<float>(k) + 0.5f) /
                                                              static_cast<float>(kFlameLightSlices) * v.crossSec
                                                : v.age;
        }
        const float midflame = (v.sheltered ? 0.15f : Model(v.model).waf) * wind10;
        const CellLight target = CellFlameLight(v, r.trDraw, cellM, midflame, ages);
        r.light = LightFollow(r.light, target.cd, dt, kLightAttackSec, kLightReleaseSec);
        r.ember = LightFollow(r.ember, target.ember, dt, kLightAttackSec, kLightReleaseSec);
        if (target.heightM > 0.0f)
            r.lightH = target.heightM;
        if (r.light < 1.0f && r.ember < 0.002f)
            continue;
        const int bx = static_cast<int>(std::floor(v.x / kLightBlockM)),
                  bz = static_cast<int>(std::floor(v.z / kLightBlockM));
        const std::uint32_t cs = static_cast<std::uint32_t>(key ^ (key >> 29)) * 2654435761U;
        const float slow = gust * (1.0f + kBlockSlowAmp * LightNoise(t, kLightSlowRate, blockSeed(bx, bz) + 3U));
        const float fast = 1.0f + kHaloFastAmp * LightFlicker(t, cs + 1U);
        FlameLightCell c;
        c.x = v.x;
        c.z = v.z;
        c.cd = r.light * slow * fast;
        c.ember = std::clamp(r.ember, 0.0f, 1.0f);
        _lightCells.push_back(c);
        const float dx = v.x - cam.X(), dz = v.z - cam.Z();
        if (r.light < 1.0f || dx * dx + dz * dz > kLightReachM * kLightReachM)
            continue;
        Block& b = blocks[blockKey(bx, bz)];
        b.bx = bx;
        b.bz = bz;
        const double w = r.light;
        b.cd += w;
        b.x += w * v.x;
        b.z += w * v.z;
        b.y += w * (v.y + 0.5f * r.lightH);
        b.h += w * r.lightH;
        b.r2 += w * (static_cast<double>(v.x) * v.x + static_cast<double>(v.z) * v.z);
    }
    _stats.lightCells = static_cast<int>(_lightCells.size());

    // The candidates: the blocks, the torching crowns, the flaring plants.
    struct Cand
    {
        std::uint64_t id = 0, kind = 0;
        float cd = 0.0f, x = 0.0f, y = 0.0f, z = 0.0f;
        float core = 1.0f, spread = 0.0f;
        float swingHz = 0.0f, swingPhase = 0.0f, swingAmp = 0.0f, fastAmp = 0.0f, slowAmp = 0.0f;
        std::uint32_t seed = 0, slowSeed = 0;
        bool picked = false;
    };
    std::vector<Cand> cands;
    cands.reserve(blocks.size() + 16);
    for (const auto& [bk, b] : blocks)
    {
        if (b.cd < 1.0)
            continue;
        Cand c;
        c.kind = kBlockKind;
        c.id = idOf(kBlockKind, bk);
        c.cd = static_cast<float>(b.cd);
        const double cx = b.x / b.cd, cz = b.z / b.cd;
        c.x = static_cast<float>(cx);
        c.z = static_cast<float>(cz);
        c.y = static_cast<float>(b.y / b.cd);
        const float rms = static_cast<float>(std::sqrt(std::max(b.r2 / b.cd - cx * cx - cz * cz, 0.0)));
        // its falloff from the flames' spread over it (a line across it:
        // about 16 m, smooth along a front of blocks); its cosine from half
        // a block off (the halo lights the ground nearer)
        c.core = std::clamp(1.7f * rms, 8.0f, 0.5f * kLightBlockM);
        c.spread = 0.5f * kLightBlockM;
        c.fastAmp = kBlockFastAmp;
        c.slowAmp = kBlockSlowAmp;
        c.seed = blockSeed(b.bx, b.bz) * 2246822519U + 7U;
        c.slowSeed = blockSeed(b.bx, b.bz) + 3U;
        cands.push_back(c);
    }
    for (const BurningView& v : _views)
    {
        if (v.torchM <= 0.05f || v.treeH <= 0.0f)
            continue;
        const float tx = v.x + v.treeOX, tz = v.z + v.treeOZ;
        const float dx = tx - cam.X(), dz = tz - cam.Z();
        if (dx * dx + dz * dz > kLightReachM * kLightReachM)
            continue;
        const float H = std::max(v.treeH, 1.0f);
        const float crown = kTorchCrownShare * H;
        const float Lcol = v.torchM;
        const float g0 = GLandscape ? GLandscape->SurfaceY(tx, tz) : v.y;
        const float Lnom = std::max(0.5f, (kTorchRatio - kTorchFootShare) * H);
        const std::uint32_t cell = static_cast<std::uint32_t>(static_cast<int>(std::floor(v.x / cellM)) * 73856093) ^
                                   static_cast<std::uint32_t>(static_cast<int>(std::floor(v.z / cellM)) * 19349663);
        // (Params::stand) a stand's merged crown: its wider flame (Draw's)
        const float tipRatio = (v.torchMaxM + kTorchFootShare * H) / H;
        const float merge = v.crownRun ? 1.0f : (standOn && v.sheltered ? TorchMerge(tipRatio) : 0.0f);
        const float crownW = TorchCrownW(H, merge, cellM);
        Cand c;
        c.kind = kTorchKind;
        c.id = idOf(kTorchKind, PlantCellKey(v.x, v.z, cellM));
        c.cd = TorchLightCd(Lcol, v.torchMaxM, H, crownW);
        // a point up its column, on its axis: fix 06's drawn column (TorchColumnOf, bent over by
        // TorchColumnOffset), 0.4 of the way from the crown's foot to its tip as the torch stands now
        const TorchColumn col = TorchColumnOf(H, crownW, tipRatio, wind10, merge);
        const float zc = col.crownBaseM +
                         0.4f * (col.tipM - col.crownBaseM) * std::min(v.torchM / std::max(v.torchMaxM, 0.01f), 1.0f);
        const float off = TorchColumnOffset(col, zc);
        c.x = tx + wdx * off;
        c.z = tz + wdz * off;
        c.y = g0 + zc;
        c.core = std::max(std::max(0.25f * Lcol, 0.5f * crownW), 2.0f);
        // In step with the drawn column's puff (Draw): a bulge that climbs the column (fix 6's follow-up: the
        // column itself no longer stretches), brighter where it is. The light brightens as the bulge passes
        // its point, so its phase lags the crown's foot by the bulge's climb to 0.4 of the tree's full column
        // (a fixed lag: one that followed the growing torch would drag the light's rate down while it grows).
        c.swingHz = ColumnPuffHz(crown, Lnom);
        c.swingPhase = 6.2831853f * (Hash01(cell * 2166136261U + 23U) - c.swingHz * TorchBulgeSec(0.4f * Lnom, Lnom));
        c.swingAmp = kTorchSwing;
        c.fastAmp = 0.04f;
        c.seed = cell * 2654435761U + 5U;
        cands.push_back(c);
    }
    for (const Flare& fl : _flares)
    {
        if (fl.strength <= 0.004f || fl.flameM <= 0.05f)
            continue;
        const Plant& p = fl.p;
        const float dx = p.x - cam.X(), dz = p.z - cam.Z();
        if (dx * dx + dz * dz > kLightReachM * kLightReachM)
            continue;
        const FlareShape s = FlareShapeOf(p.cls, p.h);
        const float width = std::max(2.0f * p.r, 0.5f);
        const float tilt = FlameTiltRad(kFlareWindShare * wind10, std::max(fl.flameM, 0.3f));
        Cand c;
        c.kind = kFlareKind;
        c.id = idOf(kFlareKind, fl.key);
        c.cd = FlareLightCd(fl.flameM, width, tilt);
        c.x = p.x + fl.dirX * std::sin(tilt) * 0.4f * fl.flameM;
        c.z = p.z + fl.dirZ * std::sin(tilt) * 0.4f * fl.flameM;
        c.y = p.y + s.mainFoot0 * p.h + std::cos(tilt) * 0.4f * fl.flameM;
        c.core = std::max(0.4f * fl.flameM, 1.0f);
        // (as its drawn bulge passes the light's point, 0.4 of its full flame up, a fixed lag: Draw's flare loop)
        c.swingHz = ColumnPuffHz(width, s.flameM);
        c.swingPhase = 6.2831853f * (Hash01(fl.key + 41U) - c.swingHz * 0.4f * s.flameM / FeatureRiseMps(s.flameM));
        c.swingAmp = kFlareSwing;
        c.fastAmp = 0.06f;
        c.seed = fl.key * 2246822519U + 9U;
        cands.push_back(c);
    }

    // ---- Object fires (fire-objects): their light ----
    // Each object fire with flames is a light of its own (kObjectLightNits
    // over its flames as drawn: their length times its broad side, leaning at
    // its tilt; a jet kJetLightNits over its body), puffing with its body
    // (ColumnPuffHz of its width), its ground halo beside it; a hot shell's
    // glow a dim one.
    for (const ObjectFire& of : _objectFires)
    {
        if (!of.look)
            continue;
        const bool flame = of.flameM > 0.05f && of.heat > 0.0f;
        if ((!flame && of.glow < 0.02f) ||
            of.shape == ObjectFireShape::Ball) // (a fireball's light is the stock detonation's)
            continue;
        const float dx = of.x - cam.X(), dz = of.z - cam.Z();
        if (dx * dx + dz * dz > kLightReachM * kLightReachM)
            continue;
        const std::uint32_t okey =
            static_cast<std::uint32_t>(of.id * 2654435761ULL) ^ static_cast<std::uint32_t>(of.id >> 29) ^ 0x9e3779b9U;
        const float L = std::max(of.flameM, 0.0f);
        const float width = std::max(2.0f * std::max(of.halfL, of.halfW), 0.5f);
        Cand c;
        c.kind = kObjectKind;
        c.id = idOf(kObjectKind, of.id);
        if (of.shape == ObjectFireShape::Jet && flame)
        {
            c.cd = kJetLightNits * kObjJetWide * L * L * of.heat;
            c.x = of.x + of.jetX * 0.4f * L;
            c.y = of.y + of.jetY * 0.4f * L;
            c.z = of.z + of.jetZ * 0.4f * L;
        }
        else if (flame)
        {
            const float tilt = ObjectFlameTilt(wind10, L);
            c.cd = FlareLightCd(L, width, tilt) * (kObjectLightNits / kFlareLightNits) * (0.3f + 0.7f * of.heat);
            c.x = of.x + wdx * std::sin(tilt) * 0.4f * L;
            c.z = of.z + wdz * std::sin(tilt) * 0.4f * L;
            c.y = of.y + std::cos(tilt) * 0.4f * L;
        }
        else
        {
            c.cd = kObjectGlowCd * of.glow * width;
            c.x = of.x;
            c.z = of.z;
            c.y = of.groundY + 0.5f;
        }
        c.core = std::max(0.4f * L, 1.0f);
        c.swingHz = ColumnPuffHz(width, std::max(of.flameRefM > 0.05f ? of.flameRefM : L, 0.3f));
        c.swingPhase = 6.2831853f * Hash01(okey + 41U);
        c.swingAmp = of.shape == ObjectFireShape::Jet ? 0.1f : kFlareSwing;
        c.fastAmp = 0.06f;
        c.seed = okey * 2246822519U + 11U;
        cands.push_back(c);
        FlameLightCell hc;
        hc.x = of.x;
        hc.z = of.z;
        hc.cd = c.cd * gust * (1.0f + kHaloFastAmp * LightFlicker(t, okey + 1U));
        hc.ember = std::clamp(of.glow, 0.0f, 1.0f);
        _lightCells.push_back(hc);
    }
    // (the inside task) A burning room's light out of each opening: its glow
    // and its flames together (RoomLooks), puffing on its own phase.
    for (const RoomLight& rl : _roomLights)
    {
        const float dx = rl.x - cam.X(), dz = rl.z - cam.Z();
        if (dx * dx + dz * dz > kLightReachM * kLightReachM)
            continue;
        Cand c;
        c.kind = kObjectKind;
        c.id = idOf(kObjectKind, rl.id);
        c.cd = rl.cd;
        c.x = rl.x;
        c.y = rl.y;
        c.z = rl.z;
        c.core = rl.core;
        c.swingHz = rl.hz;
        c.swingPhase = 6.2831853f * Hash01(rl.seed + 41U);
        c.swingAmp = rl.amp;
        c.fastAmp = 0.08f;
        c.seed = rl.seed * 2246822519U + 13U;
        cands.push_back(c);
        FlameLightCell hc;
        hc.x = rl.x;
        hc.z = rl.z;
        hc.cd = c.cd * gust * (1.0f + kHaloFastAmp * LightFlicker(t, rl.seed + 1U));
        hc.ember = 0.0f;
        _lightCells.push_back(hc);
    }
    _stats.lightCells = static_cast<int>(_lightCells.size());
    // The whole fire in reach, for the fill: its candela, centre and spread.
    double tot = 0.0, fx = 0.0, fz = 0.0, f2 = 0.0;
    for (const Cand& c : cands)
    {
        tot += c.cd;
        fx += static_cast<double>(c.cd) * c.x;
        fz += static_cast<double>(c.cd) * c.z;
        f2 += static_cast<double>(c.cd) * (static_cast<double>(c.x) * c.x + static_cast<double>(c.z) * c.z);
    }

    // The pick, with hysteresis.
    std::vector<LightCandidate> pc(cands.size());
    for (std::size_t i = 0; i < cands.size(); ++i)
    {
        const float dx = cands[i].x - cam.X(), dy = cands[i].y - cam.Y(), dz = cands[i].z - cam.Z();
        const float d2 = std::max(dx * dx + dy * dy + dz * dz, kLightNearM * kLightNearM);
        pc[i] = {cands[i].id, cands[i].cd / d2};
    }
    std::uint64_t before[kFireLightsMax];
    std::copy(std::begin(_lightPick.ids), std::end(_lightPick.ids), before);
    _lightPick.Update(pc.data(), static_cast<int>(pc.size()), dt);
    for (std::uint64_t id : _lightPick.ids)
        if (id != 0 && std::find(std::begin(before), std::end(before), id) == std::end(before))
            _stats.lightSwaps++;
    for (Cand& c : cands)
        c.picked = _lightPick.Has(c.id);
    // A picked source whose light has no slot yet waits for one (a fading
    // light frees it: a light is never cut off, so it never steps), the
    // strongest first; meanwhile it lends its power as an unpicked one does,
    // and the fading lights go twice as fast.
    bool scarce = false;
    {
        int open = 0;
        for (int i = 0; i < kLightSlots - 1; ++i)
            open += _lightSlots[i].id == 0 ? 1 : 0;
        std::vector<std::size_t> waiting;
        for (std::size_t i = 0; i < cands.size(); ++i)
        {
            if (!cands[i].picked)
                continue;
            bool has = false;
            for (int k = 0; k < kLightSlots - 1 && !has; ++k)
                has = _lightSlots[k].id == cands[i].id;
            if (!has)
                waiting.push_back(i);
        }
        std::sort(waiting.begin(), waiting.end(),
                  [&](std::size_t a, std::size_t b) { return pc[a].score > pc[b].score; });
        for (std::size_t i : waiting)
        {
            if (open > 0)
                --open;
            else
            {
                cands[i].picked = false;
                scarce = true;
            }
        }
    }

    // A source without a light lends its power to the nearest picked block
    // (any picked light when no block is picked): the light keeps its place
    // and grows its core to cover what it took (at most kLentCoreMaxM).
    constexpr float kLentCoreMaxM = 40.0f;
    struct Lent
    {
        double cd = 0.0, x = 0.0, z = 0.0, r2 = 0.0;
    };
    std::vector<Lent> lent(cands.size());
    for (std::size_t i = 0; i < cands.size(); ++i)
    {
        const Cand& c = cands[i];
        if (c.picked)
            continue;
        int best = -1;
        float bestD = 0.0f;
        for (int pass = 0; pass < 2 && best < 0; ++pass)
            for (std::size_t j = 0; j < cands.size(); ++j)
            {
                if (!cands[j].picked || (pass == 0 && cands[j].kind != kBlockKind))
                    continue;
                const float dx = cands[j].x - c.x, dz = cands[j].z - c.z;
                const float d = dx * dx + dz * dz;
                if (best < 0 || d < bestD)
                {
                    best = static_cast<int>(j);
                    bestD = d;
                }
            }
        if (best < 0)
            continue;
        Lent& l = lent[static_cast<std::size_t>(best)];
        l.cd += c.cd;
        l.x += static_cast<double>(c.cd) * c.x;
        l.z += static_cast<double>(c.cd) * c.z;
        l.r2 += static_cast<double>(c.cd) * (bestD + c.core * c.core);
    }
    for (std::size_t i = 0; i < cands.size(); ++i)
    {
        Cand& c = cands[i];
        const Lent& l = lent[i];
        if (!c.picked || l.cd <= 0.0)
            continue;
        const double all = c.cd + l.cd;
        const double r2 = (static_cast<double>(c.cd) * c.core * c.core + l.r2) / all;
        if (c.kind == kBlockKind)
        {
            c.x = static_cast<float>((static_cast<double>(c.cd) * c.x + l.x) / all);
            c.z = static_cast<float>((static_cast<double>(c.cd) * c.z + l.z) / all);
            c.core = std::clamp(static_cast<float>(std::sqrt(r2)), c.core, kLentCoreMaxM);
            c.spread = std::max(c.spread, c.core);
        }
        c.cd = static_cast<float>(all);
    }

    // The slots: a picked source keeps its light; a new one takes a free
    // slot (there is one: above); a light whose source lost its place fades
    // out; the last slot is the fill's.
    LightSlot& fillSlot = _lightSlots[kLightSlots - 1];
    for (int i = 0; i < kLightSlots - 1; ++i)
        if (_lightSlots[i].id != 0)
            _lightSlots[i].leaving = true;
    for (const Cand& c : cands)
    {
        if (!c.picked)
            continue;
        LightSlot* slot = nullptr;
        for (int i = 0; i < kLightSlots - 1 && !slot; ++i)
            if (_lightSlots[i].id == c.id)
                slot = &_lightSlots[i];
        const bool fresh = slot == nullptr;
        if (!slot)
        {
            for (int i = 0; i < kLightSlots - 1 && !slot; ++i)
                if (_lightSlots[i].id == 0)
                    slot = &_lightSlots[i];
            if (!slot)
                continue;
            slot->id = c.id;
            slot->power = 0.0f;
        }
        slot->leaving = false;
        const float k = fresh ? 1.0f : 1.0f - std::exp(-std::max(dt, 0.0f) / kLightMoveSec);
        slot->x += (c.x - slot->x) * k;
        slot->y += (c.y - slot->y) * k;
        slot->z += (c.z - slot->z) * k;
        slot->core += (c.core - slot->core) * k;
        slot->spread += (c.spread - slot->spread) * k;
        slot->swingHz = c.swingHz;
        slot->swingPhase = c.swingPhase;
        slot->swingAmp = c.swingAmp;
        slot->fastAmp = c.fastAmp;
        slot->slowAmp = c.slowAmp;
        slot->seed = c.seed;
        slot->slowSeed = c.slowSeed;
        slot->power = LightFollow(slot->power, c.cd, dt, kLightAttackSec, kLightReleaseSec);
    }
    // The fill: the lit smoke over the fire, downwind of its centre.
    {
        LightSlot& s = fillSlot;
        constexpr float kFillFollowSec = 3.0f;
        const float target = static_cast<float>(kFillShare * tot);
        if (tot > 1.0)
        {
            const double cx = fx / tot, cz = fz / tot;
            const float rms = static_cast<float>(std::sqrt(std::max(f2 / tot - cx * cx - cz * cz, 0.0)));
            const float px = static_cast<float>(cx) + wdx * kFillDownwindM;
            const float pz = static_cast<float>(cz) + wdz * kFillDownwindM;
            const float py = (GLandscape ? GLandscape->SurfaceY(px, pz) : cam.Y()) + kFillHeightM;
            const float core = kFillCoreMinM + 0.5f * rms;
            const bool fresh = s.id == 0;
            const float k = fresh ? 1.0f : 1.0f - std::exp(-std::max(dt, 0.0f) / kFillFollowSec);
            s.id = idOf(kFillKind, 1);
            s.leaving = false;
            s.x += (px - s.x) * k;
            s.y += (py - s.y) * k;
            s.z += (pz - s.z) * k;
            s.core += (core - s.core) * k;
            s.spread = 0.0f;
            s.slowAmp = kFillSlowAmp;
            s.slowSeed = 0x5bd1e995U;
        }
        if (s.id != 0)
            s.power = LightFollow(s.power, tot > 1.0 ? target : 0.0f, dt, kFillFollowSec, kFillFollowSec);
        _stats.fillCd = s.power;
    }
    // Light them; a fading light that has all but gone frees its slot. The
    // fill goes last, with the flicker of the lights it is lit by.
    _stats.lightsPicked = _stats.lightsFading = 0;
    _stats.lightCd = static_cast<float>(tot);
    int used = 0;
    double modSum = 0.0, modPower = 0.0;
    for (int i = 0; i < kLightSlots; ++i)
    {
        LightSlot& s = _lightSlots[i];
        if (s.id == 0)
            continue;
        const bool fill = i == kLightSlots - 1;
        if (s.leaving)
        {
            s.power =
                LightFollow(s.power, 0.0f, dt, kLightAttackSec, scarce ? 0.5f * kLightReleaseSec : kLightReleaseSec);
            if (s.power < std::max(10.0f, 0.002f * static_cast<float>(tot)))
            {
                s.handle.Release();
                s = LightSlot{};
                continue;
            }
            _stats.lightsFading++;
        }
        else if (i < kLightSlots - 1)
            _stats.lightsPicked++;
        float mod = fill ? (modPower > 0.0 ? static_cast<float>(modSum / modPower) : gust) : gust;
        if (s.swingAmp > 0.0f)
            mod *= 1.0f + s.swingAmp * std::sin(6.2831853f * s.swingHz * t + s.swingPhase);
        if (s.fastAmp > 0.0f)
            mod *= 1.0f + s.fastAmp * LightFlicker(t, s.seed);
        if (s.slowAmp > 0.0f)
            mod *= 1.0f + s.slowAmp * LightNoise(t, fill ? 0.2f : kLightSlowRate, s.slowSeed);
        if (!fill)
        {
            modSum += static_cast<double>(s.power) * mod;
            modPower += s.power;
        }
        const float p[3] = {s.x, s.y, s.z};
        const float range = std::clamp(std::sqrt(std::max(s.power, 0.0f) / kLightRangeLux), 60.0f, kLightRangeMaxM);
        s.handle.Set(lighting::CombatLightKind::Wildfire, p, std::max(s.power * mod, 0.0f));
        s.handle.SetShape(s.core, range, s.spread);
        ++used;
    }
    _stats.lights = used;
    // (crown round 2, a measuring aid) the lights' lux on the player's chest
    // (the shaders' falloff: power over core^2 + d^2 inside its window)
    _stats.luxPlayer = 0.0f;
    if (GLOB_WORLD && GLOB_WORLD->PlayerOn())
    {
        const Vector3 pp = GLOB_WORLD->PlayerOn()->Position();
        double e = 0.0;
        for (const LightSlot& s : _lightSlots)
        {
            if (s.id == 0 || s.power <= 0.0f)
                continue;
            const float dx = s.x - pp.X(), dy = s.y - (pp.Y() + 1.3f), dz = s.z - pp.Z();
            const float d2 = dx * dx + dy * dy + dz * dz;
            const float range = std::clamp(std::sqrt(s.power / kLightRangeLux), 60.0f, kLightRangeMaxM);
            if (d2 >= range * range)
                continue;
            const float x = d2 / (range * range);
            const float win = (1.0f - x * x) * (1.0f - x * x);
            e += static_cast<double>(s.power) * win / (s.core * s.core + d2);
        }
        _stats.luxPlayer = static_cast<float>(e);
    }
    if (const LightSun* sun = GLOB_SCENE ? GLOB_SCENE->MainLight() : nullptr)
        _stats.sunDeg = std::asin(std::clamp(-sun->Direction().Y(), -1.0f, 1.0f)) * 57.29578f;
}

namespace
{
// ---- The sparks' sources (FireWorld::EmitSparks; the laws are FireSparks.hpp's) ----
// fireSpreadSet "flames" (the old ember budget, default kSparkBudgetRef)
// scales every count: kSparkBudgetRef makes the consult's.
constexpr float kSparkBudgetRef = 60.0f;
// A front's sparks are born along its tongues' axes, between kFrontBirthLo
// and kFrontBirthHi of the way to the tip (kFrontBirthTries tries each for a
// flaming point of the cell).
constexpr float kFrontBirthLo = 0.15f, kFrontBirthHi = 0.9f;
constexpr int kFrontBirthTries = 8;
// A flare's: from its body between kFlareBirthLo and kFlareBirthHi of the
// plant's height, its burst at the whoomp (kFlareBurstAt of its rise); all
// made out to kFlareSparkFullM, none past kFlareSparkMaxM (a flaring thicket
// reads to about a kilometre by day, its single sparks far less).
constexpr float kFlareBirthLo = 0.3f, kFlareBirthHi = 1.0f, kFlareBurstAt = 0.66f;
constexpr float kFlareSparkFullM = 100.0f, kFlareSparkMaxM = 600.0f;
// A torch's: torn off the crown and the column's lower part, on fix 6's
// drawn column (TorchColumnOf: its axis bent over by TorchColumnOffset,
// within TorchColumnRadius of it), from the crown's foot up to
// kTorchBirthReach of the column as it stands now (more low: the share
// squared); more leave with each puff of the column (kTorchPuffPeak times at
// a puff's peak at the crown, kTorchPuffLow at its trough, as the puff
// squared, over their mean), and up the column more are born where the
// bulge is now (06b's TorchBulgeSec: kTorchBulgeTries draws, each kept by
// the bulge's own weight there); the count follows the torch's own flame as
// (now / peak)^kTorchEnvPow.
constexpr float kTorchBirthReach = 0.6f, kTorchPuffPeak = 1.7f, kTorchPuffLow = 0.3f, kTorchEnvPow = 1.5f;
constexpr int kTorchBulgeTries = 4;
SparkKind SparkKindOf(PlantClass c)
{
    switch (c)
    {
        case PlantClass::Leafy:
            return SparkKind::Leafy;
        case PlantClass::Reed:
            return SparkKind::Reed;
        case PlantClass::Olive:
            return SparkKind::Olive;
        default:
            return SparkKind::Thicket;
    }
}
} // namespace

void FireWorld::EmitSparks(float dt, const std::vector<BurningView>& views, Vector3Par cam, float wx, float wz)
{
    const auto t0 = Clock::now();
    const float cellM = _grid->GetParams().cellM;
    const float wind10 = std::sqrt(wx * wx + wz * wz);
    const float wdx = wind10 > 0.01f ? wx / wind10 : 0.0f, wdz = wind10 > 0.01f ? wz / wind10 : 1.0f;
    const float scale = std::max(_flameBudget, 0.0f) / kSparkBudgetRef;
    const float t = static_cast<float>(std::fmod(_clock, 3600.0));
    auto ground = [](float x, float z, float y) { return GLandscape ? GLandscape->SurfaceY(x, z) : y; };
    auto distTo = [&](float x, float z)
    {
        const float dx = x - cam.X(), dz = z - cam.Z();
        return std::sqrt(dx * dx + dz * dz);
    };
    auto count = [&](float expected)
    {
        const float whole = std::floor(expected);
        return static_cast<int>(whole) + (_sparks.Uniform() < expected - whole ? 1 : 0);
    };
    float frontM = 0.0f;
    if (scale > 0.0f && dt > 0.0f)
    {
        // The fronts: a live cell whose leading edge is in it (one lit all at
        // once while its band burns) is cellM metres of front, its sparks
        // FrontSparksPerM of its flame now (more near the eye), each born on
        // a flaming point of the cell along its tongue's axis.
        const SparkKindShape front = SparkKindShapeOf(SparkKind::Front);
        for (const BurningView& v : views)
        {
            if (v.model == 0 || v.strength <= 0.0f || v.flameM < 0.1f || v.age < 0.0f)
                continue;
            const bool onFront =
                v.crossSec > 0.0f ? v.age < v.crossSec : v.age < DrawResidenceSec(v.model, v.residenceSec);
            if (!onFront)
                continue;
            const float d = distTo(v.x, v.z);
            if (d < kFrontSparkFullM)
                frontM += cellM;
            const float keep = SparkKeep(d, kFrontSparkFullM, kFrontSparkMaxM);
            if (keep <= 0.0f)
                continue;
            const float lifeK = FrontSparkLifeScale(v.flameM);
            const float perSec =
                cellM * FrontSparksPerM(v.flameM) * SparkNearBoost(d) / std::max(SparkMeanLifeSec(front) * lifeK, 0.1f);
            const int n = count(perSec * dt * keep * scale);
            const float midflame = (v.sheltered ? 0.15f : Model(v.model).waf) * wind10;
            for (int i = 0; i < n; ++i)
            {
                float ox = 0.0f, oz = 0.0f, share = 0.0f;
                for (int tries = 0; tries < kFrontBirthTries && share <= 0.05f; ++tries)
                {
                    ox = (_sparks.Uniform() - 0.5f) * cellM;
                    oz = (_sparks.Uniform() - 0.5f) * cellM;
                    const PartFlame pf = SurfacePart(v, ox, oz, cellM);
                    share = pf.heat > 0.05f ? pf.length : 0.0f;
                }
                if (share <= 0.05f)
                    continue;
                const float L = std::max(0.2f, v.flameMaxM * share);
                const float tilt = FlameTiltRad(midflame, L);
                const float fx = v.x + ox, fz = v.z + oz;
                const float gy = ground(fx, fz, v.y);
                const float up = kFrontBirthLo + (kFrontBirthHi - kFrontBirthLo) * _sparks.Uniform();
                SparkBirth b;
                b.kind = SparkKind::Front;
                b.x = fx + wdx * L * std::sin(tilt) * up;
                b.z = fz + wdz * L * std::sin(tilt) * up;
                b.y = gy + L * std::cos(tilt) * up;
                b.groundY = gy;
                b.tipY = gy + L * std::cos(tilt);
                b.riseMps = SparkRiseMps(L);
                const float u = wind10 * SparkWindShare(b.y - gy);
                b.vx = wdx * u;
                b.vz = wdz * u;
                b.vy = b.riseMps;
                b.weight = 1.0f / keep;
                b.lifeScale = lifeK;
                _sparks.Emit(b, 1);
            }
        }
        // The plants flaring: a burst of FlareSparkPeak at the whoomp (over
        // the kind's burstSec), and a thin stream (its streamShare of that
        // in the air, by the flare's strength) all through it.
        for (const Flare& fl : _flares)
        {
            if (fl.strength <= 0.004f || fl.flameM <= 0.05f)
                continue;
            const Plant& p = fl.p;
            const float d = distTo(p.x, p.z);
            const float keep = SparkKeep(d, kFlareSparkFullM, kFlareSparkMaxM);
            if (keep <= 0.0f)
                continue;
            const FlareShape s = FlareShapeOf(p.cls, p.h);
            const SparkKind kind = SparkKindOf(p.cls);
            const SparkKindShape k = SparkKindShapeOf(kind);
            const float peak = FlareSparkPeak(kind, s.flameM);
            const float a = static_cast<float>(_clock - fl.start);
            const float burstAt = kFlareBurstAt * s.peakSec;
            float perSec = k.streamShare * peak * fl.strength / std::max(SparkMeanLifeSec(k), 0.1f);
            if (a >= burstAt && a < burstAt + k.burstSec)
                perSec += peak / k.burstSec;
            const float L = std::max(fl.flameM, 0.3f);
            const float tilt = FlameTiltRad(kFlareWindShare * wind10, L);
            SparkBirth b;
            b.kind = kind;
            b.x = p.x;
            b.z = p.z;
            b.spreadXZ = 2.0f * std::max(p.r, 0.3f);
            b.y = p.y + kFlareBirthLo * p.h;
            b.spreadY = (kFlareBirthHi - kFlareBirthLo) * p.h;
            b.groundY = p.y;
            b.tipY = p.y + std::max(p.h, s.mainFoot1 * p.h + L * std::cos(tilt));
            b.riseMps = SparkRiseMps(L);
            const float u = wind10 * SparkWindShare(0.6f * p.h);
            b.vx = wdx * u;
            b.vz = wdz * u;
            b.vy = b.riseMps;
            b.weight = 1.0f / keep;
            _sparks.EmitExpected(b, perSec * dt * keep * scale);
        }
        // The torching crowns: a stream of TorchSparkPeak at the torch's
        // peak, more with each puff of the column (ColumnPuffHz, the drawn
        // column's own phase), torn off the crown and the column's lower
        // part on fix 6's drawn column, more where its bulge is now.
        const SparkKindShape torch = SparkKindShapeOf(SparkKind::Torch);
        const float puffMean = kTorchPuffLow + (kTorchPuffPeak - kTorchPuffLow) * 0.375f; // sin-squared's mean
        for (const BurningView& v : views)
        {
            if (v.torchM <= 0.05f)
                continue;
            const float tx = v.x + v.treeOX, tz = v.z + v.treeOZ;
            const float d = distTo(tx, tz);
            const float keep = SparkKeep(d, kTorchSparkFullM, kTorchSparkMaxM);
            if (keep <= 0.0f)
                continue;
            const float H = std::max(v.treeH, 1.0f);
            const float crown = kTorchCrownShare * H;
            const float env = std::clamp(v.torchM / std::max(v.torchMaxM, 0.01f), 0.0f, 1.0f);
            const float Lnom = std::max(0.5f, (kTorchRatio - kTorchFootShare) * H);
            const std::uint32_t cell =
                static_cast<std::uint32_t>(static_cast<int>(std::floor(v.x / cellM)) * 73856093) ^
                static_cast<std::uint32_t>(static_cast<int>(std::floor(v.z / cellM)) * 19349663);
            const float puffHz = ColumnPuffHz(crown, Lnom);
            const float puffPhase = 6.2831853f * Hash01(cell * 2166136261U + 23U);
            // the puff s metres up the column now (the bulge climbing it), as Draw's torch block puffs
            auto puffAt = [&](float sAlong)
            { return 0.5f + 0.5f * std::sin(6.2831853f * puffHz * (t - TorchBulgeSec(sAlong, Lnom)) + puffPhase); };
            const float puff = puffAt(0.0f);
            const float puffK = (kTorchPuffLow + (kTorchPuffPeak - kTorchPuffLow) * puff * puff) / puffMean;
            const float perSec = TorchSparkPeak(v.torchMaxM) * std::pow(env, kTorchEnvPow) * puffK /
                                 std::max(SparkMeanLifeSec(torch), 0.1f);
            const int n = count(perSec * dt * keep * scale);
            if (n <= 0)
                continue;
            // fix 6's column (its tip ratio as Draw's torch block eased it, read only)
            float tipRatio = (v.torchMaxM + kTorchFootShare * H) / H;
            const auto rit = _after.find(PlantCellKey(v.x, v.z, cellM));
            if (rit != _after.end() && rit->second.torchTip > 0.0f)
                tipRatio = rit->second.torchTip;
            const TorchColumn col = TorchColumnOf(H, crown, tipRatio, wind10);
            const float cl = std::cos(col.tilt);
            const float g0 = ground(tx, tz, v.y);
            // the column as it stands now: lit from the crown's foot up to its tip times env
            const float topM = col.crownBaseM + (col.tipM - col.crownBaseM) * env;
            const float rise = SparkRiseMps((topM - col.crownBaseM) / std::max(cl, 0.2f));
            for (int i = 0; i < n; ++i)
            {
                float zM = col.crownBaseM, wBest = -1.0f;
                for (int k = 0; k < kTorchBulgeTries; ++k)
                {
                    const float q = _sparks.Uniform();
                    const float z = col.crownBaseM + kTorchBirthReach * (topM - col.crownBaseM) * q * q;
                    const float pz = puffAt((z - col.crownBaseM) / std::max(cl, 0.2f));
                    const float w = kTorchPuffLow + (kTorchPuffPeak - kTorchPuffLow) * pz * pz;
                    if (w > wBest)
                    {
                        wBest = w;
                        zM = z;
                    }
                    if (_sparks.Uniform() * kTorchPuffPeak < w)
                        break;
                }
                const float lean = TorchColumnOffset(col, zM);
                const float rr = TorchColumnRadius(col, zM) * std::sqrt(_sparks.Uniform());
                const float ang = 6.2831853f * _sparks.Uniform();
                SparkBirth b;
                b.kind = SparkKind::Torch;
                b.x = tx + wdx * lean + std::cos(ang) * rr;
                b.z = tz + wdz * lean + std::sin(ang) * rr;
                b.y = g0 + zM;
                b.spreadY = 0.5f;
                b.groundY = g0;
                b.tipY = g0 + topM;
                b.riseMps = rise;
                const float u = wind10 * SparkWindShare(b.y - g0);
                b.vx = wdx * u;
                b.vz = wdz * u;
                b.vy = rise;
                b.weight = 1.0f / keep;
                _sparks.Emit(b, 1);
            }
        }
        // ---- Object fires (fire-objects): their sparks ----
        // sparkRate a second from its flames (a jet's along it, as a torch's), born through their lower body.
        for (const ObjectFire& of : _objectFires)
        {
            if (of.sparkRate <= 0.0f || of.flameM < 0.1f || of.heat <= 0.0f)
                continue;
            const float keep = SparkKeep(distTo(of.x, of.z), kTorchSparkFullM, kTorchSparkMaxM);
            if (keep <= 0.0f)
                continue;
            const bool jet = of.shape == ObjectFireShape::Jet;
            const int n = count(of.sparkRate * dt * keep * scale);
            for (int i = 0; i < n; ++i)
            {
                SparkBirth b;
                b.kind = jet ? SparkKind::Torch : SparkKind::Thicket;
                float px = of.x, pz = of.z;
                if (!jet)
                    ObjectFootPoint(of, 0.0f, _objLookRand, px, pz);
                const float up = of.flameM * (jet ? _sparks.Uniform() : 0.15f + 0.5f * _sparks.Uniform());
                b.x = px + (jet ? of.jetX * up : 0.0f);
                b.z = pz + (jet ? of.jetZ * up : 0.0f);
                b.y = of.y + (jet ? of.jetY * up : up);
                b.spreadXZ = jet ? 0.6f : 0.5f;
                b.spreadY = 0.4f;
                b.groundY = of.groundY;
                b.tipY = of.y + of.flameM * (jet ? std::max(of.jetY, 0.3f) : 1.0f);
                b.riseMps = SparkRiseMps(of.flameM) * (jet ? kObjJetRise : 1.0f);
                const float u = wind10 * SparkWindShare(b.y - of.groundY);
                b.vx = wdx * u;
                b.vz = wdz * u;
                b.vy = b.riseMps;
                b.weight = 1.0f / keep;
                _sparks.Emit(b, 1);
            }
        }
    }
    _sparkFrontM = frontM;
    const float night =
        GLOB_SCENE && GLOB_SCENE->MainLight() ? std::clamp(GLOB_SCENE->MainLight()->NightEffect(), 0.0f, 1.0f) : 0.0f;
    _sparkGlareM = kSparkGlareM * night;
    _sparks.Step(dt, wx, wz, [](float x, float z) { return GLandscape ? GLandscape->SurfaceY(x, z) : 0.0f; });
    _sparks.BuildPoints();
    _stats.flamePuffs = static_cast<int>(std::min<long long>(_sparks.Made(), 0x7fffffff));
    _msSparks = MsSince(t0);
    _msSparksMax = std::max(_msSparksMax, _msSparks);
}

// The plume (the realism audit's fix 2): the smoke of every burning cell,
// flaring plant and fresh burnt cell (as the smoke field's sources: the fuel
// burnt times the smoke a fuel makes) leaves as puffs (Smokes.hpp PlumePuff)
// that follow the bent-over plume of the whole fire's heat (FirePlume.hpp),
// a torching crown's from its flame's top on its own crown's heat. The puffs
// carry the source's smoke between them, so the plume is as dense as the
// fire makes it however many are drawn; fewer and larger ones while the fire
// is small on the screen.
void FireWorld::EmitPlume(float dt, const std::vector<BurningView>& views, Vector3Par cam, float wx, float wz)
{
    const float cellM = _grid->GetParams().cellM;
    const float w10 = std::sqrt(wx * wx + wz * wz);
    const float dirX = w10 > 1e-3f ? wx / w10 : 0.0f, dirZ = w10 > 1e-3f ? wz / w10 : 1.0f;
    // The sources, the fire's heat and its width across the wind.
    _plumeSrc.clear();
    float heatKw = 0.0f, smoke = 0.0f;
    float acrossMin = 1e30f, acrossMax = -1e30f;
    float bx0 = 1e30f, bz0 = 1e30f, bx1 = -1e30f, bz1 = -1e30f;
    auto add = [&](const PlumeSource& s)
    {
        if (s.smoke <= 0.0f)
            return;
        _plumeSrc.push_back(s);
        smoke += s.smoke;
        const float across = -dirZ * s.x + dirX * s.z;
        acrossMin = std::min(acrossMin, across);
        acrossMax = std::max(acrossMax, across);
        bx0 = std::min(bx0, s.x);
        bz0 = std::min(bz0, s.z);
        bx1 = std::max(bx1, s.x);
        bz1 = std::max(bz1, s.z);
    };
    // A cell's heat (kW) at full strength: its fireline intensity times its
    // width over the share of its life it flames.
    auto cellHeatKw = [&](const BurningView& v)
    {
        const float depth = cellM + std::max(v.rateMps, 0.0f) * std::max(v.residenceSec, 0.0f);
        return std::max(v.intensityKwM, 0.0f) * cellM * cellM / std::max(depth, 1.0f);
    };
    for (const BurningView& v : views)
    {
        if (v.strength <= 0.0f)
            continue;
        const bool woody = v.model >= 4;
        const float heat = v.strength * cellHeatKw(v);
        // The surface fire.
        PlumeSource s;
        s.x = v.x;
        s.z = v.z;
        s.y = v.y;
        s.smoke = 0.001f * heat * (woody ? kPlumeSmokeWoody : 1.0f);
        s.woody = woody ? 1.0f : 0.0f;
        s.baseM = 0.5f * v.strength * v.flameM;
        s.jitterM = 0.5f * cellM;
        s.cell = &v;
        add(s);
        heatKw += heat;
        // A torching crown: its own smoke from its flame's top, on its own heat.
        if (v.torching && v.torchM > 0.0f)
        {
            PlumeSource t;
            t.x = v.x + v.treeOX;
            t.z = v.z + v.treeOZ;
            t.y = v.y;
            t.torchMW = kPlumeTorchMW * std::clamp(v.torchM / std::max(v.torchMaxM, 1.0f), 0.05f, 1.0f);
            t.smoke = t.torchMW * kPlumeSmokeCrown;
            t.woody = 1.0f;
            t.baseM = v.treeH + 0.5f * v.torchM;
            t.jitterM = 2.0f;
            add(t);
        }
    }
    // The plants flaring: their own smoke from their top, their heat from
    // their flame (Byram inverted: I = (L / 0.0775)^(1 / 0.46)) over their width.
    for (const Flare& fl : _flares)
    {
        if (fl.strength <= 0.0f || fl.flameM <= 0.0f)
            continue;
        const float woody = FlareShapeOf(fl.p.cls, fl.p.h).woody;
        const float heat = fl.strength * std::pow(fl.flameM / 0.0775f, 1.0f / 0.46f) * std::max(2.0f * fl.p.r, 1.0f);
        PlumeSource s;
        s.x = fl.p.x;
        s.z = fl.p.z;
        s.y = fl.p.y;
        s.smoke = 0.001f * heat * (1.0f + (kPlumeSmokeWoody - 1.0f) * woody);
        s.woody = woody;
        s.baseM = fl.p.h;
        s.jitterM = fl.p.r;
        add(s);
        heatKw += heat;
    }
    // (fire-objects; followups) The object fires' smoke is not here: each
    // burning object has its own column on its own budget (EmitObjectPlumes).
    // The fresh burnt ground: thin white smoke (grey from litter and wood),
    // kAfterSmokeShare of its flaming smoke dying away (as the smoke field's).
    for (const auto& [key, r] : _after)
    {
        const BurningView& v = r.v;
        const float since = static_cast<float>(_clock - r.caught) - 0.5f * v.crossSec - r.trDraw;
        const bool wood = v.model >= 4;
        const float fade = since > 0.0f ? std::exp(-since / (wood ? kAfterSmokeTimberSec : kAfterSmokeSec)) : 0.0f;
        if (fade < 0.01f)
            continue;
        PlumeSource s;
        s.x = v.x;
        s.z = v.z;
        s.y = v.y;
        s.smoke = 0.001f * kAfterSmokeShare * cellHeatKw(v) * (wood ? kPlumeSmokeWoody : 1.0f) * fade;
        s.woody = wood ? 0.3f : 0.0f;
        s.baseM = 0.3f;
        s.jitterM = 0.5f * cellM;
        add(s);
    }
    const float ease = dt > 0.0f ? 1.0f - std::exp(-dt / kPlumeHeatEaseSec) : 0.0f;
    _plumeMW += (heatKw / 1000.0f - _plumeMW) * (_plumeMW <= 0.0f ? 1.0f : ease);
    _plumeSmoke = smoke;
    _plumeWidth = acrossMax >= acrossMin ? std::max(acrossMax - acrossMin + cellM, cellM) : 0.0f;

    // The flames' light on the puffs: heat by smoke block, eased.
    if (_smoke.Valid())
    {
        const int n = _smoke.nx * _smoke.nz;
        if (_glowX0 != _smoke.x0 || _glowZ0 != _smoke.z0 || _glowNX != _smoke.nx || _glowNZ != _smoke.nz)
        {
            std::vector<float> heat(n, 0.0f), y(n, 0.0f);
            for (int k = 0; k < n; ++k)
            {
                const int bx = _smoke.x0 + k % _smoke.nx, bz = _smoke.z0 + k / _smoke.nx;
                const int gx = bx - _glowX0, gz = bz - _glowZ0;
                y[k] = _smoke.ground[k];
                if (gx >= 0 && gz >= 0 && gx < _glowNX && gz < _glowNZ)
                {
                    heat[k] = _glowHeat[gz * _glowNX + gx];
                    y[k] = _glowY[gz * _glowNX + gx];
                }
            }
            _glowHeat.swap(heat);
            _glowY.swap(y);
            _glowX0 = _smoke.x0;
            _glowZ0 = _smoke.z0;
            _glowNX = _smoke.nx;
            _glowNZ = _smoke.nz;
        }
        std::vector<float> heat(n, 0.0f), hy(n, 0.0f);
        auto put = [&](float x, float z, float h, float y)
        {
            const int bx = SmokeField::Block(x), bz = SmokeField::Block(z);
            if (h <= 0.0f || !_smoke.In(bx, bz))
                return;
            const int k = _smoke.Idx(bx, bz);
            heat[k] += h;
            hy[k] += h * y;
        };
        for (const BurningView& v : views)
        {
            put(v.x, v.z, v.strength * v.flameM, v.y + 0.4f * v.flameM);
            if (v.torching && v.torchM > 0.0f)
                put(v.x + v.treeOX, v.z + v.treeOZ, kPlumeTorchGlow * v.torchM, v.y + v.treeH);
        }
        for (const Flare& fl : _flares)
            put(fl.p.x, fl.p.z, FlareHeat(fl, cellM), fl.p.y + 0.5f * fl.p.h);
        // (fire-objects) the object fires light their own smoke
        for (const ObjectFire* ofp : _drawObj)
            if (const ObjectFire& of = *ofp; of.flameM > 0.05f)
                put(of.x, of.z,
                    2.0f * of.heat * of.flameM * std::max(2.0f * std::max(of.halfL, of.halfW), 1.0f) / cellM,
                    of.y + 0.5f * of.flameM);
        const float glowEase = dt > 0.0f ? 1.0f - std::exp(-dt / kPlumeGlowEaseSec) : 0.0f;
        for (int k = 0; k < n; ++k)
        {
            _glowHeat[k] += (heat[k] - _glowHeat[k]) * glowEase;
            if (heat[k] > 0.0f)
                _glowY[k] = hy[k] / heat[k];
        }
    }

    // The puffs: how many, and how large.
    _plumeRate = 0.0f;
    LODShapeWithShadow* shape = GLOB_SCENE->Preloaded(CloudletBasic);
    // (followups) the object fires' own columns first, on their own budget
    if (shape && dt > 0.0f)
    {
        EmitObjectPlumes(dt, cam, w10, dirX, dirZ, shape);
        EmitRoomSmoke(dt, cam, w10, dirX, dirZ, shape);
    }
    if (!shape || _plumeSrc.empty() || smoke <= 0.0f || dt <= 0.0f)
        return;
    // The fire's size on the screen: born puffs at least kPlumeMinPx across.
    const Camera& camera = *GLOB_SCENE->GetCamera();
    const float nx = std::clamp(cam.X(), bx0, bx1), nz = std::clamp(cam.Z(), bz0, bz1);
    const float dCam = std::max(std::sqrt((cam.X() - nx) * (cam.X() - nx) + (cam.Z() - nz) * (cam.Z() - nz)), 1.0f);
    const float pxPerM = 0.5f * static_cast<float>(GEngine ? GEngine->Width() : 1920) / (dCam * camera.Left());
    _plumeLod = std::clamp(kPlumeMinPx / std::max(kPlumeBornM * pxPerM, 1e-3f), 1.0f, kPlumeLodMax);
    const float rate =
        std::max(kPlumeRateMin, _smokeBudget * std::min(1.0f, smoke / kPlumeSmokeFull)) / (_plumeLod * _plumeLod);
    _plumeRate = rate;
    _smokeCredit = std::min(_smokeCredit + rate * dt, 2.0f + 0.5f * rate);
    if (_smokeCredit < 1.0f)
        return;
    // A source is picked by the square root of its smoke, kPlumeNearBoost
    // times more often near the eye, and its puff carries its smoke over the
    // chance it had (smoke / (rate x chance)), so the plume keeps the fire's
    // smoke: a weak source (a flank, fresh burnt ground) sends more puffs, each
    // thinner, and the smoke round the eye is finer. A puff is born as wide as
    // kPlumeSpacingFill of the gap the wind leaves between its source's puffs
    // (at least kPlumeBornM, at most kPlumeBornMaxM), so a source's smoke is a
    // stream, never a row of discs: thin smoke from a weak source comes as wide
    // faint puffs.
    _plumeCum.resize(_plumeSrc.size());
    float cum = 0.0f;
    for (std::size_t i = 0; i < _plumeSrc.size(); ++i)
    {
        PlumeSource& s = _plumeSrc[i];
        const float d = std::sqrt((s.x - cam.X()) * (s.x - cam.X()) + (s.z - cam.Z()) * (s.z - cam.Z()));
        s.pick = std::sqrt(s.smoke) * (1.0f + kPlumeNearBoost * (1.0f - PlumeSmooth(kPlumeNearM, kPlumeNearEndM, d)));
        _plumeCum[i] = (cum += s.pick);
    }
    const PlumeLaw lineLaw = MakePlumeLaw(_plumeMW, w10, 0.0f, true);
    const float perMetre = rate / std::max(w10, 1.0f);
    const float acrossMid = 0.5f * (acrossMin + acrossMax);
    const float t = static_cast<float>(_clock);
    auto wander = [&](float pa, float pb)
    { return 0.7f * std::sin(6.2831853f * t / pa + 1.3f) + 0.3f * std::sin(6.2831853f * t / pb + 4.1f); };
    const float wanderSide = wander(kPlumeWanderSec[0], kPlumeWanderSec[1]);
    const float wanderUp = wander(kPlumeWanderSec[2], kPlumeWanderSec[3]);
    while (_smokeCredit >= 1.0f)
    {
        _smokeCredit -= 1.0f;
        const float r = GFxRandGen.RandomValue() * cum;
        const std::size_t i = std::min<std::size_t>(
            std::lower_bound(_plumeCum.begin(), _plumeCum.end(), r) - _plumeCum.begin(), _plumeSrc.size() - 1);
        const PlumeSource& s = _plumeSrc[i];
        // Where it leaves: a surface cell's smoke only where its front has reached.
        float ox = 0.0f, oz = 0.0f;
        for (int tries = 0; tries < 3; ++tries)
        {
            ox = (GFxRandGen.RandomValue() * 2.0f - 1.0f) * s.jitterM;
            oz = (GFxRandGen.RandomValue() * 2.0f - 1.0f) * s.jitterM;
            if (!s.cell || PartStrength(*s.cell, ox, oz, cellM) > 0.05f)
                break;
            if (tries == 2)
                ox = oz = 0.0f;
        }
        const float px = s.x + ox, pz = s.z + oz;
        PlumePuffSpec spec;
        spec.source = Vector3(px, GLandscape ? GLandscape->SurfaceY(px, pz) : s.y, pz);
        spec.windX = dirX;
        spec.windZ = dirZ;
        const PlumeLaw law = s.torchMW > 0.0f ? MakePlumeLaw(s.torchMW, w10, s.baseM, false)
                                              : PlumeLaw{lineLaw.riseK, lineLaw.finalX, s.baseM, lineLaw.hugM};
        spec.riseK = law.riseK;
        spec.finalX = law.finalX;
        spec.baseM = law.baseM;
        spec.hugM = law.hugM;
        const float chance = std::max(s.pick, 1e-6f) / cum;
        const float gap = kPlumeLowWind * std::max(w10, 1.0f) / (rate * chance);
        spec.bornM = std::clamp(kPlumeSpacingFill * gap, kPlumeBornM * _plumeLod, kPlumeBornMaxM) *
                     (0.8f + 0.4f * GFxRandGen.RandomValue()) * (s.torchMW > 0.0f ? kPlumeTorchBorn : 1.0f);
        spec.perMetre = perMetre;
        spec.mass = s.smoke / (rate * chance);
        spec.load = smoke / std::max(w10, 1.0f);
        spec.opticK = kPlumeOpticK;
        spec.widthM = std::max(_plumeWidth, 2.0f * spec.bornM);
        spec.acrossM = -dirZ * px + dirX * pz - acrossMid;
        spec.lateral = GFxRandGen.RandomValue() + GFxRandGen.RandomValue() - 1.0f;
        spec.vertical = 0.65f * GFxRandGen.RandomValue() + 0.35f * GFxRandGen.RandomValue();
        spec.draw = GFxRandGen.RandomValue();
        spec.woody = s.woody;
        spec.meanderSide = wanderSide;
        spec.meanderUp = wanderUp;
        spec.lifeSec = kPlumeLifeSec;
        GLOB_WORLD->AddCloudlet(new PlumePuff(shape, spec));
        _stats.smokePuffs++;
        _plumeBorn++;
    }
}

// ---- (followups) The object fires' own columns ----
// Each burning object's smoke (its parts' together: a wreck's body, pool and
// jets, a building's) rises as its own column on its own budget
// (FirePlume.hpp PlanObjectColumn), never a share of the grass fire's puffs,
// as its flames have their own reserve (kObjSheetReserve): a burning house,
// wreck or tanker stands under its own column whatever the grass fire round
// it does. All the columns together send at most kObjPlumeRateMax puffs a
// second (each column's puffs born larger when that cuts them). Its puffs
// leave nearer its middle than the grass fire's (kObjPuffCore of the plume's
// spread across and through it: one coherent column, not a scatter of round
// puffs with sky between them) and live kObjPuffLifeSec (its far end, about
// a kilometre downwind in a strong wind, merges into the haze). Their cost is
// their fill, which goes with their cover (FirePlume.hpp kObjPuffOverlap) and
// their length, not their count (fewer puffs are born larger): a worst-day
// village's eight to a dozen columns at 40 min cost about 9 ms of GPU a frame
// from the helicopter with 1.6 behind each other for 150 s (the followups'
// story); these bounds are the compromise.
constexpr float kObjPlumeRateMax = 36.0f, kObjPuffCore = 0.6f, kObjPuffLifeSec = 100.0f;
void FireWorld::EmitObjectPlumes(float dt, Vector3Par cam, float w10, float dirX, float dirZ, LODShapeWithShadow* shape)
{
    _objPlumeRate = 0.0f;
    _objPlumeScale = 1.0f;
    _objCols.clear();
    ++_objColFrame;
    for (const ObjectFire& of : _objectFires)
    {
        if (of.smoke <= 0.0f || of.shape == ObjectFireShape::Ball)
            continue;
        // one column a burning object: a wreck's parts share its id but the
        // last 3 bits, a building's but the last 8
        const std::uint64_t key = of.owner == kObjectOwnerBuilding ? (of.id & ~0xffULL) : (of.id & ~0x7ULL);
        ObjColumn* c = nullptr;
        for (ObjColumn& k : _objCols)
            if (k.key == key)
            {
                c = &k;
                break;
            }
        if (!c)
        {
            _objCols.emplace_back();
            c = &_objCols.back();
            c->key = key;
        }
        const float w = of.smoke;
        const float baseM = std::max(of.y - of.groundY, 0.0f) + 0.85f * std::max(of.flameM, 0.0f);
        const float sum = c->smoke + w;
        c->x = (c->x * c->smoke + of.x * w) / sum;
        c->z = (c->z * c->smoke + of.z * w) / sum;
        c->y = (c->y * c->smoke + of.groundY * w) / sum;
        c->black = (c->black * c->smoke + std::clamp(of.black, 0.0f, 1.0f) * w) / sum;
        c->baseM = (c->baseM * c->smoke + baseM * w) / sum;
        c->smoke = sum;
        c->mw += std::max(of.heatMW, 0.0f);
        // born about its fire's width (a smouldering shell's about its own)
        c->bornM = std::max(c->bornM,
                            std::clamp(std::max(1.4f * std::max(of.halfL, of.halfW), 0.35f * of.flameM), 2.0f, 14.0f));
        c->jitterM = std::max(c->jitterM, 0.5f * std::max(std::max(of.halfL, of.halfW), 0.5f));
    }
    if (_objCols.empty())
    {
        _objColCredit.clear();
        return;
    }
    const Camera& camera = *GLOB_SCENE->GetCamera();
    const float halfW = 0.5f * static_cast<float>(GEngine ? GEngine->Width() : 1920);
    auto plan = [&](ObjColumn& c, float scale)
    {
        const float dx = c.x - cam.X(), dz = c.z - cam.Z(), dy = c.y + c.baseM - cam.Y();
        const float d = std::max(std::sqrt(dx * dx + dy * dy + dz * dz), 1.0f);
        const PlumeLaw law = MakePlumeLaw(std::max(c.mw, 0.05f), w10, c.baseM, false);
        c.plan = PlanObjectColumn(law, c.smoke, c.bornM, w10, halfW / (d * camera.Left()), scale);
    };
    float total = 0.0f;
    for (ObjColumn& c : _objCols)
    {
        plan(c, 1.0f);
        total += c.plan.rate;
    }
    if (total > kObjPlumeRateMax)
    {
        _objPlumeScale = kObjPlumeRateMax / total;
        total = 0.0f;
        for (ObjColumn& c : _objCols)
        {
            plan(c, _objPlumeScale);
            total += c.plan.rate;
        }
    }
    _objPlumeRate = total;
    // the columns' slow wander, each on its own phase
    const float t = static_cast<float>(_clock);
    auto wander = [&](float pa, float pb, float ph)
    { return 0.7f * std::sin(6.2831853f * (t + ph) / pa + 1.3f) + 0.3f * std::sin(6.2831853f * (t + ph) / pb + 4.1f); };
    for (const ObjColumn& c : _objCols)
    {
        ObjColumnCredit& cr = _objColCredit[c.key];
        cr.frame = _objColFrame;
        const float rate = c.plan.rate;
        cr.credit = std::min(cr.credit + rate * dt, 2.0f + 0.5f * rate);
        _plumeSmoke += c.smoke;
        if (cr.credit < 1.0f)
            continue;
        const PlumeLaw law = MakePlumeLaw(std::max(c.mw, 0.05f), w10, c.baseM, false);
        const float ph = 300.0f * Hash01(static_cast<std::uint32_t>(c.key * 2654435761ULL) ^
                                         static_cast<std::uint32_t>(c.key >> 32));
        const float wanderSide = wander(kPlumeWanderSec[0], kPlumeWanderSec[1], ph);
        const float wanderUp = wander(kPlumeWanderSec[2], kPlumeWanderSec[3], ph);
        while (cr.credit >= 1.0f)
        {
            cr.credit -= 1.0f;
            const float ox = (GFxRandGen.RandomValue() * 2.0f - 1.0f) * c.jitterM;
            const float oz = (GFxRandGen.RandomValue() * 2.0f - 1.0f) * c.jitterM;
            const float px = c.x + ox, pz = c.z + oz;
            PlumePuffSpec spec;
            spec.source = Vector3(px, GLandscape ? GLandscape->SurfaceY(px, pz) : c.y, pz);
            spec.windX = dirX;
            spec.windZ = dirZ;
            spec.riseK = law.riseK;
            spec.finalX = law.finalX;
            spec.baseM = law.baseM;
            spec.hugM = law.hugM;
            spec.bornM = c.plan.bornM * (0.8f + 0.4f * GFxRandGen.RandomValue());
            spec.perMetre = c.plan.perMetre;
            spec.mass = c.smoke / std::max(rate, 1e-3f);
            // its own column's load and width (its shade inside it), not the grass fire's
            spec.load = c.smoke / std::max(w10, 1.0f);
            spec.opticK = kPlumeOpticK;
            spec.widthM = 2.0f * c.plan.bornM;
            spec.acrossM = -dirZ * ox + dirX * oz;
            spec.lateral = kObjPuffCore * (GFxRandGen.RandomValue() + GFxRandGen.RandomValue() - 1.0f);
            spec.vertical =
                0.5f + kObjPuffCore * (0.65f * GFxRandGen.RandomValue() + 0.35f * GFxRandGen.RandomValue() - 0.5f);
            spec.draw = GFxRandGen.RandomValue();
            spec.woody = 1.0f;
            spec.black = c.black;
            spec.meanderSide = wanderSide;
            spec.meanderUp = wanderUp;
            spec.lifeSec = kObjPuffLifeSec;
            spec.overlap = kObjPuffOverlap;
            GLOB_WORLD->AddCloudlet(new PlumePuff(shape, spec));
            _stats.smokePuffs++;
            _plumeBorn++;
            _objPlumeBorn++;
        }
    }
    // a column no longer burning keeps no credit
    for (auto it = _objColCredit.begin(); it != _objColCredit.end();)
        it = it->second.frame != _objColFrame ? _objColCredit.erase(it) : std::next(it);
}

// ---- (the inside task) Smoke pouring out of a burning house ----
// A burning room's smoke leaves the upper part of its openings and rolls up
// the wall, the eaves and the tiles seep smoke all round before the roof
// opens (the consult, squad-1122\inside\consult.txt, 3): each a stream of
// small dark puffs on the plume's law from where it leaves (RoomLooks'
// _roomSmoke), up to kRoomPuffPerSource a second each (fewer for thin smoke,
// the eaves and the tiles up to kRoomPuffEavesK times more), nearest first
// within kRoomSmokeRangeM (past it the house's own column carries its smoke),
// all of them at most kRoomPuffRateMax a second: with fewer each is born
// larger, so its cover holds. They live kRoomPuffLifeSec (the house's column
// carries the smoke on); their draws are their own (_roomRand), never the
// game's.
constexpr float kRoomPuffRateMax = 120.0f, kRoomPuffPerSource = 8.0f, kRoomPuffEavesK = 4.0f;
constexpr float kRoomPuffSmokeFull = 1.0f, kRoomPuffLifeSec = 22.0f, kRoomSmokeRangeM = 400.0f;
// (inside 2: the owner, "a house burning like that is totally smoked out")
// Near the house its smoke hugs the walls: for its first kRoomNearSec it
// drifts kRoomNearDrift of the wind's speed and climbs kRoomNearRiseMps
// (an opening's up the wall from its head, the eaves' and the tiles' up the
// roof) to over the ridge (RoomSmoke::climbM), then goes on with the plume.
constexpr float kRoomNearSec = 8.0f, kRoomNearDrift = 0.3f, kRoomNearRiseMps = 0.7f;
// Its puffs show at once where they leave (kRoomPuffInSec: the plume's own
// fade in over 1.5 s left the first metres of a window's smoke clear).
constexpr float kRoomPuffInSec = 0.2f;
void FireWorld::EmitRoomSmoke(float dt, Vector3Par cam, float w10, float dirX, float dirZ, LODShapeWithShadow* shape)
{
    _roomPuffRate = 0.0f;
    if (_roomSmoke.empty() || dt <= 0.0f)
    {
        _roomCredit = 0.0f;
        return;
    }
    std::vector<float> rate(_roomSmoke.size(), 0.0f);
    float want = 0.0f;
    for (std::size_t i = 0; i < _roomSmoke.size(); ++i)
    {
        const RoomSmoke& s = _roomSmoke[i];
        const float dx = s.x - cam.X(), dz = s.z - cam.Z();
        if (s.smoke <= 0.0f || dx * dx + dz * dz > kRoomSmokeRangeM * kRoomSmokeRangeM)
            continue;
        rate[i] = kRoomPuffPerSource *
                  std::clamp(std::sqrt(s.smoke / kRoomPuffSmokeFull), 0.3f, s.kind == 0 ? 1.0f : kRoomPuffEavesK);
        want += rate[i];
    }
    if (want <= 0.0f)
    {
        _roomCredit = 0.0f;
        return;
    }
    const float scale = want > kRoomPuffRateMax ? kRoomPuffRateMax / want : 1.0f;
    const float grow = std::sqrt(1.0f / scale); // fewer puffs: each larger, the same cover
    _roomPuffRate = want * scale;
    _roomCredit = std::min(_roomCredit + _roomPuffRate * dt, 2.0f + 0.5f * _roomPuffRate);
    while (_roomCredit >= 1.0f)
    {
        _roomCredit -= 1.0f;
        // a source by its puffs a second
        float r = _roomRand.U() * want, acc = 0.0f;
        std::size_t i = 0;
        for (; i + 1 < _roomSmoke.size(); ++i)
        {
            acc += rate[i];
            if (r < acc)
                break;
        }
        while (i > 0 && rate[i] <= 0.0f)
            --i;
        const RoomSmoke& s = _roomSmoke[i];
        if (rate[i] <= 0.0f)
            continue;
        // where it leaves: along its opening's head; round the eaves, just
        // out of the walls; over the tiles, up the roof to its ridge
        float px = s.x, pz = s.z, base = s.baseM;
        const float vx = -s.uz, vz = s.ux; // across the house (its z axis)
        if (s.kind == 0)
        {
            const float a = (2.0f * _roomRand.U() - 1.0f) * s.halfL;
            px += s.ux * a;
            pz += s.uz * a;
        }
        else if (s.kind == 1)
        {
            const float per = 4.0f * (s.halfL + s.halfW), at = _roomRand.U() * per;
            float a = 0.0f, c = 0.0f;
            if (at < 2.0f * s.halfL)
            {
                a = at - s.halfL;
                c = s.halfW + 0.35f;
            }
            else if (at < 4.0f * s.halfL)
            {
                a = at - 3.0f * s.halfL;
                c = -s.halfW - 0.35f;
            }
            else if (at < 4.0f * s.halfL + 2.0f * s.halfW)
            {
                a = s.halfL + 0.35f;
                c = at - 4.0f * s.halfL - s.halfW;
            }
            else
            {
                a = -s.halfL - 0.35f;
                c = at - 4.0f * s.halfL - 3.0f * s.halfW;
            }
            px += s.ux * a + vx * c;
            pz += s.uz * a + vz * c;
        }
        else
        {
            const float a = (2.0f * _roomRand.U() - 1.0f) * s.halfL, c = (2.0f * _roomRand.U() - 1.0f) * s.halfW;
            px += s.ux * a + vx * c;
            pz += s.uz * a + vz * c;
            // a gable roof's ridge along the house's long side
            const float k =
                s.halfL >= s.halfW ? std::fabs(c) / std::max(s.halfW, 0.1f) : std::fabs(a) / std::max(s.halfL, 0.1f);
            base += s.riseM * (1.0f - k);
        }
        const PlumeLaw law = MakePlumeLaw(std::max(s.mw, 0.05f), w10, base, false);
        PlumePuffSpec spec;
        spec.source = Vector3(px, GLandscape ? GLandscape->SurfaceY(px, pz) : s.groundY, pz);
        spec.windX = dirX;
        spec.windZ = dirZ;
        spec.riseK = law.riseK;
        spec.finalX = law.finalX;
        spec.baseM = law.baseM;
        spec.hugM = law.hugM;
        const float myRate = rate[i] * scale;
        spec.bornM = std::min(s.bornM * grow, 2.5f * s.bornM) * (0.85f + 0.3f * _roomRand.U());
        spec.perMetre = myRate / std::max(w10, 1.0f);
        spec.mass = s.smoke / std::max(myRate, 1e-3f);
        spec.load = s.smoke / std::max(w10, 1.0f);
        spec.opticK = kPlumeOpticK;
        spec.widthM = 2.0f * std::max(s.halfL, 0.5f);
        spec.acrossM = 0.0f;
        spec.lateral = 0.3f * (_roomRand.U() + _roomRand.U() - 1.0f);
        // its middle where it leaves (the law's section at its start spans
        // half its base to its base plus kPlumeLeaveM)
        const float thick = 0.5f * law.baseM + kPlumeLeaveM;
        spec.vertical =
            std::clamp(0.5f * law.baseM / std::max(thick, 0.1f) + 0.08f * (2.0f * _roomRand.U() - 1.0f), 0.0f, 1.0f);
        spec.draw = _roomRand.U();
        spec.woody = 1.0f;
        spec.black = s.black;
        spec.lifeSec = kRoomPuffLifeSec;
        spec.overlap = kObjPuffOverlap;
        spec.inSec = kRoomPuffInSec;
        spec.nearSec = kRoomNearSec;
        spec.nearDrift = kRoomNearDrift;
        spec.nearRiseMps = kRoomNearRiseMps * (s.kind == 0 ? 1.0f : 0.7f);
        spec.nearClimbM = std::max(s.climbM, 0.0f);
        GLOB_WORLD->AddCloudlet(new PlumePuff(shape, spec));
        _stats.smokePuffs++;
        _plumeBorn++;
    }
}

// The plume's shadow (GetPlumeShadow): the showing puffs grouped by how far
// they have come (kPlumeShadowEdgesM), each group one soft blob: its puffs'
// middle weighted by their smoke (optical depth times cover), spread along the
// wind over its stretch and across it as its puffs are (plus a third of their
// size), its vertical optical depth their smoke over the blob's footprint.
// Rebuilt every kPlumeShadowSec (the plume moves a few metres meanwhile).
void FireWorld::UpdatePlumeShadow(float dt, float wx, float wz)
{
    _plumeShadowTimer -= dt;
    if (_plumeShadowTimer <= 0.0f || _plumeShadowTarget.count == 0)
    {
        _plumeShadowTimer = kPlumeShadowSec;
        RebuildPlumeShadow(wx, wz);
    }
    // ---- No steps round the eye (fix 02 follow-up): the shadow eased ----
    // Each blob (one per stretch downwind, the same slot always) moves
    // toward its rebuild; one that comes or goes fades in place.
    const float k = dt > 0.0f ? 1.0f - std::exp(-dt / kPlumeShadowEaseSec) : 0.0f;
    bool any = false;
    for (int b = 0; b < kPlumeShadowBlobs; ++b)
    {
        PlumeShadowBlob& c = _plumeShadow.blobs[b];
        const PlumeShadowBlob& t = _plumeShadowTarget.blobs[b];
        if (c.tau <= 1e-4f && t.tau > 1e-4f)
        {
            const float from = c.tau;
            c = t;
            c.tau = from + (t.tau - from) * k;
        }
        else if (t.tau <= 1e-4f)
        {
            c.tau -= c.tau * k;
        }
        else
        {
            c.x += (t.x - c.x) * k;
            c.z += (t.z - c.z) * k;
            c.y += (t.y - c.y) * k;
            c.alongM += (t.alongM - c.alongM) * k;
            c.acrossM += (t.acrossM - c.acrossM) * k;
            c.dirX += (t.dirX - c.dirX) * k;
            c.dirZ += (t.dirZ - c.dirZ) * k;
            c.tau += (t.tau - c.tau) * k;
        }
        if (c.tau <= 1e-4f && t.tau <= 1e-4f)
            c.tau = 0.0f;
        any = any || c.tau > 0.0f;
    }
    _plumeShadow.count = any ? kPlumeShadowBlobs : 0;
    // ---- end the shadow eased ----
}

void FireWorld::RebuildPlumeShadow(float wx, float wz)
{
    _plumeShadowTarget = PlumeShadowView();
    if (!GLOB_WORLD || PlumePuff::Alive() <= 0)
        return;
    const float wl = std::sqrt(wx * wx + wz * wz);
    const float ux = wl > 1e-3f ? wx / wl : 0.0f, uz = wl > 1e-3f ? wz / wl : 1.0f;
    struct Acc
    {
        double w = 0.0, x = 0.0, z = 0.0, y = 0.0, a = 0.0, a2 = 0.0, size = 0.0;
    };
    Acc acc[kPlumeShadowBlobs];
    for (int i = 0; i < GLOB_WORLD->NCloudlets(); ++i)
    {
        const PlumePuff* p = dynamic_cast<const PlumePuff*>(GLOB_WORLD->GetCloudlet(i));
        if (!p || p->BodyOpacity() < 0.01f)
            continue;
        const float x = p->TravelM();
        int b = 0;
        while (b < kPlumeShadowBlobs && x >= kPlumeShadowEdgesM[b + 1])
            ++b;
        if (b >= kPlumeShadowBlobs)
            continue;
        const float s = p->Scale();
        const double w = -std::log(1.0 - std::min(p->BodyOpacity(), 0.99f)) * kPuffCover * s * s;
        const Vector3 pos = p->Position();
        const double across = -uz * pos.X() + ux * pos.Z();
        Acc& c = acc[b];
        c.w += w;
        c.x += w * pos.X();
        c.z += w * pos.Z();
        c.y += w * pos.Y();
        c.a += w * across;
        c.a2 += w * across * across;
        c.size += w * s;
    }
    for (int b = 0; b < kPlumeShadowBlobs; ++b)
    {
        const Acc& c = acc[b];
        if (c.w <= 1e-3)
            continue;
        // A blob per stretch, in its own slot (UpdatePlumeShadow eases them).
        PlumeShadowBlob& o = _plumeShadowTarget.blobs[b];
        _plumeShadowTarget.count = kPlumeShadowBlobs;
        o.x = static_cast<float>(c.x / c.w);
        o.z = static_cast<float>(c.z / c.w);
        o.y = static_cast<float>(c.y / c.w);
        const double mean = c.a / c.w;
        const float sd = static_cast<float>(std::sqrt(std::max(c.a2 / c.w - mean * mean, 0.0)));
        o.alongM = 0.5f * (kPlumeShadowEdgesM[b + 1] - kPlumeShadowEdgesM[b]);
        o.acrossM = std::max(sd + static_cast<float>(c.size / c.w) / 3.0f, 5.0f);
        o.dirX = ux;
        o.dirZ = uz;
        o.tau = static_cast<float>(c.w / (6.2831853 * o.alongM * o.acrossM));
    }
}

bool FireWorld::PlumeLightAt(Vector3Par p, float rgb[3]) const
{
    rgb[0] = rgb[1] = rgb[2] = 0.0f;
    if (_glowNX <= 0 || _glowNZ <= 0 || _glowHeat.empty())
        return false;
    const int bx = SmokeField::Block(p.X()), bz = SmokeField::Block(p.Z());
    float e = 0.0f;
    for (int dz = -kPlumeGlowBlocks; dz <= kPlumeGlowBlocks; ++dz)
        for (int dx = -kPlumeGlowBlocks; dx <= kPlumeGlowBlocks; ++dx)
        {
            const int gx = bx + dx - _glowX0, gz = bz + dz - _glowZ0;
            if (gx < 0 || gz < 0 || gx >= _glowNX || gz >= _glowNZ)
                continue;
            const int k = gz * _glowNX + gx;
            const float h = _glowHeat[k];
            if (h <= 0.01f)
                continue;
            // A block's flames are spread over it: the distance to its nearest
            // part, sideways, and to their middle's height.
            const float cx = (bx + dx + 0.5f) * SmokeField::kBlock, cz = (bz + dz + 0.5f) * SmokeField::kBlock;
            const float side = std::max(
                std::sqrt((p.X() - cx) * (p.X() - cx) + (p.Z() - cz) * (p.Z() - cz)) - 0.4f * SmokeField::kBlock, 0.0f);
            const float up = p.Y() - _glowY[k];
            e += kPlumeGlowLuxPerHeat * h * PlumeGlowKernel(std::sqrt(side * side + up * up));
        }
    if (e <= 0.0f)
        return false;
    for (int i = 0; i < 3; ++i)
        rgb[i] = e * kPlumeGlowRgb[i];
    return true;
}

void FireWorld::Measure(int cls, float model, float drawn, float top, float tilt, float share, float size)
{
    FlameMeasure& m = _measure[std::clamp(cls, 0, kMeasureClasses - 1)];
    m.n++;
    m.model += model;
    m.drawn += drawn;
    m.tilt += tilt;
    m.size += size;
    m.modelMax = std::max(m.modelMax, model);
    m.drawnMax = std::max(m.drawnMax, drawn);
    m.topMax = std::max(m.topMax, top);
    m.sizeMax = std::max(m.sizeMax, size);
    if (share >= kMeasureLead)
    {
        m.lead++;
        m.leadModel += model;
        m.leadDrawn += drawn;
        m.leadTop += top;
    }
}

// What v4's flame code drew for this tongue (FireSpreadWorld.cpp before
// fire-B): 1.8 times the cell's flame length (a torching cell's at least
// 18.2 m), times 0.65..1.35, grown by PartStrength, leaned by
// atan(0.8 U / sqrt(g L)) on 0.4 of the 10 m wind (0.5 when torching) at most
// 0.6 rad, stacked in pieces of 4 m whose top piece's flame tip sits at the
// flipbook's measured share of the frame, not the 0.3 v4 assumed.
void FireWorld::MeasureV4(const BurningView& v, std::uint32_t cell, int k, float ox, float oz, float cellM,
                          float wind10)
{
    const float flameMax = v.torching ? std::max(v.flameMaxM, 14.0f * 1.3f) : v.flameMaxM;
    const float lmax = std::max(1.0f, 1.8f * flameMax) * (0.65f + 0.7f * Hash01(cell * 3266489917U + k * 61U + 3U));
    const float s = std::min(1.0f, PartStrength(v, ox, oz, cellM));
    if (s <= 0.004f)
        return;
    const float grow = 0.35f + 0.65f * std::sqrt(s);
    const float L = lmax * (0.3f + 0.7f * s) * grow;
    const float froude = 0.4f * wind10 / std::sqrt(9.81f * L);
    const float lean = std::min(0.6f, std::atan((v.torching ? 0.5f : 0.8f) * froude));
    const int pieces = std::clamp(static_cast<int>(std::ceil(lmax / kPieceM)), 1, 5);
    const float pieceL = L / (1.0f + 0.7f * static_cast<float>(pieces - 1));
    FlameStyle top = PickStyle(v, Hash01(cell * 374761393U + k * 23U + 5U));
    if (pieces > 1)
        top = Hash01(cell * 1103515245U + k * 53U + (pieces - 1) * 211U + 13U) < 0.6f ? FlameStyle::Tongues
                                                                                      : FlameStyle::Front;
    const float visible =
        0.7f * pieceL * static_cast<float>(pieces - 1) + pieceL * FlameTipShare(static_cast<int>(top)) / 0.3f;
    const float vtop = visible * std::cos(lean);
    FlameMeasure& m =
        _measure[v.torching ? kMeasureTorch
                            : (v.model >= 4 && v.model <= 7 ? kMeasureShrub
                                                            : (v.model >= 8 ? kMeasureTimber : kMeasureGrass))];
    m.v4Max = std::max(m.v4Max, visible);
    m.v4TopMax = std::max(m.v4TopMax, vtop);
    if (s >= kMeasureLead)
    {
        m.lead4++;
        m.lead4Drawn += visible;
        m.lead4Top += vtop;
    }
}

namespace
{
void IssueSoloMove(AIGroup* grp, AIUnit* unit, Vector3 tgt)
{
    if (!grp || !unit)
        return;
    if (GLandscape)
    {
        float dx, dz;
        tgt[1] = GLOB_LAND->SurfaceYAboveWater(tgt[0], tgt[2], &dx, &dz);
    }
    Command mv;
    mv._message = Command::Move;
    mv._destination = tgt;
    mv._discretion = Command::Undefined;
    mv._context = Command::CtxMission;
    mv._id = grp->GetNextCmdId();
    PackedBoolArray one;
    one.Set(unit->ID() - 1, true);
    grp->IssueCommand(mv, one);
    if (AISubgroup* sub = unit->GetSubgroup())
        sub->SetSpeedMode(SpeedFull);
}
} // namespace

void FireWorld::Gameplay(float dt, float windX, float windZ)
{
    if (!GLOB_WORLD || !_grid)
        return;
    // The fire fells no tree (StatsLine's trees stays 0). A live tree stands
    // through its torch and the rest of the day (the consult's eighth answer,
    // 5), so its crown flame always burns on a standing tree and ends with
    // its crown. A fall would belong only to a tree already dead, and no
    // island marks one.

    _playTimer += dt;
    _aiTimer += dt;
    const bool doDamage = _playTimer >= 0.5f;
    const bool doAi = _aiTimer >= 1.0f;
    if (!doDamage && !doAi)
        return;
    const float dmgDt = _playTimer;
    if (doDamage)
        _playTimer = 0.0f;
    if (doAi)
        _aiTimer = 0.0f;
    const float wind = std::sqrt(windX * windX + windZ * windZ);
    // (heat physics, people) the hot ground is read only while the heat is on
    if (!_heat)
        s_hotMask = nullptr;
    else if (doAi)
        HeatRejoin();

    for (int i = 0; i < GLOB_WORLD->NVehicles(); ++i)
    {
        Entity* ent = GLOB_WORLD->GetVehicle(i);
        Man* man = dyn_cast<Man>(ent);
        if (!man || man->IsDammageDestroyed())
            continue;
        const Vector3 pos = man->Position();
        if (doAi && Voices())
            VoicesMan(man, pos);
        float flame = 0.0f;
        float s = _grid->StrengthAt(pos.X(), pos.Z(), &flame);
        // (buildings builder) a burning building's flames on him (in it, or beside a lit window)
        if (!_bldLive.empty())
        {
            float bf = 0.0f;
            const float bs = BuildingHeatAt(pos.X(), pos.Z(), bf);
            if (bs > s)
            {
                s = bs;
                flame = bf;
            }
        }
        // (heat physics, people) with the heat on the burn ledgers do the
        // damage instead (HeatPeopleStep), from the heat field
        if (doDamage && s > 0.0f && man->IsLocal() && !_heat)
        {
            // In the flames: a metre-high grass fire kills in a few seconds,
            // a creeping backing fire burns more slowly.
            const float rate = std::clamp(0.10f * flame, 0.04f, 0.5f) * s;
            man->SetDammage(std::min(1.0f, man->GetTotalDammage() + rate * dmgDt));
            _stats.damaged++;
            if (Voices())
                _voices.Hurt(man, rate * dmgDt, false, _clock, VoiceCam());
        }
        // (fire-objects) In or beside an object fire's flames (within its
        // hurtM of its footprint, under their tips): burnt as in the grass
        // fire's, by its flames' length.
        if (doDamage && man->IsLocal() && !_objectFires.empty() && !_heat)
        {
            float orate = 0.0f;
            for (const ObjectFire& of : _objectFires)
            {
                if (of.flameM < 0.1f || of.heat <= 0.0f || of.shape == ObjectFireShape::Ball ||
                    pos.Y() < of.groundY - 1.0f || pos.Y() > of.y + of.flameM)
                    continue; // (a fireball's harm is the stock blast's)
                float d = 0.0f;
                if (of.shape == ObjectFireShape::Jet)
                {
                    // off the jet's line
                    const float rx = pos.X() - of.x, ry = pos.Y() + 1.0f - of.y, rz = pos.Z() - of.z;
                    const float along = std::clamp(rx * of.jetX + ry * of.jetY + rz * of.jetZ, 0.0f, of.flameM);
                    const float ex = rx - of.jetX * along, ey = ry - of.jetY * along, ez = rz - of.jetZ * along;
                    d = std::max(std::sqrt(ex * ex + ey * ey + ez * ez) - kObjJetWide * of.flameM, 0.0f);
                }
                else
                    d = ObjectOutside(of, pos.X(), pos.Z());
                if (d > of.hurtM)
                    continue;
                orate = std::max(orate, std::clamp(0.10f * of.flameM, 0.04f, 0.5f) * of.heat *
                                            (1.0f - 0.5f * d / std::max(of.hurtM, 0.1f)));
            }
            if (orate > 0.0f)
            {
                man->SetDammage(std::min(1.0f, man->GetTotalDammage() + orate * dmgDt));
                _stats.damaged++;
                if (Voices())
                    _voices.Hurt(man, orate * dmgDt, false, _clock, VoiceCam());
            }
        }
        if (!doAi)
            continue;
        AIUnit* unit = man->Brain();
        if (!unit || unit->IsPlayer() || !man->IsLocal())
            continue;
        // (flee2) a long route ahead that turned hot is planned again
        if (_heat && Flee2())
            HeatStratCheck(unit);
        auto fit = _fleeUntil.find(man);
        if (fit != _fleeUntil.end() && fit->second > _clock)
            continue;
        if (_heat)
        {
            // (heat physics, people) the hot ground decides where he goes
            const auto bit = _people.find(man);
            HeatAi(man, unit, bit != _people.end() ? bit->second.flux : 0.0f, windX, windZ);
            continue;
        }
        // The flames a soldier would notice: within about 80 m round him, and
        // up to 200 m upwind, where a head fire comes from. Their heat-weighted centre.
        if (!_smoke.Valid())
            continue;
        const float wdx = wind > 0.5f ? windX / wind : 0.0f, wdz = wind > 0.5f ? windZ / wind : 0.0f;
        const int bx = SmokeField::Block(pos.X()), bz = SmokeField::Block(pos.Z());
        float cx = 0.0f, cz = 0.0f, h = 0.0f;
        for (int z = bz - 6; z <= bz + 6; ++z)
            for (int x = bx - 6; x <= bx + 6; ++x)
            {
                if (!_smoke.In(x, z))
                    continue;
                const float hk = _smoke.heat[_smoke.Idx(x, z)];
                if (hk <= 0.0f)
                    continue;
                const float ox = (x + 0.5f) * SmokeField::kBlock - pos.X();
                const float oz = (z + 0.5f) * SmokeField::kBlock - pos.Z();
                const float d = std::sqrt(ox * ox + oz * oz);
                const float upwind = -(ox * wdx + oz * wdz); // > 0: the fire is upwind of him
                if (d > 80.0f && !(upwind > 0.0f && d < 200.0f && std::fabs(ox * wdz - oz * wdx) < 80.0f))
                    continue;
                cx += (pos.X() + ox) * hk;
                cz += (pos.Z() + oz) * hk;
                h += hk;
            }
        if (h < 0.5f && s <= 0.0f)
            continue;
        if (h > 0.0f)
        {
            cx /= h;
            cz /= h;
        }
        else
        {
            cx = pos.X() - windX;
            cz = pos.Z() - windZ;
        }
        // Where to run. A head fire outruns a man in the long run and is
        // deepest along the wind, so with the fire upwind of him he runs across
        // the wind to the nearer flank (and a little downwind); beside or
        // behind it he runs straight away from it. Never back into the head.
        float rx = pos.X() - cx, rz = pos.Z() - cz;
        const float rl = std::max(0.1f, std::sqrt(rx * rx + rz * rz));
        rx /= rl;
        rz /= rl;
        float ax = rx, az = rz;
        if (wind > 0.5f && rx * wdx + rz * wdz > 0.3f)
        {
            // The crosswind side he already stands on (the flank nearer him).
            const float side = (rx * -wdz + rz * wdx) >= 0.0f ? 1.0f : -1.0f;
            ax = -wdz * side + 0.35f * wdx;
            az = wdx * side + 0.35f * wdz;
            const float l = std::sqrt(ax * ax + az * az);
            ax /= l;
            az /= l;
        }
        // Try that way, then 40 and 80 degrees off it (away from the wind's source first), for ground not burning.
        const float angles[5] = {0.0f, 0.7f, -0.7f, 1.4f, -1.4f};
        Vector3 tgt = pos + Vector3(ax, 0, az) * 100.0f;
        for (float a : angles)
        {
            const float c = std::cos(a), sn = std::sin(a);
            const float dx = ax * c - az * sn, dz = ax * sn + az * c;
            if (wind > 0.5f && dx * wdx + dz * wdz < -0.5f)
                continue; // never into the wind's teeth
            const Vector3 t = pos + Vector3(dx, 0, dz) * 100.0f;
            if (_grid->StrengthAt(t.X(), t.Z()) <= 0.0f &&
                _grid->StrengthAt(pos.X() + dx * 50.0f, pos.Z() + dz * 50.0f) <= 0.0f)
            {
                tgt = t;
                break;
            }
        }
        IssueSoloMove(unit->GetGroup(), unit, tgt);
        _fleeUntil[man] = static_cast<float>(_clock) + 5.0f;
        _stats.fled++;
        // (voices) he shouts as he runs
        if (Voices())
            _voices.Say(man, VoiceKind::Alarm, _clock, VoiceCam(), _smoke.At(pos.X(), pos.Z()));
    }
}

void FireWorld::UpdateBurnMap(float dt)
{
    constexpr float kBurnMapHz = 8.0f;
    const firespread::Stats& g = _grid->GetStats();
    _burnTimer += dt;
    if (_burnTimer < (g.burning > 0 ? 1.0f / kBurnMapHz : 1.0f) && _burnSize != 0)
        return;
    _burnTimer = 0.0f;
    // (end-state agent) a burnt shell with no fire known: the map's window
    // round it all the same (the renderer reads its look from the map's atlas)
    const Building* shell = nullptr;
    if (_burnSize == 0)
        for (const Building& sb : _bld)
            if (sb.slots[0] >= 0 && (sb.destroyed || sb.live))
            {
                shell = &sb;
                break;
            }
    if (g.burning == 0 && g.burnt == _burnLastBurnt && g.burning == _burnLastBurning && !shell && !_beamScorchDirty)
        return;
    float bx0, bz0, bx1, bz1;
    // (kaiju beam ground) the beam's scorch marks need the window too
    bool haveBounds = _grid->Bounds(bx0, bz0, bx1, bz1);
    if (!haveBounds && !_beamScorch.empty() && _bldLive.empty() && !shell && _wrecks.empty())
        PaintBeamScorch(bx0, bz0, bx1, bz1, haveBounds);
    if (!haveBounds)
    {
        // (buildings builder) a building alight with no grass fire known yet:
        // the map's window round it all the same (the renderer reads its
        // burnt look from the map's atlas; (end-state agent) a burnt shell
        // too); (followups) or a wreck burning (its char and its glow are read
        // with the map bound)
        if (_bldLive.empty() && !shell && _wrecks.empty())
            return;
        float cx = 0.0f, cz = 0.0f;
        if (!_bldLive.empty() || shell)
        {
            const Building& b = _bldLive.empty() ? *shell : _bld[static_cast<std::size_t>(_bldLive.front())];
            cx = b.cx;
            cz = b.cz;
        }
        else
        {
            cx = _wrecks.front().x;
            cz = _wrecks.front().z;
        }
        bx0 = cx - 30.0f;
        bz0 = cz - 30.0f;
        bx1 = cx + 30.0f;
        bz1 = cz + 30.0f;
    }
    if (!_beamScorch.empty())
    {
        bool any = true;
        PaintBeamScorch(bx0, bz0, bx1, bz1, any);
    }
    _burnLastBurnt = g.burnt;
    _burnLastBurning = g.burning;
    // A 512 texel window, kBurnTexelM texels (1 km), widened in steps of it when the fire outgrows it.
    const int size = 512;
    const float extent = std::max(bx1 - bx0, bz1 - bz0) + 64.0f;
    const float texel = std::max(kBurnTexelM, kBurnTexelM * std::ceil(extent / (size * kBurnTexelM)));
    const float cx = 0.5f * (bx0 + bx1), cz = 0.5f * (bz0 + bz1);
    // The window moves only when the fire nears its edge (keeps the texels still on screen).
    const float half = 0.5f * size * texel;
    const bool fits = _burnSize == size && texel == _burnTexel && bx0 > _burnX0 + 32.0f && bz0 > _burnZ0 + 32.0f &&
                      bx1 < _burnX0 + 2.0f * half - 32.0f && bz1 < _burnZ0 + 2.0f * half - 32.0f;
    if (!fits)
    {
        _burnTexel = texel;
        _burnX0 = texel * std::floor((cx - half) / texel);
        _burnZ0 = texel * std::floor((cz - half) / texel);
        _burnSize = size;
        // The land's height under the window, for the renderer's char on
        // walls and trunks (how far above the ground a fragment is).
        _groundY.resize(static_cast<std::size_t>(kGroundSize) * kGroundSize);
        const float gstep = size * texel / kGroundSize;
        for (int j = 0; j < kGroundSize; ++j)
            for (int i = 0; i < kGroundSize; ++i)
                _groundY[static_cast<std::size_t>(j) * kGroundSize + i] =
                    GLandscape ? GLandscape->SurfaceY(_burnX0 + (i + 0.5f) * gstep, _burnZ0 + (j + 0.5f) * gstep)
                               : 0.0f;
        _groundVersion++;
    }
    // (the dance fix) the map before this one kept for LatchBurnMap below
    _burnPrev.swap(_burn);
    _burn.assign(static_cast<std::size_t>(size) * size, 0);
    const float cell = _grid->GetParams().cellM;
    const float hc = 0.5f * cell;
    auto put = [&](int i, int j, float b)
    {
        if (i < 0 || j < 0 || i >= size || j >= size || b <= 0.0f)
            return;
        unsigned char& t = _burn[static_cast<std::size_t>(j) * size + i];
        t = std::max(t, static_cast<unsigned char>(std::clamp(b, 0.0f, 255.0f)));
    };
    // Burnt-out cells with only burnt ground round them: char all over, every
    // texel whose centre lies in a cell's square, whatever the texel
    // (PaintBurntInterior, the lattice fix).
    _grid->CollectBurntInterior(_burntScratch);
    PaintBurntInterior(_burntScratch, cell, _burnX0, _burnZ0, _burnTexel, size, _burn.data());
    // Every other caught cell texel by texel from its exact front
    // (FrontAgeAt: the arrival field with metre-scale edge noise), out to a
    // texel past its square so the edge's ramp has both sides: a texel the
    // front has passed by s metres (FrontDepthAt) ramps up over kBurnEdgeTexels texels
    // behind the front (BurnEdgeRamp: nothing ahead of it, so the char never
    // runs in front of the flames), then chars from a scorch (110) toward the
    // ash (230) over the point's drawn residence, and to black (255) over as
    // long again.
    // The bare surface of a road never chars (its edge ramps the same way, so
    // a verge burns black to it); other bare ground beside the cell takes
    // the char's edge on the cell's side, ragged by the same noise.
    const float W = kBurnEdgeTexels * _burnTexel;
    _grid->CollectBurntEdges(_edgeScratch);
    auto texels = [&](const BurningView& v0)
    {
        BurningView v = v0;
        BurningView raw = v0;
        raw.roadHalf = 0.0f; // the front read on the road too (its ramp under the road's edge)
        const FrontDepthSupport depthSup = FrontDepthSupportOf(raw);
        const float d = std::max(DrawResidenceSec(v.model, v.residenceSec), 0.5f);
        // the square and a texel round it, wider on a side that borders a road cell (its verge runs on to the bare
        // edge)
        const float xLo0 = -hc - (v.roadSides & 2 ? cell : _burnTexel),
                    xHi0 = hc + (v.roadSides & 1 ? cell : _burnTexel);
        const float zLo0 = -hc - (v.roadSides & 8 ? cell : _burnTexel),
                    zHi0 = hc + (v.roadSides & 4 ? cell : _burnTexel);
        // (buildings builder) and on a side that borders a building's bare
        // cell, into the quarter of its square on this side (BuiltRunOn)
        const float xLo = v.builtSides & 2 ? std::min(xLo0, -hc - cell) : xLo0;
        const float xHi = v.builtSides & 1 ? std::max(xHi0, hc + cell) : xHi0;
        const float zLo = v.builtSides & 8 ? std::min(zLo0, -hc - cell) : zLo0;
        const float zHi = v.builtSides & 4 ? std::max(zHi0, hc + cell) : zHi0;
        const int i0 = static_cast<int>(std::floor((v.x + xLo - _burnX0) / _burnTexel));
        const int i1 = static_cast<int>(std::ceil((v.x + xHi - _burnX0) / _burnTexel));
        const int j0 = static_cast<int>(std::floor((v.z + zLo - _burnZ0) / _burnTexel));
        const int j1 = static_cast<int>(std::ceil((v.z + zHi - _burnZ0) / _burnTexel));
        for (int j = std::max(j0, 0); j < std::min(j1, size); ++j)
            for (int i = std::max(i0, 0); i < std::min(i1, size); ++i)
            {
                const float wx = _burnX0 + (i + 0.5f) * _burnTexel, wz = _burnZ0 + (j + 0.5f) * _burnTexel;
                const float ox = wx - v.x, oz = wz - v.z;
                const bool runOn = ox < xLo0 || ox > xHi0 || oz < zLo0 || oz > zHi0;
                if (runOn && !BuiltRunOn(v.builtSides, ox, oz, cell))
                    continue;
                float speed = 0.0f;
                const float a = FrontAgeAt(raw, ox, oz, cell, &speed);
                // metres behind the front (negative: ahead of it): on a seed's
                // field no deeper than its burnt area's nearest edge
                // (FrontDepthAt: beside an ignition line the head's speed put
                // the backing front's ground tens of metres in, follow-up 13)
                const float s = a > -1e8f ? FrontDepthAt(raw, depthSup, ox, oz, a, speed) : -1e9f;
                float e = BurnEdgeRamp(s, W);
                if (e <= 0.0f)
                    continue;
                // a road's bare surface: the ramp from its edge (positive on the verge)
                if (v.roadHalf > 0.0f)
                {
                    const float sr = ((ox - v.roadX) * v.roadDZ - (oz - v.roadZ) * v.roadDX) * v.roadSide - v.roadHalf;
                    e *= std::clamp(0.5f + sr / W, 0.0f, 1.0f);
                }
                // other bare ground beside it, and the square's own edge where no road cell lies beyond
                float ex = 0.0f, ez = 0.0f;
                if (v.bareSides)
                    EdgeWarp(wx + 37.0f, wz - 11.0f, ex, ez);
                auto side = [&](float into, bool bare)
                {
                    // into: metres inside the square from that side (negative: past it)
                    if (bare)
                        e *= std::clamp(0.5f + (into + ex) / W, 0.0f, 1.0f);
                };
                // (a building's bare cell is no edge: the char runs on into it)
                side(hc - ox, (v.bareSides & ~v.builtSides & 1) != 0);
                side(hc + ox, (v.bareSides & ~v.builtSides & 2) != 0);
                side(hc - oz, (v.bareSides & ~v.builtSides & 4) != 0);
                side(hc + oz, (v.bareSides & ~v.builtSides & 8) != 0);
                // past the square into a neighbour: only the edge's ramp (that neighbour, if caught, draws its own
                // char); into a building's bare cell (its quarter on this side) all of it
                const bool out = ((ox > hc && !(v.roadSides & 1)) || (ox < -hc && !(v.roadSides & 2)) ||
                                  (oz > hc && !(v.roadSides & 4)) || (oz < -hc && !(v.roadSides & 8))) &&
                                 !(v.builtSides && BuiltRunOn(v.builtSides, ox, oz, cell));
                float b = 110.0f;
                if (a > 0.0f)
                    b += 120.0f * std::clamp(a / d, 0.0f, 1.0f) + 25.0f * std::clamp((a - d) / d, 0.0f, 1.0f);
                if (out)
                    b = std::min(b, 109.0f);
                put(i, j, e * b);
            }
    };
    for (const BurningView& v : _views)
        texels(v);
    for (const BurningView& v : _edgeScratch)
        texels(v);
    // (kaiju beam ground) the beam's seared ground: its furrow black at the
    // core's track and scorched out to its ragged edge, the hit's blast mark
    // charred to the ash and scorched at its rim; each edge ragged by the
    // front's own edge noise (EdgeWarp), so no two marks are alike
    auto sm = [](float x)
    {
        x = std::clamp(x, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    };
    for (const BeamScorch& s : _beamScorch)
    {
        const float r = std::max(s.discR, s.halfW) * 1.4f + _burnTexel;
        const int i0 = static_cast<int>(std::floor((std::min(s.x0, s.x1) - r - _burnX0) / _burnTexel));
        const int i1 = static_cast<int>(std::ceil((std::max(s.x0, s.x1) + r - _burnX0) / _burnTexel));
        const int j0 = static_cast<int>(std::floor((std::min(s.z0, s.z1) - r - _burnZ0) / _burnTexel));
        const int j1 = static_cast<int>(std::ceil((std::max(s.z0, s.z1) + r - _burnZ0) / _burnTexel));
        const float sx = s.x1 - s.x0, sz = s.z1 - s.z0, sl2 = sx * sx + sz * sz;
        for (int j = std::max(j0, 0); j < std::min(j1, size); ++j)
            for (int i = std::max(i0, 0); i < std::min(i1, size); ++i)
            {
                const float wx = _burnX0 + (i + 0.5f) * _burnTexel, wz = _burnZ0 + (j + 0.5f) * _burnTexel;
                float ex = 0.0f, ez = 0.0f;
                EdgeWarp(wx * 2.3f + static_cast<float>(s.seed & 1023u), wz * 2.3f, ex, ez);
                const float n = std::clamp((ex + ez) / (2.0f * kEdgeNoiseM), -1.0f, 1.0f); // -1..1
                // the furrow
                const float t =
                    sl2 > 1e-6f ? std::clamp(((wx - s.x0) * sx + (wz - s.z0) * sz) / sl2, 0.0f, 1.0f) : 1.0f;
                const float fx = wx - (s.x0 + sx * t), fz = wz - (s.z0 + sz * t);
                const float df = std::sqrt(fx * fx + fz * fz);
                const float wf = s.halfW * (1.0f + kBeamScorchRagged * n);
                float b = 0.0f;
                if (df < wf)
                    b = 255.0f - 120.0f * sm(df / std::max(wf, 1e-3f));
                // the blast mark at the hit
                const float hx = wx - s.x1, hz = wz - s.z1;
                const float dh = std::sqrt(hx * hx + hz * hz);
                const float wd = s.discR * (1.0f + kBeamScorchRagged * n);
                if (dh < wd)
                    b = std::max(b, 235.0f - 125.0f * sm(dh / std::max(wd, 1e-3f)));
                put(i, j, b);
            }
    }
    _beamScorchDirty = false;
    // (the dance fix) Ground once burnt stays burnt: every texel at least
    // what the map before read there (LatchBurnMap), unless the fire was
    // cleared since (the grid's clock went back or it has fewer ignitions).
    BurnWindow win;
    win.x0 = _burnX0;
    win.z0 = _burnZ0;
    win.texelM = _burnTexel;
    win.size = size;
    if (g.simTime < _burnPrevSim || g.ignitions < _burnPrevIgn)
        _burnPrevWin = BurnWindow();
    if (_burnPrev.size() == static_cast<std::size_t>(_burnPrevWin.size) * static_cast<std::size_t>(_burnPrevWin.size))
        LatchBurnMap(_burnPrev.data(), _burnPrevWin, win, _burn.data());
    _burnPrevWin = win;
    _burnPrevSim = g.simTime;
    _burnPrevIgn = g.ignitions;
    _burnVersion++;
}

// ---- Each plant's own fire (the realism audit's fix 3) ----
// The plant table's version changes at most this often (the renderer
// re-uploads it then); a plant's times are in it, so the shader's look moves
// on smoothly between uploads.
constexpr double kPlantTableHz = 8.0;

// A plant's look from what reached it (FireSpreadWorld.hpp PlantLookOf): its
// flare's shape if it flared, the torch's start if it torched.
PlantLook PlantFireLook(const PlantFire& pf)
{
    const FlareShape s = FlareShapeOf(pf.p.cls, pf.p.h);
    const float torchSec = pf.torched ? static_cast<float>(pf.torchFront + kTorchDelaySec - pf.contact) : 0.0f;
    PlantLook k = PlantLookOf(pf.kind, pf.p.h, pf.kwM, pf.flameM, pf.flared ? &s : nullptr, pf.torched, torchSec);
    // (step 14) a flare its ledger lit after its contact
    if (pf.flared && pf.flareOffSec > 0.0f)
    {
        k.burn0Sec += pf.flareOffSec;
        k.burn1Sec += pf.flareOffSec;
    }
    return k;
}

// (the inside task) A building's look's extra feet (its rooms and openings,
// WriteBuildingRooms) lie this far (m) from its origin.
constexpr float kRoomExtDX[2] = {0.37f, -0.43f}, kRoomExtDZ[2] = {0.61f, 0.29f};
// The first extra foot carries kRoomExtOpenings openings, the second the rest.
constexpr int kRoomExtOpenings = 7;
// Their last field: the shader finds them by it (burnInterior).
constexpr float kRoomMark = 7778.0f;

void FireWorld::CollectBuildingFeet(std::vector<PlantFootRef>& out, const Building* skip, int skipExt)
{
    // every building's feet holding slots (its main foot, its extra feet),
    // but skip's (all of them with skipExt < 0, else only that extra foot)
    for (Building& bd : _bld)
    {
        const bool self = &bd == skip;
        if (self && skipExt < 0)
            continue;
        const Vector3 p = bd.obj ? bd.obj->Position() : Vector3(bd.cx, bd.y, bd.cz);
        if (bd.slots[0] >= 0)
            out.push_back({p.X(), p.Z(), bd.slots});
        for (int e = 0; e < 2; ++e)
            if (bd.xslots[e][0] >= 0 && !(self && e == skipExt))
                out.push_back({p.X() + kRoomExtDX[e], p.Z() + kRoomExtDZ[e], bd.xslots[e]});
    }
}

void FireWorld::ClearPlants()
{
    _pf.clear();
    _pfByKey.clear();
    _pfCells.clear();
    _pfSeen.clear();
    _pfSched.clear();
    _pfTable = PlantTable();
    for (Building& bd : _bld)
    {
        std::fill(std::begin(bd.slots), std::end(bd.slots), -1);
        for (auto& x : bd.xslots)
            std::fill(std::begin(x), std::end(x), -1);
    }
    ++_pfVersion;
    _pfDirty = _pfFull = false;
    _pfBumpAt = -1.0e9;
    _pfFinalAt = 0.0;
    _pfContacts = _pfFlared = _pfTorched = 0;
    _heatPfWrecks.clear();
}

void FireWorld::WritePlant(const PlantFire& pf)
{
    const PlantLook& k = pf.look;
    for (const int s : pf.slots)
    {
        if (s < 0)
            continue;
        float* d = _pfTable.Slot(s);
        d[kPlantY] = pf.p.y;
        d[kPlantH] = pf.p.h;
        d[kPlantContact] = pf.contact < 0.0 ? kPlantNotYet
                           : pf.final       ? kPlantLongAgo
                                            : static_cast<float>(std::fmod(pf.contact, kPlantClockWrap));
        d[kPlantDirX] = pf.dirX;
        d[kPlantDirZ] = pf.dirZ;
        d[kPlantScorchTop] = k.scorchTopM;
        d[kPlantScorchRise] = k.scorchRiseSec;
        d[kPlantBarkWind] = k.barkWindM;
        d[kPlantBarkLee] = k.barkLeeM;
        d[kPlantBurn0] = k.burn0Sec;
        d[kPlantBurn1] = k.burn1Sec;
        d[kPlantSweepMax] = k.sweepMax;
        d[kPlantGoneThreshold] =
            k.strands ? PlantStrandHalfWidth(1.0f - k.goneShare) : PlantNoiseThreshold(k.goneShare);
        d[kPlantKeptChar] = k.keptChar;
        d[kPlantFrameTop] = k.frameTopM;
        d[kPlantKeepBelow] = k.keepBelowM;
        d[kPlantClump] = k.clumpM;
        d[kPlantGlow] = k.glow;
        d[kPlantScorchChar] = k.scorchChar;
        d[kPlantStrands] = k.strands ? 1.0f : 0.0f;
    }
    _pfDirty = true;
}

bool FireWorld::InsertPlant(PlantFire& pf, int reserve)
{
    if (_pfTable.slots == 0)
        _pfTable.Reset(_pfStartSlots);
    if (_pfTable.Insert(pf.p.x, pf.p.z, pf.slots, reserve))
        return true;
    // Too full: a table twice the size holds every foot again, the buildings'
    // first (end-state agent: a burnt building's look lasts as long as the
    // building; a plant refused at the largest table leaves every slot as it
    // was, where it once cleared every building's).
    std::vector<PlantFootRef> blds, plants;
    blds.reserve(_bld.size());
    CollectBuildingFeet(blds, nullptr, -1);
    plants.reserve(_pf.size());
    for (PlantFire& o : _pf)
        plants.push_back({o.p.x, o.p.z, o.slots});
    bool grew = false;
    int dropped = 0;
    if (PlantTableAdd(_pfTable, {pf.p.x, pf.p.z, pf.slots}, false, reserve, _pfMaxSlots, blds, plants, grew, dropped))
    {
        if (grew)
        {
            RewriteTableLooks();
            LOG_INFO(Script, "UDFIRE;event=planttable;slots={};plants={}", _pfTable.slots, _pf.size() + 1);
        }
        return true;
    }
    if (!_pfFull)
        LOG_WARN(Script, "UDFIRE;event=planttable;full;slots={};plants={}", _pfTable.slots, _pf.size());
    _pfFull = true;
    return false;
}

int FireWorld::BuildingSlotReserve() const
{
    int without = 0;
    for (const Building& bd : _bld)
        if (bd.slots[0] < 0 && bd.kind != BuildingKind::Never && bd.kind != BuildingKind::Fence)
            ++without;
    return PlantBuildingReserve(without);
}

void FireWorld::RewriteTableLooks()
{
    for (const PlantFire& o : _pf)
        WritePlant(o);
    for (Building& bd : _bld)
        if (bd.slots[0] >= 0)
        {
            const float tb = static_cast<float>(bd.tb);
            WriteBuildingLook(bd, tb, BuildingPhaseAt(bd.tl, tb));
        }
    _pfDirty = true;
}

void FireWorld::RegisterPlantCell(int ci, int cj, float cellM)
{
    if (!GLandscape)
        return;
    const std::uint64_t ck =
        (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ci)) << 32) | static_cast<std::uint32_t>(cj);
    const auto ins = _pfCells.emplace(ck, std::vector<int>());
    if (!ins.second)
        return;
    std::vector<int>& list = ins.first->second;
    // (end-state agent) room held back for the buildings with no slots yet
    const int reserve = BuildingSlotReserve();
    const float x0 = static_cast<float>(ci) * cellM, z0 = static_cast<float>(cj) * cellM;
    const int gx0 = static_cast<int>(std::floor(x0 * InvLandGrid)),
              gx1 = static_cast<int>(std::floor((x0 + cellM) * InvLandGrid));
    const int gz0 = static_cast<int>(std::floor(z0 * InvLandGrid)),
              gz1 = static_cast<int>(std::floor((z0 + cellM) * InvLandGrid));
    for (int cz = gz0; cz <= gz1; ++cz)
        for (int cx = gx0; cx <= gx1; ++cx)
        {
            if (!InRange(cz, cx))
                continue;
            const ObjectList& objs = GLandscape->GetObjects(cz, cx);
            for (int i = 0; i < objs.Size(); ++i)
            {
                Object* obj = objs[i];
                if (!obj || !obj->GetShape())
                    continue;
                const LODShape* shape = obj->GetShape();
                const MapType mt = shape->GetMapType();
                if (mt != MapTree && mt != MapSmallTree && mt != MapBush)
                    continue;
                const Vector3 pos = obj->Position();
                if (pos.X() < x0 || pos.X() >= x0 + cellM || pos.Z() < z0 || pos.Z() >= z0 + cellM)
                    continue;
                const std::uint64_t key = PlantKey(pos.X(), pos.Z());
                if (_pfByKey.count(key) || _pfTable.Find(pos.X(), pos.Z()) >= 0)
                    continue;
                PlantFire pf;
                Plant& p = pf.p;
                p.x = pos.X();
                p.z = pos.Z();
                p.y = GLandscape->SurfaceY(p.x, p.z);
                p.h = (shape->Max().Y() - shape->Min().Y()) * obj->Scale();
                p.r = 0.25f * ((shape->Max().X() - shape->Min().X()) + (shape->Max().Z() - shape->Min().Z())) *
                      obj->Scale();
                p.name = (const char*)shape->GetName();
                if (mt == MapBush)
                {
                    // Its class by its shape's name, as FuelAt reads it (the
                    // consult's species answer for Abel).
                    std::string n = p.name;
                    std::transform(n.begin(), n.end(), n.begin(),
                                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
                    p.cls = n.find("rakosi") != std::string::npos    ? PlantClass::Reed
                            : n.find("listnac") != std::string::npos ? PlantClass::Leafy
                                                                     : PlantClass::Thicket;
                    pf.kind = p.cls == PlantClass::Reed    ? PlantKind::Reed
                              : p.cls == PlantClass::Leafy ? PlantKind::Leafy
                                                           : PlantKind::Thicket;
                }
                else
                {
                    const TreeKind tk = KindOf(shape, false);
                    if (tk == TreeKind::Olive)
                    {
                        p.cls = PlantClass::Olive;
                        pf.kind = PlantKind::Olive;
                    }
                    else
                        pf.kind = tk == TreeKind::Broadleaf ? PlantKind::Broadleaf : PlantKind::Pine;
                }
                if (!InsertPlant(pf, reserve))
                    continue;
                const int idx = static_cast<int>(_pf.size());
                _pf.push_back(std::move(pf));
                WritePlant(_pf.back());
                _pfByKey.emplace(key, idx);
                list.push_back(idx);
            }
        }
}

void FireWorld::OfferPlant(int idx, const BurningView& v, double caught, float cellM, float wdx, float wdz,
                           float wind10)
{
    PlantFire& pf = _pf[idx];
    if (pf.contact >= 0.0 && !pf.heatContact)
        return;
    const Plant& p = pf.p;
    // How near the drawn flames must come: a bush's, a reed clump's or an
    // olive's crown edge (its crown hangs low), a tree's ground under its crown.
    const bool tree = pf.kind == PlantKind::Pine || pf.kind == PlantKind::Broadleaf;
    const float rc = std::max(0.2f, tree ? std::min(kPlantTreeReachShare * p.r, kPlantTreeReachMaxM) : p.r);
    float fx = v.frontX, fz = v.frontZ;
    if (v.crossSec <= 0.0f || fx * fx + fz * fz < 0.25f)
    {
        fx = wdx;
        fz = wdz;
    }
    const float half = 0.5f * cellM;
    // The cell's square must come within that reach of the plant ...
    const float nx = std::clamp(p.x, v.x - half, v.x + half), nz = std::clamp(p.z, v.z - half, v.z + half);
    if ((nx - p.x) * (nx - p.x) + (nz - p.z) * (nz - p.z) > rc * rc)
        return;
    // ... and its front reaches first the point of it on the side it comes from.
    float qx = std::clamp(p.x - rc * fx, v.x - half, v.x + half);
    float qz = std::clamp(p.z - rc * fz, v.z - half, v.z + half);
    if ((qx - p.x) * (qx - p.x) + (qz - p.z) * (qz - p.z) > rc * rc * 1.0001f)
    {
        qx = nx;
        qz = nz;
    }
    const double t = caught + static_cast<double>(DrawnReachSec(v, qx, qz, cellM));
    if (t < pf.candidate)
    {
        pf.candidate = t;
        pf.kwM = v.intensityKwM;
        pf.flameM = v.flameMaxM;
        pf.dirX = fx;
        pf.dirZ = fz;
        pf.midflame = (v.sheltered ? 0.15f : Model(v.model).waf) * wind10;
    }
    if (!pf.scheduled)
    {
        pf.scheduled = true;
        _pfSched.push_back(idx);
    }
}

void FireWorld::ReachPlant(PlantFire& pf, float wdx, float wdz, const Vector3& cam)
{
    // A reach found late (its cell seen after the moment) starts now, so no
    // flare or scorch ever jumps part way in.
    const double late = _clock - pf.candidate;
    // (step 14) a plant its heat reached first keeps that contact
    if (!pf.heatContact)
    {
        pf.contact = late > 0.5 ? _clock : pf.candidate;
        _pfContacts++;
    }
    pf.heatContact = false;
    const Plant& p = pf.p;
    // (step 14, heat on) a bush's flare comes from its foliage's ledger, not
    // from the flames' length (HeatPlantStep)
    if (!(_heat && HeatPlantKind(pf.kind)) && (pf.kind == PlantKind::Thicket || pf.kind == PlantKind::Leafy ||
                                               pf.kind == PlantKind::Reed || pf.kind == PlantKind::Olive))
    {
        // Its flare (a bush, a reed clump or an olive), if the flames that
        // reached it are strong enough for its class; it starts as they touch it.
        const bool flares = p.cls == PlantClass::Olive   ? pf.kwM >= kOliveMinKwM
                            : p.cls == PlantClass::Leafy ? pf.flameM >= kLeafyMinShare * p.h
                                                         : pf.flameM >= kFlareMinFlameM;
        if (flares)
        {
            const std::uint64_t pk = PlantKey(p.x, p.z);
            Flare fl;
            fl.p = p;
            fl.start = pf.contact;
            fl.midflame = pf.midflame;
            fl.dirX = wdx;
            fl.dirZ = wdz;
            fl.key = static_cast<std::uint32_t>(pk ^ (pk >> 29)) * 2654435761U;
            _flares.push_back(std::move(fl));
            _stats.flaresTotal++;
            pf.flared = true;
            _pfFlared++;
        }
    }
    pf.look = PlantFireLook(pf);
    if (_heat && HeatPlantKind(pf.kind))
        HeatPlantLook(pf, 0.0f);
    WritePlant(pf);
    const float dx = p.x - cam.X(), dz = p.z - cam.Z();
    if (dx * dx + dz * dz < kPlantLogM * kPlantLogM)
        LOG_INFO(Script,
                 "UDFIRE;event=plantfire;shape={};kind={};h={:.2f};r={:.2f};x={:.1f};z={:.1f};contact={:.2f};"
                 "late={:.2f};kwm={:.0f};flame={:.2f};flare={};torch={};scorch={:.2f};barkW={:.2f};barkL={:.2f};"
                 "gone={:.2f};sweep={:.1f}-{:.1f}",
                 p.name.c_str(), static_cast<int>(pf.kind), p.h, p.r, p.x, p.z, pf.contact, late, pf.kwM, pf.flameM,
                 pf.flared ? 1 : 0, pf.torched ? 1 : 0, pf.look.scorchTopM, pf.look.barkWindM, pf.look.barkLeeM,
                 pf.look.goneShare, pf.look.burn0Sec, pf.look.burn1Sec);
}

void FireWorld::StartFlare(PlantFire& pf, double start, float wdx, float wdz)
{
    const Plant& p = pf.p;
    const std::uint64_t pk = PlantKey(p.x, p.z);
    Flare fl;
    fl.p = p;
    fl.start = start;
    fl.midflame = pf.midflame;
    fl.dirX = wdx;
    fl.dirZ = wdz;
    fl.key = static_cast<std::uint32_t>(pk ^ (pk >> 29)) * 2654435761U;
    _flares.push_back(std::move(fl));
    _stats.flaresTotal++;
    pf.flared = true;
    _pfFlared++;
}

void FireWorld::HeatPlantLook(PlantFire& pf, float dtSec)
{
    // its scorch from its leaf ledger (none until the lethal dose), higher on
    // the side its heat came from; with a flare the sweep's own look stays
    // and the scorch is the higher of the two
    const std::size_t k = static_cast<std::size_t>(&pf - _pf.data());
    PlantHeatState st;
    const bool have = k < _heatPfObj.size() && _heatPfObj[k] >= 0 && _heatShadow.PlantHeat(_heatPfObj[k], st);
    // (step 16) the drawn top follows the ledger's with kHeatScorchLagSec
    // over dtSec (0: where it stands now)
    const float target = have ? HeatScorchTopM(st.level, pf.p.h) : 0.0f;
    const float top = HeatScorchLagTopM(pf.heatTopM, target, dtSec);
    pf.look.scorchTopM = pf.flared ? std::max(pf.look.scorchTopM, top) : top;
    pf.look.scorchRiseSec = kHeatScorchRiseSec;
    if (have && (st.fromX != 0.0f || st.fromZ != 0.0f))
    {
        // the shader's side: +1 where (p - foot) . dir > 0, the scorch's top
        // highest there: the side facing the heat
        pf.dirX = st.fromX;
        pf.dirZ = st.fromZ;
    }
    pf.heatTopM = top;
}

void FireWorld::HeatPlantStep()
{
    // (step 14, heat on) The plants round each burning wreck are known from
    // its first heat step (a bush 2 to 3 m from a burning jeep on bare ground
    // has no burning cell to register it), once each.
    const float cellM = _grid->GetParams().cellM;
    for (const Wreck& w : _wrecks)
        if (_heatPfWrecks.insert(w.id).second)
        {
            const int ci = static_cast<int>(std::floor(w.x / cellM)), cj = static_cast<int>(std::floor(w.z / cellM));
            for (int dj = -1; dj <= 1; ++dj)
                for (int di = -1; di <= 1; ++di)
                    RegisterPlantCell(ci + di, cj + dj, cellM);
        }
    float wdx = 0.0f, wdz = 0.0f;
    BaseWind(wdx, wdz);
    const float wl = std::sqrt(wdx * wdx + wdz * wdz);
    const float wind10 = wl;
    if (wl > 1e-3f)
    {
        wdx /= wl;
        wdz /= wl;
    }
    else
    {
        wdx = 0.0f;
        wdz = 1.0f;
    }
    const Vector3 cam = GLOB_SCENE && GLOB_SCENE->GetCamera() ? GLOB_SCENE->GetCamera()->Position() : Vector3(0, 0, 0);
    for (std::size_t k = 0; k < _heatPfObj.size() && k < _pf.size(); ++k)
    {
        if (_heatPfObj[k] < 0)
            continue;
        PlantFire& pf = _pf[k];
        PlantHeatState st;
        if (!_heatShadow.PlantHeat(_heatPfObj[k], st))
            continue;
        const char* what = nullptr;
        // Its leaves brown, or its foliage lights, before any front reached
        // it: its contact is its heat's.
        if (pf.contact < 0.0 && (st.scorchClock >= 0.0 || st.ignited))
        {
            pf.contact = st.scorchClock >= 0.0 ? st.scorchClock : st.igniteClock;
            pf.heatContact = true;
            if (pf.midflame <= 0.0f)
                pf.midflame = 0.4f * wind10;
            _pfContacts++;
            pf.look = PlantFireLook(pf);
            what = "scorch";
        }
        if (pf.contact < 0.0)
            continue;
        if (st.ignited && !pf.flared && st.igniteClock >= 0.0)
        {
            // (a flare long after its contact restarts its look's clock: the
            // shader's wraps at kPlantClockWrap)
            if (st.igniteClock - pf.contact > 0.5 * kPlantFinalSec)
            {
                pf.contact = st.igniteClock;
                pf.final = false;
            }
            StartFlare(pf, st.igniteClock, wdx, wdz);
            pf.flareOffSec = static_cast<float>(std::max(st.igniteClock - pf.contact, 0.0));
            pf.look = PlantFireLook(pf);
            what = "flare";
        }
        const float oldX = pf.dirX, oldZ = pf.dirZ;
        HeatPlantLook(pf, kHeatStepSec);
        // (step 16) against the top last drawn: the lagged top creeps up a
        // little each step
        const bool moved = std::fabs(pf.heatTopM - pf.heatTopDrawn) > 0.02f || std::fabs(pf.dirX - oldX) > 0.05f ||
                           std::fabs(pf.dirZ - oldZ) > 0.05f;
        if (!moved && !what)
            continue;
        pf.heatTopDrawn = pf.heatTopM;
        WritePlant(pf);
        const int lv = st.level >= kHeatScorchFull ? 3 : (st.level >= 2.0f ? 2 : (st.level >= 1.0f ? 1 : 0));
        if (!what && lv > pf.heatLevelLogged)
            what = "level";
        if (!what)
            continue;
        pf.heatLevelLogged = std::max(pf.heatLevelLogged, lv);
        const float dx = pf.p.x - cam.X(), dz = pf.p.z - cam.Z();
        if (dx * dx + dz * dz < kPlantLogM * kPlantLogM)
            LOG_INFO(Script,
                     "UDFIRE;event=plantheat;what={};shape={};kind={};h={:.2f};x={:.1f};z={:.1f};level={:.2f};"
                     "top={:.2f};from={:.2f},{:.2f};qpeak={:.1f};contact={:.1f};flared={};t={:.1f}",
                     what, pf.p.name.c_str(), static_cast<int>(pf.kind), pf.p.h, pf.p.x, pf.p.z, st.level, pf.heatTopM,
                     pf.dirX, pf.dirZ, st.qPeak, pf.contact, pf.flared ? 1 : 0, _clock);
    }
}

void FireWorld::UpdatePlants(const std::vector<BurningView>& views, float wdx, float wdz, float wind10,
                             const Vector3& cam)
{
    const float cellM = _grid->GetParams().cellM;
    auto cellKeyOf = [](int ci, int cj)
    { return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ci)) << 32) | static_cast<std::uint32_t>(cj); };
    // A cell seen burning for the first time: the plants in it and round it
    // are known from now on, and the moment its drawn flames reach each one.
    for (const BurningView& v : views)
    {
        if (v.model == 0 || !_pfSeen.insert(PlantCellKey(v.x, v.z, cellM)).second)
            continue;
        const int ci = static_cast<int>(std::floor(v.x / cellM)), cj = static_cast<int>(std::floor(v.z / cellM));
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di)
                RegisterPlantCell(ci + di, cj + dj, cellM);
        const double caught = _clock - v.age;
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di)
            {
                const auto it = _pfCells.find(cellKeyOf(ci + di, cj + dj));
                if (it == _pfCells.end())
                    continue;
                for (const int idx : it->second)
                    OfferPlant(idx, v, caught, cellM, wdx, wdz, wind10);
            }
    }
    // A torching crown: its tree (the cell's, as the fire model chose it).
    for (const BurningView& v : views)
    {
        if (!v.torching || v.treeH <= 0.0f)
            continue;
        const float tx = v.x + v.treeOX, tz = v.z + v.treeOZ;
        const auto it = _pfCells.find(PlantCellKey(tx, tz, cellM));
        if (it == _pfCells.end())
            continue;
        int best = -1;
        float bestD2 = 1.0f;
        for (const int idx : it->second)
        {
            const PlantFire& o = _pf[idx];
            const float d2 = (o.p.x - tx) * (o.p.x - tx) + (o.p.z - tz) * (o.p.z - tz);
            if (o.kind == PlantKind::Pine && d2 < bestD2)
            {
                bestD2 = d2;
                best = idx;
            }
        }
        if (best < 0 || _pf[best].torched)
            continue;
        PlantFire& pf = _pf[best];
        pf.torched = true;
        pf.torchFront = _clock - v.torchAge;
        _pfTorched++;
        if (pf.contact >= 0.0)
        {
            pf.look = PlantFireLook(pf);
            WritePlant(pf);
        }
        const float dx = pf.p.x - cam.X(), dz = pf.p.z - cam.Z();
        if (dx * dx + dz * dz < kPlantLogM * kPlantLogM)
            LOG_INFO(Script, "UDFIRE;event=planttorch;shape={};h={:.2f};x={:.1f};z={:.1f};front={:.2f};contact={:.2f}",
                     pf.p.name.c_str(), pf.p.h, pf.p.x, pf.p.z, pf.torchFront, pf.contact);
    }
    // The plants the drawn flames reach now.
    for (std::size_t n = 0; n < _pfSched.size();)
    {
        PlantFire& pf = _pf[_pfSched[n]];
        if (_clock < pf.candidate)
        {
            ++n;
            continue;
        }
        ReachPlant(pf, wdx, wdz, cam);
        _pfSched[n] = _pfSched.back();
        _pfSched.pop_back();
    }
    // Looks long settled are final (the shader's clock wraps).
    if (_clock - _pfFinalAt >= 2.0)
    {
        _pfFinalAt = _clock;
        for (PlantFire& pf : _pf)
            if (pf.contact >= 0.0 && !pf.final && _clock - pf.contact > kPlantFinalSec)
            {
                pf.final = true;
                WritePlant(pf);
            }
    }
    if (_pfDirty && _clock - _pfBumpAt >= 1.0 / kPlantTableHz)
    {
        ++_pfVersion;
        _pfDirty = false;
        _pfBumpAt = _clock;
    }
}

bool FireWorld::PlantLeavesGone(const Object* obj, bool& found) const
{
    found = false;
    const Vector3 p = obj->Position();
    const auto it = _pfByKey.find(PlantKey(p.X(), p.Z()));
    if (it == _pfByKey.end())
        return false;
    found = true;
    const PlantFire& pf = _pf[it->second];
    const PlantLook& k = pf.look;
    if (pf.contact < 0.0 || k.goneShare < 0.7f || k.burn1Sec <= k.burn0Sec)
        return false;
    return _clock - pf.contact >= k.burn0Sec + 0.8f * (k.burn1Sec - k.burn0Sec);
}

// ---- Buildings (buildings builder; the wildfire consult, 2026-11-18, tenth answer) ----
namespace
{
// A building's pass is looked for from the cells seen burning within this of
// its footprint (its apron and a cell's run on), and drawn again only this
// long after the last (another fire passing it).
constexpr float kBuildingPassReachM = kBuildingApronM + 4.0f;
constexpr double kBuildingRepassSec = 600.0;
// A shape whose footprint is under this (m2) is no building (a sign, a post).
constexpr float kBuildingMinAreaM2 = 1.5f;
// Its wall tops as a share of its height (a pitched roof above them); a
// church's nave under its tower lower.
constexpr float kBuildingWallShare = 0.6f, kChurchWallShare = 0.35f, kChurchRidgeShare = 0.55f;
// A bush or a conifer this near its footprint stands against it.
constexpr float kBuildingVegM = 2.5f;
// Its windows: one per kWindowSpacingM of wall (at least one on a long side),
// the ground floor's opening kWindowSillM to kWindowTopM up, an upper
// floor's kWindowUpperM higher where its walls stand over kWindowUpperFromM;
// at most kWindowsMax.
constexpr float kWindowSpacingM = 3.5f, kWindowSillM = 1.0f, kWindowTopM = 2.1f, kWindowUpperM = 2.9f;
constexpr float kWindowUpperFromM = 5.0f;
constexpr int kWindowsMax = 12;
// Its smoke per MW of its peak (PlumeSource units: furnishings, paint, tar
// and timber burn dense and black; a grass cell's 0.001 a kW), and its
// smoke's share once burnt down (a shell smoking thinly; a barn's hay white
// and thicker).
constexpr float kBuildingSmokePerMW = 3.0f;
constexpr float kShellSmoke = 0.06f, kHaySmoke = 0.25f, kHeapSmoke = 0.03f;
// Its heat lights the cured grass round it each point in this mean time (s)
// at its peak (the shared draws; the wrecks builder's heatMeanSec).
constexpr float kBuildingHeatMeanSec = 60.0f;
// Its burnt look is written to the plant table at most this often (s).
constexpr double kBuildingLookSec = 2.0;
// A deterministic draw (0..1): the building's seed, the draw's number and
// the run's seed (s_bldRunSeed: new each game, or fireSpreadSet "bseed"), so
// a run repeats with one run seed.
float BuildingDraw(std::uint32_t seed, int k)
{
    return BuildingDrawFor(seed, k, s_bldRunSeed);
}
// A stone house's, church's or masonry shed's roof falls in over this from
// its collapse (WriteBuildingLook: the shader cuts it in ragged holes); its
// burnt shell's stage 1 is worn from kShellDoneRoof of the fall on (the cut
// has taken every roof face by 0.875: burnBuilding's roof * 1.2 - 0.05).
constexpr float kRoofFallSec = 90.0f;
constexpr float kShellDoneRoof = 0.9f;

float Ss(float e0, float e1, float x)
{
    const float k = std::clamp((x - e0) / std::max(e1 - e0, 1e-3f), 0.0f, 1.0f);
    return k * k * (3.0f - 2.0f * k);
}
} // namespace

BuildingKind FireWorld::BuildingKindOfShape(const LODShape* shape, MapType mt)
{
    const auto it = _bldKind.find(shape);
    if (it != _bldKind.end())
        return it->second;
    std::string n = (const char*)shape->GetName();
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const int m = mt == MapChurch                        ? 1
                  : mt == MapChapel                      ? 2
                  : mt == MapBunker || mt == MapFortress ? 3
                  : mt == MapFuelstation                 ? 4
                  : mt == MapHospital                    ? 5
                  : mt == MapFence                       ? 6
                                                         : 0;
    // (lower than kBuildingMinHeightM: no building, an obstacle course's
    // timber or a low wall; it never burns as one)
    const BuildingKind k = m != 6 && shape->Max().Y() - shape->Min().Y() < kBuildingMinHeightM
                               ? BuildingKind::Never
                               : BuildingKindOf(m, n.c_str());
    _bldKind.emplace(shape, k);
    LOG_INFO(Script, "UDFIRE;event=buildingkind;shape={};map={};kind={};w={:.1f};l={:.1f};h={:.1f}", n.c_str(),
             static_cast<int>(mt), static_cast<int>(k), shape->Max().X() - shape->Min().X(),
             shape->Max().Z() - shape->Min().Z(), shape->Max().Y() - shape->Min().Y());
    return k;
}

int FireWorld::RegisterBuilding(Object* obj, const LODShape* shape, MapType mt)
{
    const auto it = _bldByObj.find(obj);
    if (it != _bldByObj.end())
        return it->second;
    const Vector3 lo = shape->Min(), hi = shape->Max();
    const float sc = obj->Scale();
    Building b;
    b.obj = obj;
    b.name = (const char*)shape->GetName();
    const bool firstOfShape = _bldKind.find(shape) == _bldKind.end(); // (H3: its walls logged once)
    b.kind = BuildingKindOfShape(shape, mt);
    b.hx = 0.5f * (hi.X() - lo.X()) * sc;
    b.hz = 0.5f * (hi.Z() - lo.Z()) * sc;
    if ((b.kind == BuildingKind::Fence ? 4.0f * std::max(b.hx, b.hz) * 0.25f : 4.0f * b.hx * b.hz) <
            kBuildingMinAreaM2 ||
        (b.kind == BuildingKind::Never && mt == MapFence) || !GLandscape)
    {
        _bldByObj.emplace(obj, -1);
        return -1;
    }
    const Vector3 mid = obj->PositionModelToWorld((lo + hi) * 0.5f);
    b.cx = mid.X();
    b.cz = mid.Z();
    const Vector3 xa = obj->DirectionAside(), za = obj->Direction();
    const float xl = std::sqrt(xa.X() * xa.X() + xa.Z() * xa.Z()), zl = std::sqrt(za.X() * za.X() + za.Z() * za.Z());
    b.ax = xl > 1e-4f ? xa.X() / xl : 1.0f;
    b.az = xl > 1e-4f ? xa.Z() / xl : 0.0f;
    b.bx = zl > 1e-4f ? za.X() / zl : -b.az;
    b.bz = zl > 1e-4f ? za.Z() / zl : b.ax;
    b.y = GLandscape->SurfaceY(b.cx, b.cz);
    const float top = mid.Y() + 0.5f * (hi.Y() - lo.Y()) * sc;
    b.h = std::clamp(top - b.y, 1.5f, 60.0f);
    b.wallM = (b.kind == BuildingKind::Church ? kChurchWallShare : kBuildingWallShare) * b.h;
    // (end-state agent) a house's own eave line (FireShell.hpp ShellWallTopOf:
    // the lowest edge of its roof faces), where its shell is cut and its roof
    // drops in the burnt look; a church keeps its share (its tower)
    if (b.kind != BuildingKind::Church && b.kind != BuildingKind::Fence && b.kind != BuildingKind::Never)
    {
        const float eave =
            obj->PositionModelToWorld(Vector3(0.0f, ShellWallTopOf(ShellSourceOf(shape)), 0.0f)).Y() - b.y;
        if (eave > 1.5f && eave < b.h)
            b.wallM = eave;
    }
    // (H3) its walls as its burnt shell measures them, where its window flames stand
    b.walls = WallFrameOf(nullptr, 0.0f, 0.0f, sc, b.hx, b.hz);
    if (b.kind != BuildingKind::Fence && b.kind != BuildingKind::Never)
    {
        float box[4];
        if (ShellWallBoxOf(ShellSourceOf(shape), b.kind == BuildingKind::Church, box))
            b.walls = WallFrameOf(box, 0.5f * (lo.X() + hi.X()), 0.5f * (lo.Z() + hi.Z()), sc, b.hx, b.hz);
        if (firstOfShape)
            LOG_INFO(Script,
                     "UDFIRE;event=buildingwalls;shape={};box={:.2f}x{:.2f};walls={:.2f}x{:.2f};off={:.2f},{:.2f};"
                     "measured={}",
                     b.name.c_str(), 2.0f * b.hx, 2.0f * b.hz, 2.0f * b.walls.hx, 2.0f * b.walls.hz, b.walls.ox,
                     b.walls.oz, b.walls.measured ? 1 : 0);
    }
    // (the inside task) its openings and rooms, in its own frame from its origin
    if (b.kind == BuildingKind::StoneHouse || b.kind == BuildingKind::Masonry || b.kind == BuildingKind::Church)
    {
        std::vector<OpeningRect> rects;
        float footY = 0.0f, box[4];
        const bool church = b.kind == BuildingKind::Church;
        if (ShellWallBoxOf(ShellSourceOf(shape), church, box) &&
            ShellOpeningsOf(ShellSourceOf(shape), church, rects, footY))
        {
            const Vector3 o = obj->Position();
            auto frame = [&](float mx, float my, float mz, float& lx, float& lz, float& ly)
            {
                const Vector3 w = obj->PositionModelToWorld(Vector3(mx, my, mz));
                const float dx = w.X() - o.X(), dz = w.Z() - o.Z();
                lx = dx * b.ax + dz * b.az;
                lz = dx * b.bx + dz * b.bz;
                ly = w.Y() - b.y;
            };
            float x0, z0, x1, z1, yy;
            frame(box[0], footY, box[2], x0, z0, yy);
            frame(box[1], footY, box[3], x1, z1, yy);
            b.wallsBox[0] = std::min(x0, x1);
            b.wallsBox[1] = std::max(x0, x1);
            b.wallsBox[2] = std::min(z0, z1);
            b.wallsBox[3] = std::max(z0, z1);
            b.rooms =
                RoomGridOf(b.wallsBox[1] - b.wallsBox[0], b.wallsBox[3] - b.wallsBox[2], b.wallM, kWindowUpperFromM);
            int glass = 0, painted = 0;
            for (const OpeningRect& r : rects)
            {
                // its corners: along its wall at the wall's plane
                const bool alongX = r.side < 2;
                const float plane = r.side == 0 ? box[3] : r.side == 1 ? box[2] : r.side == 2 ? box[1] : box[0];
                float pa[2], pb[2], ya, yb;
                frame(alongX ? r.a0 : plane, r.y0, alongX ? plane : r.a0, pa[0], pa[1], ya);
                frame(alongX ? r.a1 : plane, r.y1, alongX ? plane : r.a1, pb[0], pb[1], yb);
                Building::Open op;
                op.side = r.side;
                op.kind = r.kind;
                op.a0 = std::min(alongX ? pa[0] : pa[1], alongX ? pb[0] : pb[1]);
                op.a1 = std::max(alongX ? pa[0] : pa[1], alongX ? pb[0] : pb[1]);
                op.y0 = std::min(ya, yb);
                op.y1 = std::max(ya, yb);
                const float mx = alongX ? 0.5f * (op.a0 + op.a1) : 0.5f * (b.wallsBox[0] + b.wallsBox[1]);
                const float mz = alongX ? 0.5f * (b.wallsBox[2] + b.wallsBox[3]) : 0.5f * (op.a0 + op.a1);
                const float u = (alongX ? mx - 0.5f * (b.wallsBox[0] + b.wallsBox[1]) : 0.0f) /
                                std::max(b.wallsBox[1] - b.wallsBox[0], 0.5f);
                const float w = (alongX ? 0.0f : mz - 0.5f * (b.wallsBox[2] + b.wallsBox[3])) /
                                std::max(b.wallsBox[3] - b.wallsBox[2], 0.5f);
                // (an opening on a side wall opens into the room at that end)
                const float uu = alongX ? u : (r.side == 2 ? 0.49f : -0.49f);
                const float ww = alongX ? (r.side == 0 ? 0.49f : -0.49f) : w;
                op.room = RoomOf(b.rooms, uu, ww, 0.5f * (op.y0 + op.y1));
                b.open.push_back(op);
                (r.kind == OpeningKind::Glass ? glass : painted)++;
            }
            if (firstOfShape)
                for (const Building::Open& op : b.open)
                    LOG_INFO(
                        Script,
                        "UDFIRE;event=buildingopening;shape={};side={};a={:.2f},{:.2f};y={:.2f},{:.2f};kind={};room={}",
                        b.name.c_str(), op.side, op.a0, op.a1, op.y0, op.y1,
                        op.kind == OpeningKind::Glass ? "glass" : "painted", op.room);
            if (firstOfShape)
                LOG_INFO(Script,
                         "UDFIRE;event=buildingopenings;shape={};n={};glass={};painted={};rooms={}x{}x{};first="
                         "{:.2f},{:.2f},{:.2f},{:.2f},{}",
                         b.name.c_str(), b.open.size(), glass, painted, b.rooms.nx, b.rooms.nz, b.rooms.floors,
                         b.open.empty() ? 0.0f : b.open[0].a0, b.open.empty() ? 0.0f : b.open[0].a1,
                         b.open.empty() ? 0.0f : b.open[0].y0, b.open.empty() ? 0.0f : b.open[0].y1,
                         b.open.empty() ? -1 : b.open[0].side);
        }
        else if (firstOfShape)
            LOG_INFO(Script, "UDFIRE;event=buildingopenings;shape={};n=0", b.name.c_str());
    }
    b.seed = static_cast<std::uint32_t>(static_cast<int>(std::floor(b.cx * 4.0f))) * 73856093U ^
             static_cast<std::uint32_t>(static_cast<int>(std::floor(b.cz * 4.0f))) * 19349663U;
    // A bush or a conifer against it (a hedge, a pine at its wall).
    const int gx = static_cast<int>(std::floor(b.cx * InvLandGrid)),
              gz = static_cast<int>(std::floor(b.cz * InvLandGrid));
    for (int cz = gz - 1; cz <= gz + 1 && !b.veg; ++cz)
        for (int cx = gx - 1; cx <= gx + 1 && !b.veg; ++cx)
        {
            if (!InRange(cz, cx))
                continue;
            const ObjectList& list = GLandscape->GetObjects(cz, cx);
            for (int i = 0; i < list.Size() && !b.veg; ++i)
            {
                const Object* o = list[i];
                if (!o || !o->GetShape())
                    continue;
                const MapType om = o->GetShape()->GetMapType();
                const bool plant = om == MapBush || ((om == MapTree || om == MapSmallTree) &&
                                                     KindOf(o->GetShape(), false) != TreeKind::Broadleaf &&
                                                     KindOf(o->GetShape(), false) != TreeKind::Olive);
                if (plant && b.Gap(o->Position().X(), o->Position().Z()) < kBuildingVegM)
                    b.veg = true;
            }
        }
    const int idx = static_cast<int>(_bld.size());
    _bld.push_back(b);
    _bldByObj.emplace(obj, idx);
    // The 8 m cells its footprint and apron touch.
    constexpr float kCellM = 8.0f;
    const float r = std::sqrt(b.hx * b.hx + b.hz * b.hz) + kBuildingApronM + kCellM;
    for (int j = static_cast<int>(std::floor((b.cz - r) / kCellM));
         j <= static_cast<int>(std::floor((b.cz + r) / kCellM)); ++j)
        for (int i = static_cast<int>(std::floor((b.cx - r) / kCellM));
             i <= static_cast<int>(std::floor((b.cx + r) / kCellM)); ++i)
        {
            const float qx = (static_cast<float>(i) + 0.5f) * kCellM, qz = (static_cast<float>(j) + 0.5f) * kCellM;
            // (its own cells and those whose ground may run on into them)
            if (b.Gap(qx, qz) > kBuildingApronM + 0.7072f * kCellM + kCellM)
                continue;
            const std::uint64_t key =
                (static_cast<std::uint64_t>(static_cast<std::uint32_t>(i)) << 32) | static_cast<std::uint32_t>(j);
            _bldCells[key].push_back(idx);
        }
    return idx;
}

int FireWorld::BuildingAt(float x, float z, float grow) const
{
    const auto it = _bldCells.find(PlantCellKey(x, z, 8.0f));
    if (it == _bldCells.end())
        return -1;
    for (const int idx : it->second)
        if (_bld[static_cast<std::size_t>(idx)].kind != BuildingKind::Fence &&
            _bld[static_cast<std::size_t>(idx)].Inside(x, z, grow))
            return idx;
    return -1;
}

bool FireWorld::BuildingsNear(float x, float z) const
{
    // (a building is listed in the cells round it out to a cell's run on)
    return _bldCells.count(PlantCellKey(x, z, 8.0f)) != 0;
}

void FireWorld::BuildingHeat(float x, float z, float radiusM)
{
    // a fireball: under it a shed or a barn lights, a house through its
    // windows and eaves (a tanker's 0.7, a car's 0.25); a big one's heat out
    // to 2 radii half that
    Ensure();
    BuildingsScan(x, z, 2.0f * radiusM + 30.0f);
    const bool big = radiusM > kFireballBigM;
    for (int k = 0; k < static_cast<int>(_bld.size()); ++k)
    {
        Building& b = _bld[static_cast<std::size_t>(k)];
        if (b.kind == BuildingKind::Never || b.catchAt >= 0.0)
            continue;
        const float gap = b.Gap(x, z);
        if (gap > (big ? 2.0f : 1.0f) * radiusM)
            continue;
        const bool wood = b.kind == BuildingKind::Shed || b.kind == BuildingKind::Barn;
        float p = wood ? 1.0f : (big ? 0.7f : 0.25f) * (b.kind == BuildingKind::Masonry ? 0.5f : 1.0f);
        if (gap > radiusM)
            p *= 0.5f;
        b.passAt = _clock;
        PassBuilding(k, "fireball", p);
    }
}

int FireWorld::IgniteBuilding(Object* obj, bool ignite)
{
    // (kaiju) a flame through it from outside the lane: lit as a big
    // fireball's catch lights it (BuildingHeat, PassBuilding "fireball"),
    // without the roll: a shed's or barn's timber alight, a house's windows
    // blown in and the room behind alight, fast
    if (Replica() || !obj || !obj->GetShape())
        return -1;
    const MapType mt = obj->GetShape()->GetMapType();
    if (mt != MapHouse && mt != MapBuilding && mt != MapChurch && mt != MapChapel && mt != MapBunker &&
        mt != MapFortress && mt != MapFuelstation && mt != MapHospital && mt != MapFence)
        return -1;
    Ensure();
    const int idx = RegisterBuilding(obj, obj->GetShape(), mt);
    if (idx < 0)
        return -1;
    Building& b = _bld[static_cast<std::size_t>(idx)];
    if (b.kind == BuildingKind::Never)
        return -1;
    if (b.catchAt >= 0.0)
        return 1;
    if (obj->IsDammageDestroyed() || obj->IsGutted())
        return -1;
    if (!ignite)
        return 0;
    b.passAt = _clock;
    const bool wood = b.kind == BuildingKind::Shed || b.kind == BuildingKind::Barn;
    // with the heat on it catches at its first flame (HeatCatchPoll, the next
    // heat step); a House already smouldering or none: its drawn timeline now
    if (!(_heat && HeatIgnite(idx, wood ? Growth::UltraFast : Growth::Fast, false, true, "kaiju")))
        CatchBuilding(idx, 0.0, false, "kaiju");
    LOG_INFO(Script, "UDFIRE;event=buildingkaiju;shape={};kind={};x={:.1f};z={:.1f};heat={};caught={};t={:.1f}",
             b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, _heat ? 1 : 0, b.catchAt >= 0.0 ? 1 : 0, _clock);
    return b.catchAt >= 0.0 ? 1 : 0;
}

float FireWorld::DayNow(float x, float z) const
{
    float wx = 0.0f, wz = 0.0f;
    BaseWind(wx, wz);
    return FireDayIndex(PigNow(x, z), std::sqrt(wx * wx + wz * wz));
}

// ---- (dynamic moisture, physics step 5) ----
void FireWorld::StepMoisture()
{
    if (!GLandscape || !GLOB_WORLD)
        return;
    // A load (the mission's clock back) or another island: a spin-up
    const double gt = Glob.time.toFloat();
    if (_mLand != GLandscape || gt < _mGlobTime - 1.0)
        _md.Reset();
    _mLand = GLandscape;
    _mGlobTime = gt;
    // The engine's own inputs: the mission's date and time, the island's
    // latitude and climate, the weather, the fire's 10 m wind.
    MoistureInputs in;
    in.year = Glob.clock.GetYear();
    in.timeInYear = Glob.clock.GetTimeInYear();
    in.timeOfDay = Glob.clock.GetTimeOfDay();
    in.latitudeRad = GLOB_WORLD->GetLatitude();
    in.climate = ClimateOfWorld(Glob.header.worldname);
    in.weather.overcast = GLandscape->GetOvercast();
    in.weather.fog = GLandscape->GetFog();
    in.weather.rain = GLandscape->GetRainDensity();
    float wx = 0.0f, wz = 0.0f;
    BaseWind(wx, wz);
    in.weather.windMs = std::sqrt(wx * wx + wz * wz);
    in.wetSurface = GLandscape->GetWetness().surface;
    const int spins = _md.Spinups();
    if (_md.Update(in))
        _mPushed = false;
    if (_md.Spinups() != spins)
    {
        const MoistureSample m = _md.Sample(OpenFlatMoistureClass());
        LOG_INFO(Script,
                 "UDFIRE;event=moisture;spinup={};world={};climate={};hour={:.2f};m1h={:.3f};m10h={:.3f};t={:.1f};"
                 "rh={:.0f};worst={:.2f};damp={:.2f};wf={:.2f};classes={}",
                 _md.Spinups(), Glob.header.worldname, static_cast<int>(in.climate), _md.Hour(), m.m1h, m.m10h,
                 m.airTempC, m.rhPct, _md.WorstShare(), _md.DampShare(), _md.MidflameFactor(), _md.TableN());
    }
    PushMoisture();
    PushHoldoverEnv(in.weather.rain);
}

void FireWorld::PushHoldoverEnv(float rainDensity)
{
    // (physics step 14) the heavy fuel's moisture and the fine fuel's
    // temperature per class (each time the field steps), and the rain now
    if (!_grid || !_heat)
        return;
    const float rain = RainRateMmH(rainDensity);
    if (!MoistureModel() || !_md.Ready())
    {
        _grid->SetHoldoverEnv(nullptr, nullptr, 0, rain);
        return;
    }
    if (_md.Steps() != _holdEnvSteps || _md.Spinups() != _holdEnvSpins || _holdM1000.empty())
    {
        const int n = _md.TableN();
        _holdM1000.resize(static_cast<std::size_t>(n));
        _holdTempC.resize(static_cast<std::size_t>(n));
        for (int k = 0; k < n; ++k)
        {
            const FuelMoistureState& st = _md.State(n > 1 ? k : OpenFlatMoistureClass());
            _holdM1000[static_cast<std::size_t>(k)] = st.m1000;
            _holdTempC[static_cast<std::size_t>(k)] = st.fuelTempC;
        }
        _holdEnvSteps = _md.Steps();
        _holdEnvSpins = _md.Spinups();
    }
    _grid->SetHoldoverEnv(_holdM1000.data(), _holdTempC.data(), static_cast<int>(_holdM1000.size()), rain);
}

void FireWorld::PushMoisture()
{
    if (!_grid || _mPushed || !MoistureModel() || !_md.Ready())
        return;
    _grid->SetMoistureClasses(_md.Table(), _md.TableN());
    _grid->SetMidflameFactor(_md.MidflameFactor());
    _mPushed = true;
}

int FireWorld::MoistureClassAt(float x, float z) const
{
    if (!_md.PerClass())
        return OpenFlatMoistureClass();
    if (_grid)
    {
        // a cell the grid has classed: its class (with its shade)
        const float cm = _grid->GetParams().cellM;
        const Cell* c = _grid->CellAtIndex(static_cast<std::int32_t>(std::floor(x / cm)),
                                           static_cast<std::int32_t>(std::floor(z / cm)));
        if (c && c->state != CellState::Unknown)
            return c->mclass;
    }
    if (!GLandscape)
        return OpenFlatMoistureClass();
    // else the ground there, as open ground
    constexpr float h = 4.0f, r = kMoistureRingM;
    const auto y = [](float px, float pz) { return GLandscape->SurfaceY(px, pz); };
    const float gx = (y(x + h, z) - y(x - h, z)) / (2.0f * h), gz = (y(x, z + h) - y(x, z - h)) / (2.0f * h);
    const float ring = 0.25f * (y(x + r, z) + y(x - r, z) + y(x, z + r) + y(x, z - r));
    return GroundMoistureClass(gx, gz, 0, y(x, z), ring);
}

MoistureSample FireWorld::MoistureAt(float x, float z) const
{
    if (!MoistureModel() || !_md.Ready())
    {
        const Moisture& m = _grid ? _grid->GetParams().moisture : _moisture;
        MoistureSample s;
        s.m1h = m.m1h;
        s.m10h = m.m10h;
        s.m100h = m.m100h;
        s.liveWoody = m.mLive;
        s.foliar = m.foliar;
        s.pIgnition = EmberIgnitionChance(m.m1h);
        return s;
    }
    return _md.Sample(MoistureClassAt(x, z));
}

std::string FireWorld::MoistureLine() const
{
    // (stats) ;moist=<classes>/<hour>/<open flat class: m1h, m10h, m100h,
    // its EMC, air C, RH %, fuel C>/<midflame factor>/<worst>/<damp>/
    // <live woody, herb, curing>/<timber out>/<spin-ups>; the fire's cells by
    // their class's fine fuel (hollow, mid, ridge burning)
    if (!MoistureModel() || !_md.Ready())
        return std::string();
    const FuelMoistureState& o = _md.State(OpenFlatMoistureClass());
    const LiveFuel& l = _md.Live();
    char buf[320];
    std::snprintf(
        buf, sizeof(buf), ";moist=%d/%.2f/%.3f,%.3f,%.3f,%.3f,%.1f,%.0f,%.1f/%.2f/%.2f/%.2f/%.2f,%.2f,%.2f/%.3f/%d",
        _md.TableN(), _md.Hour(), o.m1, o.m10, o.m100, o.emc, o.airTempC, o.rhPct, o.fuelTempC, _md.MidflameFactor(),
        _md.WorstShare(), _md.DampShare(), l.woody, l.herb, l.curing, _md.Timber(false), _md.Spinups());
    // (p6b) ;mcls=<1 h moisture of the open hollow, ridge, north and south
    // 25 deg faces, partial and closed canopy (mid)>/<open flat dew 0 or 1>
    const auto m1Of = [&](float slope, float aspect, Shade shade, Topo topo)
    {
        MoistureSite site;
        site.slopeDeg = slope;
        site.aspectDeg = aspect;
        site.shade = shade;
        site.topo = topo;
        return _md.State(MoistureClassOf(site)).m1;
    };
    char more[160];
    std::snprintf(more, sizeof(more), ";mcls=%.3f,%.3f,%.3f,%.3f,%.3f,%.3f/%d", m1Of(0, 0, Shade::Open, Topo::Hollow),
                  m1Of(0, 0, Shade::Open, Topo::Ridge), m1Of(25, 0, Shade::Open, Topo::Mid),
                  m1Of(25, 180, Shade::Open, Topo::Mid), m1Of(0, 0, Shade::Partial, Topo::Mid),
                  m1Of(0, 0, Shade::Closed, Topo::Mid), o.dew ? 1 : 0);
    return std::string(buf) + more;
}

void FireWorld::PassBuilding(int idx, const char* why, float chance)
{
    if (Replica())
        return;
    Building& b = _bld[static_cast<std::size_t>(idx)];
    b.scheduled = false;
    b.lastPass = _clock;
    b.passes++;
    _bldPassed++;
    float wx = 0.0f, wz = 0.0f;
    BaseWind(wx, wz);
    const float pig = PigNow(b.cx, b.cz), wind10 = std::sqrt(wx * wx + wz * wz);
    float p = chance >= 0.0f ? chance : BuildingPassChance(b.kind, b.veg, pig, wind10);
    // (b911, step 9) with the heat on a pass is only logged: the receptors'
    // ledgers decide the catch (HeatCatchPoll); a fireball's still rolls,
    // and lights its House (HeatIgnite)
    const bool heatFireball = _heat && std::strcmp(why, "fireball") == 0;
    if (_heat && !heatFireball)
        p = 0.0f;
    const float u = BuildingDraw(b.seed, 100 + b.passes);
    const bool caught = u < p && b.catchAt < 0.0 && !(b.obj && b.obj->IsDammageDestroyed());
    LOG_INFO(Script,
             "UDFIRE;event=buildingpass;shape={};kind={};x={:.1f};z={:.1f};why={};veg={};pig={:.2f};wind={:.1f};"
             "day={:.2f};chance={:.3f};u={:.3f};caught={};kwm={:.0f};flame={:.2f};t={:.1f}",
             b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, why, b.veg ? 1 : 0, pig, wind10,
             FireDayIndex(pig, wind10), p, u, caught ? 1 : 0, b.passKwM, b.passFlameM, _clock);
    if (!caught)
        return;
    if (heatFireball)
    {
        // the fireball's flame over it: a shed's or barn's timber alight, a
        // house's windows blown in and the room behind alight, fast
        const bool wood = b.kind == BuildingKind::Shed || b.kind == BuildingKind::Barn;
        HeatIgnite(idx, wood ? Growth::UltraFast : Growth::Fast, false, true, "fireball");
        return;
    }
    // Its first flame inside after its delay (on its own clock: the test aid
    // POSEIDON_XP_FIRESPREAD_OBJTIME runs it faster), its fire starting in
    // the roof for kRoofFirstShare of the ember starts (embers under the
    // tiles) and for every one lit by a neighbour's heat on its eaves.
    constexpr float kRoofFirstShare = 0.4f;
    // (a neighbour's heat on the eaves shows within minutes)
    const bool heat = std::strcmp(why, "heat") == 0;
    const float du = BuildingDraw(b.seed, 200 + b.passes);
    const float delay = heat && b.kind != BuildingKind::Shed && b.kind != BuildingKind::Barn
                            ? 120.0f + 480.0f * du
                            : BuildingDelaySec(b.kind, du);
    const bool roofFirst = heat || BuildingDraw(b.seed, 300 + b.passes) < kRoofFirstShare;
    b.ember = false;
    // (a pass found late: its delay runs from the pass)
    const double late = std::clamp(_clock - b.passAt, 0.0, 1.0) * static_cast<double>(_objTime);
    CatchBuilding(idx, static_cast<double>(delay) - late, roofFirst, why);
}

void FireWorld::CatchBuilding(int idx, double delaySec, bool roofFirst, const char* why)
{
    if (Replica())
        return; // (step 15) a client's buildings catch as the server's records say
    Building& b = _bld[static_cast<std::size_t>(idx)];
    if (b.catchAt >= 0.0 || b.kind == BuildingKind::Never)
        return;
    float u[kBuildingTimelineDraws];
    for (int k = 0; k < kBuildingTimelineDraws; ++k)
        u[k] = BuildingDraw(b.seed, 400 + k);
    b.catchAt = _clock;
    b.tb = -std::max(delaySec, 0.0);
    b.tl = BuildingTimelineOf(b.kind, roofFirst, u);
    b.tl0 = b.tl;
    b.physics = false;
    // (b911, step 10) with the heat on a building with compartments burns as
    // its House: no drawn flash, spread or collapse is used from here
    if (const House* h = HeatHouse(b); h && h->firstFlameT >= 0.0f)
    {
        b.physics = true;
        b.footD = 2.0f * std::sqrt(std::max(b.hx * b.hz, 0.25f));
        const int perFloor = std::max(b.rooms.nx * b.rooms.nz, 1);
        for (int r = 0; r < kRoomsMax; ++r)
        {
            int count[4] = {0, 0, 0, 0};
            for (const Building::Open& op : b.open)
                if (op.room == r)
                    count[op.side & 3]++;
            int side = r % 4;
            int best = 0;
            for (int k = 0; k < 4; ++k)
                if (count[k] > best)
                {
                    best = count[k];
                    side = k;
                }
            b.roomZone[r] = static_cast<std::int8_t>(HouseZoneOfWall(*h, side, r / perFloor));
        }
        b.tb = std::max(HouseTb(*h), 0.0f);
        b.tl = HouseLiveTimeline(*h, b.kind, b.tl0, static_cast<float>(b.tb), b.footD);
    }
    b.live = true;
    _bldLive.push_back(idx);
    _bldCaught++;
    LOG_INFO(Script,
             "UDFIRE;event=buildingcatch;shape={};kind={};x={:.1f};z={:.1f};why={};roofFirst={};delay={:.1f};"
             "now={:.1f};objtime={:.2f};flash={:.0f};spread={:.0f};collapse={:.0f};floor={:.0f};down={:.0f};"
             "peak={:.1f};window={:.1f};roof={:.1f};mw={:.0f}",
             b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, why, b.tl.roofFirst ? 1 : 0, -b.tb, _clock, _objTime,
             b.tl.flashSec, b.tl.spreadSec, b.tl.collapseSec, b.tl.floorSec, b.tl.downSec, b.tl.peakM, b.tl.windowM,
             b.tl.roofM, b.tl.peakMW);
}

void FireWorld::BuildingReach(int idx)
{
    // At its peak its heat lights wood round it (the next shed, barn, fence
    // or house's eaves: BuildingHeatChance by the gap); the cured grass round
    // it is its parts' heatReachM (the shared draws).
    // (a copy: an ignition below may register a building and move _bld)
    const Building b = _bld[static_cast<std::size_t>(idx)];
    const bool small = b.kind == BuildingKind::Shed;
    const float grassM = small ? kHeatGrassShedM : kHeatGrassHouseM;
    const float reach = std::max(kHeatWoodM, grassM) + std::sqrt(b.hx * b.hx + b.hz * b.hz);
    const float day = DayNow(b.cx, b.cz);
    std::vector<int> near;
    for (int k = 0; k < static_cast<int>(_bld.size()); ++k)
    {
        if (k == idx)
            continue;
        const Building& o = _bld[static_cast<std::size_t>(k)];
        const float dx = o.cx - b.cx, dz = o.cz - b.cz;
        if (dx * dx + dz * dz > (reach + 30.0f) * (reach + 30.0f) || o.catchAt >= 0.0 || o.kind == BuildingKind::Never)
            continue;
        // a shed's heat reaches half as far
        const float gap = b.GapTo(o) * (b.kind == BuildingKind::Fence ? 4.0f : (small ? 2.0f : 1.0f));
        const float p = BuildingHeatChance(o.kind, gap, day);
        if (p <= 0.0f)
            continue;
        Building& w = _bld[static_cast<std::size_t>(k)];
        w.passAt = _clock;
        PassBuilding(k, "heat", p);
    }
}

void FireWorld::BuildingEmbers(int idx, float wind10, float wdx, float wdz)
{
    // The roof falls in: 1 to 3 embers on the typical day (median 15 m, to
    // 80 m), 3 to 10 on the worst (median 40 m, to 300 m), downwind within
    // about 30 degrees, a shed half; each a spot fire with the ember chance,
    // or a pass for a building it lands on.
    // (a copy: an ignition below may register a building and move _bld)
    const Building b = _bld[static_cast<std::size_t>(idx)];
    const float s = DayNow(b.cx, b.cz);
    float n = DayBlend(kCollapseEmbersTypical, kCollapseEmbersWorst, s);
    if (b.kind == BuildingKind::Shed)
        n *= 0.5f;
    if (b.kind == BuildingKind::Fence)
        n = 0.0f;
    const float median = DayBlend(kCollapseEmberMedianTypicalM, kCollapseEmberMedianWorstM, s);
    const float maxM = DayBlend(kCollapseEmberMaxTypicalM, kCollapseEmberMaxWorstM, s);
    const int count = static_cast<int>(std::floor(n + BuildingDraw(b.seed, 600)));
    const float pig = PigNow(b.cx, b.cz);
    for (int k = 0; k < count; ++k)
    {
        const float u1 = std::max(BuildingDraw(b.seed, 610 + 3 * k), 1e-4f), u2 = BuildingDraw(b.seed, 611 + 3 * k);
        const float z = std::sqrt(-2.0f * std::log(u1)) * std::cos(6.2831853f * u2);
        const float d = std::min(maxM, median * std::exp(kSpotLogSigma * z));
        const float turn = 0.52f * (2.0f * BuildingDraw(b.seed, 612 + 3 * k) - 1.0f);
        const float c = std::cos(turn), sn = std::sin(turn);
        const float dx = wind10 > 0.5f ? wdx * c - wdz * sn : std::cos(6.2831853f * u2),
                    dz = wind10 > 0.5f ? wdx * sn + wdz * c : std::sin(6.2831853f * u2);
        const float x = b.cx + dx * (d + 0.5f * (b.hx + b.hz)), zz = b.cz + dz * (d + 0.5f * (b.hx + b.hz));
        _bldEmbersOut++;
        const int hit = BuildingAt(x, zz, kBuildingApronM);
        bool lit = false;
        if (hit >= 0 && hit != idx && _heat)
        {
            // (b911, step 11) with the heat on its brands reach the next
            // building through the field's ember flux on its receptors
        }
        else if (hit >= 0 && hit != idx)
        {
            Building& o = _bld[static_cast<std::size_t>(hit)];
            o.passAt = _clock;
            o.ember = true;
            PassBuilding(hit, "ember", -1.0f);
        }
        else
            lit = ObjectLight(x, zz, pig, 0.0f, ObjectIgniteKind::Ember,
                              (1ULL << 63) | static_cast<std::uint64_t>(static_cast<std::uint32_t>(idx)));
        LOG_INFO(Script, "UDFIRE;event=buildingember;from={};x={:.1f};z={:.1f};d={:.1f};onBuilding={};lit={}",
                 b.name.c_str(), x, zz, d, hit >= 0 && hit != idx ? 1 : 0, lit ? 1 : 0);
    }
}

void FireWorld::BuildingFires(const Building& b, float tb, const BuildingPhase& ph, float wind10, float wdx, float wdz)
{
    // Its object fires (the shared interface): its windows, the flames above
    // its walls, its whole body (a shed, a barn, a fuel station), the low
    // flames inside its shell, and its smoke.
    // (bit 63 set: a building's, never a wreck's, the wrecks builder's ids)
    const std::uint64_t base =
        (1ULL << 63) | ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(&b - _bld.data())) + 1ULL) << 8);
    const float g = b.y;
    const House* house = b.physics ? HeatHouse(b) : nullptr;
    auto put = [&](std::uint64_t part, float x, float y, float z, float ux, float uz, float halfL, float halfW,
                   float flameM, float refM, float heat, float mw)
    {
        ObjectFire o;
        o.id = base | part;
        o.x = x;
        o.y = y;
        o.z = z;
        o.ux = ux;
        o.uz = uz;
        o.halfL = halfL;
        o.halfW = halfW;
        o.flameM = flameM;
        o.flameRefM = std::max(refM, 0.3f);
        o.heat = std::clamp(heat, 0.0f, 1.0f);
        o.heatMW = mw;
        o.owner = kObjectOwnerBuilding;
        o.groundY = g;
        o.absorb = 6.0f;
        o.soot = 1.0f;
        o.black = ph.black;
        // people in or beside its flames burn (the grass fire's rate)
        o.hurtM = 1.0f;
        _objectFires.push_back(o);
        return &_objectFires.back();
    };
    // Its windows: on its four walls, the long sides more, the first to flash over the one with share 0.
    if (ph.windows > 0.0f && b.tl.windowM > 0.0f)
    {
        const int floors = b.wallM > kWindowUpperFromM ? 2 : 1;
        int k = 0;
        float minShare = 1.0f;
        int first = 0;
        struct Win
        {
            float x, y, z, nx, nz, share, ux, uz;
            int side, floor;
        };
        Win wins[kWindowsMax];
        // (H3) on its walls as measured (b.walls), not its shape's box
        for (int side = 0; side < 4 && k < kWindowsMax; ++side)
        {
            const bool alongX = side < 2; // a face along its x axis (normal along z)
            const float len = 2.0f * (alongX ? b.walls.hx : b.walls.hz);
            const int n = std::clamp(static_cast<int>(std::lround(len / kWindowSpacingM)), alongX ? 1 : 0, 6);
            const float sgn = (side & 1) ? -1.0f : 1.0f;
            const float nx = (alongX ? b.bx : b.ax) * sgn, nz = (alongX ? b.bz : b.az) * sgn;
            const float ux = alongX ? b.ax : b.bx, uz = alongX ? b.az : b.bz;
            for (int fl = 0; fl < floors; ++fl)
                for (int i = 0; i < n && k < kWindowsMax; ++i)
                {
                    const float along = (static_cast<float>(i) + 0.5f) / static_cast<float>(n) - 0.5f +
                                        0.15f * (BuildingDraw(b.seed, 700 + k) - 0.5f) / static_cast<float>(n);
                    Win& w = wins[k];
                    float lx = 0.0f, lz = 0.0f;
                    WindowOnWall(b.walls, side, along, lx, lz);
                    w.x = b.cx + b.ax * lx + b.bx * lz;
                    w.z = b.cz + b.az * lx + b.bz * lz;
                    // (a Face part: its base the opening's middle, halfW its half height:
                    // the shared draw stands its flames' feet from the opening's head up)
                    w.y = g + 0.5f * (kWindowSillM + kWindowTopM) + kWindowUpperM * static_cast<float>(fl);
                    w.nx = nx;
                    w.nz = nz;
                    w.ux = ux;
                    w.uz = uz;
                    w.side = side;
                    w.floor = fl;
                    // the upper floor later (the fire climbs)
                    w.share = std::min(1.0f, BuildingDraw(b.seed, 720 + k) * (fl ? 1.0f : 0.8f) + 0.2f * fl);
                    if (w.share < minShare)
                    {
                        minShare = w.share;
                        first = k;
                    }
                    ++k;
                }
        }
        for (int i = 0; i < k; ++i)
        {
            const Win& w = wins[i];
            const float share = i == first ? 0.0f : w.share;
            // (b911, step 10) with its House: its room's flame (Eurocode 1
            // Annex B) and its share of the room's heat release
            float L = 0.0f, mw = 1.0f;
            if (house)
            {
                const int zone = HouseZoneOfWall(*house, w.side, w.floor);
                L = HouseRoomWindowFlameM(*house, zone, tb) * (0.8f + 0.4f * BuildingDraw(b.seed, 740 + i));
                const HouseZone& hz = house->zones[static_cast<std::size_t>(zone)];
                mw = std::max(hz.q * 1e-3f / static_cast<float>(std::max(hz.windows, 1)), 0.05f);
            }
            else
                L = BuildingWindowFlameM(b.tl, share, tb) * (0.8f + 0.4f * BuildingDraw(b.seed, 740 + i));
            if (L < 0.05f)
                continue;
            ObjectFire* o =
                put(0x10 + static_cast<std::uint64_t>(i), w.x, w.y, w.z, w.ux, w.uz, 0.5f,
                    0.5f * (kWindowTopM - kWindowSillM), L, b.tl.windowM, L / std::max(b.tl.windowM, 0.1f), mw);
            o->shape = ObjectFireShape::Face;
            o->faceX = w.nx;
            o->faceZ = w.nz;
            // (the inside task) where its real openings are known they are
            // drawn (RoomLooks); this stays for its people-burn zone only
            o->look = b.open.empty();
        }
    }
    const float inset = 0.85f;
    // Its heat on the cured grass round it (the shared draws light it, each
    // point in heatMeanSec): out to kHeatGrassHouseM from its walls as it
    // burns fully (a shed's kHeatGrassShedM), less before (the main part's).
    const float full = std::clamp((ph.heatMW / std::max(b.tl.peakMW, 0.1f) - 0.2f) / 0.6f, 0.0f, 1.0f);
    const float heatReach = (b.kind == BuildingKind::Shed ? kHeatGrassShedM : kHeatGrassHouseM) * full;
    auto heatOn = [&](ObjectFire* o)
    {
        // (route) with the heat on its grass takes its windows', roof's and
        // collapse's heat through the field (HeatGroundRings) and its debris
        if (heatReach <= 0.5f || _heat)
            return;
        o->heatReachM = heatReach;
        o->heatMeanSec = kBuildingHeatMeanSec / std::max(_objTime, 0.01f);
    };
    // Above the walls: through the roof (roof first: holes in it), then out of the roofless shell.
    if (ph.topM > 0.05f)
    {
        const bool church = b.kind == BuildingKind::Church;
        const bool throughRoof = !ph.collapsed;
        const float baseY = church        ? g + kChurchRidgeShare * b.h - 0.5f
                            : throughRoof ? g + b.wallM + 0.5f * (b.h - b.wallM)
                                          : g + b.wallM - 0.8f;
        const float k = throughRoof && !church ? 0.55f : inset;
        ObjectFire* top = put(0x01, b.cx, baseY, b.cz, b.ax, b.az, k * b.hx, k * b.hz, ph.topM, b.tl.peakM,
                              ph.topM / std::max(b.tl.peakM, 0.1f), ph.heatMW);
        heatOn(top);
        if (house)
            HouseEmbersOn(*house, false, tb, b, *top);
    }
    // A shed, a barn, a fuel station: its whole body.
    if (ph.bodyM > 0.05f && b.kind == BuildingKind::Fence)
    {
        // a fence: its flames along itself from its foot (its long axis)
        const bool alongX = b.hx >= b.hz;
        put(0x02, b.cx, g + 0.05f, b.cz, alongX ? b.ax : b.bx, alongX ? b.az : b.bz, std::max(b.hx, b.hz), 0.15f,
            ph.bodyM, b.tl.peakM, ph.bodyM / std::max(b.tl.peakM, 0.1f), ph.heatMW);
    }
    else if (ph.bodyM > 0.05f)
    {
        ObjectFire* body = put(0x02, b.cx, g + 0.2f, b.cz, b.ax, b.az, inset * b.hx, inset * b.hz, ph.bodyM, b.tl.peakM,
                               ph.bodyM / std::max(b.tl.peakM, 0.1f), ph.heatMW);
        heatOn(body);
        if (house)
            HouseEmbersOn(*house, true, tb, b, *body);
    }
    // Low inside its shell once the floor has fallen.
    if (ph.innerM > 0.05f)
        put(0x03, b.cx, g + 0.3f, b.cz, b.ax, b.az, 0.7f * b.hx, 0.7f * b.hz, ph.innerM, 2.5f, ph.innerM / 2.5f,
            0.1f * ph.heatMW);
    // Its smoke: from a window or the eaves, then between the tiles all along
    // the roof, then out of the shell; black once a room flashes over, grey
    // as it burns down, white from a barn's smouldering hay.
    if (ph.smoke > 0.0f)
    {
        const float smoke = ph.smoke * kBuildingSmokePerMW * std::max(b.tl.peakMW, 1.0f);
        const float y = ph.collapsed ? g + b.wallM : g + b.h;
        ObjectFire* o = put(0x04, b.cx, y, b.cz, b.ax, b.az, 0.8f * b.hx, 0.8f * b.hz, 0.0f, b.tl.peakM, 0.0f,
                            std::max(ph.heatMW, 0.3f));
        o->smoke = smoke;
        o->black = ph.black;
        o->glow = ph.glow;
        o->hurtM = 0.0f;
    }
    (void)wind10;
    (void)wdx;
    (void)wdz;
}

void FireWorld::HouseEmbersOn(const House& h, bool body, float tb, const Building& b, ObjectFire& part) const
{
    const HouseEmbers e = HouseEmbersAt(h, body, tb, DayNow(b.cx, b.cz));
    if (e.rate <= 0.0f)
        return;
    part.emberRate = e.rate; // (its emberChance stays 0: the field's only, never the ground's draws)
    part.emberMedianM = e.medianM;
    part.emberSigma = e.sigma;
    part.emberMaxM = e.capM;
}

BuildingPhase FireWorld::PhaseNow(Building& b)
{
    if (b.physics)
        if (const House* h = HeatHouse(b))
            return HeatBuildingPhase(b, *h);
    return BuildingPhaseAt(b.tl, static_cast<float>(b.tb));
}

// (the inside task) A room's opening: its flames' feet from kRoomFlameFoot0
// to kRoomFlameFoot1 of its half height over its middle (the outflow's upper
// part); a glass opening's flames start kRoomFlameInM inside its wall (seen
// through it), a painted one's kRoomFlameProudM proud of the wall. Its light
// stands kRoomLightOutM out of it at kRoomLightUp of its height, its glow's
// candela its luminance over its area (RoomOpeningNits) with its flames',
// flickering at kRoomLightHz (a flashed over room's puffing; a growing
// one's slower and deeper). Its smoke leaves its upper part, kRoomSmokePerM2
// units a square metre of opening at a full layer and fire (black from
// flashover, grey-brown before), born kRoomSmokeBornM a metre of its width;
// before the roof opens the eaves' and the tiles' kRoomEavesSmoke and
// kRoomTileSmoke units at the building's full smoke (BuildingPhase::smoke),
// grey-brown.
constexpr float kRoomFlameFoot0 = -0.35f, kRoomFlameFoot1 = 0.9f, kRoomFlameInM = 0.12f, kRoomFlameProudM = 0.06f;
constexpr float kRoomLightOutM = 1.0f, kRoomLightUp = 0.3f, kRoomLightHz = 1.6f;
constexpr float kRoomSmokePerM2 = 4.0f, kRoomSmokeBornM = 1.2f, kRoomEavesSmoke = 10.0f, kRoomTileSmoke = 6.0f;
// (inside 2) an opening's flame stays in proportion to it: at most
// kRoomFlamePerH of its height plus kRoomFlameAddM (m)
constexpr float kRoomFlamePerH = 0.9f, kRoomFlameAddM = 0.6f;

void FireWorld::RoomLooks(const Building& b, float tb, const BuildingPhase& ph, float wind10)
{
    if (b.open.empty() || tb < 0.0f)
        return;
    const std::uint64_t base =
        (1ULL << 63) | ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(&b - _bld.data())) + 1ULL) << 8);
    const Vector3 o = b.obj ? b.obj->Position() : Vector3(b.cx, b.y, b.cz);
    const float g = b.y;
    float share[kRoomsMax];
    int first = 0;
    RoomShares(b, share, first);
    const int perFloor = b.rooms.nx * b.rooms.nz;
    // (b911, step 10) with its House: each room its zone's, the rubble its shell's
    const House* house = b.physics ? HeatHouse(b) : nullptr;
    const float rubble =
        house ? (ph.collapsed && tb >= b.tl.floorSec ? std::clamp(ph.glow, 0.0f, 1.0f) : 0.0f) : RoomRubbleAt(b.tl, tb);
    const int nOpen = std::min(static_cast<int>(b.open.size()), kOpeningsMax);
    for (int i = 0; i < nOpen; ++i)
    {
        const Building::Open& op = b.open[static_cast<std::size_t>(i)];
        const bool upper = op.room >= perFloor;
        const int zone = house ? b.roomZone[std::clamp(op.room, 0, kRoomsMax - 1)] : -1;
        const RoomFire rf =
            house ? HouseRoomFireAt(*house, zone, tb) : RoomFireAt(b.tl, share[op.room], op.room == first, upper, tb);
        // its middle on its wall's plane, its wall's outward normal and its way along
        const bool alongX = op.side < 2;
        const float sgn = (op.side & 1) ? -1.0f : 1.0f;
        const float plane = op.side == 0   ? b.wallsBox[3]
                            : op.side == 1 ? b.wallsBox[2]
                            : op.side == 2 ? b.wallsBox[1]
                                           : b.wallsBox[0];
        const float aMid = 0.5f * (op.a0 + op.a1);
        const float lx = alongX ? aMid : plane, lz = alongX ? plane : aMid;
        const float cx = o.X() + lx * b.ax + lz * b.bx, cz = o.Z() + lx * b.az + lz * b.bz;
        const float nx = (alongX ? b.bx : b.ax) * sgn, nz = (alongX ? b.bz : b.az) * sgn;
        const float ux = alongX ? b.ax : b.bx, uz = alongX ? b.az : b.bz;
        const float wdt = op.a1 - op.a0, hgt = op.y1 - op.y0;
        // its flames: out of its upper part, curling up the wall
        const float L =
            std::min((house ? HouseRoomWindowFlameM(*house, zone, tb) : RoomWindowFlameM(b.tl, share[op.room], tb)) *
                         (0.8f + 0.4f * BuildingDraw(b.seed, 740 + i)),
                     kRoomFlamePerH * (op.y1 - op.y0) + kRoomFlameAddM);
        float flameCd = 0.0f;
        if (L > 0.05f)
        {
            const float inset = op.kind == OpeningKind::Glass ? -kRoomFlameInM : kRoomFlameProudM;
            ObjectFire f;
            f.id = base | (0x40ULL + static_cast<std::uint64_t>(i));
            f.owner = kObjectOwnerBuilding;
            f.shape = ObjectFireShape::Face;
            f.room = true;
            f.x = cx + nx * inset;
            f.z = cz + nz * inset;
            f.y = g + 0.5f * (op.y0 + op.y1);
            f.groundY = g;
            f.ux = ux;
            f.uz = uz;
            f.halfL = 0.45f * wdt;
            f.halfW = 0.5f * hgt;
            f.faceX = nx;
            f.faceZ = nz;
            f.flameM = L;
            f.flameRefM = std::max(b.tl.windowM, 0.3f);
            f.heat = std::clamp(L / std::max(b.tl.windowM, 0.1f), 0.0f, 1.0f);
            f.heatMW = 1.0f;
            f.absorb = 6.0f;
            f.soot = 1.0f;
            f.black = ph.black;
            f.hurtM = 0.0f;
            f.faceFoot0 = kRoomFlameFoot0;
            f.faceSpan = kRoomFlameFoot1 - kRoomFlameFoot0;
            _roomFires.push_back(f);
            flameCd = FlareLightCd(L, std::max(wdt, 0.5f), ObjectFlameTilt(wind10, L)) *
                      (kObjectLightNits / kFlareLightNits) * (0.3f + 0.7f * f.heat);
        }
        // its light: its glow through it and its flames
        const float nits = RoomOpeningNits(rf, rubble, upper);
        const float cd = nits * wdt * hgt + flameCd;
        if (cd > 5.0f)
        {
            RoomLight rl;
            rl.id = base | (0x80ULL + static_cast<std::uint64_t>(i));
            rl.x = cx + nx * kRoomLightOutM;
            rl.z = cz + nz * kRoomLightOutM;
            rl.y = g + op.y0 + kRoomLightUp * hgt;
            rl.cd = cd;
            rl.core = std::max(wdt, 1.0f);
            // a growing room's glow comes and goes slower and deeper
            const float full = std::clamp((rf.fire - 0.3f) / 0.7f, 0.0f, 1.0f);
            rl.hz = kRoomLightHz * (0.6f + 0.4f * full);
            rl.amp = 0.35f - 0.12f * full;
            rl.seed = static_cast<std::uint32_t>(b.seed * 2654435761U) ^ static_cast<std::uint32_t>(i * 40503);
            _roomLights.push_back(rl);
        }
        // its smoke out of its upper part while its layer stands
        if (rf.layer > 0.02f && rf.fire > 0.02f)
        {
            RoomSmoke sm;
            sm.key = base | (0xC0ULL + static_cast<std::uint64_t>(i));
            sm.kind = 0;
            sm.x = cx + nx * 0.25f;
            sm.z = cz + nz * 0.25f;
            sm.groundY = g;
            sm.ux = ux;
            sm.uz = uz;
            sm.halfL = 0.45f * wdt;
            sm.outX = nx;
            sm.outZ = nz;
            sm.baseM = op.y1 - 0.15f * hgt * rf.layer;
            sm.smoke = kRoomSmokePerM2 * wdt * hgt * rf.layer * (0.35f + 0.65f * rf.fire);
            const float flashed = std::clamp((rf.fire - 0.3f) / 0.4f, 0.0f, 1.0f);
            const float pre = 0.45f + 0.25f * rf.layer;
            sm.black = pre + (1.0f - pre) * flashed;
            sm.mw = 0.3f + 2.0f * rf.fire;
            sm.bornM = std::clamp(kRoomSmokeBornM * wdt + 0.6f, 1.2f, 2.6f);
            sm.climbM = std::max(b.h - sm.baseM, 0.0f) + 1.5f;
            _roomSmoke.push_back(sm);
        }
    }
    // the eaves all round and the tiles: smoke seeping out before the roof opens
    if (!ph.collapsed && ph.smoke > 0.0f && b.kind != BuildingKind::Church)
    {
        const float wcx = 0.5f * (b.wallsBox[0] + b.wallsBox[1]), wcz = 0.5f * (b.wallsBox[2] + b.wallsBox[3]);
        RoomSmoke sm;
        sm.x = o.X() + wcx * b.ax + wcz * b.bx;
        sm.z = o.Z() + wcx * b.az + wcz * b.bz;
        sm.groundY = g;
        sm.ux = b.ax;
        sm.uz = b.az;
        sm.halfL = 0.5f * (b.wallsBox[1] - b.wallsBox[0]);
        sm.halfW = 0.5f * (b.wallsBox[3] - b.wallsBox[2]);
        sm.black = std::clamp(ph.black, 0.3f, 0.75f);
        sm.mw = std::max(ph.heatMW, 0.5f);
        sm.key = base | 0xF0ULL;
        sm.kind = 1;
        sm.baseM = b.wallM - 0.15f;
        sm.smoke = kRoomEavesSmoke * ph.smoke;
        sm.bornM = 2.6f;
        sm.climbM = std::max(b.h - b.wallM, 0.0f) + 1.5f;
        _roomSmoke.push_back(sm);
        sm.key = base | 0xF1ULL;
        sm.kind = 2;
        sm.riseM = std::max(b.h - b.wallM, 0.0f);
        sm.smoke = kRoomTileSmoke * ph.smoke;
        sm.bornM = 2.8f;
        sm.climbM = 1.5f;
        _roomSmoke.push_back(sm);
    }
}

void FireWorld::WriteBuildingLook(Building& b, float tb, const BuildingPhase& ph)
{
    // Its burnt look (the object main's burnBuilding): in the plant table,
    // found by its origin as a plant is. Soot rising up its walls with its
    // fire and fans above its windows, the whole shell black once its roof is
    // in, its rubble's glow, a shed or barn burnt away to its lowest metre.
    if (b.kind == BuildingKind::Fence)
        return; // (a fence falls: the stock destruction is its end)
    if (b.slots[0] < 0)
    {
        // (end-state agent) a building always finds room: the table grows
        // or, at its largest, the plants make room (PlantTableAdd)
        const Vector3 p = b.obj ? b.obj->Position() : Vector3(b.cx, b.y, b.cz);
        if (_pfTable.slots == 0)
            _pfTable.Reset(_pfStartSlots);
        if (!_pfTable.Insert(p.X(), p.Z(), b.slots))
        {
            std::vector<PlantFootRef> blds, plants;
            CollectBuildingFeet(blds, &b, -1);
            plants.reserve(_pf.size());
            for (PlantFire& o : _pf)
                plants.push_back({o.p.x, o.p.z, o.slots});
            bool grew = false;
            int dropped = 0;
            if (!PlantTableAdd(_pfTable, {p.X(), p.Z(), b.slots}, true, 0, _pfMaxSlots, blds, plants, grew, dropped))
                return;
            if (dropped > 0)
                LOG_WARN(Script, "UDFIRE;event=planttable;buildingroom;slots={};plantsdropped={}", _pfTable.slots,
                         dropped);
            if (grew)
            {
                // every other foot moved: their looks go in again (this
                // building's is written below)
                for (const PlantFire& o : _pf)
                    WritePlant(o);
                for (Building& bd : _bld)
                    if (&bd != &b && bd.slots[0] >= 0)
                    {
                        const BuildingPhase oph = PhaseNow(bd);
                        WriteBuildingLook(bd, static_cast<float>(bd.tb), oph);
                    }
            }
        }
    }
    const BuildingTimeline& tl = b.tl;
    float soot = 0.0f;
    if (tb > 0.0f)
        soot = tl.kind == BuildingKind::Shed || tl.kind == BuildingKind::Barn || tl.kind == BuildingKind::FuelStation
                   ? Ss(0.0f, std::max(tl.flashSec, 1.0f), tb)
                   : 0.15f + 0.45f * Ss(tl.flashSec, tl.collapseSec, tb) + 0.4f * Ss(tl.collapseSec, tl.floorSec, tb);
    const float charred = ph.collapsed ? Ss(tl.collapseSec, tl.downSec, tb) : 0.0f;
    const bool body = tl.kind == BuildingKind::Shed || tl.kind == BuildingKind::Barn;
    std::string lower = b.name;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const bool standing = body && BuildingWallsStand(lower.c_str());
    const float gone = body && !standing && ph.collapsed ? Ss(tl.collapseSec, tl.collapseSec + 120.0f, tb) : 0.0f;
    // a stone house's, church's or masonry shed's roof falling in over
    // kRoofFallSec from its collapse (its faces above the wall tops dropped,
    // a ragged hole first); once its burnt shell's stage 1 is worn the
    // roof's faces are gone from the shape itself and nothing is cut
    const bool shell = tl.kind == BuildingKind::StoneHouse || tl.kind == BuildingKind::Church ||
                       tl.kind == BuildingKind::Masonry || standing;
    const float roof = shell && ph.collapsed && !(b.obj && ShellHidesRoof(b.obj->GetShape()))
                           ? Ss(tl.collapseSec, tl.collapseSec + kRoofFallSec, tb)
                           : 0.0f;
    const Vector3 p = b.obj ? b.obj->Position() : Vector3(b.cx, b.y, b.cz);
    for (int s : b.slots)
    {
        if (s < 0)
            continue;
        float* d = _pfTable.Slot(s);
        std::fill(d, d + kPlantSlotFloats, 0.0f);
        d[kPlantX] = p.X();
        d[kPlantZ] = p.Z();
        d[kPlantY] = b.y;
        d[kPlantH] = b.h;
        d[4] = kPlantLongAgo; // (no plant's contact: the plant paths never read a building's slot)
        d[5] = std::clamp(soot, 0.0f, 1.0f);
        d[6] = charred;
        d[7] = ph.glow;
        d[8] = ph.windows;
        d[9] = b.wallM;
        d[10] = gone;
        d[11] = b.ax;
        d[12] = b.az;
        d[13] = b.hx;
        d[14] = b.hz;
        d[15] = roof;
        // (end-state agent) 1: gutted, its shell (FireShell.hpp) for good;
        // the rubble's look in burnBuilding keys on it
        d[16] = b.obj && b.obj->IsGutted() ? 1.0f : 0.0f;
        d[kPlantSlotFloats - 1] = kBuildingMark;
    }
    // (the inside task) its rooms and openings (its extra feet), and how many
    // of those the shader looks for (17: 0 none)
    // (a repaired house's extra feet are written cold: no stale rooms)
    if (!b.open.empty() && (tb > 0.0f || b.xslots[0][0] >= 0))
        WriteBuildingRooms(b, tb, ph);
    const float ext = (b.xslots[0][0] >= 0 ? 1.0f : 0.0f) + (b.xslots[1][0] >= 0 ? 1.0f : 0.0f);
    for (int s : b.slots)
        if (s >= 0)
            _pfTable.Slot(s)[17] = ext;
    _pfDirty = true;
    b.lookDone = soot;
}

void FireWorld::RoomShares(const Building& b, float share[kRoomsMax], int& first) const
{
    // each room's moment among the windows' (BuildingWindowFlameM's share):
    // the upper floor's later (the fire climbs), the first room's 0
    const int perFloor = b.rooms.nx * b.rooms.nz;
    float least = 2.0f;
    first = 0;
    for (int r = 0; r < kRoomsMax; ++r)
    {
        const bool upper = r >= perFloor;
        share[r] = std::min(1.0f, BuildingDraw(b.seed, 760 + r) * (upper ? 1.0f : 0.8f) + (upper ? 0.2f : 0.0f));
        if (r < perFloor * b.rooms.floors && share[r] < least)
        {
            least = share[r];
            first = r;
        }
    }
    share[first] = 0.0f;
}

void FireWorld::WriteBuildingRooms(Building& b, float tb, const BuildingPhase& ph)
{
    const int nOpen = std::min(static_cast<int>(b.open.size()), kOpeningsMax);
    const int need = nOpen > kRoomExtOpenings ? 2 : 1;
    const Vector3 p = b.obj ? b.obj->Position() : Vector3(b.cx, b.y, b.cz);
    for (int e = 0; e < need; ++e)
    {
        if (b.xslots[e][0] >= 0)
            continue;
        const float fx = p.X() + kRoomExtDX[e], fz = p.Z() + kRoomExtDZ[e];
        if (_pfTable.slots == 0)
            _pfTable.Reset(_pfStartSlots);
        if (_pfTable.Insert(fx, fz, b.xslots[e]))
            continue;
        std::vector<PlantFootRef> blds, plants;
        CollectBuildingFeet(blds, &b, e);
        plants.reserve(_pf.size());
        for (PlantFire& o : _pf)
            plants.push_back({o.p.x, o.p.z, o.slots});
        bool grew = false;
        int dropped = 0;
        if (!PlantTableAdd(_pfTable, {fx, fz, b.xslots[e]}, true, 0, _pfMaxSlots, blds, plants, grew, dropped))
        {
            std::fill(std::begin(b.xslots[e]), std::end(b.xslots[e]), -1);
            return;
        }
        if (grew)
        {
            // every other foot moved (this building's main foot too): their looks again
            for (const PlantFire& o : _pf)
                WritePlant(o);
            for (Building& bd : _bld)
                if (&bd != &b && bd.slots[0] >= 0)
                {
                    const BuildingPhase oph = PhaseNow(bd);
                    WriteBuildingLook(bd, static_cast<float>(bd.tb), oph);
                }
            LOG_INFO(Script, "UDFIRE;event=planttable;roomfoot;slots={};plantsdropped={}", _pfTable.slots, dropped);
        }
    }
    // Its rooms now and kBuildingLookSec of the fire's clock on (its own
    // clock runs objtime times the fire's), the shader easing between them.
    float share[kRoomsMax];
    int first = 0;
    RoomShares(b, share, first);
    const float tb2 = tb + static_cast<float>(kBuildingLookSec) * _objTime;
    const int perFloor = b.rooms.nx * b.rooms.nz;
    const House* house = b.physics ? HeatHouse(b) : nullptr;
    float rooms[kRoomsMax];
    for (int r = 0; r < kRoomsMax; ++r)
    {
        const bool upper = r >= perFloor;
        // (b911, step 10) with its House: its zone's now and a little on
        // (the ramps run on its clock; the House's own state as it is now)
        const RoomFire a =
            house ? HouseRoomFireAt(*house, b.roomZone[r], tb) : RoomFireAt(b.tl, share[r], r == first, upper, tb);
        const RoomFire c =
            house ? HouseRoomFireAt(*house, b.roomZone[r], tb2) : RoomFireAt(b.tl, share[r], r == first, upper, tb2);
        rooms[r] = PackRoom(a, c);
    }
    auto q8 = [](float v)
    { return std::clamp(static_cast<int>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)), 0, 255); };
    const int tq = static_cast<int>(std::lround(std::fmod(_clock, kPlantClockWrap) * 10.0)) & 8191;
    const int meta =
        tq | ((b.rooms.nx - 1) << 13) | ((b.rooms.nz - 1) << 15) | ((b.rooms.floors - 1) << 16) | (nOpen << 17);
    const int fq = std::clamp(static_cast<int>(std::lround(b.rooms.floorM / 0.05f)), 0, 255);
    const float rub0 = house ? (ph.collapsed && tb >= b.tl.floorSec ? ph.glow : 0.0f) : RoomRubbleAt(b.tl, tb);
    const float rub1 = house ? rub0 : RoomRubbleAt(b.tl, tb2);
    const int rubble = fq | (q8(rub0) << 8) | (q8(rub1) << 16);
    int sides[4] = {0, 0, 0, 0};
    for (int i = 0; i < nOpen; ++i)
        sides[b.open[static_cast<std::size_t>(i)].side & 3]++;
    for (int e = 0; e < 2; ++e)
        for (int slot : b.xslots[e])
        {
            if (slot < 0)
                continue;
            float* d = _pfTable.Slot(slot);
            std::fill(d, d + kPlantSlotFloats, 0.0f);
            d[kPlantX] = p.X() + kRoomExtDX[e];
            d[kPlantZ] = p.Z() + kRoomExtDZ[e];
            int from = 0, field = 2;
            if (e == 0)
            {
                d[2] = static_cast<float>(meta);
                for (int k = 0; k < 4; ++k)
                    d[3 + k] = b.wallsBox[k];
                d[7] = static_cast<float>(rubble);
                for (int r = 0; r < kRoomsMax; ++r)
                    d[8 + r] = rooms[r];
                d[30] = static_cast<float>(sides[0] | (sides[1] << 5) | (sides[2] << 10) | (sides[3] << 15));
                field = 16;
            }
            else
                from = kRoomExtOpenings;
            const int last = e == 0 ? std::min(nOpen, kRoomExtOpenings) : nOpen;
            for (int i = from; i < last; ++i, field += 2)
            {
                const Building::Open& o = b.open[static_cast<std::size_t>(i)];
                PackOpening(o.side, 0.5f * (o.a0 + o.a1), 0.5f * (o.a1 - o.a0), o.y0, o.y1 - o.y0, o.kind, o.room,
                            d + field);
            }
            d[kPlantSlotFloats - 1] = kRoomMark;
        }
}

void FireWorld::StageBuildingShell(Building& b, float tb)
{
    // (end-state agent: one clone, one swap) the shell is the gutted
    // object's (FireShell.hpp ShellWear: the geometry agent's piers, inner
    // walls and hidden roof, the collision cut and the rubble on one copy);
    // GutByFire put stage 0 on at the collapse, stage 1 goes on once the
    // shader's ragged cut has taken the roof
    if (!b.obj || !b.obj->IsGutted())
        return;
    const BuildingTimeline& tl = b.tl;
    const int cur = ShellStageOf(b.obj->GetShape());
    const int want = Ss(tl.collapseSec, tl.collapseSec + kRoofFallSec, tb) >= kShellDoneRoof ? 1 : 0;
    if (cur >= 0 && want > cur)
    {
        ShellWear(b.obj, want);
        _pfDirty = true;
        LOG_INFO(Script, "UDFIRE;event=buildingshellstage;shape={};stage={};x={:.1f};z={:.1f};tb={:.0f}",
                 b.name.c_str(), want, b.cx, b.cz, tb);
    }
    b.shellStage = ShellStageOf(b.obj->GetShape());
}

int FireWorld::ShellStageFor(const Object* obj) const
{
    const auto it = _bldByObj.find(obj);
    if (it == _bldByObj.end() || it->second < 0)
        return 1;
    const Building& b = _bld[static_cast<std::size_t>(it->second)];
    // its own fire here, its roof falling in: stage 0 until the cut is done
    if (!b.live || !b.destroyed)
        return 1;
    return Ss(b.tl.collapseSec, b.tl.collapseSec + kRoofFallSec, static_cast<float>(b.tb)) >= kShellDoneRoof ? 1 : 0;
}

void FireWorld::UpdateBuildings(float dt)
{
    const std::vector<BurningView>& views = _views;
    float wx = 0.0f, wz = 0.0f;
    Wind(wx, wz);
    const float wind10 = std::sqrt(wx * wx + wz * wz);
    const float wdx = wind10 > 0.01f ? wx / wind10 : 0.0f, wdz = wind10 > 0.01f ? wz / wind10 : 1.0f;
    _bldBurning = 0;
    _bldParts = 0;
    _bldSmoking = _bldBlack = 0;
    if (_bld.empty())
        return;
    const float cellM = _grid->GetParams().cellM;
    const float half = 0.5f * cellM;
    // A cell seen burning for the first time: the buildings round it are
    // passed when its drawn front reaches the point of its square (and its
    // run on) nearest them. (step 15: a client's passes and catches are the
    // server's, in its records)
    for (const BurningView& v : views)
    {
        if (Replica())
            break;
        if (v.model == 0 || !_bldSeen.insert(PlantCellKey(v.x, v.z, cellM)).second)
            continue;
        const int ci = static_cast<int>(std::floor(v.x / cellM)), cj = static_cast<int>(std::floor(v.z / cellM));
        const double caught = _clock - v.age;
        const float xLo = v.x - half - (v.builtSides & 2 ? cellM : 0.0f),
                    xHi = v.x + half + (v.builtSides & 1 ? cellM : 0.0f);
        const float zLo = v.z - half - (v.builtSides & 8 ? cellM : 0.0f),
                    zHi = v.z + half + (v.builtSides & 4 ? cellM : 0.0f);
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di)
            {
                const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ci + di)) << 32) |
                                          static_cast<std::uint32_t>(cj + dj);
                const auto it = _bldCells.find(key);
                if (it == _bldCells.end())
                    continue;
                for (const int idx : it->second)
                {
                    Building& b = _bld[static_cast<std::size_t>(idx)];
                    if (b.kind == BuildingKind::Never || b.catchAt >= 0.0 ||
                        (!b.scheduled && b.passes > 0 && _clock - b.lastPass < kBuildingRepassSec))
                        continue;
                    const float qx = std::clamp(b.cx, xLo, xHi), qz = std::clamp(b.cz, zLo, zHi);
                    if (b.Gap(qx, qz) > kBuildingPassReachM)
                        continue;
                    const double t = caught + static_cast<double>(DrawnReachSec(v, qx, qz, cellM));
                    if (!b.scheduled || t < b.passAt)
                    {
                        b.passAt = t;
                        b.passKwM = v.intensityKwM;
                        b.passFlameM = v.flameMaxM;
                    }
                    if (!b.scheduled)
                    {
                        b.scheduled = true;
                        _bldSched.push_back(idx);
                    }
                }
            }
    }
    // The passes due now.
    for (std::size_t n = 0; n < _bldSched.size();)
    {
        const int idx = _bldSched[n];
        Building& b = _bld[static_cast<std::size_t>(idx)];
        if (b.scheduled && _clock < b.passAt)
        {
            ++n;
            continue;
        }
        if (b.scheduled)
            PassBuilding(idx, b.ember ? "ember" : "front", -1.0f);
        _bldSched[n] = _bldSched.back();
        _bldSched.pop_back();
    }
    // The burning: its phase now on its own clock, the stock destruction and
    // its embers as its roof falls in, its heat on what is round it at its
    // peak, its fires and its look.
    const bool look = _clock - _bldLookAt >= kBuildingLookSec;
    if (look)
        _bldLookAt = _clock;
    int flaming = 0;
    for (std::size_t n = 0; n < _bldLive.size();)
    {
        const int idx = _bldLive[n];
        Building& b = _bld[static_cast<std::size_t>(idx)];
        // (b911, step 10) burning as its House: its own clock and state
        const House* house = b.physics ? HeatHouse(b) : nullptr;
        if (b.physics && !house)
        {
            b.physics = false; // (its House gone with the shadow: its drawn timeline from here)
            b.tl = b.tl0;
        }
        if (house)
            b.waiting = false;
        else
        {
            // At most kBuildingFiresMax alight at once: one past it waits (its
            // clock held before its first flashover).
            b.waiting = flaming >= kBuildingFiresMax && b.tb >= 0.0 && static_cast<double>(b.tl.flashSec) > b.tb;
            if (!b.waiting)
                b.tb += static_cast<double>(dt) * static_cast<double>(_objTime);
        }
        const BuildingPhase ph = house ? HeatBuildingPhase(b, *house) : BuildingPhaseAt(b.tl, static_cast<float>(b.tb));
        const float tb = static_cast<float>(b.tb);
        if (tb < 0.0f || b.waiting)
        {
            ++n;
            continue;
        }
        if (ph.over)
        {
            b.live = false;
            b.over = true;
            WriteBuildingLook(b, tb, ph);
            _bldLive[n] = _bldLive.back();
            _bldLive.pop_back();
            continue;
        }
        ++n;
        if (ph.flaming)
            ++flaming;
        if (ph.collapsed && !b.destroyed)
        {
            // its roof (a shed's or barn's whole body) falls in: the stock
            // damage path, as a shell's hit would destroy it (cover, people
            // inside), without the stock ruin's crumple (that sinks a house
            // a few metres into the ground): a building gutted by fire
            // stands as the tenth answer's shell, its walls, gables and
            // chimney up and its roof gone (burnBuilding drops the roof's
            // faces; a shed or barn burns away to its lowest metre). A
            // fence falls as the stock ruin does.
            b.destroyed = true;
            _bldDestroyed++;
            // (end-state agent) gutted: on every machine (the replicated
            // damage, its ammo name FireShell.hpp kShellAmmo) the object
            // takes its shell (collision, shots and sight with the roof
            // gone, its rubble inside), marked for a savegame; never the
            // stock crumple. A fence falls as the stock ruin does.
            if (b.obj && !b.obj->IsGutted() && !Replica())
            {
                if (b.kind == BuildingKind::Fence)
                {
                    if (!b.obj->IsDammageDestroyed())
                        b.obj->SetDammageNetAware(1.0f);
                }
                else
                    b.obj->GutByFire();
            }
            LOG_INFO(Script, "UDFIRE;event=buildingcollapse;shape={};kind={};x={:.1f};z={:.1f};t={:.1f};tb={:.0f}",
                     b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, _clock, tb);
            // a burst of sparks over it
            SparkBirth sb;
            sb.kind = SparkKind::Torch;
            sb.x = b.cx;
            sb.z = b.cz;
            sb.y = b.y + b.wallM;
            sb.spreadXZ = b.hx + b.hz;
            sb.spreadY = 1.0f;
            sb.vy = 6.0f;
            sb.tipY = b.y + b.wallM + b.tl.peakM;
            sb.riseMps = 6.0f;
            sb.groundY = b.y;
            _sparks.Emit(sb, std::clamp(static_cast<int>(60.0f * (b.hx + b.hz)), 100, 900));
        }
        // (shell geometry) its burnt shell: its chimney carried down to the
        // ground floor and its walls' inner sides while its roof falls in,
        // then everything the fire took hidden, in the shadow pass too
        if (ph.collapsed)
            StageBuildingShell(b, tb);
        // (its embers and its heat may light cells whose fuel registers more
        // buildings: _bld may move, so it is looked up again after them)
        if (ph.collapsed && !b.embersDone)
        {
            b.embersDone = true;
            // (route) with the heat on its collapse's brands and debris are
            // the field's (HouseEmbersAt's burst, HeatShadow::Brands)
            if (!_heat && !Replica())
                BuildingEmbers(idx, wind10, wdx, wdz);
        }
        // (b911, step 11) with the heat on its neighbours take its heat
        // through the field (its windows, roof and embers are sources)
        if (!_heat && !Replica() && !_bld[static_cast<std::size_t>(idx)].heatDone && ph.flaming &&
            ph.heatMW >= 0.5f * _bld[static_cast<std::size_t>(idx)].tl.peakMW)
        {
            _bld[static_cast<std::size_t>(idx)].heatDone = true;
            BuildingReach(idx);
        }
        Building& bb = _bld[static_cast<std::size_t>(idx)];
        if (ph.flaming)
            _bldBurning++;
        // its column: smoking (a column seen from afar), black (dense dark smoke)
        if (ph.smoke > 0.0f)
            _bldSmoking++;
        if (ph.smoke >= 0.3f && ph.black >= 0.6f)
            _bldBlack++;
        bb.nowHeat = ph.flaming ? std::clamp(std::max({ph.windows, ph.topM / std::max(bb.tl.peakM, 0.1f),
                                                       ph.bodyM / std::max(bb.tl.peakM, 0.1f), ph.innerM / 2.5f}),
                                             0.0f, 1.0f)
                                : 0.0f;
        const std::size_t before = _objectFires.size();
        BuildingFires(bb, tb, ph, wind10, wdx, wdz);
        _bldParts += static_cast<int>(_objectFires.size() - before);
        RoomLooks(bb, tb, ph, wind10);
        if (look)
            WriteBuildingLook(bb, tb, ph);
    }
}

ShellMode FireWorld::ShellModeOfShape(const LODShape* shape)
{
    const BuildingKind k = BuildingKindOfShape(shape, shape->GetMapType());
    if (k == BuildingKind::Shed || k == BuildingKind::Barn)
    {
        std::string n = (const char*)shape->GetName();
        std::transform(n.begin(), n.end(), n.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (!BuildingWallsStand(n.c_str()))
            return ShellMode::Stub;
    }
    return k == BuildingKind::Church ? ShellMode::Church : ShellMode::Walls;
}

void FireWorld::RestoreShell(int idx)
{
    // (end-state agent) gutted with no fire of its own here (a remote
    // machine's, a load, a clear): its timeline as its seed draws it and the
    // look of its end (sooted, charred, roofless, cold), for good
    Building& b = _bld[static_cast<std::size_t>(idx)];
    float u[kBuildingTimelineDraws];
    for (int k = 0; k < kBuildingTimelineDraws; ++k)
        u[k] = BuildingDraw(b.seed, 400 + k);
    b.tl = BuildingTimelineOf(b.kind, false, u);
    const float end = b.tl.downSec + std::max(b.tl.glowSec, b.tl.smokeSec) + 1.0f;
    b.tb = end;
    b.catchAt = _clock;
    b.live = false;
    b.destroyed = b.over = b.embersDone = b.heatDone = true;
    _bldShells++;
    if (b.obj)
        ShellWear(b.obj, 1);
    b.shellStage = b.obj ? ShellStageOf(b.obj->GetShape()) : -1;
    WriteBuildingLook(b, end, BuildingPhaseAt(b.tl, end));
    LOG_INFO(Script, "UDFIRE;event=shellrestore;shape={};kind={};x={:.1f};z={:.1f};wallM={:.2f};slot={}",
             b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, b.wallM, b.slots[0]);
}

void FireWorld::DrainShells()
{
    std::vector<Ref<Object>> gutted, repaired;
    gutted.swap(_shellPending);
    repaired.swap(_shellRepaired);
    for (Ref<Object>& o : gutted)
    {
        Object* obj = o;
        if (!obj || !obj->IsGutted() || !obj->GetShape())
            continue;
        const LODShape* shape = obj->GetShape();
        const int idx = RegisterBuilding(obj, shape, shape->GetMapType());
        if (idx < 0)
            continue;
        const Building& b = _bld[static_cast<std::size_t>(idx)];
        if (b.live || b.destroyed)
            continue; // its own fire here writes its look
        RestoreShell(idx);
    }
    for (Ref<Object>& o : repaired)
    {
        const auto it = _bldByObj.find(o.GetRef());
        if (it == _bldByObj.end() || it->second < 0)
            continue;
        const int idx = it->second;
        Building& b = _bld[static_cast<std::size_t>(idx)];
        // its fire forgotten, its look none (the slots stay its, blank)
        _bldLive.erase(std::remove(_bldLive.begin(), _bldLive.end(), idx), _bldLive.end());
        b.live = b.destroyed = b.over = b.embersDone = b.heatDone = b.waiting = false;
        b.catchAt = -1.0;
        b.tb = -1.0e9;
        b.tl = BuildingTimeline();
        if (b.slots[0] >= 0)
            WriteBuildingLook(b, -1.0f, BuildingPhase());
        LOG_INFO(Script, "UDFIRE;event=shellrepaired;shape={};x={:.1f};z={:.1f}", b.name.c_str(), b.cx, b.cz);
    }
}

std::string FireWorld::ShellRay(Vector3Par p, Vector3Par q) const
{
    if (!GLandscape)
        return "none";
    CollisionBuffer fire, view;
    GLandscape->ObjectCollision(fire, nullptr, nullptr, p, q, 0.0f, ObjIntersectFire);
    GLandscape->ObjectCollision(view, nullptr, nullptr, p, q, 0.0f, ObjIntersectView);
    const float vis = GLandscape->Visible(p, q, 0.0f, nullptr, nullptr, ObjIntersectView);
    std::string firstFire = "none", firstView = "none";
    if (fire.Size() > 0 && fire[0].object && fire[0].object->GetShape())
        firstFire = (const char*)fire[0].object->GetShape()->GetName();
    if (view.Size() > 0 && view[0].object && view[0].object->GetShape())
        firstView = (const char*)view[0].object->GetShape()->GetName();
    char buf[320];
    std::snprintf(buf, sizeof(buf), "fire=%d;view=%d;visible=%.2f;fireObj=%s;viewObj=%s", fire.Size(), view.Size(), vis,
                  firstFire.c_str(), firstView.c_str());
    return buf;
}

float FireWorld::BuildingHeatAt(float x, float z, float& flameM) const
{
    // (its parts' flames burn people within their hurtM: the shared Gameplay)
    flameM = 0.0f;
    float s = 0.0f;
    // inside a building whose rooms burn
    for (const int idx : _bldLive)
    {
        const Building& b = _bld[static_cast<std::size_t>(idx)];
        if (b.nowHeat <= 0.0f || !b.Inside(x, z, 0.3f))
            continue;
        s = std::max(s, 0.4f + 0.6f * b.nowHeat);
        flameM = std::max(flameM, 2.0f + 2.0f * b.nowHeat);
    }
    return s;
}

std::string FireWorld::BuildingsLine() const
{
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "bld=%d;bpass=%d;bcaught=%d;bburning=%d;bsmoking=%d;bblack=%d;bdestroyed=%d;bembers=%d;bparts=%d;"
                  "bms=%.3f",
                  static_cast<int>(_bld.size()), _bldPassed, _bldCaught, _bldBurning, _bldSmoking, _bldBlack,
                  _bldDestroyed, _bldEmbersOut, _bldParts, _bldMs);
    return buf;
}

std::string FireWorld::BuildingsScan(float x, float z, float r)
{
    // Registers every building within r of (x, z) and counts them by kind
    // (with bushes or a conifer against them), for the scenes.
    Ensure();
    int count[kBuildingKinds] = {}, veg[kBuildingKinds] = {};
    if (GLandscape)
    {
        const int g0x = static_cast<int>(std::floor((x - r) * InvLandGrid)),
                  g1x = static_cast<int>(std::floor((x + r) * InvLandGrid));
        const int g0z = static_cast<int>(std::floor((z - r) * InvLandGrid)),
                  g1z = static_cast<int>(std::floor((z + r) * InvLandGrid));
        for (int cz = g0z; cz <= g1z; ++cz)
            for (int cx = g0x; cx <= g1x; ++cx)
            {
                if (!InRange(cz, cx))
                    continue;
                const ObjectList& list = GLandscape->GetObjects(cz, cx);
                for (int i = 0; i < list.Size(); ++i)
                {
                    Object* obj = list[i];
                    if (!obj || !obj->GetShape())
                        continue;
                    const MapType mt = obj->GetShape()->GetMapType();
                    if (mt != MapHouse && mt != MapBuilding && mt != MapChurch && mt != MapChapel && mt != MapBunker &&
                        mt != MapFortress && mt != MapFuelstation && mt != MapHospital && mt != MapFence)
                        continue;
                    const float dx = obj->Position().X() - x, dz = obj->Position().Z() - z;
                    if (dx * dx + dz * dz > r * r)
                        continue;
                    const int bi = RegisterBuilding(obj, obj->GetShape(), mt);
                    if (bi < 0)
                        continue;
                    const Building& b = _bld[static_cast<std::size_t>(bi)];
                    count[static_cast<int>(b.kind)]++;
                    veg[static_cast<int>(b.kind)] += b.veg ? 1 : 0;
                    LOG_INFO(
                        Script,
                        "UDFIRE;event=building;shape={};kind={};x={:.1f};z={:.1f};w={:.1f};l={:.1f};h={:.1f};veg={}",
                        b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, 2.0f * b.hx, 2.0f * b.hz, b.h,
                        b.veg ? 1 : 0);
                }
            }
    }
    char buf[256];
    std::snprintf(buf, sizeof(buf), "stone=%d/%d;shed=%d;barn=%d;church=%d;fuel=%d;masonry=%d;never=%d;fence=%d",
                  count[0], veg[0], count[1], count[2], count[3], count[4], count[5], count[6], count[7]);
    return buf;
}

float FireWorld::BuildingTime(float x, float z, const char* what)
{
    int best = -1;
    float bestD = 30.0f;
    for (int k = 0; k < static_cast<int>(_bld.size()); ++k)
    {
        const float d = _bld[static_cast<std::size_t>(k)].Gap(x, z);
        if (d < bestD)
        {
            bestD = d;
            best = k;
        }
    }
    if (best < 0)
        return -1.0f;
    const Building& b = _bld[static_cast<std::size_t>(best)];
    if (!strcmpi(what, "tb"))
        return b.catchAt >= 0.0 ? static_cast<float>(b.tb) : -1.0f;
    // (b911) burning as its House: what has happened (s since its first
    // flame), -1 what has not yet
    if (b.physics)
        if (const House* h = HeatHouse(b))
        {
            const HouseEvents e = HouseEventsOf(*h);
            if (!strcmpi(what, "flash"))
                return e.flash;
            if (!strcmpi(what, "spread"))
                return e.spread;
            if (!strcmpi(what, "collapse"))
                return e.collapse;
            if (!strcmpi(what, "floor"))
                return e.floorFail >= 0.0f ? e.floorFail : (e.collapse >= 0.0f ? b.tl.floorSec : -1.0f);
            if (!strcmpi(what, "down"))
                return e.out;
            if (!strcmpi(what, "roofopen"))
                return e.roofOpen;
            return -1.0f;
        }
    if (!strcmpi(what, "flash"))
        return b.tl.flashSec;
    if (!strcmpi(what, "spread"))
        return b.tl.spreadSec;
    if (!strcmpi(what, "collapse"))
        return b.tl.collapseSec;
    if (!strcmpi(what, "floor"))
        return b.tl.floorSec;
    if (!strcmpi(what, "down"))
        return b.tl.downSec;
    return -1.0f;
}

std::string FireWorld::BuildingState(float x, float z, bool ignite, bool roofFirst)
{
    // the building nearest (x, z) within 30 m that the fire knows; fireSpreadBuilding registers the land's round it
    if (GLandscape)
    {
        const int gx = static_cast<int>(std::floor(x * InvLandGrid)),
                  gz = static_cast<int>(std::floor(z * InvLandGrid));
        for (int cz = gz - 1; cz <= gz + 1; ++cz)
            for (int cx = gx - 1; cx <= gx + 1; ++cx)
            {
                if (!InRange(cz, cx))
                    continue;
                const ObjectList& list = GLandscape->GetObjects(cz, cx);
                for (int i = 0; i < list.Size(); ++i)
                {
                    Object* obj = list[i];
                    if (!obj || !obj->GetShape())
                        continue;
                    const MapType mt = obj->GetShape()->GetMapType();
                    if (mt == MapHouse || mt == MapBuilding || mt == MapChurch || mt == MapChapel || mt == MapBunker ||
                        mt == MapFortress || mt == MapFuelstation || mt == MapHospital)
                        RegisterBuilding(obj, obj->GetShape(), mt);
                }
            }
    }
    int best = -1;
    float bestD = 30.0f;
    for (int k = 0; k < static_cast<int>(_bld.size()); ++k)
    {
        const float d = _bld[static_cast<std::size_t>(k)].Gap(x, z);
        if (d < bestD)
        {
            bestD = d;
            best = k;
        }
    }
    if (best < 0)
        return "none";
    Building& b = _bld[static_cast<std::size_t>(best)];
    if (ignite && b.catchAt < 0.0 && b.kind != BuildingKind::Never)
    {
        b.passAt = _clock;
        // (b911) with the heat on: arson, a room (or the attic) alight at
        // medium growth now; it catches at its first flame (HeatCatchPoll)
        if (_heat)
            HeatIgnite(best, roofFirst ? Growth::Slow : Growth::Medium, roofFirst, false, "script");
        else
            CatchBuilding(best, 0.0, roofFirst, "script");
    }
    const float tb = b.catchAt >= 0.0 ? static_cast<float>(b.tb) : -1.0f;
    const BuildingPhase ph = b.catchAt >= 0.0 ? PhaseNow(b) : BuildingPhaseAt(b.tl, tb);
    char buf[640];
    std::snprintf(buf, sizeof(buf),
                  "shape=%s;kind=%d;x=%.1f;z=%.1f;w=%.1f;l=%.1f;h=%.1f;wall=%.1f;veg=%d;passes=%d;caught=%d;tb=%.0f;"
                  "flash=%.0f;collapse=%.0f;down=%.0f;windows=%.2f;windowM=%.2f;top=%.2f;body=%.2f;inner=%.2f;"
                  "mw=%.1f;smoke=%.2f;black=%.2f;glow=%.2f;collapsed=%d;destroyed=%d;chanceNow=%.3f",
                  b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, 2.0f * b.hx, 2.0f * b.hz, b.h, b.wallM,
                  b.veg ? 1 : 0, b.passes, b.catchAt >= 0.0 ? 1 : 0, tb, b.tl.flashSec, b.tl.collapseSec, b.tl.downSec,
                  ph.windows, ph.windowM, ph.topM, ph.bodyM, ph.innerM, ph.heatMW, ph.smoke, ph.black, ph.glow,
                  ph.collapsed ? 1 : 0, b.obj && b.obj->IsDammageDestroyed() ? 1 : 0,
                  BuildingPassChance(b.kind, b.veg, PigNow(b.cx, b.cz),
                                     [&]
                                     {
                                         float wx = 0.0f, wz = 0.0f;
                                         BaseWind(wx, wz);
                                         return std::sqrt(wx * wx + wz * wz);
                                     }()));
    return buf;
}

// The renderer's last frame of flames by how it drew them (fix 08,
// NoteFlameDraw; StatsLine far=).
struct FlameDrawCounts
{
    int nearRibbons = 0, farRibbons = 0, splats = 0;
};
FlameDrawCounts s_flameDraw;

float FireWorld::QualityBias() const
{
    return kQualityBias[std::clamp(_quality, 0, 2)];
}

std::string FireWorld::StatsLine()
{
    char buf[768];
    const Stats& s = _stats;
    const firespread::Stats g = _grid ? _grid->GetStats() : firespread::Stats();
    float wx = 0.0f, wz = 0.0f;
    Wind(wx, wz);
    int crackles = 0, roars = 0;
    _sound.Live(crackles, roars);
    std::snprintf(
        buf, sizeof(buf),
        "burning=%d;front=%d;burnt=%d;known=%d;tiles=%d;ignitions=%d;torching=%d;spots=%d;deferred=%d;"
        "simt=%.1f;ms=%.3f;msmax=%.3f;msgrid=%.3f;mssmoke=%.3f;msdraw=%.3f;msplay=%.3f;flames=%d;smokepuffs=%d;"
        "lights=%d;cloudlets=%d;damaged=%d;fled=%d;trees=%d;sheets=%d;sheetcells=%d;sheetcut=%d;flares=%d/"
        "%d;sight=%lld/"
        "%lld;wsight=%lld;wsightus=%.1f;wind=%.1f,%.1f;m1h=%.3f;smoke=%.1f;sound=%d;crackles=%d;roars=%d;pops=%lld",
        g.burning, g.front, g.burnt, g.known, g.tiles, g.ignitions, g.torching, g.spots, g.deferred, g.simTime,
        s.msTotal, s.msTotalMax, s.msGrid, s.msSmoke, s.msDraw, s.msPlay, s.flamePuffs, s.smokePuffs, s.lights,
        GLOB_WORLD ? GLOB_WORLD->NCloudlets() : -1, s.damaged, s.fled, s.trees, s.sheets, s.sheetCells, s.sheetCut,
        s.flares, s.flaresTotal, s.sightHits, s.sightCalls, s.winSightCalls, s.winSightNs / 1000.0, wx, wz,
        MoistureModel() && _md.Ready() ? _md.State(OpenFlatMoistureClass()).m1 : _moisture.m1h, _smokeLive,
        _sound.Ready() ? 1 : 0, crackles, roars, _sound.PopsPlayed());
    // The flames against the model (fl_<class>=tongues/at the strip's
    // leading edge: tongues, model L, drawn L, drawn top/drawn L max, top
    // max/mean tilt (deg)/v4 at the leading edge: drawn L, top/v4 max L, top
    // max/size (tree or shrub height) mean, max), metres.
    std::string out = buf;
    {
        // The spread (the realism targets): embers, spot fires' farthest
        // throw (m), the burnt and burning extent (cell centres, m), the
        // area (ha) and the build-up's rate (per minute).
        char sp[256];
        const float cellM = _grid ? _grid->GetParams().cellM : 8.0f;
        std::snprintf(sp, sizeof(sp), ";embers=%d;spotmax=%.0f;ext=%.0f,%.0f,%.0f,%.0f;area=%.3f;buildup=%.3f",
                      g.embers, g.spotMaxM, g.extMinX, g.extMinZ, g.extMaxX, g.extMaxZ,
                      g.ignitions * cellM * cellM / 10000.0f, _grid ? _grid->GetParams().buildUpPerMin : 0.0f);
        out += sp;
        // The front (rays walked, anchors slid, offers from a giver's own
        // front), the roads (cells drawing for embers at a gap, embers across,
        // spot fires lit beyond, steps by flame contact) and the wind's wander
        // (deg, its turn now).
        std::snprintf(sp, sizeof(sp), ";front4=%lld/%d/%d;road=%d/%d/%d;wander=%.1f/%.1f;msd=%.2f/%.2f/%.2f", g.rays,
                      g.slides, g.localOffers, g.roadDraws, g.roadEmbers, g.roadSpots, _wanderDeg,
                      57.29578f * WanderRadNow(), s.msDrawLive, s.msDrawAfter, s.msDrawDebris);
        out += sp;
        // The crowns (torching= above is a running total of every crown that
        // ever torched): crowns in flame now and the most at once
        // (Stats::torchingNow, torchingPeak), the cells an active crown fire
        // caught and the trees it torched (crownrun=cells/trees), the crown
        // switch (Params::crown) and the torch columns' flame sheets drawn.
        std::snprintf(sp, sizeof(sp), ";torchnow=%d;torchpeak=%d;crownrun=%d/%d;crown=%d;tsheets=%d", g.torchingNow,
                      g.torchingPeak, g.crownRuns, g.crownTorches, _crown ? 1 : 0, s.torchSheets);
        out += sp;
        // (crown round 2) the closed stand switch (Params::stand), the crowns
        // torched by contact (Stats::standTorches), the fire's light on the
        // player (lux, the lights as handed over: Stats::luxPlayer) and the
        // sun's elevation (deg), and the worst frame's parts since the last
        // line (ms: grid, smoke, draw, play; Draw's live cells, records,
        // debris, sparks, plume, lights)
        std::snprintf(sp, sizeof(sp), ";stand=%d;standtorch=%d;edgetorch=%d;luxp=%.0f;sun=%.1f",
                      _grid && _grid->GetParams().stand ? 1 : 0, g.standTorches, g.edgeTorches, s.luxPlayer, s.sunDeg);
        out += sp;
        std::snprintf(sp, sizeof(sp), ";worst=%.2f/%.2f/%.2f/%.2f/%.2f/%.2f/%.2f/%.2f/%.2f/%.2f", s.worst[0],
                      s.worst[1], s.worst[2], s.worst[3], s.worst[4], s.worst[5], s.worst[6], s.worst[7], s.worst[8],
                      s.worst[9]);
        out += sp;
        // (cost) the worst frame's own work in ms (its wall time far over it:
        // the thread waited) and the interval's wall ms per unit of work
        const double msPerWork = s.workSum > 0.0 ? s.wallSum / s.workSum : 0.0;
        std::snprintf(sp, sizeof(sp), ";worstcpu=%.2f;mspw=%.4f;lodbias=%.2f;quality=%d", s.worstWork * msPerWork,
                      msPerWork, _lodBias, _quality);
        out += sp;
    }
    {
        // Each plant's own fire: the plants known, reached by the drawn
        // flames, flared and torched; the plant table's slots taken and all.
        char pf[160];
        std::snprintf(pf, sizeof(pf), ";plants=%d/%d/%d/%d;ptable=%d/%d%s", static_cast<int>(_pf.size()), _pfContacts,
                      _pfFlared, _pfTorched, _pfTable.used, _pfTable.slots, _pfFull ? "/full" : "");
        out += pf;
    }
    {
        // (fire-objects) The object fires this frame, the wrecks, the object
        // flames drawn, and the ground they lit by kind (heat, ember,
        // fireball, debris, rain, fragment, brand) and brands waiting.
        char ob[200];
        std::snprintf(ob, sizeof(ob),
                      ";obj=%d;wrecks=%d;objdrawn=%d;objlit=%d/%d/%d/%d/%d/%d/%d;objwait=%d;objtime=%.0f",
                      static_cast<int>(_objectFires.size()), static_cast<int>(_wrecks.size()), _objDrawn, _objLit[0],
                      _objLit[1], _objLit[2], _objLit[3], _objLit[4], _objLit[5], _objLit[6],
                      static_cast<int>(_objPending.size()), _objTimeK);
        out += ob;
        // (followups) the object fires' own columns: how many, their puffs a
        // second, the budget's share, the puffs born since the last line
        std::snprintf(ob, sizeof(ob), ";objplume=%d/%.1f/%.2f/%d;wrecklooks=%d", static_cast<int>(_objCols.size()),
                      _objPlumeRate, _objPlumeScale, _objPlumeBorn, static_cast<int>(_wreckLooks.size()));
        out += ob;
        _objPlumeBorn = 0;
    }
    {
        // The lingering: the last frame's tail tongues, debris flames, glow
        // points, burnt-out cells drawn on and cells kept; then, by time
        // since the front (s), the burnt ground near the camera (m2, a
        // frame's mean), its flames per 100 m2 and the share of it under a
        // flame (%), since the last stats line (the consult's test 2).
        char lg[400];
        int len = std::snprintf(lg, sizeof(lg), ";linger=%d/%d/%d/%d/%d;lg=", _stats.tail, _stats.debris, _stats.glows,
                                _stats.afterCells, _stats.afterKept);
        const double frames = std::max<double>(1.0, static_cast<double>(_lgFrames));
        for (int k = 0; k < kLingerBins && len > 0 && len < static_cast<int>(sizeof(lg)); ++k)
        {
            const double area = _lgArea[k];
            len += std::snprintf(lg + len, sizeof(lg) - static_cast<std::size_t>(len), "%s%.0f:%.0f:%.2f:%.2f",
                                 k ? "|" : "", kLingerBinSec[k], area / frames,
                                 area > 0.0 ? 100.0 * _lgPts[k] / area : 0.0,
                                 area > 0.0 ? 100.0 * _lgFlame[k] / area : 0.0);
            _lgArea[k] = _lgPts[k] = _lgFlame[k] = 0.0;
        }
        _lgFrames = 0;
        out += lg;
    }
    {
        // The light (UpdateLights, the last frame): the flames' candela in
        // reach (kcd), the fill's, the lights picked and fading, the halo's
        // cells, the picks changed since the last stats line, and the night's
        // gain the renderer gave it (CombatTuning::wildfire).
        char li[160];
        std::snprintf(li, sizeof(li), ";light=%.1f/%.1f/%d/%d/%d/%d/%.1f", _stats.lightCd / 1000.0f,
                      _stats.fillCd / 1000.0f, _stats.lightsPicked, _stats.lightsFading, _stats.lightCells,
                      _stats.lightSwaps, lighting::GCombatLights().Tuning().wildfire);
        _stats.lightSwaps = 0;
        out += li;
    }
    {
        // The burning bed (the realism audit's fix 7): the last frame's sheets.
        char bd[48];
        std::snprintf(bd, sizeof(bd), ";beds=%d", _stats.beds);
        out += bd;
    }
    {
        // The renderer's last frame of flames by how it drew them (fix 08):
        // ribbons from the near flipbook, from the far book, and splats.
        char fd[96];
        std::snprintf(fd, sizeof(fd), ";far=%d/%d/%d;frange=%.0f/%.0f", s_flameDraw.nearRibbons, s_flameDraw.farRibbons,
                      s_flameDraw.splats, s_drawRangeM, s_lingerRangeM);
        out += fd;
    }
    {
        // The sparks (FireSparks.hpp): in the air now by what threw them (a
        // front, the plants' flares, the torching crowns), made, dropped (the
        // pool full) and landed since the start; the front's in the air
        // within kFrontSparkFullM of the camera, the front there (m) and
        // their count a metre of it (the consult's 5 to 20); their cost (ms:
        // the last frame's, the most since the last stats line).
        const SparkCounts c = _sparks.Counts();
        int nearFront = 0;
        if (GLOB_SCENE && GLOB_SCENE->GetCamera())
        {
            const Vector3 cp = GLOB_SCENE->GetCamera()->Position();
            nearFront = _sparks.CountNear(SparkKind::Front, cp.X(), cp.Z(), kFrontSparkFullM);
        }
        const int flares = c.byKind[static_cast<int>(SparkKind::Thicket)] +
                           c.byKind[static_cast<int>(SparkKind::Leafy)] + c.byKind[static_cast<int>(SparkKind::Reed)] +
                           c.byKind[static_cast<int>(SparkKind::Olive)];
        char sk[256];
        std::snprintf(
            sk, sizeof(sk),
            ";sparks=%d/%d/%d/%d;sparkmade=%lld;sparkdrop=%lld;sparkland=%lld;sp100=%d/%.0f/%.2f;spms=%.3f/%.3f",
            c.alive, c.byKind[static_cast<int>(SparkKind::Front)], flares, c.byKind[static_cast<int>(SparkKind::Torch)],
            c.made, c.dropped, c.landed, nearFront, _sparkFrontM, _sparkFrontM > 0.0f ? nearFront / _sparkFrontM : 0.0f,
            _msSparks, _msSparksMax);
        out += sk;
        _msSparksMax = 0.0;
    }
    if (_footOn)
    {
        // The feet (m/s, since the last stats line): by class, the frame
        // pairs measured, the share under 2 cm/s, max, p95, mean.
        static const char* kFootNames[kFootClasses] = {"band", "tail", "debris", "glow", "flare", "torch", "bed"};
        out += ";foot=";
        for (int c = 0; c < kFootClasses; ++c)
        {
            char fs[160];
            const long long n = _foot.n[c];
            std::snprintf(fs, sizeof(fs), "%s%s:%lld/%.3f/%.3f/%.3f/%.3f", c ? "|" : "", kFootNames[c], n,
                          n ? static_cast<double>(_foot.still[c]) / static_cast<double>(n) : 0.0,
                          static_cast<double>(_foot.max[c]), static_cast<double>(n ? _foot.P95(c) : 0.0f),
                          n ? _foot.sum[c] / static_cast<double>(n) : 0.0);
            out += fs;
        }
        _foot.Reset();
    }
    static const char* kNames[kMeasureClasses] = {"grass", "shrub", "timber", "torch"};
    for (int c = 0; c < kMeasureClasses; ++c)
    {
        const FlameMeasure& m = _measure[c];
        auto avg = [](double sum, long long n) { return n > 0 ? sum / static_cast<double>(n) : 0.0; };
        char seg[320];
        std::snprintf(seg, sizeof(seg), ";fl_%s=%lld/%lld,%.2f,%.2f,%.2f/%.2f,%.2f/%.1f/%.2f,%.2f/%.2f,%.2f/%.1f,%.1f",
                      kNames[c], m.n, m.lead, avg(m.leadModel, m.lead), avg(m.leadDrawn, m.lead),
                      avg(m.leadTop, m.lead), m.drawnMax, m.topMax, avg(m.tilt, m.n) * 57.29578,
                      avg(m.lead4Drawn, m.lead4), avg(m.lead4Top, m.lead4), m.v4Max, m.v4TopMax, avg(m.size, m.n),
                      m.sizeMax);
        out += seg;
        _measure[c] = FlameMeasure();
    }
    // The plume (EmitPlume): live puffs, those born since the last line, the
    // fire's heat (MW), smoke (units a second), width across the wind (m),
    // puffs a second and their size factor; then in bands round 100 m, 1, 2
    // and 5 km downwind of their sources (the surface fire's puffs): how many
    // show (alpha over 0.02), their middle's mean height over their source's
    // ground, its 5 and 95 percent heights, the plume's width across the wind
    // (5 to 95 percent of the puffs' places plus their mean size) and their
    // mean alpha; and the farthest a showing puff has come.
    {
        float wxs = 0.0f, wzs = 0.0f;
        Wind(wxs, wzs);
        const float wl = std::sqrt(wxs * wxs + wzs * wzs);
        const float ux = wl > 1e-3f ? wxs / wl : 0.0f, uz = wl > 1e-3f ? wzs / wl : 1.0f;
        constexpr int kBands = 4;
        const float bandX[kBands] = {100.0f, 1000.0f, 2000.0f, 5000.0f};
        const char* bandName[kBands] = {"100", "1k", "2k", "5k"};
        std::vector<float> hs[kBands], across[kBands], agl[kBands];
        double sizeSum[kBands] = {}, alphaSum[kBands] = {};
        float farthest = 0.0f, fireMax = 0.0f;
        for (int i = 0; GLOB_WORLD && i < GLOB_WORLD->NCloudlets(); ++i)
        {
            const PlumePuff* p = dynamic_cast<const PlumePuff*>(GLOB_WORLD->GetCloudlet(i));
            if (!p || p->Opacity() < 0.02f)
                continue;
            farthest = std::max(farthest, p->TravelM());
            fireMax = std::max(fireMax, p->FireLight());
            if (p->Crown())
                continue;
            for (int b = 0; b < kBands; ++b)
                if (std::fabs(p->TravelM() - bandX[b]) <= 0.1f * bandX[b])
                {
                    hs[b].push_back(p->RiseM());
                    agl[b].push_back(GLandscape ? p->Position().Y() -
                                                      GLandscape->SurfaceY(p->Position().X(), p->Position().Z())
                                                : p->RiseM());
                    across[b].push_back(-uz * p->Position().X() + ux * p->Position().Z());
                    sizeSum[b] += p->Scale();
                    alphaSum[b] += p->Opacity();
                }
        }
        float glowHeat = 0.0f;
        for (float h : _glowHeat)
            glowHeat = std::max(glowHeat, h);
        char seg[240];
        std::snprintf(seg, sizeof(seg), ";plume=%d/%d/%.1f/%.3f/%.0f/%.1f/%.2f;plumefar=%.0f;plumeglow=%.1f/%.4f",
                      PlumePuff::Alive(), _plumeBorn, _plumeMW, _plumeSmoke, _plumeWidth, _plumeRate, _plumeLod,
                      farthest, glowHeat, fireMax);
        out += seg;
        _plumeBorn = 0;
        auto pct = [](std::vector<float>& v, float q)
        {
            if (v.empty())
                return 0.0f;
            const std::size_t k = std::min(v.size() - 1, static_cast<std::size_t>(q * (v.size() - 1) + 0.5f));
            std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(k), v.end());
            return v[k];
        };
        for (int b = 0; b < kBands; ++b)
        {
            const std::size_t n = hs[b].size();
            double mean = 0.0;
            for (float h : hs[b])
                mean += h;
            mean = n ? mean / static_cast<double>(n) : 0.0;
            const float lo = pct(hs[b], 0.05f), hi = pct(hs[b], 0.95f);
            const float wlo = pct(across[b], 0.05f), whi = pct(across[b], 0.95f);
            const float alo = pct(agl[b], 0.05f), amid = pct(agl[b], 0.5f), ahi = pct(agl[b], 0.95f);
            const double size = n ? sizeSum[b] / static_cast<double>(n) : 0.0;
            std::snprintf(seg, sizeof(seg), ";plume%s=%zu/%.0f/%.0f/%.0f/%.0f/%.2f/agl:%.0f,%.0f,%.0f", bandName[b], n,
                          mean, static_cast<double>(lo), static_cast<double>(hi),
                          n ? static_cast<double>(whi - wlo) + size : 0.0,
                          n ? alphaSum[b] / static_cast<double>(n) : 0.0, static_cast<double>(alo),
                          static_cast<double>(amid), static_cast<double>(ahi));
            out += seg;
        }
    }
    // (buildings builder) the buildings the fire knows, passed, caught, burning, destroyed
    out += ";";
    out += BuildingsLine();
    {
        // (physics plan probes) the front's failures: front cells closed,
        // closed with no direction offering, moisture crossings that closed
        // fronts at once (Bug B) and their cells; and the master switch
        char ff[96];
        std::snprintf(ff, sizeof(ff), ";ffail=%d/%d/%d/%d;heat=%d", g.frontClosed, g.frontClosedNoOffer,
                      g.moistureDeletes, g.moistureDeleteCells, _heat ? 1 : 0);
        out += ff;
        // (heat on, physics step 7) offers the bridging test refused, and
        // of those the corner leak's
        if (_heat)
        {
            std::snprintf(ff, sizeof(ff), ";bridge=%d/%d", g.bridgeFails, g.cornerFails);
            out += ff;
            // (physics step 6) dormant edges now, wakes, dormant edges gone
            // out, offers the loss refused
            std::snprintf(ff, sizeof(ff), ";dorm=%d/%d/%d/%d", g.dormant, g.wakes, g.dormantOut, g.lossRefusals);
            out += ff;
            // (physics step 8) gaps: cells facing one, ember draws, brands
            // across, their spot fires, far edges lit by contact and by
            // radiation, offers a wall refused
            std::snprintf(ff, sizeof(ff), ";gap=%d/%d/%d/%d/%d/%d/%d", g.gapFaces, g.gapDraws, g.gapEmbers, g.gapSpots,
                          g.gapContact, g.gapRadiation, g.wallBlocks);
            out += ff;
            // (physics step 14) holdovers alive, made, burnt out, rained out,
            // neighbours relit, their heat now (kW)
            std::snprintf(ff, sizeof(ff), ";hold=%d/%d/%d/%d/%d/%.0f", g.holdovers, g.holdMade, g.holdOut,
                          g.holdRainOut, g.holdRelights, static_cast<double>(g.holdKw));
            out += ff;
        }
    }
    if (_heat)
    {
        // (physics plan, Phase 0 step 4) the shadow field: its sources, receptor
        // objects, awake ones, samples, and its cost a frame over the run (ms)
        const HeatShadowStats& hs = _heatShadow.Stats();
        char hf[160];
        std::snprintf(hf, sizeof(hf), ";hshadow=%d/%d/%d/%d/%.3f;hwould=%d/%d/%d;htoday=%d/%d", hs.sources, hs.objects,
                      hs.awake, hs.samples, _heatFramesRun ? _heatMsRun / static_cast<double>(_heatFramesRun) : 0.0,
                      hs.bWould, hs.vWould, hs.pWould, hs.bToday, hs.pToday);
        out += hf;
    }
    // (dynamic moisture) the field, with the model on only
    out += MoistureLine();
    _stats.winSightCalls = 0;
    _stats.winSightNs = 0;
    _stats.msTotalMax = 0.0;
    std::fill(std::begin(_stats.worst), std::end(_stats.worst), 0.0);
    _stats.worstWork = _stats.wallSum = _stats.workSum = 0.0;
    return out;
}

// ---- Object fires (fire-objects; the shared part) ----
bool FireWorld::PointBare(float x, float z)
{
    if (!GLandscape)
        return true;
    if (GLandscape->SurfaceY(x, z) < GLandscape->GetSeaLevelNoWave() + 0.3f)
        return true;
    RoadHit road;
    if (RoadNear(x, z, road) && road.dist < road.halfBare)
        return true;
    // (buildings builder) a building's own footprint and apron
    if (!_bld.empty() && BuildingAt(x, z, kBuildingApronM) >= 0)
        return true;
    return false;
}

bool FireWorld::ObjectLight(float x, float z, float chance, float delaySec, ObjectIgniteKind kind, std::uint64_t source)
{
    if (Replica())
        return false; // (step 15) the server's object fires light the ground
    // (Params::heat, route) a thrown ember (a wreck's, a blast's) on a roof,
    // a parked car, a bush: the receptor's
    if (_heat && _grid && kind == ObjectIgniteKind::Ember && delaySec <= 0.0f &&
        HeatBrandLand(x, z, _grid->GetStats().simTime + _heatIdle))
    {
        _heatObjBrands++;
        return true;
    }
    if (!_grid || PointBare(x, z))
        return false;
    const CellState st = _grid->StateAt(x, z);
    if (st == CellState::Burning || st == CellState::Burnt)
        return true; // fire there already: the heat's try stops
    if (_objRand.U() >= chance)
        return true;
    if (delaySec > 0.0f)
    {
        ObjectPending pend;
        pend.x = x;
        pend.z = z;
        pend.at = _clock + delaySec;
        pend.source = source;
        pend.kind = kind;
        _objPending.push_back(pend);
        return true;
    }
    if (!_grid->Ignite(x, z))
        return false; // not burnable there (its cell's fuel): the heat tries further out
    _objLit[static_cast<int>(kind)]++;
    for (Wreck& w : _wrecks)
        if (w.id == (source >> 3))
        {
            w.lit[static_cast<int>(kind)]++;
            const float age = static_cast<float>(w.age);
            if (w.firstLitAge < 0.0f)
                w.firstLitAge = age;
            LOG_INFO(Script, "UDFIRE;event=objlit;id={};cls={};kind={};age={:.1f};x={:.1f};z={:.1f};d={:.1f}", w.id,
                     WreckClassName(w.tl.cls), static_cast<int>(kind), age, x, z,
                     std::sqrt((x - w.x) * (x - w.x) + (z - w.z) * (z - w.z)));
            break;
        }
    return true;
}

void FireWorld::ObjectDraws(float dt, float wx, float wz)
{
    if (!_grid || dt <= 0.0f)
        return;
    for (const ObjectFire& of : _objectFires)
        ObjectFireDraws(of, dt, wx, wz, _objRand,
                        [&](float x, float z, float chance, float delay, ObjectIgniteKind kind)
                        { return ObjectLight(x, z, chance, delay, kind, of.id); });
    // the brands whose smoulder is over light now (their chance already drawn)
    for (std::size_t i = 0; i < _objPending.size();)
    {
        const ObjectPending pend = _objPending[i];
        if (pend.at > _clock)
        {
            ++i;
            continue;
        }
        _objPending[i] = _objPending.back();
        _objPending.pop_back();
        ObjectLight(pend.x, pend.z, 1.0f, 0.0f, pend.kind, pend.source);
    }
}

void FireWorld::ThrowEmbers(const EmberThrow& e)
{
    if (!_grid)
        return;
    const float pig = EmberPig(FineM1hAt(e.x, e.z, true));
    EmberThrowDraws(e, pig, _objRand, [&](float x, float z, float chance, float delay, ObjectIgniteKind kind)
                    { return ObjectLight(x, z, chance, delay, kind, e.source); });
}

float FireWorld::ObjectFluxAt(float x, float y, float z) const
{
    float q = 0.0f;
    for (const ObjectFire& of : _objectFires)
    {
        if (of.heatMW <= 0.0f || of.flameM <= 0.05f)
            continue;
        const float cy = of.y + 0.4f * of.flameM;
        const float dx = x - of.x, dy = y - cy, dz = z - of.z;
        const float r = std::max(std::sqrt(dx * dx + dy * dy + dz * dz), std::max(std::max(of.halfL, of.halfW), 0.5f));
        q += kObjectRadiantShare * 1000.0f * of.heatMW / (4.0f * 3.14159265f * r * r);
    }
    return q;
}

// ---- Wrecks (fire-objects) ----
namespace
{
// What the wreck code reads off a destroyed vehicle: its class's config
// (FireObjects.hpp WreckClassOf: CfgVehicles transportFuel, armor, its shape's
// length, its mass; tracked or an aircraft), the fuel in its tank and a
// tanker's load (l). Not a wreck the fire burns: not a vehicle, a ship, or
// over the water.
// (ex) A main gun with separate propellant: its rounds' hit at least this (a
// 73 mm Grom's 100 and more; a grenade launcher's 20, a mortar's 50).
constexpr float kPropellantMinHit = 100.0f;
// (steps 12 and 13, heat on) A wreck's fuel is stepped at kWreckFuelStepSec
// of its clock, at most kWreckFuelStepsMax a frame (then one longer step, at
// most kWreckFuelBigStepSec: the test aid's objtime). A wreck the fire made
// burns on as its vehicle's receptor for at most kHeatHandOverSec until its
// wreck takes its parts; a parked vehicle that moved kHeatMovedM is no longer
// the receptor it was. A holed tank caught by its own leak wrecks within
// kLeakCatchSlackSec of its roll's time (no fireball then).
constexpr float kWreckFuelStepSec = 0.5f, kWreckFuelBigStepSec = 30.0f;
constexpr int kWreckFuelStepsMax = 400;
constexpr double kHeatHandOverSec = 15.0, kLeakCatchSlackSec = 30.0;
constexpr float kHeatMovedM = 3.0f;
struct WreckRead
{
    bool ok = false;
    WreckConfig cfg;
    float fuelL = 0.0f, loadL = 0.0f;
};
// The wreck's body in its own frame: its geometry level's box (the hull the
// game collides with), else its first level's; the LOD shape's own box spans
// every level and its memory points (a jeep's came out 4 x 2.8 x 3.2 m).
bool WreckBounds(const LODShape* sh, Vector3& lo, Vector3& hi)
{
    if (!sh)
        return false;
    const Shape* lv = sh->GeometryLevel();
    if (!lv || lv->NVertex() < 4)
        lv = sh->NLevels() > 0 ? sh->Level(0) : nullptr;
    if (lv && lv->NVertex() >= 4)
    {
        lo = lv->Min();
        hi = lv->Max();
    }
    else
    {
        lo = sh->Min();
        hi = sh->Max();
    }
    return hi.X() > lo.X() && hi.Z() > lo.Z();
}
WreckRead ReadWreck(const Object* o)
{
    WreckRead r;
    const Transport* t = dynamic_cast<const Transport*>(o);
    if (!t || !GLandscape || !o->GetShape() || dynamic_cast<const Ship*>(o))
        return r;
    const Vector3 p = o->Position();
    if (GLandscape->SurfaceY(p.X(), p.Z()) < GLandscape->GetSeaLevelNoWave() + 0.3f)
        return r;
    Vector3 lo, hi;
    if (!WreckBounds(o->GetShape(), lo, hi))
        return r;
    const float len = (hi.Z() - lo.Z()) * o->Scale();
    const bool tracked = dynamic_cast<const Tank*>(o) != nullptr;
    const bool air = dynamic_cast<const Helicopter*>(o) != nullptr || dynamic_cast<const Airplane*>(o) != nullptr;
    r.fuelL = std::max(t->GetFuel(), 0.0f);
    r.loadL = std::max(t->GetFuelCargo(), 0.0f);
    r.cfg.cls = air ? WreckClass::Truck : WreckClassOf(r.loadL, tracked, t->GetArmor(), len, o->GetMass());
    r.cfg.fuelBurning = r.fuelL > 1.0f || r.cfg.cls == WreckClass::Tanker;
    r.cfg.ammo = t->GetAmmoHit() > 0.0f || t->GetAmmoCargo() > 0.0f;
    if (BlastRealism())
    {
        // (ex, #229 B7/F7) what its ammunition is: a main gun's separate
        // propellant (a shell gun's rounds of kPropellantMinHit or more, or
        // CfgVehicles udGunPropellant 1/0), its small arms' rounds, an
        // ammunition truck's load
        r.cfg.keyed = true;
        for (int i = 0; i < t->NMagazines(); ++i)
        {
            const Magazine* m = t->GetMagazine(i);
            if (!m || m->_ammo <= 0 || !m->_type || m->_type->_modes.Size() == 0)
                continue;
            const AmmoType* a = m->_type->_modes[0]->_ammo;
            if (!a)
                continue;
            if (a->_simulation == AmmoShotShell && a->hit >= kPropellantMinHit)
                r.cfg.propellant = true;
            else if (a->_simulation == AmmoShotBullet)
                r.cfg.smallArms = true;
        }
        if (t->GetType())
            if (const ParamEntry* e = t->GetType()->GetParamEntry().FindEntry("udGunPropellant"))
                r.cfg.propellant = static_cast<int>(*e) != 0;
        r.cfg.ammoCargo = t->GetAmmoCargo() > 0.0f;
    }
    r.cfg.fuelCargoL = r.loadL;
    r.cfg.sizeK = dynamic_cast<const Motorcycle*>(o) != nullptr ? 0.5f : 1.0f;
    r.ok = true;
    return r;
}
// A seed from a point (a wreck's look and its draws).
std::uint32_t PointSeed(float x, float z)
{
    std::uint32_t h = static_cast<std::uint32_t>(static_cast<int>(std::floor(x * 4.0f))) * 0x8da6b343U ^
                      static_cast<std::uint32_t>(static_cast<int>(std::floor(z * 4.0f))) * 0xd8163841U;
    h ^= h >> 13;
    h *= 0x5bd1e995U;
    h ^= h >> 15;
    return h ? h : 1U;
}
} // namespace

int FireWorld::BeamHeat(Object* obj, Vector3Par contact, float coreRadiusM, float dwellSec)
{
    // (kaiju beam heat) the beam's core is a black body at kBeamTempK: what
    // it touches takes its radiance over the core's cross section for as
    // long as the core dwells on it, and answers by the lane's own laws
    if (Replica() || !obj || !obj->GetShape())
        return -1;
    const float r = std::max(coreRadiusM, 0.05f);
    const float dwell = std::clamp(dwellSec, 0.01f, 1.0f);
    const float q = BeamFluxKwM2();
    const float energy = q * 3.14159265f * r * r * dwell; // kJ
    Ensure();
    // a man: his burn ledger takes the flux (his clothing alight, burnt past
    // the lethal line: the lane's burn damage kills him)
    if (Man* man = dyn_cast<Man>(obj))
    {
        if (man->IsDammageDestroyed())
            return -1;
        PersonBurn& pb = _people[man];
        pb.stamp = _burnStamp;
        const Vector3 mp = man->Position();
        pb.x = mp.X();
        pb.z = mp.Z();
        const BurnStep st = StepBurnLedger(pb.l, q, kFlameGasC, dwell);
        const float before = man->GetTotalDammage();
        if (st.delta > 1e-4f)
        {
            if (man->IsLocal())
                man->DoDammage(nullptr, VZero, st.delta, -1.0f, RString(kBurnAmmo));
            else
                GetNetworkManager().AskForDammage(man, nullptr, VZero, st.delta, -1.0f, RString(kBurnAmmo));
        }
        LOG_INFO(Script,
                 "UDFIRE;event=beamheat;kind=man;id={};x={:.1f};z={:.1f};q={:.3g};e={:.3g};cloth={};burn={:.3f};"
                 "delta={:.3f};dmg={:.3f};was={:.3f};dead={};t={:.1f}",
                 (const char*)man->GetDebugName(), mp.X(), mp.Z(), q, energy, pb.l.clothLit ? 1 : 0, pb.l.damage,
                 st.delta, man->GetTotalDammage(), before, man->IsDammageDestroyed() ? 1 : 0, _clock);
        return 1;
    }
    // a vehicle: its tank flash-boils (WreckFireballFuelKg: its whole load in
    // its fireball when it goes; a tanker's load a rupture's)
    {
        const WreckRead rd = ReadWreck(obj);
        if (rd.ok)
        {
            if (obj->IsDammageDestroyed())
                return -1;
            _beamStruck.insert(obj);
            const Vector3 vp = obj->Position();
            LOG_INFO(
                Script,
                "UDFIRE;event=beamheat;kind=vehicle;cls={};x={:.1f};z={:.1f};fuel={:.0f};load={:.0f};ballkg={:.1f};"
                "q={:.3g};e={:.3g};t={:.1f}",
                WreckClassName(rd.cfg.cls), vp.X(), vp.Z(), rd.fuelL, rd.loadL, BeamFireballKg(rd.fuelL, rd.loadL), q,
                energy, _clock);
            return 1;
        }
    }
    // a building
    const MapType mt = obj->GetShape()->GetMapType();
    if (mt != MapHouse && mt != MapBuilding && mt != MapChurch && mt != MapChapel && mt != MapBunker &&
        mt != MapFortress && mt != MapFuelstation && mt != MapHospital && mt != MapFence)
        return -1;
    if (!_heat)
    {
        // heat off: the drawn timeline's, already past its spread (fully involved)
        const int was = IgniteBuilding(obj, true);
        const auto it = _bldByObj.find(obj);
        if (was >= 0 && it != _bldByObj.end() && it->second >= 0)
        {
            Building& b = _bld[static_cast<std::size_t>(it->second)];
            if (b.live && b.tb < static_cast<double>(b.tl.spreadSec))
                b.tb = static_cast<double>(b.tl.spreadSec);
        }
        return was;
    }
    const int idx = RegisterBuilding(obj, obj->GetShape(), mt);
    if (idx < 0)
        return -1;
    if (_bld[static_cast<std::size_t>(idx)].kind == BuildingKind::Never)
        return -1;
    if (_bld[static_cast<std::size_t>(idx)].catchAt < 0.0 && (obj->IsDammageDestroyed() || obj->IsGutted()))
        return -1;
    HeatRegisterBuildings();
    if (static_cast<std::size_t>(idx) >= _heatBldObj.size())
        return -1;
    const Building& b0 = _bld[static_cast<std::size_t>(idx)];
    // the wall it came in by (in its own frame) and the floor (over its walls: the roof)
    float lx, lz;
    b0.Local(contact.X(), contact.Z(), lx, lz);
    int side;
    if (std::fabs(lz) * std::max(b0.hx, 0.1f) >= std::fabs(lx) * std::max(b0.hz, 0.1f))
        side = lz >= 0.0f ? 0 : 1;
    else
        side = lx >= 0.0f ? 2 : 3;
    const float up = contact.Y() - b0.y;
    const int floor = up >= b0.wallM ? 99 : std::max(static_cast<int>(up / kBlastStoreyM), 0);
    ExtremeDose d;
    const bool took =
        _heatShadow.DoseBuildingNow(_heatBldObj[static_cast<std::size_t>(idx)], energy, side, floor, "beam", &d);
    if (took && _bld[static_cast<std::size_t>(idx)].catchAt < 0.0)
    {
        _bld[static_cast<std::size_t>(idx)].passAt = _clock;
        CatchBuilding(idx, 0.0, floor >= 99, "beam");
    }
    Building& b = _bld[static_cast<std::size_t>(idx)];
    float ballR = 0.0f;
    if (d.blast)
    {
        // the burst: its flashed-off contents as a fireball out of it (the
        // engine's deflagration ball, its light and sound; it hurts nothing),
        // and its burning debris thrown up as a collapse throws them
        const lighting::Detonation det = lighting::DeflagrationFromFuel(d.fireballKg, lighting::kMaxFuelKg);
        ballR = det.radius;
        if (GLOB_WORLD)
        {
            Explosion* ex = new Explosion(nullptr, nullptr, 1.0f);
            ex->SetDetonation(det);
            ex->SetPosition(Vector3(contact.X(), std::max(contact.Y(), b.y + 1.0f), contact.Z()));
            GLOB_WORLD->AddAnimal(ex);
            GetNetworkManager().CreateVehicle(ex, VLTAnimal, "", -1);
        }
        SparkBirth sb;
        sb.kind = SparkKind::Torch;
        sb.x = b.cx;
        sb.z = b.cz;
        sb.y = b.y + b.wallM;
        sb.spreadXZ = b.hx + b.hz;
        sb.spreadY = 1.5f;
        sb.vy = 12.0f;
        sb.tipY = b.y + b.wallM + 2.0f * ballR;
        sb.riseMps = 10.0f;
        sb.groundY = b.y;
        _sparks.Emit(sb, std::clamp(static_cast<int>(90.0f * (b.hx + b.hz)), 150, 1200));
    }
    const House* h = HeatHouse(b);
    LOG_INFO(Script,
             "UDFIRE;event=beamheat;kind=building;shape={};bkind={};x={:.1f};z={:.1f};side={};floor={};q={:.3g};"
             "e={:.3g};flashkj={:.3g};blastkj={:.3g};blast={};flashed={};zones={};ballkg={:.1f};ballR={:.1f};"
             "caught={};physics={};mw={:.1f};t={:.1f}",
             b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, side, floor, q, energy, d.flashKJ, d.blastKJ,
             d.blast ? 1 : 0, d.flashed, h ? static_cast<int>(h->zones.size()) : 0, d.fireballKg, ballR,
             b.catchAt >= 0.0 ? 1 : 0, b.physics ? 1 : 0, h ? HouseHrrKw(*h) * 1e-3f : 0.0f, _clock);
    if (!took)
        return b.catchAt >= 0.0 ? 1 : -1;
    return d.blast ? 2 : 1;
}

int FireWorld::BeamGround(float x0, float z0, float x1, float z1, float coreRadiusM, float splashM, bool strike,
                          const BeamGroundTune& tune)
{
    // (kaiju beam ground) the beam's ground track from (x0, z0) to (x1, z1)
    // this pass (the last ground hit to this one), the hit at (x1, z1).
    // Everything the core swept is seared (a char furrow, the hit's blast
    // mark: the burn map), and fire starts only where the ground's own fuel
    // takes it: each fuel cell the track crosses for the first time flares,
    // starts as a point fire, or only chars, by what its fuel would put back
    // into a flame (its propagating flux xi IR, which falls with its load,
    // cover and moisture: FireSpread.hpp SurfaceFire) and a draw of its own
    // (the same every run). The lane's spread grows the rest.
    if (Replica() || !GLandscape)
        return -1;
    FireGrid& g = Ensure();
    const float cellM = g.GetParams().cellM;
    const float hw = std::max(kBeamFurrowShare * coreRadiusM, tune.furrowMinM);
    const float dx = x1 - x0, dz = z1 - z0;
    const float len = std::sqrt(dx * dx + dz * dz);
    const bool track = len > 0.05f && len < kBeamTrackMaxM;
    BeamScorch sc;
    sc.x0 = track ? x0 : x1;
    sc.z0 = track ? z0 : z1;
    sc.x1 = x1;
    sc.z1 = z1;
    sc.halfW = hw;
    sc.discR = std::max(strike ? kBeamStrikeMarkShare * splashM : splashM, hw);
    sc.seed = PointSeed(x1, z1);
    _beamScorch.push_back(sc);
    if (_beamScorch.size() > kBeamScorchMax)
        _beamScorch.erase(_beamScorch.begin());
    _beamScorchDirty = true;
    // the fuel cells the swept core (or, for a strike, the blast mark) crossed
    int lit = 0, flared = 0, seen = 0, charred = 0, bare = 0, caught = 0, lost = 0;
    float driveSum = 0.0f;
    auto take = [&](float px, float pz, bool richOnly)
    {
        const std::int32_t i = static_cast<std::int32_t>(std::floor(px / cellM)),
                           j = static_cast<std::int32_t>(std::floor(pz / cellM));
        const std::uint64_t key =
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(i)) << 32) | static_cast<std::uint32_t>(j);
        if (!_beamCells.insert(key).second)
            return;
        ++seen;
        const Cell* c = g.CellAtPoint(px, pz, true);
        if (!c || !c->model)
        {
            ++charred;
            ++bare;
            return;
        }
        if (c->state != CellState::Unburnt)
        {
            ++charred;
            ++caught; // (already alight or burnt)
            return;
        }
        const SurfaceFire& s = g.Surf(*c);
        if (!s.burns)
        {
            ++charred;
            ++bare;
            return;
        }
        // what its fuel puts back into a flame: its propagating flux (xi IR,
        // kW/m2: about 9 for cured grass at 6%), by its cover; heat off has
        // none solved: the reference
        const float drive = (s.xiIrKwM2 > 0.0f ? s.xiIrKwM2 : kBeamIgniteRefKwM2) * std::clamp(c->cover, 0.0f, 1.0f);
        const float p = std::clamp(drive / kBeamIgniteRefKwM2, 0.0f, 1.0f) * (richOnly ? 1.0f : tune.share);
        const float u = HeatHash01(static_cast<std::uint32_t>(i) * 0x9E3779B1u ^ static_cast<std::uint32_t>(j), 0xBEA7u,
                                   s_bldRunSeed);
        driveSum += drive;
        bool ok = false;
        if (u < p && drive >= tune.flareKwM2)
        {
            // a fuel-rich spot flares: its cell's fire all at once round the track
            ok = g.IgniteArea(px, pz, kBeamFlareShare * cellM) > 0;
            flared += ok ? 1 : 0;
        }
        else if (u < p && !richOnly)
            ok = g.Ignite(px, pz); // a point fire on the track: it builds up by the lane's own rules
        if (ok)
            ++lit;
        else
        {
            ++charred;
            ++lost;
        }
    };
    if (track)
    {
        const int steps = std::max(1, static_cast<int>(std::ceil(len / (0.5f * cellM))));
        for (int k = 0; k <= steps; ++k)
        {
            const float t = static_cast<float>(k) / static_cast<float>(steps);
            take(x0 + dx * t, z0 + dz * t, false);
        }
    }
    else
        take(x1, z1, false);
    if (strike)
    {
        // the strike's blast mark: its few fuel-richest cells flare
        const float r = sc.discR;
        for (int a = 0; a < 8; ++a)
        {
            const float ang = 0.785398f * static_cast<float>(a);
            take(x1 + 0.6f * r * std::cos(ang), z1 + 0.6f * r * std::sin(ang), true);
        }
    }
    LOG_INFO(Script,
             "UDFIRE;event=beamground;x0={:.1f};z0={:.1f};x={:.1f};z={:.1f};len={:.1f};furrow={:.2f};mark={:.2f};"
             "strike={};cells={};lit={};flared={};charred={};bare={};caught={};lost={};drive={:.1f};t={:.1f}",
             x0, z0, x1, z1, len, 2.0f * hw, sc.discR, strike ? 1 : 0, seen, lit, flared, charred, bare, caught, lost,
             seen - bare - caught > 0 ? driveSum / static_cast<float>(seen - bare - caught) : 0.0f, _clock);
    return lit;
}

void FireWorld::PaintBeamScorch(float& bx0, float& bz0, float& bx1, float& bz1, bool& any) const
{
    // the bounds the beam's scorch marks need in the burn map's window
    for (const BeamScorch& s : _beamScorch)
    {
        const float r = std::max(s.discR, s.halfW) + 2.0f;
        const float lo0 = std::min(s.x0, s.x1) - r, hi0 = std::max(s.x0, s.x1) + r;
        const float lo1 = std::min(s.z0, s.z1) - r, hi1 = std::max(s.z0, s.z1) + r;
        if (!any)
        {
            bx0 = lo0;
            bx1 = hi0;
            bz0 = lo1;
            bz1 = hi1;
            any = true;
        }
        else
        {
            bx0 = std::min(bx0, lo0);
            bx1 = std::max(bx1, hi0);
            bz0 = std::min(bz0, lo1);
            bz1 = std::max(bz1, hi1);
        }
    }
}

void FireWorld::WreckBox(Wreck& w, const Object* o)
{
    Vector3 lo, hi;
    if (!o || !GLandscape || !WreckBounds(o->GetShape(), lo, hi))
        return;
    const float sc = o->Scale();
    const Vector3 c = o->PositionModelToWorld((lo + hi) * 0.5f);
    const Vector3 dir = o->Direction();
    const float dl = std::sqrt(dir.X() * dir.X() + dir.Z() * dir.Z());
    w.ux = dl > 1e-3f ? dir.X() / dl : 0.0f;
    w.uz = dl > 1e-3f ? dir.Z() / dl : 1.0f;
    w.x = c.X();
    w.z = c.Z();
    w.groundY = GLandscape->SurfaceY(w.x, w.z);
    w.halfL = std::clamp(0.5f * (hi.Z() - lo.Z()) * sc, 0.5f, 8.0f);
    w.halfW = std::clamp(0.5f * (hi.X() - lo.X()) * sc, 0.4f, 2.5f);
    w.heightM = std::clamp((hi.Y() - lo.Y()) * sc, 0.8f, 4.0f);
    w.aboveM = std::max(c.Y() - 0.5f * w.heightM - w.groundY, 0.0f);
    w.diamM = std::sqrt(16.0f * w.halfL * w.halfW / 3.14159265f);
}

ObjectFire FireWorld::WreckBodyOf(const Wreck& w) const
{
    ObjectFire f;
    f.id = w.id << 3;
    f.owner = kObjectOwnerWreck;
    f.shape = ObjectFireShape::Box;
    f.x = w.x;
    f.z = w.z;
    f.groundY = w.groundY;
    f.y = w.groundY + w.aboveM + kWreckFootShare * w.heightM;
    f.ux = w.ux;
    f.uz = w.uz;
    // its flames over most of its plan (not its very ends)
    f.halfL = kWreckFlameShare * w.halfL;
    f.halfW = kWreckFlameShare * w.halfW;
    // a fuel and plastics fire: dense, sooty, deep orange
    f.absorb = kWreckAbsorb;
    f.soot = 1.0f;
    f.tempK = kWreckTempK;
    return f;
}

void FireWorld::WreckFireball(Wreck& w, float ballR)
{
    if (!_grid || ballR <= 0.0f || w.aboveM > ballR)
        return;
    const WreckDay day = WreckDayOf(FineM1hAt(w.x, w.z, true));
    const ObjectFire body = WreckBodyOf(w);
    WreckFireballDraws(w.tl, day, body, ballR, w.rng,
                       [&](float x, float z, float chance, float delay, ObjectIgniteKind kind)
                       { return ObjectLight(x, z, chance, delay, kind, body.id); });
    // (buildings builder) the buildings the fireball touches: a shed or a barn
    // lights, a house through its windows and eaves (BuildingHeat: a car's
    // 0.25, a tanker's 0.7, a tanker's heat out to 2 radii at half that)
    BuildingHeat(w.x, w.z, ballR);
}

void FireWorld::WreckSpill(Wreck& w)
{
    // (tanker fix) a tanker's tank holed: its spill laid once at its death on
    // the ground here (the fall from the land's heights 3 m round its tank),
    // in the wind now, from its own seed and the run's (a new game, a new
    // spill); its burning fuel's places tried as they come (ObjectLight: the
    // track or a road lights nothing, burnt or burning ground stops it)
    if (!_grid || !GLandscape || w.tl.cls != WreckClass::Tanker || w.spilled || w.aboveM > 3.0f)
        return;
    SpillGround g;
    g.x = w.x;
    g.z = w.z;
    g.ux = w.ux;
    g.uz = w.uz;
    g.halfL = w.halfL;
    g.halfW = w.halfW;
    {
        const float tx = w.x - w.ux * 0.2f * w.halfL, tz = w.z - w.uz * 0.2f * w.halfL;
        constexpr float h = 3.0f;
        const float gx = (GLandscape->SurfaceY(tx + h, tz) - GLandscape->SurfaceY(tx - h, tz)) / (2.0f * h);
        const float gz = (GLandscape->SurfaceY(tx, tz + h) - GLandscape->SurfaceY(tx, tz - h)) / (2.0f * h);
        g.slope = std::sqrt(gx * gx + gz * gz);
        g.downX = -gx;
        g.downZ = -gz;
    }
    float wx = 0.0f, wz = 0.0f;
    Wind(wx, wz);
    const float m1h = FineM1hAt(w.x, w.z, true);
    w.spill = TankerSpillOf(w.tl, g, wx, wz, m1h, w.rng.s ^ (s_bldRunSeed * 2246822519U + 0x7a11U));
    w.spilled = true;
    const std::uint64_t source = w.id << 3;
    int tried = 0;
    for (int i = 0; i < w.spill.events; ++i)
    {
        const SpillEvent& e = w.spill.ev[i];
        // (the mist is the fireball's: none without one)
        if (e.kind == ObjectIgniteKind::Fireball && w.ballR <= 0.0f)
            continue;
        ObjectLight(e.x, e.z, e.chance, std::max(e.atSec, 0.01f) / std::max(_objTimeK, 1e-3f), e.kind, source);
        tried++;
    }
    LOG_INFO(Script,
             "UDFIRE;event=spill;id={};slope={:.3f};down={:.2f},{:.2f};side={:.2f},{:.2f};fan={:.2f},{:.2f};"
             "pool={:.1f},{:.1f};poolAxis={:.2f},{:.2f};area={:.0f};aspect={:.2f};runs={};edge={};runpts={};"
             "splash={};pieces={};mist={};tried={};m1h={:.3f}",
             w.id, g.slope, g.downX, g.downZ, w.spill.sideX, w.spill.sideZ, w.spill.fanX, w.spill.fanZ, w.spill.poolX,
             w.spill.poolZ, w.spill.poolUx, w.spill.poolUz, w.tl.poolAreaM2, w.tl.poolAspect, w.spill.runs,
             w.spill.edgePoints, w.spill.runPoints, w.spill.splash, w.spill.pieces, w.spill.mist, tried, m1h);
    for (int k = 0; k < w.spill.runs; ++k)
    {
        const SpillRun& run = w.spill.run[k];
        LOG_INFO(Script,
                 "UDFIRE;event=spillrun;id={};k={};x0={:.1f};z0={:.1f};dir={:.2f},{:.2f};len={:.1f};"
                 "width={:.2f};mps={:.2f}",
                 w.id, k, run.x0, run.z0, run.dx, run.dz, run.lenM, run.widthM, run.speedMps);
    }
}

bool FireWorld::AddWreck(const Object* o, float ballR)
{
    const WreckRead rd = ReadWreck(o);
    if (!rd.ok)
        return false;
    // (step 15) a client's wrecks are the server's records (its fire burns
    // the same: the stock smoke source leaves it to the fire)
    if (Replica())
        return true;
    Ensure();
    if (static_cast<int>(_wrecks.size()) >= kWrecksMax)
    {
        if (_heat)
            EvictWreck();
        else
        {
            // the one furthest burnt out goes
            std::size_t oldest = 0;
            for (std::size_t i = 1; i < _wrecks.size(); ++i)
                if (_wrecks[i].born < _wrecks[oldest].born)
                    oldest = i;
            _wrecks.erase(_wrecks.begin() + static_cast<std::ptrdiff_t>(oldest));
        }
    }
    Wreck w;
    w.obj = const_cast<Object*>(o);
    w.hadObject = true;
    w.id = ++_objectIds;
    w.born = _clock;
    WreckBox(w, o);
    const std::uint32_t seed = PointSeed(w.x, w.z) ^ static_cast<std::uint32_t>(w.id * 2654435761ULL);
    w.rng = ObjRand(seed ^ 0x7f4a7c15U);
    w.tl = WreckTimelineOf(rd.cfg, seed);
    if (_heat)
    {
        // (step 13) it burns what it holds; a soft top by its class (a jeep, a UAZ)
        std::string n = o->GetShape() ? (const char*)o->GetShape()->GetName() : "";
        std::transform(n.begin(), n.end(), n.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        const bool canvasTop = n.find("uaz") != std::string::npos || n.find("jeep") != std::string::npos;
        // (kaiju beam heat) a tanker the beam touched is ripped open (its load a rupture's pool)
        BuildWreckFuelFor(w, rd.cfg, rd.fuelL, rd.loadL, o, canvasTop, BeamStruckOf(o) ? -1.0f : 0.0f);
    }
    _wrecks.push_back(w);
    Wreck& nw = _wrecks.back();
    LOG_INFO(Script,
             "UDFIRE;event=wreck;id={};cls={};fuel={:.0f};load={:.0f};ammo={};x={:.1f};z={:.1f};len={:.1f};"
             "width={:.1f};h={:.1f};ball={:.1f};fuelFlame={:.1f}/{:.0f}s;body={:.1f}@{:.0f}s;flameEnd={:.0f};"
             "smokeEnd={:.0f};pool={:.0f}m2/{:.1f}m/{:.0f}s;jets={};blasts={};m1h={:.3f};keyed={}{}{}{};"
             "crackle={:.0f}/{:.0f}",
             nw.id, WreckClassName(nw.tl.cls), rd.fuelL, rd.loadL, nw.tl.ammo ? 1 : 0, nw.x, nw.z, 2.0f * nw.halfL,
             2.0f * nw.halfW, nw.heightM, ballR, nw.tl.fuelFlameM, nw.tl.fuelSec, nw.tl.bodyFlameM, nw.tl.bodyPeakSec,
             nw.tl.flameEndSec, nw.tl.smokeEndSec, nw.tl.poolAreaM2, nw.tl.poolFlameM, nw.tl.poolSec, nw.tl.jets,
             nw.tl.blasts, _grid ? FineM1hAt(nw.x, nw.z, true) : 0.0f, rd.cfg.keyed ? 1 : 0,
             rd.cfg.propellant ? "p" : "", rd.cfg.smallArms ? "s" : "", rd.cfg.ammoCargo ? "c" : "", nw.tl.crackleAt,
             nw.tl.cracklePeakPerMin);
    nw.ballR = ballR;
    WreckFireball(nw, ballR);
    if (!nw.inv || nw.fuel.breach == TankBreach::Holes || nw.fuel.breach == TankBreach::Rupture)
        WreckSpill(nw);
    return true;
}

void FireWorld::EvictWreck()
{
    if (_wrecks.empty())
        return;
    // a smoking shell before a flaming wreck, the oldest first
    std::size_t pick = 0;
    int bestRank = 3;
    for (std::size_t i = 0; i < _wrecks.size(); ++i)
    {
        const int rank = WreckStateNow(_wrecks[i]).flaming ? 1 : 0;
        if (rank < bestRank || (rank == bestRank && _wrecks[i].born < _wrecks[pick].born))
        {
            bestRank = rank;
            pick = i;
        }
    }
    // (F5) its glow off for good; its char stays while its vehicle stands
    if (Object* o = _wrecks[pick].hadObject ? _wrecks[pick].obj.GetLink() : nullptr)
    {
        const auto it = _wreckLooks.find(o);
        if (it != _wreckLooks.end())
            it->second.glow = 0.0f;
    }
    LOG_INFO(Script, "UDFIRE;event=wreckevict;id={};cls={};flaming={};age={:.0f}", _wrecks[pick].id,
             WreckClassName(_wrecks[pick].tl.cls), bestRank, _wrecks[pick].age);
    _wrecks.erase(_wrecks.begin() + static_cast<std::ptrdiff_t>(pick));
}

WreckState FireWorld::WreckStateNow(const Wreck& w) const
{
    // (fire grow-in) what it holds between its fixed steps: stepped on by the
    // rest of its clock, so its flames grow in frame by frame (a new
    // tanker's pool rose in 0.5 s jumps: nothing for a second, then most of
    // its height in one frame)
    return w.inv ? WreckFuelStateAt(w.fuel, static_cast<float>(w.invAcc), w.tl, w.diamM)
                 : WreckStateAt(w.tl, static_cast<float>(w.age), w.diamM);
}

void FireWorld::BuildWreckFuelFor(Wreck& w, const WreckConfig& cfg, float fuelL, float loadL, const Object* o,
                                  bool canvasTop, float holeMm)
{
    WreckFuelSpec fs;
    fs.cls = cfg.cls;
    fs.canvasTop = canvasTop;
    fs.sizeK = cfg.sizeK;
    fs.fuelL = fuelL;
    fs.loadL = cfg.cls == WreckClass::Tanker ? std::max(loadL, 0.0f) : 0.0f;
    const bool fireMade = o && _fireWrecked.count(o) > 0;
    const bool quiet = o && WreckQuietOf(o);
    fs.killed = !fireMade;
    // the fire's parked-vehicle receptor, if the fire reached it: its parts carry on
    HeatVehicle* hv = nullptr;
    const VehicleFire* carried = nullptr;
    if (o)
        for (HeatVehicle& h : _heatVeh)
            if (!h.consumed && h.obj.GetLink() == o)
            {
                hv = &h;
                carried = _heatShadow.VehicleFireOf(h.recv);
                break;
            }
    if (carried && !VehicleDamaged(*carried))
        carried = nullptr;
    // a tanker's load by its tank's breach (the owner: by hole size)
    if (cfg.cls == WreckClass::Tanker)
    {
        const auto th = o ? _tankHoles.find(o) : _tankHoles.end();
        const bool holed = th != _tankHoles.end();
        if (holeMm > 0.0f)
        {
            fs.breach = TankBreach::Holes;
            fs.holeM = holeMm * 1e-3f;
        }
        else if (holeMm < 0.0f)
            fs.breach = TankBreach::Rupture;
        else if (!o)
            fs.breach = TankBreach::Holes; // a test tanker: its fragment holes drawn
        else if (holed && (fireMade || quiet))
        {
            // fragments holed it and it leaked (and caught, or the fire came)
            fs.breach = TankBreach::Holes;
            fs.leakedS = static_cast<float>(std::max(Glob.time.toFloat() - th->second.holedAt, 0.0));
        }
        else if (fireMade)
            fs.breach = TankBreach::Vent; // shut, heated by its own truck's fire
        else
            fs.breach = TankBreach::Rupture; // killed outright: ripped open
        if (fs.breach == TankBreach::Holes && holed && th->second.holes > 1 && fs.holeM <= 0.0f)
        {
            const std::uint32_t hs = PointSeed(w.x, w.z);
            fs.holeM = EquivalentHoleDiameterM(
                FragmentHoleDiameterM(HeatHash01(hs, 11u, 0x7A11u), HeatHash01(hs, 12u, 0x7A11u)), th->second.holes);
        }
    }
    const std::uint32_t seed = PointSeed(w.x, w.z);
    w.fuel = BuildWreckFuel(fs, seed, carried);
    w.inv = true;
    if (hv)
    {
        hv->consumed = true;
        hv->gone = true;
        _heatShadow.SetVehicleGone(hv->recv);
    }
    if (o)
    {
        _fireWrecked.erase(o);
        _tankHoles.erase(o);
    }
    if (cfg.cls == WreckClass::Tanker && w.fuel.breach != TankBreach::None)
    {
        // its spill's layout and its pool's draw from its load now
        const float a0 = WreckLoadPoolStartM2(w.fuel);
        w.tl.poolAreaM2 = std::max(a0, 1.0f);
        w.tl.poolSec = std::max(WreckLoadBurnS(w.fuel), 60.0f);
        w.tl.poolFlameM = ThomasPoolFlameM(std::sqrt(4.0f * w.tl.poolAreaM2 / 3.14159265f));
    }
    int parts = 0;
    for (int j = 0; j < kVehicleParts; ++j)
        if (w.fuel.v.parts[j].present && (w.fuel.v.parts[j].burning || w.fuel.v.parts[j].burnt))
            parts |= 1 << j;
    LOG_INFO(Script,
             "UDFIRE;event=wreckinv;id={};cls={};killed={};carried={};quiet={};fuel={:.0f};load={:.0f};breach={};"
             "hole={:.1f}mm;leaked={:.0f};loadBurn={:.0f};pool0={:.1f};spill={:.1f};parts={};solid={:.0f}MJ",
             w.id, WreckClassName(cfg.cls), fs.killed ? 1 : 0, carried ? 1 : 0, quiet ? 1 : 0, fuelL, fs.loadL,
             TankBreachName(w.fuel.breach), w.fuel.holeM * 1000.0f, fs.leakedS, WreckLoadBurnS(w.fuel),
             WreckLoadPoolStartM2(w.fuel), w.fuel.spillM2, parts, w.fuel.solid0MJ);
}

bool FireWorld::WreckQuietOf(const Object* o) const
{
    if (!_heat || !o)
        return false;
    if (_fireWrecked.count(o))
        return true;
    const auto th = _tankHoles.find(o);
    if (th == _tankHoles.end() || th->second.catchAt < 0.0)
        return false;
    const double now = Glob.time.toFloat();
    return now >= th->second.catchAt - 1.0 && now <= th->second.catchAt + kLeakCatchSlackSec;
}

void FireWorld::NoteTankHole(const Object* o, int outcome, float delaySec)
{
    if (!_heat || !o || outcome <= 0)
        return;
    TankHole& h = _tankHoles[o];
    const double now = Glob.time.toFloat();
    if (h.holedAt < 0.0)
        h.holedAt = now;
    h.holes++;
    if (delaySec >= 0.0f)
        h.catchAt = h.catchAt < 0.0 ? now + delaySec : std::min(h.catchAt, now + static_cast<double>(delaySec));
    // (faults fix05) a holed tank is logged whether or not it catches (a
    // truck that survives the round only showed its fuel level falling)
    const WreckRead rd = ReadWreck(o);
    const Vector3 p = o->Position();
    LOG_INFO(Script, "UDFIRE;event=tankhole;cls={};holes={};out={};catchIn={:.0f};holedAt={:.1f};x={:.1f};z={:.1f}",
             rd.ok ? WreckClassName(rd.cfg.cls) : "?", h.holes,
             outcome == 1   ? "leak"
             : outcome == 2 ? "now"
                            : "later",
             h.catchAt >= 0.0 ? h.catchAt - now : -1.0, h.holedAt, p.X(), p.Z());
}

std::uint64_t FireWorld::AddTestWreck(float x, float z, WreckClass cls, float dirRad, bool fuel, int ammo, float ballR,
                                      float firstJetSec, float holeMm)
{
    if (!GLandscape || Replica())
        return 0;
    Ensure();
    Wreck w;
    w.id = ++_objectIds;
    w.born = _clock;
    w.x = x;
    w.z = z;
    w.groundY = GLandscape->SurfaceY(x, z);
    w.ux = std::sin(dirRad);
    w.uz = std::cos(dirRad);
    switch (cls)
    {
        case WreckClass::Truck:
        case WreckClass::Tanker:
            w.halfL = 3.6f;
            w.halfW = 1.25f;
            w.heightM = 3.0f;
            break;
        case WreckClass::Armour:
            w.halfL = 3.4f;
            w.halfW = 1.6f;
            w.heightM = 2.3f;
            break;
        default:
            w.halfL = 2.1f;
            w.halfW = 0.9f;
            w.heightM = 1.6f;
            break;
    }
    w.diamM = std::sqrt(16.0f * w.halfL * w.halfW / 3.14159265f);
    WreckConfig cfg;
    cfg.cls = cls;
    cfg.fuelBurning = fuel || cls == WreckClass::Tanker;
    cfg.ammo = ammo > 0;
    if (BlastRealism())
    {
        // (ex) 1 a tank's gun and machine guns, 2 small arms alone (an
        // M113's), 3 an ammunition load (a truck's)
        cfg.keyed = true;
        cfg.propellant = ammo == 1;
        cfg.smallArms = ammo == 1 || ammo == 2;
        cfg.ammoCargo = ammo == 3;
    }
    cfg.fuelCargoL = cls == WreckClass::Tanker ? 5000.0f : 0.0f;
    const std::uint32_t seed = PointSeed(x, z) ^ static_cast<std::uint32_t>(w.id * 2654435761ULL);
    w.rng = ObjRand(seed ^ 0x7f4a7c15U);
    w.tl = WreckTimelineOf(cfg, seed);
    if (firstJetSec >= 0.0f && w.tl.jets > 0)
    {
        // (a test aid for filming: the jets' schedule moved so the first flares at firstJetSec)
        const float shift = firstJetSec - w.tl.jetAt[0];
        for (int i = 0; i < w.tl.jets; ++i)
            w.tl.jetAt[i] = std::max(w.tl.jetAt[i] + shift, 0.0f);
    }
    if (_heat)
    {
        // (step 13) its fuel by its class: a car's 45 l, a truck's 200, a
        // tanker's own 150 and its 5 m3 load, armour's 700 (none: 0)
        const float fuelL = !fuel                       ? 0.0f
                            : cls == WreckClass::Car    ? 45.0f
                            : cls == WreckClass::Armour ? 700.0f
                            : cls == WreckClass::Tanker ? 150.0f
                                                        : 200.0f;
        BuildWreckFuelFor(w, cfg, fuelL, cfg.fuelCargoL, nullptr, false, holeMm);
    }
    if (static_cast<int>(_wrecks.size()) >= kWrecksMax)
    {
        if (_heat)
            EvictWreck();
        else
            _wrecks.erase(_wrecks.begin());
    }
    _wrecks.push_back(w);
    Wreck& nw = _wrecks.back();
    if (ballR < 0.0f)
    {
        // its class's own fireball (WreckFireballKg; armour the stock's 150 kg at most)
        const float kg = WreckFireballKg(cls, lighting::kMaxFuelKg, nw.rng.U(), fuel ? 60.0f : 0.0f, cfg.fuelCargoL);
        const float maxKg = cls == WreckClass::Tanker ? kTankerBallMaxKg : lighting::kMaxFuelKg;
        const bool spray = BlastRealism() && cls != WreckClass::Tanker; // (ex) WreckFireballSpray
        ballR = kg >= lighting::kMinFuelKg
                    ? (spray ? lighting::SprayFireballFromFuel(kg, maxKg) : lighting::DeflagrationFromFuel(kg, maxKg))
                          .radius
                    : 0.0f;
    }
    LOG_INFO(Script,
             "UDFIRE;event=wreck;id={};cls={};test=1;ammo={};x={:.1f};z={:.1f};ball={:.1f};fuelFlame={:.1f}/{:.0f}s;"
             "body={:.1f}@{:.0f}s;flameEnd={:.0f};smokeEnd={:.0f};pool={:.0f}m2/{:.1f}m/{:.0f}s;jets={};blasts={};"
             "m1h={:.3f}",
             nw.id, WreckClassName(cls), nw.tl.ammo ? 1 : 0, x, z, ballR, nw.tl.fuelFlameM, nw.tl.fuelSec,
             nw.tl.bodyFlameM, nw.tl.bodyPeakSec, nw.tl.flameEndSec, nw.tl.smokeEndSec, nw.tl.poolAreaM2,
             nw.tl.poolFlameM, nw.tl.poolSec, nw.tl.jets, nw.tl.blasts, _grid ? FineM1hAt(x, z, true) : 0.0f);
    nw.ballR = ballR;
    WreckFireball(nw, ballR);
    if (!nw.inv || nw.fuel.breach == TankBreach::Holes || nw.fuel.breach == TankBreach::Rupture)
        WreckSpill(nw);
    return nw.id;
}

// (followups) At most this many wreck looks are kept (WreckLook).
constexpr std::size_t kWreckLooksMax = 256;

bool FireWorld::WreckLookOf(const Object* obj, float& charK, float& glow) const
{
    const auto it = _wreckLooks.find(obj);
    if (it == _wreckLooks.end() || it->second.obj.GetLink() != obj)
        return false;
    charK = it->second.charK;
    glow = it->second.glow;
    return true;
}

// (ex, #229 F7) A wreck's blast heard (an HE round, an ammunition load's
// round or cluster): the stock's engine hit bang (CfgDestroy EngineHit), louder
// and lower with its charge, at the speed of sound.
static void WreckBlastSound(Vector3Par pos, float kg)
{
    if (!GSoundScene)
        return;
    const ParamEntry& par = Pars >> "CfgDestroy" >> "EngineHit";
    SoundPars sp;
    GetValue(sp, par >> "sound");
    const float k = std::clamp(std::cbrt(std::max(kg, 0.1f) / 2.5f), 0.4f, 2.0f);
    IWave* s = GSoundScene->OpenAndPlayOnce(sp.name, pos, VZero, sp.vol * k, sp.freq * (1.15f - 0.15f * k));
    if (s)
    {
        GSoundScene->SimulateSpeedOfSound(s);
        GSoundScene->AddSound(s);
    }
}

void FireWorld::UpdateWrecks(float dt, float wx, float wz)
{
    // (blast2) the cook-off blasts of the last frame, done outside the wreck loop
    FlushCookOffBlasts();
    // (followups) a look whose vehicle is gone goes
    for (auto it = _wreckLooks.begin(); it != _wreckLooks.end();)
        it = it->second.obj.GetLink() != it->first ? _wreckLooks.erase(it) : std::next(it);
    if (_wrecks.empty() || !_grid)
        return;
    // (rain wets it: Simulate's moisture; dynamic moisture: each wreck's own place's)
    const bool dayEach = MoistureModel() && _md.Ready();
    const WreckDay dayAll = WreckDayOf(FineM1hAt(0.0f, 0.0f, true));
    for (std::size_t n = 0; n < _wrecks.size();)
    {
        Wreck& w = _wrecks[n];
        const WreckDay day = dayEach ? WreckDayOf(FineM1hAt(w.x, w.z, true)) : dayAll;
        float fadeK = 1.0f;
        if (w.hadObject)
        {
            Object* o = w.obj.GetLink();
            if (o && o->GetShape())
                WreckBox(w, o);
            else
            {
                w.gone += dt;
                fadeK = 1.0f - w.gone / kWreckGoneSec;
            }
        }
        w.age += static_cast<double>(dt) * _objTimeK;
        const float age = static_cast<float>(w.age);
        if (w.inv)
        {
            // (step 13) what it holds burns on its own clock, in fixed steps
            w.invAcc += static_cast<double>(dt) * _objTimeK;
            int steps = 0;
            for (; w.invAcc >= kWreckFuelStepSec && steps < kWreckFuelStepsMax; ++steps)
            {
                StepWreckFuel(w.fuel, kWreckFuelStepSec);
                w.invAcc -= kWreckFuelStepSec;
            }
            if (w.invAcc >= kWreckFuelStepSec)
            {
                StepWreckFuel(w.fuel,
                              static_cast<float>(std::min(w.invAcc, static_cast<double>(kWreckFuelBigStepSec))));
                w.invAcc = 0.0;
            }
            if (!w.flameOutLogged && w.fuel.flameEndT >= 0.0f)
            {
                w.flameOutLogged = true;
                LOG_INFO(
                    Script,
                    "UDFIRE;event=wreckflameout;id={};cls={};t={:.0f};breach={};load={:.2f}/{:.2f};poolPeak={:.1f};"
                    "solid={:.0f}MJ",
                    w.id, WreckClassName(w.tl.cls), w.fuel.flameEndT, TankBreachName(w.fuel.breach), w.fuel.loadM3,
                    w.fuel.load0M3, w.fuel.poolPeakM2, w.fuel.solid0MJ);
            }
        }
        const WreckState s = WreckStateNow(w);
        // (followups) its look for the renderer: its char and its shell's
        // glow while it burns; once its fire is over its char stays
        if (Object* o = w.hadObject ? w.obj.GetLink() : nullptr)
        {
            const bool over = s.done || fadeK <= 0.0f;
            if (!over && _wreckLooks.size() >= kWreckLooksMax && _wreckLooks.find(o) == _wreckLooks.end())
                for (auto it = _wreckLooks.begin(); it != _wreckLooks.end(); ++it)
                    if (it->second.glow <= 0.0f)
                    {
                        _wreckLooks.erase(it);
                        break;
                    }
            if (over || _wreckLooks.size() < kWreckLooksMax || _wreckLooks.count(o))
            {
                WreckLook& look = _wreckLooks[o];
                look.obj = o;
                look.charK = w.inv ? std::max(look.charK, s.charK) : s.charK; // (the fire's scorch kept)
                look.glow = over ? 0.0f : s.shellGlow * std::max(fadeK, 0.0f);
            }
        }
        if (s.done || fadeK <= 0.0f)
        {
            LOG_INFO(Script, "UDFIRE;event=wreckdone;id={};cls={};age={:.0f};lit={}/{}/{}/{}/{}/{}/{};first={:.1f}",
                     w.id, WreckClassName(w.tl.cls), age, w.lit[0], w.lit[1], w.lit[2], w.lit[3], w.lit[4], w.lit[5],
                     w.lit[6], w.firstLitAge);
            _wrecks.erase(_wrecks.begin() + static_cast<std::ptrdiff_t>(n));
            continue;
        }
        const bool high = w.aboveM > 3.0f; // (an aircraft's still falling: nothing under it lights)
        // its body
        ObjectFire body = WreckBodyOf(w);
        WreckBodyFire(w.tl, s, day, body);
        body.flameM *= fadeK;
        body.heat *= fadeK;
        body.heatMW *= fadeK;
        body.smoke *= fadeK;
        body.glow *= fadeK;
        body.emberRate *= _objTimeK;
        body.emberDelaySec /= _objTimeK;
        if (body.heatMeanSec > 0.0f)
            body.heatMeanSec /= _objTimeK;
        if (high || fadeK < 1.0f)
            body.heatMeanSec = body.emberRate = 0.0f;
        body.flameRefM = std::max({w.tl.fuelFlameM, w.tl.bodyFlameM, 0.3f});
        body.sparkRate = kWreckSparksPerM * body.flameM * body.heat * (s.emberFuel ? 0.5f : 1.0f) * w.tl.emberK;
        if (body.flameM > 0.01f || body.smoke > 0.01f || body.glow > 0.01f)
            _objectFires.push_back(body);
        // its pool
        if (s.poolAreaM2 > 0.0f)
        {
            ObjectFire pool = WreckBodyOf(w);
            pool.id = (w.id << 3) | 1U;
            pool.y = w.groundY + 0.03f;
            WreckPoolFire(w.tl, s, day, w.halfL, w.halfW, pool);
            pool.flameM *= fadeK;
            pool.heat *= fadeK;
            pool.heatMW *= fadeK;
            pool.smoke *= fadeK;
            pool.absorb = kWreckAbsorb;
            pool.soot = 1.0f;
            pool.tempK = kWreckTempK;
            if (pool.heatMeanSec > 0.0f)
                pool.heatMeanSec /= _objTimeK;
            if (high || fadeK < 1.0f)
                pool.heatMeanSec = 0.0f;
            pool.sparkRate = 0.0f; // (burning fuel makes soot, not embers)
            pool.flameRefM = std::max(w.tl.poolFlameM, 0.3f);
            if (w.spilled)
            {
                // (tanker fix) where its spill lies, its flames' base dragged
                // downwind, its heat reaching on under its lying flames
                const float wind10 = std::sqrt(wx * wx + wz * wz);
                const float wdx = wind10 > 0.2f ? wx / wind10 : 0.0f, wdz = wind10 > 0.2f ? wz / wind10 : 0.0f;
                const float D = 2.0f * std::sqrt(pool.halfL * pool.halfW);
                const float drag = PoolDragM(wind10, D);
                pool.x = w.spill.poolX + wdx * drag;
                pool.z = w.spill.poolZ + wdz * drag;
                pool.ux = w.spill.poolUx;
                pool.uz = w.spill.poolUz;
                pool.heatLeanM = PoolHeatLeanM(pool.flameM, wind10, D);
                pool.emberRate *= _objTimeK;
                pool.emberDelaySec /= _objTimeK;
                if (high || fadeK < 1.0f)
                    pool.emberRate = 0.0f;
            }
            if (pool.flameM > 0.01f)
                _objectFires.push_back(pool);
        }
        // (tanker fix) its spill's burning runs: strips of flame on the
        // ground, their grass lit by its spill's own places (no heat of theirs)
        for (int k = 0; w.spilled && k < w.spill.runs; ++k)
        {
            const SpillRunState rs = SpillRunAt(w.tl, w.spill.run[k], age);
            if (rs.flameM <= 0.01f)
                continue;
            ObjectFire run = WreckBodyOf(w);
            run.id = (w.id << 3) | static_cast<std::uint64_t>(5 + k);
            run.shape = ObjectFireShape::Pool;
            run.x = rs.cx;
            run.z = rs.cz;
            run.groundY = GLandscape ? GLandscape->SurfaceY(rs.cx, rs.cz) : w.groundY;
            run.y = run.groundY + 0.03f;
            run.ux = w.spill.run[k].dx;
            run.uz = w.spill.run[k].dz;
            run.halfL = rs.halfL;
            run.halfW = rs.halfW;
            run.flameM = rs.flameM * fadeK;
            run.flameRefM = std::max(kRunFlameShare * ThomasPoolFlameM(w.spill.run[k].widthM), 0.3f);
            run.heat = 0.9f * fadeK;
            run.heatMW = 0.001f * kPoolKwPerM2 * 4.0f * rs.halfL * rs.halfW * 0.785f * fadeK;
            run.smoke = run.heatMW * kWreckSmokePool;
            run.black = 1.0f;
            run.convergeK = kRunConvergeK;
            run.heatMeanSec = 0.0f;
            run.emberRate = 0.0f;
            run.sparkRate = 0.0f;
            run.hurtM = 0.3f;
            _objectFires.push_back(run);
        }
        // a propellant jet from a hatch (on its top, toward its front)
        if (s.jetM > 0.01f)
        {
            ObjectFire jet;
            jet.id = (w.id << 3) | 2U;
            jet.owner = kObjectOwnerWreck;
            jet.shape = ObjectFireShape::Jet;
            const float off = (s.jet % 2 == 0 ? 0.25f : -0.2f) * w.halfL;
            jet.x = w.x + w.ux * off;
            jet.z = w.z + w.uz * off;
            jet.groundY = w.groundY;
            jet.y = w.groundY + w.aboveM + w.heightM;
            const float lx = 0.12f * (w.rng.U() - 0.5f), lz = 0.12f * (w.rng.U() - 0.5f);
            const float jl = std::sqrt(lx * lx + 1.0f + lz * lz);
            jet.jetX = lx / jl;
            jet.jetY = 1.0f / jl;
            jet.jetZ = lz / jl;
            jet.flameM = s.jetM * fadeK;
            jet.flameRefM = w.tl.jetM[std::clamp(s.jet, 0, kWreckJetsMax - 1)];
            jet.heat = 1.0f;
            jet.heatMW = kWreckJetMW;
            jet.smoke = 0.3f * kWreckJetMW;
            jet.black = 0.5f;
            jet.absorb = 2.5f;
            jet.soot = 0.15f;
            jet.tempK = kWreckJetTempK;
            jet.sparkRate = kWreckJetSparks;
            jet.hurtM = 1.0f;
            _objectFires.push_back(jet);
        }
        // its fuel fireball, through the flame pass
        {
            const BallState b = FireballAt(w.ballR, static_cast<float>(_clock - w.born));
            if (b.on)
            {
                ObjectFire ball;
                ball.id = (w.id << 3) | 4U;
                ball.owner = kObjectOwnerWreck;
                ball.shape = ObjectFireShape::Ball;
                ball.x = w.x;
                ball.z = w.z;
                ball.groundY = w.groundY;
                ball.y = w.groundY + w.aboveM + b.riseM;
                ball.halfL = ball.halfW = b.radiusM;
                ball.flameM = b.radiusM;
                ball.flameRefM = w.ballR;
                ball.heat = b.heat;
                ball.absorb = kWreckAbsorb;
                ball.soot = b.soot;
                ball.tempK = kWreckBallTempK;
                _objectFires.push_back(ball);
            }
        }
        // a high-explosive blast: its fragments, and a flash
        if (w.blastsDone < w.tl.blasts && age >= w.tl.blastAt[w.blastsDone])
        {
            // (ex) an ammunition load's small rounds throw no burning pieces
            const float kg = w.tl.blastKg[w.blastsDone];
            if (!high && (!w.tl.ammoLoad || kg >= kAmmoFragKg))
                WreckBlastDraws(day, w.x, w.z, w.rng,
                                [&](float x, float z, float chance, float delay, ObjectIgniteKind kind)
                                { return ObjectLight(x, z, chance, delay, kind, w.id << 3); });
            w.flashUntil = _clock + kWreckFlashSec;
            if (BlastRealism())
                WreckBlastSound(Vector3(w.x, w.groundY + w.aboveM + 0.6f * w.heightM, w.z), kg);
            // (blast2) its blast hurts what stands round it: an ammunition load's
            // rounds throw half a fired round's fragments, armour's HE rounds
            // going off inside its hull a fifth
            QueueCookOffBlast(w.obj.GetLink(), Vector3(w.x, w.groundY + w.aboveM + 0.6f * w.heightM, w.z), kg,
                              w.tl.ammoLoad ? kCookOffFragShare : kArmourCookOffFragShare);
            LOG_INFO(Script, "UDFIRE;event=wreckblast;id={};age={:.0f};kg={:.1f}", w.id, age, kg);
            w.blastsDone++;
        }
        // (ex) its rounds cooking off: a crackle of pops
        if (const float rate = WreckCrackleRate(w.tl, age); rate > 0.0f && fadeK > 0.0f)
        {
            w.crackleCredit = std::min(w.crackleCredit + rate * dt * _objTimeK, 6.0f);
            if (w.crackleCredit >= 1.0f && GLOB_SCENE && GLOB_SCENE->GetCamera())
            {
                const Vector3 at(w.x, w.groundY + w.aboveM + 0.7f * w.heightM, w.z);
                const Vector3 cam = GLOB_SCENE->GetCamera()->Position();
                for (; w.crackleCredit >= 1.0f; w.crackleCredit -= 1.0f)
                    _sound.Round(at, cam);
            }
        }
        if (w.flashUntil > _clock)
        {
            const float k = static_cast<float>((w.flashUntil - _clock) / kWreckFlashSec);
            ObjectFire fl;
            fl.id = (w.id << 3) | 3U;
            fl.owner = kObjectOwnerWreck;
            fl.shape = ObjectFireShape::Jet;
            fl.x = w.x;
            fl.z = w.z;
            fl.groundY = w.groundY;
            fl.y = w.groundY + w.aboveM + 0.6f * w.heightM;
            fl.flameM = kWreckFlashM * std::sqrt(k);
            fl.flameRefM = kWreckFlashM;
            fl.heat = 1.0f;
            fl.heatMW = 4.0f * kWreckJetMW;
            fl.smoke = kWreckJetMW;
            fl.black = 0.7f;
            fl.absorb = 3.0f;
            fl.soot = 0.4f;
            fl.tempK = kWreckJetTempK;
            fl.sparkRate = 4.0f * kWreckJetSparks * k;
            _objectFires.push_back(fl);
        }
        ++n;
    }
}

std::string FireWorld::WrecksLine() const
{
    std::string out;
    char b[400];
    for (const Wreck& w : _wrecks)
    {
        const float age = static_cast<float>(w.age);
        const WreckState s = WreckStateNow(w);
        std::snprintf(b, sizeof(b),
                      "%s%llu,%s,age=%.1f,x=%.1f,z=%.1f,flame=%.2f,mw=%.2f,pool=%.1f/%.0f,smoke=%.1f,black=%.2f,"
                      "ember=%.4f,jet=%.1f,glow=%.2f,lit=%d/%d/%d/%d/%d/%d/%d,first=%.1f,char=%.2f,shell=%.2f",
                      out.empty() ? "" : ";", static_cast<unsigned long long>(w.id), WreckClassName(w.tl.cls), age, w.x,
                      w.z, s.bodyFlameM, s.bodyMW + s.poolMW, s.poolFlameM, s.poolAreaM2, s.smoke, s.black, s.emberRate,
                      s.jetM, s.glow, w.lit[0], w.lit[1], w.lit[2], w.lit[3], w.lit[4], w.lit[5], w.lit[6],
                      w.firstLitAge, s.charK, s.shellGlow);
        out += b;
        if (w.inv)
        {
            // (step 13) what it holds: its heat now (kW), its load left and its pool, its flames' end
            std::snprintf(b, sizeof(b), ",kw=%.0f,load=%.3f,poolm2=%.1f,breach=%s,flameEnd=%.0f", WreckFuelKw(w.fuel),
                          w.fuel.loadM3, w.fuel.poolM2, TankBreachName(w.fuel.breach), w.fuel.flameEndT);
            out += b;
        }
    }
    return out;
}

// ---- (physics plan, Phase 0 step 4) the heat field in shadow mode (FireHeatWorld.hpp) ----
void FireWorld::HeatShadowReset()
{
    _heatShadow.Clear();
    _heatNextT = kHeatStepSec;
    _heatLastSim = -1.0;
    _heatIdle = 0.0;
    _heatBldSeen = _heatPfSeen = 0;
    // (b911) a building burning as its House falls back to its drawn timeline
    // (its House is gone with the shadow)
    for (Building& b : _bld)
        if (b.physics)
        {
            b.physics = false;
            b.tl = b.tl0;
        }
    _heatBldObj.clear();
    _heatBldFlame.clear();
    _heatPfObj.clear();
    _heatVeh.clear();
    _heatVehByObj.clear();
    _heatPts.clear();
    _heatGround.clear();
    // (route) the step in parts, the brands and grass rings
    _heatSnap.clear();
    _heatSnapNext = 0;
    _heatPhase = 0;
    _heatBrands.clear();
    _heatGroundLit.clear();
    _heatGroundObj.clear();
    // (people) the hot ground and the ledgers start again (burns done stay on the men)
    _hot.Clear();
    s_hotMask = nullptr;
    _people.clear();
    _fireFled.clear();
    _groupFledUntil.clear();
    _groupFledCmd.clear();
    _sumPts.clear();
    _sumNext = 0;
    _panic.clear();
    _stratSeen.clear();
    s_cookZones.clear();
    _cookLogged = 0;
}

void FireWorld::HeatShadowFrame(float dt)
{
    if (!_grid)
        return;
    const auto t0 = Clock::now();
    const double grid = _grid->GetStats().simTime;
    if (_heatLastSim >= 0.0 && grid + 1e-6 < _heatLastSim - _heatIdle)
        HeatShadowReset(); // (the grid started again)
    // (step 13) while the grid stands still its clock does not move: the
    // heat clock runs on by the frame, so a lone burning wreck or vehicle is
    // stepped and heats what stands round it
    if (!_grid->Ticking() && dt > 0.0f) // (step 14: a holdover keeps the grid's clock running)
        _heatIdle += static_cast<double>(dt);
    const double sim = grid + _heatIdle;
    // (switched on late: from the step now, never a backlog)
    if (sim - _heatNextT > kHeatStepsPerFrameMax * kHeatStepSec)
        _heatNextT = kHeatStepSec * std::floor(sim / kHeatStepSec);
    if (_heatNextT < kHeatStepSec)
        _heatNextT = kHeatStepSec;
    int n = 0;
    while (_heatNextT <= sim + 1e-6 && n < kHeatStepsPerFrameMax &&
           (n == 0 || MsSince(t0) < kHeatFrameBudgetMs)) // (b911) at most about 1 ms a frame past its first step
    {
        // (route) a step still in parts ends before the next is captured (a
        // slow frame, a lapse: at 1x a step has some 30 frames to run in)
        if (_heatPhase)
            HeatShadowWork(t0, 1e30);
        HeatShadowRun(_heatNextT);
        _heatNextT += kHeatStepSec;
        ++n;
    }
    // (route) the step's parts within the frame's budget (a part starts only
    // while kHeatPartStartMs is left of it: a part takes up to about 0.3 ms)
    if (_heatPhase)
        HeatShadowWork(t0, kHeatFrameBudgetMs - kHeatPartStartMs);
    _heatLastSim = sim;
    const double ms = MsSince(t0);
    _heatMsSum += ms;
    _heatMsRun += ms;
    _heatMsMax = std::max(_heatMsMax, ms);
    _heatFrames++;
    _heatFramesRun++;
    if (_clock - _heatCostAt >= 10.0)
    {
        _heatCostAt = _clock;
        const HeatShadowStats& hs = _heatShadow.Stats();
        LOG_INFO(Script,
                 "UDFIRE;event=heatcost;simt={:.1f};frames={};msavg={:.4f};msmax={:.3f};runavg={:.4f};src={};"
                 "tiles={};objects={};awake={};samples={};deferred={};build={:.3f};sample={:.3f};bwould={};"
                 "btoday={};bpassed={};vwould={};vwreck={};pwould={};pscorch={};ptoday={}",
                 sim, _heatFrames, _heatFrames ? _heatMsSum / static_cast<double>(_heatFrames) : 0.0, _heatMsMax,
                 _heatFramesRun ? _heatMsRun / static_cast<double>(_heatFramesRun) : 0.0, hs.sources, hs.tiles,
                 hs.objects, hs.awake, hs.samples, hs.deferred, hs.msBuild, hs.msSample, hs.bWould, hs.bToday,
                 hs.bPassed, hs.vWould, hs.vWreck, hs.pWould, hs.pScorch, hs.pToday);
        _heatMsSum = _heatMsMax = 0.0;
        _heatFrames = 0;
    }
}

void FireWorld::HeatShadowRun(double simT)
{
    // The wind at the step (the grid's: the base wind turned by its wander
    // at that sim time), the fire's clock at it (the logs' times, as today's
    // passes), the moisture the grid burns at.
    // (step 13) simT is the heat clock: the grid's own time plus what ran
    // while the grid stood still; the cells are read on the grid's
    // (route) This captures the step (its cells' flames at its own time, the
    // flares, the object fires, the receptors to register); the rest runs in
    // parts (HeatShadowWork).
    const double gridT = simT - _heatIdle;
    float bx = 0.0f, bz = 0.0f;
    BaseWind(bx, bz);
    const float turn = _grid->WanderRad(gridT);
    const float c = std::cos(turn), sn = std::sin(turn);
    const float wx = bx * c - bz * sn, wz = bx * sn + bz * c;
    const float wind10 = std::sqrt(wx * wx + wz * wz);
    const double display = _grid->DisplayTime();
    const double clockAt = _clock - (display - gridT);
    const Params& gp = _grid->GetParams();
    _heatShadow.Begin(static_cast<std::uint32_t>(std::lround(simT / kHeatStepSec)), s_bldRunSeed, simT, clockAt, wx, wz,
                      gp.moisture.m1h, gp.moisture.mLive);
    _heatJobT = simT;
    _heatWind10 = wind10;
    _heatWx = wx;
    _heatWz = wz;
    const float cellM = gp.cellM;
    HeatSource src;
    // The flaming cells (the grid's list after its last step), each read at
    // the step's own time: a flame panel, a torching crown (their sources in
    // HeatShadowWork).
    _heatSnap.clear();
    _heatSnapNext = 0;
    for (const BurningView& v : _views)
    {
        const std::int32_t i = static_cast<std::int32_t>(std::floor(v.x / cellM));
        const std::int32_t j = static_cast<std::int32_t>(std::floor(v.z / cellM));
        const Cell* cell = _grid->CellAtIndex(i, j);
        if (!cell || cell->model == 0)
            continue;
        HeatCellSnap k;
        k.f = CellFlameAt(*cell, gridT, gp.stepSec);
        k.torch = cell->torching && cell->treeH > 0.0f;
        if (!k.f.on && !k.torch)
            continue;
        k.i = i;
        k.j = j;
        k.x = v.x;
        k.z = v.z;
        k.y = cell->heightM;
        k.residenceSec = _grid->Surface(cell->model).residenceSec;
        k.midflame = (cell->sheltered ? 0.15f : Model(cell->model).waf) * wind10;
        k.builtSides = cell->builtSides;
        if (k.torch)
        {
            k.tx = v.x + cell->treeOX;
            k.tz = v.z + cell->treeOZ;
            k.treeH = cell->treeH;
            k.torchM = cell->olive ? v.torchM
                                   : v.torchMaxM * TorchEnvelopeOver(v.torchAge + static_cast<float>(gridT - display),
                                                                     v.torchSec > 0.0f ? v.torchSec : kTorchSec);
        }
        _heatSnap.push_back(k);
    }
    // The flaring shrubs (their flares on the fire's clock).
    for (const Flare& fl : _flares)
        if (fl.strength > 0.0f && ShrubSource(HeatShrubId(fl.p.x, fl.p.z), fl.p.x, fl.p.y, fl.p.z, fl.p.r, fl.flameM,
                                              fl.midflame, wx, wz, src))
            _heatShadow.AddSource(src);
    // The object fires (their owners' own clocks): wrecks, the tanker's pool,
    // the buildings' windows, roofs and bodies.
    for (const ObjectFire& of : _objectFires)
    {
        const float d = 2.0f * std::sqrt(std::max(of.halfL * of.halfW, 0.04f));
        const float tilt = of.poolTilt ? PoolFlameTiltRad(wind10, d) : ObjectFlameTilt(wind10, of.flameM);
        if (ObjectFireSource(of, tilt, wx, wz, src))
            _heatShadow.AddSource(src);
    }
    // (route) the receptors to sample this step, as they stand now
    HeatShadowReceptors();
    HeatGroundRings();
    _heatPhase = 1;
}

bool FireWorld::HeatShadowWork(Clock::time_point t0, double budgetMs)
{
    constexpr std::size_t kPanelChunk = 128, kObjectChunk = 12;
    HeatSource src;
    while (_heatPhase != 0 && MsSince(t0) < budgetMs)
    {
        if (_heatPhase == 1)
        {
            // the flame panels and torching crowns, a chunk at a time
            const float cellM = _grid->GetParams().cellM;
            const std::size_t end = std::min(_heatSnap.size(), _heatSnapNext + kPanelChunk);
            for (; _heatSnapNext < end; ++_heatSnapNext)
            {
                const HeatCellSnap& k = _heatSnap[_heatSnapNext];
                if (CellPanelSource(HeatCellId(k.i, k.j), k.x, k.z, k.y, cellM, k.f, k.residenceSec, k.midflame,
                                    _heatWx, _heatWz, k.builtSides, src))
                    _heatShadow.AddSource(src);
                if (k.torch && TorchSource(HeatCellId(k.i, k.j) | kHeatIdTorch, k.tx, k.tz, k.y, k.treeH, k.torchM,
                                           _heatWind10, _heatWx, _heatWz, src))
                {
                    // (route) its brands are the grid's, landing as events
                    // (FireGrid::Torches, the brand hook): none as a flux
                    src.emberRate = 0.0f;
                    _heatShadow.AddSource(src);
                }
            }
            if (_heatSnapNext >= _heatSnap.size())
                _heatPhase = 2;
        }
        else if (_heatPhase == 2)
        {
            _heatShadow.Build();
            // (people) the hot ground from this step's sources
            HotMaskBuild();
            _heatShadow.StepBegin();
            _heatPhase = 3;
        }
        else if (_heatPhase == 3)
        {
            if (_heatShadow.StepSome(kObjectChunk))
                _heatPhase = _sumNext < _sumPts.size() ? 5 : 4;
        }
        else if (_heatPhase == 5)
        {
            // (flee2) the summed field's danger round the men, in parts
            if (HeatSumWork(t0, budgetMs))
                _heatPhase = 4;
        }
        else
        {
            HeatShadowFinish();
            _heatPhase = 0;
        }
    }
    return _heatPhase == 0;
}

void FireWorld::HeatShadowFinish()
{
    HeatVehicleStep();
    // (b911) the buildings the heat lit catch now
    HeatCatchPoll();
    // (people) the people's burns from this step's field
    HeatPeopleStep();
    // (route) the brands and debris of this step, the grass ledgers lit
    HeatRouteBrands();
    // (step 14) the plants' scorch and flares from their ledgers (their
    // samples final, this step's brands landed)
    HeatPlantStep();
    if (_heatOverlay)
    {
        _heatPts.clear();
        _heatShadow.OverlayPoints(_heatPts);
        // the ground probes: a 17 x 17 lattice 3 m apart, 0.6 m up
        _heatGround.clear();
        float ox = _heatOverlayX, oz = _heatOverlayZ;
        if (!_heatOverlayCentre && GLOB_SCENE && GLOB_SCENE->GetCamera())
        {
            const Vector3 p = GLOB_SCENE->GetCamera()->Position(), dir = GLOB_SCENE->GetCamera()->Direction();
            const float l = std::max(std::sqrt(dir.X() * dir.X() + dir.Z() * dir.Z()), 1e-3f);
            ox = p.X() + 30.0f * dir.X() / l;
            oz = p.Z() + 30.0f * dir.Z() / l;
        }
        if (GLandscape)
            for (int b = -8; b <= 8; ++b)
                for (int a = -8; a <= 8; ++a)
                {
                    HeatOverlayPoint q;
                    q.x = ox + 3.0f * static_cast<float>(a);
                    q.z = oz + 3.0f * static_cast<float>(b);
                    q.y = GLandscape->SurfaceY(q.x, q.z) + 0.6f;
                    q.q = _heatShadow.ProbeKwM2(q.x, q.y, q.z, 0.5f);
                    q.sizeM = 0.2f;
                    _heatGround.push_back(q);
                }
    }
}

bool FireWorld::HeatBrandLand(float x, float z, double t)
{
    if (!_grid)
        return false;
    // A building under it (its square scanned on first sight, so a brand far
    // ahead of the front finds a house the fire has not met yet).
    int idx = BuildingAt(x, z, 0.5f);
    if (idx < 0 && GLandscape)
    {
        const int gx = static_cast<int>(std::floor(x * InvLandGrid)),
                  gz = static_cast<int>(std::floor(z * InvLandGrid));
        const std::uint64_t key =
            (static_cast<std::uint64_t>(static_cast<std::uint32_t>(gx)) << 32) | static_cast<std::uint32_t>(gz);
        if (_heatScanned.insert(key).second)
        {
            for (int cz = gz - 1; cz <= gz + 1; ++cz)
                for (int cx = gx - 1; cx <= gx + 1; ++cx)
                {
                    if (!InRange(cz, cx))
                        continue;
                    const ObjectList& list = GLandscape->GetObjects(cz, cx);
                    for (int i = 0; i < list.Size(); ++i)
                    {
                        Object* obj = list[i];
                        if (!obj || !obj->GetShape())
                            continue;
                        const MapType mt = obj->GetShape()->GetMapType();
                        if (mt == MapHouse || mt == MapBuilding || mt == MapChurch || mt == MapChapel ||
                            mt == MapBunker || mt == MapFortress || mt == MapFuelstation || mt == MapHospital)
                            RegisterBuilding(obj, obj->GetShape(), mt);
                    }
                }
            idx = BuildingAt(x, z, 0.5f);
        }
    }
    if (idx >= 0)
    {
        HeatRegisterBuildings();
        const int recv =
            static_cast<std::size_t>(idx) < _heatBldObj.size() ? _heatBldObj[static_cast<std::size_t>(idx)] : -1;
        if (recv >= 0)
        {
            _heatShadow.LandOn(recv, t);
            _heatBrandsLand++;
            return true;
        }
        return false;
    }
    // A parked vehicle under it.
    for (const HeatVehicle& hv : _heatVeh)
    {
        if (hv.gone || hv.recv < 0)
            continue;
        const float dx = x - hv.x, dz = z - hv.z;
        const float a = dx * hv.ux + dz * hv.uz, cc = -dx * hv.uz + dz * hv.ux;
        if (std::fabs(a) <= hv.halfL && std::fabs(cc) <= hv.halfW)
        {
            _heatShadow.LandOn(hv.recv, t);
            _heatBrandsLand++;
            return true;
        }
    }
    // A bush near the front (its crown).
    const float cellM = _grid->GetParams().cellM;
    const int ci = static_cast<int>(std::floor(x / cellM)), cj = static_cast<int>(std::floor(z / cellM));
    const auto it = _pfCells.find((static_cast<std::uint64_t>(static_cast<std::uint32_t>(ci)) << 32) |
                                  static_cast<std::uint32_t>(cj));
    if (it != _pfCells.end())
        for (const int k : it->second)
        {
            if (k < 0 || static_cast<std::size_t>(k) >= _heatPfObj.size() ||
                _heatPfObj[static_cast<std::size_t>(k)] < 0)
                continue;
            const Plant& pl = _pf[static_cast<std::size_t>(k)].p;
            if ((x - pl.x) * (x - pl.x) + (z - pl.z) * (z - pl.z) <= pl.r * pl.r)
            {
                _heatShadow.LandOn(_heatPfObj[static_cast<std::size_t>(k)], t);
                _heatBrandsLand++;
                return true;
            }
        }
    return false;
}

void FireWorld::HeatRouteBrands()
{
    _heatBrands.clear();
    _heatShadow.Brands(_heatBrands);
    for (const BrandDrop& b : _heatBrands)
    {
        if (b.kind == BrandKind::Glowing)
        {
            if (HeatBrandLand(b.x, b.z, b.t))
                continue;
            // onto the grass: a glowing brand's chance, less what its flight took
            _grid->QueueSpot(b.x, b.z, b.t - _heatIdle, b.u, FireGrid::SpotChance::Glowing,
                             std::exp(-b.d / kBrandFlightDecayM));
            _heatBrandsGrass++;
        }
        else
        {
            _grid->QueueSpot(b.x, b.z, b.t - _heatIdle, b.u, FireGrid::SpotChance::Flaming, 1.0f);
            _heatDebrisGrass++;
        }
    }
    // the grass ledgers round burning buildings that lit: a spot fire there now
    _heatGroundLit.clear();
    _heatShadow.TakeGroundLit(_heatGroundLit);
    for (const GroundLit& g : _heatGroundLit)
    {
        _grid->QueueSpot(g.x, g.z, g.t - _heatIdle);
        _heatGroundQueued++;
        LOG_INFO(Script, "UDFIRE;event=groundlit;building={};x={:.1f};z={:.1f};route={};simt={:.1f}", g.building, g.x,
                 g.z, g.route, g.t);
    }
    if (_clock - _heatRouteAt >= 10.0)
    {
        _heatRouteAt = _clock;
        const HeatShadowStats& hs = _heatShadow.Stats();
        const firespread::Stats& gs = _grid->GetStats();
        LOG_INFO(Script,
                 "UDFIRE;event=heatroute;simt={:.1f};brands={};debris={};onrecv={};grass={};debrisgrass={};landed={};"
                 "landlit={};groundlit={};torchbrands={};torchspots={};taken={};queued={};queuedlit={};objbrands={}",
                 _heatJobT, hs.brands, hs.debris, _heatBrandsLand, _heatBrandsGrass, _heatDebrisGrass, hs.landed,
                 hs.landLit, hs.groundLit, gs.torchBrands, gs.torchSpots, gs.brandsTaken, gs.queuedSpots, gs.queuedLit,
                 _heatObjBrands);
    }
}

void FireWorld::HeatGroundRings()
{
    // (route) the grass round each building burning by its House: points
    // along each wall just past the apron, where the cell's fuel burns and is
    // not alight yet; and the points whose grass has gone since (burnt,
    // burning) are dropped.
    const std::size_t nb = _bld.size();
    if (_heatGroundObj.size() < nb)
        _heatGroundObj.resize(nb, -1);
    for (std::size_t k = 0; k < nb; ++k)
    {
        int g = _heatGroundObj[k];
        if (g >= 0)
        {
            // every fourth step: its points' grass still there
            if ((std::lround(_heatJobT / kHeatStepSec) + static_cast<long>(k)) % 4 != 0)
                continue;
            for (int m = 0;; ++m)
            {
                const int pi = _heatShadow.GroundPatchIndex(g, m);
                if (pi < 0)
                    break;
                const HeatPatch& p = _heatShadow.Patches()[static_cast<std::size_t>(pi)];
                if (p.dead || p.ignited)
                    continue;
                const CellState st = _grid->StateAt(p.r.x, p.r.z);
                if (st == CellState::Burning || st == CellState::Burnt)
                    _heatShadow.SetGroundDead(g, m);
            }
            continue;
        }
        if (g == -2 || !_bld[k].physics || _bld[k].kind == BuildingKind::Fence || _bld[k].kind == BuildingKind::Never)
            continue;
        const House* h = HeatHouse(_bld[k]);
        if (!h || h->firstFlameT < 0.0f)
            continue;
        // (a copy: classifying a cell's fuel may register buildings and move _bld)
        const Building b = _bld[k];
        GroundReceptorSpec spec;
        spec.index = static_cast<int>(k);
        const float ox = b.walls.ox, oz = b.walls.oz, hx = b.walls.hx, hz = b.walls.hz;
        spec.x = b.cx + b.ax * ox + b.bx * oz;
        spec.z = b.cz + b.az * ox + b.bz * oz;
        spec.reachM = std::sqrt(hx * hx + hz * hz) + kGroundOffM[kGroundRows - 1] + 1.0f;
        for (int side = 0; side < 4; ++side)
        {
            const bool alongX = side < 2;
            const float sg = (side & 1) ? -1.0f : 1.0f;
            const float half = alongX ? hx : hz;
            for (int a = 0; a < kGroundPerSide; ++a)
                for (int r = 0; r < kGroundRows; ++r)
                {
                    const float along = half * ((static_cast<float>(a) + 0.5f) / kGroundPerSide * 2.0f - 1.0f);
                    const float off = kGroundOffM[r];
                    const float lx = ox + (alongX ? along : sg * (hx + off));
                    const float lz = oz + (alongX ? sg * (hz + off) : along);
                    const float x = b.cx + b.ax * lx + b.bx * lz, z = b.cz + b.az * lx + b.bz * lz;
                    if (PointBare(x, z))
                        continue;
                    const Cell* c = _grid->CellAtPoint(x, z, true);
                    if (!c || c->model == 0 || c->state != CellState::Unburnt || c->cover < kCoverMin)
                        continue;
                    GroundPoint gp;
                    gp.x = x;
                    gp.z = z;
                    gp.y = GLandscape ? GLandscape->SurfaceY(x, z) : b.y;
                    gp.load1hKgM2 = std::max(Model(c->model).w1h * 0.2242f, 0.02f);
                    spec.pts.push_back(gp);
                }
        }
        g = spec.pts.empty() ? -2 : _heatShadow.AddGround(spec);
        _heatGroundObj[k] = g < 0 ? -2 : g;
    }
}

void FireWorld::HeatRegisterBuildings()
{
    // Every building the fire knows (FuelAt registers them as the front
    // nears): its walls, windows, eaves and roof on its measured walls, its
    // features fixed by its position (HouseFeaturesAt).
    for (; _heatBldSeen < _bld.size(); ++_heatBldSeen)
    {
        const Building& b = _bld[_heatBldSeen];
        BuildingReceptorSpec s;
        s.index = static_cast<int>(_heatBldSeen);
        s.kind = b.kind;
        s.name = b.name;
        s.cx = b.cx;
        s.cz = b.cz;
        s.y = b.y;
        s.ax = b.ax;
        s.az = b.az;
        s.bx = b.bx;
        s.bz = b.bz;
        s.hx = b.hx;
        s.hz = b.hz;
        s.h = b.h;
        s.wallM = b.wallM;
        s.walls = b.walls;
        s.seed = b.seed;
        s.sillM = kWindowSillM;
        s.headM = kWindowTopM;
        s.upperM = kWindowUpperM;
        s.upperFromM = kWindowUpperFromM;
        _heatBldObj.push_back(_heatShadow.AddBuilding(s));
        _heatBldFlame.push_back(-1.0);
    }
}

const House* FireWorld::HeatHouse(const Building& b) const
{
    const std::size_t idx = static_cast<std::size_t>(&b - _bld.data());
    if (Replica())
    {
        // (step 15) its compartments as the server last sent them
        const auto it = _mpHouses.find(static_cast<int>(idx));
        return _heat && it != _mpHouses.end() ? &it->second : nullptr;
    }
    if (!_heat || idx >= _heatBldObj.size())
        return nullptr;
    return _heatShadow.HouseOf(_heatBldObj[idx]);
}

bool FireWorld::HeatIgnite(int idx, Growth g, bool attic, bool breakGlass, const char* why)
{
    if (Replica())
        return false;
    HeatRegisterBuildings();
    if (idx < 0 || static_cast<std::size_t>(idx) >= _heatBldObj.size())
        return false;
    const bool ok =
        _heatShadow.IgniteBuildingNow(_heatBldObj[static_cast<std::size_t>(idx)], g, attic, breakGlass, why);
    const Building& b = _bld[static_cast<std::size_t>(idx)];
    LOG_INFO(Script, "UDFIRE;event=buildingheatstart;shape={};kind={};x={:.1f};z={:.1f};why={};attic={};ok={};t={:.1f}",
             b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, why, attic ? 1 : 0, ok ? 1 : 0, _clock);
    return ok;
}

void FireWorld::HeatCatchPoll()
{
    // (b911, step 9) a building catches when its receptors' ledgers and its
    // compartments say so: its first flame (a room or the attic alight, a
    // fence's face), never a pass's coin flip or a drawn delay
    for (std::size_t k = 0; k < _heatBldObj.size() && k < _bld.size(); ++k)
    {
        const int recv = _heatBldObj[k];
        Building& b = _bld[k];
        if (recv < 0 || b.catchAt >= 0.0 || b.kind == BuildingKind::Never)
            continue;
        const char* route = "-";
        const char* side = "-";
        if (!_heatShadow.BuildingLit(recv, &route, &side))
            continue;
        if (b.obj && (b.obj->IsDammageDestroyed() || b.obj->IsGutted()))
            continue;
        const House* h = _heatShadow.HouseOf(recv);
        bool roofFirst = false;
        if (h && h->atticZone >= 0)
            roofFirst = h->zones[static_cast<std::size_t>(h->atticZone)].firstFlameT >= 0.0f &&
                        h->zones[static_cast<std::size_t>(h->atticZone)].firstFlameT <= h->firstFlameT;
        b.passAt = _clock;
        CatchBuilding(static_cast<int>(k), 0.0, roofFirst, route);
        LOG_INFO(
            Script,
            "UDFIRE;event=buildingheatcatch;shape={};kind={};x={:.1f};z={:.1f};route={};side={};roofFirst={};"
            "physics={};shutters={};openwin={};openup={};debris={};eaves={};ceiling={};floors={};rooms={};t={:.1f}",
            b.name.c_str(), static_cast<int>(b.kind), b.cx, b.cz, route, side, roofFirst ? 1 : 0, b.physics ? 1 : 0,
            h && h->f.shutters ? 1 : 0, h && h->f.openWindow ? 1 : 0, h && h->f.openUpper ? 1 : 0,
            h && h->f.debris ? 1 : 0, h && h->f.openEaves ? 1 : 0, h ? static_cast<int>(h->f.ceiling) : -1,
            h ? h->floors : 0, h ? h->roomsPerFloor : 0, _clock);
    }
}

BuildingPhase FireWorld::HeatBuildingPhase(Building& b, const House& h)
{
    const float tb = std::max(HouseTb(h), 0.0f);
    b.tb = tb;
    b.tl = HouseLiveTimeline(h, b.kind, b.tl0, tb, b.footD);
    return HousePhaseOf(h, b.kind, tb, b.footD, b.tl);
}

void FireWorld::HeatShadowReceptors()
{
    HeatRegisterBuildings();
    // ... and today's model beside it: its first pass, its first flame inside.
    for (std::size_t k = 0; k < _heatBldObj.size(); ++k)
    {
        const int recv = _heatBldObj[k];
        if (recv < 0)
            continue;
        const Building& b = _bld[k];
        if (b.catchAt >= 0.0 && _heatBldFlame[k] < 0.0)
            _heatBldFlame[k] = _clock + std::max(0.0, -b.tb) / static_cast<double>(std::max(_objTime, 0.01f));
        if (b.passes > 0 || b.catchAt >= 0.0)
            _heatShadow.TodayBuilding(recv, b.passes > 0 ? b.lastPass : b.catchAt, _heatBldFlame[k]);
    }
    // The bushes near the front (the plant fires registered round each cell
    // seen burning): a thicket, a leafy bush, a reed clump, an olive.
    for (; _heatPfSeen < _pf.size(); ++_heatPfSeen)
    {
        const PlantFire& pf = _pf[_heatPfSeen];
        int recv = -1;
        if (pf.kind == PlantKind::Thicket || pf.kind == PlantKind::Leafy || pf.kind == PlantKind::Reed ||
            pf.kind == PlantKind::Olive)
        {
            PlantReceptorSpec s;
            s.index = static_cast<int>(_heatPfSeen);
            s.name = pf.p.name;
            s.x = pf.p.x;
            s.z = pf.p.z;
            s.y = pf.p.y;
            s.h = pf.p.h;
            s.r = pf.p.r;
            s.deadRich = pf.kind == PlantKind::Thicket || pf.kind == PlantKind::Reed;
            recv = _heatShadow.AddPlant(s);
        }
        _heatPfObj.push_back(recv);
    }
    for (std::size_t k = 0; k < _heatPfObj.size(); ++k)
        if (_heatPfObj[k] >= 0 && _pf[k].contact >= 0.0)
            _heatShadow.TodayPlant(_heatPfObj[k], _pf[k].contact, _pf[k].flared);
    // The parked vehicles near the fire (the world's vehicles, as Gameplay
    // walks them): a car, a jeep (canvas), a truck (canvas, a wooden bed), a
    // tanker; standing still, within kVehicleReachM of the burnt and burning
    // extent.
    for (HeatVehicle& hv : _heatVeh)
    {
        if (hv.gone)
            continue;
        const Object* o = hv.obj.GetLink();
        if (o && o->IsDammageDestroyed() && hv.wrecked && !hv.consumed && _clock - hv.wreckedAt < kHeatHandOverSec)
            continue; // (step 12) the fire's wreck: it burns on here until its wreck takes its parts (AddWreck)
        if (!o || o->IsDammageDestroyed())
        {
            hv.gone = true;
            _heatShadow.SetVehicleGone(hv.recv);
            continue;
        }
        {
            // (step 12) driven off: no longer the receptor it was (unburnt, it
            // may be registered again where it stops)
            const Vector3 p = o->Position();
            if ((p.X() - hv.px) * (p.X() - hv.px) + (p.Z() - hv.pz) * (p.Z() - hv.pz) > kHeatMovedM * kHeatMovedM)
            {
                const VehicleFire* vf = _heatShadow.VehicleFireOf(hv.recv);
                hv.gone = true;
                _heatShadow.SetVehicleGone(hv.recv);
                if (!vf || !VehicleDamaged(*vf))
                    _heatVehByObj.erase(o);
                continue;
            }
        }
        BurningView bv;
        if (_grid->ViewAt(o->Position().X(), o->Position().Z(), bv))
        {
            _heatShadow.SetVehicleLitter(hv.recv, bv.model > 0);
            // (step 16) its grass pad is the burning cell's: its fine load
            // (t/acre to kg/m2), the front's rate and the residence time
            if (bv.model > 0 && bv.rateMps > 0.0f && bv.residenceSec > 0.0f)
                _heatShadow.SetVehiclePad(hv.recv, Model(bv.model).w1h * 0.2242f, bv.rateMps, bv.residenceSec);
        }
    }
    float x0 = 0.0f, z0 = 0.0f, x1 = 0.0f, z1 = 0.0f;
    const bool grass = _grid->Bounds(x0, z0, x1, z1);
    // (step 13) a burning wreck heats what stands round it with no grass fire too
    bool wreckNear = false;
    for (const Wreck& w : _wrecks)
        if (!w.inv || WreckFuelFlaming(w.fuel))
        {
            if (!grass && !wreckNear)
            {
                x0 = x1 = w.x;
                z0 = z1 = w.z;
            }
            x0 = std::min(x0, w.x);
            z0 = std::min(z0, w.z);
            x1 = std::max(x1, w.x);
            z1 = std::max(z1, w.z);
            wreckNear = true;
        }
    if ((!grass && !wreckNear) || !GLOB_WORLD)
        return;
    constexpr float kVehicleReachM = 60.0f;
    for (int i = 0; i < GLOB_WORLD->NVehicles(); ++i)
    {
        Entity* ent = GLOB_WORLD->GetVehicle(i);
        const Transport* t = dynamic_cast<const Transport*>(ent);
        if (!t || _heatVehByObj.count(ent) || t->IsDammageDestroyed() || !t->GetShape())
            continue;
        if (dynamic_cast<const Ship*>(ent) || dynamic_cast<const Helicopter*>(ent) ||
            dynamic_cast<const Airplane*>(ent) || dynamic_cast<const Tank*>(ent) ||
            dynamic_cast<const Motorcycle*>(ent))
            continue;
        const Vector3 p = t->Position();
        if (p.X() < x0 - kVehicleReachM || p.X() > x1 + kVehicleReachM || p.Z() < z0 - kVehicleReachM ||
            p.Z() > z1 + kVehicleReachM || t->WorldSpeed().Size() > 1.0f)
            continue;
        Vector3 lo, hi;
        if (!WreckBounds(t->GetShape(), lo, hi))
            continue;
        const float sc = t->Scale();
        std::string n = (const char*)t->GetShape()->GetName();
        std::transform(n.begin(), n.end(), n.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        VehicleReceptorSpec s;
        s.index = static_cast<int>(_heatVeh.size());
        s.name = n;
        const Vector3 mid = t->PositionModelToWorld((lo + hi) * 0.5f);
        s.x = mid.X();
        s.z = mid.Z();
        s.y = GLandscape ? GLandscape->SurfaceY(s.x, s.z) : p.Y();
        const Vector3 d = t->Direction();
        const float dl = std::max(std::sqrt(d.X() * d.X() + d.Z() * d.Z()), 1e-4f);
        s.ux = d.X() / dl;
        s.uz = d.Z() / dl;
        s.halfL = 0.5f * (hi.Z() - lo.Z()) * sc;
        s.halfW = 0.5f * (hi.X() - lo.X()) * sc;
        s.heightM = (hi.Y() - lo.Y()) * sc;
        const float loadL = std::max(t->GetFuelCargo(), 0.0f);
        s.fuelL = std::max(t->GetFuel(), 0.0f);
        const bool jeep = n.find("uaz") != std::string::npos || n.find("jeep") != std::string::npos;
        s.cls = loadL > 100.0f                                      ? VehicleClass::Tanker
                : jeep                                              ? VehicleClass::Jeep
                : (2.0f * s.halfL > 5.5f || t->GetMass() > 4500.0f) ? VehicleClass::Truck
                                                                    : VehicleClass::Car;
        BurningView bv;
        s.litterUnder = !_grid->ViewAt(s.x, s.z, bv) || bv.model > 0;
        s.seed = PointSeed(s.x, s.z);
        HeatVehicle hv;
        hv.obj = const_cast<Transport*>(t);
        hv.x = s.x;
        hv.z = s.z;
        hv.y = s.y;
        hv.ux = s.ux;
        hv.uz = s.uz;
        hv.halfL = s.halfL;
        hv.halfW = s.halfW;
        hv.heightM = s.heightM;
        hv.px = p.X();
        hv.pz = p.Z();
        hv.cls = s.cls;
        hv.recv = _heatShadow.AddVehicle(s);
        _heatVeh.push_back(hv);
        _heatVehByObj.emplace(ent, hv.recv);
    }
}

// ---- (physics plan, Phase 3 step 12) parked vehicles as receivers ----
void FireWorld::HeatVehicleStep()
{
    for (std::size_t k = 0; k < _heatVeh.size(); ++k)
    {
        HeatVehicle& hv = _heatVeh[k];
        if (hv.gone || hv.consumed)
            continue;
        Object* o = hv.obj.GetLink();
        const VehicleFire* vf = _heatShadow.VehicleFireOf(hv.recv);
        if (!o || !vf)
            continue;
        const bool cabOpen = _heatShadow.VehicleCabOpen(hv.recv);
        const VehicleHeatDamage d = VehicleHeatDamageOf(*vf, cabOpen);
        if (!d.any)
            continue;
        // its parts' damage, by its owner (the hits and its damage travel
        // with its updates): tyres and canvas leave it drivable
        EntityAI* ai = dynamic_cast<EntityAI*>(o);
        if (ai && ai->IsLocal() && !o->IsDammageDestroyed())
            ai->FireHeatDamage(d.wheels, d.body, d.glassOut, d.total);
        else if (ai && _mpRole == 1 && !o->IsDammageDestroyed() && std::fabs(d.total - hv.loggedTotal) >= 0.01f)
            MpVehicleDamage(o, d.wheels, d.body, d.glassOut, d.total); // (step 15) its owner applies it
        int parts = 0;
        for (int j = 0; j < kVehicleParts; ++j)
            if (vf->parts[j].present && (vf->parts[j].burning || vf->parts[j].burnt))
                parts |= 1 << j;
        const bool canMove = ai && ai->IsAbleToMove();
        if (parts != hv.loggedParts || std::fabs(d.total - hv.loggedTotal) >= 0.05f || canMove != hv.loggedDrivable)
        {
            hv.loggedParts = parts;
            hv.loggedTotal = d.total;
            hv.loggedDrivable = canMove;
            LOG_INFO(Script,
                     "UDFIRE;event=vehdmg;id={};x={:.1f};z={:.1f};parts={};wheels={:.2f};body={:.2f};total={:.2f};"
                     "glass={};damage={:.2f};canMove={};wreck={};kw={:.0f};clock={:.1f}",
                     k, hv.x, hv.z, parts, d.wheels, d.body, d.total, d.glassOut ? 1 : 0, o->GetTotalDammage(),
                     canMove ? 1 : 0, d.wreck ? 1 : 0, VehicleHrrKw(*vf), _clock);
        }
        if (d.wreck && !hv.wrecked)
        {
            // its cab or its fuel caught: a wreck, no fireball (its tank vents
            // into the fire; WreckQuiet), its parts burning on as they are
            hv.wrecked = true;
            hv.wreckedAt = _clock;
            _fireWrecked.insert(o);
            // (step 15; merge 32 marked it on its owner only) every machine
            // marks it quiet before its owner destroys it, on this event
            if (_mpRole == 1)
                MpVehicleWreck(o);
            LOG_INFO(Script, "UDFIRE;event=vehwreck;id={};x={:.1f};z={:.1f};parts={};kw={:.0f};clock={:.1f};local={}",
                     k, hv.x, hv.z, parts, VehicleHrrKw(*vf), _clock, o->IsLocal() ? 1 : 0);
            if (o->IsLocal() && !o->IsDammageDestroyed())
                o->SetDammageNetAware(1.0f);
        }
    }
}

void FireWorld::HeatVehicleFires()
{
    if (_heatVeh.empty() || !_grid)
        return;
    const bool dayEach = MoistureModel() && _md.Ready();
    const WreckDay dayAll = WreckDayOf(FineM1hAt(0.0f, 0.0f, true));
    for (std::size_t k = 0; k < _heatVeh.size(); ++k)
    {
        HeatVehicle& hv = _heatVeh[k];
        if (hv.gone || hv.consumed)
            continue;
        Object* o = hv.obj.GetLink();
        const VehicleFire* vf = nullptr;
        if (Replica())
        {
            // (step 15) its parts as the server last sent them
            const auto mv = _mpVehFires.find(static_cast<int>(k));
            vf = mv != _mpVehFires.end() ? &mv->second : nullptr;
        }
        else
            vf = _heatShadow.VehicleFireOf(hv.recv);
        if (!o || !vf || !VehicleDamaged(*vf))
            continue;
        const WreckDay day = dayEach ? WreckDayOf(FineM1hAt(hv.x, hv.z, true)) : dayAll;
        const bool truck = hv.cls == VehicleClass::Truck || hv.cls == VehicleClass::Tanker;
        // its look: scorched low and patchy where it burnt, its canvas holed
        {
            const auto sh = [&](VehiclePart p) { return PartBurntShare(vf->parts[static_cast<int>(p)]); };
            float charK = 0.25f * std::max(sh(VehiclePart::Tyres), sh(VehiclePart::Underbody)) +
                          0.45f * std::max(sh(VehiclePart::Canvas), sh(VehiclePart::Bed));
            if (VehicleWrecked(*vf))
                charK = std::max(charK, 0.3f + 0.5f * sh(VehiclePart::Cab));
            WreckLook& look = _wreckLooks[o];
            look.obj = o;
            look.charK = std::max(look.charK, std::min(charK, 0.9f));
            look.glow = 0.0f;
        }
        for (int j = 0; j < kVehicleParts; ++j)
        {
            const VehiclePartState& ps = vf->parts[j];
            if (!ps.burning || ps.q <= 20.0f)
                continue;
            const VehiclePart part = static_cast<VehiclePart>(j);
            ObjectFire f;
            f.id = VehiclePartFireId(static_cast<int>(k), j);
            f.owner = kObjectOwnerWreck;
            f.shape = ObjectFireShape::Box;
            f.ux = hv.ux;
            f.uz = hv.uz;
            f.groundY = hv.y;
            float along = 0.0f, upShare = 0.0f;
            f.halfL = 0.8f * hv.halfL;
            f.halfW = 0.8f * hv.halfW;
            switch (part)
            {
                case VehiclePart::Canvas:
                    along = -0.3f;
                    upShare = 0.7f;
                    f.halfL = 0.5f * hv.halfL;
                    break;
                case VehiclePart::Cab:
                    along = 0.3f;
                    upShare = 0.35f;
                    f.halfL = 0.35f * hv.halfL;
                    break;
                case VehiclePart::Bed:
                    along = -0.5f;
                    upShare = 0.4f;
                    f.halfL = 0.45f * hv.halfL;
                    break;
                case VehiclePart::Tyres:
                    upShare = 0.05f;
                    f.halfW = hv.halfW;
                    break;
                case VehiclePart::Fuel:
                    f.shape = ObjectFireShape::Pool;
                    along = 0.1f;
                    f.halfL = 0.6f;
                    f.halfW = 0.5f;
                    break;
                default: // the litter under it
                    upShare = 0.02f;
                    break;
            }
            f.x = hv.x + hv.ux * along * hv.halfL;
            f.z = hv.z + hv.uz * along * hv.halfL;
            f.y = hv.y + upShare * hv.heightM + (f.shape == ObjectFireShape::Pool ? 0.03f : 0.0f);
            const float share = ps.peakKw > 0.0f ? std::clamp(ps.q / ps.peakKw, 0.0f, 1.0f) : 0.0f;
            f.flameM = VehiclePartFlameM(*vf, part, truck);
            {
                const float peakQ = part == VehiclePart::Tyres
                                        ? ps.peakKw / static_cast<float>(std::max(vf->spec.tyres, 1))
                                        : ps.peakKw;
                const float d = std::sqrt(4.0f * VehiclePartAreaM2(part, truck) / 3.14159265f);
                f.flameRefM = std::max(HeskestadFlameHeight(peakQ, d), 0.3f);
            }
            f.heat = 0.5f + 0.5f * share;
            f.heatMW = ps.q * 1e-3f;
            f.smoke = f.heatMW * (part == VehiclePart::Tyres  ? kWreckSmokeTyre
                                  : part == VehiclePart::Fuel ? kWreckSmokeFuel
                                                              : kWreckSmokeBody);
            f.black = part == VehiclePart::Tyres || part == VehiclePart::Fuel ? 1.0f : 0.85f;
            f.absorb = kWreckAbsorb;
            f.soot = 1.0f;
            f.tempK = kWreckTempK;
            // its heat lights the grass at its edge, its embers downwind
            f.heatReachM = (truck ? 1.5f : 1.0f) * std::sqrt(share);
            f.heatMeanSec = day.heatMeanSec > 0.0f ? day.heatMeanSec / std::max(share, 0.05f) : 0.0f;
            f.emberRate = kEmberAfterRate * (truck ? 2.0f : 1.0f) * share;
            f.emberMedianM = day.bodyEmberMedianM;
            f.emberSigma = day.emberSigma;
            f.emberMaxM = day.bodyEmberMaxM;
            f.emberChance = day.pig;
            f.emberDelaySec = day.smoulderSec;
            f.sparkRate = kWreckSparksPerM * f.flameM * f.heat * (part == VehiclePart::Fuel ? 0.0f : 1.0f);
            f.hurtM = 0.5f + 0.2f * f.flameM;
            if (f.flameM > 0.01f)
                _objectFires.push_back(f);
        }
    }
}

// ---- (heat physics, people; FireBurn.hpp) the hot ground, burns, the AI's way out ----
namespace
{
// A man in heat or with flame due within this makes for his refuge [J: the
// consultant's lead rule, distance to the flank over his speed plus 4 flame
// lengths, comes to under a minute for a grass head on open ground].
constexpr float kHeatFleeEtaSec = 60.0f;
constexpr float kHeatRefugeMaxM = 120.0f;
constexpr float kHeatRunMps = 3.0f;        // a man making for his refuge (he runs; kept low for the margin) [J]
constexpr float kHeatRejoinSec = 10.0f;    // at the earliest, after he made for it
constexpr double kHeatGroupMoveSec = 15.0; // a formation sent out is left to get there this long
constexpr float kPeopleNearM = 60.0f;      // a man farther than this from every source is not sampled

// (flee2) the field's flux on a man standing at (x, z) (kW/m2), as HeatAi's look
float StandingFlux(const HeatField& field, float x, float z)
{
    const float gy = GLandscape ? GLandscape->SurfaceY(x, z) : 0.0f;
    HeatReceiver rc;
    rc.x = x;
    rc.z = z;
    rc.y = gy + 0.95f;
    rc.bottomM = gy + 0.1f;
    rc.topM = gy + 1.8f;
    rc.sizeM = 0.25f;
    const HeatSample hs = field.Sample(rc);
    return (hs.qContact > 0.0f ? std::max(hs.qContact, hs.qRad) : hs.qRad) + hs.qConv;
}

// (flee2) whether he can walk from `from` to (x, z): the operative map's
// straight way (fences, walls, houses), or one round an obstacle by a point
// beside it; the fire's own cost left out (FindRefuge and the dose weigh it)
int s_reachNo = 0;
bool ReachNoFire(AIUnit* unit, Vector3Par from, float x, float z)
{
    const HotMask* keep = s_hotMask;
    s_hotMask = nullptr;
    const Vector3 to(x, from.Y(), z);
    bool ok = unit->IsSimplePath(from, to);
    if (!ok)
    {
        const float dx = x - from.X(), dz = z - from.Z();
        const float sides[4] = {0.25f, -0.25f, 0.5f, -0.5f};
        for (float sd : sides)
        {
            const Vector3 mid(from.X() + 0.5f * dx - sd * dz, from.Y(), from.Z() + 0.5f * dz + sd * dx);
            if (unit->IsSimplePath(from, mid) && unit->IsSimplePath(mid, to))
            {
                ok = true;
                break;
            }
        }
    }
    s_hotMask = keep;
    if (!ok)
        ++s_reachNo;
    return ok;
}

// (flee2) a Move into a house's position (the waypoint's own form, AIArcade)
void IssueHouseMove(AIGroup* grp, AIUnit* unit, EntityAI* house, int pos, Vector3 tgt)
{
    if (!grp || !unit || !house)
        return;
    Command mv;
    mv._message = Command::Move;
    mv._destination = tgt;
    mv._target = house;
    mv._param = pos;
    mv._discretion = Command::Undefined;
    mv._context = Command::CtxMission;
    mv._id = grp->GetNextCmdId();
    PackedBoolArray one;
    one.Set(unit->ID() - 1, true);
    grp->IssueCommand(mv, one);
    if (AISubgroup* sub = unit->GetSubgroup())
        sub->SetSpeedMode(SpeedFull);
}

const char* EscapeName(EscapeKind k)
{
    switch (k)
    {
        case EscapeKind::Black:
            return "black";
        case EscapeKind::Stay:
            return "stay";
        case EscapeKind::House:
            return "house";
        case EscapeKind::Wall:
            return "wall";
        case EscapeKind::Through:
            return "through";
        case EscapeKind::Refuge:
            return "refuge";
        default:
            return "none";
    }
}
} // namespace

void FireWorld::HotMaskBuild()
{
    const auto t0 = Clock::now();
    const std::vector<HeatSource>& src = _heatShadow.Field().Sources();
    const float cellM = _grid->GetParams().cellM;
    float x0 = 1e30f, z0 = 1e30f, x1 = -1e30f, z1 = -1e30f;
    const auto grow = [&](float x, float z)
    {
        x0 = std::min(x0, x);
        z0 = std::min(z0, z);
        x1 = std::max(x1, x);
        z1 = std::max(z1, z);
    };
    for (const HeatSource& s : src)
        grow(s.x, s.z);
    // (flee2) the cook-off wrecks' ground (none with flee2 off)
    CookZonesBuild();
    for (const CookZone& cz : s_cookZones)
    {
        grow(cz.x - cz.cautionM, cz.z - cz.cautionM);
        grow(cz.x + cz.cautionM, cz.z + cz.cautionM);
    }
    float look = 0.0f;
    for (const BurningView& v : _views)
    {
        const Cell* c = _grid->CellAtIndex(static_cast<std::int32_t>(std::floor(v.x / cellM)),
                                           static_cast<std::int32_t>(std::floor(v.z / cellM)));
        // (p14) a burning cell still on the front list (Cell::front was never
        // set: this read no cell at all and the look-ahead was always 0)
        if (!c || c->offFront)
            continue;
        grow(v.x, v.z);
        look = std::max(look, std::min(c->hRate * kHotLookSec, kHotLookMaxM));
    }
    if (x0 > x1)
    {
        _hot.Clear();
        s_hotMask = nullptr;
        _sumPts.clear();
        _sumNext = 0;
        return;
    }
    const float pad = kHotCautionMaxM + 2.0f * kHotCellM + look;
    _hot.Reset(x0 - pad, z0 - pad, x1 + pad, z1 + pad);
    // Now: the flame and its rings round each source (from the flame's edge).
    for (const HeatSource& s : src)
    {
        const float lx = s.axisX * s.flameM, lz = s.axisZ * s.flameM;
        const float lean = std::sqrt(lx * lx + lz * lz);
        const float cx = s.x + 0.5f * lx, cz = s.z + 0.5f * lz;
        float danger = 0.0f, caution = 0.0f;
        if (s.kind == HeatSourceKind::Panel)
        {
            PanelHotRings(s.flameM, danger, caution);
            if (s.faceX * s.faceX + s.faceZ * s.faceZ > 0.25f)
            {
                // the flaming strip along the front: discs 2 m apart across its width
                const float r = std::max(0.5f * s.depthM + 0.5f * lean, 1.0f);
                const float ax = -s.faceZ, az = s.faceX;
                for (float t = -0.5f * s.widthM; t <= 0.5f * s.widthM + 1e-3f; t += 2.0f)
                {
                    const float px = cx + ax * t, pz = cz + az * t;
                    _hot.StampDisc(px, pz, r + caution, HotClass::Caution);
                    _hot.StampDisc(px, pz, r + danger, HotClass::Danger);
                    _hot.StampDisc(px, pz, r, HotClass::Flame);
                }
                continue;
            }
            const float r = 0.5f * std::max(s.widthM, s.depthM) + 0.5f * lean;
            _hot.StampDisc(cx, cz, r + caution, HotClass::Caution);
            _hot.StampDisc(cx, cz, r + danger, HotClass::Danger);
            _hot.StampDisc(cx, cz, r, HotClass::Flame);
            continue;
        }
        PointHotRings(s.radiantFrac * s.hrrKw, danger, caution);
        const bool ground = s.kind == HeatSourceKind::Column || s.kind == HeatSourceKind::Pool;
        const float r = ground && s.flameM > 0.05f ? 0.5f * s.widthM + 0.5f * lean : 0.0f;
        _hot.StampDisc(cx, cz, r + caution, HotClass::Caution);
        _hot.StampDisc(cx, cz, r + danger, HotClass::Danger);
        if (r > 0.0f)
            _hot.StampDisc(cx, cz, r, HotClass::Flame);
    }
    for (const CookZone& cz : s_cookZones)
        StampCookZone(_hot, cz);
    // Ahead: each front cell's spread for kHotLookSec along 7 bearings of its
    // ellipse (the head, 30, 60 and 90 degrees off it each side), stopping at
    // bare ground and at ground burnt out (cells not yet looked at are taken
    // as fuel).
    for (const BurningView& v : _views)
    {
        const Cell* c = _grid->CellAtIndex(static_cast<std::int32_t>(std::floor(v.x / cellM)),
                                           static_cast<std::int32_t>(std::floor(v.z / cellM)));
        if (!c || c->offFront || c->hRate <= 0.0f)
            continue;
        for (int k = -3; k <= 3; ++k)
        {
            const float th = static_cast<float>(k) * 0.5235988f;
            const float cs = std::cos(th), sn = std::sin(th);
            const float dx = c->hDirX * cs - c->hDirZ * sn, dz = c->hDirX * sn + c->hDirZ * cs;
            const float rate = SpreadRateAt(c->hRate, c->hEcc, cs);
            if (rate < 0.01f)
                continue;
            const float maxD = std::min(rate * kHotLookSec, kHotLookMaxM);
            std::int32_t lastI = INT32_MIN, lastJ = INT32_MIN;
            for (float d = kHotCellM; d <= maxD; d += kHotCellM)
            {
                const float px = v.x + dx * d, pz = v.z + dz * d;
                const std::int32_t ci = static_cast<std::int32_t>(std::floor(px / cellM));
                const std::int32_t cj = static_cast<std::int32_t>(std::floor(pz / cellM));
                if (ci != lastI || cj != lastJ)
                {
                    lastI = ci;
                    lastJ = cj;
                    const Cell* n = _grid->CellAtIndex(ci, cj);
                    if (n && n->state != CellState::Unknown &&
                        (n->state == CellState::Burnt || (n->state == CellState::Unburnt && n->model == 0)))
                        break;
                }
                _hot.StampEta(px, pz, d / rate);
            }
        }
    }
    s_hotMask = &_hot;
    s_hotAt = Glob.time.toFloat();
    ++s_hotGen;
    const double ms = MsSince(t0);
    _hotMsSum += ms;
    _hotMsMax = std::max(_hotMsMax, ms);
    _hotSteps++;
    // (flee2) the summed field round the men near it, in the step's parts
    HeatSumQueue();
}

void FireWorld::VoicesMan(Man* man, Vector3Par pos)
{
    const Vector3 cam = VoiceCam();
    if (pos.Distance2(cam) > kVoiceReachM * kVoiceReachM)
        return;
    const float smoke = _smoke.Valid() ? _smoke.At(pos.X(), pos.Z()) : 0.0f;
    const auto bit = _people.find(man);
    const float gasC = bit != _people.end() ? bit->second.gasC : 20.0f;
    // thick smoke or hot gas at him: he coughs
    if ((smoke >= kVoiceCoughSmoke || gasC >= kVoiceCoughGasC) && _voices.Roll() < kVoiceCoughChance)
        _voices.Say(man, VoiceKind::Cough, _clock, cam, smoke);
    // a frightened civilian running yells while flame is near him
    float fx = 0.0f, fz = 0.0f;
    if (_panic.find(man) != _panic.end() && man->ObjectSpeed().Size() >= kVoicePanicMps &&
        NearestFlame(_hot, pos.X(), pos.Z(), kVoicePanicNearM, fx, fz) && _voices.Roll() < kVoicePanicChance)
        _voices.Say(man, VoiceKind::Panic, _clock, cam, smoke);
}

void FireWorld::HeatPeopleStep()
{
    if (!GLOB_WORLD)
        return;
    const auto t0 = Clock::now();
    ++_burnStamp;
    const HeatField& field = _heatShadow.Field();
    for (int i = 0; i < GLOB_WORLD->NVehicles(); ++i)
    {
        Entity* ent = GLOB_WORLD->GetVehicle(i);
        Man* man = dyn_cast<Man>(ent);
        // (step 15) the server decides every man's burns (merge 36 kept them
        // on each owner); a remote owner is asked to take the damage (the
        // engine's AskForDammage); single player, the men here
        if (!man || (!man->IsLocal() && _mpRole != 1))
            continue;
        AIUnit* unit = man->Brain();
        if (unit && unit->GetVehicleIn())
            continue; // a crew's fire is its vehicle's
        const Vector3 pos = man->Position();
        auto it = _people.find(man);
        const bool near = _heatShadow.Near(pos.X(), pos.Z(), kPeopleNearM);
        if (!near && it == _people.end())
            continue;
        if (it == _people.end())
            it = _people.emplace(man, PersonBurn()).first;
        PersonBurn& pb = it->second;
        pb.stamp = _burnStamp;
        pb.x = pos.X();
        pb.z = pos.Z();
        pb.ai = unit && !unit->IsPlayer() && !man->IsDammageDestroyed();
        if (man->IsDammageDestroyed())
            continue;
        float q = 0.0f, gasC = 20.0f;
        if (near)
        {
            const float gy = GLandscape ? GLandscape->SurfaceY(pos.X(), pos.Z()) : pos.Y();
            HeatReceiver r;
            r.x = pos.X();
            r.z = pos.Z();
            r.y = gy + 0.95f;
            r.bottomM = gy + 0.1f;
            r.topM = gy + 1.8f;
            r.sizeM = 0.25f;
            const HeatSample hs = field.Sample(r);
            q = std::min((hs.qContact > 0.0f ? std::max(hs.qContact, hs.qRad) : hs.qRad) + hs.qConv, kPatchMaxKwM2);
            gasC = HeadGasC(hs.gasTempK, hs.contactShare, hs.qContact);
            pb.top = hs.top3[0];
            pb.topKw = hs.top3Kw[0];
            _peopleSampled++;
        }
        pb.flux = q;
        pb.gasC = gasC;
        const BurnStep st = StepBurnLedger(pb.l, q, gasC, kHeatStepSec);
        const float before = man->GetTotalDammage();
        if (st.delta > 1e-4f)
        {
            if (man->IsLocal())
                man->DoDammage(nullptr, VZero, st.delta, -1.0f, RString(kBurnAmmo));
            else
                GetNetworkManager().AskForDammage(man, nullptr, VZero, st.delta, -1.0f, RString(kBurnAmmo));
            _stats.damaged++;
        }
        const bool dead = man->IsDammageDestroyed();
        // (voices) a burn cries out
        if (Voices() && !dead && (st.delta > 1e-4f || st.painNow || st.clothCaught))
            _voices.Hurt(man, st.delta, st.painNow || st.clothCaught, _clock, VoiceCam());
        const bool inHeat = q >= kBurnGateHiKwM2;
        const char* why = nullptr;
        if (dead && !pb.deadLogged)
            why = "dead";
        else if (st.clothCaught)
            why = "cloth";
        else if (st.painNow)
            why = "pain";
        else if (pb.l.damage >= pb.loggedDamage + 0.05f)
            why = "damage";
        else if (inHeat != pb.inHeat)
            why = inHeat ? "enter" : "leave";
        else if (inHeat && (++pb.steps % 2) == 0)
            why = "step";
        pb.inHeat = inHeat;
        if (!why)
            continue;
        if (dead)
            pb.deadLogged = true;
        pb.loggedDamage = pb.l.damage;
        _burnLogs++;
        LOG_INFO(Script,
                 "UDFIRE;event=burn;why={};id={};x={:.1f};z={:.1f};q={:.1f};gas={:.0f};bare={:.0f};cov={:.0f};"
                 "t2={:.1f};t3={:.1f};fed={:.2f};cloth={};burn={:.3f};delta={:.3f};dmg={:.3f};was={:.3f};dead={};"
                 "top={:x}/{:.1f};local=1;clock={:.1f}",
                 why, (const char*)man->GetDebugName(), pos.X(), pos.Z(), q, gasC, pb.l.bare, pb.l.covered, pb.l.tbsa2,
                 pb.l.tbsa3, pb.l.airFed, pb.l.clothLit ? 1 : 0, pb.l.damage, st.delta, man->GetTotalDammage(), before,
                 dead ? 1 : 0, pb.top, pb.topKw, _clock);
    }
    for (auto it = _people.begin(); it != _people.end();)
        it = it->second.stamp != _burnStamp ? _people.erase(it) : std::next(it);
    const double ms = MsSince(t0);
    _peopleMsSum += ms;
    _peopleMsMax = std::max(_peopleMsMax, ms);
    if (_clock - _peopleCostAt >= 10.0)
    {
        _peopleCostAt = _clock;
        LOG_INFO(Script,
                 "UDFIRE;event=peoplecost;steps={};hotms={:.4f};hotmsmax={:.3f};peoplems={:.4f};peoplemsmax={:.3f};"
                 "cells={}x{};hot={};ledgers={};sampled={};logs={};fled={};rejoined={};clock={:.1f}",
                 _hotSteps, _hotSteps ? _hotMsSum / _hotSteps : 0.0, _hotMsMax,
                 _hotSteps ? _peopleMsSum / _hotSteps : 0.0, _peopleMsMax, _hot.Width(), _hot.Height(), _hot.HotCells(),
                 _people.size(), _peopleSampled, _burnLogs, _burnFled, _burnRejoined, _clock);
        _hotMsSum = _hotMsMax = _peopleMsSum = _peopleMsMax = 0.0;
        _hotSteps = _peopleSampled = 0;
    }
    if (Flee2())
        HeatFleeCost();
}

void FireWorld::HeatAi(Man* man, AIUnit* unit, float flux, float windX, float windZ)
{
    if (_hot.Empty() || unit->GetVehicleIn())
        return;
    // a man ordered to stop (doStop) stands where he was put
    if (AISubgroup* sub = unit->GetSubgroup())
        if (const Command* cmd = sub->GetCommand())
            if (cmd->_message == Command::Stop)
                return;
    const Vector3 pos = man->Position();
    const HotClass cls = _hot.ClassAt(pos.X(), pos.Z());
    const float eta = _hot.EtaAt(pos.X(), pos.Z());
    AIGroup* grp = unit->GetGroup();
    // (flee2) a civilian is frightened (FireBurn.hpp kPanic*): flame seen,
    // the flame due and heat felt move him earlier, he runs his own way,
    // farther, and does not drift back while the fire is near
    const bool f2 = Flee2();
    const bool civ = f2 && grp && grp->GetCenter() && grp->GetCenter()->GetSide() == TCivilian;
    float seenX = 0.0f, seenZ = 0.0f;
    bool seen = false;
    if (civ)
    {
        if (HeatPanicHold(man, unit))
            return;
        seen = NearestFlame(_hot, pos.X(), pos.Z(), kPanicSeeM, seenX, seenZ);
        if (!seen && flux < kPanicKwM2 && cls < HotClass::Caution && eta > kPanicEtaSec)
            return;
    }
    else if (flux < kHotCautionKwM2 && cls < HotClass::Danger && eta > kHeatFleeEtaSec)
        return;
    // (flee2) a soldier caught in the open by a fast front breaks and runs alone
    bool inCook = false;
    for (const CookZone& c : s_cookZones)
        inCook = inCook || InCookDanger(c, pos.X(), pos.Z());
    const bool broke = f2 && !civ && (eta <= kBreakEtaSec || flux >= kBreakKwM2 || inCook);
    // his formation on its way out (a move this gave it in the last
    // kHeatGroupMoveSec): he goes with it, unless the flame's ring reaches
    // him (then he steps out alone); it is not sent again meanwhile (a move
    // given again and again never starts)
    AISubgroup* main = grp ? grp->MainSubgroup() : nullptr;
    const bool inMain = main && unit->GetSubgroup() == main && main->Leader();
    bool groupBusy = false;
    {
        const auto git = _groupFledUntil.find(grp);
        groupBusy = inMain && git != _groupFledUntil.end() && git->second > _clock;
        if (groupBusy && cls < HotClass::Danger && flux < kHotDangerKwM2 && !broke && !civ)
            return;
    }
    // on his way to a refuge still good: let him go on
    auto fit = _fireFled.find(man);
    if (fit != _fireFled.end() && fit->second.man.GetLink() == man)
    {
        const FledMan& f = fit->second;
        const float dx = f.tx - pos.X(), dz = f.tz - pos.Z();
        const float left = std::sqrt(dx * dx + dz * dz);
        if (left > 4.0f && _hot.ClassAt(f.tx, f.tz) == HotClass::Cool &&
            _hot.EtaAt(f.tx, f.tz) > left / kHeatRunMps + kRefugeMarginSec)
            return;
    }
    // the refuge also out of the field's heat (it sums what the mask's rings
    // take one by one)
    const HeatField& field = _heatShadow.Field();
    const HotFlux look = [&field](float x, float z)
    {
        const float gy = GLandscape ? GLandscape->SurfaceY(x, z) : 0.0f;
        HeatReceiver rc;
        rc.x = x;
        rc.z = z;
        rc.y = gy + 0.95f;
        rc.bottomM = gy + 0.1f;
        rc.topM = gy + 1.8f;
        rc.sizeM = 0.25f;
        const HeatSample hs = field.Sample(rc);
        return (hs.qContact > 0.0f ? std::max(hs.qContact, hs.qRad) : hs.qRad) + hs.qConv;
    };
    // (flee2) only where he can walk to (fences, walls, houses in the way)
    HotReach reach = nullptr;
    if (f2)
        reach = [unit, pos](float x, float z) { return ReachNoFire(unit, pos, x, z); };
    // (flee2) a civilian who has only seen the flame runs from it
    const bool early = civ && seen && flux < kHotCautionKwM2 && cls < HotClass::Danger && eta > kHeatFleeEtaSec;
    HotRefuge r;
    Vector3 tgt;
    EscapeOption pick;
    pick.kind = EscapeKind::Refuge;
    int houseB = -1, houseK = -1;
    const auto tDecide = Clock::now();
    if (early && PanicRun(pos, seenX, seenZ, windX, windZ, tgt))
    {
        r.found = true;
        r.x = tgt.X();
        r.z = tgt.Z();
        r.distM = kPanicFleeM;
    }
    else
    {
        r = FindRefuge(_hot, pos.X(), pos.Z(), windX, windZ, kHeatRefugeMaxM, kHeatRunMps, look, reach);
        if (r.found)
            tgt = Vector3(r.x, 0.0f, r.z);
        else if (f2 && HeatWalledIn(man, unit, flux, tgt, pick, houseB, houseK))
        {
            // (flee2) walled in: the least-dose way (FireBurn.hpp EscapeKind)
        }
        else
        {
            // walled in: through the flame into the burnt ground upwind (the
            // guidance's "into the black"), 30 m
            const float wl = std::sqrt(windX * windX + windZ * windZ);
            const float ux = wl > 0.5f ? -windX / wl : 1.0f, uz = wl > 0.5f ? -windZ / wl : 0.0f;
            tgt = Vector3(pos.X() + 30.0f * ux, 0.0f, pos.Z() + 30.0f * uz);
            pick.kind = EscapeKind::Through;
        }
        // (flee2) a frightened man keeps going, out along his way while it stays cool
        if (civ && r.found)
            PanicFarther(pos, tgt);
    }
    if (f2)
    {
        const double ms = MsSince(tDecide);
        _decideMsSum += ms;
        _decideMsMax = std::max(_decideMsMax, ms);
        _decides++;
    }
    // A man in his formation whose group is not on a move of its own (it
    // waits, holds, or its move is done): the whole formation moves out, its
    // leader placed so he would stand where the man's refuge put him (or on
    // the refuge itself when that place is not cool): a man sent out alone
    // goes back to his place in the formation, into the heat again. A group
    // on a move keeps its order; its men step out alone and rejoin.
    const Command* mc = main ? main->GetCommand() : nullptr;
    const bool wasPanicked = _panic.find(man) != _panic.end(); // (voices) already running in fright
    const auto own = _groupFledCmd.find(grp);
    const bool alone = civ || broke || (pick.kind != EscapeKind::Refuge && pick.kind != EscapeKind::Through);
    const bool groupMove =
        inMain && !groupBusy && !alone &&
        (!mc || mc->_message != Command::Move || (own != _groupFledCmd.end() && own->second == mc->_id));
    if (groupMove)
    {
        const Vector3 lp = main->Leader()->Position();
        const float cx = tgt.X() + lp.X() - pos.X(), cz = tgt.Z() + lp.Z() - pos.Z();
        if (r.found && _hot.ClassAt(cx, cz) == HotClass::Cool && _hot.EtaAt(cx, cz) > kHeatFleeEtaSec &&
            look(cx, cz) < kRefugeFluxKwM2)
            tgt = Vector3(cx, 0.0f, cz);
        if (GLandscape)
            tgt[1] = GLandscape->SurfaceY(tgt.X(), tgt.Z());
        grp->Move(main, tgt, Command::Undefined);
        main->SetSpeedMode(SpeedFull);
        _groupFledUntil[grp] = _clock + kHeatGroupMoveSec;
        // its move (a later one of the group's own is its order: kept)
        const Command* nc = main->GetCommand();
        _groupFledCmd[grp] = nc && nc->_message == Command::Move ? nc->_id : -1;
    }
    else
    {
        EntityAI* house = houseB >= 0 ? dyn_cast<EntityAI>(_bld[static_cast<std::size_t>(houseB)].obj) : nullptr;
        if (house)
        {
            if (GLandscape)
                tgt[1] = GLandscape->SurfaceY(tgt.X(), tgt.Z());
            IssueHouseMove(grp, unit, house, houseK, tgt);
        }
        else
            IssueSoloMove(grp, unit, tgt);
        FledMan f;
        f.man = man;
        f.at = _clock;
        f.tx = tgt.X();
        f.tz = tgt.Z();
        _fireFled[man] = f;
        if (civ)
        {
            PanicMan pm;
            pm.man = man;
            pm.at = _clock;
            pm.tx = tgt.X();
            pm.tz = tgt.Z();
            if (_panic.find(man) == _panic.end())
                _panicked++;
            _panic[man] = pm;
        }
        else if (broke)
            _broke++;
    }
    _fleeUntil[man] = static_cast<float>(_clock) + 5.0f;
    _stats.fled++;
    _burnFled++;
    // (voices) he is heard as he goes: a shout of alarm, or a frightened
    // civilian already running yells
    if (Voices())
        _voices.Say(man, civ && wasPanicked ? VoiceKind::Panic : VoiceKind::Alarm, _clock, VoiceCam(),
                    _smoke.At(pos.X(), pos.Z()));
    if (f2)
        LOG_INFO(Script,
                 "UDFIRE;event=fleeway;id={};way={};civ={};broke={};early={};tx={:.1f};tz={:.1f};dmg={:.3f};"
                 "bare={:.0f};flame={:.0f};clock={:.1f}",
                 (const char*)man->GetDebugName(), EscapeName(pick.kind), civ ? 1 : 0, broke ? 1 : 0, early ? 1 : 0,
                 tgt.X(), tgt.Z(), pick.dose.damage, pick.dose.bareTdu, pick.flameM, _clock);
    LOG_INFO(Script,
             "UDFIRE;event=heatflee;id={};x={:.1f};z={:.1f};q={:.1f};cls={};eta={:.0f};tx={:.1f};tz={:.1f};dist={:.0f};"
             "danger={};found={};leader={};group={};clock={:.1f}",
             (const char*)man->GetDebugName(), pos.X(), pos.Z(), flux, static_cast<int>(cls),
             eta >= kHotNoEta ? -1.0f : eta, tgt.X(), tgt.Z(), r.distM, r.dangerCells, r.found ? 1 : 0,
             grp && grp->Leader() == unit ? 1 : 0, groupMove ? 1 : 0, _clock);
}

void FireWorld::HeatRejoin()
{
    for (auto it = _fireFled.begin(); it != _fireFled.end();)
    {
        Object* o = it->second.man.GetLink();
        Man* man = o ? dyn_cast<Man>(o) : nullptr;
        AIUnit* unit = man && !man->IsDammageDestroyed() ? man->Brain() : nullptr;
        AIGroup* grp = unit ? unit->GetGroup() : nullptr;
        AISubgroup* main = grp ? grp->MainSubgroup() : nullptr;
        if (!main || unit->IsPlayer() || !man->IsLocal())
        {
            it = _fireFled.erase(it);
            continue;
        }
        // a leader goes on with his group's orders; a man back in it is done
        if (grp->Leader() == unit || unit->GetSubgroup() == main)
        {
            it = _fireFled.erase(it);
            continue;
        }
        const Vector3 p = man->Position();
        AIUnit* lead = main->Leader();
        const auto cool = [this](Vector3Par q)
        { return _hot.ClassAt(q.X(), q.Z()) == HotClass::Cool && _hot.EtaAt(q.X(), q.Z()) > kHeatFleeEtaSec; };
        if (_clock - it->second.at < kHeatRejoinSec || !lead || !cool(p) || !cool(lead->Position()))
        {
            ++it;
            continue;
        }
        // (flee2) a frightened man comes back only once no flame is near
        // him nor his leader, after kPanicHoldSec
        if (Flee2())
        {
            const auto pit = _panic.find(man);
            if (pit != _panic.end())
            {
                float fx = 0.0f, fz = 0.0f;
                const Vector3 lp = lead->Position();
                if (_clock - pit->second.at < kPanicHoldSec || NearestFlame(_hot, p.X(), p.Z(), kPanicCalmM, fx, fz) ||
                    NearestFlame(_hot, lp.X(), lp.Z(), kPanicCalmM, fx, fz))
                {
                    ++it;
                    continue;
                }
                _panic.erase(pit);
            }
        }
        Command cmd;
        cmd._message = Command::Join;
        cmd._destination = VZero;
        cmd._discretion = Command::Undefined;
        cmd._context = Command::CtxMission;
        cmd._joinToSubgroup = main;
        cmd._id = grp->GetNextCmdId();
        PackedBoolArray one;
        one.Set(unit->ID() - 1, true);
        grp->IssueCommand(cmd, one);
        _burnRejoined++;
        LOG_INFO(Script, "UDFIRE;event=heatrejoin;id={};x={:.1f};z={:.1f};after={:.0f};clock={:.1f}",
                 (const char*)man->GetDebugName(), p.X(), p.Z(), _clock - it->second.at, _clock);
        it = _fireFled.erase(it);
    }
}

// ---- (flee2; FireBurn.hpp section 3) long routes, the walled in, long fronts, frightened people ----

void FireWorld::HeatSumQueue()
{
    _sumPts.clear();
    _sumNext = 0;
    if (!Flee2() || _hot.Empty() || _people.empty())
        return;
    const int lw = (_hot.Width() + 1) / 2, lh = (_hot.Height() + 1) / 2;
    _sumSeen.assign(static_cast<std::size_t>(lw) * static_cast<std::size_t>(lh), 0);
    const int reach = static_cast<int>(std::ceil(kSumNearM / kSumLatticeM));
    const float r2 = (kSumNearM + 0.5f * kSumLatticeM) * (kSumNearM + 0.5f * kSumLatticeM);
    for (const auto& kv : _people)
    {
        const PersonBurn& pb = kv.second;
        if (!pb.ai)
            continue;
        const int ci = static_cast<int>(std::floor((pb.x - _hot.X0()) / kSumLatticeM));
        const int cj = static_cast<int>(std::floor((pb.z - _hot.Z0()) / kSumLatticeM));
        for (int dj = -reach; dj <= reach; ++dj)
            for (int di = -reach; di <= reach; ++di)
            {
                const int i = ci + di, j = cj + dj;
                if (i < 0 || j < 0 || i >= lw || j >= lh)
                    continue;
                const float px = _hot.X0() + (static_cast<float>(i) + 0.5f) * kSumLatticeM;
                const float pz = _hot.Z0() + (static_cast<float>(j) + 0.5f) * kSumLatticeM;
                if ((px - pb.x) * (px - pb.x) + (pz - pb.z) * (pz - pb.z) > r2)
                    continue;
                std::uint8_t& seen = _sumSeen[static_cast<std::size_t>(j) * static_cast<std::size_t>(lw) + i];
                if (seen)
                    continue;
                seen = 1;
                // a block already all danger or flame: the sum can add nothing
                bool low = false;
                for (int b = 0; b < 4 && !low; ++b)
                {
                    const int ii = 2 * i + (b & 1), jj = 2 * j + (b >> 1);
                    if (ii < _hot.Width() && jj < _hot.Height() && _hot.CellClass(ii, jj) < HotClass::Danger)
                        low = true;
                }
                if (!low)
                    continue;
                if (_sumPts.size() >= static_cast<std::size_t>(kSumMaxSamples))
                {
                    _sumCapped++;
                    return;
                }
                _sumPts.emplace_back(px, pz);
            }
    }
}

void FireWorld::CookZonesBuild()
{
    s_cookZones.clear();
    if (!Flee2())
        return;
    for (const Wreck& w : _wrecks)
    {
        if (w.blastsDone >= w.tl.blasts || s_cookZones.size() >= static_cast<std::size_t>(kCookZonesMax))
            continue;
        float kg = 0.0f;
        for (int i = w.blastsDone; i < w.tl.blasts && i < kWreckBlastsMax; ++i)
            kg = std::max(kg, w.tl.blastKg[i]);
        if (kg <= 0.0f)
            continue;
        s_cookZones.push_back(CookZoneOf(w.x, w.z, kg, w.tl.ammoLoad ? kCookOffFragShare : kArmourCookOffFragShare));
    }
    if (s_cookZones.size() != _cookLogged)
    {
        _cookLogged = s_cookZones.size();
        for (const CookZone& c : s_cookZones)
            LOG_INFO(Script,
                     "UDFIRE;event=cookzone;x={:.1f};z={:.1f};kg={:.1f};danger={:.0f};caution={:.0f};n={};clock={:.1f}",
                     c.x, c.z, c.kg, c.dangerM, c.cautionM, s_cookZones.size(), _clock);
    }
}

bool FireWorld::HeatSumWork(Clock::time_point, double)
{
    const auto t0 = Clock::now();
    const HeatField& field = _heatShadow.Field();
    const std::size_t end = std::min(_sumPts.size(), _sumNext + static_cast<std::size_t>(kSumChunk));
    for (; _sumNext < end; ++_sumNext)
    {
        const float x = _sumPts[_sumNext].first, z = _sumPts[_sumNext].second;
        const HotClass c = ClassOfFlux(StandingFlux(field, x, z));
        _sumSamples++;
        if (c == HotClass::Cool)
            continue;
        const float h = 0.5f * kHotCellM;
        _hot.Raise(x - h, z - h, c);
        _hot.Raise(x + h, z - h, c);
        _hot.Raise(x - h, z + h, c);
        _hot.Raise(x + h, z + h, c);
        _sumRaised++;
    }
    const double ms = MsSince(t0);
    _sumMsSum += ms;
    _sumMsMax = std::max(_sumMsMax, ms);
    if (_sumNext < _sumPts.size())
        return false;
    _sumPts.clear();
    _sumNext = 0;
    _sumSteps++;
    ++s_hotGen;
    return true;
}

GroundKind FireWorld::GroundAt(float x, float z) const
{
    const float cellM = _grid->GetParams().cellM;
    const Cell* c = _grid->CellAtIndex(static_cast<std::int32_t>(std::floor(x / cellM)),
                                       static_cast<std::int32_t>(std::floor(z / cellM)));
    // (cells not looked at yet are taken as fuel, as HotMaskBuild does)
    if (!c || c->state == CellState::Unknown || c->state == CellState::Burning)
        return GroundKind::Fuel;
    if (c->state == CellState::Burnt)
        return GroundKind::Black;
    return c->model == 0 ? GroundKind::Bare : GroundKind::Fuel;
}

bool FireWorld::HeatWalledIn(Man* man, AIUnit* unit, float flux, Vector3& tgt, EscapeOption& pick, int& houseB,
                             int& houseK)
{
    const Vector3 pos = man->Position();
    const auto pit = _people.find(man);
    const BurnLedger now = pit != _people.end() ? pit->second.l : BurnLedger();
    const HeatField& field = _heatShadow.Field();
    const HotFlux look = [&field](float x, float z) { return StandingFlux(field, x, z); };
    const HotGround ground = [this](float x, float z) { return GroundAt(x, z); };
    const HotReach reach = [unit, pos](float x, float z) { return ReachNoFire(unit, pos, x, z); };
    constexpr int kLegMax = 32;
    const float stepSec = 2.0f / kHeatRunMps;
    EscapeOption opts[4];
    int n = 0;
    // into the black
    opts[n++] = BestThroughBlack(_hot, pos.X(), pos.Z(), now, kHeatRunMps, look, ground, kBlackFluxLooks, reach);
    // staying on the burnt (or bare) ground he stands on
    if (ground(pos.X(), pos.Z()) != GroundKind::Fuel)
    {
        EscapeOption o;
        o.kind = EscapeKind::Stay;
        o.x = pos.X();
        o.z = pos.Z();
        o.dose = WalkDoseOf(now, nullptr, 0, stepSec, flux, kStaySec);
        opts[n++] = o;
    }
    // a shelter's dose: the leg there, then the stay; kept when the least of
    // its kind so far and he can reach it (a few tries)
    EscapeOption house, wall;
    int tries = 0;
    houseB = houseK = -1;
    const auto consider = [&](EscapeOption o, float stay, float staySec, int bi, int k)
    {
        float q[kLegMax];
        int looks = 24;
        const int m = LegFlux(_hot, pos.X(), pos.Z(), o.x, o.z, look, looks, q, kLegMax, o.flameM);
        o.distM = std::sqrt((o.x - pos.X()) * (o.x - pos.X()) + (o.z - pos.Z()) * (o.z - pos.Z()));
        o.dose = WalkDoseOf(now, q, m, stepSec, stay, staySec);
        EscapeOption& best = o.kind == EscapeKind::House ? house : wall;
        const EscapeOption pair[2] = {best, o};
        if (LeastDose(pair, 2) != 1 || tries >= 2 * kRefugeReachChecks)
            return;
        ++tries;
        if (!reach(o.x, o.z))
            return;
        best = o;
        if (o.kind == EscapeKind::House)
        {
            houseB = bi;
            houseK = k;
        }
    };
    // inside a stone house not burning: its house position nearest him
    for (int bi = 0; bi < static_cast<int>(_bld.size()); ++bi)
    {
        const Building& b = _bld[static_cast<std::size_t>(bi)];
        if (!b.obj || b.live || b.destroyed || b.catchAt >= 0.0 || b.shellStage >= 0 ||
            b.Gap(pos.X(), pos.Z()) > kShelterMaxM)
            continue;
        if (b.kind != BuildingKind::StoneHouse && b.kind != BuildingKind::Masonry && b.kind != BuildingKind::Church &&
            b.kind != BuildingKind::Never)
            continue;
        const IPaths* ip = b.obj->GetIPaths();
        if (!ip || ip->NPos() <= 0 || !dyn_cast<EntityAI>(b.obj))
            continue;
        EscapeOption o;
        o.kind = EscapeKind::House;
        int k = -1;
        float bestD = 1e30f;
        for (int p = 0; p < ip->NPos() && p < 16; ++p)
        {
            const Vector3 hp = ip->GetPosition(ip->GetPos(p));
            const float d = (hp.X() - pos.X()) * (hp.X() - pos.X()) + (hp.Z() - pos.Z()) * (hp.Z() - pos.Z());
            if (d < bestD)
            {
                bestD = d;
                k = p;
                o.x = hp.X();
                o.z = hp.Z();
            }
        }
        if (k >= 0)
            consider(o, kHouseInsideKwM2, kHouseStaySec, bi, k);
    }
    // behind a stone wall (the occluders WallPieceOf knows, 0.9 to 2.4 m):
    // on its far side from the flame nearest it, at its point nearest him
    if (GLandscape)
    {
        const int gx = static_cast<int>(std::floor(pos.X() * InvLandGrid));
        const int gz = static_cast<int>(std::floor(pos.Z() * InvLandGrid));
        for (int cz = gz - 1; cz <= gz + 1; ++cz)
            for (int cx = gx - 1; cx <= gx + 1; ++cx)
            {
                if (!InRange(cz, cx))
                    continue;
                const ObjectList& list = GLandscape->GetObjects(cz, cx);
                for (int i = 0; i < list.Size(); ++i)
                {
                    Object* obj = list[i];
                    const LODShape* shape = obj ? obj->GetShape() : nullptr;
                    WallPiece wp;
                    if (!shape || shape->GetMapType() != MapFence || !WallPieceOf(obj, shape, wp) ||
                        wp.topM < kWallMinM || wp.topM > kWallMaxM)
                        continue;
                    const float sx = wp.x1 - wp.x0, sz = wp.z1 - wp.z0;
                    const float sl2 = std::max(sx * sx + sz * sz, 1e-4f);
                    const float t = std::clamp(((pos.X() - wp.x0) * sx + (pos.Z() - wp.z0) * sz) / sl2, 0.1f, 0.9f);
                    const float px = wp.x0 + sx * t, pz = wp.z0 + sz * t;
                    if ((px - pos.X()) * (px - pos.X()) + (pz - pos.Z()) * (pz - pos.Z()) > kShelterMaxM * kShelterMaxM)
                        continue;
                    float fx = 0.0f, fz = 0.0f;
                    if (!NearestFlame(_hot, px, pz, 60.0f, fx, fz))
                        continue;
                    float awx = px - fx, awz = pz - fz;
                    const float al = std::max(std::sqrt(awx * awx + awz * awz), 0.1f);
                    awx /= al;
                    awz /= al;
                    const float sl = std::sqrt(sl2);
                    float nx = -sz / sl, nz = sx / sl;
                    float facing = nx * awx + nz * awz;
                    if (facing < 0.0f)
                    {
                        nx = -nx;
                        nz = -nz;
                        facing = -facing;
                    }
                    if (facing < 0.3f)
                        continue; // the wall end-on to the fire shields nothing
                    EscapeOption o;
                    o.kind = EscapeKind::Wall;
                    o.x = px + nx * (wp.halfThickM + 0.8f);
                    o.z = pz + nz * (wp.halfThickM + 0.8f);
                    // the lee must not burn under him while he waits there
                    const float legSec =
                        std::sqrt((o.x - pos.X()) * (o.x - pos.X()) + (o.z - pos.Z()) * (o.z - pos.Z())) / kHeatRunMps;
                    if (ground(o.x, o.z) == GroundKind::Fuel && _hot.EtaAt(o.x, o.z) <= legSec + kWallStaySec)
                        continue;
                    consider(o, look(o.x, o.z) / kWallShield, kWallStaySec, -1, -1);
                }
            }
    }
    if (house.kind != EscapeKind::None)
        opts[n++] = house;
    if (wall.kind != EscapeKind::None)
        opts[n++] = wall;
    // (flee2) none of them inside a cook-off's lethal ground
    for (int k = 0; k < n; ++k)
        for (const CookZone& c : s_cookZones)
            if (InCookDanger(c, opts[k].x, opts[k].z))
                opts[k].kind = EscapeKind::None;
    const int i = LeastDose(opts, n);
    if (i < 0)
        return false;
    pick = opts[i];
    tgt = Vector3(pick.x, 0.0f, pick.z);
    if (pick.kind != EscapeKind::House)
        houseB = houseK = -1;
    _walledIn++;
    _walledKind[static_cast<int>(pick.kind) & 7]++;
    return true;
}

bool FireWorld::PanicRun(Vector3Par pos, float fx, float fz, float windX, float windZ, Vector3& tgt) const
{
    float ax = 0.0f, az = 0.0f;
    PanicBearing(pos.X(), pos.Z(), fx, fz, windX, windZ, ax, az);
    const float d0 = (pos.X() - fx) * (pos.X() - fx) + (pos.Z() - fz) * (pos.Z() - fz);
    const float angles[5] = {0.0f, 0.7f, -0.7f, 1.4f, -1.4f};
    for (float a : angles)
    {
        const float c = std::cos(a), sn = std::sin(a);
        const float dx = ax * c - az * sn, dz = ax * sn + az * c;
        const float ex = pos.X() + dx * kPanicFleeM, ez = pos.Z() + dz * kPanicFleeM;
        if ((ex - fx) * (ex - fx) + (ez - fz) * (ez - fz) <= d0)
            continue; // never toward the flame
        bool ok = true;
        for (float d = 8.0f; d <= kPanicFleeM && ok; d += 8.0f)
        {
            const float px = pos.X() + dx * d, pz = pos.Z() + dz * d;
            ok = _hot.ClassAt(px, pz) <= HotClass::Caution;
        }
        if (!ok || _hot.ClassAt(ex, ez) != HotClass::Cool || _hot.EtaAt(ex, ez) < kHotNoEta)
            continue;
        tgt = Vector3(ex, 0.0f, ez);
        return true;
    }
    return false;
}

void FireWorld::PanicFarther(Vector3Par pos, Vector3& tgt) const
{
    float dx = tgt.X() - pos.X(), dz = tgt.Z() - pos.Z();
    const float l = std::sqrt(dx * dx + dz * dz);
    if (l < 4.0f || l >= kPanicFleeM)
        return;
    dx /= l;
    dz /= l;
    float far = l;
    for (float d = l + 8.0f; d <= kPanicFleeM + 1e-3f; d += 8.0f)
    {
        const float px = pos.X() + dx * d, pz = pos.Z() + dz * d;
        if (_hot.ClassAt(px, pz) != HotClass::Cool || _hot.EtaAt(px, pz) < kHotNoEta)
            break;
        far = d;
    }
    tgt = Vector3(pos.X() + dx * far, 0.0f, pos.Z() + dz * far);
}

bool FireWorld::HeatPanicHold(Man* man, AIUnit* unit)
{
    const auto it = _panic.find(man);
    if (it == _panic.end())
        return false;
    if (it->second.man.GetLink() != man)
    {
        _panic.erase(it);
        return false;
    }
    const PanicMan& p = it->second;
    const Vector3 pos = man->Position();
    float fx = 0.0f, fz = 0.0f;
    // calm again: no flame near him for a while (HeatRejoin brings him back)
    if (_clock - p.at >= kPanicHoldSec && !NearestFlame(_hot, pos.X(), pos.Z(), kPanicCalmM, fx, fz))
        return false;
    // his place no longer safe: he runs again
    if (_hot.ClassAt(p.tx, p.tz) != HotClass::Cool || _hot.EtaAt(p.tx, p.tz) < kHotNoEta)
        return false;
    AISubgroup* sub = unit->GetSubgroup();
    const Command* cmd = sub ? sub->GetCommand() : nullptr;
    if (cmd && cmd->_message == Command::Move)
    {
        const float dx = cmd->_destination.X() - p.tx, dz = cmd->_destination.Z() - p.tz;
        if (dx * dx + dz * dz < 25.0f)
            return true; // on his way there
        // an order of his own back toward the flame while it is near: he runs again
        if (NearestFlame(_hot, cmd->_destination.X(), cmd->_destination.Z(), kPanicCalmM, fx, fz))
            return false;
    }
    return true;
}

void FireWorld::HeatStratCheck(AIUnit* unit)
{
    if (!GLandscape || _hot.Empty() || !HotGroundLive())
        return;
    const AIUnit::PlanningMode mode = unit->GetPlanningMode();
    if (mode != AIUnit::LeaderPlanned && mode != AIUnit::VehiclePlanned)
        return;
    const IAIPathPlanner& pl = unit->GetPlanner();
    if (pl.IsSearching() || pl.GetPlanSize() < 2)
        return;
    StratSeen& seen = _stratSeen[unit];
    if (_clock - seen.at < kStratCheckSec)
        return;
    seen.at = _clock;
    const float fieldM = GLandscape->GetLandGrid();
    float extra = 0.0f, worst = 1.0f;
    for (int i = std::max(pl.FindBestIndex(unit->Position()), 0); i < pl.GetPlanSize(); ++i)
    {
        Vector3 p;
        pl.GetPlanPosition(i, p);
        const float f = HotFieldCost(static_cast<int>(std::floor(p.X() / fieldM)),
                                     static_cast<int>(std::floor(p.Z() / fieldM)), fieldM);
        extra += f - 1.0f;
        worst = std::max(worst, f);
    }
    const float was = seen.extra;
    seen.extra = extra;
    if (extra <= was + kStratReplanRise || worst < kStratReplanField)
        return;
    unit->SetWantedPosition(unit->GetWantedPosition(), mode, true);
    _stratReplans++;
    const Vector3 at = unit->Position();
    LOG_INFO(Script,
             "UDFIRE;event=heatreplan;id={};x={:.1f};z={:.1f};extra={:.1f};was={:.1f};worst={:.1f};clock={:.1f}",
             (const char*)unit->GetDebugName(), at.X(), at.Z(), extra, was, worst, _clock);
}

void FireWorld::HeatFleeCost()
{
    if (_clock - _fleeCostAt < 10.0)
        return;
    _fleeCostAt = _clock;
    LOG_INFO(Script,
             "UDFIRE;event=fleecost;sumsteps={};samples={};raised={};capped={};summs={:.4f};summsmax={:.3f};walled={};"
             "black={};stay={};house={};wall={};panicked={};broke={};replans={};reachno={};decides={};decidems={:.4f};"
             "decidemsmax={:.3f};fieldbuilds={};fieldmsmax={:.3f};cookzones={};clock={:.1f}",
             _sumSteps, _sumSamples, _sumRaised, _sumCapped, _sumSteps ? _sumMsSum / _sumSteps : 0.0, _sumMsMax,
             _walledIn, _walledKind[1], _walledKind[2], _walledKind[3], _walledKind[4], _panicked, _broke,
             _stratReplans, s_reachNo, _decides, _decides ? _decideMsSum / _decides : 0.0, _decideMsMax,
             s_hotFieldBuilds, s_hotFieldMsMax, s_cookZones.size(), _clock);
    _sumMsSum = _sumMsMax = _decideMsSum = _decideMsMax = 0.0;
    _decides = 0;
    s_hotFieldBuilds = 0;
    s_hotFieldMsMax = 0.0;
    _sumSteps = _sumSamples = _sumRaised = _sumCapped = 0;
    s_reachNo = 0;
}

void FireWorld::HeatOverlayDraw()
{
    // (debug) a sphere a patch and a probe: blue under kOverlayYellowKwM2,
    // yellow to kOverlayRedKwM2, red over
    if (!GLOB_SCENE || !GLandscape || !_heat)
        return;
    LODShapeWithShadow* sphere = GLOB_SCENE->Preloaded(SphereModel);
    if (!sphere)
        return;
    auto put = [&](const HeatOverlayPoint& p)
    {
        const Color col = p.q > kOverlayRedKwM2       ? Color(1.0f, 0.1f, 0.05f)
                          : p.q >= kOverlayYellowKwM2 ? Color(1.0f, 0.9f, 0.1f)
                                                      : Color(0.15f, 0.35f, 1.0f);
        GLOB_SCENE->DrawDiagModel(Vector3(p.x, p.y, p.z), sphere, p.sizeM, PackedColor(col));
    };
    for (const HeatOverlayPoint& p : _heatPts)
        put(p);
    for (const HeatOverlayPoint& p : _heatGround)
        put(p);
}

// --- script commands -------------------------------------------------------

bool ReadXZ(GameValuePar v, float& x, float& z, float* r)
{
    if (v.GetType() != GameArray)
        return false;
    const GameArrayType& a = v;
    if (a.Size() < 2 || a[0].GetType() != GameScalar || a[1].GetType() != GameScalar)
        return false;
    x = a[0];
    // [x, z] or a position [x, z, y] / [x, y, z]: Arma positions are [x, z(north), y(up)].
    z = a[1];
    if (r && a.Size() >= 3 && a[2].GetType() == GameScalar)
        *r = a[2];
    return true;
}

// fireSpreadIgnite [x, z] (a point), [x, z, r] (an area) or [[x0, z0], [x1,
// z1]] (a line; kMatureLineM or longer starts at its equilibrium rate).
GameValue FireSpreadIgnite(const GameState* state, GameValuePar oper1)
{
    float x = 0.0f, z = 0.0f, r = 0.0f;
    if (oper1.GetType() == GameArray)
    {
        const GameArrayType& a = oper1;
        float x1 = 0.0f, z1 = 0.0f;
        if (a.Size() == 2 && ReadXZ(a[0], x, z, nullptr) && ReadXZ(a[1], x1, z1, nullptr))
        {
            const int n = FireWorld::Get().Ensure().IgniteLine(x, z, x1, z1);
            LOG_INFO(Script, "UDFIRE;event=ignite_line;x0={:.1f};z0={:.1f};x1={:.1f};z1={:.1f};cells={}", x, z, x1, z1,
                     n);
            return GameValue(static_cast<float>(n));
        }
    }
    if (!ReadXZ(oper1, x, z, &r))
        return GameValue(0.0f);
    FireGrid& g = FireWorld::Get().Ensure();
    const int n = r > 0.0f ? g.IgniteArea(x, z, r) : (g.Ignite(x, z) ? 1 : 0);
    LOG_INFO(Script, "UDFIRE;event=ignite;x={:.1f};z={:.1f};r={:.1f};cells={}", x, z, r, n);
    return GameValue(static_cast<float>(n));
}

// (ex, a test aid) fireSpreadBlast [x, z, kg, shaped, incendiary]: a
// detonation of kg TNT (default 0.83, a mortar round's) on the ground at (x, z),
// shaped (1) or not (0, the default), an incendiary (1) or not: what it lights
// (NotifyBlastAt; no damage, no sound, no flash). The points it lit (0 none, or
// the fire is off).
GameValue FireSpreadBlast(const GameState* state, GameValuePar oper1)
{
    float x = 0.0f, z = 0.0f;
    if (!GLandscape || !ReadXZ(oper1, x, z, nullptr))
        return GameValue(0.0f);
    const GameArrayType& a = oper1;
    auto num = [&](int i, float def)
    { return a.Size() > i && a[i].GetType() == GameScalar ? static_cast<float>(a[i]) : def; };
    const int before = FireWorld::Get().PendingIgnitions();
    NotifyBlastAt(Vector3(x, GLandscape->SurfaceY(x, z), z), std::max(num(2, 0.83f), 0.0f), num(3, 0.0f) > 0.5f,
                  num(4, 0.0f) > 0.5f);
    return GameValue(static_cast<float>(FireWorld::Get().PendingIgnitions() - before));
}

// fireSpreadSet [name, value]: "m1h" (fine fuel moisture, fraction), "mlive",
// "wind" ([x, z] m/s: a 10 m wind instead of the weather's; [] gives it
// back), "flames" and "smoke" (puffs a second), "buildup" (per minute),
// "wander" (the wind's swing, deg), "heat" (true or false: the physics
// plan's master switch, Params::heat), "crown" (true or false: the crown
// round's switch, Params::crown); (dynamic moisture) "moisture"
// ("model" or "fixed"; "m1h" and "mlive" pin "fixed"), "day" ("auto",
// "typical", "worst", "damp": a test override), "mclasses" (1 or 0), and the
// test aid "steps" (grid steps a frame at most).
GameValue FireSpreadSet(const GameState* state, GameValuePar oper1)
{
    if (oper1.GetType() != GameArray)
        return GameValue(false);
    const GameArrayType& a = oper1;
    if (a.Size() < 2 || a[0].GetType() != GameString)
        return GameValue(false);
    const RString name = a[0];
    FireWorld& w = FireWorld::Get();
    w.Ensure();
    if (!strcmpi(name, "wind"))
    {
        float x = 0.0f, z = 0.0f;
        if (ReadXZ(a[1], x, z, nullptr))
            w.SetWindOverride(true, x, z);
        else
            w.SetWindOverride(false, 0.0f, 0.0f);
        return GameValue(true);
    }
    if (!strcmpi(name, "heat"))
    {
        // The physics plan's master switch (Params::heat; true or 1 on,
        // false or 0 off; POSEIDON_XP_FIRESPREAD_HEAT), default on
        bool on = false;
        if (a[1].GetType() == GameBool)
            on = static_cast<GameBoolType>(a[1]);
        else if (a[1].GetType() == GameScalar)
            on = static_cast<float>(a[1]) > 0.5f;
        else
            return GameValue(false);
        w.SetHeat(on);
        LOG_INFO(Script, "UDFIRE;event=heat;on={}", on ? 1 : 0);
        return GameValue(true);
    }
    if (!strcmpi(name, "crown"))
    {
        // The crown round's switch (Params::crown; true or 1 on, false or 0
        // off; POSEIDON_XP_FIRESPREAD_CROWN), default on. Set it before
        // lighting (after a fireSpreadClear): classified cells keep their
        // crown bases.
        bool on = false;
        if (a[1].GetType() == GameBool)
            on = static_cast<GameBoolType>(a[1]);
        else if (a[1].GetType() == GameScalar)
            on = static_cast<float>(a[1]) > 0.5f;
        else
            return GameValue(false);
        w.SetCrown(on);
        LOG_INFO(Script, "UDFIRE;event=crown;on={}", on ? 1 : 0);
        return GameValue(true);
    }
    if (!strcmpi(name, "stand"))
    {
        // The crown round 2's closed stand switch (Params::stand; true or 1
        // on, false or 0 off; POSEIDON_XP_FIRESPREAD_STAND), default on.
        bool on = false;
        if (a[1].GetType() == GameBool)
            on = static_cast<GameBoolType>(a[1]);
        else if (a[1].GetType() == GameScalar)
            on = static_cast<float>(a[1]) > 0.5f;
        else
            return GameValue(false);
        w.SetStand(on);
        LOG_INFO(Script, "UDFIRE;event=stand;on={}", on ? 1 : 0);
        return GameValue(true);
    }
    if (!strcmpi(name, "quality"))
    {
        // (crown round 3) the fire's quality (FireWorld::SetQuality: 0 low,
        // 1 medium, 2 high; POSEIDON_XP_FIRESPREAD_QUALITY), default high
        if (a[1].GetType() != GameScalar)
            return GameValue(false);
        w.SetQuality(static_cast<float>(a[1]));
        LOG_INFO(Script, "UDFIRE;event=quality;q={}", w.Quality());
        return GameValue(true);
    }
    if (!strcmpi(name, "moisture") || !strcmpi(name, "day"))
    {
        // (dynamic moisture) ["moisture", "model" | "fixed"]: the field (with
        // the heat switch on) or the fixed moisture; ["day", "auto" |
        // "typical" | "worst" | "damp"]: a test override of the day the
        // weather gives (auto: from the weather)
        if (a[1].GetType() != GameString)
            return GameValue(false);
        const RString v = a[1];
        if (!strcmpi(name, "moisture"))
        {
            if (!strcmpi(v, "fixed"))
                w.PinMoisture(true);
            else if (!strcmpi(v, "model"))
                w.PinMoisture(false);
            else
                return GameValue(false);
        }
        else
        {
            int d = -2;
            if (!strcmpi(v, "auto"))
                d = -1;
            else if (!strcmpi(v, "typical"))
                d = static_cast<int>(FireDay::Typical);
            else if (!strcmpi(v, "worst"))
                d = static_cast<int>(FireDay::Worst);
            else if (!strcmpi(v, "damp"))
                d = static_cast<int>(FireDay::Damp);
            if (d < -1)
                return GameValue(false);
            w.Driver().SetDayOverride(d);
        }
        LOG_INFO(Script, "UDFIRE;event=moistureset;name={};value={};model={}", static_cast<const char*>(name),
                 static_cast<const char*>(v), w.MoistureModel() ? 1 : 0);
        return GameValue(true);
    }
    if (!strcmpi(name, "heatOverlay"))
    {
        // (physics plan, Phase 0 step 4) the debug heat overlay: true or 1
        // on (its ground probes ahead of the camera), [x, z] on round there,
        // false or 0 off
        float x = 0.0f, z = 0.0f;
        if (a[1].GetType() == GameBool)
            w.SetHeatOverlay(static_cast<GameBoolType>(a[1]));
        else if (a[1].GetType() == GameScalar)
            w.SetHeatOverlay(static_cast<float>(a[1]) > 0.5f);
        else if (ReadXZ(a[1], x, z, nullptr))
            w.SetHeatOverlay(true, true, x, z);
        else
            return GameValue(false);
        LOG_INFO(Script, "UDFIRE;event=heatoverlay;on={};x={:.1f};z={:.1f}", w.HeatOverlayOn() ? 1 : 0, x, z);
        return GameValue(true);
    }
    if (a[1].GetType() != GameScalar)
        return GameValue(false);
    const float v = a[1];
    Moisture& m = w.MoistureRef();
    if (!strcmpi(name, "m1h"))
    {
        m.m1h = v;
        m.m10h = v + 0.01f;
        m.m100h = v + 0.02f;
        w.PinMoisture(true); // (dynamic moisture) a set moisture is a fixed one
    }
    else if (!strcmpi(name, "mlive"))
    {
        m.mLive = v;
        w.PinMoisture(true);
    }
    else if (!strcmpi(name, "mclasses"))
    {
        // (dynamic moisture) 1: the 153 aspect, slope, shade and topography
        // classes (the default); 0: one class for the whole map
        w.Driver().SetPerClass(v > 0.5f);
        LOG_INFO(Script, "UDFIRE;event=moistureset;name=mclasses;value={}", v > 0.5f ? 1 : 0);
        return GameValue(true);
    }
    else if (!strcmpi(name, "steps"))
    {
        // (TEST AID, stats runs only) the most grid steps one frame runs
        // (Params::maxStepsPerTick, 2 by default), so a run at a high setAccTime
        // keeps the fire's whole time
        w.Grid()->SetMaxStepsPerTick(static_cast<int>(v));
        LOG_INFO(Script, "UDFIRE;event=steps;max={}", static_cast<int>(v));
        return GameValue(true);
    }
    else if (!strcmpi(name, "holdrate"))
    {
        // (TEST AID, p14 game takes) the holdovers' relight hazard times v
        w.Grid()->SetHoldoverRelightK(v);
        LOG_INFO(Script, "UDFIRE;event=holdrate;k={:.2f}", v);
        return GameValue(true);
    }
    else if (!strcmpi(name, "holdover"))
    {
        // (TEST AID, p14 before and after takes) smoulder holdovers on (the
        // default with heat on) or off, FireSpread.hpp Params::holdovers
        w.Grid()->SetHoldovers(v > 0.5f);
        LOG_INFO(Script, "UDFIRE;event=holdoverset;on={}", v > 0.5f ? 1 : 0);
        return GameValue(true);
    }
    else if (!strcmpi(name, "dormretry"))
    {
        // (TEST AID, p6b timing runs) how often a dormant edge retries (s;
        // 0: every step, as p6), FireSpread.hpp kDormantRetrySec
        w.Grid()->SetDormantRetrySec(v);
        LOG_INFO(Script, "UDFIRE;event=dormretry;sec={:.2f}", v);
        return GameValue(true);
    }
    else if (!strcmpi(name, "flames"))
        w.SetBudgets(v, EnvFloat("POSEIDON_XP_FIRESPREAD_SMOKE", 16.0f));
    else if (!strcmpi(name, "smoke"))
        w.SetBudgets(EnvFloat("POSEIDON_XP_FIRESPREAD_FLAMES", 60.0f), v);
    else if (!strcmpi(name, "buildup"))
    {
        // The build-up's rate (per minute; 0: none), FireSpread.hpp kBuildUpPerMin.
        w.Grid()->SetBuildUpPerMin(v);
        return GameValue(true);
    }
    else if (!strcmpi(name, "objtime"))
    {
        // (buildings builder) a test aid: the object fires' clocks this many
        // times faster (1 real time; POSEIDON_XP_FIRESPREAD_OBJTIME)
        w.SetObjTime(v);
        return GameValue(true);
    }
    else if (!strcmpi(name, "tankcatch"))
    {
        // (step 13) a test aid: with the heat physics on, a tank a blast's
        // fragments holed catches at once (1), or by its roll (0, the default)
        w.SetTankCatch(v > 0.5f);
        return GameValue(true);
    }
    else if (!strcmpi(name, "plantmax"))
    {
        // (end-state agent) a test aid: the plant table's largest size
        w.SetPlantMax(static_cast<int>(v));
        return GameValue(true);
    }
    else if (!strcmpi(name, "bseed"))
    {
        // (buildings builder) the buildings' draws' seed (repeated trials);
        // (followups) fixed from now on, a negative one hands it back to the
        // game (a new one each game, one now)
        s_bldSeedFixed = v >= 0.0f;
        if (s_bldSeedFixed)
        {
            s_bldRunSeed = static_cast<std::uint32_t>(v);
            LOG_INFO(Script, "UDFIRE;event=bseed;seed={};fixed=1", s_bldRunSeed);
        }
        else
            RollBuildingRunSeed();
        return GameValue(true);
    }
    else if (!strcmpi(name, "keeppass"))
    {
        // (smoketrim) a test aid: the world pass's set-up kept (1, the
        // default) or done again (0) at each return from the screen pass
        s_keepPass = v > 0.5f;
        LOG_INFO(Script, "UDFIRE;event=keeppass;on={}", s_keepPass ? 1 : 0);
        return GameValue(true);
    }
    else if (!strcmpi(name, "wreckglow"))
    {
        // (followups) a test aid: the wrecks' hot shell glow's light this
        // many times its own (WreckGlowTestScale; 1 its own)
        s_wreckGlowScale = std::max(v, 0.0f);
        LOG_INFO(Script, "UDFIRE;event=wreckglow;scale={:.3f}", s_wreckGlowScale);
        return GameValue(true);
    }
    else if (!strcmpi(name, "wander"))
    {
        // The wind's wander (deg, standard deviation over minutes; 0: a fixed
        // wind), FireSpread.hpp kWindWanderDeg.
        w.SetWander(v);
        return GameValue(true);
    }
    else
        return GameValue(false);
    w.Grid()->SetMoisture(m);
    return GameValue(true);
}

// (buildings builder) fireSpreadBuilding [[x, z], "state" | "ignite" | "igniteroof"]:
// the building nearest (x, z) (within 30 m): its kind, box, fire and look
// now as a string; "ignite" sets it alight now (its first flame inside:
// room first; "igniteroof" in its roof), a test aid.
GameValue FireSpreadBuildingCmd(const GameState* state, GameValuePar oper1)
{
    if (oper1.GetType() != GameArray)
        return GameValue("none");
    const GameArrayType& a = oper1;
    float x = 0.0f, z = 0.0f;
    if (a.Size() < 1 || !ReadXZ(a[0], x, z, nullptr))
        return GameValue("none");
    RString mode = a.Size() > 1 && a[1].GetType() == GameString ? RString(a[1]) : RString("state");
    const bool ignite = !strcmpi(mode, "ignite") || !strcmpi(mode, "igniteroof");
    const std::string r = FireWorld::Get().BuildingCmd(x, z, ignite, !strcmpi(mode, "igniteroof"));
    return GameValue(RString(r.c_str()));
}
// fireSpreadBuildingTime [[x, z], "tb" | "flash" | "spread" | "collapse" | "floor" | "down"]:
// the building nearest (x, z): its fire's clock or a moment of its timeline (s), a test aid for the scenes.
GameValue FireSpreadBuildingTimeCmd(const GameState* state, GameValuePar oper1)
{
    if (oper1.GetType() != GameArray)
        return GameValue(-1.0f);
    const GameArrayType& a = oper1;
    float x = 0.0f, z = 0.0f;
    if (a.Size() < 2 || !ReadXZ(a[0], x, z, nullptr) || a[1].GetType() != GameString)
        return GameValue(-1.0f);
    const RString what = a[1];
    return GameValue(FireWorld::Get().BuildingTime(x, z, what));
}
// fireSpreadBuildings [x, z, r]: registers the buildings within r of (x, z)
// (each logged: UDFIRE;event=building) and counts them by kind.
GameValue FireSpreadBuildingsCmd(const GameState* state, GameValuePar oper1)
{
    float x = 0.0f, z = 0.0f, r = 0.0f;
    if (!ReadXZ(oper1, x, z, &r))
        return GameValue("none");
    const std::string s = FireWorld::Get().BuildingsScan(x, z, std::max(r, 1.0f));
    return GameValue(RString(s.c_str()));
}

GameValue FireSpreadStats(const GameState* state)
{
    return GameValue(RString(FireWorld::Get().StatsLine().c_str()));
}

GameValue FireSpreadClear(const GameState* state)
{
    FireWorld::Get().Clear();
    return GameValue(true);
}

// fireSpreadFuel [x, z]: the Anderson fuel model there, 100 added under a
// canopy, 1000 more when a conifer (the kind that torches) stands there (debug).
GameValue FireSpreadFuel(const GameState* state, GameValuePar oper1)
{
    float x = 0.0f, z = 0.0f, logIt = 0.0f;
    if (!ReadXZ(oper1, x, z, &logIt))
        return GameValue(-1.0f);
    // (physics step 7, debug) [x, z, 1]: the fuel there in both modes logged
    // (UDFIRE;event=fuelprobe)
    if (logIt > 0.5f)
        FireWorld::Get().LogFuelProbe(x, z);
    const Fuel f = FireWorld::Get().FuelProbe(x, z);
    return GameValue(static_cast<float>(f.model + (f.canopy ? 100 : 0) +
                                        (f.canopy && f.conifer && f.treeHeightM > 0.0f ? 1000 : 0)));
}

// fireSpreadSight [[x, y, z], [x, y, z]] (ASL, engine order x, up, z): smoke transmittance (debug).
GameValue FireSpreadSightCmd(const GameState* state, GameValuePar oper1)
{
    if (oper1.GetType() != GameArray)
        return GameValue(1.0f);
    const GameArrayType& a = oper1;
    if (a.Size() < 2 || a[0].GetType() != GameArray || a[1].GetType() != GameArray)
        return GameValue(1.0f);
    const GameArrayType& p = a[0];
    const GameArrayType& q = a[1];
    if (p.Size() < 3 || q.Size() < 3)
        return GameValue(1.0f);
    const Vector3 from(static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2]));
    const Vector3 to(static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2]));
    return GameValue(SmokeSight(from, to));
}

// fireSpreadCell [x, z] (debug, the flame measurements): the cell there as
// "state=..;model=..;tree=..;shrub=..;flameMax=..;flame=..;torch=..;torchMax=..;torchAge=.." (m, s).
GameValue FireSpreadCell(const GameState* state, GameValuePar oper1)
{
    float x = 0.0f, z = 0.0f;
    FireGrid* g = FireWorld::Get().Grid();
    BurningView v;
    CellState st = CellState::Unknown;
    float detail = 0.0f;
    if (!g || !ReadXZ(oper1, x, z, &detail) || !g->ViewAt(x, z, v, &st))
        return GameValue("state=none");
    // [x, z, 1] (debug): the model's own cell (its head cache, loss, cover,
    // moisture class, clocks and anchor)
    if (detail > 0.5f)
    {
        const float cm = g->GetParams().cellM;
        const Cell* c = g->CellAtIndex(static_cast<std::int32_t>(std::floor(x / cm)),
                                       static_cast<std::int32_t>(std::floor(z / cm)));
        if (c)
        {
            char d[640];
            std::snprintf(d, sizeof(d),
                          "state=%d;model=%d;mcls=%d;m1h=%.3f;cover=%.2f;hRate=%.4f;hBack=%.4f;hLoss=%.4f;hLB=%.2f;"
                          "hDir=%.2f,%.2f;fuelK=%.2f;ign=%.2f;entry=%.2f;centre=%.2f;age0=%.1f;cross=%.2f;rate=%.4f;"
                          "flameSec=%.1f;I=%.1f;dorm=%.2f;wake=%.2f;refused=%d;road=%.2f;anc=%.2f,%.2f,%.2f,%.2f,%.1f;"
                          "t=%.2f;hCrown=%.4f;crownRun=%d;torching=%d;cbh=%.2f;cbd=%.3f;conifer=%d/%d",
                          static_cast<int>(c->state), static_cast<int>(c->model), static_cast<int>(c->mclass),
                          g->MoistureOf(*c).m1h, c->cover, c->hRate, c->hBack, c->hLoss, c->hLB, c->hDirX, c->hDirZ,
                          c->fuelK, c->igniteTime, c->entryTime, c->centreTime, c->fireAge0, c->crossSec, c->rateMps,
                          c->flameSec, c->intensityKwM, c->dormantSince, c->wakeT, static_cast<int>(c->refusedDirs),
                          c->roadHalfM, c->anchor.cx, c->anchor.cz, c->anchor.halfM, c->anchor.t, c->anchor.age,
                          g->GetStats().simTime, c->hCrown, c->crownRun ? 1 : 0, c->torching ? 1 : 0, c->canopyBaseM,
                          c->canopyBulk, c->conifer ? 1 : 0, c->canopyConifer ? 1 : 0);
            return GameValue(RString(d));
        }
    }
    char buf[256];
    std::snprintf(
        buf, sizeof(buf),
        "state=%d;model=%d;tree=%.2f;shrub=%.2f;flameMax=%.2f;flame=%.2f;torch=%.2f;torchMax=%.2f;torchAge=%.1f",
        static_cast<int>(st), static_cast<int>(v.model), v.treeH, v.shrubH, v.flameMaxM, v.flameM, v.torchM,
        v.torchMaxM, v.torchAge);
    return GameValue(RString(buf));
}

// fireSpreadTree [x, z] (debug): the height (m) of the tallest tree standing
// in the 8 m cell round the point, as the fire's fuel sees it (0: none).
GameValue FireSpreadTree(const GameState* state, GameValuePar oper1)
{
    float x = 0.0f, z = 0.0f;
    if (!ReadXZ(oper1, x, z, nullptr))
        return GameValue(0.0f);
    const float cell = 8.0f;
    const Fuel f =
        FireWorld::Get().FuelProbe((std::floor(x / cell) + 0.5f) * cell, (std::floor(z / cell) + 0.5f) * cell);
    return GameValue(f.treeHeightM);
}

// fireSpreadPlants [x, z, r] (debug): every tree, small tree and bush within
// r metres (default 30, at most kPlantsMax of them), as
// "kind:shape:height:x:z:radius:model;..." with kind tree, small or bush,
// height and radius (its shape's vertical and horizontal extent, scaled) in
// metres, and the fuel model of the 8 m cell it stands in (100 added under a
// canopy, as fireSpreadFuel). Each is logged too (UDFIRE;event=plant), the
// list being longer than a script's string can carry.
GameValue FireSpreadPlants(const GameState* state, GameValuePar oper1)
{
    constexpr int kPlantsMax = 240;
    float x = 0.0f, z = 0.0f, r = 30.0f;
    if (!ReadXZ(oper1, x, z, &r) || !GLandscape)
        return GameValue(RString(""));
    std::string out;
    int n = 0;
    const int gx0 = static_cast<int>(std::floor((x - r) * InvLandGrid)),
              gx1 = static_cast<int>(std::floor((x + r) * InvLandGrid));
    const int gz0 = static_cast<int>(std::floor((z - r) * InvLandGrid)),
              gz1 = static_cast<int>(std::floor((z + r) * InvLandGrid));
    for (int cz = gz0; cz <= gz1; ++cz)
        for (int cx = gx0; cx <= gx1; ++cx)
        {
            if (!InRange(cz, cx))
                continue;
            const ObjectList& list = GLandscape->GetObjects(cz, cx);
            for (int i = 0; i < list.Size() && n < kPlantsMax; ++i)
            {
                Object* obj = list[i];
                if (!obj || !obj->GetShape())
                    continue;
                const LODShape* shape = obj->GetShape();
                const MapType mt = shape->GetMapType();
                if (mt != MapTree && mt != MapSmallTree && mt != MapBush)
                    continue;
                const Vector3 pos = obj->Position();
                if ((pos.X() - x) * (pos.X() - x) + (pos.Z() - z) * (pos.Z() - z) > r * r)
                    continue;
                const float h = (shape->Max().Y() - shape->Min().Y()) * obj->Scale();
                const float rad = 0.25f *
                                  ((shape->Max().X() - shape->Min().X()) + (shape->Max().Z() - shape->Min().Z())) *
                                  obj->Scale();
                const float cell = 8.0f;
                const Fuel f = FireWorld::Get().FuelProbe((std::floor(pos.X() / cell) + 0.5f) * cell,
                                                          (std::floor(pos.Z() / cell) + 0.5f) * cell);
                char buf[256];
                std::snprintf(buf, sizeof(buf), "%s:%s:%.2f:%.1f:%.1f:%.2f:%d;",
                              mt == MapTree ? "tree" : (mt == MapSmallTree ? "small" : "bush"),
                              (const char*)shape->GetName(), h, pos.X(), pos.Z(), rad, f.model + (f.canopy ? 100 : 0));
                LOG_INFO(Script, "UDFIRE;event=plant;{}", buf);
                out += buf;
                ++n;
            }
        }
    return GameValue(RString(out.c_str()));
}

// (fire-objects, a test aid) fireSpreadWreck [x, z, class, dirDeg, fuel,
// ammo, ballR, firstJetSec]: a wreck's fire with no vehicle at (x, z)
// ("car", "truck", "tanker" or "armour"; facing dirDeg; its fuel burning (1,
// the default) or not (0); armour with ammunition (1) or not (with the blast
// realism: 1 a tank's gun propellant and machine guns, 2 small arms alone, an
// M113's, 3 an ammunition load, a truck's); its fireball's
// radius (m; -1 its class's own, the default; 0 none); armour's first
// propellant jet moved to firstJetSec, a filming aid (-1, the default: its
// own schedule); (step 13, heat on) a tanker's breach, holeMm: its effective
// fragment hole (mm; 0, the default: drawn, 1 to 2.5 h) or -1 ripped open).
// Its id (0: the fire is off).
GameValue FireSpreadWreck(const GameState* state, GameValuePar oper1)
{
    float x = 0.0f, z = 0.0f;
    if (!ReadXZ(oper1, x, z, nullptr))
        return GameValue(0.0f);
    const GameArrayType& a = oper1;
    WreckClass cls = WreckClass::Car;
    if (a.Size() >= 3 && a[2].GetType() == GameString)
    {
        const RString c = a[2];
        if (!strcmpi(c, "truck"))
            cls = WreckClass::Truck;
        else if (!strcmpi(c, "tanker"))
            cls = WreckClass::Tanker;
        else if (!strcmpi(c, "armour") || !strcmpi(c, "armor"))
            cls = WreckClass::Armour;
    }
    auto num = [&](int i, float def)
    { return a.Size() > i && a[i].GetType() == GameScalar ? static_cast<float>(a[i]) : def; };
    const float dir = num(3, 0.0f) * 0.01745329f;
    const bool fuel = num(4, 1.0f) > 0.5f;
    const int ammo = static_cast<int>(std::floor(num(5, 0.0f) + 0.5f));
    const float ballR = num(6, -1.0f), firstJet = num(7, -1.0f), holeMm = num(8, 0.0f);
    return GameValue(
        static_cast<float>(FireWorld::Get().AddTestWreck(x, z, cls, dir, fuel, ammo, ballR, firstJet, holeMm)));
}

// fireSpreadWrecks: the burning wrecks, ';' between them (WrecksLine).
GameValue FireSpreadWrecks(const GameState* state)
{
    return GameValue(RString(FireWorld::Get().WrecksLine().c_str()));
}

// fireSpreadState [x, z]: "none", "unburnt", "burning" or "burnt". (p6b,
// a measuring aid) [x, z, "drawn"]: "drawn" where the drawn burn has reached
// the point (FireGrid::DrawnAgeAt, the sub-cell front), else "none".
GameValue FireSpreadState(const GameState* state, GameValuePar oper1)
{
    float x = 0.0f, z = 0.0f;
    FireGrid* g = FireWorld::Get().Grid();
    if (!g || !ReadXZ(oper1, x, z, nullptr))
        return GameValue("none");
    {
        const GameArrayType& a = oper1;
        if (a.Size() >= 3 && a[2].GetType() == GameString && !strcmpi(RString(a[2]), "drawn"))
            return GameValue(g->DrawnAgeAt(x, z) >= 0.0f ? "drawn" : "none");
    }
    switch (g->StateAt(x, z))
    {
        case CellState::Unburnt:
            return GameValue("unburnt");
        case CellState::Burning:
            return GameValue("burning");
        case CellState::Burnt:
            return GameValue("burnt");
        default:
            return GameValue("none");
    }
}
} // namespace

// ---- (physics plan, Phase 0) the receptors' shadow-mode line (FireSpreadWorld.hpp) ----
std::string ReceptorEventLine(const ReceptorEvent& e)
{
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "UDFIRE;event=receptor;kind=%s;id=%d;patch=%d;x=%.1f;z=%.1f;q=%.2f;ftp=%.1f;ign=%.1f;pass=%.1f;"
                  "simt=%.1f",
                  e.kind ? e.kind : "none", e.id, e.patch, e.x, e.z, e.fluxKwM2, e.ftp, e.igniteSec, e.passSec,
                  e.simTime);
    std::string line = buf;
    if (e.what)
    {
        line += ";ev=";
        line += e.what;
        line += ";route=";
        line += e.route ? e.route : "-";
        line += ";side=";
        line += e.side ? e.side : "-";
    }
    return line;
}

// ---- Buildings (buildings builder): the pure laws (FireSpreadWorld.hpp) ----
BuildingKind BuildingKindOf(int mapType, const char* lowerName)
{
    const std::string n = lowerName ? lowerName : "";
    auto has = [&](const char* s) { return n.find(s) != std::string::npos; };
    // (Abel's: dumruina a ruin, garaz a concrete army garage, repair_center
    // a concrete workshop)
    if (mapType == 3 || has("bunk") || has("panel") || has("beton") || has("concrete") || has("hangar") ||
        has("silo") || has("ruin") || has("garaz") || has("repair"))
        return BuildingKind::Never;
    if (mapType == 6)
        return has("newplot") || has("statek_plot") || has("ohrad") || has("provizor") || has("zboren")
                   ? BuildingKind::Fence
                   : BuildingKind::Never;
    if (mapType == 4 || has("benzin") || has("pumpa") || has("fuel"))
        return BuildingKind::FuelStation;
    if (mapType == 1 || has("kostel") || has("church"))
        return BuildingKind::Church;
    if (mapType == 5 || has("nemocnic") || has("hospital"))
        return BuildingKind::Masonry;
    if (has("stodol") || has("seno") || has("senik") || has("barn") || has("stoh"))
        return BuildingKind::Barn;
    if (has("kulna") || has("bouda") || has("kurnik") || has("drevnik") || has("shed") || has("chata") ||
        has("plech") || has("dreven"))
        return BuildingKind::Shed;
    return BuildingKind::StoneHouse;
}

bool BuildingWallsStand(const char* lowerName)
{
    const std::string n = lowerName ? lowerName : "";
    return n.find("statek_kulna") != std::string::npos || n.find("stodol") != std::string::npos;
}

std::uint32_t BuildingRunSeedFor(std::uint32_t generation, bool deterministic, std::uint64_t entropy)
{
    // splitmix64 over the roll's number, with the clock's bits outside a
    // deterministic world
    std::uint64_t h = 0x9e3779b97f4a7c15ULL * (static_cast<std::uint64_t>(generation) + 1ULL);
    h ^= deterministic ? 0x51ed2701d3a7b6c5ULL : entropy * 0xbf58476d1ce4e5b9ULL;
    h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ULL;
    h = (h ^ (h >> 27)) * 0x94d049bb133111ebULL;
    h ^= h >> 31;
    return static_cast<std::uint32_t>(h ^ (h >> 32));
}

float BuildingDrawFor(std::uint32_t buildingSeed, int k, std::uint32_t runSeed)
{
    return Hash01(buildingSeed * 2654435761U + static_cast<std::uint32_t>(k) * 40503U + runSeed * 2246822519U + 17U);
}

float BuildingPassChance(BuildingKind kind, bool vegAgainst, float pig, float wind10)
{
    if (pig < kBuildingPigMin || kind == BuildingKind::Never)
        return 0.0f;
    float typical = vegAgainst ? 0.075f : 0.02f, worst = vegAgainst ? 0.30f : 0.10f;
    if (kind == BuildingKind::Shed || kind == BuildingKind::Fence)
    {
        typical = 0.15f;
        worst = 0.65f;
    }
    else if (kind == BuildingKind::Barn)
    {
        typical = 0.15f;
        worst = 0.75f;
    }
    else if (kind == BuildingKind::Masonry)
    {
        typical *= 0.5f;
        worst *= 0.5f;
    }
    return std::clamp(DayBlend(typical, worst, FireDayIndex(pig, wind10)), 0.0f, kBuildingChanceMax);
}

float BuildingHeatChance(BuildingKind kind, float gapM, float dayIndex)
{
    if (kind == BuildingKind::Never || gapM >= kHeatWoodM)
        return 0.0f;
    if (kind == BuildingKind::Shed || kind == BuildingKind::Barn || kind == BuildingKind::Fence)
        return 1.0f - Ss(kHeatNearM, kHeatWoodM, gapM);
    const float k = 1.0f - Ss(kHeatNearM, kHeatWoodM, gapM);
    return std::min(DayBlend(kHeatEavesTypical, kHeatEavesWorst, dayIndex), 0.9f) * k *
           (kind == BuildingKind::Masonry ? 0.5f : 1.0f);
}

float BuildingDelaySec(BuildingKind kind, float u)
{
    u = std::clamp(u, 0.0f, 1.0f);
    switch (kind)
    {
        case BuildingKind::Shed:
        case BuildingKind::Barn:
            return 30.0f + 210.0f * u;
        case BuildingKind::Fence: // its foot in the flames
            return 10.0f + 50.0f * u;
        case BuildingKind::FuelStation:
            return 60.0f + 240.0f * u;
        case BuildingKind::Never:
            return 0.0f;
        default: // 5 to 30 min, log-uniform (median about 12 min)
            return 300.0f * std::pow(6.0f, u);
    }
}

BuildingTimeline BuildingTimelineOf(BuildingKind kind, bool roofFirst, const float* u)
{
    auto U = [&](int i, float a, float b) { return a + (b - a) * std::clamp(u ? u[i] : 0.5f, 0.0f, 1.0f); };
    BuildingTimeline t;
    t.kind = kind;
    t.roofFirst = roofFirst;
    constexpr float kHour = 3600.0f, kDay = 86400.0f;
    switch (kind)
    {
        case BuildingKind::Never:
            return t;
        case BuildingKind::Fence:
            t.flashSec = t.spreadSec = U(0, 60.0f, 180.0f);
            t.collapseSec = t.floorSec = U(2, 600.0f, 1800.0f);
            t.downSec = t.collapseSec + U(4, 120.0f, 300.0f);
            t.glowSec = t.smokeSec = U(5, 1200.0f, 2400.0f);
            t.peakM = U(7, 0.8f, 1.5f);
            t.peakMW = 0.3f + 0.3f * std::clamp(u ? u[7] : 0.5f, 0.0f, 1.0f);
            return t;
        case BuildingKind::Shed:
            t.flashSec = t.spreadSec = U(0, 120.0f, 240.0f);
            t.collapseSec = t.floorSec = U(2, 480.0f, 900.0f);
            t.downSec = U(4, 1800.0f, 2700.0f);
            t.glowSec = U(5, 2.0f * kHour, 4.0f * kHour);
            t.smokeSec = t.glowSec;
            t.peakM = U(7, 3.0f, 5.0f);
            t.peakMW = 3.0f + 3.0f * std::clamp(u ? u[7] : 0.5f, 0.0f, 1.0f);
            return t;
        case BuildingKind::Barn:
            t.flashSec = t.spreadSec = U(0, 300.0f, 600.0f);
            t.collapseSec = t.floorSec = U(2, 900.0f, 1800.0f);
            t.downSec = U(4, kHour, 2.0f * kHour);
            t.glowSec = U(5, 6.0f * kHour, 12.0f * kHour);
            t.smokeSec = U(6, 2.0f * kDay, 4.0f * kDay); // the hay smoulders for days
            t.peakM = U(7, 10.0f, 15.0f);
            t.peakMW = 50.0f + 30.0f * std::clamp(u ? u[7] : 0.5f, 0.0f, 1.0f);
            return t;
        case BuildingKind::FuelStation:
            t.flashSec = U(0, 60.0f, 300.0f);
            t.spreadSec = t.flashSec + U(1, 600.0f, 1800.0f); // the pumps' pools burnt out
            t.collapseSec = t.floorSec = std::max(U(2, 1200.0f, 2400.0f), t.spreadSec);
            t.downSec = std::max(U(4, 1800.0f, 3600.0f), t.collapseSec + 300.0f);
            t.glowSec = U(5, 2.0f * kHour, 4.0f * kHour);
            t.smokeSec = t.glowSec;
            t.peakM = U(7, 3.0f, 6.0f);
            t.peakMW = 8.0f + 7.0f * std::clamp(u ? u[7] : 0.5f, 0.0f, 1.0f);
            return t;
        case BuildingKind::Church:
            t.roofFirst = true;
            t.flashSec = U(0, 900.0f, 1800.0f);                                  // the roof alight
            t.spreadSec = std::max(U(1, 1800.0f, 3600.0f), t.flashSec + 300.0f); // at its peak
            t.collapseSec = std::max(U(2, kHour, 2.0f * kHour), t.spreadSec + 600.0f);
            t.floorSec = t.collapseSec + U(3, 600.0f, 1800.0f);
            t.downSec = std::max(U(4, 2.0f * kHour, 4.0f * kHour), t.floorSec + 1200.0f);
            t.glowSec = U(5, 6.0f * kHour, 12.0f * kHour);
            t.smokeSec = U(6, kDay, 2.0f * kDay);
            t.peakM = U(7, 5.0f, 12.0f);
            t.windowM = U(8, 1.0f, 3.0f);
            t.roofM = 0.5f * t.peakM;
            t.peakMW = 30.0f + 30.0f * std::clamp(u ? u[7] : 0.5f, 0.0f, 1.0f);
            return t;
        default: // a stone house, a masonry block
            if (!roofFirst)
            {
                t.flashSec = U(0, 600.0f, 1200.0f);
                t.spreadSec = std::max(U(1, 1200.0f, 2400.0f), t.flashSec + 300.0f);
                t.collapseSec = std::max(U(2, 1800.0f, kHour), t.spreadSec + 300.0f);
            }
            else
            {
                t.flashSec = U(0, 600.0f, 900.0f);
                t.collapseSec = U(2, 1500.0f, 2700.0f);
                t.spreadSec = t.collapseSec + U(1, 300.0f, 1200.0f);
            }
            t.floorSec = t.collapseSec + U(3, 600.0f, 1800.0f);
            t.downSec = std::max(U(4, 1.5f * kHour, 3.0f * kHour), t.floorSec + 1200.0f);
            t.glowSec = U(5, 6.0f * kHour, 12.0f * kHour);
            t.smokeSec = U(6, kDay, 2.0f * kDay);
            t.peakM = U(7, 3.0f, 8.0f);
            t.windowM = U(8, 1.0f, 3.0f);
            t.roofM = U(9, 2.0f, 5.0f);
            t.peakMW = 20.0f + 20.0f * std::clamp(u ? u[7] : 0.5f, 0.0f, 1.0f);
            if (kind == BuildingKind::Masonry)
            {
                for (float* f : {&t.flashSec, &t.spreadSec, &t.collapseSec, &t.floorSec, &t.downSec})
                    *f *= kMasonrySlow;
                t.peakM *= 0.6f;
                t.roofM *= 0.6f;
                t.peakMW *= 0.6f;
            }
            return t;
    }
}

BuildingPhase BuildingPhaseAt(const BuildingTimeline& tl, float t)
{
    BuildingPhase p;
    if (tl.kind == BuildingKind::Never || t < 0.0f || tl.downSec <= 0.0f)
        return p;
    const bool body = tl.kind == BuildingKind::Shed || tl.kind == BuildingKind::Barn ||
                      tl.kind == BuildingKind::FuelStation || tl.kind == BuildingKind::Fence;
    if (t >= tl.downSec + std::max(tl.glowSec, tl.smokeSec))
    {
        p.collapsed = true;
        p.over = true;
        return p;
    }
    p.collapsed = t >= tl.collapseSec;
    // Burnt down: the rubble glows and smokes thinly (a barn's hay white and longer).
    if (t >= tl.downSec)
    {
        const float a = t - tl.downSec;
        const float late = tl.kind == BuildingKind::Barn ? kHaySmoke : (body ? kHeapSmoke : kShellSmoke);
        p.glow = 1.0f - Ss(0.0f, tl.glowSec, a);
        p.smoke = late * (1.0f - Ss(0.0f, tl.smokeSec, a));
        p.black = tl.kind == BuildingKind::Barn ? 0.0f : 0.12f;
        p.heatMW = 0.02f * tl.peakMW * p.glow;
        return p;
    }
    if (body)
    {
        float b = 0.0f;
        if (t < tl.flashSec)
            b = std::pow(t / std::max(tl.flashSec, 1.0f), 1.5f);
        else if (t < tl.collapseSec)
            b = tl.kind == BuildingKind::FuelStation && t >= tl.spreadSec ? 0.6f : 1.0f;
        else
            b = (tl.kind == BuildingKind::FuelStation ? 0.6f : 0.4f) * (1.0f - Ss(tl.collapseSec, tl.downSec, t));
        p.bodyM = tl.peakM * b;
        p.heatMW = tl.peakMW * std::pow(b, 2.5f);
        p.smoke = 0.25f + 0.75f * b;
        p.black = tl.kind == BuildingKind::FuelStation ? 1.0f
                  : tl.kind == BuildingKind::Barn      ? 0.7f
                  : tl.kind == BuildingKind::Fence     ? 0.3f
                                                       : 0.85f;
        p.glow = p.collapsed ? 0.6f + 0.4f * Ss(tl.collapseSec, tl.downSec, t) : 0.0f;
        p.flaming = b > 0.02f;
        return p;
    }
    const bool church = tl.kind == BuildingKind::Church;
    const float drop = tl.floorSec + 0.5f * (tl.downSec - tl.floorSec); // the flames sunk inside the shell
    // Before its first flashover (or its roof alight): grey smoke, thickening and darkening.
    if (t < tl.flashSec)
    {
        const float k = Ss(0.0f, tl.flashSec, t);
        p.smoke = 0.08f + 0.3f * k;
        p.black = 0.15f + 0.5f * k;
        p.heatMW = tl.peakMW * 0.02f * (1.0f + 3.0f * t / std::max(tl.flashSec, 1.0f));
        return p;
    }
    p.flaming = true;
    // Its windows.
    if (!tl.roofFirst)
        p.windows = std::clamp((t - tl.flashSec) / std::max(tl.spreadSec - tl.flashSec, 1.0f), 0.0f, 1.0f);
    else if (t >= tl.collapseSec)
        p.windows = std::clamp((t - tl.collapseSec) / std::max(tl.spreadSec - tl.collapseSec, 60.0f), 0.0f, 1.0f);
    p.windowM = tl.windowM;
    // Above the wall tops: through the roof, then out of the roofless shell.
    float top = 0.0f, heat = 0.0f;
    if (church)
    {
        if (t < tl.collapseSec)
        {
            top = tl.peakM * Ss(tl.flashSec, tl.spreadSec, t);
            heat = 0.1f + 0.9f * Ss(tl.flashSec, tl.spreadSec, t);
        }
        else
        {
            top = 0.6f * tl.peakM * (1.0f - Ss(tl.floorSec, drop, t));
            heat = 0.6f * (1.0f - 0.95f * Ss(tl.floorSec, tl.downSec, t));
        }
    }
    else
    {
        if (t < tl.collapseSec)
        {
            if (tl.roofFirst)
            {
                top = tl.roofM * Ss(tl.flashSec, tl.flashSec + 120.0f, t) *
                      (1.0f + 0.5f * Ss(tl.flashSec, tl.collapseSec, t));
                heat = 0.15f + 0.45f * Ss(tl.flashSec, tl.collapseSec, t);
            }
            else
            {
                top = Ss(tl.collapseSec - 180.0f, tl.collapseSec, t); // breaking through at the last
                heat = t < tl.spreadSec ? 0.1f + 0.25f * Ss(tl.flashSec, tl.spreadSec, t)
                                        : 0.35f + 0.15f * Ss(tl.spreadSec, tl.collapseSec, t);
            }
        }
        else
        {
            // the roof falls in: a burst to the peak within a minute
            const float burst = Ss(tl.collapseSec, tl.collapseSec + 60.0f, t);
            const float before = tl.roofFirst ? 1.5f * tl.roofM : 1.0f;
            top = (before + (tl.peakM - before) * burst) * (1.0f - Ss(tl.floorSec, drop, t));
            heat = (0.5f + 0.5f * burst) * (1.0f - 0.95f * Ss(tl.floorSec, tl.downSec, t));
        }
    }
    p.topM = top;
    p.innerM = t >= tl.floorSec ? 2.5f * (1.0f - Ss(tl.floorSec, tl.downSec, t)) : 0.0f;
    p.heatMW = tl.peakMW * heat;
    // Its smoke: black once a room has flashed over, greying as it burns down.
    if (t < tl.collapseSec)
        p.smoke = 0.4f + 0.4f * Ss(tl.flashSec, tl.collapseSec, t);
    else if (t < tl.floorSec)
        p.smoke = 1.0f;
    else
        p.smoke = 1.0f - 0.65f * Ss(tl.floorSec, tl.downSec, t);
    p.black = 1.0f - 0.55f * Ss(tl.floorSec, tl.downSec, t);
    p.glow = t >= tl.floorSec ? 0.4f + 0.6f * Ss(tl.floorSec, tl.downSec, t) : (p.collapsed ? 0.4f : 0.0f);
    return p;
}

float BuildingWindowFlameM(const BuildingTimeline& tl, float windowShare, float t)
{
    if (tl.windowM <= 0.0f || t >= tl.downSec)
        return 0.0f;
    const float share = std::clamp(windowShare, 0.0f, 1.0f);
    const float start = !tl.roofFirst ? tl.flashSec + share * (tl.spreadSec - tl.flashSec)
                                      : tl.collapseSec + share * std::max(tl.spreadSec - tl.collapseSec, 60.0f);
    if (t < start)
        return 0.0f;
    float L = tl.windowM * Ss(start, start + kWindowGrowSec, t);
    if (t > tl.collapseSec)
        L *= 0.8f; // the rooms vent through the open roof
    if (t > tl.floorSec)
        L *= 1.0f - 0.8f * Ss(tl.floorSec, tl.floorSec + 0.5f * (tl.downSec - tl.floorSec), t);
    return L;
}

RoomFire RoomFireAt(const BuildingTimeline& tl, float roomShare, bool first, bool upper, float t)
{
    RoomFire r;
    const bool rooms =
        tl.kind == BuildingKind::StoneHouse || tl.kind == BuildingKind::Masonry || tl.kind == BuildingKind::Church;
    if (!rooms || t < 0.0f || tl.downSec <= 0.0f || t >= tl.downSec)
        return r;
    const float share = std::clamp(roomShare, 0.0f, 1.0f);
    const float s = !tl.roofFirst ? tl.flashSec + share * (tl.spreadSec - tl.flashSec)
                                  : tl.collapseSec + share * std::max(tl.spreadSec - tl.collapseSec, 60.0f);
    float grow = 0.0f, layer = 0.0f;
    if (tl.roofFirst)
    {
        // the attic burns first: the rooms below fill with smoke from it
        grow = 0.28f * Ss(s - kRoomCatchSec, s - 20.0f, t);
        layer = 0.6f * Ss(tl.flashSec, tl.collapseSec, t);
    }
    else if (first)
    {
        grow = 0.04f + 0.26f * Ss(0.0f, s, t);
        layer = 0.55f * Ss(0.1f * s, 0.6f * s, t) + 0.45f * Ss(s - kRoomPreSec, s - 15.0f, t);
    }
    else
    {
        grow = 0.28f * Ss(s - kRoomCatchSec, s - 20.0f, t);
        layer = 0.5f * Ss(0.4f * tl.flashSec, tl.flashSec, t) + 0.5f * Ss(s - kRoomPreSec, s - 15.0f, t);
    }
    // flashover: the glass out, flame within seconds, full in half a minute
    const float flash = Ss(s - 10.0f, s + kRoomFlashSec, t);
    r.fire = grow + (1.0f - grow) * flash;
    r.layer = layer + (kRoomFlashLayer - layer) * flash;
    if (t >= tl.collapseSec)
    {
        const float open = Ss(tl.collapseSec, tl.collapseSec + kRoomRoofOpenSec, t);
        r.layer *= 1.0f - open;
        r.fire *= 1.0f - (upper ? 0.4f : 0.2f) * open;
    }
    if (t >= tl.floorSec)
        r.fire *= upper ? 1.0f - Ss(tl.floorSec, tl.floorSec + kRoomUpperOutSec, t)
                        : 1.0f - Ss(tl.floorSec, tl.floorSec + 0.5f * (tl.downSec - tl.floorSec), t);
    r.fire = std::clamp(r.fire, 0.0f, 1.0f);
    r.layer = std::clamp(r.layer, 0.0f, 1.0f);
    return r;
}

float RoomRubbleAt(const BuildingTimeline& tl, float t)
{
    if (t < tl.floorSec || tl.downSec <= 0.0f)
        return 0.0f;
    return std::clamp(BuildingPhaseAt(tl, t).glow, 0.0f, 1.0f);
}

float RoomWindowFlameM(const BuildingTimeline& tl, float roomShare, float t)
{
    float L = BuildingWindowFlameM(tl, roomShare, t);
    if (t > tl.collapseSec)
        L *= 1.0f - Ss(tl.collapseSec, tl.collapseSec + kRoomRoofOpenSec, t);
    return L;
}

float RoomOpeningNits(const RoomFire& r, float rubble, bool upper)
{
    // growing (fire to 0.3) behind its smoke; flashed over (0.3 to 1); with
    // the roof open (no layer, still burning) the ground floor's flames over
    // the whole opening; the rubble low in a ground floor opening
    const float grow = kRoomGrowNits * std::clamp(r.fire / 0.3f, 0.0f, 1.0f) * (1.0f - 0.6f * r.layer);
    const float full = std::clamp((r.fire - 0.3f) / 0.7f, 0.0f, 1.0f);
    const float lit = r.layer > 0.05f ? kRoomFlashNits : kRoomOpenNits;
    float nits = grow + (lit - grow) * full * full;
    if (!upper)
        nits = std::max(nits, kRoomRubbleNits * std::clamp(rubble, 0.0f, 1.0f) * 0.3f);
    return nits;
}

bool GetBurnMap(BurnMapView& out)
{
    if (!Enabled())
        return false;
    return FireWorld::Get().BurnMap(out);
}

// A cell's tongues read the front's age off a lattice this far apart (at
// most kAgeLatticeMax nodes a side: a square widened over its road).
constexpr float kAgeLatticeM = 2.0f;
constexpr int kAgeLatticeMax = 14;

bool GetFlameLightCells(FlameLightView& out)
{
    if (!Enabled())
        return false;
    return FireWorld::Get().LightCells(out);
}

void CellLightSliceAges(const BurningView& v, float cellM, float out[kFlameLightSlices])
{
    float fdx = v.frontX, fdz = v.frontZ;
    if (v.crossSec <= 0.0f || fdx * fdx + fdz * fdz < 0.25f)
    {
        fdx = 0.0f;
        fdz = 1.0f;
    }
    for (int k = 0; k < kFlameLightSlices; ++k)
    {
        const float d = ((static_cast<float>(k) + 0.5f) / static_cast<float>(kFlameLightSlices) - 0.5f) * cellM;
        out[k] = FrontAgeField(v, d * fdx, d * fdz, cellM);
    }
}

CellLight CellFlameLight(const BurningView& v, float trDraw, float cellM, float midflameMps, const float* sliceAge)
{
    CellLight out;
    if (v.model == 0 || v.flameMaxM <= 0.0f || v.age <= 0.0f)
        return out;
    const float tr = std::max(trDraw, 0.5f);
    const float Lc = std::max(0.05f, v.flameMaxM);
    const bool shrub = v.model >= 4 && v.model <= 7, litter = v.model >= 8;
    const float absorb = shrub ? kAbsorbShrub : (litter ? kAbsorbLitter : kAbsorbGrass);
    // the rows of tongues in a slice stack (Draw's grid: kRowSpacing of the
    // cell's flame apart)
    const float rowM = std::clamp(kRowSpacing * Lc, kRowSpacingMinM, kRowSpacingMaxM);
    const float rows = std::max(cellM / static_cast<float>(kFlameLightSlices) / rowM, 1.0f);
    const float glowSec = v.model >= 4 ? kEmberGlowWoodySec : kEmberGlowSec;
    float ages[kFlameLightSlices];
    if (sliceAge)
        std::copy(sliceAge, sliceAge + kFlameLightSlices, ages);
    else
        CellLightSliceAges(v, cellM, ages);
    float miss = 1.0f, sumA = 0.0f, sumBright = 0.0f, sumH = 0.0f, glow = 0.0f, ageSum = 0.0f;
    for (int k = 0; k < kFlameLightSlices; ++k)
        ageSum += std::max(ages[k], -1e6f);
    for (int k = 0; k < kFlameLightSlices; ++k)
    {
        const float a = ages[k];
        if (a <= 0.0f)
            continue;
        // the ash's glow: as the band leaves the point, fading behind it
        const float g = std::clamp((a - 0.5f * tr) / (0.5f * tr), 0.0f, 1.0f);
        glow += g * g * (3.0f - 2.0f * g) * std::exp(-std::max(a - tr, 0.0f) / glowSec);
        const LingerPoint lp = LingerFlame(a, tr);
        if (lp.cover <= 0.0f || lp.length <= 0.0f)
            continue;
        const float L = Lc * lp.length;
        const float h = L * std::cos(FlameTiltRad(midflameMps, std::max(L, 0.05f)));
        const float eps = 1.0f - std::exp(-absorb * kTongueThick * L);
        const float alpha = 1.0f - std::pow(std::max(1.0f - eps * lp.cover, 0.0f), rows);
        const float bright = kFlameLightDim + (1.0f - kFlameLightDim) * lp.heat;
        miss *= 1.0f - alpha;
        sumA += alpha;
        sumBright += alpha * h * bright;
        sumH += alpha * h;
    }
    out.ember = std::clamp(glow / static_cast<float>(kFlameLightSlices), 0.0f, 1.0f);
    if (sumA > 0.0f)
    {
        out.cd = kFlameLightNits * cellM * (sumBright / sumA) * (1.0f - miss);
        out.heightM = sumH / sumA;
    }
    // The burning bed under the band (the realism audit's fix 7: Draw's bed
    // streaks): a low layer kBedWidthShare of the flame tall across the
    // cell's front, its emissivity from the flaming zone's depth, its heat
    // BedHeat across the band, adding kBedLightGain of the flame body's
    // luminance. Its strongest slice counts.
    {
        const float bedW = std::max(kBedWidthShare * Lc, kBedWidthMinM);
        const float bedEps = 1.0f - std::exp(-absorb * std::max(bedW, std::min(v.rateMps * tr, kBedPathMaxM)));
        float bedHeat = 0.0f;
        for (int k = 0; k < kFlameLightSlices; ++k)
            if (ages[k] > 0.0f && ages[k] < tr)
                bedHeat = std::max(bedHeat, BedHeat(ages[k] / tr));
        if (bedHeat > 0.0f)
        {
            const float bedCd = kFlameLightNits * kBedLightGain * cellM * bedW * bedEps * bedHeat;
            if (out.cd <= 0.0f)
                out.heightM = 0.5f * bedW;
            out.cd += bedCd;
        }
    }
    // The flamelets and debris burning on behind the band (Draw's debris),
    // born from the band's end on, alive for their lognormal lives.
    const float am = ageSum / static_cast<float>(kFlameLightSlices);
    const float born = std::clamp((am - tr) / (0.5f * tr), 0.0f, 1.0f);
    if (born > 0.0f)
    {
        const float n = shrub    ? static_cast<float>(kShrubStems)
                        : litter ? 0.5f * (kTwigsMin + kTwigsMax)
                                 : kFlameletsPerCell * FlameletScale(v.model);
        const float median = shrub || litter ? 120.0f : kFlameletMedianSec;
        const float since = std::max(am - 1.25f * tr, 0.01f);
        const float alive = 0.5f * std::erfc(std::log(since / median) / (kFlameletSigma * 1.41421356f));
        out.cd += n * kFlameletLightCd * born * alive;
        if (out.heightM <= 0.0f)
            out.heightM = 0.3f;
    }
    return out;
}

float TorchLightCd(float torchM, float torchMaxM, float treeH, float crownW)
{
    if (torchM <= 0.05f)
        return 0.0f;
    const float env = std::clamp(torchM / std::max(torchMaxM, 0.01f), 0.0f, 1.0f);
    const float w = crownW > 0.0f ? crownW : kTorchCrownShare * std::max(treeH, 1.0f);
    return kTorchLightNits * torchM * w * kTorchLightArea * (0.6f + 0.4f * env);
}

// (crown round 4) The torch tongues' order of keeping: main, fill and short
// interleaved by their shares of the column (the one furthest behind its
// share next), so any first n of them are a balanced set; within a kind by
// index (their feet the R2 sequence's, so any first few of a kind stand
// evenly through the crown).
int TorchTongueRank(int j)
{
    static const std::array<int, kTorchTongueCount> rank = []
    {
        std::array<int, kTorchTongueCount> r{};
        const int count[3] = {kTorchTongues, kTorchFill, kTorchShort};
        const int first[3] = {0, kTorchTongues, kTorchTongues + kTorchFill};
        int taken[3] = {0, 0, 0};
        for (int k = 0; k < kTorchTongueCount; ++k)
        {
            int best = -1;
            float lag = -1e9f;
            for (int c = 0; c < 3; ++c)
            {
                if (taken[c] >= count[c])
                    continue;
                const float d =
                    static_cast<float>(count[c]) * static_cast<float>(k + 1) / static_cast<float>(kTorchTongueCount) -
                    static_cast<float>(taken[c]);
                if (d > lag + 1e-6f)
                {
                    lag = d;
                    best = c;
                }
            }
            r[static_cast<std::size_t>(first[best] + taken[best])] = k;
            taken[best]++;
        }
        return r;
    }();
    return j >= 0 && j < kTorchTongueCount ? rank[static_cast<std::size_t>(j)] : kTorchTongueCount;
}

float TorchTongueKeep(int j, float n)
{
    return std::clamp(n - static_cast<float>(TorchTongueRank(j)), 0.0f, 1.0f);
}

float TorchTongueCount(float qualityN, float lodD, float share)
{
    const float far = qualityN * std::exp2(-std::max(lodD, 0.0f));
    return std::clamp(std::min(far, share), kTorchTonguesMin, static_cast<float>(kTorchTongueCount));
}

float TorchMerge(float tipRatio)
{
    return std::clamp((tipRatio - kTorchRatio) / (kTorchRatioMax - kTorchRatio), 0.0f, 1.0f);
}

float TorchCrownW(float treeH, float merge, float cellM)
{
    const float own = kTorchCrownShare * std::max(treeH, 1.0f);
    const float wall = std::max(own, kStandCrownCells * cellM);
    return own + (wall - own) * std::clamp(merge, 0.0f, 1.0f);
}

float FlareLightCd(float flameM, float widthM, float tiltRad)
{
    if (flameM <= 0.0f)
        return 0.0f;
    // its tongues cover about 0.8 of its body
    return kFlareLightNits * flameM * std::max(std::cos(tiltRad), 0.2f) * std::max(widthM, 0.5f) * 0.8f;
}

float LightNoise(float t, float rate, std::uint32_t seed)
{
    const float x = t * rate;
    const float f = std::floor(x);
    const float u = x - f;
    const auto i = static_cast<std::int64_t>(f);
    const float a = Hash01(static_cast<std::uint32_t>(i) * 747796405U + seed) * 2.0f - 1.0f;
    const float b = Hash01(static_cast<std::uint32_t>(i + 1) * 747796405U + seed) * 2.0f - 1.0f;
    const float s = u * u * (3.0f - 2.0f * u);
    return a + (b - a) * s;
}

float LightFlicker(float t, std::uint32_t seed)
{
    const float f1 = 1.5f + 1.0f * Hash01(seed * 747796405U + 1U), f2 = 2.2f + 0.8f * Hash01(seed * 747796405U + 2U);
    const float p1 = 6.2831853f * Hash01(seed * 2891336453U + 3U), p2 = 6.2831853f * Hash01(seed * 2891336453U + 4U);
    return 0.5f * std::sin(6.2831853f * f1 * t + p1) + 0.3f * std::sin(6.2831853f * f2 * t + p2) +
           0.2f * LightNoise(t, kLightFastRate, seed + 5U);
}

bool LightPick::Has(std::uint64_t id) const
{
    if (id == 0)
        return false;
    for (std::uint64_t i : ids)
        if (i == id)
            return true;
    return false;
}

void LightPick::Update(const LightCandidate* c, int n, float dt)
{
    auto scoreOf = [&](std::uint64_t id) -> float
    {
        for (int i = 0; i < n; ++i)
            if (c[i].id == id)
                return c[i].score;
        return -1.0f;
    };
    for (std::uint64_t& id : ids)
        if (id != 0 && scoreOf(id) <= 0.0f)
            id = 0;
    auto strongestFree = [&]() -> int
    {
        int best = -1;
        for (int i = 0; i < n; ++i)
        {
            if (c[i].id == 0 || c[i].score <= 0.0f || Has(c[i].id))
                continue;
            if (best < 0 || c[i].score > c[best].score)
                best = i;
        }
        return best;
    };
    for (std::uint64_t& id : ids)
    {
        if (id != 0)
            continue;
        const int b = strongestFree();
        if (b < 0)
            break;
        id = c[b].id;
    }
    const int b = strongestFree();
    int weakest = -1;
    for (int k = 0; k < kFireLightsMax; ++k)
    {
        if (ids[k] == 0)
        {
            weakest = -1;
            break;
        }
        if (weakest < 0 || scoreOf(ids[k]) < scoreOf(ids[weakest]))
            weakest = k;
    }
    if (b >= 0 && weakest >= 0 && c[b].score > kLightSwapRatio * scoreOf(ids[weakest]))
    {
        if (challenger == c[b].id)
            challengeSec += std::max(dt, 0.0f);
        else
        {
            challenger = c[b].id;
            challengeSec = 0.0f;
        }
        if (challengeSec >= kLightSwapSec)
        {
            ids[weakest] = c[b].id;
            challenger = 0;
            challengeSec = 0.0f;
        }
    }
    else
    {
        challenger = 0;
        challengeSec = 0.0f;
    }
}

TorchColumn TorchColumnOf(float treeH, float crownW, float tipRatio, float wind10, float merge)
{
    TorchColumn c;
    const float H = std::max(treeH, 1.0f);
    const float W = std::max(crownW, 0.5f);
    c.crownBaseM = kTorchFootShare * H;
    c.crownR = 0.5f * W;
    const float crownLen = H - c.crownBaseM;
    c.wideM = c.crownBaseM + kTorchWideAt * crownLen;
    c.tipM = std::max(tipRatio * H, H + 0.5f);
    // (a short flame, an olive's, necks halfway from the top to its tip)
    c.neckM = std::min(H + kTorchNeckRise * W, 0.5f * (H + c.tipM));
    c.neckR = 0.5f * (kTorchNeckShare + (kStandNeckShare - kTorchNeckShare) * std::clamp(merge, 0.0f, 1.0f)) * W;
    c.axisM = c.crownBaseM + kTorchAxisAt * crownLen;
    const float zMid = std::max(c.axisM, 2.0f * kTorchWindZ0);
    c.windMps = std::max(wind10, 0.0f) * std::log(zMid / kTorchWindZ0) / std::log(10.0f / kTorchWindZ0);
    c.tilt = std::min(FlameTiltRad(c.windMps, std::max(0.5f, c.tipM - c.crownBaseM)), kTorchTiltMax);
    return c;
}

double FlameTempoClock(float seed, double time, double* peak)
{
    // three hashes of the seed's bits: its rate, its swing's period and phase
    std::uint32_t h = 0;
    std::memcpy(&h, &seed, sizeof h);
    auto next01 = [&h]()
    {
        h ^= h >> 16;
        h *= 0x7feb352dU;
        h ^= h >> 15;
        h *= 0x846ca68bU;
        h ^= h >> 16;
        return static_cast<double>(h >> 8) * (1.0 / 16777216.0);
    };
    const double rate = 1.0 + kFlipRateSpread * (2.0 * next01() - 1.0);
    const double period = kFlipTempoSecLo + (kFlipTempoSecHi - kFlipTempoSecLo) * next01();
    const double phase0 = 6.283185307179586 * next01();
    const double omega = 6.283185307179586 / period;
    if (peak)
        *peak = rate * (1.0 + kFlipTempoSwing);
    // the integral of its rate, rate (1 + swing cos(omega t + phase0)), from 0
    return rate * (time + kFlipTempoSwing / omega * (std::sin(omega * time + phase0) - std::sin(phase0)));
}

float TorchColumnOffset(const TorchColumn& c, float zM)
{
    const float span = std::max(c.tipM - c.axisM, 0.01f);
    const float u = std::clamp((zM - c.axisM) / span, 0.0f, 1.5f);
    return span * std::tan(c.tilt) * std::pow(u, kTorchBendPow);
}

float TorchColumnRadius(const TorchColumn& c, float zM)
{
    if (zM <= c.wideM)
        return c.crownR;
    if (zM <= c.neckM)
        return c.crownR + (c.neckR - c.crownR) * (zM - c.wideM) / std::max(c.neckM - c.wideM, 0.01f);
    if (zM >= c.tipM)
        return 0.0f;
    // tapering to a point: a little fuller than a cone at first
    const float u = (zM - c.neckM) / std::max(c.tipM - c.neckM, 0.01f);
    return c.neckR * std::pow(1.0f - u, 0.7f);
}

SurfaceGrid CellSurfaceTongues(const BurningView& v, float trDraw, float cellM, std::uint32_t cellKey, float gridX,
                               float gridZ, float dist, float lodBias, std::vector<SurfaceTongue>& out)
{
    out.clear();
    SurfaceGrid g;
    // Along the front (fdx, fdz: the front's direction across the cell; the
    // pinned grid direction when it lit all at once) in rows a apart, the
    // tongues b apart along each row (square to it).
    float fdx = v.frontX, fdz = v.frontZ;
    if (v.crossSec <= 0.0f || fdx * fdx + fdz * fdz < 0.25f)
    {
        fdx = gridX;
        fdz = gridZ;
    }
    const float sdx = -fdz, sdz = fdx; // along the front
    const float Lc = std::max(0.05f, v.flameMaxM);
    const float b = std::max(kTongueSpacing * Lc, kTongueSpacingMinM);
    const float a = std::clamp(kRowSpacing * Lc, kRowSpacingMinM, kRowSpacingMaxM);
    const float lodB = std::log2(std::max(1.0f, dist * kLodRad / b)) + lodBias;
    const float lodA = std::log2(std::max(1.0f, dist * kLodRad / a)) + lodBias;
    g.a = a;
    g.b = b;
    g.widen = std::min(kLodWidenMax, std::pow(kLodWiden, std::max(lodA, 0.0f) + std::max(lodB, 0.0f)));
    // the light each kept tongue carries (fix 08): its keep times this, over
    // the cell's tongues, is their number at any level of detail
    g.gain = 1.0f / (g.widen * FlameLodMeanKeep(lodA) * FlameLodMeanKeep(lodB));
    // The rows alight now: a point u of the way across flames from age
    // u crossSec through its band and tail (kTailEnd trDraw).
    // (the front's own field, off the lattice below, decides each tongue; the
    // planar one only which rows to look at, widened by a margin)
    const float aEnd = kTailEnd * trDraw;
    float u0 = 0.0f, u1 = 1.0f;
    if (v.crossSec > 0.0f)
    {
        const float slack = v.exact || v.grid ? 0.5f : 0.0f;
        u0 = (v.age - aEnd) / v.crossSec - slack;
        u1 = v.age / v.crossSec + slack;
    }
    else if (!v.exact && (v.age <= 0.0f || v.age >= aEnd))
        return g;
    const float half = 0.5f * cellM;
    // the square, wider on a side that borders a road cell (its verge burns on to the bare edge) or (buildings
    // builder) a building's bare cell (its ground burns on to the apron, in the quarter of that square on this side)
    const std::uint8_t runOn = static_cast<std::uint8_t>(v.roadSides | v.builtSides);
    const float xLo = -half - (runOn & 2 ? cellM : 0.0f), xHi = half + (runOn & 1 ? cellM : 0.0f);
    const float zLo = -half - (runOn & 8 ? cellM : 0.0f), zHi = half + (runOn & 4 ? cellM : 0.0f);
    const float reach =
        half * (std::fabs(fdx) + std::fabs(fdz)) + (runOn ? cellM : 0.0f); // its half extent along the front
    // The front's age with its edge noise (FrontAgeField) on a lattice over
    // the square about kAgeLatticeM apart, each node looked up once when
    // first needed; a tongue reads it bilinearly (the front and its noise are
    // smooth at that scale), its road's bare surface apart.
    const bool lattice = v.exact || v.grid || v.planar;
    const int nx = std::clamp(static_cast<int>(std::ceil((xHi - xLo) / kAgeLatticeM)), 1, kAgeLatticeMax - 1) + 1;
    const int nz = std::clamp(static_cast<int>(std::ceil((zHi - zLo) / kAgeLatticeM)), 1, kAgeLatticeMax - 1) + 1;
    const float hx = (xHi - xLo) / static_cast<float>(nx - 1), hz = (zHi - zLo) / static_cast<float>(nz - 1);
    float node[kAgeLatticeMax * kAgeLatticeMax];
    bool have[kAgeLatticeMax * kAgeLatticeMax] = {};
    auto nodeAge = [&](int i, int j)
    {
        const int k = j * nx + i;
        if (!have[k])
        {
            node[k] = FrontAgeField(v, xLo + static_cast<float>(i) * hx, zLo + static_cast<float>(j) * hz, cellM);
            have[k] = true;
        }
        return node[k];
    };
    auto fieldAt = [&](float ox, float oz)
    {
        if (!lattice)
            return FrontAgeField(v, ox, oz, cellM);
        const float u = std::clamp((ox - xLo) / hx, 0.0f, static_cast<float>(nx - 1));
        const float w = std::clamp((oz - zLo) / hz, 0.0f, static_cast<float>(nz - 1));
        const int i0 = std::min(static_cast<int>(u), nx - 2), j0 = std::min(static_cast<int>(w), nz - 2);
        const float fu = u - static_cast<float>(i0), fw = w - static_cast<float>(j0);
        const float a00 = nodeAge(i0, j0), a10 = nodeAge(i0 + 1, j0);
        const float a01 = nodeAge(i0, j0 + 1), a11 = nodeAge(i0 + 1, j0 + 1);
        return (a00 + (a10 - a00) * fu) * (1.0f - fw) + (a01 + (a11 - a01) * fu) * fw;
    };
    const int rows = static_cast<int>(std::ceil(reach / a));
    for (int i = -rows; i <= rows; ++i)
    {
        const float keepA = LodKeep(i + 4096, lodA);
        if (keepA <= 0.0f)
            continue;
        const float ra = (static_cast<float>(i) + 0.5f) * a;
        const float ur = std::clamp(ra / cellM + 0.5f, 0.0f, 1.0f);
        if (ur < u0 - a / cellM || ur > u1 + a / cellM)
            continue;
        // The row's chord through the cell's square (along the front).
        const float px = ra * fdx, pz = ra * fdz;
        float t0 = -1e9f, t1 = 1e9f;
        auto clip = [&](float p, float d, float lo, float hi)
        {
            if (std::fabs(d) < 1e-4f)
            {
                if (p < lo || p > hi)
                    t1 = t0 - 1.0f;
                return;
            }
            const float c0 = (lo - p) / d, c1 = (hi - p) / d;
            t0 = std::max(t0, std::min(c0, c1));
            t1 = std::min(t1, std::max(c0, c1));
        };
        clip(px, sdx, xLo, xHi);
        clip(pz, sdz, zLo, zHi);
        if (t1 <= t0)
            continue;
        if (lattice)
        {
            // The row runs along the front: the field at its ends and middle
            // says whether any of it can be alight (give or take a lattice
            // step at the cell's speed, the field bending between its nodes).
            const float m = std::min(kAgeLatticeM / std::max(v.rateMps, 0.05f), 30.0f) + 0.5f;
            float lo = 1e30f, hi = -1e30f;
            for (int q = 0; q < 3; ++q)
            {
                const float tt = t0 + (t1 - t0) * 0.5f * static_cast<float>(q);
                const float aa = fieldAt(px + tt * sdx, pz + tt * sdz);
                lo = std::min(lo, aa);
                hi = std::max(hi, aa);
            }
            if (hi < -m || lo > aEnd + m)
                continue;
        }
        // (every other row half a spacing along: the rows behind fill the gaps)
        const float stagger = (i & 1) != 0 ? kRowStagger : 0.0f;
        const float rowJitter =
            std::exp2(std::clamp(lodA, 0.0f, static_cast<float>(LodLevelOf(i + 4096, kLodJitterRows))));
        const int j0 = static_cast<int>(std::floor(t0 / b)) - 1, j1 = static_cast<int>(std::ceil(t1 / b));
        for (int j = j0; j <= j1; ++j)
        {
            const float keep = keepA * LodKeep(j + 4096, lodB);
            if (keep <= 0.0f)
                continue;
            const std::uint32_t key = cellKey * 2654435761U + static_cast<std::uint32_t>(i + 4096) * 40503U +
                                      static_cast<std::uint32_t>(j + 4096) * 2246822519U;
            // its foot: jittered in its grid square, fixed for its life
            const float h1 = Hash01(key + 1U), h2 = Hash01(key + 2U);
            const float jitter =
                std::exp2(std::clamp(lodB, 0.0f, static_cast<float>(LodLevelOf(j + 4096, kLodJitterLevels))));
            float along = (static_cast<float>(j) + 0.5f + stagger + kGridJitter * jitter * (2.0f * h1 - 1.0f)) * b;
            const float depth = ra + kGridJitter * rowJitter * (2.0f * h2 - 1.0f) * a;
            // (only a foot jittered past a spacing, whose own place is on the
            // chord, is reflected: the count, and so the light, as before)
            const float home = (static_cast<float>(j) + 0.5f + stagger) * b;
            if (jitter > 1.0f && home >= t0 && home <= t1)
            {
                if (along < t0)
                    along = 2.0f * t0 - along;
                else if (along > t1)
                    along = 2.0f * t1 - along;
            }
            if (along < t0 || along > t1)
                continue;
            const float ox = depth * fdx + along * sdx, oz = depth * fdz + along * sdz;
            if (ox < xLo || ox > xHi || oz < zLo || oz > zHi)
                continue;
            // (buildings builder) past the square on a building's side: only the quarter on this side
            if (v.builtSides)
            {
                const bool roadSide = (ox > half && (v.roadSides & 1)) || (ox < -half && (v.roadSides & 2)) ||
                                      (oz > half && (v.roadSides & 4)) || (oz < -half && (v.roadSides & 8));
                if (!roadSide && !BuiltRunOn(v.builtSides, ox, oz, cellM))
                    continue;
            }
            // since the front reached it (none on a road's bare surface), and
            // its flame then (the tail's cover keeps a share of the points alight)
            const float pa = BareAt(v, ox, oz) ? -1e9f : fieldAt(ox, oz);
            const LingerPoint lp = LingerFlame(pa, trDraw);
            if (lp.cover <= 0.0f || (lp.cover < 1.0f && Hash01(key + 7U) >= lp.cover))
                continue;
            SurfaceTongue s;
            s.key = key;
            s.ox = ox;
            s.oz = oz;
            s.age = pa;
            s.lmax = Lc * (1.0f - kTongueSpread + 2.0f * kTongueSpread * Hash01(key + 4U));
            s.keep = keep;
            s.flame = lp;
            out.push_back(s);
        }
    }
    return g;
}

float BandResidenceSec(float trDraw, float rateMps, float flameMaxM)
{
    // (the rows CellSurfaceTongues stands its tongues in, kRowSpacing of the flame apart)
    const float rowM = std::clamp(kRowSpacing * std::max(0.05f, flameMaxM), kRowSpacingMinM, kRowSpacingMaxM);
    const float tr = std::max(trDraw, 0.5f);
    return std::clamp(kBandMinRows * rowM / std::max(rateMps, kBandMinRateMps), tr, std::max(tr, kBandMaxSec));
}

bool GetFlames(FlameView& out)
{
    if (!Enabled())
        return false;
    return FireWorld::Get().Flames(out);
}

PlantLook PlantLookOf(PlantKind kind, float h, float kwM, float flameM, const FlareShape* flare, bool torched,
                      float torchSec)
{
    PlantLook k;
    h = std::max(h, 0.3f);
    const bool thin = kind == PlantKind::Thicket || kind == PlantKind::Leafy || kind == PlantKind::Reed;
    BarkCharM(flameM, thin, k.barkWindM, k.barkLeeM);
    // The crown scorch of the surface fire, never under its flames' height.
    k.scorchTopM = std::max(CrownScorchM(kwM), 0.6f * flameM);
    k.clumpM = std::clamp(0.15f * h, 0.3f, 1.0f);
    if (torched && kind == PlantKind::Pine)
    {
        // The torch climbs the crown and burns every needle as it fills and
        // through its full flame; the trunk and branches go black with it.
        const float t0 = std::max(torchSec, 0.0f);
        k.scorchTopM = h + 1.0f;
        k.scorchRiseSec = t0 + kTorchRiseSec;
        k.burn0Sec = t0 + 0.5f;
        k.burn1Sec = t0 + kTorchSec - kTorchFallSec;
        k.scorchChar = 1.0f;
        k.goneShare = 1.0f;
        k.keptChar = 1.0f;
        k.frameTopM = h + 1.0f;
        k.glow = 1.0f;
        return k;
    }
    if (!flare)
        return k; // scorched only
    const FlareShape& s = *flare;
    switch (kind)
    {
        case PlantKind::Thicket:
            // The flame runs in at the windward base, then bursts through the
            // body: the leaves and fine twigs burn away over its rise and full
            // flame, a black skeleton of stems stays at nearly its height.
            k.scorchTopM = h + 0.5f;
            k.scorchRiseSec = s.peakSec;
            k.burn0Sec = 0.25f * s.peakSec;
            k.burn1Sec = s.peakSec + 0.8f * s.fullSec;
            k.scorchChar = 1.0f;
            k.goneShare = 1.0f - kThicketKeep;
            k.keptChar = 1.0f;
            k.frameTopM = h + 0.5f;
            k.strands = true;
            k.clumpM = std::clamp(0.3f * h, 0.5f, 1.0f);
            k.glow = 1.0f;
            break;
        case PlantKind::Leafy:
            // A weak flare on its windward lower half: half the leaves there
            // burn, the rest brown and hanging.
            k.scorchTopM = h + 0.5f;
            k.scorchRiseSec = s.peakSec + s.fullSec;
            k.burn0Sec = 0.5f;
            k.burn1Sec = s.peakSec + s.fullSec;
            k.sweepMax = kLeafySweep;
            k.scorchChar = 0.25f;
            k.goneShare = kLeafyGone;
            k.keptChar = 0.15f;
            k.frameTopM = 0.5f * h;
            k.glow = 0.6f;
            break;
        case PlantKind::Reed:
            // A fast flash: black stubble and a few charred canes.
            k.scorchTopM = h + 0.5f;
            k.scorchRiseSec = s.peakSec;
            k.burn0Sec = 0.3f;
            k.burn1Sec = s.peakSec + s.fullSec;
            k.scorchChar = 1.0f;
            k.goneShare = kReedGone;
            k.keptChar = 1.0f;
            k.keepBelowM = kReedStubbleM;
            k.frameTopM = h + 0.5f;
            k.strands = true;
            k.clumpM = 0.5f;
            k.glow = 1.0f;
            break;
        case PlantKind::Olive:
            // From the windward lower crown through it: most leaves burn, the
            // blackened frame keeps scorched brown ones.
            k.scorchTopM = h + 0.5f;
            k.scorchRiseSec = s.peakSec;
            k.burn0Sec = std::min(3.0f, 0.25f * s.peakSec);
            k.burn1Sec = s.peakSec + s.fullSec;
            k.scorchChar = 0.35f;
            k.goneShare = kOliveGone;
            k.keptChar = 0.12f;
            k.frameTopM = h + 0.5f;
            k.glow = 0.7f;
            break;
        default:
            break;
    }
    return k;
}

void PlantTable::Reset(int slotCount)
{
    slots = slotCount;
    used = 0;
    data.assign(static_cast<std::size_t>(slots) * kPlantSlotFloats, 0.0f);
    for (int s = 0; s < slots; ++s)
        Slot(s)[kPlantX] = kPlantEmpty;
}

bool PlantTable::Insert(float x, float z, int out[4], int reserve)
{
    for (int k = 0; k < 4; ++k)
        out[k] = -1;
    if (slots <= 0)
        return false;
    // (end-state agent) a refusal undoes the slots this foot took before it
    // (a half-taken foot made the table's owner rebuild it, dropping the
    // buildings' slots)
    auto undo = [this, out]()
    {
        for (int k = 0; k < 4; ++k)
            if (out[k] >= 0)
            {
                float* d = Slot(out[k]);
                std::fill(d, d + kPlantSlotFloats, 0.0f);
                d[kPlantX] = kPlantEmpty;
                --used;
                out[k] = -1;
            }
        return false;
    };
    // Its foot's bucket and, near an edge, the neighbour across it.
    const int bx = static_cast<int>(std::floor(x)), bz = static_cast<int>(std::floor(z));
    const float fx = x - static_cast<float>(bx), fz = z - static_cast<float>(bz);
    int xs[2] = {bx, bx}, zs[2] = {bz, bz};
    int nx = 1, nz = 1;
    if (fx < kPlantKeyNearM)
        xs[nx++] = bx - 1;
    else if (fx > 1.0f - kPlantKeyNearM)
        xs[nx++] = bx + 1;
    if (fz < kPlantKeyNearM)
        zs[nz++] = bz - 1;
    else if (fz > 1.0f - kPlantKeyNearM)
        zs[nz++] = bz + 1;
    const std::uint32_t mask = static_cast<std::uint32_t>(slots - 1);
    int n = 0;
    for (int i = 0; i < nx; ++i)
        for (int j = 0; j < nz; ++j)
        {
            if (kPlantLoadDiv * (used + 1 + std::max(reserve, 0)) > slots)
                return undo();
            int s = static_cast<int>(PlantBucketHash(xs[i], zs[j]) & mask);
            int found = -1;
            for (int p = 0; p < kPlantProbes; ++p)
            {
                if (Slot(s)[kPlantX] <= 0.5f * kPlantEmpty)
                {
                    found = s;
                    break;
                }
                s = static_cast<int>((static_cast<std::uint32_t>(s) + 1U) & mask);
            }
            if (found < 0)
                return undo();
            float* d = Slot(found);
            d[kPlantX] = x;
            d[kPlantZ] = z;
            d[kPlantContact] = kPlantNotYet;
            ++used;
            out[n++] = found;
        }
    return true;
}

int PlantTable::Find(float x, float z) const
{
    if (slots <= 0)
        return -1;
    const std::uint32_t mask = static_cast<std::uint32_t>(slots - 1);
    int s = static_cast<int>(PlantBucketHash(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z))) & mask);
    for (int p = 0; p < kPlantProbes; ++p)
    {
        const float* d = Slot(s);
        if (d[kPlantX] <= 0.5f * kPlantEmpty)
            return -1;
        if (std::fabs(d[kPlantX] - x) < kPlantKeyNearM && std::fabs(d[kPlantZ] - z) < kPlantKeyNearM)
            return s;
        s = static_cast<int>((static_cast<std::uint32_t>(s) + 1U) & mask);
    }
    return -1;
}

namespace
{
// A table of `slots` slots holding the buildings' feet (those with slots)
// first, then the plants' (each kept `reserve` short), then `add`. With
// dropPlants a plant that does not fit is left out (its slots -1, counted in
// dropped); otherwise any foot that does not fit fails it. On success t and
// every slot array take the new table's; on failure nothing changes.
bool PlantTableRebuild(PlantTable& t, int slots, const std::vector<PlantFootRef>& buildings,
                       const std::vector<PlantFootRef>& plants, const PlantFootRef& add, bool addIsBuilding,
                       int reserve, bool dropPlants, int& dropped)
{
    PlantTable g;
    g.Reset(slots);
    using Four = std::array<int, 4>;
    std::vector<Four> bs(buildings.size(), Four{-1, -1, -1, -1}), ps(plants.size(), Four{-1, -1, -1, -1});
    Four mine{-1, -1, -1, -1};
    int lost = 0;
    for (std::size_t i = 0; i < buildings.size(); ++i)
        if (buildings[i].slots && buildings[i].slots[0] >= 0 && !g.Insert(buildings[i].x, buildings[i].z, bs[i].data()))
            return false;
    if (addIsBuilding && !g.Insert(add.x, add.z, mine.data()))
        return false;
    for (std::size_t i = 0; i < plants.size(); ++i)
    {
        if (!plants[i].slots || plants[i].slots[0] < 0)
            continue;
        if (!g.Insert(plants[i].x, plants[i].z, ps[i].data(), reserve))
        {
            if (!dropPlants)
                return false;
            ++lost;
        }
    }
    if (!addIsBuilding && !g.Insert(add.x, add.z, mine.data(), reserve))
        return false;
    t = std::move(g);
    for (std::size_t i = 0; i < buildings.size(); ++i)
        if (buildings[i].slots && buildings[i].slots[0] >= 0)
            std::copy(bs[i].begin(), bs[i].end(), buildings[i].slots);
    for (std::size_t i = 0; i < plants.size(); ++i)
        if (plants[i].slots && plants[i].slots[0] >= 0)
            std::copy(ps[i].begin(), ps[i].end(), plants[i].slots);
    std::copy(mine.begin(), mine.end(), add.slots);
    dropped = lost;
    return true;
}
} // namespace

bool PlantTableAdd(PlantTable& t, const PlantFootRef& add, bool isBuilding, int reserve, int maxSlots,
                   const std::vector<PlantFootRef>& buildings, const std::vector<PlantFootRef>& plants, bool& grew,
                   int& dropped)
{
    grew = false;
    dropped = 0;
    if (t.slots > 0 && t.Insert(add.x, add.z, add.slots, isBuilding ? 0 : reserve))
        return true;
    // Too full: a table twice the size (and so on) holds every foot again.
    const int start = std::max(t.slots, 1);
    int largest = t.slots;
    for (int n = start * 2; n <= maxSlots; n *= 2)
    {
        largest = n;
        if (PlantTableRebuild(t, n, buildings, plants, add, isBuilding, reserve, false, dropped))
        {
            grew = true;
            return true;
        }
    }
    if (!isBuilding)
        return false; // t and every slot as they were
    // A building at the largest table: the plants make room.
    if (largest <= 0 || !PlantTableRebuild(t, largest, buildings, plants, add, true, reserve, true, dropped))
        return false;
    grew = true;
    return true;
}

void NoteFlameDraw(int nearRibbons, int farRibbons, int splats)
{
    s_flameDraw.nearRibbons = nearRibbons;
    s_flameDraw.farRibbons = farRibbons;
    s_flameDraw.splats = splats;
}

bool GetSparks(SparkView& out)
{
    if (!Enabled())
        return false;
    return FireWorld::Get().Sparks(out);
}

namespace
{
// The shape Shape::Draw is drawing belongs to a tree, a bush or a forest
// block (Begin/EndVegetationDraw); never set while the fire is off.
bool s_drawingVegetation = false;
// (followups) or to a wreck the fire burns (its char and its shell's glow;
// DrawingWreck), the marks of the shapes it is drawn inside kept on a stack
// (Begin/End pair round each shape, a vehicle's proxies inside its own).
struct WreckDrawMark
{
    bool on = false;
    float charK = 0.0f, glow = 0.0f;
};
WreckDrawMark s_wreckDraw;
std::vector<WreckDrawMark> s_wreckDrawStack;
// the wrecks whose proxies are being drawn (Begin/EndWreckProxies)
std::vector<WreckDrawMark> s_wreckProxyStack;
} // namespace

// A tree, a bush or a forest block (its shape's map type).
static bool IsVegetation(const Object* obj)
{
    const LODShape* shape = obj ? obj->GetShape() : nullptr;
    if (!shape)
        return false;
    const MapType mt = shape->GetMapType();
    return mt == MapTree || mt == MapSmallTree || mt == MapBush || mt == MapForestBorder || mt == MapForestTriangle ||
           mt == MapForestSquare;
}

bool DrawingVegetation()
{
    return s_drawingVegetation;
}

bool BeginVegetationDraw(IAnimator* source)
{
    const bool previous = s_drawingVegetation;
    if (!Enabled())
        return previous;
    bool vegetation = false;
    // Map objects without a type draw as Static; men, vehicles and weapons
    // never char, so only those are looked at.
    const render::DrawObjectKind kind = source ? source->GetDrawObjectKind() : render::DrawObjectKind::Unknown;
    if (kind == render::DrawObjectKind::Static)
        vegetation = IsVegetation(dynamic_cast<const Object*>(source));
    s_drawingVegetation = vegetation;
    // (followups) a vehicle the fire burns: its char and its shell's glow
    s_wreckDrawStack.push_back(s_wreckDraw);
    s_wreckDraw = WreckDrawMark();
    if ((kind == render::DrawObjectKind::LandVehicle || kind == render::DrawObjectKind::Aircraft) &&
        FireWorld::Get().HasWreckLooks())
    {
        WreckDrawMark m;
        if (const Object* o = dynamic_cast<const Object*>(source))
            m.on = FireWorld::Get().WreckLookOf(o, m.charK, m.glow);
        if (m.on)
            s_wreckDraw = m;
    }
    // a burning wreck's proxy (its camouflage branches, its load) burns with
    // it; its crew and weapons do not
    if (!s_wreckDraw.on && !s_wreckProxyStack.empty() && kind != render::DrawObjectKind::Man &&
        kind != render::DrawObjectKind::Weapon)
    {
        s_wreckDraw = s_wreckProxyStack.back();
        s_drawingVegetation = false;
    }
    return previous;
}

bool BeginWreckProxies(const Object* parent)
{
    if (!Enabled() || !parent || !FireWorld::Get().HasWreckLooks())
        return false;
    WreckDrawMark m;
    m.on = FireWorld::Get().WreckLookOf(parent, m.charK, m.glow);
    if (!m.on)
        return false;
    s_wreckProxyStack.push_back(m);
    return true;
}

void EndWreckProxies(bool pushed)
{
    if (pushed && !s_wreckProxyStack.empty())
        s_wreckProxyStack.pop_back();
}

void EndVegetationDraw(bool previous)
{
    if (Enabled())
    {
        s_drawingVegetation = previous;
        if (!s_wreckDrawStack.empty())
        {
            s_wreckDraw = s_wreckDrawStack.back();
            s_wreckDrawStack.pop_back();
        }
    }
}

float WreckGlowTestScale()
{
    return s_wreckGlowScale;
}
bool KeepWorldPassSetup()
{
    return Enabled() && s_keepPass;
}

bool DrawingWreck(float& charK, float& glow)
{
    if (!s_wreckDraw.on)
        return false;
    charK = s_wreckDraw.charK;
    glow = s_wreckDraw.glow;
    return true;
}

bool TreeLeavesGone(const Object* obj)
{
    if (!Enabled() || !IsVegetation(obj))
        return false;
    // A tree's or a bush's own fire decides (PlantLeavesGone). (fire round 5,
    // the owner's "the foliage burned away when no fire is touching it") What
    // it does not know (a forest block, a tree its plant fire never reached)
    // keeps its leaves and its shadow: the burn map is the ground's burn, and
    // a surface fire under a crown never reached it (the lit shader only
    // scorches such leaves now, EngineGL33_LightingShaders.cpp).
    bool known = false;
    const bool gone = FireWorld::Get().PlantLeavesGone(obj, known);
    return known && gone;
}

// ---- (physics step 15) the fire's saved state (FireSave.hpp) ----
// The image: the header, then one block each for the world's own state, the
// grid, the moisture, the receptors (HeatShadow: the compartments, the
// vehicles' parts, the plants' ledgers), the buildings, the plants' fires
// and the plant table, the wrecks and the tanks, the parked vehicles, the
// people's burns, the burnt cells' afterglow and the smoke. Objects go by
// their landscape id (Object::ID: a building's is the island's, a vehicle's
// the one World::Serialize gave it for this save; FindObject at the load's
// second pass). A load that refuses the grid's block loads no fire at all.
namespace
{
constexpr std::uint32_t kTagWorld = FireTag('F', 'W', 'L', 'D'), kTagGrid = FireTag('G', 'R', 'I', 'D'),
                        kTagMoist = FireTag('M', 'O', 'I', 'S'), kTagHeat = FireTag('H', 'S', 'H', 'D'),
                        kTagBuildings = FireTag('B', 'L', 'D', 'G'), kTagPlants = FireTag('P', 'L', 'N', 'T'),
                        kTagWrecks = FireTag('W', 'R', 'C', 'K'), kTagVehicles = FireTag('V', 'E', 'H', 'I'),
                        kTagPeople = FireTag('P', 'E', 'O', 'P'), kTagAfter = FireTag('A', 'F', 'T', 'B'),
                        kTagSmoke = FireTag('S', 'M', 'O', 'K');
constexpr std::uint32_t kWorldBlockVersion = 1, kBuildingsVersion = 1, kPlantsVersion = 1, kWrecksVersion = 1,
                        kVehiclesVersion = 1, kPeopleVersion = 1, kAfterVersion = 1, kSmokeVersion = 1;
constexpr std::uint32_t kNoObject = 0xffffffffu;

std::uint32_t SaveIdOf(const Object* o)
{
    return o ? static_cast<std::uint32_t>(o->ID()) : kNoObject;
}
Object* ObjectOfSaveId(std::uint32_t id)
{
    return id == kNoObject || !GLandscape ? nullptr : GLandscape->FindObject(static_cast<int>(id));
}
// The world's vehicles by address (their save ids): a key the fire holds as
// a bare pointer is saved only if it is still one of them.
std::unordered_map<const void*, std::uint32_t> LiveVehicleIds()
{
    std::unordered_map<const void*, std::uint32_t> out;
    if (!GLOB_WORLD)
        return out;
    for (int i = 0; i < GLOB_WORLD->NVehicles(); ++i)
    {
        Entity* e = GLOB_WORLD->GetVehicle(i);
        if (!e)
            continue;
        out.emplace(static_cast<const void*>(e), SaveIdOf(e));
        out.emplace(static_cast<const void*>(static_cast<const Object*>(e)), SaveIdOf(e));
        if (Man* m = dyn_cast<Man>(e))
            out.emplace(static_cast<const void*>(m), SaveIdOf(e));
    }
    return out;
}
void PutPlant(SaveWriter& w, const Plant& p)
{
    w.F32(p.x);
    w.F32(p.z);
    w.F32(p.y);
    w.F32(p.h);
    w.F32(p.r);
    w.U8(static_cast<std::uint8_t>(p.cls));
    w.Str(p.name);
}
void GetPlant(SaveReader& r, Plant& p)
{
    p.x = r.F32();
    p.z = r.F32();
    p.y = r.F32();
    p.h = r.F32();
    p.r = r.F32();
    p.cls = static_cast<PlantClass>(r.U8());
    r.Str(p.name);
}
template <class K, class V>
std::vector<std::pair<K, V>> SortedPairs(const std::unordered_map<K, V>& m)
{
    std::vector<std::pair<K, V>> v(m.begin(), m.end());
    std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return v;
}
template <class K>
std::vector<K> SortedKeys(const std::unordered_set<K>& s)
{
    std::vector<K> v(s.begin(), s.end());
    std::sort(v.begin(), v.end());
    return v;
}
} // namespace

bool FireWorld::HasSaveState() const
{
    if (!_grid)
        return false;
    const firespread::Stats& s = _grid->GetStats();
    return s.ignitions > 0 || s.known > 0 || !_wrecks.empty() || !_wreckLooks.empty() || !_heatVeh.empty() ||
           !_objPending.empty() || _grid->Ticking();
}

void FireWorld::SaveImage(SaveWriter& w)
{
    static_assert(std::is_trivially_copyable_v<BuildingTimeline> && std::is_trivially_copyable_v<PlantLook> &&
                      std::is_trivially_copyable_v<WreckTimeline> && std::is_trivially_copyable_v<TankerSpill> &&
                      std::is_trivially_copyable_v<WreckFuel> && std::is_trivially_copyable_v<ObjRand> &&
                      std::is_trivially_copyable_v<BurningView> && std::is_trivially_copyable_v<BurnLedger> &&
                      std::is_trivially_copyable_v<ObjectPending> && std::is_trivially_copyable_v<Moisture>,
                  "the fire's records save as bytes");
    // a heat step in parts ends first (any split gives the same result)
    if (_heatPhase)
        HeatShadowWork(Clock::now(), 1e30);
    w.U32(kFireSaveMagic);
    w.U32(kFireSaveFormat);
    const auto live = LiveVehicleIds();
    {
        const std::size_t b = w.BeginBlock(kTagWorld, kWorldBlockVersion);
        w.U32(LayoutTag({sizeof(Moisture), sizeof(ObjRand), sizeof(ObjectPending)}));
        w.U32(s_bldRunSeed);
        w.U32(s_bldSeedRolls);
        w.Bool(s_bldSeedFixed);
        w.F64(_clock);
        w.Bool(_heat);
        w.F32(_wanderDeg);
        w.Bool(_windOverride);
        w.F32(_windX);
        w.F32(_windZ);
        w.F32(_objTime);
        w.F32(_objTimeK);
        w.Bool(_tankCatch);
        w.Bool(_mPinned);
        w.Pod(_moisture);
        w.F64(_heatNextT);
        w.F64(_heatLastSim);
        w.F64(_heatIdle);
        w.F64(_heatJobT);
        w.F64(_heatRouteAt);
        w.F32(_heatWind10);
        w.F32(_heatWx);
        w.F32(_heatWz);
        w.F64(_bldLookAt);
        w.F32(_playTimer);
        w.F32(_aiTimer);
        w.U64(_objectIds);
        w.Pod(_objRand);
        w.Pod(_objLookRand);
        w.Pod(_roomRand);
        w.U32(_burnStamp);
        w.PodVec(_objPending);
        w.U64(_heatBldSeen);
        w.U64(_heatPfSeen);
        w.PodVec(_heatBldObj);
        w.PodVec(_heatPfObj);
        w.PodVec(_heatBldFlame);
        w.PodVec(_heatGroundObj);
        {
            const auto sc = SortedKeys(_heatScanned);
            w.PodVec(sc);
            const auto pw = SortedKeys(_heatPfWrecks);
            w.PodVec(pw);
        }
        w.F64(_mGlobTime);
        w.EndBlock(b);
    }
    {
        const std::size_t b = w.BeginBlock(kTagGrid, FireGrid::kSaveVersion);
        _grid->Save(w);
        w.EndBlock(b);
    }
    {
        const std::size_t b = w.BeginBlock(kTagMoist, MoistureDriver::kSaveVersion);
        _md.Save(w);
        w.EndBlock(b);
    }
    {
        const std::size_t b = w.BeginBlock(kTagHeat, HeatShadow::kSaveVersion);
        _heatShadow.Save(w);
        w.EndBlock(b);
    }
    {
        // the buildings in their order (re-registered by object at a load,
        // which rebuilds their boxes, rooms and openings), then their fires
        const std::size_t b = w.BeginBlock(kTagBuildings, kBuildingsVersion);
        w.U32(LayoutTag({sizeof(BuildingTimeline), static_cast<std::size_t>(kRoomsMax)}));
        w.Var(_bld.size());
        for (const Building& bd : _bld)
        {
            w.U32(SaveIdOf(bd.obj));
            w.U8(static_cast<std::uint8_t>(
                bd.obj && bd.obj->GetShape() ? static_cast<int>(bd.obj->GetShape()->GetMapType()) : 0));
            w.Bool(bd.veg);
            w.U32(bd.seed);
            w.F64(bd.passAt);
            w.F64(bd.lastPass);
            w.F32(bd.passKwM);
            w.F32(bd.passFlameM);
            w.I32(bd.passes);
            w.Bool(bd.scheduled);
            w.Bool(bd.ember);
            w.F64(bd.catchAt);
            w.F64(bd.tb);
            w.Pod(bd.tl);
            w.Bool(bd.physics);
            w.Pod(bd.tl0);
            w.F32(bd.footD);
            w.Bytes(bd.roomZone, sizeof(bd.roomZone));
            w.Bool(bd.live);
            w.Bool(bd.destroyed);
            w.Bool(bd.embersDone);
            w.Bool(bd.heatDone);
            w.Bool(bd.over);
            w.Bool(bd.waiting);
            w.Bytes(bd.slots, sizeof(bd.slots));
            w.Bytes(bd.xslots, sizeof(bd.xslots));
            w.F32(bd.lookDone);
            w.I32(bd.shellStage);
            w.F32(bd.nowHeat);
        }
        w.PodVec(_bldSched);
        w.PodVec(_bldLive);
        const auto seen = SortedKeys(_bldSeen);
        w.PodVec(seen);
        w.EndBlock(b);
    }
    {
        // the plants' fires in their order, their cells, the plant table's
        // taken slots (word deltas), the flares
        const std::size_t b = w.BeginBlock(kTagPlants, kPlantsVersion);
        w.U32(LayoutTag({sizeof(PlantLook), static_cast<std::size_t>(kPlantSlotFloats)}));
        w.Var(_pf.size());
        for (const PlantFire& pf : _pf)
        {
            PutPlant(w, pf.p);
            w.U8(static_cast<std::uint8_t>(pf.kind));
            w.Bytes(pf.slots, sizeof(pf.slots));
            w.F64(pf.candidate);
            w.F64(pf.contact);
            w.F64(pf.torchFront);
            w.F32(pf.kwM);
            w.F32(pf.flameM);
            w.F32(pf.dirX);
            w.F32(pf.dirZ);
            w.F32(pf.midflame);
            w.Bool(pf.scheduled);
            w.Bool(pf.flared);
            w.Bool(pf.torched);
            w.Bool(pf.final);
            w.Bool(pf.heatContact);
            w.F32(pf.heatTopM);
            w.F32(pf.flareOffSec);
            w.I32(pf.heatLevelLogged);
            w.Pod(pf.look);
        }
        const auto cells = SortedPairs(_pfCells);
        w.Var(cells.size());
        for (const auto& kv : cells)
        {
            w.U64(kv.first);
            w.PodVec(kv.second);
        }
        const auto seen = SortedKeys(_pfSeen);
        w.PodVec(seen);
        w.PodVec(_pfSched);
        w.I32(_pfMaxSlots);
        w.I32(_pfStartSlots);
        w.Bool(_pfFull);
        w.F64(_pfBumpAt);
        w.F64(_pfFinalAt);
        w.I32(_pfContacts);
        w.I32(_pfFlared);
        w.I32(_pfTorched);
        w.I32(_pfTable.slots);
        w.I32(_pfTable.used);
        {
            std::uint32_t n = 0;
            for (int s = 0; s < _pfTable.slots; ++s)
                n += _pfTable.Slot(s)[kPlantX] > 0.5f * kPlantEmpty ? 1 : 0;
            w.Var(n);
            const float* prev = nullptr;
            for (int s = 0; s < _pfTable.slots; ++s)
            {
                const float* d = _pfTable.Slot(s);
                if (d[kPlantX] <= 0.5f * kPlantEmpty)
                    continue;
                w.Var(static_cast<std::uint64_t>(s));
                PutWordDelta(w, d, prev, kPlantSlotFloats * sizeof(float));
                prev = d;
            }
        }
        w.Var(_flares.size());
        for (const Flare& fl : _flares)
        {
            PutPlant(w, fl.p);
            w.F64(fl.start);
            w.F32(fl.midflame);
            w.U32(fl.key);
            w.F32(fl.strength);
            w.F32(fl.flameM);
            w.F32(fl.dirX);
            w.F32(fl.dirZ);
            w.F32(fl.peakTip);
            w.F32(fl.peakFlame);
            w.F32(fl.tipSum);
            w.F32(fl.flameSum);
            w.I32(fl.peakN);
            w.Bool(fl.logged);
        }
        const auto flared = SortedKeys(_flared);
        w.PodVec(flared);
        w.EndBlock(b);
    }
    {
        const std::size_t b = w.BeginBlock(kTagWrecks, kWrecksVersion);
        w.U32(LayoutTag({sizeof(WreckTimeline), sizeof(TankerSpill), sizeof(WreckFuel), sizeof(ObjRand),
                         static_cast<std::size_t>(kObjectIgniteKinds)}));
        w.Var(_wrecks.size());
        for (const Wreck& wr : _wrecks)
        {
            w.U32(SaveIdOf(wr.obj.GetLink()));
            PutWreckBody(w, wr);
        }
        // the tanks holed, the wrecks the fire made (the quiet marks), the looks
        std::vector<std::pair<std::uint32_t, TankHole>> holes;
        for (const auto& kv : _tankHoles)
        {
            const auto it = live.find(kv.first);
            if (it != live.end())
                holes.emplace_back(it->second, kv.second);
        }
        std::sort(holes.begin(), holes.end(), [](const auto& a, const auto& c) { return a.first < c.first; });
        w.Var(holes.size());
        for (const auto& h : holes)
        {
            w.U32(h.first);
            w.F64(h.second.holedAt);
            w.F64(h.second.catchAt);
            w.I32(h.second.holes);
        }
        std::vector<std::uint32_t> quiet;
        for (const Object* o : _fireWrecked)
        {
            const auto it = live.find(o);
            if (it != live.end())
                quiet.push_back(it->second);
        }
        std::sort(quiet.begin(), quiet.end());
        w.PodVec(quiet);
        std::vector<std::pair<std::uint32_t, std::pair<float, float>>> looks;
        for (const auto& kv : _wreckLooks)
            if (const Object* o = kv.second.obj.GetLink())
                looks.push_back({SaveIdOf(o), {kv.second.charK, kv.second.glow}});
        std::sort(looks.begin(), looks.end(), [](const auto& a, const auto& c) { return a.first < c.first; });
        w.Var(looks.size());
        for (const auto& l : looks)
        {
            w.U32(l.first);
            w.F32(l.second.first);
            w.F32(l.second.second);
        }
        w.EndBlock(b);
    }
    {
        const std::size_t b = w.BeginBlock(kTagVehicles, kVehiclesVersion);
        w.Var(_heatVeh.size());
        for (const HeatVehicle& v : _heatVeh)
        {
            w.U32(SaveIdOf(v.obj.GetLink()));
            w.I32(v.recv);
            w.Bool(v.gone);
            w.F32(v.x);
            w.F32(v.z);
            w.F32(v.y);
            w.F32(v.ux);
            w.F32(v.uz);
            w.F32(v.halfL);
            w.F32(v.halfW);
            w.F32(v.heightM);
            w.F32(v.px);
            w.F32(v.pz);
            w.U8(static_cast<std::uint8_t>(v.cls));
            w.Bool(v.wrecked);
            w.Bool(v.consumed);
            w.F64(v.wreckedAt);
            w.F32(v.loggedTotal);
            w.I32(v.loggedParts);
            w.Bool(v.loggedDrivable);
        }
        w.EndBlock(b);
    }
    {
        // the people's burn ledgers (by man, while he is one of the world's)
        const std::size_t b = w.BeginBlock(kTagPeople, kPeopleVersion);
        w.U32(LayoutTag({sizeof(BurnLedger)}));
        std::vector<std::pair<std::uint32_t, const PersonBurn*>> people;
        for (const auto& kv : _people)
        {
            const auto it = live.find(kv.first);
            if (it != live.end())
                people.emplace_back(it->second, &kv.second);
        }
        std::sort(people.begin(), people.end(), [](const auto& a, const auto& c) { return a.first < c.first; });
        w.Var(people.size());
        for (const auto& p : people)
        {
            w.U32(p.first);
            w.Pod(p.second->l);
            w.U32(p.second->stamp);
            w.F32(p.second->flux);
            w.F32(p.second->loggedDamage);
            w.Bool(p.second->inHeat);
            w.Bool(p.second->deadLogged);
            w.I32(p.second->steps);
            w.U32(p.second->top);
            w.F32(p.second->topKw);
        }
        std::vector<std::pair<std::uint32_t, const FledMan*>> fled;
        for (const auto& kv : _fireFled)
            if (const Object* m = kv.second.man.GetLink())
                fled.emplace_back(SaveIdOf(m), &kv.second);
        std::sort(fled.begin(), fled.end(), [](const auto& a, const auto& c) { return a.first < c.first; });
        w.Var(fled.size());
        for (const auto& f : fled)
        {
            w.U32(f.first);
            w.F64(f.second->at);
            w.F32(f.second->tx);
            w.F32(f.second->tz);
        }
        w.EndBlock(b);
    }
    {
        // the burnt cells' afterglow (Draw's records; their pieces read again)
        const std::size_t b = w.BeginBlock(kTagAfter, kAfterVersion);
        w.U32(LayoutTag({sizeof(BurningView), static_cast<std::size_t>(kFlameLightSlices)}));
        const auto after = SortedKeys(
            [this]
            {
                std::unordered_set<std::uint64_t> k;
                for (const auto& kv : _after)
                    k.insert(kv.first);
                return k;
            }());
        w.Var(after.size());
        const BurningView* prev = nullptr;
        for (std::uint64_t key : after)
        {
            const Afterburn& a = _after.at(key);
            w.U64(key);
            // (its view a word delta against the one before: neighbours share most of theirs)
            PutWordDelta(w, &a.v, prev, sizeof(BurningView));
            prev = &a.v;
            w.F64(a.caught);
            w.F64(a.torchEndAt);
            w.F32(a.trDraw);
            w.F32(a.gridX);
            w.F32(a.gridZ);
            w.F32(a.light);
            w.F32(a.lightH);
            w.F32(a.ember);
            w.Bytes(a.lightAge, sizeof(a.lightAge));
            w.F64(a.lightAgeAt);
            w.F64(a.lightAgeCaught);
            w.F32(a.torchTip);
        }
        w.EndBlock(b);
    }
    {
        const std::size_t b = w.BeginBlock(kTagSmoke, kSmokeVersion);
        w.I32(_smoke.x0);
        w.I32(_smoke.z0);
        w.I32(_smoke.nx);
        w.I32(_smoke.nz);
        w.PodVec(_smoke.d);
        w.PodVec(_smoke.ground);
        w.F32(_smokeLive);
        w.EndBlock(b);
    }
}

void FireWorld::ResetForLoad()
{
    // a new grid (Ensure on a landscape it has not seen: everything the fire
    // knew goes, its buildings, plants, wrecks and receptors with it)
    _grid.reset();
    _land = nullptr;
    _mPushed = false;
    _md.Reset();
    _mGlobTime = -1.0;
    _sound.Stop();
    _voices.Stop();
}

bool FireWorld::LoadImage(SaveReader& r)
{
    if (r.U32() != kFireSaveMagic || r.U32() != kFireSaveFormat || !r.Ok())
    {
        LOG_WARN(Script, "UDFIRE;event=load;result=refused;why=header");
        return false;
    }
    ResetForLoad();
    std::uint32_t tag = 0, ver = 0;
    SaveReader body;
    bool haveGrid = false;
    int blocks = 0, skipped = 0;
    while (r.NextBlock(tag, ver, body))
    {
        blocks++;
        if (tag == kTagWorld)
        {
            if (ver != kWorldBlockVersion ||
                body.U32() != LayoutTag({sizeof(Moisture), sizeof(ObjRand), sizeof(ObjectPending)}))
                return false;
            s_bldRunSeed = body.U32();
            s_bldSeedRolls = body.U32();
            const bool fixed = body.Bool();
            const double clock = body.F64();
            _heat = body.Bool();
            _wanderDeg = body.F32();
            _windOverride = body.Bool();
            _windX = body.F32();
            _windZ = body.F32();
            _objTime = body.F32();
            _objTimeK = body.F32();
            _tankCatch = body.Bool();
            _mPinned = body.Bool();
            body.Pod(_moisture);
            // a new grid for the loaded world (its run seed kept: the
            // buildings' draws are this run's)
            {
                const bool keepFixed = s_bldSeedFixed;
                s_bldSeedFixed = true;
                Ensure();
                s_bldSeedFixed = keepFixed;
                (void)fixed;
            }
            _clock = clock;
            _heatNextT = body.F64();
            _heatLastSim = body.F64();
            _heatIdle = body.F64();
            _heatJobT = body.F64();
            _heatRouteAt = body.F64();
            _heatWind10 = body.F32();
            _heatWx = body.F32();
            _heatWz = body.F32();
            _bldLookAt = body.F64();
            _playTimer = body.F32();
            _aiTimer = body.F32();
            _objectIds = body.U64();
            body.Pod(_objRand);
            body.Pod(_objLookRand);
            body.Pod(_roomRand);
            _burnStamp = body.U32();
            body.PodVec(_objPending);
            _heatBldSeen = static_cast<std::size_t>(body.U64());
            _heatPfSeen = static_cast<std::size_t>(body.U64());
            body.PodVec(_heatBldObj);
            body.PodVec(_heatPfObj);
            body.PodVec(_heatBldFlame);
            body.PodVec(_heatGroundObj);
            std::vector<std::uint64_t> sc, pw;
            body.PodVec(sc);
            body.PodVec(pw);
            _heatScanned.insert(sc.begin(), sc.end());
            _heatPfWrecks.insert(pw.begin(), pw.end());
            _mGlobTime = body.F64();
            if (!body.Ok())
                return false;
        }
        else if (tag == kTagGrid)
        {
            if (!_grid || !_grid->Load(body, ver))
            {
                LOG_WARN(Script, "UDFIRE;event=load;result=refused;why=grid;version={}", ver);
                Clear();
                return false;
            }
            haveGrid = true;
            // (Params::crown) the saved fire's switch (its grid's Params)
            _crown = _grid->GetParams().crown;
            _stand = _grid->GetParams().stand;
        }
        else if (tag == kTagMoist)
        {
            if (!_md.Load(body, ver))
            {
                _md.Reset();
                skipped++;
            }
            _mPushed = false;
        }
        else if (tag == kTagHeat)
        {
            if (!_heatShadow.Load(body, ver))
            {
                // its receptors start again (the buildings fall back to their timelines)
                HeatShadowReset();
                skipped++;
            }
        }
        else if (tag == kTagBuildings && _grid)
        {
            if (ver != kBuildingsVersion ||
                body.U32() != LayoutTag({sizeof(BuildingTimeline), static_cast<std::size_t>(kRoomsMax)}))
            {
                skipped++;
                continue;
            }
            const std::size_t n = body.Count(8);
            bool ok = body.Ok();
            for (std::size_t k = 0; k < n && ok; ++k)
            {
                Object* obj = ObjectOfSaveId(body.U32());
                const MapType mt = static_cast<MapType>(body.U8());
                const int idx = obj && obj->GetShape() ? RegisterBuilding(obj, obj->GetShape(), mt) : -1;
                if (idx != static_cast<int>(k))
                {
                    // (its island's objects are not the saved ones: no buildings' fires)
                    LOG_WARN(Script, "UDFIRE;event=load;buildings=lost;at={};of={}", k, n);
                    ok = false;
                    break;
                }
                Building& bd = _bld[k];
                bd.veg = body.Bool();
                bd.seed = body.U32();
                bd.passAt = body.F64();
                bd.lastPass = body.F64();
                bd.passKwM = body.F32();
                bd.passFlameM = body.F32();
                bd.passes = body.I32();
                bd.scheduled = body.Bool();
                bd.ember = body.Bool();
                bd.catchAt = body.F64();
                bd.tb = body.F64();
                body.Pod(bd.tl);
                bd.physics = body.Bool();
                body.Pod(bd.tl0);
                bd.footD = body.F32();
                body.Bytes(bd.roomZone, sizeof(bd.roomZone));
                bd.live = body.Bool();
                bd.destroyed = body.Bool();
                bd.embersDone = body.Bool();
                bd.heatDone = body.Bool();
                bd.over = body.Bool();
                bd.waiting = body.Bool();
                body.Bytes(bd.slots, sizeof(bd.slots));
                body.Bytes(bd.xslots, sizeof(bd.xslots));
                bd.lookDone = body.F32();
                bd.shellStage = body.I32();
                bd.nowHeat = body.F32();
                ok = body.Ok();
            }
            body.PodVec(_bldSched);
            body.PodVec(_bldLive);
            std::vector<std::uint64_t> seen;
            body.PodVec(seen);
            _bldSeen.insert(seen.begin(), seen.end());
            for (int i : _bldSched)
                ok = ok && i >= 0 && i < static_cast<int>(_bld.size());
            for (int i : _bldLive)
                ok = ok && i >= 0 && i < static_cast<int>(_bld.size());
            if (!ok || !body.Ok())
            {
                // their fires go (each as known, not burning)
                _bldSched.clear();
                _bldLive.clear();
                for (Building& bd : _bld)
                {
                    bd.live = bd.scheduled = bd.physics = false;
                    bd.catchAt = -1.0;
                    std::fill(std::begin(bd.slots), std::end(bd.slots), -1);
                }
                skipped++;
            }
        }
        else if (tag == kTagPlants && _grid)
        {
            if (ver != kPlantsVersion ||
                body.U32() != LayoutTag({sizeof(PlantLook), static_cast<std::size_t>(kPlantSlotFloats)}))
            {
                skipped++;
                continue;
            }
            const std::size_t n = body.Count(24);
            _pf.clear();
            _pfByKey.clear();
            for (std::size_t k = 0; k < n && body.Ok(); ++k)
            {
                PlantFire pf;
                GetPlant(body, pf.p);
                pf.kind = static_cast<PlantKind>(body.U8());
                body.Bytes(pf.slots, sizeof(pf.slots));
                pf.candidate = body.F64();
                pf.contact = body.F64();
                pf.torchFront = body.F64();
                pf.kwM = body.F32();
                pf.flameM = body.F32();
                pf.dirX = body.F32();
                pf.dirZ = body.F32();
                pf.midflame = body.F32();
                pf.scheduled = body.Bool();
                pf.flared = body.Bool();
                pf.torched = body.Bool();
                pf.final = body.Bool();
                pf.heatContact = body.Bool();
                pf.heatTopM = body.F32();
                pf.flareOffSec = body.F32();
                pf.heatLevelLogged = body.I32();
                body.Pod(pf.look);
                _pfByKey[PlantKey(pf.p.x, pf.p.z)] = static_cast<int>(_pf.size());
                _pf.push_back(std::move(pf));
            }
            const std::size_t nc = body.Count(9);
            for (std::size_t k = 0; k < nc && body.Ok(); ++k)
            {
                const std::uint64_t key = body.U64();
                body.PodVec(_pfCells[key]);
            }
            std::vector<std::uint64_t> seen;
            body.PodVec(seen);
            _pfSeen.insert(seen.begin(), seen.end());
            body.PodVec(_pfSched);
            _pfMaxSlots = body.I32();
            _pfStartSlots = body.I32();
            _pfFull = body.Bool();
            _pfBumpAt = body.F64();
            _pfFinalAt = body.F64();
            _pfContacts = body.I32();
            _pfFlared = body.I32();
            _pfTorched = body.I32();
            const int slots = body.I32();
            const int used = body.I32();
            bool ok = body.Ok() && slots >= 0 && slots <= kPlantSlotsMax && (slots & (slots - 1)) == 0;
            if (ok)
            {
                _pfTable = PlantTable();
                if (slots > 0)
                    _pfTable.Reset(slots);
                _pfTable.used = used;
                const std::size_t nt = body.Count(2);
                const float* prev = nullptr;
                for (std::size_t k = 0; k < nt && ok; ++k)
                {
                    const int s = static_cast<int>(body.Var());
                    ok = body.Ok() && s >= 0 && s < slots &&
                         GetWordDelta(body, _pfTable.Slot(s), prev, kPlantSlotFloats * sizeof(float));
                    prev = ok ? _pfTable.Slot(s) : nullptr;
                }
            }
            const std::size_t nf = ok ? body.Count(24) : 0;
            for (std::size_t k = 0; k < nf && body.Ok(); ++k)
            {
                Flare fl;
                GetPlant(body, fl.p);
                fl.start = body.F64();
                fl.midflame = body.F32();
                fl.key = body.U32();
                fl.strength = body.F32();
                fl.flameM = body.F32();
                fl.dirX = body.F32();
                fl.dirZ = body.F32();
                fl.peakTip = body.F32();
                fl.peakFlame = body.F32();
                fl.tipSum = body.F32();
                fl.flameSum = body.F32();
                fl.peakN = body.I32();
                fl.logged = body.Bool();
                _flares.push_back(std::move(fl));
            }
            std::vector<std::uint64_t> flared;
            body.PodVec(flared);
            _flared.insert(flared.begin(), flared.end());
            for (const auto& kv : _pfCells)
                for (int i : kv.second)
                    ok = ok && i >= 0 && i < static_cast<int>(_pf.size());
            for (int i : _pfSched)
                ok = ok && i >= 0 && i < static_cast<int>(_pf.size());
            if (!ok || !body.Ok())
            {
                ClearPlants();
                _flares.clear();
                _flared.clear();
                skipped++;
            }
            ++_pfVersion;
            _pfDirty = true;
        }
        else if (tag == kTagWrecks && _grid)
        {
            if (ver != kWrecksVersion ||
                body.U32() != LayoutTag({sizeof(WreckTimeline), sizeof(TankerSpill), sizeof(WreckFuel), sizeof(ObjRand),
                                         static_cast<std::size_t>(kObjectIgniteKinds)}))
            {
                skipped++;
                continue;
            }
            const std::size_t n = body.Count(16);
            for (std::size_t k = 0; k < n && body.Ok(); ++k)
            {
                Wreck wr;
                wr.obj = ObjectOfSaveId(body.U32());
                GetWreckBody(body, wr);
                _wrecks.push_back(std::move(wr));
            }
            const std::size_t nh = body.Count(24);
            for (std::size_t k = 0; k < nh && body.Ok(); ++k)
            {
                const Object* o = ObjectOfSaveId(body.U32());
                TankHole h;
                h.holedAt = body.F64();
                h.catchAt = body.F64();
                h.holes = body.I32();
                if (o)
                    _tankHoles[o] = h;
            }
            std::vector<std::uint32_t> quiet;
            body.PodVec(quiet);
            for (std::uint32_t id : quiet)
                if (const Object* o = ObjectOfSaveId(id))
                    _fireWrecked.insert(o);
            const std::size_t nl = body.Count(12);
            for (std::size_t k = 0; k < nl && body.Ok(); ++k)
            {
                Object* o = ObjectOfSaveId(body.U32());
                WreckLook look;
                look.obj = o;
                look.charK = body.F32();
                look.glow = body.F32();
                if (o)
                    _wreckLooks[o] = look;
            }
            if (!body.Ok())
            {
                _wrecks.clear();
                _tankHoles.clear();
                _fireWrecked.clear();
                _wreckLooks.clear();
                skipped++;
            }
        }
        else if (tag == kTagVehicles && _grid)
        {
            if (ver != kVehiclesVersion)
            {
                skipped++;
                continue;
            }
            const std::size_t n = body.Count(16);
            for (std::size_t k = 0; k < n && body.Ok(); ++k)
            {
                HeatVehicle v;
                Object* o = ObjectOfSaveId(body.U32());
                v.obj = o;
                v.recv = body.I32();
                v.gone = body.Bool();
                v.x = body.F32();
                v.z = body.F32();
                v.y = body.F32();
                v.ux = body.F32();
                v.uz = body.F32();
                v.halfL = body.F32();
                v.halfW = body.F32();
                v.heightM = body.F32();
                v.px = body.F32();
                v.pz = body.F32();
                v.cls = static_cast<VehicleClass>(body.U8());
                v.wrecked = body.Bool();
                v.consumed = body.Bool();
                v.wreckedAt = body.F64();
                v.loggedTotal = body.F32();
                v.loggedParts = body.I32();
                v.loggedDrivable = body.Bool();
                if (o)
                    _heatVehByObj[o] = static_cast<int>(_heatVeh.size());
                _heatVeh.push_back(std::move(v));
            }
            if (!body.Ok())
            {
                _heatVeh.clear();
                _heatVehByObj.clear();
                skipped++;
            }
        }
        else if (tag == kTagPeople && _grid)
        {
            if (ver != kPeopleVersion || body.U32() != LayoutTag({sizeof(BurnLedger)}))
            {
                skipped++;
                continue;
            }
            const std::size_t n = body.Count(16);
            for (std::size_t k = 0; k < n && body.Ok(); ++k)
            {
                Object* o = ObjectOfSaveId(body.U32());
                PersonBurn pb;
                body.Pod(pb.l);
                pb.stamp = body.U32();
                pb.flux = body.F32();
                pb.loggedDamage = body.F32();
                pb.inHeat = body.Bool();
                pb.deadLogged = body.Bool();
                pb.steps = body.I32();
                pb.top = body.U32();
                pb.topKw = body.F32();
                if (Man* m = dyn_cast<Man>(o))
                    _people[static_cast<const void*>(m)] = pb;
            }
            const std::size_t nf = body.Count(12);
            for (std::size_t k = 0; k < nf && body.Ok(); ++k)
            {
                Object* o = ObjectOfSaveId(body.U32());
                FledMan f;
                f.man = o;
                f.at = body.F64();
                f.tx = body.F32();
                f.tz = body.F32();
                if (Man* m = dyn_cast<Man>(o))
                    _fireFled[static_cast<const void*>(m)] = f;
            }
            if (!body.Ok())
            {
                _people.clear();
                _fireFled.clear();
                skipped++;
            }
        }
        else if (tag == kTagAfter && _grid)
        {
            const std::uint32_t layout = ver == kAfterVersion ? body.U32() : 0u;
            // (crown round 4) a crown round 2 save's views: BurningView before
            // crownRun (kBurningViewBytesR2), read and widened (BurningViewFromR2)
            const bool r2 = layout == LayoutTag({kBurningViewBytesR2, static_cast<std::size_t>(kFlameLightSlices)});
            if (ver != kAfterVersion ||
                (!r2 && layout != LayoutTag({sizeof(BurningView), static_cast<std::size_t>(kFlameLightSlices)})))
            {
                skipped++;
                continue;
            }
            const std::size_t n = body.Count(16);
            BurningView prev;
            unsigned char prevR2[kBurningViewBytesR2] = {};
            bool havePrev = false;
            for (std::size_t k = 0; k < n && body.Ok(); ++k)
            {
                const std::uint64_t key = body.U64();
                Afterburn a;
                if (r2)
                {
                    unsigned char old[kBurningViewBytesR2];
                    GetWordDelta(body, old, havePrev ? prevR2 : nullptr, kBurningViewBytesR2);
                    std::memcpy(prevR2, old, kBurningViewBytesR2);
                    BurningViewFromR2(old, a.v);
                }
                else
                    GetWordDelta(body, &a.v, havePrev ? &prev : nullptr, sizeof(BurningView));
                prev = a.v;
                havePrev = true;
                a.caught = body.F64();
                a.torchEndAt = body.F64();
                a.trDraw = body.F32();
                a.gridX = body.F32();
                a.gridZ = body.F32();
                a.light = body.F32();
                a.lightH = body.F32();
                a.ember = body.F32();
                body.Bytes(a.lightAge, sizeof(a.lightAge));
                a.lightAgeAt = body.F64();
                a.lightAgeCaught = body.F64();
                a.torchTip = body.F32();
                a.frame = _drawFrame;
                _after[key] = std::move(a);
            }
            if (!body.Ok())
            {
                _after.clear();
                skipped++;
            }
        }
        else if (tag == kTagSmoke && _grid)
        {
            if (ver != kSmokeVersion)
            {
                skipped++;
                continue;
            }
            SmokeField s;
            s.x0 = body.I32();
            s.z0 = body.I32();
            s.nx = body.I32();
            s.nz = body.I32();
            body.PodVec(s.d);
            body.PodVec(s.ground);
            const float liveSmoke = body.F32();
            const std::size_t cells =
                static_cast<std::size_t>(std::max(s.nx, 0)) * static_cast<std::size_t>(std::max(s.nz, 0));
            if (body.Ok() && s.d.size() == cells && s.ground.size() == cells)
            {
                s.src.assign(cells, 0.0f);
                s.heat.assign(cells, 0.0f);
                s.woody.assign(cells, 0.0f);
                _smoke = std::move(s);
                _smokeLive = liveSmoke;
            }
            else
                skipped++;
        }
        else
            skipped++; // a block this build does not know
    }
    if (!r.Ok() || !haveGrid)
    {
        LOG_WARN(Script, "UDFIRE;event=load;result=refused;why={}", haveGrid ? "damaged" : "nogrid");
        Clear();
        return false;
    }
    // every slot a plant or a building holds within the table (else none: their
    // looks are written again as they next change), then the table's looks as
    // their states give them
    {
        auto fix = [&](int* slots, int n)
        {
            for (int k = 0; k < n; ++k)
                if (slots[k] >= _pfTable.slots)
                    slots[k] = -1;
        };
        for (PlantFire& pf : _pf)
            fix(pf.slots, 4);
        for (Building& bd : _bld)
        {
            fix(bd.slots, 4);
            fix(bd.xslots[0], 4);
            fix(bd.xslots[1], 4);
        }
    }
    RewriteTableLooks();
    _pfDirty = true;
    LOG_INFO(Script,
             "UDFIRE;event=load;result=ok;blocks={};skipped={};cells={};burning={};buildings={};plants={};wrecks={};"
             "vehicles={};people={};simt={:.1f};clock={:.1f};heat={}",
             blocks, skipped, _grid->GetStats().ignitions, _grid->GetStats().burning, _bld.size(), _pf.size(),
             _wrecks.size(), _heatVeh.size(), _people.size(), _grid->GetStats().simTime, _clock, _heat ? 1 : 0);
    return true;
}

// ---- (physics step 15) multiplayer: the server decides, the clients draw ----
// The server (the host, or a dedicated server's world) runs the whole fire.
// Each kMpSyncSec it sends every client in play one delta (FireSyncMessage
// kind 0): a header (its epoch, its clocks and switches), the grid's records
// (FireGrid::SyncWrite: the cells that caught, burn out or have their drawn
// arrival move, the holdovers, the moisture classes) and the objects'
// records: each building on fire (its fields and its compartments), each
// wreck (its fuel inventory and timeline), each wreck look, each quiet mark,
// each parked vehicle burning (its parts), each plant whose look its ledgers
// set, and the hot ground the AI's paths read, in 64 m blocks. Every record
// goes through a channel (FireSave.hpp SyncSender): only what changed, as a
// word delta against what was sent. A client that joins late (or misses a
// sync) asks for a snapshot (kind 3) and is sent the records as last sent
// (kind 1), so the deltas that follow apply to it as to every other client.
// A client's grid is a replica (FireGrid::SetReplica): it never steps the
// spread, and no ignition, catch or wreck is decided on it. Outcomes go the
// engine's own way: a burn on a man through the damage path (the server
// asks a remote owner, AskForDammage with kBurnAmmo); a parked vehicle's
// heat damage and its wreck (no fireball) as events (kind 2) its owner
// applies, every machine marking it quiet first; a holed tank's roll (made
// where the hit is, the vehicle's owner) as an event to every machine.
namespace
{
constexpr std::uint32_t kMpMagic = FireTag('U', 'D', 'F', 'M'), kMpEventMagic = FireTag('U', 'D', 'F', 'E');
// 2: the crown switches (Params::crown, ::stand) after heat (crown round 2:
// a client drew the stand's torches and reported crown= by its own).
constexpr std::uint32_t kMpFormat = 2;
constexpr double kMpSyncSec = 1.0, kMpAskSec = 3.0, kMpStatSec = 10.0;
constexpr int kMpKindDelta = 0, kMpKindSnapshot = 1, kMpKindEvent = 2, kMpKindAsk = 3;
constexpr std::uint64_t kMpBuilding = 0x21, kMpWreck = 0x22, kMpLook = 0x23, kMpQuiet = 0x24, kMpVehicle = 0x25,
                        kMpPlant = 0x26, kMpHot = 0x27;
constexpr std::uint8_t kMpEvVehDamage = 1, kMpEvVehWreck = 2, kMpEvTankHole = 3;
constexpr int kMpHotBlock = 16; // cells a side of a hot ground block (64 m)

std::uint64_t NetIdOf(const Object* o)
{
    if (!o)
        return 0;
    const NetworkId id = o->GetNetworkId();
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(id.creator)) << 32) |
           static_cast<std::uint32_t>(id.id);
}
Object* ObjectOfNetId(std::uint64_t key)
{
    if (key == 0)
        return nullptr;
    NetworkId id(static_cast<int>(static_cast<std::uint32_t>(key >> 32)),
                 static_cast<int>(static_cast<std::uint32_t>(key & 0xffffffffu)));
    if (id.creator == STATIC_OBJECT)
        return GLandscape ? GLandscape->FindObject(id.id) : nullptr;
    return dynamic_cast<Object*>(GetNetworkManager().GetObject(id));
}
std::uint64_t MpKey(std::uint64_t kind, std::uint64_t id)
{
    return (kind << 56) | (id & 0x00ffffffffffffffull);
}
// (a network id's 56 bits: its creator's low 24 and its id)
std::uint64_t MpObjKey(std::uint64_t kind, std::uint64_t netId)
{
    return MpKey(kind, ((netId >> 32) & 0xffffffull) << 32 | (netId & 0xffffffffull));
}
std::uint64_t MpKindOf(std::uint64_t key)
{
    return key >> 56;
}
} // namespace

void FireWorld::PutWreckBody(SaveWriter& w, const Wreck& wr)
{
    w.Bool(wr.hadObject);
    w.U64(wr.id);
    w.Pod(wr.tl);
    w.F64(wr.born);
    w.F64(wr.age);
    w.F32(wr.x);
    w.F32(wr.z);
    w.F32(wr.groundY);
    w.F32(wr.aboveM);
    w.F32(wr.ux);
    w.F32(wr.uz);
    w.F32(wr.halfL);
    w.F32(wr.halfW);
    w.F32(wr.heightM);
    w.F32(wr.diamM);
    w.F32(wr.gone);
    w.I32(wr.blastsDone);
    w.F32(wr.crackleCredit);
    w.F32(wr.ballR);
    w.F64(wr.flashUntil);
    w.F32(wr.flashX);
    w.F32(wr.flashZ);
    w.Bytes(wr.lit, sizeof(wr.lit));
    w.F32(wr.firstLitAge);
    w.Pod(wr.rng);
    w.Bool(wr.spilled);
    w.Pod(wr.spill);
    w.Bool(wr.inv);
    w.Pod(wr.fuel);
    w.F64(wr.invAcc);
    w.Bool(wr.flameOutLogged);
}

void FireWorld::GetWreckBody(SaveReader& r, Wreck& wr)
{
    wr.hadObject = r.Bool();
    wr.id = r.U64();
    r.Pod(wr.tl);
    wr.born = r.F64();
    wr.age = r.F64();
    wr.x = r.F32();
    wr.z = r.F32();
    wr.groundY = r.F32();
    wr.aboveM = r.F32();
    wr.ux = r.F32();
    wr.uz = r.F32();
    wr.halfL = r.F32();
    wr.halfW = r.F32();
    wr.heightM = r.F32();
    wr.diamM = r.F32();
    wr.gone = r.F32();
    wr.blastsDone = r.I32();
    wr.crackleCredit = r.F32();
    wr.ballR = r.F32();
    wr.flashUntil = r.F64();
    wr.flashX = r.F32();
    wr.flashZ = r.F32();
    r.Bytes(wr.lit, sizeof(wr.lit));
    wr.firstLitAge = r.F32();
    r.Pod(wr.rng);
    wr.spilled = r.Bool();
    r.Pod(wr.spill);
    wr.inv = r.Bool();
    r.Pod(wr.fuel);
    wr.invAcc = r.F64();
    wr.flameOutLogged = r.Bool();
}

int FireWorld::MpRoleNow() const
{
    if (!GLOB_WORLD || GLOB_WORLD->GetMode() != GModeNetware)
        return 0;
    return GetNetworkManager().IsServer() ? 1 : 2;
}

void FireWorld::MpReset()
{
    _mpTxGrid.Clear();
    _mpTxObj.Clear();
    _mpRxGrid.Clear();
    _mpRxObj.Clear();
    _mpBase = false;
    _mpLastSeq = 0;
    _mpHouses.clear();
    _mpVehFires.clear();
    _mpHotBlocks.clear();
}

void FireWorld::MpFrame(float dt)
{
    const int role = MpRoleNow();
    if (role != _mpRole)
    {
        LOG_INFO(Script, "UDFIRE;event=mprole;role={};was={}", role, _mpRole);
        _mpRole = role;
        _mpActive = false;
        MpReset();
        _mpEpoch++;
        if (_grid)
            _grid->SetReplica(false);
    }
    if (role == 0)
        return;
    _mpClock += dt;
    if (role == 2)
    {
        // its server's syncs came, and it has no base (a late join, a sync
        // missed): ask for a snapshot, now and again
        if (_mpActive && !_mpBase && _mpClock - _mpAskAt >= kMpAskSec)
        {
            _mpAskAt = _mpClock;
            GetNetworkManager().FireSync(kMpKindAsk, AutoArray<char>(), -1);
        }
        if (_grid && _heat && !_hot.Empty())
            s_hotAt = Glob.time.toFloat(); // (the copy stays live while it is fed)
        // its houses' clocks run on between syncs (their rooms as last sent)
        for (auto& kv : _mpHouses)
            if (kv.second.firstFlameT >= 0.0f && kv.second.outT < 0.0f)
                kv.second.t += dt * _objTime;
    }
    else if (_grid && _heat && _mpClock - _mpSyncAt >= kMpSyncSec)
    {
        // (the server's syncs follow the heat switch: off, every machine
        // runs its own fire as before)
        _mpSyncAt = _mpClock;
        SaveWriter w;
        MpWrite(w, false);
        AutoArray<char> data;
        data.Resize(static_cast<int>(w.Size()));
        std::memcpy(data.Data(), w.Data().data(), w.Size());
        GetNetworkManager().FireSync(kMpKindDelta, data, -1);
        _mpBytesOut += static_cast<long long>(w.Size());
        _mpPeak = std::max(_mpPeak, w.Size());
        _mpSyncs++;
    }
    if (_mpClock - _mpStatAt >= kMpStatSec)
    {
        const double span = std::max(_mpClock - _mpStatAt, 1e-3);
        LOG_INFO(Script,
                 "UDFIRE;event=mpstats;role={};seq={};syncs={};outBps={:.0f};inBps={:.0f};peak={};snapshots={};"
                 "lost={};gridKept={};objKept={};keptBytes={};cells={};burning={}",
                 role, role == 1 ? _mpSeq : _mpLastSeq, _mpSyncs, static_cast<double>(_mpBytesOut) / span,
                 static_cast<double>(_mpBytesIn) / span, _mpPeak, _mpSnapshots, _mpLost, _mpTxGrid.Count(),
                 _mpTxObj.Count(), _mpTxGrid.Bytes() + _mpTxObj.Bytes(), _grid ? _grid->GetStats().ignitions : 0,
                 _grid ? _grid->GetStats().burning : 0);
        _mpStatAt = _mpClock;
        _mpBytesOut = _mpBytesIn = 0;
        _mpPeak = 0;
        _mpSyncs = 0;
    }
}

void FireWorld::MpWrite(SaveWriter& w, bool snapshot)
{
    // (a heat step still in parts is sent as it stands: the receptors' draw
    // state between their objects' steps; the next sync has the rest)
    if (!snapshot)
        ++_mpSeq;
    w.U32(kMpMagic);
    w.U32(kMpFormat);
    w.U32(_mpSeq);
    w.U32(_mpEpoch);
    w.F64(_clock);
    w.Bool(_heat);
    w.Bool(_crown);
    w.Bool(_stand);
    w.F32(_wanderDeg);
    w.Bool(_windOverride);
    w.F32(_windX);
    w.F32(_windZ);
    w.F32(_objTime);
    w.F32(_objTimeK);
    if (snapshot)
        _grid->SyncSnapshot(w, _mpTxGrid);
    else
        _grid->SyncWrite(w, _mpTxGrid);
    SaveWriter body;
    int n = 0;
    if (snapshot)
        n = _mpTxObj.Snapshot(body);
    else
        MpObjects(body, n);
    w.Var(static_cast<std::uint64_t>(n));
    w.Bytes(body.Data().data(), body.Size());
}

void FireWorld::MpObjects(SaveWriter& body, int& n)
{
    std::unordered_set<std::uint64_t> now;
    SaveWriter rec;
    auto put = [&](std::uint64_t key)
    {
        now.insert(key);
        if (_mpTxObj.Put(body, key, rec.Data().data(), rec.Size()))
            n++;
    };
    // the buildings the fire has reached
    for (std::size_t k = 0; k < _bld.size(); ++k)
    {
        const Building& b = _bld[k];
        if (!b.obj || (b.catchAt < 0.0 && b.passes == 0 && !b.scheduled))
            continue;
        rec.Clear();
        rec.U32(static_cast<std::uint32_t>(b.obj->ID()));
        rec.U8(static_cast<std::uint8_t>(b.obj->GetShape() ? static_cast<int>(b.obj->GetShape()->GetMapType()) : 0));
        rec.F64(b.passAt - _clock);
        rec.F64(b.lastPass - _clock);
        rec.F32(b.passKwM);
        rec.F32(b.passFlameM);
        rec.I32(b.passes);
        rec.F64(b.catchAt < 0.0 ? -1.0 : _clock - b.catchAt);
        rec.F64(b.tb);
        rec.Pod(b.tl);
        rec.Bool(b.physics);
        rec.Pod(b.tl0);
        rec.F32(b.footD);
        rec.Bytes(b.roomZone, sizeof(b.roomZone));
        rec.Bool(b.live);
        rec.Bool(b.over);
        rec.Bool(b.waiting);
        rec.F32(b.nowHeat);
        const House* h = b.physics ? HeatHouse(b) : nullptr;
        rec.Bool(h != nullptr);
        if (h)
            SaveHouse(rec, *h);
        put(MpKey(kMpBuilding, static_cast<std::uint32_t>(b.obj->ID())));
    }
    // the wrecks, their looks, the quiet marks
    for (const Wreck& wr : _wrecks)
    {
        rec.Clear();
        rec.U64(NetIdOf(wr.obj.GetLink()));
        rec.F64(_clock - wr.born);
        PutWreckBody(rec, wr);
        put(MpKey(kMpWreck, wr.id));
    }
    for (const auto& kv : _wreckLooks)
    {
        const Object* o = kv.second.obj.GetLink();
        if (!o)
            continue;
        rec.Clear();
        rec.U64(NetIdOf(o));
        rec.F32(kv.second.charK);
        rec.F32(kv.second.glow);
        put(MpObjKey(kMpLook, NetIdOf(o)));
    }
    {
        const auto live = LiveVehicleIds();
        for (const Object* o : _fireWrecked)
        {
            if (!live.count(o))
                continue;
            rec.Clear();
            rec.U64(NetIdOf(o));
            put(MpObjKey(kMpQuiet, NetIdOf(o)));
        }
    }
    // the parked vehicles burning: their parts
    for (const HeatVehicle& hv : _heatVeh)
    {
        const Object* o = hv.obj.GetLink();
        const VehicleFire* vf = _heatShadow.VehicleFireOf(hv.recv);
        if (!o || !vf || !VehicleDamaged(*vf))
            continue;
        rec.Clear();
        rec.U64(NetIdOf(o));
        rec.F32(hv.x);
        rec.F32(hv.z);
        rec.F32(hv.y);
        rec.F32(hv.ux);
        rec.F32(hv.uz);
        rec.F32(hv.halfL);
        rec.F32(hv.halfW);
        rec.F32(hv.heightM);
        rec.U8(static_cast<std::uint8_t>(hv.cls));
        rec.Bool(hv.gone);
        rec.Bool(hv.consumed);
        rec.Bool(hv.wrecked);
        rec.Pod(*vf);
        put(MpObjKey(kMpVehicle, NetIdOf(o)));
    }
    // the plants whose look their ledgers set (heat on; the others' look each
    // machine draws from the cells it has)
    for (const PlantFire& pf : _pf)
    {
        if (!pf.heatContact)
            continue;
        rec.Clear();
        rec.F32(pf.p.x);
        rec.F32(pf.p.z);
        rec.Pod(pf.look);
        rec.F32(pf.heatTopM);
        rec.F32(pf.flareOffSec);
        rec.F64(pf.contact < 0.0 ? -1.0 : _clock - pf.contact);
        rec.Bool(pf.flared);
        rec.F32(pf.dirX);
        rec.F32(pf.dirZ);
        put(MpKey(kMpPlant, PlantKey(pf.p.x, pf.p.z) & 0x00ffffffffffffffull));
    }
    // the hot ground (heat on), in 64 m blocks, those not all cool
    if (_heat && !_hot.Empty())
    {
        const float bm = kHotCellM * static_cast<float>(kMpHotBlock);
        const int nx = _hot.Width(), nz = _hot.Height();
        const float x0 = _hot.X0(), z0 = _hot.Z0();
        const int bi0 = static_cast<int>(std::floor(x0 / bm)), bj0 = static_cast<int>(std::floor(z0 / bm));
        const int bi1 = static_cast<int>(std::floor((x0 + nx * kHotCellM) / bm)),
                  bj1 = static_cast<int>(std::floor((z0 + nz * kHotCellM) / bm));
        for (int bj = bj0; bj <= bj1; ++bj)
            for (int bi = bi0; bi <= bi1; ++bi)
            {
                std::uint8_t cls[kMpHotBlock * kMpHotBlock], eta[kMpHotBlock * kMpHotBlock];
                bool any = false;
                for (int b = 0; b < kMpHotBlock; ++b)
                    for (int a = 0; a < kMpHotBlock; ++a)
                    {
                        const float x = (static_cast<float>(bi * kMpHotBlock + a) + 0.5f) * kHotCellM;
                        const float z = (static_cast<float>(bj * kMpHotBlock + b) + 0.5f) * kHotCellM;
                        const int k = b * kMpHotBlock + a;
                        cls[k] = static_cast<std::uint8_t>(_hot.ClassAt(x, z));
                        eta[k] = _hot.EtaByteAt(x, z);
                        any = any || cls[k] != 0 || eta[k] != 255;
                    }
                if (!any)
                    continue;
                rec.Clear();
                rec.I32(bi);
                rec.I32(bj);
                rec.Bytes(cls, sizeof(cls));
                rec.Bytes(eta, sizeof(eta));
                put(MpKey(kMpHot, (static_cast<std::uint64_t>(static_cast<std::uint32_t>(bi) & 0xffffffu) << 24) |
                                      (static_cast<std::uint32_t>(bj) & 0xffffffu)));
            }
    }
    // what went: dropped on the clients too
    std::vector<std::uint64_t> had;
    _mpTxObj.KeysOfKind(0, 0, had);
    std::sort(had.begin(), had.end());
    for (std::uint64_t key : had)
        if (!now.count(key))
        {
            _mpTxObj.Drop(body, key);
            n++;
        }
}

void FireWorld::MpSnapshotTo(int dpnid)
{
    if (_mpRole != 1 || !_grid || !_heat)
        return;
    SaveWriter w;
    MpWrite(w, true);
    AutoArray<char> data;
    data.Resize(static_cast<int>(w.Size()));
    std::memcpy(data.Data(), w.Data().data(), w.Size());
    GetNetworkManager().FireSync(kMpKindSnapshot, data, dpnid);
    _mpSnapshots++;
    LOG_INFO(Script, "UDFIRE;event=mpsnapshot;to={};seq={};bytes={};grid={};objects={}", dpnid, _mpSeq, w.Size(),
             _mpTxGrid.Count(), _mpTxObj.Count());
}

void FireWorld::MpReceive(int kind, const unsigned char* data, std::size_t n)
{
    SaveReader r(data, n);
    if (kind == kMpKindEvent)
    {
        MpEvent(r);
        return;
    }
    if (_mpRole != 2 || (kind != kMpKindDelta && kind != kMpKindSnapshot))
        return; // (the server's fire is its own)
    if (!_mpActive)
    {
        // the server's first sync: from here this machine's fire is its
        // replica (what it had of its own goes)
        _mpActive = true;
        _mpBase = false;
        _mpAskAt = -1e9;
        if (_grid)
        {
            Clear();
            _grid->SetReplica(true);
        }
        LOG_INFO(Script, "UDFIRE;event=mpreplica;on=1");
    }
    _mpBytesIn += static_cast<long long>(n);
    _mpSyncs++;
    if (r.U32() != kMpMagic || r.U32() != kMpFormat || !r.Ok())
        return;
    const std::uint32_t seq = r.U32();
    if (kind == kMpKindDelta)
    {
        if (!_mpBase)
            return; // (waiting for its snapshot)
        if (seq <= _mpLastSeq)
            return;
        if (seq != _mpLastSeq + 1)
        {
            // a sync missed: everything again
            _mpBase = false;
            _mpLost++;
            _mpAskAt = -1e9;
            LOG_WARN(Script, "UDFIRE;event=mplost;seq={};last={}", seq, _mpLastSeq);
            return;
        }
    }
    else
    {
        // a snapshot: the records as the server last sent them, from nothing
        _mpRxGrid.Clear();
        _mpRxObj.Clear();
        _mpHouses.clear();
        _mpVehFires.clear();
        _mpHotBlocks.clear();
        if (_grid)
            Clear();
        _mpSnapshots++;
    }
    if (!MpApply(r))
    {
        _mpBase = false;
        _mpLost++;
        _mpAskAt = -1e9;
        LOG_WARN(Script, "UDFIRE;event=mplost;seq={};why=apply", seq);
        return;
    }
    _mpLastSeq = seq;
    _mpBase = true;
}

bool FireWorld::MpApply(SaveReader& r)
{
    const std::uint32_t epoch = r.U32();
    const double clock = r.F64();
    const bool heat = r.Bool();
    const bool crown = r.Bool(), stand = r.Bool();
    const float wander = r.F32();
    const bool windOverride = r.Bool();
    const float windX = r.F32(), windZ = r.F32(), objTime = r.F32(), objTimeK = r.F32();
    if (!r.Ok())
        return false;
    Ensure();
    _grid->SetReplica(true);
    if (epoch != _mpSeenEpoch)
    {
        // the server's fire started again (a clear, another world): so does this one
        if (_mpSeenEpoch != 0)
        {
            Clear();
            _mpHouses.clear();
            _mpVehFires.clear();
            _mpHotBlocks.clear();
        }
        _mpSeenEpoch = epoch;
        _mpRxGrid.Clear();
        _mpRxObj.Clear();
    }
    (void)clock;
    if (heat != _heat)
        SetHeat(heat);
    // (the server's crown switches: the replica's torches drawn as its, and
    // its stats line's crown= and stand= the server's)
    SetCrown(crown);
    SetStand(stand);
    SetWander(wander);
    _windOverride = windOverride;
    _windX = windX;
    _windZ = windZ;
    _objTime = objTime;
    _objTimeK = objTimeK;
    if (!_grid->SyncApply(r, _mpRxGrid))
        return false;
    const std::size_t n = r.Count(1);
    std::vector<unsigned char> rec;
    bool whole = r.Ok();
    bool hot = false;
    for (std::size_t m = 0; m < n && r.Ok(); ++m)
    {
        std::uint64_t key = 0;
        bool drop = false;
        if (!_mpRxObj.Take(r, key, rec, drop))
        {
            if (!r.Ok())
                return false;
            whole = false;
            continue;
        }
        hot = hot || MpKindOf(key) == kMpHot;
        MpApplyObject(key, rec, drop);
    }
    if (hot)
        MpRebuildHot();
    return r.Ok() && whole;
}

void FireWorld::MpApplyObject(std::uint64_t key, const std::vector<unsigned char>& data, bool drop)
{
    const std::uint64_t kind = MpKindOf(key);
    SaveReader r(data);
    if (kind == kMpBuilding)
    {
        if (drop)
            return; // (a building known stays known; its fire went with its last record)
        Object* obj = GLandscape ? GLandscape->FindObject(static_cast<int>(r.U32())) : nullptr;
        const MapType mt = static_cast<MapType>(r.U8());
        const int idx = obj && obj->GetShape() ? RegisterBuilding(obj, obj->GetShape(), mt) : -1;
        if (idx < 0)
            return;
        Building& b = _bld[static_cast<std::size_t>(idx)];
        b.passAt = _clock + r.F64();
        b.lastPass = _clock + r.F64();
        b.passKwM = r.F32();
        b.passFlameM = r.F32();
        b.passes = r.I32();
        const double since = r.F64();
        b.catchAt = since < 0.0 ? -1.0 : _clock - since;
        b.tb = r.F64();
        r.Pod(b.tl);
        b.physics = r.Bool();
        r.Pod(b.tl0);
        b.footD = r.F32();
        r.Bytes(b.roomZone, sizeof(b.roomZone));
        const bool live = r.Bool();
        b.over = r.Bool();
        b.waiting = r.Bool();
        b.nowHeat = r.F32();
        if (r.Bool())
        {
            House h;
            if (LoadHouse(r, h))
                _mpHouses[idx] = std::move(h);
        }
        else
            _mpHouses.erase(idx);
        if (live && !b.live && std::find(_bldLive.begin(), _bldLive.end(), idx) == _bldLive.end())
            _bldLive.push_back(idx);
        b.live = live;
        b.scheduled = false;
        return;
    }
    if (kind == kMpWreck)
    {
        const std::uint64_t id = key & 0x00ffffffffffffffull;
        auto it = std::find_if(_wrecks.begin(), _wrecks.end(), [&](const Wreck& w) { return w.id == id; });
        if (drop)
        {
            if (it != _wrecks.end())
                _wrecks.erase(it);
            return;
        }
        Wreck wr;
        wr.obj = ObjectOfNetId(r.U64());
        const double age = r.F64();
        GetWreckBody(r, wr);
        if (!r.Ok())
            return;
        wr.born = _clock - age;
        if (it != _wrecks.end())
            *it = std::move(wr);
        else
            _wrecks.push_back(std::move(wr));
        return;
    }
    if (kind == kMpLook)
    {
        if (drop)
        {
            for (auto it = _wreckLooks.begin(); it != _wreckLooks.end(); ++it)
                if (it->second.obj.GetLink() && MpObjKey(kMpLook, NetIdOf(it->second.obj.GetLink())) == key)
                {
                    _wreckLooks.erase(it);
                    break;
                }
            return;
        }
        Object* o = ObjectOfNetId(r.U64());
        if (!o)
            return;
        WreckLook& l = _wreckLooks[o];
        l.obj = o;
        l.charK = r.F32();
        l.glow = r.F32();
        return;
    }
    if (kind == kMpQuiet)
    {
        if (drop)
            return;
        if (const Object* o = ObjectOfNetId(r.U64()))
            _fireWrecked.insert(o);
        return;
    }
    if (kind == kMpVehicle)
    {
        if (drop)
            return;
        Object* o = ObjectOfNetId(r.U64());
        if (!o)
            return;
        auto it = _heatVehByObj.find(o);
        int k = it != _heatVehByObj.end() ? it->second : -1;
        if (k < 0)
        {
            k = static_cast<int>(_heatVeh.size());
            _heatVeh.emplace_back();
            _heatVeh.back().obj = o;
            _heatVehByObj[o] = k;
        }
        HeatVehicle& hv = _heatVeh[static_cast<std::size_t>(k)];
        hv.recv = -1;
        hv.x = r.F32();
        hv.z = r.F32();
        hv.y = r.F32();
        hv.ux = r.F32();
        hv.uz = r.F32();
        hv.halfL = r.F32();
        hv.halfW = r.F32();
        hv.heightM = r.F32();
        hv.cls = static_cast<VehicleClass>(r.U8());
        hv.gone = r.Bool();
        hv.consumed = r.Bool();
        hv.wrecked = r.Bool();
        VehicleFire vf;
        if (r.Pod(vf))
            _mpVehFires[k] = vf;
        return;
    }
    if (kind == kMpPlant)
    {
        if (drop)
            return;
        const float x = r.F32(), z = r.F32();
        auto it = _pfByKey.find(PlantKey(x, z));
        if (it == _pfByKey.end())
        {
            const float cellM = _grid->GetParams().cellM;
            RegisterPlantCell(static_cast<int>(std::floor(x / cellM)), static_cast<int>(std::floor(z / cellM)), cellM);
            it = _pfByKey.find(PlantKey(x, z));
            if (it == _pfByKey.end())
                return;
        }
        PlantFire& pf = _pf[static_cast<std::size_t>(it->second)];
        r.Pod(pf.look);
        pf.heatContact = true;
        pf.heatTopM = r.F32();
        pf.flareOffSec = r.F32();
        const double age = r.F64();
        if (age >= 0.0)
            pf.contact = _clock - age;
        const bool flared = r.Bool();
        pf.dirX = r.F32();
        pf.dirZ = r.F32();
        if (flared && !pf.flared && pf.contact >= 0.0)
            StartFlare(pf, pf.contact + pf.flareOffSec, pf.dirX, pf.dirZ);
        WritePlant(pf);
        return;
    }
    if (kind == kMpHot)
    {
        if (drop)
        {
            _mpHotBlocks.erase(key);
            return;
        }
        if (data.size() == 8 + 2 * kMpHotBlock * kMpHotBlock)
            _mpHotBlocks[key] = data;
        return;
    }
}

void FireWorld::MpRebuildHot()
{
    if (_mpHotBlocks.empty())
    {
        _hot.Clear();
        s_hotMask = nullptr;
        return;
    }
    const float bm = kHotCellM * static_cast<float>(kMpHotBlock);
    int bi0 = 1 << 30, bj0 = 1 << 30, bi1 = -(1 << 30), bj1 = -(1 << 30);
    for (const auto& kv : _mpHotBlocks)
    {
        SaveReader r(kv.second);
        const int bi = r.I32(), bj = r.I32();
        bi0 = std::min(bi0, bi);
        bj0 = std::min(bj0, bj);
        bi1 = std::max(bi1, bi);
        bj1 = std::max(bj1, bj);
    }
    _hot.Reset(bi0 * bm, bj0 * bm, (bi1 + 1) * bm - 0.5f * kHotCellM, (bj1 + 1) * bm - 0.5f * kHotCellM);
    for (const auto& kv : _mpHotBlocks)
    {
        SaveReader r(kv.second);
        const int bi = r.I32(), bj = r.I32();
        std::uint8_t cls[kMpHotBlock * kMpHotBlock], eta[kMpHotBlock * kMpHotBlock];
        r.Bytes(cls, sizeof(cls));
        r.Bytes(eta, sizeof(eta));
        for (int b = 0; b < kMpHotBlock; ++b)
            for (int a = 0; a < kMpHotBlock; ++a)
            {
                const int k = b * kMpHotBlock + a;
                if (cls[k] == 0 && eta[k] == 255)
                    continue;
                _hot.SetCell((static_cast<float>(bi * kMpHotBlock + a) + 0.5f) * kHotCellM,
                             (static_cast<float>(bj * kMpHotBlock + b) + 0.5f) * kHotCellM,
                             static_cast<HotClass>(std::min<std::uint8_t>(cls[k], 3)), eta[k]);
            }
    }
    s_hotMask = &_hot;
    s_hotAt = Glob.time.toFloat();
    ++s_hotGen;
}

// ---- events: what a machine applies that the server (or a vehicle's owner) decided ----
void FireWorld::MpSendEvent(const SaveWriter& w)
{
    AutoArray<char> data;
    data.Resize(static_cast<int>(w.Size()));
    std::memcpy(data.Data(), w.Data().data(), w.Size());
    GetNetworkManager().FireSync(kMpKindEvent, data, -1);
}

void FireWorld::MpVehicleDamage(Object* o, float wheels, float body, bool glassOut, float total)
{
    SaveWriter w;
    w.U32(kMpEventMagic);
    w.U8(kMpEvVehDamage);
    w.U64(NetIdOf(o));
    w.F32(wheels);
    w.F32(body);
    w.Bool(glassOut);
    w.F32(total);
    MpSendEvent(w);
}

void FireWorld::MpVehicleWreck(Object* o)
{
    SaveWriter w;
    w.U32(kMpEventMagic);
    w.U8(kMpEvVehWreck);
    w.U64(NetIdOf(o));
    MpSendEvent(w);
}

void FireWorld::MpTankHole(const Object* o, int outcome, float delaySec)
{
    SaveWriter w;
    w.U32(kMpEventMagic);
    w.U8(kMpEvTankHole);
    w.U64(NetIdOf(o));
    w.I32(outcome);
    w.F32(delaySec);
    MpSendEvent(w);
}

void FireWorld::MpEvent(SaveReader& r)
{
    if (r.U32() != kMpEventMagic || !r.Ok())
        return;
    const std::uint8_t what = r.U8();
    Object* o = ObjectOfNetId(r.U64());
    if (!o || !r.Ok())
        return;
    if (what == kMpEvVehDamage)
    {
        const float wheels = r.F32(), body = r.F32();
        const bool glass = r.Bool();
        const float total = r.F32();
        // its owner applies it (the hits and its damage go out with its updates)
        EntityAI* ai = dynamic_cast<EntityAI*>(o);
        if (r.Ok() && ai && ai->IsLocal() && !o->IsDammageDestroyed())
            ai->FireHeatDamage(wheels, body, glass, total);
    }
    else if (what == kMpEvVehWreck)
    {
        // every machine marks it quiet (no fireball) before its owner destroys it
        _fireWrecked.insert(o);
        if (o->IsLocal() && !o->IsDammageDestroyed())
            o->SetDammageNetAware(1.0f);
    }
    else if (what == kMpEvTankHole)
    {
        const int outcome = r.I32();
        const float delay = r.F32();
        if (r.Ok())
            NoteTankHole(o, outcome, delay);
    }
}

// The lane's multiplayer hooks (FireSpreadWorld.hpp).
void MpReceive(int kind, const unsigned char* data, std::size_t n)
{
    if (Enabled())
        FireWorld::Get().MpReceive(kind, data, n);
}

void MpSnapshotRequest(int dpnid)
{
    if (Enabled())
        FireWorld::Get().MpSnapshotTo(dpnid);
}

bool MpClient()
{
    return Enabled() && FireWorld::Get().Replica();
}

// The lane's save hooks (FireSpreadWorld.hpp).
bool SaveWanted()
{
    // (behind the lane and the heat switch: off, saves are as before)
    return Enabled() && FireWorld::Get().Heat() && FireWorld::Get().HasSaveState();
}

bool SaveState(std::vector<unsigned char>& out)
{
    out.clear();
    if (!SaveWanted())
        return false;
    const auto t0 = Clock::now();
    SaveWriter w;
    FireWorld::Get().SaveImage(w);
    out = std::move(w.Data());
    // its blocks' sizes (the report's measure)
    std::string sizes;
    {
        SaveReader r(out);
        r.U32();
        r.U32();
        std::uint32_t tag = 0, ver = 0;
        SaveReader body;
        while (r.NextBlock(tag, ver, body))
        {
            const char name[5] = {static_cast<char>(tag & 0xff), static_cast<char>((tag >> 8) & 0xff),
                                  static_cast<char>((tag >> 16) & 0xff), static_cast<char>(tag >> 24), 0};
            sizes += std::string(sizes.empty() ? "" : ",") + name + ":" + std::to_string(body.Left());
        }
    }
    LOG_INFO(Script, "UDFIRE;event=save;bytes={};ms={:.1f};blocks={}", out.size(), MsSince(t0), sizes.c_str());
    return true;
}

void LoadBegin()
{
    if (Enabled() && FireWorld::Get().Heat())
        FireWorld::Get().ResetForLoad();
}

bool LoadState(const unsigned char* data, std::size_t n)
{
    if (!Enabled())
        return false; // (the lane off: a fire block is skipped)
    const auto t0 = Clock::now();
    SaveReader r(data, n);
    const bool ok = FireWorld::Get().LoadImage(r);
    LOG_INFO(Script, "UDFIRE;event=loadtime;bytes={};ok={};ms={:.1f}", n, ok ? 1 : 0, MsSince(t0));
    return ok;
}

void SimulateWorld(float deltaT)
{
    if (!Enabled())
        return;
    FireWorld& w = FireWorld::Get();
    // (step 15) multiplayer: the role, the server's sync, a client's ask
    w.MpFrame(deltaT);
    // (dynamic moisture) the field follows the clock and the weather with no
    // fire too, so a fire lit later starts on the hour's moisture (a client's
    // grid takes the server's)
    if (w.MoistureModel() && !w.Replica())
        w.StepMoisture();
    // (end-state agent) a shell to restore (a load, a remote machine's fire)
    // needs the world's burnt look even with no fire here
    if (!w.Grid() && w.ShellsPending() && GLandscape)
        w.Ensure();
    if (!w.Grid())
        return;
    w.Simulate(deltaT);
}

void PlumeWind(float& x, float& z)
{
    x = 0.0f;
    z = 0.0f;
    if (!Enabled())
    {
        if (GLandscape)
        {
            const Vector3 w = GLandscape->GetWind();
            x = w.X();
            z = w.Z();
        }
        return;
    }
    FireWorld::Get().Wind(x, z);
}

bool PlumeFireLight(Vector3Par p, float rgb[3])
{
    rgb[0] = rgb[1] = rgb[2] = 0.0f;
    if (!Enabled())
        return false;
    return FireWorld::Get().PlumeLightAt(p, rgb);
}

float PlumeHeatMW()
{
    return Enabled() ? FireWorld::Get().PlumeMW() : 0.0f;
}

bool GetPlumeShadow(PlumeShadowView& out)
{
    out = PlumeShadowView();
    if (!Enabled())
        return false;
    return FireWorld::Get().PlumeShadow(out);
}

float SmokeSight(Vector3Par from, Vector3Par to)
{
    if (!Enabled())
        return 1.0f;
    FireWorld& w = FireWorld::Get();
    if (!w.Active())
        return 1.0f;
    return w.Sight(from, to);
}

void NotifyExplosion(Vector3Par pos, float hit, float indirectHit, float indirectHitRange)
{
    if (!Enabled() || indirectHit < 8.0f || !GLandscape)
        return;
    if (BlastRealism())
    {
        // (ex) by the round's charge, as its flash and fireball (CombatLights.hpp DetonationFromAmmo)
        const lighting::Detonation d = lighting::DetonationFromAmmo(hit, indirectHit, indirectHitRange);
        NotifyBlastAt(pos, d.chargeKg, d.shaped);
        return;
    }
    // (fire-objects) a wreck's own blast: its fire (NotifyWreck) decides what it lights
    if (FireWorld::Get().WreckBlast())
        return;
    // Only on (or just over) the ground.
    if (pos.Y() - GLandscape->SurfaceY(pos.X(), pos.Z()) > 2.0f)
        return;
    FireWorld& w = FireWorld::Get();
    const float m1 = w.FineM1hAt(pos.X(), pos.Z(), false);
    // Chance a burst lights the grass: none when damp, likely when tinder dry,
    // more for a bigger burst (a rough stand-in for ignition probability).
    const float pig = EmberIgnitionChance(m1);
    const float size = std::clamp(indirectHit * std::max(indirectHitRange, 1.0f) / 200.0f, 0.1f, 1.0f);
    if (GFxRandGen.RandomValue() < pig * size)
        w.Ensure().Ignite(pos.X(), pos.Z());
}

void NotifyBlastAt(Vector3Par pos, float kg, bool shaped, bool incendiary)
{
    if (!Enabled() || !GLandscape || !(kg > 0.0f))
        return;
    FireWorld& w = FireWorld::Get();
    // (fire-objects) a wreck's own blast: its fire (NotifyWreck) decides what it lights
    if (w.WreckBlast())
        return;
    // Only on (or just over) the ground.
    if (pos.Y() - GLandscape->SurfaceY(pos.X(), pos.Z()) > 2.0f)
        return;
    // (ign) with the ignite switch: the burst's own cell, its dead fine fuel
    // and the grass's curing (an incendiary: the consult's white phosphorus
    // odds, a green field's floor kIncendiaryCuringFloor); off, the fixed
    // moisture as before
    const bool ign = IgniteSources();
    const float m1 = ign ? w.FineM1hAt(pos.X(), pos.Z(), false) : w.MoistureRef().m1h;
    const float pig = std::pow(std::clamp((0.20f - m1) / 0.17f, 0.0f, 1.0f), 1.5f);
    float chance = -1.0f;
    if (ign)
    {
        const float cure =
            CuringIgniteFactor(w.MoistureAt(pos.X(), pos.Z()).curing, incendiary ? kIncendiaryCuringFloor : 0.0f);
        chance = (incendiary ? IncendiaryChance(m1) : BlastGrassChance(kg, shaped, false, pig)) * cure;
    }
    ObjRand r(BlastSeed(pos.X(), pos.Z(), Glob.time.toFloat(), s_bldRunSeed, 0xb1a57001U));
    const BlastIgnitions b = BlastIgnitionDraws(kg, shaped, incendiary, pig, r, chance);
    LOG_INFO(Script,
             "UDFIRE;event=blastlit;kg={:.2f};shaped={};inc={};pig={:.2f};chance={:.3f};points={};x={:.1f};z={:.1f}",
             kg, shaped ? 1 : 0, incendiary ? 1 : 0, pig,
             chance >= 0.0f ? chance : BlastGrassChance(kg, shaped, incendiary, pig), b.n, pos.X(), pos.Z());
    for (int i = 0; i < b.n; ++i)
        w.BlastLight(pos.X() + b.dx[i], pos.Z() + b.dz[i], b.delaySec[i]);
}

// ---- (ign, gap 1) Rounds that start fires (FireIgnite.hpp) ----
namespace
{
RoundFire RoundFireOfAmmo(const AmmoType& a)
{
    return RoundFireOf(a._simulation == AmmoShotBullet, a.hit, a.indirectHit, a._tracerColorR.A8(), a._udTracer,
                       a._udIncendiary);
}
// A round rests where it struck when that is the ground or a static thing
// near it (a wall's foot, a trunk, a bush): kRoundRestAboveM over the ground
// at most. A man or a vehicle keeps it.
constexpr float kRoundRestAboveM = 1.5f;
bool RoundRests(const Object* directHit, Vector3Par pos)
{
    if (directHit && (dyn_cast<const Person>(directHit) || dyn_cast<const Transport>(directHit)))
        return false;
    return pos.Y() - GLandscape->SurfaceY(pos.X(), pos.Z()) <= kRoundRestAboveM;
}
// The fuel at a point as a round sees it: its model, its receptive share
// (FireIgnite.hpp PointReceptive), its dead fine fuel moisture and whether
// it carries a fire there (FuelCarry).
struct RoundCell
{
    int model = 0;
    float receptive = 0.0f, m1h = 0.06f, curing = 1.0f, cover = 1.0f, carry = 1.0f;
};
RoundCell RoundCellAt(FireWorld& w, float x, float z, float curingFloor)
{
    RoundCell c;
    if (w.RoundBare(x, z))
        return c;
    const Fuel f = w.FuelProbe(x, z);
    c.model = f.model;
    c.cover = w.Heat() ? f.cover : 1.0f;
    c.curing = w.MoistureAt(x, z).curing;
    c.m1h = w.FineM1hAt(x, z, false);
    c.receptive = PointReceptive(c.model, c.cover, c.curing, curingFloor);
    if (c.model > 0)
    {
        float wx = 0.0f, wz = 0.0f;
        w.BaseWind(wx, wz);
        const bool grass = PointFuelOf(c.model) == PointFuel::Grass;
        const float mx = grass ? std::max(kGrassExtinction, Model(c.model).mxDead) : Model(c.model).mxDead;
        const float limit =
            grass ? std::max(GrassPersistenceLimit(std::sqrt(wx * wx + wz * wz)), mx) : mx + kLitterPersistenceMargin;
        c.carry = FuelCarry(c.m1h, mx, limit);
    }
    return c;
}
} // namespace

bool NotifyRound(const Shot* shot, const Object* directHit, Vector3Par pos, const AmmoType* type)
{
    if (!type || !IgniteSources() || !GLandscape)
        return false;
    const RoundFire f = RoundFireOfAmmo(*type);
    // an incendiary burst (a shell, a bomb, a grenade marked udIncendiary):
    // the blast's roll, as an incendiary
    if (f.incendiary && f.burst && type->_simulation != AmmoShotIlluminating)
    {
        if (pos.Y() - GLandscape->SurfaceY(pos.X(), pos.Z()) <= 2.0f)
            NotifyBlastAt(pos, BlastKg(type->indirectHit, type->indirectHitRange),
                          BlastShaped(type->indirectHit, type->indirectHitRange), true);
        return true;
    }
    if (type->_simulation == AmmoShotIlluminating)
    {
        // a flare that lands still burning (a server's copy of another
        // machine's shot: its burn not known, nothing)
        const IlluminatingShell* fl = shot ? dyn_cast<const IlluminatingShell>(shot) : nullptr;
        const float left = fl ? fl->BurnLeftSec() : 0.0f;
        if (left <= 0.0f || !RoundRests(directHit, pos))
            return false;
        FireWorld& w = FireWorld::Get();
        if (w.WreckBlast())
            return false;
        const RoundCell c = RoundCellAt(w, pos.X(), pos.Z(), kFlareCuringFloor);
        const float p = FlareChance(c.m1h, left, c.carry, c.receptive);
        ObjRand r(BlastSeed(pos.X(), pos.Z(), Glob.time.toFloat(), s_bldRunSeed, 0xf1a3e001U));
        const bool lit = r.U() < p;
        LOG_INFO(Script,
                 "UDFIRE;event=roundlit;kind=flare;lit={};p={:.3f};left={:.1f};m1h={:.3f};curing={:.2f};cover={:.2f};"
                 "model={};carry={:.2f};x={:.1f};z={:.1f}",
                 lit ? 1 : 0, p, left, c.m1h, c.curing, c.cover, c.model, c.carry, pos.X(), pos.Z());
        if (lit)
            w.RoundLight(pos.X(), pos.Z(), FlareDelaySec(r.U()));
        return false;
    }
    // a bullet: a belt's tracer (marked as it was fired, 1 in 5) at its full
    // chance, its ball rounds none (no shot known: the belt's share); one
    // draw against its most settles nearly every round before anything is
    // looked up (the bounded cost under sustained fire)
    const ShotBullet* b = shot ? dyn_cast<const ShotBullet>(shot) : nullptr;
    const float round = b ? (b->IsTracer() ? kRoundTracer : kRoundBall) : kRoundUnknown;
    const float pMax = RoundChanceMax(f, round);
    if (!(pMax > 0.0f))
        return false;
    ObjRand r(BlastSeed(pos.X(), pos.Z(), Glob.time.toFloat(), s_bldRunSeed, 0x7ace0001U));
    const float u = r.U();
    if (u >= pMax || !RoundRests(directHit, pos))
        return false;
    FireWorld& w = FireWorld::Get();
    if (w.WreckBlast())
        return false;
    const float flight = b ? b->FlightSec() : -1.0f;
    const RoundCell c = RoundCellAt(w, pos.X(), pos.Z(), 0.0f);
    const float p = RoundChance(f, c.m1h, flight, c.receptive * c.carry, round);
    const bool lit = u < p;
    LOG_INFO(Script,
             "UDFIRE;event=roundlit;kind={};lit={};p={:.4f};flight={:.2f};m1h={:.3f};curing={:.2f};cover={:.2f};"
             "model={};carry={:.2f};x={:.1f};z={:.1f}",
             TracerWeight(f, round) > 0.0f ? "tracer" : "api", lit ? 1 : 0, p, flight, c.m1h, c.curing, c.cover,
             c.model, c.carry, pos.X(), pos.Z());
    if (lit)
        w.RoundLight(pos.X(), pos.Z(), RoundDelaySec(PointFuelOf(c.model), r.U()));
    return false;
}

void NotifyShellLanded(Vector3Par pos, const AmmoType* type)
{
    if (!type || type->_udIncendiary <= 0.0f || !IgniteSources() || !GLandscape)
        return;
    NotifyBlastAt(pos, BlastKg(type->indirectHit, type->indirectHitRange), false, true);
}

void NotifyBuildingHeat(Vector3Par pos, float radiusM)
{
    if (!Enabled() || !GLandscape || radiusM <= 0.0f)
        return;
    FireWorld::Get().BuildingHeat(pos.X(), pos.Z(), radiusM);
}

int NotifyBeamHeat(Object* obj, Vector3Par contact, float coreRadiusM, float dwellSec)
{
    if (!Enabled() || !GLandscape)
        return -1;
    return FireWorld::Get().BeamHeat(obj, contact, coreRadiusM, dwellSec);
}

int NotifyBeamGround(Vector3Par from, Vector3Par to, float coreRadiusM, float splashM, bool strike,
                     const BeamGroundTune& tune)
{
    if (!Enabled() || !GLandscape)
        return -1;
    return FireWorld::Get().BeamGround(from.X(), from.Z(), to.X(), to.Z(), coreRadiusM, splashM, strike, tune);
}

int NotifyIgniteBuilding(Object* obj, bool ignite)
{
    if (!Enabled() || !GLandscape)
        return -1;
    return FireWorld::Get().IgniteBuilding(obj, ignite);
}

int NotifyIgniteArea(Vector3Par pos, float radiusM)
{
    if (!Enabled() || !GLandscape || !(radiusM > 0.0f))
        return 0;
    const int n = FireWorld::Get().Ensure().IgniteArea(pos.X(), pos.Z(), radiusM);
    LOG_INFO(Script, "UDFIRE;event=ignite_ext;x={:.1f};z={:.1f};r={:.1f};cells={}", pos.X(), pos.Z(), radiusM, n);
    return n;
}

void NotifyBurning(Vector3Par pos, float deltaT, float strength)
{
    if (!Enabled() || !GLandscape || strength <= 0.05f)
        return;
    FireWorld& w = FireWorld::Get();
    const float m1 = w.FineM1hAt(pos.X(), pos.Z(), false);
    const float pig = EmberIgnitionChance(m1);
    // A burning wreck drops burning fuel and embers round it: on average one
    // ignition of dry grass within about 15 s.
    if (GFxRandGen.RandomValue() < 0.07f * pig * deltaT)
    {
        const float a = GFxRandGen.RandomValue() * 6.2832f, r = 2.0f + 4.0f * GFxRandGen.RandomValue();
        w.Ensure().Ignite(pos.X() + r * std::cos(a), pos.Z() + r * std::sin(a));
    }
}

// ---- Wrecks (fire-objects): the stock wreck's hooks (Smokes.cpp) ----
float WreckFireballFuelKg(const Object* vehicle, float stockKg)
{
    if (!Enabled() || !vehicle)
        return stockKg;
    // (steps 12 and 13) a wreck the fire made, or a holed tank's leak caught: no fireball
    if (FireWorld::Get().WreckQuietOf(vehicle))
        return 0.0f;
    const WreckRead rd = ReadWreck(vehicle);
    if (!rd.ok)
        return stockKg;
    // (kaiju beam heat) the beam flash-boiled its tank: all its fuel (and a
    // tanker's load) in the fireball, a pressure vessel's (BeamFireballKg)
    if (FireWorld::Get().BeamStruckOf(vehicle))
        return BeamFireballKg(rd.fuelL, rd.loadL);
    const Vector3 p = vehicle->Position();
    const float u = static_cast<float>(PointSeed(p.X(), p.Z()) & 0xffffU) / 65535.0f;
    return WreckFireballKg(rd.cfg.cls, stockKg, u, rd.fuelL, rd.loadL);
}

float WreckFireballMaxKg(const Object* vehicle)
{
    if (!Enabled() || !vehicle)
        return lighting::kMaxFuelKg;
    const WreckRead rd = ReadWreck(vehicle);
    if (rd.ok && FireWorld::Get().BeamStruckOf(vehicle))
        return std::max(BeamFireballKg(rd.fuelL, rd.loadL), lighting::kMaxFuelKg); // (kaiju beam heat) its whole load
    return rd.ok && rd.cfg.cls == WreckClass::Tanker ? kTankerBallMaxKg : lighting::kMaxFuelKg;
}

bool WreckFireballSpray(const Object* vehicle)
{
    if (!BlastRealism() || !vehicle)
        return false;
    // (kaiju beam heat) a flash-boiled tank's vapour: a pressure vessel's fireball, not a spray's
    if (Enabled() && FireWorld::Get().BeamStruckOf(vehicle))
        return false;
    const WreckRead rd = ReadWreck(vehicle);
    return rd.ok && rd.cfg.cls != WreckClass::Tanker;
}

// (blast2, FireBlastDamage.hpp) one blast's draws on one target, from the
// run's seed as a tank's roll's
std::uint32_t BlastHurtSeed(Vector3Par blastWorld, Vector3Par targetWorld, std::uint32_t salt)
{
    return BlastSeed(blastWorld.X(), blastWorld.Z(), Glob.time.toFloat(), s_bldRunSeed,
                     PointSeed(targetWorld.X(), targetWorld.Z()) ^ salt);
}

int RollBlastTank(const Object* vehicle, Vector3Par blastWorld, float kg, float distM, bool shaped, float& delaySec)
{
    delaySec = -1.0f;
    if (!BlastRealism() || !vehicle)
        return 0;
    const WreckRead rd = ReadWreck(vehicle);
    const TankSpec spec = rd.ok ? TankSpecOf(rd.cfg.cls, rd.cfg.sizeK) : TankSpec{};
    const Vector3 vp = vehicle->Position();
    ObjRand r(BlastSeed(blastWorld.X(), blastWorld.Z(), Glob.time.toFloat(), s_bldRunSeed, PointSeed(vp.X(), vp.Z())));
    const float u1 = r.U(), u2 = r.U(), u3 = r.U();
    TankRoll t = RollTank(spec, kg, distM, shaped, u1, u2, u3);
    FireWorld& fw = FireWorld::Get();
    if (fw.Heat() && fw.TankCatch() && t.outcome == TankOutcome::Holed)
    {
        // (a test aid, fireSpreadSet "tankcatch") a holed tank catches at once
        t.outcome = TankOutcome::Now;
        t.delaySec = kTankFuseMinSec;
    }
    LOG_INFO(Script,
             "UDFIRE;event=tankroll;cls={};kg={:.2f};d={:.1f};shaped={};hole={:.2f};now={:.3f};late={:.3f};out={};"
             "delay={:.0f};x={:.1f};z={:.1f}",
             rd.ok ? WreckClassName(rd.cfg.cls) : "?", kg, distM, shaped ? 1 : 0, t.holeChance, t.nowChance,
             t.lateChance, static_cast<int>(t.outcome), t.delaySec, vp.X(), vp.Z());
    delaySec = t.delaySec;
    // (step 13) a tanker wrecked later burns its load through these holes
    fw.NoteTankHole(vehicle, static_cast<int>(t.outcome), t.delaySec);
    // (step 15) rolled where the hit is (its owner): every other machine notes it too
    if (fw.MpRole() != 0 && static_cast<int>(t.outcome) > 0)
        fw.MpTankHole(vehicle, static_cast<int>(t.outcome), t.delaySec);
    return static_cast<int>(t.outcome);
}

bool WreckQuiet(const Object* vehicle)
{
    return Enabled() && vehicle && FireWorld::Get().WreckQuietOf(vehicle);
}

bool HeatPhysics()
{
    return Enabled() && FireWorld::Get().Heat();
}

bool HotGroundLive()
{
    return s_hotMask && Enabled() && std::fabs(Glob.time.toFloat() - s_hotAt) < 2.0f;
}

float HotGroundCost(float x, float z)
{
    return HotGroundLive() ? s_hotMask->CostAt(x, z) : 1.0f;
}

float HotGroundBlocked()
{
    return kHotBlocked;
}

bool HotPathBlocked(float ax, float az, float bx, float bz, float skipM)
{
    if (!HotGroundLive())
        return false;
    if (s_hotMask->SegmentBlocked(ax, az, bx, bz, skipM))
        return true;
    // (flee2) a leg that would walk into a cook-off's lethal ground
    if (!s_cookZones.empty() && Flee2())
        for (const CookZone& c : s_cookZones)
            if (CookSegmentEnters(c, ax, az, bx, bz))
                return true;
    return false;
}

bool HotGroundNear(float x, float z, float r)
{
    return HotGroundLive() && s_hotMask->AnyHot(x, z, r);
}

namespace
{
// (flee2) the strategic fields' means, built on the first ask after a mask
std::vector<float> s_hotFields;
int s_hotFx0 = 0, s_hotFz0 = 0, s_hotNfx = 0, s_hotNfz = 0;
const HotMask* s_hotFieldsOf = nullptr;
std::uint32_t s_hotFieldsGen = 0;
float s_hotFieldsM = 0.0f;
} // namespace

float HotFieldCost(int fx, int fz, float fieldM)
{
    if (!HotGroundLive() || !Flee2())
        return 1.0f;
    if (s_hotFieldsOf != s_hotMask || s_hotFieldsGen != s_hotGen || s_hotFieldsM != fieldM)
    {
        const auto t0 = Clock::now();
        HotFieldMeans(*s_hotMask, fieldM, s_hotFields, s_hotFx0, s_hotFz0, s_hotNfx, s_hotNfz);
        s_hotFieldMsMax = std::max(s_hotFieldMsMax, MsSince(t0));
        s_hotFieldBuilds++;
        s_hotFieldsOf = s_hotMask;
        s_hotFieldsGen = s_hotGen;
        s_hotFieldsM = fieldM;
    }
    const int i = fx - s_hotFx0, j = fz - s_hotFz0;
    if (i < 0 || j < 0 || i >= s_hotNfx || j >= s_hotNfz)
        return 1.0f;
    return s_hotFields[static_cast<std::size_t>(j) * static_cast<std::size_t>(s_hotNfx) + static_cast<std::size_t>(i)];
}

bool NotifyWreck(const Object* vehicle, float fireballRadiusM)
{
    if (!Enabled() || !vehicle)
        return false;
    return FireWorld::Get().AddWreck(vehicle, fireballRadiusM);
}

void SetWreckBlast(bool on)
{
    if (Enabled())
        FireWorld::Get().SetWreckBlast(on);
}

bool InWreckBlast()
{
    return Enabled() && FireWorld::Get().WreckBlast();
}

// (end-state agent) FireShell.hpp
void NotifyGutted(Object* obj)
{
    if (Enabled())
        FireWorld::Get().QueueShell(obj, true);
}

void NotifyUngutted(Object* obj)
{
    if (Enabled())
        FireWorld::Get().QueueShell(obj, false);
}

ShellMode ShellModeOf(const LODShape* shape)
{
    return Enabled() && shape ? FireWorld::Get().ShellModeOfShape(shape) : ShellMode::Walls;
}

std::uint32_t ShellSeedOf(const Object* obj)
{
    if (!obj)
        return 0;
    const Vector3 p = obj->Position();
    const std::uint32_t at = static_cast<std::uint32_t>(static_cast<int>(std::floor(p.X() * 4.0f))) * 73856093U ^
                             static_cast<std::uint32_t>(static_cast<int>(std::floor(p.Z() * 4.0f))) * 19349663U;
    return at * 2654435761U ^ (s_bldRunSeed * 2246822519U + 0x5EEDU);
}

int ShellStageNow(const Object* obj)
{
    return Enabled() && obj ? FireWorld::Get().ShellStageFor(obj) : 1;
}

// fireSpreadShellRay [[x, y, z], [x, y, z]] (ASL, engine order x, up, z; TEST
// AID): what stops the line: "fire=<hits>;view=<hits>;visible=<0..1>;fireObj=..;viewObj=..".
GameValue FireSpreadShellRayCmd(const GameState* state, GameValuePar oper1)
{
    if (oper1.GetType() != GameArray)
        return GameValue("none");
    const GameArrayType& a = oper1;
    if (a.Size() < 2 || a[0].GetType() != GameArray || a[1].GetType() != GameArray)
        return GameValue("none");
    const GameArrayType& p = a[0];
    const GameArrayType& q = a[1];
    if (p.Size() < 3 || q.Size() < 3)
        return GameValue("none");
    const Vector3 from(static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2]));
    const Vector3 to(static_cast<float>(q[0]), static_cast<float>(q[1]), static_cast<float>(q[2]));
    return GameValue(RString(FireWorld::Get().ShellRay(from, to).c_str()));
}

void RegisterScriptCommands()
{
    if (!Enabled())
        return;
    GGameState.NewFunction(GameFunction(GameScalar, "fireSpreadIgnite", FireSpreadIgnite, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "fireSpreadSet", FireSpreadSet, GameArray));
    GGameState.NewFunction(GameFunction(GameString, "fireSpreadState", FireSpreadState, GameArray));
    GGameState.NewFunction(GameFunction(GameString, "fireSpreadCell", FireSpreadCell, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "fireSpreadTree", FireSpreadTree, GameArray));
    GGameState.NewFunction(GameFunction(GameString, "fireSpreadPlants", FireSpreadPlants, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "fireSpreadFuel", FireSpreadFuel, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "fireSpreadSight", FireSpreadSightCmd, GameArray));
    GGameState.NewFunction(GameFunction(GameString, "fireSpreadBuilding", FireSpreadBuildingCmd, GameArray));
    GGameState.NewFunction(GameFunction(GameString, "fireSpreadBuildings", FireSpreadBuildingsCmd, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "fireSpreadBuildingTime", FireSpreadBuildingTimeCmd, GameArray));
    GGameState.NewNularOp(GameNular(GameString, "fireSpreadStats", FireSpreadStats));
    GGameState.NewFunction(GameFunction(GameScalar, "fireSpreadWreck", FireSpreadWreck, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "fireSpreadBlast", FireSpreadBlast, GameArray));
    GGameState.NewNularOp(GameNular(GameString, "fireSpreadWrecks", FireSpreadWrecks));
    GGameState.NewNularOp(GameNular(GameBool, "fireSpreadClear", FireSpreadClear));
    GGameState.NewFunction(GameFunction(GameString, "fireSpreadShellRay", FireSpreadShellRayCmd, GameArray));
}

} // namespace Poseidon::firespread
