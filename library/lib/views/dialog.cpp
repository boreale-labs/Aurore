// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/dialog.hpp>
#include <aurore/views/elevated_surface.hpp>
#include <aurore/views/label.hpp>

using namespace aurore::literals;

namespace aurore
{

constexpr std::string_view dialogXML = R"xml(
    <aurore:Box
        width="auto"
        height="auto"
        axis="column"
        justifyContent="center"
        alignItems="center"
        backgroundColor="@theme/aurore/backdrop">

        <aurore:AppletFrame
            id="aurore/dialog/applet"
            width="720"
            compact:width="94%"
            height="auto"
            headerHidden="true"
            footerHidden="true"
            cornerRadius="4"
            backgroundColor="@theme/aurore/background">

            <aurore:Box
                width="auto"
                height="auto"
                grow="1"
                axis="column">

                <aurore:Box
                    id="aurore/dialog/container"
                    width="auto"
                    height="auto"
                    grow="1"
                    axis="column"/>

                <aurore:Rectangle
                    id="aurore/dialog/button3/separator"
                    width="auto"
                    height="2"
                    color="@theme/aurore/sidebar/separator"
                    visibility="gone" />

                <aurore:Button
                    id="aurore/dialog/button3"
                    width="auto"
                    height="72"
                    axis="column"
                    focusable="true"
                    justifyContent="center"
                    alignItems="center"
                    highlightCornerRadius="6"
                    fontSize="@style/aurore/dialog/fontSize"
                    style="borderless"
                    textColor="@theme/aurore/accent"
                    text="Continue"
                    visibility="gone"/>

                <aurore:Box
                    width="auto"
                    height="72"
                    axis="row"
                    justifyContent="spaceEvenly"
                    alignItems="stretch"
                    lineTop="2px"
                    lineColor="@theme/aurore/sidebar/separator"
                    visibility="gone">

                    <aurore:Button
                        id="aurore/dialog/button1"
                        width="0"
                        height="auto"
                        grow="1"
                        focusable="true"
                        justifyContent="center"
                        alignItems="center"
                        highlightCornerRadius="6"
                        text="Continue"
                        style="borderless"
                        fontSize="@style/aurore/dialog/fontSize"
                        textColor="@theme/aurore/accent"
                        visibility="gone"/>

                    <aurore:Rectangle
                        id="aurore/dialog/button2/separator"
                        width="2"
                        height="auto"
                        color="@theme/aurore/sidebar/separator"
                        visibility="gone" />

                    <aurore:Button
                        id="aurore/dialog/button2"
                        width="0"
                        height="auto"
                        grow="1"
                        focusable="true"
                        justifyContent="center"
                        alignItems="center"
                        highlightCornerRadius="6"
                        text="Continue"
                        style="borderless"
                        fontSize="@style/aurore/dialog/fontSize"
                        textColor="@theme/aurore/accent"
                        visibility="gone"/>

                </aurore:Box>
            
            </aurore:Box>

        </aurore:AppletFrame>

    </aurore:Box>
)xml";

// The profile's dialog variant: "sheet" docks the dialog to the bottom edge,
// the full width, with rounded top corners; "sheet-top" hangs it from the top
// edge at its own width, rounded at the bottom, as a macOS sheet drops from the
// window's title bar; "center" (or none) is the centered card.
void Dialog::applyVariant()
{
    View* applet              = this->appletFrame;
    const std::string variant = Application::getVariant("dialog");
    if (variant == "sheet")
    {
        this->shape = Shape::SHEET_BOTTOM;
        this->setJustifyContent(JustifyContent::FLEX_END);
        applet->setWidthPercentage(100);
        applet->setCornerRadius(16, 16, 0, 0);
    }
    else if (variant == "sheet-top")
    {
        this->shape = Shape::SHEET_TOP;
        this->setJustifyContent(JustifyContent::FLEX_START);
        applet->setCornerRadius(0, 0, 12, 12);
    }
    applet->setElevation(this->shape == Shape::CARD ? ElevationRole::DIALOG : ElevationRole::SHEET);
    this->applyScrim();
}

// The profile's own dim behind the dialog, over the theme's
void Dialog::applyScrim()
{
    const ElevationSpec* spec = Elevation::spec(this->appletFrame->getElevation());
    if (spec && spec->scrim)
        this->setBackgroundColor(elevationScrim(this->appletFrame->getElevation(), Application::getTheme()["aurore/backdrop"]));
}

void Dialog::onThemeChanged()
{
    Box::onThemeChanged();
    this->applyScrim();
}

Dialog::Dialog(Box* contentView)
{
    this->inflateFromXMLString(dialogXML);
    appletFrame->setThemeArea(ThemeArea::DIALOG);
    this->applyVariant();
    container->addView(contentView);

    appletFrame->registerAction(
        "hints/back"_i18n, BUTTON_B, [this](View* view)
        {
            if (cancelable)
                this->close(this->closeCallback);
            return cancelable; },
        false, false, SOUND_BACK);

    // A tap on the backdrop, outside the dialog, cancels it as B does
    this->addGestureRecognizer(new TapGestureRecognizer([this](TapGestureStatus status, Sound* soundToPlay)
        {
            if (status.state != GestureState::END || !this->cancelable)
                return;
            if (this->appletFrame->getFrame().pointInside(status.position))
                return;
            *soundToPlay = SOUND_BACK;
            this->close(this->closeCallback); }));
}

Dialog::Dialog(std::string text)
{
    Style style = Application::getStyle();

    Label* label    = new Label();
    this->textLabel = label;
    label->setText(text);
    label->setFontSize(style["aurore/dialog/fontSize"]);
    label->setHorizontalAlign(HorizontalAlign::CENTER);
    label->setSingleLine(false);

    Box* box = new Box();
    box->addView(label);
    box->setAlignItems(AlignItems::CENTER);
    box->setJustifyContent(JustifyContent::CENTER);
    box->setPadding(style["aurore/dialog/paddingTopBottom"], style["aurore/dialog/paddingLeftRight"], style["aurore/dialog/paddingTopBottom"], style["aurore/dialog/paddingLeftRight"]);

    this->inflateFromXMLString(dialogXML);
    appletFrame->setThemeArea(ThemeArea::DIALOG);
    this->applyVariant();
    container->addView(box);

    appletFrame->registerAction(
        "hints/back"_i18n, BUTTON_B, [this](View* view)
        {
            if (cancelable)
                this->close(this->closeCallback);
            return cancelable; },
        false, false, SOUND_BACK);

    // A tap on the backdrop, outside the dialog, cancels it as B does
    this->addGestureRecognizer(new TapGestureRecognizer([this](TapGestureStatus status, Sound* soundToPlay)
        {
            if (status.state != GestureState::END || !this->cancelable)
                return;
            if (this->appletFrame->getFrame().pointInside(status.position))
                return;
            *soundToPlay = SOUND_BACK;
            this->close(this->closeCallback); }));
}

void Dialog::addButton(std::string label, VoidEvent::Callback cb)
{
    if (this->buttons.size() >= 3)
        return;

    DialogButton* button = new DialogButton();
    button->label        = label;
    button->cb           = cb;

    this->buttons.push_back(button);

    this->rebuildButtons();
}

void Dialog::open()
{
    Application::pushActivity(new Activity(this));
}

void Dialog::close(std::function<void(void)> cb)
{
    Box::dismiss(cb);
}

void Dialog::show(std::function<void(void)> cb, bool animate, float animationDuration)
{
    if (animate && this->isHidden() && this->startMotion(true, cb))
        return;
    this->moveShown = this->fadeShown = 1.0f;
    Box::show(cb, animate, animationDuration);
}

void Dialog::hide(std::function<void(void)> cb, bool animate, float animationDuration)
{
    if (this->motionClosing && animate)
    {
        // Already on its way out, as a hidden view answers
        if (cb)
            cb();
        return;
    }
    if (!animate || this->isHidden() || !this->startMotion(false, cb))
        Box::hide(cb, animate, animationDuration);
}

bool Dialog::startMotion(bool opening, std::function<void(void)> cb)
{
    const bool sheet       = this->shape != Shape::CARD;
    const MotionRole role  = sheet ? (opening ? MotionRole::SHEET : MotionRole::SHEET_OUT) : (opening ? MotionRole::DIALOG : MotionRole::DIALOG_OUT);
    const MotionSpec* move = Motion::spec(role);
    if (!move)
        move = Motion::spec(sheet ? MotionRole::SHEET : MotionRole::DIALOG);
    if (!move || Motion::systemReduced())
        return false;
    const MotionSpec* fade = Motion::spec(MotionRole::DIALOG_FADE);

    // What still runs ends where it is, and says so
    this->motionClock.stop();

    this->moveSpec      = *move;
    this->fadeSpec      = fade ? *fade : *move;
    this->motionOpening = opening;
    this->motionClosing = !opening;
    if (opening)
    {
        Box::show([] {}, false, 0);
        this->moveShown = this->fadeShown = 0.0f;
        this->backdropAlpha               = this->getBackgroundColor().a;
    }
    this->moveFrom       = this->moveShown;
    this->fadeFrom       = this->fadeShown;
    this->motionCallback = std::move(cb);

    // A spring closes to the first time it is there: no bounce from outside
    float total = opening ? std::max(this->moveSpec.duration, this->fadeSpec.duration)
                          : std::max(this->moveSpec.arrival(), this->fadeSpec.arrival());
    this->motionClock.setTickCallback([] {});
    this->motionClock.setEndCallback([](bool) {});
    this->motionClock.reset(0.0f);
    this->motionClock.addStep(total, (int32_t)Motion::scaled(total), EasingFunction::linear);
    this->motionClock.setTickCallback([this]()
        { this->poseMotion(); });
    this->motionClock.setEndCallback([this](bool finished)
        { this->endMotion(finished); });
    this->poseMotion();
    this->motionClock.start();
    return true;
}

void Dialog::poseMotion()
{
    if (!this->motionOpening && !this->motionClosing)
        return;
    const float ms = this->motionClock.getValue();
    auto shown     = [&](const MotionSpec& spec, float from)
    {
        if (this->motionOpening)
            return from + (1.0f - from) * spec.progress(ms);
        return from * (1.0f - (ms >= spec.arrival() ? 1.0f : spec.progress(ms)));
    };
    this->moveShown = shown(this->moveSpec, this->moveFrom);
    this->fadeShown = std::clamp(shown(this->fadeSpec, this->fadeFrom), 0.0f, 1.0f);

    const float away = 1.0f - this->moveShown;
    if (this->shape == Shape::CARD)
    {
        Style style       = Application::getStyle();
        const float scale = 1.0f + (style["aurore/dialog/motion_scale"] - 1.0f) * away;
        this->appletFrame->setScaleX(scale);
        this->appletFrame->setScaleY(scale);
        this->appletFrame->setTranslationY(style["aurore/dialog/motion_offset"] * away);
        this->alpha = this->fadeShown;
        return;
    }
    // A sheet slides by its whole height, or by `motion_offset` while it fades.
    // It never leaves its edge, even when its spring overshoots
    const float offset = Application::getStyle()["aurore/dialog/motion_offset"];
    const float hidden = std::max(away, 0.0f) * (offset > 0.0f ? offset : this->appletFrame->getHeight());
    if (offset > 0.0f)
        this->appletFrame->setAlpha(std::clamp(this->moveShown, 0.0f, 1.0f));
    this->appletFrame->setTranslationY(this->shape == Shape::SHEET_TOP ? -hidden : hidden);
    this->fadeBackdrop(this->fadeShown);
}

void Dialog::fadeBackdrop(float share)
{
    NVGcolor color = this->getBackgroundColor();
    color.a        = this->backdropAlpha * share;
    this->setBackgroundColor(color);
}

void Dialog::endMotion(bool finished)
{
    auto cb              = std::move(this->motionCallback);
    const bool closing   = this->motionClosing;
    this->motionCallback = nullptr;
    this->motionOpening  = false;
    this->motionClosing  = false;
    if (!closing)
    {
        // Shown whatever stopped it: the inputs wait for this
        if (cb)
            cb();
        return;
    }
    if (!finished)
        return;
    // Closed: hidden first, then everything back in place for a next time
    Box::hide([] {}, false, 0);
    this->appletFrame->setScaleX(1.0f);
    this->appletFrame->setScaleY(1.0f);
    this->appletFrame->setTranslationY(0.0f);
    if (this->shape != Shape::CARD)
    {
        this->appletFrame->setAlpha(1.0f);
        this->fadeBackdrop(1.0f);
    }
    if (cb)
        cb();
}

void Dialog::setCancelable(bool cancelable)
{
    this->cancelable = cancelable;
}

void Dialog::setCloseCallback(std::function<void(void)> cb)
{
    this->closeCallback = cb;
}

void Dialog::rebuildButtons()
{
    if (this->buttons.size() > 0)
    {
        setLastFocusedView(button1);
        button1->getParent()->setVisibility(Visibility::VISIBLE);

        button1->setVisibility(Visibility::VISIBLE);
        button1->setText(buttons[0]->label);
        button1->registerClickAction([this](View* view)
            {
            buttonClick(buttons[0]);
            return true; });
    }

    if (this->buttons.size() > 1)
    {
        button2separator->setVisibility(Visibility::VISIBLE);
        button2->setVisibility(Visibility::VISIBLE);
        button2->setText(buttons[1]->label);
        button2->registerClickAction([this](View* view)
            {
            buttonClick(buttons[1]);
            return true; });
    }

    if (this->buttons.size() > 2)
    {
        button3separator->setVisibility(Visibility::VISIBLE);
        button3->setVisibility(Visibility::VISIBLE);
        button3->setText(buttons[2]->label);
        button3->registerClickAction([this](View* view)
            {
            buttonClick(buttons[2]);
            return true; });
    }
}

void Dialog::buttonClick(DialogButton* button)
{
    if (!this->dismissOnButtonClick)
    {
        if (button->cb)
            button->cb();
        return;
    }

    dismiss([button]
        {
        if (button->cb)
            button->cb(); });
}

void Dialog::setText(const std::string& text)
{
    if (this->textLabel)
        this->textLabel->setText(text);
}

std::string Dialog::getText()
{
    return this->textLabel ? this->textLabel->getFullText() : "";
}

void Dialog::setButtonText(size_t index, const std::string& label)
{
    if (index >= this->buttons.size())
        return;

    this->buttons[index]->label = label;
    Button* buttons[]           = { this->button1, this->button2, this->button3 };
    buttons[index]->setText(label);
}

void Dialog::setDismissOnButtonClick(bool dismiss)
{
    this->dismissOnButtonClick = dismiss;
}

AppletFrame* Dialog::getAppletFrame()
{
    return appletFrame;
}

Dialog::~Dialog()
{
    for (auto& i : this->buttons)
    {
        delete i;
    }
}

} // namespace aurore
