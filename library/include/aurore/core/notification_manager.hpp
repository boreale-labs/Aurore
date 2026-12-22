// SPDX-FileCopyrightText: 2019 natinusala
// SPDX-FileCopyrightText: 2024 xfangfang
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <deque>

#include <aurore/core/animation.hpp>
#include <aurore/core/box.hpp>
#include <aurore/core/hook_types.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/state_layer.hpp>

// TODO: check in HOS that the animation duration + notification timeout are correct
namespace aurore
{

/// The button of a notification: under a finger or a mouse only, it takes no focus
class NotificationAction : public Box
{
  public:
    NotificationAction(const std::string& text, std::function<void()> press);

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::BUTTON; }
    std::string getDefaultAccessibilityLabel() override { return this->label->getFullText(); }

  private:
    Label* label;
    bool material; ///< Material 3's text button
    StateLayer layer;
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

    NotificationAction* getAction() const { return this->action; }

  private:
    Label* label;
    NotificationAction* action = nullptr;

    void addAction(const std::optional<ToastAction>& action);
};

class NotificationManager : public Box
{
  public:
    NotificationManager();
    ~NotificationManager() override;

    void notify(const std::string& text, View* leading = nullptr, const std::optional<ToastAction>& action = std::nullopt);

    /// The button of a notification at that point, nullptr elsewhere: it is over the screens
    View* actionAt(Point point);

  private:
    /// Material 3 shows one at a time: those that wait for their turn
    std::deque<Notice> waiting;

    void put(const std::string& text, View* leading, const std::optional<ToastAction>& action);
    void remove(Notification* notification);
    void leaveOn(Notification* notification, float from, float to, float ms, const MotionCurve& curve);
    void animatePill(Notification* notification, float show, float timeout);
    void animateSnackbar(Notification* notification, float timeout);
};

}; // namespace aurore
