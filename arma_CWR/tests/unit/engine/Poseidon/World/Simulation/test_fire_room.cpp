// A burning house read as burning inside (the inside task, 2026-11-22): the
// painted windows of a wall texture, a house shape's openings, its rooms, the
// rooms' fire over the building timeline, and what the shader reads.
#include <Poseidon/World/Simulation/FireRoom.hpp>
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
// A w x h image filled with one colour.
std::vector<std::uint8_t> Image(int w, int h, int r, int g, int b)
{
    std::vector<std::uint8_t> im(static_cast<std::size_t>(w) * h * 4);
    for (std::size_t i = 0; i < im.size(); i += 4)
    {
        im[i] = static_cast<std::uint8_t>(r);
        im[i + 1] = static_cast<std::uint8_t>(g);
        im[i + 2] = static_cast<std::uint8_t>(b);
        im[i + 3] = 255;
    }
    return im;
}
void Fill(std::vector<std::uint8_t>& im, int w, int x0, int y0, int x1, int y1, int r, int g, int b)
{
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
        {
            const std::size_t i = (static_cast<std::size_t>(y) * w + x) * 4;
            im[i] = static_cast<std::uint8_t>(r);
            im[i + 1] = static_cast<std::uint8_t>(g);
            im[i + 2] = static_cast<std::uint8_t>(b);
        }
}
// A window painted at (x0, y0)..(x1, y1): dark panes split by a white cross.
void Window(std::vector<std::uint8_t>& im, int w, int x0, int y0, int x1, int y1)
{
    Fill(im, w, x0, y0, x1, y1, 30, 32, 36);
    const int mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
    Fill(im, w, mx, y0, mx + 1, y1, 230, 230, 225);
    Fill(im, w, x0, my, x1, my + 1, 230, 230, 225);
}
// An upright quad on the plane z = zc facing +z, x0..x1 by y0..y1, its
// texture u over x (u0..u1) and v down y (v at y1 is v0).
OpeningFace WallQuad(float x0, float x1, float y0, float y1, float zc, float u0, float u1, float v0, float v1)
{
    OpeningFace f;
    f.n = 4;
    const float px[4] = {x0, x1, x1, x0}, py[4] = {y1, y1, y0, y0};
    const float pu[4] = {u0, u1, u1, u0}, pv[4] = {v0, v0, v1, v1};
    for (int k = 0; k < 4; ++k)
    {
        f.p[k][0] = px[k];
        f.p[k][1] = py[k];
        f.p[k][2] = zc;
        f.uv[k][0] = pu[k];
        f.uv[k][1] = pv[k];
    }
    f.nrm[0] = 0.0f;
    f.nrm[1] = 0.0f;
    f.nrm[2] = 1.0f;
    return f;
}
BuildingTimeline House()
{
    float u[kBuildingTimelineDraws];
    for (float& x : u)
        x = 0.5f;
    return BuildingTimelineOf(BuildingKind::StoneHouse, false, u);
}
} // namespace

TEST_CASE("Room: the painted windows of a stucco facade are found, a plain wall has none", "[firespread]")
{
    const int w = 256, h = 256;
    auto im = Image(w, h, 200, 190, 170);
    Window(im, w, 30, 60, 60, 110);
    Window(im, w, 110, 60, 140, 110);
    Window(im, w, 190, 60, 220, 110);
    const std::vector<UvRect> r = PaneRectsInImage(im.data(), w, h);
    REQUIRE(r.size() == 3);
    for (const UvRect& q : r)
    {
        CHECK(q.v0 == Catch::Approx(60.0f / h).margin(0.03));
        CHECK(q.v1 == Catch::Approx(110.0f / h).margin(0.03));
        CHECK(q.u1 - q.u0 == Catch::Approx(30.0f / w).margin(0.03));
    }
    // reddish brown brick with dark mortar lines: no window
    auto brick = Image(w, h, 110, 70, 55);
    for (int y = 0; y < h; y += 6)
        Fill(brick, w, 0, y, w, y + 1, 40, 38, 36);
    for (int y = 0; y < h; y += 6)
        for (int x = (y / 6) % 2 ? 0 : 7; x < w; x += 14)
            Fill(brick, w, x, y, x + 1, std::min(y + 6, h), 40, 38, 36);
    CHECK(PaneRectsInImage(brick.data(), w, h).empty());
    // a dark brown door (reddish) is not a window
    auto door = Image(w, h, 200, 190, 170);
    Fill(door, w, 100, 120, 140, 256, 60, 40, 30);
    CHECK(PaneRectsInImage(door.data(), w, h).empty());
}

TEST_CASE("Room: a house's openings from its window faces and its painted walls", "[firespread]")
{
    const float box[4] = {-4.0f, 4.0f, -3.0f, 3.0f};
    std::vector<OpeningFace> faces;
    // a glass pane and its frame on the +z wall (one opening), a frame piece on the -x wall
    OpeningFace glass = WallQuad(-1.5f, -0.5f, 1.0f, 2.1f, 2.9f, 0, 1, 0, 1);
    glass.glass = true;
    faces.push_back(glass);
    OpeningFace frame = WallQuad(-1.6f, -1.45f, 0.95f, 2.15f, 2.95f, 0, 1, 0, 1);
    frame.glass = true;
    faces.push_back(frame);
    // a painted window on the -z wall: the wall's face (8 m by 3 m) carries the
    // texture once, a pane rectangle at u 0.6..0.7, v 0.2..0.55 (v down)
    std::vector<UvRect> panes = {{0.6f, 0.2f, 0.7f, 0.55f}};
    OpeningFace wall = WallQuad(-4.0f, 4.0f, 0.0f, 3.0f, -3.0f, 0.0f, 1.0f, 0.0f, 1.0f);
    wall.nrm[2] = -1.0f;
    wall.panes = &panes;
    faces.push_back(wall);
    // a painted door down to the foot is not taken
    std::vector<UvRect> doorPane = {{0.1f, 0.5f, 0.2f, 1.0f}};
    OpeningFace wall2 = WallQuad(-4.0f, 4.0f, 0.0f, 3.0f, -3.0f, 0.0f, 1.0f, 0.0f, 1.0f);
    wall2.nrm[2] = -1.0f;
    wall2.panes = &doorPane;
    faces.push_back(wall2);
    const std::vector<OpeningRect> o = FindOpenings(faces, box, 0.0f);
    REQUIRE(o.size() == 2);
    CHECK(o[0].side == 0);
    CHECK(o[0].kind == OpeningKind::Glass);
    CHECK(o[0].a0 == Catch::Approx(-1.6f));
    CHECK(o[0].a1 == Catch::Approx(-0.5f));
    CHECK(o[0].y0 == Catch::Approx(0.95f));
    CHECK(o[1].side == 1);
    CHECK(o[1].kind == OpeningKind::Painted);
    CHECK(o[1].a0 == Catch::Approx(-4.0f + 0.6f * 8.0f).margin(1e-3));
    CHECK(o[1].a1 == Catch::Approx(-4.0f + 0.7f * 8.0f).margin(1e-3));
    CHECK(o[1].y1 == Catch::Approx(3.0f - 0.2f * 3.0f).margin(1e-3));
    CHECK(o[1].y0 == Catch::Approx(3.0f - 0.55f * 3.0f).margin(1e-3));
    // a painted window where the wall has a hole for a real one: no face holds its middle
    OpeningFace left = WallQuad(-4.0f, 0.5f, 0.0f, 3.0f, -3.0f, 0.0f, 0.5625f, 0.0f, 1.0f);
    left.nrm[2] = -1.0f;
    left.panes = &panes;
    CHECK(FindOpenings({left}, box, 0.0f).empty());
    // a wall with window faces of its own takes no painted window
    OpeningFace front = WallQuad(-4.0f, 4.0f, 0.0f, 3.0f, 3.0f, 0.0f, 1.0f, 0.0f, 1.0f);
    front.panes = &panes;
    CHECK(FindOpenings({glass, front}, box, 0.0f).size() == 1);
    CHECK(FindOpenings({front}, box, 0.0f).size() == 1);
    // a face off the walls' plan is not on a wall
    OpeningFace inner = glass;
    for (auto& c : inner.p)
        c[2] = 1.0f;
    CHECK(FindOpenings({inner}, box, 0.0f).empty());
}

TEST_CASE("Room: the rooms of a plan and an opening's room", "[firespread]")
{
    const RoomGrid small = RoomGridOf(7.0f, 5.0f, 3.0f, 5.0f);
    CHECK(small.nx == 2);
    CHECK(small.nz == 1);
    CHECK(small.floors == 1);
    const RoomGrid big = RoomGridOf(12.0f, 9.0f, 6.0f, 5.0f);
    CHECK(big.floors == 2);
    CHECK(big.nx * big.nz * big.floors <= kRoomsMax);
    CHECK(big.floorM == Catch::Approx(3.0f));
    CHECK(RoomOf(small, -0.4f, 0.0f, 1.0f) == 0);
    CHECK(RoomOf(small, 0.4f, 0.0f, 1.0f) == 1);
    const int up = RoomOf(big, -0.4f, -0.4f, 4.0f);
    CHECK(up >= big.nx * big.nz);
    CHECK(up < kRoomsMax);
}

TEST_CASE("Room: a room's state and an opening pack into the shader's floats", "[firespread]")
{
    RoomFire a{0.31f, 0.65f}, b{1.0f, 0.0f}, ua, ub;
    const float f = PackRoom(a, b);
    CHECK(f < 16777216.0f); // exact in a float
    UnpackRoom(f, ua, ub);
    CHECK(ua.fire == Catch::Approx(a.fire).margin(1.0 / 63.0));
    CHECK(ua.layer == Catch::Approx(a.layer).margin(1.0 / 63.0));
    CHECK(ub.fire == Catch::Approx(1.0f));
    CHECK(ub.layer == Catch::Approx(0.0f));
    float o[2];
    PackOpening(3, -2.37f, 0.55f, 4.0f, 1.1f, OpeningKind::Painted, 5, o);
    CHECK(o[1] < 16777216.0f);
    const OpeningPacked u = UnpackOpening(o);
    CHECK(u.side == 3);
    CHECK(u.room == 5);
    CHECK(u.kind == OpeningKind::Painted);
    CHECK(u.aMid == Catch::Approx(-2.37f));
    CHECK(u.halfW == Catch::Approx(0.55f).margin(0.026));
    CHECK(u.y0 == Catch::Approx(4.0f).margin(0.051));
    CHECK(u.height == Catch::Approx(1.1f).margin(0.026));
}

TEST_CASE("Room: a room grows under its smoke, flashes over and opens with the roof", "[firespread]")
{
    const BuildingTimeline tl = House();
    const float s = tl.flashSec; // the first room's moment (share 0)
    // growing: a small fire, its smoke layer coming down to the sill before flashover
    const RoomFire early = RoomFireAt(tl, 0.0f, true, false, 0.2f * s);
    const RoomFire late = RoomFireAt(tl, 0.0f, true, false, s - 20.0f);
    CHECK(early.fire > 0.0f);
    CHECK(early.fire < 0.31f);
    CHECK(late.fire < 0.31f);
    CHECK(late.layer > early.layer);
    CHECK(late.layer > 0.9f);
    // flashed over: full fire, the neutral plane at 35% of the opening
    const RoomFire full = RoomFireAt(tl, 0.0f, true, false, s + kRoomFlashSec + 5.0f);
    CHECK(full.fire == Catch::Approx(1.0f));
    CHECK(full.layer == Catch::Approx(kRoomFlashLayer));
    // a later room: smoke from the first before its own fire
    const RoomFire other = RoomFireAt(tl, 0.8f, false, false, s + 30.0f);
    CHECK(other.layer > 0.4f);
    CHECK(other.fire < 0.05f);
    // the roof open: no smoke layer, the ground floor still burning
    const RoomFire open = RoomFireAt(tl, 0.0f, true, false, tl.collapseSec + kRoomRoofOpenSec + 1.0f);
    CHECK(open.layer == Catch::Approx(0.0f));
    CHECK(open.fire > 0.7f);
    // the upper floor out once it has fallen; the ground floor sinks with the shell's flames
    CHECK(RoomFireAt(tl, 0.0f, false, true, tl.floorSec + kRoomUpperOutSec + 1.0f).fire == Catch::Approx(0.0f));
    CHECK(RoomFireAt(tl, 0.0f, true, false, tl.floorSec + 60.0f).fire < open.fire);
    // burnt down: nothing; a shed has no rooms
    CHECK(RoomFireAt(tl, 0.0f, true, false, tl.downSec + 1.0f).fire == 0.0f);
    float u[kBuildingTimelineDraws];
    for (float& x : u)
        x = 0.5f;
    const BuildingTimeline shed = BuildingTimelineOf(BuildingKind::Shed, false, u);
    CHECK(RoomFireAt(shed, 0.0f, true, false, shed.flashSec + 60.0f).fire == 0.0f);
    // the rubble only once the upper floor is in
    CHECK(RoomRubbleAt(tl, tl.collapseSec + 10.0f) == 0.0f);
    CHECK(RoomRubbleAt(tl, tl.floorSec + 10.0f) > 0.3f);
}

TEST_CASE("Room: an opening's flames stop with the roof open, its luminance follows its room", "[firespread]")
{
    const BuildingTimeline tl = House();
    CHECK(RoomWindowFlameM(tl, 0.0f, tl.flashSec + 100.0f) > 0.5f);
    CHECK(RoomWindowFlameM(tl, 0.0f, tl.collapseSec + kRoomRoofOpenSec + 1.0f) == Catch::Approx(0.0f));
    CHECK(RoomWindowFlameM(tl, 0.0f, tl.flashSec + 100.0f) ==
          Catch::Approx(BuildingWindowFlameM(tl, 0.0f, tl.flashSec + 100.0f)));
    const float grow = RoomOpeningNits({0.3f, 0.5f}, 0.0f, false);
    const float flash = RoomOpeningNits({1.0f, kRoomFlashLayer}, 0.0f, false);
    const float open = RoomOpeningNits({0.8f, 0.0f}, 0.0f, false);
    CHECK(grow <= kRoomGrowNits);
    CHECK(grow > 0.0f);
    CHECK(flash == Catch::Approx(kRoomFlashNits));
    CHECK(open > kRoomGrowNits);
    CHECK(open < kRoomOpenNits + 1.0f);
    CHECK(RoomOpeningNits({0.0f, 0.0f}, 1.0f, false) > 0.0f);
    CHECK(RoomOpeningNits({0.0f, 0.0f}, 1.0f, true) == 0.0f);
}
