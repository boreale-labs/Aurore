#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

"""The home page's pictures (site/README.md, "The pictures"): what Aurore
draws, taken by the test harness without a window, in each language and both
themes, into site/assets/shots/ as WebP.

    cmake --preset tests && cmake --build --preset tests --target aurore-tour aurore-site-shots
    python3 tools/site/shots.py [--build build/tests/tests] [--language fr] [--only hello,looks]

- hello/<language>-<theme>.webp and -said.webp: the screen of the page's own
  code (HELLO_XML in build_site.py), before and after its button is pressed.
- looks/<language>-<look>-<theme>.webp: the demo's library in Cadran and in the
  demo's theme folders.
- apps/<language>-<app>-<theme>.webp: PlayGuard's and Pulka's main screens,
  smaller copies of boreale.dev's (site/assets/shots/ in a checkout of
  boreale-labs/boreale, --boreale); only drawn again with it.
- consoles/<console>.webp: the demo on each simulated console, in English (its
  texts are too small to read there).

Needs Pillow, and the system's Chinese, Japanese and Korean fonts (Noto Sans
CJK). The pictures are the same at every run on a machine.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image

import build_site
from build_site import CONSOLES, HELLO_XML, LANGUAGES, LOOKS, MADE_WITH, boreale as boreale_site

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "site" / "assets" / "shots"


def draw(command):
    done = subprocess.run([str(c) for c in command], cwd=ROOT, capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"shots: {' '.join(map(str, command))}\n{done.stdout}{done.stderr}")
    # A text the box cuts, in one language, is a defect of the picture
    for line in done.stdout.splitlines():
        if ": cut: " in line:
            print(f"shots: {line}")


def save(png, name, quality=82):
    target = OUT / f"{name}.webp"
    target.parent.mkdir(parents=True, exist_ok=True)
    with Image.open(png) as picture:
        picture.convert("RGB").save(target, quality=quality, method=6)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--build", type=Path, default=ROOT / "build" / "tests" / "tests", help="where the two programs are")
    parser.add_argument("--language", help="one language's (en-US, fr…), else all")
    parser.add_argument("--only", default="hello,looks,consoles", help="which of them, with commas")
    parser.add_argument("--boreale", type=Path, help="a checkout of boreale-labs/boreale, for the apps' screens")
    args = parser.parse_args()
    build, only = args.build.resolve(), set(args.only.split(","))
    languages = [code for code, *_ in LANGUAGES if args.language in (None, code)]
    if not languages:
        sys.exit(f"shots: no language {args.language}")
    build_site.ROOT = str(ROOT)
    jobs = []
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        (tmp / "hello.xml").write_text(HELLO_XML, encoding="utf-8")

        def hello(lang, theme):
            out = tmp / f"hello-{lang}-{theme}"
            draw([build / "aurore-site-shots", "--texts", f"site/i18n/{lang}.json", "--lang", lang, "--theme", theme,
                  "--screen", tmp / "hello.xml", "--size", "720x480", "--scale", "1.5", "-o", out, "hello"])
            save(out / "hello.png", f"hello/{lang}-{theme}")
            save(out / "hello-said.png", f"hello/{lang}-{theme}-said")

        def look(lang, name, file, variant):
            out = tmp / f"look-{lang}-{name}-{variant}"
            options = ["--variant", variant, "--theme", file] if file else ["--theme", variant]
            draw([build / "aurore-tour", "--lang", lang, *options, "-o", out, "readme-components"])
            save(out / "readme-components.png", f"looks/{lang}-{name.lower()}-{variant}", 76)

        def app(lang, name, theme):
            shots = args.boreale / "site" / "assets" / "shots" / boreale_site.folder(lang)
            with Image.open(shots / f"{name}-{theme}.webp") as picture:
                small = tmp / f"app-{lang}-{name}-{theme}.png"
                picture.convert("RGB").resize((960, 540), Image.LANCZOS).save(small)
            save(small, f"apps/{lang}-{name}-{theme}", 80)

        def console(name):
            out = tmp / f"console-{name}"
            draw([build / "aurore-tour", "-o", out, f"readme-console-{name}"])
            save(out / f"readme-console-{name}.png", f"consoles/{name}")

        for lang in languages:
            if "hello" in only:
                jobs += [(hello, lang, theme) for theme in ("dark", "light")]
            if "looks" in only:
                jobs += [(look, lang, name, file, variant) for name, file in LOOKS for variant in ("dark", "light")]
            if args.boreale:
                jobs += [(app, lang, name, theme) for name in MADE_WITH for theme in ("dark", "light")]
        if "consoles" in only:
            jobs += [(console, name) for name, *_ in CONSOLES]
        with ThreadPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
            for done in [pool.submit(*job) for job in jobs]:
                done.result()
    weight = sum(f.stat().st_size for f in OUT.rglob("*.webp"))
    print(f"shots: {len(jobs)} drawn, {OUT} weighs {weight / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
