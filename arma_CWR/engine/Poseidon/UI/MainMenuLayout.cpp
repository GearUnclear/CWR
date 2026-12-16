#include <Poseidon/UI/MainMenuLayout.hpp>

#include <Poseidon/IO/ParamFile/ParamFile.hpp>

#include <initializer_list>

namespace Poseidon
{

namespace
{

// Lowest screen edge a menu button may reach when it has to move to a row below its anchor.
constexpr float kMenuBottom = 0.95f;

bool Overlaps(const MainMenuControlRect& a, const MainMenuControlRect& b)
{
    if (!b.visible || b.w <= 0.0f || b.h <= 0.0f)
        return false;
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}

bool Contains(const MainMenuControlRect& outer, const MainMenuControlRect& inner)
{
    return outer.x <= inner.x && outer.x + outer.w >= inner.x + inner.w && outer.y <= inner.y &&
           outer.y + outer.h >= inner.y + inner.h;
}

} // namespace

bool OverlapsForeground(const MainMenuControlRect& rect, const std::vector<MainMenuControlRect>& foreground)
{
    for (const MainMenuControlRect& ctrl : foreground)
        if (Overlaps(rect, ctrl))
            return true;
    return false;
}

MainMenuModsPlacement CalculateMainMenuModsPlacement(const MainMenuControlRect& quit,
                                                     const std::vector<MainMenuControlRect>& foreground)
{
    MainMenuModsPlacement placement;
    placement.w = quit.w;
    placement.h = quit.h;
    placement.rightAlign = quit.x > 0.10f;

    const float gap = quit.w * 0.05f;
    const float xLeft = quit.x - quit.w - gap;
    if (quit.x > 0.10f && xLeft >= 0.0f)
    {
        placement.x = xLeft;
        placement.y = quit.y;
        return placement;
    }

    const float yAbove = quit.y - quit.h - gap;
    const MainMenuControlRect above{quit.x, yAbove, quit.w, quit.h, true};
    if (yAbove >= 0.0f && !OverlapsForeground(above, foreground))
    {
        placement.x = above.x;
        placement.y = above.y;
        return placement;
    }

    if (quit.y + quit.h * 2.0f + gap <= kMenuBottom)
    {
        placement.x = quit.x;
        placement.y = quit.y + quit.h + gap;
        return placement;
    }

    placement.x = 0.0f;
    placement.y = yAbove >= 0.0f ? yAbove : quit.y;
    return placement;
}

MainMenuModsPlacement CalculateMainMenuGuerrillaPlacement(const MainMenuControlRect& anchor,
                                                          const std::vector<MainMenuControlRect>& foreground)
{
    const float gap = anchor.w * 0.05f;
    const float step = anchor.h + gap;
    const auto placeAt = [&anchor](float x, float y)
    { return MainMenuModsPlacement{x, y, anchor.w, anchor.h, anchor.x > 0.10f}; };

    // A control that covers the whole anchor is the anchor itself or a backdrop behind the
    // menu. Neither competes for a slot, and a backdrop would otherwise block all of them.
    std::vector<MainMenuControlRect> others;
    for (const MainMenuControlRect& ctrl : foreground)
        if (!Contains(ctrl, anchor))
            others.push_back(ctrl);
    const auto isFree = [&](float x, float y) { return !OverlapsForeground({x, y, anchor.w, anchor.h, true}, others); };

    const float xLeft = anchor.x - anchor.w - gap;
    if (xLeft >= 0.0f && isFree(xLeft, anchor.y))
        return placeAt(xLeft, anchor.y);

    if (anchor.h > 0.0f) // a zero-height anchor has no rows to walk
    {
        for (float y = anchor.y - step; y >= 0.0f; y -= step)
            if (isFree(anchor.x, y))
                return placeAt(anchor.x, y);
        for (float y = anchor.y + step; y + anchor.h <= kMenuBottom; y += step)
            if (isFree(anchor.x, y))
                return placeAt(anchor.x, y);
    }

    // Nothing is free. Cover some other control rather than the anchor.
    if (xLeft >= 0.0f)
        return placeAt(xLeft, anchor.y);
    return placeAt(anchor.x, anchor.y >= step ? anchor.y - step : anchor.y + step);
}

const char* SelectMainMenuResourceClass(const ParamClass& res)
{
    for (const char* name : {kMainMenuClassUD, kMainMenuClassRemaster})
    {
        const ParamEntry* entry = res.FindEntry(name);
        if (entry && entry->IsClass())
            return name;
    }
    return kMainMenuClassVanilla;
}

} // namespace Poseidon
