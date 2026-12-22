// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/window_material.hpp>

namespace aurore
{

std::string_view toString(WindowMaterial material)
{
    switch (material)
    {
        case WindowMaterial::MICA:
            return "mica";
        case WindowMaterial::MICA_ALT:
            return "mica-alt";
        case WindowMaterial::ACRYLIC:
            return "acrylic";
        case WindowMaterial::NONE:
            break;
    }
    return "none";
}

std::optional<WindowMaterial> windowMaterialFromName(std::string_view name)
{
    for (WindowMaterial material : { WindowMaterial::NONE, WindowMaterial::MICA, WindowMaterial::MICA_ALT, WindowMaterial::ACRYLIC })
        if (name == toString(material))
            return material;
    return std::nullopt;
}

std::vector<WindowMaterial> windowMaterialChoices(std::span<const std::string> names, std::vector<std::string>* unknown)
{
    std::vector<WindowMaterial> choices;
    for (const std::string& name : names)
    {
        std::optional<WindowMaterial> material = windowMaterialFromName(name);
        if (material == WindowMaterial::NONE)
            break;
        if (material)
            choices.push_back(*material);
        else if (unknown)
            unknown->push_back(name);
    }
    return choices;
}

int dwmBackdropType(WindowMaterial material)
{
    switch (material)
    {
        case WindowMaterial::MICA:
            return 2; // DWMSBT_MAINWINDOW
        case WindowMaterial::ACRYLIC:
            return 3; // DWMSBT_TRANSIENTWINDOW
        case WindowMaterial::MICA_ALT:
            return 4; // DWMSBT_TABBEDWINDOW
        case WindowMaterial::NONE:
            break;
    }
    return 0; // DWMSBT_AUTO, a window's default
}

} // namespace aurore
