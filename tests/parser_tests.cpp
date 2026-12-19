// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// XML layouts from outside: a string read to its size, nesting bounded,
// numbers and durations in range, a custom resource in error falling back
// to the built-in one. Cadran's safe_text and Markdown are tested without a
// window, in tests/host/markdown_tests.cpp.

#include <aurore.hpp>
#include <aurore/core/hot_reload.hpp>
#include <aurore/test/harness.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>

using aurore::test::Harness;

namespace
{

void writeFile(const std::filesystem::path& path, const std::string& text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

// The message of the error creating the view from `xml` throws ("" when
// none)
std::string xmlError(const std::string& xml)
{
    try
    {
        delete aurore::View::createFromXMLString(xml);
        return "";
    }
    catch (const std::exception& e)
    {
        return std::string(typeid(e).name()) + ": " + e.what();
    }
}

} // namespace

AURORE_TEST(xml_string_view_is_read_to_its_size)
{
    Harness harness;
    // The view ends before the text after it, which is no XML: read past
    // its size (as a C string), it made the parse fail
    std::string buffer = "<aurore:Box id=\"sized\" width=\"40\"/><<<not xml";
    std::string_view xml(buffer.data(), buffer.find("<<<"));
    aurore::View* view = aurore::View::createFromXMLString(xml);
    AURORE_CHECK(view != nullptr && view->getId() == "sized");
    delete view;

    struct Inflated : aurore::Box
    {
        using aurore::Box::inflateFromXMLString;
    };
    Inflated* box     = new Inflated();
    std::string inner = "<aurore:Box id=\"inflated\"><aurore:Rectangle/></aurore:Box>&&&";
    box->inflateFromXMLString(std::string_view(inner.data(), inner.size() - 3));
    AURORE_CHECK_EQ(box->getChildren().size(), (size_t)1);
    delete box;
}

AURORE_TEST(xml_nesting_is_bounded)
{
    Harness harness;
    // Deep but reasonable: read
    std::string deep;
    for (int i = 0; i < 40; i++)
        deep += "<aurore:Box>";
    for (int i = 0; i < 40; i++)
        deep += "</aurore:Box>";
    AURORE_CHECK_EQ(xmlError(deep), std::string());

    // Past the bound: an error, not a stack overflow
    std::string deeper;
    for (int i = 0; i < 100; i++)
        deeper += "<aurore:Box>";
    for (int i = 0; i < 100; i++)
        deeper += "</aurore:Box>";
    AURORE_CHECK(xmlError(deeper).find("nested more than") != std::string::npos);
}

AURORE_TEST(xml_file_including_itself_is_an_error)
{
    namespace fs  = std::filesystem;
    fs::path root = fs::temp_directory_path() / ("aurore-xml-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    // Hot reload reads @res/ from this folder: its cell.xml includes itself
    writeFile(root / "xml/cells/cell.xml", "<aurore:Box><aurore:View xml=\"@res/xml/cells/cell.xml\"/></aurore:Box>");

    Harness harness;
    aurore::HotReload::setEnabled(true, root.string() + "/");
    std::string error;
    try
    {
        delete aurore::View::createFromXMLResource("cells/cell.xml");
    }
    catch (const std::exception& e)
    {
        error = e.what();
    }
    aurore::HotReload::setEnabled(false);
    // An error hot reload logs (the screen stays as it was), not a stack
    // overflow
    AURORE_CHECK(error.find("nested more than") != std::string::npos);
    fs::remove_all(root);
}

AURORE_TEST(xml_custom_resource_in_error_falls_back_to_the_built_in_one)
{
    namespace fs  = std::filesystem;
    fs::path root = fs::temp_directory_path() / ("aurore-custom-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    writeFile(root / "xml/views/binding.xml", "<aurore:Box><aurore:Unknown/></aurore:Box>");

    Harness harness;
    std::string before                  = aurore::View::CUSTOM_RESOURCES_PATH;
    aurore::View::CUSTOM_RESOURCES_PATH = root.string() + "/";
    aurore::View* view                  = nullptr;
    try
    {
        view = aurore::View::createFromXMLResource("views/binding.xml");
    }
    catch (const std::exception& e)
    {
        aurore::Logger::error("{}", e.what());
    }
    aurore::View* invalid = nullptr;
    try
    {
        writeFile(root / "xml/views/binding.xml", "<aurore:Box><unclosed></aurore:Box>");
        aurore::View::forgetXMLCache((root / "xml/views/binding.xml").string());
        invalid = aurore::View::createFromXMLResource("views/binding.xml");
    }
    catch (const std::exception& e)
    {
        aurore::Logger::error("{}", e.what());
    }
    aurore::View::CUSTOM_RESOURCES_PATH = before;

    // The built-in ones: a button, two labels and a swatch each
    for (aurore::View* built : { view, invalid })
    {
        aurore::Box* box = dynamic_cast<aurore::Box*>(built);
        AURORE_CHECK(box != nullptr);
        if (box)
            AURORE_CHECK_EQ(box->getChildren().size(), (size_t)4);
        delete built;
    }
    fs::remove_all(root);
}

AURORE_TEST(xml_numbers_out_of_range_are_refused)
{
    Harness harness;
    AURORE_CHECK_EQ(xmlError("<aurore:Box width=\"40\" height=\"25%\" marginTop=\"2.5px\"/>"), std::string());
    // Not a number, infinite, past a float: an error on the attribute (not
    // NaN in the layout, nor an out_of_range thrown from std::stof)
    for (const char* value : { "nan", "inf", "-inf", "1e99", "nanpx", "1e99px", "nan%", "1e99%" })
    {
        std::string error = xmlError(std::string("<aurore:Box width=\"") + value + "\"/>");
        AURORE_CHECK(!error.empty());
        AURORE_CHECK(error.find("out_of_range") == std::string::npos);
        AURORE_CHECK(error.find(value) != std::string::npos);
    }
}

AURORE_TEST(xml_durations_out_of_range_are_refused)
{
    Harness harness;
    aurore::Box box;
    AURORE_CHECK(box.setTransition("backgroundColor 250ms"));
    AURORE_CHECK(box.setTransition("backgroundColor 2s cubicOut"));
    AURORE_CHECK(box.setTransition("backgroundColor 60s"));
    for (const char* spec : { "backgroundColor 1e30s", "backgroundColor 3e9ms", "backgroundColor nans", "backgroundColor infms", "backgroundColor -1s", "backgroundColor 61s" })
        AURORE_CHECK(!box.setTransition(spec));
}

AURORE_TEST(xml_common_attributes_are_shared_and_a_class_attribute_wins)
{
    Harness harness;
    // The common attributes apply to a view built from XML
    aurore::View* view = aurore::View::createFromXMLString("<aurore:Box id=\"shared\" width=\"120\" alpha=\"0.5\" visibility=\"gone\"/>");
    AURORE_CHECK(view != nullptr && view->getId() == "shared");
    AURORE_CHECK_EQ(view->getWidth(), 120.0f);
    AURORE_CHECK_EQ(view->getAlpha(), 0.5f);
    delete view;

    // A class's own handler for a name wins over the common one, for its views only
    struct Own : aurore::Box
    {
        float seen = -1;
        Own()
        {
            this->registerFloatXMLAttribute("width", [this](float value)
                { this->seen = value; });
        }
        using aurore::View::applyXMLAttribute;
    };
    Own own;
    AURORE_CHECK(own.applyXMLAttribute("width", "77"));
    AURORE_CHECK_EQ(own.seen, 77.0f);
    AURORE_CHECK(own.applyXMLAttribute("height", "33"));
    AURORE_CHECK_EQ(own.getHeight(), 33.0f);
    aurore::Box plain;
    AURORE_CHECK(plain.applyXMLAttribute("width", "55"));
    AURORE_CHECK_EQ(plain.getWidth(), 55.0f);

    // An unknown name stays an error, with the closest common one named
    AURORE_CHECK(xmlError("<aurore:Box widh=\"10\"/>").find("width") != std::string::npos);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
