// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/controls.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace aurore
{

namespace
{
    // In the order of ControlKit, NONE left out. Where each value was read is
    // in tests/references/guides/<profile>.json, under "controls".

    constexpr SwitchSpec SWITCHES[] = {
        { .width = 40, .height = 20, .trackHeight = 20, .border = 1, .knobOff = 12, .knobOn = 12, .knobAspect = 1, .knobHover = 14, .knobPressed = 14, .knobPressedWidth = 17, .travelStart = 10, .fade = 83 },
        { .width = 38, .height = 22, .trackHeight = 22, .border = 0, .knobOff = 20, .knobOn = 20, .knobAspect = 1, .knobHover = 0, .knobPressed = 0, .knobPressedWidth = 0, .travelStart = 11, .fade = -1 },
        { .width = 64, .height = 28, .trackHeight = 28, .border = 0, .knobOff = 24, .knobOn = 24, .knobAspect = 39.0f / 24.0f, .knobHover = 0, .knobPressed = 0, .knobPressedWidth = 0, .travelStart = 21.5f, .fade = -1 },
        { .width = 52, .height = 32, .trackHeight = 32, .border = 2, .knobOff = 16, .knobOn = 24, .knobAspect = 1, .knobHover = 0, .knobPressed = 28, .knobPressedWidth = 28, .travelStart = 16, .fade = 0 },
        { .width = 46, .height = 26, .trackHeight = 26, .border = 0, .knobOff = 20, .knobOn = 20, .knobAspect = 1, .knobHover = 0, .knobPressed = 0, .knobPressedWidth = 0, .travelStart = 13, .fade = 200 },
        { .width = 36, .height = 18, .trackHeight = 12, .border = 1, .knobOff = 18, .knobOn = 18, .knobAspect = 1, .knobHover = 0, .knobPressed = 0, .knobPressedWidth = 0, .travelStart = 9, .fade = -1 },
    };

    constexpr MarkSpec CHECK_BOXES[] = {
        { .size = 20, .inset = 0, .radius = 4, .border = 1, .stroke = 1.25f, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 8, .leading = true, .onlyWhenOn = false },
        { .size = 16, .inset = 0, .radius = 5, .border = 0, .stroke = 1.7f, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 6, .leading = true, .onlyWhenOn = false },
        { .size = 22, .inset = 0, .radius = 0, .border = 0, .stroke = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 8, .leading = false, .onlyWhenOn = true },
        { .size = 18, .inset = 0, .radius = 2, .border = 2, .stroke = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 16, .leading = true, .onlyWhenOn = false },
        { .size = 20, .inset = 0, .radius = 6, .border = 2, .stroke = 2.5f, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 12, .leading = true, .onlyWhenOn = false },
        { .size = 20, .inset = 2, .radius = 4, .border = 1, .stroke = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 4, .leading = true, .onlyWhenOn = false },
    };

    constexpr MarkSpec RADIOS[] = {
        { .size = 20, .inset = 0, .radius = 0, .border = 1, .stroke = 0, .dot = 12, .dotHover = 14, .dotPressed = 10, .gap = 8, .leading = true, .onlyWhenOn = false },
        { .size = 16, .inset = 0, .radius = 0, .border = 0, .stroke = 0, .dot = 5, .dotHover = 5, .dotPressed = 5, .gap = 6, .leading = true, .onlyWhenOn = false },
        // iOS has no radio button: one of several is a check mark at the end of its line
        { .size = 22, .inset = 0, .radius = 0, .border = 0, .stroke = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 8, .leading = false, .onlyWhenOn = true },
        { .size = 20, .inset = 0, .radius = 0, .border = 2, .stroke = 0, .dot = 12, .dotHover = 12, .dotPressed = 12, .gap = 16, .leading = true, .onlyWhenOn = false },
        { .size = 20, .inset = 0, .radius = 0, .border = 2, .stroke = 0, .dot = 8, .dotHover = 8, .dotPressed = 8, .gap = 12, .leading = true, .onlyWhenOn = false },
        { .size = 20, .inset = 2, .radius = 0, .border = 1, .stroke = 0, .dot = 6, .dotHover = 6, .dotPressed = 6, .gap = 4, .leading = true, .onlyWhenOn = false },
    };

    constexpr SliderSpec SLIDERS[] = {
        { .height = 32, .track = 4, .trackRadius = 2, .thumbWidth = 22, .thumbHeight = 22, .thumbPressedWidth = 22, .gap = 0, .innerCorner = 0, .dot = 10.32f, .dotHover = 14, .dotPressed = 8.52f, .stop = 0 },
        { .height = 24, .track = 6, .trackRadius = 3, .thumbWidth = 24, .thumbHeight = 20, .thumbPressedWidth = 24, .gap = 0, .innerCorner = 0, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 0 },
        { .height = 28, .track = 6, .trackRadius = 3, .thumbWidth = 39, .thumbHeight = 24, .thumbPressedWidth = 39, .gap = 0, .innerCorner = 0, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 0 },
        { .height = 44, .track = 16, .trackRadius = 8, .thumbWidth = 4, .thumbHeight = 44, .thumbPressedWidth = 2, .gap = 6, .innerCorner = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 4 },
        { .height = 24, .track = 6, .trackRadius = 3, .thumbWidth = 24, .thumbHeight = 18, .thumbPressedWidth = 24, .gap = 0, .innerCorner = 0, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 0 },
        { .height = 20, .track = 6, .trackRadius = 3, .thumbWidth = 18, .thumbHeight = 18, .thumbPressedWidth = 18, .gap = 0, .innerCorner = 0, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 0 },
    };

    constexpr std::string_view KITS[] = { "fluent", "appkit", "uikit", "material", "adwaita", "breeze" };

    static_assert(std::size(SWITCHES) == std::size(KITS) && std::size(CHECK_BOXES) == std::size(KITS)
        && std::size(RADIOS) == std::size(KITS) && std::size(SLIDERS) == std::size(KITS));

    size_t controlKitIndex(ControlKit kit)
    {
        return kit == ControlKit::NONE ? 0 : (size_t)kit - 1;
    }
}

ControlKit parseControlKit(std::string_view name)
{
    for (size_t i = 0; i < std::size(KITS); i++)
        if (KITS[i] == name)
            return (ControlKit)(i + 1);
    return ControlKit::NONE;
}

const SwitchSpec& switchSpec(ControlKit kit) { return SWITCHES[controlKitIndex(kit)]; }
const MarkSpec& checkBoxSpec(ControlKit kit) { return CHECK_BOXES[controlKitIndex(kit)]; }
const MarkSpec& radioSpec(ControlKit kit) { return RADIOS[controlKitIndex(kit)]; }
const SliderSpec& sliderSpec(ControlKit kit) { return SLIDERS[controlKitIndex(kit)]; }

float switchKnobCentre(const SwitchSpec& spec, float on, float width)
{
    // Wider than tall (Fluent, pressed): it grows towards the middle
    float inset = 0;
    if (spec.knobPressedWidth > spec.knobPressed)
        inset = std::max(0.0f, width - spec.knobPressed) / 2;
    float from = spec.travelStart + inset, to = spec.width - spec.travelStart - inset;
    return from + (to - from) * on;
}

} // namespace aurore
