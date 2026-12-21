#!/bin/bash
# Fetches one commit of a Git repository, and nothing else, into a directory:
# the commit's hash is its own digest.
#   fetch-commit.sh <url> <commit> <directory>
set -euo pipefail
url=$1 commit=$2 dir=$3
mkdir -p "$dir"
git -C "$dir" init -q
git -C "$dir" fetch -q --depth 1 "$url" "$commit"
git -C "$dir" -c advice.detachedHead=false checkout -q FETCH_HEAD
test "$(git -C "$dir" rev-parse HEAD)" = "$commit"
