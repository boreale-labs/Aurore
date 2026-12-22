// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// The scrolling of the platform a profile is for (`[scroll]`): its flings, its
// edges, its wheel and its bar, for a frame of either direction. The laws are
// in core/scroll_physics.hpp; ScrollingFrame and HScrollingFrame keep the
// offset, and use this only when the profile has a `[scroll]`.

#include <functional>

#include <nanovg.h>
#include <aurore/core/geometry.hpp>
#include <aurore/core/scroll_physics.hpp>
#include <aurore/core/time.hpp>
#include <aurore/core/touch/pan_gesture.hpp>

namespace aurore
{

class View;

class NativeScroll : public Ticking
{
  public:
    /// What the frame says and does, along the way it scrolls
    struct Host
    {
        View* view    = nullptr;
        bool vertical = true;
        std::function<float()> content; ///< how long the content is
        std::function<float()> offset; ///< where it is now, what goes past an edge included
        /// Moves the content there: `offset` within it, `over` px past the
        /// edge when the content itself follows (a rubber edge), else 0
        std::function<void(float offset, float over)> move;
    };

    explicit NativeScroll(Host host);

    /// Whether the profile in use scrolls its own way
    static bool active() { return ScrollSettings::spec() != nullptr; }

    /// A gesture of the frame's recognizer: a drag, a release or the wheel
    void gesture(const PanGestureStatus& status);
    /// The frame moves the content itself (the focus, the app): this lets go
    void cancel();
    /// Whether the offset is this one's for now
    bool isBusy() const { return this->mode != Mode::IDLE; }
    /// How far past an edge, as displayed: below 0 at the start, above at the end
    float getOver() const { return this->over; }

    /// Before the content is drawn, in `frame`: a stretched edge's scale
    void beforeContent(NVGcontext* vg, const Rect& frame);
    /// After it: the light of a pulled edge, and the bar
    void afterContent(NVGcontext* vg, const Rect& frame, bool showBar, bool autoHide);

    /// The thumb as it was last drawn (empty when it was not)
    const Rect& getThumb() const { return this->thumb; }
    /// The bar's opacity as it was last drawn, 0 to 1
    float getBarOpacity() const { return this->drawnOpacity; }

  protected:
    bool onUpdate(Time delta) override;

  private:
    enum class Mode
    {
        IDLE,
        DRAG, // a finger holds the content
        THUMB, // the pointer holds the thumb
        GLIDE, // a fling, or an edge giving back
        WHEEL, // on its way to a notch
        HOLD, // the wheel past an edge: let go once it stops
    };

    // A value on its way from one to another, on the clock
    struct Fade
    {
        float from = 0.0f;
        float to   = 0.0f;
        Time start = 0;
        MotionSpec motion;

        float at(Time now) const;
        bool moving(Time now) const;
        void go(float target, Time now, const MotionSpec& motion);
    };

    float along(const Point& point) const { return this->host.vertical ? point.y : point.x; }
    float viewport() const;
    float limit() const;
    void sync();
    void show(float position, float over);
    void run(Mode mode);
    void letGo(float velocity);
    void press(const PanGestureStatus& status);
    void drag(const PanGestureStatus& status);
    void wheel(float notches);
    void wheelPast(float delta, Time now);
    Rect place(const Rect& frame, float position, float length, float width, float margin) const;
    void drawGlow(NVGcontext* vg, const Rect& frame) const;
    void drawBar(NVGcontext* vg, const Rect& frame, bool autoHide);

    static constexpr float UNSEEN = -1e9f; // no offset yet

    Host host;
    Mode mode      = Mode::IDLE;
    float position = 0.0f; // within the content
    float over     = 0.0f;
    float elapsed  = 0.0f; // ms in the mode

    ScrollGlide glide;
    float dragBase  = 0.0f; // where the finger would have taken the content at its start
    bool pressedBar = false;
    float pressAt   = 0.0f;
    float pressFrom = 0.0f; // the offset when the thumb was pressed

    float wheelFrom   = 0.0f;
    float wheelTo     = 0.0f;
    float wheelMs     = 0.0f;
    float wheelPull   = 0.0f; // the wheel's way past the edge
    Time lastWheel    = 0;
    float lastStep    = 0.0f;
    int shrinking     = 0;
    float ignoredSide = 0.0f; // the end of a momentum that already bounced

    Fade shown;
    Fade wide;
    bool hovered     = false;
    Time hoverSince  = 0;
    Time lastMove    = 0;
    float lastOffset = UNSEEN;
    Point lastPointer;
    Rect thumb;
    float drawnOpacity = 0.0f;
};

} // namespace aurore
