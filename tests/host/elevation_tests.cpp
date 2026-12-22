// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for how a profile lifts a surface (core/elevation.hpp): what its
// `[elevation]` says, the shadows drawn against a rounded box blurred for real,
// and the tones.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "check.h"

#include <aurore/core/dynamic_color.hpp>
#include <aurore/core/elevation.hpp>
#include <aurore/core/profile.hpp>

using namespace aurore;

static bool near(double a, double b, double eps)
{
    return std::fabs(a - b) <= eps;
}

static void test_parse()
{
    std::vector<std::string> warnings;
    const ElevationTable table = parseElevation({ { "menu", "0 0 0 1 0.05 0.2, 0 8 16 -2 0.14 0.28" }, { "menu_tone", "2, -5.5" },
                                                    { "menu_material", "30, 1.8, 0.85, 0.96, 0, 0.15" }, { "menu_border", "none" }, { "dialog", "none" }, { "dialog_scrim", "0.3, 0.5" } },
        &warnings);
    CHECK(warnings.empty());
    CHECK(table.size() == 2);
    const ElevationSpec& menu = table.at(ElevationRole::MENU);
    CHECK(menu.shadows.size() == 2);
    CHECK(menu.shadows[0].blur == 0 && menu.shadows[0].spread == 1 && menu.shadows[0].opacity[1] == 0.2f);
    CHECK(menu.shadows[1].y == 8 && menu.shadows[1].blur == 16 && menu.shadows[1].spread == -2 && menu.shadows[1].opacity[0] == 0.14f);
    CHECK(menu.tone[0] == 2 && menu.tone[1] == -5.5f);
    CHECK(menu.material && menu.material->blur == 30 && menu.material->saturation == 1.8f && menu.material->luminosity[1] == 0.96f && menu.material->tint[1] == 0.15f);
    CHECK(!menu.border && !menu.scrim);
    const ElevationSpec& dialog = table.at(ElevationRole::DIALOG);
    CHECK(dialog.shadows.empty() && dialog.border && !dialog.material);
    CHECK(dialog.scrim && (*dialog.scrim)[1] == 0.5f);
}

// Each is skipped, with a warning, and changes nothing else
static void test_refused()
{
    const std::vector<std::pair<std::string, std::string>> wrong = {
        { "menu", "0 1 2" }, { "menu", "0 1 -2 0 0.1 0.1" }, { "menu", "0 1 2 0 1.5 0.1" }, { "menu", "0 1 2 0 0.1 0.1," }, { "menu", "" },
        { "menu", "0 1 2 0 0.1 nan" }, { "menu_tone", "2" }, { "menu_tone", "2, 200" }, { "menu_scrim", "0.2" }, { "menu_scrim", "0.2, 2" },
        { "menu_material", "0, 1, 0, 0, 0, 0" }, { "menu_material", "20, 1, 0, 0, 0" }, { "menu_border", "thick" }, { "menu_glow", "1, 1" },
        { "window", "0 1 2 0 0.1 0.1" }, { "", "0 1 2 0 0.1 0.1" }, { "_tone", "1, 1" }
    };
    for (const auto& [key, value] : wrong)
    {
        std::vector<std::string> warnings;
        if (!CHECK(parseElevation({ { key, value } }, &warnings).empty() && warnings.size() == 1))
            fprintf(stderr, "  %s = \"%s\"\n", key.c_str(), value.c_str());
    }
    std::vector<std::string> warnings;
    const ElevationTable table = parseElevation({ { "menu", "0 1 2 0 0.1 0.1" }, { "menu_tone", "x" } }, &warnings);
    CHECK(warnings.size() == 1 && table.at(ElevationRole::MENU).shadows.size() == 1);
}

static void test_load()
{
    CHECK(Elevation::spec(ElevationRole::MENU) == nullptr);
    Elevation::load({ { "toast", "0 1 2 0 0.1 0.1" } });
    CHECK(Elevation::spec(ElevationRole::TOAST) != nullptr);
    CHECK(Elevation::spec(ElevationRole::MENU) == nullptr && Elevation::spec(ElevationRole::NONE) == nullptr);
    Elevation::load({});
    CHECK(Elevation::spec(ElevationRole::TOAST) == nullptr);
}

// The share of its opacity a shadow has at (x, y), a box of `half` px around 0, as the ramps draw it
static double drawn(double x, double y, double half, double radius, double sigma, float opacity)
{
    const double edge = half - shadowInset(opacity, (float)sigma);
    const double r    = std::min((double)shadowCornerRadius((float)radius, (float)sigma), edge);
    const double qx = std::fabs(x) - (edge - r), qy = std::fabs(y) - (edge - r);
    const double away = std::min(std::max(qx, qy), 0.0) + std::hypot(std::max(qx, 0.0), std::max(qy, 0.0)) - r;
    const auto parts  = shadowRampOpacities(opacity);
    double left       = 1.0;
    for (size_t i = 0; i < parts.size(); i++)
        left *= 1.0 - parts[i] * std::clamp(0.5 - away / (SHADOW_RAMPS[i].width * sigma), 0.0, 1.0);
    return (1.0 - left) / opacity;
}

// The same, the box blurred by a Gaussian: integrated row by row, each row an erf
static double blurred(double x, double y, double half, double radius, double sigma)
{
    const auto edge = [&](double v)
    { return 0.5 * (1.0 + std::erf(v / (sigma * std::sqrt(2.0)))); };
    const double step = std::min(sigma / 8.0, 0.5);
    double sum        = 0.0;
    for (double row = -half + step / 2; row < half; row += step)
    {
        const double corner = std::max(std::fabs(row) - (half - radius), 0.0);
        const double reach  = half - radius + std::sqrt(std::max(radius * radius - corner * corner, 0.0));
        const double weight = std::exp(-(row - y) * (row - y) / (2 * sigma * sigma)) / (sigma * std::sqrt(2 * 3.14159265358979));
        sum += weight * step * (edge(reach - x) - edge(-reach - x));
    }
    return sum;
}

// `opacity` is the layer's: the ramps go one over the other, so they only add up
// for a light one, and every shadow is
static void test_shadow_is_a_gaussian(float opacity)
{
    double left = 1.0;
    for (float part : shadowRampOpacities(opacity))
        left *= 1.0 - part;
    CHECK(near(1.0 - left, opacity, 1e-3));
    for (double sigma : { 2.0, 5.0, 8.0, 14.0, 32.0 })
        for (double radius : { 4.0, 8.0, 16.0, 28.0 })
        {
            const double half = 150;
            double side = 0, corner = 0;
            for (double d = -2.5; d <= 2.5; d += 0.25)
            {
                side            = std::max(side, std::fabs(drawn(half + d * sigma, 0, half, radius, sigma, opacity) - blurred(half + d * sigma, 0, half, radius, sigma)));
                const double at = half - radius * (1 - std::sqrt(0.5)) + d * sigma * std::sqrt(0.5);
                corner          = std::max(corner, std::fabs(drawn(at, at, half, radius, sigma, opacity) - blurred(at, at, half, radius, sigma)));
            }
            if (!CHECK(side <= 0.025 && corner <= 0.055))
                fprintf(stderr, "  opacity %g, sigma %g, corners %g: off by %.3f on a side, %.3f in a corner\n", opacity, sigma, radius, side, corner);
        }
}

static void test_tones()
{
    CHECK(shiftTone(0x123456, 0) == 0x123456);
    // Exact against the platforms' own colours, a unit a channel aside
    const auto close = [](uint32_t a, uint32_t b)
    {
        for (int shift : { 0, 8, 16 })
            if (std::abs((int)((a >> shift) & 0xFF) - (int)((b >> shift) & 0xFF)) > 1)
                return false;
        return true;
    };
    const auto tone = [](const char* profile, ElevationRole role)
    {
        ProfileRegistry registry;
        for (std::string_view text : builtinProfileTexts())
            registry.addText(text);
        return parseElevation(registry.resolve(profile).elevation).at(role).tone;
    };
    const auto windows = tone("windows", ElevationRole::MENU);
    CHECK(close(shiftTone(0xF3F3F3, windows[0]), 0xF9F9F9) && close(shiftTone(0x202020, windows[1]), 0x2C2C2C));
    const auto gnome = tone("gnome", ElevationRole::MENU);
    CHECK(close(shiftTone(0xFAFAFB, gnome[0]), 0xFFFFFF) && close(shiftTone(0x222226, gnome[1]), 0x36363A));
    CHECK(close(shiftTone(0x000000, tone("ios", ElevationRole::SHEET)[1]), 0x1C1C1E) || close(shiftTone(0x000000, tone("ios", ElevationRole::SHEET)[1]), 0x1C1C1C));
    const auto android = tone("android", ElevationRole::DIALOG);
    CorePalette palette(0x6750A4);
    CHECK(close(shiftTone(palette.neutral1.tone(98), android[0]), palette.neutral1.tone(92)));
    CHECK(close(shiftTone(palette.neutral1.tone(6), android[1]), palette.neutral1.tone(17)));
}

// The consoles, the neutral profile and the web keep the library's own look; nobody is refused a line
static void test_profiles()
{
    ProfileRegistry registry;
    for (std::string_view text : builtinProfileTexts())
        registry.addText(text);
    for (const std::string& id : registry.ids())
    {
        std::vector<std::string> warnings;
        const ElevationTable table = parseElevation(registry.resolve(id).elevation, &warnings);
        CHECK(warnings.empty());
        const bool native = id == "windows" || id == "macos" || id == "gnome" || id == "kde" || id == "android" || id == "ios";
        if (!CHECK(native != table.empty()))
            fprintf(stderr, "  %s\n", id.c_str());
        for (const auto& [role, spec] : table)
            CHECK(!spec.material || id == "windows" || id == "macos" || id == "ios");
    }
}

int main()
{
    test_parse();
    test_refused();
    test_load();
    for (float opacity : { 0.05f, 0.3f, 0.45f })
        test_shadow_is_a_gaussian(opacity);
    test_tones();
    test_profiles();
    return CHECK_DONE("elevation");
}
