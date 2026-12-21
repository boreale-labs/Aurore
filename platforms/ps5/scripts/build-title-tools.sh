#!/bin/bash
# Builds, from the boilerplate's pinned commit, what a native title needs on top
# of the SDK: the converter (`ps5-native-tool`: LLVM's executable -> the
# console's, then the development FSELF), the clean-room `libc.prx` (built twice,
# compared, and checked against the digest the boilerplate records), the linker
# script and start-up code. Needs curl, wget, unzip, make, python3 and a C++20 clang.
#   build-title-tools.sh <prefix>
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
. "$here/toolchain.env"
prefix=$1
src=$(mktemp -d)
bash "$here/fetch-commit.sh" "$PS5_BOILERPLATE_REPO" "$PS5_BOILERPLATE_COMMIT" "$src"

# The boilerplate downloads zlib with one `wget -q` from zlib.net and fails on a
# bad answer (a rate limit or an error page is not the archive, so the digest
# fails: the CI job failed now and then). It keeps an archive whose digest is
# right, so put it there first, with retries, from GitHub's release and then
# zlib.net's fossils: the same bytes, checked against ZLIB_SHA256.
zlib_dir="$src/.deps/native/zlib"
zlib_tgz="$zlib_dir/zlib-$ZLIB_VERSION.tar.gz"
mkdir -p "$zlib_dir"
for url in "https://github.com/madler/zlib/releases/download/v$ZLIB_VERSION/zlib-$ZLIB_VERSION.tar.gz" \
           "https://zlib.net/fossils/zlib-$ZLIB_VERSION.tar.gz"; do
    if curl -fsSL --retry 5 --retry-delay 5 --retry-all-errors -o "$zlib_tgz" "$url" &&
        echo "$ZLIB_SHA256  $zlib_tgz" | sha256sum --check --strict >/dev/null; then
        break
    fi
    echo "build-title-tools: zlib from $url is not the pinned archive" >&2
    rm -f "$zlib_tgz"
done
test -f "$zlib_tgz" || { echo "build-title-tools: no source for zlib $ZLIB_VERSION" >&2; exit 1; }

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
