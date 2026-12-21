#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

"""Checks that each pin of tools/versions.env exists in the registry that installs it.

A pin that a registry does not publish fails the workflows that install it only
when they run, and in the apps that read this file too: Playwright 1.65.3 is on
PyPI but not on npm, so PlayGuard's release screens failed on `npm install`
(PlayGuard#755). Each pin is checked in every registry its workflows use.
Needs the network. Run from anywhere: python3 tools/check/check_pins.py
"""

import json
import pathlib
import sys
import urllib.error
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
ENV = ROOT / "tools" / "versions.env"

# key -> (registry name, URL of one version's metadata); {v} is the pin.
# Emscripten is a commit, checked by tools/ci/stack.py and the CI's SDK step.
REGISTRIES = {
    "PLAYWRIGHT_VERSION": [
        ("PyPI", "https://pypi.org/pypi/playwright/{v}/json"),   # CI's pip install
        ("npm", "https://registry.npmjs.org/playwright/{v}"),    # apps' npm install
    ],
    "PILLOW_VERSION": [
        ("PyPI", "https://pypi.org/pypi/pillow/{v}/json"),
    ],
}


def pins():
    values = {}
    for line in ENV.read_text(encoding="utf-8").splitlines():
        if "=" in line and not line.startswith("#"):
            key, _, value = line.partition("=")
            values[key.strip()] = value.strip()
    return values


def published(url):
    """True if the registry has the version, False if it answers 404."""
    request = urllib.request.Request(url, headers={"User-Agent": "aurore-ci-pin-check"})
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            json.load(response)
            return True
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return False
        raise


def main():
    values = pins()
    failures = []
    for key, targets in REGISTRIES.items():
        if key not in values:
            failures.append(f"{key} missing from {ENV.name}")
            continue
        for registry, template in targets:
            url = template.format(v=values[key])
            if published(url):
                print(f"OK   {key}={values[key]} on {registry}")
            else:
                failures.append(f"{key}={values[key]} not published on {registry} ({url})")
    for failure in failures:
        print("FAIL " + failure, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
