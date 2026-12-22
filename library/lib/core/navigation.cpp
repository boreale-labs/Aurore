// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/curve.hpp>
#include <aurore/core/navigation.hpp>

#include <algorithm>
#include <cmath>

namespace aurore
{

namespace
{
    // Where each value was read is in tests/references/guides/<profile>.json,
    // under "navigation".

    constexpr BottomBarSpec NAVIGATION_BAR = { .height = 80, .margin = 0, .padding = 0, .gap = 8, .indicatorWidth = 56, .indicatorHeight = 32, .indicatorTop = 12, .icon = 24, .iconTop = 16, .labelTop = 48, .labelSize = 12, .labelLine = 16, .labelWeight = 500, .labelWeightActive = 500, .beside = false, .iconLeft = 0, .labelLeft = 0, .labelRight = 0 };

    constexpr RailSpec RAIL                 = { .width = 80, .padding = 4 };
    constexpr BottomBarSpec NAVIGATION_RAIL = { .height = 56, .margin = 0, .padding = 0, .gap = 4, .indicatorWidth = 56, .indicatorHeight = 32, .indicatorTop = 0, .icon = 24, .iconTop = 4, .labelTop = 36, .labelSize = 12, .labelLine = 16, .labelWeight = 500, .labelWeightActive = 500, .beside = false, .iconLeft = 0, .labelLeft = 0, .labelRight = 0 };

    // WindowSizeClass: a medium width, and a height that is not compact
    constexpr float RAIL_FROM_WIDTH = 600, RAIL_FROM_HEIGHT = 480;

    constexpr BottomBarSpec TAB_BAR = { .height = 62, .margin = 21, .padding = 4, .gap = -7, .indicatorWidth = 0, .indicatorHeight = 54, .indicatorTop = 4, .icon = 28, .iconTop = 12, .labelTop = 41, .labelSize = 10, .labelLine = 12, .labelWeight = 500, .labelWeightActive = 600, .beside = false, .iconLeft = 0, .labelLeft = 0, .labelRight = 0 };

    constexpr BottomBarSpec TAB_BAR_WIDE = { .height = 46, .margin = 21, .padding = 4, .gap = 0, .indicatorWidth = 0, .indicatorHeight = 38, .indicatorTop = 4, .icon = 20, .iconTop = 13, .labelTop = 15, .labelSize = 13, .labelLine = 16, .labelWeight = 400, .labelWeightActive = 500, .beside = true, .iconLeft = 6, .labelLeft = 37, .labelRight = 16 };

    constexpr PaneSpec NAVIGATION_VIEW = { .itemHeight = 36, .itemMarginSides = 4, .itemMarginTop = 2, .radius = 8, .icon = 16, .iconColumn = 40, .labelLeft = 4, .labelAlone = 12, .labelRight = 14, .labelSize = 14, .indicatorWidth = 3, .indicatorHeight = 16, .indicatorRadius = 2, .separatorTop = 3, .separatorBottom = 4, .separatorSides = 0, .paddingTop = 3, .edge = 0, .widthPercent = 0, .minWidth = 0, .maxWidth = 0, .duration = 600 };
    // The 2 between two rows are half above, half below here; the first is 6 from the top
    constexpr PaneSpec NAVIGATION_SIDEBAR = { .itemHeight = 42, .itemMarginSides = 6, .itemMarginTop = 1, .radius = 9, .icon = 16, .iconColumn = 44, .labelLeft = -2, .labelAlone = 14, .labelRight = 14, .labelSize = 15, .indicatorWidth = 0, .indicatorHeight = 0, .indicatorRadius = 0, .separatorTop = 7, .separatorBottom = 5, .separatorSides = 6, .paddingTop = 5, .edge = 1, .widthPercent = 25, .minWidth = 180, .maxWidth = 280, .duration = 0 };
    // Kirigami keeps the icon's room on a line that has none
    constexpr PaneSpec GLOBAL_DRAWER = { .itemHeight = 28, .itemMarginSides = 4, .itemMarginTop = 4, .radius = 5, .icon = 22, .iconColumn = 34, .labelLeft = 2, .labelAlone = 36, .labelRight = 6, .labelSize = 13, .indicatorWidth = 0, .indicatorHeight = 0, .indicatorRadius = 0, .separatorTop = 7, .separatorBottom = 7, .separatorSides = 10, .paddingTop = 3, .edge = 1, .widthPercent = 0, .minWidth = 0, .maxWidth = 0, .duration = 0 };

    constexpr LargeTitleSpec LARGE_TITLE = { .barHeight = 54, .buttonRow = 44, .largeHeight = 52, .titleTop = 3, .titleLine = 41, .titleSize = 34, .titleWeight = 700, .inset = 16, .smallSize = 17, .smallWeight = 600 };

    constexpr HeaderBarSpec ADW_HEADER_BAR = { .height = 46, .titleSize = 15, .titleWeight = 700, .centred = true, .titleInset = 12, .margin = 6, .gap = 6, .button = 34, .buttonFill = 34, .buttonRadius = 9, .buttonIcon = 16, .line = 0, .dividerInset = 0, .undershoot = 4, .titleDrop = 0 };
    // Its title is a level 1 Heading, 1.35 times the font of 10 pt
    constexpr HeaderBarSpec TOOL_BAR_HEADER = { .height = 46, .titleSize = 18, .titleWeight = 400, .centred = false, .titleInset = 18, .margin = 6, .gap = 4, .button = 34, .buttonFill = 32, .buttonRadius = 5, .buttonIcon = 22, .line = 1, .dividerInset = 8, .undershoot = 0, .titleDrop = 1 };
}

NavigationKit parseNavigationKit(std::string_view name)
{
    if (name == "navigation-bar")
        return NavigationKit::MATERIAL;
    if (name == "navigation-rail")
        return NavigationKit::MATERIAL_RAIL;
    if (name == "tab-bar-bottom")
        return NavigationKit::UIKIT;
    if (name == "navigation-view")
        return NavigationKit::FLUENT;
    if (name == "navigation-sidebar")
        return NavigationKit::ADWAITA;
    if (name == "global-drawer")
        return NavigationKit::BREEZE;
    return NavigationKit::NONE;
}

std::string_view navigationFormIn(std::string_view name, float width, float height)
{
    return name == "navigation-bar" && width >= RAIL_FROM_WIDTH && height >= RAIL_FROM_HEIGHT ? "navigation-rail" : name;
}

const RailSpec& railSpec() { return RAIL; }

const BottomBarSpec& bottomBarSpec(NavigationKit kit, bool wide)
{
    if (kit == NavigationKit::MATERIAL_RAIL)
        return NAVIGATION_RAIL;
    if (kit != NavigationKit::UIKIT)
        return NAVIGATION_BAR;
    return wide ? TAB_BAR_WIDE : TAB_BAR;
}

const PaneSpec& paneSpec(NavigationKit kit)
{
    switch (kit)
    {
        case NavigationKit::ADWAITA:
            return NAVIGATION_SIDEBAR;
        case NavigationKit::BREEZE:
            return GLOBAL_DRAWER;
        default:
            return NAVIGATION_VIEW;
    }
}

const CompactPaneSpec* compactPaneSpec(NavigationKit kit)
{
    static constexpr CompactPaneSpec COMPACT = { .below = 1008, .length = 48, .openLength = 320, .button = 36, .buttonWidth = 40, .buttonIcon = 16, .buttonRadius = 4, .buttonTop = 6, .buttonBottom = 2, .radius = 8, .openDuration = 350, .closeDuration = 120 };
    return kit == NavigationKit::FLUENT ? &COMPACT : nullptr;
}

PaneIndicator paneIndicatorAt(const PaneSpec& spec, float from, float to, float ms)
{
    constexpr CubicBezier grow { 0.9f, 0.1f, 1.0f, 0.2f }, shrink { 0.1f, 0.9f, 0.2f, 1.0f };
    const float size = spec.indicatorHeight, whole = std::fabs(to - from) + size;
    const float t = std::clamp(ms / spec.duration, 0.0f, 1.0f), turn = 1.0f / 3.0f;
    if (t < turn)
    {
        // One end stays on the item it leaves
        const float height = size + (whole - size) * grow.at(t / turn);
        return { from < to ? from : from + size - height, height };
    }
    // The other end is on the one it reaches
    const float height = whole + (size - whole) * shrink.at((t - turn) / (1.0f - turn));
    return { from < to ? to + size - height : to, height };
}

const LargeTitleSpec& largeTitleSpec() { return LARGE_TITLE; }

bool largeTitleHidden(const LargeTitleSpec& spec, float offset)
{
    return offset >= spec.titleTop + spec.titleLine;
}

const HeaderBarSpec* headerBarSpec(ControlKit kit)
{
    switch (kit)
    {
        case ControlKit::ADWAITA:
            return &ADW_HEADER_BAR;
        case ControlKit::BREEZE:
            return &TOOL_BAR_HEADER;
        default:
            return nullptr;
    }
}

HeaderTitlePlace placeHeaderTitle(const HeaderBarSpec& spec, float left, float right, float start, float end, float width)
{
    const float startTaken = start > 0 ? start + spec.gap : 0, endTaken = end > 0 ? end + spec.gap : 0;
    // Kirigami's title follows a button at once; libadwaita's keeps its padding
    const float from = left + startTaken + (spec.centred || start <= 0 ? spec.titleInset : 0.0f);
    const float to   = std::max(from, right - endTaken - (spec.centred || end <= 0 ? spec.titleInset : 0.0f));
    width            = std::min(width, to - from);
    // GtkCenterBox: off the centre only as far as what is beside it asks
    const float at = spec.centred ? std::clamp((left + right - width) / 2, from, to - width) : from;
    return { at, width };
}

} // namespace aurore
