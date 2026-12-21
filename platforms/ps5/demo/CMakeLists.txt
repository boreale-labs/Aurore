# What the PS5 image compiles in CI until the platform is in Aurore (the next
# lot): a C++23 program that uses what Aurore asks of the toolchain (the
# library, exceptions, RTTI, threads), packaged as a title.
#   cmake -S ps5/demo -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PWD/ps5/cmake/toolchain.cmake
cmake_minimum_required(VERSION 3.25)
project(aurore_ps5_probe LANGUAGES C CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/ps5-title.cmake")

add_executable(aurore_ps5_probe main.cpp)
target_compile_features(aurore_ps5_probe PRIVATE cxx_std_23)
target_compile_options(aurore_ps5_probe PRIVATE -Wall -Wextra -Werror -ffunction-sections -fdata-sections)

ps5_title(aurore_ps5_probe
    TITLE_ID PPSA99999
    SCE_SYS "${CMAKE_CURRENT_LIST_DIR}/../sce_sys")
