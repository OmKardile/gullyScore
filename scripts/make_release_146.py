#!/usr/bin/env python3
"""Create the v1.4.6 GitHub release (latest) for OmKardile/gullyScore and upload the APK asset."""
import json
import sys
import urllib.request

REPO = "OmKardile/gullyScore"
TOKEN = open("/tmp/.ghpat").read().strip()
APK = "/home/z/my-project/GullyScoreRN/apk/GullyScore-RN-1.4.6-release.apk"
SHA256 = open("/tmp/apk_sha256.txt").read().strip()

BODY = f"""GullyScore **1.4.6** — Android APK (arm64-v8a, versionCode 5, R8-minified).

## New in 1.4.6
- **First-launch Guide Tour** — 7-step interactive walkthrough (card-based, dark scrim). Auto-shows once on fresh installs; replayable anytime from **Settings → Help & Learning**. Completion persists on finish, skip or hardware-back, so it never nags twice.
- **FAQ** — 14 questions across *Getting Started / Scoring & Rules / Data, Sync & Backup* in an accordion UI. Reachable from Settings, the Scoring Rules screen and the new **(?)** icon in the Home header.
- **Wipe All Local Data** — **Settings → Danger Zone**. Deliberate two-step confirmation; clears matches, teams, players, tournaments, fixtures and the active-match pointer while keeping user settings. An intentional-wipe marker stops demo re-seeding on restart, and the app leaves any joined Sync Space **first**, so tombstones can never erase the shared cloud copy.
- **Reset & Reload Demo Data** now clears the wipe marker — re-seeding works after a wipe and survives restarts.

## Fixed / polished
- Home hint bar: two stacked lines (side-by-side texts collided on narrow phones).
- Settings data counts & wipe confirmation: correct singular/plural ("1 tournament", not "1 tournaments").
- Home header: circle-help **(?)** icon next to the Settings gear.

## Install note (important)
This build environment lacks the original release keystore, so the APK is signed with a debug key: it installs cleanly, but **Android will refuse it as an in-place update over v1.4.5** (signature change). To install: **uninstall GullyScore 1.4.5 first**. Matches stored in a Sync Space come back after re-joining; otherwise local-only data is lost — sync before uninstalling.

## Verification
- E2E suite: **71/71** (25 new checks: tour walkthrough + persistence, FAQ accordion + navigation, wipe cancel/confirm/persistence-across-reload, reseed).
- APK: `GullyScore-RN-1.4.6-release.apk` — 31,802,785 bytes — SHA-256 `{SHA256}`.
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


def main():
    # 0) idempotency: reuse the release if it was already created
    status, rels = api("GET", f"https://api.github.com/repos/{REPO}/releases?per_page=20")
    rel = next((r for r in rels if r["tag_name"] == "v1.4.6"), None)
    if rel is not None:
        rid = rel["id"]
        print(f"release already exists: id={rid} | {rel['html_url']}")
    else:
        # 1) create the release (this also creates the v1.4.6 tag at main)
        payload = {
            "tag_name": "v1.4.6",
            "target_commitish": "main",
            "name": "GullyScore 1.4.6 — guide tour, FAQ & data-control release",
            "body": BODY,
            "draft": False,
            "prerelease": False,
            "make_latest": "true",
        }
        try:
            status, rel = api("POST", f"https://api.github.com/repos/{REPO}/releases", payload)
        except urllib.error.HTTPError as e:
            print("RELEASE CREATE FAILED", e.code, e.read().decode()[:500]); sys.exit(1)
        rid = rel["id"]
        print(f"release created: id={rid} tag={rel['tag_name']} | {rel['html_url']}")
        print(f"draft={rel['draft']} prerelease={rel['prerelease']}")

    # 2) upload the APK asset (skip if already attached)
    existing = {a["name"] for a in rel["assets"]} if rel else set()
    name = "GullyScore-RN-1.4.6-release.apk"
    if name in existing:
        print("asset already attached, skipping upload")
    else:
        with open(APK, "rb") as f:
            blob = f.read()
        up_url = f"https://uploads.github.com/repos/{REPO}/releases/{rid}/assets?name={name}"
        try:
            status, up = api("POST", up_url, raw=blob, ctype="application/vnd.android.package-archive")
        except urllib.error.HTTPError as e:
            print("ASSET UPLOAD FAILED", e.code, e.read().decode()[:500]); sys.exit(1)
        print(f"asset uploaded: {up['name']} | {up['size']} bytes | state={up['state']} | {up['browser_download_url']}")

    # 3) verify: fetch releases, confirm latest flag
    status, rels = api("GET", f"https://api.github.com/repos/{REPO}/releases?per_page=10")
    for r in rels:
        marker = " <== LATEST" if r.get("id") == rid else ""
        print(f"  {r['tag_name']}: assets={len(r['assets'])}{marker}")


if __name__ == "__main__":
    main()
