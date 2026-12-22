// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The window materials: their names, a profile's list, Windows' own numbers.

#include <aurore/core/window_material.hpp>

#include "check.h"

using namespace aurore;

static void test_names()
{
    for (WindowMaterial material : { WindowMaterial::NONE, WindowMaterial::MICA, WindowMaterial::MICA_ALT, WindowMaterial::ACRYLIC, WindowMaterial::BLUR })
        CHECK(windowMaterialFromName(toString(material)) == material);
    CHECK(!windowMaterialFromName(""));
    CHECK(!windowMaterialFromName("Mica"));
}

static void test_choices()
{
    using List = std::vector<WindowMaterial>;
    std::vector<std::string> unknown;
    CHECK(windowMaterialChoices({}, &unknown).empty());
    CHECK((windowMaterialChoices(std::vector<std::string> { "mica-alt", "mica", "none" }, &unknown) == List { WindowMaterial::MICA_ALT, WindowMaterial::MICA }));
    // Nothing is tried after "none"
    CHECK((windowMaterialChoices(std::vector<std::string> { "mica", "none", "acrylic" }, &unknown) == List { WindowMaterial::MICA }));
    CHECK(unknown.empty());
    // A newer file's name is told, and the next one serves
    CHECK((windowMaterialChoices(std::vector<std::string> { "liquid", "acrylic" }, &unknown) == List { WindowMaterial::ACRYLIC }));
    CHECK(unknown == std::vector<std::string> { "liquid" });
    CHECK(windowMaterialChoices(std::vector<std::string> { "liquid" }).empty());
}

static void test_windows_numbers()
{
    // DWM_SYSTEMBACKDROP_TYPE: auto, none, main window, transient window, tabbed window
    CHECK(dwmBackdropType(WindowMaterial::NONE) == 0);
    CHECK(dwmBackdropType(WindowMaterial::MICA) == 2);
    CHECK(dwmBackdropType(WindowMaterial::ACRYLIC) == 3);
    CHECK(dwmBackdropType(WindowMaterial::MICA_ALT) == 4);
    // Not one of Windows'
    CHECK(dwmBackdropType(WindowMaterial::BLUR) == 0);
}

static void test_tint()
{
    // The system tints its own materials, the core a bare blur
    for (WindowMaterial material : { WindowMaterial::NONE, WindowMaterial::MICA, WindowMaterial::MICA_ALT, WindowMaterial::ACRYLIC })
        CHECK(windowMaterialTint(material, 0.85f) == 0.0f);
    CHECK(windowMaterialTint(WindowMaterial::BLUR, 0.85f) == 0.85f);
    CHECK(windowMaterialTint(WindowMaterial::BLUR, 1.5f) == 1.0f);
    CHECK(windowMaterialTint(WindowMaterial::BLUR, -1.0f) == 0.0f);
}

int main()
{
    test_names();
    test_choices();
    test_windows_numbers();
    test_tint();
    return CHECK_DONE("window_material");
}
