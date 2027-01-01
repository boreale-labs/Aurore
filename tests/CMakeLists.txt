# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

# The demo's views, without its main(): what the tests, the bench and
# aurore-preview show
file(GLOB_RECURSE DEMO_VIEWS_SRC CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/examples/demo/src/*.cpp)
list(REMOVE_ITEM DEMO_VIEWS_SRC ${PROJECT_SOURCE_DIR}/examples/demo/src/main.cpp)
add_library(aurore_demo_views STATIC ${DEMO_VIEWS_SRC})
target_include_directories(aurore_demo_views PUBLIC ${PROJECT_SOURCE_DIR}/examples/demo/include ${PROJECT_SOURCE_DIR}/examples/demo)
target_link_libraries(aurore_demo_views PUBLIC Aurore::aurore)

# Test cases over the demo (ctest runs each in a process of its own)
add_executable(aurore_tests unit/demo_tests.cpp)
target_link_libraries(aurore_tests PRIVATE aurore_demo_views Aurore::test)
aurore_add_tests(aurore_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# openBrowser(): accepted links, no shell between the link and the opener
add_executable(aurore_open_url_tests unit/open_url_tests.cpp)
target_link_libraries(aurore_open_url_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_open_url_tests)

# The screen rest: warning, dark panel, the waking press kept from the screen
add_executable(aurore_screen_rest_tests unit/screen_rest_tests.cpp)
target_link_libraries(aurore_screen_rest_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_screen_rest_tests)

# Services that did not start: the screen of the first frame
add_executable(aurore_service_failures_tests unit/service_failures_tests.cpp)
target_link_libraries(aurore_service_failures_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_service_failures_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The counted CPU boost reaches the platform at the first holder and the last release
add_executable(aurore_cpu_boost_tests unit/cpu_boost_tests.cpp)
target_link_libraries(aurore_cpu_boost_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_cpu_boost_tests)

# The exit held back while a critical section runs
add_executable(aurore_quit_deferred_tests unit/quit_deferred_tests.cpp)
target_link_libraries(aurore_quit_deferred_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_quit_deferred_tests)

# A profile's font providers: no system font under the harness, text still drawn with them
add_executable(aurore_font_provider_tests unit/font_provider_tests.cpp)
target_link_libraries(aurore_font_provider_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_font_provider_tests)

# The on-screen keyboard (the PS5's): the pad, a tap, the limit, submit and cancel
add_executable(aurore_osk_tests unit/osk_tests.cpp)
target_link_libraries(aurore_osk_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_osk_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The core's hooks: one registry, and what they write to the log
add_executable(aurore_hooks_tests unit/hooks_tests.cpp)
target_link_libraries(aurore_hooks_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_hooks_tests)

# Pictures too large are refused before they are decoded
add_executable(aurore_image_limits_tests unit/image_limits_tests.cpp)
target_link_libraries(aurore_image_limits_tests PRIVATE Aurore::test)
target_compile_definitions(aurore_image_limits_tests PRIVATE AURORE_SOURCE_RESOURCES="${PROJECT_SOURCE_DIR}/resources/")
aurore_add_tests(aurore_image_limits_tests)

# The image cache keeps to its capacity; an action may edit its view's actions
add_executable(aurore_cache_tests unit/cache_tests.cpp)
target_link_libraries(aurore_cache_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_cache_tests)

# A text too long for its label is cut inside it, whatever its alignment
add_executable(aurore_label_tests unit/label_tests.cpp)
target_link_libraries(aurore_label_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_label_tests)

# The emoji of a text are drawn in it, each shortcode with its picture
add_executable(aurore_emoji_tests unit/emoji_tests.cpp)
target_link_libraries(aurore_emoji_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_emoji_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# A box never keeps naming a descendant that was removed or freed
add_executable(aurore_focus_tests unit/focus_tests.cpp)
target_link_libraries(aurore_focus_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_focus_tests)

# What a native profile lifts over the screen: shadows, tones, blur and dim
add_executable(aurore_elevation_tests unit/elevation_tests.cpp)
target_link_libraries(aurore_elevation_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_elevation_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The profile's component variants (sidebar, dialog, toast, button, focus)
add_executable(aurore_variants_tests unit/variants_tests.cpp)
target_link_libraries(aurore_variants_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_variants_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)
add_executable(aurore_navigation_tests unit/navigation_tests.cpp)
target_link_libraries(aurore_navigation_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_navigation_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)
add_executable(aurore_native_list_tests unit/native_list_tests.cpp)
target_link_libraries(aurore_native_list_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_native_list_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)
add_executable(aurore_native_dropdown_tests unit/native_dropdown_tests.cpp)
target_link_libraries(aurore_native_dropdown_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_native_dropdown_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# What Cadran draws as the desktops do: buttons, chips, badges, counts, cards
add_executable(aurore_cadran_native_tests unit/cadran_native_tests.cpp)
target_link_libraries(aurore_cadran_native_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_cadran_native_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The text size changed while a list is shown: every row type, each platform's look
add_executable(aurore_text_scale_tests unit/text_scale_tests.cpp)
target_link_libraries(aurore_text_scale_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_text_scale_tests)

# The mosaique profile: its tiles, tabs, column, side sheet and colours
add_executable(aurore_mosaic_tests unit/mosaic_tests.cpp)
target_link_libraries(aurore_mosaic_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_mosaic_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The horizon profile: its places, the line of the shore, the lake, on the demo's screen
add_executable(aurore_horizon_tests unit/horizon_tests.cpp)
target_link_libraries(aurore_horizon_tests PRIVATE aurore_demo_views Aurore::test)
aurore_add_tests(aurore_horizon_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The header bar of GNOME and KDE
add_executable(aurore_native_header_tests unit/native_header_tests.cpp)
target_link_libraries(aurore_native_header_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_native_header_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# XML layouts: bounds, errors
add_executable(aurore_parser_tests unit/parser_tests.cpp)
target_link_libraries(aurore_parser_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_parser_tests)

# The density: the style's lengths, dp in XML
add_executable(aurore_density_tests unit/density_tests.cpp)
target_link_libraries(aurore_density_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_density_tests)

# The switch profile: built in, no metric changes, the layers of the style
add_executable(aurore_profile_switch_tests unit/profile_switch_tests.cpp)
target_link_libraries(aurore_profile_switch_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_profile_switch_tests)

# The vita, 3ds and ps4 profiles: built in, the forms and glyphs of their hardware, a picture each
add_executable(aurore_profile_hardware_tests unit/profile_hardware_tests.cpp)
target_link_libraries(aurore_profile_hardware_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_profile_hardware_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# Font weights (a variable font's axis, a static face per weight) and a profile's type roles
add_executable(aurore_font_weight_tests unit/font_weight_tests.cpp)
target_link_libraries(aurore_font_weight_tests PRIVATE Aurore::test)
target_compile_definitions(aurore_font_weight_tests PRIVATE AURORE_TEST_FONTS="${CMAKE_CURRENT_SOURCE_DIR}/fonts/"
    AURORE_TEST_RESOURCES="${PROJECT_SOURCE_DIR}/resources/")
aurore_add_tests(aurore_font_weight_tests)

# The system's text rasterizer (DirectWrite, FreeType), without a window
add_executable(aurore_native_text_tests native_text_tests.cpp)
target_link_libraries(aurore_native_text_tests PRIVATE Aurore::aurore)
add_test(NAME aurore_native_text COMMAND aurore_native_text_tests
    ${PROJECT_SOURCE_DIR}/resources/font/aurore_text.ttf ${CMAKE_CURRENT_SOURCE_DIR}/fonts/aurore_variable_test.ttf)

# The kde, android, ios and web profiles: forms, metrics, a drawn screen and dialog
add_executable(aurore_profile_kde_android_ios_web_tests unit/profile_kde_android_ios_web_tests.cpp)
target_link_libraries(aurore_profile_kde_android_ios_web_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_profile_kde_android_ios_web_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The system's accent as a derived theme, by profile (`[providers] accent = system`)
add_executable(aurore_profile_accent_tests unit/profile_accent_tests.cpp)
target_link_libraries(aurore_profile_accent_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_profile_accent_tests)

# The icons of a system icon theme (Breeze, Adwaita), drawn from a theme the test writes; Linux only
if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(aurore_icon_theme_tests unit/icon_theme_tests.cpp)
    target_link_libraries(aurore_icon_theme_tests PRIVATE Aurore::test)
    aurore_add_tests(aurore_icon_theme_tests)
endif ()

# The desktop profiles (windows, macos, gnome) and the choice of the one that matches the desktop
add_executable(aurore_profile_native_n7_tests unit/profile_native_n7_tests.cpp)
target_link_libraries(aurore_profile_native_n7_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_profile_native_n7_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The controller's button pictures by profile and by controller (`[behavior] glyphs`, `confirm`)
add_executable(aurore_profile_glyphs_tests unit/profile_glyphs_tests.cpp)
target_link_libraries(aurore_profile_glyphs_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_profile_glyphs_tests)

add_executable(aurore_profile_sounds_tests unit/profile_sounds_tests.cpp)
target_link_libraries(aurore_profile_sounds_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_profile_sounds_tests)

# The motion engine: Bezier and spring steps, the roles of a profile's `[motion]`, the system's speed
add_executable(aurore_motion_tests unit/motion_tests.cpp)
target_link_libraries(aurore_motion_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_motion_tests)

# The caret, the pointer, the vibrations and the system's sounds by profile
add_executable(aurore_profile_feedback_tests unit/profile_feedback_tests.cpp)
target_link_libraries(aurore_profile_feedback_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_profile_feedback_tests)

# Letters typed on a keyboard in the lists and the drop-down lists, by profile
add_executable(aurore_type_ahead_tests unit/type_ahead_tests.cpp)
target_link_libraries(aurore_type_ahead_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_type_ahead_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

add_executable(aurore_window_material_tests unit/window_material_tests.cpp)
target_link_libraries(aurore_window_material_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_window_material_tests REFERENCES ${CMAKE_CURRENT_SOURCE_DIR}/references)

# The platform's own scrolling: wheel, edges, flings and bar (`[scroll]` of a profile)
add_executable(aurore_scroll_tests unit/scroll_tests.cpp)
target_link_libraries(aurore_scroll_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_scroll_tests)

# Pages and dialogs that move as the profile's platform does, and what interrupts them
add_executable(aurore_page_transition_tests unit/page_transition_tests.cpp)
target_link_libraries(aurore_page_transition_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_page_transition_tests)

# The classes of width: compact:, medium:, expanded: in XML
add_executable(aurore_width_tests unit/width_tests.cpp)
target_link_libraries(aurore_width_tests PRIVATE Aurore::test)
aurore_add_tests(aurore_width_tests)

# The SDL driver's input (SDL2 or SDL3), on a virtual controller
if ((USE_SDL2 OR USE_SDL3) AND PLATFORM_DESKTOP)
    add_executable(aurore_sdl_input_tests unit/sdl_input_tests.cpp)
    target_link_libraries(aurore_sdl_input_tests PRIVATE Aurore::test)
    aurore_add_tests(aurore_sdl_input_tests)
endif ()

# libFuzzer targets, with clang: -DAURORE_BUILD_FUZZERS=ON (docs/testing.md)
option(AURORE_BUILD_FUZZERS "Build the libFuzzer targets of tests/fuzz (clang)" OFF)
if (AURORE_BUILD_FUZZERS)
    set(FUZZ_FLAGS -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
    add_executable(aurore_fuzz_markdown fuzz/markdown_fuzz.cpp
            ${PROJECT_SOURCE_DIR}/library/lib/cadran/util/markdown.cpp
            ${PROJECT_SOURCE_DIR}/library/lib/cadran/util/safe_text.cpp)
    target_include_directories(aurore_fuzz_markdown PRIVATE ${PROJECT_SOURCE_DIR}/library/include)
    target_compile_features(aurore_fuzz_markdown PRIVATE cxx_std_23)
    target_compile_options(aurore_fuzz_markdown PRIVATE ${FUZZ_FLAGS})
    target_link_options(aurore_fuzz_markdown PRIVATE ${FUZZ_FLAGS})

    # A theme file, read by the library itself: built for the fuzzer too, so
    # that it follows the paths taken inside it (this build is for fuzzing)
    target_compile_options(aurore PRIVATE -fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer)
    add_executable(aurore_fuzz_theme fuzz/theme_fuzz.cpp)
    target_link_libraries(aurore_fuzz_theme PRIVATE Aurore::aurore)
    target_compile_options(aurore_fuzz_theme PRIVATE ${FUZZ_FLAGS})
    target_link_options(aurore_fuzz_theme PRIVATE ${FUZZ_FLAGS})
endif ()

# Tasks coming back to a view from another thread, task queues, events
add_executable(aurore_async_tests unit/async_tests.cpp)
target_link_libraries(aurore_async_tests PRIVATE Aurore::test)
target_compile_definitions(aurore_async_tests PRIVATE AURORE_SOURCE_RESOURCES="${PROJECT_SOURCE_DIR}/resources/")
aurore_add_tests(aurore_async_tests)

# Every translation catalog parses and is loaded
add_executable(aurore_i18n_tests unit/i18n_tests.cpp)
target_link_libraries(aurore_i18n_tests PRIVATE Aurore::test)
target_compile_definitions(aurore_i18n_tests PRIVATE AURORE_SOURCE_RESOURCES="${PROJECT_SOURCE_DIR}/resources/")
aurore_add_tests(aurore_i18n_tests)

# The debugging aids' environment variables, only in a build with AURORE_DEV_TOOLS
add_executable(aurore_dev_tools_tests unit/dev_tools_tests.cpp)
target_link_libraries(aurore_dev_tools_tests PRIVATE Aurore::test)
target_compile_definitions(aurore_dev_tools_tests PRIVATE ${AURORE_DEV_TOOLS_DEFINITION})
aurore_add_tests(aurore_dev_tools_tests)


# The main loop's cost on the demo (Profiler), checked against a baseline
add_executable(aurore_bench bench.cpp)
target_link_libraries(aurore_bench PRIVATE aurore_demo_views Aurore::test)
add_test(NAME aurore_bench COMMAND aurore_bench --check ${CMAKE_CURRENT_SOURCE_DIR}/bench_baseline.json)

# An XML layout drawn to a PNG
add_executable(aurore-preview preview.cpp)
target_link_libraries(aurore-preview PRIVATE aurore_demo_views Aurore::test)
add_test(NAME aurore_preview
        COMMAND aurore-preview ${PROJECT_SOURCE_DIR}/resources/xml/tabs/layout.xml --theme light --lang fr --size 960x540
                -o ${CMAKE_CURRENT_BINARY_DIR}/test-output/preview_layout.png)
set_tests_properties(aurore_bench aurore_preview PROPERTIES TIMEOUT 300)
# It times the main loop: nothing runs beside it under ctest -j
set_tests_properties(aurore_bench PROPERTIES RUN_SERIAL TRUE)

# docs/xml-attributes.md as the sources register the attributes
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME xml_attributes_doc COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/check/xml_attributes.py --check)
endif()

# Cadran's plain C++ parts, without a window
add_subdirectory(host)

# The demo's screens drawn to PNGs, to look at them in a language, a theme
# and a size at once
add_executable(aurore-tour tour.cpp)
target_link_libraries(aurore-tour PRIVATE aurore_demo_views Aurore::test)

# The website's own pictures: the home page's first screen, and one screen on
# every profile (site/README.md, "The pictures")
add_executable(aurore-site-shots site_shots.cpp)
target_link_libraries(aurore-site-shots PRIVATE aurore_demo_views Aurore::test)

# The pixel bench's reference scenes (docs/reference-bench.md): stills and
# films on a clock driven by hand, for tools/refcompare
add_executable(aurore-scenes scenes.cpp)
target_link_libraries(aurore-scenes PRIVATE aurore_demo_views Aurore::test)
if(Python3_Interpreter_FOUND)
    add_test(NAME aurore_scenes_determinism
            COMMAND ${CMAKE_COMMAND} -DSCENES=$<TARGET_FILE:aurore-scenes> -DOUT=${CMAKE_CURRENT_BINARY_DIR}/test-output/scenes
                    -DPYTHON=${Python3_EXECUTABLE} -DCOMPARE=${PROJECT_SOURCE_DIR}/tools/refcompare/refcompare.py
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/scenes_determinism.cmake)
    set_tests_properties(aurore_scenes_determinism PROPERTIES TIMEOUT 600)
    # refcompare's arithmetic (needs numpy; skipped where it is missing)
    add_test(NAME refcompare_selftest COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/refcompare/refcompare.py selftest)
    set_tests_properties(refcompare_selftest PROPERTIES SKIP_RETURN_CODE 77)
    # curvefit finds known curves again (needs numpy as well, not ffmpeg)
    add_test(NAME curvefit_selftest COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/refcompare/curvefit.py selftest)
    set_tests_properties(curvefit_selftest PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
endif()
