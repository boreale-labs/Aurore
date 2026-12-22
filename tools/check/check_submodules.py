#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

"""Checks that every submodule of the commit is on a release of its repository.

A release of Aurore follows releases of what it carries; main may follow any
commit, so this runs on a release pull request only (release-gate.yml). Our
forks have no releases of their own: theirs must be a commit of the branch that
.gitmodules names, not one that a force-push or a deleted branch could lose. A
submodule that RULES does not list is an error, so a new one gets its rule.
Needs git and the network. Run from anywhere: python3 tools/check/check_submodules.py
"""

import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent

BRANCH = None   # a fork: a commit of its branch
RULES = {
    "library/boreale-site": r"v\d+\.\d+\.\d+",
    "library/lib/extern/SDL": r"release-2\.\d+\.\d+",
    "library/lib/extern/SDL3": r"release-3\.\d+\.\d+",
    "library/lib/extern/glfw": BRANCH,
    "library/lib/extern/libromfs": BRANCH,
    "library/lib/extern/nanovg": BRANCH,
}


def git(*args, cwd=ROOT):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True, timeout=120).stdout


def pins():
    """{path: commit} of the submodules of HEAD."""
    out = {}
    for line in git("ls-tree", "-r", "HEAD").splitlines():
        meta, path = line.split("\t", 1)
        if meta.startswith("160000 "):
            out[path] = meta.split()[2]
    return out


def setting(path, key):
    return git("config", "-f", ".gitmodules", "--get", f"submodule.{path}.{key}").strip()


def release_of(tags, sha, pattern):
    """The tag of `git ls-remote --tags` that is this commit and a release, or None."""
    for line in tags.splitlines():
        commit, ref = line.split("\t", 1)
        name = ref.removeprefix("refs/tags/").removesuffix("^{}")
        if commit == sha and re.fullmatch(pattern, name):
            return name
    return None


def on_branch(url, branch, sha):
    with tempfile.TemporaryDirectory() as work:
        git("init", "--quiet", "--bare", cwd=work)
        # The commits alone, without their files
        git("fetch", "--quiet", "--filter=tree:0", url, f"refs/heads/{branch}", cwd=work)
        commits = git("rev-list", "FETCH_HEAD", cwd=work).split()
        return sha in commits


def check(path, sha):
    """(is it fine, what to say)"""
    if path not in RULES:
        return False, "no rule for it in tools/check/check_submodules.py"
    url = setting(path, "url")
    if RULES[path] is BRANCH:
        branch = setting(path, "branch")
        if on_branch(url, branch, sha):
            return True, f"on the branch {branch}"
        return False, f"not a commit of the branch {branch} of {url}"
    tag = release_of(git("ls-remote", "--tags", url), sha, RULES[path])
    return (True, tag) if tag else (False, f"no release of {url} is this commit")


def main():
    failed = False
    found = pins()
    for path, sha in found.items():
        try:
            fine, what = check(path, sha)
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
            fine, what = False, f"could not be checked: {(error.stderr or str(error)).strip()}"
        failed |= not fine
        print(f"{'OK  ' if fine else 'FAIL'} {path} {sha[:12]}: {what}", file=sys.stdout if fine else sys.stderr)
    for path in RULES.keys() - found.keys():
        failed = True
        print(f"FAIL {path}: in RULES, but no submodule any more", file=sys.stderr)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
