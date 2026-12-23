# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0

"""The home page's place (boreale-site's docs/design.md, "Drawing a place"):
the screens Aurore draws on, from a phone to a television, standing on the
shore, one interface on all of them.

What they show is the same landscape in its other light: at night, the
morning; at dawn, the night. It is one picture behind five openings, so that
the mountains go on from a screen to the next and into the sky around them.
The frames and the interface are drawn here (scene()); the openings are the
clip of site.css's .screens::before, written here too (css(), into
assets/place.css) from the same numbers.
"""
from boreale_site import landscape

H = landscape.HORIZON
# The picture behind (boreale-site's landscape.css, .s-view): where it is in the drawing.
WIDE, PHONE, TOP, HEIGHT = (-560, 2560), (320, 800), -420, 1080


def rect(x, y, w, h, r, css, more=""):
    return f'<rect class="{css}" x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" rx="{r:g}"{more}/>'


def frame(x, y, w, h, r, sides, css="s-build"):
    """A screen's body, hollow: `sides` its left, top, right and bottom borders. (the drawing, its opening)"""
    left, top, right, bottom = sides
    ix, iy, iw, ih, ir = x + left, y + top, w - left - right, h - top - bottom, 4

    def box(x, y, w, h, r, way):
        if way:
            return (f"M{x + r:g} {y:g}h{w - 2 * r:g}a{r:g} {r:g} 0 0 1 {r:g} {r:g}v{h - 2 * r:g}a{r:g} {r:g} 0 0 1 {-r:g} {r:g}"
                    f"h{2 * r - w:g}a{r:g} {r:g} 0 0 1 {-r:g} {-r:g}v{2 * r - h:g}a{r:g} {r:g} 0 0 1 {r:g} {-r:g}z")
        return (f"M{x + r:g} {y:g}a{r:g} {r:g} 0 0 0 {-r:g} {r:g}v{h - 2 * r:g}a{r:g} {r:g} 0 0 0 {r:g} {r:g}"
                f"h{w - 2 * r:g}a{r:g} {r:g} 0 0 0 {r:g} {-r:g}v{2 * r - h:g}a{r:g} {r:g} 0 0 0 {-r:g} {-r:g}z")
    return f'<path class="{css}" d="{box(x, y, w, h, r, True)}{box(ix, iy, iw, ih, ir, False)}"/>', (ix, iy, iw, ih)


def interface(at, rail=True, columns=3, unit=1.0):
    """The same interface in an opening: a rail (or a bar under it), a wide
    card with the focus, a row of cards."""
    x, y, w, h = at
    u, out = unit, []
    pad = 9 * u
    if rail:
        for i in range(4):
            out.append(rect(x + pad, y + pad + i * 15 * u, 8 * u, 8 * u, 2.6 * u, "p-on" if i == 0 else "p-ink"))
        left, bottom = x + pad + 19 * u, y + h - pad
    else:
        step = (w - 2 * pad - 8 * u) / 3
        for i in range(4):
            out.append(rect(x + pad + i * step, y + h - pad - 8 * u, 8 * u, 8 * u, 2.6 * u, "p-on" if i == 0 else "p-ink"))
        left, bottom = x + pad, y + h - pad - 17 * u
    wide, tall, gap = x + w - pad - left, bottom - y - pad, 7 * u
    top = tall * 0.56
    out.append(rect(left, y + pad, wide, top, 6 * u, "p-card"))
    out.append(rect(left, y + pad, wide, top, 6 * u, "p-focus p-wide"))
    out.append(rect(left + 9 * u, y + pad + 10 * u, wide * 0.42, 7 * u, 3.5 * u, "p-ink"))
    out.append(rect(left + 9 * u, y + pad + 22 * u, wide * 0.27, 4 * u, 2 * u, "p-ink p-soft"))
    each = (wide - gap * (columns - 1)) / columns
    for i in range(columns):
        card = (left + i * (each + gap), y + pad + top + gap, each, tall - top - gap, 5 * u)
        out.append(rect(*card, "p-card"))
        # Where the focus goes next (site.css): the first card, then the last, or the only one.
        if i in (0, columns - 1):
            out.append(rect(*card, "p-focus " + ("p-only" if columns == 1 else "p-last" if i else "p-first")))
    return "".join(out)


def television(x, w, h):
    y = H - h - 13
    drawn, hole = frame(x, y, w, h, 9, (5, 5, 5, 6))
    feet = f'<path class="s-build" d="M{x + w * .2:g} {y + h - 2:g}h7l-9 {H - y - h + 2:g}h-6zM{x + w * .8:g} {y + h - 2:g}h-7l9 {H - y - h + 2:g}h6z"/>'
    return feet + drawn + interface(hole, unit=1.5), [hole]


def monitor(x, w, h):
    y = H - h - 24
    drawn, hole = frame(x, y, w, h, 7, (4.5, 4.5, 4.5, 4.5))
    foot = rect(x + w / 2 - 7, y + h - 2, 14, 24, 0, "s-build") + rect(x + w / 2 - 32, H - 5, 64, 5, 2, "s-build")
    return foot + drawn + interface(hole, unit=1.0), [hole]


def phone(x, w, h):
    drawn, hole = frame(x, H - h, w, h, 9, (3.5, 5, 3.5, 5))
    return drawn + interface(hole, rail=False, columns=1, unit=0.72), [hole]


def handheld(x, w, h):
    y, side = H - h, h * 0.36
    drawn, hole = frame(x, y, w, h, h * 0.24, (side, 6, side, 6))
    cy, left, right, d = y + h / 2, x + side / 2, x + w - side / 2, h * .085
    knobs = f'<circle class="s-build-2" cx="{left:g}" cy="{cy - h * .17:g}" r="{h * .1:g}"/><circle class="s-build-2" cx="{right:g}" cy="{cy + h * .17:g}" r="{h * .1:g}"/>'
    for cx, c in ((left, cy + h * .17), (right, cy - h * .17)):
        knobs += "".join(f'<circle class="s-build-2" cx="{cx + dx * d:g}" cy="{c + dy * d:g}" r="{h * .035:g}"/>' for dx, dy in ((0, -1), (0, 1), (-1, 0), (1, 0)))
    return drawn + knobs + interface(hole, unit=0.82), [hole]


def clamshell(x, w, h):
    half = h / 2 - 2
    top, upper = frame(x, H - h, w, half, 7, (9, 5, 9, 5))
    low, lower = frame(x, H - half, w, half, 7, (17, 5, 17, 6))
    hinge = rect(x + 6, H - half - 5, w - 12, 6, 0, "s-build")
    ux, uy, uw, uh = upper
    card = rect(ux + 6, uy + 7, uw * .5, 5, 2.5, "p-ink") + rect(ux + 6, uy + 15, uw * .32, 3, 1.5, "p-ink p-soft")
    return top + hinge + low + card + interface(lower, rail=False, columns=2, unit=0.5), [upper, lower]


def row(parts):
    drawn, holes = zip(*parts)
    return "".join(drawn), [hole for some in holes for hole in some]


def wide():
    drawn, holes = row([phone(262, 52, 108), monitor(342, 190, 122), television(562, 316, 184), handheld(908, 184, 86), clamshell(1120, 84, 104)])
    pines = "".join(landscape.pine(x, h) for x, h in ((176, 96), (204, 132), (232, 70), (1236, 78), (1262, 118), (1296, 88)))
    return pines + drawn, holes


def narrow():
    return row([phone(448, 50, 104), television(520, 288, 170), handheld(830, 160, 76)])


def scene(label):
    """The scene of the home page (landscape.scene())."""
    return landscape.scene(wide()[0], label, ground=landscape.shore(110, 1360), phone=narrow()[0], css="screens")


def polygon(holes, span):
    """The openings as one clip-path, in parts of the picture: each reached
    from the same corner and left the same way."""
    left, width = span

    def at(x, y):
        return f"{(x - left) / width * 100:.3f}% {(y - TOP) / HEIGHT * 100:.3f}%"
    points = []
    for x, y, w, h in holes:
        points += ["0% 0%", at(x, y), at(x + w, y), at(x + w, y + h), at(x, y + h), at(x, y), "0% 0%"]
    return f"polygon({', '.join(points)})"


def css():
    """The openings of site.css's .screens::before, for each of the scene's drawings."""
    return ("/* Written by tools/site/place.py: the screens' openings. */\n"
            f".screens::before, .screens::after {{ clip-path: {polygon(wide()[1], WIDE)}; }}\n"
            f"@media (max-width: 760px) {{ .screens::before, .screens::after {{ clip-path: {polygon(narrow()[1], WIDE)}; }} }}\n"
            f"@media (max-width: 480px) {{ .screens::before, .screens::after {{ clip-path: {polygon(narrow()[1], PHONE)}; }} }}\n")
