# CMake toolchain file for the PS5, over ps5-payload-dev/sdk's: its clang
# wrappers and sysroot, then what the image adds (the C++23 libc++ and the
# title tools). Use:
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=ps5/cmake/toolchain.cmake ...
# The image (ps5/scripts/Dockerfile) sets PS5_PAYLOAD_SDK and PS5_TITLE_TOOLS.

if (NOT DEFINED ENV{PS5_PAYLOAD_SDK})
    message(FATAL_ERROR "PS5_PAYLOAD_SDK is not set: build in the image from ps5/scripts/Dockerfile (docs/platforms.md)")
endif ()
set(PS5_PAYLOAD_SDK "$ENV{PS5_PAYLOAD_SDK}" CACHE PATH "ps5-payload-dev/sdk, as the image installs it")
if (DEFINED ENV{PS5_TITLE_TOOLS})
    set(PS5_TITLE_TOOLS "$ENV{PS5_TITLE_TOOLS}" CACHE PATH "converter, libc.prx, linker script")
else ()
    set(PS5_TITLE_TOOLS "/opt/ps5-title" CACHE PATH "converter, libc.prx, linker script")
endif ()

include("${PS5_PAYLOAD_SDK}/toolchain/prospero.cmake")

# The target's defaults turn exceptions and RTTI off; Aurore uses both. The
# libc++ headers of the image come before the SDK's C headers.
set(CMAKE_C_FLAGS_INIT "-fno-stack-protector")
set(CMAKE_CXX_FLAGS_INIT
    "-fexceptions -frtti -isystem ${PS5_PAYLOAD_SDK}/target/include/c++/v1")

# The program is linked by lld alone, as the boilerplate does (its linker script
# lays out the segments the converter then rewrites; libc++ asks for -lpthread,
# which the console's libc has inside), against the static
# runtimes and the stubs of the console's libraries; the console's libc
# (libc.prx, next to eboot.bin) is bound at start-up. The SDK's libc.a comes
# last, so that it only gives what neither has: the locale functions libc++
# calls (no-locale.c, "C" locale), emulated thread-locals, __assert.
file(GLOB _ps5_stubs "${PS5_PAYLOAD_SDK}/target/lib/*.so")
list(JOIN _ps5_stubs " " PS5_STUBS)
set(PS5_RUNTIME_LIBS
    "${PS5_PAYLOAD_SDK}/target/lib/libc++.a ${PS5_PAYLOAD_SDK}/target/lib/libc++abi.a ${PS5_PAYLOAD_SDK}/target/lib/libunwind.a")
# CMake's test programs have no `_start` to link: only compile them
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_CXX_LINK_EXECUTABLE
    "<CMAKE_LINKER> -T ${PS5_TITLE_TOOLS}/share/ps5-pie.ld --eh-frame-hdr --no-dependent-libraries \
--version-script ${CMAKE_CURRENT_LIST_DIR}/app-symbols.map -e _start -o <TARGET> \
${CMAKE_CURRENT_LIST_DIR}/eh-frame-symbols.ld \
<OBJECTS> <LINK_LIBRARIES> --start-group ${PS5_RUNTIME_LIBS} --end-group --as-needed ${PS5_STUBS} \
${PS5_PAYLOAD_SDK}/target/lib/libc.a")
set(CMAKE_C_LINK_EXECUTABLE "${CMAKE_CXX_LINK_EXECUTABLE}")
