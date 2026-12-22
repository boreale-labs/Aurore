// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The icons of a system icon theme as they are drawn: a Breeze written in a
// temporary folder, whose shapes sit on whole pixels, read back pixel by pixel.

#include <aurore.hpp>
#include <aurore/core/icon_provider.hpp>
#include <aurore/core/icon_theme.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>
#include <aurore/views/theme_icon.hpp>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef AURORE_ICON_THEMES

using aurore::test::Harness;

namespace
{

void write(const std::string& path, const std::string& text)
{
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream(path) << text;
}

std::string svg(const std::string& body)
{
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 16 16\">" + body + "</svg>";
}

// The theme, read once by the process: written before the first icon
void writeTheme()
{
    static struct Folder
    {
        std::string path;
        ~Folder()
        {
            if (!path.empty())
                std::filesystem::remove_all(path);
        }
    } folder;
    if (!folder.path.empty())
        return;
    char name[]      = "/tmp/aurore_theme_XXXXXX";
    std::string root = folder.path = mkdtemp(name);
    setenv("XDG_DATA_HOME", root.c_str(), 1);
    std::string breeze = root + "/icons/breeze/";
    write(breeze + "index.theme", "[Icon Theme]\nDirectories=actions/16\n[actions/16]\nSize=16\nType=Fixed\n");
    // A frame of 2 pixels: its hole is only known by its direction (non-zero rule)
    write(breeze + "actions/16/folder.svg", svg("<path style=\"fill:currentColor\" class=\"ColorScheme-Text\" d=\"M2 2v12h12V2zm2 2h8v8H4z\"/>"));
    // The same turned once: two contours of one direction, no hole for the
    // non-zero rule, one for even-odd
    write(breeze + "actions/16/lock.svg", svg("<path fill=\"currentColor\" d=\"M2 2v12h12V2zm2 2v8h8V4z\"/>"));
    write(breeze + "actions/16/document-save.svg", svg("<path fill=\"currentColor\" fill-rule=\"evenodd\" d=\"M2 2v12h12V2zm2 2v8h8V4z\"/>"));
    // Red, and a bar whose edges fall on half pixels
    write(breeze + "actions/16/edit-delete.svg", svg("<path fill=\"currentColor\" class=\"ColorScheme-NegativeText\" d=\"M2 2h12v12H2z\"/>"));
    write(breeze + "actions/16/list-remove.svg", svg("<path fill=\"currentColor\" d=\"M2 7.5h12v1H2z\"/>"));
    // Two dots on top of each other, for the turned "more"
    write(breeze + "actions/16/overflow-menu.svg", svg("<path fill=\"currentColor\" d=\"M7 2h2v2H7zM7 12h2v2H7z\"/>"));
}

// How much of the text's colour covers a pixel of the icon, 0 to 255
struct Shot
{
    aurore::test::Image image;
    int x, y;
    const unsigned char* at(int column, int row) const { return image.at(x + column, y + row); }
    int ink(int column, int row) const { return at(column, row)[1]; }
};

// The icon alone, white on black, at 16 units of one pixel, off the pixel grid by a fraction
Shot draw(Harness& h, const std::string& name)
{
    aurore::icon_provider::setActive("breeze", aurore::FONT_MATERIAL_ICONS);
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setBackgroundColor(nvgRGB(0, 0, 0));
    box->setPadding(40.3f);
    aurore::Label* icon = aurore::makeIconLabel(name, 16);
    aurore::icon_provider::setActive("material", aurore::FONT_MATERIAL_ICONS);
    icon->setDimensions(16, 16);
    icon->setTextColor(nvgRGB(255, 255, 255));
    box->addView(icon);
    h.push(new aurore::Activity(box));
    h.settle();
    return { h.screenshot(), (int)std::lround(icon->getX()), (int)std::lround(icon->getY()) };
}

} // namespace

AURORE_TEST(theme_icon_keeps_the_holes_of_its_fill_rule)
{
    writeTheme();
    Harness h;
    Shot frame = draw(h, "folder");
    AURORE_CHECK_EQ(frame.ink(1, 8), 0);
    AURORE_CHECK_EQ(frame.ink(2, 8), 255);
    AURORE_CHECK_EQ(frame.ink(3, 8), 255);
    AURORE_CHECK_EQ(frame.ink(4, 8), 0); // the hole
    AURORE_CHECK_EQ(frame.ink(8, 8), 0);
    AURORE_CHECK_EQ(frame.ink(13, 13), 255);
    AURORE_CHECK_EQ(frame.ink(14, 13), 0);

    AURORE_CHECK_EQ(draw(h, "lock").ink(8, 8), 255);
    AURORE_CHECK_EQ(draw(h, "save").ink(8, 8), 0);
}

AURORE_TEST(theme_icon_takes_the_colour_of_its_class)
{
    writeTheme();
    Harness h;
    Shot red = draw(h, "delete");
    // Breeze's NegativeText, #da4453, whatever the text's colour
    AURORE_CHECK_EQ((int)red.at(8, 8)[0], 0xDA);
    AURORE_CHECK_EQ((int)red.at(8, 8)[1], 0x44);
    AURORE_CHECK_EQ((int)red.at(8, 8)[2], 0x53);
}

AURORE_TEST(theme_icon_covers_a_pixel_by_its_area)
{
    writeTheme();
    Harness h;
    // A line of one pixel across two rows: half of each, nothing beside
    Shot bar = draw(h, "remove");
    AURORE_CHECK_EQ(bar.ink(8, 6), 0);
    AURORE_CHECK(std::abs(bar.ink(8, 7) - 128) <= 2);
    AURORE_CHECK(std::abs(bar.ink(8, 8) - 128) <= 2);
    AURORE_CHECK_EQ(bar.ink(8, 9), 0);
}

AURORE_TEST(theme_icon_is_turned_when_its_name_says_so)
{
    writeTheme();
    Harness h;
    Shot vertical = draw(h, "more_vert"), horizontal = draw(h, "more_horiz");
    AURORE_CHECK_EQ(vertical.ink(8, 2), 255);
    AURORE_CHECK_EQ(vertical.ink(2, 8), 0);
    AURORE_CHECK_EQ(horizontal.ink(8, 2), 0);
    AURORE_CHECK_EQ(horizontal.ink(2, 8), 255);
    AURORE_CHECK_EQ(horizontal.ink(13, 7), 255);
}

#endif

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
