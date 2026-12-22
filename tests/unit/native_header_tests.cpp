// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The header bar of GNOME and KDE (docs/profiles.md, "Navigation"): their
// measures are checked against the guides by host_profile_reference; here,
// what a window makes of them: the two parts over a pane, the title, the way
// back with a mouse and a finger, the list that goes under, and a picture of
// each.

#include <cmath>
#include <cstdio>
#include <string>
#include <aurore.hpp>
#include <aurore/core/navigation.hpp>
#include <aurore/test/harness.hpp>

using aurore::test::Harness;

namespace
{

struct Desktop
{
    explicit Desktop(const char* id, aurore::ThemeVariant variant = aurore::ThemeVariant::LIGHT)
        : before(aurore::Application::getPlatform()->getThemeVariant())
    {
        aurore::Application::getPlatform()->setThemeVariant(variant);
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
    }
    ~Desktop()
    {
        aurore::Application::setSafeAreaOverride(nullptr);
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
        aurore::Application::getPlatform()->setThemeVariant(before);
    }
    aurore::ThemeVariant before;
};

bool near(float a, float b, float by = 1.01f)
{
    if (std::fabs(a - b) <= by)
        return true;
    std::fprintf(stderr, "  %g, %g was wanted\n", a, b);
    return false;
}

aurore::ScrollingFrame* makeList(const std::string& title, int rows = 30)
{
    auto* list = new aurore::ScrollingFrame();
    auto* box  = new aurore::Box(aurore::Axis::COLUMN);
    box->setPadding(24);
    for (int i = 0; i < rows; i++)
    {
        auto* cell = new aurore::DetailCell();
        cell->setText("Row " + std::to_string(i + 1));
        box->addView(cell);
    }
    list->setContentView(box);
    list->getAppletFrameItem()->title = title;
    return list;
}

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

aurore::TabFrame* makeTabs()
{
    auto* tabs = new aurore::TabFrame();
    for (const auto& [label, icon] : { std::pair("Home", "home"), std::pair("Library", "star"), std::pair("Search", "search") })
        tabs->addTab(label, icon, []
            {
            auto* list = makeList("");
            list->setId("list");
            return list; });
    tabs->getAppletFrameItem()->title = "Aurore";
    return tabs;
}

aurore::Label* labelOf(aurore::View* frame, const char* id)
{
    return dynamic_cast<aurore::Label*>(frame->getView(id));
}

const aurore::HeaderBarSpec& specOf(const std::string& id)
{
    return *aurore::headerBarSpec(id == "gnome" ? aurore::ControlKit::ADWAITA : aurore::ControlKit::BREEZE);
}

} // namespace

AURORE_TEST(bar_over_a_page)
{
    for (const std::string id : { "gnome", "kde" })
    {
        Harness h;
        Desktop desktop(id.c_str());
        auto* list  = makeList("Library");
        auto* frame = bareFrame(list);
        h.push(new aurore::Activity(frame));
        h.settle();
        const auto& spec       = specOf(id);
        aurore::Label* title   = labelOf(frame, "aurore/applet_frame/title_label");
        const aurore::Rect bar = frame->getHeader()->getFrame();
        AURORE_CHECK(frame->hasHeaderBar() && !frame->hasLargeTitle());
        AURORE_CHECK(near(bar.getHeight(), 46) && near(bar.getWidth(), frame->getWidth()) && near(list->getY(), 46));
        AURORE_CHECK(spec.centred ? near(title->getFrame().getMidX(), bar.getMidX()) : near(title->getX(), 18));
        AURORE_CHECK(near(title->getFrame().getMidY(), 23 + spec.titleDrop));
        // Nothing under this screen, nothing beside this page
        AURORE_CHECK(frame->getView("aurore/applet_frame/page_title")->getVisibility() != aurore::Visibility::VISIBLE);
        AURORE_CHECK((frame->getView("aurore/applet_frame/back")->getVisibility() == aurore::Visibility::VISIBLE) == (aurore::Application::getActivitiesStack().size() > 1));
    }
}

AURORE_TEST(bar_in_two_parts_over_a_pane)
{
    for (const std::string id : { "gnome", "kde" })
        for (const auto variant : { aurore::ThemeVariant::LIGHT, aurore::ThemeVariant::DARK })
        {
            Harness h;
            Desktop desktop(id.c_str(), variant);
            auto* tabs  = makeTabs();
            auto* frame = bareFrame(tabs);
            h.push(new aurore::Activity(frame));
            h.settle();
            auto* pane = dynamic_cast<aurore::Sidebar*>(tabs->getView("aurore/tab_frame/sidebar"));
            aurore::Application::giveFocus(pane->getItem(1));
            h.settle();
            const auto& spec     = specOf(id);
            aurore::Label* title = labelOf(frame, "aurore/applet_frame/title_label");
            aurore::Label* page  = labelOf(frame, "aurore/applet_frame/page_title");
            const float split = pane->getFrame().getMaxX(), right = frame->getHeader()->getFrame().getMaxX();
            AURORE_CHECK_EQ(title->getFullText(), std::string("Aurore"));
            AURORE_CHECK_EQ(page->getFullText(), std::string("Library"));
            AURORE_CHECK(page->getVisibility() == aurore::Visibility::VISIBLE);
            if (spec.centred)
                AURORE_CHECK(near(page->getFrame().getMidX(), (split + right) / 2));
            else
                AURORE_CHECK(near(page->getX(), split + 18));
            const std::string name = "native_header_" + id + (variant == aurore::ThemeVariant::DARK ? "_dark" : "");
            AURORE_CHECK(h.matchesReference(name));

            // The list goes under the bar: GNOME shades it, KDE has its line already
            dynamic_cast<aurore::ScrollingFrame*>(tabs->getView("list"))->setContentOffsetY(60, false);
            h.settle();
            AURORE_CHECK(h.matchesReference(name + "_scrolled"));

            // A title of the page's own goes before the tab's name
            tabs->getView("list")->getAppletFrameItem()->title = "Shelves";
            h.settle();
            AURORE_CHECK_EQ(page->getFullText(), std::string("Shelves"));
        }
}

AURORE_TEST(way_back_from_a_page)
{
    for (const std::string id : { "gnome", "kde" })
        for (const auto variant : { aurore::ThemeVariant::LIGHT, aurore::ThemeVariant::DARK })
        {
            Harness h;
            Desktop desktop(id.c_str(), variant);
            auto* first = makeList("Library");
            auto* frame = bareFrame(first);
            h.push(new aurore::Activity(frame));
            auto* second = makeList("Details");
            frame->pushContentView(second);
            h.settle();
            aurore::View* back = frame->getView("aurore/applet_frame/back");
            AURORE_CHECK(back->getVisibility() == aurore::Visibility::VISIBLE);
            AURORE_CHECK(near(back->getX(), 6) && near(back->getY(), 6) && near(back->getWidth(), 34));
            const std::string name = "native_header_" + id + (variant == aurore::ThemeVariant::DARK ? "_dark" : "") + "_back";
            AURORE_CHECK(h.matchesReference(name));

            // The pad goes over it
            AURORE_CHECK(h.focus() != back);
            h.tap(aurore::BUTTON_UP);
            AURORE_CHECK(h.focus() != back);

            const aurore::Rect at = back->getFrame();
            h.mouseMove(at.getMidX(), at.getMidY());
            h.settle();
            AURORE_CHECK(h.matchesReference(name + "_hover"));
            h.touchDown(at.getMidX(), at.getMidY());
            h.step(2);
            h.touchUp();
            h.settle();
            AURORE_CHECK(frame->getContentView() == first);
            AURORE_CHECK_EQ(labelOf(frame, "aurore/applet_frame/title_label")->getFullText(), std::string("Library"));
        }
}

AURORE_TEST(way_back_does_what_the_page_says)
{
    Harness h;
    Desktop desktop("gnome");
    auto* first = makeList("Library");
    auto* frame = bareFrame(first);
    h.push(new aurore::Activity(frame));
    auto* second = makeList("Details");
    int asked    = 0;
    second->registerAction("Back", aurore::BUTTON_B, [&asked](aurore::View*)
        { asked++; return true; });
    frame->pushContentView(second);
    h.settle();
    const aurore::Rect at = frame->getView("aurore/applet_frame/back")->getFrame();
    h.touchDown(at.getMidX(), at.getMidY());
    h.step(2);
    h.touchUp();
    h.settle();
    AURORE_CHECK_EQ(asked, 1);
    AURORE_CHECK(frame->getContentView() == second);
}

// Plasma's bar takes the window's colours when another window is in front
AURORE_TEST(bar_of_kde_fades_behind_another_window)
{
    for (const auto variant : { aurore::ThemeVariant::LIGHT, aurore::ThemeVariant::DARK })
    {
        Harness h;
        Desktop desktop("kde", variant);
        auto* tabs  = makeTabs();
        auto* frame = bareFrame(tabs);
        h.push(new aurore::Activity(frame));
        h.settle();
        AURORE_CHECK(aurore::Application::isWindowFocused());
        const bool dark  = variant == aurore::ThemeVariant::DARK;
        const float edge = tabs->getView("aurore/tab_frame/sidebar")->getFrame().getMaxX();
        const auto is    = [&h](float x, float y, int rgb)
        {
            const auto image = h.screenshot();
            const auto pixel = image.at((int)x, (int)y);
            return pixel[0] == (rgb >> 16) && pixel[1] == ((rgb >> 8) & 0xff) && pixel[2] == (rgb & 0xff);
        };
        AURORE_CHECK(is(edge + 4, 4, dark ? 0x292c30 : 0xdee0e2));
        AURORE_CHECK(is(edge + 4, 45, dark ? 0x4e5359 : 0xb5b9bd));
        aurore::Application::getWindowFocusChangedEvent()->fire(false);
        h.settle();
        AURORE_CHECK(!aurore::Application::isWindowFocused());
        AURORE_CHECK(is(edge + 4, 4, dark ? 0x202326 : 0xeff0f1));
        AURORE_CHECK(is(edge + 4, 45, dark ? 0x474c51 : 0xc2c5c9));
        AURORE_CHECK(is(edge - 1, 300, dark ? 0x474c51 : 0xc2c5c9));
        aurore::Application::getWindowFocusChangedEvent()->fire(true);
        h.settle();
        AURORE_CHECK(is(edge + 4, 4, dark ? 0x292c30 : 0xdee0e2));
    }
}

AURORE_TEST(way_back_from_a_screen)
{
    Harness h;
    Desktop desktop("kde");
    h.push(new aurore::Activity(bareFrame(makeList("Library"))));
    h.settle();
    const size_t under = aurore::Application::getActivitiesStack().size();
    auto* frame        = bareFrame(makeList("Details"));
    h.push(new aurore::Activity(frame));
    h.settle();
    aurore::View* back = frame->getView("aurore/applet_frame/back");
    AURORE_CHECK(back->getVisibility() == aurore::Visibility::VISIBLE);
    const aurore::Rect at = back->getFrame();
    h.touchDown(at.getMidX(), at.getMidY());
    h.step(2);
    h.touchUp();
    h.settle();
    AURORE_CHECK_EQ(aurore::Application::getActivitiesStack().size(), under);
}

AURORE_TEST(title_keeps_clear_of_what_is_beside_it)
{
    for (const std::string id : { "gnome", "kde" })
    {
        Harness h;
        Desktop desktop(id.c_str());
        auto* frame = bareFrame(makeList("A very long title that no bar of this window has the room to show whole, however wide it is made to be by its user"));
        auto* tools = new aurore::Box();
        tools->setDimensions(300, 34);
        frame->getHeader()->addView(tools);
        h.push(new aurore::Activity(frame));
        h.settle();
        aurore::Label* title = labelOf(frame, "aurore/applet_frame/title_label");
        AURORE_CHECK(near(tools->getFrame().getMaxX(), frame->getHeader()->getFrame().getMaxX() - 6));
        AURORE_CHECK(title->getFrame().getMaxX() <= tools->getX() - specOf(id).gap + 1);
    }
}

AURORE_TEST(bar_grows_into_the_safe_area)
{
    Harness h;
    Desktop desktop("kde");
    const aurore::Insets notch { 30, 0, 0, 0 };
    aurore::Application::setSafeAreaOverride(&notch);
    auto* list  = makeList("Library");
    auto* frame = bareFrame(list);
    h.push(new aurore::Activity(frame));
    h.settle();
    AURORE_CHECK(near(list->getY(), 76));
    AURORE_CHECK(near(labelOf(frame, "aurore/applet_frame/title_label")->getFrame().getMidY(), 53 + specOf("kde").titleDrop));
}

// Under a page that nothing can hold the focus in, the focus stays in the page below
AURORE_TEST(pages_under_the_last_one_go_with_their_frame)
{
    Harness h;
    Desktop desktop("gnome");
    h.push(new aurore::Activity(bareFrame(makeList("Home"))));
    h.settle();
    auto* list  = makeList("Library");
    auto* frame = bareFrame(new aurore::Box());
    frame->pushContentView(list);
    h.push(new aurore::Activity(frame));
    h.settle();
    aurore::Application::giveFocus(list);
    AURORE_CHECK(aurore::Application::getCurrentFocus() != nullptr);
    const std::weak_ptr<void> alive = list->aliveToken();
    frame->pushContentView(new aurore::Box(aurore::Axis::COLUMN));
    h.settle();
    AURORE_CHECK(!alive.expired());
    AURORE_CHECK(aurore::Application::popActivity(aurore::TransitionAnimation::NONE));
    h.settle();
    AURORE_CHECK(alive.expired());
    h.push(new aurore::Activity(bareFrame(makeList("Saved"))));
    h.settle();
    AURORE_CHECK(aurore::Application::getCurrentFocus() != nullptr);
}

AURORE_TEST(a_kit_gets_the_regular_header_back)
{
    Harness h;
    Desktop desktop("gnome");
    auto* frame = bareFrame(makeList("Library"));
    frame->useRegularHeader();
    h.push(new aurore::Activity(frame));
    h.settle();
    AURORE_CHECK(!frame->hasHeaderBar());
    AURORE_CHECK(frame->getView("aurore/applet_frame/back") == nullptr);
    AURORE_CHECK(near(frame->getHeader()->getHeight(), aurore::Application::getStyle()["aurore/applet_frame/header_height"]));
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
