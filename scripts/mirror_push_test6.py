#!/usr/bin/env python3
"""Mirror the 1.4.7-test-6 commit onto the root-shaped mirror branch gs-main.

Proven mapping (verified 2026-11-08): gs-main(apk-neutral) ==
1489cbf:GullyScoreRN(apk-neutral). This script replays the GullyScoreRN/
subtree of local commit f950c02 (the 1.4.7-test-6 full review round) as one
root-shaped commit on top of gs-main (== remote main cddf628), preserving
message/author/dates verbatim, then — if the test-6 APK is built — adds the
Ship-APK commit. Moves gs-main to the result. Does NOT push (caller pushes
after inspection, push_gsm-style).
"""
import os
import shutil
import subprocess
import sys

REPO = "/home/z/my-project"
WT = "/home/z/gsm2"
PREFIX = "GullyScoreRN/"
BASE_REF = "gs-main"          # local 52e014d (test-5 replay+ship), ahead of remote cddf628
HOPS = ["09674ab"]            # 1.4.7-test-6 roster UX round
PREV_LOCAL = "f950c02"        # last replayed local commit (test-5 round)
APK_SRC = "/home/z/my-project/download/GullyScore-RN-1.4.7-test-6.apk"
APK_REL = "apk/GullyScore-RN-1.4.7-test-6.apk"
SHIP_MSG = ("Ship test APK 1.4.7-test-6 "
            "(versionCode 11, arm64-v8a, R8-minified, debug-signed)")


def sh(cmd, cwd=REPO, env=None, check=True):
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)
    if check and r.returncode != 0:
        print("FAILED:", " ".join(cmd))
        print(r.stdout[-2000:])
        print(r.stderr[-2000:])
        sys.exit(1)
    return r.stdout


def deletions(a, b):
    out = sh(["git", "diff", "--no-renames", "--diff-filter=D",
              "--name-only", a, b, "--", PREFIX])
    return [l[len(PREFIX):] for l in out.splitlines() if l.startswith(PREFIX)]


def main():
    subprocess.run(["git", "worktree", "remove", "--force", WT],
                   cwd=REPO, capture_output=True)
    sh(["git", "worktree", "prune"])
    sh(["git", "worktree", "add", "--detach", WT, BASE_REF])
    print("worktree at", BASE_REF, "=", sh(["git", "rev-parse", BASE_REF]).strip())

    prev_local = PREV_LOCAL
    for sha in HOPS:
        tar = subprocess.Popen(["git", "archive", sha, "GullyScoreRN"],
                               cwd=REPO, stdout=subprocess.PIPE)
        subprocess.run(["tar", "--strip-components=1", "-x", "-C", WT],
                       stdin=tar.stdout, check=True)
        tar.stdout.close()
        if tar.wait() != 0:
            sys.exit(f"git archive failed for {sha}")
        for rel in deletions(prev_local, sha):
            p = os.path.join(WT, rel)
            if os.path.isfile(p) or os.path.islink(p):
                os.remove(p)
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
        print(f"hop {sha} -> mirror commit "
              f"{sh(['git','rev-parse','HEAD'], cwd=WT).strip()}")
        prev_local = sha

    # Ship commit with the APK (test-3 pattern: apk/<name>.apk binary)
    if os.path.isfile(APK_SRC):
        dest = os.path.join(WT, APK_REL)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        shutil.copy2(APK_SRC, dest)
        sh(["git", "add", "-A"], cwd=WT)
        if sh(["git", "status", "--porcelain"], cwd=WT).strip():
            sh(["git", "commit", "-m", SHIP_MSG], cwd=WT)  # repo identity
            print("ship commit", sh(["git", "rev-parse", "HEAD"], cwd=WT).strip())
    else:
        print("APK not present yet — replay commit only, no ship commit")

    tip = sh(["git", "rev-parse", "HEAD"], cwd=WT).strip()
    sh(["git", "branch", "-f", "gs-main", tip])
    print("gs-main ->", tip)
    print(sh(["git", "log", "--oneline", "-4", "gs-main"]))
    print("MIRROR_TEST5_DONE")


if __name__ == "__main__":
    main()
