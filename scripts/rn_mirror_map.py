#!/usr/bin/env python3
"""Map the sandbox RN tree to the GitHub mirror tree (root-shaped).

The GitHub repo (OmKardile/gullyScore) tracks the GullyScoreRN project at the
repo ROOT (src/, android/, package.json, ...). The sandbox repo tracks it under
GullyScoreRN/. Before mirroring a new state up, verify the mapping is clean:

  remote:<path>  <->  local:GullyScoreRN/<path>

Usage: rn_mirror_map.py <local_commit> <remote_commit>
Prints:
  - REMOTE-ONLY  files (present in mirror, absent locally)  -> keep-list
  - LOCAL-ONLY   files (tracked locally, never published)    -> exclude-list
  - CONTENT-DIFF shared paths whose blob hashes differ       -> must be zero
"""
import subprocess
import sys


def ls_tree(rev, prefix=None):
    out = subprocess.run(
        ["git", "ls-tree", "-r", rev, "--name-only"],
        capture_output=True, text=True, check=True,
    ).stdout.splitlines()
    if prefix:
        out = [p[len(prefix):] for p in out if p.startswith(prefix)]
    return set(out)


def blob(rev, path):
    return subprocess.run(
        ["git", "rev-parse", f"{rev}:{path}"],
        capture_output=True, text=True,
    ).stdout.strip()


def main():
    local_rev, remote_rev = sys.argv[1], sys.argv[2]
    prefix = "GullyScoreRN/"
    local = ls_tree(local_rev, prefix)
    remote = ls_tree(remote_rev)
    remote_only = sorted(remote - local)
    local_only = sorted(local - remote)
    diff = sorted(p for p in (local & remote) if blob(local_rev, prefix + p) != blob(remote_rev, p))
    print(f"REMOTE-ONLY ({len(remote_only)}):")
    for p in remote_only:
        print("  ", p)
    print(f"LOCAL-ONLY ({len(local_only)}):")
    for p in local_only:
        print("  ", p)
    print(f"CONTENT-DIFF ({len(diff)}):")
    for p in diff:
        print("  ", p)
    return 0 if not diff else 1


if __name__ == "__main__":
    sys.exit(main())
