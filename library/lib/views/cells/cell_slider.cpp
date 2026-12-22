// SPDX-FileCopyrightText: 2023 xfangfang
// SPDX-License-Identifier: Apache-2.0

#include "aurore/views/cells/cell_slider.hpp"

#include <aurore/core/i18n.hpp>

using namespace aurore::literals;

namespace aurore
{

namespace
{
    const float DETAIL_WIDTH  = 50;
    const float SLIDER_MARGIN = 16;
}

SliderCell::SliderCell()
{
    this->setFocusable(false);
    this->keepDetailBeside();
    title->setGrow(0);
    detail->setWidth(DETAIL_WIDTH);
    this->growDetailWithText();
    slider = new Slider();
    slider->setGrow(1);
    slider->setMarginRight(SLIDER_MARGIN);
    slider->setFocusable(true);
    this->addView(slider, 1);
}

void SliderCell::growDetailWithText()
{
    // A value ("100 %") takes the box and the margin before it: both scaled,
    // the margin kept as it is
    const float scale = Application::getTextScale();
    detail->setMinWidth(scale > 1.0f ? (DETAIL_WIDTH + SLIDER_MARGIN) * scale - SLIDER_MARGIN : View::AUTO);
}

void SliderCell::onTextScaleChanged()
{
    DetailCell::onTextScaleChanged();
    this->growDetailWithText();
}

void SliderCell::init(const std::string& title, float init, const std::function<void(float)>& callback)
{
    this->title->setText(title);
    this->slider->setProgress(init);
    this->slider->getProgressEvent()->subscribe(callback);
}

Event<float>* SliderCell::getEvent()
{
    return this->slider->getProgressEvent();
}

View* SliderCell::getDefaultFocus()
{
    if (this->getVisibility() != Visibility::VISIBLE)
        return nullptr;

    return slider->getDefaultFocus();
}

View* SliderCell::create()
{
    return new SliderCell();
}

} // namespace aurore
