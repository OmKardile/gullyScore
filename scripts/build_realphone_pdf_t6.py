#!/usr/bin/env python3
"""GullyScore 1.4.7 Test 6 — Real-Phone Testing Checklist (companion PDF).

Route: pdf skill / Report brief (ReportLab). Same Template 07 "Crystal Blue"
fixed body palette and page chrome as the main Functional Test Plan
(build_testplan_pdf.py) so the two documents read as one family.

No separate HTML cover: this is a short companion checklist (3-5 pages) —
the title block on page 1 follows the plan's chapter-header anatomy.
"""
import hashlib
import os
import sys

PDF_SKILL_DIR = "/home/z/my-project/skills/pdf"
sys.path.insert(0, os.path.join(PDF_SKILL_DIR, "scripts"))

from reportlab.lib import colors
from reportlab.lib.enums import TA_JUSTIFY, TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import inch
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.pdfmetrics import registerFontFamily, stringWidth
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (
    BaseDocTemplate,
    CondPageBreak,
    Frame,
    KeepTogether,
    PageBreak,
    PageTemplate,
    Paragraph,
    Spacer,
    Table,
    TableStyle,
)
from reportlab.platypus.tableofcontents import TableOfContents

# ---------------------------------------------------------------- fonts
FONT_DIR = "/usr/share/fonts"
pdfmetrics.registerFont(TTFont("FreeSerif", f"{FONT_DIR}/truetype/freefont/FreeSerif.ttf"))
pdfmetrics.registerFont(TTFont("FreeSerif-Bold", f"{FONT_DIR}/truetype/freefont/FreeSerifBold.ttf"))
pdfmetrics.registerFont(TTFont("FreeSerif-Italic", f"{FONT_DIR}/truetype/freefont/FreeSerifItalic.ttf"))
pdfmetrics.registerFont(TTFont("FreeSerif-BoldItalic", f"{FONT_DIR}/truetype/freefont/FreeSerifBoldItalic.ttf"))
pdfmetrics.registerFont(TTFont("NotoSerifSC", f"{FONT_DIR}/truetype/noto-serif-sc/NotoSerifSC-Regular.ttf"))
pdfmetrics.registerFont(TTFont("NotoSerifSC-Bold", f"{FONT_DIR}/truetype/noto-serif-sc/NotoSerifSC-Bold.ttf"))
registerFontFamily("FreeSerif", normal="FreeSerif", bold="FreeSerif-Bold",
                   italic="FreeSerif-Italic", boldItalic="FreeSerif-BoldItalic")
registerFontFamily("NotoSerifSC", normal="NotoSerifSC", bold="NotoSerifSC-Bold")

from pdf import install_font_fallback  # noqa: E402  (skill helper)

install_font_fallback()

# ------------------------------------------------- Template 07 fixed palette
PAGE_BG = colors.HexColor("#f5f8fc")      # XL - ultra-light blue-white
SECTION_BG = colors.HexColor("#edf2f9")   # XL - light blue-gray
CARD_BG = colors.HexColor("#e4ecf5")      # L  - soft blue card
TABLE_STRIPE = colors.HexColor("#eef3fa")  # L  - subtle blue row
HEADER_FILL = colors.HexColor("#1a4a7a")  # M  - deep blue (bridges to cover)
BORDER = colors.HexColor("#c0d0e2")       # S  - blue-gray lines
ACCENT = colors.HexColor("#2d7ab3")       # XS - luminous blue
TEXT_PRIMARY = colors.HexColor("#142840")  # deep blue-black
TEXT_MUTED = colors.HexColor("#5a7a96")    # blue-gray secondary

TABLE_HEADER_COLOR = HEADER_FILL
TABLE_HEADER_TEXT = colors.white
TABLE_ROW_EVEN = colors.white
TABLE_ROW_ODD = TABLE_STRIPE

# ---------------------------------------------------------------- layout
PAGE_W, PAGE_H = A4
MARGIN = 0.9 * inch
TOP_MARGIN = 0.95 * inch
BOTTOM_MARGIN = 0.9 * inch
AVAIL_W = PAGE_W - 2 * MARGIN
AVAIL_H = PAGE_H - TOP_MARGIN - BOTTOM_MARGIN
FRONT_PAGES = 1  # TOC occupies exactly one page (H1-only entries)

DOC_TITLE = "GullyScore 1.4.7 - Real-Phone Testing Checklist (Test 6)"
OUT = "/home/z/my-project/download/GullyScore-1.4.7-Test6-Real-Phone-Testing.pdf"

# ---------------------------------------------------------------- styles
S = {}
S["body"] = ParagraphStyle("body", fontName="FreeSerif", fontSize=10.5, leading=16,
                           alignment=TA_JUSTIFY, textColor=TEXT_PRIMARY, spaceAfter=8)
S["h1"] = ParagraphStyle("h1", fontName="FreeSerif-Bold", fontSize=18, leading=23,
                         textColor=HEADER_FILL, spaceBefore=18, spaceAfter=4)
S["h2"] = ParagraphStyle("h2", fontName="FreeSerif-Bold", fontSize=13.5, leading=18,
                         textColor=TEXT_PRIMARY, spaceBefore=14, spaceAfter=6)
S["title"] = ParagraphStyle("title", fontName="FreeSerif-Bold", fontSize=24, leading=30,
                            textColor=HEADER_FILL, spaceBefore=6, spaceAfter=4)
S["subtitle"] = ParagraphStyle("subtitle", fontName="FreeSerif", fontSize=11.5, leading=16,
                               textColor=TEXT_MUTED, spaceAfter=10)
S["toc_title"] = ParagraphStyle("toc_title", fontName="FreeSerif-Bold", fontSize=20,
                                leading=26, textColor=HEADER_FILL, spaceAfter=14)
S["toc0"] = ParagraphStyle("toc0", fontName="FreeSerif", fontSize=10.5, leading=19,
                           leftIndent=6, textColor=TEXT_PRIMARY)
S["cell"] = ParagraphStyle("cell", fontName="FreeSerif", fontSize=9, leading=12.5,
                           alignment=TA_LEFT, textColor=TEXT_PRIMARY)
S["cell_id"] = ParagraphStyle("cell_id", parent=S["cell"], fontName="FreeSerif-Bold",
                              textColor=HEADER_FILL)
S["cell_h"] = ParagraphStyle("cell_h", fontName="FreeSerif-Bold", fontSize=9.5, leading=12.5,
                             alignment=TA_LEFT, textColor=TABLE_HEADER_TEXT)
S["caption"] = ParagraphStyle("caption", fontName="FreeSerif-Italic", fontSize=8.5, leading=11,
                              alignment=TA_LEFT, textColor=TEXT_MUTED, spaceBefore=3, spaceAfter=6)
S["note"] = ParagraphStyle("note", fontName="FreeSerif", fontSize=9.5, leading=14.5,
                           alignment=TA_LEFT, textColor=TEXT_PRIMARY)

# ---------------------------------------------------------------- doc template
def draw_chrome(canv, doc):
    canv.saveState()
    # full-page light-blue background (Template 07 body page bg)
    canv.setFillColor(PAGE_BG)
    canv.rect(0, 0, PAGE_W, PAGE_H, stroke=0, fill=1)
    # header: doc title + accent rule
    canv.setFont("FreeSerif", 7.5)
    canv.setFillColor(TEXT_MUTED)
    canv.drawString(MARGIN, PAGE_H - 0.55 * inch, "GullyScore 1.4.7  -  Real-Phone Testing Checklist")
    canv.drawRightString(PAGE_W - MARGIN, PAGE_H - 0.55 * inch, "Release Test 6")
    canv.setStrokeColor(ACCENT)
    canv.setLineWidth(1.2)
    canv.line(MARGIN, PAGE_H - 0.62 * inch, PAGE_W - MARGIN, PAGE_H - 0.62 * inch)
    # footer: bare page number (roman for TOC, arabic reset for body)
    canv.setFont("FreeSerif", 9)
    canv.setFillColor(TEXT_MUTED)
    if doc.page <= FRONT_PAGES:
        roman = {1: "i", 2: "ii", 3: "iii"}.get(doc.page, "i")
        canv.drawCentredString(PAGE_W / 2, 0.5 * inch, roman)
    else:
        canv.drawCentredString(PAGE_W / 2, 0.5 * inch, str(doc.page - FRONT_PAGES))
    canv.restoreState()


class TocDocTemplate(BaseDocTemplate):
    def __init__(self, filename, **kw):
        super().__init__(filename, **kw)
        frame = Frame(MARGIN, BOTTOM_MARGIN, AVAIL_W, AVAIL_H, id="body",
                      leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0)
        self.addPageTemplates([PageTemplate(id="main", frames=[frame], onPage=draw_chrome)])

    def afterFlowable(self, flowable):
        if hasattr(flowable, "bookmark_name"):
            level = getattr(flowable, "bookmark_level", 0)
            text = getattr(flowable, "bookmark_text", "")
            key = getattr(flowable, "bookmark_key", "")
            self.notify("TOCEntry", (level, text, self.page - FRONT_PAGES, key))


def heading(text, level=0):
    key = "h_" + hashlib.md5(text.encode()).hexdigest()[:8]
    style = S["h1"] if level == 0 else S["h2"]
    p = Paragraph('<a name="%s"/>%s' % (key, text), style)
    p.bookmark_name = key
    p.bookmark_level = level
    p.bookmark_text = text
    p.bookmark_key = key
    return p


def _rule():
    t = Table([[""]], colWidths=[AVAIL_W], rowHeights=[2])
    t.setStyle(TableStyle([
        ("LINEBELOW", (0, 0), (-1, -1), 1.4, ACCENT),
        ("TOPPADDING", (0, 0), (-1, -1), 0),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 0),
    ]))
    return t


def h1_block(num, title, intro_parts):
    """CondPageBreak + H1 + accent rule + intro paragraphs kept together."""
    els = [CondPageBreak(AVAIL_H * 0.25), heading("%d.  %s" % (num, title), 0)]
    els.append(_rule())
    first = Paragraph(intro_parts[0], S["body"])
    return els[:1] + [KeepTogether(els[1:] + [first])] + [Paragraph(t, S["body"]) for t in intro_parts[1:]]


def case_table(rows, caption=None):
    """Test-case table: ID | Steps | Expected result | P/F."""
    id_w = stringWidth("RP-10", "FreeSerif-Bold", 9) + 12  # + cell padding
    ratios = [max(0.105, id_w / AVAIL_W), 0.415, 0.385, 0.095]
    ratios[1] = 1.0 - ratios[0] - ratios[2] - ratios[3]
    col_w = [r * AVAIL_W for r in ratios]
    assert abs(sum(col_w) - AVAIL_W) < 1.0
    data = [[Paragraph("<b>ID</b>", S["cell_h"]),
             Paragraph("<b>Steps</b>", S["cell_h"]),
             Paragraph("<b>Expected result</b>", S["cell_h"]),
             Paragraph("<b>P / F</b>", S["cell_h"])]]
    for r in rows:
        cid, steps, expected = r
        data.append([Paragraph(cid, S["cell_id"]),
                     Paragraph(steps, S["cell"]),
                     Paragraph(expected, S["cell"]),
                     Paragraph("", S["cell"])])
    t = Table(data, colWidths=col_w, repeatRows=1, hAlign="CENTER")
    style = [
        ("BACKGROUND", (0, 0), (-1, 0), TABLE_HEADER_COLOR),
        ("TEXTCOLOR", (0, 0), (-1, 0), TABLE_HEADER_TEXT),
        ("GRID", (0, 0), (-1, -1), 0.5, BORDER),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LEFTPADDING", (0, 0), (-1, -1), 5),
        ("RIGHTPADDING", (0, 0), (-1, -1), 5),
        ("TOPPADDING", (0, 0), (-1, -1), 4.5),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 4.5),
    ]
    for i in range(1, len(data)):
        style.append(("BACKGROUND", (0, i), (-1, i),
                      TABLE_ROW_EVEN if i % 2 == 1 else TABLE_ROW_ODD))
    t.setStyle(TableStyle(style))
    out = [Spacer(1, 10), t]
    if caption:
        out += [Paragraph(caption, S["caption"])]
    out += [Spacer(1, 8)]
    return out


def info_table(header, rows, ratios, caption=None):
    """Generic info table (all Paragraph cells)."""
    col_w = [r * AVAIL_W for r in ratios]
    assert sum(ratios) <= 1.0001
    data = [[Paragraph("<b>%s</b>" % h, S["cell_h"]) for h in header]]
    for r in rows:
        data.append([Paragraph(c, S["cell"]) for c in r])
    t = Table(data, colWidths=col_w, repeatRows=1, hAlign="CENTER")
    style = [
        ("BACKGROUND", (0, 0), (-1, 0), TABLE_HEADER_COLOR),
        ("TEXTCOLOR", (0, 0), (-1, 0), TABLE_HEADER_TEXT),
        ("GRID", (0, 0), (-1, -1), 0.5, BORDER),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LEFTPADDING", (0, 0), (-1, -1), 5),
        ("RIGHTPADDING", (0, 0), (-1, -1), 5),
        ("TOPPADDING", (0, 0), (-1, -1), 4.5),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 4.5),
    ]
    for i in range(1, len(data)):
        style.append(("BACKGROUND", (0, i), (-1, i),
                      TABLE_ROW_EVEN if i % 2 == 1 else TABLE_ROW_ODD))
    t.setStyle(TableStyle(style))
    out = [Spacer(1, 10), t]
    if caption:
        out += [Paragraph(caption, S["caption"])]
    out += [Spacer(1, 8)]
    return out


# ================================================================ content
story = []

# ---- TOC (front matter, page i)
story.append(Paragraph("Contents", S["toc_title"]))
toc = TableOfContents()
toc.levelStyles = [S["toc0"]]
story.append(toc)
story.append(PageBreak())

# ---- Title block (top of body page 1)
story.append(Paragraph("GullyScore 1.4.7 - Real-Phone Testing Checklist", S["title"]))
story.append(_rule())
story.append(Paragraph(
    "Companion to the Functional Test Plan - Release Test 6. The checks that "
    "genuinely need real Android phone hardware.", S["subtitle"]))
story.append(Spacer(1, 6))

# ---- 1. What this is for
story += h1_block(1, "What this checklist is for", [
    "The automated end-to-end suite that guards the exported web build passed "
    "<b>136 of 136 checks</b> on this exact source revision, and the full manual "
    "Functional Test Plan (96 numbered cases) covers every user-facing function on "
    "a single phone. Neither can fully exercise the things that only happen on "
    "real hardware: two phones syncing umpires and the activity log between each "
    "other, the Android long-press clipboard on the shown-once umpire key, the "
    "vibration haptics, the screen-keep-awake behaviour, the status-bar and "
    "gesture-navigation insets of the actual device, and what survives a force-stop "
    "or an overnight 12-hour umpire session.",
    "This document extracts exactly those items into one focused pass. It is "
    "deliberately short: about 35 to 50 minutes with two phones (20 cases). Run it after (or "
    "alongside) chapters 10 and 14 of the main plan - it references their setup, "
    "but repeats everything you need here. When a case fails, report it exactly "
    "like a main-plan failure: the RP ID, device models and Android versions, "
    "steps, expected result, what happened, and a screen recording if possible.",
])
story += info_table(
    ["Item", "Value"],
    [
        ["Build under test", "GullyScore 1.4.7, versionCode 11 (release tag v1.4.7-test-6), arm64-v8a, debug-signed"],
        ["Devices needed", "<b>Two real Android phones</b> (A = space creator, B = second umpire). "
         "The web build can stand in for B only where a case says so - the point of this pass is real phones."],
        ["Install note", "Debug-signed: Android refuses it as an in-place update over release 1.4.5 / 1.4.6 - "
         "uninstall the old version first (sync or export local-only matches before uninstalling)."],
        ["Data hygiene", "Create a FRESH Sync Space for this pass (any name) and delete it afterwards. "
         "Do not run these cases against a space real groups score in."],
    ],
    [0.22, 0.78])

# ---- 2. Two-phone umpire & activity-log sync
story += h1_block(2, "Two-phone umpire and activity-log sync", [
    "The core two-device flows of the 1.4.7 access layer: one space, two phones, "
    "two named umpires, one shared activity log. Phone A plays the space creator "
    "(Rahul), phone B the second umpire (Amit). Both phones install the same APK "
    "and A starts from a fresh Sync Space (Settings - Create New Sync Space).",
])
story += case_table([
    ["RP-1", "On A: Settings - Create New Sync Space, then Set Umpire Key as the "
     "creator. Type the name 'Rahul', keep the generated key, tap Set key & become "
     "umpire, then Done. On B: join with the space code, then enter the same key "
     "with the name 'Amit' (keep 'stay in umpire mode' OFF).",
     "Both phones show 'Umpire: Rahul' / 'Umpire: Amit' badges. Settings - Umpires "
     "List shows BOTH entries as Active on BOTH phones after a Sync Now, each with "
     "its own device model and #tag."],
    ["RP-2", "Score 3-4 balls on A (mix a FOUR and a wicket), undo one. On B: "
     "Settings - Sync Now, then open the same match scorecard and Settings - "
     "Activity Log.",
     "B's scorecard matches A ball for ball. B's Activity Log shows the same plain "
     "sentences with Rahul's name and A's device info ('Rahul scored FOUR - over "
     "x.y'), including the correction styling on the undo."],
    ["RP-3", "On A mid-match: tap Switch on the umpire badge, hand over to the name "
     "'Amit 2' (this simulates a third person taking A's phone). Score one more "
     "ball on A. On B: Sync Now, then check the Activity Log and the Umpires List.",
     "A's badge reads 'Umpire: Amit 2' with no key re-entry. Both phones' logs show "
     "'Rahul handed over to Amit 2'. Both phones' Umpires Lists show Rahul as Ended "
     "and Amit 2 as Active - both under phone A's device tag."],
    ["RP-4", "On A: Settings - Change Umpire Key, set a new key. On B (still umpire "
     "with the old key): Sync Now, then restart the app.",
     "B drops back to the audience banner without a crash or a stale 'Umpire' "
     "badge (rotation invalidates other sessions). B can unlock again with the NEW "
     "key. A stays umpire throughout."],
], "Cases RP-1 to RP-4 need both phones. B may be the web build only for RP-2.")

# ---- 3. Long-press copy of the shown-once key
story += h1_block(3, "Long-press copy of the shown-once key", [
    "On Android the umpire key is copyable only by long-press text selection "
    "(the web build has a Copy button instead) - and the sheet shows the plain key "
    "exactly once. These two cases prove the long-press path on each sheet that "
    "can reveal a key: the initial set and a rotation.",
])
story += case_table([
    ["RP-5", "Fresh install or fresh space on A: open Set Umpire Key, tap Set key & "
     "become umpire, then LONG-PRESS the large monospace key on the shown-once "
     "sheet. Drag the selection handles if they appear, copy, and paste into any "
     "notes app or message.",
     "The selection handles cover the 16-character key (not the whole sheet), the "
     "paste is exactly the 16 characters shown, and the sheet still closes with "
     "Done - I've saved it. Repeat right after a key rotation (RP-4) on the "
     "rotation sheet."],
])

# ---- 4. Switch umpire on a passed-around phone
story += h1_block(4, "Switch umpire on a passed-around phone", [
    "The switch flow from the tester's point of view: several people may score on "
    "one phone across a match day, and every handover must be visible with the "
    "right name - never a silent reuse of the previous umpire's name.",
])
story += case_table([
    ["RP-6", "On B as umpire 'Amit': tap Exit, then Enter Umpire Key. Watch the "
     "name field, edit it to 'Priya', unlock. Then tap Switch on the badge and try "
     "to hand over with an EMPTY name; then type 'Sameer' and hand over. Score one "
     "ball after the handover.",
     "The unlock sheet prefills 'Amit' (the last name used on that phone) but stays "
     "editable - unlocking shows 'Umpire: Priya'. The switch sheet starts EMPTY and "
     "an empty name never hands over (the button stays inert). After the handover "
     "the badge reads 'Umpire: Sameer' and the log gains 'Priya handed over to "
     "Sameer'. The new umpire's scoring works normally."],
    ["RP-7", "On A, with the 12-hour toggle ON: re-enter the key, then force-stop "
     "the app from Recents and relaunch. Read the badge on Home. Then hand the "
     "phone to the other person physically and check the badge again as them.",
     "After the restart the session survives with the RIGHT name - 'Umpire: "
     "&lt;name&gt; - stays on for 12h' - and a visible 'Not you? Switch umpire' "
     "link sits under the badge, so whoever holds the phone can see whose name is "
     "on every edit and switch in one tap."],
])

# ---- 5. Session expiry across app restarts
story += h1_block(5, "Session expiry across app restarts", [
    "The 12-hour persistence and the default until-restart behaviour, verified "
    "against real process death. Lazy expiry is checked on every read, so an "
    "expired session can never outlive its window even if the app sat open the "
    "whole time.",
])
story += case_table([
    ["RP-8", "On B with the 12-hour toggle OFF: enter the key, confirm the umpire "
     "badge, force-stop from Recents, relaunch.",
     "B lands back in audience mode (the default - a restart always ends a "
     "non-persistent session). The next unlock asks for the name again, prefilled "
     "with the last name used on B but editable."],
    ["RP-9", "On A (12-hour session from RP-7): leave the session running, force-"
     "stop, relaunch, and repeat once more after a few minutes. If practical, "
     "leave the phone overnight and relaunch in the morning; otherwise mark this "
     "half N/A.",
     "Each relaunch keeps the session with the right name until the 12-hour window "
     "passes; after expiry (overnight case) the app opens in audience mode and the "
     "umpires list shows the session as Ended on the next sync. No crash, no "
     "stale badge."],
    ["RP-10", "Score 4-5 balls on A, force-stop mid-innings from Recents, relaunch, "
     "and resume the live match from the Home banner.",
     "The match resumes at the exact ball, score, over and crease - striker, "
     "non-striker and bowler names are all correct (the 1.4.7-test-3 crease-state "
     "fix), and scoring continues normally."],
])

# ---- 6. Phone-only behaviours
story += h1_block(6, "Phone-only behaviours", [
    "Hardware and OS-integration checks that have no web equivalent: the vibration "
    "haptics language, keep-screen-on while scoring, the Android back button "
    "across the new sheets, and a quick inset spot-check on both devices. These "
    "duplicate the single-phone coverage of the main plan only where the new "
    "test-3 surfaces (the Switch umpire sheet) or a second device changes the "
    "picture.",
])
story += case_table([
    ["RP-11", "With Vibration Haptics ON (Settings): score a dot, a FOUR and a "
     "wicket, feeling for the distinct patterns. Then switch the haptics OFF and "
     "repeat.",
     "Distinct vibration patterns per event type with haptics ON; completely "
     "silent with the toggle OFF. No vibration after a Switch-umpire handover "
     "regression (the new session scores with haptics too)."],
    ["RP-12", "With Keep Screen On While Scoring ON: leave the scoring screen idle "
     "for 3-5 minutes with the screen timeout set to 30 seconds in system "
     "settings. Then toggle the setting OFF and repeat briefly.",
     "Screen stays awake while scoring with the toggle ON; dims and locks normally "
     "with it OFF."],
    ["RP-13", "Press the Android back button on each of: the Switch Umpire sheet "
     "(open it from the badge), the enter-key sheet, the over-end bowler sheet, "
     "and the leave-scoring confirm sheet.",
     "Back closes the sheet itself and returns to the screen behind it - never "
     "exits the app, never skips a confirm, and the underlying screen state "
     "(match, banner, umpire name) is intact."],
    ["RP-14", "On both phones (ideally one with a notch / punch-hole and gesture "
     "navigation, one with 3-button navigation): quick scan of Home, Scoring, the "
     "Switch Umpire sheet and the key sheet.",
     "No content under the status bar, the gesture bar or the navigation buttons; "
     "the new sheet's Hand over button is comfortably above the bottom of the "
     "screen on both devices."],
    ["RP-15", "On phone A: Stats tab - open Rohit Shinde's card (Milestones tab) - "
     "Archive Player - reopen - Restore Player. Then Teams tab - archive Marine "
     "Drive CC and restore it from the new Archived Teams section. Feel for the "
     "sheet scroll and the buttons with actual thumb reach on each phone size.",
     "Both restores work on the touch UI (the old Restore button silently did "
     "nothing on device); the Archived Teams section appears and disappears as "
     "described, and the buttons are comfortably tappable one-handed."],
    ["RP-16", "On phone A: create a match where one side's team has only 7 players "
     "but Players per side is 11 (Teams tab - temporarily move 4 players out of "
     "the team first). Score that side to 6 wickets.",
     "The innings ends ALL OUT at exactly 6 wickets - no dismissed batter left "
     "stranded at the crease, no scoring pad deadlock, and the scorecard reads "
     "honestly. Restore the team's players afterwards."],
    ["RP-17", "On the smallest phone you have (ideally under 360 dp wide) with "
     "normal font: walk Home, live scoring, wicket sheet, Tournaments (all four "
     "sub-tabs), Teams, Stats, Settings, Help and the New Match form.",
     "Nothing is cut off at the left or right edge on any screen; the Tournaments "
     "sub-tab row wraps to a second line instead of hiding Leaderboard; every "
     "button is reachable by scrolling vertically only (no sideways scrolling "
     "anywhere)."],
    ["RP-18", "System font size to LARGEST on phone A (also Display size if offered): "
     "open a live match - the odometer, run keys, WICKET / More Actions, striker "
     "and bowler rows - then the whole app with the big font on.",
     "Text scales up but stays inside its row and inside the screen: the odometer "
     "and run keys grow to a sane maximum (not poster-sized), rows wrap or "
     "truncate with an ellipsis, and every control stays tappable. No horizontal "
     "clipping anywhere."],
    ["RP-19", "If you have a tablet or foldable (or open the web build on a laptop "
     "browser at full width): use the app for a minute at 700+ pixel width.",
     "The app reads as a centred phone-width column with the theme colour "
     "letterboxing the sides; sheets and dialogs centre the same way. Nothing "
     "stretches awkwardly edge-to-edge."],
    ["RP-20", "On the phone: Teams tab - New Team, save it, then in the manage sheet "
     "that opens automatically add 3-4 players from the chips, make one of them "
     "captain, and rename the team via Edit Team Details. Then Players tab - New "
     "Player with TWO teams selected in Add to Teams. Finally open any player's "
     "profile and check the five sub-tabs.",
     "The wizard-style flow works start to finish on touch hardware: every chip tap "
     "lands (including quick back-to-back taps), the (C) badge and 'Captain: <name>' "
     "line update, the rename sticks on the team card, the multi-team player shows "
     "in BOTH squads, and all five profile sub-tabs are fully visible and tappable "
     "on the phone's width."],
])

# ---- 7. Sign-off
story += h1_block(7, "Sign-off", [
    "Record the result of every case (Pass / Fail / N/A) in the table above, then "
    "fill this in and send the document back together with any bug reports, "
    "screenshots or screen recordings.",
])
story += info_table(
    ["Field", "Entry"],
    [
        ["Phone A (creator)", "Model: ____________________  Android: ________"],
        ["Phone B (second umpire)", "Model: ____________________  Android: ________"],
        ["Tester", "____________________"],
        ["Date", "____________________"],
        ["Verdict", "[   ] Pass - no Blockers      [   ] Pass with issues - list Minors      [   ] Fail - see reports"],
    ],
    [0.28, 0.72])

# ================================================================ build
doc = TocDocTemplate(
    OUT, pagesize=A4,
    leftMargin=MARGIN, rightMargin=MARGIN,
    topMargin=TOP_MARGIN, bottomMargin=BOTTOM_MARGIN,
    title=DOC_TITLE, author="Z.ai", creator="Z.ai",
    subject="Real-phone testing checklist for GullyScore 1.4.7 release Test 6",
)
doc.multiBuild(story)
print("real-phone pdf written:", OUT)
