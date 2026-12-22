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

#include <yoga/Yoga.h>
#include <cmath>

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
// window's title bar; "fluent", "adwaita", "breeze" and "material" are the platform's
// own (dressNative); "center" (or none) is the centered card.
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
    if (const DialogSpec* native = nativeSpec())
    {
        this->spec = *native;
        this->dressNative();
    }
    applet->setElevation(this->shape == Shape::CARD ? ElevationRole::DIALOG : ElevationRole::SHEET);
    this->applyScrim();
}

const DialogSpec* Dialog::nativeSpec()
{
    return dialogSpec(parseControlKit(Application::getVariant("dialog")));
}

// A label is as high as its font size: what is left of its line goes around it
static Label* makeLine(const std::string& text, const TextSpec& line, bool centred)
{
    auto* label = new Label();
    label->setText(text);
    label->setFontSize(line.size);
    label->setLineHeight(line.line / line.size);
    label->setFontWeight(line.weight);
    label->setSingleLine(false);
    label->setHorizontalAlign(centred ? HorizontalAlign::CENTER : HorizontalAlign::LEFT);
    const float around = (line.line - line.size) / 2;
    label->setMarginTop(around);
    label->setMarginBottom(around);
    return label;
}

Label* Dialog::makeNativeTitle(const std::string& text)
{
    const DialogSpec& spec = *nativeSpec();
    Label* label           = makeLine(text, spec.title, spec.centred);
    label->setId("aurore/dialog/title");
    return label;
}

Label* Dialog::makeNativeText(const std::string& text, bool first)
{
    const DialogSpec& spec = *nativeSpec();
    Label* label           = makeLine(text, spec.text, spec.centred);
    if (!first)
        label->setMarginTop((spec.text.line - spec.text.size) / 2 + dp(spec.titleGap));
    if (spec.quietText)
        label->setThemeColor("textColor", "aurore/text_secondary");
    return label;
}

// A view as wide as its texts are on one line: what the platforms fit a card to
static float naturalWidth(View* view)
{
    if (view->getVisibility() == Visibility::GONE)
        return 0;
    YGNodeRef node     = view->getYGNode();
    const auto between = [node](YGValue (*get)(YGNodeConstRef, YGEdge))
    {
        float sum = 0;
        for (YGEdge edge : { YGEdgeLeft, YGEdgeRight })
            if (const YGValue value = get(node, edge); value.unit == YGUnitPoint)
                sum += value.value;
        return sum;
    };
    const float margins = between(YGNodeStyleGetMargin);
    // 0 is the basis of a view that grows into its row
    if (const YGValue width = YGNodeStyleGetWidth(node); width.unit == YGUnitPoint && width.value > 0)
        return width.value + margins;
    if (auto* label = dynamic_cast<Label*>(view))
    {
        NVGcontext* vg = Application::getNVGContext();
        float bounds[4];
        nvgFontSize(vg, label->getFullFontSize());
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
        nvgFontFaceId(vg, label->getFont());
        nvgTextBoxBounds(vg, 0, 0, 1e6f, label->getFullText().c_str(), nullptr, bounds);
        return std::ceil(bounds[2] - bounds[0]) + margins;
    }
    auto* box = dynamic_cast<Box*>(view);
    if (!box)
        return margins;
    float width = 0;
    for (View* child : box->getChildren())
        width = box->getAxis() == Axis::ROW ? width + naturalWidth(child) : std::max(width, naturalWidth(child));
    return width + between(YGNodeStyleGetPadding) + margins;
}

void Dialog::dressNative()
{
    DialogSpec& own = *this->spec;
    for (float* length : { &own.minHeight, &own.paddingTop, &own.paddingSides, &own.paddingBottom, &own.titleGap, &own.buttonHeight,
             &own.buttonMinWidth, &own.buttonPadding, &own.buttonGap, &own.commandsTop, &own.commandsSides, &own.commandsBottom })
        *length = dp(*length);

    View* card = this->appletFrame;
    card->setCornerRadius(own.radius);
    card->setThemeColor("backgroundColor", "aurore/dialog/background");
    card->setMinHeight(own.minHeight);
    card->setMaxWidthPercentage(94);
    if (own.border > 0)
    {
        card->setThemeColor("borderColor", "aurore/dialog/border");
        card->setBorderThickness(own.border);
    }
    if (own.layered)
    {
        this->container->setThemeColor("backgroundColor", "aurore/dialog/layer");
        this->container->setCornerRadius(own.radius, own.radius, 0, 0);
        this->container->setThemeColor("lineColor", "aurore/dialog/separator");
    }
    // Until there is a button
    this->container->setPaddingBottom(own.commandsBottom);

    // The layout's two rows make way for one
    this->commands = new Box(Axis::ROW);
    this->commands->setId("aurore/dialog/commands");
    this->commands->setAlignItems(AlignItems::STRETCH);
    this->commands->setVisibility(Visibility::GONE);
    this->commands->setShrink(0);
    const float sides = own.commandsSides + own.border;
    this->commands->setPadding(own.commandsTop, sides, own.commandsBottom + own.border, sides);
    Box* rows = this->button1->getParent();
    for (Button* button : { (Button*)this->button1, (Button*)this->button2, (Button*)this->button3 })
    {
        button->getParent()->removeView(button, false);
        // Material's are only text
        button->setStyle(own.quietText ? &BUTTONSTYLE_TEXT : &BUTTONSTYLE_DEFAULT);
        button->setFontSize(own.button.size);
        button->setAxis(Axis::ROW);
        button->setHeight(View::AUTO);
        button->setMinHeight(own.buttonHeight);
        button->setPadding(0, own.buttonPadding, 0, own.buttonPadding);
        button->setCornerRadius(own.buttonRadius);
        button->setHighlightCornerRadius(own.buttonRadius);
        this->commands->addView(button);
    }
    rows->setVisibility(Visibility::GONE);
    rows->getParent()->addView(this->commands);
}

// The buttons that are there, in the platform's order; the others after them
void Dialog::orderButtons()
{
    std::vector<Button*> order = { this->button1, this->button2, this->button3 };
    const size_t count         = this->buttons.size();
    const std::string cancel   = "hints/cancel"_i18n;
    const bool first           = this->buttons.front()->label == cancel;
    const bool last            = this->buttons.back()->label == cancel;
    if (first != last && (this->spec->cancelLast ? first : last))
        std::reverse(order.begin(), order.begin() + count);
    // One above another, the first is at the bottom
    if (this->commands->getAxis() == Axis::COLUMN)
        std::reverse(order.begin(), order.begin() + count);
    if (std::ranges::equal(order, this->commands->getChildren()))
        return;

    View* focus = this->getLastFocusedView();
    for (Button* button : order)
    {
        this->commands->removeView(button, false);
        this->commands->addView(button);
    }
    this->setLastFocusedView(focus);
}

// As wide as its text and its buttons on one line, in the limits of the
// platform; then the buttons placed in it
void Dialog::fitNative()
{
    if (!this->spec)
        return;
    const DialogSpec& own = *this->spec;
    const size_t count    = this->buttons.size();
    Button* all[]         = { this->button1, this->button2, this->button3 };
    std::vector<float> widths;
    for (size_t i = 0; i < count; i++)
        widths.push_back(naturalWidth(all[i]->getView("aurore/button/label")) + own.buttonPadding * 2);

    View* title        = this->container->getView("aurore/dialog/title");
    const bool compact = Application::getWidthClass() == WidthClass::COMPACT;
    const float room   = Application::contentWidth * 0.94f;
    const float card   = this->fitsText ? 0.0f : compact ? room
                                                         : 720.0f;
    const float sides  = 2 * (own.paddingSides + own.border);
    DialogFit fit      = fitDialog(own, naturalWidth(this->container) - sides, title ? naturalWidth(title) : 0.0f, widths, card);
    if (this->fitsText && fit.width > room)
        fit = fitDialog(own, 0, 0, widths, room);
    this->appletFrame->setWidth(fit.width);
    if (count == 0)
        return;

    this->container->setPaddingBottom(0);
    if (own.layered)
        this->container->setLineBottom(1);
    this->commands->setVisibility(Visibility::VISIBLE);
    this->commands->setAxis(fit.stacked ? Axis::COLUMN : Axis::ROW);
    this->commands->setAlignItems(fit.stacked && !own.stretched ? AlignItems::FLEX_END : AlignItems::STRETCH);
    this->commands->setJustifyContent(own.stretched ? JustifyContent::FLEX_START : JustifyContent::FLEX_END);
    this->orderButtons();
    const float inner = fit.width - 2 * (own.commandsSides + own.border);
    for (size_t i = 0; i < count; i++)
    {
        View* button      = this->commands->getChildren()[i];
        const bool shares = own.stretched && !fit.stacked;
        button->setGrow(shares ? 1.0f : 0.0f);
        button->setShrink(fit.stacked ? 0.0f : 1.0f);
        button->setWidth(shares ? 0.0f : View::AUTO);
        button->setMinWidth(own.stretched ? 0.0f : own.buttonMinWidth);
        button->setMaxWidth(fit.stacked && !own.stretched ? inner : View::AUTO);
        button->setMarginTop(fit.stacked && i > 0 ? own.buttonGap : 0.0f);
        button->setMarginLeft(!fit.stacked && i > 0 ? own.buttonGap : own.halfAlone && count == 1 ? (inner + own.buttonGap) / 2
                                                                                                  : 0.0f);
    }
}

void Dialog::setFitsText(bool fits)
{
    this->fitsText = fits;
    this->fitNative();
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
    this->setUp(contentView);
}

Dialog::Dialog(std::string text)
    : Dialog("", text)
{
}

Dialog::Dialog(std::string title, std::string text)
{
    Style style = Application::getStyle();
    auto* box   = new Box(Axis::COLUMN);
    if (const DialogSpec* native = nativeSpec())
    {
        const float sides = dp(native->paddingSides) + native->border;
        box->setAlignItems(AlignItems::STRETCH);
        box->setPadding(dp(native->paddingTop) + native->border, sides, dp(native->paddingBottom), sides);
        if (!title.empty())
            box->addView(makeNativeTitle(title));
        this->textLabel = makeNativeText(text, title.empty());
        this->fitsText  = true;
    }
    else
    {
        const float size = style["aurore/dialog/fontSize"];
        if (!title.empty())
        {
            auto* label = new Label();
            label->setText(title);
            label->setFontSize(size * 1.25f);
            label->setHorizontalAlign(HorizontalAlign::CENTER);
            label->setSingleLine(false);
            label->setMarginBottom(size * 0.75f);
            box->addView(label);
        }
        this->textLabel = new Label();
        this->textLabel->setText(text);
        this->textLabel->setFontSize(size);
        this->textLabel->setHorizontalAlign(HorizontalAlign::CENTER);
        this->textLabel->setSingleLine(false);
        box->setAlignItems(AlignItems::CENTER);
        box->setJustifyContent(JustifyContent::CENTER);
        box->setPadding(style["aurore/dialog/paddingTopBottom"], style["aurore/dialog/paddingLeftRight"], style["aurore/dialog/paddingTopBottom"], style["aurore/dialog/paddingLeftRight"]);
    }
    box->addView(this->textLabel);
    this->setUp(box);
}

void Dialog::setUp(Box* content)
{
    this->inflateFromXMLString(dialogXML);
    appletFrame->setThemeArea(ThemeArea::DIALOG);
    this->applyVariant();
    container->addView(content);
    this->fitNative();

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
    // A card that leaves another way than it came fades along that way
    if (!sheet && !opening && Application::getStyle()["aurore/dialog/motion_offset_out"] != 0.0f)
        fade = nullptr;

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
    this->slideFrom      = this->slide;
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
        float offset = style["aurore/dialog/motion_offset"] * away;
        if (const float out = style["aurore/dialog/motion_offset_out"]; this->motionClosing && out != 0.0f)
            // It leaves another way than it came, from where it is
            offset = this->slideFrom + (out - this->slideFrom) * (this->moveFrom > 0.0f ? 1.0f - this->moveShown / this->moveFrom : 1.0f);
        this->slide = offset;
        this->appletFrame->setTranslationY(offset);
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
        if (!this->spec)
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
        if (!this->spec)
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
        if (!this->spec)
            button3separator->setVisibility(Visibility::VISIBLE);
        button3->setVisibility(Visibility::VISIBLE);
        button3->setText(buttons[2]->label);
        button3->registerClickAction([this](View* view)
            {
            buttonClick(buttons[2]);
            return true; });
    }
    this->fitNative();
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
    {
        this->textLabel->setText(text);
        this->fitNative();
    }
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
    this->fitNative();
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
