// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The platform's own scrolling in the running library (`[scroll]` of a
// profile, views/native_scroll.hpp): the wheel, the edges, the flings and the
// bar of a ScrollingFrame and a HScrollingFrame. A profile without the section
// scrolls as before.

#include <aurore.hpp>
#include <aurore/core/scroll_physics.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>
#include <aurore/views/native_scroll.hpp>

#include <cmath>

using aurore::Application;
using aurore::test::Harness;

namespace
{

// The frame's own parts, as a subclass sees them
class Frame : public aurore::ScrollingFrame
{
  public:
    aurore::NativeScroll* scroll() { return this->native.get(); }
    float shown() { return this->getY() - this->contentView->getY(); }
    float usualBar() { return this->scrollingIndicator->getAlpha(); }
};

constexpr float CONTENT = 3000.0f;

Frame* pushFrame(Harness& h, const char* profile, float content = CONTENT, std::optional<float> wheelLines = std::nullopt)
{
    aurore::SystemAppearance appearance;
    appearance.wheelLines = wheelLines;
    h.platform()->setSystemAppearance(appearance);
    Application::setUserProfile(profile);
    Application::refreshProfile();

    auto* frame = new Frame();
    auto* tall  = new aurore::Rectangle();
    tall->setHeight(content);
    frame->setContentView(tall);
    h.push(new aurore::Activity(frame));
    h.settle();
    return frame;
}

// One event of the wheel, in notches (down is below 0), and one frame
void notch(Harness& h, float notches)
{
    h.platform()->getHeadlessInput()->scroll(aurore::Point(0, notches * 30.0f));
    h.step(1);
}

void drag(Harness& h, float from, float to, int steps = 10)
{
    h.touchDown(400, from);
    h.step(1);
    for (int i = 1; i <= steps; i++)
    {
        h.touchMove(400, from + (to - from) * i / steps);
        h.step(1);
    }
}

} // namespace

AURORE_TEST(a_notch_of_the_wheel_goes_as_far_as_on_the_platform)
{
    struct
    {
        const char* profile;
        std::optional<float> lines;
        float px;
    } cases[] = {
        { "windows", std::nullopt, 48.0f }, // 3 lines of 16
        { "windows", 5.0f, 80.0f },
        { "windows", 0.0f, 0.0f }, // a page: the view's height, below
        { "kde", std::nullopt, 60.0f },
        { "kde", 1.0f, 20.0f },
        { "android", 7.0f, 64.0f }, // whatever the lines
        { "macos", std::nullopt, 10.0f },
    };
    for (const auto& c : cases)
    {
        Harness h;
        Frame* frame = pushFrame(h, c.profile, CONTENT, c.lines);
        notch(h, -1);
        h.settle();
        const float want = c.px > 0.0f ? c.px : frame->getHeight();
        AURORE_CHECK(std::fabs(frame->getContentOffsetY() - want) < 0.01f);
        // The smoothed pixels that follow on some platforms add nothing
        h.advance(300);
        AURORE_CHECK(std::fabs(frame->getContentOffsetY() - want) < 0.01f);
    }
    // GTK: the page to the power 2/3
    Harness h;
    Frame* frame = pushFrame(h, "gnome");
    notch(h, -1);
    AURORE_CHECK(std::fabs(frame->getContentOffsetY() - std::pow(frame->getHeight(), 0.6667f)) < 0.01f);
}

AURORE_TEST(notches_add_up_while_the_wheel_animates)
{
    Harness h;
    Frame* frame = pushFrame(h, "kde");
    notch(h, -1);
    notch(h, -1);
    AURORE_CHECK(frame->getContentOffsetY() > 0.0f && frame->getContentOffsetY() < 60.0f); // on its way
    notch(h, -1);
    h.settle();
    AURORE_CHECK(std::fabs(frame->getContentOffsetY() - 180.0f) < 0.01f);
    // With no movement wanted, at once
    Application::setReduceMotion(true);
    notch(h, 1);
    AURORE_CHECK(std::fabs(frame->getContentOffsetY() - 120.0f) < 0.01f);
    Application::setReduceMotion(false);
}

AURORE_TEST(a_profile_without_scroll_is_as_before)
{
    for (const char* profile : { "switch", "web", "" })
    {
        Harness h;
        Frame* frame = pushFrame(h, profile);
        AURORE_CHECK(!aurore::NativeScroll::active());
        notch(h, -1);
        AURORE_CHECK_EQ(frame->getContentOffsetY(), 30.0f);
        AURORE_CHECK(frame->usualBar() > 0.0f || (h.step(1), frame->usualBar() > 0.0f));
        frame->setContentOffsetY(0, false);
        drag(h, 100, 340);
        AURORE_CHECK(std::fabs(frame->shown() + 0.35f * 216.0f) < 0.5f); // the usual resistance, from the first 24 px
        AURORE_CHECK(frame->scroll() == nullptr);
        h.touchUp();
        h.settle();
        AURORE_CHECK_EQ(frame->shown(), 0.0f);
    }
}

AURORE_TEST(a_rubber_edge_follows_the_finger_then_comes_back)
{
    for (const char* profile : { "ios", "macos" })
    {
        Harness h;
        Frame* frame = pushFrame(h, profile);
        drag(h, 100, 340);
        const float view = frame->getHeight();
        const float pull = 216.0f; // the drag is known after its first 24 px
        AURORE_CHECK(std::fabs(-frame->shown() - (1.0f - 1.0f / (pull * 0.55f / view + 1.0f)) * view) < 0.5f);
        h.step(10); // held still: no speed left
        const float held = frame->shown();
        h.touchUp();
        h.step(6);
        AURORE_CHECK(frame->shown() > held && frame->shown() < 0.0f);
        h.settle();
        AURORE_CHECK_EQ(frame->shown(), 0.0f);
        AURORE_CHECK(!frame->scroll()->isBusy());
    }
}

AURORE_TEST(other_edges_keep_the_content_in_place)
{
    for (const char* profile : { "windows", "kde", "android", "gnome" })
    {
        const bool effect = std::string(profile) == "android" || std::string(profile) == "gnome";
        Harness h;
        Frame* frame = pushFrame(h, profile);
        drag(h, 100, 340);
        AURORE_CHECK_EQ(frame->shown(), 0.0f);
        AURORE_CHECK_EQ(frame->scroll()->getOver() < 0.0f, effect);
        h.touchUp();
        h.settle();
        AURORE_CHECK_EQ(frame->scroll()->getOver(), 0.0f);
        // The other end, by a fling this time
        frame->setContentOffsetY(CONTENT - frame->getHeight() - 60, false);
        drag(h, 500, 300, 4);
        h.touchUp();
        float most = 0.0f;
        for (int i = 0; i < 120; i++)
        {
            h.step(1);
            most = std::fmax(most, frame->scroll()->getOver());
        }
        AURORE_CHECK_EQ(most > 0.0f, effect);
        h.settle();
        AURORE_CHECK(std::fabs(frame->shown() - (CONTENT - frame->getHeight())) < 0.01f);
    }
}

AURORE_TEST(the_wheel_pulls_an_elastic_edge_and_lets_it_go)
{
    for (const char* profile : { "macos", "gnome" })
    {
        Harness h;
        Frame* frame = pushFrame(h, profile);
        for (int i = 0; i < 6; i++)
            notch(h, 20);
        AURORE_CHECK(frame->scroll()->getOver() < 0.0f);
        h.settle();
        AURORE_CHECK_EQ(frame->scroll()->getOver(), 0.0f);
        AURORE_CHECK_EQ(frame->getContentOffsetY(), 0.0f);
    }
    // A trackpad's momentum, smaller at each event: it does not hold the edge,
    // and does not pull it again once it has bounced
    Harness h;
    Frame* frame = pushFrame(h, "macos");
    float most = 0.0f, notches = 20.0f;
    int back = 0;
    for (int i = 0; i < 40; i++, notches *= 0.93f)
    {
        notch(h, notches);
        const float over = -frame->scroll()->getOver();
        back             = over < most ? back + 1 : 0;
        most             = std::fmax(most, over);
    }
    AURORE_CHECK(most > 0.0f && back > 30);
    AURORE_CHECK(-frame->scroll()->getOver() < most / 10.0f);
}

AURORE_TEST(a_touch_stops_a_fling_and_the_app_takes_over)
{
    Harness h;
    Frame* frame = pushFrame(h, "ios");
    drag(h, 500, 300, 5);
    h.touchUp();
    h.step(5);
    AURORE_CHECK(frame->scroll()->isBusy());
    h.touchDown(400, 300);
    h.step(2);
    const float stopped = frame->getContentOffsetY();
    h.step(10);
    AURORE_CHECK_EQ(frame->getContentOffsetY(), stopped);
    h.touchUp();
    h.settle();

    drag(h, 500, 300, 5);
    h.touchUp();
    h.step(5);
    frame->setContentOffsetY(40, false);
    h.settle();
    AURORE_CHECK_EQ(frame->getContentOffsetY(), 40.0f);
    // The same in the middle of a bounce: the content is where the app put it
    frame->setContentOffsetY(0, false);
    drag(h, 100, 340);
    frame->setContentOffsetY(200, false);
    h.touchUp();
    h.settle();
    AURORE_CHECK(frame->shown() >= 0.0f);
}

AURORE_TEST(content_that_fits_does_not_move)
{
    for (const char* profile : { "ios", "android", "gnome", "windows" })
    {
        Harness h;
        Frame* frame = pushFrame(h, profile, 100);
        drag(h, 100, 340);
        AURORE_CHECK_EQ(frame->shown(), 0.0f);
        AURORE_CHECK_EQ(frame->scroll()->getOver(), 0.0f);
        h.touchUp();
        notch(h, -3);
        h.settle();
        AURORE_CHECK_EQ(frame->shown(), 0.0f);
        AURORE_CHECK_EQ(frame->scroll()->getBarOpacity(), 0.0f);
    }
}

AURORE_TEST(the_bar_shows_while_scrolling_then_fades)
{
    Harness h;
    Frame* frame = pushFrame(h, "android");
    h.step(2);
    AURORE_CHECK_EQ(frame->scroll()->getBarOpacity(), 0.0f); // nothing moved yet
    notch(h, -1);
    h.step(1);
    AURORE_CHECK(std::fabs(frame->scroll()->getBarOpacity() - 0.518f) < 0.001f);
    aurore::Rect thumb = frame->scroll()->getThumb();
    AURORE_CHECK_EQ(thumb.getWidth(), 4.0f);
    AURORE_CHECK(std::fabs(thumb.getMaxX() - frame->getFrame().getMaxX()) < 0.01f);
    AURORE_CHECK_EQ(frame->usualBar(), 0.0f);
    h.advance(250);
    AURORE_CHECK(frame->scroll()->getBarOpacity() > 0.5f);
    h.advance(200); // 300 ms still, then on its way out
    AURORE_CHECK(frame->scroll()->getBarOpacity() > 0.0f && frame->scroll()->getBarOpacity() < 0.5f);
    h.advance(300);
    AURORE_CHECK_EQ(frame->scroll()->getBarOpacity(), 0.0f);

    // Breeze's stays
    Harness other;
    frame = pushFrame(other, "kde");
    other.advance(5000);
    AURORE_CHECK(std::fabs(frame->scroll()->getBarOpacity() - 0.35f) < 0.001f);
}

AURORE_TEST(the_bar_widens_under_the_pointer_and_follows_it)
{
    Harness h;
    Frame* frame            = pushFrame(h, "windows");
    const aurore::Rect view = frame->getFrame();
    h.mouseMove(300, 200); // over the view: it shows, thin
    h.advance(200);
    AURORE_CHECK_EQ(frame->scroll()->getThumb().getWidth(), 2.0f);
    h.mouseMove(view.getMaxX() - 5, 40);
    h.advance(300);
    AURORE_CHECK_EQ(frame->scroll()->getThumb().getWidth(), 2.0f); // not before 400 ms
    h.advance(400);
    AURORE_CHECK_EQ(frame->scroll()->getThumb().getWidth(), 6.0f);

    // The thumb held by the mouse goes where it goes
    const float limit = CONTENT - frame->getHeight();
    auto* input       = h.platform()->getHeadlessInput();
    const float x     = view.getMaxX() - 5;
    const float room  = frame->getHeight() - 24.0f - frame->scroll()->getThumb().getHeight();
    input->setMouse(aurore::Point(x, 40), true);
    h.step(1);
    for (int y = 50; y <= 140; y += 10)
    {
        input->setMouse(aurore::Point(x, (float)y), true);
        h.step(1);
    }
    AURORE_CHECK(std::fabs(frame->getContentOffsetY() - 100.0f * limit / room) < 1.0f);
    input->setMouse(aurore::Point(x, 140), false);
    h.step(3);
    const float left = frame->getContentOffsetY();
    h.settle();
    AURORE_CHECK_EQ(frame->getContentOffsetY(), left); // no fling after it

    h.mouseMove(300, 200);
    h.advance(800);
    AURORE_CHECK_EQ(frame->scroll()->getThumb().getWidth(), 2.0f);
}

AURORE_TEST(a_horizontal_frame_scrolls_the_same_way)
{
    Harness h;
    h.platform()->setSystemAppearance({});
    Application::setUserProfile("ios");
    Application::refreshProfile();
    auto* frame = new aurore::HScrollingFrame();
    auto* wide  = new aurore::Rectangle();
    wide->setWidth(4000);
    frame->setContentView(wide);
    h.push(new aurore::Activity(frame));
    h.settle();
    h.touchDown(300, 300);
    h.step(1);
    for (int x = 320; x <= 500; x += 20)
    {
        h.touchMove((float)x, 300);
        h.step(1);
    }
    AURORE_CHECK(wide->getX() > frame->getX());
    h.touchUp();
    h.settle();
    AURORE_CHECK_EQ(wide->getX(), frame->getX());
    h.platform()->getHeadlessInput()->scroll(aurore::Point(-60, 0));
    h.step(1);
    AURORE_CHECK_EQ(frame->getContentOffsetX(), 20.0f);
}

AURORE_TEST(changing_profile_mid_way_leaves_nothing_behind)
{
    Harness h;
    Frame* frame = pushFrame(h, "ios");
    drag(h, 100, 340);
    AURORE_CHECK(frame->shown() < 0.0f);
    Application::setUserProfile("switch");
    Application::refreshProfile();
    h.touchUp();
    h.settle();
    AURORE_CHECK_EQ(frame->shown(), 0.0f);
    AURORE_CHECK(frame->scroll() == nullptr);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
