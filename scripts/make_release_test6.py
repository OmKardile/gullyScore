#!/usr/bin/env python3
"""Create the v1.4.7-test-6 GitHub release (prerelease) with APK + PDFs.

Run AFTER: the APK is built to download/GullyScore-RN-1.4.7-test-6.apk
(versionName 1.4.7, versionCode 11) and both Test 6 PDFs exist.
Requires a fresh GitHub PAT at /tmp/.ghpat (repo scope) — delete it after.
If /tmp/.ghpat is missing, writes the release notes to
download/GullyScore-1.4.7-test6-release-notes.md instead (no upload).
"""
import hashlib
import json
import os
import sys
import urllib.error
import urllib.request

REPO = "OmKardile/gullyScore"
APK = "/home/z/my-project/download/GullyScore-RN-1.4.7-test-6.apk"
PDF = "/home/z/my-project/download/GullyScore-1.4.7-Test6-Functional-Test-Plan.pdf"
PDF2 = "/home/z/my-project/download/GullyScore-1.4.7-Test6-Real-Phone-Testing.pdf"
SHA256_FILE = "/tmp/test6_apk_sha256.txt"
NOTES = "/home/z/my-project/download/GullyScore-1.4.7-test6-release-notes.md"

TAG = "v1.4.7-test-6"
NAME = "GullyScore 1.4.7 — roster wizard & team management — Test 6"
TOKEN = None


def body_text(sha: str) -> str:
    return f"""Test build **1.4.7 - Test 6** (tag `{TAG}`) for the QA tester pass.

**Prerelease** — the stable Latest release remains [v1.4.6](https://github.com/OmKardile/gullyScore/releases/tag/v1.4.6).

## What this build is
A **roster (Teams & Players) UX round** on top of Test 5, driven by tester
feedback: the player profile's sub-tab bar clipped its tabs on phones,
creating a team dead-ended with no customization options or wizard, team
members had no management surface, and the Add Player form's team picker
silently kept only the last team tapped.

### Team wizard & management
- **Creating a team opens its manage sheet immediately** (wizard step 2):
  a "Team created!" banner, the squad section and an "Add Players to
  Squad" chip row — no dead end back on the list.
- **Squad management in-sheet**: tap chips to add players, Remove to take
  them out, Make Captain per member (removing a captain clears the line —
  no ghost captains). A player can be on as many teams as you like.
- **Edit Team Details**: rename, change the short name / monogram and the
  colour accent after creation.

### Add Player
- **Multi-team selection** — "Add to Teams (Optional)" chips toggle
  independently, a hint shows how many teams the player is joining, and
  every selected squad gets the player. The old single-select dropped all
  but the last team tapped.
- **Button naming sweep** — the roster header buttons read New Team / New
  Player, team rows offer **Manage** (they open the management sheet).

### Layout (the reported clipped tab bar)
- The player profile's five sub-tabs (Overview / Batting / Bowling /
  Matches / Milestones) **wrap to a second row** instead of clipping
  mid-word ("Mil…") with no scroll affordance.
- Profile header hardening: the name block wraps under the pinned edit
  button, role / batting-hand / bowling-style separators stay with their
  items, and the MVP card's Bat / Bowl / Field stats never tear label from
  number.
- **Rapid-tap fix**: quick back-to-back taps on different squad chips used
  to clobber each other (both handlers read the same pre-tap snapshot);
  handlers now re-read the live record.

## ⚠️ Before you update a shared scoring group
This build is **debug-signed**: Android refuses it as an in-place update
over release 1.4.5 / 1.4.6 — **uninstall the old version first**. Matches
in a Sync Space come back after re-joining; local-only matches are lost,
so **sync or export before uninstalling**. Spaces, umpire keys and the
umpires list from earlier 1.4.7 test builds keep working unchanged
(same schema, no migration).

## For the tester
- **[Functional test plan PDF](https://github.com/OmKardile/gullyScore/releases/download/{TAG}/GullyScore-1.4.7-Test6-Functional-Test-Plan.pdf)** — 112 numbered test cases across 17 chapters. Chapter 17 is new (TC-17.1 – TC-17.9: team wizard, squad/captain management, team details editing, multi-team players, button naming, profile tab wrap, audience gating).
- **[Real-phone testing checklist PDF](https://github.com/OmKardile/gullyScore/releases/download/{TAG}/GullyScore-1.4.7-Test6-Real-Phone-Testing.pdf)** — 20 hardware cases; RP-20 is new (the full roster wizard flow on touch hardware).
- Demo Sync Space code for chapter 10: `2XMAY93M`.

## Verification
- Automated E2E suite (web, headless Chromium): **150/150** on this exact
  source revision — 14 new checks cover the wizard, squad/captain
  management, team renaming, multi-team players, the rapid multi-chip
  regression and the profile tab wrap (E2E throwaway spaces are named
  `ZZ-E2E-THROWAWAY …` — safe to bulk-delete in the backend dashboard).
- Engine: 8-case squad-aware all-out replay suite
  (`scripts/test_shortside_engine.ts`) — 8/8.
- TypeScript strict (`tsc --noEmit`): clean.
- APK: `GullyScore-RN-1.4.7-test-6.apk` — versionCode 11, arm64-v8a,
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
    if "GullyScore-RN-1.4.7-test-6.apk" not in have:
        upload(rid, APK, "GullyScore-RN-1.4.7-test-6.apk", "application/vnd.android.package-archive")
    else:
        print("apk already attached")
    if "GullyScore-1.4.7-Test6-Functional-Test-Plan.pdf" not in have:
        upload(rid, PDF, "GullyScore-1.4.7-Test6-Functional-Test-Plan.pdf", "application/pdf")
    else:
        print("plan pdf already attached")
    if "GullyScore-1.4.7-Test6-Real-Phone-Testing.pdf" not in have:
        upload(rid, PDF2, "GullyScore-1.4.7-Test6-Real-Phone-Testing.pdf", "application/pdf")
    else:
        print("real-phone pdf already attached")
    print("DONE — delete /tmp/.ghpat now.")


if __name__ == "__main__":
    main()
