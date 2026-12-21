#!/bin/bash
# Installs, from LLVM's release, the host tools the PS5 toolchain calls (clang,
# lld, llvm-config and the binutils it needs, and clang's own headers), and
# unpacks the parts of its sources the runtimes are built from. Digests are
# checked before anything is unpacked.
#   install-llvm.sh <prefix> <sources directory>
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
. "$here/toolchain.env"
prefix=$1 sources=$2
release=https://github.com/llvm/llvm-project/releases/download/llvmorg-$LLVM_VERSION
major=${LLVM_VERSION%%.*}
tmp=$(mktemp -d)

curl -fsSL --retry 4 -o "$tmp/llvm.tar.xz" "$release/LLVM-$LLVM_VERSION-Linux-X64.tar.xz"
echo "$LLVM_SHA256  $tmp/llvm.tar.xz" | sha256sum -c -
mkdir -p "$prefix"
tar -xJf "$tmp/llvm.tar.xz" -C "$prefix" --strip-components=1 --wildcards \
    '*/bin/clang' '*/bin/clang++' "*/bin/clang-$major" '*/bin/lld' '*/bin/ld.lld' '*/bin/llvm-config' \
    '*/bin/llvm-ar' '*/bin/llvm-ranlib' '*/bin/llvm-nm' '*/bin/llvm-objcopy' '*/bin/llvm-strip' \
    '*/bin/llvm-readobj' '*/bin/llvm-readelf' '*/bin/llvm-objdump' "*/lib/clang/$major/include/*"

curl -fsSL --retry 4 -o "$tmp/src.tar.xz" "$release/llvm-project-$LLVM_VERSION.src.tar.xz"
echo "$LLVM_SRC_SHA256  $tmp/src.tar.xz" | sha256sum -c -
mkdir -p "$sources"
d=llvm-project-$LLVM_VERSION.src
tar -xJf "$tmp/src.tar.xz" -C "$sources" --strip-components=1 \
    $d/cmake $d/runtimes $d/libcxx $d/libcxxabi $d/libunwind $d/libc $d/llvm/cmake $d/llvm/utils/llvm-lit
rm -rf "$tmp"
