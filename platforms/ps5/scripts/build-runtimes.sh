#!/bin/bash
# Builds LLVM's runtimes for the PS5 (libunwind, libc++abi, libc++, with
# exceptions, RTTI and threads) from the sources of the same release as the
# compiler, so that the headers and the library are C++23's. The SDK's
# libcxx.sh does the same with LLVM 18.1.8 (C++20, <print> missing).
#   build-runtimes.sh <llvm-project source> <sdk prefix>
set -euo pipefail
src=$1
export PS5_PAYLOAD_SDK=$2
# the SDK's wrappers pick the first llvm-config they find (llvm-config-18 before
# llvm-config): say which
export LLVM_CONFIG=${LLVM_CONFIG:-$(command -v llvm-config)}
. "$PS5_PAYLOAD_SDK/toolchain/prospero.sh"
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
build=$(mktemp -d)

# libcxx-ps5.patch: the one place where libc++ takes the PS5 for a FreeBSD 13
patch -R -p1 -d "$src" --dry-run -s < "$here/libcxx-ps5.patch" > /dev/null 2>&1 \
  || patch -p1 -d "$src" < "$here/libcxx-ps5.patch"

# compiler-rt's builtins are not built: -DLIBCXXABI_USE_COMPILER_RT=NO, as
# libcxx.sh has it, the SDK's libc provides what libgcc would
${CMAKE} -G Ninja -S "$src/runtimes" -B "$build" \
  -DCMAKE_INSTALL_PREFIX="${PS5_SYSROOT}" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_FLAGS="-nostdlib++" \
  -DLLVM_ENABLE_RUNTIMES="libunwind;libcxxabi;libcxx" \
  -DLIBCXX_ENABLE_STATIC=YES -DLIBCXX_ENABLE_SHARED=NO \
  -DLIBCXX_ENABLE_RTTI=YES -DLIBCXX_ENABLE_EXCEPTIONS=YES -DLIBCXX_ENABLE_THREADS=YES \
  -DLIBCXX_ENABLE_ABI_LINKER_SCRIPT=NO -DLIBCXX_CXX_ABI=libcxxabi \
  -DLIBCXX_INCLUDE_BENCHMARKS=OFF -DLIBCXX_INCLUDE_TESTS=OFF \
  -DLIBCXXABI_ENABLE_STATIC=YES -DLIBCXXABI_ENABLE_SHARED=NO \
  -DLIBCXXABI_ENABLE_EXCEPTIONS=YES -DLIBCXXABI_ENABLE_THREADS=YES \
  -DLIBCXXABI_USE_LLVM_UNWINDER=YES -DLIBCXXABI_USE_COMPILER_RT=NO -DLIBCXXABI_INCLUDE_TESTS=OFF \
  -DLIBUNWIND_ENABLE_STATIC=YES -DLIBUNWIND_ENABLE_SHARED=NO \
  -DLIBUNWIND_ENABLE_THREADS=YES -DLIBUNWIND_IS_BAREMETAL=YES \
  -DLIBUNWIND_USE_COMPILER_RT=NO -DLIBUNWIND_INCLUDE_TESTS=OFF
# prospero.sh exports DESTDIR=$PS5_SYSROOT, and the prefix is the sysroot: not twice
DESTDIR=/ ninja -C "$build" install
rm -rf "$build"
