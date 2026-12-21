// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/views/button.hpp>
#include <aurore/views/on_screen_keyboard.hpp>

#include <utility>

using namespace aurore::literals;

namespace aurore
{

constexpr std::string_view oskXML = R"xml(
    <aurore:Box
        width="auto"
        height="auto"
        axis="column"
        justifyContent="flexEnd"
        alignItems="center"
        backgroundColor="@theme/aurore/backdrop">

        <aurore:Box
            width="920"
            compact:width="96%"
            height="auto"
            axis="column"
            alignItems="center"
            paddingTop="20"
            paddingBottom="20"
            marginBottom="40"
            cornerRadius="4"
            backgroundColor="@theme/aurore/background">

            <aurore:Label id="aurore/osk/header" fontSize="24" marginBottom="6"/>
            <aurore:Label id="aurore/osk/sub" fontSize="16" textColor="@theme/aurore/text_secondary" marginBottom="14"/>

            <aurore:Label
                id="aurore/osk/text"
                width="860"
                compact:width="92%"
                minHeight="34"
                cursor="-1"
                autoAnimate="false"
                marginBottom="4"/>
            <aurore:Label
                id="aurore/osk/count"
                width="860"
                compact:width="92%"
                horizontalAlign="right"
                fontSize="16"
                textColor="@theme/aurore/text_secondary"
                marginBottom="14"/>

            <aurore:Box id="aurore/osk/keys" width="auto" height="auto" axis="column" alignItems="center"/>
        </aurore:Box>
    </aurore:Box>
)xml";

OnScreenKeyboard::OnScreenKeyboard(OskModel m, std::string headerText, std::string subText)
    : model(std::move(m))
{
    this->inflateFromXMLString(oskXML);
    this->header->setText(headerText);
    this->sub->setText(subText);
    if (subText.empty())
        this->sub->setVisibility(Visibility::GONE);
    if (View* panel = this->getView("aurore/osk/text"))
        panel->setThemeColor("textColor", "aurore/text");

    this->registerAction("hints/ok"_i18n, BUTTON_START, [this](...)
        {
            this->close(true);
            return true; });
    this->registerAction("hints/back"_i18n, BUTTON_B, [this](...)
        {
            this->close(false);
            return true; });
    this->registerAction("hints/delete"_i18n, BUTTON_X, [this](...)
        {
            if (this->model.backspace())
                this->updateText();
            return true; }, false, true);
    this->registerAction("", BUTTON_Y, [this](...)
        {
            this->press(OskKey { OskKeyKind::SPACE, "", " " });
            return true; }, true);
    this->registerAction("", BUTTON_LB, [this](...)
        {
            this->model.toggleShift();
            this->rebuild();
            return true; }, true);
    this->registerAction("", BUTTON_RB, [this](...)
        {
            this->model.toggleSymbols();
            this->rebuild();
            return true; }, true);

    this->rebuild();
    this->updateText();
}

OnScreenKeyboard::~OnScreenKeyboard() = default;

void OnScreenKeyboard::open()
{
    Logger::debug("osk: open \"{}\" ({} characters, {} given)", this->header->getFullText(), this->model.maxLength(), this->model.length());
    Application::pushActivity(new Activity(this));
}

void OnScreenKeyboard::updateText()
{
    const std::string& text = this->model.text();
    if (text.empty())
        this->label->setText("");
    else
        this->label->setText(text);
    if (this->model.maxLength() > 0)
        this->count->setText(std::to_string(this->model.length()) + "/" + std::to_string(this->model.maxLength()));
    else
        this->count->setText("");
}

void OnScreenKeyboard::press(const OskKey& key)
{
    switch (key.kind)
    {
        case OskKeyKind::CHAR:
        case OskKeyKind::SPACE:
        {
            const OskPage before = this->model.page();
            if (!this->model.insert(key.text))
            {
                Logger::verbose("osk: \"{}\" refused", key.text);
                return;
            }
            this->updateText();
            if (this->model.page() != before)
                this->rebuild();
            break;
        }
        case OskKeyKind::BACKSPACE:
            if (this->model.backspace())
                this->updateText();
            break;
        case OskKeyKind::SHIFT:
            this->model.toggleShift();
            this->rebuild();
            break;
        case OskKeyKind::SYMBOLS:
            this->model.toggleSymbols();
            this->rebuild();
            break;
        case OskKeyKind::ENTER:
            this->close(true);
            break;
    }
}

void OnScreenKeyboard::rebuild()
{
    // The key in focus is found again by its place, as a page has the same rows
    int row = 0, col = 0;
    View* focused = Application::getCurrentFocus();
    auto& old     = this->keys->getChildren();
    for (size_t r = 0; r < old.size(); r++)
        if (auto* box = dynamic_cast<Box*>(old[r]))
            for (size_t c = 0; c < box->getChildren().size(); c++)
                if (box->getChildren()[c] == focused)
                {
                    row = static_cast<int>(r);
                    col = static_cast<int>(c);
                }

    this->keys->clearViews();
    const auto rows = this->model.rows();
    for (const auto& keysOfRow : rows)
    {
        auto* line = new Box(Axis::ROW);
        line->setHeight(View::AUTO);
        line->setMarginBottom(8);
        for (const OskKey& key : keysOfRow)
        {
            auto* button = new Button();
            button->setText(key.label);
            button->setWidth(key.kind == OskKeyKind::SPACE ? 300 : key.kind == OskKeyKind::CHAR ? 64
                                                                                                : 110);
            if (&key != &keysOfRow.back())
                button->setMarginRight(8);
            button->registerClickAction([this, key](View*)
                {
                    this->press(key);
                    return true; });
            line->addView(button);
        }
        this->keys->addView(line);
    }

    // The focus goes back to the same place, at the last key of a shorter row
    if (!rows.empty() && this->keys->getChildren().size() > 0)
    {
        size_t r   = std::min<size_t>(row, this->keys->getChildren().size() - 1);
        auto* line = dynamic_cast<Box*>(this->keys->getChildren()[r]);
        if (line && !line->getChildren().empty() && Application::getCurrentFocus() != nullptr)
            Application::giveFocus(line->getChildren()[std::min<size_t>(col, line->getChildren().size() - 1)]);
    }
}

void OnScreenKeyboard::close(bool submit)
{
    if (this->closing)
        return;
    this->closing = true;
    Logger::debug("osk: {} ({} characters)", submit ? "submit" : "cancel", this->model.length());
    // The callbacks run once the keyboard is gone, from copies: the view is freed with its activity
    auto text   = this->model.text();
    auto onDone = submit ? this->onSubmit : std::function<void(const std::string&)>();
    auto onBack = submit ? std::function<void()>() : this->onCancel;
    Application::popActivity(TransitionAnimation::FADE, [onDone, onBack, text]()
        {
            if (onDone)
                onDone(text);
            if (onBack)
                onBack(); });
}

} // namespace aurore
