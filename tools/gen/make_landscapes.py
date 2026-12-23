#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

"""Makes the pictures of the demo's Horizon screen (resources/img/landscape):
the lake of Boréale's sites, at night and at dawn, cut for a screen of
1280 × 720 whose shore is SHORE px down, and a game's banner, a scene of
tools/gen/cover_scenes.py. Made here and committed, as the covers are
(make_covers.py): no build needs Chromium.

    python3 tools/gen/make_landscapes.py resources/img/landscape

Needs library/boreale-site, and what make_covers.py needs.
"""

import io
import os
import random
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cover_scenes as scenes  # noqa: E402
import make_covers  # noqa: E402

SITE = Path(__file__).resolve().parent.parent.parent / "library" / "boreale-site"
SHORE = 446           # of the screen, as examples/demo/src/activity/horizon_activity.cpp has it
SCALE = 0.8           # px of the screen to a unit of the drawing
LEFT, TOP = 425, 906  # units of the drawing: left of the screen, and over the shore
BANNER = (854, 480)   # a game's banner on a server


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: make_landscapes.py <resources/img/landscape>")
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    for name in ("night", "dawn"):
        picture = Image.open(SITE / "assets" / "landscape" / f"{name}.webp").convert("RGB")
        unit = picture.width / 2560  # the drawing is 2560 × 1080 units
        left, top = LEFT * unit, (TOP - SHORE / SCALE) * unit
        width, height = 1280 / SCALE * unit, picture.height - top
        cut = picture.crop((round(left), round(top), round(left + width), picture.height))
        size = (1280, round(1280 * height / width))
        cut.resize(size, Image.LANCZOS).save(out / f"{name}.jpg", "JPEG", quality=84, optimize=True)
        print(f"{name}: {size[0]} x {size[1]}")

    from playwright.sync_api import sync_playwright
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM") or None)
        tab = browser.new_page(viewport={"width": 1280, "height": 720}, device_scale_factor=1)
        picture = scenes.svg("space", make_covers.palette(230 / 360, 0), random.Random("space/0"), 0, "wide")
        tab.set_content(make_covers.PAGE.format(font="", w=1280, h=720, svg=picture), wait_until="load")
        shot = Image.open(io.BytesIO(tab.screenshot()))
        shot.convert("RGB").resize(BANNER, Image.LANCZOS).save(out / "banner.jpg", "JPEG", quality=80, optimize=True)
        browser.close()


if __name__ == "__main__":
    main()
