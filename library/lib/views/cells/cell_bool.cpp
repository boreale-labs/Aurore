// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include "aurore/views/cells/cell_bool.hpp"

#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/motion.hpp>

using namespace aurore::literals;

namespace aurore
{

BooleanCell::BooleanCell()
{
    baseDetailTextSize = detail->getFontSize();
    setOn(false, false);
    setControl(BooleanControl::TOGGLE);
    AURORE_REGISTER_ENUM_XML_ATTRIBUTE("control", BooleanControl, this->setControl,
        {
            { "switch", BooleanControl::TOGGLE },
            { "checkbox", BooleanControl::CHECKBOX },
            { "text", BooleanControl::TEXT },
        });
    this->registerClickAction([this](View* view)
        {
        this->setOn(!state);
        // Felt under a finger, not on a pad's press
        if (Application::getInputType() == InputType::TOUCH)
            Application::playHaptic(state ? Haptic::TOGGLE_ON : Haptic::TOGGLE_OFF);
        this->event.fire(state);
        return true; });
}

void BooleanCell::init(std::string title, bool isOn, std::function<void(bool)> callback)
{
    this->title->setText(title);
    setOn(isOn, false);
    getEvent()->subscribe(callback);
}

void BooleanCell::setControl(BooleanControl control)
{
    if (this->mark)
    {
        this->removeView(this->mark);
        this->mark = nullptr;
        this->detail->setVisibility(Visibility::VISIBLE);
        this->fitDetail();
        this->title->setMarginLeft(0);
    }
    if (control == BooleanControl::TEXT)
        return;

    const auto kind = control == BooleanControl::CHECKBOX ? ControlMark::Kind::CHECKBOX : ControlMark::Kind::TOGGLE;
    if (ControlMark::kitOf(kind) == ControlKit::NONE)
        return;
    this->mark = new ControlMark(kind);
    this->mark->setOwner(this);
    this->mark->setOn(this->state, false);
    this->detail->setVisibility(Visibility::GONE);
    this->fitDetail();
    if (kind == ControlMark::Kind::CHECKBOX && checkBoxSpec(this->mark->getKit()).leading)
    {
        const float own = this->getRowSpec() ? this->getRowSpec()->markGap : 0.0f;
        this->title->setMarginLeft(own > 0.0f ? own : checkBoxSpec(this->mark->getKit()).gap);
        this->addView(this->mark, 0);
    }
    else
        this->addView(this->mark);
}

void BooleanCell::setOn(bool on, bool animated)
{
    bool changed = this->state != on;
    this->state  = on;
    if (changed)
        this->announceAccessibilityValue();

    if (this->mark)
    {
        // Its own motion; the words, hidden, only follow
        this->mark->setOn(on, animated);
        updateUI();
        return;
    }

    // Cancel any previous bounce without letting its completion callback
    // mutate the view during a new state change. Its size is put back only
    // if a bounce was under way; otherwise the size it has now is the one to
    // keep (a style or XML may have set it since the cell was made).
    bool bouncing = scale.isRunning();
    scale.setEndCallback([](bool finished) {});
    scale.setTickCallback([]() {});
    scale.stop();
    scale.reset(1.0f);
    if (bouncing)
        detail->setFontSize(baseDetailTextSize);
    else
        baseDetailTextSize = detail->getFontSize();

    // Reduced motion: no bounce
    if (!animated || Application::getReduceMotion())
    {
        updateUI();
        return;
    }

    scale.addStep(0.8f, Motion::duration(MotionRole::PRESS, 60), Motion::curve(MotionRole::PRESS, EasingFunction::quadraticOut));
    scale.setTickCallback([this]
        { this->scaleTick(); });
    scale.setEndCallback([this](bool finished)
        {
        if (!finished)
            return;

        updateUI();

        scale.reset(0.8f);
        scale.addStep(1.0f, Motion::duration(MotionRole::PRESS, 60), Motion::curve(MotionRole::PRESS, EasingFunction::quadraticIn));
        scale.setTickCallback([this] {
            this->scaleTick();
        });
        scale.setEndCallback([this](bool finished) {
            if (!finished)
                return;

            detail->setFontSize(baseDetailTextSize);
        });
        scale.start(); });
    scale.start();
}

void BooleanCell::updateUI()
{
    detail->setText(state ? "hints/on"_i18n : "hints/off"_i18n);
    this->fitDetail();
    detail->setThemeColor("textColor", state ? "aurore/list/listItem_value_color" : "aurore/text_secondary");
}

void BooleanCell::scaleTick()
{
    detail->setFontSize(baseDetailTextSize * scale);
}

std::string BooleanCell::getDefaultAccessibilityValue()
{
    return accessibilityStateWord(this->state ? "on" : "off");
}

View* BooleanCell::create()
{
    return new BooleanCell();
}

} // namespace aurore
