// SPDX-FileCopyrightText: 2021 natinusala
// SPDX-FileCopyrightText: 2023 xfangfang
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <set>
#include <string>
#include <vector>
#include <aurore/core/font.hpp>
#include <aurore/platforms/desktop/native_text.hpp>

namespace aurore
{

// Font loader of every platform but the Switch: the text and the buttons
// from the library's resources (font/aurore_text.ttf, font/aurore_buttons.ttf,
// or the app's font/font.ttf and font/icon.ttf), and Chinese, Japanese and
// Korean from the app's font/cjk.ttc (or .ttf, .otf) or else from the system
// (see docs/fonts.md)
class DesktopFontLoader : public FontLoader
{
  public:
    void loadFonts() override;
    bool rasterizeWeight(int font, int face, int weight) override;

    /**
     * Whether the system's fonts are looked up (Chinese, Japanese and Korean;
     * the colour emoji with FreeType). The test harness turns it off: its
     * pictures must not depend on the fonts of the machine.
     */
    inline static bool useSystemFonts = true;

    // A font file, and the face in it (a .ttc holds several)
    struct FontFile
    {
        std::string path;
        int index = 0;
    };

    /**
     * The system's font for a language ("ja", "ko", "zh-Hans", "zh-Hant"):
     * fontconfig's choice on Linux, CoreText's on macOS and iOS, a known
     * file on Windows and Android. An empty path when there is none.
     */
    static FontFile findSystemFont(const std::string& language);

    /**
     * The system's text font for a font provider of a profile
     * (core/font_provider.hpp): "segoe-ui-variable", "segoe-ui", "system-ui"
     * (macOS), "sans-serif" (fontconfig), "roboto". An empty path when the
     * system has none, or the provider is not for this platform. `weight`
     * (300, 500, 600, 700, 900) asks for the face of that weight where the
     * system has a file for it; 400 is the regular one.
     */
    static FontFile findSystemTextFont(const std::string& provider, int weight = 400);

    /**
     * The system's icon font for an icon provider (core/icon_provider.hpp):
     * "segoe-fluent" and "segoe-mdl2" on Windows. An empty path when the
     * system has none, or the provider is not for this platform.
     */
    static FontFile findSystemIconFont(const std::string& provider);

  private:
    bool loadProfileTextFont(NVGcontext* vg);
    void loadTextWeights(const std::string& provider, const FontFile& regular);
    /// The profile's `[providers] icons`: the first system icon font that loads becomes the active provider
    void loadProfileIconFont();
    void rasterizeTextFonts();
    bool rasterize(int font, int weight);
    [[nodiscard]] bool loadFont(const std::string& name, const std::string& path);
    [[nodiscard]] bool loadFontFile(const std::string& name, const FontFile& file);
    // A font that ships with Aurore, by its path under the resources
    [[nodiscard]] bool loadBundledFont(const std::string& name, const std::string& resource);
    bool loadAppCjkFont(NVGcontext* vg);
    void loadSystemCjkFonts(NVGcontext* vg);

    native_text::Settings textSettings;
    std::set<int> systemDrawn; // the fonts the system's rasterizer draws
};

} // namespace aurore
