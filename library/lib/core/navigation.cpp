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

    constexpr BottomBarSpec TAB_BAR = { .height = 62, .margin = 21, .padding = 4, .gap = -7, .indicatorWidth = 0, .indicatorHeight = 54, .indicatorTop = 4, .icon = 28, .iconTop = 12, .labelTop = 41, .labelSize = 10, .labelLine = 12, .labelWeight = 500, .labelWeightActive = 600, .beside = false, .iconLeft = 0, .labelLeft = 0, .labelRight = 0 };

    constexpr BottomBarSpec TAB_BAR_WIDE = { .height = 46, .margin = 21, .padding = 4, .gap = 0, .indicatorWidth = 0, .indicatorHeight = 38, .indicatorTop = 4, .icon = 20, .iconTop = 13, .labelTop = 15, .labelSize = 13, .labelLine = 16, .labelWeight = 400, .labelWeightActive = 500, .beside = true, .iconLeft = 6, .labelLeft = 37, .labelRight = 16 };

    constexpr PaneSpec PANE = { .itemHeight = 36, .itemMarginSides = 4, .itemMarginTop = 2, .radius = 8, .icon = 16, .iconColumn = 40, .labelLeft = 4, .labelAlone = 12, .labelRight = 14, .labelSize = 14, .indicatorWidth = 3, .indicatorHeight = 16, .indicatorRadius = 2, .separatorTop = 3, .separatorBottom = 4, .paddingTop = 3, .duration = 600 };

    constexpr LargeTitleSpec LARGE_TITLE = { .barHeight = 54, .buttonRow = 44, .largeHeight = 52, .titleTop = 3, .titleLine = 41, .titleSize = 34, .titleWeight = 700, .inset = 16, .smallSize = 17, .smallWeight = 600 };
}

NavigationKit parseNavigationKit(std::string_view name)
{
    if (name == "navigation-bar")
        return NavigationKit::MATERIAL;
    if (name == "tab-bar-bottom")
        return NavigationKit::UIKIT;
    if (name == "navigation-view")
        return NavigationKit::FLUENT;
    return NavigationKit::NONE;
}

const BottomBarSpec& bottomBarSpec(NavigationKit kit, bool wide)
{
    if (kit != NavigationKit::UIKIT)
        return NAVIGATION_BAR;
    return wide ? TAB_BAR_WIDE : TAB_BAR;
}

const PaneSpec& paneSpec() { return PANE; }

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

} // namespace aurore
