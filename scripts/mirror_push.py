#!/usr/bin/env python3
"""Mirror local GullyScoreRN commits onto the GitHub mirror history (root-shaped).

The GitHub repo (OmKardile/gullyScore) tracks the RN app at the repo ROOT
(remote:<path> == local:GullyScoreRN/<path>, proven by rn_mirror_map.py).
This script replays the GullyScoreRN/ subtree of the given local commits as
root-shaped commits on top of the fetched mirror tip (refs/remotes/gsm/main),
preserving messages, author identity and dates verbatim. It does NOT push —
the caller pushes after inspection (push_gsm-style, token inline per call).

Run: python3 scripts/mirror_push.py            # commits only
"""
import os
import subprocess
import sys

REPO = "/home/z/my-project"
WT = "/home/z/gsm2"
PREFIX = "GullyScoreRN/"
BASE_REF = "gsm/main"
# The 1.4.7 line: local commits with substantive GullyScoreRN/ changes
# (the two UUID-message commits touch scripts/ only — nothing to mirror).
HOPS = ["ff7a4eb", "1e56942", "4321279"]
# Local commit whose GullyScoreRN/ tree is identical to the mirror tip
# (1.4.6-test-1 — verified by rn_mirror_map.py, CONTENT-DIFF 0).
PREV_LOCAL = "9f1e95e"


def sh(cmd, cwd=REPO, env=None, check=True):
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)
    if check and r.returncode != 0:
        print("FAILED:", " ".join(cmd))
        print(r.stdout[-2000:])
        print(r.stderr[-2000:])
        sys.exit(1)
    return r.stdout


def deletions(a, b):
    """Files removed under GullyScoreRN/ between local commits a and b (renames expanded)."""
    out = sh(["git", "diff", "--no-renames", "--diff-filter=D", "--name-only", a, b, "--", PREFIX])
    return [l[len(PREFIX):] for l in out.splitlines() if l.startswith(PREFIX)]


def main():
    subprocess.run(["git", "worktree", "remove", "--force", WT], cwd=REPO, capture_output=True)
    sh(["git", "worktree", "prune"])
    sh(["git", "worktree", "add", "--detach", WT, BASE_REF])
    print("worktree at", BASE_REF, "=", sh(["git", "rev-parse", BASE_REF]).strip())

    prev_local = PREV_LOCAL
    for sha in HOPS:
        # 1. overlay the GullyScoreRN/ tree of this commit onto the worktree root
        tar = subprocess.Popen(["git", "archive", sha, "GullyScoreRN"], cwd=REPO, stdout=subprocess.PIPE)
        subprocess.run(["tar", "--strip-components=1", "-x", "-C", WT], stdin=tar.stdout, check=True)
        tar.stdout.close()
        if tar.wait() != 0:
            sys.exit(f"git archive failed for {sha}")
        # 2. apply deletions (overlay can only add/overwrite)
        for rel in deletions(prev_local, sha):
            p = os.path.join(WT, rel)
            if os.path.isfile(p) or os.path.islink(p):
                os.remove(p)
        # 3. commit verbatim: message, author, dates from the source commit
        msg = sh(["git", "log", "-1", "--format=%B", sha]).rstrip("\n")
        env = dict(
            os.environ,
            GIT_AUTHOR_DATE=sh(["git", "log", "-1", "--format=%aD", sha]).strip(),
            GIT_COMMITTER_DATE=sh(["git", "log", "-1", "--format=%cD", sha]).strip(),
            GIT_AUTHOR_NAME=sh(["git", "log", "-1", "--format=%an", sha]).strip(),
            GIT_AUTHOR_EMAIL=sh(["git", "log", "-1", "--format=%ae", sha]).strip(),
            GIT_COMMITTER_NAME=sh(["git", "log", "-1", "--format=%an", sha]).strip(),
            GIT_COMMITTER_EMAIL=sh(["git", "log", "-1", "--format=%ae", sha]).strip(),
        )
        sh(["git", "add", "-A"], cwd=WT)
        if not sh(["git", "status", "--porcelain"], cwd=WT).strip():
            print(f"hop {sha}: no RN changes — skipped")
            continue
        sh(["git", "commit", "-m", msg], cwd=WT, env=env)
        print(f"hop {sha} -> mirror commit {sh(['git','rev-parse','HEAD'], cwd=WT).strip()}")
        prev_local = sha

    print("MIRROR_COMMITS_DONE")
    print(sh(["git", "log", "--oneline", "-5"], cwd=WT))


if __name__ == "__main__":
    main()
