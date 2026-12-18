#!/usr/bin/env bash
# Minimal Android toolchain restore (JDK21 + SDK platform 35) for RN APK build.
set -u
T=/home/z/my-project/.toolchain
mkdir -p "$T/dl"
cd "$T/dl"

have() { command -v "$1" >/dev/null 2>&1; }

# --- downloads (skip if already present) ---
[ -x "$T/jdk21/bin/java" ] || curl -sL --max-time 540 -o jdk21.tar.gz "https://api.adoptium.net/v3/binary/latest/21/ga/linux/x64/jdk/hotspot/normal/eclipse"
[ -d "$T/sdk/cmdline-tools/latest" ] || curl -sL --max-time 540 -o cmdtools.zip https://dl.google.com/android/repository/commandlinetools-linux-13114758_latest.zip

# --- extract ---
[ -x "$T/jdk21/bin/java" ] || { tar -xzf jdk21.tar.gz -C "$T/" && mv "$T"/jdk-21* "$T/jdk21"; }
if [ ! -d "$T/sdk/cmdline-tools/latest" ]; then
  mkdir -p "$T/sdk/ct-tmp" "$T/sdk/cmdline-tools"
  unzip -q -o cmdtools.zip -d "$T/sdk/ct-tmp"
  mv "$T/sdk/ct-tmp/cmdline-tools" "$T/sdk/cmdline-tools/latest"
  rm -rf "$T/sdk/ct-tmp"
fi

export JAVA_HOME="$T/jdk21"
export ANDROID_HOME="$T/sdk"

# --- SDK packages ---
if [ ! -d "$T/sdk/platforms/android-35" ] || [ ! -d "$T/sdk/build-tools/35.0.0" ]; then
  yes | "$T/sdk/cmdline-tools/latest/bin/sdkmanager" --sdk_root="$T/sdk" --licenses > "$T/licenses.log" 2>&1
  "$T/sdk/cmdline-tools/latest/bin/sdkmanager" --sdk_root="$T/sdk" "platform-tools" "platforms;android-35" "build-tools;35.0.0" > "$T/sdkinstall.log" 2>&1
fi

echo "TOOLCHAIN java=$($T/jdk21/bin/java -version 2>&1 | head -1)"
echo "android35=$([ -d "$T/sdk/platforms/android-35" ] && echo yes || echo no)"
