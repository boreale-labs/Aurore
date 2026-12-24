// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <functional>
#include <map>
#include <aurore/core/bind.hpp>
#include <aurore/views/applet_frame.hpp>
#include <aurore/views/sidebar.hpp>

namespace aurore
{

typedef std::function<View*(void)> TabViewCreator;

// An applet frame containing a sidebar on the left with multiple tabs which content is showing on the right
// (or a bar above or under the content: the profile's `sidebar` variant, sidebar.hpp).
// Only one tab is kept in memory at all times : when switching, the current tab is freed before the the new one is instantiated.
class TabFrame : public Box
{
  public:
    TabFrame();

    void handleXMLElement(tinyxml2::XMLElement* element) override;

    void addTab(std::string label, TabViewCreator creator);
    /// The same with an icon, for the platforms' own forms (SidebarItem::setIcon;
    /// `icon` in XML): Android's bar and iOS's want one
    void addTab(std::string label, const std::string& icon, TabViewCreator creator);
    void focusTab(int position);
    void clearTabs();
    void addSeparator();

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

    /**
     * When on, a tab's content is kept once made rather than freed when
     * another tab is shown: coming back to it finds its scroll and focus as
     * left, without making it again. Off by default (one tab in memory).
     */
    void setKeepTabs(bool keep);

    /**
     * Back to the plain list on the left, whatever the profile's `sidebar`
     * says: for a kit that dresses the sidebar itself, as Cadran does.
     */
    void useList();

    SafeAreaEdges getBarEdges() override;
    void onWindowSizeChanged() override;
    View* hitTest(Point point) override;
    void onChildFocusGained(View* directChild, View* focusedView) override;

    ~TabFrame();

    static View* create();

  private:
    AURORE_BIND(Sidebar, sidebar, "aurore/tab_frame/sidebar");

    View* activeTab = nullptr;
    bool keepTabs   = false;
    int tabCount    = 0;
    std::map<int, View*> keptTabs;

    /// What takes the clicks beside an open pane, and closes it (Sidebar::setPaneOpen)
    View* dismissLayer = nullptr;

    void freeKeptTabs();
    /// Before the sidebar when that is a bar at the bottom, else after it
    void addTabContent(View* content);
    void placeBar();
    /// The tab shown at its place again once the sidebar changed of form
    void orderContent();
    /// The back of what holds this frame (the screen's), told what was touched;
    /// false when nothing there answers
    bool goBackAbove(View* touched);

  protected:
    SafeAreaEdges appliedSafeArea(SafeAreaEdges reach) override;
    SafeAreaEdges childSafeAreaReach(View* child, SafeAreaEdges reach, SafeAreaEdges applied) override;
};

} // namespace aurore
