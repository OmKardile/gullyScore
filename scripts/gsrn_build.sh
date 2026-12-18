#!/usr/bin/env bash
# GullyScoreRN — canonical patch & build script (idempotent, recycle-safe).
# Re-applies RAM/SDK overrides that expo prebuild regenerates, then builds the debug APK.
set -u
P=/home/z/my-project/GullyScoreRN/android/gradle.properties
GP=/home/z/my-project/.toolchain/gradle-home
SDK=/home/z/my-project/.toolchain/sdk

patch_props() {
python3 - "$P" <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()

def ensure(marker, block):
    global s
    if marker not in s:
        s = s.rstrip("\n") + "\n\n" + block + "\n"
        print(f"  + {marker}")
    else:
        print(f"  = {marker} (present)")

ensure("gsrn:heap",
"""# gsrn:heap — 4GB sandbox limits (do not remove)
org.gradle.jvmargs=-Xmx1024m -XX:MaxMetaspaceSize=384m -XX:+UseSerialGC -Dfile.encoding=UTF-8
org.gradle.parallel=false
org.gradle.workers.max=1
org.gradle.caching=false
org.gradle.configuration-cache=false
kotlin.daemon.jvmargs=-Xmx640m -XX:MaxMetaspaceSize=256m
kotlin.compiler.execution.strategy=daemon""")

ensure("gsrn:abi",
"""# gsrn:abi — phone-only ABIs for lighter builds
reactNativeArchitectures=arm64-v8a""")

ensure("gsrn:javahome",
"""# gsrn:javahome — full JDK (system java is a JRE, no javac)
org.gradle.java.home=/home/z/my-project/.toolchain/jdk21""")

open(p, "w").write(s)
PYEOF
}

echo "== patching gradle.properties"
patch_props

echo "== building :app:assembleDebug"
mkdir -p "$GP"
cd /home/z/my-project/GullyScoreRN/android
export ANDROID_HOME="$SDK"
export GRADLE_USER_HOME="$GP"
export JAVA_HOME=/home/z/my-project/.toolchain/jdk21
export PATH="$JAVA_HOME/bin:$PATH"
./gradlew :app:assembleDebug --console=plain "$@"
E=$?
echo "BUILD_EXIT=$E"
if [ $E -eq 0 ]; then
  OUT=/home/z/my-project/GullyScoreRN/android/app/build/outputs/apk/debug/app-debug.apk
  [ -f "$OUT" ] && cp "$OUT" /home/z/my-project/download/GullyScore-RN-debug.apk && echo "APK copied to download/GullyScore-RN-debug.apk"
fi
exit $E
