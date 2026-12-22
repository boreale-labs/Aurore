# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

# aurore_generate_profiles(<out var> <profiles dir>...): turns the *.theme of each folder
# (resources/profiles, and Cadran's own, library/lib/cadran/profiles) into one
# C++ file that gives builtinProfileTexts() (aurore/core/profile.hpp), so a
# profile written as a file is built into the library and every app has it,
# whatever resources the app ships. The files stay the one source.
# An edited file configures the build again; a new one needs CMake to be run.
function(aurore_generate_profiles out_var)
    set(files "")
    foreach (dir ${ARGN})
        get_filename_component(dir ${dir} ABSOLUTE)
        file(GLOB found ${dir}/*.theme)
        list(SORT found)
        list(APPEND files ${found})
    endforeach ()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${files})
    set(body "")
    foreach (f ${files})
        file(READ ${f} text)
        string(APPEND body "    R\"AURORE_PROFILE(${text})AURORE_PROFILE\",\n")
    endforeach ()
    set(out ${CMAKE_CURRENT_BINARY_DIR}/aurore_profiles_builtin.cpp)
    file(GENERATE OUTPUT ${out} CONTENT
"// Generated from the profiles' *.theme by library/cmake/AuroreProfiles.cmake.
#include <aurore/core/profile.hpp>

namespace aurore
{
std::vector<std::string_view> builtinProfileTexts()
{
    return {
${body}    };
}
} // namespace aurore
")
    set(${out_var} ${out} PARENT_SCOPE)
endfunction()
