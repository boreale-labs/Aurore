// SPDX-FileCopyrightText: 2020-2021 natinusala
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/core/assets.hpp>
#include <aurore/core/hooks.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/inflate.hpp>
#include <aurore/core/util.hpp>
#ifdef USE_BOOST_FILESYSTEM
#include <boost/filesystem.hpp>
namespace fs = boost::filesystem;
#elif __has_include(<filesystem>)
#include <filesystem>
namespace fs = std::filesystem;
#elif __has_include("experimental/filesystem")
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#else
#error "Failed to include <filesystem> header!"
#endif
#include <cctype>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifndef AURORE_I18N_PREFIX
#define AURORE_I18N_PREFIX ""
#endif

namespace aurore
{

// The strings of the default locale and of the current one, never changed
// once published: a new language is loaded into a new table, put in place of
// the old one with an atomic store. getStr may be called from any thread
// while loadTranslations runs on another: a lookup takes a reference to the
// table under tableMutex and keeps it alive until it has copied its string,
// so a table replaced meanwhile is freed only after its last reader.
struct Translations
{
    nlohmann::json defaultLocale = nlohmann::json::object();
    nlohmann::json currentLocale = nlohmann::json::object();
};

static std::shared_ptr<const Translations> translations;
static std::mutex tableMutex;

static std::shared_ptr<const Translations> currentTable()
{
    std::lock_guard<std::mutex> lock(tableMutex);
    return translations;
}

static void setTable(std::shared_ptr<const Translations> table)
{
    std::lock_guard<std::mutex> lock(tableMutex);
    translations.swap(table);
}

// One load at a time (each one builds on the table in place).
static std::mutex loadMutex;

// A catalog larger than this is not read (the core's are a few kilobytes)
static const size_t MAX_CATALOG_BYTES = 4 * 1024 * 1024;

// A locale names a folder of i18n/: letters, digits, '-' and '_' only
static bool isLocaleName(const std::string& locale)
{
    if (locale.empty() || locale.size() > 32)
        return false;
    for (char c : locale)
        if (!std::isalnum((unsigned char)c) && c != '-' && c != '_')
            return false;
    return true;
}

// A catalog is `<name>.json`, or `<name>.json.z` (the same text as a zlib
// stream, what the apps ship: the catalogs are a large part of a build). When
// a folder has both, the plain one wins and the compressed one is only the
// fallback when the plain one cannot be read, so a hand-edited catalog
// overrides the shipped one.
static const std::string PLAIN_SUFFIX      = ".json";
static const std::string COMPRESSED_SUFFIX = ".json.z";

// The catalog name ("playguard") of a file name, or "" when it is not a catalog
static std::string catalogName(const std::string& file, bool* compressed)
{
    if (endsWith(file, COMPRESSED_SUFFIX))
    {
        *compressed = true;
        return file.substr(0, file.length() - COMPRESSED_SUFFIX.length());
    }
    if (endsWith(file, PLAIN_SUFFIX))
    {
        *compressed = false;
        return file.substr(0, file.length() - PLAIN_SUFFIX.length());
    }
    return "";
}

// The JSON of a catalog from its bytes, inflated first when compressed
static nlohmann::json parseCatalog(const std::string& bytes, bool compressed)
{
    if (!compressed)
        return nlohmann::json::parse(bytes);
    std::string text, error;
    if (!zlibDecompress((const uint8_t*)bytes.data(), bytes.size(), MAX_CATALOG_BYTES, &text, &error))
        throw std::runtime_error("cannot inflate: " + error);
    return nlohmann::json::parse(text);
}

using CatalogPaths = std::map<std::string, std::vector<std::pair<std::string, bool>>>;

// Adds a file to the catalogs by name, the plain one first
static void addCatalogFile(CatalogPaths* catalogs, const std::string& path, const std::string& file)
{
    bool compressed  = false;
    std::string name = catalogName(file, &compressed);
    if (name.empty())
        return;
    auto& paths = (*catalogs)[name];
    if (compressed)
        paths.emplace_back(path, true);
    else
        paths.insert(paths.begin(), { path, false });
}

// Reads each catalog with `readBytes(path)` (which throws for a file it cannot
// read), the first of its files that reads. A catalog that cannot be read is
// left out (null), the app's text falling back to en-US.
template <typename Reader>
static void readCatalogs(const CatalogPaths& catalogs, Reader readBytes, nlohmann::json* target)
{
    for (auto& [name, paths] : catalogs)
    {
        nlohmann::json strings;
        for (auto& [path, compressed] : paths)
        {
            try
            {
                strings = parseCatalog(readBytes(path), compressed);
                break;
            }
            catch (const std::exception& e)
            {
                Logger::error("Error while loading \"{}\": {}", path, e.what());
            }
        }
        (*target)[name] = strings;
    }
}

// The catalogs of a folder into `target`, by catalog name
static void loadLocaleDirectory(const std::string& localePath, nlohmann::json* target)
{
    CatalogPaths catalogs;
    for (const fs::directory_entry& entry : fs::directory_iterator(localePath))
        if (!fs::is_directory(entry))
            addCatalogFile(&catalogs, entry.path().string(), entry.path().filename().string());

    readCatalogs(
        catalogs,
        [](const std::string& path)
        {
            std::string bytes;
            if (!readSmallFile(path, MAX_CATALOG_BYTES, &bytes))
                throw std::runtime_error("not a file, or larger than 4 MB");
            return bytes;
        },
        target);
}

static void loadLocale(std::string locale, nlohmann::json* target)
{
    if (locale.empty())
        return;
    if (!isLocaleName(locale))
    {
        Logger::error("Cannot load locale {}: not a locale name", escapeControlChars(locale));
        return;
    }
#ifdef USE_LIBROMFS
    auto localePath = romfs::list("i18n/" + locale);
    if (localePath.empty())
    {
        Logger::error("Cannot load locale {}: directory i18n/{} doesn't exist", locale, locale);
        return;
    }
    CatalogPaths catalogs;
    for (auto& entry : localePath)
        addCatalogFile(&catalogs, entry.string(), entry.filename().string());

    readCatalogs(
        catalogs,
        [](const std::string& path)
        {
            auto resource = romfs::get(path);
            if (resource.size() > MAX_CATALOG_BYTES)
                throw std::runtime_error("larger than 4 MB");
            return std::string(resource.string());
        },
        target);
#else
    std::string localePath = AURORE_ASSET("i18n/" + locale);

    if (!fs::exists(localePath))
    {
        Logger::error("Cannot load locale {}: directory {} doesn't exist", locale, localePath);
        return;
    }
    else if (!fs::is_directory(localePath))
    {
        Logger::error("Cannot load locale {}: {} isn't a directory", locale, localePath);
        return;
    }

    loadLocaleDirectory(localePath, target);
#endif /* USE_LIBROMFS */
}

std::string localeFromSystem(std::string system)
{
    // Drop the encoding and the modifier, then split language, script and
    // region ("zh_Hant_TW", "pt-BR", "es-419")
    for (char stop : { '.', '@' })
    {
        auto at = system.find(stop);
        if (at != std::string::npos)
            system.erase(at);
    }
    for (char& c : system)
        if (c == '_')
            c = '-';

    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= system.size())
    {
        size_t end = system.find('-', start);
        if (end == std::string::npos)
            end = system.size();
        parts.push_back(system.substr(start, end - start));
        start = end + 1;
    }

    std::string language = parts.empty() ? "" : parts[0];
    for (char& c : language)
        c = (char)std::tolower((unsigned char)c);
    std::string script, region;
    for (size_t i = 1; i < parts.size(); i++)
    {
        if (parts[i].size() == 4)
            script = parts[i];
        else if (region.empty())
            region = parts[i];
    }
    for (char& c : region)
        c = (char)std::toupper((unsigned char)c);

    if (language == "zh")
        return script == "Hant" || region == "TW" || region == "HK" || region == "MO" ? LOCALE_ZH_HANT : LOCALE_ZH_HANS;
    if (language == "en")
        return region == "GB" || region == "IE" || region == "AU" || region == "NZ" || region == "ZA" || region == "IN" ? LOCALE_EN_GB : LOCALE_EN_US;
    if (language == "fr")
        return region == "CA" ? LOCALE_FR_CA : LOCALE_FR;
    if (language == "pt")
        return region == "BR" ? LOCALE_PT_BR : LOCALE_PT;
    if (language == "es")
        return region.empty() || region == "ES" ? LOCALE_ES : LOCALE_ES_419;
    for (const std::string* known : { &LOCALE_JA, &LOCALE_DE, &LOCALE_IT, &LOCALE_Ko, &LOCALE_NL, &LOCALE_RU })
        if (language == *known)
            return *known;
    return LOCALE_EN_US;
}

void loadTranslations()
{
    std::lock_guard<std::mutex> lock(loadMutex);
    auto next = std::make_shared<Translations>();
    loadLocale(LOCALE_DEFAULT, &next->defaultLocale);

    std::string currentLocaleName = Application::getLocale();
    if (currentLocaleName != LOCALE_DEFAULT)
        loadLocale(currentLocaleName, &next->currentLocale);
    setTable(std::move(next));
}

void loadTranslations(const std::string& locale)
{
    std::lock_guard<std::mutex> lock(loadMutex);
    auto next                                    = std::make_shared<Translations>();
    std::shared_ptr<const Translations> previous = currentTable();
    if (previous && !previous->defaultLocale.empty())
        next->defaultLocale = previous->defaultLocale;
    else
        loadLocale(LOCALE_DEFAULT, &next->defaultLocale);
    if (locale != LOCALE_DEFAULT)
        loadLocale(locale, &next->currentLocale);
    setTable(std::move(next));
}

namespace internal
{
    std::string catalogsOfDirectory(const std::string& directory)
    {
        nlohmann::json target = nlohmann::json::object();
        loadLocaleDirectory(directory, &target);
        return target.dump();
    }

    std::string getRawStr(std::string stringName)
    {
        // The app's own text first: one atomic load when nobody subscribed
        if (auto& hook = hooks().translate; hook.active())
        {
            if (std::optional<std::string> text = hook.decide(stringName))
            {
                Logger::verbose("i18n: \"{}\" translated by a subscriber of the translate hook", stringName);
                return std::move(*text);
            }
        }

        nlohmann::json::json_pointer pointer;

        try
        {
            pointer = nlohmann::json::json_pointer("/" + std::string(AURORE_I18N_PREFIX) + stringName);
        }
        catch (const std::exception& e)
        {
            Logger::error("Error while getting string \"{}\": {}", stringName, e.what());
            return stringName;
        }

        // The table as it is now, kept for this lookup even if another
        // thread loads a new language meanwhile.
        std::shared_ptr<const Translations> table = currentTable();
        if (!table)
            return stringName;

        // First look for translated string in current locale, then in the
        // default locale. The current one is empty when it is the default
        // locale: skipped. A string missing, or not a string, is looked for
        // in the next one (contains() rather than at(), which throws).
        for (const nlohmann::json* locale : { &table->currentLocale, &table->defaultLocale })
        {
            if (locale->is_null() || locale->empty())
                continue;
            try
            {
                if (!locale->contains(pointer))
                    continue;
                const nlohmann::json& value = locale->at(pointer);
                if (value.is_string())
                    return value.get<std::string>();
            }
            catch (const std::exception& e)
            {
                Logger::debug("i18n: \"{}\": {}", stringName, e.what());
            }
        }

        // Fallback to returning the string name
        return stringName;
    }
} // namespace internal

inline namespace literals
{
    std::string operator""_i18n(const char* str, size_t len)
    {
        return internal::getRawStr(std::string(str, len));
    }

} // namespace literals

} // namespace aurore
