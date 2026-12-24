// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The platforms' own navigation (docs/profiles.md, "Navigation"): Android's
// bar and iOS's at the bottom, Windows' pane, iOS's large title. Their
// measures are checked against the guides by host_profile_reference; here,
// what a window makes of them: the places, the focus, the safe area, the
// scroll, and one picture of each.

#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/core/navigation.hpp>
#include <aurore/test/harness.hpp>

using aurore::test::Harness;

namespace
{

struct Variant
{
    explicit Variant(const std::string& slots)
    {
        static int count     = 0;
        const std::string id = "t-navigation-" + std::to_string(count++);
        aurore::Application::registerProfile("schema = 1\ninherit = builtin:boreale\n[profile]\nid = " + id + "\n[components]\n" + slots + "\n");
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
    }
    ~Variant()
    {
        aurore::Application::setSafeAreaOverride(nullptr);
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
};

const char* const TABS[][2] = { { "Home", "home" }, { "Library", "star" }, { "Shared", "person" }, { "Search", "search" } };

aurore::TabFrame* makeTabs(bool icons = true)
{
    auto* tabs = new aurore::TabFrame();
    for (const auto& [label, icon] : TABS)
        tabs->addTab(label, icons ? icon : "", [label]
            {
            auto* box = new aurore::Box(aurore::Axis::COLUMN);
            box->setId("content");
            box->setPadding(40);
            auto* button = new aurore::Button();
            button->setText(label);
            button->setWidth(260);
            box->addView(button);
            return box; });
    return tabs;
}

aurore::Sidebar* sidebarOf(aurore::View* tabs)
{
    return dynamic_cast<aurore::Sidebar*>(tabs->getView("aurore/tab_frame/sidebar"));
}

// Within the rounding of the layout to whole pixels
bool near(float a, float b)
{
    if (std::fabs(a - b) <= 1.01f)
        return true;
    std::fprintf(stderr, "  %g, %g was wanted\n", a, b);
    return false;
}

// A phone held upright
aurore::test::Options phone()
{
    aurore::test::Options options;
    options.width  = 402;
    options.height = 700;
    return options;
}

struct DesignSize
{
    DesignSize() { set(402, 700); }
    ~DesignSize() { set(1280, 720); }
    static void set(int width, int height)
    {
        aurore::Application::ORIGINAL_WINDOW_WIDTH  = width;
        aurore::Application::ORIGINAL_WINDOW_HEIGHT = height;
    }
};

// A frame Cadran does not dress: it leaves alone the one that has its mark
aurore::AppletFrame* bareFrame(aurore::View* content)
{
    auto* frame = new aurore::AppletFrame(content);
    auto* mark  = new aurore::Box();
    mark->setId("cadran_mark");
    mark->setVisibility(aurore::Visibility::GONE);
    frame->getHeader()->addView(mark);
    return frame;
}

aurore::ScrollingFrame* makeList(int rows)
{
    auto* list = new aurore::ScrollingFrame();
    auto* box  = new aurore::Box(aurore::Axis::COLUMN);
    box->setId("rows");
    for (int i = 0; i < rows; i++)
    {
        auto* cell = new aurore::DetailCell();
        cell->setText("Row " + std::to_string(i + 1));
        box->addView(cell);
    }
    list->setContentView(box);
    list->getAppletFrameItem()->title = "Library";
    return list;
}

} // namespace

AURORE_TEST(navigation_bar_is_under_the_content)
{
    DesignSize size;
    Harness h(phone());
    Variant variant("sidebar = navigation-bar");
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    aurore::Sidebar* bar = sidebarOf(tabs);
    AURORE_CHECK(bar->isBottomBar());
    AURORE_CHECK(near(bar->getHeight(), 80) && near(bar->getFrame().getMaxY(), 700) && near(bar->getWidth(), 402));
    // Equal items, 8 apart
    for (int i = 1; i < 4; i++)
        AURORE_CHECK(near(bar->getItem(i)->getX() - bar->getItem(i - 1)->getFrame().getMaxX(), 8) && near(bar->getItem(i)->getWidth(), bar->getItem(0)->getWidth()));
    // The content ends where it begins
    AURORE_CHECK(near(tabs->getChildren().front()->getFrame().getMaxY(), bar->getY()));
    AURORE_CHECK(h.matchesReference("navigation_bar_material"));

    // Along the bar, then into the content above it, and back
    h.tap(aurore::BUTTON_RIGHT);
    AURORE_CHECK(h.focus() == bar->getItem(1) && bar->getItem(1)->isActive());
    h.tap(aurore::BUTTON_A);
    h.settle();
    AURORE_CHECK(dynamic_cast<aurore::Button*>(h.focus()) != nullptr);
    h.tap(aurore::BUTTON_DOWN);
    h.settle();
    AURORE_CHECK(h.focus() == bar->getItem(1));
}

// Where there is room for it, the same is a rail beside the content, and it follows the window
AURORE_TEST(navigation_bar_is_a_rail_in_a_large_window)
{
    Harness h;
    Variant variant("sidebar = navigation-bar");
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    aurore::Sidebar* bar = sidebarOf(tabs);
    auto content         = [tabs, bar]
    { return tabs->getChildren().front() == bar->getParent() || tabs->getChildren().front() == bar ? tabs->getChildren().back() : tabs->getChildren().front(); };
    AURORE_CHECK(!bar->isBottomBar());
    AURORE_CHECK(near(bar->getWidth(), 80) && near(bar->getHeight(), 720) && near(bar->getX(), 0));
    AURORE_CHECK(near(bar->getItem(0)->getY(), 4) && near(bar->getItem(0)->getHeight(), 56));
    AURORE_CHECK(near(bar->getItem(1)->getY() - bar->getItem(0)->getFrame().getMaxY(), 4));
    AURORE_CHECK(near(content()->getX(), 80) && near(content()->getFrame().getMaxX(), 1280));
    AURORE_CHECK(h.matchesReference("navigation_rail_material"));

    // Down the rail, into the content at its right, and back
    h.tap(aurore::BUTTON_DOWN);
    AURORE_CHECK(h.focus() == bar->getItem(1) && bar->getItem(1)->isActive());
    h.tap(aurore::BUTTON_RIGHT);
    h.settle();
    AURORE_CHECK(dynamic_cast<aurore::Button*>(h.focus()) != nullptr);
    h.tap(aurore::BUTTON_LEFT);
    h.settle();
    AURORE_CHECK(h.focus() == bar->getItem(1));

    // A window too low for it has the bar, and the tab stays where it was
    aurore::View* shown = content();
    h.resize(1280, 400);
    h.settle();
    AURORE_CHECK(bar->isBottomBar() && near(bar->getHeight(), 80) && near(bar->getFrame().getMaxY(), 400));
    AURORE_CHECK(near(shown->getFrame().getMaxY(), bar->getY()) && near(shown->getX(), 0));
    AURORE_CHECK(sidebarOf(tabs) == bar && content() == shown && bar->getItem(1)->isActive());
    h.resize(1280, 720);
    h.settle();
    AURORE_CHECK(!bar->isBottomBar() && near(bar->getWidth(), 80) && near(shown->getX(), 80));
}

AURORE_TEST(navigation_bar_grows_over_the_safe_area)
{
    DesignSize size;
    Harness h(phone());
    Variant variant("sidebar = navigation-bar");
    const aurore::Insets area { 30, 0, 24, 0 };
    aurore::Application::setSafeAreaOverride(&area);
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    aurore::Sidebar* bar = sidebarOf(tabs);
    AURORE_CHECK(near(bar->getHeight(), 104) && near(bar->getFrame().getMaxY(), 700));
    AURORE_CHECK(near(bar->getItem(0)->getFrame().getMaxY(), 700 - 24));

    // The same inside a frame whose footer is hidden
    auto* framed = makeTabs();
    auto* frame  = bareFrame(framed);
    frame->setFooterVisibility(aurore::Visibility::GONE);
    h.push(new aurore::Activity(frame));
    h.settle();
    AURORE_CHECK(near(sidebarOf(framed)->getFrame().getMaxY(), 700));
}

AURORE_TEST(tab_bar_floats_at_the_bottom)
{
    DesignSize size;
    Harness h(phone());
    Variant variant("sidebar = tab-bar-bottom");
    const aurore::Insets area { 59, 0, 34, 0 };
    aurore::Application::setSafeAreaOverride(&area);
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    aurore::Sidebar* bar = sidebarOf(tabs);
    // 21 from the window's edge whatever the safe area, 4 inside the capsule
    AURORE_CHECK(near(bar->getItem(0)->getX(), 25) && near(bar->getItem(3)->getFrame().getMaxX(), 402 - 25));
    AURORE_CHECK(near(bar->getItem(0)->getFrame().getMaxY(), 700 - 25) && near(bar->getItem(0)->getHeight(), 54));
    AURORE_CHECK(near(bar->getItem(0)->getFrame().getMaxX() - bar->getItem(1)->getX(), 7));
    AURORE_CHECK(h.matchesReference("navigation_tab_bar_uikit"));
    aurore::Application::giveFocus(bar->getItem(2));
    h.step(4);
    aurore::test::Image moving = h.screenshot();
    h.settle();
    AURORE_CHECK(aurore::test::compareImages(h.screenshot(), moving).differingPixels > 0);
}

AURORE_TEST(tab_bar_puts_its_labels_beside_on_a_wide_window)
{
    Harness h;
    Variant variant("sidebar = tab-bar-bottom");
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    aurore::Sidebar* bar = sidebarOf(tabs);
    AURORE_CHECK(near(bar->getItem(0)->getHeight(), 38));
    AURORE_CHECK(near(bar->getItem(0)->getX() + bar->getItem(3)->getFrame().getMaxX(), 1280)); // centred
    AURORE_CHECK(bar->getItem(0)->getX() > 200);
    AURORE_CHECK(h.matchesReference("navigation_tab_bar_uikit_wide"));
}

AURORE_TEST(navigation_view_marks_the_item)
{
    Harness h;
    Variant variant("sidebar = navigation-view");
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    aurore::Sidebar* pane = sidebarOf(tabs);
    AURORE_CHECK(!pane->isBottomBar());
    AURORE_CHECK(near(pane->getItem(0)->getX(), 4) && near(pane->getItem(0)->getWidth(), pane->getWidth() - 8));
    AURORE_CHECK(near(pane->getItem(1)->getY() - pane->getItem(0)->getY(), 40));
    AURORE_CHECK(h.matchesReference("navigation_pane_fluent"));
    aurore::Application::giveFocus(pane->getItem(1));
    AURORE_CHECK(pane->getItem(1)->isActive());
    h.step(13); // the mark over both
    AURORE_CHECK(h.matchesReference("navigation_pane_fluent_moving"));
    h.settle();
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK(dynamic_cast<aurore::Button*>(h.focus()) != nullptr);
}

AURORE_TEST(navigation_view_folds_in_a_narrow_window)
{
    aurore::test::Options options;
    options.width  = 800;
    options.height = 480;
    DesignSize back;
    DesignSize::set(800, 480);
    Harness h(options);
    Variant variant("sidebar = navigation-view");
    const aurore::CompactPaneSpec& spec = *aurore::compactPaneSpec(aurore::NavigationKit::FLUENT);
    auto* tabs                          = makeTabs();
    h.push(new aurore::Activity(tabs));
    AURORE_CHECK(h.settle()); // the focused item's label, out of sight, asks for no frame
    aurore::Sidebar* pane = sidebarOf(tabs);
    aurore::View* button  = tabs->getView("aurore/sidebar/pane_button");
    const auto content    = [&]()
    { return tabs->getView("content"); };
    AURORE_CHECK(pane->isCompact() && !pane->isPaneOpen() && button);
    AURORE_CHECK(near(pane->getWidth(), spec.length));
    AURORE_CHECK(near(button->getX(), 4) && near(button->getY(), spec.buttonTop) && near(button->getWidth(), spec.buttonWidth));
    AURORE_CHECK(near(pane->getItem(0)->getWidth(), spec.length - 8));
    AURORE_CHECK(h.focus() == pane->getItem(0)); // not the button
    AURORE_CHECK(content() && near(content()->getX(), spec.length));
    AURORE_CHECK(h.matchesReference("navigation_pane_fluent_compact"));

    // The menu button opens it over the content, which stays where it is
    const auto click = [&](float x, float y)
    {
        h.touchDown(x, y);
        h.step(2);
        h.touchUp();
        h.step(2);
    };
    click(button->getFrame().getMidX(), button->getFrame().getMidY());
    AURORE_CHECK(pane->isPaneOpen() && pane->getShownWidth() > spec.length && pane->getShownWidth() < spec.openLength);
    h.settle();
    AURORE_CHECK(near(pane->getShownWidth(), spec.openLength) && near(content()->getX(), spec.length));
    AURORE_CHECK(h.matchesReference("navigation_pane_fluent_compact_open"));

    // Beside it, a click closes it and goes no further
    click(700, 300);
    AURORE_CHECK(!pane->isPaneOpen());
    h.settle();
    AURORE_CHECK(!pane->isOverContent() && near(pane->getWidth(), spec.length) && near(content()->getX(), spec.length));

    // An item closes it, the one shown too
    for (int item : { 2, 2 })
    {
        pane->setPaneOpen(true);
        h.settle();
        click(200, pane->getItem(item)->getFrame().getMidY());
        AURORE_CHECK(!pane->isPaneOpen() && pane->getItem(item)->isActive());
        h.settle();
    }

    // The pad: up to the button, A opens, B closes, and into the content
    aurore::Application::giveFocus(pane->getItem(0));
    h.tap(aurore::BUTTON_NAV_UP); // the pad takes over from the mouse
    h.tap(aurore::BUTTON_NAV_UP);
    AURORE_CHECK(h.focus() == button && pane->getItem(0)->isActive());
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK(pane->isPaneOpen());
    h.tap(aurore::BUTTON_B);
    AURORE_CHECK(!pane->isPaneOpen() && h.focus() == button);
    h.tap(aurore::BUTTON_A);
    h.tap(aurore::BUTTON_NAV_DOWN);
    AURORE_CHECK(h.focus() == pane->getItem(0) && pane->isPaneOpen());
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK(dynamic_cast<aurore::Button*>(h.focus()) != nullptr && !pane->isPaneOpen());
    h.settle();

    // A kit that dresses the sidebar gets the whole list
    tabs->useList();
    h.settle();
    AURORE_CHECK(!pane->isCompact() && !tabs->getView("aurore/sidebar/pane_button"));
    AURORE_CHECK(near(pane->getWidth(), aurore::Application::getStyle()["aurore/tab_frame/sidebar_width"]));
}

// Without an icon a folded item would show nothing
AURORE_TEST(navigation_view_without_icons_stays_whole)
{
    aurore::test::Options options;
    options.width  = 800;
    options.height = 480;
    DesignSize back;
    DesignSize::set(800, 480);
    Harness h(options);
    Variant variant("sidebar = navigation-view");
    auto* tabs = makeTabs(false);
    h.push(new aurore::Activity(tabs));
    h.settle();
    AURORE_CHECK(!sidebarOf(tabs)->isCompact());
}

AURORE_TEST(panes_of_gnome_and_kde)
{
    for (const char* profile : { "gnome", "kde" })
    {
        Harness h;
        aurore::Application::forceProfile(profile);
        aurore::Application::refreshProfile();
        auto* tabs = makeTabs();
        h.push(new aurore::Activity(tabs));
        h.settle();
        aurore::Sidebar* pane = sidebarOf(tabs);
        pane->addSeparator();
        pane->addItem("About", "info", [](aurore::View*) {});
        h.settle();
        const aurore::PaneSpec& spec = aurore::paneSpec(pane->getNavigationKit());
        AURORE_CHECK(aurore::isPane(pane->getNavigationKit()) && !pane->isBottomBar());
        AURORE_CHECK(near(pane->getItem(0)->getX(), spec.itemMarginSides) && near(pane->getItem(0)->getY(), spec.paddingTop + spec.itemMarginTop));
        AURORE_CHECK(near(pane->getItem(1)->getY() - pane->getItem(0)->getY(), spec.itemHeight + spec.itemMarginTop * 2));
        // A quarter of the window, 280 at most, or the profile's width
        AURORE_CHECK(near(pane->getWidth(), spec.widthPercent > 0 ? 280 : aurore::Application::getStyle()["aurore/tab_frame/sidebar_width"]));
        aurore::Application::giveFocus(pane->getItem(1));
        h.settle();
        AURORE_CHECK(h.matchesReference(std::string("navigation_pane_") + profile));
        const aurore::Rect at = pane->getItem(2)->getFrame();
        h.mouseMove(at.getMidX(), at.getMidY());
        h.settle();
        AURORE_CHECK(h.matchesReference(std::string("navigation_pane_") + profile + "_hover"));
        // Out of the pane, and back to the plain list for a kit
        h.tap(aurore::BUTTON_LEFT); // the first key after the mouse only shows the focus
        aurore::Application::giveFocus(pane->getItem(1));
        h.tap(aurore::BUTTON_RIGHT);
        h.settle();
        AURORE_CHECK(dynamic_cast<aurore::Button*>(h.focus()) != nullptr);
        tabs->useList();
        h.settle();
        AURORE_CHECK(near(pane->getWidth(), aurore::Application::getStyle()["aurore/tab_frame/sidebar_width"]));
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
}

AURORE_TEST(labels_alone_when_there_is_no_icon)
{
    for (const char* form : { "navigation-bar", "tab-bar-bottom", "navigation-view", "navigation-sidebar", "global-drawer" })
    {
        // Material's is a bar in a narrow window only
        const bool narrow = std::string(form) == "navigation-bar";
        std::optional<DesignSize> size;
        if (narrow)
            size.emplace();
        Harness h(narrow ? phone() : aurore::test::Options {});
        Variant variant(std::string("sidebar = ") + form);
        auto* tabs = makeTabs(false);
        h.push(new aurore::Activity(tabs));
        h.settle();
        AURORE_CHECK(h.matchesReference(std::string("navigation_labels_") + form));
    }
}

AURORE_TEST(a_kit_that_dresses_the_sidebar_gets_the_list)
{
    Harness h;
    Variant variant("sidebar = navigation-bar\nheader = large-title");
    auto* tabs  = makeTabs();
    auto* frame = bareFrame(tabs);
    AURORE_CHECK(frame->hasLargeTitle());
    h.push(new aurore::Activity(frame));
    h.settle();
    tabs->useList();
    frame->useRegularHeader();
    h.settle();
    aurore::Sidebar* list = sidebarOf(tabs);
    aurore::Style style   = aurore::Application::getStyle();
    AURORE_CHECK(!list->isBottomBar() && !frame->hasLargeTitle());
    AURORE_CHECK(near(list->getWidth(), style["aurore/tab_frame/sidebar_width"]));
    AURORE_CHECK(near(list->getItem(0)->getHeight(), style["aurore/sidebar/item_height"]));
    AURORE_CHECK(near(frame->getHeader()->getHeight(), style["aurore/applet_frame/header_height"]));
    AURORE_CHECK(tabs->getChildren().front() == list);
    h.tap(aurore::BUTTON_RIGHT);
    AURORE_CHECK(dynamic_cast<aurore::Button*>(h.focus()) != nullptr);
    // To the same places as the plain ones, inside the item and the header too
    Variant plainVariant("sidebar = list");
    auto* plain = bareFrame(makeTabs());
    h.push(new aurore::Activity(plain));
    h.settle();
    for (const char* id : { "aurore/sidebar/item_accent", "aurore/sidebar/item_label", "aurore/applet_frame/title_label" })
    {
        const aurore::Rect ours = frame->getView(id)->getFrame(), theirs = plain->getView(id)->getFrame();
        AURORE_CHECK(near(ours.getMinX(), theirs.getMinX()) && near(ours.getMinY(), theirs.getMinY()));
        AURORE_CHECK(near(ours.getHeight(), theirs.getHeight()));
    }
}

AURORE_TEST(large_title_leaves_with_the_list)
{
    DesignSize size;
    Harness h(phone());
    Variant variant("header = large-title");
    auto* list  = makeList(30);
    auto* frame = bareFrame(list);
    h.push(new aurore::Activity(frame));
    h.settle();
    aurore::View* large = frame->getView("aurore/applet_frame/large_title");
    aurore::View* small = frame->getView("aurore/applet_frame/title_label");
    aurore::View* first = list->getView("rows");
    AURORE_CHECK(near(frame->getHeader()->getHeight(), 54) && near(list->getTopInset(), 52));
    AURORE_CHECK(near(large->getY(), 57) && near(large->getX(), 16));
    AURORE_CHECK(small->getAlpha() < 0.01f);
    AURORE_CHECK(near(first->getY(), 106));
    AURORE_CHECK(h.matchesReference("navigation_large_title"));

    // With the page, one for one
    list->setContentOffsetY(20, false);
    h.step(1);
    AURORE_CHECK(near(large->getY(), 37) && near(first->getY(), 86) && small->getAlpha() < 0.01f);
    list->setContentOffsetY(200, false);
    h.settle();
    AURORE_CHECK(small->getAlpha() > 0.99f);
    AURORE_CHECK(h.matchesReference("navigation_large_title_scrolled"));

    // The end of the list is its last row, no more
    list->setContentOffsetY(100000, false);
    h.settle();
    AURORE_CHECK(near(first->getFrame().getMaxY(), list->getFrame().getMaxY()));
}

AURORE_TEST(large_title_stays_over_a_page_that_does_not_scroll)
{
    DesignSize size;
    Harness h(phone());
    Variant variant("header = large-title");
    auto* page                        = new aurore::Box(aurore::Axis::COLUMN);
    page->getAppletFrameItem()->title = "About";
    auto* frame                       = bareFrame(page);
    h.push(new aurore::Activity(frame));
    h.settle();
    AURORE_CHECK(near(frame->getHeader()->getHeight(), 106));
    AURORE_CHECK(near(page->getY(), 106));

    // Another content, a list: the room goes into it, and back out
    auto* list = makeList(30);
    frame->pushContentView(list);
    h.settle();
    AURORE_CHECK(near(frame->getHeader()->getHeight(), 54) && near(list->getTopInset(), 52));
    frame->popContentView();
    h.settle();
    AURORE_CHECK(near(frame->getHeader()->getHeight(), 106));
}

AURORE_TEST(cadran_dresses_a_screen_as_it_does_without_the_forms)
{
    // Its rail and its header, whatever the profile's
    aurore::test::Image plain;
    for (const char* slots : { "toast = top-right", "sidebar = navigation-bar\nheader = large-title", "sidebar = tab-bar-bottom", "sidebar = navigation-view", "sidebar = navigation-sidebar", "sidebar = global-drawer" })
    {
        Harness h;
        Variant variant(slots);
        auto* tabs = makeTabs();
        h.push(new aurore::Activity(new aurore::AppletFrame(tabs)));
        h.settle();
        aurore::test::Image image = h.screenshot();
        if (plain.width == 0)
            plain = image;
        else
            AURORE_CHECK_EQ(aurore::test::compareImages(image, plain).differingPixels, 0);
    }
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}

namespace
{

// Every profile's own sidebar, as an app gets it, over a screen it must not
// fall back to by accident (an app's loading screen)
const char* const SIDEBAR_PROFILES[] = { "boreale", "horizon", "mosaique", "aurore", "switch", "3ds", "vita", "ps4", "windows", "gnome", "kde", "macos", "ios", "android", "web" };

struct Profile
{
    explicit Profile(const std::string& id)
    {
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
        chosen = aurore::Application::getProfileId() == id;
        if (!chosen)
            std::fprintf(stderr, "  no profile %s\n", id.c_str());
    }
    ~Profile()
    {
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
    bool chosen = false;
};

struct TabsOverAScreen
{
    aurore::Activity* below     = new aurore::Activity(new aurore::Box());
    aurore::TabFrame* tabs      = makeTabs();
    aurore::AppletFrame* frame  = new aurore::AppletFrame(tabs);
    aurore::Activity* tabScreen = new aurore::Activity(frame);

    explicit TabsOverAScreen(Harness& h)
    {
        h.push(below);
        h.push(tabScreen);
        h.settle();
    }

    aurore::View* content() { return tabs->getView("content"); }

    static bool within(aurore::View* view, aurore::View* box)
    {
        for (; view; view = view->hasParent() ? view->getParent() : nullptr)
            if (view == box)
                return true;
        return false;
    }

    // The focus in the tab, then a touch on its empty space
    void touchInTheTab(Harness& h)
    {
        aurore::Application::giveFocus(content());
        h.settle();
        const aurore::Rect at = content()->getFrame();
        h.tapAt(at.getMaxX() - 10, at.getMidY());
        h.settle();
        AURORE_CHECK(aurore::Application::getInputType() == aurore::InputType::TOUCH);
        AURORE_CHECK(within(h.focus(), content()));
    }
};

aurore::Hint* backHint(aurore::View* view)
{
    if (auto* hint = dynamic_cast<aurore::Hint*>(view))
        if (auto* label = dynamic_cast<aurore::Label*>(hint->getView("hint")); label && label->getFullText() == aurore::getStr("hints/back"))
            return hint;
    if (auto* box = dynamic_cast<aurore::Box*>(view))
        for (aurore::View* child : box->getChildren())
            if (aurore::Hint* found = backHint(child))
                return found;
    return nullptr;
}

} // namespace

AURORE_TEST(back_pressed_after_a_touch_goes_to_the_sidebar)
{
    Harness h;
    for (const char* id : SIDEBAR_PROFILES)
    {
        std::fprintf(stderr, "  %s\n", id);
        Profile profile(id);
        AURORE_CHECK(profile.chosen);
        TabsOverAScreen screen(h);
        screen.touchInTheTab(h);

        h.tap(aurore::BUTTON_B);
        h.settle();
        AURORE_CHECK(h.top() == screen.tabScreen);
        if (h.top() != screen.tabScreen)
            continue;
        AURORE_CHECK(TabsOverAScreen::within(h.focus(), sidebarOf(screen.tabs)));

        // From there, back closes the screen as before
        h.tap(aurore::BUTTON_B);
        h.settle();
        AURORE_CHECK(h.top() == screen.below);
    }
}

AURORE_TEST(back_touched_in_a_tab_is_the_screens_back)
{
    Harness h;
    for (const char* id : SIDEBAR_PROFILES)
    {
        std::fprintf(stderr, "  %s\n", id);
        Profile profile(id);
        AURORE_CHECK(profile.chosen);

        // A main screen with a back of its own (asking before it quits) keeps it
        int asked = 0;
        {
            TabsOverAScreen screen(h);
            screen.frame->registerAction("Exit", aurore::BUTTON_B, [&asked](aurore::View*)
                { return ++asked > 0; });
            screen.touchInTheTab(h);
            aurore::Hint* hint = backHint(screen.frame);
            AURORE_CHECK(hint != nullptr);
            if (hint)
                h.tapView(hint);
            h.settle();
            AURORE_CHECK_EQ(asked, 1);
            AURORE_CHECK(h.top() == screen.tabScreen);
        }

        // A page that can be closed is, by the first touch
        TabsOverAScreen page(h);
        page.touchInTheTab(h);
        aurore::Hint* hint = backHint(page.frame);
        AURORE_CHECK(hint != nullptr);
        if (hint)
            h.tapView(hint);
        h.settle();
        AURORE_CHECK(h.top() == page.below);

        // And by the button of a bar that has one
        TabsOverAScreen barred(h);
        aurore::View* back = barred.frame->getView("aurore/applet_frame/back");
        if (!back || back->getVisibility() != aurore::Visibility::VISIBLE)
            continue;
        barred.touchInTheTab(h);
        h.tapView(back);
        h.settle();
        AURORE_CHECK(h.top() == barred.below);
    }
}
