// SPDX-FileCopyrightText: 2019 natinusala
// SPDX-FileCopyrightText: 2024 xfangfang
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <deque>

#include <aurore/core/animation.hpp>
#include <aurore/core/box.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/core/hook_types.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/state_layer.hpp>

// TODO: check in HOS that the animation duration + notification timeout are correct
namespace aurore
{

/// The button of a notification, or without a text the cross that closes it: under a finger or
/// a mouse only, it takes no focus
class NotificationAction : public Box
{
  public:
    NotificationAction(const std::string& text, std::function<void()> press);

    /// How wide it is with its text, before any layout
    float getFullWidth() const;

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::BUTTON; }
    std::string getDefaultAccessibilityLabel() override { return this->label ? this->label->getFullText() : ""; }

  private:
    Label* label = nullptr;
    ControlKit kit; ///< whose button it is, NONE for the core's
    StateLayer layer;
    ControlTransition hover, press;

    void drawCross(NVGcontext* vg, const Rect& box, FrameContext* ctx);
};

class Notification : public Box
{
  public:
    // `leading` (an icon, owned by the notification) before the text.
    explicit Notification(const std::string& text, View* leading = nullptr, const std::optional<ToastAction>& action = std::nullopt);
    ~Notification() override;

    Animatable timeoutTimer;
    /// Starts its way out before its time
    std::function<void()> leave;
    /// Stops its time while the mouse is over it (true), then starts it again; empty for one that goes on
    std::function<void(bool)> hold;

    NotificationAction* getAction() const { return this->action; }
    /// The cross that closes it (Windows)
    NotificationAction* getClose() const { return this->close; }
    /// The mouse is over it, or over a button of it
    bool isHovered();

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  private:
    Label* label;
    NotificationAction* action = nullptr;
    NotificationAction* close  = nullptr;
    bool held                  = false;
    const ToastSpec* spec      = nullptr; ///< the platform's own

    NotificationAction* makeAction(const ToastAction& action);
    void addAction(const std::optional<ToastAction>& action);
    void fill(const ToastSpec& spec, const std::string& text, View* leading, const std::optional<ToastAction>& action);
    void dismiss();
    // The page-leaving dismiss() of View stays reachable, this class having its own
    void dismiss(std::function<void(void)> cb) override { Box::dismiss(std::move(cb)); }
};

class NotificationManager : public Box
{
  public:
    NotificationManager();
    ~NotificationManager() override;

    void notify(const std::string& text, View* leading = nullptr, const std::optional<ToastAction>& action = std::nullopt);

    /// What takes a press at that point, over the screens: the button of a notification, or a
    /// platform's own notification; nullptr elsewhere
    View* viewAt(Point point);

  private:
    /// Material 3 and Windows show one at a time: those that wait for their turn
    std::deque<Notice> waiting;

    void put(const std::string& text, View* leading, const std::optional<ToastAction>& action);
    void remove(Notification* notification);
    void leaveOn(Notification* notification, float from, float to, float ms, const MotionCurve& curve);
    void animatePill(Notification* notification, float show, float timeout);
    void animateSnackbar(Notification* notification, float timeout);
    void place(const ToastSpec& spec);
    void animate(Notification* notification, const ToastSpec& spec, float show, float timeout);
    void moveStack(const ToastSpec& spec);
};

}; // namespace aurore
