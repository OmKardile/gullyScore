#!/usr/bin/env python3
"""One-shot recovery daemon (after a sandbox recycle wiped .toolchain,
/home/z/rn-build and download/).

Chain (all inside the daemon so it survives across tool calls):
  1. restore_toolchain37.sh  — JDK21 + SDK android-37 + build-tools 37 + NDK 27.1
  2. platform-dir fix        — sdkmanager installs "android-37.0"; gradle wants
                               "android-37" -> real copy (cp -r, no symlink)
  3. aliyun-mirror.gradle    — recreate in gradle-home/init.d (wiped with .toolchain);
                               upstream maven repos HTTP-429 this sandbox
  4. rsync GullyScoreRN -> /home/z/rn-build/GullyScoreRN (fresh build copy)
  5. launch apk_build_daemon.py (self-daemonizing, up to 12 attempts,
     self-heals node_modules) -> copies APK to my-project/download/
"""
import os
import sys
import subprocess

LOG = "/home/z/my-project/scripts/recover.log"
T = "/home/z/my-project/.toolchain"
SRC = "/home/z/my-project/GullyScoreRN"
BUILD = "/home/z/rn-build/GullyScoreRN"

# Canonical Aliyun mirror init script (same routing the previous .toolchain had:
# public + google; gradle-plugin for the plugin portal).
MIRROR = r"""// Route Maven repositories through Aliyun mirrors — upstream
// repo.maven.apache.org / maven.google.com rate-limit this sandbox (HTTP 429).
def mirrorMap = [
  'https://repo.maven.apache.org/maven2'  : 'https://maven.aliyun.com/repository/public',
  'https://repo1.maven.org/maven2'        : 'https://maven.aliyun.com/repository/public',
  'https://jcenter.bintray.com'           : 'https://maven.aliyun.com/repository/public',
  'https://plugins.gradle.org/m2'         : 'https://maven.aliyun.com/repository/gradle-plugin',
  'https://dl.google.com/dl/android/maven2': 'https://maven.aliyun.com/repository/google',
  'https://maven.google.com'              : 'https://maven.aliyun.com/repository/google',
]

void remap(repos) {
  repos.all { ArtifactRepository repo ->
    if (repo instanceof MavenArtifactRepository) {
      def u = repo.url?.toString()
      mirrorMap.each { from, to ->
        if (u && u.startsWith(from)) {
          repo.url = to
          println "[aliyun-mirror] ${from} -> ${to}"
        }
      }
    }
  }
}

allprojects {
  buildscript { remap(repositories) }
  remap(repositories)
}

settingsEvaluated { s ->
  if (s.pluginManagement != null) {
    s.pluginManagement {
      remap(repositories)
    }
  }
}
"""


def daemonize():
    if os.fork() > 0:
        sys.exit(0)
    os.setsid()
    if os.fork() > 0:
        sys.exit(0)


def ts():
    import datetime
    return datetime.datetime.utcnow().strftime("%H:%M:%S")


def main():
    daemonize()
    lf = open(LOG, "ab", 0)
    os.dup2(lf.fileno(), 1)
    os.dup2(lf.fileno(), 2)
    print("=== [%s] recovery daemon started (pid %d) ===" % (ts(), os.getpid()), flush=True)

    # 1. toolchain restore (resume-capable, idempotent)
    r = subprocess.run(["bash", "/home/z/my-project/scripts/restore_toolchain37.sh"])
    if r.returncode != 0:
        print("[%s] TOOLCHAIN_FAILED rc=%d — aborting (rerun recover daemon)" % (ts(), r.returncode), flush=True)
        return
    print("[%s] toolchain OK" % ts(), flush=True)

    # 2. platform dir name fix: sdkmanager gives android-37.0, gradle wants android-37
    plat = T + "/sdk/platforms"
    if os.path.isdir(plat + "/android-37.0") and not os.path.isdir(plat + "/android-37"):
        subprocess.run(["cp", "-r", plat + "/android-37.0", plat + "/android-37"], check=True)
        print("[%s] copied android-37.0 -> android-37" % ts(), flush=True)
    print("[%s] platforms: %s" % (ts(), os.listdir(plat) if os.path.isdir(plat) else "none"), flush=True)

    # 3. NO gradle-home init.d mirror script! A remap-based init script broke
    #    the settings phase on Gradle 9 ("Could not get unknown property
    #    'mirrorMap'" while resolving com.facebook.react.settings). Mirrors
    #    are inserted deterministically into settings/build.gradle files by
    #    patch_gradle_mirrors.py (apk_build_daemon runs it every attempt).
    # Also: sdkmanager package is "platforms;android-37.0" (not -37);
    #    restore_toolchain37.sh + the copy below keep gradle's android-37 happy.

    # 4. fresh build copy (real files, no symlinks)
    os.makedirs("/home/z/rn-build", exist_ok=True)
    rsync = (
        "rsync -a --delete "
        "--exclude node_modules --exclude .cxx "
        "--exclude 'android/app/build' --exclude 'android/build' "
        "--exclude 'android/.gradle' --exclude dist "
        "%s/ %s/" % (SRC, BUILD)
    )
    rc = subprocess.run(["bash", "-c", rsync]).returncode
    if rc != 0:
        print("[%s] RSYNC_FAILED rc=%d" % (ts(), rc), flush=True)
        return
    print("[%s] rsync OK -> %s" % (ts(), BUILD), flush=True)

    # 5. launch the self-healing build daemon (daemonizes itself, returns fast)
    subprocess.run(["python3", "/home/z/my-project/scripts/apk_build_daemon.py"])
    print("[%s] apk_build_daemon launched — watch apk_build.log for APK_COPIED" % ts(), flush=True)
    print("[%s] RECOVERY_DONE" % ts(), flush=True)


if __name__ == "__main__":
    main()
