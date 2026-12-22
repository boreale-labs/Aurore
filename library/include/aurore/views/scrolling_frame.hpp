// SPDX-FileCopyrightText: 2020-2021 natinusala
// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <memory>

#include <aurore/core/time.hpp>

#include <aurore/core/animation.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/rectangle.hpp>

namespace aurore
{

class NativeScroll;

/// How a ScrollingFrame follows the focus.
enum class ScrollingBehavior
{
    /// Inputs scroll the view like the scroll wheel on a web page, focus changes only when the next view to focus is fully on screen
    /// To work properly, there must be at least one focusable view in the "top" area of the frame (there should not be the need to scroll to see it)
    NATURAL,

    /// The focused view is always in the center, inputs always change focus and scroll immediately
    CENTERED,
};

/// A vertical-only frame that can scroll if its content overflows.
/// This frame can only contain one child view.
/// The content view is detached from the rest of the tree
/// so that its height can grow as much as possible.
class ScrollingFrame : public Box
{
  public:
    /// An empty frame, NATURAL scrolling.
    ScrollingFrame();
    ~ScrollingFrame();

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;
    void onFocusGained() override;
    void onChildFocusGained(View* directChild, View* focusedView) override;
    void onChildFocusLost(View* directChild, View* focusedView) override;
    void willAppear(bool resetState) override;
    void addView(View* view) override;
    void removeView(View* view, bool free = true) override;
    void onLayout() override;
    void setPadding(float top, float right, float bottom, float left) override;
    void setPaddingTop(float top) override;
    void setPaddingRight(float right) override;
    void setPaddingBottom(float bottom) override;
    void setPaddingLeft(float left) override;
    View* getParentNavigationDecision(View* from, View* newFocus, FocusDirection direction) override;
    View* getNextFocus(FocusDirection direction, View* currentView) override;
    View* getDefaultFocus() override;
    enum Sound getFocusSound() override;
    /// The part of the content in view: the local frame moved down by the scroll offset.
    Rect getVisibleFrame();

    /**
     * Sets the content view of this scrolling box. There can only be one
     * content view per scrolling box at a time.
     */
    void setContentView(View* view);

    /**
     * Room left above the content, in the same scroll: what an AppletFrame
     * draws there (iOS's large title) leaves with the page. 0 by default.
     */
    void setTopInset(float inset);
    float getTopInset() const { return this->topInset; }

    /// How far the content is drawn from its place at rest: the offset, or
    /// below 0 while an edge is pulled
    float getDrawnOffsetY();

    /**
     * Sets the scrolling behavior of this scrolling frame.
     * Default is NATURAL.
     */
    void setScrollingBehavior(ScrollingBehavior behavior);

    /**
     * The point at which the origin of the content view is offset from the origin of the scroll view.
     */
    float getContentOffsetY() const
    {
        return contentOffsetY;
    }

    /**
     * Sets the offset from the content view’s origin that corresponds to the receiver’s origin.
     */
    void setContentOffsetY(float value, bool animated);

    /// On by default: the indicator shows while scrolling, then fades
    void setScrollingIndicatorAutoHide(bool autoHide)
    {
        autoHideScrollingIndicator = autoHide;
    }

    /// Whether the scroll bar on the right is drawn at all.
    void setScrollingIndicatorVisible(bool visible)
    {
        showScrollingIndicator = visible;
    }

    /// Makes a frame for XML (`<aurore:ScrollingFrame>`, one child: its content).
    static View* create();

  protected:
    View* contentView             = nullptr;
    Rectangle* scrollingIndicator = nullptr;

    bool updateScrollingOnNextFrame = false;
    bool childFocused               = false;
    bool showScrollingIndicator     = true;
    /// The indicator shows while the content scrolls, then fades away (or
    /// stays, as before, when off)
    bool autoHideScrollingIndicator = true;
    float lastIndicatorOffset       = -1;
    /// The focus waits on the frame itself: the indicator stands for it
    bool indicatorShowsFocus = false;
    Time lastScrollTime      = 0;

    float middleY = 0; ///< y + height/2
    float bottomY = 0; ///< y + height

    float topInset            = 0.0f;
    Animatable contentOffsetY = 0.0f;

    void prebakeScrolling();
    bool updateScrolling(bool animated);
    void startScrolling(bool animated, float newScroll);
    void animateScrolling(float newScroll, float time);
    void scrollAnimationTick();

    float getScrollingAreaTopBoundary();
    float getScrollingAreaHeight();

    float getContentHeight();

    ScrollingBehavior behavior     = ScrollingBehavior::NATURAL;
    bool naturalScrollingCanScroll = false;
    bool isRubberBanding           = false; ///< true while finger is dragging past a scroll boundary
    void naturalScrollingBehaviour();
    void naturalScrollingButtonProcessing(FocusDirection focusDirection, bool* repeat);
    View* findTopMostFocusableView();

    /// The platform's own scrolling (`[scroll]` of the profile), nullptr without one
    NativeScroll* nativeScroll();
    std::unique_ptr<NativeScroll> native;

    void setupScrollingIndicator();
    void updateScrollingIndicatior();

    Event<InputType>::Subscription inputTypeSubscription;
};

} // namespace aurore
