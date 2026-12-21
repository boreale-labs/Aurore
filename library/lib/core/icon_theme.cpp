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
#include <cstdlib>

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
            { "info", "dialog-information-symbolic", "dialog-information" },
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
        };

        constexpr std::string_view ADWAITA_CATEGORIES[] = { "actions", "ui", "status", "places", "devices", "apps", "categories", "emblems", "mimetypes", "legacy", "emotes" };
        constexpr std::string_view BREEZE_CATEGORIES[]  = { "status", "actions", "places", "devices", "emblems", "apps", "categories", "preferences", "mimetypes", "applets" };
        constexpr std::string_view BREEZE_SIZES[]       = { "22", "24", "16" };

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

    std::string find(const std::vector<std::string>& dirs, std::string_view id, std::string_view logical, Entry* entryOut)
    {
        Entry e = entry(id, logical);
        if (entryOut)
            *entryOut = e;
        if (e.file.empty())
            return {};
        std::string_view name = folder(id);
        for (const auto& dir : dirs)
        {
            std::string base = join(dir, name);
            if (!isDir(base))
                continue;
            if (id == "adwaita")
            {
                for (auto cat : ADWAITA_CATEGORIES)
                {
                    std::string path = join(join(join(base, "symbolic"), cat), e.file + ".svg");
                    if (exists(path))
                        return path;
                }
            }
            else
            {
                for (auto cat : BREEZE_CATEGORIES)
                    for (auto size : BREEZE_SIZES)
                    {
                        std::string path = join(join(join(base, cat), size), e.file + ".svg");
                        if (exists(path))
                            return path;
                    }
            }
        }
        return {};
    }
} // namespace icon_theme
} // namespace aurore
