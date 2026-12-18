#!/usr/bin/env python3
"""Programmatic layout verification for the quotation PDF.

Checks (no image input needed):
  1. Fonts used by every visible text span (Helvetica must not render anything)
  2. Span bboxes inside the symmetric margins (no overflow past content edge)
  3. Vertical overlap between text spans from different blocks (collisions)
  4. Per-page content map + last-page fill ratio
  5. Required content present (amounts, extra-charges rule, quote metadata)
"""
import fitz  # pymupdf

PDF = '/home/z/my-project/download/Quotation_GS-2026-11-001.pdf'
MARGIN = 0.9 * 72  # 0.9 inch, symmetric left/right
TOL = 2.0

doc = fitz.open(PDF)
print('pages:', doc.page_count)
problems = []

required = [
    'QUOTATION', 'GS/2026-11/001', '19 November 2026', '19 December 2026',
    'Omkar Kardile', 'GullyScore', '10,000.00', '₹ 10,000.00',
    'Rupees Ten Thousand Only', 'Other Charges', 'Extra - at actuals',
    'Terms & Conditions', 'Accepted by (Client)',
]

for pno, page in enumerate(doc, 1):
    W, H = page.rect.width, page.rect.height
    d = page.get_text('dict')
    spans = []
    fonts_on_page = set()
    for block in d['blocks']:
        if block['type'] != 0:
            continue
        for line in block['lines']:
            for span in line['spans']:
                if not span['text'].strip():
                    continue
                fonts_on_page.add(span['font'])
                spans.append(span)
    print(f'--- page {pno} ---')
    print('  fonts rendering text:', sorted(fonts_on_page))
    if any('Helvetica' in f for f in fonts_on_page):
        problems.append(f'page {pno}: Helvetica renders visible text')
    # overflow: span bbox must sit within [MARGIN-TOL, W-MARGIN+TOL]
    for s in spans:
        x0, y0, x1, y1 = s['bbox']
        if x0 < MARGIN - TOL or x1 > W - MARGIN + TOL:
            problems.append(
                f"page {pno}: span outside margins: {s['text'][:40]!r} x0={x0:.1f} x1={x1:.1f}")
    # collisions: spans from different blocks overlapping vertically AND horizontally
    for i in range(len(spans)):
        for j in range(i + 1, len(spans)):
            a, b = spans[i]['bbox'], spans[j]['bbox']
            ox = min(a[2], b[2]) - max(a[0], b[0])
            oy = min(a[3], b[3]) - max(a[1], b[1])
            if ox > 3 and oy > 3:
                problems.append(
                    f"page {pno}: overlapping spans: {spans[i]['text'][:24]!r} / {spans[j]['text'][:24]!r}")
    # content extent / fill (exclude the footer band below y=785)
    content = [s for s in spans if s['bbox'][1] < 785]
    if content:
        top = min(s['bbox'][1] for s in content)
        bottom = max(s['bbox'][3] for s in content)
        used = (bottom - top) / (H - 2 * MARGIN)
        print(f'  spans: {len(spans)} ({len(content)} content), span {top:.0f}..{bottom:.0f} of {H:.0f}, content usage {used*100:.0f}%')
        if pno == doc.page_count and used < 0.4:
            problems.append(f'last page fill ratio {used*100:.0f}% < 40%')
        if pno == doc.page_count and len(content) < 10:
            problems.append(f'last page is nearly empty: only {len(content)} content spans')
        first_texts = [s['text'] for s in sorted(spans, key=lambda s: (s['bbox'][1], s['bbox'][0]))][:6]
        print('  first lines:', ' | '.join(first_texts[:4]))
        last_texts = [s['text'] for s in sorted(spans, key=lambda s: s['bbox'][1])][-4:]
        print('  last lines:', ' | '.join(last_texts))

# vector drawing count on page 1 (fill-in rules + table grids + accent rule)
for pno in range(doc.page_count):
    n_draw = len(doc[pno].get_drawings())
    print(f'page {pno+1}: vector drawings: {n_draw}')

full_text = '\n'.join(doc[p].get_text() for p in range(doc.page_count))
print('--- required content ---')
for r in required:
    ok = r in full_text
    print(('  OK  ' if ok else '  MISS'), r)
    if not ok:
        problems.append(f'missing required content: {r}')
for bad in ['TODO', 'XXX', 'undefined', 'NaN', '\u3010']:
    if bad in full_text:
        problems.append(f'leftover placeholder marker: {bad}')

print('--- verdict ---')
if problems:
    print('PROBLEMS:')
    for p in problems:
        print(' -', p)
else:
    print('ALL CHECKS PASSED')
