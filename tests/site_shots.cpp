// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// aurore-site-shots: the website's pictures that the demo does not have
// (site/README.md, "The pictures"), drawn offscreen by the test harness.
//
//   aurore-site-shots --texts site/i18n/<language>.json --lang <language> -o folder
//                     [--theme dark|light] [--profile <id>] hello|settings
//
// `hello` is the screen the home page gives the code of (HELLO_XML and
// HELLO_CPP in tools/site/build_site.py, read here from the file --screen
// names, so that the picture is that code's): hello.png, then hello-said.png,
// once its button is pressed. `settings` is one screen, the same XML on every
// profile: settings.png. Their words are the page's, in its language.

#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <aurore/extern/nlohmann/json.hpp>

using aurore::test::Harness;

namespace
{

nlohmann::json texts;

std::string text(const char* key)
{
    return texts.at(key).get<std::string>();
}

std::string readFile(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

void replace(std::string& in, const std::string& from, const std::string& to)
{
    for (size_t at = in.find(from); at != std::string::npos; at = in.find(from, at + to.size()))
        in.replace(at, from.size(), to);
}

class HelloActivity : public aurore::Activity
{
  public:
    explicit HelloActivity(std::string xml)
        : xml(std::move(xml))
    {
    }

    aurore::View* createContentView() override { return aurore::View::createFromXMLString(this->xml); }

    void onContentAvailable() override
    {
        this->button->registerClickAction([](aurore::View*)
            {
            aurore::Application::notify(text("shot_hello_said"));
            return true; });
    }

  private:
    std::string xml;
    AURORE_BIND(aurore::Button, button, "hello_button");
};

// One screen of an app's settings: a side list, two groups of lines, a button.
// Nothing in it names a profile. On a phone (`narrow`), the page alone, as an
// app opens it from its list.
std::string settingsXml(bool narrow)
{
    const std::string side = narrow ? "16" : "32";
    const std::string page = "<aurore:Box width=\"auto\" height=\"auto\" grow=\"1\" axis=\"column\" alignItems=\"stretch\" paddingTop=\"16\" paddingLeft=\"" + side + "\" paddingRight=\"" + side + "\" backgroundColor=\"@theme/aurore/background\">"
                                                                                                                                                                                                    "<aurore:Header width=\"auto\" height=\"auto\" title=\""
        + text("shot_display") + "\"/>"
                                 "<aurore:BooleanCell id=\"night\"/>"
                                 "<aurore:SliderCell id=\"brightness\"/>"
                                 "<aurore:SelectorCell id=\"theme\"/>"
                                 "<aurore:Header width=\"auto\" height=\"auto\" marginTop=\"12\" title=\""
        + text("shot_sound") + "\"/>"
                               "<aurore:BooleanCell id=\"vibration\"/>"
                               "<aurore:DetailCell id=\"output\" title=\""
        + text("shot_output") + "\"/>"
                                "<aurore:Box axis=\"row\" justifyContent=\"flexEnd\" paddingTop=\"20\"><aurore:Button id=\"done\" style=\"primary\" width=\"160\" text=\""
        + text("shot_done") + "\"/></aurore:Box>"
                              "</aurore:Box>";
    if (narrow)
        return page;

    static const char* const tabs[][2] = { { "shot_display", "settings" }, { "shot_library", "star" }, { "shot_account", "person" }, { "shot_search", "search" } };
    std::string xml                    = "<aurore:TabFrame id=\"tabs\" width=\"auto\" height=\"auto\" grow=\"1\" backgroundColor=\"@theme/aurore/background\">";
    for (const auto& [label, icon] : tabs)
        xml += "<aurore:Tab label=\"" + text(label) + "\" icon=\"" + icon + "\">" + page + "</aurore:Tab>";
    return xml + "</aurore:TabFrame>";
}

void fillSettings(Harness& h)
{
    if (auto* c = dynamic_cast<aurore::BooleanCell*>(h.find("night")))
        c->init(text("shot_night"), true, [](bool) {});
    if (auto* c = dynamic_cast<aurore::SliderCell*>(h.find("brightness")))
        c->init(text("shot_brightness"), 0.7f, [](float) {});
    if (auto* c = dynamic_cast<aurore::SelectorCell*>(h.find("theme")))
        c->init(text("shot_theme"), { text("shot_automatic") }, 0, [](int) {});
    if (auto* c = dynamic_cast<aurore::BooleanCell*>(h.find("vibration")))
        c->init(text("shot_vibration"), false, [](bool) {});
    if (auto* c = dynamic_cast<aurore::DetailCell*>(h.find("output")))
        c->setDetailText(text("shot_speakers"));
}

int usage(const char* program)
{
    std::fprintf(stderr, "usage: %s --texts <catalog.json> --lang <code> [--theme dark|light] [--profile <id>] [--size WxH] [--scale N] [--screen hello.xml] [-o folder] hello|settings\n", program);
    return 2;
}

} // namespace

int main(int argc, char** argv)
{
    std::string catalog, lang = "en-US", theme = "dark", profile = "boreale", output = ".", screen, scene;
    int width = 1280, height = 720;
    double scale = 1;
    for (int i = 1; i < argc; i++)
    {
        std::string arg = argv[i];
        auto next       = [&]()
        { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (arg == "--texts")
            catalog = next();
        else if (arg == "--lang")
            lang = next();
        else if (arg == "--theme")
            theme = next();
        else if (arg == "--profile")
            profile = next();
        else if (arg == "--screen")
            screen = next();
        else if (arg == "--scale")
            scale = std::atof(next().c_str());
        else if (arg == "--size")
        {
            if (std::sscanf(next().c_str(), "%dx%d", &width, &height) != 2 || width < 200 || height < 200)
                return usage(argv[0]);
        }
        else if (arg == "-o")
            output = next();
        else if (arg[0] == '-' || !scene.empty())
            return usage(argv[0]);
        else
            scene = arg;
    }
    if (catalog.empty() || (scene != "hello" && scene != "settings") || (scene == "hello" && screen.empty()) || scale <= 0)
        return usage(argv[0]);
    texts = nlohmann::json::parse(readFile(catalog));
    std::filesystem::create_directories(output);
    aurore::Logger::setLogLevel(aurore::LogLevel::LOG_ERROR);

    // --size is the window in the app's own units, --scale its pixels for one
    const std::string design = std::to_string(width) + "x" + std::to_string(height);
#ifdef _WIN32
    _putenv_s("AURORE_DESIGN_SIZE", design.c_str());
    _putenv_s("AURORE_PROFILE", profile.c_str());
#else
    setenv("AURORE_DESIGN_SIZE", design.c_str(), 1);
    setenv("AURORE_PROFILE", profile.c_str(), 1);
#endif
    static ui::Prefs prefs;
    prefs.theme    = theme;
    prefs.language = lang;
    ui::use_prefs(prefs);

    aurore::test::Options options;
    options.width       = (int)(width * scale);
    options.height      = (int)(height * scale);
    options.locale      = lang;
    options.theme       = theme == "light" ? aurore::ThemeVariant::LIGHT : aurore::ThemeVariant::DARK;
    options.systemFonts = true; // Chinese, Japanese and Korean, and the desktops' own
    Harness h(options);
    // Each desktop's own default accent, not this machine's
    aurore::SystemAppearance appearance;
    appearance.accent = profile == "windows" ? 0x005fb8 : profile == "gnome" ? 0x3584e4
        : profile == "kde"                                                   ? 0x3daee9
                                                                             : 0x6750a4;
    if (profile != "boreale")
        h.platform()->setSystemAppearance(appearance);
    aurore::Application::refreshProfile();
    if (aurore::Application::getProfileId() != profile)
    {
        std::fprintf(stderr, "%s: no such profile\n", profile.c_str());
        return 1;
    }

    if (scene == "hello")
    {
        std::string xml = readFile(screen);
        replace(xml, "{welcome}", text("shot_hello_welcome"));
        replace(xml, "{say}", text("shot_hello_say"));
        h.push(new HelloActivity(xml));
    }
    else
    {
        // No header over this screen: Cadran's list starts at the window's top
        if (profile == "boreale")
            aurore::getStyle().addMetric("aurore/sidebar/padding_top", 16);
        h.push(new aurore::Activity(aurore::View::createFromXMLString(settingsXml(width < 600))));
        h.settle();
        fillSettings(h);
    }
    h.settle();
    if (!h.screenshot().savePng(output + "/" + scene + ".png"))
        return 1;
    if (scene == "hello")
    {
        // Not tap(), which settles: the toast would be gone
        h.press(aurore::BUTTON_A);
        h.step(2);
        h.release(aurore::BUTTON_A);
        h.advance(700);
        if (!h.screenshot().savePng(output + "/hello-said.png"))
            return 1;
    }
    for (const std::string& cut : h.cutTexts())
        std::printf("%s %s %s: cut: %s\n", scene.c_str(), profile.c_str(), lang.c_str(), cut.c_str());
    std::fflush(stdout);
    std::_Exit(0);
}
