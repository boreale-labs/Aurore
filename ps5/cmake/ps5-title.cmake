# ps5_title(<executable> TITLE_ID <PPSAnnnnn> SCE_SYS <dir> [ASSETS <dir>])
#
# Turns an executable linked with toolchain.cmake into a title folder,
# <build>/title/<TITLE_ID>/, as ShadowMountPlus and the like mount it:
#   eboot.bin           the program, converted and wrapped in a development FSELF
#   sce_sys/            param.json, icon0.png... (SCE_SYS, copied)
#   sce_module/libc.prx the clean-room libc the program binds to at start-up
#   assets/             what the program reads at /app0/assets/ (ASSETS, copied)
# It contains no firmware, key or Sony file; nothing here runs without a
# console that runs unsigned code.

include_guard(GLOBAL)

# title.env has the converter's constants as KEY=VALUE lines
file(STRINGS "${PS5_TITLE_TOOLS}/share/title.env" _ps5_env)
foreach (_line IN LISTS _ps5_env)
    if (_line MATCHES "^([A-Z_0-9]+)=(.*)$")
        set(${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    endif ()
endforeach ()

# The start-up code every title carries: `_start`, which hands the process to main
add_library(ps5_crt OBJECT "${PS5_TITLE_TOOLS}/share/app_crt.cpp")
target_compile_options(ps5_crt PRIVATE -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections)
# No C++ modules: no dependency scanning step (CMake >= 3.28), whose tool the image has not
set_target_properties(ps5_crt PROPERTIES CXX_STANDARD 20 POSITION_INDEPENDENT_CODE ON CXX_SCAN_FOR_MODULES OFF)

function (ps5_title target)
    cmake_parse_arguments(T "" "TITLE_ID;SCE_SYS;ASSETS" "" ${ARGN})
    if (NOT T_TITLE_ID MATCHES "^PPSA[0-9][0-9][0-9][0-9][0-9]$")
        message(FATAL_ERROR "ps5_title: TITLE_ID is PPSA and five digits")
    endif ()
    set(dir "${CMAKE_BINARY_DIR}/title/${T_TITLE_ID}")
    set(tool "${PS5_TITLE_TOOLS}/bin/ps5-native-tool")
    target_sources(${target} PRIVATE $<TARGET_OBJECTS:ps5_crt>)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${tool}" link --in "$<TARGET_FILE:${target}>" --out "${target}.eboot.elf"
                --stub-dir "${PS5_PAYLOAD_SDK}/target/lib"
                --module-sdk ${PS5_MODULE_SDK} --companion-sdk ${PS5_COMPANION_SDK}
                --file-name eboot.elf
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${dir}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${dir}/sce_module"
        COMMAND "${tool}" self --sign --in "${target}.eboot.elf" --out "${dir}/eboot.bin"
                --magic ${PS5_FSELF_MAGIC}
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${T_SCE_SYS}" "${dir}/sce_sys"
        COMMAND ${CMAKE_COMMAND} -E copy "${PS5_TITLE_TOOLS}/share/libc.prx" "${dir}/sce_module/libc.prx"
        COMMAND "${tool}" self --inspect --file "${dir}/eboot.bin"
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        COMMENT "PS5 title ${T_TITLE_ID}: converting, signing and assembling"
        VERBATIM)
    if (T_ASSETS)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${T_ASSETS}" "${dir}/assets" VERBATIM)
    endif ()
endfunction ()
