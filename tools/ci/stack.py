#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
#
# What Aurore is built with and how it is checked, read from the repository:
# the versions from the build files and resources/THIRD_PARTY_NOTICES.md
# (tools/check/check_notices.py checks those against the sources), the figures
# from the tests and the CI's workflows. The README's "Under the hood"
# (between its under-the-hood markers) shows the versions only, and the
# site's home page (tools/site/build_site.py) shows versions and figures. The
# figures change with almost every pull request, so they stay out of the
# README: they made every pull request conflict there.
#
#     python3 tools/ci/stack.py            the README's section, written again
#     python3 tools/ci/stack.py --check    fails when the README's is not that
#     python3 tools/ci/stack.py --json     the facts, for a look
#
# Needs PyYAML (python3-yaml) for the workflows.

import json
import pathlib
import re
import sys

import yaml

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
BEGIN = "<!-- under-the-hood: begin (tools/ci/stack.py writes this) -->"
END = "<!-- under-the-hood: end -->"

# The components shown, as the notices name them, in this order
COMPONENTS = ["SDL3", "SDL", "GLFW", "glad", "Yoga", "TinyXML-2", "JSON for Modern C++",
              "stb_image", "stb_truetype", "Tweeny", "Twemoji"]


def read(*parts):
    return (ROOT.joinpath(*parts)).read_text(encoding="utf-8")


def search(pattern, text, what):
    m = re.search(pattern, text, re.M)
    if not m:
        sys.exit(f"stack: {what} not found")
    return m.group(1)


def notices():
    """{component: its version} from the notices' tables, the first word"""
    found = {}
    for line in read("resources", "THIRD_PARTY_NOTICES.md").splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if line.startswith("|") and len(cells) >= 3 and re.match(r"\d", cells[1]):
            found[cells[0]] = cells[1].split()[0]
    return found


def versions():
    """[(name, version)]: the language and build, the libraries, the toolchains"""
    library = read("library", "CMakeLists.txt")
    cmake = search(r"cmake_minimum_required\(VERSION ([\d.]+\.\.\.[\d.]+)\)", library, "CMake's range")
    built = search(r"set_target_properties\(aurore PROPERTIES\s+CXX_STANDARD (\d+)", library, "the library's standard")
    linked = search(r"cxx_std_(\d+)", library, "the C++ standard")
    language = "C++" + built if built == linked else f"C++{built} (min. C++{linked})"
    rows = [("Language", language),
            ("CMake", cmake.replace("...", "–"))]
    listed = notices()
    for name in COMPONENTS:
        if name not in listed:
            sys.exit(f"stack: {name} not in resources/THIRD_PARTY_NOTICES.md")
        rows.append((name, listed[name]))
    gradle = read("platforms", "android", "app", "build.gradle")
    rows += [("Android Gradle Plugin", search(r"com\.android\.application' version '([\d.]+)'",
                                              read("platforms", "android", "build.gradle"), "AGP's version")),
             ("Gradle", search(r"gradle-([\d.]+)-bin\.zip",
                               read("platforms", "android", "gradle", "wrapper", "gradle-wrapper.properties"),
                               "Gradle's version")),
             ("Android NDK", "r" + search(r"ndkVersion = '(\d+)\.", gradle, "the NDK")),
             ("Android API", search(r"targetSdk = (\d+)", gradle, "the target API")),
             ("Emscripten", search(r"^EMSDK_VERSION=([\d.]+)$", read("tools", "versions.env"),
                                   "Emscripten's version"))]
    return rows


def tool_versions_set_elsewhere():
    """The workflows that set a key of tools/versions.env themselves: that
    file is the one place the CI's web tools are pinned"""
    keys = re.findall(r"^([A-Z_]+)=", read("tools", "versions.env"), re.M)
    found = []
    for path in sorted((ROOT / ".github" / "workflows").glob("*.y*ml")):
        text = path.read_text(encoding="utf-8")
        found += [f"{path.name}: {k}" for k in keys if re.search(rf"^\s*{k}:", text, re.M)]
    return found


def matrix_size(matrix):
    """The jobs a matrix makes, as GitHub expands it: the product of its
    keys, less what `exclude` matches, and each `include` added to the
    combinations it matches (a new one when it matches none)"""
    combos = [{}]
    for key, values in matrix.items():
        if key not in ("include", "exclude"):
            combos = [dict(c, **{key: v}) for c in combos for v in values]
    combos = [c for c in combos
              if not any(all(c.get(k) == v for k, v in e.items()) for e in matrix.get("exclude", []))]
    base = combos != [{}]
    added = 0
    for extra in matrix.get("include", []):
        if not (base and any(all(c[k] == v for k, v in extra.items() if k in c) for c in combos)):
            added += 1
    return (len(combos) if base else 0) + added or 1


def jobs(workflow):
    """The jobs a workflow runs, each matrix entry one job, those of the
    workflows it calls included"""
    count = 0
    for job in yaml.safe_load(read(".github", "workflows", workflow))["jobs"].values():
        if job.get("uses", "").startswith("./"):
            count += jobs(pathlib.PurePosixPath(job["uses"]).name)
            continue
        matrix = (job.get("strategy") or {}).get("matrix") or {}
        include = matrix.get("include") if isinstance(matrix, dict) else None
        if isinstance(include, str):
            # fromJSON(fromJSON(inputs.plan).m_<key>): the whole matrix, the
            # night's, is that key of .github/ci-matrices.json
            key = re.search(r"plan\)\.m_(\w+)", include)
            if not key:
                sys.exit(f"stack: {workflow}: a matrix from an expression")
            count += len(json.loads(read(".github", "ci-matrices.json"))[key.group(1)])
            continue
        if isinstance(matrix, str):
            sys.exit(f"stack: {workflow}: a matrix from an expression")
        count += matrix_size(matrix)
    return count


def figures():
    """What the tests and the CI check, counted"""
    tests = sum(len(re.findall(r"^AURORE_TEST\(", p.read_text(encoding="utf-8"), re.M))
                for p in (ROOT / "tests" / "unit").glob("*.cpp"))
    checks = sum(len(re.findall(r"\bCHECK\(", p.read_text(encoding="utf-8")))
                 for p in (ROOT / "tests" / "host").glob("*.cpp"))
    workflows = sorted(p.name for p in (ROOT / ".github" / "workflows").glob("*.y*ml"))
    uses = []
    for name in workflows:
        uses += re.findall(r"^\s*(?:-\s*)?uses:\s*(\S+)", read(".github", "workflows", name), re.M)
    actions = [u for u in uses if not u.startswith("./")]
    return {
        "tests": tests,
        "host_checks": checks,
        "references": len(list((ROOT / "tests" / "references").glob("*.png"))),
        "ci_jobs": jobs("ci.yml"),
        "languages": len([p for p in (ROOT / "resources" / "i18n").iterdir() if p.is_dir()]),
        "actions": len(actions),
        "actions_pinned": len([u for u in actions if re.search(r"@[0-9a-f]{40}$", u)]),
    }


def facts():
    return {"versions": versions(), "figures": figures()}


def readme_section(data):
    rows = "\n".join(f"| {name} | {version} |" for name, version in data["versions"])
    return f"""{BEGIN}
| | Version |
| --- | --- |
{rows}

Every pull request is checked by the headless test harness, pixel-by-pixel comparison against reference screenshots, and the checks of Cadran's text code; CI jobs build every platform, consoles included; the demo runs under AddressSanitizer and UndefinedBehaviorSanitizer, and in headless Chromium for its build in a browser; Markdown and theme files are fuzzed; a build fails on a deprecated API; every file says its licence (REUSE); every GitHub Action used is pinned to a commit; every Monday, `tools/ci/check_upstream.py` compares the bundled components with their upstream's latest release and keeps an issue open with those behind. The versions are those of the build files and [`THIRD_PARTY_NOTICES.md`](resources/THIRD_PARTY_NOTICES.md), which `tools/ci/check_notices.py` checks against the sources; `tools/ci/stack.py` writes this section. The counts (tests, references, CI jobs, pinned actions) change with almost every pull request, so they are not kept here: `python3 tools/ci/stack.py --json` prints them, and the site shows them.
{END}"""


def main(args):
    data = facts()
    doubled = tool_versions_set_elsewhere()
    if doubled:
        sys.exit("stack: set in a workflow, not only in tools/versions.env: " + ", ".join(doubled))
    if args == ["--json"]:
        print(json.dumps(data, indent=2, ensure_ascii=False))
        return
    readme = read("README.md")
    if BEGIN not in readme or END not in readme:
        sys.exit("stack: README.md has no under-the-hood markers")
    start, end = readme.index(BEGIN), readme.index(END) + len(END)
    wanted = readme[:start] + readme_section(data) + readme[end:]
    if args == ["--check"]:
        if wanted != readme:
            sys.exit("stack: README.md's \"Under the hood\" is not what the repository says: "
                     "run python3 tools/ci/stack.py")
        print("README.md: \"Under the hood\" as the repository says")
        return
    if args:
        sys.exit("usage: tools/ci/stack.py [--check | --json]")
    (ROOT / "README.md").write_text(wanted, encoding="utf-8")


if __name__ == "__main__":
    main(sys.argv[1:])
