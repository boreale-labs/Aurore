// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// How the interface answers a gesture as its platform does (docs/profiles.md,
// "Feedback"): the vibrations, the system's own sounds, the shape of the mouse
// pointer and the blink of the edit caret. The parts that need no window.

#include <aurore/core/audio.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace aurore
{

/// What a vibration says (Application::playHaptic); each platform has its own
/// pattern for it, or none
enum class Haptic
{
    TOGGLE_ON, ///< a switch turned on
    TOGGLE_OFF, ///< a switch turned off
    SELECTION, ///< one more step among several (a slider's notch, a picker's row)
    LIMIT, ///< the end of a range is reached
    LONG_PRESS, ///< a press held long enough to act
    CONFIRM, ///< an action succeeded
    REJECT, ///< an action was refused or failed
};

const char* toString(Haptic haptic);

/// The shape of the mouse pointer, one of the system's standard ones
enum class PointerShape
{
    ARROW,
    HAND, ///< a link
    IBEAM, ///< text that can be edited
};

const char* toString(PointerShape shape);

/// `[behavior] pointer`: what the core's own views do to the mouse pointer
enum class PointerStyle
{
    NONE, ///< no key: the pointer is left alone
    SYSTEM, ///< `system`: an I-beam over a text being edited, the arrow over controls
    HAND, ///< `hand`: the same, and a hand over what can be clicked
};

/// Nothing for a word that is not one
std::optional<PointerStyle> parsePointerStyle(std::string_view text);

/// How an edit caret blinks (`[behavior] caret`)
struct CaretBlink
{
    int on      = 512; ///< ms shown (the core's own blink by default)
    int off     = 512; ///< ms hidden; 0: it does not blink
    bool fade   = false; ///< GTK's: a quarter of the cycle shown, a quarter fading out, one hidden, one fading in
    int timeout = 0; ///< ms after the last key before it stays shown; 0: it blinks for ever

    bool operator==(const CaretBlink&) const = default;

    /// Its opacity, `elapsed` microseconds after the last key
    float alphaAt(int64_t elapsed) const;
    /// Whether that opacity still changes after `elapsed` microseconds
    bool movesAfter(int64_t elapsed) const;
};

/// `steady`, or `<cycle ms> [fade] [<timeout ms>]`: "1060", "1200 fade 10000".
/// Nothing for anything else.
std::optional<CaretBlink> parseCaretBlink(std::string_view text);

/// What the system's settings say about its caret; an empty field was not read
struct SystemCaret
{
    std::optional<bool> blinks;
    std::optional<int> on, off; ///< ms
    std::optional<int> timeout; ///< ms

    bool operator==(const SystemCaret&) const = default;
};

/// The profile's blink with the system's settings over it
CaretBlink caretWithSystem(CaretBlink blink, const SystemCaret& system);

/// Windows' `GetCaretBlinkTime`: half a cycle in ms, INFINITE (0xFFFFFFFF) for
/// a caret that does not blink, 0 when it failed
std::optional<SystemCaret> caretFromWindows(uint32_t blinkTime);

/// macOS' `NSTextInsertionPointBlinkPeriodOn` and `...Off` (ms), each absent
/// unless the user wrote it
std::optional<SystemCaret> caretFromMac(std::optional<double> on, std::optional<double> off);

/// GNOME's `cursor-blink`, `cursor-blink-time` (a whole cycle, ms) and
/// `cursor-blink-timeout` (seconds) of `org.gnome.desktop.interface`
std::optional<SystemCaret> caretFromGnome(std::optional<bool> blink, std::optional<int> time, std::optional<int> timeout);

/// KDE's `CursorBlinkRate` in the `[KDE]` group of `kdeglobals` (the text of
/// the file): a whole cycle in ms, 0 for none, kept within 200 and 2000 as
/// Plasma does
std::optional<SystemCaret> caretFromKdeglobals(std::string_view text);

/// A sound the system can be asked for
enum class SystemSound
{
    NONE,
    ALERT, ///< the system's alert ("Default Beep", NSBeep, the desktop's bell)
    CLICK, ///< Android's touch sound
    NAVIGATION, ///< Android's focus moved
};

/// The system's sound for one of the interface's on the platform `profile`
/// names ("windows", "macos", "gnome", "kde", "android"): a desktop only sounds
/// its alert when an input cannot be used, Android clicks and moves.
SystemSound systemSoundFor(std::string_view profile, Sound sound);

/**
 * Plays the interface's sounds with the system's own (Platform::
 * getSystemSoundPlayer), nothing bundled. An alert asked again within
 * ALERT_GAP of the last time it was asked is not played: an input that stays
 * refused asks at every frame.
 */
class SystemSoundPlayer : public AudioPlayer
{
  public:
    static constexpr int64_t ALERT_GAP = 250000; ///< microseconds

    /// `emit` asks the system for the sound and says whether it took it
    SystemSoundPlayer(std::string profile, std::function<bool(SystemSound)> emit, std::function<int64_t()> clock);

    bool load(enum Sound sound) override;
    bool play(enum Sound sound, float pitch = 1) override;

  private:
    std::string profile;
    std::function<bool(SystemSound)> emit;
    std::function<int64_t()> clock;
    std::optional<int64_t> lastAlert;
};

} // namespace aurore
