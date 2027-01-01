// Remastered lighting: GL resources and the LitConstants uploads.
//
// The remastered program set (EngineGL33_LightingShaders.cpp) reads the light
// rig, the per-draw material and the local lights from the LitConstants block
// (binding 3), the shadow map through a comparison sampler on unit 2 (and as
// raw depth on unit 6), the terrain horizon map on units 3 and 4, the cloud
// noise on unit 5, the sky table on unit 8, the sky's cloud density on unit 9,
// the frame's tiled light list from the FrameLights block (binding 4) and
// its tile indices on unit 13, and the canopy's sun-visibility map on unit 15
// (EngineGL33_Canopy.cpp). Selection between the remastered and classic sets
// happens in DoSelectPixelShader via SelectProgram; Classic leaves every
// classic upload and program untouched.

#include <PoseidonGL33/EngineGL33.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>
#include <Poseidon/Graphics/Remaster/PhotoCamera.hpp>
#include <PoseidonGL33/GL33BindCache.hpp>
#include <PoseidonGL33/TextureGL33.hpp>
#include <Poseidon/Graphics/Core/PerfCounters.hpp>
#include <Poseidon/Graphics/Core/UboMirror.hpp>
#include <Poseidon/Graphics/Remaster/Canopy.hpp>
#include <Poseidon/Graphics/Remaster/CloudNoise.hpp>
#include <Poseidon/Graphics/Remaster/NightLights.hpp>
#include <Poseidon/Graphics/Remaster/QualityScale.hpp>
#include <Poseidon/Graphics/Remaster/SunShadows.hpp>
#include <Poseidon/Graphics/Remaster/SurfaceLight.hpp>
#include <Poseidon/Graphics/Remaster/TerrainDetail.hpp>
#include <Poseidon/Graphics/Rendering/Lighting/FilmLights.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/IO/ParamFileExt.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/World/Scene/Camera/Camera.hpp>
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <vector>

using namespace Poseidon::gl33lighting;
namespace rm = Poseidon::remaster;
namespace fl = Poseidon::lighting;

namespace
{
float s_lit[LitConst::Count * 4] = {};
GLuint s_litUBO = 0;
// What s_litUBO holds (UploadLitSlots keeps it; a new buffer starts unknown).
Poseidon::gpu::UboMirror s_litMirror;
// Cloud drift integrated from the wind, so a wind change bends the drift
// instead of jumping the whole field. Integrated per frame, so re-pinning the
// sim clock (triSetSimTime) does not put it back; captures pin it instead
// (PinCloudDrift, triPinCloudDrift), and it holds still while pinned.
float s_cloudDrift[2] = {1830.0f, 970.0f};
float s_cloudDriftTime = -1.0f;
bool s_cloudDriftPinned = false;

constexpr float kCloudDeckAltitude = 1500.0f; // metres
constexpr float kCloudScale = 1.0f / 6000.0f; // noise tile = 6 km
constexpr float kCloudEdge = 0.08f;
constexpr float kTerrainPenumbraDeg = 1.2f; // half width of the hill-shadow edge
constexpr float kShadowFilterTexels = 1.0f; // shadow-map filter radius at the default softness

void SetSlot(int slot, float x, float y, float z, float w)
{
    float* p = s_lit + slot * 4;
    p[0] = x;
    p[1] = y;
    p[2] = z;
    p[3] = w;
}

// The fire spread's scorched ground on kBurnMapUnit (UploadLitBurn): an R32F
// atlas s_burnAtlasW x s_burnAtlasH holding, row band after row band, the
// burn map, the land's height grid (BurnMapView::groundY) and the firelight's
// two heat grids (BuildFireHeat), then the plants' own fire (the plant table,
// FireSpreadWorld.hpp PlantTable, its row band last), and the versions of the
// parts it holds. 0 until the fire has burnt (POSEIDON_XP_FIRESPREAD); nothing
// is made or bound while it is off. One texture so the object program, which
// reads all of them, stays within 16 samplers.
GLuint s_burnTex = 0;
int s_burnAtlasW = 0;
int s_burnAtlasH = 0;
unsigned s_burnVersion = 0;
unsigned s_burnGroundVersion = 0;
unsigned s_burnPlantVersion = 0;

// ---- Firelight on the ground (the fire spread; the shaders' burnFireLight) ----
// The shaders read the flames' light on the ground from two heat grids at
// half the burn map's resolution (one texel per two burn texels), built here
// every frame from the fire's light cells (FireSpreadWorld.hpp
// GetFlameLightCells: each cell's flames as drawn, followed over a second or
// two and flickered), never from the burn map's window (the ignition line's
// cells sit in theirs for minutes after their flames are out):
//   - the ember grid: each texel its cell's ash glow (0..1) on the rig's
//     scale of a lux (below), over the cell's square;
//   - the halo grid: the light each texel takes from the flames round it,
//     HaloLux of every cell's candela summed (the near field of a low flame
//     wall at a grazing angle, which the fire's block lights leave out), out
//     to kHaloReachM whatever the texel, cut by the land between (a receiver
//     behind a rise between it and the flame takes none), on the rig's scale.
// The scale is the fire's light's (CombatLights.hpp kWildfireRigPerLux times
// CombatTuning::wildfire, the night's gain), so the shaders take both as
// scene light, lit and exposed with the frame.
// Only the rows the fire's cells reach are rebuilt and sent, so the cost
// follows the flames, not the window.
constexpr float kFireFlameLiftM = 1.0f;     // the light leaves the flames this high above their ground (m) ...
constexpr float kFireReceiverLiftM = 0.5f;  // ... and is taken this high above the receiver's
constexpr float kFireOcclusionSoftM = 1.0f; // land this much above the line between them cuts it off (m)
constexpr float kFireHaloMinCd = 100.0f;    // a cell this dim lights no halo
std::vector<float> s_fireHeat;              // heat rows: the ember grid, then the halo grid, side by side
std::vector<float> s_fireHeatGround;        // the land under each heat texel (m), for the hills
int s_heatN = 0;                            // the grids' size, and the window they were built for
float s_heatX0 = 0.0f, s_heatZ0 = 0.0f, s_heatStep = 0.0f;
unsigned s_heatGroundVersion = 0;
int s_heatRows[2] = {0, -1}; // the rows written last frame (j0..j1; j1 < j0: none)

// The land's height (m) at world (x, z) from the burn window's height grid
// (bilinear between its samples at the squares' centres).
float FireGroundAt(const Poseidon::firespread::BurnMapView& burn, float x, float z)
{
    const int n = burn.groundSize;
    const float step = static_cast<float>(burn.size) * burn.texelM / static_cast<float>(n);
    const float gx = std::clamp((x - burn.x0) / step - 0.5f, 0.0f, static_cast<float>(n - 1));
    const float gz = std::clamp((z - burn.z0) / step - 0.5f, 0.0f, static_cast<float>(n - 1));
    const int i0 = static_cast<int>(gx), j0 = static_cast<int>(gz);
    const int i1 = std::min(i0 + 1, n - 1), j1 = std::min(j0 + 1, n - 1);
    const float fx = gx - static_cast<float>(i0), fz = gz - static_cast<float>(j0);
    const float* g = burn.groundY;
    const float a = g[j0 * n + i0] + (g[j0 * n + i1] - g[j0 * n + i0]) * fx;
    const float b = g[j1 * n + i0] + (g[j1 * n + i1] - g[j1 * n + i0]) * fx;
    return a + (b - a) * fz;
}

// Fills s_fireHeat (heatN rows of 2 heatN: the ember grid, then the halo grid)
// from the fire's light cells (each `cellM` square) over the burn window,
// `scale` the rig's per lux; `ground`: the height grid is there to find
// hills in. The rows written (rows[0]..rows[1]) are the cells' reach;
// everything else is left at 0 (the caller clears last frame's rows first).
void BuildFireHeat(const Poseidon::firespread::BurnMapView& burn, int heatN, bool ground,
                   const Poseidon::firespread::FlameLightView& cells, float scale, int rows[2])
{
    namespace fs = Poseidon::firespread;
    const std::size_t row = 2 * static_cast<std::size_t>(heatN);
    float* ember = s_fireHeat.data();
    float* halo = s_fireHeat.data() + heatN;
    const float step = 2.0f * burn.texelM; // a heat texel (m)
    rows[0] = heatN;
    rows[1] = -1;
    if (ground && (s_fireHeatGround.size() != static_cast<std::size_t>(heatN) * heatN ||
                   s_heatGroundVersion != burn.groundVersion))
    {
        s_fireHeatGround.resize(static_cast<std::size_t>(heatN) * heatN);
        for (int j = 0; j < heatN; ++j)
            for (int i = 0; i < heatN; ++i)
                s_fireHeatGround[static_cast<std::size_t>(j) * heatN + i] =
                    FireGroundAt(burn, burn.x0 + (i + 0.5f) * step, burn.z0 + (j + 0.5f) * step);
        s_heatGroundVersion = burn.groundVersion;
    }
    auto groundAt = [&](int i, int j)
    {
        return s_fireHeatGround[static_cast<std::size_t>(std::clamp(j, 0, heatN - 1)) * heatN +
                                std::clamp(i, 0, heatN - 1)];
    };
    const int radius = static_cast<int>(std::ceil(fs::kHaloReachM / step));
    const float halfCell = 0.5f * std::max(cells.cellM, step);
    for (int c = 0; c < cells.count; ++c)
    {
        const fs::FlameLightCell& fc = cells.cells[c];
        // the cell's centre in texels (0.5 at the first texel's centre), the nearest texel
        const float gx = (fc.x - burn.x0) / step, gz = (fc.z - burn.z0) / step;
        const int ci = static_cast<int>(std::floor(gx)), cj = static_cast<int>(std::floor(gz));
        if (ci < -radius || cj < -radius || ci >= heatN + radius || cj >= heatN + radius)
            continue;
        // The ash's glow over the texels whose centres lie in the cell's
        // square (at least the nearest).
        if (fc.ember > 0.0f)
        {
            const int i0 = static_cast<int>(std::lround(gx - halfCell / step)),
                      i1 = std::max(i0, static_cast<int>(std::lround(gx + halfCell / step)) - 1);
            const int j0 = static_cast<int>(std::lround(gz - halfCell / step)),
                      j1 = std::max(j0, static_cast<int>(std::lround(gz + halfCell / step)) - 1);
            for (int j = std::max(j0, 0); j <= std::min(j1, heatN - 1); ++j)
                for (int i = std::max(i0, 0); i <= std::min(i1, heatN - 1); ++i)
                {
                    float& e = ember[static_cast<std::size_t>(j) * row + i];
                    e = std::max(e, std::min(fc.ember, 1.0f) * scale);
                    rows[0] = std::min(rows[0], j);
                    rows[1] = std::max(rows[1], j);
                }
        }
        if (fc.cd < kFireHaloMinCd)
            continue;
        // The halo: its light on every texel within kHaloReachM.
        const float sy = ground ? groundAt(ci, cj) + kFireFlameLiftM : 0.0f;
        for (int j = std::max(cj - radius, 0); j <= std::min(cj + radius, heatN - 1); ++j)
            for (int i = std::max(ci - radius, 0); i <= std::min(ci + radius, heatN - 1); ++i)
            {
                const float rx = burn.x0 + (i + 0.5f) * step, rz = burn.z0 + (j + 0.5f) * step;
                const float dx = rx - fc.x, dz = rz - fc.z;
                const float r = std::sqrt(dx * dx + dz * dz);
                float lux = fs::HaloLux(fc.cd, r);
                if (lux <= 0.0f)
                    continue;
                if (ground && r > 0.5f * step)
                {
                    // The land half way between (its nearest texel): above the
                    // line from the flames to the receiver it hides them.
                    const float ry = groundAt(i, j) + kFireReceiverLiftM;
                    const float mid = groundAt((ci + i) / 2, (cj + j) / 2);
                    lux *= std::clamp(1.0f - (mid - 0.5f * (sy + ry)) / kFireOcclusionSoftM, 0.0f, 1.0f);
                }
                halo[static_cast<std::size_t>(j) * row + i] += lux * scale;
                rows[0] = std::min(rows[0], j);
                rows[1] = std::max(rows[1], j);
            }
    }
}

// The scorched ground for this frame: litBurnRect, litBurnGround,
// litBurnHeat and litBurnLight, and the atlas on its unit: the burn map and the land's heights
// re-uploaded only when they or the window changed, the heat grids' rows the
// fire's light reaches every frame (BuildFireHeat), the plant table when it
// changed. With the fire off or nothing burnt yet the slots stay zero and
// nothing is bound, so every fragment is as before. True while the atlas is
// bound. litBurnRect.w is 1 plus the day (0 by night to 1 by day, by the sun's
// elevation, kBurnDayLoDeg to kBurnDayHiDeg): the shell's glow reads by dusk
// and night and is faint by day (burnBuilding).
constexpr float kBurnDayLoDeg = -4.0f, kBurnDayHiDeg = 8.0f;
bool UploadLitBurn(float sunElevationDeg)
{
    Poseidon::firespread::BurnMapView burn;
    if (!Poseidon::firespread::GetBurnMap(burn) || !burn.texels || burn.size <= 0 || burn.texelM <= 0.0f)
    {
        SetSlot(LitConst::BurnRect, 0.0f, 0.0f, 0.0f, 0.0f);
        SetSlot(LitConst::BurnGround, 0.0f, 0.0f, 0.0f, 0.0f);
        SetSlot(LitConst::BurnHeat, 0.0f, 0.0f, 0.0f, 0.0f);
        SetSlot(LitConst::BurnLight, 0.0f, 0.0f, 0.0f, 0.0f);
        return false;
    }
    const int groundSize = burn.groundY && burn.groundSize > 0 && burn.groundSize <= burn.size ? burn.groundSize : 0;
    const int heatN = burn.size / 2;
    const int w = burn.size;
    const int heatRow = burn.size + groundSize;
    // The plant table's rows after the heat rows (kPlantSlotsPerRow slots of
    // kPlantSlotFloats texels a row: the atlas's width).
    namespace fs = Poseidon::firespread;
    const int plantRows = burn.plants && burn.plantSlots > 0 && w == fs::kPlantSlotsPerRow * fs::kPlantSlotFloats
                              ? burn.plantSlots / fs::kPlantSlotsPerRow
                              : 0;
    const int plantRow = heatRow + heatN;
    const int h = plantRow + plantRows;
    // Created, filled and kept on its own unit (nothing else binds it), so
    // the upload unit's cached binding stays true.
    GL33Bind::ActiveUnit(kBurnMapUnit);
    if (!s_burnTex)
    {
        glGenTextures(1, &s_burnTex);
        s_burnAtlasW = 0;
        s_burnAtlasH = 0;
    }
    glBindTexture(GL_TEXTURE_2D, s_burnTex);
    const bool fresh = s_burnAtlasW != w || s_burnAtlasH != h;
    const bool groundNew = groundSize > 0 && s_burnGroundVersion != burn.groundVersion;
    if (fresh || s_burnVersion != burn.version || groundNew)
    {
        GLint alignment = 4;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (fresh)
        {
            // The ground rows' columns past the grid are never read (the
            // shaders clamp into the grid), so the storage starts unfilled.
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, w, h, 0, GL_RED, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
            s_burnAtlasW = w;
            s_burnAtlasH = h;
        }
        // The bytes arrive normalised (0..1), the heights as they are (m).
        if (fresh || s_burnVersion != burn.version)
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, burn.size, GL_RED, GL_UNSIGNED_BYTE, burn.texels);
        if (groundSize > 0 && (fresh || groundNew))
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, burn.size, groundSize, groundSize, GL_RED, GL_FLOAT, burn.groundY);
        glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
        s_burnVersion = burn.version;
        s_burnGroundVersion = burn.groundVersion;
    }
    // The heat grids, every frame: last frame's rows cleared, this frame's
    // light splatted, the rows of both sent (all of them when the atlas or
    // the window is new). Float rows are four-byte aligned whatever the
    // unpack alignment.
    // The fire's light's scale (the rig's per lux, with the night's gain):
    // the ember grid's, and litBurnLight.x for the glows drawn without it.
    const float scale =
        Poseidon::lighting::kWildfireRigPerLux * std::max(Poseidon::lighting::GCombatLights().Tuning().wildfire, 0.0f);
    if (heatN > 0)
    {
        const std::size_t row = 2 * static_cast<std::size_t>(heatN);
        const float step = 2.0f * burn.texelM;
        const bool window = fresh || s_heatN != heatN || s_heatX0 != burn.x0 || s_heatZ0 != burn.z0 ||
                            s_heatStep != step || s_fireHeat.size() != static_cast<std::size_t>(heatN) * row;
        if (window)
        {
            s_fireHeat.assign(static_cast<std::size_t>(heatN) * row, 0.0f);
            s_heatN = heatN;
            s_heatX0 = burn.x0;
            s_heatZ0 = burn.z0;
            s_heatStep = step;
            s_heatGroundVersion = burn.groundVersion + 1u; // rebuild the land under the texels
            s_heatRows[0] = 0;
            s_heatRows[1] = -1;
        }
        else if (s_heatRows[1] >= s_heatRows[0])
            std::fill(s_fireHeat.begin() + static_cast<std::ptrdiff_t>(s_heatRows[0] * row),
                      s_fireHeat.begin() + static_cast<std::ptrdiff_t>((s_heatRows[1] + 1) * row), 0.0f);
        Poseidon::firespread::FlameLightView cells;
        int rows[2] = {heatN, -1};
        if (Poseidon::firespread::GetFlameLightCells(cells) && scale > 0.0f)
            BuildFireHeat(burn, heatN, groundSize > 0, cells, scale, rows);
        int j0 = window ? 0 : std::min(rows[0], s_heatRows[0]);
        int j1 = window ? heatN - 1 : std::max(rows[1], s_heatRows[1]);
        if (j1 >= j0)
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, heatRow + j0, 2 * heatN, j1 - j0 + 1, GL_RED, GL_FLOAT,
                            s_fireHeat.data() + static_cast<std::size_t>(j0) * row);
        s_heatRows[0] = rows[0];
        s_heatRows[1] = rows[1];
    }
    // The plants' own fire: its table as it stands (its times run on in the
    // shader between uploads).
    if (plantRows > 0 && (fresh || s_burnPlantVersion != burn.plantVersion))
    {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, plantRow, w, plantRows, GL_RED, GL_FLOAT, burn.plants);
        s_burnPlantVersion = burn.plantVersion;
    }
    GL33Bind::ActiveUnit(0);
    const float dayT = std::clamp((sunElevationDeg - kBurnDayLoDeg) / (kBurnDayHiDeg - kBurnDayLoDeg), 0.0f, 1.0f);
    const float day = dayT * dayT * (3.0f - 2.0f * dayT);
    SetSlot(LitConst::BurnRect, burn.x0, burn.z0, 1.0f / (static_cast<float>(burn.size) * burn.texelM), 1.0f + day);
    SetSlot(LitConst::BurnGround, static_cast<float>(burn.size) / static_cast<float>(h), static_cast<float>(groundSize),
            1.0f / static_cast<float>(w), 1.0f / static_cast<float>(h));
    // The embers' crawl clock: the fire's own (it stops while paused),
    // wrapped at 100 turns so the shaders' sines keep their precision (the
    // plant table's times are wrapped the same, fs::kPlantClockWrap); the burn
    // map's clock when nothing flames. w: the plant table's first row.
    Poseidon::firespread::FlameView flames;
    const float clock = Poseidon::firespread::GetFlames(flames)
                            ? std::fmod(flames.time, 628.31853f)
                            : static_cast<float>(std::fmod(burn.clock, fs::kPlantClockWrap));
    SetSlot(LitConst::BurnHeat, static_cast<float>(heatN), static_cast<float>(heatRow) / static_cast<float>(h), clock,
            static_cast<float>(plantRows > 0 ? plantRow : 0));
    SetSlot(LitConst::BurnLight, scale, 0.0f, 0.0f, 0.0f);
    return true;
}

// The fire spread's plume shadow on the sun (litPlumeInfo, litPlume; the
// shaders' plumeSunVisibility): up to 8 soft blobs along the plume, from the
// fire's puffs (FireSpreadWorld.hpp GetPlumeShadow). With no plume the slots
// stay zero, which leaves every fragment as before.
constexpr float kPlumeShadowGain = 1.0f;
void UploadLitPlume()
{
    Poseidon::firespread::PlumeShadowView plume;
    const bool on = Poseidon::firespread::GetPlumeShadow(plume) && plume.count > 0;
    const int n = on ? std::min(plume.count, LitConst::PlumeShadowSlots / 2) : 0;
    SetSlot(LitConst::PlumeInfo, static_cast<float>(n), n > 0 ? kPlumeShadowGain : 0.0f, 0.0f, 0.0f);
    for (int i = 0; i < LitConst::PlumeShadowSlots / 2; ++i)
    {
        if (i < n)
        {
            const Poseidon::firespread::PlumeShadowBlob& b = plume.blobs[i];
            SetSlot(LitConst::PlumeShadow + 2 * i, b.x, b.z, b.y, b.tau);
            SetSlot(LitConst::PlumeShadow + 2 * i + 1, std::max(b.alongM, 1.0f), std::max(b.acrossM, 1.0f), b.dirX,
                    b.dirZ);
        }
        else
        {
            SetSlot(LitConst::PlumeShadow + 2 * i, 0.0f, 0.0f, 0.0f, 0.0f);
            SetSlot(LitConst::PlumeShadow + 2 * i + 1, 1.0f, 1.0f, 0.0f, 1.0f);
        }
    }
}

GLuint MakeDummyTexture(GLenum target, GLenum internalFormat, GLenum format, GLenum type, const void* texel)
{
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(target, t);
    if (target == GL_TEXTURE_2D_ARRAY)
        glTexImage3D(target, 0, internalFormat, 1, 1, 1, 0, format, type, texel);
    else
        glTexImage2D(target, 0, internalFormat, 1, 1, 0, format, type, texel);
    glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, 0);
    glBindTexture(target, 0);
    return t;
}
} // namespace

// The one place the LitConstants buffer is written: `count` slots of s_lit
// from `first` on, recorded in the mirror.
void EngineGL33::UploadLitSlots(int first, int count)
{
    if (!s_litUBO || count <= 0)
        return;
    glBindBuffer(GL_UNIFORM_BUFFER, s_litUBO);
    glBufferSubData(GL_UNIFORM_BUFFER, first * 16, count * 16, s_lit + first * 4);
    s_litMirror.Store(s_lit, first, count);
    Poseidon::perf::FrameCounters& c = Poseidon::perf::GPerfCounters().Frame();
    ++c.litUploads;
    c.litBytes += count * 16;
}

void EngineGL33::FlushLitConstants()
{
    if (!s_litUBO)
        return;
    // Send only the slots that changed since the last upload (a draw's
    // material and lights, mostly). Always on, whatever the drawGrouping gate
    // says: the mirror keeps the buffer equal to s_lit, so the result is the
    // same as sending the whole block (perf W1-3).
    const bool dedupe = true;
    int first = 0, count = 0;
    if (!s_litMirror.Plan(s_lit, dedupe, first, count))
    {
        ++Poseidon::perf::GPerfCounters().Frame().litSkips;
        return;
    }
    UploadLitSlots(first, count);
}

void EngineGL33::InitLightingResources()
{
    glGenBuffers(1, &s_litUBO);
    glBindBuffer(GL_UNIFORM_BUFFER, s_litUBO);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(s_lit), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, kLitBinding, s_litUBO);
    s_litMirror.Reset(LitConst::Count); // a new buffer holds nothing known yet

    // Stand-ins so every sampler of the remastered shaders always has a complete
    // texture of the right kind, map or no map. Created on the upload unit; the
    // raw binds are followed by a bind-cache invalidation.
    GL33Bind::ActiveUnit(kUploadUnit - GL_TEXTURE0);
    const float one = 1.0f;
    _dummyDepthArray = MakeDummyTexture(GL_TEXTURE_2D_ARRAY, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_FLOAT, &one);
    const unsigned short open[4] = {0, 0, 0, 0}; // horizon at the bottom of the range: open sky
    _dummyHorizonTex = MakeDummyTexture(GL_TEXTURE_2D_ARRAY, GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT, open);
    const float heightSky[4] = {-1e6f, 1.0f, 1.0f, 1.0f}; // height, sky visibility, neutral ground tint
    _dummyHeightTex = MakeDummyTexture(GL_TEXTURE_2D, GL_RGBA32F, GL_RGBA, GL_FLOAT, heightSky);
    const unsigned short noGround[4] = {0, 0, 0, 0}; // a = 0: no ground field (the shaders fall back)
    _dummyGroundTex = MakeDummyTexture(GL_TEXTURE_2D, GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT, noGround);

    const std::vector<std::uint8_t> noise = rm::BuildCloudNoise(256, 1);
    glGenTextures(1, &_cloudNoiseTex);
    glBindTexture(GL_TEXTURE_2D, _cloudNoiseTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 256, 256, 0, GL_RED, GL_UNSIGNED_BYTE, noise.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    const unsigned char white[4] = {255, 255, 255, 255};
    const unsigned char black[4] = {0, 0, 0, 0};
    _post.whiteTex = MakeDummyTexture(GL_TEXTURE_2D, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, white);
    _post.blackTex = MakeDummyTexture(GL_TEXTURE_2D, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, black);
    GL33Bind::Invalidate();
    // Every lit program, classic and remastered, has its shadowMap sampler on
    // unit 2, and none may meet texture 0 there (an incomplete texture; under
    // the comparison sampler, undefined behaviour). Park the stand-in on the
    // unit until a shadow map replaces it.
    GL33Bind::ActiveUnit(kShadowMapUnit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, _dummyDepthArray);
    // The same rule for unit 6, where the remastered programs read the array
    // as raw depth (the soft shadows' blocker search).
    GL33Bind::ActiveUnit(kShadowRawUnit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, _dummyDepthArray);
    // And for the decal batch's unit 16 (W4-1), which the object program
    // declares but reads only in a batched decal draw (that draw binds its
    // array there and leaves it, complete, for the next).
    GL33Bind::ActiveUnit(kDecalLayerUnit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, _dummyHorizonTex);
    // And for the scorched ground's unit (21), which the land, grass and
    // object programs declare but read only while the fire's atlas is bound
    // there (UploadLitBurn): black, nothing burnt.
    GL33Bind::ActiveUnit(kBurnMapUnit);
    glBindTexture(GL_TEXTURE_2D, _post.blackTex);
    GL33Bind::ActiveUnit(0);
    // The sky table's unit 8, the clouds' unit 9 and the canopy's units 10 and
    // 15 get their stand-ins the same way.
    InitSkyTable();
    InitSkyClouds();
    InitCanopy();
    // So does the sea's next-frame unit (EngineGL33_Sea.cpp binds an animation
    // frame there only inside the sea's draws).
    GL33Bind::Tex2D(kSeaNextFrameUnit, _post.whiteTex);
    GL33Bind::ActiveUnit(0);

    glGenSamplers(1, &_shadowCompareSampler);
    glSamplerParameteri(_shadowCompareSampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(_shadowCompareSampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(_shadowCompareSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(_shadowCompareSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(_shadowCompareSampler, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glSamplerParameteri(_shadowCompareSampler, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    // Raw depth: nearest texel, no comparison. Unit 6 keeps it for good; no
    // other program samples that unit.
    glGenSamplers(1, &_shadowRawSampler);
    glSamplerParameteri(_shadowRawSampler, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(_shadowRawSampler, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(_shadowRawSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(_shadowRawSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(_shadowRawSampler, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    glBindSampler(kShadowRawUnit, _shadowRawSampler);

    InitLightTiles();
    InitCombatResources();

    // The map (if any) belongs to the landscape, not the context: re-upload it.
    _terrainMapDirty = _terrainMap != nullptr;
}

void EngineGL33::InitLightTiles()
{
    LightTileState& t = _lightTiles;
    // The lights: a uniform block of kMaxFrameLights lights on its own binding
    // point, zeroed, so a remastered program always meets a complete buffer;
    // the combat light's four vec4 follow them (UploadCombatFrame).
    const std::vector<float> none(static_cast<size_t>(fl::kMaxFrameLights) * fl::kTexelsPerLight * 4 + 16, 0.0f);
    glGenBuffers(1, &t.dataBuf);
    glBindBuffer(GL_UNIFORM_BUFFER, t.dataBuf);
    glBufferData(GL_UNIFORM_BUFFER, static_cast<GLsizeiptr>(none.size() * sizeof(float)), none.data(), GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, kLightListBinding, t.dataBuf);
    // The tile indices: created on the upload unit, then parked on their own
    // unit, one tile with no light until the first build sizes it for the frame
    // target. Integer textures sample only with NEAREST filtering.
    GL33Bind::ActiveUnit(kUploadUnit - GL_TEXTURE0);
    const std::uint32_t empty[fl::kTileTexels * 4] = {};
    glGenTextures(1, &t.tileTex);
    glBindTexture(GL_TEXTURE_2D, t.tileTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32UI, fl::kTileTexels, 1, 0, GL_RGBA_INTEGER, GL_UNSIGNED_INT, empty);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    GL33Bind::Invalidate();
    t.texW = fl::kTileTexels;
    t.texH = 1;
    t.uploadedTexels.clear();
    t.uploadedIndices.clear();
    t.frame = 0xffffffffu;
    GL33Bind::Tex2D(kLightTileUnit, t.tileTex);
    GL33Bind::ActiveUnit(0);
    _lightTilesActive = false;
}

void EngineGL33::DeinitLightTiles()
{
    LightTileState& t = _lightTiles;
    if (t.tileTex)
    {
        GL33Bind::OnTexDeleted(t.tileTex);
        glDeleteTextures(1, &t.tileTex);
    }
    t.tileTex = 0;
    if (t.dataBuf)
        glDeleteBuffers(1, &t.dataBuf);
    t.dataBuf = 0;
    t.texW = t.texH = 0;
    t.uploadedTexels.clear();
    t.uploadedIndices.clear();
    t.frame = 0xffffffffu;
    _lightTilesActive = false;
}

void EngineGL33::UpdateLightTiles()
{
    LightTileState& t = _lightTiles;
    const std::uint32_t frame = GetFrameCounter();
    if (t.frame == frame || !t.dataBuf || !t.tileTex)
        return;
    t.frame = frame;
    const auto start = std::chrono::steady_clock::now();

    // The scene's active lights (on, within the horizon range plus 500 m, the
    // ENGINE_CONFIG.maxLights strongest at the camera): the set every draw's
    // own list is chosen from. Positions camera-relative as in UploadLitLights;
    // colours as authored, the draw's night factor scales them in the shader.
    const float* camPos = _frameState.cameraPos;
    // With the physical low beams on (nightLights) a headlight is aimed
    // from its vehicle's body (FrameLights.hpp LowBeamAim); off, every light
    // keeps the model's beam axis.
    const bool aimBeams =
        _featureGates.computed && _featureGates.frame == frame && _featureGates[rm::Feature::NightLights].on;
    t.lights.clear();
    const LightList& active = GScene->ActiveLights();
    for (int i = 0; i < active.Size(); i++)
    {
        Light* light = active[i];
        if (!light)
            continue;
        // While the combat lights light the frame, the classic light of each
        // of their sources draws its glow and lights nothing.
        if (_combat.active &&
            (light->Kind() == fl::FrameLightKind::Combat || light->Kind() == fl::FrameLightKind::Fire))
            continue;
        LightDescription desc;
        light->GetDescription(desc);
        const bool spot = desc.type == LTSpotLight;
        if (desc.type != LTPoint && !spot)
            continue;
        fl::FrameLight f;
        f.kind = spot ? fl::FrameLightKind::Spot : light->Kind();
        f.pos[0] = desc.pos.X() - camPos[0];
        f.pos[1] = desc.pos.Y() - camPos[1];
        f.pos[2] = desc.pos.Z() - camPos[2];
        f.start = desc.startAtten;
        Vector3 beam = desc.dir;
        beam.Normalize();
        f.dir[0] = beam.X();
        f.dir[1] = beam.Y();
        f.dir[2] = beam.Z();
        f.diffuse[0] = desc.diffuse.R();
        f.diffuse[1] = desc.diffuse.G();
        f.diffuse[2] = desc.diffuse.B();
        f.ambient[0] = desc.ambient.R();
        f.ambient[1] = desc.ambient.G();
        f.ambient[2] = desc.ambient.B();
        f.sortBrightness = light->SortBrightness();
        if (auto* attached = dynamic_cast<AttachedOnVehicle*>(light))
        {
            if (const Object* owner = attached->AttachedOn())
            {
                f.owner = static_cast<std::uint32_t>(owner->ID());
                if (spot && aimBeams)
                {
                    const Vector3 body = owner->Direction();
                    const float lampDir[3] = {f.dir[0], f.dir[1], f.dir[2]};
                    const float bodyForward[3] = {body.X(), body.Y(), body.Z()};
                    fl::LowBeamAim(lampDir, bodyForward, f.dir);
                }
            }
        }
        t.lights.push_back(f);
    }
    fl::RankFrameLights(t.lights);

    // The camera as the world pass draws it: the view rotation of
    // BuildFrameState, the projection's scale and the 3D viewport of
    // ApplyWorldViewport, over the whole frame target.
    fl::TileView view;
    if (Camera* camera = GScene->GetCamera())
    {
        const Matrix4& toView = camera->InverseScaled();
        const Vector3 axes[3] = {Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(0, 0, 1)};
        for (int c = 0; c < 3; ++c)
        {
            const Vector3 col = toView.Rotate(axes[c]);
            view.rot[0][c] = col.X();
            view.rot[1][c] = col.Y();
            view.rot[2][c] = col.Z();
        }
    }
    view.p11 = _frameState.projection._11;
    view.p22 = _frameState.projection._22;
    int targetW = 0, targetH = 0;
    RenderTargetSize(targetW, targetH);
    const Poseidon::AspectSettings& a = _aspectSettings;
    const bool full = a.worldLeft <= 0.0f && a.worldTop <= 0.0f && a.worldRight >= 1.0f && a.worldBottom >= 1.0f;
    int x0 = 0, x1 = targetW, yTop = 0, yBottom = targetH;
    if (!full)
    {
        x0 = static_cast<int>(a.worldLeft * targetW + 0.5f);
        yTop = static_cast<int>(a.worldTop * targetH + 0.5f);
        x1 = static_cast<int>(a.worldRight * targetW + 0.5f);
        yBottom = static_cast<int>(a.worldBottom * targetH + 0.5f);
    }
    view.viewport[0] = static_cast<float>(x0);
    view.viewport[1] = static_cast<float>(targetH - yBottom);
    view.viewport[2] = static_cast<float>(x1 - x0);
    view.viewport[3] = static_cast<float>(yBottom - yTop);

    // The combat lights lead the list, the classic ones follow ranked as
    // before.
    _combat.count = 0;
    // Lamp shadows: up to XpNightState::kLampChannels of the mask's channels
    // are kept for street lamps while the lamp shadows run and a lamp is near
    // (the combat lights compete for the rest).
    _xpNight.lampChannels = 0;
    _xpNight.lampMask = false;
    if (_xpNight.lampShadows && aimBeams && _lighting.postEffects)
    {
        int lamps = 0;
        for (const fl::FrameLight& f : t.lights)
        {
            const float d2 = f.pos[0] * f.pos[0] + f.pos[1] * f.pos[1] + f.pos[2] * f.pos[2];
            if (f.kind == fl::FrameLightKind::Lamp && d2 < XpNightState::kLampDistance * XpNightState::kLampDistance)
                ++lamps;
        }
        _xpNight.lampChannels = std::min(lamps, XpNightState::kLampChannels);
    }
    if (_combat.active)
    {
        std::vector<fl::FrameLight> combat;
        GatherCombatLights(view, combat);
        _combat.count = fl::MergeCombatFrameLights(t.lights, combat);
    }
    if (_xpNight.lampChannels > 0)
        XpAssignLampShadows(view);

    const int tilesX = (targetW + fl::kTileSize - 1) / fl::kTileSize;
    const int tilesY = (targetH + fl::kTileSize - 1) / fl::kTileSize;
    if (t.grid.tilesX != tilesX || t.grid.tilesY != tilesY)
        fl::ResizeTileGrid(t.grid, targetW, targetH);
    // With the physical model on, lamps and headlights are binned by their
    // physical reach (the shaders end them there too).
    fl::PhysicalLightParams physical;
    if (aimBeams)
    {
        const rm::NightConstants night = rm::ComputeNightConstants(_lighting, _featureGates, true);
        physical.lampPerStart = night.night[1];
        physical.spotPeak = night.night[2];
    }
    fl::BinLightsToTiles(t.lights, view, t.grid, aimBeams ? &physical : nullptr);
    fl::PackFrameLights(t.lights, t.texels);
    // Lamp shadows: while the mask traces lamps, every street lamp
    // carries its mask channel + 1 (0 = none) in its beam's x, which a point
    // lamp does not use (physicalLight reads it while litXpNight.z is 1).
    if (_xpNight.lampMask)
    {
        for (size_t i = 0; i < t.lights.size(); ++i)
        {
            const fl::FrameLight& f = t.lights[i];
            if (f.kind == fl::FrameLightKind::Lamp && !f.hdr)
                t.texels[i * fl::kTexelsPerLight * 4 + 12] = static_cast<float>(f.shadowSlot + 1);
        }
    }

    // Upload what changed since the last build (a still camera sends nothing).
    if (t.texels != t.uploadedTexels && !t.texels.empty())
    {
        // The indexed binding stays; only the store's contents change.
        glBindBuffer(GL_UNIFORM_BUFFER, t.dataBuf);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, static_cast<GLsizeiptr>(t.texels.size() * sizeof(float)),
                        t.texels.data());
        t.uploadedTexels = t.texels;
    }
    const int texW = t.grid.tilesX * fl::kTileTexels, texH = t.grid.tilesY;
    if (texW > 0 && texH > 0 && (texW != t.texW || texH != t.texH || t.grid.indices != t.uploadedIndices))
    {
        // The upload unit, through the bind cache (it caches units 0 to 7).
        GL33Bind::Tex2D(kUploadUnit - GL_TEXTURE0, t.tileTex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (texW != t.texW || texH != t.texH)
        {
            // The tile's bytes as they lie: each channel packs four indices,
            // the first in its low byte (FrameLights.hpp kIndicesPerTexel).
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32UI, texW, texH, 0, GL_RGBA_INTEGER, GL_UNSIGNED_INT,
                         t.grid.indices.data());
            t.texW = texW;
            t.texH = texH;
        }
        else
        {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, texW, texH, GL_RGBA_INTEGER, GL_UNSIGNED_INT,
                            t.grid.indices.data());
        }
        GL33Bind::ActiveUnit(0);
        t.uploadedIndices = t.grid.indices;
    }

    Poseidon::perf::FrameCounters& c = Poseidon::perf::GPerfCounters().Frame();
    c.tileLights = static_cast<int>(t.lights.size());
    c.tileRefs = t.grid.refs;
    c.tileMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void EngineGL33::DeinitLightingResources()
{
    DestroyGpuQueries();
    DestroyPostTargets();
    DestroyPostPrograms();
    auto delTex = [](unsigned int& t)
    {
        if (t)
        {
            GL33Bind::OnTexDeleted(t);
            glDeleteTextures(1, &t);
        }
        t = 0;
    };
    delTex(_terrainHorizonTex);
    delTex(_terrainHeightTex);
    delTex(_groundFieldTex);
    delTex(_cloudNoiseTex);
    delTex(_dummyDepthArray);
    delTex(_dummyHorizonTex);
    delTex(_dummyHeightTex);
    delTex(_dummyGroundTex);
    delTex(_post.whiteTex);
    delTex(_post.blackTex);
    delTex(s_burnTex);
    s_burnAtlasW = 0;
    s_burnAtlasH = 0;
    _burnDraws = false;
    DeinitFireFlames();
    DeinitSkyTable();
    DeinitLightTiles();
    DeinitSkyClouds();
    DeinitCanopy();
    DeinitShoreRibbons();
    DeinitCombatResources();
    DestroyFogResources();
    _post.unavailable = false;
    if (_shadowCompareSampler)
    {
        glBindSampler(kShadowMapUnit, 0);
        glDeleteSamplers(1, &_shadowCompareSampler);
        _shadowCompareSampler = 0;
    }
    if (_shadowRawSampler)
    {
        glBindSampler(kShadowRawUnit, 0);
        glDeleteSamplers(1, &_shadowRawSampler);
        _shadowRawSampler = 0;
    }
    if (s_litUBO)
    {
        glDeleteBuffers(1, &s_litUBO);
        s_litUBO = 0;
    }
    s_litMirror.Reset(LitConst::Count);
}

void EngineGL33::SetLightingTuning(const rm::LightingTuning& tuning)
{
    const bool wasActive = _lightingActive;
    _lightingSet = tuning;
    _lighting = tuning;
    // XP-presets (QualityScale.hpp): the active quality level's lighting caps
    // (fog grid, AO, features a lower level drops), applied on every set so a
    // triSetLighting reset keeps them. Nothing when off or at High.
    if (const rm::QualityProfile* xpq = rm::ActiveQualityChange())
        rm::ApplyQualityToTuning(*xpq, _lighting);
    // A lighting change: the camera's exposure snaps to the next meter.
    _camera.snap = true;
    _camera.snapFrame = GetFrameCounter();
    _lightingActive = tuning.remastered && _lightingProgramsBuilt;
    if (wasActive != _lightingActive && _glContext)
    {
        // Switch program sets and the unit-2 sampler pairing right away; the
        // next pass re-uploads the rig.
        FlushQueues();
        _litOpaque = false;
        _litAdditive = false;
        UpdateRemasterPrograms();
        LOG_INFO(Graphics, "GL33: lighting {}", _lightingActive ? "remastered" : "classic");
    }
}

void EngineGL33::UpdateRemasterPrograms()
{
    const bool on = _lightingActive && _worldEffectsOn;
    if (on == _remasterPrograms)
        return;
    _remasterPrograms = on;
    if (!_glContext)
        return;
    // Unit 2 holds the shadow-map array for both sets; only the remastered
    // shaders read it through a comparison sampler (the classic ones read raw
    // depth, and compare mode on a plain sampler is undefined).
    glBindSampler(kShadowMapUnit, on ? _shadowCompareSampler : 0);
    InvalidatePipelineCache();
    // Re-bind the current program from the other set (water reads the scene's
    // sun when selected; without a scene, the next selection re-binds).
    if (GScene || _pixelShaderSel != PSWater)
        DoSelectPixelShader(_pixelShaderSel, _pixelShaderModeSel, _pixelShaderSpecularSel);
    else
        _pixelShaderSel = PSNone;
}

bool EngineGL33::WantsTerrainHorizonMap() const
{
    return _lightingActive && (_lighting.terrainShadows > 0.0f || _lighting.terrainOcclusion > 0.0f);
}

void EngineGL33::SetTerrainHorizonMap(std::shared_ptr<const rm::TerrainHorizonMap> map)
{
    _terrainMap = std::move(map);
    _terrainMapDirty = true;
}

void EngineGL33::UploadTerrainHorizonMap()
{
    _terrainMapDirty = false;
    auto delTex = [](unsigned int& t)
    {
        if (t)
        {
            GL33Bind::OnTexDeleted(t);
            glDeleteTextures(1, &t);
        }
        t = 0;
    };
    delTex(_terrainHorizonTex);
    delTex(_terrainHeightTex);
    delTex(_groundFieldTex);
    if (!_terrainMap || !_terrainMap->Valid())
        return;
    const rm::TerrainHorizonMap& m = *_terrainMap;
    const int n = m.size;

    GL33Bind::ActiveUnit(kUploadUnit - GL_TEXTURE0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGenTextures(1, &_terrainHorizonTex);
    glBindTexture(GL_TEXTURE_2D_ARRAY, _terrainHorizonTex);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA16, n, n, rm::TerrainHorizonMap::kLayers, 0, GL_RGBA, GL_UNSIGNED_SHORT,
                 m.horizon.data());
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

    // r = height, g = sky visibility, ba = the ground-bounce tint (red, blue).
    const bool tint = m.groundTint.size() == static_cast<size_t>(n) * n * 2;
    std::vector<float> hs(static_cast<size_t>(n) * n * 4);
    for (size_t i = 0; i < static_cast<size_t>(n) * n; ++i)
    {
        hs[i * 4 + 0] = m.height[i];
        hs[i * 4 + 1] = static_cast<float>(m.skyVisibility[i]) / 255.0f;
        hs[i * 4 + 2] = tint ? m.groundTint[i * 2 + 0] : 1.0f;
        hs[i * 4 + 3] = tint ? m.groundTint[i * 2 + 1] : 1.0f;
    }
    glGenTextures(1, &_terrainHeightTex);
    glBindTexture(GL_TEXTURE_2D, _terrainHeightTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, n, n, 0, GL_RGBA, GL_FLOAT, hs.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glBindTexture(GL_TEXTURE_2D, 0);

    // The ground field (the wet weather's land classes): the land's own colour
    // per vertex, 16 bits a channel, as the wet classes are steep in the
    // colour. a = 1 on open land down to 0.75 among buildings (groundBuilt;
    // only the ground cover's blades read the share, everything else tests
    // a > 0.5: built). None without ground colours (the stand-in's a = 0).
    if (m.groundColor.size() == static_cast<size_t>(n) * n * 3)
    {
        std::vector<unsigned short> gc(static_cast<size_t>(n) * n * 4);
        const bool built = m.groundBuilt.size() == static_cast<size_t>(n) * n;
        for (size_t i = 0; i < static_cast<size_t>(n) * n; ++i)
        {
            for (int c = 0; c < 3; ++c)
                gc[i * 4 + c] = static_cast<unsigned short>(
                    std::lround(std::clamp(m.groundColor[i * 3 + c], 0.0f, 1.0f) * 65535.0f));
            const float share = built ? std::clamp(m.groundBuilt[i], 0.0f, 1.0f) : 0.0f;
            gc[i * 4 + 3] = static_cast<unsigned short>(std::lround((1.0f - 0.25f * share) * 65535.0f));
        }
        glGenTextures(1, &_groundFieldTex);
        glBindTexture(GL_TEXTURE_2D, _groundFieldTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16, n, n, 0, GL_RGBA, GL_UNSIGNED_SHORT, gc.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    GL33Bind::Invalidate();
    LOG_INFO(Graphics, "GL33: terrain horizon map {}x{} at {} m uploaded{}", n, n, m.cellSize,
             _groundFieldTex ? " with its ground field" : "");
}

unsigned int EngineGL33::GroundFieldTexture() const
{
    return _groundFieldTex && _terrainHorizonTex && _terrainHeightTex ? _groundFieldTex : _dummyGroundTex;
}

void EngineGL33::BindLightingTextures()
{
    if (!_remasterPrograms)
        return;
    const bool map = _terrainHorizonTex && _terrainHeightTex;
    const bool shadowMap = ShadowMapsEnabled() && _shadowMapActive && _shadowMapTex && _shadowCascades > 0;
    GL33Bind::ActiveUnit(kShadowMapUnit);
    if (!shadowMap)
        glBindTexture(GL_TEXTURE_2D_ARRAY, _dummyDepthArray);
    glBindSampler(kShadowMapUnit, _shadowCompareSampler);
    GL33Bind::ActiveUnit(kShadowRawUnit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, shadowMap ? _shadowMapTex : _dummyDepthArray);
    glBindSampler(kShadowRawUnit, _shadowRawSampler);
    GL33Bind::ActiveUnit(kTerrainHorizonUnit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, map ? _terrainHorizonTex : _dummyHorizonTex);
    GL33Bind::Tex2D(kTerrainHeightUnit, map ? _terrainHeightTex : _dummyHeightTex);
    GL33Bind::Tex2D(kCloudNoiseUnit, _cloudNoiseTex);
    // The ground field (the wet weather's land classes), or its stand-in (the
    // fog's injection takes this unit for its floor in the post pass).
    GL33Bind::Tex2D(kGroundFieldUnit, GroundFieldTexture());
    BindSkyTable();
    // The tiled light list's indices (read only while litLightCount.y is set,
    // complete either way).
    GL33Bind::Tex2D(kLightTileUnit, _lightTiles.tileTex);
    BindSkyDensity();
    BindCanopy();
    // The combat shadow mask, or its white stand-in.
    BindCombatMask();
    GL33Bind::ActiveUnit(0);
}

unsigned int EngineGL33::SelectProgram(int vs, int spec, int mode, int ps) const
{
    if (_remasterPrograms && _shaderProgramRemaster[vs][spec][mode][ps])
        return _shaderProgramRemaster[vs][spec][mode][ps];
    return _shaderProgram[vs][spec][mode][ps];
}

void EngineGL33::SetLitOpaque(bool opaque, bool additive)
{
    if (!_lightingActive || (opaque == _litOpaque && additive == _litAdditive))
        return;
    _litOpaque = opaque;
    _litAdditive = additive;
    // 1 opaque, -1 additive (the photoreal camera scales those), 0 blended.
    s_lit[LitConst::Flags * 4 + 0] = opaque ? 1.0f : (additive ? -1.0f : 0.0f);
    // Blend modes switch per draw group: upload just the flags slot.
    UploadLitSlots(LitConst::Flags, 1);
}

void EngineGL33::UpdateFeatureGates(const rm::LightRig* rig)
{
    // Once per frame, in the world's own passes: a portrait capture or a 3D
    // preview drawn after the world must not overwrite the world's gates.
    if (!GScene || _portraitTargetSize || _worldSceneEnded)
        return;
    if (_featureGates.computed && _featureGates.frame == GetFrameCounter())
        return;
    LightSun* sun = GScene->MainLight();
    if (!sun)
        return;
    Camera* camera = GScene->GetCamera();
    Landscape* land = GScene->GetLandscape();

    constexpr float kDeg = 57.29578f;
    auto clampUnit = [](float v) { return v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v); };
    rm::GateInputs in;
    const Vector3 toSun = -sun->Direction();
    const Vector3 toMoon = -sun->MoonDirection();
    in.sunElevationDeg = std::asin(clampUnit(toSun.Y())) * kDeg;
    float azimuth = std::atan2(toSun.X(), toSun.Z()) * kDeg;
    in.sunAzimuthDeg = azimuth < 0.0f ? azimuth + 360.0f : azimuth;
    if (camera)
        in.sunViewAngleDeg = std::acos(clampUnit(camera->Direction() * toSun)) * kDeg;
    in.moonElevationDeg = std::asin(clampUnit(toMoon.Y())) * kDeg;
    // The moon light share the rig uses (LightSun::Recalculate's phase).
    const float cosMoonPhase = -(sun->Direction() * sun->MoonDirection());
    in.moonPhase = cosMoonPhase + 1.0f < 1.0f ? cosMoonPhase + 1.0f : 1.0f;
    in.nightEffect = sun->NightEffect();
    in.skyThrough = land ? land->SkyThrough() : 1.0f;
    in.cloudCover = rig ? rig->cloudCover : 0.0f;
    in.rainDensity = land ? land->GetRainDensity() : 0.0f;
    // The world's wetness: the wet weather's state, or its knob, while its
    // switch is on; off, the rain stands in, as before the wet weather.
    _wetFrame = rm::FrameWetness(land ? land->GetWetness() : rm::WetnessState{}, _lighting.wetness, _lighting.puddles);
    if (rm::FeatureOn(_lighting.features, rm::Feature::WetWeather))
        in.wetness = rm::FrameWetnessGate(_wetFrame);
    in.fog = land ? land->GetFog() : 0.0f;
    in.worldDrawn = true; // only the world's passes get here
    in.interior = _prevWorldDepthCleared;
    in.optics = _prevWorldOverlayDrawn;
    in.nightVision = _nightVision;
    in.skyTablesReady = SkyTablesReady();
    in.skyDensityReady = SkyDensityReady();
    in.canopyAllSun = rm::CanopyAllSunHeights(); // experiment EX6-CANOPY
    // The reflections' screen shares, read back from a recent frame's tags
    // (EngineGL33_PostSsr.cpp); older than a few frames they count as not
    // measured.
    if (_ssr.shareValid && GetFrameCounter() - _ssr.shareFrame <= static_cast<std::uint32_t>(rm::kSsrShareMaxAge))
    {
        in.waterShare = _ssr.waterShare;
        in.wetShare = _ssr.groundShare;
    }
    // The combat lights of this frame: evaluated once, for the tiled
    // list, the smoke and the gates; a light counts while its reach comes
    // within kGateCombatRange of the camera.
    {
        fl::CombatTuning ct;
        ct.flash = _lighting.combatFlash;
        ct.fire = _lighting.combatFire;
        ct.smoke = _lighting.combatSmoke;
        // Their night: under the photoreal camera its own (CombatNight), so a
        // dusk fire or burst is not lit at full night power in a twilight
        // frame.
        _combat.night = fl::CombatNight(in.nightEffect, _camera.frameOn, _camera.nightEffect);
        // Under the photoreal camera at night the fire's light on its own
        // smoke deepens toward its hue. The column read as white steam because the smoke's light
        // saturated channel by channel and clipped in the 8-bit colour, not
        // because it was too weak; with the hue kept and the light past white
        // carried as the puff's glow (CombatParticleLight, SetDecalGlow) an
        // earlier boost of three times lit the column flat orange to 4 m up.
        // A burst's flash holds at its peak only where the flash response
        // runs (CombatTuning::flashHold).
        if (_camera.frameOn)
        {
            const float camNight = std::min(std::max(_camera.nightEffect, 0.0f), 1.0f);
            ct.smokeTint = 0.85f * camNight;
            ct.flashHold = fl::kExplosionFlashHold * _combat.night;
            // A steady light's share on surfaces against the twilight's light
            // on the ground (CombatTwilight).
            ct.twilight = fl::CombatTwilight(in.sunElevationDeg);
        }
        ct.scatter = _lighting.combatScatter;
        // The fire spread's light against the sky (WildfireLightGain), held
        // under the photoreal camera to its night look on screen: the camera
        // may expose this frame up to `headroom` times brighter than a night.
        {
            const float camNight = std::min(std::max(_camera.nightEffect, 0.0f), 1.0f);
            const float maxE = rm::kExposureMaxLog2 + (rm::kExposureNightMaxLog2 - rm::kExposureMaxLog2) * camNight;
            const float headroom = std::exp2(maxE - rm::kExposureNightMaxLog2);
            ct.wildfire = fl::WildfireLightGain(in.sunElevationDeg, _camera.frameOn, in.nightEffect, headroom);
        }
        fl::CombatLightSet& combat = fl::GCombatLights();
        combat.Evaluate(ct, _combat.night);
        const Vector3 cam = camera ? camera->Position() : VZero;
        for (const fl::CombatLightRecord& r : combat.Records())
        {
            if (r.sample.intensity <= 1e-5f)
                continue;
            const float dx = r.pos[0] - cam.X(), dy = r.pos[1] - cam.Y(), dz = r.pos[2] - cam.Z();
            if (std::sqrt(dx * dx + dy * dy + dz * dz) - r.sample.range < rm::kGateCombatRange)
                ++in.combatLightsNear;
        }
        // The film lights (FilmLights.hpp, video-production): placed once a
        // frame (their objects, memory points and aims), and one whose reach
        // comes near the camera opens the combat light gates as a combat
        // light does. Without film lights nothing here runs.
        if (!fl::GFilmLights().Empty())
        {
            fl::ResolveFilmLights();
            const double now = fl::FilmClock();
            for (const fl::FilmLightRecord& r : fl::GFilmLights().Records())
            {
                const fl::CombatLightSample s = fl::FilmSample(r, now);
                if (s.intensity <= 1e-5f)
                    continue;
                const double dx = r.pos[0] - cam.X(), dy = r.pos[1] - cam.Y(), dz = r.pos[2] - cam.Z();
                if (std::sqrt(dx * dx + dy * dy + dz * dz) - s.range < rm::kGateCombatRange)
                    ++in.combatLightsNear;
            }
        }
    }
    const LightList& lights = GScene->ActiveLights();
    for (int i = 0; i < lights.Size(); i++)
    {
        Light* light = lights[i];
        if (!light)
            continue;
        LightDescription desc;
        light->GetDescription(desc);
        if (desc.type == LTPoint || desc.type == LTSpotLight)
            in.localLights++;
        if (desc.type == LTSpotLight)
            in.spotLights++;
    }
    _featureGates = rm::ComputeFeatureGates(in, _lighting);
    _featureGates.frame = GetFrameCounter();
}

void EngineGL33::UploadLitFrameConstants()
{
    if (!_remasterPrograms || !GScene)
    {
        UpdateFeatureGates(nullptr);
        // Classic programs light each draw from its own list, by the classic
        // model.
        _lightTilesActive = false;
        _nightLightsActive = false;
        _wetShading = false;
        _combat.active = false;
        // No volumetric fog is drawn: the published drawn medium (for probes;
        // AI sight never reads it) must not keep the last remastered frame's
        // (else triFogSight would report drawn=1 with a stale medium after a
        // switch to classic lighting).
        Poseidon::remaster::SetDrawnFogMedium(nullptr);
        // Night vision's world passes: the fog still draws, over the
        // intensified frame (EngineGL33_PostFogViews.cpp).
        UpdateFogMediumNightVision();
        return;
    }
    if (_terrainMapDirty)
        UploadTerrainHorizonMap();
    // The sky's cloud-density map: collect a finished build, start one when the
    // weather sky changed (while a clouds switch is on).
    PollSkyDensity();

    LightSun* sun = GScene->MainLight();
    Camera* camera = GScene->GetCamera();
    Landscape* land = GScene->GetLandscape();

    rm::LightRigInputs in;
    const Vector3 toSun = -sun->Direction();
    const Vector3 toMoon = -sun->MoonDirection();
    in.towardSun[0] = toSun.X();
    in.towardSun[1] = toSun.Y();
    in.towardSun[2] = toSun.Z();
    in.towardMoon[0] = toMoon.X();
    in.towardMoon[1] = toMoon.Y();
    in.towardMoon[2] = toMoon.Z();
    // LightSun::Recalculate: full moon when moonlight travels against sunlight.
    const float cosMoonPhase = -(sun->Direction() * sun->MoonDirection());
    in.moonPhaseLight = cosMoonPhase + 1.0f < 1.0f ? cosMoonPhase + 1.0f : 1.0f;
    const Color dif = sun->Diffuse();
    const Color amb = sun->Ambient();
    in.classicSunDiffuse = rm::Rgb(dif.R(), dif.G(), dif.B());
    in.classicAmbient = rm::Rgb(amb.R(), amb.G(), amb.B());
    in.fogColor = rm::Rgb(_fogColor.R(), _fogColor.G(), _fogColor.B());
    in.skyThrough = land ? land->SkyThrough() : 1.0f;
    in.nightEffect = sun->NightEffect();
    in.cloudShadowsActive = _worldEffectsOn && _lighting.cloudShadows > 0.0f;
    // The photoreal camera (photoLight): while it can run, the rig is the
    // physical one, from the sky table's atmosphere (EngineGL33_Camera.cpp).
    if (CameraWanted())
    {
        rm::PhysicalSky physical;
        const float y = toSun.Y() < -1.0f ? -1.0f : (toSun.Y() > 1.0f ? 1.0f : toSun.Y());
        if (PhysicalSkyFor(std::asin(y), physical))
            in.physical = physical;
    }
    rm::LightRig rig = rm::ComputeLightRig(in, _lighting);
    UpdateFeatureGates(&rig);
    // Sky-matched cloud shadows lie over the sky's own covered share of the
    // ground: the rig keeps the mean dimming over it (same cover, so the gates
    // computed above stand).
    if (_featureGates[rm::Feature::SkyCloudShadows].on && SkyDensityReady())
    {
        in.skyShadowCoverage = SkyShadowCoverageAt(in.skyThrough, rig.sunElevationDeg);
        rig = rm::ComputeLightRig(in, _lighting);
    }
    _lightRigSun = Color(rig.sun.r, rig.sun.g, rig.sun.b, 1.0f);
    _lightRigSky = Color(rig.skyZenith.r, rig.skyZenith.g, rig.skyZenith.b, 1.0f);
    _lightRigMoon = Color(rig.moon.r, rig.moon.g, rig.moon.b, 1.0f);
    // The key light: the sun, or at night with the moon key the moon,
    // which then also leaves the shadowless moon term. The scene renders the
    // shadow map from the key (RemasterMoonKey).
    const bool gatesNow = _featureGates.computed && _featureGates.frame == GetFrameCounter();
    const rm::KeyLight key = rm::ComputeKeyLight(in, rig, gatesNow ? rm::MoonKeyShare(_featureGates) : 0.0f);
    // This frame's world passes write the reflections' surface tags
    // (ApplyPassState); the post pass reads them out.
    if (SsrTagging())
        _ssrTagFrame = GetFrameCounter();
    // The photoreal camera: whether this frame's world passes write scene
    // light, the white balance, the clear sky's scale (only where the dome is
    // the sky table's) and the frame's pre-exposure.
    UpdateCameraFrame(rig, _featureGates[rm::Feature::Atmosphere].on && SkyTablesReady());
    // At night the lamps, fires and headlights take camLocal (the light knob
    // localLights rides in litGround.w) and the flame's codes a little more.
    float localGain = 1.0f;
    if (_camera.frameOn)
    {
        const float night = std::min(std::max(_camera.nightEffect, 0.0f), 1.0f);
        localGain = 1.0f + (_lighting.camLocal - 1.0f) * night;
        const float additive = _lighting.camAdditive * (1.0f + (rm::kCameraAdditiveNight - 1.0f) * night);
        SetSlot(LitConst::Camera, 1.0f, additive, _camera.skyScale, std::exp2(_camera.preExposureLog2));
        // Under 14 degrees only (at the golden hour's 12 degrees the deeper blue made
        // the sky a mid-afternoon's).
        const float lowSun = 1.0f - rm::SmoothStep(3.0f, 14.0f, rig.sunElevationDeg);
        SetSlot(LitConst::CameraLook, rm::CameraWeatherVeil(in.skyThrough), rm::kCameraLampAmbient, rm::kCameraLampGain,
                rm::kCameraLowSunSkyBlue * lowSun * (1.0f - night));
    }
    else
    {
        SetSlot(LitConst::Camera, 0.0f, 0.0f, 0.0f, 1.0f);
        SetSlot(LitConst::CameraLook, 0.0f, 1.0f, 0.0f, 0.0f);
    }

    // The tiled light list: built once per frame while its gate is on, and
    // then read by every draw of the world's passes instead of the draw's own
    // list. Off, the per-draw slots carry each draw's lights as before.
    const bool wasTiled = _lightTilesActive;
    _lightTilesActive = gatesNow && _featureGates[rm::Feature::LightTiles].on;
    // Combat light: the game's combat lights join the tiled list, so
    // only with it.
    _combat.active = _lightTilesActive && _featureGates[rm::Feature::CombatLights].on;
    // (Lamp shadows) No street lamp traces the mask unless this frame's
    // tiled list says so (UpdateLightTiles sets them again).
    _xpNight.lampChannels = 0;
    _xpNight.lampMask = false;
    if (_lightTilesActive)
    {
        UpdateLightTiles();
        _lightTilesActive = _lightTiles.frame == GetFrameCounter();
        _combat.active = _combat.active && _lightTilesActive;
    }
    if (!_combat.active)
    {
        _combat.flashGain = 1.0f;
        _combat.scatterCount = 0;
    }
    // The shadow mask (once per frame) and the block's combat members.
    UpdateCombatMask();
    if (_lightTilesActive)
        UploadCombatFrame();
    // While the tiles light the draws the per-draw light slots go stale, and
    // slot 22 is set here for the pass until each draw's material upload sets
    // its own night factor: whenever the tiles are or were on, the next
    // material upload must happen.
    if (wasTiled || _lightTilesActive)
        _materialSetSpec = -1;
    float* lightCount = s_lit + LitConst::LightCount * 4;
    lightCount[1] = _lightTilesActive ? static_cast<float>(fl::kTileSize) : 0.0f;
    if (_lightTilesActive)
    {
        lightCount[0] = 0.0f;
        lightCount[2] = sun->NightEffect();
    }

    SetSlot(LitConst::SunDir, key.toward[0], key.toward[1], key.toward[2], _sunEnabled ? 1.0f : 0.0f);
    SetSlot(LitConst::Sun, key.radiance.r, key.radiance.g, key.radiance.b, key.elevationDeg);
    // The sky reads the sun whatever the key (the sky table, its aureole, the
    // fog toward the sun, the warm side of the sky light, the lit clouds).
    SetSlot(LitConst::SkySun, key.skySunToward[0], key.skySunToward[1], key.skySunToward[2], key.skySunElevationDeg);
    // A burst's flash at the camera opens the exposure for as long as it lasts
    // (1 without one).
    _combat.exposure = rig.exposure * _combat.flashGain;
    // The film lights' meter (FilmLights.hpp filmLightMeter): read by shoot
    // scripts only, never by the renderer.
    {
        fl::FilmMeter m;
        m.screenPerRig = _combat.exposure * (_camera.frameOn ? std::exp2(_camera.preExposureLog2) : 1.0f);
        m.keyLum = 0.2126f * key.radiance.r + 0.7152f * key.radiance.g + 0.0722f * key.radiance.b;
        const rm::Rgb sky = (rig.skyZenith + rig.skyHorizon + rig.skyHorizonSun + rig.skyGround) * 0.25f;
        m.skyLum = 0.2126f * sky.r + 0.7152f * sky.g + 0.0722f * sky.b;
        m.night = _camera.frameOn ? _camera.nightEffect : in.nightEffect;
        m.frame = GetFrameCounter();
        fl::PublishFilmMeter(m);
    }
    // Lit particles take the rig's light under the camera (ParticleRigLight):
    // the world's sky fill share and exposure, at the frame's pre-exposure.
    if (_camera.frameOn)
    {
        const float shade = _featureGates.computed && _featureGates[rm::Feature::Surfaces].on
                                ? rm::SurfaceShadeFactor(_lighting.surfShade, rig.sunElevationDeg, in.skyThrough)
                                : 1.0f;
        const rm::Rgb irr = rm::ParticleRigIrradiance(rig, key, shade);
        const float k = _combat.exposure * std::exp2(_camera.preExposureLog2);
        _particleRigLight[0] = irr.r * k;
        _particleRigLight[1] = irr.g * k;
        _particleRigLight[2] = irr.b * k;
        _particleRigFrame = GetFrameCounter();
        // POSEIDON_XP_RAIN=world (EngineGL33_XpRain.cpp): the same rig split
        // into the sky (all round a drop) and the key (scattered forward).
        if (rm::RainXpModeFromEnv() == rm::RainXpMode::World)
        {
            const float field = 1.0f - std::min(std::max(rig.cloudCover, 0.0f), 1.0f) *
                                           (1.0f - std::min(std::max(rig.cloudTransmit, 0.0f), 1.0f));
            const rm::Rgb sky =
                (rig.skyZenith + rig.skyHorizon + rig.skyHorizonSun + rig.skyGround) * (0.25f * std::max(shade, 0.0f));
            const rm::Rgb direct = key.radiance * (key.IsMoon() ? 1.0f : field) + rig.moon;
            _xpRain.sky[0] = sky.r;
            _xpRain.sky[1] = sky.g;
            _xpRain.sky[2] = sky.b;
            _xpRain.key[0] = direct.r;
            _xpRain.key[1] = direct.g;
            _xpRain.key[2] = direct.b;
            for (int i = 0; i < 3; ++i)
                _xpRain.toward[i] = key.toward[i];
            _xpRain.rigExposure = _combat.exposure;
            _xpRain.localScale = _lighting.localLights * localGain;
            _xpRain.lightFrame = GetFrameCounter();
        }
        // Experiment xp-particles (lit smoke): the key light's share of that
        // light (ParticleRigIrradiance without the sky's term over with it).
        if (XpParticleFlags() & kXpLitSmoke)
        {
            const rm::Rgb direct = rm::ParticleRigIrradiance(rig, key, 0.0f);
            auto lum = [](const rm::Rgb& c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; };
            const float all = lum(irr);
            _particleKeyFraction = all > 1e-9f ? std::min(std::max(lum(direct) / all, 0.0f), 1.0f) : 0.0f;
            for (int i = 0; i < 3; ++i)
                _particleKeyToward[i] = key.toward[i];
            _particleKeyFrame = GetFrameCounter();
        }
    }
    SetSlot(LitConst::Zenith, rig.skyZenith.r, rig.skyZenith.g, rig.skyZenith.b, _combat.exposure);
    SetSlot(LitConst::Horizon, rig.skyHorizon.r, rig.skyHorizon.g, rig.skyHorizon.b, _lighting.specular);
    // w: tree crowns lit as a canopy (crownCanopy), 1 while its switch and
    // gate are on; 0 leaves shadeRemastered's foliage as it was before.
    const float crownCanopy = _featureGates[rm::Feature::CrownCanopy].on ? 1.0f : 0.0f;
    SetSlot(LitConst::HorizonSun, rig.skyHorizonSun.r, rig.skyHorizonSun.g, rig.skyHorizonSun.b, crownCanopy);

    // Fog toward the sun: the sky dome adds SunSkyColor * cos^6 to SkyColor
    // before modulating the sky texture (TLVertexTable::DoSkyLighting), while
    // the fog colour is the sky texture times SkyColor alone (Scene::
    // MainLightChanged). Recover the sky texture colour from the fog colour and
    // hand the shader the glow it should add toward the sun, capped at the sky
    // texture (the dome's vertex colour saturates at 1).
    {
        const Color sky = sun->SkyColor() * _accomodateEye;
        const Color glow = sun->SunSkyColor() * _accomodateEye;
        float tex[3] = {0.0f, 0.0f, 0.0f};
        const float fog[3] = {_fogColor.R(), _fogColor.G(), _fogColor.B()};
        const float lit[3] = {sky.R(), sky.G(), sky.B()};
        for (int i = 0; i < 3; ++i)
        {
            const float l = lit[i] > 1.0f ? 1.0f : lit[i];
            tex[i] = l > 1e-3f ? fog[i] / l : 0.0f;
            tex[i] = tex[i] > 1.0f ? 1.0f : tex[i];
        }
        const bool on = _worldEffectsOn;
        float toward[3] = {tex[0] * glow.R(), tex[1] * glow.G(), tex[2] * glow.B()};
        const float night = NightFogGlow(toward, tex);
        SetSlot(LitConst::FogSun, toward[0], toward[1], toward[2], on ? 1.0f : 0.0f);
        SetSlot(LitConst::FogCap, tex[0], tex[1], tex[2], night);
    }
    SetSlot(LitConst::Ground, rig.skyGround.r, rig.skyGround.g, rig.skyGround.b, _lighting.localLights * localGain);
    SetSlot(LitConst::MoonDir, toMoon.X(), toMoon.Y(), toMoon.Z(), 0.0f);
    SetSlot(LitConst::Moon, rig.moon.r, rig.moon.g, rig.moon.b, 0.0f);
    const Vector3 cam = camera ? camera->Position() : VZero;
    SetSlot(LitConst::CamPos, cam.X(), cam.Y(), cam.Z(), 0.0f);

    // Terrain horizon: the two stored azimuths around the sun and the blend.
    const bool terrain = _worldEffectsOn && _terrainHorizonTex && _terrainMap && _terrainMap->Valid() &&
                         (_lighting.terrainShadows > 0.0f || _lighting.terrainOcclusion > 0.0f);
    if (terrain)
    {
        // The hills shadow the key light (the moon under the moon key).
        float azimuth = std::atan2(key.toward[0], key.toward[2]) / (2.0f * 3.14159265f);
        if (azimuth < 0.0f)
            azimuth += 1.0f;
        const float f = azimuth * static_cast<float>(rm::TerrainHorizonMap::kDirections);
        const int i0 = static_cast<int>(f) % rm::TerrainHorizonMap::kDirections;
        const int i1 = (i0 + 1) % rm::TerrainHorizonMap::kDirections;
        const float w = f - std::floor(f);
        SetSlot(LitConst::Terrain, 1.0f, 1.0f / _terrainMap->cellSize, 1.0f / static_cast<float>(_terrainMap->size),
                _lighting.terrainOcclusion);
        SetSlot(LitConst::TerrainSel0, i0 % 4 == 0, i0 % 4 == 1, i0 % 4 == 2, i0 % 4 == 3);
        SetSlot(LitConst::TerrainSel1, i1 % 4 == 0, i1 % 4 == 1, i1 % 4 == 2, i1 % 4 == 3);
        SetSlot(LitConst::TerrainSun, static_cast<float>(i0 / 4), static_cast<float>(i1 / 4), w, kTerrainPenumbraDeg);
        SetSlot(LitConst::TerrainLift, 3.0f, 30.0f, _lighting.terrainShadows, 0.0f);
    }
    else
    {
        SetSlot(LitConst::Terrain, 0.0f, 1.0f, 1.0f, 0.0f);
    }

    // Cloud field drifting with the wind.
    const float now = Glob.time.toFloat();
    if (s_cloudDriftTime >= 0.0f && !s_cloudDriftPinned)
    {
        float dt = now - s_cloudDriftTime;
        dt = dt < 0.0f ? 0.0f : (dt > 0.5f ? 0.5f : dt); // pauses and time skips do not jump the field
        Vector3 wind = land ? land->GetWind() : VZero;
        // Clouds move faster than the ground wind; keep a gentle drift in a calm.
        float wx = wind.X() * 4.0f, wz = wind.Z() * 4.0f;
        if (wx * wx + wz * wz < 9.0f)
        {
            wx += 2.4f;
            wz += 1.1f;
        }
        s_cloudDrift[0] -= wx * dt;
        s_cloudDrift[1] -= wz * dt;
    }
    s_cloudDriftTime = now;
    const bool clouds = _worldEffectsOn && rig.cloudCover > 0.0f;
    SetSlot(LitConst::Cloud, rig.cloudCover, rig.cloudTransmit, kCloudScale, clouds ? 1.0f : 0.0f);
    SetSlot(LitConst::CloudOffset, s_cloudDrift[0], s_cloudDrift[1], kCloudDeckAltitude, kCloudEdge);

    // The shadow map was rendered from where the camera was then.
    SetSlot(LitConst::ShadowDelta, cam.X() - _shadowCamPos[0], cam.Y() - _shadowCamPos[1], cam.Z() - _shadowCamPos[2],
            kShadowFilterTexels * _lighting.shadowSoftness);
    // Sun shadows: the soft filter with its per-frame turn under TAA, and
    // the leaves' lift toward the sun; zero while their gates are off.
    rm::SunShadowConstants sunShadows =
        rm::ComputeSunShadowConstants(_lighting, _featureGates, TaaWantedThisFrame(), _taa.sequence);
    // XP-shadows: the soft filter's taps per TAA frame (0 = the stock 4).
    if (_shadowTuning.taaTaps > 0 && sunShadows.taa[2] > 0.0f)
        sunShadows.taa[2] = static_cast<float>(_shadowTuning.taaTaps);
    SetSlot(LitConst::Taa, sunShadows.taa[0], sunShadows.taa[1], sunShadows.taa[2], sunShadows.taa[3]);
    SetSlot(LitConst::Pcss, sunShadows.pcss[0], sunShadows.pcss[1], sunShadows.pcss[2], sunShadows.pcss[3]);
    // Debug views of the forward shaders: 1 to 3 and the albedo (7, drawn as 4)
    // by rm::ShaderDebugView (shadeRemastered), the lights per tile (6) and the
    // combat shadow mask (11, CombatLights.hpp kDebugViewCombatMask); 4, 5 and
    // 8 to 10 are the post pass's.
    const int dv = _lighting.debugView;
    const float debug = dv == fl::kDebugViewLightTiles || dv == fl::kDebugViewCombatMask ? static_cast<float>(dv)
                                                                                         : rm::ShaderDebugView(dv);
    SetSlot(LitConst::Flags, _litOpaque ? 1.0f : (_litAdditive ? -1.0f : 0.0f), _worldEffectsOn ? 1.0f : 0.0f, debug,
            _lighting.saturation);
    // The sky table: the camera basis, the dome and fog blends, the clouds' light.
    UploadLitSky(toSun, in.skyThrough);
    // The sky's own clouds: lit clouds, the dome's turn, the sky-matched shadows.
    UploadLitClouds(in.skyThrough, clouds);
    // Terrain detail: zero while the switch or its gate is off, which
    // leaves the terrain main the stock one. w (land or sea) is the draw's,
    // set by SetLitTerrainDraw.
    const std::array<float, 3> detail =
        rm::terrain_detail::FrameConstants(_lighting, _featureGates[rm::Feature::TerrainDetail].on);
    SetSlot(LitConst::Detail, detail[0], detail[1], detail[2], s_lit[LitConst::Detail * 4 + 3]);
    // Long tree shadows: the sun-visibility map, rebuilt when the sun or
    // the camera moved enough; zero while the switch or its gate is off.
    UploadLitCanopy(toSun, _featureGates.inputs.sunElevationDeg, _featureGates.inputs.skyThrough);
    // The air pass: this frame's medium, and the classic fog's edge
    // (litHaze.x) while the haze replaces the fog before it.
    _lightRigExposure = rig.exposure;
    UpdateAirMedium();
    // The volumetric fog: the frame's medium; while the fog volume
    // is applied it sets the classic fog's edge in place of the air pass's haze (whose
    // gates are off then).
    UpdateFogMedium();
    // The night: the physical lamps and low beams, while their gate is on
    // and the tiled list lighting the pass; zero otherwise, which leaves the
    // classic model for every light. w: the moon key's share.
    const rm::NightConstants night =
        rm::ComputeNightConstants(_lighting, _featureGates, _lightTilesActive, key.moonShare);
    SetSlot(LitConst::Night, night.night[0], night.night[1], night.night[2], night.night[3]);
    _nightLightsActive = night.night[0] > 0.5f;
    // Lamp shadows (litXpNight; zero while the option is off, which leaves
    // every fragment as before): y the light bounce's gain; z 1 while this
    // frame's mask traces street lamps.
    {
        const float lamps = _xpNight.lampMask && _nightLightsActive ? 1.0f : 0.0f;
        SetSlot(LitConst::XpNight, 0.0f, _xpNight.bounceGain, lamps, 0.0f);
    }
    // Wet weather: the frame's wetness and its flags; zero while the gate
    // is off, which leaves every fragment as before.
    UploadLitWeather();
    // Shore water: the shore (shallow water, surf, wet sand); zero while it
    // is off, which leaves every fragment as before.
    UploadLitSeaShore();
    // Surfaces and ambient light (the surfaces switch): the sky light's
    // spherical harmonics, the canopy's sky occlusion and the specular; zero
    // while the switch or its gate is off.
    UploadLitSurface(rig, in.skyThrough);
    // The fire spread's scorched ground (POSEIDON_XP_FIRESPREAD): zero while
    // it is off or nothing has burnt, which leaves every fragment as before;
    // while it is bound the object draws carry their char class too
    // (ApplySurfaceClass).
    _burnDraws = UploadLitBurn(_featureGates.inputs.sunElevationDeg);
    // The fire spread's plume shadow on the sun: zero while there is none.
    UploadLitPlume();
    FlushLitConstants();
    BindLightingTextures();
}

void EngineGL33::EnsureSurfaceTable()
{
    if (_surfaceTableGen != 0)
        return;
    // The stock rules, then the config's CfgSurfaceMaterials (a mod's classes
    // go first; one named like a stock rule replaces it):
    //   class CfgSurfaceMaterials { class MyGlass { surface = "glass";
    //       any[] = {"_glass"}; none[] = {}; kinds[] = {"vehicle"}; }; };
    _surfaceTable = rm::DefaultSurfaceTable();
    std::vector<rm::SurfaceRule> rules;
    auto strings = [](const ParamEntry& cls, const char* name)
    {
        std::vector<std::string> out;
        const ParamEntry* arr = cls.FindEntry(name);
        if (arr && arr->IsArray())
        {
            for (int i = 0; i < arr->GetSize(); i++)
                out.emplace_back(static_cast<const char*>(static_cast<RStringB>((*arr)[i])));
        }
        return out;
    };
    if (const ParamEntry* cfg = Pars.FindEntry("CfgSurfaceMaterials"))
    {
        for (int i = 0; i < cfg->GetEntryCount(); i++)
        {
            const ParamEntry& cls = cfg->GetEntry(i);
            if (!cls.IsClass())
                continue;
            const ParamEntry* surface = cls.FindEntry("surface");
            const std::string name = static_cast<const char*>(cls.GetName());
            const std::string surfaceName =
                surface && surface->IsTextValue() ? static_cast<const char*>(static_cast<RStringB>(*surface)) : "";
            rm::SurfaceRule rule;
            std::string why;
            if (rm::MakeSurfaceRule(name, surfaceName, strings(cls, "any"), strings(cls, "none"), strings(cls, "kinds"),
                                    rule, &why))
                rules.push_back(rule);
            else
                LOG_WARN(Graphics, "CfgSurfaceMaterials >> {}: {}; ignored", name, why);
        }
    }
    rm::MergeSurfaceRules(_surfaceTable, rules);
    _surfaceTableGen = 1;
    LOG_INFO(Graphics, "GL33 surface table: {} surface rules, {} from CfgSurfaceMaterials", _surfaceTable.rules.size(),
             rules.size());
}

void EngineGL33::UploadLitWeather()
{
    const bool gatesNow = _featureGates.computed && _featureGates.frame == GetFrameCounter();
    _wetShading = gatesNow && _featureGates[rm::Feature::WetWeather].on;
    Landscape* land = GScene ? GScene->GetLandscape() : nullptr;
    if (_wetShading)
    {
        EnsureSurfaceTable();
        const float rain = land ? land->GetRainDensity() : 0.0f;
        SetSlot(LitConst::Weather, _wetFrame.surface, rain, _wetFrame.puddles, std::fmod(Glob.time.toFloat(), 4096.0f));
    }
    else
    {
        SetSlot(LitConst::Weather, 0.0f, 0.0f, 0.0f, 0.0f);
    }
    // The frame's flags in the per-draw slot (SetLitSurface keeps them): the
    // lamp streaks, and whether the reflections' pass reflects the wet ground
    // (then the forward pass leaves the ground's sky reflection to it).
    float* m = s_lit + LitConst::MatClass * 4;
    m[2] = _wetShading && _featureGates[rm::Feature::LampStreaks].on ? 1.0f : 0.0f;
    m[3] = _wetShading && _featureGates[rm::Feature::Ssr].on ? 1.0f : 0.0f;
}

void EngineGL33::SetLitSurface(TextureGL33* tex, const Poseidon::render::RenderPassDescriptor& d)
{
    // Per draw, but only while the wet weather shades the pass; the class
    // changes between a shape's sections and objects, and only a change
    // uploads the slot.
    if (!_lightingActive || !_wetShading)
        return;
    const bool onSurface = d.surface == Poseidon::render::SurfaceMode::OnSurface;
    const rm::SurfaceClass cls = tex ? tex->SurfaceClassFor(_surfaceTable, _surfaceTableGen, d.objectKind, onSurface)
                                     : rm::KindDefaultClass(d.objectKind, onSurface);
    float* m = s_lit + LitConst::MatClass * 4;
    const float x = static_cast<float>(cls);
    const float y = static_cast<float>(d.objectKind) + (onSurface ? 8.0f : 0.0f);
    if (m[0] == x && m[1] == y)
        return;
    m[0] = x;
    m[1] = y;
    UploadLitSlots(LitConst::MatClass, 1);
}

bool EngineGL33::RemasterMoonKey() const
{
    // The frame's gate, so every caller of a frame agrees (the scene's shadow
    // pass asks after the passes that uploaded the key).
    return _lightingActive && _featureGates.computed && _featureGates.frame == GetFrameCounter() &&
           rm::MoonKeyShare(_featureGates) > 0.0f;
}

bool EngineGL33::ParticleRigLight(float linear[3]) const
{
    const bool on = _camera.frameOn && _camera.frame == GetFrameCounter() && _particleRigFrame == GetFrameCounter();
    for (int i = 0; i < 3; ++i)
        linear[i] = on ? _particleRigLight[i] : 0.0f;
    return on;
}

bool EngineGL33::ParticleNightLight(Vector3Par pos, float linear[3]) const
{
    linear[0] = linear[1] = linear[2] = 0.0f;
    if (!_nightLightsActive || _lightTiles.frame != GetFrameCounter())
        return false;
    // The tiled list's lights are camera-relative to the frame's camera, as
    // the particle is drawn from (the same world pass).
    const float* camPos = _frameState.cameraPos;
    const float p[3] = {pos.X() - camPos[0], pos.Y() - camPos[1], pos.Z() - camPos[2]};
    fl::PhysicalLightParams params;
    const rm::NightConstants night = rm::ComputeNightConstants(_lighting, _featureGates, true);
    params.lampPerStart = night.night[1];
    params.spotPeak = night.night[2];
    fl::ParticleLight(_lightTiles.lights, p, params, linear);
    return true;
}

void EngineGL33::SetLitSlot(int slot, float x, float y, float z, float w)
{
    SetSlot(slot, x, y, z, w);
}

void EngineGL33::SetLitSkyMode(int mode)
{
    // Twice a frame at most (the sky pass opening and closing): the whole
    // block through the one flush, so any record of what the buffer holds
    // stays true.
    s_lit[LitConst::SkyFwd * 4 + 3] = static_cast<float>(mode);
    FlushLitConstants();
}

int EngineGL33::LitSkyMode() const
{
    return static_cast<int>(s_lit[LitConst::SkyFwd * 4 + 3]);
}

void EngineGL33::SetLitTerrainDraw(bool land)
{
    // Per draw, but it changes only between the land and the sea (both drawn
    // by PSDetail), a few times a frame: upload the one slot when it does.
    if (!_lightingActive)
        return;
    float& w = s_lit[LitConst::Detail * 4 + 3];
    const float value = land ? 1.0f : 0.0f;
    if (w == value)
        return;
    w = value;
    UploadLitSlots(LitConst::Detail, 1);
}

void EngineGL33::PinCloudDrift(bool pinned, float x, float z)
{
    s_cloudDriftPinned = pinned;
    PinSkyShadowAnchor(pinned);
    if (pinned)
    {
        s_cloudDrift[0] = x;
        s_cloudDrift[1] = z;
    }
}

bool EngineGL33::GetCloudDrift(float& x, float& z) const
{
    x = s_cloudDrift[0];
    z = s_cloudDrift[1];
    return true;
}

void EngineGL33::UploadLitShadowDelta()
{
    if (!_remasterPrograms || !GScene || !GScene->GetCamera())
        return;
    const Vector3 cam = GScene->GetCamera()->Position();
    SetSlot(LitConst::ShadowDelta, cam.X() - _shadowCamPos[0], cam.Y() - _shadowCamPos[1], cam.Z() - _shadowCamPos[2],
            kShadowFilterTexels * _lighting.shadowSoftness);
    FlushLitConstants();
}

void EngineGL33::UploadLitMaterial(const Poseidon::TLMaterial& mat)
{
    if (!_lightingActive)
        return;
    SetSlot(LitConst::MatDiffuse, mat.diffuse.R(), mat.diffuse.G(), mat.diffuse.B(), 1.0f);
    SetSlot(LitConst::MatAmbient, mat.ambient.R(), mat.ambient.G(), mat.ambient.B(), 0.0f);
    SetSlot(LitConst::MatForced, mat.forcedDiffuse.R(), mat.forcedDiffuse.G(), mat.forcedDiffuse.B(), 0.0f);
    SetSlot(LitConst::MatEmissive, mat.emmisive.R(), mat.emmisive.G(), mat.emmisive.B(), 0.0f);
    SetSlot(LitConst::MatSpecular, mat.specular.R(), mat.specular.G(), mat.specular.B(),
            mat.specularPower > 0 ? static_cast<float>(mat.specularPower) : 0.0f);
    s_lit[LitConst::SunDir * 4 + 3] = _sunEnabled ? 1.0f : 0.0f;
    // The flush happens in UploadLitLights, which DoSetMaterial always calls next.
}

void EngineGL33::UploadLitLights(const LightList& lights, float nightEffect)
{
    if (!_lightingActive)
        return;
    if (_lightTilesActive)
    {
        // The frame's tiled list lights every fragment of the pass; the draw
        // adds only the factor this path scales its lights by (the night
        // effect, 1 for a material without sun, nothing by day).
        SetSlot(LitConst::LightCount, 0.0f, static_cast<float>(fl::kTileSize), nightEffect > 0.0f ? nightEffect : 0.0f,
                0.0f);
        FlushLitConstants();
        return;
    }
    // Same selection as the classic UploadVSLights, but the colours are the raw
    // light colours (the shader multiplies by the material) and positions are
    // camera-relative like vWorldRel.
    const float* camPos = _frameState.cameraPos;
    int n = 0;
    if (nightEffect > 0.0f)
    {
        for (int i = 0; i < lights.Size() && n < LitConst::MaxLights; i++)
        {
            Light* light = lights[i];
            if (!light)
                continue;
            LightDescription desc;
            light->GetDescription(desc);
            const bool isSpot = desc.type == LTSpotLight;
            if (desc.type != LTPoint && !isSpot)
                continue;
            SetSlot(LitConst::LightPos + n, desc.pos.X() - camPos[0], desc.pos.Y() - camPos[1],
                    desc.pos.Z() - camPos[2], desc.startAtten);
            Vector3 beam = desc.dir;
            beam.Normalize();
            SetSlot(LitConst::LightDir + n, beam.X(), beam.Y(), beam.Z(), 0.0f);
            const Color dif = desc.diffuse * nightEffect;
            const Color am = desc.ambient * nightEffect;
            SetSlot(LitConst::LightColor + n, dif.R(), dif.G(), dif.B(), isSpot ? 1.0f : 0.0f);
            SetSlot(LitConst::LightAmb + n, am.R(), am.G(), am.B(), 0.0f);
            n++;
        }
    }
    SetSlot(LitConst::LightCount, static_cast<float>(n), 0.0f, 0.0f, 0.0f);
    FlushLitConstants();
}
