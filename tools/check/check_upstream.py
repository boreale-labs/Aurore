#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
#
# Which of the components Aurore bundles or builds with have a newer release
# upstream: the versions tools/ci/stack.py reads from the repository, against
# each project's latest stable release (no release candidate, beta or
# preview). The workflow upstream.yml runs it every week and keeps one issue
# open with what it finds. Dependabot (.github/dependabot.yml) already
# watches the GitHub Actions and the Android Gradle Plugin and Gradle.
#
#     python3 tools/check/check_upstream.py              the table, all components
#     python3 tools/check/check_upstream.py --behind     only those behind; exit 1 if any
#
# Reads jsDelivr (a GitHub project's tags), PyPI and Google's SDK repository.
# Needs PyYAML (python3-yaml), as tools/ci/stack.py.

import json
import re
import os
import sys
import urllib.request
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "ci"))
import stack  # noqa: E402

# Component (as tools/ci/stack.py names it) -> where its releases are
#   ("gh", owner/repo, tag prefix): the tags of a GitHub project
#   ("pypi", package): a Python package
#   ("ndk",): Google's SDK repository
SOURCES = {
    "SDL3": ("gh", "libsdl-org/SDL", "release-3."),
    "SDL": ("gh", "libsdl-org/SDL", "release-2."),
    "GLFW": ("gh", "glfw/glfw", ""),
    "glad": ("pypi", "glad2"),
    "Yoga": ("gh", "facebook/yoga", "v"),
    "TinyXML-2": ("gh", "leethomason/tinyxml2", ""),
    "JSON for Modern C++": ("gh", "nlohmann/json", "v"),
    "Tweeny": ("gh", "mobius3/tweeny", "v"),
    "Twemoji": ("gh", "jdecked/twemoji", "v"),
    "Emscripten": ("gh", "emscripten-core/emsdk", ""),
    "Android NDK": ("ndk",),
}
# The PS5 image's pins (platforms/ps5/scripts/toolchain.env): LLVM by release like the
# rest; the SDK and the boilerplate by commit, which upstream does not tag, so
# the table says how many commits they are behind and does not count as behind
PS5_ENV = "platforms/ps5/scripts/toolchain.env"
# The SDL3 prototype's kit (platforms/ps5/cmake/sdl-ps5.env): a commit too
PS5_SDL_ENV = "platforms/ps5/cmake/sdl-ps5.env"
PS5_LLVM = ("gh", "llvm/llvm-project", "llvmorg-")
PS5_COMMITS = {
    "PS5 payload SDK": ("commit", "ps5-payload-dev/sdk", "PS5_SDK_COMMIT"),
    "PS5 native app boilerplate": ("commit", "drakmor/ps5-native-app-boilerplate", "PS5_BOILERPLATE_COMMIT"),
    "SDL-PS5 (SDL3 prototype)": ("commit", "tibelchior/SDL-PS5", "SDL_PS5_COMMIT"),
}
HOMES = {
    "commit": "https://github.com/{}/commits",
    "pypi": "https://pypi.org/project/{}/",
    "gh": "https://github.com/{}/releases",
    "ndk": "https://developer.android.com/ndk/downloads",
}
PRERELEASE = re.compile(r"(rc|beta|alpha|preview|pre|dev)", re.I)


def fetch(url):
    request = urllib.request.Request(url, headers={"User-Agent": "aurore-check-upstream"})
    with urllib.request.urlopen(request, timeout=60) as response:
        return response.read()


def numbers(version):
    """(3, 4, 18) for "3.4.18", "release-3.4.18" or "v3.4.18"; None otherwise,
    and for a date (Yoga's old 2017.02.07.00)"""
    m = re.search(r"(\d+(?:\.\d+)*)$", version)
    n = tuple(int(p) for p in m.group(1).split(".")) if m else None
    return n if n and n[0] < 1000 else None


def newest(versions):
    best = None
    for v in versions:
        n = numbers(v)
        if n and not PRERELEASE.search(v) and (best is None or n > numbers(best)):
            best = v
    return best


def latest(source):
    kind = source[0]
    if kind == "gh":
        repo, prefix = source[1], source[2]
        data = json.loads(fetch(f"https://data.jsdelivr.com/v1/packages/gh/{repo}"))
        tags = [t["version"] for t in data.get("versions", [])]
        # jsDelivr gives "v3.12.0" as "3.12.0": the prefix is checked when it is kept
        tags = [t for t in tags if t.startswith(prefix) or (prefix in ("v", "") and re.match(r"\d", t))]
        found = newest(tags)
        return ".".join(map(str, numbers(found))) if found else None
    if kind == "pypi":
        return json.loads(fetch(f"https://pypi.org/pypi/{source[1]}/json"))["info"]["version"]
    if kind == "ndk":
        root = ET.fromstring(fetch("https://dl.google.com/android/repository/repository2-3.xml"))
        best = None
        for package in root.iter("remotePackage"):
            if not package.get("path", "").startswith("ndk;"):
                continue
            revision = package.find("revision")
            if revision.find("preview") is not None:
                continue
            n = tuple(int(revision.findtext(k, "0")) for k in ("major", "minor", "micro"))
            best = max(best, n) if best else n
        return f"r{best[0]}" if best else None
    raise ValueError(kind)


def ps5_pins():
    pins = {}
    for path in (PS5_ENV, PS5_SDL_ENV):
        with open(path, encoding="utf-8") as env:
            for line in env:
                m = re.match(r"([A-Z_0-9]+)=(\S+)", line)
                if m:
                    pins[m.group(1)] = m.group(2)
    return pins


def ps5_rows():
    """The PS5 image's LLVM and the two commits it builds, in report()'s rows"""
    pins = ps5_pins()
    rows = []
    try:
        theirs = latest(PS5_LLVM)
        ours = pins["LLVM_VERSION"]
        rows.append(("LLVM (PS5 image)", ours, theirs or "unknown", PS5_LLVM,
                     None if theirs is None else numbers(theirs) > numbers(ours)))
    except Exception as e:
        rows.append(("LLVM (PS5 image)", pins["LLVM_VERSION"], f"unknown ({e.__class__.__name__})", PS5_LLVM, None))
    for name, source in PS5_COMMITS.items():
        commit = pins[source[2]]
        try:
            data = json.loads(fetch(f"https://api.github.com/repos/{source[1]}/compare/{commit}...HEAD"))
            theirs = f"{data['ahead_by']} commits on"
        except Exception as e:
            theirs = f"unknown ({e.__class__.__name__})"
        rows.append((name, commit[:9], theirs, source, None))
    return rows


def comparable(name, version):
    """The part of our version to compare: the NDK's release number (r30)"""
    if name == "Android NDK":
        return (int(version.lstrip("r")),)
    return numbers(version)


def report():
    ours = dict(stack.versions())
    rows = []
    for name, source in SOURCES.items():
        if name not in ours:
            sys.exit(f"check_upstream: tools/ci/stack.py has no {name}")
        try:
            theirs = latest(source)
        except Exception as e:  # one upstream out of reach does not hide the others
            rows.append((name, ours[name], f"unknown ({e.__class__.__name__})", source, None))
            continue
        if theirs is None:
            rows.append((name, ours[name], "unknown", source, None))
            continue
        behind = comparable(name, theirs) > comparable(name, ours[name])
        rows.append((name, ours[name], theirs, source, behind))
    return rows + ps5_rows()


def table(rows):
    lines = ["| Component | Aurore | Upstream | |", "| --- | --- | --- | --- |"]
    for name, ours, theirs, source, behind in rows:
        home = HOMES[source[0]].format(*source[1:2])
        mark = "⬆️ behind" if behind else ("✅" if behind is False else "❔")
        lines.append(f"| {name} | {ours} | [{theirs}]({home}) | {mark} |")
    return "\n".join(lines)


def main(args):
    rows = report()
    if args == ["--behind"]:
        behind = [r for r in rows if r[4]]
        if behind:
            print(table(behind))
        sys.exit(1 if behind else 0)
    if args:
        sys.exit("usage: tools/check/check_upstream.py [--behind]")
    print(table(rows))


if __name__ == "__main__":
    main(sys.argv[1:])
