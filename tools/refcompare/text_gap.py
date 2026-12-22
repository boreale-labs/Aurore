#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""How far Aurore's text is from the desktop's: the `text` scene of
aurore-scenes against the same lines drawn here by GTK 4 or Qt 6, with the same
font (fontconfig's sans-serif) and the user's settings.

    text_gap.py <scene folder> --toolkit gtk|qt [--scale 1|2] [--out picture.png]

The folder holds text.png and text.json (`aurore-scenes --system-fonts
--profile gnome|kde --theme light text`). Each line is compared on its own ink:
where it starts, how wide it is, and its pixels once both are put on the same
whole pixel, as the layout around the text is not what is measured. GTK needs a
display (Xvfb will do), Qt none. Not run by CI.
"""
import argparse
import json
import os
import sys

import numpy as np
from PIL import Image

TEXT = "Quiet harbour, 1984: Wavy Type"


def draw_gtk(size, ink, paper, scale):
    os.environ.setdefault("GSK_RENDERER", "ngl")
    import cairo
    import gi
    gi.require_version("Gtk", "4.0")
    gi.require_version("Gsk", "4.0")
    from gi.repository import Gdk, GLib, Graphene, Gtk, PangoCairo
    if not Gtk.init_check():
        sys.exit("GTK has no display (xvfb-run)")
    state = draw_gtk.__dict__
    if "window" not in state:
        window = Gtk.Window(default_width=60, default_height=60)
        window.present()
        for _ in range(200):
            GLib.MainContext.default().iteration(False)
        state["window"] = window
    window = state["window"]
    width, height = 900 * scale, 80 * scale
    layout = window.create_pango_layout(TEXT)
    # What `font-rendering = automatic`, the default since GTK 4.16, sets: older ones round
    # each advance to a whole pixel at scale 1
    context = layout.get_context()
    context.set_round_glyph_positions(False)
    options = cairo.FontOptions()
    options.set_antialias(cairo.ANTIALIAS_GRAY)
    options.set_hint_metrics(cairo.HINT_METRICS_OFF)
    options.set_hint_style(cairo.HINT_STYLE_SLIGHT)
    PangoCairo.context_set_font_options(context, options)
    description = context.get_font_description().copy()
    description.set_family("sans-serif")
    description.set_absolute_size(size * scale * 1024)
    layout.set_font_description(description)

    def rgba(c):
        color = Gdk.RGBA()
        color.red, color.green, color.blue, color.alpha = [v / 255 for v in c] + [1]
        return color

    snapshot = Gtk.Snapshot()
    bounds = Graphene.Rect().init(0, 0, width, height)
    snapshot.append_color(rgba(paper), bounds)
    snapshot.translate(Graphene.Point().init(10, 10))
    snapshot.append_layout(layout, rgba(ink))
    texture = window.get_native().get_renderer().render_texture(snapshot.to_node(), bounds)
    downloader = Gdk.TextureDownloader.new(texture)
    downloader.set_format(Gdk.MemoryFormat.R8G8B8A8)
    data, stride = downloader.download_bytes()
    pixels = np.frombuffer(data.get_data(), np.uint8).reshape(texture.get_height(), stride)
    return pixels[:, :texture.get_width() * 4].reshape(texture.get_height(), -1, 4)[:, :, :3]


def draw_qt(size, ink, paper, scale):
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    from PyQt6.QtCore import QPointF
    from PyQt6.QtGui import QColor, QFont, QGuiApplication, QImage, QPainter
    if "app" not in draw_qt.__dict__:
        draw_qt.app = QGuiApplication([])
    image = QImage(900 * scale, 80 * scale, QImage.Format.Format_RGB888)
    image.fill(QColor(*paper))
    font = QFont("sans-serif")
    font.setPixelSize(size * scale)
    painter = QPainter(image)
    painter.setFont(font)
    painter.setPen(QColor(*ink))
    painter.drawText(QPointF(10, 50 * scale), TEXT)
    painter.end()
    data = image.constBits().asstring(image.sizeInBytes())
    return np.frombuffer(data, np.uint8).reshape(image.height(), image.bytesPerLine())[:, :image.width() * 3].reshape(image.height(), -1, 3)


def coverage(picture, ink, paper):
    """How much of each pixel is ink (0 to 1), from the blended colours"""
    axis = np.asarray(ink, float) - np.asarray(paper, float)
    return np.clip(((picture.astype(float) - paper) @ axis) / (axis @ axis), 0, 1)


def box(cover):
    ys, xs = np.where(cover > 0.02)
    return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1


def place(cover, left, top, width, height):
    out = np.zeros((height, width))
    part = cover[top:top + height, left:left + width]
    out[:part.shape[0], :part.shape[1]] = part
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder")
    parser.add_argument("--toolkit", choices=("gtk", "qt"), required=True)
    parser.add_argument("--scale", type=int, default=1)
    parser.add_argument("--out")
    options = parser.parse_args()

    shot = np.asarray(Image.open(os.path.join(options.folder, "text.png")).convert("RGB"))
    with open(os.path.join(options.folder, "text.json"), encoding="utf-8") as file:
        views = json.load(file)["views"]
    paper = shot[2, 2].astype(int)
    last = views["text28"]
    y0, y1 = (int(last["y"]) - 4) * options.scale, int(last["y"] + last["h"] + 8) * options.scale
    area = shot[y0:y1].reshape(-1, 3).astype(int)
    ink = area[np.argmax(np.abs(area - paper).sum(axis=1))]
    draw = draw_gtk if options.toolkit == "gtk" else draw_qt

    rows, same = [], True
    print(f"{'size':>4} {'width':>11} {'height':>9} {'mean':>7} {'worst':>6} {'>10 %':>7}   (Aurore / {options.toolkit}; coverage, over the pixels with ink)")
    for name, view in views.items():
        size = int(name[4:])
        top, bottom = (int(view["y"]) - 6) * options.scale, int(view["y"] + view["h"] + 8) * options.scale
        ours = coverage(shot[top:bottom], ink, paper)
        theirs = coverage(draw(size, ink, paper, options.scale), ink, paper)
        a, b = box(ours), box(theirs)
        width, height = max(a[2] - a[0], b[2] - b[0]) + 2, max(a[3] - a[1], b[3] - b[1]) + 2
        first = place(ours, a[0], a[1], width, height)
        # The first letter may start on either side of a pixel's edge
        best = None
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                second = place(theirs, b[0] + dx, b[1] + dy, width, height)
                gap = np.abs(first - second)
                if best is None or gap.sum() < best[0].sum():
                    best = (gap, second)
        gap, second = best
        inked = (first > 0) | (second > 0)
        values = gap[inked]
        same = same and values.max() < 0.02
        print(f"{size:>4} {a[2] - a[0]:>5}/{b[2] - b[0]:<5} {a[3] - a[1]:>4}/{b[3] - b[1]:<4} {values.mean() * 100:>6.2f}% {values.max() * 100:>5.1f}% {(values > 0.1).mean() * 100:>6.1f}%")
        rows += [first, second, gap]
    if options.out:
        width = max(row.shape[1] for row in rows)
        lines = [np.pad(row, ((2, 4), (4, 4 + width - row.shape[1]))) for row in rows]
        Image.fromarray(((1 - np.vstack(lines)) * 255).astype(np.uint8)).save(options.out)
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
