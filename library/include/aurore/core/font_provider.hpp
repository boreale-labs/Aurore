// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace aurore
{

/**
 * Font providers: what a profile's `[providers] font = ...` list asks the
 * system for, in order of preference (docs/profiles.md, docs/fonts.md).
 * Plain code, no window: tests/host/font_provider_tests.cpp covers it.
 */
namespace font_provider
{
    /// The ids this version knows
    inline constexpr std::string_view KNOWN[] = {
        "inter", // the bundled text font: no provider, nothing to look up
        "system-ui", // the platform's own interface font (expands per platform)
        "segoe-ui-variable", // Windows 11
        "segoe-ui", // Windows
        "sans-serif", // fontconfig's choice (Linux)
        "roboto", // Android
    };

    bool isKnown(std::string_view id);

    /**
     * The ids to try on a platform, in order: `system-ui` replaced by the
     * platform's own list, unknown ids dropped (named in `unknown`), repeats
     * dropped. `platform` is "windows", "macos", "linux", "android" or "other".
     * A list that ends with `inter`, or an empty one, means the bundled font.
     */
    std::vector<std::string> expand(const std::vector<std::string>& choices, std::string_view platform,
        std::vector<std::string>* unknown = nullptr);

    /**
     * Whether a TrueType/OpenType font (the first face of a collection) has
     * variation axes (an `fvar` table). fontstash cannot vary them: it draws
     * the default instance, which is the regular weight for the system fonts
     * above. The loader logs it so that a surprising weight is explained.
     */
    bool isVariable(const unsigned char* data, size_t size);
    bool isVariableFile(const std::string& path);
} // namespace font_provider

} // namespace aurore
