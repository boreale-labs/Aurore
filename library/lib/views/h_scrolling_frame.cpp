// SPDX-FileCopyrightText: 2020-2021 natinusala
// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/core/touch/scroll_gesture.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/h_scrolling_frame.hpp>
#include <aurore/views/native_scroll.hpp>

namespace aurore
{

#define SCROLLING_INDICATOR_HEIGHT 4

HScrollingFrame::HScrollingFrame()
{
    AURORE_REGISTER_ENUM_XML_ATTRIBUTE(
        "scrollingBehavior", ScrollingBehavior, this->setScrollingBehavior,
        {
            { "natural", ScrollingBehavior::NATURAL },
            { "centered", ScrollingBehavior::CENTERED },
        });

    setupScrollingIndicator();

    this->setFocusable(true);
    this->setMaximumAllowedXMLElements(1);

    addGestureRecognizer(new ScrollGestureRecognizer([this](PanGestureStatus state, Sound* soundToPlay)
        {
        if (NativeScroll* native = this->nativeScroll())
        {
            if (state.state == GestureState::START && Application::getInputType() != InputType::TOUCH)
                Application::giveFocus(this);
            native->gesture(state);
            return;
        }

        if (state.state == GestureState::FAILED || state.state == GestureState::UNSURE || state.state == GestureState::INTERRUPTED)
        {
            if (isRubberBanding)
            {
                this->contentOffsetX.setEndCallback([](bool) {});
                isRubberBanding = false;
            }
            return;
        }

        if (state.deltaOnly)
        {
            float newScroll = this->contentOffsetX - state.delta.x;
            startScrolling(false, newScroll);
            return;
        }

        static float startX;
        if (state.state == GestureState::START)
        {
            // Only steal gamepad focus to enable natural scrolling.
            // On touch, grabbing focus plays a sound and interrupts child views.
            if (Application::getInputType() != InputType::TOUCH)
                Application::giveFocus(this);
            startX          = this->contentOffsetX;
            isRubberBanding = false;
        }

        // Raw scroll position computed from total finger displacement
        float rawScroll  = startX - (state.position.x - state.startPosition.x);
        float contentW   = getContentWidth();
        float rightLimit = contentW - getScrollingAreaWidth();

        // Apply rubber-band resistance when dragging past the scroll boundaries
        float newScroll = rawScroll;
        if (rightLimit > 0.0f)
        {
            if (rawScroll < 0.0f)
            {
                newScroll       = rawScroll * 0.35f;
                isRubberBanding = true;
            }
            else if (rawScroll > rightLimit)
            {
                newScroll       = rightLimit + (rawScroll - rightLimit) * 0.35f;
                isRubberBanding = true;
            }
            else
            {
                newScroll       = rawScroll;
                isRubberBanding = false;
            }
        }
        else
        {
            newScroll = rawScroll;
        }

        if (state.state != GestureState::END)
        {
            startScrolling(false, newScroll);
        }
        else
        {
            float currentOffset = static_cast<float>(this->contentOffsetX);
            float clampMax      = std::max(0.0f, rightLimit);
            bool  outOfBounds   = (currentOffset < 0.0f) || (rightLimit > 0.0f && currentOffset > rightLimit);

            if (outOfBounds)
            {
                // Snap back: clear old callback before stop() so it can't set isRubberBanding=false
                float snapTarget = std::max(0.0f, std::min(currentOffset, clampMax));
                this->contentOffsetX.setEndCallback([](bool) {});
                this->contentOffsetX.stop();
                this->contentOffsetX.reset();
                isRubberBanding = true;
                this->contentOffsetX.addStep(snapTarget, Motion::duration(MotionRole::SCROLL, 300), Motion::curve(MotionRole::SCROLL, EasingFunction::quadraticOut));
                this->contentOffsetX.setTickCallback([this] { this->scrollAnimationTick(); });
                this->contentOffsetX.setEndCallback([this](bool) { isRubberBanding = false; this->invalidate(); });
                this->contentOffsetX.start();
                this->invalidate();
                return;
            }

            isRubberBanding = false;

            float time   = state.acceleration.time.x * 1000.0f;
            float newPos = currentOffset + state.acceleration.distance.x;
            newScroll    = newPos;

            // No meaningful fling — stop cleanly
            if (newScroll == currentOffset || time < 50.0f)
                return;

            // Clamp fling target to valid range
            newScroll = std::max(0.0f, std::min(newScroll, clampMax));
            animateScrolling(newScroll, time);
        } },
        PanAxis::HORIZONTAL));

    // Stop scrolling on tap
    addGestureRecognizer(new TapGestureRecognizer([this](aurore::TapGestureStatus status, Sound* soundToPlay)
        {
        if (status.state == GestureState::UNSURE)
        {
            // Clear end callback before stop() to prevent stale snap-back callback from firing
            this->contentOffsetX.setEndCallback([](bool) {});
            this->contentOffsetX.stop();
        } }));

    inputTypeSubscription = Application::getGlobalInputTypeChangeEvent()->subscribe([this](InputType type)
        {
        if (!focused && !childFocused)
            return;

        if (behavior == ScrollingBehavior::NATURAL && type == InputType::GAMEPAD)
        {
            Application::giveFocus(getDefaultFocus());
            naturalScrollingCanScroll = false;
        } });

    setHideHighlightBackground(true);
    setHideHighlightBorder(true);
}

NativeScroll* HScrollingFrame::nativeScroll()
{
    if (!NativeScroll::active())
    {
        if (this->native)
        {
            // Another profile: back to the usual scrolling
            this->native.reset();
            this->isRubberBanding = false;
        }
        return nullptr;
    }
    if (!this->native)
        this->native = std::make_unique<NativeScroll>(NativeScroll::Host {
            .view     = this,
            .vertical = false,
            .content  = [this]
            { return this->getContentWidth(); },
            .offset = [this]
            { return (float)this->contentOffsetX; },
            .move = [this](float offset, float over)
            {
                this->contentOffsetX.setEndCallback([](bool) {});
                this->contentOffsetX.stop();
                this->isRubberBanding = over != 0.0f;
                this->contentOffsetX = offset + over;
                this->scrollAnimationTick(); },
        });
    return this->native.get();
}

void HScrollingFrame::setupScrollingIndicator()
{
    scrollingIndicator = new Rectangle();
    scrollingIndicator->setThemeColor("color", "aurore/text");
    scrollingIndicator->setSize(Size(0, SCROLLING_INDICATOR_HEIGHT));
    scrollingIndicator->setCornerRadius(SCROLLING_INDICATOR_HEIGHT / 2);
    scrollingIndicator->detach();
    Box::addView(scrollingIndicator);
}

void HScrollingFrame::updateScrollingIndicatior()
{
    float contentWidth = getContentWidth();
    float viewWidth    = getWidth();

    if (contentWidth <= viewWidth || !showScrollingIndicator || NativeScroll::active())
    {
        scrollingIndicator->setAlpha(0);
        return;
    }

    scrollingIndicator->setAlpha(contentWidth <= viewWidth ? 0 : 0.3f);
    scrollingIndicator->setHeight(viewWidth / contentWidth * viewWidth);

    float scrollViewOffset = getContentOffsetX() / contentWidth * getWidth();
    scrollingIndicator->setDetachedPosition(scrollViewOffset, getWidth() - 14 - SCROLLING_INDICATOR_HEIGHT);
}

void HScrollingFrame::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    updateScrollingIndicatior();
    naturalScrollingBehaviour();

    // Update scrolling - try until it works
    if (this->updateScrollingOnNextFrame && this->updateScrolling(false))
        this->updateScrollingOnNextFrame = false;

    // Auto-correct: if content is out of bounds, not animating, and not rubber-banding,
    // snap it back instantly (handles tap-interrupting a snap-back animation).
    if (this->contentView && !isRubberBanding && !this->contentOffsetX.isRunning() && !(this->native && this->native->isBusy()))
    {
        float contentW  = getContentWidth();
        float rgtLimit  = contentW - getScrollingAreaWidth();
        float offset    = static_cast<float>(this->contentOffsetX);
        float corrected = contentW <= getWidth()
            ? 0.0f
            : std::max(0.0f, std::min(offset, std::max(0.0f, rgtLimit)));
        if (offset != corrected)
        {
            this->contentOffsetX = corrected;
            this->contentView->setTranslationX(-corrected);
        }
    }

    // Enable scissoring
    nvgSave(vg);
    float scrollingLeft  = this->getScrollingAreaLeftBoundary();
    float scrollingWidth = this->getScrollingAreaWidth();
    nvgIntersectScissor(vg, scrollingLeft, y, scrollingWidth, this->getHeight());

    // Draw children, and what the platform draws at the edges and over them
    if (NativeScroll* native = this->nativeScroll())
    {
        const Rect frame(x, y, width, height);
        nvgSave(vg);
        native->beforeContent(vg, frame);
        Box::draw(vg, x, y, width, height, style, ctx);
        nvgRestore(vg);
        native->afterContent(vg, frame, showScrollingIndicator, true);
    }
    else
        Box::draw(vg, x, y, width, height, style, ctx);

    // Disable scissoring
    nvgRestore(vg);
}

void HScrollingFrame::naturalScrollingBehaviour()
{
    if (behavior != ScrollingBehavior::NATURAL)
        return;

    if (focused || childFocused)
    {
        // If current focus view is outside scrolling bounds,
        // change focus to this.
        View* currentFocus = Application::getCurrentFocus();
        if (!currentFocus || !currentFocus->getFrame().inscribed(getFrame()))
        {
            Application::giveFocus(this);
        }

        // If current focus equals this (a.k. no focus inside scroll),
        // try to find the closest to the top focusable view and set it as current focus.
        if (Application::getCurrentFocus() == this && Application::getInputType() == InputType::GAMEPAD)
        {
            View* leftMostView = findLeftMostFocusableView();

            if (leftMostView && leftMostView != currentFocus)
            {
                Application::giveFocus(leftMostView);
                Application::getAudioPlayer()->play(Sound::SOUND_FOCUS_CHANGE);
            }
        }
    }

    if (!naturalScrollingCanScroll)
        return;

    if (focused || childFocused)
    {
        auto& state      = Application::getControllerState();
        float rightLimit = this->getContentWidth() - this->getScrollingAreaWidth();

        // Sets true on border hit to play sound only once
        static bool repeat = false;

        // Do nothing if both up and down buttons pressed simultaneously
        if (state.buttons[BUTTON_NAV_RIGHT] && state.buttons[BUTTON_NAV_LEFT])
            return;

        if (state.buttons[BUTTON_NAV_RIGHT])
        {
            naturalScrollingButtonProcessing(FocusDirection::RIGHT, &repeat);
        }

        if (state.buttons[BUTTON_NAV_LEFT])
        {
            naturalScrollingButtonProcessing(FocusDirection::LEFT, &repeat);
        }

        // If there is focus inside scroll, and navigation buttons are not pressed
        // disable natural scrolling
        View* currentFocus = Application::getCurrentFocus();
        if (!state.buttons[BUTTON_NAV_RIGHT] && !state.buttons[BUTTON_NAV_LEFT] && (currentFocus != this))
        {
            naturalScrollingCanScroll = false;
        }

        // If navigation buttons are not pressed and content offset not above border
        // unflag repeat value to play border hit sound if needed
        if ((!state.buttons[BUTTON_NAV_RIGHT] && !state.buttons[BUTTON_NAV_LEFT]) || (getContentOffsetX() > 0.01f && getContentOffsetX() < rightLimit))
        {
            repeat = false;
        }
    }
}

View* HScrollingFrame::findLeftMostFocusableView()
{
    Rect frame       = getFrame();
    Point check      = Point(frame.getMinX(), frame.getMidY());
    View* focusCheck = contentView->hitTest(check);
    if (focusCheck)
    {
        View* focusCheckDefaultFocus = focusCheck->getDefaultFocus();
        if (focusCheckDefaultFocus)
            focusCheck = focusCheckDefaultFocus;

        while (focusCheck && !focusCheck->getFrame().inscribed(frame))
        {
            // A view without a parent, or a navigation that answers with the
            // same view (holding the focus until scrolling catches up), would
            // crash or loop here forever: give up until the next frame
            View* parent = focusCheck->getParent();
            if (!parent)
                return nullptr;
            View* next = parent->getNextFocus(FocusDirection::RIGHT, focusCheck);
            if (next == focusCheck)
                return nullptr;
            focusCheck = next;
        }

        return focusCheck;
    }

    return nullptr;
}

void HScrollingFrame::naturalScrollingButtonProcessing(FocusDirection focusDirection, bool* repeat)
{
    float rightLimit = this->getContentWidth() - this->getScrollingAreaWidth();
    float newOffset  = getContentOffsetX();
    bool isBorder    = false;
    switch (focusDirection)
    {
        case FocusDirection::LEFT:
            isBorder = getContentOffsetX() <= 0;
            newOffset -= (1000.0f * Application::getFrameTime());
            break;
        case FocusDirection::RIGHT:
            isBorder = getContentOffsetX() >= rightLimit;
            newOffset += (1000.0f * Application::getFrameTime());
            break;
        default:
            break;
    }

    setContentOffsetX(newOffset, false);
    View* current = Application::getCurrentFocus();
    if (!current || !current->hasParent())
        return;
    View* next = current->getParent()->getNextFocus(focusDirection, current);
    if (next)
    {
        if (current != next->getDefaultFocus())
        {
            Application::giveFocus(next);
            if (next != this)
                Application::getAudioPlayer()->play(SOUND_FOCUS_CHANGE);
        }
    }
    else if (!current->getFrame().inscribed(getFrame()))
    {
        Application::giveFocus(this);
    }

    if (isBorder && !*repeat)
    {
        *repeat = true;
        Application::getCurrentFocus()->shakeHighlight(focusDirection);
        Application::getAudioPlayer()->play(SOUND_FOCUS_ERROR);
    }
}

void HScrollingFrame::addView(View* view)
{
    this->setContentView(view);
}

void HScrollingFrame::removeView(View* view, bool free)
{
    this->setContentView(nullptr);
}

void HScrollingFrame::setContentView(View* view)
{
    if (this->contentView)
    {
        Box::removeView(this->contentView); // will delete and call willDisappear
        this->contentView = nullptr;
    }

    if (!view)
        return;

    // Setup the view and add it
    this->contentView = view;

    view->detach();
    view->setCulled(false);
    view->setHeight(this->getHeight());

    Box::addView(view); // will invalidate the scrolling box, hence calling onLayout and invalidating the contentView
}

void HScrollingFrame::onLayout()
{
    if (this->contentView)
    {
        this->contentView->setHeight(this->getHeight());
        this->contentView->invalidate();
    }
}

float HScrollingFrame::getScrollingAreaLeftBoundary()
{
    return this->getX();
}

float HScrollingFrame::getScrollingAreaWidth()
{
    return this->getWidth();
}

void HScrollingFrame::willAppear(bool resetState)
{
    this->prebakeScrolling();

    // First scroll all the way to the top
    // then wait for the first frame to scroll
    // to the selected view if needed (only known then)
    if (resetState)
    {
        this->updateScrollingOnNextFrame = true; // focus may have changed since
    }

    Box::willAppear(resetState);
}

void HScrollingFrame::prebakeScrolling()
{
    // Prebaked values for scrolling
    float x     = this->getScrollingAreaLeftBoundary();
    float width = this->getScrollingAreaWidth();

    this->middleX = x + width / 2;
    this->rightX  = x + width;
}

void HScrollingFrame::startScrolling(bool animated, float newScroll)
{
    if (this->native && this->native->isBusy())
    {
        // The focus or the app scrolls: the fling, or the edge, lets go
        this->native->cancel();
        this->isRubberBanding = false;
    }

    if (newScroll == this->contentOffsetX)
        return;

    // Reduced motion: straight there
    if (animated && !Application::getReduceMotion())
    {
        Style style = Application::getStyle();
        animateScrolling(newScroll, Motion::baseDuration(MotionRole::SCROLL, style["aurore/animations/highlight"]));
    }
    else
    {
        this->contentOffsetX.setEndCallback([](bool) {});
        this->contentOffsetX.stop();
        this->contentOffsetX = newScroll;
        this->scrollAnimationTick();
        this->invalidate();
    }
}

void HScrollingFrame::animateScrolling(float newScroll, float time)
{
    this->contentOffsetX.setEndCallback([](bool) {});
    this->contentOffsetX.stop();

    this->contentOffsetX.reset();

    this->contentOffsetX.addStep(newScroll, Motion::scaled(time), Motion::curve(MotionRole::SCROLL, EasingFunction::quadraticOut));

    this->contentOffsetX.setTickCallback([this]
        { this->scrollAnimationTick(); });

    this->contentOffsetX.start();

    this->invalidate();
}

void HScrollingFrame::setScrollingBehavior(ScrollingBehavior behavior)
{
    this->behavior = behavior;
}

float HScrollingFrame::getContentWidth()
{
    if (!this->contentView)
        return 0;

    return this->contentView->getWidth();
}

void HScrollingFrame::setContentOffsetX(float value, bool animated)
{
    startScrolling(animated, value);
}

void HScrollingFrame::scrollAnimationTick()
{
    if (this->contentView)
    {
        float contentWidth  = this->getContentWidth();
        float rightLimit    = contentWidth - this->getScrollingAreaWidth();
        float offset        = static_cast<float>(this->contentOffsetX);
        float displayOffset = offset;

        // Visual-only clamp: never use operator= here because that calls reset()
        // which stops any running animation (including snap-back).
        if (contentWidth <= getWidth())
        {
            displayOffset = 0.0f;
        }
        else if (!isRubberBanding)
        {
            displayOffset = std::max(0.0f, std::min(offset, std::max(0.0f, rightLimit)));
        }

        this->contentView->setTranslationX(-displayOffset);
    }
}

View* HScrollingFrame::getNextFocus(FocusDirection direction, View* currentView)
{
    // To prevent sound click on empty scroll view
    float rightLimit     = this->getContentWidth() - this->getScrollingAreaWidth();
    float contentOffsetX = this->getContentOffsetX();
    if (direction == FocusDirection::RIGHT && contentOffsetX < (rightLimit - 0.01f))
        return this;

    if (direction == FocusDirection::LEFT && this->getContentOffsetX() > 0.01f)
        return this;

    return Box::getNextFocus(direction, currentView);
}

View* HScrollingFrame::getDefaultFocus()
{
    if (this->getVisibility() != Visibility::VISIBLE)
        return nullptr;

    if (behavior == ScrollingBehavior::CENTERED)
    {
        View* focus = contentView->getDefaultFocus();
        if (focus)
            return focus;
        else
            return Box::getDefaultFocus();
    }

    View* focus = contentView->getDefaultFocus();
    if (focus && focus->getFrame().inscribed(getFrame()))
        return focus;

    if (focus = findLeftMostFocusableView(); focus && focus != this)
        return focus;

    return Box::getDefaultFocus();
}

void HScrollingFrame::onFocusGained()
{
    Box::onFocusGained();
    naturalScrollingCanScroll = true;
}

void HScrollingFrame::onChildFocusGained(View* directChild, View* focusedView)
{
    Box::onChildFocusGained(directChild, focusedView);

    this->childFocused = true;

    // Start scrolling
    if (Application::getInputType() == InputType::GAMEPAD && behavior == ScrollingBehavior::CENTERED)
        this->updateScrolling(true);
}

void HScrollingFrame::onChildFocusLost(View* directChild, View* focusedView)
{
    Box::onChildFocusLost(directChild, focusedView);

    this->childFocused = false;
}

View* HScrollingFrame::getParentNavigationDecision(View* from, View* newFocus, FocusDirection direction)
{
    if (behavior == ScrollingBehavior::CENTERED)
        return Box::getParentNavigationDecision(from, newFocus, direction);

    View* currentFocus = Application::getCurrentFocus();
    if (!newFocus)
    {
        if (direction == FocusDirection::UP || direction == FocusDirection::DOWN)
            return nullptr;

        if (from == contentView)
        {
            // At the edge there is nothing more to scroll: the focus leaves
            // for the views around the frame (the rail on the left)
            float rightLimit = this->getContentWidth() - this->getScrollingAreaWidth();
            if (direction == FocusDirection::LEFT && this->getContentOffsetX() <= 0.01f)
                return nullptr;
            if (direction == FocusDirection::RIGHT && this->getContentOffsetX() >= rightLimit - 0.01f)
                return nullptr;

            naturalScrollingCanScroll = true;
            if (currentFocus && currentFocus->getFrame().inscribed(this->getFrame()))
                return currentFocus;

            return this;
        }
        return nullptr;
    }
    else
    {
        if (newFocus->getFrame().inscribed(this->getFrame()))
            return newFocus;
        else
            naturalScrollingCanScroll = true;
    }

    if (currentFocus && currentFocus->getFrame().inscribed(this->getFrame()))
        return currentFocus;

    return this;
}

bool HScrollingFrame::updateScrolling(bool animated)
{
    if (!this->contentView || !this->childFocused)
        return false;

    View* focusedView = getDefaultFocus();
    float localX      = focusedView->getLocalX();
    View* parent      = focusedView->getParent();

    while (parent && dynamic_cast<HScrollingFrame*>(parent->getParent()) == nullptr)
    {
        localX += parent->getLocalX();
        parent = parent->getParent();
    }

    int currentSelectionMiddleOnScreen = localX + focusedView->getWidth() / 2;
    float newScroll                    = currentSelectionMiddleOnScreen - this->getWidth() / 2;

    float contentWidth = this->getContentWidth();
    float rightLimit   = contentWidth - this->getScrollingAreaWidth();

    if (newScroll < 0)
        newScroll = 0;

    if (newScroll > rightLimit)
        newScroll = rightLimit;

    if (contentWidth <= getWidth())
        newScroll = 0;

    // Start animation
    this->startScrolling(animated, newScroll);

    return true;
}

Rect HScrollingFrame::getVisibleFrame()
{
    Rect frame = getLocalFrame();
    frame.origin.x += this->contentOffsetX;
    return frame;
}

enum Sound HScrollingFrame::getFocusSound()
{
    if (!contentView->getDefaultFocus())
    {
        return Box::getFocusSound();
    }
    return Sound::SOUND_NONE;
}

#define NO_PADDING fatal("Padding is not supported by aurore:HScrollingFrame, please set padding on the content view instead");

void HScrollingFrame::setPadding(float top, float right, float bottom, float left)
{
    NO_PADDING
}

void HScrollingFrame::setPaddingTop(float top)
{
    NO_PADDING
}

void HScrollingFrame::setPaddingRight(float right)
{
    NO_PADDING
}

void HScrollingFrame::setPaddingBottom(float bottom)
{
    NO_PADDING
}

void HScrollingFrame::setPaddingLeft(float left) {
    NO_PADDING
}

View* HScrollingFrame::create()
{
    return new HScrollingFrame();
}

HScrollingFrame::~HScrollingFrame()
{
    Application::getGlobalInputTypeChangeEvent()->unsubscribe(inputTypeSubscription);
}

} // namespace aurore
