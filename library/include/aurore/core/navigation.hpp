// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <string_view>

#include <aurore/core/controls.hpp>

/**
 * The measures of each platform's own navigation: the bar at the bottom of
 * Android and iOS, the pane of Windows, GNOME and KDE, the large title of iOS,
 * the header bar of GNOME and KDE, in logical pixels (docs/profiles.md, "Navigation"). No window needed: the drawing is in
 * views/sidebar.cpp and views/applet_frame.cpp, and `ctest -R
 * host_profile_reference` compares these with the platforms' reference tables
 * (tests/references/guides).
 */
namespace aurore
{

/// The `sidebar` variants a platform's toolkit draws
enum class NavigationKit
{
    NONE, ///< no such slot, or one of Aurore's own forms (list, rail, tabbar)
    MATERIAL, ///< "navigation-bar": Android (Material 3)
    MATERIAL_RAIL, ///< "navigation-rail", and "navigation-bar" on a large window: the same beside the content
    UIKIT, ///< "tab-bar-bottom": iOS 26's floating bar
    FLUENT, ///< "navigation-view": Windows (WinUI's NavigationView)
    ADWAITA, ///< "navigation-sidebar": GNOME (libadwaita's AdwSidebar in a split view)
    BREEZE, ///< "global-drawer": KDE (Kirigami's GlobalDrawer)
};

/// The kit a profile names, NONE for anything else
NavigationKit parseNavigationKit(std::string_view name);

/// The variant `name` in a window of that size: Material 3's bar is a rail where there is room
/// for one (NavigationSuiteScaffold), the others are what they are
std::string_view navigationFormIn(std::string_view name, float width, float height);

/// A pane beside the content, else a bar under it (or no kit)
constexpr bool isPane(NavigationKit kit)
{
    return kit == NavigationKit::FLUENT || kit == NavigationKit::ADWAITA || kit == NavigationKit::BREEZE;
}

/// A bar at the bottom of the window. The tops and the indicator are counted
/// from the top of the bar.
struct BottomBarSpec
{
    float height;
    float margin; ///< left free around the bar, at the window's sides and bottom
    float padding; ///< between the bar's edge and its items, on all sides
    float gap; ///< between two items; below 0 they overlap
    float indicatorWidth; ///< the mark of the active item, 0: as wide as the item
    float indicatorHeight, indicatorTop;
    float icon, iconTop;
    float labelTop, labelSize, labelLine;
    int labelWeight, labelWeightActive;
    bool beside; ///< the label at the right of the icon, and the bar as wide as its items
    float iconLeft, labelLeft, labelRight; ///< with `beside`: from the item's edges
};

/// Material's rail: its items one under another, measured as a bar's of which each would be the
/// height, the `gap` being between two of them
struct RailSpec
{
    float width;
    float padding; ///< above the first item and under the last
};

const RailSpec& railSpec();

/// `wide`: the window is not a phone's held upright (iOS puts the labels beside the icons)
const BottomBarSpec& bottomBarSpec(NavigationKit kit, bool wide);

/// The pane of a desktop
struct PaneSpec
{
    float itemHeight;
    float itemMarginSides, itemMarginTop; ///< around an item, the second above and below it
    float radius;
    float icon, iconColumn; ///< the icon's side, and the room it is centred in
    float labelLeft; ///< after the icon's room
    float labelAlone; ///< from the item's edge when it has no icon
    float labelRight, labelSize;
    float indicatorWidth, indicatorHeight, indicatorRadius; ///< the mark that goes from one item to another, 0 for none
    float separatorTop, separatorBottom; ///< above and below a rule of 1
    float separatorSides;
    float paddingTop; ///< above the first item's margin, below the last one's
    float edge; ///< the line at the pane's side, inside it
    float widthPercent, minWidth, maxWidth; ///< the pane's share of the window, 0: the profile's width
    float duration; ///< ms the indicator takes from one item to another
};

/// Of a kit for which isPane() is true
const PaneSpec& paneSpec(NavigationKit kit);

/// The pane of Windows in a window with no room for it (NavigationView's Compact mode): the icons
/// alone under a menu button, which opens the whole pane over the content
struct CompactPaneSpec
{
    float below; ///< the width of window from which the pane stays open
    float length, openLength;
    float button, buttonWidth, buttonIcon, buttonRadius;
    float buttonTop, buttonBottom; ///< above and below the button
    float radius; ///< the open pane's corners toward the content
    float openDuration, closeDuration;
};

/// nullptr for a kit whose pane does not fold
const CompactPaneSpec* compactPaneSpec(NavigationKit kit);

struct PaneIndicator
{
    float top, height;
};

/// The indicator `ms` after it left the item where its top was `from` for the
/// one where it will be `to`: it first stretches over both, then leaves the
/// first (NavigationView::PlayIndicatorAnimations).
PaneIndicator paneIndicatorAt(const PaneSpec& spec, float from, float to, float ms);

/// The `header = large-title` variant: iOS's navigation bar and the large
/// title under it, which leaves with the page
struct LargeTitleSpec
{
    float barHeight; ///< the row of buttons and the room under it
    float buttonRow; ///< the row, where the small title is centred
    float largeHeight; ///< what the large title adds under the bar
    float titleTop; ///< its line, from the bottom of the bar
    float titleLine, titleSize;
    int titleWeight;
    float inset; ///< from the sides
    float smallSize;
    int smallWeight;
};

const LargeTitleSpec& largeTitleSpec();

/// The page scrolled by `offset`: whether the large title is gone under the
/// bar, which then says the title
bool largeTitleHidden(const LargeTitleSpec& spec, float offset);

/// The `header = adwaita` and `header = breeze` variants: AdwHeaderBar in an
/// AdwToolbarView, and the tool bar over Kirigami's pages
struct HeaderBarSpec
{
    float height; ///< the line under it included
    float titleSize;
    int titleWeight;
    bool centred; ///< the title, in the whole of the bar while there is room
    float titleInset; ///< the title from the sides, or from what is beside it when `centred`
    float margin; ///< from the sides to the first button
    float gap; ///< between a button and what follows
    float button, buttonFill, buttonRadius, buttonIcon; ///< the way back: its room, what the pointer lights in it
    float line; ///< under the bar
    float dividerInset; ///< above and below the line between the pane's part and the page's, 0: the pane's own goes up
    float undershoot; ///< the shade over a page that has scrolled under the bar, 0 for none
    float titleDrop; ///< what brings a title to the native baseline: nanovg takes the middle of a line of 1 em, above the font's own
};

/// nullptr for a kit that has no such bar
const HeaderBarSpec* headerBarSpec(ControlKit kit);

struct HeaderTitlePlace
{
    float left, width;
};

/// Where a title `width` wide goes in the part of the bar from `left` to
/// `right`, with `start` and `end` taken at its sides (0: nothing there)
HeaderTitlePlace placeHeaderTitle(const HeaderBarSpec& spec, float left, float right, float start, float end, float width);

} // namespace aurore
