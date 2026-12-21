# SDL3 for the PS5 (the SDL3 + SDL_GPU prototype, docs/platforms.md): SDL's
# dummy video, audio and joystick drivers, patched by SDL-PS5 so the console's
# Vulkan (RADV, linked into the title) draws SDL_GPU's frames, and the glue that
# gives them a surface, a controller (scePad) and sound (sceAudioOut).
#
#   include(sdl-ps5.cmake)
#   aurore_ps5_sdl3(<SDL3 source dir> <prefix of the hooks>)
#
# sets, in the caller's scope:
#   AURORE_PS5_SDL_LIB   the SDL3 target to link (SDL3::SDL3-static)
#   AURORE_PS5_SDL_GLUE  the glue's sources: compile them into the program itself
#                        (SDL declares their hooks weak: from a static library
#                        the linker would not pull them in)
# The submodule is not touched: the patch runs on a copy in the build folder.

include_guard(GLOBAL)
include(FetchContent)

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/sdl-ps5.env" _sdl_ps5_env)
foreach (_line IN LISTS _sdl_ps5_env)
    if (_line MATCHES "^([A-Z_0-9]+)=(.*)$")
        set(${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif ()
endforeach ()

function (aurore_ps5_sdl3 sdl_src prefix)
    if (NOT EXISTS "${sdl_src}/CMakeLists.txt")
        message(FATAL_ERROR "SDL3 is not in ${sdl_src}: git submodule update --init library/lib/extern/SDL3")
    endif ()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)

    # The kit, at its pinned commit (FETCHCONTENT_SOURCE_DIR_SDL_PS5 points at a
    # local checkout instead). It has no CMakeLists.txt: this only fetches it.
    FetchContent_Declare(sdl_ps5 GIT_REPOSITORY "${SDL_PS5_REPO}" GIT_TAG "${SDL_PS5_COMMIT}" GIT_SHALLOW OFF)
    FetchContent_MakeAvailable(sdl_ps5)
    FetchContent_GetProperties(sdl_ps5 SOURCE_DIR kit)

    # A patched copy of SDL3, made again when the pin or SDL3 changes
    set(dst "${CMAKE_BINARY_DIR}/sdl3-ps5")
    file(SHA1 "${sdl_src}/CMakeLists.txt" sdl_sha)
    set(stamp "${SDL_PS5_COMMIT} ${sdl_sha} ${prefix}")
    set(done "")
    if (EXISTS "${dst}/.aurore-ps5-stamp")
        file(READ "${dst}/.aurore-ps5-stamp" done)
    endif ()
    if (NOT done STREQUAL stamp)
        file(REMOVE_RECURSE "${dst}")
        file(COPY "${sdl_src}/" DESTINATION "${dst}" PATTERN ".git" EXCLUDE)
        # -I: no site or user directory on the interpreter's path
        execute_process(COMMAND "${Python3_EXECUTABLE}" -I "${kit}/patches/sdl3.py" "${dst}" --prefix "${prefix}"
                        RESULT_VARIABLE patched OUTPUT_VARIABLE out ERROR_VARIABLE out)
        if (NOT patched EQUAL 0)
            file(REMOVE_RECURSE "${dst}")
            message(FATAL_ERROR "SDL-PS5's patch does not apply to ${sdl_src} (SDL3 changed its dummy drivers?):\n${out}")
        endif ()
        file(WRITE "${dst}/.aurore-ps5-stamp" "${stamp}")
    endif ()

    # What the console lacks, switched off (SDL-PS5's docs/porting-your-game.md);
    # SDL_VULKAN stays on: the patched dummy driver needs it
    foreach (opt SDL_X11 SDL_WAYLAND SDL_KMSDRM SDL_OPENGL SDL_OPENGLES SDL_DISKAUDIO SDL_OSS SDL_ALSA
                 SDL_PULSEAUDIO SDL_PIPEWIRE SDL_JACK SDL_SNDIO SDL_DBUS SDL_IBUS SDL_LIBUDEV SDL_HIDAPI
                 SDL_HAPTIC SDL_SENSOR SDL_CAMERA SDL_DIALOG SDL_TRAY SDL_LIBURING SDL_TESTS SDL_EXAMPLES
                 SDL_TEST_LIBRARY SDL_SHARED SDL_INSTALL)
        set(${opt} OFF CACHE BOOL "" FORCE)
    endforeach ()
    # SDL_UNIX_CONSOLE_BUILD: SDL's check that X11 or Wayland is there is for desktops
    foreach (opt SDL_STATIC SDL_VULKAN SDL_GPU SDL_DUMMYVIDEO SDL_DUMMYAUDIO SDL_VIRTUAL_JOYSTICK SDL_UNIX_CONSOLE_BUILD)
        set(${opt} ON CACHE BOOL "" FORCE)
    endforeach ()
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory("${dst}" "${CMAKE_BINARY_DIR}/sdl3-ps5-build" EXCLUDE_FROM_ALL)

    # The glue, built with the hooks' prefix; vulkan.h comes with SDL's own headers
    set(glue "${kit}/glue/sdl_vulkan.cpp" "${kit}/glue/sdl_io.cpp")
    set_source_files_properties(${glue} PROPERTIES
        COMPILE_DEFINITIONS "SDLPS5_PREFIX=${prefix}"
        INCLUDE_DIRECTORIES "${kit}/glue;${dst}/include;${dst}/src/video/khronos"
        # a third party's code, not held to Aurore's warnings
        COMPILE_OPTIONS "-w"
        SKIP_UNITY_BUILD_INCLUSION ON)
    set(AURORE_PS5_SDL_LIB SDL3::SDL3-static PARENT_SCOPE)
    set(AURORE_PS5_SDL_GLUE ${glue} PARENT_SCOPE)
endfunction ()
