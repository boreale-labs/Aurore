#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""refcompare: compares Aurore's reference scenes (aurore-scenes) with the
references of the pixel bench (docs/reference-bench.md).

Run it with `python3 -I tools/refcompare/refcompare.py <command>`; it needs
numpy and Pillow, and runs where the references are (the maintainer's machine
or a private runner), never in the public CI: the references hold the
interface of systems and live in a private repository. Its own self-test
(`selftest`) needs neither.

Commands
  selftest                      the arithmetic (colour distance, SSIM, curves)
  validate MANIFEST             the manifest of references (schema 1)
  report   MANIFEST             the quality grade of each reference, as Markdown
  compare  MANIFEST SHOTS       each reference's pairs against the scenes drawn
                                by `aurore-scenes -o SHOTS`
  same     FOLDER_A FOLDER_B     two draws of the scenes are byte for byte the same
  curve    TRACE_OR_FRAMES REF  an animation: the progress curve of a film
                                against a reference curve (JSON, below)

A manifest (`schema` 1) lists references. Each has an `id`, a `platform`
(an Aurore profile id), the Aurore `scene` it stands for, the `theme`,
the `scale` (1 or 2), a `file` relative to the manifest, a `source` (`kind`:
`capture`, `kit`, `web`), how it was `capture`d (`dpr`, `lossy`, `crop`) and
`pairs`: the regions to compare, each a rectangle in the reference (pixels,
after dividing by its `dpr`) and the rectangle of the scene's view with that
`view` id (or an explicit `shot_rect`, in logical pixels), at a `level` (T0 to
T4, thresholds.json). A reference nobody can compare is still listed, so the
report says what is missing.

A reference curve is `{"schema":1,"duration_ms":N,"progress":[0,...,1]}`:
progress samples from 0 to 1, evenly spaced over the duration.
"""

import argparse
import glob
import hashlib
import json
import math
import os
import sys

try:
    import numpy as np
    from PIL import Image
except ImportError:  # selftest of the pure parts still has numpy
    np = None
    Image = None

HERE = os.path.dirname(os.path.abspath(__file__))
SCHEMA = 1
LEVELS = ("T0", "T1", "T2", "T3", "T4")
GRADE_ORDER = "ABCD"


# ---------------------------------------------------------------- colour --

def srgb_to_lab(rgb):
    """rgb: float array (...,3) in 0..255 -> CIE Lab (D65)."""
    c = rgb / 255.0
    lin = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    m = np.array([[0.4124564, 0.3575761, 0.1804375],
                  [0.2126729, 0.7151522, 0.0721750],
                  [0.0193339, 0.1191920, 0.9503041]])
    xyz = lin @ m.T
    xyz = xyz / np.array([0.95047, 1.0, 1.08883])
    f = np.where(xyz > 216 / 24389, np.cbrt(xyz), (24389 / 27 * xyz + 16) / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], axis=-1)


def delta_e2000(lab1, lab2):
    """CIEDE2000 between two Lab arrays of the same shape (...,3)."""
    l1, a1, b1 = lab1[..., 0], lab1[..., 1], lab1[..., 2]
    l2, a2, b2 = lab2[..., 0], lab2[..., 1], lab2[..., 2]
    c1, c2 = np.hypot(a1, b1), np.hypot(a2, b2)
    cm = (c1 + c2) / 2
    g = 0.5 * (1 - np.sqrt(cm ** 7 / (cm ** 7 + 25 ** 7)))
    a1p, a2p = (1 + g) * a1, (1 + g) * a2
    c1p, c2p = np.hypot(a1p, b1), np.hypot(a2p, b2)
    h1p = np.degrees(np.arctan2(b1, a1p)) % 360
    h2p = np.degrees(np.arctan2(b2, a2p)) % 360
    dl, dc = l2 - l1, c2p - c1p
    dh = h2p - h1p
    dh = np.where(dh > 180, dh - 360, dh)
    dh = np.where(dh < -180, dh + 360, dh)
    dh = np.where((c1p * c2p) == 0, 0, dh)
    dH = 2 * np.sqrt(c1p * c2p) * np.sin(np.radians(dh / 2))
    lpm, cpm = (l1 + l2) / 2, (c1p + c2p) / 2
    hsum = h1p + h2p
    hpm = np.where(np.abs(h1p - h2p) > 180, (hsum + 360) / 2, hsum / 2)
    hpm = np.where((c1p * c2p) == 0, hsum, hpm)
    t = (1 - 0.17 * np.cos(np.radians(hpm - 30)) + 0.24 * np.cos(np.radians(2 * hpm))
         + 0.32 * np.cos(np.radians(3 * hpm + 6)) - 0.20 * np.cos(np.radians(4 * hpm - 63)))
    sl = 1 + 0.015 * (lpm - 50) ** 2 / np.sqrt(20 + (lpm - 50) ** 2)
    sc, sh = 1 + 0.045 * cpm, 1 + 0.015 * cpm * t
    dtheta = 30 * np.exp(-(((hpm - 275) / 25) ** 2))
    rc = 2 * np.sqrt(cpm ** 7 / (cpm ** 7 + 25 ** 7))
    rt = -np.sin(np.radians(2 * dtheta)) * rc
    return np.sqrt((dl / sl) ** 2 + (dc / sc) ** 2 + (dH / sh) ** 2 + rt * (dc / sc) * (dH / sh))


# ------------------------------------------------------------- structure --

def _box(a, r):
    """Mean over a (2r+1) square window, edges clamped (summed-area table)."""
    pad = np.pad(a, r, mode="edge")
    s = np.cumsum(np.cumsum(pad, axis=0), axis=1)
    s = np.pad(s, ((1, 0), (1, 0)))
    n = 2 * r + 1
    return (s[n:, n:] - s[:-n, n:] - s[n:, :-n] + s[:-n, :-n]) / (n * n)


def ssim(a, b, r=3):
    """Mean SSIM of two grayscale float arrays (0..255), uniform window."""
    c1, c2 = (0.01 * 255) ** 2, (0.03 * 255) ** 2
    ma, mb = _box(a, r), _box(b, r)
    va, vb = _box(a * a, r) - ma * ma, _box(b * b, r) - mb * mb
    cov = _box(a * b, r) - ma * mb
    s = ((2 * ma * mb + c1) * (2 * cov + c2)) / ((ma * ma + mb * mb + c1) * (va + vb + c2))
    return float(s.mean())


def gray(rgb):
    return rgb @ np.array([0.2126, 0.7152, 0.0722])


def edges(g, thr=24.0):
    gy, gx = np.gradient(g)
    return np.hypot(gx, gy) > thr


def edge_distance(ea, eb, limit=4):
    """Largest distance (px, Chebyshev, up to `limit`) from an edge pixel of
    `ea` to the nearest edge pixel of `eb`: the 95th percentile, so one stray
    pixel does not decide."""
    if not ea.any():
        return 0.0 if not eb.any() else float(limit)
    near = np.full(ea.shape, limit + 1, dtype=np.int32)
    cur = eb.copy()
    for d in range(limit + 1):
        near = np.where(cur & (near > d), d, near)
        grown = cur.copy()
        grown[1:, :] |= cur[:-1, :]
        grown[:-1, :] |= cur[1:, :]
        grown[:, 1:] |= cur[:, :-1]
        grown[:, :-1] |= cur[:, 1:]
        cur = grown
    return float(np.percentile(near[ea], 95))


# ---------------------------------------------------------------- curves --

def progress_from_frames(frames):
    """Progress 0..1 of a film: how far each image is from the first, relative
    to the last, as the mean absolute difference (the curve of the whole
    picture, enough to time a transition)."""
    first, last = frames[0].astype(np.float32), frames[-1].astype(np.float32)
    total = np.abs(last - first).mean()
    if total < 1e-6:
        return [1.0] * len(frames)
    return [float(min(1.0, np.abs(f.astype(np.float32) - first).mean() / total)) for f in frames]


def duration_ms(progress, step_ms, eps=0.02):
    """Time from the first change to the last one (progress between eps and 1 - eps)."""
    moving = [i for i, p in enumerate(progress) if eps < p < 1 - eps]
    if not moving:
        return 0.0
    return (moving[-1] - moving[0] + 1) * step_ms


def resample(values, n):
    if n == len(values):
        return list(values)
    out = []
    for i in range(n):
        x = i * (len(values) - 1) / max(1, n - 1)
        lo = int(math.floor(x))
        hi = min(lo + 1, len(values) - 1)
        out.append(values[lo] + (values[hi] - values[lo]) * (x - lo))
    return out


def compare_curves(progress, step_ms, ref, thresholds):
    """Duration to one frame and RMS error of the curve (0..1) against `ref`."""
    cfg = thresholds["curves"]
    dur = duration_ms(progress, step_ms)
    # The reference's duration measured as the film's is: the time between the
    # first and the last visible change (a curve's flat ends do not count)
    ref_step = float(ref["duration_ms"]) / max(1, len(ref["progress"]) - 1)
    ref_dur = duration_ms(ref["progress"], ref_step)
    if ref_dur == 0.0:
        ref_dur = float(ref["duration_ms"])
    total = float(ref["duration_ms"])
    n = max(2, int(round(total / step_ms)) + 1)
    mine = resample(progress[:n] + [progress[-1]] * max(0, n - len(progress)), n)
    want = resample(ref["progress"], n)
    rms = math.sqrt(sum((a - b) ** 2 for a, b in zip(mine, want)) / n)
    frames_off = abs(dur - ref_dur) / step_ms
    return {"duration_ms": dur, "reference_ms": ref_dur, "frames_off": frames_off, "rms": rms,
            "ok": frames_off <= cfg["max_duration_frames"] and rms <= cfg["max_rms_error"]}


# ------------------------------------------------------------- manifests --

def load_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def load_thresholds(path=None):
    return load_json(path or os.path.join(HERE, "thresholds.json"))


def grade_of(entry):
    """The quality grade of a reference, from what its record says (the report
    explains each loss)."""
    notes = []
    src = entry.get("source", {})
    cap = entry.get("capture") or {}
    grade = "A"
    kind = src.get("kind")
    if kind == "kit":
        grade = "B"
        notes.append("design kit: measures read in a file, not pixels of the system")
    elif kind == "web":
        grade = "C"
        notes.append("found on the web: an official app, but not captured by us")
    elif kind != "capture":
        grade, _ = "D", notes.append("source kind unknown")
    if cap.get("lossy"):
        grade = max(grade, "C")
        notes.append("lossy format (JPEG or resampled by a site)")
    if not cap.get("dpr"):
        grade = max(grade, "C")
        notes.append("scale (dpr) not known")
    if not entry.get("os_version"):
        grade = max(grade, "B")
        notes.append("system version not recorded")
    if not src.get("url") and kind == "web":
        grade = "D"
        notes.append("no address for the source")
    if not entry.get("pairs"):
        grade = "D"
        notes.append("no region to compare yet: indicative only")
    return grade, notes


def validate_manifest(path):
    errors = []
    data = load_json(path)
    if data.get("schema") != SCHEMA:
        if isinstance(data.get("schema"), int) and data["schema"] > SCHEMA:
            return ["schema %s is newer than this reader (%s): treated as absent" % (data["schema"], SCHEMA)]
        errors.append("schema must be %d" % SCHEMA)
    seen = set()
    base = os.path.dirname(os.path.abspath(path))
    for e in data.get("references", []):
        rid = e.get("id")
        if not rid:
            errors.append("a reference has no id")
            continue
        if rid in seen:
            errors.append("%s: duplicate id" % rid)
        seen.add(rid)
        for key in ("platform", "scene", "theme", "scale", "file", "source"):
            if key not in e:
                errors.append("%s: missing %s" % (rid, key))
        f = e.get("file")
        if f:
            full = os.path.join(base, f)
            if not os.path.isfile(full):
                errors.append("%s: file %s not found" % (rid, f))
            elif e.get("sha256"):
                h = hashlib.sha256(open(full, "rb").read()).hexdigest()
                if h != e["sha256"]:
                    errors.append("%s: sha256 differs from the file" % rid)
        for p in e.get("pairs", []):
            if p.get("level") not in LEVELS:
                errors.append("%s: pair %s: unknown level" % (rid, p.get("name")))
    return errors


def report(path):
    data = load_json(path)
    rows, counts = [], {g: 0 for g in GRADE_ORDER}
    for e in data.get("references", []):
        g, notes = grade_of(e)
        counts[g] += 1
        rows.append((e["id"], e.get("platform", "?"), e.get("scene", "?"), g, "; ".join(notes) or "-"))
    out = ["# Reference quality report", "",
           "References: %d (%s)" % (len(rows), ", ".join("%s: %d" % (g, counts[g]) for g in GRADE_ORDER)), "",
           "| id | platform | scene | grade | why not better |", "|---|---|---|---|---|"]
    out += ["| %s | %s | %s | %s | %s |" % r for r in sorted(rows, key=lambda r: (r[3], r[1], r[0]))]
    return "\n".join(out) + "\n"


# ------------------------------------------------------------ comparing --

BACKGROUNDS = {"light": (255, 255, 255), "dark": (36, 36, 36)}


def load_rgb(path, theme="light"):
    """The picture as RGB floats; a transparent figure (a guide's cut-out
    control) is laid on the theme's plain background first."""
    img = Image.open(path).convert("RGBA")
    back = Image.new("RGBA", img.size, BACKGROUNDS.get(theme, (255, 255, 255)) + (255,))
    return np.asarray(Image.alpha_composite(back, img).convert("RGB"), dtype=np.float32)


def crop(arr, rect):
    x, y, w, h = [int(round(v)) for v in rect]
    return arr[max(0, y):y + h, max(0, x):x + w]


def resize(arr, w, h):
    img = Image.fromarray(arr.clip(0, 255).astype(np.uint8))
    return np.asarray(img.resize((w, h), Image.LANCZOS), dtype=np.float32)


def margin_for(grade, thresholds):
    return thresholds["grades"][grade]["margin"]


def compare_pair(ref_img, shot_img, shot_view, pair, dpr, scale, grade, thresholds):
    level = pair["level"]
    result = {"pair": pair.get("name", pair.get("view", "?")), "level": level, "grade": grade}
    if level == "T4":
        result.update(ok=True, detail="masked")
        return result
    margin = margin_for(grade, thresholds)
    # Pixels: the reference by its dpr, the scene at its own scale
    rr = [v * (scale / dpr) for v in pair["ref_rect"]]
    sr = pair.get("shot_rect")
    sr = [v * scale for v in sr] if sr else [shot_view[k] * scale for k in ("x", "y", "w", "h")]
    ra, sa = crop(ref_img, rr), crop(shot_img, sr)
    if ra.size == 0 or sa.size == 0:
        result.update(ok=False, detail="empty region")
        return result
    if ra.shape != sa.shape:
        if level in ("T0", "T3"):
            result.update(measure=[ra.shape[1], ra.shape[0], sa.shape[1], sa.shape[0]])
        ra = resize(ra, sa.shape[1], sa.shape[0])
    t = thresholds["levels"][level]
    ok = True
    if level == "T0":
        dw = abs(shot_view["w"] - pair["ref_rect"][2] / dpr)
        dh = abs(shot_view["h"] - pair["ref_rect"][3] / dpr)
        limit = t["max_px"] + (0 if margin is None else (margin - 1) * 1.0)
        result.update(measure={"dw": dw, "dh": dh}, limit=limit)
        ok = max(dw, dh) <= limit
    elif level == "T1":
        de = delta_e2000(srgb_to_lab(ra), srgb_to_lab(sa))
        mean = float(de.mean())
        limit = t["max_delta_e2000"] * (margin or 1)
        result.update(measure={"mean_de2000": mean}, limit=limit)
        ok = mean <= limit
    elif level == "T2":
        s = ssim(gray(ra), gray(sa))
        d = edge_distance(edges(gray(sa)), edges(gray(ra)))
        smin = 1 - (1 - t["min_ssim"]) * (margin or 1)
        dmax = t["max_edge_px"] * (margin or 1)
        result.update(measure={"ssim": s, "edge_px": d}, limit={"ssim": smin, "edge_px": dmax})
        ok = s >= smin and d <= dmax
    elif level == "T3":
        result.update(measure={"box": shot_view}, detail="text: the pixels are not compared")
    result["ok"] = bool(ok)
    return result


def compare(manifest_path, shots_dir):
    thresholds = load_thresholds()
    data = load_json(manifest_path)
    base = os.path.dirname(os.path.abspath(manifest_path))
    results, failed = [], 0
    for e in data.get("references", []):
        grade, _ = grade_of(e)
        scale = int(e.get("scale", 1))
        variant = "%s-%dx" % (e.get("theme", "dark"), scale)
        shot_png = os.path.join(shots_dir, e["platform"], variant, e["scene"] + ".png")
        shot_json = os.path.join(shots_dir, e["platform"], variant, e["scene"] + ".json")
        if not e.get("pairs"):
            results.append({"id": e["id"], "grade": grade, "status": "no pairs"})
            continue
        if not (os.path.isfile(shot_png) and os.path.isfile(shot_json)):
            results.append({"id": e["id"], "grade": grade, "status": "scene not drawn: " + shot_png})
            failed += 1
            continue
        ref_img, shot_img = load_rgb(os.path.join(base, e["file"]), e.get("theme")), load_rgb(shot_png)
        views = load_json(shot_json).get("views", {})
        # `dpr` may be absent or null (not known): the scene's own scale then
        dpr = float((e.get("capture") or {}).get("dpr") or scale)
        pair_results = []
        for p in e["pairs"]:
            view = views.get(p.get("view"), {})
            if not view and not p.get("shot_rect"):
                pair_results.append({"pair": p.get("name"), "ok": False, "detail": "view %s not in the scene" % p.get("view")})
                continue
            pair_results.append(compare_pair(ref_img, shot_img, view, p, dpr, scale, grade, thresholds))
        bad = [r for r in pair_results if not r["ok"]]
        status = "ok" if not bad else "differs"
        if bad and grade != "D":
            failed += 1
        results.append({"id": e["id"], "grade": grade, "status": status, "pairs": pair_results})
    return results, failed


def curve_command(source, ref_path, step_ms):
    thresholds = load_thresholds()
    if os.path.isdir(source):
        names = sorted(glob.glob(os.path.join(source, "*.png")))
        frames = [load_rgb(n) for n in names]
        trace = os.path.join(source, "trace.json")
        if os.path.isfile(trace):
            step_ms = float(load_json(trace).get("step_ms", step_ms))
    else:
        raise SystemExit("curve: give the film's folder (aurore-scenes --film)")
    progress = progress_from_frames(frames)
    ref = load_json(ref_path)
    result = compare_curves(progress, step_ms, ref, thresholds)
    result["progress"] = progress
    return result


def same_folders(a, b):
    """Every file of `a` is in `b` with the same bytes (the clock is driven by
    hand: two draws must not differ by one pixel). Returns the differences."""
    diffs, count = [], 0
    for root, _, files in os.walk(a):
        for name in files:
            pa = os.path.join(root, name)
            pb = os.path.join(b, os.path.relpath(pa, a))
            count += 1
            if not os.path.isfile(pb) or open(pa, "rb").read() != open(pb, "rb").read():
                diffs.append(os.path.relpath(pa, a))
    if count == 0:
        diffs.append("no file in %s" % a)
    return diffs


# -------------------------------------------------------------- selftest --

def selftest():
    # CIEDE2000 reference pairs (Sharma, Wu, Dalal 2005, table)
    pairs = [((50.0, 2.6772, -79.7751), (50.0, 0.0, -82.7485), 2.0425),
             ((50.0, 3.1571, -77.2803), (50.0, 0.0, -82.7485), 2.8615),
             ((50.0, 2.5, 0.0), (50.0, 0.0, -2.5), 4.3065),
             ((60.2574, -34.0099, 36.2677), (60.4626, -34.1751, 39.4387), 1.2644)]
    for a, b, want in pairs:
        got = float(delta_e2000(np.array(a), np.array(b)))
        assert abs(got - want) < 1e-3, (a, b, got, want)
    white = srgb_to_lab(np.array([255.0, 255.0, 255.0]))
    assert abs(white[0] - 100) < 0.05 and abs(white[1]) < 0.05
    assert float(delta_e2000(white, white)) == 0.0
    flat = np.full((20, 20), 128.0)
    assert abs(ssim(flat, flat) - 1.0) < 1e-9
    rng = np.random.default_rng(1)
    noise = rng.random((40, 40)) * 255
    assert ssim(noise, noise) > 0.999 and ssim(noise, 255 - noise) < 0.5
    sq = np.zeros((30, 30)); sq[10:20, 10:20] = 255
    shifted = np.roll(sq, 2, axis=1)
    assert edge_distance(edges(sq), edges(sq)) == 0.0
    assert edge_distance(edges(sq), edges(shifted)) >= 1.0
    # a smoothstep of 200 ms, filmed at 60 Hz, against itself and against a slower one
    step = 1000 / 60
    def smooth(ms):
        n = int(math.ceil(ms / step)) + 6
        out = []
        for i in range(n):
            x = min(1.0, max(0.0, (i * step) / ms)); out.append(x * x * (3 - 2 * x))
        return out
    th = load_thresholds()
    fast = smooth(200)
    ref = {"schema": 1, "duration_ms": 200, "progress": smooth(200)[: int(200 / step) + 1]}
    good = compare_curves(fast, step, ref, th)
    assert good["ok"] and good["frames_off"] <= 1, good
    slow = compare_curves(smooth(400), step, ref, th)
    assert not slow["ok"], slow
    assert grade_of({"source": {"kind": "capture"}, "capture": {"dpr": 1}, "os_version": "x", "pairs": [{}]})[0] == "A"
    assert grade_of({"source": {"kind": "web", "url": "u"}, "capture": {"lossy": True}, "pairs": [{}]})[0] == "C"
    # `capture.dpr: null` (scale not known) and a missing `capture`: compared at the scene's scale, no crash
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        shots = os.path.join(tmp, "shots", "windows", "light-1x")
        os.makedirs(shots)
        Image.new("RGB", (100, 60), (10, 120, 200)).save(os.path.join(shots, "s.png"))
        with open(os.path.join(shots, "s.json"), "w") as f:
            json.dump({"schema": 1, "views": {"v": {"x": 10, "y": 10, "w": 40, "h": 20}}}, f)
        Image.new("RGB", (100, 60), (10, 120, 200)).save(os.path.join(tmp, "r.png"))
        for capture in ({"dpr": None}, None):
            entry = {"id": "t", "platform": "windows", "scene": "s", "theme": "light", "scale": 1, "file": "r.png",
                     "source": {"kind": "web", "url": "u"}, "pairs": [{"name": "p", "view": "v", "ref_rect": [10, 10, 40, 20], "level": "T1"}]}
            if capture is not None:
                entry["capture"] = capture
            manifest = os.path.join(tmp, "manifest.json")
            with open(manifest, "w") as f:
                json.dump({"schema": 1, "references": [entry]}, f)
            results, failed = compare(manifest, os.path.join(tmp, "shots"))
            assert failed == 0 and results[0]["status"] == "ok", results
    print("refcompare selftest: ok")


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("selftest")
    for name in ("validate", "report"):
        sub.add_parser(name).add_argument("manifest")
    sm = sub.add_parser("same"); sm.add_argument("a"); sm.add_argument("b")
    c = sub.add_parser("compare"); c.add_argument("manifest"); c.add_argument("shots"); c.add_argument("--json", action="store_true")
    k = sub.add_parser("curve"); k.add_argument("film"); k.add_argument("reference"); k.add_argument("--step-ms", type=float, default=1000 / 60)
    args = ap.parse_args(argv)
    if args.cmd == "selftest":
        if np is None:
            print("selftest skipped: numpy is not installed")
            return 77  # ctest's skip code
        selftest()
        return 0
    if args.cmd == "validate":
        errors = validate_manifest(args.manifest)
        for e in errors:
            print("error:", e)
        print("manifest: %s" % ("ok" if not errors else "%d error(s)" % len(errors)))
        return 1 if errors else 0
    if args.cmd == "same":
        d = same_folders(args.a, args.b)
        for x in d:
            print("differs:", x)
        print("same: %s" % ("yes" if not d else "no"))
        return 1 if d else 0
    if args.cmd == "report":
        sys.stdout.write(report(args.manifest))
        return 0
    if np is None or Image is None:
        raise SystemExit("this command needs numpy and Pillow")
    if args.cmd == "compare":
        results, failed = compare(args.manifest, args.shots)
        if args.json:
            print(json.dumps(results, indent=2))
        else:
            for r in results:
                print("%-28s grade %s  %s" % (r["id"], r["grade"], r["status"]))
                for p in r.get("pairs", []):
                    print("    %-3s %-20s %s %s" % (p.get("level", ""), p.get("pair", ""), "ok" if p["ok"] else "DIFFERS", p.get("measure", p.get("detail", ""))))
        return 1 if failed else 0
    if args.cmd == "curve":
        r = curve_command(args.film, args.reference, args.step_ms)
        r.pop("progress")
        print(json.dumps(r, indent=2))
        return 0 if r["ok"] else 1
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
