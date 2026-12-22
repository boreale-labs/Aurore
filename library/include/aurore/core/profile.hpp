// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace aurore
{

/// The `schema` of a profile file this version reads (PROFILE_SCHEMA in
/// profile.cpp). A newer one is taken as absent, never as an error, and the
/// file is never written over.
inline constexpr int PROFILE_SCHEMA = 1;

/// The id of the neutral profile every other one falls back to.
inline constexpr const char* PROFILE_NEUTRAL = "aurore";

/// The id of the profile in use when nobody chose one: Cadran's look (docs/cadran.md).
inline constexpr const char* PROFILE_DEFAULT = "boreale";

/**
 * A platform profile: how the interface looks and behaves as a whole, as
 * data. Four parts (docs/profiles.md): the `[components]` variants it picks
 * (sidebar, dialog, toast, button, focus...), its `[behavior]` rules, the
 * `[providers]` it asks the system for (font, icons, accent, sounds), and
 * `[colors]`, `[light]`, `[dark]` and `[metrics]` tokens in the format of a theme file.
 *
 * Read so far: `[colors]`, `[light]`, `[dark]`, `[metrics]`, `[type]`, `[motion]`, `[scroll]`, `[providers] accent` and `window`,
 * `[behavior] glyphs`, `confirm`, `caret`, `pointer`, `haptics`, `type-ahead` and `type-ahead-dropdown`; the other keys change no rendering yet. Keys it does not know are kept in `unknown`
 * (section.key) and logged, so a newer file loses nothing.
 */
struct Profile
{
    int schema = PROFILE_SCHEMA;
    std::string id; ///< `[profile] id`, lower case: "aurore", "windows"...
    std::string name; ///< `name`, for the picker
    std::string inherit; ///< `inherit`: "builtin:aurore" or another profile's id
    std::vector<std::string> variants; ///< `[profile] variants`: light, dark
    std::map<std::string, std::string> components; ///< `[components]`: slot -> variant
    std::map<std::string, std::string> behavior; ///< `[behavior]`: key -> value
    std::map<std::string, std::vector<std::string>> providers; ///< `[providers]`: resource -> choices, in order
    std::map<std::string, std::string> motion; ///< `[motion]`: role -> "duration curve" (core/motion.hpp)
    std::map<std::string, std::string> scroll; ///< `[scroll]`: how a list moves, its bar (core/scroll_physics.hpp)
    std::map<std::string, std::string> elevation; ///< `[elevation]`: what is lifted -> shadows, tone, material (core/elevation.hpp)
    std::map<std::string, std::string> colors; ///< `[colors]` (a theme's palette and keys), for both variants
    std::map<std::string, std::string> light; ///< `[light]`: the same, for the light variant
    std::map<std::string, std::string> dark; ///< `[dark]`: the same, for the dark one
    std::map<std::string, std::string> metrics; ///< `[metrics]` (a theme's keys)
    std::map<std::string, std::string> type; ///< `[type]`: role -> `size, line, weight` (core/type_scale.hpp)
    std::map<std::string, std::string> unknown; ///< what no section above knows
};

/// What parseProfile() made of a text.
struct ProfileParse
{
    bool ok    = false; ///< false: nothing to register (invalid, or a newer schema)
    bool newer = false; ///< its `schema` is newer than PROFILE_SCHEMA: taken as absent
    Profile profile;
    std::vector<std::string> warnings; ///< "line N: ..." for what was skipped
};

/// Reads the text of a profile file (a theme-like INI). Never throws; a text
/// without a `[profile] id` is not ok.
ProfileParse parseProfile(std::string_view text);

/// The neutral profile `aurore`: the core's own views, no component variant, no
/// provider.
Profile neutralProfile();

/// The texts of the profiles built into the library, compiled in by
/// cmake/AuroreProfiles.cmake: the platforms' (resources/profiles/*.theme) and
/// Cadran's `boreale` (library/lib/cadran/profiles).
std::vector<std::string_view> builtinProfileTexts();

/// The profiles known by id: the neutral one, then whatever is registered.
class ProfileRegistry
{
  public:
    ProfileRegistry();

    /// Adds or replaces a profile (the same id). A profile with an empty id is refused.
    bool add(Profile profile);
    /// Parses and adds a profile file's text; the parse is returned for its warnings.
    ProfileParse addText(std::string_view text);
    /// nullptr when unknown.
    const Profile* find(std::string_view id) const;
    std::vector<std::string> ids() const;

    /// The profile `id` with what it inherits filled in (`inherit`, a cycle
    /// or an unknown parent stops at the neutral profile). Unknown id: the
    /// neutral profile. `warnings` gets what went wrong on the way.
    Profile resolve(std::string_view id, std::vector<std::string>* warnings = nullptr) const;

  private:
    std::map<std::string, Profile, std::less<>> profiles;
};

/// Which profile applies, strongest first: the environment/`--profile`
/// (`forced`), the app's (`app`), the user's preference (`user`), then
/// PROFILE_DEFAULT (the neutral one where it is not registered). An id the
/// registry does not know is skipped. `why` receives the winner's origin for
/// the log.
std::string chooseProfile(const ProfileRegistry& registry, std::string_view forced, std::string_view app,
    std::string_view user, std::string* why = nullptr);

} // namespace aurore
