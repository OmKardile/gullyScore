#!/usr/bin/env python3
"""GitHub release for GullyScore C++ 1.0.0 (tag v1.0.0-cpp).

Run AFTER: gs-main is pushed (the release tags remote main, which contains
the C++ tree + APK at apk/GullyScore-cpp-1.0.0.apk).

Requires a fresh GitHub PAT at /tmp/.ghpat (repo scope) — delete it after.
If /tmp/.ghpat is missing, writes the release notes to download/ only.
"""
import hashlib
import json
import os
import sys
import urllib.error
import urllib.request

REPO = "OmKardile/gullyScore"
APK = "/home/z/my-project/rust-anything-lab/GullyScore-cpp-1.0.0.apk"
NOTES = "/home/z/my-project/download/GullyScore-cpp-1.0.0-release-notes.md"

TAG = "v1.0.0-cpp"
NAME = "GullyScore C++ 1.0.0 — whole app rebuilt in C++, NativeActivity APK"
TOKEN = None


def body_text(sha: str) -> str:
    return f"""**C++ rewrite** of GullyScore (tag `{TAG}`) — the Rust
implementation round is replaced by this one: the whole app (engine + state
machine + UI) is now C++, living in `rust-anything-lab/cpp/` at the repo
root. The React Native app remains the primary shipped app.

**Prerelease** — the stable Latest release remains
[v1.4.6](https://github.com/OmKardile/gullyScore/releases/tag/v1.4.6).

## What this build is
- **gscpp engine** — the full port of the RN scoring/stats/prediction
  engines in C++17, re-proved against the **same 1124 recorded JS-vs-port
  cases, 1124/1124 exact matches** (recorded from the live TS engine with
  `rust-anything-lab/record/record.mjs`; the C++ checker also enforces the
  stale-recording fingerprint guard). Exact JS semantics are kept where
  they bite: `Number.toFixed` decimal rounding, object insertion order
  (ordered_json), `0`-falsy fallbacks, JSON int/float equivalence.
- **gscpp app** — Dear ImGui + OpenGL ES 3 on NativeActivity: pure C++,
  `hasCode=false`, no Java/Kotlin glue. The Night Stadium UI from the
  Rust round carries over (gradient run-pad tiles, over ball chips,
  animated win-prob split bar, score flash, zebra scorecard tables, MVP
  podium) with the display font converted OTF→TTF for stb_truetype.
- Built with the lab's self-contained toolchain
  (`rust-anything-lab/cpp/build-apk.sh`); the debug keystore is committed,
  so the build is reproducible.

## Install
`GullyScore-cpp-1.0.0.apk` — arm64-v8a, versionCode 3, minSdk 24,
targetSdk 34, debug-signed, 2.3 MB. Package `com.gullyscore.cpp`
installs **alongside** the RN app, so both can be compared on the same
phone.

## Verification
- Engine: 1124/1124 recorded cases (`rust-anything-lab/check.sh`).
- App state: event-sourced undo/transition tests, incl. a 60-case
  randomized agreement check against the engine's crease derivation.
- APK: apksigner verify passes (committed debug.keystore), aapt badging
  `com.gullyscore.cpp` 1.0.0.
- SHA-256 `{sha}`.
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
        print("APK not present:", APK)
        print("restore with: git show gs-main:apk/GullyScore-cpp-1.0.0.apk >", APK)
        sys.exit(1)
    sha = hashlib.sha256(open(APK, "rb").read()).hexdigest()
    notes = body_text(sha)
    os.makedirs(os.path.dirname(NOTES), exist_ok=True)
    with open(NOTES, "w") as f:
        f.write(f"# {NAME}\n\n" + notes)
    print("release notes written:", NOTES)

    if not os.path.isfile("/tmp/.ghpat"):
        print("no /tmp/.ghpat — skipping GitHub upload (notes are in download/)")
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
    if "GullyScore-cpp-1.0.0.apk" not in have:
        upload(rid, APK, "GullyScore-cpp-1.0.0.apk", "application/vnd.android.package-archive")
    else:
        print("apk already attached")
    print("DONE — delete /tmp/.ghpat now.")


if __name__ == "__main__":
    main()
