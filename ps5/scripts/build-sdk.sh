#!/bin/bash
# Builds ps5-payload-dev/sdk at its pinned commit and installs it.
#   build-sdk.sh <prefix>      (LLVM's bin/ first in PATH, or LLVM_CONFIG set)
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
. "$here/toolchain.env"
prefix=$1
src=$(mktemp -d)
bash "$here/fetch-commit.sh" "$PS5_SDK_REPO" "$PS5_SDK_COMMIT" "$src"
# -j1 inside, as the SDK's own Makefile does
make -C "$src" DESTDIR="$prefix" install
rm -rf "$src"
