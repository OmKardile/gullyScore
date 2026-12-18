#!/usr/bin/env python3
"""GullyScore 1.4.7 - Test 6 Functional Test Plan (body PDF via ReportLab).

Route: pdf skill / Report brief.
- TocDocTemplate + multiBuild (auto TOC, H1 entries only)
- Template 07 "Crystal Blue" fixed body palette (single blue family)
- Every table cell wrapped in Paragraph(); repeatRows=1; hAlign CENTER
- Page chrome (light-blue bg + header + footer) via BaseDocTemplate PageTemplate
- Page numbers: TOC = i (roman), body resets to arabic 1. No "of N" denominators.
Cover is generated separately (HTML/Playwright) and merged with pypdf.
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
from reportlab.pdfbase.pdfmetrics import registerFontFamily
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

DOC_TITLE = "GullyScore 1.4.7 - Functional Test Plan (Test 6)"
OUT = "/home/z/my-project/scripts/testplan_body.pdf"

# ---------------------------------------------------------------- styles
S = {}
S["body"] = ParagraphStyle("body", fontName="FreeSerif", fontSize=10.5, leading=16,
                           alignment=TA_JUSTIFY, textColor=TEXT_PRIMARY, spaceAfter=8)
S["h1"] = ParagraphStyle("h1", fontName="FreeSerif-Bold", fontSize=18, leading=23,
                         textColor=HEADER_FILL, spaceBefore=18, spaceAfter=4)
S["h2"] = ParagraphStyle("h2", fontName="FreeSerif-Bold", fontSize=13.5, leading=18,
                         textColor=TEXT_PRIMARY, spaceBefore=14, spaceAfter=6)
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
    canv.drawString(MARGIN, PAGE_H - 0.55 * inch, "GullyScore 1.4.7  -  Functional Test Plan")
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
            # body page numbers (TOC page i is front matter)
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


def h1_block(num, title, intro_parts):
    """CondPageBreak + H1 + accent rule + intro paragraphs kept together."""
    els = [CondPageBreak(AVAIL_H * 0.25), heading("%d.  %s" % (num, title), 0)]
    els.append(_rule())
    first = Paragraph(intro_parts[0], S["body"])
    return els[:1] + [KeepTogether(els[1:] + [first])] + [Paragraph(t, S["body"]) for t in intro_parts[1:]]


def _rule():
    t = Table([[""]], colWidths=[AVAIL_W], rowHeights=[2])
    t.setStyle(TableStyle([
        ("LINEBELOW", (0, 0), (-1, -1), 1.4, ACCENT),
        ("TOPPADDING", (0, 0), (-1, -1), 0),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 0),
    ]))
    return t


def case_table(rows, caption=None):
    """Test-case table: ID | Steps | Expected result | P/F."""
    # ID column must fit the longest ID ("TC-10.6" @ FreeSerif-Bold 9pt) on one line
    from reportlab.pdfbase.pdfmetrics import stringWidth
    id_w = stringWidth("TC-10.6", "FreeSerif-Bold", 9) + 12  # + cell padding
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
story.append(Paragraph("Table of Contents", S["toc_title"]))
toc = TableOfContents()
toc.levelStyles = [S["toc0"]]
story.append(toc)
story.append(PageBreak())

# ---- 1. About this test pass
story += h1_block(1, "About this test pass", [
    "This document is a complete manual test plan for the GullyScore cricket scoring app, "
    "release <b>1.4.7 - Test 6</b>. It covers every user-facing function of the app: onboarding, "
    "match setup, live scoring, scorecards, teams and players, tournaments, statistics, sync, "
    "settings and the Android-specific layout fixes included in this build. Work through the "
    "chapters in order; each test case has a unique ID (for example TC-5.8), concrete steps and "
    "a precise expected result. Record Pass or Fail for every case in the P / F column using a "
    "pen on the printed copy, or a copy of this file on screen.",
    "The build under test is an Android APK for arm64-v8a phones. It is signed with a debug key, "
    "which means Android will refuse to install it as an in-place update over release 1.4.5 - "
    "uninstall the older version first (matches stored in a Sync Space come back after "
    "re-joining; local-only matches are lost, so sync or export before uninstalling). The "
    "automated end-to-end suite that guards the web build passed 124 of 124 checks on this exact "
    "source revision, so failures found with this plan are true Android-side findings.",
])
story += info_table(
    ["Item", "Value"],
    [
        ["App", "GullyScore - gully cricket scoring app (React Native, Expo)"],
        ["Build under test", "Version 1.4.7, versionCode 11 (release tag v1.4.7-test-6)"],
        ["Package", "arm64-v8a APK, R8-minified, debug-signed (see install note above)"],
        ["Test data", "Demo matches, teams and players seed automatically on a fresh install"],
        ["Sync test space", "Demo Sync Space code <b>2XMAY93M</b> (live cloud space)"],
        ["Baseline", "Automated E2E suite: 124 / 124 checks green on this revision"],
    ],
    [0.22, 0.78])
story.append(Paragraph(
    "What is new or changed in this build, and therefore deserves extra attention:", S["body"]))
story += info_table(
    ["Area", "Change in 1.4.7 - Test 6 (cumulative since 1.4.6)", "Where to verify"],
    [
        ["Responsive layout", "Every screen now adapts from 320 dp phones to tablets and "
         "desktop-width web: segmented tab rows wrap instead of clipping (the fourth "
         "Tournaments sub-tab was unreachable on small phones), long names truncate "
         "cleanly instead of pushing scores off-screen, big-number odometers and run "
         "keys clamp their font scaling, sheets and dialogs centre as a phone-width "
         "column on wide screens, and the web build letterboxes with the theme "
         "background", "Chapter 16"],
        ["Roster wizard & team management", "Creating a team now opens its manage sheet "
         "immediately (wizard step 2): squad members are added/removed with chips, a "
         "captain can be picked per member, and team name / short name / color are "
         "editable after creation. Header buttons read New Team / New Player and team "
         "rows offer Manage", "Chapter 17"],
        ["Multi-team players", "The Add Player form's team picker is multi-select - a "
         "player can join several teams at once (the old single-select kept only the "
         "last team tapped); the player profile's five sub-tabs wrap instead of "
         "clipping on phones", "TC-17.5, TC-17.7"],
        ["Key hardening", "Umpire keys are generated by a secure random source, weak keys are "
         "rejected, and only a salted 10,000-round hash of the key syncs; spaces whose key was "
         "set with an older build keep working and upgrade automatically on first entry",
         "TC-14.17, TC-14.18"],
        ["Umpire names & Switch", "Every unlock asks for the umpire's name (prefilled with the "
         "last name used on that phone, always editable); a Switch action on the umpire badge "
         "hands the phone to the next scorer without re-typing the key, and the handover is "
         "logged and listed; a 12-hour session keeps the current name visible with a "
         "'Not you? Switch' link",
         "TC-14.20 - TC-14.23"],
        ["Developer signature", "Attribution line now appears ONLY on the Settings screen "
         "(removed from Help, player profile, component gallery and the exported JSON backup)",
         "TC-7.5, TC-11.3"],
        ["Android safe areas", "All screens now respect the status bar and the gesture / "
         "navigation bar; content no longer draws under system bars (edge-to-edge)",
         "Chapter 12"],
        ["Status bar icons", "Icon colour follows the app theme (light icons on dark theme, "
         "dark icons on light theme)", "TC-11.2"],
        ["Onboarding", "First-launch Guide Tour (8 steps), FAQ (21 questions), replayable tour",
         "Chapter 3"],
        ["Data control", "Wipe All Local Data with two-step confirm; wipe marker blocks demo "
         "re-seeding; Reset and Reload Demo Data clears the marker", "Chapter 11"],
        ["Audience vs Umpire", "Devices in a Sync Space start view-only; a per-space umpire key "
         "unlocks editing; public umpires list; append-only activity log; completed matches "
         "lock read-only with logged reopens (deterrent, not bank-grade security)",
         "Chapter 14"],
        ["Review round fixes", "Restore Player / archived-team restore actually restore; retiring "
         "asks WHICH batter is leaving; a side is all out when it runs out of squad; profile "
         "role and bowling labels match the real options; handover log rows read as plain "
         "sentences; ball-log overs are 1-indexed; storage write failures and expired-session "
         "saves show messages instead of crashing or vanishing",
         "Chapter 15"],
    ],
    [0.20, 0.55, 0.25])
story.append(Paragraph(
    "When a case fails, report: the TC ID, device model and Android version, exact steps, the "
    "expected result, what actually happened, and a screenshot or screen recording. Use three "
    "severity levels: <b>Blocker</b> (crash, data loss, frozen screen), <b>Major</b> (wrong "
    "score, wrong navigation, broken sync) and <b>Minor</b> (visual glitch, wording). A failed "
    "case does not stop the pass - continue with the remaining cases unless the app becomes "
    "unusable, and note where you had to stop.", S["body"]))

# ---- 2. Environment & installation
story += h1_block(2, "Test environment and installation", [
    "Any Android 10 or later phone with arm64-v8a (any modern 64-bit phone) is suitable; a "
    "device running Android 15 or 16 is preferred because those versions force edge-to-edge "
    "layout, which chapter 12 specifically verifies. Allow roughly 60 to 90 minutes for the "
    "full pass. Install the APK from the release page (GullyScore-RN-1.4.7-test-6.apk) and "
    "keep a second device or the web build available for the two-device sync cases in "
    "chapter 10 - if you only have one device, use the web build as the second client.",
])
story += case_table([
    ["TC-2.1", "If GullyScore 1.4.5 (or older) is installed: Settings - Apps - uninstall it first.",
     "Old version uninstalls cleanly. (The test build is debug-signed and cannot update over a release-signed install.)"],
    ["TC-2.2", "Install the APK (allow unknown sources when prompted), then tap the app icon.",
     "Installs without errors. App info shows version 1.4.7. Launch reaches the Home screen (or the Guide Tour on a truly fresh install) within about 5 seconds - no stuck loading screen."],
    ["TC-2.3", "On first launch, dismiss the tour if it appears, and look at the Home screen.",
     "Demo data is seeded: a few matches (one live), several teams and players are listed. Bottom tab bar shows Matches / Teams / Tournaments / Stats."],
    ["TC-2.4", "Open Android Settings - Apps - GullyScore.",
     "Version 1.4.7 (versionCode 11). Storage use is reasonable (a few hundred MB or less)."],
])

# ---- 3. Onboarding: guide tour, FAQ, help
story += h1_block(3, "First-run onboarding: Guide Tour, FAQ and Help", [
    "A brand-new install walks the user through a 7-step interactive Guide Tour exactly once. "
    "The tour is card-based over a dark scrim, can be walked forward and back, and its "
    "completion is remembered no matter how it is exited - Finish, Skip or the Android back "
    "button - so it can never nag the same user twice. The FAQ holds 14 questions in three "
    "groups with an accordion, reachable from three different places in the app. This chapter "
    "verifies all of it; TC-3.3 and TC-3.4 are regression cases for the persistence logic.",
])
story += case_table([
    ["TC-3.1", "Fresh install (or after a wipe plus reinstall): launch the app and wait for boot.",
     "The Guide Tour starts automatically once the app has booted: card 1 of 7 with a progress indicator and Next / Skip controls."],
    ["TC-3.2", "Tap Next through all seven cards; use Back at least once.",
     "Each step advances; Back returns to the previous card; the final card offers Finish, which returns you to the Home screen."],
    ["TC-3.3", "Tap Skip on card 2. Kill the app from the recents screen, then relaunch.",
     "Tour is dismissed immediately and does NOT auto-start again on relaunch (completion persisted)."],
    ["TC-3.4", "Settings - Help and Learning - Restart Guide Tour, then press the Android hardware back button mid-tour. Relaunch the app.",
     "Back dismisses the tour; it does not auto-start on the next launch either."],
    ["TC-3.5", "Settings - Help and Learning - Restart Guide Tour.",
     "The full tour replays from card 1 with the same behaviour as the first run."],
    ["TC-3.6", "Settings - Open FAQ. Expand and collapse several questions in each group (Getting Started / Scoring and Rules / Data, Sync and Backup).",
     "All 14 questions present across the three groups; only one answer expands at a time; collapse works; long answers scroll."],
    ["TC-3.7", "Open the FAQ from the Home header (?) icon, and from the Help - Scoring Rules screen link.",
     "Both entry points open the same FAQ screen; the back button returns to the screen you came from."],
    ["TC-3.8", "Settings - Help and Learning - Help and Rules.",
     "Help screen renders its sections (app rules, scoring rules, NRR explanation with formula) and scrolls smoothly."],
])

# ---- 4. Home & matches
story += h1_block(4, "Home and the Matches tab", [
    "The Home screen is the dashboard: a live-match hero card with quick actions, a win "
    "predictor for ongoing chases, a hint bar and entry points to settings and help. The "
    "header now carries a circle-help (?) icon next to the settings gear, and the hint bar "
    "uses two stacked lines so it no longer collides on narrow phones. Completed matches "
    "must offer View Scorecard while live matches offer Resume - confusing the two was an "
    "older bug that this case guards.",
])
story += case_table([
    ["TC-4.1", "Start a new match (chapter 5) or use the seeded live demo match. Return to Home.",
     "Hero card shows both teams, the live score, overs and a MATCH IN PROGRESS label with a Resume button."],
    ["TC-4.2", "Complete a short match (2 overs), then return to Home.",
     "The finished match shows View Scorecard (not Resume); tapping it opens the scorecard."],
    ["TC-4.3", "Tap New Match.",
     "Match setup opens with team pickers, overs and player selection ready."],
    ["TC-4.4", "With a live second-innings chase on screen, read the win predictor.",
     "Probabilities reflect the real chase target and required rate (not 100 / 0), and they update after a scored ball."],
    ["TC-4.5", "On the narrowest phone available, check the hint bar under the hero card.",
     "Hint text renders as two clean stacked lines with no overlap or clipping."],
    ["TC-4.6", "Tap the (?) icon in the Home header, then the gear icon.",
     "(?) opens Help; the gear opens Settings. Icons do not overlap the status bar (see also chapter 12)."],
    ["TC-4.7", "Tap each of the four bottom tabs in turn.",
     "Matches / Teams / Tournaments / Stats each open; the active tab shows the 2dp accent line on top of its item."],
])

# ---- 5. Match setup & live scoring
story += h1_block(5, "Match setup and live scoring", [
    "This is the heart of the app and the longest chapter. The scoring pad records runs, "
    "extras, wickets and shot directions; the over-end flow prompts for the next bowler; "
    "undo reverses the last ball; and exiting mid-innings is always confirmed and always "
    "resumable. Several cases here are direct regressions for bugs fixed in recent builds: "
    "rapid tapping used to freeze the screen (TC-5.13), resuming a match at the start of an "
    "over used to hang on the bowler prompt (TC-5.10), and a changed toss selection used to "
    "bat a foreign squad (TC-5.2).",
])
story += case_table([
    ["TC-5.1", "New Match: select two teams, set overs (use 2), pick the playing XI for both sides.",
     "Setup completes; only selected players appear in the XI lists; invalid states (no XI) block Start."],
    ["TC-5.2", "Choose the toss winner and elected side, then CHANGE the selection back and forth before starting.",
     "The side that bats is always the elected side, batting its OWN XI - no player from the other squad appears (regression)."],
    ["TC-5.3", "Start the match.",
     "Scoring screen shows both openers, the opening bowler, 0.0 overs and a score of 0/0."],
    ["TC-5.4", "Tap run keys 0, 1, 2, 3, 4 and 6 in turn (single over).",
     "Each tap updates score, over count and strike rotation exactly; totals match the sequence you entered."],
    ["TC-5.5", "Record a wide, a no-ball and any byes / leg-byes the pad offers.",
     "Extras add to the score without consuming a legal ball (wide / no-ball) or consume one as appropriate; the ball-by-ball list labels each event."],
    ["TC-5.6", "Record a wicket: choose the dismissal type and the outgoing batter; send in the next batter.",
     "Wicket count increments, the batter's dismissal is stored with its type, the new batter appears on strike as appropriate."],
    ["TC-5.7", "Tap Undo several times after a mixed sequence (runs, extras, wicket).",
     "Each undo reverses exactly the last ball event - score, overs, strike and wicket count all revert correctly."],
    ["TC-5.8", "Bowl to the end of an over (6 legal balls).",
     "The New Bowler sheet appears listing eligible bowlers; picking one starts the next over and the new bowler is credited 0.1 ov."],
    ["TC-5.9", "At the over-end sheet, dismiss it WITHOUT picking a bowler (tap outside or back).",
     "An eligible bowler is auto-picked, the over is credited, and scoring continues - the sheet cannot leave the match stuck (regression)."],
    ["TC-5.10", "Exit a match mid-over at (say) 0.4 ov, then resume it; separately, resume a match that is exactly at an over start (X.0 ov).",
     "Mid-over resume opens straight into scoring; the X.0 ov case shows the bowler prompt once, which is dismissible - no freeze (regression)."],
    ["TC-5.11", "Score a boundary and pick a shot direction in the wagon-wheel prompt; then dismiss the prompt with the backdrop on the next ball.",
     "The wagon wheel records the direction; backdrop dismissal records no direction and does not block the next ball."],
    ["TC-5.12", "Press back from the scoring screen; choose Leave. Then reopen the match from Home.",
     "Leave confirm sheet appears first; after leaving, the match is still listed and resumable with every ball intact."],
    ["TC-5.13", "Rapidly tap run keys (10+ taps as fast as possible), mixing undo taps in.",
     "No frozen screen, no swallowed events, no double-counted runs; final score equals the intended sequence (regression)."],
    ["TC-5.14", "Finish the first innings (all out or overs done).",
     "Innings ends, second innings starts, and the chase target equals first-innings runs + 1."],
])

# ---- 6. Match detail & scorecard
story += h1_block(6, "Match detail and scorecard", [
    "Every match - live or completed - has a detail screen with the full scorecard: batting "
    "figures, bowling figures and the fall of wickets. From there a live match can be resumed "
    "directly. The back stack matters here: the detail screen can be reached from Home, from "
    "a tournament fixture or from the scoring screen's View Scorecard action, and back must "
    "always return to wherever it was opened from.",
])
story += case_table([
    ["TC-6.1", "Open the scorecard of the match you completed in chapter 5.",
     "Batting card shows runs, balls, 4s, 6s and dismissal per batter; bowling card shows overs (decimal), runs and wickets; fall of wickets listed."],
    ["TC-6.2", "From the detail screen of a live match, tap Resume Scoring.",
     "The scoring screen opens at the exact state (score, overs, batters, bowler) you left."],
    ["TC-6.3", "Open the same detail screen from Home, from a tournament fixture and from the scoring screen.",
     "The Android back button returns to the originating screen in every case."],
])

# ---- 7. Teams & players
story += h1_block(7, "Teams and players", [
    "The Teams tab manages rosters: create teams, add players with role, batting hand and "
    "bowling style, edit them later, and archive those who left. Tapping a player anywhere "
    "in the app opens the profile modal with career stats. The edit form had a data-"
    "corruption bug (editing player A leaked A's values into player B's editor); TC-7.3 is "
    "its regression case, and TC-7.5 verifies the new signature policy on the profile.",
])
story += case_table([
    ["TC-7.1", "Create a new team; add two players with full name, role, batting hand and bowling style.",
     "Team and players appear in the list immediately and are selectable in match setup."],
    ["TC-7.2", "Tap a player in the Teams list (and later in Stats).",
     "Profile modal opens showing identity, teams and career stats; Close (or back) dismisses it."],
    ["TC-7.3", "Edit player A (change nickname), close the editor, then open the editor for player B without closing the app.",
     "B's editor starts EMPTY - none of A's values are pre-filled; saving B does not corrupt A (regression)."],
    ["TC-7.4", "Archive a player.",
     "The player no longer appears in selection lists for new matches but remains in existing scorecards and stats."],
    ["TC-7.5", "Scroll the profile modal to its bottom.",
     "No developer attribution line anywhere in the modal - the signature exists only on the Settings screen (see TC-11.3)."],
])

# ---- 8. Tournaments
story += h1_block(8, "Tournaments and fixtures", [
    "Tournaments group teams into a points table with Net Run Rate and a fixture list, and "
    "matches can be started straight from a fixture. NRR follows the ICC convention: a team "
    "bowled out inside its quota is charged the full quota of overs. Play at least two short "
    "tournament matches so the table has real movement to verify.",
])
story += case_table([
    ["TC-8.1", "Create a tournament with four teams and 2-over matches.",
     "Tournament appears in the list with its teams and an empty points table and fixtures."],
    ["TC-8.2", "Complete two fixtures, including one where a side is bowled out early.",
     "Points table updates (P / W / L / Pts); NRR reflects the all-out rule - the bowled-out side is charged the FULL overs quota, not the balls actually faced."],
    ["TC-8.3", "Tap a fixture and start its match.",
     "Setup opens with both fixture teams pre-selected; the finished result is written back to the fixture and table."],
    ["TC-8.4", "Tap a completed tournament match.",
     "Its scorecard opens like any other match; back returns to the tournament."],
])

# ---- 9. Stats
story += h1_block(9, "Statistics", [
    "The Stats tab aggregates every completed match into leaderboards and the run-rate "
    "progression chart. Numbers must match what the scorecards actually recorded - if a "
    "leaderboard disagrees with the scorecard by even one run or one wicket, that is a Major "
    "finding. The tab is also a third entry point to player profiles.",
])
story += case_table([
    ["TC-9.1", "Compare the Most Runs and Most Wickets leaderboards against the scorecards you created in chapters 5 and 8.",
     "Totals per player match the scorecards exactly; the list is sorted descending."],
    ["TC-9.2", "Open the run-rate progression chart for a completed match.",
     "The chart renders both innings' run rate by over, with a readable legend and no clipped labels."],
    ["TC-9.3", "Tap a player name in a leaderboard.",
     "The player profile modal opens (same modal as the Teams tab)."],
])

# ---- 10. Data, sync & backup
story += h1_block(10, "Data, sync and backup", [
    "GullyScore keeps all data locally and can additionally sync through a cloud Sync Space "
    "shared by a code - the demo space for this pass is 2XMAY93M. Sync is pull-then-push on "
    "app start and after every scored ball; leaving a space keeps your local copy; deletes "
    "are recorded as tombstones so they propagate instead of silently resurrecting. The "
    "pagination and tombstone engines were reworked in 1.4.5, so give TC-10.4 to TC-10.6 a "
    "careful pass.",
])
story += case_table([
    ["TC-10.1", "Settings - Export All Data. Share / save the produced JSON file and open it.",
     "A single JSON file downloads (or is offered to your file app) containing matches, teams, players, tournaments and fixtures. It contains NO developer credit line."],
    ["TC-10.2", "After a wipe (chapter 11), Settings - Import the JSON exported in TC-10.1.",
     "Import restores exactly the exported state - match lists and stats match the pre-wipe values."],
    ["TC-10.3", "Settings - Sync Space - Join with code 2XMAY93M.",
     "Join succeeds; the sync indicator turns connected; the space's matches and teams appear locally."],
    ["TC-10.4", "Score one ball in a synced match, then check the same space from the web build (or a second device).",
     "The ball event is visible on the other client after its next sync - both devices agree on the score."],
    ["TC-10.5", "Settings - Sync Space - Leave, then restart the app.",
     "Local data stays on device; the indicator shows no space; no crash or data loss."],
    ["TC-10.6", "Re-join the same space and pull.",
     "All space data returns, including matches deleted while you were away (tombstones honoured - deleted rows STAY deleted)."],
])

# ---- 11. Settings & data control
story += h1_block(11, "Settings and data control", [
    "Settings owns theming, backup, sync and the Danger Zone. Wipe All Local Data is "
    "deliberately a two-step confirmation: it erases matches, teams, players, tournaments and "
    "fixtures and the active-match pointer, keeps user settings such as the theme, writes a "
    "marker so demo data is not re-seeded on the next start, and leaves any joined Sync Space "
    "FIRST so the wipe can never tombstone the shared cloud copy. Reset and Reload Demo Data "
    "clears that marker and reseeds.",
])
story += case_table([
    ["TC-11.1", "Switch the theme to Dark, then to System, restarting the app after each change.",
     "The chosen theme applies immediately and survives restarts; System follows the phone's dark mode."],
    ["TC-11.2", "In Dark theme look at the status bar icons; then switch to Light theme and look again.",
     "Dark theme: light (white) status bar icons; Light theme: dark icons - always readable against the header (new in this build)."],
    ["TC-11.3", "Search every screen for the developer signature (Designed and developed by ...): Settings, Help, FAQ, player profile, match screens, component gallery if reachable.",
     "The signature appears ONLY at the bottom of the Settings screen (new policy); the exported JSON (TC-10.1) has no credit either."],
    ["TC-11.4", "Settings - Danger Zone - Wipe All Local Data. Try Cancel first at the confirmation, then confirm for real.",
     "Cancel aborts with nothing deleted. Confirm wipes: match / team / player / tournament counts drop to zero; the theme setting itself is preserved."],
    ["TC-11.5", "After the wipe, force-stop and relaunch the app.",
     "Data stays empty - no demo re-seeding on restart (the wipe marker works)."],
    ["TC-11.6", "Settings - Reset and Reload Demo Data. Restart the app.",
     "Demo data reseeds immediately, the live demo match hero returns on Home, and the reseed survives the restart."],
    ["TC-11.7", "Look at the data counts on the Settings and wipe-confirmation screens with exactly 1 tournament and 1 match present.",
     "Singular / plural is correct: 1 tournament, 1 match - never 1 tournaments."],
])

# ---- 12. Android-specific
story += h1_block(12, "Android-specific checks (safe areas)", [
    "This build fixes the layout margins that Android 15+ edge-to-edge mode exposes: screens "
    "used to draw their headers under the status bar and their bottom controls under the "
    "gesture bar. Every screen must now inset correctly on both a gesture-navigation phone "
    "and, if you can switch it in system settings, a 3-button navigation phone. Walk every "
    "screen slowly for this chapter - it is the headline fix of Test 1.",
])
story += case_table([
    ["TC-12.1", "Visit every screen - Home, Match Setup, Scoring, Match Detail, Settings, Help, FAQ, Guide Tour, and each of the four tabs - on a phone with the status bar visible.",
     "Every screen's header and title sit fully BELOW the status bar; no text or button is clipped by or overlapping the clock / battery area (headline fix)."],
    ["TC-12.2", "With gesture navigation: check the bottom tab bar, the scoring run-key pad, and any bottom sheet (over-end bowler sheet, export sheet).",
     "Controls sit fully ABOVE the gesture bar; sheets keep readable clearance; nothing is half-covered by the system navigation area."],
    ["TC-12.3", "Switch the phone to 3-button navigation (System - Gestures - Navigation mode) and repeat TC-12.1 and TC-12.2 on Home and Scoring.",
     "Layouts inset correctly in navigation-button mode too - no overlap with the button bar."],
    ["TC-12.4", "Press the Android back button on every screen type once.",
     "Back always navigates one level up (or dismisses the topmost sheet / modal); it never exits the app from mid-flow except from Home, and the tour remembers completion (TC-3.4)."],
    ["TC-12.5", "While scoring, switch to another app, force-stop GullyScore from recents, then relaunch.",
     "The app boots back into Home with the live match intact; resuming shows every recorded ball."],
])

# ---- 14. Audience & Umpire access layer (new in 1.4.7)
story += h1_block(14, "Audience and umpire access", [
    "New in this build: inside a Sync Space every device starts in view-only <b>Audience "
    "mode</b>. The space's <b>umpire key</b> (16 hex characters) unlocks scoring and every "
    "edit as the umpire. Only the key's <b>salted</b> hash is stored or synced; the key itself "
    "is shown exactly once. Be aware of the honest scope: this is a deliberate deterrent against "
    "accidental or casual edits, not cryptographic security. You will need the second "
    "device / web build again for the two-device cases.",
])
story += case_table([
    ["TC-14.1", "On a fresh install with NO Sync Space joined: check Home, create a match, "
     "score a few balls, edit a team.",
     "Solo devices are never gated: no audience banner, no key prompt, everything works as in 1.4.6."],
    ["TC-14.2", "Create a NEW Sync Space on device A (Settings - Create New Sync Space).",
     "Right after the first sync the Umpire Access section shows the audience banner "
     "'Audience mode - view only' with the note that the space has no umpire key yet and a "
     "'Set Umpire Key' call to action."],
    ["TC-14.3", "With the key unset, browse every tab on the audience device: Home, Teams, "
     "Tournaments, Stats, a scorecard, FAQ, Help.",
     "All content is fully readable; the New Match bar is dimmed with 'Umpire key needed'; "
     "Teams/Tournaments add buttons are disabled with a reason; no crashes."],
    ["TC-14.4", "As the creator: tap Set Umpire Key. Type your name, keep the generated key, "
     "tap Set key and become umpire.",
     "The key is displayed exactly once in big monospace letters with a save-this warning "
     "and a copy affordance; after Done, the banner switches to 'Umpire: <your name>'."],
    ["TC-14.5", "On device B (web build or second phone): join the space with the code from "
     "TC-14.2, then enter the key from TC-14.4 with a different name.",
     "Device B flips to umpire mode with its own name; both devices now show a live "
     "'Umpire: <name>' chip on the in-progress match banner."],
    ["TC-14.6", "On device B: type a WRONG key four times (Settings - Enter Umpire Key).",
     "Each miss shows a friendly error with the tries-left count; after the fifth miss the "
     "input pauses for 30 seconds with a visible countdown (escalating if you keep trying)."],
    ["TC-14.7", "Enter the CORRECT key on device B, then tap Exit in the banner.",
     "Umpire mode unlocks; Exit returns the device to the audience banner. Both transitions "
     "appear in the activity log and the umpires list (active vs ended)."],
    ["TC-14.8", "Leave umpire mode on device B, enable 'Stay in umpire mode for 12 hours' in "
     "the key sheet, re-enter the key, then force-stop and relaunch the app.",
     "With the toggle ON the session survives the restart (banner still shows the umpire "
     "name). With the toggle OFF (default) a restart always lands back in audience mode."],
    ["TC-14.9", "As the umpire on device A: Settings - Change Umpire Key, set a new key.",
     "The new key is shown once; device A stays umpire. On device B (still umpire with the "
     "old key): pull to refresh / restart - the banner has dropped back to audience without "
     "any crash, because rotation invalidates other sessions."],
    ["TC-14.10", "Open Settings - Umpires List on both devices.",
     "Both show the same synced list: names, device model and tag, since-when, and "
     "Active/Ended status that matches who is currently umpire."],
    ["TC-14.11", "Enter the umpire key twice with the SAME name on two different devices "
     "(or change the name on one).",
     "The list shows both entries; a subtle warning flag appears on same-name entries that "
     "come from different device tags (accountability, not a block)."],
    ["TC-14.12", "As the umpire: score 3-4 balls (mix a FOUR, a wide, a wicket), undo one, "
     "then open Settings - Activity Log.",
     "Plain-sentence entries appear for every action ('... scored FOUR - over x.y', "
     "'... recorded a wide', '... took a wicket', '... undid the last ball'), grouped by "
     "match and day; corrections carry a subtle accent bar."],
    ["TC-14.13", "In the Activity Log: search for the umpire's name; toggle the Today, "
     "Corrections and Umpire changes chips; tap an entry.",
     "Search and each chip filter the list live; tapping an entry opens a before / after "
     "detail with device info and timestamp; empty and no-results states are friendly."],
    ["TC-14.14", "Open a COMPLETED match's detail screen as the umpire.",
     "The match shows 'Completed - read-only. Reopen (with a reason) to edit.'; the reopen "
     "sheet requires a reason; after reopening the match is live and editable again, and "
     "the reopen (with the typed reason) appears in the activity log."],
    ["TC-14.15", "As a viewer (audience device): try the reopen button on a completed match, "
     "and try importing a backup JSON in Settings.",
     "Both are blocked with a clear umpire-key message - no crash, no silent no-op."],
    ["TC-14.16", "Join the DEMO space 2XMAY93M (created before this feature) on a device "
     "that has never joined it.",
     "The space opens in audience mode with the no-key-yet prompt: pre-1.4.7 spaces are "
     "handled gracefully and the first person to set a key wins."],
    ["TC-14.17", "On a fresh space with no key yet: open Set Umpire Key, replace the "
     "generated key with 0123456789abcdef and tap Set key; then try eeeeeeeeeeeeeeee.",
     "Both are rejected with 'That key is too easy to guess' - nothing is stored, the sheet "
     "stays open, and a normal generated key still works right after (weak-key rejection: "
     "tiled patterns, the hex ladder, repeated characters)."],
    ["TC-14.18", "ONLY if you have a space whose key was SET WITH BUILD 1.4.7-test-2: "
     "update that device to this build (do NOT change the key first) and enter the SAME key.",
     "The same key still unlocks (old unsalted hashes are accepted), and the first "
     "successful entry logs 'Upgraded this space's key protection (new app version)' in the "
     "activity log - the automatic migration to the salted scheme. Mark N/A if no test-2 "
     "space exists."],
    ["TC-14.19", "On the no-key prompt of an old space (TC-14.16), read the banner and the "
     "set-key sheet text, and check the FAQ for 'older app version'.",
     "All three say the space CREATOR should set the key first, before sharing the app "
     "update with the group (whoever sets it first owns it)."],
    ["TC-14.20", "As the umpire: tap Exit in the banner, then Enter Umpire Key again. Look at "
     "the name field, edit it to a different name, and unlock with the same key.",
     "The name field is PREFILLED with the last name used on this phone but fully editable "
     "(a required, typed field every time); after unlocking, the badge shows the EDITED name. "
     "The name is never reused silently - you always see it before unlocking."],
    ["TC-14.21", "While umpire: tap Switch on the umpire badge (Home or Settings). Try tapping "
     "Hand over with an empty name, then type the new person's name and hand over.",
     "The sheet asks for the new name ONLY - no key field. Empty name never hands over "
     "(the button stays inert). After the handover the badge flips to the new name without "
     "re-entering the key; a same-name handover is refused with a friendly message."],
    ["TC-14.22", "After TC-14.21: open Settings - Activity Log, then Settings - Umpires List.",
     "The log shows the handover as a plain sentence ('Rahul handed over to Amit'); the "
     "umpires list shows BOTH people - the previous umpire's entry marked Ended and the new "
     "one Active, both with the same device tag and model."],
    ["TC-14.23", "Turn ON 'Stay in umpire mode for 12 hours' while entering the key, unlock, "
     "then force-stop and relaunch the app. Repeat from a NOT-you point of view: read the "
     "badge on Home.",
     "After the restart the session survives with the RIGHT name on the badge ('Umpire: <name> "
     "- stays on for 12h'), and a visible 'Not you? Switch umpire' link sits under the badge "
     "so a passed-around phone cannot quietly log edits under the wrong person."],
])

# ---- 15. Review-round fixes (new in Test 4)
story += h1_block(15, "Review-round fixes (restore, retiring, short squads, wording)", [
    "Test 4 is a full audit of every button-to-storage chain on top of Test 3. The cases "
    "below verify the fixes that audit found: restore paths that silently did nothing (or "
    "deleted data), retiring the non-striker replacing the wrong batter, short squads "
    "stranding a dismissed batter at the crease, stale profile labels, and wording "
    "regressions in the log and ball log. Run them on a build with demo data reset "
    "(Settings - Reset & Reload Demo Data).",
])
story += case_table([
    ["TC-15.1", "Stats tab: tap Rohit Shinde (a batsman), open his card, switch to the "
     "Milestones tab, and tap Archive Player. Reopen his card.",
     "The card shows a Restore Player button (archived, not deleted - he has match "
     "history). Tapping it restores him: reopening the card shows Archive Player again, "
     "and he is back in every list. A batsman's card also reads 'Batter' (not "
     "'All-Rounder') with his real bowling style."],
    ["TC-15.2", "Teams tab: open Marine Drive CC, tap Archive Team.",
     "The team disappears from the active list and a new 'Archived Teams' section at the "
     "bottom lists it with a Restore button. Restore returns it to the active list and the "
     "section disappears (archiving is reversible from the UI now)."],
    ["TC-15.3", "In a live match, tap W, choose Retired Hurt, and select the NON-STRIKER as "
     "the batter who is retiring, then pick the replacement and confirm.",
     "The sheet first asks WHICH batter is retiring (Striker / Non-Striker buttons). After "
     "confirming, the crease shows the striker unchanged and the replacement at the "
     "non-striker end; the retired batter can come back later. The old flow always "
     "dismissed the striker - that must not happen."],
    ["TC-15.4", "Create a match with a team that has only 7 registered players while Players "
     "per side is set to 11. Score until the 6th wicket falls (pick any replacements until "
     "none are left).",
     "The innings ends as ALL OUT at 6 wickets - a 7-player side in an 11-a-side match "
     "cannot lose more wickets than it has players. No dismissed batter is left stranded "
     "at the crease, and if the chase math allows it the 'won by N wickets' margin counts "
     "only wickets the side could actually have lost."],
    ["TC-15.5", "Stats tab: tap a bowler's card, then a wicketkeeper's; then edit a player "
     "and open the Role and Bowling Style choices.",
     "Every card shows the player's real role and bowling style in plain words (Bowler, "
     "Wicketkeeper, Off Spin, Slow Left-arm...) - no raw codes, no 'All-Rounder' for "
     "batsmen, and the edit form's chips mark the player's CURRENT values as selected "
     "(they used to show nothing selected and could save invalid values)."],
    ["TC-15.6", "After a Switch-umpire handover (TC-14.21): open Settings - Activity Log, "
     "then tap the 'Umpire changes' filter chip.",
     "The handover row reads as a plain sentence ('<old> handed over to <new>') with no "
     "duplicated name in front, and it stays visible under the Umpire changes filter "
     "(handovers used to be missing from that filter entirely)."],
    ["TC-15.7", "In a live match: open the More menu, tap the Ball Log, and read the over "
     "labels of the first over's balls.",
     "The first over's balls read 'Over 1.1' through 'Over 1.6' (they used to read "
     "'Over 0.1-0.6'); the same 1-based numbering shows on the match detail commentary "
     "tab."],
])

# ---- 16. Responsive layout hardening (new in Test 6)
story += h1_block(16, "Responsive layout (small phones, big fonts, tablets, web)", [
    "Test 6 makes the layout adapt instead of overflow. The web build was probed "
    "automatically at 320, 360, 412, 768 and 1280 pixel widths across fourteen screen "
    "states (home, live scoring, wicket sheet, exit sheet, teams, tournaments, stats, "
    "settings, help, match detail, scorecard, match setup) with zero overflow and zero "
    "console errors; the cases below confirm the same on real hardware, including system "
    "font scaling which the automated probe cannot set. A phone with a small screen "
    "(under 360 dp wide, e.g. a Galaxy A01 / Redmi A-series or similar) and one with the "
    "system font set to Largest are the ideal devices for this chapter.",
])
story += case_table([
    ["TC-16.1", "On the smallest phone available: Tournaments tab - open the demo "
     "tournament and look at the sub-tab row (Fixtures / Points Table / Predictor & NRR / "
     "Leaderboard).",
     "All four sub-tabs are fully visible and tappable - the row wraps onto a second line "
     "if needed instead of running off the screen (the Leaderboard tab used to be cut "
     "off and unreachable below 360 dp). Same check on the match detail tabs (Summary / "
     "Scorecard / Commentary / Analysis)."],
    ["TC-16.2", "Teams tab: open a team and rename it (or create one) with a very long name, "
     "e.g. 'Shivaji Park Warriors Sunday Evening Regulars XI'. View it on Home, Teams and "
     "in a live match header.",
     "Everywhere the long name shrinks with an ellipsis (or middle-ellipsis) and the score, "
     "badges and buttons next to it stay fully visible - nothing is pushed off the edge "
     "and no row scrolls sideways on its own."],
    ["TC-16.3", "System Settings - Display - Font size: set to Largest (and Display size to "
     "Largest if the phone offers it). Open a live match and the score odometer, run "
     "keys (0-6), WICKET and More Actions buttons.",
     "Text grows but stays inside its row and inside the screen: the odometer clamps "
     "around 1.6x, run keys around 1.4x, every button remains tappable and no horizontal "
     "cut-off appears on any scoring row."],
    ["TC-16.4", "With the big font still on: Home, Teams, Tournaments, Stats, Settings and "
     "Help tabs, top to bottom on the smallest phone.",
     "No control is cut off at the left or right edge; rows wrap or truncate with ellipsis. "
     "Every button remains reachable by scrolling the page vertically only."],
    ["TC-16.5", "In a live match on the smallest phone: open the WICKET sheet and scroll its "
     "dismissal-type grid, then open the Exit sheet and the More Actions sheet.",
     "All sheets open full-width, every option (all ten dismissal types, Leave / Stay, "
     "penalty runs, undo) is visible and tappable; the grab handle and Close button stay "
     "within reach. Nothing extends past the screen edge."],
    ["TC-16.6", "Match setup (New Match) on the smallest phone with the big font: walk the "
     "whole form - team pickers, overs and players-per-side steppers, batting-first "
     "choice, rule toggles - and start a match.",
     "Every stepper, picker row and toggle fits its row; labels truncate instead of "
     "overlapping their values; the Start button stays fully visible and the match starts "
     "normally."],
    ["TC-16.7", "Tablet, foldable (unfolded) or desktop web build (the release also serves a "
     "web version): open the app at a width of roughly 700 pixels or more.",
     "The app renders as a centred phone-width column (max 620 px) with the theme "
     "background letterboxing the sides - sheets and dialogs centre the same way. Nothing "
     "stretches edge-to-edge or misaligns."],
])

# ---- 17. Roster wizard, team management and multi-team players (new in Test 6)
story += h1_block(17, "Roster wizard, team management and multi-team players", [
    "Test 6 is a roster (Teams and Players) round driven by tester feedback. Creating a "
    "team used to dead-end - the sheet closed and the fresh team had no squad, no captain "
    "and no customization options anywhere. Team members had no management surface, the "
    "Add Player form's team picker kept only the last team tapped (so a multi-team pick "
    "silently lost every earlier choice), and the player profile's five sub-tabs were "
    "clipped mid-word on phones. All of that is reworked: creation now opens a manage "
    "sheet (wizard step 2) where squad, captain and team identity are edited in place, "
    "players can join several teams at once, and the profile tab bar wraps.",
])
story += case_table([
    ["TC-17.1", "Teams tab: tap the New Team button, fill a name (e.g. 'Worli Chargers') "
     "and tap Save Team.",
     "The create sheet closes and the new team's manage sheet opens immediately with a "
     "'Team created!' banner, the squad section and an Add Players to Squad chip row - "
     "no dead end back on the list."],
    ["TC-17.2", "Still on the fresh team's sheet (empty squad): read the Squad Members "
     "section, then tap two or three player chips in Add Players to Squad in quick "
     "succession.",
     "The empty state explains what to do next, and every tapped chip moves the player "
     "into the squad - the counter in the header updates for each one. Quick back-to-back "
     "taps must not lose members (rapid taps used to clobber each other via a stale "
     "snapshot)."],
    ["TC-17.3", "In the manage sheet: tap Make Captain on one squad member, then Remove "
     "on the captain.",
     "Make Captain sets the (C) badge and the header line reads 'Captain: <name>'. "
     "Removing the captain clears the captain line back to 'None' - the team card never "
     "shows a ghost captain."],
    ["TC-17.4", "Tap Edit Team Details, change the name and short name, pick a different "
     "color swatch, then Save Team Changes.",
     "The sheet header, monogram swatch and the team card on the list all show the new "
     "name/short/color immediately; reopening the sheet keeps the edits."],
    ["TC-17.5", "Players tab: tap New Player, fill a name, tap TWO team chips in Add to "
     "Teams (Optional), then Save Player.",
     "Both chips stay selected (accent border) and a hint reads 'Joining 2 teams at "
     "once.' After saving, opening both teams' manage sheets shows the player in both "
     "squads - a player can turn out for several teams (Sunday club + office league)."],
    ["TC-17.6", "Teams tab: check the button labels - the header button and the trailing "
     "label on each team card.",
     "The header reads New Team / New Player (not the bare 'Team'/'Player'), and each "
     "team card offers Manage (it opens the management sheet, not just a view)."],
    ["TC-17.7", "Open any player's profile on the smallest phone (or with the system font "
     "at Largest) and look at the sub-tab row: Overview / Batting / Bowling / Matches / "
     "Milestones.",
     "All five tab labels are fully visible - the row wraps onto a second line instead "
     "of clipping mid-word ('Mil…' / 'Mat…'). Every tab is tappable."],
    ["TC-17.8", "On the smallest phone: open a player profile whose name is long, with "
     "the system font at Largest.",
     "The name block wraps cleanly under the pencil edit button (which stays pinned to "
     "the top corner); the role / batting-hand / bowling-style line wraps at item "
     "boundaries with its bullet separators, and the MVP card's Bat / Bowl / Field "
     "stats each keep label and number on one line."],
    ["TC-17.9", "With the umpire key set and the device in audience mode (or a second "
     "audience device): open a team's manage sheet.",
     "The squad list is readable, but Add Players to Squad, Make Captain, Remove and "
     "Edit Team Details are not offered - audience devices cannot modify rosters."],
])

# ---- 13. Regression list & sign-off
story += h1_block(13, "Regression checklist and sign-off", [
    "These are the specific defects fixed in 1.4.3 through 1.4.6 that this pass must "
    "explicitly confirm are still fixed. Each row points at the case that covers it - run "
    "those cases even if you shorten the rest of the pass. When you are done, fill in the "
    "summary table with the number of passes and failures per chapter, add your device "
    "details, and send the plan back together with any bug reports.",
])
story += info_table(
    ["Fixed defect", "Symptom before the fix", "Covered by"],
    [
        ["Scoring screen freeze (rapid taps)", "Fast tapping on run keys could swallow events and leave the screen hung", "TC-5.13"],
        ["Resume at over start", "Resuming a match at X.0 ov hung on the bowler prompt", "TC-5.10"],
        ["Over-end sheet trap", "Dismissing the bowler sheet without a pick could stall the over", "TC-5.9"],
        ["Stale toss selection", "Changing the toss winner batted a foreign squad", "TC-5.2"],
        ["Cross-player edit leak", "Player A's edit form pre-filled into player B and could corrupt B on save", "TC-7.3"],
        ["Sync pull pagination", "Joining a space with more than 1000 rows silently dropped the tail", "TC-10.3 / TC-10.6"],
        ["Delete tombstones", "Deletes recorded as pushed before the push succeeded, resurrecting rows on other devices", "TC-10.6"],
        ["Layout under system bars", "Headers under the status bar, bottom controls under the gesture bar", "Chapter 12"],
        ["Signature everywhere", "Developer attribution shown on Help, profile and gallery screens", "TC-7.5 / TC-11.3"],
        ["Audience write leak", "A stale screen or deep link could write while in audience mode", "TC-14.3 / TC-14.15"],
        ["Auto-complete on viewer", "A viewer's device could drive innings transitions of a pulled live match", "TC-14.3 / TC-14.9"],
        ["Restore buttons did nothing", "The Restore action re-archived (no-op) or permanently deleted the player/team", "TC-15.1 / TC-15.2"],
        ["Retiring the non-striker", "Retired hurt/out always dismissed the striker - wrong batter replaced at the crease", "TC-15.3"],
        ["Short-squad stranded batter", "A side with fewer players than the format left a dismissed batter credited with further balls", "TC-15.4"],
        ["Mangled handover sentence", "The log prefixed the actor to the sentence and the Umpire-changes filter hid handovers", "TC-15.6"],
        ["Team creation dead end", "Creating a team closed the sheet with no squad, captain or customization path anywhere", "TC-17.1"],
        ["Multi-team pick silently dropped", "The Add Player team picker kept only the LAST team tapped", "TC-17.5"],
        ["Profile tabs clipped", "The five profile sub-tabs were cut mid-word on phones with no scroll affordance", "TC-17.7"],
    ],
    [0.30, 0.48, 0.22])
story.append(Paragraph("Test pass summary - fill in after the pass", S["h2"]))
story += info_table(
    ["Chapter", "Cases", "Pass", "Fail", "Notes"],
    [
        ["2. Environment and installation", "4", "", "", ""],
        ["3. Onboarding (tour, FAQ, help)", "8", "", "", ""],
        ["4. Home and matches", "7", "", "", ""],
        ["5. Match setup and live scoring", "14", "", "", ""],
        ["6. Match detail and scorecard", "3", "", "", ""],
        ["7. Teams and players", "5", "", "", ""],
        ["8. Tournaments and fixtures", "4", "", "", ""],
        ["9. Statistics", "3", "", "", ""],
        ["10. Data, sync and backup", "6", "", "", ""],
        ["11. Settings and data control", "7", "", "", ""],
        ["12. Android safe areas", "5", "", "", ""],
        ["14. Audience and umpire access", "23", "", "", ""],
        ["15. Review-round fixes", "7", "", "", ""],
        ["16. Responsive layout", "7", "", "", ""],
        ["17. Roster wizard, team management, multi-team", "9", "", "", ""],
        ["Total", "112", "", "", ""],
    ],
    [0.40, 0.12, 0.12, 0.12, 0.24])
story.append(Paragraph(
    "Tester: ______________________    Device: ______________________    "
    "Android version: ____________    Date: ______________", S["note"]))
story.append(Spacer(1, 6))
story.append(Paragraph(
    "Overall verdict:   [   ] Pass - no Blockers, ship it      "
    "[   ] Pass with issues - list Minors      [   ] Fail - see bug reports", S["note"]))

# ================================================================ build
doc = TocDocTemplate(
    OUT, pagesize=A4,
    leftMargin=MARGIN, rightMargin=MARGIN,
    topMargin=TOP_MARGIN, bottomMargin=BOTTOM_MARGIN,
    title=DOC_TITLE, author="Z.ai", creator="Z.ai",
    subject="Manual functional test plan for GullyScore 1.4.7 release Test 6",
)
doc.multiBuild(story)
print("body pdf written:", OUT)
