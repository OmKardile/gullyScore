#!/usr/bin/env python3
"""Create the v1.4.7-test-5 GitHub release (prerelease) with APK + PDFs.

Run AFTER: the APK is built to download/GullyScore-RN-1.4.7-test-5.apk
(versionName 1.4.7, versionCode 10) and both Test 5 PDFs exist.
Requires a fresh GitHub PAT at /tmp/.ghpat (repo scope) — delete it after.
If /tmp/.ghpat is missing, writes the release notes to
download/GullyScore-1.4.7-test5-release-notes.md instead (no upload).
"""
import hashlib
import json
import os
import sys
import urllib.error
import urllib.request

REPO = "OmKardile/gullyScore"
APK = "/home/z/my-project/download/GullyScore-RN-1.4.7-test-5.apk"
PDF = "/home/z/my-project/download/GullyScore-1.4.7-Test5-Functional-Test-Plan.pdf"
PDF2 = "/home/z/my-project/download/GullyScore-1.4.7-Test5-Real-Phone-Testing.pdf"
SHA256_FILE = "/tmp/test5_apk_sha256.txt"
NOTES = "/home/z/my-project/download/GullyScore-1.4.7-test5-release-notes.md"

TAG = "v1.4.7-test-5"
NAME = "GullyScore 1.4.7 — responsive/layout hardening — Test 5"
TOKEN = None


def body_text(sha: str) -> str:
    return f"""Test build **1.4.7 - Test 5** (tag `{TAG}`) for the QA tester pass.

**Prerelease** — the stable Latest release remains [v1.4.6](https://github.com/OmKardile/gullyScore/releases/tag/v1.4.6).

## What this build is
A full **responsive / layout hardening** round on top of Test 4. Every
screen was probed automatically at five viewport widths (320 / 360 / 412 /
768 / 1280 px) across fourteen screen states, and the layout now adapts
instead of overflowing. No behaviour changes — layout only (plus
versionCode 10).

### Layout fixes
- **Segmented tab rows wrap** — the fourth Tournaments sub-tab
  ("Leaderboard") was cut off to ~3px and unreachable on phones under
  ~360dp; every segmented control (tournament sub-tabs, match-detail
  tabs, chart period pickers) now wraps to a second line when needed and
  never clips.
- **Long names truncate cleanly** — home match cards, the live-scoring
  header, team rows, player rows and scorecard rows: the name flexes
  with an ellipsis (middle-ellipsis where the end matters) and the
  score, badges and buttons next to it stay fully visible. Long team
  names used to push scores off-screen.
- **Font scaling clamped where it matters** — the score odometer and its
  runs/wickets numerals clamp around 1.6x, the run keys around 1.4x, so
  the system font at Largest cannot blow the scoring pad apart.
- **Tablet / desktop-web letterbox shell** — above 620px the app renders
  as a centred phone-width column with the theme background letterboxing
  the sides; bottom sheets and dialogs centre the same way. The web
  build now reads as a deliberate app column instead of stretched rows.
- **Scoring header hardened** — back button and action icons are pinned
  (flexShrink 0) while the match title truncates, so the header can no
  longer overflow on long team names at narrow widths.

## ⚠️ Before you update a shared scoring group
This build is **debug-signed**: Android refuses it as an in-place update
over release 1.4.5 / 1.4.6 — **uninstall the old version first**. Matches
in a Sync Space come back after re-joining; local-only matches are lost,
so **sync or export before uninstalling**. Spaces, umpire keys and the
umpires list from earlier 1.4.7 test builds keep working unchanged
(same schema, no migration).

## For the tester
- **[Functional test plan PDF](https://github.com/OmKardile/gullyScore/releases/download/{TAG}/GullyScore-1.4.7-Test5-Functional-Test-Plan.pdf)** — 103 numbered test cases across 16 chapters. Chapter 16 is the new responsive chapter (TC-16.1 – TC-16.7: smallest-phone sweep, big-font sweep, sheets, match setup, tablet/web column).
- **[Real-phone testing checklist PDF](https://github.com/OmKardile/gullyScore/releases/download/{TAG}/GullyScore-1.4.7-Test5-Real-Phone-Testing.pdf)** — 19 cases that need real phone hardware: the two-phone umpire/log sync set from Test 4 plus the new responsive hardware checks (RP-17 smallest-phone sweep, RP-18 largest-font sweep, RP-19 tablet/foldable/web column).
- Demo Sync Space code for chapter 10: `2XMAY93M`.

## Verification
- **Multi-viewport responsive probe** (`scripts/probe_responsive.js`,
  headless Chromium): 5 widths × 14 screen states — home, live scoring,
  wicket sheet, exit sheet, Teams, Tournaments, Stats, Settings, Help,
  match detail, scorecard, match setup — plus the letterbox check at
  768/1280. **Zero horizontal overflow, zero clipped controls, zero
  console/page errors** on this exact source revision.
- Automated E2E suite (web): **136/136** on this exact source revision
  (E2E throwaway spaces are named `ZZ-E2E-THROWAWAY …` — safe to
  bulk-delete in the backend dashboard).
- Engine: 8-case squad-aware all-out replay suite
  (`scripts/test_shortside_engine.ts`) — 8/8.
- TypeScript strict (`tsc --noEmit`): clean.
- APK: `GullyScore-RN-1.4.7-test-5.apk` — versionCode 10, arm64-v8a,
  R8-minified, debug-signed (release keystore not present in the sandbox),
  SHA-256 `{sha}`.
"""


def api(method, url, payload=None, raw=None, ctype="application/json"):
    data = raw if raw is not None else (json.dumps(payload).encode() if payload is not None else None)
    req = urllib.request.Request(url, data=data, method=method)
    req.add_header("Authorization", f"Bearer {TOKEN}")
    req.add_header("Accept", "application/vnd.github+json")
    req.add_header("User-Agent", "gullyscore-release")
    if ctype:
        req.add_header("Content-Type", ctype)
    with urllib.request.urlopen(req) as r:
        body = r.read()
        if ctype == "application/json" or url.startswith("https://uploads.github.com"):
            return r.status, json.loads(body) if body else None
        return r.status, body


def upload(rid, path, name, mime):
    with open(path, "rb") as f:
        blob = f.read()
    url = f"https://uploads.github.com/repos/{REPO}/releases/{rid}/assets?name={name}"
    try:
        _, up = api("POST", url, raw=blob, ctype=mime)
    except urllib.error.HTTPError as e:
        print("ASSET UPLOAD FAILED", name, e.code, e.read().decode()[:400])
        sys.exit(1)
    print(f"asset uploaded: {up['name']} | {up['size']} bytes | {up['browser_download_url']}")


def main():
    if not os.path.isfile(APK):
        print("APK not built yet:", APK)
        sys.exit(1)
    sha = hashlib.sha256(open(APK, "rb").read()).hexdigest()
    open(SHA256_FILE, "w").write(sha)
    notes = body_text(sha)
    with open(NOTES, "w") as f:
        f.write(f"# {NAME}\n\n" + notes)
    print("release notes written:", NOTES)

    if not os.path.isfile("/tmp/.ghpat"):
        print("no /tmp/.ghpat — skipping GitHub upload (notes + assets are in download/)")
        return
    global TOKEN
    TOKEN = open("/tmp/.ghpat").read().strip()

    status, rels = api("GET", f"https://api.github.com/repos/{REPO}/releases?per_page=30")
    rel = next((r for r in rels if r["tag_name"] == TAG), None)
    if rel is None:
        payload = {
            "tag_name": TAG,
            "target_commitish": "main",
            "name": NAME,
            "body": notes,
            "draft": False,
            "prerelease": True,
            "make_latest": "false",
        }
        try:
            _, rel = api("POST", f"https://api.github.com/repos/{REPO}/releases", payload)
        except urllib.error.HTTPError as e:
            print("RELEASE CREATE FAILED", e.code, e.read().decode()[:400])
            sys.exit(1)
        print(f"release created: {rel['id']} | {rel['html_url']}")
    else:
        print(f"release exists: {rel['id']} | {rel['html_url']}")
    rid = rel["id"]

    have = {a["name"] for a in rel["assets"]}
    if "GullyScore-RN-1.4.7-test-5.apk" not in have:
        upload(rid, APK, "GullyScore-RN-1.4.7-test-5.apk", "application/vnd.android.package-archive")
    else:
        print("apk already attached")
    if "GullyScore-1.4.7-Test5-Functional-Test-Plan.pdf" not in have:
        upload(rid, PDF, "GullyScore-1.4.7-Test5-Functional-Test-Plan.pdf", "application/pdf")
    else:
        print("plan pdf already attached")
    if "GullyScore-1.4.7-Test5-Real-Phone-Testing.pdf" not in have:
        upload(rid, PDF2, "GullyScore-1.4.7-Test5-Real-Phone-Testing.pdf", "application/pdf")
    else:
        print("real-phone pdf already attached")
    print("DONE — delete /tmp/.ghpat now.")


if __name__ == "__main__":
    main()
