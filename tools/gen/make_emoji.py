#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
#
# Makes the emoji of resources/img/emoji (README.md there) and the table of
# GitHub's shortcodes (library/include/aurore/cadran/util/emoji_codes.hpp):
#
#     python3 tools/gen/make_emoji.py               the table, and every picture again
#     python3 tools/gen/make_emoji.py 1f600 1f680   these pictures too (code points in
#                                               lowercase hex joined by a dash, without
#                                               fe0f: 1f1eb-1f1f7)
#
# The pictures are the 72x72 PNGs of one release of jdecked/twemoji (the
# maintained Twemoji), VERSION below: one for each emoji that has a shortcode,
# without the skin tones, and those already there. SIGNS aside, they look as
# Twemoji made them, with fewer colours (QUALITY) to weigh less in the apps.
#
#     pip install Pillow==13.0.0.post1 imagequant==1.1.6 pyoxipng==9.1.1
#
# The shortcodes are those of github/gemoji, GEMOJI below.
# Both from jsDelivr, which serves the tags. The output is the same on every
# run. tools/check/check_notices.py checks the notices name VERSION.

import concurrent.futures
import io
import json
import pathlib
import re
import struct
import sys
import urllib.error
import urllib.request
import zlib

import imagequant
import oxipng
from PIL import Image

VERSION = "17.0.3"
GEMOJI = "4.1.0"
PICTURE_URL = "https://cdn.jsdelivr.net/gh/jdecked/twemoji@{version}/assets/72x72/{name}.png"
CODES_URL = "https://cdn.jsdelivr.net/gh/github/gemoji@v{version}/db/emoji.json"
ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
FOLDER = ROOT / "resources" / "img" / "emoji"
TABLE = ROOT / "library" / "include" / "aurore" / "cadran" / "util" / "emoji_codes.hpp"

# Signs Twemoji draws all in its near black, lost on a dark theme: in its grey
# instead, seen on both. What is black by name or by nature stays black.
SIGNS = set("1f4b2 1f4de 1f519 1f51a 1f51b 1f51c 1f51d 1f7f0 2122 2660 2663 2714 2716 2795 2796 2797 27b0 3030 a9 ae".split())
GREY = bytes.fromhex("8899a6")

# Out of 100, as pngquant's: the fewest colours that keep it. At 80 the change
# cannot be seen at the size of a text (drawn 45 px wide, 99 % of the pixels
# are under a delta E of 1.9 in the median picture, 6 in the worst).
QUALITY = 80

HEADER = """\
// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// Made by tools/gen/make_emoji.py, not by hand: GitHub's emoji shortcodes
// (gemoji {gemoji}), sorted, each with its emoji as emoji.hpp names it. All of
// them have a picture in resources/img/emoji.
#pragma once

namespace emoji
{{

/// A shortcode without its colons, and its emoji's code points in hex.
struct Code
{{
    const char* name;
    const char* icon;
}};

// clang-format off
inline constexpr Code CODES[] = {{
{rows}
}};
// clang-format on

}} // namespace emoji
"""


def fetch(url):
    for attempt in range(3):
        try:
            with urllib.request.urlopen(url, timeout=30) as response:
                return response.read()
        except urllib.error.HTTPError as error:
            if error.code == 404:
                return None
            if attempt == 2:
                raise
        except OSError:
            if attempt == 2:
                raise
    return None


def in_grey(png):
    """The PNG (with a palette) with the dark entries of its palette in GREY."""
    out, at = png[:8], 8
    while at < len(png):
        size, kind = struct.unpack(">I4s", png[at:at + 8])
        data = png[at + 8:at + 8 + size]
        if kind == b"PLTE":
            colours = [data[i:i + 3] for i in range(0, size, 3)]
            data = b"".join(GREY if max(c) < 75 else c for c in colours)
        out += struct.pack(">I", size) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
        at += size + 12
    return out


def lighter(png):
    """The PNG with fewer colours, compressed again; as it was when that is no smaller."""
    few = imagequant.quantize_pil_image(Image.open(io.BytesIO(png)).convert("RGBA"), dithering_level=0.0, max_quality=QUALITY)
    out = io.BytesIO()
    few.save(out, "PNG")
    small = oxipng.optimize_from_memory(out.getvalue(), level=4, strip=oxipng.StripChunks.all())
    return min(small, png, key=len)


def picture(name, qualified):
    # Twemoji keeps fe0f in the names of most joined emoji, not of all
    for candidate in dict.fromkeys((qualified, name)):
        png = fetch(PICTURE_URL.format(version=VERSION, name=candidate))
        if png:
            (FOLDER / f"{name}.png").write_bytes(lighter(in_grey(png) if name in SIGNS else png))
            return
    sys.exit(f"{name}: not in Twemoji {VERSION}")


def main(names):
    for name in names:
        if not re.fullmatch(r"[0-9a-f]{2,6}(-[0-9a-f]{2,6})*", name):
            sys.exit(f"{name}: not code points in lowercase hex")
    wanted = {name: name for name in [p.stem for p in FOLDER.glob("*.png")] + names}
    codes = {}
    for entry in json.loads(fetch(CODES_URL.format(version=GEMOJI))):
        points = [f"{ord(c):x}" for c in entry["emoji"]]
        name = "-".join(p for p in points if p != "fe0f")
        wanted[name] = "-".join(points) if "200d" in points else name
        for alias in entry["aliases"]:
            codes[alias] = name
    TABLE.write_text(HEADER.format(gemoji=GEMOJI, rows="\n".join(f'    {{ "{c}", "{codes[c]}" }},' for c in sorted(codes))))
    with concurrent.futures.ProcessPoolExecutor() as pool:
        list(pool.map(picture, wanted.keys(), wanted.values(), chunksize=8))
    print(f"{FOLDER.relative_to(ROOT)}: {len(wanted)} emoji from Twemoji {VERSION}; {len(codes)} shortcodes from gemoji {GEMOJI}")


if __name__ == "__main__":
    main(sys.argv[1:])
