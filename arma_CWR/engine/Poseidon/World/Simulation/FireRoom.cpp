#include <Poseidon/World/Simulation/FireRoom.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Poseidon::firespread
{

// ---- The painted windows of a wall texture ----
std::vector<UvRect> PaneRectsInImage(const std::uint8_t* rgba, int w, int h)
{
    std::vector<UvRect> out;
    if (!rgba || w < 16 || h < 16)
        return out;
    const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    std::vector<float> lum(n);
    std::vector<float> sorted(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const float r = rgba[4 * i] / 255.0f, g = rgba[4 * i + 1] / 255.0f, b = rgba[4 * i + 2] / 255.0f;
        lum[i] = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        sorted[i] = lum[i];
    }
    std::nth_element(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(n / 2), sorted.end());
    const float median = sorted[n / 2];
    const float dark = std::min(kPaneDarkShare * median, kPaneDarkMax);
    // The pane texels, and their running sums (an integral image).
    std::vector<int> sum((static_cast<std::size_t>(w) + 1) * (static_cast<std::size_t>(h) + 1), 0);
    auto S = [&](int x, int y) -> int& { return sum[static_cast<std::size_t>(y) * (w + 1) + x]; };
    for (int y = 0; y < h; ++y)
    {
        int row = 0;
        for (int x = 0; x < w; ++x)
        {
            const std::size_t i = static_cast<std::size_t>(y) * w + x;
            const float r = rgba[4 * i] / 255.0f, b = rgba[4 * i + 2] / 255.0f;
            const bool pane = (lum[i] < dark && b >= r - kPaneRedSlack) ||
                              (lum[i] < kPaneBlueShare * median && b >= r + kPaneBlueOver);
            row += pane ? 1 : 0;
            S(x + 1, y + 1) = S(x + 1, y) + row;
        }
    }
    auto density = [&](int x0, int y0, int x1, int y1)
    {
        x0 = std::max(x0, 0);
        y0 = std::max(y0, 0);
        x1 = std::min(x1, w);
        y1 = std::min(y1, h);
        const int area = std::max((x1 - x0) * (y1 - y0), 1);
        return static_cast<float>(S(x1, y1) - S(x1, y0) - S(x0, y1) + S(x0, y0)) / static_cast<float>(area);
    };
    // A window's texels: dense in pane round them.
    const int r = std::max(2, w / kPaneBoxDiv);
    std::vector<std::uint8_t> win(n, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            win[static_cast<std::size_t>(y) * w + x] = density(x - r, y - r, x + r + 1, y + r + 1) > kPaneDensity;
    // Their regions (4-connected).
    std::vector<int> stack;
    struct Box
    {
        int x0, y0, x1, y1;
    };
    std::vector<Box> boxes;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const std::size_t i0 = static_cast<std::size_t>(y) * w + x;
            if (win[i0] != 1)
                continue;
            win[i0] = 2;
            stack.assign(1, static_cast<int>(i0));
            int count = 0;
            Box bx{x, y, x, y};
            while (!stack.empty())
            {
                const int i = stack.back();
                stack.pop_back();
                ++count;
                const int cx = i % w, cy = i / w;
                bx.x0 = std::min(bx.x0, cx);
                bx.x1 = std::max(bx.x1, cx);
                bx.y0 = std::min(bx.y0, cy);
                bx.y1 = std::max(bx.y1, cy);
                const int nb[4][2] = {{cx + 1, cy}, {cx - 1, cy}, {cx, cy + 1}, {cx, cy - 1}};
                for (const auto& q : nb)
                {
                    if (q[0] < 0 || q[1] < 0 || q[0] >= w || q[1] >= h)
                        continue;
                    const std::size_t j = static_cast<std::size_t>(q[1]) * w + q[0];
                    if (win[j] == 1)
                    {
                        win[j] = 2;
                        stack.push_back(static_cast<int>(j));
                    }
                }
            }
            const int bw = bx.x1 - bx.x0 + 1, bh = bx.y1 - bx.y0 + 1;
            const float fill = static_cast<float>(count) / static_cast<float>(bw * bh);
            const float tall = static_cast<float>(bh) / static_cast<float>(bw);
            if (bw >= kPaneMinShareU * w && bh >= kPaneMinShareV * h && bw <= kPaneMaxShareU * w &&
                bh <= kPaneMaxShareV * h && fill >= kPaneFill && density(bx.x0, bx.y0, bx.x1 + 1, bx.y1 + 1) >= 0.3f &&
                tall >= 0.6f && tall <= 4.0f)
                boxes.push_back(bx);
        }
    // Pane groups near each other: one window (while it stays window-sized).
    const int gap = std::max(2, w / kPaneGapDiv);
    for (bool merged = true; merged;)
    {
        merged = false;
        for (std::size_t i = 0; i < boxes.size() && !merged; ++i)
            for (std::size_t j = i + 1; j < boxes.size() && !merged; ++j)
            {
                const Box& a = boxes[i];
                const Box& b = boxes[j];
                if (a.x0 - gap > b.x1 || b.x0 - gap > a.x1 || a.y0 - gap > b.y1 || b.y0 - gap > a.y1)
                    continue;
                const Box u{std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1)};
                if (u.x1 - u.x0 + 1 > kPaneMaxShareU * w || u.y1 - u.y0 + 1 > kPaneMaxShareV * h)
                    continue;
                boxes[i] = u;
                boxes.erase(boxes.begin() + static_cast<std::ptrdiff_t>(j));
                merged = true;
            }
    }
    for (const Box& b : boxes)
        out.push_back({static_cast<float>(b.x0) / w, static_cast<float>(b.y0) / h, static_cast<float>(b.x1 + 1) / w,
                       static_cast<float>(b.y1 + 1) / h});
    return out;
}

// ---- A house shape's openings ----
bool OpeningGlassName(const char* tex)
{
    if (!tex)
        return false;
    static const char* const kNames[] = {"okno", "sklo", "okenic", "_ram", "ram_", "clear_empty"};
    for (const char* k : kNames)
        if (std::strstr(tex, k))
            return true;
    return false;
}

namespace
{
// The side of the walls' plan a face stands on (-1 none) and its place on it.
int FaceSide(const OpeningFace& f, const float box[4])
{
    const float nl = std::sqrt(f.nrm[0] * f.nrm[0] + f.nrm[1] * f.nrm[1] + f.nrm[2] * f.nrm[2]);
    if (nl < 1e-6f || std::fabs(f.nrm[1]) / nl > 0.3f)
        return -1;
    float cx = 0.0f, cz = 0.0f;
    for (int k = 0; k < f.n; ++k)
    {
        cx += f.p[k][0];
        cz += f.p[k][2];
    }
    cx /= static_cast<float>(f.n);
    cz /= static_cast<float>(f.n);
    const bool alongX = std::fabs(f.nrm[2]) >= std::fabs(f.nrm[0]); // a wall along x (its normal along z)
    if (alongX)
    {
        if (std::fabs(cz - box[3]) <= kOpeningWallM)
            return 0;
        if (std::fabs(cz - box[2]) <= kOpeningWallM)
            return 1;
    }
    else
    {
        if (std::fabs(cx - box[1]) <= kOpeningWallM)
            return 2;
        if (std::fabs(cx - box[0]) <= kOpeningWallM)
            return 3;
    }
    return -1;
}
float Along(int side, const float* p)
{
    return side < 2 ? p[0] : p[2];
}
// The barycentric weights of uv in the triangle (a, b, c) of uv space; false
// outside it (by eps) or degenerate.
bool Bary(const float* a, const float* b, const float* c, float u, float v, float& l1, float& l2, float& l3, float eps)
{
    const float det = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1]);
    if (std::fabs(det) < 1e-10f)
        return false;
    l1 = ((b[1] - c[1]) * (u - c[0]) + (c[0] - b[0]) * (v - c[1])) / det;
    l2 = ((c[1] - a[1]) * (u - c[0]) + (a[0] - c[0]) * (v - c[1])) / det;
    l3 = 1.0f - l1 - l2;
    return l1 >= -eps && l2 >= -eps && l3 >= -eps;
}
} // namespace

std::vector<OpeningRect> FindOpenings(const std::vector<OpeningFace>& faces, const float wallBox[4], float footY)
{
    std::vector<OpeningRect> cand;
    for (const OpeningFace& f : faces)
    {
        if (f.n < 3 || f.n > 4)
            continue;
        const int side = FaceSide(f, wallBox);
        if (side < 0)
            continue;
        if (f.glass)
        {
            OpeningRect o;
            o.side = side;
            o.a0 = o.y0 = 1e9f;
            o.a1 = o.y1 = -1e9f;
            for (int k = 0; k < f.n; ++k)
            {
                o.a0 = std::min(o.a0, Along(side, f.p[k]));
                o.a1 = std::max(o.a1, Along(side, f.p[k]));
                o.y0 = std::min(o.y0, f.p[k][1]);
                o.y1 = std::max(o.y1, f.p[k][1]);
            }
            o.kind = OpeningKind::Glass;
            cand.push_back(o);
            continue;
        }
        if (!f.panes || f.panes->empty())
            continue;
        // The painted windows: each copy of a pane rectangle the face's
        // texture coordinates cover (a tiled texture repeats), placed by
        // the face's triangle holding its middle (a window painted where the
        // wall has a hole for a real one finds no face: not taken).
        float umin = 1e9f, umax = -1e9f, vmin = 1e9f, vmax = -1e9f;
        for (int k = 0; k < f.n; ++k)
        {
            umin = std::min(umin, f.uv[k][0]);
            umax = std::max(umax, f.uv[k][0]);
            vmin = std::min(vmin, f.uv[k][1]);
            vmax = std::max(vmax, f.uv[k][1]);
        }
        if (umax - umin > 16.0f || vmax - vmin > 16.0f)
            continue;
        for (const UvRect& pr : *f.panes)
            for (int tu = static_cast<int>(std::floor(umin)); tu <= static_cast<int>(std::floor(umax)); ++tu)
                for (int tv = static_cast<int>(std::floor(vmin)); tv <= static_cast<int>(std::floor(vmax)); ++tv)
                {
                    const float mu = 0.5f * (pr.u0 + pr.u1) + static_cast<float>(tu),
                                mv = 0.5f * (pr.v0 + pr.v1) + static_cast<float>(tv);
                    for (int t = 0; t < f.n - 2; ++t)
                    {
                        const int i0 = 0, i1 = t + 1, i2 = t + 2;
                        float l1, l2, l3;
                        if (!Bary(f.uv[i0], f.uv[i1], f.uv[i2], mu, mv, l1, l2, l3, 1e-4f))
                            continue;
                        // the rectangle's corners through the triangle's (affine) map
                        OpeningRect o;
                        o.side = side;
                        o.a0 = o.y0 = 1e9f;
                        o.a1 = o.y1 = -1e9f;
                        bool ok = true;
                        for (int c = 0; c < 4 && ok; ++c)
                        {
                            const float cu = (c & 1 ? pr.u1 : pr.u0) + static_cast<float>(tu);
                            const float cv = (c & 2 ? pr.v1 : pr.v0) + static_cast<float>(tv);
                            float k1, k2, k3;
                            Bary(f.uv[i0], f.uv[i1], f.uv[i2], cu, cv, k1, k2, k3, 1e9f);
                            if (!std::isfinite(k1) || !std::isfinite(k2))
                                ok = false;
                            float q[3];
                            for (int d = 0; d < 3; ++d)
                                q[d] = k1 * f.p[i0][d] + k2 * f.p[i1][d] + k3 * f.p[i2][d];
                            o.a0 = std::min(o.a0, Along(side, q));
                            o.a1 = std::max(o.a1, Along(side, q));
                            o.y0 = std::min(o.y0, q[1]);
                            o.y1 = std::max(o.y1, q[1]);
                        }
                        if (!ok)
                            break;
                        o.kind = OpeningKind::Painted;
                        if (o.y0 - footY >= kOpeningSillMinM)
                            cand.push_back(o);
                        break;
                    }
                }
    }
    // One rectangle an opening: the pieces of a window (its glass, frames,
    // shutters, or a painted window found on two faces) merged.
    for (bool merged = true; merged;)
    {
        merged = false;
        for (std::size_t i = 0; i < cand.size() && !merged; ++i)
            for (std::size_t j = i + 1; j < cand.size() && !merged; ++j)
            {
                OpeningRect& a = cand[i];
                const OpeningRect& b = cand[j];
                if (a.side != b.side || a.a0 - kOpeningMergeM > b.a1 || b.a0 - kOpeningMergeM > a.a1)
                    continue;
                const float over = std::min(a.y1, b.y1) - std::max(a.y0, b.y0);
                if (over < 0.5f * std::min(a.y1 - a.y0, b.y1 - b.y0))
                    continue;
                a.a0 = std::min(a.a0, b.a0);
                a.a1 = std::max(a.a1, b.a1);
                a.y0 = std::min(a.y0, b.y0);
                a.y1 = std::max(a.y1, b.y1);
                if (b.kind == OpeningKind::Glass)
                    a.kind = OpeningKind::Glass;
                cand.erase(cand.begin() + static_cast<std::ptrdiff_t>(j));
                merged = true;
            }
    }
    // a wall with real windows has no painted ones (what the texture shows
    // there is the windows' own surround, or a dark patch of the wall)
    bool glassSide[4] = {false, false, false, false};
    for (const OpeningRect& o : cand)
        if (o.kind == OpeningKind::Glass)
            glassSide[o.side & 3] = true;
    std::vector<OpeningRect> out;
    for (const OpeningRect& o : cand)
    {
        const float wdt = o.a1 - o.a0, hgt = o.y1 - o.y0;
        if (o.kind == OpeningKind::Painted && glassSide[o.side & 3])
            continue;
        if (wdt >= kOpeningMinW && wdt <= kOpeningMaxW && hgt >= kOpeningMinH && hgt <= kOpeningMaxH)
            out.push_back(o);
    }
    // the longer walls' first (sides 0 and 1 when the plan is longer in x)
    const bool xLong = wallBox[1] - wallBox[0] >= wallBox[3] - wallBox[2];
    auto rank = [&](int side) { return xLong ? side : (side + 2) % 4; };
    std::stable_sort(out.begin(), out.end(), [&](const OpeningRect& a, const OpeningRect& b)
                     { return rank(a.side) != rank(b.side) ? rank(a.side) < rank(b.side) : a.a0 < b.a0; });
    if (static_cast<int>(out.size()) > kOpeningsMax)
        out.resize(kOpeningsMax);
    std::stable_sort(out.begin(), out.end(), [](const OpeningRect& a, const OpeningRect& b)
                     { return a.side != b.side ? a.side < b.side : a.a0 < b.a0; });
    return out;
}

// ---- Its rooms ----
RoomGrid RoomGridOf(float wallsX, float wallsZ, float wallM, float upperFromM)
{
    RoomGrid g;
    g.floors = wallM > upperFromM ? 2 : 1;
    g.floorM = g.floors == 2 ? 0.5f * wallM : 0.0f;
    const bool xLong = wallsX >= wallsZ;
    const float len = xLong ? wallsX : wallsZ, deep = xLong ? wallsZ : wallsX;
    int along = std::clamp(static_cast<int>(std::lround(len / kRoomSpanM)), 1, 3);
    const int across = deep > kRoomDeepM ? 2 : 1;
    while (along * across * g.floors > kRoomsMax)
        --along;
    g.nx = xLong ? along : across;
    g.nz = xLong ? across : along;
    return g;
}

int RoomOf(const RoomGrid& g, float u, float w, float yAbove)
{
    const int ix = std::clamp(static_cast<int>(std::floor((u + 0.5f) * g.nx)), 0, g.nx - 1);
    const int iz = std::clamp(static_cast<int>(std::floor((w + 0.5f) * g.nz)), 0, g.nz - 1);
    const int fl = g.floors > 1 && yAbove >= g.floorM ? 1 : 0;
    return std::clamp((fl * g.nz + iz) * g.nx + ix, 0, kRoomsMax - 1);
}

// ---- What the shader reads ----
namespace
{
int Q(float v, int levels)
{
    return std::clamp(static_cast<int>(std::lround(std::clamp(v, 0.0f, 1.0f) * static_cast<float>(levels))), 0, levels);
}
} // namespace

float PackRoom(const RoomFire& a, const RoomFire& b)
{
    const int v = Q(a.fire, 63) | (Q(a.layer, 63) << 6) | (Q(b.fire, 63) << 12) | (Q(b.layer, 63) << 18);
    return static_cast<float>(v);
}

void UnpackRoom(float f, RoomFire& a, RoomFire& b)
{
    const int v = static_cast<int>(std::lround(f));
    a.fire = static_cast<float>(v & 63) / 63.0f;
    a.layer = static_cast<float>((v >> 6) & 63) / 63.0f;
    b.fire = static_cast<float>((v >> 12) & 63) / 63.0f;
    b.layer = static_cast<float>((v >> 18) & 63) / 63.0f;
}

void PackOpening(int side, float aMid, float halfW, float y0, float height, OpeningKind kind, int room, float out[2])
{
    out[0] = aMid;
    const int hw = std::clamp(static_cast<int>(std::lround(halfW / 0.05f)), 0, 31);
    const int yq = std::clamp(static_cast<int>(std::lround(y0 / 0.1f)), 0, 127);
    const int hq = std::clamp(static_cast<int>(std::lround(height / 0.05f)), 0, 63);
    const int v = (side & 3) | ((kind == OpeningKind::Painted ? 1 : 0) << 2) | ((room & 7) << 3) | (hw << 6) |
                  (yq << 11) | (hq << 18);
    out[1] = static_cast<float>(v);
}

OpeningPacked UnpackOpening(const float in[2])
{
    OpeningPacked o;
    const int v = static_cast<int>(std::lround(in[1]));
    o.aMid = in[0];
    o.side = v & 3;
    o.kind = (v >> 2) & 1 ? OpeningKind::Painted : OpeningKind::Glass;
    o.room = (v >> 3) & 7;
    o.halfW = static_cast<float>((v >> 6) & 31) * 0.05f;
    o.y0 = static_cast<float>((v >> 11) & 127) * 0.1f;
    o.height = static_cast<float>((v >> 18) & 63) * 0.05f;
    return o;
}

} // namespace Poseidon::firespread
