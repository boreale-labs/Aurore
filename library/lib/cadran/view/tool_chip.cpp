// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

#include <aurore/cadran/view/tool_chip.hpp>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "../ui/native_look.hpp"

namespace
{
constexpr float TOOL_CHIP_HEIGHT = 42;
} // namespace

ToolChip::ToolChip(const char* icon_name, const std::string& words)
{
    this->setAxis(aurore::Axis::ROW);
    this->setAlignItems(aurore::AlignItems::CENTER);
    this->setHeight(TOOL_CHIP_HEIGHT);
    this->setPadding(0, 18, 0, 14);
    this->setMargins(0, 10, 10, 0);
    this->setCornerRadius(TOOL_CHIP_HEIGHT / 2);
    this->setHighlightCornerRadius(TOOL_CHIP_HEIGHT / 2 + 2);
    this->setThemeColor("backgroundColor", "cadran/surf");
    this->setThemeColor("borderColor", "cadran/line");
    this->setBorderThickness(1);
    this->setShrink(0);
    this->setFocusable(true);
    this->icon = cadran::kit::icon(icon_name, 18, "cadran/text2");
    this->icon->setMarginRight(9);
    this->addView(this->icon);
    this->what = cadran::kit::label(words, 15, "cadran/text3");
    this->what->setSingleLine(true);
    this->what->setMarginRight(8);
    this->what->setVisibility(words.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    this->addView(this->what);
    this->value = cadran::kit::label(" ", 16, "cadran/text");
    this->value->setSingleLine(true);
    this->value->setMaxWidth(320);
    this->addView(this->value);

    const aurore::ChipSpec* spec = aurore::chipSpec(cadran::native::kit());
    if (!spec)
        return;
    this->face = std::make_unique<cadran::native::ChipFace>();
    this->setTracksPointer(true);
    this->setHideClickAnimation(true); // its pressed look takes its place
    this->setHideHighlightBackground(true);
    this->setHeight(spec->height);
    // libadwaita brings both sides closer with an icon, 2 more on the words' side
    const bool adwaita = cadran::native::kit() == aurore::ControlKit::ADWAITA;
    this->setPadding(0, adwaita ? spec->iconPadding + 2 : spec->padding, 0, spec->iconPadding);
    this->setCornerRadius(spec->radius);
    this->setHighlightCornerRadius(spec->radius);
    this->setThemeColor("backgroundColor", "");
    this->setBackground(aurore::ViewBackground::NONE);
    this->setThemeColor("borderColor", "");
    this->setBorderThickness(0);
    this->icon->setWidth(spec->icon);
    this->icon->setHeight(spec->icon);
    this->icon->setMarginRight(spec->iconGap);
    this->what->setMarginRight(spec->iconGap);
    for (aurore::Label* words : { this->what, this->value })
    {
        words->setFontSize(spec->text.size);
        words->setFontWeight(spec->text.weight);
    }
    this->show_inks();
}

ToolChip::~ToolChip() = default;

void ToolChip::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    if (this->face)
        this->face->draw(vg, this, x, y, width, height, ctx);
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
}

// A platform's chip writes all of it in one ink: the accent's, checked on Windows
void ToolChip::show_inks()
{
    const char* ink = this->active && cadran::native::kit() == aurore::ControlKit::FLUENT ? "aurore/button/primary_enabled_text" : "cadran/text";
    this->icon->setThemeColor("color", ink);
    this->what->setThemeColor("textColor", ink);
    this->value->setThemeColor("textColor", ink);
}

void ToolChip::set_value(const std::string& text)
{
    if (this->value->getFullText() != text)
        this->value->setText(text);
}

void ToolChip::set_active(bool on)
{
    if (on == this->active)
        return;
    this->active = on;
    if (this->face)
    {
        this->face->checked = on;
        this->show_inks();
        return;
    }
    this->setThemeColor("backgroundColor", on ? "cadran/teal_soft" : "cadran/surf");
    this->setThemeColor("borderColor", on ? "cadran/teal" : "cadran/line");
    this->icon->setThemeColor("color", on ? "cadran/teal" : "cadran/text2");
    this->value->setThemeColor("textColor", on ? "cadran/teal" : "cadran/text");
}
