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

    bool isSnackbar() { return Application::getVariant("toast") == "snackbar"; }
    bool isPill() { return Application::getVariant("toast") == "bottom-pill"; }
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
    // SnackbarHostState: one at a time, the next when it is gone
    if (isSnackbar() && !this->getChildren().empty())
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

View* NotificationManager::actionAt(Point point)
{
    for (View* child : this->getChildren())
        if (auto* notification = dynamic_cast<Notification*>(child); notification && notification->getAction() && notification->getAlpha() > 0.0f
            && notification->getAction()->getFrame().pointInside(point))
            return notification->getAction();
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
    // The newest on top (default) or, from the bottom edge, at the bottom
    const std::string& stackVariant = Application::getVariant("toast");
    const bool fromBottom           = stackVariant == "bottom-center" || stackVariant == "bottom-right" || isPill() || isSnackbar();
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
    this->setAlignItems(isPill() || isSnackbar() ? AlignItems::CENTER : AlignItems::STRETCH);
    if (isPill() || isSnackbar())
    {
        this->setWidth((float)Application::ORIGINAL_WINDOW_WIDTH);
        this->setTranslationX(0.0f);
        this->setTranslationY(0.0f);
        this->setHeight(screenHeight - safe.bottom);
        this->setJustifyContent(JustifyContent::FLEX_END);
    }
    else if (variant == "bottom-center" || variant == "bottom-right")
    {
        const float margin = std::max(style.getMetric("aurore/notification/margin_right"), 24.0f);
        const float x      = variant == "bottom-center" ? (Application::ORIGINAL_WINDOW_WIDTH - width) / 2.0f
                                                        : Application::ORIGINAL_WINDOW_WIDTH - width - margin - safe.right;
        this->setTranslationX(x);
        this->setTranslationY(0.0f);
        this->setHeight(screenHeight - safe.bottom - margin);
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
    const bool still = Application::getReduceMotion() || stackVariant == "bottom-center"; // a centered toast only fades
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
    , material(isSnackbar())
{
    const float side = this->material ? SNACKBAR_BUTTON_SIDE : ACTION_SIDE;
    this->setFocusable(false);
    this->setTracksPointer(true);
    this->setShrink(0);
    this->setAlignItems(AlignItems::CENTER);
    this->setJustifyContent(JustifyContent::CENTER);
    this->setHeight(this->material ? SNACKBAR_BUTTON : ACTION_HEIGHT);
    this->setCornerRadius(this->material ? SNACKBAR_BUTTON / 2 : ACTION_RADIUS);
    this->setPadding(0, side, 0, side);
    if (this->material)
        this->setMinWidth(SNACKBAR_BUTTON_WIDTH);

    this->label = new Label();
    this->label->setSingleLine(true);
    if (this->material)
        this->label->setFontSize(SNACKBAR_TEXT);
    this->label->setFontWeight(this->material ? 500 : 600);
    this->label->setText(text);
    this->label->setThemeColor("textColor", this->material ? "aurore/notification/action" : "aurore/notification/text");
    this->addView(this->label);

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
    if (this->material)
        this->layer.draw(vg, this, x, y, width, height, radius, this->label->getTextColor(), true);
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

// Pressed, it does what it says once and the notification goes
void Notification::addAction(const std::optional<ToastAction>& action)
{
    if (!action)
        return;
    this->action = new NotificationAction(action->label, [this, act = action->act]()
        {
        if (!this->leave)
            return;
        const auto leave = std::exchange(this->leave, nullptr);
        leave();
        if (act)
            act(); });
    this->addView(this->action);
}

Notification::Notification(const std::string& text, View* leading, const std::optional<ToastAction>& action)
{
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
        this->label->setGrow(1.0f);
        this->label->setWidth(0);
    }
    this->addView(label);
    if (action)
        this->label->setMarginRight(padding / 2);
    this->addAction(action);
}

Notification::~Notification() = default;

}; // namespace aurore
