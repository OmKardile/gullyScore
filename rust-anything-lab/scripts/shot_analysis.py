#!/usr/bin/env python3
"""Analyze GullyScore 'Night Stadium' screenshots against the design spec.

Checks each capture for: dark navy base, neon accent presence (green/amber/
red/lime/cyan), big-brightness regions (score digits / tiles), and structural
expectations per screen. Prints a verdict per screen.
"""
from PIL import Image
import os

def near(c, target, tol=28):
    return all(abs(a - b) <= tol for a, b in zip(c[:3], target))

PAL = {
    "BG":     (10, 14, 24),
    "PANEL":  (19, 25, 40),
    "PANEL2": (26, 34, 55),
    "TEXT":   (234, 240, 250),
    "GREEN":  (47, 209, 135),
    "LIME":   (186, 232, 42),
    "CYAN":   (58, 191, 240),
    "AMBER":  (255, 177, 41),
    "RED":    (255, 92, 92),
}

def analyze(path):
    im = Image.open(path).convert("RGB")
    w, h = im.size
    px = im.load()
    counts = {k: 0 for k in PAL}
    bright = 0
    dark = 0
    total = w * h
    for y in range(0, h, 2):
        for x in range(0, w, 2):
            c = px[x, y]
            if c[0] > 150 and c[1] > 150 and c[2] > 150:
                bright += 1
            if c[0] < 26 and c[1] < 26 and c[2] < 36:
                dark += 1
            for k, t in PAL.items():
                if near(c, t):
                    counts[k] += 1
    sampled = (w // 2) * (h // 2)
    return {
        "size": (w, h),
        "bright%": round(100 * bright / sampled, 2),
        "dark_bg%": round(100 * dark / sampled, 2),
        **{f"{k}%": round(100 * v / sampled, 2) for k, v in counts.items()},
    }

def region_avg(path, box):
    im = Image.open(path).convert("RGB")
    r = im.crop(box)
    px = list(r.getdata())
    n = len(px)
    return tuple(round(sum(p[i] for p in px) / n) for i in range(3))

screens = {n: f"/tmp/gs-shots/{n}.png" for n in ["01-setup", "02-live", "03-wicket", "04-scorecard", "05-result"]}

for name, path in screens.items():
    if not os.path.exists(path):
        print(f"{name}: MISSING")
        continue
    a = analyze(path)
    print(f"== {name} {a['size']} ==")
    print(f"   dark_bg {a['dark_bg%']}%  bright(text) {a['bright%']}%  "
          f"panel {a['PANEL%']}%+{a['PANEL2%']}%")
    print(f"   accents: green {a['GREEN%']}%  lime {a['LIME%']}%  cyan {a['CYAN%']}%  "
          f"amber {a['AMBER%']}%  red {a['RED%']}%")
    # structural probes (regions in a 412x940 phone layout)
    if name == "01-setup":
        print("   hero top:", region_avg(path, (10, 10, 400, 30)))
        print("   mid:", region_avg(path, (100, 400, 300, 420)))
    if name == "02-live":
        print("   scoreboard area:", region_avg(path, (10, 60, 400, 90)))
        print("   runpad lower:", region_avg(path, (10, 760, 400, 890)))
    if name == "03-wicket":
        print("   dialog center:", region_avg(path, (60, 400, 350, 500)))
    if name == "05-result":
        print("   banner top:", region_avg(path, (10, 20, 400, 120)))
