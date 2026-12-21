# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

# aurore_generate_profiles(<out var> <profiles dir>): turns resources/profiles/*.theme into one
# C++ file that gives builtinProfileTexts() (aurore/core/profile.hpp), so a
# profile written as a file is built into the library and every app has it,
# whatever resources the app ships. The files stay the one source.
# A change of a file needs CMake to run again (the build tree of a test or a
# release is configured fresh); the GLOB below does not track one.
function(aurore_generate_profiles out_var dir)
    file(GLOB files ${dir}/*.theme)
    list(SORT files)
    set(body "")
    foreach (f ${files})
        file(READ ${f} text)
        string(APPEND body "    R\"AURORE_PROFILE(${text})AURORE_PROFILE\",\n")
    endforeach ()
    set(out ${CMAKE_CURRENT_BINARY_DIR}/aurore_profiles_builtin.cpp)
    file(GENERATE OUTPUT ${out} CONTENT
"// Generated from resources/profiles/*.theme by library/cmake/AuroreProfiles.cmake.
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
