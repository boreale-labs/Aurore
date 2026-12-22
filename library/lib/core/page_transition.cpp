// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/activity.hpp>
#include <aurore/core/application.hpp>
#include <aurore/core/page_transition.hpp>

namespace aurore
{

namespace
{

    struct RunningPageTransition
    {
        PageVariant variant = PageVariant::NONE;
        bool pop            = false;
        Activity* top       = nullptr;
        Activity* below     = nullptr;
        // The translation the app gave each page, put back at the end
        Point topPlace, belowPlace;
        MotionSpec in, out;
        float total = 0.0f; // ms at the usual speed
        PageTransitionFrame frame;
        std::function<void()> end;
        bool running = false;
    };

    RunningPageTransition pageRun;

    Animatable& pageClock()
    {
        static Animatable clock;
        return clock;
    }

    // A page of `[motion]` that the profile does not write moves for the time
    // of the style's slide
    MotionSpec pageSpec(MotionRole role)
    {
        if (const MotionSpec* spec = Motion::spec(role))
            return *spec;
        return { Application::getStyle()["aurore/animations/show"], EasingFunction::cubicOut };
    }

    // Two gradients one over the other, each of two straight parts
    void drawPageShadow(NVGcontext* vg, float edge, float height, NVGcolor color)
    {
        struct Part
        {
            float from, to, start, end; // units left of the edge, share of the color
        };
        constexpr Part PARTS[] = { { 0, 40, 0.70f, 0.14f }, { 40, 56, 0.14f, 0 }, { 0, 7, 0.40f, 0.14f }, { 7, 24, 0.14f, 0 } };
        for (const Part& part : PARTS)
        {
            NVGcolor a = color, b = color;
            a.a *= part.start;
            b.a *= part.end;
            nvgBeginPath(vg);
            nvgRect(vg, edge - part.to, 0, part.to - part.from, height);
            nvgFillPaint(vg, nvgLinearGradient(vg, edge - part.from, 0, edge - part.to, 0, a, b));
            nvgFill(vg);
        }
    }

} // namespace

bool PageTransition::handles(Activity* page, TransitionAnimation animation)
{
    if (animation != TransitionAnimation::FADE || !page || !page->getContentView() || page->isTranslucent() || Motion::systemReduced())
        return false;
    const PageVariant variant = parsePageVariant(Application::getVariant("page"));
    return variant != PageVariant::NONE && variant != PageVariant::CUT;
}

TransitionAnimation PageTransition::resolve(Activity* page, TransitionAnimation animation)
{
    if (animation == TransitionAnimation::FADE && page && page->getContentView() && !page->isTranslucent()
        && parsePageVariant(Application::getVariant("page")) == PageVariant::CUT)
        return TransitionAnimation::NONE;
    return animation;
}

void PageTransition::start(bool pop, Activity* top, Activity* below, std::function<void()> end)
{
    PageTransition::finish();

    pageRun         = {};
    pageRun.variant = parsePageVariant(Application::getVariant("page"));
    pageRun.pop     = pop;
    pageRun.top     = top;
    pageRun.below   = below;
    pageRun.in      = pageSpec(MotionRole::PAGE_IN);
    pageRun.out     = pageSpec(MotionRole::PAGE_OUT);
    pageRun.total   = pageTransitionDuration(pageRun.variant, pop, pageRun.in, pageRun.out);
    pageRun.end     = std::move(end);
    pageRun.running = true;
    if (View* view = top->getContentView())
        pageRun.topPlace = view->translation;
    if (View* view = below ? below->getContentView() : nullptr)
        pageRun.belowPlace = view->translation;
    // The page under it is drawn as long as this one moves
    top->setInFadeAnimation(true);
    Logger::debug("Page transition: {} {} in {} ms", pop ? "pop" : "push", Application::getVariant("page"), PageTransition::duration());

    Animatable& clock = pageClock();
    clock.setTickCallback([] {});
    clock.setEndCallback([](bool) {});
    clock.reset(0.0f);
    clock.addStep(pageRun.total, (int32_t)PageTransition::duration(), EasingFunction::linear);
    clock.setTickCallback([]()
        { PageTransition::pose(); });
    clock.setEndCallback([](bool finished)
        {
            if (finished)
                PageTransition::settle(); });
    PageTransition::pose();
    clock.start();
}

bool PageTransition::isRunning()
{
    return pageRun.running;
}

float PageTransition::duration()
{
    return Motion::scaled(pageRun.total);
}

void PageTransition::finish()
{
    if (!pageRun.running)
        return;
    pageClock().stop();
    PageTransition::settle();
}

void PageTransition::forget(Activity* activity)
{
    if (!pageRun.running)
        return;
    if (activity == pageRun.below)
        pageRun.below = nullptr;
    if (activity != pageRun.top)
        return;
    // Destroyed before its end: nothing to show any more, but the inputs its
    // push or pop blocked come back
    Activity* below   = pageRun.below;
    const Point place = pageRun.belowPlace;
    pageRun           = {};
    pageClock().stop();
    if (View* view = below ? below->getContentView() : nullptr)
    {
        view->translation = place;
        view->alpha       = 1.0f;
    }
    Application::unblockInputs();
}

void PageTransition::pose()
{
    if (!pageRun.running)
        return;
    pageRun.frame = pageTransitionAt(pageRun.variant, pageRun.pop, pageClock().getValue(), Application::contentWidth, pageRun.in, pageRun.out);

    auto apply = [](Activity* activity, const Point& place, const PagePose& pose)
    {
        View* view = activity ? activity->getContentView() : nullptr;
        if (!view)
            return;
        view->translation = Point(place.x + pose.x, place.y + pose.y);
        view->alpha       = pose.alpha;
    };
    apply(pageRun.top, pageRun.topPlace, pageRun.frame.top);
    apply(pageRun.below, pageRun.belowPlace, pageRun.frame.below);
}

void PageTransition::settle()
{
    // Taken aside first: `end` may start another
    RunningPageTransition done = std::move(pageRun);
    pageRun                    = {};

    if (View* view = done.top->getContentView())
        view->translation = done.topPlace;
    done.top->setInFadeAnimation(false);
    if (View* view = done.below ? done.below->getContentView() : nullptr)
    {
        view->translation = done.belowPlace;
        view->alpha       = 1.0f;
    }
    if (done.end)
        done.end();
}

void PageTransition::drawUnder(FrameContext* ctx, View* page)
{
    if (!pageRun.running || page != pageRun.top->getContentView())
        return;
    // The entrance shows one page at a time, the cross-fade both at once
    if (pageRun.variant == PageVariant::ENTRANCE || pageRun.variant == PageVariant::SLIDE_FADE)
        return;

    NVGcontext* vg     = ctx->vg;
    const float width  = Application::contentWidth;
    const float height = Application::contentHeight;
    const Rect frame   = page->getFrame();
    const float left   = frame.getMinX();

    nvgSave(vg);
    if (pageRun.frame.shade > 0.0f && left > 0.0f)
    {
        NVGcolor shade   = ctx->theme["aurore/page/shade"];
        NVGcolor dimming = shade;
        dimming.a *= pageRun.frame.shade;
        nvgBeginPath(vg);
        nvgRect(vg, 0, 0, left, height);
        nvgFillColor(vg, dimming);
        nvgFill(vg);
        shade.a *= pageRun.frame.shadow;
        drawPageShadow(vg, left, height, shade);
    }

    // A page with no background of its own shows the window's, not the page below
    nvgIntersectScissor(vg, left, frame.getMinY(), width, height);
    nvgGlobalAlpha(vg, pageRun.frame.top.alpha);
    nvgBeginPath(vg);
    nvgRect(vg, left, frame.getMinY(), width, height);
    nvgFillColor(vg, ctx->theme["aurore/clear"]);
    nvgFill(vg);
    Application::drawThemeBackground(vg, 0, 0, width, height);
    nvgRestore(vg);
}

} // namespace aurore
