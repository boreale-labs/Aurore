// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

#include <aurore/cadran/ui/cadran_modal.hpp>

#include <yoga/Yoga.h>
#include <algorithm>
#include <format>
#include <functional>
#include <memory>
#include <vector>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_text.hpp>
#include <aurore/cadran/ui/hooks.hpp>
#include <aurore/cadran/ui/ui.hpp>
#include <aurore/cadran/view/cadran_digits.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "native_look.hpp"

using namespace aurore::literals;

namespace
{
// The pills' looks (theme and style keys, as Aurore's own button styles):
// plain on the second surface with a hairline, the confirmation filled.
// The focus ring stands off a filled pill (cadran/ring_gap): its colour is
// often the fill's own.
const aurore::ButtonStyle PLAIN = {
    .shadowType              = aurore::ShadowType::NONE,
    .hideHighlightBackground = true,
    .highlightPadding        = "",
    .borderThickness         = "cadran/hairline",
    .enabledBackgroundColor  = "cadran/surf2",
    .enabledLabelColor       = "cadran/text",
    .enabledBorderColor      = "cadran/line",
    .disabledBackgroundColor = "cadran/surf2",
    .disabledLabelColor      = "cadran/text3",
    .disabledBorderColor     = "cadran/line",
};
const aurore::ButtonStyle PRIMARY = {
    .shadowType              = aurore::ShadowType::NONE,
    .hideHighlightBackground = true,
    .highlightPadding        = "cadran/ring_gap",
    .borderThickness         = "",
    .enabledBackgroundColor  = "cadran/teal_fill",
    .enabledLabelColor       = "cadran/navy",
    .enabledBorderColor      = "",
    .disabledBackgroundColor = "cadran/surf2",
    .disabledLabelColor      = "cadran/text3",
    .disabledBorderColor     = "",
};
const aurore::ButtonStyle DANGER = {
    .shadowType              = aurore::ShadowType::NONE,
    .hideHighlightBackground = true,
    .highlightPadding        = "cadran/ring_gap",
    .borderThickness         = "",
    .enabledBackgroundColor  = "cadran/coral_fill",
    .enabledLabelColor       = "cadran/navy",
    .enabledBorderColor      = "",
    .disabledBackgroundColor = "cadran/surf2",
    .disabledLabelColor      = "cadran/text3",
    .disabledBorderColor     = "",
};

// libadwaita's .destructive-action: the error's ink on a tint of it
const aurore::ButtonStyle ADWAITA_DANGER = {
    .shadowType              = aurore::ShadowType::NONE,
    .hideHighlightBackground = true,
    .highlightPadding        = "",
    .borderThickness         = "",
    .enabledBackgroundColor  = "cadran/coral_soft",
    .enabledLabelColor       = "cadran/coral",
    .enabledBorderColor      = "",
    .disabledBackgroundColor = "aurore/button/default_disabled_background",
    .disabledLabelColor      = "aurore/button/default_disabled_text",
    .disabledBorderColor     = "",
    .filled                  = true,
};

// Material 3's text button in the error's colour
const aurore::ButtonStyle MATERIAL_DANGER = {
    .shadowType              = aurore::ShadowType::NONE,
    .hideHighlightBackground = true,
    .highlightPadding        = "",
    .borderThickness         = "",
    .enabledBackgroundColor  = "",
    .enabledLabelColor       = "cadran/coral",
    .enabledBorderColor      = "",
    .disabledBackgroundColor = "",
    .disabledLabelColor      = "aurore/button/highlight_disabled_text",
    .disabledBorderColor     = "",
};

// What removes something, drawn by a desktop as its primary button, in red
const aurore::ButtonStyle DESKTOP_DANGER = {
    .shadowType              = aurore::ShadowType::NONE,
    .hideHighlightBackground = true,
    .highlightPadding        = "aurore/button/primary_highlight_padding",
    .borderThickness         = "",
    .enabledBackgroundColor  = "cadran/coral_fill",
    .enabledLabelColor       = "cadran/navy",
    .enabledBorderColor      = "",
    .disabledBackgroundColor = "aurore/button/primary_disabled_background",
    .disabledLabelColor      = "aurore/button/primary_disabled_text",
    .disabledBorderColor     = "",
    .filled                  = true,
};

constexpr float PILL = 56;

bool adwaita() { return cadran::native::kit() == aurore::ControlKit::ADWAITA; }
bool desktop() { return cadran::native::kit() != aurore::ControlKit::NONE; }
float card_radius() { return cadran::kit::corner(cadran::kit::RADIUS_MODAL); }
// An alert has the window's colour there, not a card's
const char* card_color() { return adwaita() ? "aurore/background" : "cadran/surf"; }

// The desktop's own button for one of the pills' looks
const aurore::ButtonStyle* desktop_look(const aurore::ButtonStyle* style)
{
    if (style == &DANGER)
        return adwaita() ? &ADWAITA_DANGER : &DESKTOP_DANGER;
    return style == &PRIMARY ? &aurore::BUTTONSTYLE_PRIMARY : &aurore::BUTTONSTYLE_DEFAULT;
}

void pill(aurore::Button* button, const aurore::ButtonStyle* style)
{
    button->setStyle(desktop() ? desktop_look(style) : style);
    if (desktop())
        return; // its size, its corners and its states are the toolkit's
    button->setFontSize(21);
    button->setCornerRadius(aurore::dp(PILL / 2));
    button->setHighlightCornerRadius(aurore::dp(PILL / 2));
}

// A button of a platform's own dialog, which has its size and its corners
// already. Only libadwaita has a look for what removes something: the coral of
// the others is Cadran's. Material's are all text buttons
void native_look(aurore::Button* button, const aurore::ButtonStyle* style)
{
    if (aurore::Application::getVariant("dialog") == "material")
        button->setStyle(style == &DANGER ? &MATERIAL_DANGER : &aurore::BUTTONSTYLE_TEXT);
    else
        button->setStyle(desktop() || style != &DANGER ? desktop_look(style) : &DANGER);
}

aurore::Button* button(aurore::Dialog* dialog, const char* id)
{
    auto* b = dynamic_cast<aurore::Button*>(dialog->getView(id));
    return b && b->getVisibility() == aurore::Visibility::VISIBLE ? b : nullptr;
}

void hide(aurore::View* parent, const char* id)
{
    if (aurore::View* v = parent->getView(id))
        v->setVisibility(aurore::Visibility::GONE);
}
} // namespace

namespace
{
std::string trim(const std::string& text)
{
    const size_t first = text.find_first_not_of(" \n");
    if (first == std::string::npos)
        return "";
    return text.substr(first, text.find_last_not_of(" \n") - first + 1);
}

std::vector<std::string> split(const std::string& text, const std::string& by)
{
    std::vector<std::string> parts;
    size_t from = 0;
    while (true)
    {
        const size_t at        = text.find(by, from);
        const std::string part = trim(text.substr(from, at == std::string::npos ? std::string::npos : at - from));
        if (!part.empty())
            parts.push_back(part);
        if (at == std::string::npos)
            return parts;
        from = at + by.size();
    }
}

bool starts_with(const std::string& text, const std::string& start)
{
    return !start.empty() && text.starts_with(start);
}

// The question that opens a paragraph ("Add 30 min today?", "Bloquer tous
// les jeux ? …", "…しますか？"), with its mark; "" when it does not open with one.
std::string question_of(const std::string& paragraph)
{
    size_t end = std::string::npos;
    for (const char* mark : { "?", "\xEF\xBC\x9F" })
    { // "?" and the full-width one
        const size_t at = paragraph.find(mark);
        if (at != std::string::npos && at + std::string(mark).size() < end)
            end = at + std::string(mark).size();
    }
    if (end == std::string::npos || end > 220 || paragraph.substr(0, end).find('\n') != std::string::npos)
        return "";
    return paragraph.substr(0, end);
}

// The notes the app adds to its dialogs (cadran::add_note).
struct NoteKind
{
    std::string key; // its text's i18n key
    const char* icon;
    bool warn;
};
std::vector<NoteKind>& note_kinds()
{
    static std::vector<NoteKind> kinds;
    return kinds;
}

// A note the app adds to its dialogs, and its icon (nullptr: not one).
const char* note_icon(const std::string& paragraph, bool* warn)
{
    *warn = false;
    for (const NoteKind& k : note_kinds())
    {
        // Read each time: the language may have changed since (live_prefs).
        // Raw: a text with a "{}" to fill would not format without its value.
        const std::string text = aurore::internal::getRawStr(k.key);
        if (starts_with(paragraph, text.substr(0, text.find("{}"))))
        {
            *warn = k.warn;
            return k.icon;
        }
    }
    return nullptr;
}
} // namespace

void cadran::add_note(const std::string& key, const char* icon, bool warn)
{
    note_kinds().push_back({ key, icon, warn });
}

aurore::Box* cadran::dialog_body(const std::string& text)
{
    namespace kit = cadran::kit;
    auto* body    = new aurore::Box(aurore::Axis::COLUMN);
    body->setId("cadran_dialog_body");
    body->setAlignItems(aurore::AlignItems::STRETCH);
    pad_dialog_body(body, 34, 40, 26);
    const aurore::DialogSpec* native = aurore::Dialog::nativeSpec();

    std::vector<std::string> paragraphs = split(text, "\n\n");
    // The title: the opening question, else a short first line before more.
    std::string title;
    if (!paragraphs.empty())
    {
        title = question_of(paragraphs[0]);
        if (!title.empty())
        {
            paragraphs[0] = trim(paragraphs[0].substr(title.size()));
            if (paragraphs[0].empty())
                paragraphs.erase(paragraphs.begin());
        }
        else if (paragraphs.size() > 1 && paragraphs[0].size() <= 90 && !paragraphs[0].contains('\n'))
        {
            title = paragraphs[0];
            paragraphs.erase(paragraphs.begin());
        }
    }
    if (!title.empty())
    {
        auto* head = new aurore::Box(aurore::Axis::ROW);
        head->setId("cadran_dialog_head");
        head->setAlignItems(aurore::AlignItems::CENTER);
        aurore::Label* label = dialog_title(title);
        label->setGrow(1.0f);
        label->setWidth(0);
        head->addView(label);
        body->addView(head);
    }

    struct Note
    {
        std::string text;
        const char* icon;
        bool warn;
    };
    std::vector<Note> notes;
    for (const std::string& paragraph : paragraphs)
    {
        bool warn = false;
        if (const char* icon = note_icon(paragraph, &warn))
        {
            notes.push_back({ paragraph, icon, warn });
            continue;
        }
        std::vector<std::pair<std::string, std::string>> rows;
        if (cadran_text::table_rows(paragraph, &rows))
        {
            // A week of lines: the days that change alike on one line
            // ("Monday – Friday  2 h → 0 min").
            rows        = cadran_text::group_rows(rows);
            auto* table = new aurore::Box(aurore::Axis::COLUMN);
            table->setId("cadran_dialog_table");
            table->setAlignItems(aurore::AlignItems::STRETCH);
            table->setThemeColor("backgroundColor", "cadran/surf2");
            table->setCornerRadius(kit::corner(kit::RADIUS_ROW));
            table->setPadding(aurore::dp(12), aurore::dp(20), aurore::dp(12), aurore::dp(20));
            table->setMarginTop(body->getChildren().empty() ? 0 : aurore::dp(18));
            for (size_t i = 0; i < rows.size(); i++)
            {
                auto* row = new aurore::Box(aurore::Axis::ROW);
                row->setAlignItems(aurore::AlignItems::CENTER);
                row->setPaddingTop(aurore::dp(7));
                row->setPaddingBottom(aurore::dp(7));
                if (i + 1 < rows.size())
                {
                    row->setLineBottom(1);
                    row->setThemeColor("lineColor", "cadran/line");
                }
                aurore::Label* key = kit::label(rows[i].first, kit::TEXT_BODY, "cadran/text2");
                key->setGrow(1.0f);
                key->setWidth(0);
                key->setMarginRight(aurore::dp(16));
                row->addView(key);
                aurore::Label* value = kit::label(rows[i].second, kit::TEXT_BODY, "cadran/text");
                value->setHorizontalAlign(aurore::HorizontalAlign::RIGHT);
                value->setMaxWidth(aurore::dp(300));
                value->setShrink(0);
                row->addView(value);
                table->addView(row);
            }
            body->addView(table);
            continue;
        }
        if (native)
        {
            // The title's own space under it, an empty line between two paragraphs
            const size_t before  = body->getChildren().size();
            aurore::Label* label = aurore::Dialog::makeNativeText(paragraph, before == 0);
            if (before > (title.empty() ? 0u : 1u))
                label->setMarginTop((native->text.line - native->text.size) / 2 + native->text.line);
            body->addView(label);
            continue;
        }
        aurore::Label* label = kit::label(paragraph, kit::TEXT_LEAD, "cadran/text2");
        label->setMarginTop(body->getChildren().empty() ? 0 : aurore::dp(14));
        body->addView(label);
    }
    // A warning first, in an amber card under the title (a game about to be
    // suspended matters before the details); the other notes under a line,
    // each with its icon.
    size_t at          = body->getView("cadran_dialog_head") ? 1 : 0;
    const size_t under = at;
    for (const Note& note : notes)
    {
        if (!note.warn)
            continue;
        auto* card = new aurore::Box(aurore::Axis::ROW);
        card->setAlignItems(aurore::AlignItems::FLEX_START);
        card->setThemeColor("backgroundColor", "cadran/amber_surf");
        card->setThemeColor("borderColor", "cadran/amber_line");
        card->setBorderThickness(1);
        card->setCornerRadius(kit::corner(kit::RADIUS_ROW));
        card->setPadding(aurore::dp(12), aurore::dp(18), aurore::dp(12), aurore::dp(16));
        card->setMarginTop(at > 0 ? aurore::dp(14) : 0);
        CadranIcon* icon = kit::icon(note.icon, 20, "cadran/amber");
        icon->setMarginTop(aurore::dp(2));
        icon->setMarginRight(aurore::dp(12));
        icon->setShrink(0);
        card->addView(icon);
        aurore::Label* label = kit::label(note.text, 17, "cadran/amber");
        label->setGrow(1.0f);
        label->setWidth(0);
        card->addView(label);
        body->addView(card, at++);
    }
    notes.erase(std::remove_if(notes.begin(), notes.end(), [](const Note& n)
                    { return n.warn; }),
        notes.end());
    // What follows the warning, apart from it (or the title, which has a
    // platform's own space under it already).
    if (at > (native ? under : 0) && at < body->getChildren().size())
        body->getChildren()[at]->setMarginTop(aurore::dp(14));
    for (size_t i = 0; i < notes.size(); i++)
    {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setAlignItems(aurore::AlignItems::FLEX_START);
        if (i == 0 && !body->getChildren().empty())
        {
            row->setMarginTop(aurore::dp(20));
            row->setPaddingTop(aurore::dp(16));
            row->setLineTop(1);
            row->setThemeColor("lineColor", "cadran/line");
        }
        else if (i > 0)
        {
            row->setMarginTop(aurore::dp(12));
        }
        CadranIcon* icon = kit::icon(notes[i].icon, 18, notes[i].warn ? "cadran/amber" : "cadran/text3");
        icon->setMarginTop(aurore::dp(2));
        icon->setMarginRight(aurore::dp(12));
        icon->setShrink(0);
        row->addView(icon);
        aurore::Label* label = kit::label(notes[i].text, 16, notes[i].warn ? "cadran/amber" : "cadran/text2");
        label->setGrow(1.0f);
        label->setWidth(0);
        row->addView(label);
        body->addView(row);
    }
    // Taller than the dialog's room, the body scrolls (ui::dialog): its lines
    // keep their height there. A label offered less than its wrapped text
    // needs draws one cut line, and Aurore caps a label at its parent's
    // height (100 %), which a scrolling body does not settle before it.
    std::function<void(aurore::View*)> unbounded = [&unbounded](aurore::View* view)
    {
        view->setShrink(0);
        if (dynamic_cast<aurore::Label*>(view))
            YGNodeStyleSetMaxHeight(view->getYGNode(), YGUndefined);
        if (auto* box = dynamic_cast<aurore::Box*>(view))
            for (aurore::View* child : box->getChildren())
                unbounded(child);
    };
    for (aurore::View* child : body->getChildren())
        unbounded(child);
    return body;
}

void cadran::pad_dialog_body(aurore::Box* body, float top, float sides, float bottom)
{
    if (const aurore::DialogSpec* native = aurore::Dialog::nativeSpec())
    {
        const float outline = native->border;
        const float side    = aurore::dp(native->paddingSides) + outline;
        body->setPadding(aurore::dp(native->paddingTop) + outline, side, aurore::dp(native->paddingBottom), side);
        return;
    }
    body->setPadding(aurore::dp(top), aurore::dp(sides), aurore::dp(bottom), aurore::dp(sides));
}

aurore::Label* cadran::dialog_title(const std::string& text)
{
    if (aurore::Dialog::nativeSpec())
        return aurore::Dialog::makeNativeTitle(text);
    return cadran::kit::display(text, cadran::kit::TEXT_TITLE);
}

aurore::Box* cadran::dialog_badge(const char* icon, const char* color_key, const char* soft_key)
{
    auto* badge = new aurore::Box(aurore::Axis::ROW);
    badge->setWidth(aurore::dp(44));
    badge->setHeight(aurore::dp(44));
    badge->setShrink(0);
    badge->setCornerRadius(aurore::dp(22));
    badge->setThemeColor("backgroundColor", soft_key);
    badge->setAlignItems(aurore::AlignItems::CENTER);
    badge->setJustifyContent(aurore::JustifyContent::CENTER);
    badge->addView(cadran::kit::icon(icon, 22, color_key));
    return badge;
}

aurore::Dialog* cadran::make_dialog(aurore::Box* content)
{
    if (auto& factory = ui::hooks::get().dialog_factory)
    {
        if (aurore::Dialog* made = factory(content))
        {
            aurore::Logger::verbose("cadran: dialog made by the app's dialog_factory");
            return made;
        }
        aurore::Logger::warning("cadran: the app's dialog_factory answered no dialog, using aurore::Dialog");
    }
    return new aurore::Dialog(content);
}

void cadran::style_dialog(aurore::Dialog* dialog, Emphasis emphasis)
{
    if (!dialog || dialog->getView("cadran_dialog"))
        return;
    aurore::AppletFrame* card = dialog->getAppletFrame();
    // A platform's own dialog keeps its card, its title and where its buttons are
    const bool native = aurore::Dialog::nativeSpec() != nullptr;
    if (!native)
    {
        card->setCornerRadius(card_radius());
        card->setThemeColor("backgroundColor", card_color());
        card->setThemeColor("borderColor", "cadran/line");
        card->setBorderThickness(1);
    }
    auto* mark = new aurore::Box();
    mark->setId("cadran_dialog");
    mark->setVisibility(aurore::Visibility::GONE);
    card->addView(mark);
    // Something removed or stopped: a coral warning before the title (above
    // the text when it has none).
    auto* head       = dynamic_cast<aurore::Box*>(dialog->getView("cadran_dialog_head"));
    auto* body       = dynamic_cast<aurore::Box*>(dialog->getView("cadran_dialog_body"));
    const bool warns = !native && (emphasis == Emphasis::DANGER || emphasis == Emphasis::FAILURE);
    if (warns && !head && body)
    {
        head = new aurore::Box(aurore::Axis::ROW);
        head->setMarginBottom(aurore::dp(14));
        body->addView(head, 0);
    }
    if (warns && head)
    {
        auto* badge = new aurore::Box(aurore::Axis::ROW);
        badge->setWidth(aurore::dp(44));
        badge->setHeight(aurore::dp(44));
        badge->setShrink(0);
        badge->setCornerRadius(aurore::dp(22));
        badge->setThemeColor("backgroundColor", "cadran/coral_soft");
        badge->setAlignItems(aurore::AlignItems::CENTER);
        badge->setJustifyContent(aurore::JustifyContent::CENTER);
        badge->setMarginRight(aurore::dp(16));
        badge->addView(cadran::kit::icon("alert", 22, "cadran/coral"));
        head->addView(badge, 0);
    }

    // Aurore's order: button3 alone above, button1 and button2 in a row.
    aurore::Button* b1   = button(dialog, "aurore/dialog/button1");
    aurore::Button* b2   = button(dialog, "aurore/dialog/button2");
    aurore::Button* b3   = button(dialog, "aurore/dialog/button3");
    aurore::Button* last = b3 ? b3 : b2 ? b2
                                        : b1;
    const std::string ok = "hints/ok"_i18n;
    for (aurore::Button* b : { b1, b2, b3 })
    {
        if (!b)
            continue;
        const aurore::ButtonStyle* look = &PLAIN;
        if (b == last && emphasis == Emphasis::PRIMARY)
            look = &PRIMARY;
        else if (b == last && emphasis == Emphasis::DANGER)
            look = &DANGER;
        else if ((emphasis == Emphasis::NONE || emphasis == Emphasis::FAILURE) && b->getText() == ok)
            look = &PRIMARY;
        if (native)
            native_look(b, look);
        else
            pill(b, look);
        // A says what the focused button does ("A Cancel"), not Aurore's "OK".
        b->updateActionHint(aurore::BUTTON_A, b->getText());
    }
    if (native)
        return;
    hide(dialog, "aurore/dialog/button2/separator");
    hide(dialog, "aurore/dialog/button3/separator");
    if (b2)
        b2->setMarginLeft(aurore::dp(12));
    if (b3)
    {
        b3->setHeight(aurore::dp(PILL));
        b3->setMargins(0, aurore::dp(24), aurore::dp(12), aurore::dp(24));
    }
    if (aurore::Box* row = b1 ? b1->getParent() : nullptr)
    {
        row->setLineTop(0);
        row->setHeight(aurore::dp(DIALOG_BUTTONS));
        row->setPadding(0, aurore::dp(24), aurore::dp(DIALOG_BUTTONS - PILL), aurore::dp(24));
    }
}

void cadran::style_edit_text_dialog(aurore::EditTextDialog* dialog)
{
    auto* card = dialog ? dynamic_cast<aurore::Box*>(dialog->getView("aurore/dialog/applet")) : nullptr;
    if (!card || dialog->getView("cadran_dialog"))
        return;
    dialog->setFieldShown(false);
    card->setCornerRadius(card_radius());
    card->setThemeColor("backgroundColor", card_color());
    card->setThemeColor("borderColor", "cadran/line");
    card->setBorderThickness(1);
    auto* mark = new aurore::Box();
    mark->setId("cadran_dialog");
    mark->setVisibility(aurore::Visibility::GONE);
    card->addView(mark);
    // The title in the card, over the text, where it stood above the card
    auto* title = dynamic_cast<aurore::Label*>(dialog->getView("aurore/dialog/header"));
    auto* above = title && title->hasParent() ? dynamic_cast<aurore::Box*>(title->getParent()) : nullptr;
    if (above && above != card)
    {
        card->setMarginTop(YGNodeStyleGetMargin(title->getYGNode(), YGEdgeTop).value);
        above->removeView(title, false);
        title->setMargins(aurore::dp(24), aurore::dp(20), 0, aurore::dp(20));
        title->setAlignSelf(aurore::AlignSelf::FLEX_START);
        title->setFontSize(kit::TEXT_TITLE);
        title->setThemeColor("textColor", "cadran/text");
        card->addView(title, 0);
    }
}

void cadran::style_button(aurore::Button* button, Emphasis emphasis)
{
    pill(button, emphasis == Emphasis::PRIMARY ? &PRIMARY : emphasis == Emphasis::DANGER ? &DANGER
                                                                                         : &PLAIN);
    button->setHeight(desktop() ? aurore::View::AUTO : aurore::dp(PILL));
    // An icon beside its text, or alone, at the size the toolkit has for it
    if (auto* with_icon = desktop() ? dynamic_cast<aurore::IconButton*>(button) : nullptr)
        with_icon->setIconSize(aurore::chipSpec(cadran::native::kit())->icon);
}

aurore::Box* cadran::wait_body(const std::string& text)
{
    auto* spinner = new aurore::ProgressSpinner(aurore::ProgressSpinnerSize::LARGE);
    spinner->setControlKit(aurore::ControlKit::NONE);
    spinner->setWidth(aurore::dp(60));
    spinner->setHeight(aurore::dp(60));
    spinner->setMarginBottom(aurore::dp(24));
    aurore::Label* label = kit::label(text, kit::TEXT_LEAD, "cadran/text");
    label->setHorizontalAlign(aurore::HorizontalAlign::CENTER);
    label->setAlignSelf(aurore::AlignSelf::STRETCH);
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setJustifyContent(aurore::JustifyContent::CENTER);
    box->setPadding(aurore::dp(40), aurore::dp(40), aurore::dp(32), aurore::dp(40));
    box->addView(spinner);
    box->addView(label);
    return box;
}

void cadran::Progress::show(float fraction, const std::string& text)
{
    fraction = std::min(1.0f, std::max(0.0f, fraction));
    this->bar->set(fraction);
    this->percent->setText(std::format("{} %", (int)(fraction * 100 + 0.001f)));
    this->detail->setText(text);
}

cadran::Progress cadran::progress_body(const std::string& heading, const std::string& title, const std::string& note)
{
    Progress p;
    p.box = new aurore::Box(aurore::Axis::COLUMN);
    p.box->setAlignItems(aurore::AlignItems::STRETCH);
    p.box->setPadding(aurore::dp(26), aurore::dp(36), aurore::dp(20), aurore::dp(36));

    auto* head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::CENTER);
    p.image = new aurore::Image();
    p.image->setScalingType(aurore::ImageScalingType::FIT);
    p.image->setWidth(aurore::dp(56));
    p.image->setHeight(aurore::dp(56));
    p.image->setMarginRight(aurore::dp(16));
    ui::set_visible(p.image, false);
    head->addView(p.image);
    auto* titles = new aurore::Box(aurore::Axis::COLUMN);
    titles->setGrow(1.0f);
    titles->setShrink(1.0f);
    p.heading = kit::label(heading, 18, "cadran/text3");
    titles->addView(p.heading);
    p.title = kit::label(title, 22, "cadran/text");
    p.title->setSingleLine(true); // a long name is cut, not wrapped over the dialog
    p.title->setMarginTop(aurore::dp(6));
    titles->addView(p.title);
    head->addView(titles);
    p.box->addView(head);

    p.bar = new kit::Bar();
    p.bar->setMarginTop(aurore::dp(22));
    p.box->addView(p.bar);
    auto* numbers = new aurore::Box(aurore::Axis::ROW);
    numbers->setAlignItems(aurore::AlignItems::CENTER);
    numbers->setMarginTop(aurore::dp(10));
    p.percent = kit::label("", 22, "cadran/text");
    p.percent->setSingleLine(true);
    p.percent->setMarginRight(aurore::dp(14));
    numbers->addView(p.percent);
    p.detail = kit::label("", 18, "cadran/text3");
    p.detail->setSingleLine(true);
    p.detail->setGrow(1.0f);
    p.detail->setShrink(1.0f);
    p.detail->setHorizontalAlign(aurore::HorizontalAlign::RIGHT);
    numbers->addView(p.detail);
    p.box->addView(numbers);

    if (!note.empty())
    {
        aurore::Label* label = kit::label(note, 18, "cadran/text3");
        label->setMarginTop(aurore::dp(16));
        p.box->addView(label);
    }
    return p;
}

void cadran::prompt_time(const std::string& header, std::vector<int> times, int initial, TimeButton off,
    TimeButton other, std::function<void(int)> on_value)
{
    namespace kit = cadran::kit;
    if (times.empty())
        return;
    // The time shown: its place in `times`, the first at or after `initial`.
    size_t first = 0;
    while (first + 1 < times.size() && times[first] < initial)
        first++;
    auto at    = std::make_shared<size_t>(first);
    auto* body = new aurore::Box(aurore::Axis::COLUMN);
    body->setAlignItems(aurore::AlignItems::CENTER);
    body->setPadding(aurore::dp(30), aurore::dp(40), aurore::dp(22), aurore::dp(40));
    aurore::Label* title = kit::display(header, kit::TEXT_TITLE);
    title->setHorizontalAlign(aurore::HorizontalAlign::CENTER);
    body->addView(title);
    CadranIcon* up = kit::icon("caret-up", 30, "cadran/teal");
    up->setMarginTop(aurore::dp(18));
    body->addView(up);
    auto* value = new CadranDigits();
    value->setFontSize(56);
    value->setThemeColor("textColor", "cadran/text");
    const auto text = [](int t)
    { return std::format("{:02d}:{:02d}", t / 60, t % 60); };
    value->setText(text(times[first]));
    body->addView(value);
    CadranIcon* down = kit::icon("caret-down", 30, "cadran/teal");
    body->addView(down);
    // The keys: the arrows a step, L and R an hour, Y the other way to
    // choose.
    auto* keys = new aurore::Box(aurore::Axis::ROW);
    keys->setAlignItems(aurore::AlignItems::CENTER);
    keys->setMarginTop(aurore::dp(16));
    const auto key = [](const char* letter)
    {
        aurore::Box* bubble = kit::key(letter);
        bubble->setMarginRight(aurore::dp(4));
        return bubble;
    };
    keys->addView(kit::icon("caret-up", 18, "cadran/text3"));
    keys->addView(kit::icon("caret-down", 18, "cadran/text3"));
    const int step_min       = times.size() > 1 ? std::max(1, times[1] - times[0]) : 15;
    aurore::Label* step_text = kit::label(ui::fmt_minutes((uint32_t)step_min), 16, "cadran/text3");
    step_text->setMarginLeft(aurore::dp(6));
    step_text->setMarginRight(aurore::dp(22));
    keys->addView(step_text);
    keys->addView(key("L"));
    keys->addView(key("R"));
    keys->addView(kit::label(ui::fmt_minutes(60), 16, "cadran/text3"));
    aurore::Box* other_key = nullptr;
    if (other.action)
    {
        other_key = new aurore::Box(aurore::Axis::ROW);
        other_key->setAlignItems(aurore::AlignItems::CENTER);
        other_key->setMarginLeft(aurore::dp(22));
        other_key->addView(key("Y"));
        other_key->addView(kit::label(other.label, 16, "cadran/text3"));
        keys->addView(other_key);
    }
    body->addView(keys);

    auto* dialog    = cadran::make_dialog(body);
    const auto move = [at, value, times, text](int delta)
    {
        *at = (size_t)std::max(0, std::min((int)times.size() - 1, (int)*at + delta));
        value->setText(text(times[*at]));
    };
    const int per_hour  = std::max(1, 60 / step_min);
    aurore::View* frame = dialog->getAppletFrame();
    for (const auto& [button, delta] : { std::pair<aurore::ControllerButton, int> { aurore::BUTTON_NAV_UP, 1 },
             { aurore::BUTTON_NAV_DOWN, -1 }, { aurore::BUTTON_RB, per_hour },
             { aurore::BUTTON_LB, -per_hour } })
        frame->registerAction("", button, [move, delta = delta](aurore::View*)
            {
            move(delta);
            return true; }, true, true, aurore::SOUND_FOCUS_CHANGE);
    up->addGestureRecognizer(new aurore::TapGestureRecognizer(up, [move]()
        { move(1); }));
    down->addGestureRecognizer(new aurore::TapGestureRecognizer(down, [move]()
        { move(-1); }));
    if (other.action)
    {
        const auto open_other = [dialog, action = other.action]()
        { dialog->close(action); };
        frame->registerAction(other.label, aurore::BUTTON_Y, [open_other](aurore::View*)
            {
            open_other();
            return true; });
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
        // The desktop build: the keyboard has no Ⓨ, so the Y key (as the main screen).
        frame->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_Y), [open_other](aurore::View*)
            {
            open_other();
            return true; });
#endif
        other_key->addGestureRecognizer(new aurore::TapGestureRecognizer(other_key, open_other));
    }
    if (off.action)
        dialog->addButton(off.label, off.action);
    else
        dialog->addButton("hints/cancel"_i18n, []() {});
    dialog->addButton("hints/ok"_i18n, [at, times, on_value]()
        {
        if (on_value) on_value(times[*at]); });
    dialog->setCancelable(true);
    style_dialog(dialog, Emphasis::PRIMARY);
    // A time is set, then confirmed: A right after the arrows is OK.
    if (aurore::View* ok = dialog->getView("aurore/dialog/button2"))
        dialog->setLastFocusedView(ok);
    dialog->open();
}

aurore::View* cadran::toast_icon(bool done)
{
    CadranIcon* icon = cadran::kit::icon(done ? "check" : "alert", 22, done ? "cadran/teal_fill" : "cadran/amber_fill");
    icon->setMarginRight(aurore::dp(14));
    icon->setShrink(0);
    return icon;
}
