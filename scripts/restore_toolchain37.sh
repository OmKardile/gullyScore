#!/usr/bin/env bash
# Android toolchain restore for the GullyScoreRN release APK.
# JDK 21 (full, with javac) + SDK platform 37 + build-tools 37.0.0 + NDK 27.1.12297006.
# Idempotent AND resume-capable (curl -C -): safe to re-run after interruption.
# Run in the FOREGROUND of a tool call (background jobs get reaped between calls).
set -u
T=/home/z/my-project/.toolchain
mkdir -p "$T/dl" "$T/gradle-home" "$T/sdk"
cd "$T/dl" || exit 1
ts() { date -u +%H:%M:%S; }

fetch() { # fetch <out> <url>  (resume partial)
  local out="$1" url="$2"
  curl -sL -C - --retry 3 --retry-delay 2 --max-time 1500 -o "$out" "$url"
}

echo "[$(ts)] == downloads (resume-capable)"
if ! tar -tzf jdk21.tar.gz >/dev/null 2>&1; then
  echo "[$(ts)] jdk21 downloading..."; fetch jdk21.tar.gz "https://api.adoptium.net/v3/binary/latest/21/ga/linux/x64/jdk/hotspot/normal/eclipse" || exit 1
fi
tar -tzf jdk21.tar.gz >/dev/null 2>&1 && echo "[$(ts)] jdk21.tar.gz OK" || exit 1

if ! unzip -tq cmdtools.zip >/dev/null 2>&1; then
  echo "[$(ts)] cmdtools downloading..."; fetch cmdtools.zip "https://dl.google.com/android/repository/commandlinetools-linux-13114758_latest.zip" || exit 1
fi
unzip -tq cmdtools.zip >/dev/null 2>&1 && echo "[$(ts)] cmdtools.zip OK" || exit 1

if ! unzip -tq ndk27b.zip >/dev/null 2>&1; then
  echo "[$(ts)] ndk r27b downloading (600MB, resuming)..."; fetch ndk27b.zip "https://dl.google.com/android/repository/android-ndk-r27b-linux.zip" || exit 1
fi
unzip -tq ndk27b.zip >/dev/null 2>&1 && echo "[$(ts)] ndk27b.zip OK" || exit 1
ls -la "$T/dl"

echo "[$(ts)] == extracting jdk21"
if [ ! -x "$T/jdk21/bin/javac" ]; then
  tar -xzf jdk21.tar.gz -C "$T/" || exit 1
  rm -rf "$T/jdk21"
  mv "$T"/jdk-21* "$T/jdk21" || exit 1
fi
"$T/jdk21/bin/javac" -version || exit 1

echo "[$(ts)] == extracting cmdline-tools"
if [ ! -d "$T/sdk/cmdline-tools/latest" ]; then
  mkdir -p "$T/sdk/ct-tmp" "$T/sdk/cmdline-tools"
  unzip -q -o cmdtools.zip -d "$T/sdk/ct-tmp" || exit 1
  mv "$T/sdk/ct-tmp/cmdline-tools" "$T/sdk/cmdline-tools/latest"
  rm -rf "$T/sdk/ct-tmp"
fi

echo "[$(ts)] == sdkmanager: platform-tools, android-37.0, build-tools 37.0.0, cmake 3.22.1"
if [ ! -d "$T/sdk/platforms/android-37" ] || [ ! -d "$T/sdk/build-tools/37.0.0" ]; then
  yes | "$T/sdk/cmdline-tools/latest/bin/sdkmanager" --sdk_root="$T/sdk" --licenses > "$T/licenses.log" 2>&1 || true
  "$T/sdk/cmdline-tools/latest/bin/sdkmanager" --sdk_root="$T/sdk" "platform-tools" "platforms;android-37.0" "build-tools;37.0.0" "cmake;3.22.1" > "$T/sdkinstall.log" 2>&1
  # gradle looks for platforms/android-37 — sdkmanager installs android-37.0
  [ -d "$T/sdk/platforms/android-37.0" ] && [ ! -d "$T/sdk/platforms/android-37" ] && cp -r "$T/sdk/platforms/android-37.0" "$T/sdk/platforms/android-37"
  tail -3 "$T/sdkinstall.log"
fi
ls "$T/sdk/platforms" "$T/sdk/build-tools"

echo "[$(ts)] == extracting ndk r27b -> sdk/ndk/27.1.12297006"
if [ ! -f "$T/sdk/ndk/27.1.12297006/source.properties" ]; then
  mkdir -p "$T/ndk-tmp" "$T/sdk/ndk"
  unzip -q -o ndk27b.zip -d "$T/ndk-tmp" || exit 1
  rm -rf "$T/sdk/ndk/27.1.12297006"
  mv "$T/ndk-tmp/android-ndk-r27b" "$T/sdk/ndk/27.1.12297006"
  rm -rf "$T/ndk-tmp"
fi
head -4 "$T/sdk/ndk/27.1.12297006/source.properties"

echo "[$(ts)] TOOLCHAIN37_DONE"
df -h /home/z | tail -1
