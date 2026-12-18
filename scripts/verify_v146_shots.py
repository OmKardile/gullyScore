#!/usr/bin/env python3
"""Pixel-level verification of the v1.4.6 visual probe screenshots.

The E2E suite already verified text content + zero console errors; this
checks the visual layer: not blank, correct theme colors present, tour
scrim + card layout, danger-zone warning/accent colors.
"""
from PIL import Image
import sys

def load(p):
    return Image.open(p).convert("RGB")

def stats(img):
    w, h = img.size
    px = list(img.getdata())
    n = len(px)
    mean = tuple(sum(c[i] for c in px) / n for i in range(3))
    # count notable colors
    dark_navy = 0   # scrim rgba(14,27,46,.82) over light bg -> very dark
    crimson = 0     # accent #B4232A
    bright_card = 0 # surface #FBF9F4
    for c in px:
        r, g, b = c
        if r < 70 and g < 80 and b < 110 and b > r:
            dark_navy += 1
        if 150 < r < 200 and 20 < g < 70 and 20 < b < 70:
            crimson += 1
        if r > 235 and g > 230 and b > 220:
            bright_card += 1
    return w, h, mean, dark_navy / n, crimson / n, bright_card / n

def center_region(img, frac=0.5):
    w, h = img.size
    box = (int(w * (0.5 - frac / 2)), int(h * (0.5 - frac / 2)), int(w * (0.5 + frac / 2)), int(h * (0.5 + frac / 2)))
    return img.crop(box)

failures = []

def expect(name, cond, detail):
    print(("PASS " if cond else "FAIL ") + name + " — " + detail)
    if not cond:
        failures.append(name)

# 1. Tour step 1: dark navy scrim + bright card centered
img = load("/tmp/render/v146-tour-step1.png")
w, h, mean, navy, crim, card = stats(img)
expect("tour step1: not blank", mean[0] > 5 and mean[0] < 250, f"mean={[round(m,1) for m in mean]}")
expect("tour step1: dark navy scrim present", navy > 0.25, f"navy_px={navy:.2%}")
# center of the frame must be the bright surface card, not scrim
cimg = center_region(img, 0.5)
cpx = list(cimg.getdata())
cmean = tuple(sum(p[i] for p in cpx) / len(cpx) for i in range(3))
expect("tour step1: bright card in center", cmean[0] > 160, f"center_mean={[round(m,1) for m in cmean]}")
expect("tour step1: accent crimson used (buttons/dots)", crim > 0.0005, f"crimson_px={crim:.3%}")

# 2. Tour step 4 (Teams step): same layout family
img4 = load("/tmp/render/v146-tour-step4.png")
w4, h4, mean4, navy4, crim4, card4 = stats(img4)
expect("tour step4: scrim + card layout", navy4 > 0.25 and card4 > 0.05, f"navy={navy4:.2%} card={card4:.2%}")

# 3. FAQ screens: light paper bg, text density, no scrim
imgf = load("/tmp/render/v146-faq-collapsed.png")
wf, hf, meanf, navyf, crimf, cardf = stats(imgf)
expect("faq: light theme rendered", meanf[0] > 200, f"mean={[round(m,1) for m in meanf]}")
expect("faq: no dark scrim", navyf < 0.02, f"navy_px={navyf:.2%}")
imgfe = load("/tmp/render/v146-faq-expanded.png")
wfe, hfe, meanfe, navyfe, crimfe, cardfe = stats(imgfe)
expect("faq expanded: still light", meanfe[0] > 200, f"mean={[round(m,1) for m in meanfe]}")
# Expansion check: the expanded shot must differ from the collapsed one
# (answer block + rotated chevron appeared under the wipe question).
imgfc = load("/tmp/render/v146-faq-collapsed.png")
a = imgfe.convert("L").getdata()
b = imgfc.convert("L").getdata()
diff = sum(1 for i in range(len(a)) if abs(a[i] - b[i]) > 12) / len(a)
expect("faq expanded: answer block changed the layout", diff > 0.02, f"changed_px={diff:.2%}")

# 4. Settings Danger Zone: warning-amber border + crimson wipe button
imgd = load("/tmp/render/v146-settings-danger.png")
wd, hd, meand, navyd, crimd, cardd = stats(imgd)
expect("danger zone: light theme", meand[0] > 190, f"mean={[round(m,1) for m in meand]}")
pxd = list(imgd.getdata())
amber = sum(1 for r, g, b in pxd if 130 < r < 175 and 85 < g < 120 and b < 40) / len(pxd)
expect("danger zone: amber warning border present", amber > 0.001, f"amber_px={amber:.3%}")
expect("danger zone: crimson wipe button present", crimd > 0.001, f"crimson_px={crimd:.3%}")

# 5. Settings wipe confirm row
imgc = load("/tmp/render/v146-settings-wipe-confirm.png")
wc, hc, meanc, navyc, crimc, cardc = stats(imgc)
expect("wipe confirm: renders (light + crimson CTA)", meanc[0] > 190 and crimc > 0.001, f"mean={round(meanc[0],1)} crimson={crimc:.3%}")

# 6. Help screen FAQ quick-link card
imgh = load("/tmp/render/v146-help-faqcard.png")
wh, hh, meanh, navyh, crimh, cardh = stats(imgh)
expect("help: light theme", meanh[0] > 200, f"mean={[round(m,1) for m in meanh]}")
expect("help: accent (FAQ icon/quick-link) present", crimh > 0.0002, f"crimson_px={crimh:.4%}")

# 7. Home with new help icon
imgm = load("/tmp/render/v146-home-helpicon.png")
wm, hm, meanm, navym, crimm, cardm = stats(imgm)
expect("home: light theme", meanm[0] > 200, f"mean={[round(m,1) for m in meanm]}")
expect("home: hero banner (crimson border) present", crimm > 0.001, f"crimson_px={crimm:.3%}")

print(failures and "FAILED: " + ", ".join(failures) or "VISUAL_PROBE_ALL_PASS")
sys.exit(1 if failures else 0)
