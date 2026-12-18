#!/usr/bin/env python3
"""Create the v1.4.7-test-4 GitHub release (prerelease) with APK + PDFs.

Run AFTER: the APK is built to download/GullyScore-RN-1.4.7-test-4.apk
(versionName 1.4.7, versionCode 9) and both Test 4 PDFs exist.
Requires a fresh GitHub PAT at /tmp/.ghpat (repo scope) — delete it after.
If /tmp/.ghpat is missing, writes the release notes to
download/GullyScore-1.4.7-test4-release-notes.md instead (no upload).
"""
import hashlib
import json
import os
import sys
import urllib.error
import urllib.request

REPO = "OmKardile/gullyScore"
APK = "/home/z/my-project/download/GullyScore-RN-1.4.7-test-4.apk"
PDF = "/home/z/my-project/download/GullyScore-1.4.7-Test4-Functional-Test-Plan.pdf"
PDF2 = "/home/z/my-project/download/GullyScore-1.4.7-Test4-Real-Phone-Testing.pdf"
SHA256_FILE = "/tmp/test4_apk_sha256.txt"
NOTES = "/home/z/my-project/download/GullyScore-1.4.7-test4-release-notes.md"

TAG = "v1.4.7-test-4"
NAME = "GullyScore 1.4.7 — full review round (CRUD/restore/short-squad fixes) — Test 4"


def body_text(sha: str) -> str:
    return f"""Test build **1.4.7 - Test 4** (tag `{TAG}`) for the QA tester pass.

**Prerelease** — the stable Latest release remains [v1.4.6](https://github.com/OmKardile/gullyScore/releases/tag/v1.4.6).

## What this build is
A full **test → review → debug → retest → re-review** audit of every
button → action → code → schema → query chain on top of Test 3. Two deep
review passes plus an engine-simulation pass found and fixed the residue
of the CRUD round. No new features — only fixes and honest wording.

### Data integrity
- **"Restore Player" actually restores** (the button called the
  delete-or-archive path again — a no-op for archived players and a
  permanent delete once their matches were gone).
- **Archived teams can be restored** — an "Archived Teams" section with a
  Restore button (archiving used to be irreversible from the UI).
- **Retired hurt / retired out asks WHICH batter is leaving** before the
  replacement (the old flow always dismissed the striker).
- **A side is all out when it runs out of squad** — a 7-player side in an
  11-a-side match is all out at 6 wickets, not 10. No dismissed batter is
  left stranded at the crease; the win predictor and "won by N wickets"
  margins use the same squad-aware ceiling.
- **Legacy logs that end on a wicket block the pad** until the crease is
  set — a dismissed batter can never be credited another ball (short
  squads confirm the crease as recorded and continue).

### Crashes & silent failures
- Expired 12h umpire sessions can no longer crash profile edits or
  team/player creation (reasons shown inline).
- Device-storage write failures surface in the scoring banner instead of
  vanishing (looked exactly like "scoring didn't save").
- 12h expiry has a foreground heartbeat — the badge and every screen
  refresh within a minute, and the umpires list is stamped honestly.

### Wording & display
- Handover rows in the activity log read as plain sentences
  ("Rahul handed over to Amit") and show up under the "Umpire changes"
  filter.
- The "(you)" tag in the Umpires list shows reliably; rotating the umpire
  key keeps the 12-hour choice.
- Profile role/bowling labels and edit chips use the real vocabulary (a
  batsman's card said "All-Rounder"; saving could write invalid values).
- "Defended" is a declared shot direction the wagon wheel skips; ball-log
  and commentary overs are 1-indexed ("Over 1.1", not "Over 0.1").

## ⚠️ Before you update a shared scoring group
This build is **debug-signed**: Android refuses it as an in-place update
over release 1.4.5 / 1.4.6 — **uninstall the old version first**. Matches
in a Sync Space come back after re-joining; local-only matches are lost,
so **sync or export before uninstalling**. The umpire key, umpires list
and spaces from 1.4.7-test-3 keep working unchanged.

## For the tester
- **[Functional test plan PDF](https://github.com/OmKardile/gullyScore/releases/download/{TAG}/GullyScore-1.4.7-Test4-Functional-Test-Plan.pdf)** — 96 numbered test cases across 15 chapters. Chapter 15 covers this round's fixes (TC-15.1 – TC-15.7); the regression table now lists the restored-defect checks.
- **[Real-phone testing checklist PDF](https://github.com/OmKardile/gullyScore/releases/download/{TAG}/GullyScore-1.4.7-Test4-Real-Phone-Testing.pdf)** — the 16 cases that need real phone hardware: two-phone umpire/log sync, long-press key copy, switch-umpire flow, session expiry across restarts, haptics, the restore round-trip and a short-squad all-out (RP-15 / RP-16).
- Demo Sync Space code for chapter 10: `2XMAY93M`.

## Verification
- Automated E2E suite (web): **136/136 on this exact source revision**
  (E2E throwaway spaces are named `ZZ-E2E-THROWAWAY …` — safe to
  bulk-delete in the backend dashboard).
- Engine: 8-case squad-aware all-out replay suite
  (`scripts/test_shortside_engine.ts`).
- APK: `GullyScore-RN-1.4.7-test-4.apk` — versionCode 9, arm64-v8a,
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
    if "GullyScore-RN-1.4.7-test-4.apk" not in have:
        upload(rid, APK, "GullyScore-RN-1.4.7-test-4.apk", "application/vnd.android.package-archive")
    else:
        print("apk already attached")
    if "GullyScore-1.4.7-Test4-Functional-Test-Plan.pdf" not in have:
        upload(rid, PDF, "GullyScore-1.4.7-Test4-Functional-Test-Plan.pdf", "application/pdf")
    else:
        print("plan pdf already attached")
    if "GullyScore-1.4.7-Test4-Real-Phone-Testing.pdf" not in have:
        upload(rid, PDF2, "GullyScore-1.4.7-Test4-Real-Phone-Testing.pdf", "application/pdf")
    else:
        print("real-phone pdf already attached")
    print("DONE — delete /tmp/.ghpat now.")


if __name__ == "__main__":
    main()
