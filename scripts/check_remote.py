#!/usr/bin/env python3
"""Pre-push remote check: repo info, branch SHAs, releases and their assets.

Reads the PAT from /tmp/.ghpat (never printed). Read-only API calls.
"""
import json
import sys
import urllib.error
import urllib.request

REPO = "OmKardile/gullyScore"
TOKEN = open("/tmp/.ghpat").read().strip()


def api(url):
    req = urllib.request.Request(url)
    req.add_header("Authorization", f"Bearer {TOKEN}")
    req.add_header("Accept", "application/vnd.github+json")
    req.add_header("User-Agent", "gullyscore-check")
    with urllib.request.urlopen(req) as r:
        return json.loads(r.read())


def main():
    try:
        repo = api(f"https://api.github.com/repos/{REPO}")
    except urllib.error.HTTPError as e:
        print("API ERROR", e.code, e.read().decode()[:300])
        sys.exit(1)
    print("repo:", repo["full_name"], "| default:", repo["default_branch"],
          "| private:", repo["private"], "| pushed_at:", repo["pushed_at"])
    for b in api(f"https://api.github.com/repos/{REPO}/branches?per_page=100"):
        print("branch:", b["name"], b["commit"]["sha"][:12])
    tags = api(f"https://api.github.com/repos/{REPO}/tags?per_page=100")
    for t in tags:
        print("tag:", t["name"], t["commit"]["sha"][:12])
    for r in api(f"https://api.github.com/repos/{REPO}/releases?per_page=30"):
        assets = ", ".join(a["name"] for a in r["assets"]) or "-"
        print(f"release: {r['tag_name']} | prerelease={r['prerelease']} "
              f"| draft={r['draft']} | target={r.get('target_commitish', '?')}"
              f" | assets: {assets}")


if __name__ == "__main__":
    main()
