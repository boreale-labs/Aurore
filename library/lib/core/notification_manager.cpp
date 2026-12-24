// SPDX-FileCopyrightText: 2019 natinusala
// SPDX-FileCopyrightText: 2024 xfangfang
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <utility>

#include <aurore/core/application.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/core/notification_manager.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/button.hpp>

#include "../views/control_paint.hpp"

namespace aurore
{

namespace
{
    // The "bottom-pill" variant is libadwaita's AdwToast (_misc.scss, adw-toast-overlay.c): as wide
    // as its text, one at the bottom over the other. Its sizes are its own, not the metrics of the card
    constexpr float PILL_HEIGHT       = 46.0f;
    constexpr float PILL_PADDING      = 18.0f;
    constexpr float PILL_MARGIN       = 24.0f; // under it
    constexpr float PILL_SIDE         = 12.0f; // at least, from the window's sides
    constexpr float PILL_HIDDEN_SCALE = 0.95f;

    // The "snackbar" variant is Material 3's (Snackbar.kt, SnackbarHost.kt): across the bottom of a
    // narrow window, 600 and its margins on a wide one
    constexpr float SNACKBAR_WIDTH        = 624.0f;
    constexpr float SNACKBAR_MIN_HEIGHT   = 48.0f;
    constexpr float SNACKBAR_RADIUS       = 4.0f;
    constexpr float SNACKBAR_START        = 16.0f;
    constexpr float SNACKBAR_END          = 8.0f;
    constexpr float SNACKBAR_VERTICAL     = 14.0f;
    constexpr float SNACKBAR_MARGIN       = 12.0f; // around it
    constexpr float SNACKBAR_HIDDEN_SCALE = 0.8f;
    constexpr float SNACKBAR_TEXT         = 14.0f; // bodyMedium, on lines of 20
    constexpr float SNACKBAR_LINE         = 20.0f;

    constexpr float SNACKBAR_BUTTON       = 40.0f; // a TextButton
    constexpr float SNACKBAR_BUTTON_WIDTH = 58.0f; // at least
    constexpr float SNACKBAR_BUTTON_SIDE  = 12.0f;

    // The button of the others
    constexpr float ACTION_HEIGHT = 32.0f;
    constexpr float ACTION_SIDE   = 10.0f;
    constexpr float ACTION_RADIUS = 6.0f;
    // With a button a notification stays longer: SnackbarDuration.Long, 10 s, for a Short of 4
    constexpr float ACTION_TIME = 2.5f;

    // In the middle of the bottom edge: the variant, or a profile that names none under a look
    // whose sizes have the toasts at the foot of the screen (Cadran's)
    bool isCentered()
    {
        const std::string& variant = Application::getVariant("toast");
        return variant == "bottom-center" || (variant.empty() && Application::getStyle().getMetric("aurore/notification/margin_bottom") > 0.0f);
    }
    bool isSnackbar() { return Application::getVariant("toast") == "snackbar"; }
    bool isPill() { return Application::getVariant("toast") == "bottom-pill"; }
    // WinUI's InfoBar and Kirigami's passive notification: their measures are in core/controls
    ControlKit toastKit() { return parseControlKit(Application::getVariant("toast")); }
    const ToastSpec* nativeToast() { return toastSpec(toastKit()); }

    float cubic(float t) { return t * t * t; }
    float cubicInOut(float t) { return t < 0.5f ? 4.0f * cubic(t) : 1.0f - 4.0f * cubic(1.0f - t); }

    // InfoBar's mark of a piece of news: its two glyphs drawn from Microsoft's own capture of it
    // (a disc of 15 in the 16 of its place)
    class InfoMark : public View
    {
      public:
        explicit InfoMark(float size) { this->setDimensions(size, size); }

        void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override
        {
            const ControlColors c = ControlColors::of(ControlKit::FLUENT, ctx);
            const float cx = x + width / 2 - 0.5f, cy = y + height / 2;
            nvgBeginPath(vg);
            nvgCircle(vg, cx, cy, 7.5f);
            nvgFillColor(vg, this->a(c.fill));
            nvgFill(vg);
            const NVGcolor ink = this->a(c.dark ? nvgRGBA(0, 0, 0, 0xe4) : nvgRGB(255, 255, 255));
            nvgBeginPath(vg);
            nvgCircle(vg, cx, cy - 2.7f, 0.8f);
            nvgFillColor(vg, ink);
            nvgFill(vg);
            markFillRect(vg, cx - 0.6f, cy - 0.4f, 1.2f, 3.6f, 0.6f, ink);
        }
    };
}

NotificationManager::NotificationManager()
{
    float width = Application::getStyle().getMetric("aurore/notification/width");
    this->setWidth(width);
    this->setTranslationX(Application::ORIGINAL_WINDOW_WIDTH - width);
    this->setAxis(Axis::COLUMN);
}

void NotificationManager::notify(const std::string& text, View* leading, const std::optional<ToastAction>& action)
{
    // SnackbarHostState, StackedNotificationsBehavior: one at a time, the next when it is gone
    const ToastSpec* spec = nativeToast();
    if ((isSnackbar() || (spec && spec->count == 1)) && !this->getChildren().empty())
    {
        this->waiting.push_back({ text, leading, action });
        Logger::debug("Notification \"{}\" waits, {} in line", text, this->waiting.size());
        return;
    }
    this->put(text, leading, action);
}

void NotificationManager::remove(Notification* notification)
{
    this->removeView(notification);
    if (this->waiting.empty() || !this->getChildren().empty())
        return;
    const Notice next = this->waiting.front();
    this->waiting.pop_front();
    this->put(next.text, next.leading, next.action);
}

View* NotificationManager::viewAt(Point point)
{
    for (View* child : this->getChildren())
    {
        auto* notification = dynamic_cast<Notification*>(child);
        if (!notification || notification->getAlpha() <= 0.0f)
            continue;
        for (NotificationAction* button : { notification->getAction(), notification->getClose() })
            if (button && button->getFrame().pointInside(point))
                return button;
        // A platform's own covers what is under it; the others let a press through
        if (nativeToast() && notification->getFrame().pointInside(point))
            return notification;
    }
    return nullptr;
}

// From where it is to the end of its timer's last step
void NotificationManager::leaveOn(Notification* notification, float from, float to, float ms, const MotionCurve& curve)
{
    Animatable& timer = notification->timeoutTimer;
    timer.setEndCallback([](bool) {}); // stopped, it would be removed now
    timer.reset(from);
    timer.addStep(to, (int)ms, curve);
    timer.setEndCallback([this, notification](bool)
        { this->remove(notification); });
    timer.start();
}

void NotificationManager::put(const std::string& text, View* leading, const std::optional<ToastAction>& action)
{
    // Create the notification
    aurore::Logger::debug("Showing notification \"{}\"", text);

    auto* notification = new Notification(text, leading, action);

    if (const ToastSpec* spec = nativeToast())
    {
        // The newest over the others
        this->addView(notification, 0);
        this->place(*spec);
        Logger::verbose("Toast variant \"{}\"", Application::getVariant("toast"));
        // As long as the platform's with a button as without, where it says how long
        const float longer = spec->count == 1 && action ? ACTION_TIME : 1.0f;
        this->animate(notification, *spec, Application::getStyle().getMetric("aurore/animations/notification_show"),
            Application::getStyle().getMetric("aurore/animations/notification_timeout") * longer);
        return;
    }

    // The newest on top (default) or, from the bottom edge, at the bottom
    const std::string& stackVariant = Application::getVariant("toast");
    const bool fromBottom           = isCentered() || stackVariant == "bottom-right" || isPill() || isSnackbar();
    if (fromBottom)
        this->addView(notification);
    else
        this->addView(notification, 0);

    // Where the stack sits, from the style as it is now (an app may set it
    // after the manager is made),
    auto style  = Application::getStyle();
    float width = style.getMetric("aurore/notification/width");
    this->setWidth(width);
    // and clear of the safe area
    const Insets safe = Application::getSafeArea();
    // The profile's toast variant: "bottom-center", "bottom-right", "bottom-pill" and "snackbar"
    // stack from the bottom edge up; "top-right", or none, is the core's corner
    const std::string& variant = Application::getVariant("toast");
    const float screenHeight   = (float)Application::ORIGINAL_WINDOW_HEIGHT;
    this->setAlignItems(isPill() || isSnackbar() || isCentered() ? AlignItems::CENTER : AlignItems::STRETCH);
    if (isPill() || isSnackbar())
    {
        this->setWidth((float)Application::ORIGINAL_WINDOW_WIDTH);
        this->setTranslationX(0.0f);
        this->setTranslationY(0.0f);
        this->setHeight(screenHeight - safe.bottom);
        this->setJustifyContent(JustifyContent::FLEX_END);
    }
    else if (isCentered() || variant == "bottom-right")
    {
        const float margin = std::max(style.getMetric("aurore/notification/margin_right"), 24.0f);
        const float x      = isCentered() ? (Application::ORIGINAL_WINDOW_WIDTH - width) / 2.0f
                                          : Application::ORIGINAL_WINDOW_WIDTH - width - margin - safe.right;
        this->setTranslationX(x);
        this->setTranslationY(0.0f);
        // Its own margin when the profile says one; else as far from the bottom as from the side
        const float below = style.getMetric("aurore/notification/margin_bottom");
        this->setHeight(screenHeight - safe.bottom - (below > 0.0f ? below : margin));
        this->setJustifyContent(JustifyContent::FLEX_END);
    }
    else
    {
        this->setHeight(View::AUTO);
        this->setJustifyContent(JustifyContent::FLEX_START);
        this->setTranslationX(Application::ORIGINAL_WINDOW_WIDTH - width - style.getMetric("aurore/notification/margin_right") - safe.right);
        this->setTranslationY(style.getMetric("aurore/notification/margin_top") + safe.top);
    }
    Logger::verbose("Toast variant \"{}\"", variant.empty() ? "default" : variant);

    // Timeout timer
    float timeout = style.getMetric("aurore/animations/notification_timeout") * (action ? ACTION_TIME : 1.0f);
    float show    = style.getMetric("aurore/animations/notification_show");
    float slide   = style.getMetric("aurore/notification/slide");
    if (isPill())
    {
        this->animatePill(notification, show, timeout);
        return;
    }
    if (isSnackbar())
    {
        this->animateSnackbar(notification, timeout);
        return;
    }
    notification->timeoutTimer.reset(slide);
    const int showTime = (int)Motion::duration(MotionRole::TOAST, show);
    notification->timeoutTimer.addStep(0.0f, showTime, Motion::curve(MotionRole::TOAST, EasingFunction::quadraticOut));
    notification->timeoutTimer.addStep(0.0f, (int)timeout, EasingFunction::linear);
    notification->timeoutTimer.addStep(slide, showTime, Motion::curve(MotionRole::TOAST, EasingFunction::quadraticOut));

    // Reduced motion: the toast fades in and out where it stays
    const bool still = Application::getReduceMotion() || isCentered(); // a centered toast only fades
    notification->timeoutTimer.setTickCallback([notification, slide, still]()
        {
            float position = notification->timeoutTimer.getValue();
            notification->setTranslationX(still ? 0.0f : position);
            notification->setAlpha(1.0f - position / slide); });

    notification->timeoutTimer.setEndCallback([this, notification](bool finished)
        { this->remove(notification); });

    notification->timeoutTimer.start();
    notification->leave = [this, notification, slide, showTime]()
    { this->leaveOn(notification, notification->timeoutTimer.getValue(), slide, (float)showTime, Motion::curve(MotionRole::TOAST, EasingFunction::quadraticOut)); };
}

// Up from under the window's edge, opaque; then away where it is, smaller and fading
void NotificationManager::animatePill(Notification* notification, float show, float timeout)
{
    const int time           = (int)Motion::duration(MotionRole::TOAST, show);
    const MotionCurve easing = Motion::curve(MotionRole::TOAST, EasingFunction::quadraticOut);
    const bool still         = Application::getReduceMotion();
    Animatable& timer        = notification->timeoutTimer;
    timer.reset(0.0f);
    timer.addStep(1.0f, time, easing);
    timer.addStep(1.0f, (int)timeout, EasingFunction::linear);
    timer.addStep(2.0f, time, easing);
    auto tick = [notification, still]()
    {
        const float value = notification->timeoutTimer.getValue();
        const float in = std::min(value, 1.0f), out = std::max(value - 1.0f, 0.0f);
        notification->setTranslationY(still ? 0.0f : (1.0f - in) * (PILL_HEIGHT + PILL_MARGIN + PILL_SIDE));
        notification->setScale(still ? 1.0f : 1.0f + (PILL_HIDDEN_SCALE - 1.0f) * out);
        notification->setAlpha(still ? in * (1.0f - out) : 1.0f - out);
    };
    tick();
    timer.setTickCallback(tick);
    timer.setEndCallback([this, notification](bool)
        { this->remove(notification); });
    timer.start();
    notification->leave = [this, notification, time, easing]()
    { this->leaveOn(notification, 1.0f, 2.0f, (float)time, easing); };
}

// SnackbarHost's FadeInFadeOutWithScale: it grows as it appears, with the springs of what moves
// (FastSpatial) and of the colours (FastEffects), and goes the same way
void NotificationManager::animateSnackbar(Notification* notification, float timeout)
{
    static const MotionSpec spatial = parseMotionSpec("spring(1400, 0.9)").value();
    static const MotionSpec effects = parseMotionSpec("spring(3800, 1)").value();
    const bool still                = Application::getReduceMotion();
    const float speed               = Motion::scaled(1.0f); // the user's, 0 without animations
    const float last                = std::max(1.0f, std::max(spatial.duration, effects.duration) * speed);
    // A clock in milliseconds: both springs are read from it, in then out
    const float leave = last + timeout;
    Animatable& timer = notification->timeoutTimer;
    timer.reset(0.0f);
    timer.addStep(leave + last, (int)(leave + last), EasingFunction::linear);
    auto tick = [notification, still, speed, leave]()
    {
        const float at    = notification->timeoutTimer.getValue();
        const bool out    = at >= leave;
        const float since = out ? at - leave : at;
        const float moved = speed > 0.0f ? spatial.progress(since / speed) : 1.0f;
        const float faded = speed > 0.0f ? std::clamp(effects.progress(since / speed), 0.0f, 1.0f) : 1.0f;
        const float size  = out ? 1.0f - moved : moved;
        notification->setScale(still ? 1.0f : SNACKBAR_HIDDEN_SCALE + (1.0f - SNACKBAR_HIDDEN_SCALE) * size);
        notification->setAlpha(out ? 1.0f - faded : faded);
    };
    tick();
    timer.setTickCallback(tick);
    timer.setEndCallback([this, notification](bool)
        { this->remove(notification); });
    timer.start();
    notification->leave = [this, notification, leave, last]()
    { this->leaveOn(notification, leave, leave + last, last, EasingFunction::linear); };
}

// Along the bottom edge: at the end (Windows), or in the middle and one over the other (KDE)
void NotificationManager::place(const ToastSpec& spec)
{
    const Insets safe = Application::getSafeArea();
    const bool alone  = spec.count == 1;
    this->setAlignItems(alone ? AlignItems::FLEX_END : AlignItems::CENTER);
    this->setJustifyContent(JustifyContent::FLEX_END);
    this->setWidth((float)Application::ORIGINAL_WINDOW_WIDTH - (alone ? spec.margin + safe.right : 0.0f));
    this->setHeight((float)Application::ORIGINAL_WINDOW_HEIGHT - spec.margin - safe.bottom);
    this->setTranslationX(0.0f);
    this->setTranslationY(0.0f);
}

// A clock: 0 to 1 it comes, 1 it stays, 1 to 2 it goes. The mouse over it stops its time, which
// starts again whole when the mouse leaves (both toolkits). One that does not travel is there at
// once, and gone at once: InfoBar has no animation of its own.
void NotificationManager::animate(Notification* notification, const ToastSpec& spec, float show, float timeout)
{
    const int time    = spec.travel > 0.0f ? (int)Motion::duration(MotionRole::TOAST, show) : 0;
    Animatable& timer = notification->timeoutTimer;

    const auto start = [this, notification, time, timeout](float from)
    {
        Animatable& timer = notification->timeoutTimer;
        timer.setEndCallback([](bool) {});
        timer.reset(from);
        if (from < 1.0f)
            timer.addStep(1.0f, time, EasingFunction::linear);
        timer.addStep(1.0f, (int)timeout, EasingFunction::linear);
        if (time > 0)
            timer.addStep(2.0f, time, EasingFunction::linear);
        timer.setEndCallback([this, notification](bool)
            { this->remove(notification); });
        timer.start();
    };
    notification->hold = [notification, start](bool over)
    {
        if (!over)
        {
            start(1.0f);
            return;
        }
        notification->timeoutTimer.setEndCallback([](bool) {});
        notification->timeoutTimer.reset(1.0f);
    };
    notification->leave = [this, notification, time]()
    { this->leaveOn(notification, std::max(notification->timeoutTimer.getValue(), 1.0f), 2.0f, (float)std::max(time, 1), EasingFunction::linear); };

    timer.setTickCallback([this, &spec]
        { this->moveStack(spec); });
    start(time > 0 ? 0.0f : 1.0f);
    this->moveStack(spec);

    // Too many: the oldest goes, or the one before it when the mouse is over that one
    std::vector<Notification*> staying;
    for (View* child : this->getChildren())
        if (auto* other = dynamic_cast<Notification*>(child); other && other->leave && other->timeoutTimer.getValue() <= 1.0f)
            staying.push_back(other);
    if ((int)staying.size() > spec.count)
    {
        Notification* oldest = staying.back();
        if (oldest->isHovered())
            oldest = staying[staying.size() - 2];
        Logger::debug("Notification: over {} on screen, the oldest leaves", spec.count);
        std::exchange(oldest->leave, nullptr)();
    }
}

// PassiveNotificationsManager's `add`, `displaced` and `remove`: each comes down from over its
// place as it appears; one that goes falls under the edge, shrinks to its bottom and fades, while
// those over it come down
void NotificationManager::moveStack(const ToastSpec& spec)
{
    if (spec.travel <= 0.0f)
        return;
    const bool still         = Application::getReduceMotion();
    const MotionCurve coming = Motion::curve(MotionRole::TOAST, EasingFunction::cubicOut);
    std::vector<View*>& all  = this->getChildren();
    float under = 0.0f, down = 0.0f;
    for (auto child = all.rbegin(); child != all.rend(); ++child)
    {
        auto* notification = dynamic_cast<Notification*>(*child);
        if (!notification)
            continue;
        const float clock  = notification->timeoutTimer.getValue();
        const float in     = coming.at(std::min(clock, 1.0f));
        const float left   = std::clamp(clock - 1.0f, 0.0f, 1.0f);
        const float gone   = cubic(left);
        const float height = notification->getHeight();
        notification->setAlpha(in * (1.0f - gone));
        // Scaled around its middle: its bottom stays where it is
        const float fall = left > 0.0f ? gone * (height / 2.0f + under + height + spec.travel) : down;
        notification->setTranslationY(still ? 0.0f : fall - (1.0f - in) * spec.travel);
        notification->setScale(still ? 1.0f : 1.0f - gone);
        down += cubicInOut(left) * (height + spec.gap);
        under += height + spec.gap;
    }
}

NotificationManager::~NotificationManager()
{
    for (const Notice& notice : this->waiting)
        delete notice.leading;
    std::vector<View*> views = this->getChildren();
    for (auto& view : views)
    {
        auto notification = dynamic_cast<Notification*>(view);
        if (!notification)
            continue;
        // Stopped without its end callback, which would remove the view
        // from a manager being destroyed
        notification->timeoutTimer.setEndCallback([](bool) {});
        notification->timeoutTimer.stop();
    }
}

NotificationAction::NotificationAction(const std::string& text, std::function<void()> press)
    : Box(Axis::ROW)
    , kit(isSnackbar() ? ControlKit::MATERIAL : nativeToast() ? toastKit()
                                                              : ControlKit::NONE)
{
    const bool material   = this->kit == ControlKit::MATERIAL;
    const ToastSpec* spec = toastSpec(this->kit);
    const float side      = spec ? spec->buttonPadding : material ? SNACKBAR_BUTTON_SIDE
                                                                  : ACTION_SIDE;
    this->setFocusable(false);
    this->setTracksPointer(true);
    this->setShrink(0);
    this->setAlignItems(AlignItems::CENTER);
    this->setJustifyContent(JustifyContent::CENTER);
    this->setHeight(spec ? spec->buttonHeight : material ? SNACKBAR_BUTTON
                                                         : ACTION_HEIGHT);
    this->setCornerRadius(spec ? spec->buttonRadius : material ? SNACKBAR_BUTTON / 2
                                                               : ACTION_RADIUS);
    this->setPadding(0, side, 0, side);
    if (material)
        this->setMinWidth(SNACKBAR_BUTTON_WIDTH);
    else if (spec)
        this->setMinWidth(spec->buttonMinWidth);

    if (text.empty() && spec)
        this->setDimensions(spec->close, spec->close);
    else
    {
        this->label = new Label();
        this->label->setSingleLine(true);
        if (material)
            this->label->setFontSize(SNACKBAR_TEXT);
        else if (spec)
            this->label->setFontSize(spec->text.size);
        this->label->setFontWeight(spec ? spec->text.weight : material ? 500
                                                                       : 600);
        this->label->setText(text);
        this->label->setThemeColor("textColor", spec ? BUTTONSTYLE_DEFAULT.enabledLabelColor : material ? "aurore/notification/action"
                                                                                                        : "aurore/notification/text");
        this->addView(this->label);
    }

    this->layer.follow(this);
    this->addGestureRecognizer(new TapGestureRecognizer([this, press](TapGestureStatus status, Sound* sound)
        {
        this->setStyleState(StyleState::PRESSED, status.state == GestureState::UNSURE);
        if (status.state != GestureState::END)
            return;
        *sound = SOUND_CLICK;
        press(); }));
}

void NotificationAction::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    const float radius = this->getCornerRadius();
    if (this->kit == ControlKit::MATERIAL)
        this->layer.draw(vg, this, x, y, width, height, radius, this->label->getTextColor(), true);
    else if (this->kit != ControlKit::NONE)
    {
        // The toolkit's own button at rest, under the pointer and pressed, as views/button.cpp has it
        const ControlColors c   = ControlColors::of(this->kit, ctx);
        const MotionSpec motion = markStateMotion(this->kit);
        const float ms          = Motion::scaled(motion.duration);
        const bool held         = this->hasStyleState(StyleState::PRESSED);
        this->hover.to(held || this->hasStyleState(StyleState::HOVER) ? 1.0f : 0.0f, ms, motion.curve);
        this->press.to(held ? 1.0f : 0.0f, ms, motion.curve);
        const NVGcolor face = ctx->theme[BUTTONSTYLE_DEFAULT.enabledBackgroundColor];
        if (!this->label)
            this->drawCross(vg, Rect(x, y, width, height), ctx);
        else if (this->kit == ControlKit::FLUENT)
            markFluentButton(vg, x, y, width, height, radius, c.dark, face, this->hover.get(), this->press.get(), true, this->getAlpha());
        else // QStyle keeps 1 around the frame, for the line of shadow under it
            markBreezeButton(vg, x + 1, y + 1, width - 2, height - 2, radius, face, face, markMixColor(face, this->label->getTextColor(), 0.2f), c.fill, this->hover.get(), this->press.get(), true, this->getAlpha());
    }
    else if (const bool pressed = this->hasStyleState(StyleState::PRESSED); pressed || this->hasStyleState(StyleState::HOVER))
    {
        NVGcolor wash = this->label->getTextColor();
        wash.a *= pressed ? 0.19f : 0.1f;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, width, height, radius);
        nvgFillColor(vg, this->a(wash));
        nvgFill(vg);
    }
    Box::draw(vg, x, y, width, height, style, ctx);
}

// InfoBar's close button: nothing at rest, SubtleFillColorSecondary under the pointer and Tertiary pressed
void NotificationAction::drawCross(NVGcontext* vg, const Rect& box, FrameContext* ctx)
{
    const ControlColors c = ControlColors::of(this->kit, ctx);
    const float hover = this->hover.get(), press = this->press.get();
    NVGcolor wash = c.dark ? nvgRGBAf(1, 1, 1, markMix(0x0f, 0x0a, press) / 255.0f) : nvgRGBAf(0, 0, 0, markMix(0x09, 0x06, press) / 255.0f);
    markFillRect(vg, box.getMinX(), box.getMinY(), box.getWidth(), box.getHeight(), this->getCornerRadius(), this->a(markFade(wash, hover)));

    const float half = toastSpec(this->kit)->closeCross / 2;
    const float cx = box.getMidX(), cy = box.getMidY();
    nvgBeginPath(vg);
    for (const float side : { 1.0f, -1.0f })
    {
        nvgMoveTo(vg, cx - half * side, cy - half);
        nvgLineTo(vg, cx + half * side, cy + half);
    }
    nvgStrokeColor(vg, this->a(markMixColor(ctx->theme["aurore/notification/text"], ctx->theme["aurore/text_secondary"], press)));
    nvgStrokeWidth(vg, 1);
    nvgStroke(vg);
}

float NotificationAction::getFullWidth() const
{
    const ToastSpec* spec = toastSpec(this->kit);
    const float text      = this->label ? markTextWidth(this->label) : 0.0f;
    return spec ? std::max(text + 2 * spec->buttonPadding, spec->buttonMinWidth) : text;
}

// It goes, once
void Notification::dismiss()
{
    if (this->leave)
        std::exchange(this->leave, nullptr)();
}

// Pressed, it does what it says once and the notification goes
NotificationAction* Notification::makeAction(const ToastAction& action)
{
    return new NotificationAction(action.label, [this, act = action.act]()
        {
        if (!this->leave)
            return;
        this->dismiss();
        if (act)
            act(); });
}

void Notification::addAction(const std::optional<ToastAction>& action)
{
    if (!action)
        return;
    this->action = this->makeAction(*action);
    this->addView(this->action);
}

bool Notification::isHovered()
{
    for (View* view : { (View*)this, (View*)this->action, (View*)this->close })
        if (view && view->hasStyleState(StyleState::HOVER))
            return true;
    return false;
}

void Notification::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (this->hold && this->leave && this->timeoutTimer.getValue() == 1.0f && this->isHovered() != this->held)
    {
        this->held = !this->held;
        this->hold(this->held);
    }
    if (this->spec && this->spec->border > 0)
    {
        // InfoBar's outline is translucent over the page, its fill stops inside it. Over a screen
        // and not in its layout, it has the page's colour under it
        const float in = this->spec->border, radius = this->spec->radius;
        const NVGcolor page = ctx->theme["aurore/background"];
        markFillRect(vg, x, y, width, height, radius, this->a(markFade(page, page.a > 0.0f ? 1.0f / page.a : 1.0f)));
        markFillRect(vg, x + in, y + in, width - 2 * in, height - 2 * in, radius - in, this->a(ctx->theme["aurore/notification/background"]));
        markStrokeRect(vg, x, y, width, height, radius, in, this->a(ctx->theme["aurore/list/border"]));
    }
    Box::draw(vg, x, y, width, height, style, ctx);
}

// A platform's own (ToastSpec): the mark, the text, its button beside it or under it, the cross
void Notification::fill(const ToastSpec& spec, const std::string& text, View* leading, const std::optional<ToastAction>& action)
{
    this->spec         = &spec;
    const float window = (float)Application::ORIGINAL_WINDOW_WIDTH;
    this->setTracksPointer(true);
    this->setAlignItems(AlignItems::FLEX_START);
    this->setShrink(0);
    this->setMarginTop(spec.gap);
    this->setCornerRadius(spec.radius);
    this->setPadding(spec.border);
    if (spec.minHeight > 0)
        this->setMinHeight(spec.minHeight + 2 * spec.border);
    if (spec.border <= 0)
    {
        this->setThemeColor("backgroundColor", "aurore/notification/background");
        this->setElevation(ElevationRole::TOAST);
    }
    // KDE's goes when it is pressed; Windows' takes the press, and has its cross
    if (spec.close <= 0)
        this->addGestureRecognizer(new TapGestureRecognizer(this, [this]
            { this->dismiss(); }));
    else
        this->addGestureRecognizer(new TapGestureRecognizer(this, [] {}));

    this->label = new Label();
    this->label->setFontSize(spec.text.size);
    this->label->setFontWeight(spec.text.weight);
    this->label->setLineHeight(spec.text.line / spec.text.size);
    this->label->setText(text);
    this->label->setThemeColor("textColor", "aurore/notification/text");
    if (action)
        this->action = this->makeAction(*action);

    float before = 0.0f;
    if (spec.icon > 0)
    {
        // An icon of the app's takes the place of the platform's mark, at its size
        auto* icon = leading ? leading : new InfoMark(spec.icon);
        if (auto* glyph = dynamic_cast<Label*>(leading))
            glyph->setFontSize(spec.icon);
        else if (leading)
            leading->setDimensions(spec.icon, spec.icon);
        auto* place = new Box(Axis::ROW);
        place->setAlignItems(AlignItems::CENTER);
        place->setJustifyContent(JustifyContent::CENTER);
        place->setDimensions(spec.icon, spec.icon);
        place->setShrink(0);
        icon->setMargins(0, 0, 0, 0);
        place->addView(icon);
        const float above = (spec.minHeight - spec.icon) / 2;
        place->setMargins(above, spec.iconGap, above, spec.paddingLeft);
        this->addView(place);
        before = spec.icon + spec.iconGap;
    }
    else if (leading)
    {
        leading->setMarginRight(spec.iconGap);
        leading->setMarginLeft(spec.paddingLeft);
        this->addView(leading);
        before = std::max(leading->getWidth(), 0.0f) + spec.iconGap;
    }

    const ToastFit fit = fitToast(spec, markTextWidth(this->label), this->action ? this->action->getFullWidth() : 0.0f, before, window);
    if (fit.text < markTextWidth(this->label))
        this->label->setWidth(fit.text);
    else
        this->label->setSingleLine(true);
    this->setWidth(fit.width);

    // A label is as high as its letters: what is left of a line goes around them
    const float line  = (spec.text.line - spec.text.size) / 2;
    const bool beside = this->action && !fit.under;
    const float left  = before > 0 ? 0.0f : spec.paddingLeft;
    auto* panel       = new Box(fit.under ? Axis::COLUMN : Axis::ROW);
    panel->setShrink(1);
    panel->setGrow(1);
    panel->setMargins(0, spec.paddingRight, 0, left);
    panel->setAlignItems(beside && spec.buttonTop <= 0 ? AlignItems::CENTER : AlignItems::FLEX_START);
    // Beside a button that has its own place, the text only keeps its top
    const float under = beside && spec.buttonTop > 0 ? 0.0f : spec.paddingBottom;
    this->label->setMargins(spec.paddingTop + line, 0, line + (fit.under ? 0.0f : under), 0);
    panel->addView(this->label);
    if (this->action)
    {
        this->action->setWidth(this->action->getFullWidth());
        if (fit.under)
            this->action->setMargins(spec.buttonUnder, 0, spec.paddingBottom, 0);
        else
            this->action->setMargins(spec.buttonTop > 0 ? spec.buttonTop : spec.paddingTop, 0, spec.buttonTop > 0 ? 0.0f : spec.paddingBottom, spec.buttonGap);
        panel->addView(this->action);
    }
    this->addView(panel);

    if (spec.close > 0)
    {
        this->close = new NotificationAction("", [this]
            { this->dismiss(); });
        this->close->setMargins(spec.closeMargin, spec.closeMargin, spec.closeMargin, spec.closeMargin);
        this->addView(this->close);
    }
    if (spec.icon <= 0 && leading)
        this->setAlignItems(AlignItems::CENTER);
}

Notification::Notification(const std::string& text, View* leading, const std::optional<ToastAction>& action)
{
    if (const ToastSpec* own = nativeToast())
    {
        this->fill(*own, text, leading, action);
        return;
    }
    auto style = Application::getStyle();
    this->setThemeColor("backgroundColor", "aurore/notification/background");
    if (isPill())
    {
        this->setCornerRadius(PILL_HEIGHT / 2);
        this->setElevation(ElevationRole::TOAST);
        this->setAlignItems(AlignItems::CENTER);
        this->setHeight(PILL_HEIGHT);
        this->setShrink(0);
        this->setMaxWidth((float)Application::ORIGINAL_WINDOW_WIDTH - 2 * PILL_SIDE);
        this->setPadding(0, PILL_PADDING, 0, PILL_PADDING);
        this->setMarginTop(PILL_SIDE);
        this->setMarginBottom(PILL_MARGIN);
        this->label = new Label();
        this->label->setSingleLine(true);
        this->label->setFontWeight(700);
        this->label->setText(text);
        this->label->setShrink(1);
        this->label->setThemeColor("textColor", "aurore/notification/text");
        if (leading)
        {
            leading->setMarginRight(6);
            this->addView(leading);
        }
        this->addView(this->label);
        if (action)
        {
            this->label->setMarginRight(PILL_SIDE);
            this->setPaddingRight(PILL_SIDE / 2);
        }
        this->addAction(action);
        return;
    }
    this->setCornerRadius(style.getMetric("aurore/notification/corner_radius"));
    if (isSnackbar())
    {
        this->setCornerRadius(SNACKBAR_RADIUS);
        this->setElevation(ElevationRole::TOAST);
        this->setAlignItems(AlignItems::CENTER);
        this->setShrink(0);
        this->setWidth(std::min(SNACKBAR_WIDTH, (float)Application::ORIGINAL_WINDOW_WIDTH - 2 * SNACKBAR_MARGIN));
        this->setMinHeight(SNACKBAR_MIN_HEIGHT);
        this->setPadding(0, SNACKBAR_END, 0, SNACKBAR_START);
        this->setMarginBottom(SNACKBAR_MARGIN);
        this->label = new Label();
        this->label->setFontSize(SNACKBAR_TEXT);
        this->label->setLineHeight(SNACKBAR_LINE / SNACKBAR_TEXT);
        this->label->setText(text);
        this->label->setGrow(1.0f);
        this->label->setWidth(0);
        // Around the text and not the button, which is higher than a line. A label is as high as its
        // letters: what is left of a line goes around them
        const float above = SNACKBAR_VERTICAL + (SNACKBAR_LINE - SNACKBAR_TEXT) / 2;
        this->label->setMargins(above, action ? SNACKBAR_END : 0, above, 0);
        this->label->setThemeColor("textColor", "aurore/notification/text");
        if (leading)
        {
            leading->setMarginRight(SNACKBAR_MARGIN);
            this->addView(leading);
        }
        this->addView(this->label);
        this->addAction(action);
        return;
    }
    this->setElevation(ElevationRole::TOAST);
    this->setMarginBottom(style.getMetric("aurore/notification/spacing"));
    float padding = style.getMetric("aurore/notification/padding");
    this->setPadding(padding);
    float width = style.getMetric("aurore/notification/width");
    // A centered one is as wide as its text, up to there
    const bool fits = isCentered();
    if (fits)
        this->setMaxWidth(width);
    else
        this->setWidth(width);
    this->label = new Label();
    this->label->setText(text);
    this->label->setThemeColor("textColor", "aurore/notification/text");
    if (leading || action)
    {
        // The text beside it, wrapping in what is left.
        this->setAlignItems(AlignItems::CENTER);
        if (leading)
            this->addView(leading);
        if (fits)
            this->label->setShrink(1.0f);
        else
        {
            this->label->setGrow(1.0f);
            this->label->setWidth(0);
        }
    }
    this->addView(label);
    if (action)
        this->label->setMarginRight(padding / 2);
    this->addAction(action);
}

Notification::~Notification() = default;

}; // namespace aurore
