// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Every catalog of resources/i18n: valid JSON, strings only, keys en-US
// has, the same placeholders, and loaded by loadTranslations() (a catalog
// that cannot be parsed is left out with an error in the log, the app's
// text falling back to en-US without a word)

#include <aurore/core/i18n.hpp>
#include <aurore/extern/nlohmann/json.hpp>
#include <aurore/test/harness.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using aurore::test::Harness;

namespace
{

const std::filesystem::path I18N = std::filesystem::path(AURORE_SOURCE_RESOURCES) / "i18n";

// The strings of a catalog by their getStr() name ("file/key/subkey");
// false when it is not JSON or holds something else than strings
bool readCatalog(const std::filesystem::path& file, std::map<std::string, std::string>* strings, std::string* error)
{
    std::ifstream in(file);
    std::stringstream text;
    text << in.rdbuf();
    nlohmann::json json;
    try
    {
        json = nlohmann::json::parse(text.str());
    }
    catch (const std::exception& e)
    {
        *error = e.what();
        return false;
    }
    std::string prefix = file.stem().string();
    bool ok            = true;
    auto walk          = [&](auto& self, const nlohmann::json& node, const std::string& name) -> void
    {
        if (node.is_object())
        {
            for (auto it = node.begin(); it != node.end(); ++it)
                self(self, it.value(), name + "/" + it.key());
        }
        else if (node.is_string())
            (*strings)[name] = node.get<std::string>();
        else
        {
            *error = name + " is not a string";
            ok     = false;
        }
    };
    walk(walk, json, prefix);
    return ok;
}

size_t placeholders(const std::string& text)
{
    return (size_t)std::count(text.begin(), text.end(), '{');
}

} // namespace

AURORE_TEST(every_catalog_is_valid_and_loaded)
{
    Harness harness;
    std::map<std::string, std::string> english;
    std::string error;
    for (const auto& file : std::filesystem::directory_iterator(I18N / aurore::LOCALE_DEFAULT))
        AURORE_CHECK(readCatalog(file.path(), &english, &error));
    AURORE_CHECK(!english.empty());

    int locales = 0;
    for (const auto& folder : std::filesystem::directory_iterator(I18N))
    {
        std::string locale = folder.path().filename().string();
        std::map<std::string, std::string> strings;
        for (const auto& file : std::filesystem::directory_iterator(folder.path()))
        {
            error.clear();
            if (!readCatalog(file.path(), &strings, &error))
                aurore::test::reportFailure(__FILE__, __LINE__, locale + "/" + file.path().filename().string() + ": " + error);
        }

        aurore::loadTranslations(locale);
        for (const auto& [name, text] : strings)
        {
            auto en = english.find(name);
            if (en == english.end())
                aurore::test::reportFailure(__FILE__, __LINE__, locale + ": " + name + " is not in " + aurore::LOCALE_DEFAULT);
            else if (placeholders(text) != placeholders(en->second))
                aurore::test::reportFailure(__FILE__, __LINE__, locale + ": " + name + " has other placeholders than in " + aurore::LOCALE_DEFAULT);
            if (aurore::internal::getRawStr(name) != text)
                aurore::test::reportFailure(__FILE__, __LINE__, locale + ": " + name + " is not what loadTranslations() read");
        }
        locales++;
    }
    AURORE_CHECK_EQ(locales, 15);
    aurore::loadTranslations(aurore::LOCALE_DEFAULT);
}

namespace
{

// A zlib stream made of stored blocks (no compression, but a stream like any
// other: the catalogs are shipped deflated by the apps' build)
std::string zlibStored(const std::string& text)
{
    std::string out = "\x78\x01";
    size_t pos      = 0;
    do
    {
        size_t n  = std::min<size_t>(text.size() - pos, 65535);
        bool last = pos + n == text.size();
        out += (char)(last ? 1 : 0);
        out += (char)(n & 0xFF);
        out += (char)(n >> 8);
        out += (char)(~n & 0xFF);
        out += (char)((~n >> 8) & 0xFF);
        out.append(text, pos, n);
        pos += n;
    } while (pos < text.size());
    uint32_t a = 1, b = 0;
    for (unsigned char c : text)
    {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    for (int shift = 24; shift >= 0; shift -= 8)
        out += (char)((((b << 16) | a) >> shift) & 0xFF);
    return out;
}

void write(const std::filesystem::path& file, const std::string& bytes)
{
    std::ofstream(file, std::ios::binary) << bytes;
}

std::string slurp(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

} // namespace

// <name>.json.z is read as <name>.json; the plain file wins when both exist
// and the other is the fallback when it cannot be read
AURORE_TEST(compressed_catalogs_are_read)
{
    Harness harness;
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "aurore_i18n_compressed_test";
    fs::remove_all(dir);
    fs::create_directories(dir);

    write(dir / "only_z.json.z", zlibStored(R"({"k":"from z"})"));
    write(dir / "both.json", R"({"k":"plain"})");
    write(dir / "both.json.z", zlibStored(R"({"k":"compressed"})"));
    write(dir / "broken_plain.json", "{ not json");
    write(dir / "broken_plain.json.z", zlibStored(R"({"k":"fallback"})"));
    write(dir / "broken_z.json.z", "not a zlib stream at all");
    write(dir / "ignored.txt", "x");

    auto catalogs = nlohmann::json::parse(aurore::internal::catalogsOfDirectory(dir.string()));
    AURORE_CHECK_EQ(catalogs["only_z"]["k"].get<std::string>(), std::string("from z"));
    AURORE_CHECK_EQ(catalogs["both"]["k"].get<std::string>(), std::string("plain"));
    AURORE_CHECK_EQ(catalogs["broken_plain"]["k"].get<std::string>(), std::string("fallback"));
    AURORE_CHECK(catalogs["broken_z"].is_null());
    AURORE_CHECK(!catalogs.contains("ignored"));

    // Every shipped catalog, wrapped, reads as itself
    for (const auto& file : fs::directory_iterator(I18N / aurore::LOCALE_DEFAULT))
    {
        std::string name = file.path().stem().string();
        fs::remove_all(dir);
        fs::create_directories(dir);
        write(dir / (name + ".json.z"), zlibStored(slurp(file.path())));
        auto wrapped = nlohmann::json::parse(aurore::internal::catalogsOfDirectory(dir.string()));
        AURORE_CHECK(wrapped[name] == nlohmann::json::parse(slurp(file.path())));
    }
    fs::remove_all(dir);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
