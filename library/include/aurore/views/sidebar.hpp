// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <functional>
#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/core/navigation.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/rectangle.hpp>
#include <aurore/views/scrolling_frame.hpp>
#include <aurore/views/state_layer.hpp>

namespace aurore
{

class SidebarItem;

class SidebarSeparator : public View
{
  public:
    SidebarSeparator();

    /// The rule of a platform's own pane (isPane()), else Aurore's
    void setPane(NavigationKit kit);

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  private:
    NavigationKit kit = NavigationKit::NONE;
};

class SidebarItemGroup
{
  public:
    void add(SidebarItem* item);
    void setActive(SidebarItem* item);
    void clear();

  private:
    std::vector<SidebarItem*> items;
};

class SidebarItem : public Box
{
  public:
    SidebarItem();

    void onFocusGained() override;
    void onFocusLost() override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

    void setGroup(SidebarItemGroup* group);

    void setLabel(std::string label);

    /// The icon the platforms' own forms show with the label (docs/profiles.md,
    /// "Navigation"): a name of the profile's icon set ("home", "settings"), or
    /// a Material code point. The other forms have no icon.
    void setIcon(const std::string& icon);

    /// Laid out again for the sidebar's form, `wide` being what bottomBarSpec() takes
    void setForm(const std::string& variant, bool wide = false);
    /// The icon alone, in a pane that is folded
    void setFolded(bool folded);
    bool hasIcon() const { return this->icon != nullptr; }
    /// Called when the item is clicked, tapped or validated, the active one too
    void setOnChosen(std::function<void()> chosen) { this->onChosen = std::move(chosen); }

    void setActive(bool active);
    bool isActive() const { return this->active; }

    GenericEvent* getActiveEvent();

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::TAB; }
    std::string getDefaultAccessibilityLabel() override { return this->label->getFullText(); }
    bool getDefaultAccessibilitySelected() override { return this->active; }

  private:
    AURORE_BIND(Rectangle, accent, "aurore/sidebar/item_accent");
    AURORE_BIND(Label, label, "aurore/sidebar/item_label");

    GenericEvent activeEvent;

    SidebarItemGroup* group;

    bool active = false;

    /// The sidebar's form: "" (list), "rail", "tabbar", or a platform's own
    std::string variant;
    NavigationKit kit = NavigationKit::NONE;
    bool wide         = false;
    Label* icon       = nullptr;
    bool folded       = false;
    std::function<void()> onChosen;

    StateLayer layer; ///< Material's hover and ripple, on the pill
    ControlTransition mark; ///< 0 to 1: the item becomes the active one, its own mark (Material)
    ControlTransition lit; ///< the same for its colours

    void dress(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);
};

/**
 * The profile's `sidebar` variant (docs/profiles.md): "list" (or none), the
 * column of labels beside the content; "rail", a narrow column of short,
 * centered labels; "tabbar", a row of tabs above the content; and the
 * platforms' own: "navigation-bar" (Android) and "tab-bar-bottom" (iOS), under
 * the content, "navigation-view" (Windows), "navigation-sidebar" (GNOME) and
 * "global-drawer" (KDE). Read when the sidebar and its items are made. Android's
 * bar is a rail beside the content in a large window, and changes with it.
 */
class Sidebar : public ScrollingFrame
{
  public:
    Sidebar();

    /**
     * Adds an item to this sidebar. The given callback will be called
     * when the item becomes active.
     */
    void addItem(std::string label, GenericEvent::Callback focusCallback);
    /// The same with an icon (SidebarItem::setIcon), "" for none
    void addItem(std::string label, const std::string& icon, GenericEvent::Callback focusCallback);

    SidebarItem* getItem(int position);
    /// The item whose content is shown, or nullptr
    SidebarItem* getActiveItem() { return this->activeItem(); }

    /**
     * Adds a separator to this sidebar.
     */
    void addSeparator();

    /**
     * Removes all items from sidebar.
     */
    void clearItems();

    /// The platform's own form it has, NONE for Aurore's
    NavigationKit getNavigationKit() const { return this->kit; }
    /// A bar under the content
    bool isBottomBar() const { return this->kit == NavigationKit::MATERIAL || this->kit == NavigationKit::UIKIT; }

    /// The height of a bar under the content, the safe area under it included
    float getBarHeight() const;

    /// Windows' pane with its icons alone (CompactPaneSpec): the window is narrow, and every item has an icon
    bool isCompact() const { return this->paneButton != nullptr; }
    /// The whole of a compact pane, over the content
    void setPaneOpen(bool open);
    bool isPaneOpen() const { return this->paneOpen; }
    /// It is open, or on its way: `width` of it shows, over the content
    bool isOverContent() const { return this->overContent; }
    float getShownWidth();
    /// Draws nothing until it is let go: the tab frame draws an open pane after the content
    void holdDrawing(bool hold) { this->held = hold; }

    /// Back to the plain list whatever the profile says: for a kit that
    /// dresses the sidebar itself (Cadran). See TabFrame::useList().
    void useList();

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;
    void onWindowSizeChanged() override;
    void applySafeArea(SafeAreaEdges reach) override;
    View* hitTest(Point point) override;

    static View* create();

  private:
    class PaneButton;

    SidebarItemGroup group;

    Box* contentBox;

    PaneButton* paneButton = nullptr; ///< while it is compact, the first in contentBox
    bool paneOpen = false, overContent = false, held = false;
    Animatable paneWidth = 0.0f; ///< of a compact pane
    void updateCompact();
    /// The widths and the items as the pane is, folded or not
    void layOutCompact();
    void drawOpenPane(NVGcontext* vg, float x, float y, float height, FrameContext* ctx);

    std::string variant; ///< the profile's
    std::string form; ///< what it is in this window (navigationFormIn())
    NavigationKit kit = NavigationKit::NONE;
    bool horizontal   = false; ///< items in a row, no separators
    bool wide         = false;
    float bottomInset = 0; ///< the safe area under a bar at the bottom

    // The mark that goes from one item to another (iOS, Windows)
    SidebarItem *marked = nullptr, *markedBefore = nullptr;
    ControlTransition travel;
    float fromLeft = 0, fromWidth = 0; ///< iOS: where it left from, in the sidebar

    void applyForm();
    void spaceItem(SidebarItem* item);
    SidebarItem* activeItem();
    /// The mark leaves for the active item when it is another one
    void followActive(float x);
    void drawBar(NVGcontext* vg, float x, float y, float width, FrameContext* ctx);
    /// GNOME's and KDE's: its surface and the line at its side
    void drawPane(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);
    void drawPaneIndicator(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);
};

} // namespace aurore
