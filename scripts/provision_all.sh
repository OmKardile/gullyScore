#!/usr/bin/env bash
# GullyScore one-shot environment restore (idempotent).
# Restores after sandbox recycle: JDK + Gradle + Android SDK + web dev server + build + deliverables.
set -u
T=/home/z/my-project/.toolchain
G=/home/z/my-project/GullyScore
W=/home/z/webapp-ref
mkdir -p "$T/dl" /home/z/my-project/download

have() { command -v "$1" >/dev/null 2>&1; }

# --- 1. downloads (skip if already present) ---
cd "$T/dl"
[ -x "$T/jdk21/bin/java" ] || curl -sL --max-time 540 -o jdk21.tar.gz "https://api.adoptium.net/v3/binary/latest/21/ga/linux/x64/jdk/hotspot/normal/eclipse"
[ -x "$T/gradle-8.11.1/bin/gradle" ] || curl -sL --max-time 540 -o gradle.zip https://services.gradle.org/distributions/gradle-8.11.1-bin.zip
[ -d "$T/sdk/cmdline-tools/latest" ] || curl -sL --max-time 540 -o cmdtools.zip https://dl.google.com/android/repository/commandlinetools-linux-13114758_latest.zip

# --- 2. extract ---
[ -x "$T/jdk21/bin/java" ] || { tar -xzf jdk21.tar.gz -C "$T/" && mv "$T"/jdk-21* "$T/jdk21"; }
[ -x "$T/gradle-8.11.1/bin/gradle" ] || unzip -q -o gradle.zip -d "$T/"
if [ ! -d "$T/sdk/cmdline-tools/latest" ]; then
  mkdir -p "$T/sdk/ct-tmp" "$T/sdk/cmdline-tools"
  unzip -q -o cmdtools.zip -d "$T/sdk/ct-tmp"
  mkdir -p "$T/sdk/cmdline-tools"
  mv "$T/sdk/ct-tmp/cmdline-tools" "$T/sdk/cmdline-tools/latest"
  rm -rf "$T/sdk/ct-tmp"
fi

export JAVA_HOME="$T/jdk21"
export ANDROID_HOME="$T/sdk"
export GRADLE_USER_HOME="$T/gradle-home"

# --- 3. SDK packages ---
if [ ! -d "$T/sdk/platforms/android-35" ] || [ ! -d "$T/sdk/build-tools/35.0.0" ]; then
  yes | "$T/sdk/cmdline-tools/latest/bin/sdkmanager" --sdk_root="$T/sdk" --licenses > "$T/licenses.log" 2>&1
  "$T/sdk/cmdline-tools/latest/bin/sdkmanager" --sdk_root="$T/sdk" "platform-tools" "platforms;android-35" "build-tools;35.0.0" > "$T/sdkinstall.log" 2>&1
fi

# --- 4. web app deps (server started AFTER builds to keep RAM free) ---
if [ ! -d "$W/node_modules" ]; then
  rm -rf "$W"
  cp -r /home/z/my-project/upload/webapp "$W"
  ( cd "$W" && rm -rf android && bun install > install.log 2>&1 )
fi
# allow z.ai preview proxy Host headers (vite 403-blocks them otherwise)
if ! grep -q allowedHosts "$W/vite.config.ts"; then
  python3 - "$W/vite.config.ts" <<'PYEOF'
import re, sys
p = sys.argv[1]
s = open(p).read()
s = s.replace(
    "watch: process.env.DISABLE_HMR === 'true' ? null : {},",
    "watch: process.env.DISABLE_HMR === 'true' ? null : {},\n"
    "      // allow z.ai preview proxy (preview-*.space-z.ai Host) through vite\n"
    "      allowedHosts: true,",
    1,
)
open(p, "w").write(s)
PYEOF
fi

# --- 5. gradle builds (before vite starts; 4GB box) ---
GRADLE="$T/gradle-8.11.1/bin/gradle"
GRFLAGS=(-Dorg.gradle.jvmargs="-Xmx1280m -XX:MaxMetaspaceSize=384m -Dfile.encoding=UTF-8" -Dkotlin.daemon.jvmargs=-Xmx896m -Dorg.gradle.workers.max=1)
cd "$G"
echo "sdk.dir=$T/sdk" > local.properties
git restore gradle.properties engine/src/test 2>/dev/null
"$GRADLE" :engine:test --console=plain "${GRFLAGS[@]}" > /tmp/g1.log 2>&1; E1=$?
"$GRADLE" :app:assembleDebug --console=plain "${GRFLAGS[@]}" > /tmp/g2.log 2>&1; E2=$?
# retry once on transient cold-cache failure
if [ $E2 -ne 0 ]; then "$GRADLE" :app:assembleDebug --console=plain "${GRFLAGS[@]}" > /tmp/g2.log 2>&1; E2=$?; fi

# --- 5b. start web server (after heavy builds) ---
if ! curl -s -o /dev/null --max-time 5 http://localhost:3000/; then
  ( cd "$W" && setsid nohup ./node_modules/.bin/vite --port=3000 --host=0.0.0.0 --strictPort > devserver.log 2>&1 < /dev/null & )
  sleep 6
fi
WEB=$(curl -s -o /dev/null -w "%{http_code}" --max-time 8 http://localhost:3000/)

TESTS=$(python3 - <<'EOF'
import glob, xml.etree.ElementTree as ET
t=f=0
for x in glob.glob('engine/build/test-results/**/*.xml', recursive=True):
    r=ET.parse(x).getroot(); t+=int(r.get('tests',0)); f+=int(r.get('failures',0))+int(r.get('errors',0))
print(f'{t}/{t-f}')
EOF
)

# --- 6. deliverables ---
if [ $E1 -eq 0 ] && [ $E2 -eq 0 ]; then
  git archive --format=zip -o /home/z/my-project/download/GullyScore-1.3.0-source.zip HEAD
  cp app/build/outputs/apk/debug/app-debug.apk /home/z/my-project/download/GullyScore-1.3.0-debug.apk
fi

echo "RESULT web=$WEB engine_test_exit=$E1 apk_exit=$E2 tests=$TESTS"
ls -la /home/z/my-project/download/ | grep 1.3.0
tail -2 /tmp/g2.log
