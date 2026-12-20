#!/bin/bash
# Builds, from the boilerplate's pinned commit, what a native title needs on top
# of the SDK: the converter (`ps5-native-tool`: LLVM's executable -> the
# console's, then the development FSELF), the clean-room `libc.prx` (built twice,
# compared, and checked against the digest the boilerplate records), the linker
# script and start-up code. Needs wget, unzip, make, python3 and a C++20 clang.
#   build-title-tools.sh <prefix>
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
. "$here/toolchain.env"
prefix=$1
src=$(mktemp -d)
bash "$here/fetch-commit.sh" "$PS5_BOILERPLATE_REPO" "$PS5_BOILERPLATE_COMMIT" "$src"

CXX=${CXX:-$(command -v clang++)} make -C "$src" libc

install -d "$prefix/bin" "$prefix/share"
install -m 755 "$src/build/runtime-shim/ps5-native-tool" "$prefix/bin/ps5-native-tool"
install -m 644 "$src/runtime/libc.prx" "$src/runtime/libc.prx.sha256" "$prefix/share/"
install -m 644 "$src/tooling/native/ps5-pie.ld" "$src/tooling/native/app-symbols.map" \
    "$src/tooling/native/app_crt.cpp" "$prefix/share/"
install -m 644 "$src/LICENSE" "$prefix/share/LICENSE.boilerplate"
# What build.sh of the boilerplate passes to `link` and `self`
cat > "$prefix/share/title.env" <<ENV
PS5_MODULE_SDK=0x02000009
PS5_COMPANION_SDK=0x08050001
PS5_FSELF_MAGIC=0x1D3D154F
ENV
rm -rf "$src"
