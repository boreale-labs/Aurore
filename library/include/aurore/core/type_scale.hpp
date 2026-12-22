// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurore
{

/**
 * The type scale of a profile: a size, a line height and a weight for each
 * role of text (docs/profiles.md, `[type]`). Plain code, no window:
 * tests/host/type_scale_tests.cpp covers it.
 */
namespace type_scale
{
    /// The roles, from the smallest text to the largest
    inline constexpr std::string_view ROLES[] = {
        "caption",
        "label", // the text of controls: buttons, the header's small text
        "body",
        "body_strong",
        "subtitle",
        "title",
        "title_large",
    };

    /// A role: `size` and `line` in logical pixels, `weight` an OpenType weight (100 to 900)
    struct Role
    {
        float size = 0;
        float line = 0;
        int weight = 400;

        bool operator==(const Role&) const = default;
        /// The line height as a multiple of the size, what a Label takes
        float lineRatio() const { return size > 0 ? line / size : 1.0f; }
    };

    bool isRole(std::string_view name);

    /**
     * Reads `size, line, weight` (`14, 20, 400`); the weight may be left out
     * (400), and so may the line (`14` alone gives 1.4 times the size). Nothing
     * when a number is missing, not a number, or out of range (size 4 to 200,
     * line 4 to 400, weight 100 to 900).
     */
    std::optional<Role> parse(std::string_view text);

    /// The roles of a profile's `[type]` that are valid; the others are named in `rejected` ("name = text")
    std::map<std::string, Role> read(const std::map<std::string, std::string>& type, std::vector<std::string>* rejected = nullptr);

    /// What a platform adds after each letter of a text of this size and weight, in the units of the size
    struct Tracking
    {
        float size  = 0;
        int weight  = 400;
        float space = 0;

        bool operator==(const Tracking&) const = default;
    };

    /// The key of `[type]` that lists them, which is not a role
    inline constexpr std::string_view TRACKING = "tracking";

    /// Reads `size weight space, size weight space, ...` (`16 400 0.5, 14 500 0.1`). Nothing when an
    /// entry is not three numbers in range (size and weight as a role's, space -10 to 10).
    std::optional<std::vector<Tracking>> parseTracking(std::string_view text);

    /// The space of the entry of this size and weight, 0 without one
    float trackingOf(const std::vector<Tracking>& entries, float size, int weight);

    /// The weight rounded to the nearest hundred, from 100 to 900
    int clampWeight(int weight);

    /**
     * The core's metrics a profile's roles set, unless its `[metrics]` writes
     * them: label/default_font_size and default_line_height (body),
     * button/text_size and header/font_size (label), sidebar/item_font_size and
     * dropdown/listItemTextSize (body), applet_frame/header_title_font_size
     * (title). Only for the roles the profile has.
     */
    std::map<std::string, float> derivedMetrics(const std::map<std::string, Role>& roles);

    /// What a role is where the profile has none: the console's scale (the neutral and switch profiles)
    Role neutral(std::string_view name);
} // namespace type_scale

} // namespace aurore
