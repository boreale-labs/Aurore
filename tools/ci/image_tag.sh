#!/bin/sh
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

# Prints the tag of a toolchain image: the first 12 hex digits of a hash of
# the recipe's folder (names and contents), so that an image is found by the
# recipe it was built from. Used by ci-optional.yml (pull) and toolchain-images.yml (push).
set -eu
dir=${1:?usage: image_tag.sh <recipe folder>}
(cd "$dir" && find . -type f | LC_ALL=C sort | xargs sha256sum) | sha256sum | cut -c1-12
