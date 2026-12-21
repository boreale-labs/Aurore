// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/input.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace aurore
{

/**
 * Which pictures the controller's buttons are drawn with (the hints at the
 * bottom of a screen). The Nintendo set is the Switch's shared font's code
 * points (U+E0E0 for A); the others are PromptFont's (SIL OFL) glyphs in
 * font/aurore_buttons.ttf, at the same code point plus an offset (docs/fonts.md).
 * A button the sets draw alike (D-pad, sticks, ZL/ZR on the keyboard) keeps the
 * Nintendo code point.
 */
enum class GlyphSet
{
    NINTENDO,
    PLAYSTATION,
    XBOX,
    KEYBOARD,
};

/// "nintendo", "playstation", "xbox", "keyboard".
const char* glyphSetName(GlyphSet set);

/// The set a name stands for (`[behavior] glyphs`, lower case); nothing for "auto" or an unknown name.
std::optional<GlyphSet> glyphSetFromName(std::string_view name);

/**
 * The set of a controller by the name its platform reports ("DualSense Wireless
 * Controller", "Xbox Series X Controller", "Nintendo Switch Pro Controller"...,
 * any case). A name that says nothing is an Xbox pad: the gamepad databases
 * name the buttons as that one does.
 */
GlyphSet glyphSetFromControllerName(std::string_view name);

/// The UTF-8 text of `button` in `set`. A button no glyph exists for gives "\uE152" (?).
std::string glyphFor(GlyphSet set, ControllerButton button);

} // namespace aurore
