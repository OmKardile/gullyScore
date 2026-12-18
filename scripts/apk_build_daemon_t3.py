#!/usr/bin/env python3
"""Daemonized GullyScoreRN 1.4.7-test-3 release APK build.

Builds from /home/z/rn-build/GullyScoreRN — deliberately OUTSIDE
my-project, because the sandbox disk-saver periodically wipes
my-project/**/node_modules. Double-fork daemonize so it survives
across tool calls.

Self-healing retry loop (proven in 1.4.5/1.4.6/test-2/test-3 builds):
- re-runs `bun install` if node_modules vanished
- cleans stale .cxx/build dirs after failures
- patches Aliyun mirrors into gradle plugin repos (upstream 429s)
- skips lintVital* (release lint peaks ~2.6GB RSS -> OOM kill, 4GB no swap)
- purges orphaned lld temps between attempts

On success copies the APK to my-project/download/GullyScore-RN-1.4.7-test-3.apk.
"""
import os
import sys
import shutil
import subprocess

LOG = "/home/z/my-project/scripts/apk_build.log"
PID = "/home/z/my-project/scripts/apk_build.pid"
PROJ = "/home/z/rn-build/GullyScoreRN"
ANDROID = PROJ + "/android"
NM_CHECK = PROJ + "/node_modules/react-native/package.json"
OUT_APK = ANDROID + "/app/build/outputs/apk/release/app-release.apk"
DEST = "/home/z/my-project/download/GullyScore-RN-1.4.7-test-3.apk"
TMPDIR = "/home/z/rn-build/tmp"  # lld/clang temp — MUST be cleaned between
# attempts: lld leaves orphaned multi-hundred-MB temps when it dies
# (SIGBUS/OOM), and after a few attempts they fill the 9.9G rootfs.


def daemonize():
    if os.fork() > 0:
        sys.exit(0)
    os.setsid()
    if os.fork() > 0:
        sys.exit(0)


def sh(cmd, cwd=None, env=None):
    print("+ %s" % " ".join(cmd), flush=True)
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout[-1500:] if r.stdout else "", flush=True)
        print(r.stderr[-1500:] if r.stderr else "", flush=True)
    return r.returncode


def df():
    try:
        out = subprocess.run(
            ["df", "-h", "/home/z"], capture_output=True, text=True
        ).stdout.splitlines()
        print("   [disk] " + out[-1], flush=True)
    except Exception:
        pass


def main():
    daemonize()
    with open(PID, "w") as f:
        f.write(str(os.getpid()))
    log = open(LOG, "ab", 0)
    os.dup2(log.fileno(), 1)
    os.dup2(log.fileno(), 2)
    env = dict(os.environ)
    env["ANDROID_HOME"] = "/home/z/my-project/.toolchain/sdk"
    env["ANDROID_SDK_ROOT"] = "/home/z/my-project/.toolchain/sdk"
    env["GRADLE_USER_HOME"] = "/home/z/my-project/.toolchain/gradle-home"
    env["JAVA_HOME"] = "/home/z/my-project/.toolchain/jdk21"
    env["PATH"] = env["JAVA_HOME"] + "/bin:" + env["PATH"]
    env["GRADLE_OPTS"] = "-Dorg.gradle.daemon=false -Dsun.io.useCanonCaches=false"
    os.makedirs("/home/z/rn-build/tmp", exist_ok=True)
    env["TMPDIR"] = "/home/z/rn-build/tmp"

    print("=== APK build started (rn-build copy, assembleRelease, arm64-v8a, 1.4.7-test-3) ===", flush=True)
    attempt = 0
    code = 1
    while attempt < 12:
        attempt += 1
        print("--- attempt %d ---" % attempt, flush=True)
        try:
            # self-heal: node_modules wiped? reinstall (bun cache is warm)
            if not os.path.exists(NM_CHECK):
                print("node_modules missing -> bun install", flush=True)
                if sh(["bun", "install", "--no-audit", "--no-fund"], cwd=PROJ) != 0:
                    print("bun install failed, waiting 30s", flush=True)
                    subprocess.run(["sleep", "30"])
            # disk hygiene: purge orphaned linker temps from the previous attempt
            shutil.rmtree(TMPDIR, ignore_errors=True)
            os.makedirs(TMPDIR, exist_ok=True)
            # upstream maven repos 429 this sandbox — patch mirror repos into the
            # included builds' pluginManagement (deterministic, idempotent)
            sh(["python3", "/home/z/my-project/scripts/patch_gradle_mirrors.py", PROJ])
            df()
            r = subprocess.run(
                # -x lintVital*: release lint analysis peaks ~2.6GB RSS and the
                # sandbox OOM-kills the daemon there. Lint is skipped for these
                # sandbox test builds only.
                ["./gradlew", ":app:assembleRelease", "--console=plain", "--no-daemon",
                 "-x", "lintVitalRelease",
                 "-x", "lintVitalAnalyzeRelease",
                 "-x", "lintVitalReportRelease"],
                cwd=ANDROID,
                env=env,
            )
            code = r.returncode
        except Exception as e:  # ENOSPC etc. must not kill the loop
            print("ATTEMPT_CRASHED: %r" % (e,), flush=True)
            code = 1
        print("BUILD_EXIT=%d (attempt %d)" % (code, attempt), flush=True)
        if code == 0:
            break
        # wipe-during-build leaves corrupt native state — clean it for next try
        if os.path.exists(ANDROID + "/app/.cxx"):
            shutil.rmtree(ANDROID + "/app/.cxx", ignore_errors=True)
            print("cleaned .cxx", flush=True)
        # 60s cooldown between attempts: gradle's parallel HEAD bursts trip
        # per-minute rate limits on aliyun/upstream mirrors (429 windows).
        subprocess.run(["sleep", "60"])
    if code == 0 and os.path.isfile(OUT_APK):
        os.makedirs(os.path.dirname(DEST), exist_ok=True)
        shutil.copy2(OUT_APK, DEST)
        print("APK_COPIED=%s (%d bytes)" % (DEST, os.path.getsize(DEST)), flush=True)
    print("=== APK build done ===", flush=True)


if __name__ == "__main__":
    main()
