# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

# Host suites: Cadran's plain C++ parts (palettes, Markdown, text helpers),
# each built without a window and linked only to the sources it tests.
# ctest -R host runs them.
set(CADRAN_SRC ${PROJECT_SOURCE_DIR}/library/lib/cadran)

function(aurore_host_test name)
    add_executable(aurore_host_${name} ${ARGN})
    target_include_directories(aurore_host_${name} PRIVATE ${PROJECT_SOURCE_DIR}/library/include ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(aurore_host_${name} PRIVATE cxx_std_23)
    target_compile_definitions(aurore_host_${name} PRIVATE AURORE_SOURCE_RESOURCES="${PROJECT_SOURCE_DIR}/resources/")
    add_test(NAME host_${name} COMMAND aurore_host_${name})
endfunction()

# Every ink at 4.5:1 on its surfaces, the focus ring at 3:1 (WCAG)
aurore_host_test(contrast contrast_tests.cpp)

# Text from GitHub cleaned, and GitHub-flavoured Markdown as blocks
aurore_host_test(markdown markdown_tests.cpp ${CADRAN_SRC}/util/safe_text.cpp ${CADRAN_SRC}/util/markdown.cpp)

# ui::guarded: a callback that does nothing once its screen is gone
aurore_host_test(guarded guarded_tests.cpp)

# The screen rest's timing: idle, warning, dark, the wake-up
aurore_host_test(screen_rest screen_rest_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/screen_rest.cpp)

# Services that did not start: kept, coded as the console shows them, said in one text
aurore_host_test(service_failures service_failures_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/service_failures.cpp)

# StringMap: a table of strings searched by string_view, no allocation
aurore_host_test(string_map string_map_tests.cpp)

# The counted CPU boost: first holder on, last off, from any thread
aurore_host_test(cpu_boost cpu_boost_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/cpu_boost.cpp)
find_package(Threads REQUIRED)
target_link_libraries(aurore_host_cpu_boost PRIVATE Threads::Threads)

# aurore/compat: the standard library's move_only_function, generator and
# stacktrace where it has them, then the bundled ones (AURORE_COMPAT_FALLBACK)
aurore_host_test(compat compat_tests.cpp)
aurore_host_test(compat_fallback compat_tests.cpp)
target_compile_definitions(aurore_host_compat_fallback PRIVATE AURORE_COMPAT_FALLBACK)

# A duration set with the stick: 15 minutes a press, whole hours when held
aurore_host_test(held_step held_step_tests.cpp ${CADRAN_SRC}/util/held_step.cpp)

# The text helpers over Cadran's real catalogs (ui/tr.hpp without Aurore)
aurore_host_test(cadran_text cadran_text_tests.cpp ${CADRAN_SRC}/ui/cadran_text.cpp)
aurore_host_test(format_text format_text_tests.cpp ${CADRAN_SRC}/ui/format_text.cpp)
foreach (name cadran_text format_text)
    target_compile_definitions(aurore_host_${name} PRIVATE AURORE_CADRAN_HOST_I18N)
endforeach ()

# The header's build tag (cadran/util/build_label.hpp)
aurore_host_test(build_label build_label_tests.cpp)

# core/hooks.hpp: the event and the decision shapes, the token, a hook nobody subscribed to
aurore_host_test(hooks hooks_tests.cpp)
target_link_libraries(aurore_host_hooks PRIVATE Threads::Threads)

# HookTokens kept in globals, freed after the library's own statics: the lists
# they unplug from are still there. The real library, and AddressSanitizer on
# the test where it links (a double free in the library is caught too)
aurore_host_test(exit_tokens exit_tokens_tests.cpp)
target_link_libraries(aurore_host_exit_tokens PRIVATE Aurore::aurore)
include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_FLAGS -fsanitize=address)
check_cxx_source_compiles("int main() { return 0; }" AURORE_HAVE_ASAN)
unset(CMAKE_REQUIRED_FLAGS)
if (AURORE_HAVE_ASAN AND NOT MSVC)
    target_compile_options(aurore_host_exit_tokens PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(aurore_host_exit_tokens PRIVATE -fsanitize=address)
    # Leaks aside: the lists are kept on purpose
    set_tests_properties(host_exit_tokens PROPERTIES ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0")
endif ()

# core/inflate.hpp: zlib streams (the compressed catalogs), against Python's zlib
aurore_host_test(inflate inflate_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/inflate.cpp)

# Platform profiles: the file format (absent, newer schema, unknown keys),
# the registry, inheritance and which profile wins
include(${PROJECT_SOURCE_DIR}/library/cmake/AuroreProfiles.cmake)
aurore_generate_profiles(AURORE_PROFILES_SRC ${PROJECT_SOURCE_DIR}/resources/profiles
    ${PROJECT_SOURCE_DIR}/library/lib/cadran/profiles)
aurore_host_test(profile profile_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/profile.cpp ${AURORE_PROFILES_SRC})

# The motion engine: Bezier and spring curves, the text a profile writes them in,
# the roles and the system's animation speed, and the native profiles' `[motion]`
aurore_host_test(motion motion_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/curve.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/motion.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/logger.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/profile.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/system_appearance.cpp ${AURORE_PROFILES_SRC})
target_include_directories(aurore_host_motion PRIVATE ${PROJECT_SOURCE_DIR}/library/lib/extern/tweeny/include ${PROJECT_SOURCE_DIR}/library/include/aurore/extern)

# How a list moves: flings, edges and wheel against the platforms' formulas, the
# `[scroll]` section of a profile and the system's wheel lines
aurore_host_test(scroll scroll_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/scroll_physics.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/curve.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/motion.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/logger.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/profile.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/system_appearance.cpp)
target_include_directories(aurore_host_scroll PRIVATE ${PROJECT_SOURCE_DIR}/library/lib/extern/tweeny/include ${PROJECT_SOURCE_DIR}/library/include/aurore/extern)

# The page transitions of each platform as functions of time
aurore_host_test(page_transition page_transition_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/page_transition_curves.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/motion.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/curve.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/logger.cpp)
target_include_directories(aurore_host_page_transition PRIVATE ${PROJECT_SOURCE_DIR}/library/lib/extern/tweeny/include ${PROJECT_SOURCE_DIR}/library/include/aurore/extern)

# How a surface is lifted: the `[elevation]` of a profile, its shadows against a
# box blurred for real, the tones
aurore_host_test(elevation elevation_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/elevation.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/dynamic_color.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/system_appearance.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/profile.cpp ${AURORE_PROFILES_SRC})

# The gap test: each native profile against its design guide's reference table
# (tests/references/guides/<id>.json)
aurore_host_test(profile_reference profile_reference_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/controls.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/navigation.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/profile.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/type_scale.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/motion.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/curve.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/logger.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/page_transition_curves.cpp ${AURORE_PROFILES_SRC})
target_include_directories(aurore_host_profile_reference PRIVATE ${PROJECT_SOURCE_DIR}/library/lib/extern/tweeny/include ${PROJECT_SOURCE_DIR}/library/include/aurore/extern)
target_compile_definitions(aurore_host_profile_reference PRIVATE AURORE_GUIDE_REFERENCES="${PROJECT_SOURCE_DIR}/tests/references/guides/")

# The type scale of a profile: the `[type]` roles, their reading and the metrics they set
aurore_host_test(type_scale type_scale_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/type_scale.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/profile.cpp)

# Font providers: a profile's `font` list per platform, and the variable-font check
aurore_host_test(font_provider font_provider_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/font_provider.cpp)

# Icon providers: a profile's `icons` list per platform, a logical name's glyph,
# a Material code point translated to the active provider's
aurore_host_test(icon_provider icon_provider_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/icon_provider.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/icon_theme.cpp)
aurore_host_test(icon_theme icon_theme_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/icon_theme.cpp)

# The window materials: names, a profile's list, Windows' numbers
aurore_host_test(window_material window_material_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/window_material.cpp)

# The caret's blink, the pointer's and the vibrations' names, the system's sounds
aurore_host_test(feedback feedback_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/feedback.cpp)

# Letters typed in a list: how lines are compared and each platform's rule
aurore_host_test(type_ahead type_ahead_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/type_ahead.cpp)

# The system's accent: what each provider reads (portal, registry, macOS index),
# a value that makes no colour, the contrast fallback, the derived theme's text
aurore_host_test(system_appearance system_appearance_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/system_appearance.cpp)

# Dynamic colour: HCT against Material's published values, the palettes of a
# seed, the gamut, the derived theme text, Windows' accent palette
aurore_host_test(dynamic_color dynamic_color_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/dynamic_color.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/system_appearance.cpp
    ${PROJECT_SOURCE_DIR}/library/lib/core/profile.cpp ${AURORE_PROFILES_SRC})

# The on-screen keyboard's model: pages, limits, the keys a mask removes, UTF-8
aurore_host_test(osk_model osk_model_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/osk_model.cpp)

# Controller glyph sets: the controller's name to a set, `[behavior] glyphs`,
# and each button's glyph in each set (input.hpp wants nanovg's header)
aurore_host_test(glyphs glyphs_tests.cpp ${PROJECT_SOURCE_DIR}/library/lib/core/glyphs.cpp)
target_include_directories(aurore_host_glyphs PRIVATE ${PROJECT_SOURCE_DIR}/library/lib/extern/nanovg/src ${PROJECT_SOURCE_DIR}/library/include/aurore/extern)
