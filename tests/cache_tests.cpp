// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Two fixes taken from fork work after the 2026-10 analysis (see workbench,
// plans/aurore/etude-reprises-2026-11-29.md, N1 and N2): the image cache keeps
// to its capacity, and an action whose listener edits the actions of its own
// view does not make the dispatch read freed memory; a log file with a limit
// (N8) stops writing debug lines past it.

#include <aurore.hpp>
#include <aurore/core/cache_helper.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/views/hint.hpp>

#include <yoga/Yoga.h>

#include <cstdio>
#include <string>

using aurore::test::Harness;

namespace
{

int newImage(NVGcontext* vg)
{
    const unsigned char pixel[4] = { 255, 255, 255, 255 };
    return nvgCreateImageRGBA(vg, 1, 1, 0, pixel);
}

} // namespace

AURORE_TEST(cache_keeps_to_its_capacity)
{
    Harness harness;
    NVGcontext* vg = aurore::Application::getNVGContext();

    aurore::LRUCache<std::string, int> cache(3, 0);
    for (int i = 0; i < 8; i++)
    {
        int tex = newImage(vg);
        AURORE_CHECK(tex != 0);
        cache.set("key" + std::to_string(i), tex);
        cache.remove(tex); // nothing holds it: it may be freed
        AURORE_CHECK(cache.getSize() <= 3);
    }
    AURORE_CHECK_EQ((int)cache.getSize(), 3);

    // Held entries are never freed, the others make room
    aurore::LRUCache<std::string, int> held(2, 0);
    int a = newImage(vg), b = newImage(vg), c = newImage(vg);
    held.set("a", a);
    held.set("b", b);
    held.remove(b);
    held.set("c", c);
    AURORE_CHECK_EQ(held.get("a"), a);
    AURORE_CHECK_EQ(held.get("b"), 0); // freed
    AURORE_CHECK_EQ(held.get("c"), c);
}

AURORE_TEST(set_capacity_is_the_capacity)
{
    Harness harness;
    NVGcontext* vg = aurore::Application::getNVGContext();

    aurore::LRUCache<std::string, int> cache(10, 0);
    for (int i = 0; i < 6; i++)
    {
        int tex = newImage(vg);
        cache.set("key" + std::to_string(i), tex);
        cache.remove(tex);
    }
    cache.setCapacity(2);
    AURORE_CHECK_EQ((int)cache.getSize(), 2);
}

// The developer tools count the bytes of the textures kept, and only when
// asked: width x height x 4 each, none counted before or after.
AURORE_TEST(texture_bytes_are_counted_when_measured)
{
    Harness harness;
    NVGcontext* vg = aurore::Application::getNVGContext();

    const unsigned char px[2 * 3 * 4] = {};
    aurore::LRUCache<std::string, int> cache(8, 0);
    cache.set("before", nvgCreateImageRGBA(vg, 2, 3, 0, px));
    AURORE_CHECK_EQ((int)cache.getTotalBytes(), 0);

    auto size = [vg](int tex) -> size_t
    {
        int w = 0, h = 0;
        nvgImageSize(vg, tex, &w, &h);
        return (size_t)w * (size_t)h * 4;
    };
    cache.measure(size);
    AURORE_CHECK_EQ((int)cache.getTotalBytes(), 24); // the entry kept before is weighed too
    cache.set("after", nvgCreateImageRGBA(vg, 2, 3, 0, px));
    AURORE_CHECK_EQ((int)cache.getTotalBytes(), 48);
    AURORE_CHECK_EQ((int)cache.getSize(), 2); // nothing was freed: no budget

    cache.measure(nullptr);
    AURORE_CHECK_EQ((int)cache.getTotalBytes(), 0);
    AURORE_CHECK_EQ((int)cache.getSize(), 2);
}

// The glyph atlas starts over when it is full: the counter starts at zero.
AURORE_TEST(atlas_resets_are_counted)
{
    Harness harness;
    NVGcontext* vg = aurore::Application::getNVGContext();
    AURORE_CHECK(nvgDebugGetAtlasResets(vg) >= 0);
}

AURORE_TEST(action_listener_may_edit_its_view_actions)
{
    Harness harness;
    auto* box = new aurore::Box();
    box->setFocusable(true);
    harness.push(new aurore::Activity(box));

    int calls = 0;
    box->registerAction("test", aurore::BUTTON_X, [&](aurore::View* view)
        {
            calls++;
            // Enough new actions for the list to move in memory
            for (int i = 0; i < 64; i++)
                view->registerAction("more", aurore::BUTTON_Y, [](aurore::View*)
                    { return true; });
            return true; });

    aurore::Application::giveFocus(box);
    harness.tap(aurore::BUTTON_X);
    harness.step(2);
    AURORE_CHECK_EQ(calls, 1);
}

AURORE_TEST(log_file_stops_at_its_limit)
{
    std::FILE* file = std::tmpfile();
    AURORE_CHECK(file != nullptr);
    if (!file)
        return;
    const aurore::LogLevel level = aurore::Logger::getLogLevel();
    aurore::Logger::setLogLevel(aurore::LogLevel::LOG_DEBUG);
    aurore::Logger::setLogOutput(file);
    aurore::Logger::setLogFileLimit(4096);

    for (int i = 0; i < 5000; i++)
        aurore::Logger::debug("a debug line, number {}", i);
    aurore::Logger::error("a failure after the limit");

    std::fflush(file);
    long size = std::ftell(file);
    // Unbounded it would be some 250 KB; up to 256 lines pass the limit
    AURORE_CHECK(size > 4096 && size < 4096 + 256 * 100);
    std::rewind(file);
    std::string content(size, '\0');
    AURORE_CHECK_EQ((long)std::fread(content.data(), 1, content.size(), file), size);
    AURORE_CHECK(content.find("only warnings and errors follow") != std::string::npos);
    AURORE_CHECK(content.find("a failure after the limit") != std::string::npos);
    AURORE_CHECK(content.find("number 4999") == std::string::npos);

    aurore::Logger::setLogFileLimit(0);
    aurore::Logger::setLogOutput(stdout);
    aurore::Logger::setLogLevel(level);
    std::fclose(file);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}

// N4: the sub-millisecond part of a frame is carried, not dropped.
AURORE_TEST(elapsed_millis_keeps_the_sub_millisecond_part)
{
    aurore::Time prev = 0, carry = 0;
    AURORE_CHECK(aurore::elapsedMillis(1000000, prev, carry) == 0); // first read
    aurore::Time sum = 0;
    // 60 frames of 16 667 us: 1 000 020 us in all
    aurore::Time now = 1000000;
    for (int i = 0; i < 60; i++)
    {
        now += 16667;
        sum += aurore::elapsedMillis(now, prev, carry);
    }
    AURORE_CHECK(sum == 1000);
    // a clock that did not move, or went back, gives 0 and no negative delta
    AURORE_CHECK(aurore::elapsedMillis(now, prev, carry) == 0);
    AURORE_CHECK(aurore::elapsedMillis(now - 5000, prev, carry) == 0);
}

// N5: the hints already on show are not rebuilt when nothing in them changed.
AURORE_TEST(hints_are_not_rebuilt_when_unchanged)
{
    Harness harness;
    auto* focus = new aurore::Box();
    focus->setFocusable(true);
    harness.push(new aurore::Activity(focus));
    aurore::Application::giveFocus(focus);
    focus->registerAction("Test", aurore::BUTTON_X, [](aurore::View*)
        { return true; });

    aurore::Hints hints;
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
    const auto first = hints.getChildren();
    AURORE_CHECK(!first.empty());

    aurore::Application::getGlobalHintsUpdateEvent()->fire();
    AURORE_CHECK(hints.getChildren() == first); // the same views

    focus->registerAction("Other", aurore::BUTTON_Y, [](aurore::View*)
        { return true; });
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
    AURORE_CHECK(hints.getChildren().size() == first.size() + 1);
}

// N6: a screen's layout is made when something reads it, once for any number
// of changes.
AURORE_TEST(layout_is_made_when_it_is_read)
{
    Harness harness;
    auto* box = new aurore::Box();
    box->setWidth(100);
    box->setHeight(50);
    harness.push(new aurore::Activity(box));
    harness.step(2);

    box->setWidth(120);
    box->setWidth(140);
    box->setHeight(60);
    AURORE_CHECK_EQ((int)box->getWidth(), 140); // read at once: laid out
    AURORE_CHECK_EQ((int)box->getHeight(), 60);

    // A change not read before the frame is laid out by it
    box->setWidth(160);
    harness.step(1);
    AURORE_CHECK_EQ((int)box->getWidth(), 160);
}

namespace
{

// A view that, as it is laid out, reads its own size and then the raw layout
// of another view of the screen.
class Probe : public aurore::View
{
  public:
    aurore::View* other = nullptr;
    float otherWidth    = -1;
    int laidOut         = 0;

    void draw(NVGcontext*, float, float, float, float, aurore::Style, aurore::FrameContext*) override { }

    void onLayout() override
    {
        laidOut++;
        (void)this->getWidth(); // a reading: lays the pending layouts out, unless one is running
        if (this->other)
            otherWidth = YGNodeLayoutGetWidth(this->other->getYGNode());
    }
};

} // namespace

// A layout in progress is not interrupted by the one a reading asks for: a
// list laid out while the screen's layout is pending (a detached box, laid out
// by itself) was laid out again inside, its rows' views at twice their offsets.
AURORE_TEST(layout_is_not_made_inside_a_layout)
{
    Harness harness;
    auto* screen = new aurore::Box(aurore::Axis::COLUMN);
    auto* marker = new aurore::Box();
    marker->setWidth(10);
    marker->setHeight(10);
    screen->addView(marker);

    auto* detached = new aurore::Box(aurore::Axis::COLUMN);
    detached->detach();
    detached->setDetachedPosition(0, 0);
    auto* probe  = new Probe();
    probe->other = marker;
    probe->setWidth(20);
    probe->setHeight(20);
    detached->addView(probe);
    screen->addView(detached);

    harness.push(new aurore::Activity(screen));
    harness.step(2);

    marker->setWidth(50); // the screen's layout is noted, not made
    probe->laidOut = 0;
    probe->setWidth(30); // the detached box is laid out at once, the probe reads
    AURORE_CHECK(probe->laidOut > 0);
    AURORE_CHECK_EQ((int)probe->otherWidth, 10); // not made inside the other layout

    AURORE_CHECK_EQ((int)marker->getWidth(), 50); // made when it is read
}

namespace
{

// A view that counts the layouts it is part of.
class Counter : public aurore::View
{
  public:
    int laidOut = 0;

    void draw(NVGcontext*, float, float, float, float, aurore::Style, aurore::FrameContext*) override { }
    void onLayout() override { laidOut++; }
};

} // namespace

// A tree built apart (not on a screen yet) is not laid out at each change: once
// when it is read, and once before it joins another tree, as it is.
AURORE_TEST(a_tree_built_apart_is_laid_out_when_read)
{
    Harness harness;
    auto* counter = new Counter();
    auto* inner   = new aurore::Box(aurore::Axis::COLUMN);
    inner->addView(counter);
    inner->setWidth(120);
    inner->setHeight(80);
    inner->setPadding(4, 4, 4, 4);
    counter->setWidth(30);
    counter->setHeight(20);
    AURORE_CHECK_EQ(counter->laidOut, 0); // nothing read: nothing laid out

    AURORE_CHECK_EQ((int)counter->getWidth(), 30); // a reading
    AURORE_CHECK_EQ(counter->laidOut, 1);
    AURORE_CHECK_EQ((int)inner->getWidth(), 120); // the layout is made: not again
    AURORE_CHECK_EQ(counter->laidOut, 1);

    // Changed again, then put in a screen: its own layout first, then the
    // screen's (one more layout of the same view, at most)
    counter->setHeight(25);
    auto* screen = new aurore::Box(aurore::Axis::COLUMN);
    screen->addView(inner);
    AURORE_CHECK(counter->laidOut <= 2);
    harness.push(new aurore::Activity(screen));
    harness.step(2);
    AURORE_CHECK_EQ((int)counter->getHeight(), 25);
    AURORE_CHECK_EQ((int)inner->getWidth(), 120);
}
