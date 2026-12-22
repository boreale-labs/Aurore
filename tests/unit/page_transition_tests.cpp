// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Pages and dialogs that move as the profile's platform does: what is on the
// screen during the movement, and that everything is back in place after it,
// whatever interrupts it.

#include <aurore.hpp>
#include <aurore/core/page_transition.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <cmath>

using aurore::Application;
using aurore::PageTransition;
using aurore::test::Harness;

namespace
{

aurore::Activity* page(const std::string& id)
{
    return new aurore::Activity(aurore::View::createFromXMLString(
        "<aurore:Box width=\"auto\" height=\"auto\" axis=\"column\" padding=\"40\" backgroundColor=\"@theme/aurore/background\">"
        "<aurore:Button id=\""
        + id + "\" text=\"" + id + "\" width=\"200\"/></aurore:Box>"));
}

void useProfile(Harness& h, const char* id, std::optional<float> scale = std::nullopt)
{
    aurore::SystemAppearance appearance;
    appearance.motionScale = scale;
    h.platform()->setSystemAppearance(appearance);
    Application::setUserProfile(id);
    Application::refreshProfile();
}

size_t depth() { return Application::getActivitiesStack().size(); }

// The page as it is at rest: in place, opaque, alone
void checkAtRest(Harness& h, aurore::Activity* top)
{
    AURORE_CHECK(!PageTransition::isRunning());
    AURORE_CHECK(Application::getActivitiesStack().back() == top);
    AURORE_CHECK(!top->isTranslucent());
    AURORE_CHECK(top->getContentView()->getX() == 0.0f && top->getContentView()->getY() == 0.0f);
    AURORE_CHECK(top->getContentView()->getAlpha() == 1.0f);
    // Inputs are back
    int clicks   = 0;
    auto* button = dynamic_cast<aurore::Button*>(Application::getCurrentFocus());
    AURORE_CHECK(button != nullptr);
    if (!button)
        return;
    button->registerClickAction([&clicks](aurore::View*)
        { clicks++; return true; });
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK_EQ(clicks, 1);
    button->registerClickAction([](aurore::View*)
        { return true; });
}

const char* PROFILES[] = { "windows", "ios", "android", "gnome", "kde", "switch" };

aurore::Dialog* openDialog()
{
    auto* dialog = new aurore::Dialog("A question");
    dialog->addButton("OK", [] {});
    dialog->open();
    return dialog;
}

} // namespace

AURORE_TEST(pages_come_and_go_on_every_native_profile)
{
    for (const char* profile : PROFILES)
    {
        Harness h;
        useProfile(h, profile);
        aurore::Activity* first  = page("first");
        aurore::Activity* second = page("second");
        h.push(first);
        h.settle();
        Application::pushActivity(second);
        AURORE_CHECK(PageTransition::isRunning());
        h.advance(60);
        // Both pages are drawn, and the page that arrives is not there yet
        AURORE_CHECK(second->isTranslucent());
        aurore::View* top = second->getContentView();
        AURORE_CHECK(top->getX() > 0 || top->getY() > 0 || top->getAlpha() < 1);
        h.settle();
        checkAtRest(h, second);
        AURORE_CHECK(first->getContentView()->getX() == 0.0f && first->getContentView()->getAlpha() == 1.0f);

        bool popped = false;
        AURORE_CHECK(Application::popActivity(aurore::TransitionAnimation::FADE, [&popped]
            { popped = true; }));
        h.advance(60);
        AURORE_CHECK(!popped);
        AURORE_CHECK_EQ(depth(), (size_t)2);
        h.settle();
        AURORE_CHECK(popped);
        AURORE_CHECK_EQ(depth(), (size_t)1);
        checkAtRest(h, first);
    }
}

AURORE_TEST(the_neutral_profile_still_fades)
{
    Harness h;
    h.push(page("first"));
    h.settle();
    aurore::Activity* second = page("second");
    Application::pushActivity(second);
    AURORE_CHECK(!PageTransition::isRunning());
    h.advance(60);
    AURORE_CHECK(second->getContentView()->getX() == 0.0f);
    AURORE_CHECK(second->getContentView()->getAlpha() > 0.0f && second->getContentView()->getAlpha() < 1.0f);
    h.settle();
    checkAtRest(h, second);
}

AURORE_TEST(a_transition_asked_for_none_or_reduced_does_not_move)
{
    Harness h;
    useProfile(h, "ios");
    h.push(page("first"));
    Application::pushActivity(page("second"), aurore::TransitionAnimation::NONE);
    AURORE_CHECK(!PageTransition::isRunning());
    useProfile(h, "ios", 0.0f); // the system asks for no movement
    aurore::Activity* third = page("third");
    Application::pushActivity(third);
    AURORE_CHECK(!PageTransition::isRunning());
    aurore::Dialog* dialog = openDialog();
    h.step(2);
    AURORE_CHECK(dialog->getAppletFrame()->getAlpha() == 1.0f);
    dialog->close();
    h.settle();
    checkAtRest(h, third);
}

AURORE_TEST(the_systems_speed_stretches_a_transition)
{
    Harness h;
    useProfile(h, "android", 2.0f);
    h.push(page("first"));
    Application::pushActivity(page("second"));
    AURORE_CHECK_EQ(PageTransition::duration(), 900.0f);
    h.settle();
}

AURORE_TEST(a_navigation_during_another_ends_it_first)
{
    Harness h;
    useProfile(h, "gnome");
    aurore::Activity *first = page("first"), *second = page("second"), *third = page("third");
    h.push(first);
    Application::pushActivity(second);
    h.advance(50);
    Application::pushActivity(third); // over a page still arriving
    AURORE_CHECK(second->getContentView()->getX() <= 0.0f);
    h.settle();
    checkAtRest(h, third);
    AURORE_CHECK_EQ(depth(), (size_t)3);
    int popped = 0;
    Application::popActivity(aurore::TransitionAnimation::FADE, [&popped]
        { popped++; });
    h.advance(50);
    Application::popActivity(aurore::TransitionAnimation::FADE, [&popped]
        { popped++; }); // one page each
    h.settle();
    AURORE_CHECK_EQ(popped, 2);
    AURORE_CHECK_EQ(depth(), (size_t)1);
    checkAtRest(h, first);
}

AURORE_TEST(a_replaced_page_leaves_under_the_new_one)
{
    for (const char* profile : PROFILES)
    {
        Harness h;
        useProfile(h, profile);
        h.push(page("first"));
        Application::pushActivity(page("second"));
        h.settle();
        aurore::Activity* third = page("third");
        Application::replaceActivity(third);
        h.advance(60);
        AURORE_CHECK(PageTransition::isRunning());
        h.settle();
        h.advance(100);
        AURORE_CHECK_EQ(depth(), (size_t)2);
        checkAtRest(h, third);
    }
}

AURORE_TEST(an_overlay_does_not_move_the_page)
{
    Harness h;
    useProfile(h, "ios");
    aurore::Activity* first = page("first");
    h.push(first);
    openDialog();
    AURORE_CHECK(!PageTransition::isRunning());
    h.advance(60);
    AURORE_CHECK(first->getContentView()->getX() == 0.0f);
    h.settle();
}

AURORE_TEST(a_sheet_slides_from_its_edge)
{
    for (const char* profile : { "ios" })
    {
        Harness h;
        useProfile(h, profile);
        aurore::Activity* first = page("first");
        h.push(first);
        aurore::Dialog* dialog = openDialog();
        aurore::View* sheet    = dialog->getAppletFrame();
        h.advance(50);
        const float moving = sheet->getY(), backdrop = dialog->getBackgroundColor().a;
        // The sheet is opaque, only the backdrop fades
        AURORE_CHECK(sheet->getAlpha() == 1.0f);
        h.settle();
        const float rest = sheet->getY(), full = dialog->getBackgroundColor().a;
        AURORE_CHECK(moving > rest);
        AURORE_CHECK(backdrop > 0.0f && backdrop < full);
        dialog->close();
        h.advance(50);
        AURORE_CHECK(std::fabs(sheet->getY() - rest) > 1.0f);
        h.settle();
        checkAtRest(h, first);
    }
}

AURORE_TEST(a_macos_sheet_drops_a_little_while_it_fades)
{
    Harness h;
    useProfile(h, "macos");
    aurore::Activity* first = page("first");
    h.push(first);
    aurore::Dialog* dialog = openDialog();
    aurore::View* sheet    = dialog->getAppletFrame();
    h.advance(50);
    AURORE_CHECK(sheet->getY() < 0.0f && sheet->getY() > -28.0f);
    AURORE_CHECK(sheet->getAlpha() > 0.0f && sheet->getAlpha() < 1.0f);
    h.settle();
    AURORE_CHECK(sheet->getY() == 0.0f && sheet->getAlpha() == 1.0f);
    dialog->close();
    h.settle();
    checkAtRest(h, first);
}

AURORE_TEST(macos_pages_change_at_once)
{
    Harness h;
    useProfile(h, "macos");
    aurore::Activity *first = page("first"), *second = page("second"), *third = page("third");
    h.push(first);
    Application::pushActivity(second);
    AURORE_CHECK(!PageTransition::isRunning());
    h.step(2);
    AURORE_CHECK(second->getContentView()->getAlpha() == 1.0f);
    Application::replaceActivity(third);
    h.step(2);
    AURORE_CHECK(third->getContentView()->getAlpha() == 1.0f);
    Application::popActivity();
    h.step(2);
    AURORE_CHECK_EQ(depth(), (size_t)1);
    h.settle();
    checkAtRest(h, first);
}

AURORE_TEST(a_card_comes_from_the_scale_or_the_offset_of_its_platform)
{
    struct Case
    {
        const char* profile;
        float scale;
        bool rises;
    };
    for (const Case& c : { Case { "windows", 1.05f, false }, Case { "gnome", 0.8f, false }, Case { "kde", 1.0f, true } })
    {
        Harness h;
        useProfile(h, c.profile);
        aurore::Activity* first = page("first");
        h.push(first);
        aurore::Dialog* dialog = openDialog();
        aurore::View* card     = dialog->getAppletFrame();
        AURORE_CHECK(std::fabs(card->getScaleX() - c.scale) < 0.001f);
        AURORE_CHECK(dialog->getAlpha() == 0.0f);
        const float start = card->getY();
        h.settle();
        AURORE_CHECK(card->getScaleX() == 1.0f && dialog->getAlpha() == 1.0f);
        AURORE_CHECK((start > card->getY() + 30) == c.rises);
        dialog->close();
        h.settle();
        checkAtRest(h, first);
    }
}

AURORE_TEST(an_android_dialog_leaves_by_the_other_side)
{
    Harness h;
    useProfile(h, "android");
    aurore::Activity* first = page("first");
    h.push(first);
    aurore::Dialog* dialog = openDialog();
    aurore::View* card     = dialog->getAppletFrame();
    const float start      = card->getY();
    h.advance(100);
    AURORE_CHECK(card->getY() < start && dialog->getAlpha() > 0.0f && dialog->getAlpha() < 1.0f);
    h.settle();
    const float rest = card->getY();
    AURORE_CHECK(std::fabs(start - rest - 20.0f) < 0.6f);
    dialog->close();
    h.advance(100);
    AURORE_CHECK_EQ(depth(), (size_t)2);
    AURORE_CHECK(card->getY() < rest - 2.0f && card->getY() > rest - 10.0f);
    h.settle();
    checkAtRest(h, first);
}

AURORE_TEST(a_dialog_closed_while_it_opens_gives_the_inputs_back)
{
    for (const char* profile : PROFILES)
    {
        Harness h;
        useProfile(h, profile);
        aurore::Activity* first = page("first");
        h.push(first);
        aurore::Dialog* dialog = openDialog();
        h.advance(40);
        bool closed = false;
        dialog->close([&closed]
            { closed = true; });
        h.settle();
        AURORE_CHECK(closed);
        AURORE_CHECK_EQ(depth(), (size_t)1);
        checkAtRest(h, first);
    }
}

AURORE_TEST(a_page_without_a_ground_hides_the_one_below)
{
    // No background of its own: during the slide the window's shows, never the page below
    Harness h;
    useProfile(h, "gnome");
    auto* below = new aurore::Box();
    below->setBackgroundColor(nvgRGB(255, 0, 0));
    h.push(new aurore::Activity(below));
    Application::pushActivity(new aurore::Activity(aurore::View::createFromXMLString("<aurore:Box id=\"bare\" width=\"auto\" height=\"auto\"/>")));
    h.advance(80);
    aurore::View* bare = h.find("bare");
    const float left   = bare->getX();
    AURORE_CHECK(left > 100 && left < Application::contentWidth - 100);
    aurore::test::Image image = h.screenshot();
    auto red                  = [&](float x)
    {
        const unsigned char* p = image.at((int)(x * image.width / Application::contentWidth), image.height / 2);
        return p[0] > 100 && p[1] < 40;
    };
    AURORE_CHECK(red(left / 2));
    AURORE_CHECK(!red(left + 50));
    h.settle();
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
