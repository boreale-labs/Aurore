// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <string_view>

/**
 * The measures of the switch, the check box, the radio button and the slider
 * of each platform, in logical pixels, as its own toolkit writes them
 * (docs/profiles.md, "Controls"). No window needed: the drawing is in
 * views/control_mark.hpp, and `ctest -R host_profile_reference` compares these
 * with the platforms' reference tables (tests/references/guides).
 */
namespace aurore
{

/// Whose controls: the value of the `switch`, `checkbox`, `radio` and `slider`
/// slots of a profile's `[components]`.
enum class ControlKit
{
    NONE, ///< no such slot, or an unknown value: Aurore's own look
    FLUENT, ///< "fluent": Windows (WinUI 3)
    APPKIT, ///< "appkit": macOS
    UIKIT, ///< "uikit": iOS
    MATERIAL, ///< "material": Android (Material 3)
    ADWAITA, ///< "adwaita": GNOME (libadwaita)
    BREEZE, ///< "breeze": KDE Plasma
};

/// The kit a profile names, NONE for anything else
ControlKit parseControlKit(std::string_view name);

/// A switch: its box, and its knob in each state. The knob's centre is
/// `travelStart` from the left when off, as much from the right when on.
struct SwitchSpec
{
    float width, height; ///< what it takes on its line
    float trackHeight; ///< the track, centred in the height
    float border; ///< the outline of the track when off, 0 for none
    float knobOff, knobOn; ///< the knob's height, off and on
    float knobAspect; ///< its width for that height (1: round)
    float knobHover; ///< its height under the mouse, 0 when it does not change
    float knobPressed, knobPressedWidth; ///< the same pressed, 0 when it does not change
    float travelStart;
    float fade; ///< ms the colours take to change: 0 at once, below 0 with the knob
};

/// A check box or a radio button
struct MarkSpec
{
    float size; ///< the box's side, or the circle's diameter
    float inset; ///< what is left around the drawing inside `size`
    float radius; ///< the box's corners (unused by a radio button)
    float border; ///< the outline when off, 0 for none
    float stroke; ///< the check's stroke (unused by a radio button)
    float dot; ///< the radio button's dot, across (unused by a check box)
    float dotHover, dotPressed; ///< the same under the mouse and pressed
    float gap; ///< between the mark and its text
    bool leading; ///< before its text, rather than at the end of the line
    bool onlyWhenOn; ///< nothing is drawn when off
};

/// A slider: the track, and the thumb that runs on it
struct SliderSpec
{
    float height; ///< the slider's
    float track, trackRadius; ///< the track's height and corners
    float thumbWidth, thumbHeight;
    float thumbPressedWidth; ///< the drawn width while it is held
    float gap; ///< left free on each side of the thumb
    float innerCorner; ///< the track's corners beside the gap
    float dot, dotHover, dotPressed; ///< the dot inside the thumb, 0 for none
    float stop; ///< the dot at the end of the track, 0 for none
};

/// The specs of a kit; ControlKit::NONE has none and must not be asked for.
const SwitchSpec& switchSpec(ControlKit kit);
const MarkSpec& checkBoxSpec(ControlKit kit);
const MarkSpec& radioSpec(ControlKit kit);
const SliderSpec& sliderSpec(ControlKit kit);

/// Where the centre of a switch's knob is, from its left edge: `on` from 0 to
/// 1 (a spring goes past), `width` the knob's at that moment. A knob that
/// grows when pressed keeps the side it rests against.
float switchKnobCentre(const SwitchSpec& spec, float on, float width);

} // namespace aurore
