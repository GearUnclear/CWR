#pragma once

// A burning house read as burning inside (the inside task, 2026-11-22). The
// owner, on the window flames placed on the wall line (merge 22): "the inside
// maybe needs to burn too to sell the effect", and "a house burning like that
// is totally smoked out". A real house fire seen from outside (the Fable
// consultant's answer, squad-1122\inside\consult.txt): a room growing shows a
// low orange patch behind smoke-stained glass while its hot smoke layer comes
// down; just before flashover the whole opening is black-brown smoke with a
// dull rolling glow; at flashover the lower third of the opening is the
// clearest, brightest view into a flame-filled room and the upper two thirds
// stream flame and black smoke out, the flames curling up the wall; once the
// roof is open the openings draw air in (no flames out, ground floor flames
// over their full height, the upper floor's sky); in the shell only the
// rubble glows, low in the ground floor's openings.
//
// What here is pure (no engine state; the unit tests pin it):
// - the openings of a house shape: its window faces (glass, frames, shutters
//   by their texture's name) and the windows painted on its walls' textures
//   (dark panes found in the texture, carried onto the wall by its faces'
//   texture coordinates), on its walls' plan, merged into one rectangle an
//   opening (FindOpenings);
// - its rooms: a grid of its plan by floor, an opening's room by where it
//   stands (RoomGridOf, RoomOf);
// - the packing of a room's state and an opening into the plant table's
//   floats the shader reads (PackRoom, PackOpening; EngineGL33's
//   burnInterior mirrors them).
// The rooms' state over time (RoomFireAt: the building timeline's) is
// FireSpreadWorld.hpp's; the compartment model (physics step 10) will drive
// the same RoomFire per room in its place, and the look follows unchanged.
//
// Nothing here runs while the fire spread is off.

#include <cstdint>
#include <vector>

namespace Poseidon::firespread
{

// ---- The painted windows of a wall texture ----
// A rectangle of a texture (0..1, v down the image as it is stored).
struct UvRect
{
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
};
// Its panes: texels darker than kPaneDarkShare of the image's median
// luminance (at most kPaneDarkMax of white) and not reddish (blue at least
// the red less kPaneRedSlack: brick, doors and shutters are reddish brown), or
// blue-grey glass up to kPaneBlueShare of the median (blue over red by
// kPaneBlueOver); a texel belongs to a window where at least kPaneDensity of
// the box kPaneBoxDiv-th of the image wide round it is pane (a mortar line or
// a speck never is, mullions are bridged). Each such region within
// kPaneMinShare..kPaneMaxShare of the image, filled kPaneFill and at least
// kPaneDensity pane, is a pane group; groups within kPaneGapDiv-th of the
// image are one window. Tuned on the stock facades (cihldum, deutsche,
// dum2_s, dum3_f, dum3_s); a mod's may find none (its house keeps the stock
// window layout).
constexpr float kPaneDarkShare = 0.7f, kPaneDarkMax = 90.0f / 255.0f, kPaneRedSlack = 6.0f / 255.0f;
constexpr float kPaneBlueShare = 0.95f, kPaneBlueOver = 12.0f / 255.0f;
constexpr int kPaneBoxDiv = 64, kPaneGapDiv = 40;
constexpr float kPaneDensity = 0.5f, kPaneFill = 0.6f;
constexpr float kPaneMinShareU = 0.02f, kPaneMinShareV = 0.03f, kPaneMaxShareU = 0.3f, kPaneMaxShareV = 0.4f;
// rgba: w x h texels, 4 bytes each, rows from the image's top.
std::vector<UvRect> PaneRectsInImage(const std::uint8_t* rgba, int w, int h);

// ---- A house shape's openings ----
// One upright face of a house's visual level (model space, y up): its corners
// and their texture coordinates, its normal, whether its texture is a
// window's own (glass, frames, shutters: OpeningGlassName), and its texture's
// painted windows (nullptr: none).
struct OpeningFace
{
    float p[4][3] = {};
    float uv[4][2] = {};
    int n = 3;
    float nrm[3] = {0.0f, 0.0f, 1.0f};
    bool glass = false;
    const std::vector<UvRect>* panes = nullptr;
};
// A window's own texture by its file name (lower case): glass, a frame, a
// shutter; doors and gates are not windows.
bool OpeningGlassName(const char* tex);
enum class OpeningKind : std::uint8_t
{
    Glass = 0,   // its own faces (glass, frames, shutters): an opening in the wall
    Painted = 1, // painted on the wall's texture: the wall stands behind it
};
// An opening on a wall of the walls' plan (model space): side 0 the wall
// facing +z, 1 -z, 2 +x, 3 -x (FireShell.hpp WindowOnWall's), along the wall
// a0..a1 (model x on sides 0 and 1, z on 2 and 3), y0..y1 (model y).
struct OpeningRect
{
    int side = 0;
    float a0 = 0.0f, a1 = 0.0f, y0 = 0.0f, y1 = 0.0f;
    OpeningKind kind = OpeningKind::Glass;
};
// A face this near a wall's plane (m) lies on that wall; openings this near
// each other along a wall (m) and overlapping half their height are one; an
// opening kOpeningMinW..kOpeningMaxW wide and kOpeningMinH..kOpeningMaxH tall
// (m) is a window; a painted one whose foot is under kOpeningSillMinM over
// the house's foot is a door (not taken), and so is one on a wall that has
// window faces of its own. At most kOpeningsMax, the ones of the longer walls
// first.
constexpr float kOpeningWallM = 0.6f, kOpeningMergeM = 0.2f;
constexpr float kOpeningMinW = 0.35f, kOpeningMaxW = 2.6f, kOpeningMinH = 0.45f, kOpeningMaxH = 2.8f;
constexpr float kOpeningSillMinM = 0.35f;
constexpr int kOpeningsMax = 21;
// wallBox: the walls' plan (model x0, x1, z0, z1); footY the model's foot.
// Sorted by side, then along it.
std::vector<OpeningRect> FindOpenings(const std::vector<OpeningFace>& faces, const float wallBox[4], float footY);

// ---- Its rooms ----
// Its plan cut into rooms: nx along its x axis (a room about every
// kRoomSpanM, at most 3), nz across (2 past kRoomDeepM), on one or two
// floors (the upper from floorM over its ground), at most kRoomsMax.
constexpr float kRoomSpanM = 4.5f, kRoomDeepM = 7.5f;
constexpr int kRoomsMax = 8;
struct RoomGrid
{
    int nx = 1, nz = 1, floors = 1;
    float floorM = 0.0f;
};
// wallsX, wallsZ: its walls' plan's length and depth (m); wallM its wall tops
// over its ground (m); two floors where its walls stand over upperFromM.
RoomGrid RoomGridOf(float wallsX, float wallsZ, float wallM, float upperFromM);
// The room at (u, w) of its plan (-0.5..0.5 of its length and depth from its
// middle), yAbove its ground (m).
int RoomOf(const RoomGrid& g, float u, float w, float yAbove);

// ---- A room's fire (what the look reads; the compartment model's later) ----
// fire: how hard it burns (0 none; up to about 0.3 a growing fire in a corner;
// 1 flashed over, fully developed). layer: how far its hot smoke layer has come
// down an opening (0 none: clear, or the roof open and the opening drawing
// air in; 1 to the sill: the opening all smoke; 0.65 a flashed-over room's,
// its neutral plane at 35% of the opening).
struct RoomFire
{
    float fire = 0.0f, layer = 0.0f;
};

// ---- What the shader reads (the plant table; burnInterior) ----
// A room's state now (a) and kBuildingLookSec on (b): 6 bits each value.
float PackRoom(const RoomFire& a, const RoomFire& b);
void UnpackRoom(float f, RoomFire& a, RoomFire& b);
// An opening in the building's own frame (m from its origin along its axes;
// y over its ground): its middle along its wall (a float of its own) and the
// rest packed: side (2 bits), kind (1), room (3), its half width (5 bits of
// 5 cm), its foot (7 bits of 10 cm) and its height (6 bits of 5 cm).
void PackOpening(int side, float aMid, float halfW, float y0, float height, OpeningKind kind, int room, float out[2]);
struct OpeningPacked
{
    int side = 0, room = 0;
    OpeningKind kind = OpeningKind::Glass;
    float aMid = 0.0f, halfW = 0.0f, y0 = 0.0f, height = 0.0f;
};
OpeningPacked UnpackOpening(const float in[2]);

} // namespace Poseidon::firespread
