// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <string>

namespace aurore
{

class Label;

/**
 * The label an icon glyph is drawn with: IconButton::setGlyph and context
 * menu items go through it. `text` is a Material code point ("\uE8B8") or a
 * logical name ("settings"). With a font provider active (Segoe, Material
 * Symbols, Phosphor...) it is a Label in that font; with an icon theme active
 * (`adwaita`, `breeze`) it is a label that draws the theme's SVG as vectors in
 * the text colour, and a theme that lacks the icon falls back to the Material
 * glyph. `size` is the font size and the icon's side.
 */
Label* makeIconLabel(const std::string& text, float size);

/**
 * The SVG of the active icon theme for a logical name of `core/icon_theme.cpp`, drawn as
 * `makeIconLabel` does; nullptr when no icon theme is active, or when it lacks that icon.
 */
Label* makeThemeIconLabel(const std::string& logical, float size);

} // namespace aurore
