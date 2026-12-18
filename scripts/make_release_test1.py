#!/usr/bin/env python3
"""Create the v1.4.6-test-1 GitHub release (prerelease) with APK + test-plan PDF."""
import json
import sys
import urllib.error
import urllib.request

REPO = "OmKardile/gullyScore"
TOKEN = open("/tmp/.ghpat").read().strip()
APK = "/home/z/my-project/download/GullyScore-RN-1.4.6-test-1.apk"
PDF = "/home/z/my-project/download/GullyScore-1.4.6-Test1-Functional-Test-Plan.pdf"
SHA256_FILE = "/tmp/test1_apk_sha256.txt"

TAG = "v1.4.6-test-1"
NAME = "GullyScore 1.4.6 — guide tour, FAQ & data-control release — Test 1"


def body_text(sha: str) -> str:
    return f"""Test build **1.4.6 - Test 1** (tag `{TAG}`) for the QA tester pass.

**Prerelease** — the stable Latest release remains [v1.4.6](https://github.com/OmKardile/gullyScore/releases/tag/v1.4.6).

## Changed since v1.4.6
- **Developer signature policy:** the "Designed & developed by" attribution now appears **only** on the Settings screen — removed from Help, the player profile modal, the component gallery, and the exported backup JSON.
- **Android status-bar / gesture-bar margins (headline fix):** all screens now respect safe-area insets under Android 10-16 edge-to-edge — headers no longer sit under the status bar and bottom controls no longer sit under the gesture/navigation bar (verified cases in the test plan, chapter 12).
- **Theme-aware status bar:** icon colour follows the app theme (light icons on dark theme, dark on light).
- Bottom sheets (bowler prompt, export, profile) keep clearance above the gesture bar.
- Build metadata: versionName 1.4.6, **versionCode 6**.

## Install note (important)
Same debug-key signing as v1.4.6: Android refuses it as an in-place update over any older GullyScore install — **uninstall the old version first**. Matches in a Sync Space come back after re-joining; local-only data is lost, so sync or export first.

## For the tester
- **[Functional test plan PDF](https://github.com/OmKardile/gullyScore/releases/download/{TAG}/GullyScore-1.4.6-Test1-Functional-Test-Plan.pdf)** — 66 numbered test cases across 13 chapters, with steps, expected results and a sign-off sheet. Chapter 12 covers the new safe-area margins; chapter 13 lists the regressions to spot-check.
- Demo Sync Space code for chapter 10: `2XMAY93M`.

## Verification
- Automated E2E suite (web): **70/70** on this source revision.
- APK: `GullyScore-RN-1.4.6-test-1.apk` — arm64-v8a, R8-minified, SHA-256 `{sha}`.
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
    import hashlib
    sha = hashlib.sha256(open(APK, "rb").read()).hexdigest()
    open(SHA256_FILE, "w").write(sha)

    status, rels = api("GET", f"https://api.github.com/repos/{REPO}/releases?per_page=30")
    rel = next((r for r in rels if r["tag_name"] == TAG), None)
    if rel is None:
        payload = {
            "tag_name": TAG,
            "target_commitish": "main",
            "name": NAME,
            "body": body_text(sha),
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
    if "GullyScore-RN-1.4.6-test-1.apk" not in have:
        upload(rid, APK, "GullyScore-RN-1.4.6-test-1.apk", "application/vnd.android.package-archive")
    else:
        print("apk already attached")
    if "GullyScore-1.4.6-Test1-Functional-Test-Plan.pdf" not in have:
        upload(rid, PDF, "GullyScore-1.4.6-Test1-Functional-Test-Plan.pdf", "application/pdf")
    else:
        print("pdf already attached")

    # verify
    _, rels = api("GET", f"https://api.github.com/repos/{REPO}/releases?per_page=30")
    for r in rels:
        mark = " <== Test 1" if r["tag_name"] == TAG else ""
        print(f"  {r['tag_name']}: assets={len(r['assets'])} prerelease={r['prerelease']}{mark}")


if __name__ == "__main__":
    main()
