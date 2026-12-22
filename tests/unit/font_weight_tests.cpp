// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Font weights and the type scale under the harness: a variable font's `wght`
// axis (tests/fonts/aurore_variable_test.ttf: a bar that widens with the
// weight; made by tools/gen/make_test_variable_font.py), the face a Label draws
// with at a weight, a font with one weight (drawn as it is, never smeared),
// a static face registered for a weight, the nearest one for another weight,
// the fallbacks of a bold text, the titles of Cadran, and a profile's type roles.
//
// The axes need FreeType (AURORE_FREETYPE=ON); without it the font is drawn at
// its default instance, which the first test checks too.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/test/harness.hpp>

namespace
{

std::vector<unsigned char>& fontBytes()
{
    static std::vector<unsigned char> bytes;
    if (bytes.empty())
    {
        std::ifstream in(AURORE_TEST_FONTS "aurore_variable_test.ttf", std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    return bytes;
}

// The advance of "HHHH" at 100 px: 4 letters, 400 / 600 / 1000 units at weights 100 / 400 / 900
float widthOf(int font)
{
    NVGcontext* vg = aurore::Application::getNVGContext();
    nvgFontFaceId(vg, font);
    nvgFontSize(vg, 100);
    return nvgTextBounds(vg, 0, 0, "HHHH", nullptr, nullptr);
}

bool near(float a, float b)
{
    return std::fabs(a - b) < 1.0f;
}

struct ForcedProfile
{
    explicit ForcedProfile(const std::string& id)
    {
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
    }
    ~ForcedProfile()
    {
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
};

} // namespace

AURORE_TEST(variable_font_weight_axis)
{
    aurore::test::Harness h;
    AURORE_CHECK(!fontBytes().empty());
    AURORE_CHECK(aurore::Application::loadFontFromMemory("weighttest", fontBytes().data(), fontBytes().size(), false));
    const int base = aurore::Application::getFont("weighttest");
    AURORE_CHECK(base != aurore::FONT_INVALID);

    // 400 is the font itself, at its default instance
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(base, 400), base);
    AURORE_CHECK(near(widthOf(base), 240.0f));
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(aurore::FONT_INVALID, 700), aurore::FONT_INVALID);

#ifdef AURORE_USE_FREETYPE
    const int light = aurore::Application::getFontForWeight(base, 100);
    const int heavy = aurore::Application::getFontForWeight(base, 900);
    AURORE_CHECK(light != base && heavy != base && light != heavy);
    AURORE_CHECK(near(widthOf(light), 160.0f));
    AURORE_CHECK(near(widthOf(heavy), 400.0f));
    // The face is made once, and the weight is rounded to the hundred
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(base, 900), heavy);
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(base, 880), heavy);
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(base, 5000), heavy); // the axis ends at 900
    // Between the masters: the axis is interpolated
    const int medium = aurore::Application::getFontForWeight(base, 700);
    AURORE_CHECK(widthOf(medium) > 240.0f && widthOf(medium) < 400.0f);
#else
    // Without FreeType the font keeps its one instance
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(base, 900), base);
#endif
}

AURORE_TEST(a_font_with_one_weight_is_not_smeared)
{
    aurore::test::Harness h;
    const int regular = aurore::Application::getDefaultFont();
    AURORE_CHECK(regular != aurore::FONT_INVALID);
    // The bundled text font has one weight: bolder text is drawn as it is
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(regular, 700), regular);
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(regular, 100), regular);
}

AURORE_TEST(a_static_face_serves_its_weight)
{
    aurore::test::Harness h;
    const int regular = aurore::Application::getDefaultFont();
    AURORE_CHECK(aurore::Application::loadFontFromMemory("static-host", fontBytes().data(), fontBytes().size(), false));
    // A platform that has a face of its own for 600 (Segoe UI Semibold) registers it
    AURORE_CHECK(!aurore::Application::loadFontWeight("not-loaded", 600, fontBytes().data(), fontBytes().size()));
    AURORE_CHECK(aurore::Application::loadFontWeight("static-host", 600, fontBytes().data(), fontBytes().size()));
    const int host = aurore::Application::getFont("static-host");
    const int face = aurore::Application::getFontForWeight(host, 600);
    AURORE_CHECK(face != host && face != aurore::FONT_INVALID);
    AURORE_CHECK_EQ(aurore::Application::getFontForWeight(host, 640), face); // rounded to 600
    (void)regular;
}

AURORE_TEST(the_nearest_static_face_serves_a_weight_the_font_has_not)
{
    aurore::test::Harness h;
    using aurore::Application;
    // Not variable: the axis would serve every weight
    const std::string inter = AURORE_TEST_RESOURCES "font/aurore_text.ttf";
    std::ifstream in(inter, std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    AURORE_CHECK(!bytes.empty());
    AURORE_CHECK(Application::loadFontFromMemory("one-weight", bytes.data(), bytes.size(), false));
    const int font = Application::getFont("one-weight");
    AURORE_CHECK_EQ(Application::getFontForWeight(font, 600), font); // asked before there is any
    AURORE_CHECK(Application::loadFontWeight("one-weight", 700, bytes.data(), bytes.size()));
    AURORE_CHECK(Application::loadFontWeight("one-weight", 300, bytes.data(), bytes.size()));
    const int bold  = Application::getFontForWeight(font, 700);
    const int light = Application::getFontForWeight(font, 300);
    AURORE_CHECK(bold != font && light != font && bold != light);
    for (int weight : { 600, 800, 900 })
        AURORE_CHECK_EQ(Application::getFontForWeight(font, weight), bold);
    for (int weight : { 100, 200 })
        AURORE_CHECK_EQ(Application::getFontForWeight(font, weight), light);
    AURORE_CHECK_EQ(Application::getFontForWeight(font, 500), font); // a medium is a regular rather than a bold
}

AURORE_TEST(a_bold_text_has_bold_fallbacks)
{
    aurore::test::Harness h;
    using aurore::Application;
    NVGcontext* vg = Application::getNVGContext();
    for (const char* name : { "text", "script", "icons" })
        AURORE_CHECK(Application::loadFontFromMemory(name, fontBytes().data(), fontBytes().size(), false));
    const int text = Application::getFont("text"), script = Application::getFont("script"), icons = Application::getFont("icons");
    AURORE_CHECK(Application::addFontFallback("text", "script"));
    AURORE_CHECK(Application::addFontFallback("text", "icons"));
    AURORE_CHECK(Application::addFontFallback("script", "text")); // each the other's
    AURORE_CHECK(Application::loadFontWeight("text", 700, fontBytes().data(), fontBytes().size()));
    AURORE_CHECK(Application::loadFontWeight("script", 700, fontBytes().data(), fontBytes().size()));

    const int bold   = Application::getFontForWeight(text, 700);
    const int second = Application::getFontForWeight(script, 700);
    AURORE_CHECK(bold != text && second != script);
    std::vector<int> fallbacks;
    for (int i = 0, font; (font = nvgGetFallbackFont(vg, bold, i)) != aurore::FONT_INVALID; i++)
        fallbacks.push_back(font);
    // Its regular, then the fallbacks at that weight, in their order, then as they are
    AURORE_CHECK(fallbacks.size() >= 4);
    AURORE_CHECK_EQ(fallbacks[0], text);
    AURORE_CHECK_EQ(fallbacks[1], second);
    AURORE_CHECK_EQ(fallbacks[2], Application::getFontForWeight(icons, 700));
    AURORE_CHECK(std::ranges::contains(fallbacks, script) && std::ranges::contains(fallbacks, icons));
}

AURORE_TEST(a_cadran_title_has_one_weight)
{
    aurore::test::Harness h;
    using aurore::Application;
    cadran::install_theme();
    NVGcontext* vg   = Application::getNVGContext();
    const int digits = Application::getFont("cadran/digits");
    const int inter  = Application::getFont("cadran/bold");
    const int text   = Application::getDefaultFont();
    AURORE_CHECK(digits != aurore::FONT_INVALID && inter != aurore::FONT_INVALID);

    // Russian, Greek and the letters Sora has not: Inter's bold, looked up first
    AURORE_CHECK_EQ(nvgGetFallbackFont(vg, digits, 0), inter);
    for (const char* title : { "Aurore 2", "Настройки Aurore", "Ρυθμίσεις", "Cœur d’acier", "Aurore → 2 ★" })
    {
        std::unique_ptr<aurore::Label> label(cadran::kit::display(title, 28));
        AURORE_CHECK_EQ(label->getFont(), digits);
    }
    AURORE_CHECK(nvgFontHasGlyph(vg, inter, 0x0416) && nvgFontHasGlyph(vg, inter, 0x2019) && nvgFontHasGlyph(vg, inter, 0x0153));

    // A script with no bold: the whole title in the text font, until its text changes
    std::unique_ptr<aurore::Label> label(cadran::kit::display("Aurore あ", 28));
    AURORE_CHECK_EQ(label->getFont(), text);
    label->setText("Aurore");
    AURORE_CHECK_EQ(label->getFont(), digits);
}

AURORE_TEST(a_cadran_title_takes_the_bold_of_a_script)
{
    aurore::test::Harness h;
    using aurore::Application;
    cadran::install_theme();
    AURORE_CHECK(Application::loadFontFromMemory("script", fontBytes().data(), fontBytes().size(), false));
    AURORE_CHECK(Application::loadFontWeight("script", 700, fontBytes().data(), fontBytes().size()));
    nvgAddFallbackFontId(Application::getNVGContext(), Application::getDefaultFont(), Application::getFont("script"));

    std::unique_ptr<aurore::Label> label(cadran::kit::display("Aurore あ 가", 28));
    const int face = label->getFont();
    AURORE_CHECK(face != Application::getDefaultFont() && face != Application::getFont("cadran/digits"));
    label->setText("Aurore 漢"); // not in that bold
    AURORE_CHECK_EQ(label->getFont(), Application::getDefaultFont());
    label->setText("가");
    AURORE_CHECK_EQ(label->getFont(), face);
}

AURORE_TEST(label_draws_with_the_face_of_its_weight)
{
    aurore::test::Harness h;
    AURORE_CHECK(aurore::Application::loadFontFromMemory("weighttest", fontBytes().data(), fontBytes().size(), false));
    const int base = aurore::Application::getFont("weighttest");

    aurore::Label label;
    label.setFont(base);
    AURORE_CHECK_EQ(label.getFont(), base);
    AURORE_CHECK_EQ(label.getFontWeight(), 400);
    label.setFontWeight(640);
    AURORE_CHECK_EQ(label.getFontWeight(), 600);
    label.setFontWeight(5000);
    AURORE_CHECK_EQ(label.getFontWeight(), 900);
#ifdef AURORE_USE_FREETYPE
    AURORE_CHECK_EQ(label.getFont(), aurore::Application::getFontForWeight(base, 900));
    AURORE_CHECK(label.getFont() != base);
#endif
    label.setFontWeight(400);
    AURORE_CHECK_EQ(label.getFont(), base);
}

AURORE_TEST(type_roles_follow_the_profile)
{
    aurore::test::Harness h;
    {
        ForcedProfile windows("windows");
        const auto title = aurore::Application::getTypeRole("title");
        AURORE_CHECK_EQ(title.size, 28.0f);
        AURORE_CHECK_EQ(title.line, 36.0f);
        AURORE_CHECK_EQ(title.weight, 600);
        AURORE_CHECK_EQ(aurore::Application::getTypeRole("body").size, 14.0f);

        // The roles set the text metrics the profile does not write
        AURORE_CHECK_EQ(aurore::getStyle()["aurore/label/default_font_size"], 14.0f);
        AURORE_CHECK_EQ(aurore::getStyle()["aurore/button/text_size"], 14.0f);
        AURORE_CHECK_EQ(aurore::getStyle()["aurore/applet_frame/header_title_font_size"], 28.0f);

        aurore::Label label;
        label.setTypeRole("title");
        AURORE_CHECK_EQ(label.getFontSize(), 28.0f);
        AURORE_CHECK_EQ(label.getFontWeight(), 600);
        AURORE_CHECK(near(label.getLineHeight() * 100, 36.0f / 28.0f * 100));
        AURORE_CHECK_EQ(label.getTypeRole(), std::string("title"));
        label.setTypeRole("ghost"); // not a role: nothing changes
        AURORE_CHECK_EQ(label.getFontSize(), 28.0f);
    }
    {
        ForcedProfile ios("ios");
        AURORE_CHECK_EQ(aurore::Application::getTypeRole("body").size, 17.0f);
        AURORE_CHECK_EQ(aurore::getStyle()["aurore/label/default_font_size"], 17.0f);
        AURORE_CHECK_EQ(aurore::Application::getTypeRole("title_large").weight, 700);
    }
    {
        // The console's profile writes no [type]: the roles are the console's scale
        ForcedProfile console("switch");
        AURORE_CHECK_EQ(aurore::Application::getTypeRole("body").size, 20.0f);
        AURORE_CHECK_EQ(aurore::getStyle()["aurore/label/default_font_size"], 20.0f);
    }
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
