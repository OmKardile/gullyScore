#!/usr/bin/env python3
"""Insert Aliyun mirror repos into the pluginManagement blocks of the RN and
Expo gradle-plugin settings files (deterministic — no init-script hook magic;
an earlier remap-based init script silently broke the plugin repo list).

Why: upstream mavenCentral / google / plugins.gradle.org rate-limit this
sandbox IP with HTTP 429. The 09:18 build only succeeded because gradle-home
held a warm dependency cache; a fresh cache must resolve everything, and the
first recovery build failed on the foojay plugin marker.

Idempotent: files already containing maven.aliyun.com are skipped.
"""
import glob
import os
import re
import sys

MIRRORS = [
    "https://maven.aliyun.com/repository/public",
    "https://maven.aliyun.com/repository/google",
    "https://maven.aliyun.com/repository/gradle-plugin",
]

# Included-build roots — their settings AND every build.gradle* get mirrors
# (they are compiled during the root settings phase, before init-script
# allprojects{} hooks can reach them; upstream maven 429s meanwhile).
PLUGIN_ROOTS = [
    "node_modules/@react-native/gradle-plugin",
    "node_modules/expo-modules-autolinking/android/expo-gradle-plugin",
    # expo-modules-core ships its own gradle plugin project, autolinked into
    # the app build (:expo-module-gradle-plugin). Its buildscript resolves
    # kotlin-gradle-plugin from plugins.gradle.org, which 429s.
    "node_modules/expo-modules-core/expo-module-gradle-plugin",
]

# Autolinked library modules (node_modules/<pkg>/android and
# node_modules/@scope/<pkg>/android). Their build.gradle declares
# mavenCentral()/google() repositories that also rate-limit.
AUTO_LINKED_GLOBS = [
    "node_modules/*/android/build.gradle*",
    "node_modules/*/*/android/build.gradle*",
]


def aliyun_block(path: str) -> str:
    # .kts (Kotlin DSL) needs `url = uri(...)`; .gradle (Groovy) needs `url "..."`
    if path.endswith(".kts"):
        return "".join('    maven { url = uri("%s") }\n' % u for u in MIRRORS)
    return "".join('    maven { url "%s" }\n' % u for u in MIRRORS)


def patch(path: str) -> bool:
    if not os.path.isfile(path):
        print("  . missing (skipped):", path, flush=True)
        return True
    with open(path) as f:
        s = f.read()
    if "maven.aliyun.com" in s:
        print("  = already patched:", path, flush=True)
        return True
    # patch EVERY repositories block in the file (settings + build files can
    # carry several: pluginManagement, buildscript, project)
    new, n = re.subn(
        r"repositories\s*\{", "repositories {\n" + aliyun_block(path), s, count=0
    )
    if n == 0:
        print("  . no repositories block:", path, flush=True)
        return True
    with open(path, "w") as f:
        f.write(new)
    print("  + patched (%d blocks):" % n, path, flush=True)
    return True


def patch_settings_plugin_management(path: str) -> bool:
    """settings.gradle with a pluginManagement block but NO repositories
    inside it defaults to the Gradle Plugin Portal — which 429s via its
    mavenCentral redirects. Insert an explicit mirrored repositories block."""
    with open(path) as f:
        s = f.read()
    if "maven.aliyun.com" in s:
        print("  = already patched:", path, flush=True)
        return True
    m = re.search(r"pluginManagement\s*\{", s)
    if not m:
        print("  . no pluginManagement:", path, flush=True)
        return True
    seg = s[m.end() : m.end() + 800]
    if re.search(r"repositories\s*\{", seg):
        print("  . pluginManagement already has repositories:", path, flush=True)
        return True
    block = "  repositories {\n" + aliyun_block(path) + "  }\n"
    new = s[: m.end()] + "\n" + block + s[m.end() :]
    with open(path, "w") as f:
        f.write(new)
    print("  + inserted pluginManagement.repositories:", path, flush=True)
    return True


def main(root: str) -> int:
    ok = True
    targets = []
    for pr in PLUGIN_ROOTS:
        base = os.path.join(root, pr)
        # expo-module-gradle-plugin ships NO settings file at all — as an
        # included build its plugin resolution then defaults to the Gradle
        # Plugin Portal (429s from this sandbox). Give it a mirrored one.
        if not (
            os.path.isfile(os.path.join(base, "settings.gradle.kts"))
            or os.path.isfile(os.path.join(base, "settings.gradle"))
        ):
            sfile = os.path.join(base, "settings.gradle.kts")
            try:
                with open(sfile, "w") as f:
                    f.write(
                        'pluginManagement {\n  repositories {\n'
                        + aliyun_block(sfile)
                        + '    maven { url = uri("https://mirrors.cloud.tencent.com/nexus/repository/maven-public/") }\n'
                        + '    maven { url = uri("https://repo.maven.apache.org/maven2") }\n'
                        + '    maven { url = uri("https://plugins.gradle.org/m2") }\n'
                        '  }\n}\n\n'
                        'rootProject.name = "%s"\n' % os.path.basename(pr)
                    )
                print("  + created missing settings:", sfile, flush=True)
            except OSError as e:
                print("  ! could not create settings:", sfile, e, flush=True)
        targets.append(os.path.join(base, "settings.gradle.kts"))
        targets.append(os.path.join(base, "settings.gradle"))
        targets.extend(glob.glob(os.path.join(base, "**", "build.gradle*"), recursive=True))
        targets.extend(glob.glob(os.path.join(base, "build.gradle*")))
    for g in AUTO_LINKED_GLOBS:
        targets.extend(glob.glob(os.path.join(root, g)))
    for t in sorted(set(targets)):
        ok = patch(t) and ok
    # App's own gradle files (root settings/build + app module): same mirrors.
    app_gradle = [
        os.path.join(root, "android", "settings.gradle"),
        os.path.join(root, "android", "build.gradle"),
        os.path.join(root, "android", "app", "build.gradle"),
    ]
    for t in app_gradle:
        ok = patch(t) and ok
    ok = patch_settings_plugin_management(
        os.path.join(root, "android", "settings.gradle")
    ) and ok
    print("PATCH_RESULT", "ok" if ok else "failed", flush=True)
    return 0 if ok else 1


if __name__ == "__main__":
    root = sys.argv[1] if len(sys.argv) > 1 else "/home/z/rn-build/GullyScoreRN"
    sys.exit(main(root))
