// SPDX-FileCopyrightText: 2021 natinusala
// SPDX-FileCopyrightText: 2023 xfangfang
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/unistd_compat.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <aurore/core/application.hpp>
#include <aurore/core/assets.hpp>
#include <aurore/core/font_provider.hpp>
#include <aurore/core/icon_provider.hpp>
#include <aurore/core/icon_theme.hpp>
#include <aurore/platforms/desktop/desktop_font.hpp>
#if defined(__linux__) && !defined(ANDROID) && defined(AURORE_USE_FREETYPE)
#include <aurore/platforms/desktop/desktop_platform.hpp>
#endif

#if defined(__linux__) && !defined(ANDROID)
#include <dlfcn.h>
#endif
#ifdef __APPLE__
#include <CoreText/CoreText.h>
#endif

// Inter and PromptFont's buttons, made by tools/gen/make_fonts.py
#define INTER_FONT_PATH AURORE_ASSET("font/aurore_text.ttf")
#define INTER_ICON_PATH AURORE_ASSET("font/aurore_buttons.ttf")
// An app's own font for Chinese, Japanese and Korean (.ttc, .ttf or .otf)
#define APP_CJK_FONT_PATH AURORE_ASSET("font/cjk")

namespace aurore
{

namespace
{

    const std::vector<std::string> fontExts = {
        ".ttc",
        ".ttf",
        ".otf",
    };

    struct CjkLanguage
    {
        const char* language;
        const char* fontName;
        uint32_t sample; // a character only a font of this language is sure to have
    };

    const std::vector<CjkLanguage>& cjkLanguages()
    {
        static const std::vector<CjkLanguage> languages = {
            { "ja", FONT_JAPANESE, 0x3042 }, // あ
            { "zh-Hans", FONT_CHINESE_SIMPLIFIED, 0x7B80 }, // 简
            { "zh-Hant", FONT_CHINESE_TRADITIONAL, 0x7E41 }, // 繁
            { "ko", FONT_KOREAN_REGULAR, 0xD55C }, // 한
        };
        return languages;
    }

    // The language of a locale among cjkLanguages(), or an empty string
    std::string cjkLanguageOf(const std::string& locale)
    {
        auto starts = [&](const char* prefix)
        { return locale.starts_with(prefix); };
        if (starts("ja"))
            return "ja";
        if (starts("ko"))
            return "ko";
        if (starts("zh-Hant") || starts("zh-TW") || starts("zh-HK") || starts("zh_TW") || starts("zh_HK"))
            return "zh-Hant";
        if (starts("zh"))
            return "zh-Hans";
        return "";
    }

    uint32_t be32(const unsigned char* p)
    {
        return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    }

    uint16_t be16(const unsigned char* p)
    {
        return (uint16_t)(p[0] << 8 | p[1]);
    }

    bool readAt(FILE* file, long offset, void* buffer, size_t size)
    {
        return fseek(file, offset, SEEK_SET) == 0 && fread(buffer, 1, size, file) == size;
    }

    // The PostScript name of the font whose table directory is at `offset`
    std::string postScriptName(FILE* file, uint32_t offset)
    {
        unsigned char header[12];
        if (!readAt(file, offset, header, sizeof(header)))
            return "";
        uint16_t tables = be16(header + 4);
        for (uint16_t i = 0; i < tables; i++)
        {
            unsigned char record[16];
            if (!readAt(file, offset + 12 + 16 * i, record, sizeof(record)))
                return "";
            if (memcmp(record, "name", 4) != 0)
                continue;
            uint32_t length = be32(record + 12);
            if (length < 6 || length > (1 << 20))
                return "";
            std::vector<unsigned char> name(length);
            if (!readAt(file, be32(record + 8), name.data(), length))
                return "";
            uint16_t count = be16(&name[2]), strings = be16(&name[4]);
            for (uint16_t j = 0; j < count && 6u + 12u * (j + 1u) <= length; j++)
            {
                const unsigned char* entry = &name[6 + 12 * j];
                uint16_t platform = be16(entry), id = be16(entry + 6), size = be16(entry + 8), at = be16(entry + 10);
                if (id != 6 || (size_t)strings + at + size > length)
                    continue;
                const unsigned char* text = &name[strings + at];
                std::string result;
                if (platform == 1)
                    result.assign((const char*)text, size);
                else // UTF-16BE, ASCII in a PostScript name
                    for (uint16_t k = 1; k < size; k += 2)
                        result += (char)text[k];
                return result;
            }
            return "";
        }
        return "";
    }

    // The face of a font file whose PostScript name is `name`, or -1
    [[maybe_unused]] int faceIndex(const std::string& path, const std::string& name)
    {
        FILE* file = fopen(path.c_str(), "rb");
        if (!file)
            return -1;
        int found = -1;
        unsigned char header[12];
        if (readAt(file, 0, header, sizeof(header)))
        {
            if (memcmp(header, "ttcf", 4) == 0)
            {
                uint32_t faces = be32(header + 8);
                for (uint32_t i = 0; i < faces && i < 64 && found < 0; i++)
                {
                    unsigned char offset[4];
                    if (readAt(file, 12 + 4 * i, offset, sizeof(offset)) && postScriptName(file, be32(offset)) == name)
                        found = (int)i;
                }
            }
            else if (postScriptName(file, 0) == name)
            {
                found = 0;
            }
        }
        fclose(file);
        return found;
    }

    // A file to look for: its face named `face`, or the first when empty
    struct Candidate
    {
        std::string path;
        std::string face;
    };

    [[maybe_unused]] bool findCandidate(const std::vector<Candidate>& candidates, DesktopFontLoader::FontFile* out)
    {
        for (auto& candidate : candidates)
        {
            if (access(candidate.path.c_str(), F_OK) == -1)
                continue;
            int index = candidate.face.empty() ? 0 : faceIndex(candidate.path, candidate.face);
            if (index < 0)
                continue;
            out->path  = candidate.path;
            out->index = index;
            return true;
        }
        return false;
    }

#if defined(__linux__) && !defined(ANDROID)
    // fontconfig, opened when there: a program that runs without it
    // fontconfig's FC_WEIGHT of an OpenType weight (100 to 900)
    int fontconfigWeight(int weight)
    {
        switch (weight)
        {
            case 100:
                return 0; // thin
            case 200:
                return 40; // extra light
            case 300:
                return 50; // light
            case 500:
                return 100; // medium
            case 600:
                return 180; // semi bold
            case 700:
                return 200; // bold
            case 800:
                return 205; // extra bold
            case 900:
                return 210; // black
            default:
                return 80; // regular
        }
    }

    bool fontconfigMatch(const std::string& language, uint32_t sample, DesktopFontLoader::FontFile* out, int weight = 400)
    {
        static void* library = dlopen("libfontconfig.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (!library)
            return false;

        using InitLoadConfigAndFonts = void* (*)();
        using NameParse              = void* (*)(const unsigned char*);
        using ConfigSubstitute       = int (*)(void*, void*, int);
        using DefaultSubstitute      = void (*)(void*);
        using FontMatch              = void* (*)(void*, void*, int*);
        using PatternGetString       = int (*)(void*, const char*, int, unsigned char**);
        using PatternGetInteger      = int (*)(void*, const char*, int, int*);
        using PatternGetCharSet      = int (*)(void*, const char*, int, void**);
        using CharSetHasChar         = int (*)(void*, uint32_t);
        using PatternDestroy         = void (*)(void*);

        auto init       = (InitLoadConfigAndFonts)dlsym(library, "FcInitLoadConfigAndFonts");
        auto parse      = (NameParse)dlsym(library, "FcNameParse");
        auto substitute = (ConfigSubstitute)dlsym(library, "FcConfigSubstitute");
        auto defaults   = (DefaultSubstitute)dlsym(library, "FcDefaultSubstitute");
        auto match      = (FontMatch)dlsym(library, "FcFontMatch");
        auto getString  = (PatternGetString)dlsym(library, "FcPatternGetString");
        auto getInteger = (PatternGetInteger)dlsym(library, "FcPatternGetInteger");
        auto getCharSet = (PatternGetCharSet)dlsym(library, "FcPatternGetCharSet");
        auto hasChar    = (CharSetHasChar)dlsym(library, "FcCharSetHasChar");
        auto destroy    = (PatternDestroy)dlsym(library, "FcPatternDestroy");
        if (!init || !parse || !substitute || !defaults || !match || !getString || !getInteger || !getCharSet
            || !hasChar || !destroy)
            return false;

        static void* config = init();
        if (!config)
            return false;

        // fontconfig's names of the languages
        std::string query = "sans-serif";
        if (!language.empty()) // none: the user's sans-serif, whatever its languages
            query += std::string(":lang=") + (language == "zh-Hans" ? "zh-cn" : language == "zh-Hant" ? "zh-tw"
                                                                                                      : language);
        if (weight != 400)
            query += ":weight=" + std::to_string(fontconfigWeight(weight));
        void* pattern = parse((const unsigned char*)query.c_str());
        if (!pattern)
            return false;
        substitute(config, pattern, 0); // FcMatchPattern
        defaults(pattern);
        int result = 0;
        void* font = match(config, pattern, &result);
        bool found = false;
        destroy(pattern);
        if (!font)
            return false;

        // The best match may not have the language at all (no such font
        // installed): only one with its characters is taken
        unsigned char* file = nullptr;
        void* charset       = nullptr;
        int index           = 0;
        if (getString(font, "file", 0, &file) == 0 && getCharSet(font, "charset", 0, &charset) == 0
            && hasChar(charset, sample))
        {
            getInteger(font, "index", 0, &index);
            out->path  = (const char*)file;
            out->index = index;
            found      = true;
        }
        destroy(font);
        return found;
    }
#endif

#ifdef __APPLE__
    bool coreTextFont(const char* name, DesktopFontLoader::FontFile* out)
    {
        CFStringRef wanted = CFStringCreateWithCString(nullptr, name, kCFStringEncodingUTF8);
        if (!wanted)
            return false;
        CTFontRef font = CTFontCreateWithName(wanted, 12.0, nullptr);
        CFRelease(wanted);
        if (!font)
            return false;

        // CoreText gives another font when it has not this one
        bool found        = false;
        char buffer[4096] = {};
        CFStringRef given = CTFontCopyPostScriptName(font);
        if (given && CFStringGetCString(given, buffer, sizeof(buffer), kCFStringEncodingUTF8) && strcmp(buffer, name) == 0)
        {
            CFURLRef url = (CFURLRef)CTFontCopyAttribute(font, kCTFontURLAttribute);
            if (url)
            {
                if (CFURLGetFileSystemRepresentation(url, true, (UInt8*)buffer, sizeof(buffer)))
                {
                    out->path  = buffer;
                    out->index = std::max(0, faceIndex(out->path, name));
                    found      = true;
                }
                CFRelease(url);
            }
        }
        if (given)
            CFRelease(given);
        CFRelease(font);
        return found;
    }
#endif

#ifdef __APPLE__
    // The system's interface font (SF), the file CoreText gives for it
    bool coreTextSystemFont(DesktopFontLoader::FontFile* out)
    {
        CTFontRef font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 12.0, nullptr);
        if (!font)
            return false;
        bool found        = false;
        char buffer[4096] = {};
        CFURLRef url      = (CFURLRef)CTFontCopyAttribute(font, kCTFontURLAttribute);
        if (url)
        {
            if (CFURLGetFileSystemRepresentation(url, true, (UInt8*)buffer, sizeof(buffer)))
            {
                out->path  = buffer;
                out->index = 0;
                found      = true;
            }
            CFRelease(url);
        }
        CFRelease(font);
        return found;
    }
#endif

    // A file, or a resource built in ("@res/...")
    bool fontExists(const std::string& path)
    {
#ifdef USE_LIBROMFS
        if (path.starts_with("@res/"))
        {
            try
            {
                return romfs::get(path.substr(5)).valid();
            }
            catch (...)
            {
                return false;
            }
        }
#endif
        return access(path.c_str(), F_OK) != -1;
    }

    // A file read once for every name it is loaded as: fontstash keeps
    // pointing into it
    std::vector<unsigned char>* readFontFile(const std::string& path)
    {
        static std::map<std::string, std::unique_ptr<std::vector<unsigned char>>> files;
        auto& data = files[path];
        if (data)
            return data.get();

        FILE* file = fopen(path.c_str(), "rb");
        if (!file)
            return nullptr;
        auto content = std::make_unique<std::vector<unsigned char>>();
        unsigned char buffer[65536];
        size_t read;
        while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0)
            content->insert(content->end(), buffer, buffer + read);
        fclose(file);
        if (content->empty())
            return nullptr;
        data = std::move(content);
        return data.get();
    }

} // namespace

DesktopFontLoader::FontFile DesktopFontLoader::findSystemFont(const std::string& language, int weight)
{
    FontFile file;
    uint32_t sample = 0;
    for (auto& cjk : cjkLanguages())
        if (language == cjk.language)
            sample = cjk.sample;
    if (sample == 0)
        return file;

#if defined(__APPLE__)
    if (weight >= 600)
    {
        coreTextFont(language == "ja"   ? "HiraginoSans-W6"
                : language == "ko"      ? "AppleSDGothicNeo-Bold"
                : language == "zh-Hans" ? "PingFangSC-Semibold"
                                        : "PingFangTC-Semibold",
            &file);
        return file;
    }
    if (weight != 400)
        return file;
    // macOS and iOS
    const char* name = language == "ja" ? "HiraginoSans-W3"
        : language == "ko"              ? "AppleSDGothicNeo-Regular"
        : language == "zh-Hans"         ? "PingFangSC-Regular"
                                        : "PingFangTC-Regular";
    if (coreTextFont(name, &file))
        return file;
    std::vector<Candidate> candidates;
    if (language == "ko")
        candidates = { { "/System/Library/Fonts/AppleSDGothicNeo.ttc", "" } };
    else if (language == "ja")
        candidates = { { "/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc", "" } };
    else
        candidates = { { "/System/Library/Fonts/PingFang.ttc", name },
            { "/System/Library/Fonts/STHeiti Light.ttc", language == "zh-Hans" ? "STHeitiSC-Light" : "STHeitiTC-Light" } };
    findCandidate(candidates, &file);
#elif defined(_WIN32)
    std::string fonts = "C:\\Windows\\Fonts\\";
    if (char* windows = getenv("systemroot"))
        fonts = std::string { windows } + "\\Fonts\\";
    std::vector<Candidate> candidates;
    if (weight >= 600)
    {
        findCandidate({ { fonts + (language == "ja" ? "YuGothB.ttc" : language == "ko" ? "malgunbd.ttf"
                                  : language == "zh-Hans"                              ? "msyhbd.ttc"
                                                                                       : "msjhbd.ttc"),
                          "" } },
            &file);
        return file;
    }
    if (weight != 400)
        return file;
    if (language == "ja")
        candidates = { { fonts + "YuGothM.ttc", "" }, { fonts + "meiryo.ttc", "" }, { fonts + "msgothic.ttc", "" } };
    else if (language == "ko")
        candidates = { { fonts + "malgun.ttf", "" }, { fonts + "gulim.ttc", "" } };
    else if (language == "zh-Hans")
        candidates = { { fonts + "msyh.ttc", "" }, { fonts + "simsun.ttc", "" } };
    else
        candidates = { { fonts + "msjh.ttc", "" }, { fonts + "mingliu.ttc", "" } };
    findCandidate(candidates, &file);
#elif defined(ANDROID)
    if (weight != 400)
        return file; // Android ships the regular alone
    const std::string noto = language == "ja" ? "NotoSansCJKjp-Regular"
        : language == "ko"                    ? "NotoSansCJKkr-Regular"
        : language == "zh-Hans"               ? "NotoSansCJKsc-Regular"
                                              : "NotoSansCJKtc-Regular";
    findCandidate({ { "/system/fonts/NotoSansCJK-Regular.ttc", noto }, { "/system/fonts/NotoSansCJK-Regular.ttc", "" },
                      { "/system/fonts/DroidSansFallback.ttf", "" }, { "/system/fonts/DroidSansFallbackFull.ttf", "" } },
        &file);
#elif defined(__linux__)
    if (fontconfigMatch(language, sample, &file, weight))
        return file;
    if (weight != 400 && weight < 600)
        return file;
    // Without fontconfig: where distributions put Noto CJK
    const std::string style = weight == 400 ? "Regular" : "Bold";
    const std::string noto  = (language == "ja"               ? "NotoSansCJKjp-"
                                      : language == "ko"      ? "NotoSansCJKkr-"
                                      : language == "zh-Hans" ? "NotoSansCJKsc-"
                                                              : "NotoSansCJKtc-")
        + style;
    std::vector<Candidate> candidates;
    for (const char* folder : { "/usr/share/fonts/opentype/noto/", "/usr/share/fonts/noto-cjk/",
             "/usr/share/fonts/google-noto-sans-cjk-fonts/", "/usr/share/fonts/google-noto-cjk/",
             "/usr/share/fonts/OTF/" })
        candidates.push_back({ std::string(folder) + "NotoSansCJK-" + style + ".ttc", noto });
    findCandidate(candidates, &file);
#else
    (void)sample;
    (void)weight;
#endif
    return file;
}

DesktopFontLoader::FontFile DesktopFontLoader::findSystemTextFont(const std::string& provider, int weight)
{
    FontFile file;
#if defined(_WIN32)
    std::string fonts = "C:\\Windows\\Fonts\\";
    if (char* windows = getenv("systemroot"))
        fonts = std::string { windows } + "\\Fonts\\";
    // Segoe UI Variable is one file with a weight axis; Segoe UI has a file per weight
    if (provider == "segoe-ui-variable")
    {
        if (weight == 400)
            findCandidate({ { fonts + "SegUIVar.ttf", "" } }, &file);
    }
    else if (provider == "segoe-ui")
    {
        const char* name = weight == 300 ? "segoeuil.ttf" : weight == 600 ? "seguisb.ttf"
            : weight == 700                                               ? "segoeuib.ttf"
            : weight == 900                                               ? "seguibl.ttf"
            : weight == 400                                               ? "segoeui.ttf"
                                                                          : nullptr;
        if (name)
            findCandidate({ { fonts + name, "" } }, &file);
    }
#elif defined(__APPLE__)
    // SF is a variable font on the systems that have it: the weights are its axis
    if (provider == "system-ui" && weight == 400)
        coreTextSystemFont(&file);
#elif defined(ANDROID)
    if (provider == "roboto")
    {
        // Roboto of the system: a file per weight, or one variable file (its axis serves the weights)
        const char* style = weight == 300 ? "Light" : weight == 500 ? "Medium"
            : weight == 700                                         ? "Bold"
            : weight == 900                                         ? "Black"
            : weight == 400                                         ? "Regular"
                                                                    : nullptr;
        if (style && weight != 400)
            findCandidate({ { std::string("/system/fonts/Roboto-") + style + ".ttf", "" },
                              { std::string("/system/fonts/RobotoStatic-") + style + ".ttf", "" } },
                &file);
        else if (weight == 400)
            findCandidate({ { "/system/fonts/Roboto-Regular.ttf", "" }, { "/system/fonts/RobotoStatic-Regular.ttf", "" },
                              { "/system/fonts/Roboto[wdth,wght].ttf", "" } },
                &file);
    }
#elif defined(__linux__)
    if (provider == "sans-serif")
        fontconfigMatch("", 'A', &file, weight);
#endif
    (void)provider;
    (void)weight;
    return file;
}

DesktopFontLoader::FontFile DesktopFontLoader::findSystemIconFont(const std::string& provider)
{
    FontFile file;
#if defined(_WIN32)
    std::string fonts = "C:\\Windows\\Fonts\\";
    if (char* windows = getenv("systemroot"))
        fonts = std::string { windows } + "\\Fonts\\";
    std::string_view name = icon_provider::windowsFontFile(provider);
    if (!name.empty())
        findCandidate({ { fonts + std::string(name), "" } }, &file);
#else
    (void)provider;
#endif
    return file;
}

void DesktopFontLoader::loadProfileIconFont()
{
    icon_provider::setActive("material", FONT_MATERIAL_ICONS);
    if (!useSystemFonts)
        return;
    auto it = Application::getProfile().providers.find("icons");
    if (it == Application::getProfile().providers.end() || it->second.empty())
        return;

#if defined(_WIN32)
    const char* platform = "windows";
#elif defined(__APPLE__)
    const char* platform = "macos";
#elif defined(ANDROID)
    const char* platform = "android";
#elif defined(__linux__)
    const char* platform = "linux";
#else
    const char* platform = "other";
#endif
    std::vector<std::string> unknown;
    std::vector<std::string> wanted = icon_provider::expand(it->second, platform, &unknown);
    for (auto& id : unknown)
        aurore::Logger::warning("Profile {}: unknown icon provider \"{}\", skipped", Application::getProfileId(), id);

    for (auto& id : wanted)
    {
        if (id == "material")
            break; // the bundled font, loaded after
        if (icon_provider::isTheme(id))
        {
#ifdef AURORE_ICON_THEMES
            auto dirs = icon_theme::searchDirs();
            if (icon_theme::available(dirs, id))
            {
                // Drawn as SVG by makeIconLabel; the Material font stays for what the theme lacks
                icon_provider::setActive(id, FONT_MATERIAL_ICONS);
                aurore::Logger::info("Icons of profile {}: the {} theme, read from {} folder(s)", Application::getProfileId(), id, dirs.size());
                return;
            }
#endif
            aurore::Logger::debug("Icon provider {}: theme not installed", id);
            continue;
        }
        if (std::string_view bundled = icon_provider::bundledFontFile(id); !bundled.empty())
        {
            if (loadBundledFont(FONT_SYSTEM_ICONS, std::string(bundled)))
            {
                icon_provider::setActive(id, FONT_SYSTEM_ICONS);
                aurore::Logger::info("Icons of profile {}: {} (bundled)", Application::getProfileId(), id);
                return;
            }
            aurore::Logger::warning("Icon provider {}: could not load the bundled font {}", id, bundled);
            continue;
        }
        FontFile file = findSystemIconFont(id);
        if (file.path.empty())
        {
            aurore::Logger::debug("Icon provider {}: nothing on this system", id);
            continue;
        }
        if (!loadFontFile(FONT_SYSTEM_ICONS, file))
        {
            aurore::Logger::warning("Icon provider {}: could not load {}", id, file.path);
            continue;
        }
        icon_provider::setActive(id, FONT_SYSTEM_ICONS);
        aurore::Logger::info("Icons of profile {}: {} from {}", Application::getProfileId(), id, file.path);
        return;
    }
    aurore::Logger::info("Profile {}: no system icon font among {}, using Material Icons", Application::getProfileId(), it->second.size());
}

bool DesktopFontLoader::loadProfileTextFont(NVGcontext* vg)
{
    if (!useSystemFonts)
        return false;
    auto it = Application::getProfile().providers.find("font");
    if (it == Application::getProfile().providers.end() || it->second.empty())
        return false;

#if defined(_WIN32)
    const char* platform = "windows";
#elif defined(__APPLE__)
    const char* platform = "macos";
#elif defined(ANDROID)
    const char* platform = "android";
#elif defined(__linux__)
    const char* platform = "linux";
#else
    const char* platform = "other";
#endif
    std::vector<std::string> unknown;
    std::vector<std::string> wanted = font_provider::expand(it->second, platform, &unknown);
    for (auto& id : unknown)
        aurore::Logger::warning("Profile {}: unknown font provider \"{}\", skipped", Application::getProfileId(), id);

    for (auto& id : wanted)
    {
        if (id == "inter")
            break; // the bundled font, loaded after
        FontFile file = findSystemTextFont(id);
        if (file.path.empty())
        {
            aurore::Logger::debug("Font provider {}: nothing on this system", id);
            continue;
        }
        if (!loadFontFile(FONT_REGULAR, file))
        {
            aurore::Logger::warning("Font provider {}: could not load {}", id, file.path);
            continue;
        }
        aurore::Logger::info("Text font of profile {}: {} ({}) from {}", Application::getProfileId(), id, file.index, file.path);
        // Inter behind it, for what the system font has not
        if (loadFont("default", INTER_FONT_PATH))
            nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont("default"));
        loadTextWeights(id, file);
        return true;
    }
    aurore::Logger::info("Profile {}: no system text font among {}, using the internal one", Application::getProfileId(), it->second.size());
    return false;
}

// The other weights of the text font: a variable font's axis serves them by itself
// (Application::getFontForWeight); a system with a file per weight (Segoe UI,
// Roboto, fontconfig's bold and semi bold) gets them registered
void DesktopFontLoader::loadTextWeights(const std::string& provider, const FontFile& regular)
{
    if (font_provider::isVariableFile(regular.path))
    {
        aurore::Logger::info("{} is a variable font: the weights are its axis", regular.path);
        return;
    }
    int registered = 0;
    for (int weight : { 300, 500, 600, 700, 800, 900 })
    {
        FontFile file = findSystemTextFont(provider, weight);
        if (file.path.empty() || (file.path == regular.path && file.index == regular.index))
        {
            aurore::Logger::verbose("Font provider {}: no face of its own at weight {}", provider, weight);
            continue;
        }
        std::vector<unsigned char>* data = readFontFile(file.path);
        if (!data || !Application::loadFontWeight(FONT_REGULAR, weight, data->data(), data->size(), file.index))
        {
            aurore::Logger::warning("Font provider {}: could not read the face at weight {} ({})", provider, weight, file.path);
            continue;
        }
        aurore::Logger::debug("Font provider {}: weight {} is {} ({})", provider, weight, file.path, file.index);
        registered++;
    }
    aurore::Logger::info("Font provider {}: {} static weight(s) besides the regular one", provider, registered);
}

bool DesktopFontLoader::loadFont(const std::string& name, const std::string& path)
{
    return !path.empty() && fontExists(path) && Application::loadFontFromFile(name, path);
}

bool DesktopFontLoader::loadBundledFont(const std::string& name, const std::string& resource)
{
#ifdef USE_LIBROMFS
    try
    {
        auto& font = romfs::get(resource);
        if (font.valid())
            return Application::loadFontFromMemory(name, (void*)font.data(), font.size(), false);
    }
    catch (...)
    {
    }
    return false;
#else
    return loadFont(name, std::string(AURORE_ASSET("")) + resource);
#endif
}

bool DesktopFontLoader::loadFontFile(const std::string& name, const FontFile& file)
{
    std::vector<unsigned char>* data = readFontFile(file.path);
    return data && Application::loadFontFromMemory(name, data->data(), data->size(), false, file.index);
}

bool DesktopFontLoader::loadAppCjkFont(NVGcontext* vg)
{
    for (auto& ext : fontExts)
    {
        std::string path = std::string(APP_CJK_FONT_PATH) + ext;
        void* data       = nullptr;
        size_t size      = 0;
#ifdef USE_LIBROMFS
        if (path.starts_with("@res/"))
        {
            try
            {
                auto& font = romfs::get(path.substr(5));
                if (font.valid())
                {
                    data = (void*)font.data();
                    size = font.size();
                }
            }
            catch (...)
            {
            }
        }
        else
#endif
            if (access(path.c_str(), F_OK) != -1)
        {
            if (std::vector<unsigned char>* file = readFontFile(path))
            {
                data = file->data();
                size = file->size();
            }
        }
        if (!data)
            continue;

        // One font for the four languages, read once
        bool loaded = false;
        for (auto& cjk : cjkLanguages())
        {
            if (!Application::loadFontFromMemory(cjk.fontName, data, size, false))
                continue;
            if (!loaded)
                nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont(cjk.fontName));
            loaded = true;
        }
        if (loaded)
            aurore::Logger::info("Using the app's font for Chinese, Japanese and Korean: {}", path);
        return loaded;
    }
    return false;
}

void DesktopFontLoader::loadSystemCjkFonts(NVGcontext* vg)
{
    // The fallbacks are looked up in order: the locale's language first, so
    // that the characters the four share are drawn as it writes them
    std::vector<const CjkLanguage*> order;
    std::string first = cjkLanguageOf(Application::getLocale());
    for (auto& cjk : cjkLanguages())
        if (first == cjk.language)
            order.push_back(&cjk);
    for (auto& cjk : cjkLanguages())
        if (first != cjk.language)
            order.push_back(&cjk);

    std::vector<std::pair<std::string, int>> added;
    for (auto* cjk : order)
    {
        FontFile file = findSystemFont(cjk->language);
        if (file.path.empty())
        {
            aurore::Logger::info("No system font for {}", cjk->language);
            continue;
        }
        if (!loadFontFile(cjk->fontName, file))
        {
            aurore::Logger::warning("Could not load the {} font {}", cjk->language, file.path);
            continue;
        }
        aurore::Logger::info("Using {} font: {} ({})", cjk->language, file.path, file.index);
        this->systemCjk[Application::getFont(cjk->fontName)] = { cjk->language, cjk->fontName, file };
        // The same face for two languages: looked up once
        std::pair<std::string, int> face { file.path, file.index };
        if (std::ranges::contains(added, face))
            continue;
        added.push_back(face);
        nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont(cjk->fontName));
    }
}

// The text fonts drawn by the system's rasterizer, for a profile with
// `[providers] rasterizer = system`. The icons and the buttons keep nanovg's:
// no system hints or thickens those of its own.
void DesktopFontLoader::rasterizeTextFonts()
{
    this->systemDrawn.clear();
    auto it = Application::getProfile().providers.find("rasterizer");
    if (!useSystemFonts || it == Application::getProfile().providers.end() || !native_text::wanted(it->second))
        return;
    if (!native_text::name())
    {
        aurore::Logger::info("Profile {}: no system rasterizer in this build, the text is drawn by Aurore's", Application::getProfileId());
        return;
    }
    this->textSettings = native_text::systemSettings();
#if defined(__linux__) && !defined(ANDROID) && defined(AURORE_USE_FREETYPE)
    // GTK reads GNOME's own settings rather than fontconfig's
    if (Application::getProfileId() == "gnome")
        this->textSettings = native_text::withGnome(this->textSettings,
            DesktopPlatform::readPortalText("org.gnome.desktop.interface", "font-rendering"),
            DesktopPlatform::readPortalText("org.gnome.desktop.interface", "font-hinting"),
            DesktopPlatform::readPortalText("org.gnome.desktop.interface", "font-antialiasing"));
#endif
    this->textSettings.likeQt = Application::getProfileId() == "kde";
    int drawn                 = 0;
    for (const char* name : { FONT_REGULAR, "default", FONT_JAPANESE, FONT_CHINESE_SIMPLIFIED, FONT_CHINESE_TRADITIONAL, FONT_KOREAN_REGULAR })
        if (int font = Application::getFont(name); font != FONT_INVALID && this->rasterize(font, 400))
            drawn++;
    aurore::Logger::info("Profile {}: {} text font(s) drawn by {} (antialiasing {}, hinting {}, autohint {})", Application::getProfileId(), drawn,
        native_text::name(), this->textSettings.antialias, (int)this->textSettings.hinting, this->textSettings.autohint);
}

bool DesktopFontLoader::rasterize(int font, int weight)
{
    NVGcontext* vg = Application::getNVGContext();
    int size = 0, face = 0;
    const unsigned char* data = nvgGetFontData(vg, font, &size, &face);
    if (!data)
    {
        aurore::Logger::debug("Font {}: read as a stream, not drawn by the system", font);
        return false;
    }
    std::string why;
    auto rasterizer = native_text::create({ data, (size_t)size, face, weight, this->textSettings, []
                                              { return Application::windowScale * (float)Application::getPlatform()->getVideoContext()->getScaleFactor(); } },
        &why);
    if (!rasterizer)
    {
        aurore::Logger::warning("Font {}: not drawn by {}: {}", font, native_text::name(), why);
        return false;
    }
    if (!nvgSetFontRasterizer(vg, font, &*rasterizer))
    {
        rasterizer->destroy(rasterizer->userPtr);
        return false;
    }
    this->systemDrawn.insert(font);
    aurore::Logger::debug("Font {}: drawn by {} at weight {}, {} position(s) in a pixel, {} shade(s)", font, native_text::name(), weight,
        rasterizer->subpixel, rasterizer->tones);
    return true;
}

// The bold of a Chinese, Japanese or Korean font, read when a bold text may need it: it is as big
// as the regular. Not looked for in a variable font, whose axis serves it.
void DesktopFontLoader::loadWeight(int font, int weight)
{
    auto it = this->systemCjk.find(font);
    if (it == this->systemCjk.end() || font_provider::isVariableFile(it->second.file.path))
        return;
    const SystemCjkFont& regular = it->second;
    FontFile file                = findSystemFont(regular.language, weight);
    if (file.path.empty() || (file.path == regular.file.path && file.index == regular.file.index))
    {
        aurore::Logger::debug("The {} font has no face of its own at weight {}", regular.language, weight);
        return;
    }
    std::vector<unsigned char>* data = readFontFile(file.path);
    if (!data || !Application::loadFontWeight(regular.name, weight, data->data(), data->size(), file.index))
        aurore::Logger::warning("Could not read the {} font at weight {}: {}", regular.language, weight, file.path);
    else
        aurore::Logger::info("Using {} font at weight {}: {} ({})", regular.language, weight, file.path, file.index);
}

bool DesktopFontLoader::rasterizeWeight(int font, int face, int weight)
{
    return this->systemDrawn.contains(font) && this->rasterize(face, weight);
}

void DesktopFontLoader::loadFonts()
{
    NVGcontext* vg = aurore::Application::getNVGContext();

    // Text font
    if (loadFont(FONT_REGULAR, USER_FONT_PATH))
    {
        // Using internal font as fallback
        if (loadFont("default", INTER_FONT_PATH))
        {
            nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont("default"));
        }
    }
    else if (loadProfileTextFont(vg))
    {
        // The profile's system font, Inter behind it
    }
    else
    {
        aurore::Logger::info("No custom font (searched at: {}), using the internal one: {}", USER_FONT_PATH, INTER_FONT_PATH);
        if (!loadFont(FONT_REGULAR, INTER_FONT_PATH))
        {
            Logger::warning("Failed to load internal font, text may not be displayed");
        }
    }

    // The buttons, before the other fallbacks: their code points are in the
    // private use area, where other fonts may draw something else
    if (loadFont(FONT_SWITCH_ICONS, USER_ICON_PATH))
    {
        // User-provided icons
        nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont(FONT_SWITCH_ICONS));
    }
    else
    {
        aurore::Logger::info("No custom icons (searched at: {}), using the internal ones: {}", USER_ICON_PATH, INTER_ICON_PATH);
        if (loadFont(FONT_SWITCH_ICONS, INTER_ICON_PATH))
        {
            // Internal icons
            nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont(FONT_SWITCH_ICONS));
        }
        else
        {
            Logger::warning("Failed to load internal icons, bottom bar icons may not be displayed");
        }
    }

    // Chinese, Japanese and Korean: the app's font, else the system's
    if (!loadAppCjkFont(vg) && useSystemFonts)
        loadSystemCjkFonts(vg);

    // Load Emoji
    if (loadFont(FONT_EMOJI, USER_EMOJI_PATH))
    {
        nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont(FONT_EMOJI));
    }
#ifdef AURORE_USE_FREETYPE
    // FreeType draws colour emoji: the system's font, when the app gives none
    else if (USER_EMOJI_PATH.empty() && useSystemFonts)
    {
#if defined(__APPLE__) && !defined(IOS)
        std::vector<std::string> emojiFonts = { "/System/Library/Fonts/Apple Color Emoji.ttc" };
#elif defined(_WIN32)
        std::string prefix = "C:\\Windows\\Fonts\\";
        if (char* winDir = getenv("systemroot"))
            prefix = std::string { winDir } + "\\Fonts\\";
        std::vector<std::string> emojiFonts = { prefix + "seguiemj.ttf" };
#elif defined(ANDROID)
        std::vector<std::string> emojiFonts = { "/system/fonts/NotoColorEmoji.ttf" };
#elif defined(__linux__)
        std::vector<std::string> emojiFonts = {
            "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf",
            "/usr/share/fonts/noto/NotoColorEmoji.ttf",
            "/usr/share/fonts/google-noto-emoji/NotoColorEmoji.ttf",
            "/usr/share/fonts/TTF/NotoColorEmoji.ttf",
        };
#else
        std::vector<std::string> emojiFonts;
#endif
        for (auto& path : emojiFonts)
        {
            if (loadFont(FONT_EMOJI, path))
            {
                nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont(FONT_EMOJI));
                aurore::Logger::info("Using emoji font: {}", path);
                break;
            }
        }
    }
#endif

    // Material icons
    if (this->loadMaterialFromResources())
    {
        nvgAddFallbackFontId(vg, Application::getFont(FONT_REGULAR), Application::getFont(FONT_MATERIAL_ICONS));
    }
    else
    {
        Logger::error("desktop: could not load Material icons font from resources");
    }

    // The text the way the system draws it, when the profile asks
    this->rasterizeTextFonts();

    // The profile's own icon font (not a fallback of the text: its glyphs
    // sit in the private use area, where it would shadow other fonts)
    this->loadProfileIconFont();
}

} // namespace aurore
