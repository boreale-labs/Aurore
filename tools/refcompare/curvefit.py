#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""curvefit: measures an animation in a screen recording and fits the curve a
profile's `[motion]` can write (docs/reference-bench.md, Curves from a
recording).

Run it with `python3 -I tools/refcompare/curvefit.py <command>`; it needs
numpy, and ffmpeg to read a recording. Like refcompare it runs where the
recordings are, never in the public CI, which only runs `selftest`.

Commands
  selftest                    known curves, sampled and blurred as a recording
                              does, are found again within the thresholds
  find    VIDEO               the moments where the picture moves, so that a
                              measure can be aimed (start, length, area)
  measure VIDEO -o CURVE      one movement: --start, --end, --roi x,y,w,h and
                              what is followed there (--track, below)
  fit     CURVE...            the Bezier, the spring and the named easing that
                              fit best, with their error; several curves are
                              fitted together (the same movement, seen twice)

What `--track` follows, from the first image of the range to the last:
  mix    how far each image is on the way from the first to the last (a fade, a
         colour, a highlight)
  x, y   how far the content has slid along that axis, to a part of a pixel:
         each image is looked for in the first one, or in the last with
         --anchor last (a page that comes in)
         With --travel (a page crosses the screen: its width), the images where
         the content is not on screen yet are left out
  size   the side of the area that is not the background (a control that grows)

A curve is `{"schema":1,"samples":[[ms, progress],...],...}`: progress 0 at rest
and 1 at the target, at the times of the recording's own images. The fit also
finds when the movement began, which falls between two images. `quality` says
what the measure is worth: `rms` and `max` are the distance of the curve to the
samples, `duration_error_ms` one standard error of the duration. A fit whose
rms is above `curves.max_rms_error` (thresholds.json) is not kept, and neither
is one drawn by fewer than `curves.min_moving_samples` moving images.
"""

import argparse
import json
import math
import os
import re
import subprocess
import sys

try:
    import numpy as np
except ImportError:
    np = None

HERE = os.path.dirname(os.path.abspath(__file__))
SCHEMA = 1
SETTLE = 0.002  # Spring::make's: at rest once it stays within 0.2 % of the target
# Used when thresholds.json has no such key
DEFAULTS = {"max_rms_error": 0.02, "min_moving_samples": 5}


# ---------------------------------------------------------------- curves --

def bezier(x1, y1, x2, y2, x):
    """cubic-bezier(x1, y1, x2, y2) at the times x (0..1), by bisection."""
    x = np.clip(np.asarray(x, dtype=float), 0.0, 1.0)
    lo, hi = np.zeros_like(x), np.ones_like(x)
    for _ in range(30):
        t = (lo + hi) / 2
        below = 3 * (1 - t) ** 2 * t * x1 + 3 * (1 - t) * t * t * x2 + t ** 3 < x
        lo, hi = np.where(below, t, lo), np.where(below, hi, t)
    t = (lo + hi) / 2
    y = 3 * (1 - t) ** 2 * t * y1 + 3 * (1 - t) * t * t * y2 + t ** 3
    return np.where(x <= 0, 0.0, np.where(x >= 1, 1.0, y))


def spring(omega, ratio, s):
    """A damped spring from 0 to 1, at rest at 0, `s` seconds after the release."""
    s = np.maximum(np.asarray(s, dtype=float), 0.0)
    if abs(ratio - 1) < 1e-4:
        return 1 - np.exp(-omega * s) * (1 + omega * s)
    if ratio < 1:
        d = omega * math.sqrt(1 - ratio * ratio)
        return 1 - np.exp(-ratio * omega * s) * (np.cos(d * s) + ratio * omega / d * np.sin(d * s))
    r = omega * math.sqrt(ratio * ratio - 1)
    a, b = -ratio * omega + r, -ratio * omega - r
    return 1 - (b * np.exp(a * s) - a * np.exp(b * s)) / (b - a)


def settle_ms(omega, ratio):
    s = np.linspace(0, 10, 20001)
    off = np.nonzero(np.abs(spring(omega, ratio, s) - 1) > SETTLE)[0]
    return float(s[off[-1]] * 1000) if len(off) else 0.0


# The easings `[motion]` knows by name, that a system may use as they are
EASINGS = {
    "linear": lambda x: x,
    "quadratic-in": lambda x: x ** 2,
    "quadratic-out": lambda x: 1 - (1 - x) ** 2,
    "quadratic-in-out": lambda x: np.where(x < 0.5, 2 * x * x, 1 - 2 * (1 - x) ** 2),
    "cubic-in": lambda x: x ** 3,
    "cubic-out": lambda x: 1 - (1 - x) ** 3,
    "cubic-in-out": lambda x: np.where(x < 0.5, 4 * x ** 3, 1 - 4 * (1 - x) ** 3),
    "quartic-out": lambda x: 1 - (1 - x) ** 4,
    "quintic-out": lambda x: 1 - (1 - x) ** 5,
    "sinusoidal-out": lambda x: np.sin(x * math.pi / 2),
    "sinusoidal-in-out": lambda x: (1 - np.cos(x * math.pi)) / 2,
}


# ------------------------------------------------------------------- fit --

def least_squares(residual, start, low, high, steps=30):
    """Levenberg-Marquardt with a numeric Jacobian and clamped parameters."""
    low, high = np.array(low, dtype=float), np.array(high, dtype=float)
    p = np.clip(np.array(start, dtype=float), low, high)
    span = np.maximum(high - low, 1e-9)
    r = residual(p)
    cost, damping = float(r @ r), 1e-2
    jac = None
    for _ in range(steps):
        jac = np.empty((len(r), len(p)))
        for i in range(len(p)):
            h = 1e-5 * span[i] * (1 if p[i] + 1e-5 * span[i] <= high[i] else -1)
            q = p.copy()
            q[i] += h
            jac[:, i] = (residual(q) - r) / h
        scale = np.maximum((jac * jac).sum(axis=0), 1e-12)
        moved = False
        for _ in range(8):
            normal = jac.T @ jac + damping * np.diag(scale)
            try:
                step = np.linalg.solve(normal, -jac.T @ r)
            except np.linalg.LinAlgError:  # a parameter no sample depends on
                step = np.linalg.lstsq(normal, -jac.T @ r, rcond=None)[0]
            q = np.clip(p + step, low, high)
            rq = residual(q)
            if float(rq @ rq) < cost:
                gain = cost - float(rq @ rq)
                p, r, cost, damping, moved = q, rq, float(rq @ rq), damping / 4, gain > 1e-4 * cost + 1e-12
                break
            damping *= 4
        if not moved:
            break
    return p, r, jac


def moving(progress):
    """How many samples are on the way, neither at rest nor arrived."""
    p = np.asarray(progress)
    return int(((p > 0.02) & (p < 0.98)).sum())


class Fitter:
    """Fits one model to one or several curves: the shape is shared, each curve
    has its own beginning (`t0`, between two images)."""

    def __init__(self, curves):
        self.t = [np.array([s[0] for s in c["samples"]], dtype=float) for c in curves]
        self.p = [np.array([s[1] for s in c["samples"]], dtype=float) for c in curves]
        self.want = np.concatenate(self.p)
        self.first = [float(t[max(0, int(np.argmax(p > 0.02)) - 1)]) for t, p in zip(self.t, self.p)]
        last = [float(t[min(len(t) - 1, int(np.nonzero(p < 0.98)[0][-1]) + 1)]) for t, p in zip(self.t, self.p)]
        self.span = max(20.0, max(b - a for a, b in zip(self.first, last)))
        self.frame = float(np.median(np.concatenate([np.diff(t) for t in self.t])))

    def run(self, shape, starts, low, high, prior=None):
        """`prior(q)`: small residuals added to the samples', that choose among
        shapes the samples cannot tell apart."""
        k = len(low)
        n = len(self.want)
        slack = max(60.0, 3 * self.frame)
        low = list(low) + [f - slack for f in self.first]
        high = list(high) + [f + slack for f in self.first]

        def residual(q):
            r = np.concatenate([shape(q[:k], t - q[k + i]) for i, t in enumerate(self.t)]) - self.want
            return r if prior is None else np.concatenate([r, prior(q[:k])])

        best = None
        for s in starts:
            for shift in (0.0, 0.5 * self.frame):
                found = least_squares(residual, list(s) + [f + shift for f in self.first], low, high)
                if best is None or found[1] @ found[1] < best[1] @ best[1]:
                    best = found
        p, r, jac = best
        # The error of each parameter, from the scatter of the samples; one held
        # at its limit has none
        inside = (p > np.array(low) + 1e-9) & (p < np.array(high) - 1e-9)
        err = np.zeros(len(p))
        j = jac[:, inside]
        cov = np.linalg.pinv(j.T @ j) * float(r @ r) / max(1, len(r) - len(p))
        err[inside] = np.sqrt(np.maximum(np.diag(cov), 0))
        r = r[:n]
        return p[:k], err[:k], {"rms": float(np.sqrt(np.mean(r * r))), "max": float(np.abs(r).max())}, [float(v) for v in p[k:]]


def fit(curves, thresholds=None):
    """The best curve of each kind, best first (`fits`), and whether the
    measure is good enough to be used (`ok`)."""
    cfg = dict(DEFAULTS, **(thresholds or {}))
    f = Fitter(curves)
    span, out = f.span, []

    starts = [(d * span, *b) for d in (1.0, 1.4) for b in ((0.25, 0.1, 0.25, 1), (0.42, 0, 0.58, 1), (0.42, 0, 1, 1), (0, 0, 0.2, 1), (0.1, 0.7, 0.8, 0.4))]
    # A flat start or end can be drawn by a longer curve that begins sooner:
    # prefer the usual control points, y1 = 0 and y2 = 1, when nothing else tells
    q, err, quality, begin = f.run(lambda q, t: bezier(*q[1:], t / q[0]), starts,
                                   (0.4 * span, 0, -0.5, 0, 0), (4 * span, 1, 1.5, 1, 1.5),
                                   prior=lambda q: 0.01 * np.array([q[2], q[4] - 1]))
    out.append({"kind": "bezier", "duration_ms": round(float(q[0]), 1), "points": [round(float(v), 3) for v in q[1:]],
                "text": "%d bezier(%s)" % (round(q[0]), ", ".join("%g" % round(float(v), 2) for v in q[1:])),
                "begin_ms": [round(v, 1) for v in begin], "quality": dict(quality, duration_error_ms=float(err[0]))})

    # A spring by its undamped period (SwiftUI's duration) and its ratio
    q, err, quality, begin = f.run(lambda q, t: spring(2 * math.pi / q[0], q[1], t / 1000), [(d * span / 1000, r) for d in (0.6, 1.0, 1.6) for r in (0.7, 1.0, 1.3)],
                                   (0.02, 0.2), (max(0.1, 6 * span / 1000), 3.0))
    omega, ratio = 2 * math.pi / float(q[0]), float(q[1])
    out.append({"kind": "spring", "duration_ms": round(settle_ms(omega, ratio), 1), "period_s": round(float(q[0]), 4), "ratio": round(ratio, 3),
                "stiffness": round(omega * omega, 1), "text": "spring(%d, %g)" % (round(omega * omega), round(ratio, 2)),
                "begin_ms": [round(v, 1) for v in begin], "quality": dict(quality, duration_error_ms=float(err[0]) * 1000)})

    named = []
    for name, ease in EASINGS.items():
        q, err, quality, begin = f.run(lambda q, t, ease=ease: ease(np.clip(t / q[0], 0, 1)), [(span,), (1.4 * span,)], (0.4 * span,), (4 * span,))
        named.append({"kind": "easing", "name": name, "duration_ms": round(float(q[0]), 1), "text": "%d %s" % (round(q[0]), name),
                      "begin_ms": [round(v, 1) for v in begin], "quality": dict(quality, duration_error_ms=float(err[0]))})
    out.append(min(named, key=lambda c: c["quality"]["rms"]))
    for c in out:
        c["quality"] = {k: round(v, 5) for k, v in c["quality"].items()}
    out.sort(key=lambda c: c["quality"]["rms"])
    samples = min(moving(p) for p in f.p)
    why = []
    if samples < cfg["min_moving_samples"]:
        why.append("only %d moving images (%d needed): the length is known, not the shape" % (samples, cfg["min_moving_samples"]))
    if out[0]["quality"]["rms"] > cfg["max_rms_error"]:
        why.append("rms %.3f above %.3f" % (out[0]["quality"]["rms"], cfg["max_rms_error"]))
    return {"schema": SCHEMA, "frame_ms": round(f.frame, 3), "moving_samples": samples, "ok": not why, "why": why, "fits": out}


# --------------------------------------------------------------- reading --

def read_video(path, start=None, end=None, roi=None, width=None, colour=False):
    """The images of a range (n, h, w[, 3]) as uint8 and their times in ms."""
    size = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height", "-of", "csv=p=0", path],
                          capture_output=True, text=True, check=True).stdout.strip().split(",")
    x, y, w, h = roi or (0, 0, int(size[0]), int(size[1]))
    filters = ["crop=%d:%d:%d:%d:exact=1" % (w, h, x, y)]
    if width and width < w:
        w, h = width, max(2, int(round(h * width / w)))
        filters.append("scale=%d:%d:flags=area" % (w, h))
    filters += ["format=rgb24" if colour else "format=gray", "showinfo"]
    cmd = ["ffmpeg", "-hide_banner", "-nostats", "-v", "info"]
    if start is not None:
        cmd += ["-ss", "%.4f" % start]
    if end is not None:
        cmd += ["-t", "%.4f" % (end - (start or 0))]
    cmd += ["-i", path, "-an", "-vf", ",".join(filters), "-fps_mode", "passthrough", "-f", "rawvideo", "-"]
    run = subprocess.run(cmd, capture_output=True)
    if run.returncode:
        raise SystemExit(run.stderr.decode(errors="replace")[-600:])
    times = [float(m) * 1000 for m in re.findall(rb"Parsed_showinfo.*? pts_time:\s*([-0-9.]+)", run.stderr)]
    shape = (h, w, 3) if colour else (h, w)
    n = min(len(times), len(run.stdout) // int(np.prod(shape)))
    images = np.frombuffer(run.stdout, dtype=np.uint8, count=n * int(np.prod(shape))).reshape((n,) + shape)
    return images, np.array(times[:n])


def find_moves(images, times, quiet=0.15, gap=3):
    """The ranges where the picture changes: [(first, last image, mean change)]."""
    small = images.astype(np.int16)
    change = np.array([np.abs(b - a).mean() for a, b in zip(small, small[1:])])
    out, begin, still = [], None, 0
    for i, c in enumerate(change):
        if c > quiet:
            begin, still = (i if begin is None else begin), 0
        elif begin is not None:
            still += 1
            if still >= gap:
                out.append((begin, i - still + 1, float(change[begin:i - still + 1].sum())))
                begin, still = None, 0
    if begin is not None:
        out.append((begin, len(change), float(change[begin:].sum())))
    return out


# --------------------------------------------------------------- tracking --

MAX_UNLIKE = 0.6  # above, an image has not been found in the anchor


def track_mix(images):
    first, last = images[0].astype(np.float32), images[-1].astype(np.float32)
    way = last - first
    norm = float((way * way).sum())
    if norm == 0:
        raise SystemExit("the first and the last image are the same: nothing moves here")
    return np.array([float(((im.astype(np.float32) - first) * way).sum()) / norm for im in images])


def shift_of(image, anchor, reach):
    """How far `image`'s rows (axis 0) are from `anchor`'s, to a part of a pixel,
    and how unlike they are there (0 the same, 1 unrelated)."""
    best, scores, unlike = None, {}, {}
    n = len(anchor)
    for d in range(-reach, reach + 1):
        a = anchor[max(0, -d):n - max(0, d)]
        b = image[max(0, d):n - max(0, -d)]
        # By the texture that is there: a blank overlap matches nothing
        texture = float(np.abs(a).mean() + np.abs(b).mean())
        scores[d] = float(np.abs(a - b).mean())
        unlike[d] = scores[d] / texture if texture > 0.2 else 1.0
        if best is None or unlike[d] < unlike[best]:
            best = d
    # The bottom of the parabola through the best offset and its neighbours
    left, mid, right = scores.get(best - 1), scores[best], scores.get(best + 1)
    if left is None or right is None or left + right - 2 * mid <= 0:
        return float(best), unlike[best]
    return best + min(0.5, max(-0.5, 0.5 * (left - right) / (left + right - 2 * mid))), unlike[best]


def track_shift(images, axis, anchor, travel=None):
    """Progress, slide in pixels, and which images could be placed at all. With
    `travel`, the length of the slide is known (a page crosses the screen) and
    the images where nothing of the content shows yet are left out."""
    data = images.astype(np.float32)
    if axis == "x":
        data = data.transpose(0, 2, 1)
    # A moving picture has a texture; its derivative along the axis ignores a
    # fade that goes with the slide
    data = np.diff(data, axis=1)
    where = data[-1] if anchor == "last" else data[0]
    reach = int(data.shape[1] * (0.9 if travel else 0.8))
    found = [shift_of(im, where, reach) for im in data]
    moved, unlike = np.array([f[0] for f in found]), np.array([f[1] for f in found])
    if travel:
        placed = unlike < MAX_UNLIKE
        progress = 1 - np.abs(moved) / travel if anchor == "last" else np.abs(moved) / travel
        return progress, float(travel), placed
    total = moved[-1] - moved[0]
    if abs(total) < 2:
        raise SystemExit("the content slides by less than 2 px here")
    return (moved - moved[0]) / total, float(total), np.ones(len(moved), dtype=bool)


def track_size(images):
    """Side of the area that differs from the background (the corner's colour)."""
    data = images.astype(np.float32)
    back = float(np.median(data[:, :4, :4]))
    far = np.abs(data - back)
    full = float(np.percentile(far, 99.5))
    side = np.array([math.sqrt(float(np.clip(im / full, 0, 1).sum())) for im in far])
    if abs(side[-1] - side[0]) < 1:
        raise SystemExit("the area does not change here")
    return (side - side[0]) / (side[-1] - side[0]), float(side[-1] - side[0])


def measure(path, start, end, roi, track, anchor, known=None):
    images, times = read_video(path, start, end, roi, colour=track == "mix")
    if len(images) < 4:
        raise SystemExit("fewer than 4 images in this range")
    travel = None
    if track == "mix":
        progress = track_mix(images)
    elif track == "size":
        progress, travel = track_size(images)
    else:
        progress, travel, placed = track_shift(images, track, anchor, known)
        times, progress = times[placed], progress[placed]
    return {"schema": SCHEMA, "track": track, "travel_px": travel,
            "source": {"file": os.path.basename(path), "start_s": start, "end_s": end, "roi": roi},
            "samples": [[round(float(t), 3), round(float(p), 5)] for t, p in zip(times, progress)]}


# -------------------------------------------------------------- commands --

def load_curve(path):
    with open(path, encoding="utf-8") as f:
        c = json.load(f)
    if not isinstance(c.get("schema"), int) or c["schema"] > SCHEMA or not c.get("samples"):
        raise SystemExit("%s: not a curve this version reads" % path)
    return c


def curve_thresholds():
    with open(os.path.join(HERE, "thresholds.json"), encoding="utf-8") as f:
        return json.load(f).get("curves", {})


def print_fit(result):
    for c in result["fits"]:
        q = c["quality"]
        print("%-8s %-44s %7.1f ms +-%-5.1f rms %.4f max %.4f" % (c["kind"], c["text"], c["duration_ms"], q["duration_error_ms"], q["rms"], q["max"]))
    print("%d moving images, one every %.1f ms: %s" % (result["moving_samples"], result["frame_ms"], "ok" if result["ok"] else "not kept, " + "; ".join(result["why"])))


def sampled(curve, begin, step, count, noise=0.0, seed=1):
    rng = np.random.default_rng(seed)
    t = np.arange(count) * step
    return {"schema": 1, "samples": [[float(a), float(b)] for a, b in zip(t, curve(t - begin) + rng.normal(0, noise, count))]}


def selftest():
    cfg = curve_thresholds()
    # The published curves a recording at 60 and 30 images a second must give back
    for points, ms in (((0.42, 0, 0.58, 1), 350), ((0, 0, 0, 1), 250), ((0.1, 0.75, 0.85, 0.35), 1000)):
        for step in (1000 / 60, 1000 / 30):
            c = sampled(lambda t: bezier(*points, t / ms), 71.3, step, int((ms + 300) / step), 0.003)
            r = fit([c], cfg)
            b = next(x for x in r["fits"] if x["kind"] == "bezier")
            grid = np.linspace(0, ms, 200)
            gap = bezier(*b["points"], (grid + 71.3 - b["begin_ms"][0]) / b["duration_ms"]) - bezier(*points, grid / ms)
            assert r["ok"] and float(np.sqrt(np.mean(gap ** 2))) <= 0.02, (points, step, r)
    for period, ratio in ((0.5, 1.0), (0.5, 0.85), (0.35, 0.7)):
        c = sampled(lambda t: spring(2 * math.pi / period, ratio, t / 1000), 40, 1000 / 60, 70, 0.003)
        r = fit([c], cfg)
        s = next(x for x in r["fits"] if x["kind"] == "spring")
        assert r["ok"] and abs(s["period_s"] - period) < 0.02 and abs(s["ratio"] - ratio) < 0.05, (period, ratio, r)
        assert r["fits"][0]["kind"] == "spring" or ratio == 1.0, r
    c = sampled(lambda t: EASINGS["cubic-out"](np.clip(t / 200, 0, 1)), 25, 1000 / 60, 24)
    r = fit([c], cfg)
    named = next(x for x in r["fits"] if x["kind"] == "easing")
    assert named["name"] == "cubic-out" and abs(named["duration_ms"] - 200) < 2, r
    # Two sightings of one movement share the shape, each with its own beginning
    two = [sampled(lambda t: bezier(0, 0, 0, 1, t / 250), b, 1000 / 30, 14, 0.003, b) for b in (20, 37)]
    assert abs(next(x for x in fit(two, cfg)["fits"] if x["kind"] == "bezier")["duration_ms"] - 250) < 40, fit(two, cfg)
    # Too few moving images, or noise, is refused
    assert not fit([sampled(lambda t: np.clip(t / 40, 0, 1), 25, 1000 / 60, 12)], cfg)["ok"]
    assert not fit([sampled(lambda t: np.clip(t / 400, 0, 1), 25, 1000 / 60, 40, 0.1)], cfg)["ok"]

    # Tracking, on drawn images: a slide, a slide seen from its end, a fade, a growing square
    rng = np.random.default_rng(3)
    texture = np.kron(rng.random((60, 12)), np.ones((4, 4))) * 200 + 20
    where = EASINGS["cubic-out"](np.linspace(0, 1, 12)) * 60
    rows = np.arange(texture.shape[0])
    slide = np.stack([np.stack([np.interp(rows - d, rows, col) for col in texture.T], axis=1) for d in where]).clip(0, 255).astype(np.uint8)
    for images, axis in ((slide, "y"), (slide.transpose(0, 2, 1), "x")):
        for anchor in ("first", "last"):
            got, total, _ = track_shift(images, axis, anchor)
            assert abs(total - 60) < 0.5 and np.abs(got - where / 60).max() < 0.01, (axis, anchor, got)
    # A page that comes in from outside, seen from its end: its length is given
    page = np.full((12, 240, 48), 128, dtype=np.uint8)
    for i, d in enumerate(np.round((1 - EASINGS["cubic-out"](np.linspace(0, 1, 12))) * 240).astype(int)):
        page[i, d:] = texture[:240 - d].astype(np.uint8)
    got, _, placed = track_shift(page, "y", "last", 240)
    assert placed.sum() >= 9 and np.abs(got - EASINGS["cubic-out"](np.linspace(0, 1, 12)))[placed].max() < 0.01, (got, placed)
    a, b = texture[None], 255 - texture[None]
    p = np.linspace(0, 1, 9)
    fade = np.concatenate([a + (b - a) * v for v in p]).astype(np.uint8)
    assert np.abs(track_mix(fade) - p).max() < 0.01
    squares = np.full((9, 90, 90), 250, dtype=np.uint8)
    for i in range(9):
        squares[i, 20:20 + 20 + 5 * i, 20:20 + 20 + 5 * i] = 10
    assert np.abs(track_size(squares)[0] - p).max() < 0.01
    still = np.full((30, 20, 20), 40, dtype=np.uint8)
    still[10:16] += (np.arange(6) * 10).astype(np.uint8)[:, None, None]
    still[16:] += 50
    assert [m[:2] for m in find_moves(still, None)] == [(10, 15)], find_moves(still, None)
    print("curvefit selftest: ok")


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("selftest")
    f = sub.add_parser("find"); f.add_argument("video"); f.add_argument("--start", type=float); f.add_argument("--end", type=float)
    f.add_argument("--quiet", type=float, default=0.15, help="mean change of a still picture (0..255)")
    m = sub.add_parser("measure"); m.add_argument("video"); m.add_argument("--start", type=float, required=True); m.add_argument("--end", type=float, required=True)
    m.add_argument("--roi", help="x,y,w,h in the recording's pixels"); m.add_argument("--track", choices=("mix", "x", "y", "size"), default="mix")
    m.add_argument("--anchor", choices=("first", "last"), default="first")
    m.add_argument("--travel", type=float, help="the length of the slide in pixels, when it is known (x, y)"); m.add_argument("-o", "--output")
    k = sub.add_parser("fit"); k.add_argument("curves", nargs="+"); k.add_argument("--json", action="store_true")
    args = ap.parse_args(argv)
    if np is None:
        print("curvefit needs numpy")
        return 77
    if args.cmd == "selftest":
        selftest()
    elif args.cmd == "find":
        images, times = read_video(args.video, args.start, args.end, width=320)
        for a, b, amount in find_moves(images, times, args.quiet):
            moved = np.abs(images[b].astype(np.int16) - images[a]) > 12
            ys, xs = np.nonzero(moved)
            area = "%d,%d,%d,%d of %dx%d" % (xs.min(), ys.min(), xs.max() - xs.min() + 1, ys.max() - ys.min() + 1, images.shape[2], images.shape[1]) if len(xs) else "back to the same picture"
            print("%9.3f s  %5.0f ms  %3d images  change %7.1f  %s" % ((args.start or 0) + times[a] / 1000, times[b] - times[a], b - a, amount, area))
    elif args.cmd == "measure":
        roi = [int(v) for v in args.roi.split(",")] if args.roi else None
        curve = measure(args.video, args.start, args.end, roi, args.track, args.anchor, args.travel)
        if args.output:
            with open(args.output, "w", encoding="utf-8") as out:
                json.dump(curve, out)
                out.write("\n")
        print(" ".join("%.0f:%.3f" % tuple(s) for s in curve["samples"]))
        print_fit(fit([curve], curve_thresholds()))
    else:
        result = fit([load_curve(c) for c in args.curves], curve_thresholds())
        if args.json:
            print(json.dumps(result, indent=1))
        else:
            print_fit(result)
        return 0 if result["ok"] else 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
