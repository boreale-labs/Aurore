#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""Makes resources/iconfont/*.ttf: the icon fonts of the `material-symbols` and
`phosphor` icon providers (core/icon_provider), cut down to the logical icons of
that table.

    npm pack @phosphor-icons/web material-symbols   (then untar both)
    tools/gen/make_icon_fonts.py PHOSPHOR_PACKAGE_DIR MATERIAL_SYMBOLS_PACKAGE_DIR

Material Symbols (Outlined, Apache 2.0) is cut at wght 400, FILL 0, GRAD 0,
opsz 24, and keeps the code points of Material Icons. Phosphor (Regular, MIT)
keeps its own: the script prints the table to paste in core/icon_provider.cpp.
Needs fontTools and brotli (pip install fonttools brotli).
"""
import re
import sys
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

OUT = Path(__file__).resolve().parent.parent.parent / "resources" / "iconfont"
# logical name -> Phosphor icon name
PH = {"home":"house","settings":"gear","search":"magnifying-glass","close":"x","check":"check","arrow_back":"arrow-left","arrow_forward":"arrow-right","more_horiz":"dots-three","more_vert":"dots-three-vertical","add":"plus","remove":"minus","delete":"trash","edit":"pencil-simple","info":"info","warning":"warning","error":"warning-circle","help":"question","refresh":"arrow-clockwise","sync":"arrows-clockwise","menu":"list","star":"star","folder":"folder","file_download":"download-simple","file_upload":"upload-simple","share":"export","lock":"lock","wifi":"wifi-high","play_arrow":"play","pause":"pause","stop":"stop","content_copy":"copy","save":"floppy-disk","mail":"envelope-simple","event":"calendar-blank","person":"user","link":"link","filter_list":"funnel","sort":"arrows-down-up","expand_more":"caret-down","expand_less":"caret-up","chevron_right":"caret-right","chevron_left":"caret-left","photo_camera":"camera","print":"printer","zoom_in":"magnifying-glass-plus","volume_up":"speaker-high","volume_off":"speaker-slash","language":"globe","power_settings_new":"power"}
# the Material code points of the same logical names (same order as the table)
MAT = [0xE88A,0xE8B8,0xE8B6,0xE5CD,0xE5CA,0xE5C4,0xE5C8,0xE5D3,0xE5D4,0xE145,0xE15B,0xE872,0xE3C9,0xE88E,0xE002,0xE000,0xE887,0xE5D5,0xE627,0xE5D2,0xE838,0xE2C7,0xE2C4,0xE2C6,0xE80D,0xE897,0xE63E,0xE037,0xE034,0xE047,0xE14D,0xE161,0xE158,0xE878,0xE7FD,0xE157,0xE152,0xE164,0xE5CF,0xE5CE,0xE5CC,0xE5CB,0xE412,0xE8AD,0xE8FF,0xE050,0xE04F,0xE894,0xE8AC]


def cut(font, codes, path):
    o = subset.Options()
    o.layout_features = []
    o.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]
    o.notdef_outline = True
    o.glyph_names = False
    o.hinting = False
    s = subset.Subsetter(o)
    s.populate(unicodes=codes)
    s.subset(font)
    font.flavor = None
    font.save(path)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    ph_dir, ms_dir = Path(sys.argv[1]), Path(sys.argv[2])
    css = (ph_dir / "src" / "regular" / "style.css").read_text()
    cp = {m.group(1): int(m.group(2), 16) for m in re.finditer(r'\.ph-([a-z0-9-]+):before\s*\{\s*content:\s*"\\([0-9a-f]+)"', css)}
    codes = {n: cp[v] for n, v in PH.items()}
    OUT.mkdir(parents=True, exist_ok=True)
    cut(TTFont(ph_dir / "src" / "regular" / "Phosphor.ttf"), sorted(codes.values()), OUT / "phosphor.ttf")
    for n, c in codes.items():
        print(f'{{ "{n}", 0x{c:X} }},')
    f = TTFont(ms_dir / "material-symbols-outlined.woff2")
    missing = [hex(c) for c in MAT if c not in f.getBestCmap()]
    if missing:
        sys.exit("Material Symbols lacks " + ", ".join(missing))
    f = instancer.instantiateVariableFont(f, {"wght": 400, "FILL": 0, "GRAD": 0, "opsz": 24})
    cut(f, MAT, OUT / "material-symbols.ttf")


main()
