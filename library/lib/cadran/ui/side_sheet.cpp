// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// The sheet at the right of the screen (cadran::mosaic::open_side_sheet, and ui::pick()
// under a profile whose `picker` is `side`): over the screen it was opened from, down to
// the hints. B, or a touch beside it, closes it.
#include <aurore/cadran/ui/mosaic.hpp>

#include <algorithm>
#include <utility>

#include <aurore/cadran/ui/action_sheet.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/motion.hpp>

using namespace aurore::literals;

namespace cadran::mosaic
{

namespace
{
    constexpr float WIDTH  = 480;
    constexpr float SIDES  = 32;
    constexpr float RADIUS = 28;
    // Around the content, inside what clips it: the ring of a focused line and its light
    constexpr float RING = 16;

    class SideSheet : public aurore::Box
    {
      public:
        SideSheet(const std::string& title, const std::string& text, aurore::View* content, aurore::View* first)
            : aurore::Box(aurore::Axis::COLUMN)
            , focus(first)
        {
            this->setId("cadran_sheet"); // ui::is_sheet
            this->setAccessibilityRole(aurore::AccessibilityRole::LIST);
            this->setAccessibilityLabel(text.empty() ? title : title + ", " + text);
            this->setThemeColor("backgroundColor", "aurore/backdrop");
            this->setAlignItems(aurore::AlignItems::STRETCH);

            auto* panel = new aurore::Box(aurore::Axis::COLUMN);
            // Half the window at least stays the screen's, but on a compact one
            const float room = aurore::Application::contentWidth;
            const float wide = aurore::Application::getWidthClass() == aurore::WidthClass::COMPACT ? room * 0.85f : room * 0.5f;
            panel->setWidth(std::min(aurore::dp(WIDTH), wide));
            panel->setShrink(0);
            panel->setAlignItems(aurore::AlignItems::STRETCH);
            panel->setCornerRadius(aurore::dp(RADIUS), 0, 0, aurore::dp(RADIUS));
            panel->setThemeColor("backgroundColor", "cadran/surf");
            panel->setThemeArea(aurore::ThemeArea::DIALOG); // backdrop.dialog, and over a theme's picture

            aurore::Label* name = kit::display(title, 26);
            name->setMargins(aurore::dp(36), aurore::dp(SIDES), 0, aurore::dp(SIDES));
            name->setShrink(0);
            panel->addView(name);
            if (!text.empty())
            {
                aurore::Label* line = kit::label(text, 19, "cadran/text2");
                line->setMargins(aurore::dp(8), aurore::dp(SIDES), 0, aurore::dp(SIDES));
                line->setShrink(0);
                panel->addView(line);
            }

            auto* inside = new aurore::Box(aurore::Axis::COLUMN);
            inside->setAlignItems(aurore::AlignItems::STRETCH);
            inside->setPadding(aurore::dp(RING), aurore::dp(SIDES), aurore::dp(SIDES), aurore::dp(SIDES));
            inside->addView(content);
            auto* frame = new aurore::ScrollingFrame();
            frame->setGrow(1);
            frame->setMarginTop(aurore::dp(26 - RING));
            frame->setScrollingBehavior(aurore::ScrollingBehavior::CENTERED);
            frame->setContentView(inside);
            panel->addView(frame);

            auto* row = new aurore::Box(aurore::Axis::ROW);
            row->setAlignItems(aurore::AlignItems::STRETCH);
            row->setGrow(1);
            row->addView(ui::sheet_outside(0, true));
            row->addView(panel);
            this->addView(row);
            this->addView(new aurore::BottomBar());
            motion::slide_from(panel, aurore::dp(WIDTH) * 0.35f, 0, 180);

            this->registerAction("hints/back"_i18n, aurore::BUTTON_B, [](aurore::View*)
                {
                ui::close_sheet(nullptr);
                return true; }, false, false, aurore::SOUND_BACK);
        }

        bool isTranslucent() override { return true; }

        aurore::View* getDefaultFocus() override
        {
            // Once: the sheet comes back to the line it was left on
            if (aurore::View* first = std::exchange(this->focus, nullptr))
                return first->getDefaultFocus();
            return aurore::Box::getDefaultFocus();
        }

      private:
        aurore::View* focus;
    };
} // namespace

void open_side_sheet(const std::string& title, const std::string& text, aurore::View* content, aurore::View* focus)
{
    aurore::Application::pushActivity(new aurore::Activity(new SideSheet(title, text, content, focus)), aurore::TransitionAnimation::FADE);
}

} // namespace cadran::mosaic
