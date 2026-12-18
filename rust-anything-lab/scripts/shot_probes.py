#!/usr/bin/env python3
"""Structural probes for GullyScore captures: text bbox spread (layout
collapse check), run-pad tile periodicity, zebra rows on the scorecard,
and the hero title extent (font rendering check)."""
from PIL import Image

def bright_bbox(path, box, thresh=140):
    im = Image.open(path).convert("L").crop(box)
    w, h = im.size
    px = im.load()
    xs, ys = [], []
    for y in range(h):
        for x in range(w):
            if px[x, y] > thresh:
                xs.append(x)
                ys.append(y)
    if not xs:
        return None
    return (min(xs), min(ys), max(xs), max(ys), len(xs))

def col_profile(path, box, thresh=60):
    """Per-column mean brightness — tiles show up as periodic humps."""
    im = Image.open(path).convert("L").crop(box)
    w, h = im.size
    px = im.load()
    prof = []
    for x in range(w):
        s = sum(px[x, y] for y in range(0, h, 2)) / max(1, len(range(0, h, 2)))
        prof.append(s)
    return prof

def row_profile(path, box, thresh=60):
    im = Image.open(path).convert("L").crop(box)
    w, h = im.size
    px = im.load()
    return [sum(px[x, y] for x in range(0, w, 2)) / max(1, len(range(0, w, 2)))
            for y in range(h)]

S = "/tmp/gs-shots"

# 1) layout spread: text bbox across full screen
for name in ["01-setup", "02-live", "03-wicket", "04-scorecard", "05-result"]:
    bb = bright_bbox(f"{S}/{name}.png", (0, 0, 412, 960))
    print(f"{name}: text bbox x[{bb[0]}..{bb[2]}] y[{bb[1]}..{bb[3]}] pixels={bb[4]}")

# 2) hero title extent on setup (font check: display face is condensed)
bb = bright_bbox(f"{S}/01-setup.png", (0, 15, 412, 60), 120)
print(f"setup hero title bbox: {bb}")

# 3) run pad tiles on live screen: columns of two rows
prof = col_profile(f"{S}/02-live.png", (10, 700, 402, 900), 40)
humps = sum(1 for i in range(1, len(prof) - 1) if prof[i] > 45 and prof[i - 1] <= 45)
print(f"live run-pad column humps (tile edges): {humps}")

# 4) scorecard zebra: alternating row brightness in table zone
rows = row_profile(f"{S}/04-scorecard.png", (14, 150, 398, 400), 45)
var = [1 if r > 20 else 0 for r in rows]
transitions = sum(1 for i in range(1, len(var)) if var[i] != var[i - 1])
print(f"scorecard zebra row transitions: {transitions}")

# 5) result banner: green presence in top area
im = Image.open(f"{S}/05-result.png").convert("RGB").crop((10, 15, 400, 130))
greens = sum(1 for p in im.getdata() if p[1] > p[0] + 20 and p[1] > p[2] + 20)
print(f"result banner green pixels: {greens}/{im.size[0] * im.size[1]}")
