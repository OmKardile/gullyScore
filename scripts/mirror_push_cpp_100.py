#!/usr/bin/env python3
"""Mirror the GullyScore C++ 1.0.0 commits onto the root-shaped mirror branch
gs-main (which equals remote main 7add8cf).

Proven shape: remote main = the RN app at repo root + rust-anything-lab/ +
apk/ + scripts/ + dist/ (the whole workspace snapshot replayed root-shaped).
This script replays the rust-anything-lab/ subtree of the two C++ rebuild
commits (aef188a, bfac86d) onto gs-main, preserving messages/author/dates
verbatim, then adds the Ship-APK commit with the C++ APK — the same pattern
as mirror_push_test6.py (RN app) and the Rust 0.2.0 round (rust-anything-lab
already lived on the mirror root).

Run:  python3 scripts/mirror_push_cpp_100.py
Then (with a fresh PAT at /tmp/.ghpat):  bash scripts/push_gsm.sh
"""
import os
import shutil
import subprocess
import sys

REPO = "/home/z/my-project"
WT = "/home/z/gsm2"
PREFIX = "rust-anything-lab/"
BASE_REF = "gs-main"           # == remote main 7add8cf (verified via ls-remote)
HOPS = ["aef188a", "bfac86d", "3c5b018", "32cfeff", "7f10961", "5eb1724", "bbeb309"]
PREV_LOCAL = "2de6609"         # last local commit whose rust-anything-lab tree
                               # equals the mirror tip's (Rust 0.3.0 round,
                               # mirrored as 7add8cf's rust-anything-lab)
APK_SRC = "/home/z/my-project/rust-anything-lab/GullyScore-cpp-1.0.0.apk"
APK_REL = "apk/GullyScore-cpp-1.0.0.apk"
SHIP_MSG = ("Ship APK GullyScore-cpp-1.0.0 "
            "(arm64-v8a, NativeActivity, ImGui + OpenGL ES 3, 2.3 MB)")


def sh(cmd, cwd=REPO, env=None, check=True):
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)
    if check and r.returncode != 0:
        print("FAILED:", " ".join(cmd))
        print(r.stdout[-2000:])
        print(r.stderr[-2000:])
        sys.exit(1)
    return r.stdout


def deletions(a, b):
    # full paths (the lab keeps its directory in the mirror — no strip)
    out = sh(["git", "diff", "--no-renames", "--diff-filter=D",
              "--name-only", a, b, "--", PREFIX])
    return [l for l in out.splitlines() if l.startswith(PREFIX)]


def main():
    # sanity: BASE_REF must be the fetched remote tip
    base = sh(["git", "rev-parse", BASE_REF]).strip()
    print("base gs-main =", base)

    subprocess.run(["git", "worktree", "remove", "--force", WT],
                   cwd=REPO, capture_output=True)
    sh(["git", "worktree", "prune"])
    sh(["git", "worktree", "add", "--detach", WT, BASE_REF])

    prev_local = PREV_LOCAL
    for sha in HOPS:
        # The lab keeps its directory on the mirror: archive the full path
        # and extract WITHOUT stripping (unlike the RN app, which is
        # root-shaped on the mirror).
        tar = subprocess.Popen(["git", "archive", sha, PREFIX.rstrip("/")],
                               cwd=REPO, stdout=subprocess.PIPE)
        subprocess.run(["tar", "-x", "-C", WT],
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
            print(f"hop {sha}: no lab changes — skipped")
            continue
        sh(["git", "commit", "-m", msg], cwd=WT, env=env)
        print(f"hop {sha} -> mirror commit "
              f"{sh(['git','rev-parse','HEAD'], cwd=WT).strip()}")
        prev_local = sha

    # Sync the root scripts/ directory (push tooling lives there; the
    # remote tip's scripts/ predates this round)
    tar = subprocess.Popen(["git", "archive", "HEAD", "scripts"],
                           cwd=REPO, stdout=subprocess.PIPE)
    subprocess.run(["tar", "-x", "-C", WT], stdin=tar.stdout, check=True)
    tar.stdout.close()
    if tar.wait() != 0:
        sys.exit("git archive failed for scripts/")
    sh(["git", "add", "-A"], cwd=WT)
    if sh(["git", "status", "--porcelain"], cwd=WT).strip():
        sh(["git", "commit", "-m",
            "Push tooling: sync root scripts/ (mirror_push_cpp_100 + "
            "make_release_cpp_100 + push_gsm)"], cwd=WT)
        print("scripts sync commit", sh(["git", "rev-parse", "HEAD"], cwd=WT).strip())

    # Ship commit with the C++ APK
    if os.path.isfile(APK_SRC):
        dest = os.path.join(WT, APK_REL)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        shutil.copy2(APK_SRC, dest)
        sh(["git", "add", "-A"], cwd=WT)
        if sh(["git", "status", "--porcelain"], cwd=WT).strip():
            sh(["git", "commit", "-m", SHIP_MSG], cwd=WT)
            print("ship commit", sh(["git", "rev-parse", "HEAD"], cwd=WT).strip())
    else:
        print("APK missing — replay only")

    tip = sh(["git", "rev-parse", "HEAD"], cwd=WT).strip()
    sh(["git", "branch", "-f", "gs-main", tip])
    print("gs-main ->", tip)
    print(sh(["git", "log", "--oneline", "-5", "gs-main"]))
    print("MIRROR_CPP_100_DONE")


if __name__ == "__main__":
    main()
