// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <functional>
#include <optional>
// The types that the core's input and navigation hooks (core/hooks.hpp) pass to
// their subscribers. Kept apart so that hooks.hpp needs no window or input
// header: include this one to subscribe to input_filter, can_leave or transition.

#include <string>

#include <aurore/core/actions.hpp>
#include <aurore/core/input.hpp>

namespace aurore
{

class Activity;
class View;
enum class TransitionAnimation;

// A press the app is about to receive, before the core acts on it. A button
// (pad, or a key mapped to one: `key` is then unset) or a key bound to an
// action of its own (`button` is then _BUTTON_MAX).
struct InputEvent
{
    enum class Kind
    {
        BUTTON,
        KEY,
    };

    Kind kind                  = Kind::BUTTON;
    ControllerButton button    = _BUTTON_MAX;
    AuroreKeyboardScancode key = AURORE_KBD_KEY_UNKNOWN;
    int modifiers              = 0; // AuroreKeyboardModifiers, for a key
    bool repeating             = false; // held down, not a new press
};

std::string toString(const InputEvent& event);

// A change of the stack of screens, as it is about to be made
enum class NavigationKind
{
    PUSH, // a screen goes on top of the stack
    POP, // the screen on top leaves
    REPLACE, // the screen on top is replaced by another
};

const char* toString(NavigationKind kind);

struct Navigation
{
    NavigationKind kind { NavigationKind::PUSH };
    Activity* from { nullptr }; // the screen on top now (null for the first one)
    Activity* to { nullptr }; // the one that will be on top (null when popping the last)
    TransitionAnimation animation {}; // the animation the caller asked for
};

// The button of a toast
struct ToastAction
{
    std::string label;
    std::function<void()> act;
};

// A toast the app (or the core) asked for with Application::notify, before it is made
struct Notice
{
    std::string text;
    View* leading = nullptr; // an icon shown before the text, or null
    std::optional<ToastAction> action {}; // its button: whoever takes the notice over offers it
};

} // namespace aurore
