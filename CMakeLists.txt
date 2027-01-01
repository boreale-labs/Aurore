# SPDX-FileCopyrightText: borealis contributors
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20...3.31)

set(AURORE_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/library)

# The demo in a browser (platforms/web/README.md): the desktop build, compiled by
# Emscripten (emcmake), with SDL3 (or SDL2: -DAURORE_WINDOW=SDL2) and
# OpenGL ES 3 (WebGL 2) from Emscripten's own ports. Its toolchain file is
# only read by project(), below.
set(AURORE_WEB OFF)
if (CMAKE_TOOLCHAIN_FILE MATCHES "Emscripten\\.cmake$")
    set(AURORE_WEB ON)
    set(AURORE_PLATFORM DESKTOP CACHE STRING "" FORCE)
    string(TOUPPER "${AURORE_WINDOW}" AURORE_WINDOW)
    if (NOT AURORE_WINDOW STREQUAL "SDL2")
        set(AURORE_WINDOW SDL3)
    endif ()
    set(AURORE_WINDOW ${AURORE_WINDOW} CACHE STRING "" FORCE)
    string(REPLACE "SDL" "" AURORE_WEB_SDL ${AURORE_WINDOW})
    set(AURORE_GRAPHICS GLES3 CACHE STRING "" FORCE)
    set(USE_SYSTEM_${AURORE_WINDOW} ON CACHE BOOL "" FORCE)
    set(${AURORE_WINDOW}_DIR ${CMAKE_CURRENT_SOURCE_DIR}/platforms/web/cmake)
    # Packaged into the page's file system at /app/resources (below)
    set(AURORE_RESOURCES_ROOT /app CACHE STRING "" FORCE)
    add_compile_options(-pthread -sUSE_SDL=${AURORE_WEB_SDL} -sUSE_ZLIB=1 -fexceptions)
endif ()

# build options
include(${AURORE_LIBRARY}/cmake/commonOption.cmake)

# Dependencies
option(USE_SHARED_LIB "Whether to use shared libs provided by system" OFF)
cmake_dependent_option(USE_SYSTEM_TINYXML2 "" OFF "NOT USE_SHARED_LIB" ON)
cmake_dependent_option(USE_SYSTEM_TWEENY "" OFF "NOT USE_SHARED_LIB" ON)

if (APPLE AND PLATFORM_DESKTOP)
    option(BUNDLE_MACOS_APP "Bundle a app for macOS" OFF)
    # macOS 27, which runs on Apple silicon only: its libc++ has all of C++23's
    # library that libc++ has (std::format on floats, std::expected, the tzdb)
    set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "27.0" CACHE STRING "")
    message(STATUS "CMAKE_OSX_ARCHITECTURES: ${CMAKE_OSX_ARCHITECTURES}")
endif ()

# toolchain
include(${AURORE_LIBRARY}/cmake/toolchain.cmake)

# project info
project(aurore_demo)
set(VERSION_MAJOR "1")
set(VERSION_MINOR "0")
set(VERSION_ALTER "0")
set(VERSION_BUILD "0")
set(PACKAGE_NAME "com.aurore.demo")
set(PSN_TITLE_ID  "AURO00000")
set(PSN_VERSION  "01.00")
set(PROJECT_AUTHOR "Aurore")
# Switch: the .nro's title id, none by default
set(PROJECT_TITLEID "")
set(PROJECT_ICON ${CMAKE_CURRENT_SOURCE_DIR}/resources/img/demo_icon.jpg)
set(PROJECT_RESOURCES ${CMAKE_CURRENT_SOURCE_DIR}/resources)

if (USE_LIBROMFS)
    add_libromfs(${PROJECT_NAME} ${PROJECT_RESOURCES})
endif ()

# Emscripten's libc++ needs no stdc++fs, which the library links under clang
if (AURORE_WEB)
    add_library(stdc++fs INTERFACE)
endif ()

add_subdirectory(library)

# The New 3DS: its test card (platforms/ctr/), next to the demo
if (PLATFORM_3DS)
    add_subdirectory(platforms/ctr ctr)
endif ()

find_package(Threads REQUIRED)

file(GLOB_RECURSE MAIN_SRC CONFIGURE_DEPENDS examples/demo/*.cpp)

set(PLATFORM_OPTION)
if (PLATFORM_DESKTOP)
    if (WIN32)
        configure_file("${PROJECT_SOURCE_DIR}/platforms/windows/resource.rc.in" "${CMAKE_BINARY_DIR}/resource.rc")
        list(APPEND MAIN_SRC ${CMAKE_BINARY_DIR}/resource.rc)
    elseif (BUNDLE_MACOS_APP)
        list(APPEND MAIN_SRC ${PROJECT_SOURCE_DIR}/platforms/macos/aurore.icns)
    endif ()
elseif (PLATFORM_SWITCH)
    list(APPEND MAIN_SRC ${PROJECT_SOURCE_DIR}/platforms/switch/src/switch_wrapper.c)
elseif (PLATFORM_PS4)
    # Show backtrace when app crash
    list(APPEND MAIN_SRC ${PROJECT_SOURCE_DIR}/platforms/ps4/src/crashlog.c)
endif ()


# building target
program_target(${PROJECT_NAME} "${MAIN_SRC}")
set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_SCAN_FOR_MODULES OFF)
if (PLATFORM_DESKTOP)
    aurore_app_link_options(${PROJECT_NAME})
endif ()
if (PLATFORM_DESKTOP AND MSVC)
    # The sources are UTF-8, icons written as \u escapes included
    target_compile_options(${PROJECT_NAME} PRIVATE /utf-8)
    # resource.rc already embeds platforms/windows/resource.manifest: no second one from the linker
    target_link_options(${PROJECT_NAME} PRIVATE /MANIFEST:NO)
    if (NOT WIN32_TERMINAL)
        # the WIN32 subsystem expects WinMain; the demo has main()
        target_link_options(${PROJECT_NAME} PRIVATE /ENTRY:mainCRTStartup)
    endif ()
endif ()
if (PLATFORM_DESKTOP AND MINGW)
    target_link_options(${PROJECT_NAME} PRIVATE -static-libgcc -static-libstdc++ -static)
endif ()
# The TV's libstdc++ is the firmware's, older than the SDK's compiler (GCC 16):
# the program carries its own
if (PLATFORM_WEBOS)
    target_link_options(${PROJECT_NAME} PRIVATE -static-libgcc -static-libstdc++)
endif ()


# building release file
if (PLATFORM_DESKTOP)
    if (BUNDLE_MACOS_APP)
        set_target_properties(${PROJECT_NAME} PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_BUNDLE_NAME ${PROJECT_NAME}
            MACOSX_BUNDLE_BUNDLE_VERSION "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}"
            MACOSX_BUNDLE_LONG_VERSION_STRING "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${VERSION_MAJOR}.${VERSION_MINOR}"
            MACOSX_BUNDLE_ICON_FILE "aurore.icns"
            MACOSX_BUNDLE_COPYRIGHT "Copyright 2026 ${PROJECT_AUTHOR}"
            RESOURCE "${PROJECT_SOURCE_DIR}/platforms/macos/aurore.icns"
        )
        add_custom_target(${PROJECT_NAME}.data
                COMMAND "${CMAKE_COMMAND}" -E copy_directory ${PROJECT_RESOURCES} ${PROJECT_NAME}.app/Contents/Resources/resources
        )
    else ()
        add_custom_target(${PROJECT_NAME}.data
                COMMAND "${CMAKE_COMMAND}" -E copy_directory ${PROJECT_RESOURCES} ${CMAKE_CURRENT_BINARY_DIR}/resources
        )
    endif ()
    if (NOT USE_LIBROMFS)
        add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}.data)
    endif ()
elseif (PLATFORM_PSV)
    set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12") # max heap size mode
    vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME} UNSAFE)
    set(PSV_ASSETS_FILES ${PROJECT_SOURCE_DIR}/platforms/psv/sce_sys sce_sys)
    if (NOT USE_LIBROMFS)
        list(APPEND PSV_ASSETS_FILES ${PROJECT_SOURCE_DIR}/resources resources)
    endif ()
    if (NOT USE_GXM)
        list(APPEND PSV_ASSETS_FILES ${PROJECT_SOURCE_DIR}/platforms/psv/module/ module)
    endif ()
    if (USE_VITA_SHARK)
        list(APPEND PSV_ASSETS_FILES "${CMAKE_BINARY_DIR}/vendor/SceShaccCg" module)
    endif ()
    vita_create_vpk(${PROJECT_NAME}.vpk ${PSN_TITLE_ID} ${PROJECT_NAME}.self
            VERSION ${PSN_VERSION}
            NAME ${PROJECT_NAME}
            FILE ${PSV_ASSETS_FILES}
    )
elseif (PLATFORM_PS4)
    # There is no `add_self` function without pacbrew toolchain.
    # We can install the OpenOrbits SDK so that the IDE can provide some basic code prompts,
    # but compilation is done through the pacbrew Docker container as pacbrew only supports Linux.
    if (PS4)
        # Defined by pacbrew toolchain
        add_self(${PROJECT_NAME})
        # ps4_pkg: the toolchain's add_pkg, fixed for directories like i18n/es and i18n/es-419
        ps4_pkg(${PROJECT_NAME}
                # Put all the resources inside `<build dir>/ps4` directory, and access through `/app0/...`
                # eg: `cmake-build/ps4/resources/icon.png` -> `/app0/resources/icon.png`
                ${CMAKE_BINARY_DIR}/ps4
                ${PSN_TITLE_ID}
                "Aurore demo"
                ${PSN_VERSION}
                # https://psdevwiki.com/ps4/param.sfo#ATTRIBUTE
                # Support ps4 pro
                8388608
        )
    endif()
    add_custom_target(${PROJECT_NAME}.data
        COMMAND "${CMAKE_COMMAND}" -E copy_directory ${PROJECT_SOURCE_DIR}/platforms/ps4/sce_sys ${CMAKE_BINARY_DIR}/ps4/sce_sys
        COMMAND "${CMAKE_COMMAND}" -E copy_directory ${PROJECT_SOURCE_DIR}/platforms/ps4/sce_module ${CMAKE_BINARY_DIR}/ps4/sce_module
        COMMAND "${CMAKE_COMMAND}" -E copy_directory ${PROJECT_SOURCE_DIR}/platforms/ps4/scripts ${CMAKE_BINARY_DIR}/ps4/scripts
        COMMAND "${CMAKE_COMMAND}" -E copy_directory ${PROJECT_RESOURCES} ${CMAKE_BINARY_DIR}/ps4/resources
    )
    add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}.data)
elseif (PLATFORM_SWITCH)
    # deko3d's shaders are built into the library (library/CMakeLists.txt)
    set(NACP_TITLEID)
    if (PROJECT_TITLEID)
        set(NACP_TITLEID --titleid=${PROJECT_TITLEID})
    endif ()
    add_custom_target(${PROJECT_NAME}.nro DEPENDS ${PROJECT_NAME}
        COMMAND ${NX_NACPTOOL_EXE} --create "${PROJECT_NAME}" "${PROJECT_AUTHOR}" "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}" ${PROJECT_NAME}.nacp ${NACP_TITLEID}
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_RESOURCES} ${CMAKE_BINARY_DIR}/resources
        # The system's shared fonts take the place of the text and button
        # fonts; Cadran's Sora stays
        COMMAND ${CMAKE_COMMAND} -E remove -f ${CMAKE_BINARY_DIR}/resources/font/aurore_text.ttf
                ${CMAKE_BINARY_DIR}/resources/font/aurore_buttons.ttf
        COMMAND ${NX_ELF2NRO_EXE} ${PROJECT_NAME}.elf ${PROJECT_NAME}.nro --icon=${PROJECT_ICON} --nacp=${PROJECT_NAME}.nacp --romfsdir=${CMAKE_BINARY_DIR}/resources
    )
elseif (PLATFORM_PS5)
    # A title folder (eboot.bin, sce_sys, libc.prx) and the resources in its
    # assets/, which the program reads at /app0/assets/ (platforms/ps5/cmake/ps5-title.cmake)
    include(${PROJECT_SOURCE_DIR}/platforms/ps5/cmake/ps5-title.cmake)
    ps5_title(${PROJECT_NAME}
            TITLE_ID PPSA99999
            SCE_SYS ${PROJECT_SOURCE_DIR}/platforms/ps5/sce_sys
            ASSETS ${PROJECT_RESOURCES})
    # ps5-opengl's SDK gives the program its EGL and OpenGL, or with SDL3
    # (AURORE_WINDOW=SDL3) PS5_Vulkan's libraries its Vulkan: without them (the
    # CI's image has none) the demo cannot link, so it is left out of "all"
    if ((USE_SDL3 AND NOT PS5_VULKAN_LIBRARIES) OR (NOT USE_SDL3 AND NOT PS5_OPENGL_PREFIX))
        set_target_properties(${PROJECT_NAME} PROPERTIES EXCLUDE_FROM_ALL ON)
    endif ()
elseif (PLATFORM_3DS)
    # A .3dsx for the Homebrew Launcher, the resources in its romfs
    ctr_generate_smdh(${PROJECT_NAME}.smdh
            NAME "Aurore demo"
            DESCRIPTION "Aurore on the New 3DS"
            AUTHOR "${PROJECT_AUTHOR}")
    ctr_create_3dsx(${PROJECT_NAME}
            SMDH ${PROJECT_NAME}.smdh
            ROMFS ${PROJECT_RESOURCES})
elseif (PLATFORM_IOS)
    ios_bundle(
            "${CMAKE_CURRENT_SOURCE_DIR}/platforms/ios/iphoneos/Splash.storyboard"
            "${CMAKE_CURRENT_SOURCE_DIR}/platforms/ios/Images.xcassets"
            "${CMAKE_CURRENT_SOURCE_DIR}/platforms/ios/iOSBundleInfo.plist.in"
            "Aurore"
            "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}")
elseif (PLATFORM_TVOS)
    ios_bundle(
            "${CMAKE_CURRENT_SOURCE_DIR}/platforms/ios/tvos/Splash.storyboard"
            "${CMAKE_CURRENT_SOURCE_DIR}/platforms/ios/Images.xcassets"
            "${CMAKE_CURRENT_SOURCE_DIR}/platforms/ios/iOSBundleInfo.plist.in"
            "Aurore"
            "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}")
endif ()

# The demo on an LG webOS TV (docs/platforms.md): the folder of a native app
# (appinfo.json, its icons, the program), then the .ipk by ares-package when
# the CLI is there (npm i -g @webos-tools/cli).
if (PLATFORM_WEBOS)
    set(WEBOS_APP_ID "com.aurore.demo")
    set(WEBOS_APP_TITLE "Aurore")
    set(WEBOS_APP_VERSION "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}")
    set(WEBOS_APP_MAIN ${PROJECT_NAME})
    set(WEBOS_APP_DIR ${CMAKE_BINARY_DIR}/webos/${WEBOS_APP_ID})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/platforms/webos/appinfo.json.in ${CMAKE_BINARY_DIR}/webos/appinfo.json @ONLY)
    add_custom_target(${PROJECT_NAME}_webos ALL DEPENDS ${PROJECT_NAME}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${WEBOS_APP_DIR}
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${PROJECT_NAME}>
                ${CMAKE_BINARY_DIR}/webos/appinfo.json
                ${CMAKE_CURRENT_SOURCE_DIR}/platforms/webos/icon.png
                ${CMAKE_CURRENT_SOURCE_DIR}/platforms/webos/largeIcon.png
                ${WEBOS_APP_DIR}
        COMMENT "Assembling the webOS app in ${WEBOS_APP_DIR}")
    find_program(ARES_PACKAGE ares-package)
    if (ARES_PACKAGE)
        add_custom_command(TARGET ${PROJECT_NAME}_webos POST_BUILD
            COMMAND ${ARES_PACKAGE} --no-minify -o ${CMAKE_BINARY_DIR} ${WEBOS_APP_DIR}
            COMMENT "Packaging the .ipk")
    else ()
        message(STATUS "ares-package not found: ${WEBOS_APP_DIR} is the folder to package")
    endif ()
endif ()

# The demo in a browser (platforms/web/README.md): threads (a pool started with the
# page: a thread asked for later waits for the browser, which a busy main
# thread never lets it have), WebGL 2, the resources packaged (aurore_demo.data),
# then the page around it in <build>/web/, with the website's fonts and
# Boréale's marks for its header.
if (AURORE_WEB)
    target_link_options(${PROJECT_NAME} PRIVATE
        -pthread -fexceptions -sUSE_SDL=${AURORE_WEB_SDL} -sUSE_ZLIB=1
        -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFULL_ES3
        -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=128MB -sSTACK_SIZE=1MB -sDEFAULT_PTHREAD_STACK_SIZE=1MB
        -sPTHREAD_POOL_SIZE=8 -sEXIT_RUNTIME=0
        -sEXPORTED_RUNTIME_METHODS=ENV,ccall
        "SHELL:--preload-file ${PROJECT_RESOURCES}@/app/resources")
    # A browser has no font with han, kana or hangul: tools/gen/web_cjk_font.py
    # cuts one out of Noto Sans CJK, packaged as the app's font/cjk.otf
    set(AURORE_WEB_CJK_FONT "" CACHE FILEPATH "Web: the CJK font to package (tools/gen/web_cjk_font.py)")
    if (AURORE_WEB_CJK_FONT)
        target_link_options(${PROJECT_NAME} PRIVATE "SHELL:--preload-file ${AURORE_WEB_CJK_FONT}@/app/resources/font/cjk.otf")
    endif ()
    set(AURORE_WEB_SITE ${CMAKE_BINARY_DIR}/web)
    # The page's look, its landscape, the sites' menu and marks and the fonts:
    # boreale-site's, the submodule library/boreale-site (git submodule update --init)
    set(AURORE_SITE_ASSETS ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-site/assets)
    if (NOT EXISTS ${AURORE_SITE_ASSETS}/../simulator/simulator.css)
        message(FATAL_ERROR "The demo's page needs library/boreale-site: git submodule update --init library/boreale-site")
    endif ()
    add_custom_target(${PROJECT_NAME}_web ALL DEPENDS ${PROJECT_NAME}
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${AURORE_WEB_SITE}
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/platforms/web/page ${AURORE_WEB_SITE}
        COMMAND ${CMAKE_COMMAND} -E copy
                ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.js ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.wasm
                ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.data
                ${AURORE_SITE_ASSETS}/boreale.css ${AURORE_SITE_ASSETS}/boreale.js
                ${AURORE_WEB_SITE}
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-site/simulator ${AURORE_WEB_SITE}
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${AURORE_SITE_ASSETS}/marks ${AURORE_WEB_SITE}/marks
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${AURORE_SITE_ASSETS}/fonts ${AURORE_WEB_SITE}/fonts
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${AURORE_SITE_ASSETS}/landscape ${AURORE_WEB_SITE}/landscape
        COMMENT "Assembling the demo's page in ${AURORE_WEB_SITE}")
endif ()

target_include_directories(${PROJECT_NAME} PRIVATE examples/demo examples/demo/include)
target_link_libraries(${PROJECT_NAME} PRIVATE Aurore::aurore Threads::Threads)

# The demo's tests, bench and aurore-preview, on the test harness
# (-DAURORE_BUILD_TESTS=ON, then ctest)
if (AURORE_BUILD_TESTS)
    # Their reference screenshots are drawn with the resources built in: from
    # files the desktop build picks other fonts
    if (USE_LIBROMFS)
        enable_testing()
        add_subdirectory(tests)
    elseif (AURORE_INSTALL)
        message(STATUS "aurore: the test harness is installed; the demo's tests need AURORE_LIBROMFS=ON")
    else ()
        message(FATAL_ERROR "The demo's tests need AURORE_LIBROMFS=ON (their reference screenshots are drawn with the resources built in)")
    endif ()
endif ()
