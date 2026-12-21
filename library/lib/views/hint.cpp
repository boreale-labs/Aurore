// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/core/glyphs.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/thread.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/core/util.hpp>
#include <aurore/views/applet_frame.hpp>
#include <aurore/views/hint.hpp>

#include <cstdint>
#include <string>

using namespace aurore::literals;

namespace aurore
{

constexpr std::string_view hintXML = R"xml(
    <aurore:Box
        width="auto"
        height="auto"
        axis="row"
        paddingTop="4"
        paddingBottom="4"
        paddingLeft="16"
        paddingRight="16"
        cornerRadius="6">
            <aurore:Label
                id="icon"
                width="auto"
                height="auto"
                fontSize="25.5"/>

            <aurore:Label
                id="hint"
                width="auto"
                height="auto"
                fontSize="21.5"
                marginLeft="8"/>

    </aurore:Box>
)xml";

static bool hintsSteady                 = false;
static bool hintsBackdrop               = false;
static constexpr size_t DRAWN_HINTS_MAX = 16;

static std::vector<Rect>& drawnHintFrames()
{
    static std::vector<Rect> frames = []()
    {
        std::vector<Rect> made;
        made.reserve(DRAWN_HINTS_MAX);
        return made;
    }();
    return frames;
}
static View* hintsOptionalOwner = nullptr;

void setHintsOptionalOwner(View* owner)
{
    hintsOptionalOwner = owner;
}

View* getHintsOptionalOwner()
{
    return hintsOptionalOwner;
}

static float textFullWidth(Label* label)
{
    NVGcontext* vg = Application::getNVGContext();
    nvgFontFaceId(vg, label->getFont());
    nvgFontSize(vg, label->getFullFontSize());
    float bounds[4];
    nvgTextBounds(vg, 0, 0, label->getFullText().c_str(), nullptr, bounds);
    return bounds[2] - bounds[0];
}

float Hint::fullWidth()
{
    // As hintXML lays it out: 16 on each side, 8 between the key and the text.
    return 16 + textFullWidth(icon) + 8 + textFullWidth(hint) + 16;
}

void setHintsSteady(bool steady)
{
    hintsSteady = steady;
}

Hint::Hint(std::shared_ptr<Action> action, bool allowAButtonTouch)
    : Box(Axis::ROW)
    , action(action)
{
    this->inflateFromXMLString(hintXML);
    this->setFocusable(false);
    // The bottom bar has little room to grow: its hints at most this larger.
    icon->setFontScaleMax(getHintsFontScaleMax());
    icon->setShrinkToFit(true);
    hint->setFontScaleMax(getHintsFontScaleMax());
    hint->setShrinkToFit(true);

    icon->setText(getKeyIcon(static_cast<ControllerButton>(action->getButton())));
    hint->setText(action->getHintText());

    const bool blocked = !hintsSteady && Application::isInputBlocks();
    if ((action->getButton() != BUTTON_A || allowAButtonTouch) && action->isAvailable() && !blocked)
    {
        this->addGestureRecognizer(new TapGestureRecognizer(this, [this, action]()
            { action->getActionListener()(this); }));
    }

    if (!action->isAvailable() || blocked)
    {
        icon->setThemeColor("textColor", "aurore/text_disabled");
        hint->setThemeColor("textColor", "aurore/text_disabled");
    }
}

std::string Hint::getKeyIcon(ControllerButton button, bool ignoreKeysSwap)
{
    if (!ignoreKeysSwap)
        button = InputManager::mapControllerState(button);

    // The set of the profile and the controller in use (Application::getGlyphSet)
    return glyphFor(Application::getGlyphSet(), button);
}

static float hintsFontScaleMax = 1.0f;

void setHintsFontScaleMax(float max)
{
    hintsFontScaleMax = max;
}

void Hint::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (hintsBackdrop)
        // A touch inside the hint's frame, so two hints side by side stay apart
        drawFooterBackdrop(vg, ctx, Rect(x + 3.0f, y + 2.0f, width - 6.0f, height - 4.0f), this->getAlpha());
    recordFooterFrame(Rect(x, y, width, height));
    Box::draw(vg, x, y, width, height, style, ctx);
}

void drawFooterBackdrop(NVGcontext* vg, FrameContext* ctx, Rect frame, float alpha)
{
    // The theme's background as it is now, a little see-through
    NVGcolor backdrop = ctx->theme.getColor("aurore/background");
    backdrop.a *= 0.82f * alpha;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, frame.getMinX(), frame.getMinY(), frame.getWidth(), frame.getHeight(), frame.getHeight() / 2.0f);
    nvgFillColor(vg, backdrop);
    nvgFill(vg);
}

void recordFooterFrame(Rect frame)
{
    std::vector<Rect>& frames = drawnHintFrames();
    if (frames.size() < DRAWN_HINTS_MAX)
        frames.push_back(frame);
}

void setHintsBackdrop(bool on)
{
    hintsBackdrop = on;
}

bool getHintsBackdrop()
{
    return hintsBackdrop;
}

const std::vector<Rect>& getDrawnHintFrames()
{
    return drawnHintFrames();
}

void clearDrawnHintFrames()
{
    drawnHintFrames().clear();
}

float getHintsFontScaleMax()
{
    return hintsFontScaleMax;
}

Hints::Hints()
{
    setAxis(Axis::ROW);
    setDirection(Direction::LEFT_TO_RIGHT);

    hintSubscription = Application::getGlobalHintsUpdateEvent()->subscribe([this]()
        {
        if (!AppletFrame::HIDE_BOTTOM_BAR || forceShown)
        {
            refillHints(Application::getCurrentFocus());
        } });

    this->registerBoolXMLAttribute("addBaseAction", [this](bool value)
        { this->setAddUnableAButtonAction(value); });

    this->registerBoolXMLAttribute("allowAButtonTouch", [this](bool value)
        { this->setAllowAButtonTouch(value); });

    this->registerBoolXMLAttribute("forceShown", [this](bool value)
        { this->forceShown = value; });
}

Hints::~Hints()
{
    Application::getGlobalHintsUpdateEvent()->unsubscribe(hintSubscription);
}

static int buttonToSortableVal(ControllerButton button)
{
    // From left to right:
    //  - first +
    //  - then all hints that are not B and A in original order
    //  - finally B and A

    switch (button)
    {
        case BUTTON_START:
            return 0;
        case BUTTON_B:
            return 2;
        case BUTTON_A:
            return 3;
        default:
            return 1;
    }
}

static bool actionsSortFunc(const std::shared_ptr<Action>& a, const std::shared_ptr<Action>& b)
{
    return buttonToSortableVal(static_cast<ControllerButton>(a->getButton())) < buttonToSortableVal(static_cast<ControllerButton>(b->getButton()));
}

void Hints::refillHints(View* focusView)
{
    if (!focusView)
        return;

    std::set<ControllerButton> addedButtons; // we only ever want one action per key
    std::vector<std::shared_ptr<Action>> actions;
    std::set<Action*> optional;

    while (focusView != nullptr)
    {
        for (auto& action : focusView->getActions())
        {
            if (action->getType() != ACTION_GAMEPAD)
                continue; // only show gamepad actions in hints

            if (action->isHidden())
                continue;

            if (addedButtons.find(static_cast<ControllerButton>(action->getButton())) != addedButtons.end())
                continue;

            if (Application::isHintsLiteMode() && action->getButton() != BUTTON_A && action->getButton() != BUTTON_B)
            {
                continue;
            }

            addedButtons.insert(static_cast<ControllerButton>(action->getButton()));
            // With nothing to say, no hint, but the button stays this
            // action's (a parent's hint for it would be wrong)
            if (action->getHintText().empty())
                continue;
            actions.push_back(action);
            if (focusView == hintsOptionalOwner && action->getButton() != BUTTON_A && action->getButton() != BUTTON_B)
                optional.insert(action.get());
        }

        focusView = focusView->getParent();
    }

    const auto it = std::find_if(actions.begin(), actions.end(), [](const std::shared_ptr<Action>& action)
        { return *action == BUTTON_A; });

    Action* made = nullptr;
    if (addUnableAButtonAction && it == actions.end())
    {
        actions.push_back(std::make_shared<GamepadAction>(BUTTON_A, 0, "hints/ok"_i18n, false, false, false, Sound::SOUND_NONE, nullptr));
        made = actions.back().get();
    }

    // Sort the actions
    std::stable_sort(actions.begin(), actions.end(), actionsSortFunc);

    // The same hints as the ones on show (every focus move, screen change and
    // setter fires the update event, often several times a frame): nothing
    // to rebuild. The key holds all a Hint reads when it is built.
    const float available = room();
    const bool blocked    = !hintsSteady && Application::isInputBlocks();
    std::string key       = std::to_string(available) + '|' + std::to_string(getHintsFontScaleMax()) + '|' + (blocked ? 'b' : '-') + (allowAButtonTouch ? 't' : '-');
    for (const auto& action : actions)
    {
        // The greyed A made here is new every time: told by its button and text.
        key += '|' + std::to_string(action.get() == made ? 0 : reinterpret_cast<std::uintptr_t>(action.get()));
        key += ',' + Hint::getKeyIcon(static_cast<ControllerButton>(action->getButton()));
        key += ',' + action->getHintText();
        key += action->isAvailable() ? ",a" : ",u";
        key += optional.contains(action.get()) ? ",o" : ",-";
    }
    if (!this->getChildren().empty() && key == this->hintsKey)
        return;
    this->hintsKey = std::move(key);

    clearViews();

    std::vector<Hint*> hints;
    float need = 0;
    for (auto action : actions)
    {
        hints.push_back(new Hint(action, allowAButtonTouch));
        need += hints.back()->fullWidth();
    }

    // Without room for them all, the optional hints out, the last one first
    // (before the footer is laid out, once it is: onLayout).
    roomUnknown = available <= 0;
    for (size_t i = actions.size(); i-- > 0 && !roomUnknown && need > available;)
    {
        if (!optional.contains(actions[i].get()))
            continue;
        need -= hints[i]->fullWidth();
        delete hints[i];
        hints[i] = nullptr;
    }

    for (Hint* hint : hints)
        if (hint)
            addView(hint);
}

// The width the hints have in the footer: its row but the clock, and a gap.
float Hints::room()
{
    Box* row = getParent();
    if (!row || row->getWidth() <= 0)
        return 0;
    float width = row->getWidth() - 16;
    for (View* view : row->getChildren())
        if (view != this)
            width -= view->getWidth();
    return width;
}

void Hints::onLayout()
{
    // Filled before the footer had its size: again, once laid out.
    if (!roomUnknown || !hintsOptionalOwner || room() <= 0)
        return;
    roomUnknown = false;
    aurore::sync([]()
        { Application::getGlobalHintsUpdateEvent()->fire(); });
}

View* Hints::create()
{
    return new Hints();
}

} // namespace aurore