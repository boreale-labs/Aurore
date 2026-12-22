// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/icon_theme.hpp>

#include <sys/stat.h>

// MSVC has no S_ISREG and S_ISDIR
#ifndef S_ISREG
#define S_ISREG(mode) (((mode) & _S_IFMT) == _S_IFREG)
#endif
#ifndef S_ISDIR
#define S_ISDIR(mode) (((mode) & _S_IFMT) == _S_IFDIR)
#endif
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace aurore
{
namespace icon_theme
{
    namespace
    {
        // A logical icon and what each theme calls it (a name in the
        // freedesktop icon naming; "@90" is a turn in degrees to draw it with)
        struct Names
        {
            std::string_view logical;
            std::string_view adwaita;
            std::string_view breeze;
        };

        constexpr Names NAMES[] = {
            { "home", "user-home-symbolic", "go-home" },
            { "settings", "emblem-system-symbolic", "configure" },
            { "search", "edit-find-symbolic", "edit-find" },
            { "close", "window-close-symbolic", "window-close" },
            { "check", "object-select-symbolic", "dialog-ok" },
            { "arrow_back", "go-previous-symbolic", "go-previous" },
            { "arrow_forward", "go-next-symbolic", "go-next" },
            { "more_horiz", "view-more-horizontal-symbolic", "overflow-menu@90" },
            { "more_vert", "view-more-symbolic", "overflow-menu" },
            { "add", "list-add-symbolic", "list-add" },
            { "remove", "list-remove-symbolic", "list-remove" },
            { "delete", "user-trash-symbolic", "edit-delete" },
            { "edit", "document-edit-symbolic", "document-edit" },
            { "info", "help-about-symbolic", "dialog-information" },
            { "warning", "dialog-warning-symbolic", "dialog-warning" },
            { "error", "dialog-error-symbolic", "dialog-error" },
            { "help", "help-browser-symbolic", "help-contents" },
            { "refresh", "view-refresh-symbolic", "view-refresh" },
            { "sync", "emblem-synchronizing-symbolic", "view-refresh" },
            { "menu", "open-menu-symbolic", "application-menu" },
            { "star", "starred-symbolic", "favorite" },
            { "folder", "folder-symbolic", "folder" },
            { "file_download", "folder-download-symbolic", "download" },
            { "file_upload", "document-send-symbolic", "document-export" },
            { "share", "send-to-symbolic", "document-share" },
            { "lock", "changes-prevent-symbolic", "lock" },
            { "wifi", "network-wireless-symbolic", "network-wireless" },
            { "play_arrow", "media-playback-start-symbolic", "media-playback-start" },
            { "pause", "media-playback-pause-symbolic", "media-playback-pause" },
            { "stop", "media-playback-stop-symbolic", "media-playback-stop" },
            { "content_copy", "edit-copy-symbolic", "edit-copy" },
            { "save", "document-save-symbolic", "document-save" },
            { "mail", "mail-unread-symbolic", "mail-message" },
            { "event", "x-office-calendar-symbolic", "view-calendar" },
            { "person", "avatar-default-symbolic", "user-identity" },
            { "link", "insert-link-symbolic", "insert-link" },
            { "filter_list", "view-list-symbolic", "view-filter" },
            { "sort", "view-sort-ascending-symbolic", "view-sort-ascending" },
            { "expand_more", "pan-down-symbolic", "arrow-down" },
            { "expand_less", "pan-up-symbolic", "arrow-up" },
            { "chevron_right", "pan-end-symbolic", "arrow-right" },
            { "chevron_left", "pan-start-symbolic", "arrow-left" },
            { "photo_camera", "camera-photo-symbolic", "camera-photo" },
            { "print", "printer-symbolic", "document-print" },
            { "zoom_in", "zoom-in-symbolic", "zoom-in" },
            { "volume_up", "audio-volume-high-symbolic", "audio-volume-high" },
            { "volume_off", "audio-volume-muted-symbolic", "audio-volume-muted" },
            { "language", "web-browser-symbolic", "globe" },
            { "power_settings_new", "system-shutdown-symbolic", "system-shutdown" },
            // Not a glyph of icon_provider: what KDE turns while something loads (ProgressSpinner)
            { "progress", "process-working-symbolic", "process-working-symbolic" },
        };

        bool exists(const std::string& path)
        {
            struct stat st;
            return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
        }

        bool isDir(const std::string& path)
        {
            struct stat st;
            return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
        }

        std::string join(const std::string& a, std::string_view b)
        {
            std::string out = a;
            if (!out.empty() && out.back() != '/')
                out += '/';
            out += b;
            return out;
        }

        std::string_view trim(std::string_view s)
        {
            while (!s.empty() && std::isspace((unsigned char)s.front()))
                s.remove_prefix(1);
            while (!s.empty() && std::isspace((unsigned char)s.back()))
                s.remove_suffix(1);
            return s;
        }

        std::vector<std::string> split(std::string_view list)
        {
            std::vector<std::string> out;
            while (!list.empty())
            {
                size_t comma = list.find(',');
                if (auto item = trim(list.substr(0, comma)); !item.empty())
                    out.emplace_back(item);
                list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
            }
            return out;
        }

        // The groups of an ini file, their keys and values
        using Ini = std::map<std::string, std::map<std::string, std::string, std::less<>>, std::less<>>;
        Ini parseIni(std::string_view text)
        {
            Ini out;
            std::string group;
            while (!text.empty())
            {
                size_t eol            = text.find('\n');
                std::string_view line = trim(text.substr(0, eol));
                text                  = eol == std::string_view::npos ? std::string_view() : text.substr(eol + 1);
                if (line.empty() || line.front() == '#' || line.front() == ';')
                    continue;
                if (line.front() == '[' && line.back() == ']')
                    group = std::string(line.substr(1, line.size() - 2));
                else if (size_t eq = line.find('='); eq != std::string_view::npos)
                    out[group].emplace(std::string(trim(line.substr(0, eq))), std::string(trim(line.substr(eq + 1))));
            }
            return out;
        }

        // A folder of a theme, as its index.theme describes it
        struct Dir
        {
            std::string path;
            int size = 0, scale = 1, minSize = 0, maxSize = 0, threshold = 2;
            std::string type = "Threshold";

            // The specification's DirectorySizeDistance, for a screen of scale 1
            bool smallerThan(float wanted) const
            {
                return (float)(type == "Scalable" ? maxSize : type == "Threshold" ? size + threshold
                                                                                  : size)
                    < wanted;
            }

            float distance(float wanted) const
            {
                float low = (float)size, high = (float)size;
                if (type == "Scalable")
                    low = (float)minSize, high = (float)maxSize;
                else if (type == "Threshold")
                    low = (float)(size - threshold), high = (float)(size + threshold);
                low *= (float)scale;
                high *= (float)scale;
                return wanted < low ? low - wanted : wanted > high ? wanted - high
                                                                   : 0;
            }
        };

        struct Index
        {
            std::vector<std::string> inherits;
            std::vector<Dir> dirs;
        };

        Index readIndex(const std::string& path)
        {
            Index out;
            std::ifstream file(path);
            if (!file)
                return out;
            std::stringstream text;
            text << file.rdbuf();
            Ini ini     = parseIni(text.str());
            auto number = [](const std::map<std::string, std::string, std::less<>>& group, const char* key, int fallback)
            {
                auto it = group.find(key);
                return it == group.end() ? fallback : std::atoi(it->second.c_str());
            };
            auto& head   = ini["Icon Theme"];
            out.inherits = split(head["Inherits"]);
            for (const char* key : { "Directories", "ScaledDirectories" })
                for (auto& name : split(head[key]))
                {
                    auto group = ini.find(name);
                    if (group == ini.end())
                        continue;
                    Dir dir;
                    dir.path      = name;
                    dir.size      = number(group->second, "Size", 0);
                    dir.scale     = std::max(1, number(group->second, "Scale", 1));
                    dir.minSize   = number(group->second, "MinSize", dir.size);
                    dir.maxSize   = number(group->second, "MaxSize", dir.size);
                    dir.threshold = number(group->second, "Threshold", 2);
                    if (auto type = group->second.find("Type"); type != group->second.end())
                        dir.type = type->second;
                    out.dirs.push_back(dir);
                }
            return out;
        }

        // A theme may be spread over several of the search folders: the first index.theme describes it
        Index indexOf(const std::vector<std::string>& dirs, const std::string& theme)
        {
            for (const auto& dir : dirs)
                if (std::string path = join(join(dir, theme), "index.theme"); exists(path))
                    return readIndex(path);
            return {};
        }

        // A name that stays in the icon folders ("../x" does not)
        bool safeName(std::string_view name)
        {
            return !name.empty() && name.front() != '.' && name.find('/') == std::string_view::npos;
        }

        void addTheme(std::vector<std::string>& out, const std::vector<std::string>& dirs, const std::string& theme)
        {
            // hicolor holds the apps' own icons, not these
            if (!safeName(theme) || theme == "hicolor" || std::find(out.begin(), out.end(), theme) != out.end())
                return;
            if (std::none_of(dirs.begin(), dirs.end(), [&](const std::string& dir)
                    { return isDir(join(dir, theme)); }))
                return;
            out.push_back(theme);
            for (const auto& parent : indexOf(dirs, theme).inherits)
                addTheme(out, dirs, parent);
        }

        // The marker colours of markInks(): 0xFE01F0 + the ink
        constexpr uint32_t MARKER = 0xFE01F0;

        struct InkClass
        {
            std::string_view name;
            Ink ink;
        };
        constexpr InkClass BREEZE_CLASSES[] = {
            { "ColorScheme-Text", Ink::TEXT },
            { "ColorScheme-ButtonText", Ink::TEXT },
            { "ColorScheme-Background", Ink::BACKGROUND },
            { "ColorScheme-ButtonBackground", Ink::BACKGROUND },
            { "ColorScheme-ViewBackground", Ink::BACKGROUND },
            { "ColorScheme-Highlight", Ink::HIGHLIGHT },
            { "ColorScheme-ActiveText", Ink::HIGHLIGHT },
            { "ColorScheme-ButtonFocus", Ink::HIGHLIGHT },
            { "ColorScheme-Accent", Ink::HIGHLIGHT },
            { "ColorScheme-HighlightedText", Ink::HIGHLIGHTED_TEXT },
            { "ColorScheme-PositiveText", Ink::POSITIVE },
            { "ColorScheme-NeutralText", Ink::NEUTRAL },
            { "ColorScheme-NegativeText", Ink::NEGATIVE },
        };
        constexpr InkClass GTK_CLASSES[] = {
            { "success", Ink::POSITIVE },
            { "warning", Ink::NEUTRAL },
            { "error", Ink::NEGATIVE },
        };

        std::string marker(Ink ink)
        {
            constexpr char HEX[] = "0123456789abcdef";
            return std::string("#fe01f") + HEX[(int)ink];
        }

        // The value of an attribute of a tag ("" when it has none)
        std::string_view attribute(std::string_view tag, std::string_view name)
        {
            for (size_t pos = tag.find(name); pos != std::string_view::npos; pos = tag.find(name, pos + 1))
            {
                size_t end = pos + name.size();
                if (pos == 0 || !std::isspace((unsigned char)tag[pos - 1]))
                    continue;
                while (end < tag.size() && std::isspace((unsigned char)tag[end]))
                    end++;
                if (end >= tag.size() || tag[end] != '=')
                    continue;
                end++;
                while (end < tag.size() && std::isspace((unsigned char)tag[end]))
                    end++;
                if (end >= tag.size() || (tag[end] != '"' && tag[end] != '\''))
                    continue;
                size_t close = tag.find(tag[end], end + 1);
                return close == std::string_view::npos ? std::string_view() : tag.substr(end + 1, close - end - 1);
            }
            return {};
        }

        // The ink a tag's class names, `none` when it names none
        template <size_t N>
        int classInk(std::string_view classes, const InkClass (&table)[N], int none)
        {
            while (!classes.empty())
            {
                size_t space          = classes.find_first_of(" \t\r\n");
                std::string_view name = classes.substr(0, space);
                for (const auto& c : table)
                    if (c.name == name)
                        return (int)c.ink;
                classes = space == std::string_view::npos ? std::string_view() : classes.substr(space + 1);
            }
            return none;
        }
    } // namespace

    bool isTheme(std::string_view id)
    {
        return id == "adwaita" || id == "breeze";
    }

    std::string_view folder(std::string_view id)
    {
        if (id == "adwaita")
            return "Adwaita";
        if (id == "breeze")
            return "breeze";
        return {};
    }

    Entry entry(std::string_view id, std::string_view logical)
    {
        Entry out;
        if (!isTheme(id))
            return out;
        for (const auto& n : NAMES)
        {
            if (n.logical != logical)
                continue;
            std::string_view name = id == "adwaita" ? n.adwaita : n.breeze;
            if (auto at = name.find('@'); at != std::string_view::npos)
            {
                out.rotate = (float)std::atof(std::string(name.substr(at + 1)).c_str());
                name       = name.substr(0, at);
            }
            out.file = std::string(name);
            break;
        }
        return out;
    }

    std::vector<std::string> searchDirs(const std::string& dataHome, const std::string& dataDirs, const std::string& home)
    {
        std::vector<std::string> out;
        auto add = [&](const std::string& dir)
        {
            if (dir.empty())
                return;
            for (const auto& d : out)
                if (d == dir)
                    return;
            out.push_back(dir);
        };
        if (!dataHome.empty())
            add(join(dataHome, "icons"));
        else if (!home.empty())
            add(join(home, ".local/share/icons"));
        if (!home.empty())
            add(join(home, ".icons"));
        std::string dirs = dataDirs.empty() ? "/usr/local/share:/usr/share" : dataDirs;
        size_t start     = 0;
        while (start <= dirs.size())
        {
            size_t end = dirs.find(':', start);
            if (end == std::string::npos)
                end = dirs.size();
            if (end > start)
                add(join(dirs.substr(start, end - start), "icons"));
            start = end + 1;
        }
        return out;
    }

    std::vector<std::string> searchDirs()
    {
        auto get = [](const char* name)
        {
            const char* v = std::getenv(name);
            return std::string(v ? v : "");
        };
        return searchDirs(get("XDG_DATA_HOME"), get("XDG_DATA_DIRS"), get("HOME"));
    }

    bool available(const std::vector<std::string>& dirs, std::string_view id)
    {
        std::string_view name = folder(id);
        if (name.empty())
            return false;
        for (const auto& dir : dirs)
            if (isDir(join(dir, name)))
                return true;
        return false;
    }

    std::string iniValue(std::string_view text, std::string_view group, std::string_view key)
    {
        Ini ini = parseIni(text);
        auto g  = ini.find(group);
        if (g == ini.end())
            return {};
        auto value = g->second.find(key);
        return value == g->second.end() ? std::string() : value->second;
    }

    std::vector<std::string> chain(const std::vector<std::string>& dirs, std::string_view id, const std::string& userTheme)
    {
        std::vector<std::string> out;
        if (!isTheme(id))
            return out;
        addTheme(out, dirs, userTheme);
        addTheme(out, dirs, std::string(folder(id)));
        return out;
    }

    float drawnSize(std::string_view id, float size)
    {
        if (id != "breeze" || size < 16)
            return size;
        if (size < 22)
            return 16;
        if (size < 32)
            return 22;
        if (size < 48)
            return 32;
        return size < 64 ? 48 : size;
    }

    std::vector<std::string> find(const std::vector<std::string>& dirs, const std::vector<std::string>& themes,
        std::string_view id, std::string_view logical, float size, Entry* entryOut)
    {
        Entry e = entry(id, logical);
        if (entryOut)
            *entryOut = e;
        std::vector<std::string> out;
        if (e.file.empty())
            return out;
        for (const auto& theme : themes)
        {
            std::vector<Dir> folders = indexOf(dirs, theme).dirs;
            // KIconTheme::iconPath: a folder for denser screens (@2x) only serves them, and a
            // larger drawing reduced comes before a smaller one enlarged
            const auto rank = [size, breeze = id == "breeze"](const Dir& dir)
            { return breeze ? (dir.scale != 1 ? 2 : dir.smallerThan(size) ? 1
                                                                          : 0)
                            : 0; };
            std::stable_sort(folders.begin(), folders.end(), [size, &rank](const Dir& a, const Dir& b)
                { return std::pair(rank(a), a.distance(size)) < std::pair(rank(b), b.distance(size)); });
            for (const auto& f : folders)
                for (const auto& dir : dirs)
                    if (std::string path = join(join(join(dir, theme), f.path), e.file + ".svg"); exists(path))
                        out.push_back(path);
        }
        return out;
    }

    std::string markInks(std::string_view svg, std::string_view id)
    {
        constexpr std::string_view CURRENT = "currentColor";
        const bool breeze                  = id == "breeze";
        std::string out;
        out.reserve(svg.size() + 64);
        std::vector<int> open; // the ink of each element around this one
        size_t pos = 0;
        while (pos < svg.size())
        {
            size_t start = svg.find('<', pos);
            if (start == std::string_view::npos)
                break;
            out += svg.substr(pos, start - pos);
            // Comments go through as they are: a '>' may stand in them
            bool comment = svg.substr(start, 4) == "<!--";
            size_t end   = comment ? svg.find("-->", start) : svg.find('>', start);
            if (end == std::string_view::npos)
            {
                pos = start;
                break;
            }
            end += comment ? 3 : 1;
            std::string_view tag = svg.substr(start, end - start);
            pos                  = end;
            if (comment || tag.size() < 3 || tag[1] == '?' || tag[1] == '!')
            {
                out += tag;
                continue;
            }
            if (tag[1] == '/')
            {
                if (!open.empty())
                    open.pop_back();
                out += tag;
                continue;
            }
            const bool closed            = tag[tag.size() - 2] == '/';
            const int around             = open.empty() ? (int)Ink::TEXT : open.back();
            const std::string_view names = attribute(tag, "class");
            const int ink                = breeze ? classInk(names, BREEZE_CLASSES, around) : classInk(names, GTK_CLASSES, around);
            if (!closed)
                open.push_back(ink);

            if (breeze)
            {
                std::string text(tag);
                for (size_t at = text.find(CURRENT); at != std::string::npos; at = text.find(CURRENT, at))
                    text.replace(at, CURRENT.size(), marker((Ink)ink));
                out += text;
            }
            else if (ink != (int)Ink::TEXT && ink != around)
            {
                // GTK's sheet wins over the file's own fill: a last style does it
                out += tag.substr(0, tag.size() - (closed ? 2 : 1));
                out += " style=\"fill:" + marker((Ink)ink) + "\"";
                out += closed ? "/>" : ">";
            }
            else
                out += tag;
        }
        out += svg.substr(pos);
        return out;
    }

    Ink inkOf(uint32_t rgb, std::string_view id)
    {
        rgb &= 0xFFFFFF;
        if (rgb >= MARKER && rgb < MARKER + (uint32_t)Ink::OWN)
            return (Ink)(rgb - MARKER);
        return id == "adwaita" ? Ink::TEXT : Ink::OWN;
    }

    uint32_t inkColor(Ink ink, std::string_view id, bool dark)
    {
        const bool breeze = id == "breeze";
        switch (ink)
        {
            // Breeze's are the same in BreezeLight.colors and BreezeDark.colors;
            // libadwaita's are its standalone colours: the state's colour at an
            // OKLab lightness of 0.5 at most (light) or 0.85 at least (dark)
            case Ink::POSITIVE:
                return breeze ? 0x27AE60 : dark ? 0x78E9AB
                                                : 0x007C3D;
            case Ink::NEUTRAL:
                return breeze ? 0xF67400 : dark ? 0xFFC252
                                                : 0x905400;
            case Ink::NEGATIVE:
                return breeze ? 0xDA4453 : dark ? 0xFF938C
                                                : 0xC30000;
            case Ink::HIGHLIGHTED_TEXT:
                return 0xFFFFFF;
            default:
                return 0;
        }
    }
} // namespace icon_theme
} // namespace aurore
