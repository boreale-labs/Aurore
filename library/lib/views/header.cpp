// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/views/header.hpp>

namespace aurore
{

constexpr std::string_view headerXML = R"xml(
    <aurore:Box
        width="auto"
        height="auto"
        axis="row"
        compact:axis="column"
        compact:shrink="0"
        paddingTop="@style/aurore/header/padding_top_bottom"
        paddingBottom="@style/aurore/header/padding_top_bottom"
        lineBottom="1px"
        lineColor="@theme/aurore/header/border" >

        <aurore:Rectangle
            id="aurore/header/rectangle"
            width="@style/aurore/header/rectangle_width"
            height="auto"
            color="@theme/aurore/header/rectangle"
            marginRight="@style/aurore/header/rectangle_margin"
            compact:visibility="gone" />

        <aurore:Label
            id="aurore/header/title"
            width="auto"
            height="auto"
            fontSize="@style/aurore/header/font_size" />

        <aurore:Padding compact:visibility="gone" />

        <aurore:Label
            id="aurore/header/subtitle"
            width="auto"
            height="auto"
            fontSize="@style/aurore/header/font_size"
            textColor="@theme/aurore/header/subtitle"
            visibility="gone"
            horizontalAlign="right"
            compact:horizontalAlign="left"
            compact:singleLine="true" />

    </aurore:Box>
)xml";

Header::Header()
{
    this->inflateFromXMLString(headerXML);

    this->registerStringXMLAttribute("title", [this](std::string value)
        { this->setTitle(value); });

    this->registerStringXMLAttribute("subtitle", [this](std::string value)
        { this->setSubtitle(value); });

    const ListSpec* spec = listSpec(parseControlKit(Application::getVariant("list")));
    if (!spec)
        return;
    // Its bar takes no room rather than go: the compact form says when it is there
    this->plain = false;
    this->rectangle->setWidth(0);
    this->rectangle->setMarginRight(0);
    this->rectangle->setAlpha(0.0f); // drawn at least a pixel wide
    this->setLineBottom(0);
    this->setPadding(spec->headerTop, spec->headerInset, spec->headerBottom, spec->headerInset);
    this->title->setFontSize(spec->header.size);
    this->title->setFontWeight(spec->header.weight);
    this->title->setHeight(spec->header.line);
    if (spec->accentHeader)
        this->title->setThemeColor("textColor", "aurore/accent");
    this->subtitle->setFontSize(spec->header.size);
    this->subtitle->setHeight(spec->header.line);
}

void Header::setPlain()
{
    if (this->plain)
        return;
    this->plain       = true;
    Style style       = Application::getStyle();
    const float above = style["aurore/header/padding_top_bottom"], size = style["aurore/header/font_size"];
    this->rectangle->setWidth(style["aurore/header/rectangle_width"]);
    this->rectangle->setMarginRight(style["aurore/header/rectangle_margin"]);
    this->rectangle->setAlpha(1.0f);
    this->setLineBottom(1);
    this->setPadding(above, 0, above, 0);
    this->title->setFontWeight(400);
    this->title->setThemeColor("textColor", "aurore/text");
    for (Label* label : { this->title.getView(), this->subtitle.getView() })
    {
        label->setFontSize(size);
        label->setHeight(View::AUTO);
    }
}

void Header::setTitle(std::string title)
{
    this->title->setText(title);
}

void Header::setSubtitle(std::string subtitle)
{
    this->subtitle->setVisibility(Visibility::VISIBLE);
    this->subtitle->setText(subtitle);
}

View* Header::create()
{
    return new Header();
}

} // namespace aurore
